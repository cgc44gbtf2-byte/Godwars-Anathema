/* Native subclasses (Nightstalker Ninja, Gargoyle Vampire) as hybrid
 * originals: their own rules hold, and learned secondary routes neither
 * spend their resources nor break their forms. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/build.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/resources.h"
#include "classes/hybrid/training.h"
extern void mobile_update(void);
extern char *string_space, *top_string;
extern void init_mm(void);
extern long get_speed(CHAR_DATA *ch);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static unsigned checks;

static CHAR_DATA *load(DESCRIPTOR_DATA *d, char *out, size_t size,
                       const char *name, long primary, long secondary)
{
    memset(d, 0, sizeof(*d));
    memset(out, 0, size);
    assert(!load_char_obj(d, "Absentsubfixture"));
    CHAR_DATA *ch = d->character;
    free_string(ch->name);
    ch->name = str_dup(name);
    ch->desc = d;
    d->connected = CON_PLAYING;
    d->outbuf = out;
    d->outsize = (int)size;
    ch->level = LEV_AWA;
    ch->position = POS_STANDING;
    ch->class = primary;
    ch->hit = ch->max_hit = 50000;
    ch->mana = ch->max_mana = 50000;
    ch->primal = 3000;
    ch->pcdata->quest = 5000;
    if (secondary != CLASS_NONE)
    {
        HYBRID_STATE state;
        assert(hybrid_secondary_initialize(ch,
            hybrid_by_parents(primary, secondary), &state));
        assert(hybrid_player_attach(ch, &state));
    }
    ch->in_room = &room;
    ch->next = char_list;
    char_list = ch;
    ch->next_in_room = room.people;
    room.people = ch;
    return ch;
}

static CHAR_DATA *fresh(long primary, long secondary)
{
    return load(&shell, output, sizeof(output), "Subfixture", primary, secondary);
}

static void unlink_char(CHAR_DATA *ch)
{
    CHAR_DATA **p;
    for (p = &char_list; *p && *p != ch; p = &(*p)->next) ;
    assert(*p == ch);
    *p = ch->next;
    if (ch->in_room)
    {
        for (p = &ch->in_room->people; *p && *p != ch; p = &(*p)->next_in_room) ;
        assert(*p == ch);
        *p = ch->next_in_room;
    }
}

static void release(CHAR_DATA *ch)
{
    while (ch->carrying) extract_obj(ch->carrying);
    while (room.contents) extract_obj(room.contents);
    unlink_char(ch);
    ch->next = ch->next_in_room = NULL;
    if (ch->desc) ch->desc->character = NULL;
    ch->desc = NULL;
    ch->in_room = NULL;
    free_char(ch);
}

static void run(CHAR_DATA *ch, const char *line)
{
    char buf[256];
    DESCRIPTOR_DATA *d = ch->desc;
    snprintf(buf, sizeof(buf), "%s", line);
    d->outtop = 0;
    d->outbuf[0] = '\0';
    interpret(ch, buf);
    d->outbuf[d->outtop < d->outsize ? d->outtop : 0] = '\0';
}


#define REC(ch) ((ch)->pcdata->hybrid)

static void cleanup_files(void)
{
    unlink("../player/Subfixture");
    unlink("../backup/Subfixture");
}

/* A secondary Vampire (Tzimisce) with Auspex at a rank. */
static void vamp_auspex(CHAR_DATA *ch, long rank)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    if (!s->secondary_build) assert(hybrid_secondary_build_choose(s, 8));
    s->secondary_progression.full_branch = DISC_AUSPEX;
    s->secondary_powers[DISC_AUSPEX] = rank;
    assert(hybrid_state_valid(s) && hybrid_live_secondary(ch));
}

/* A secondary Werewolf with Wendigo as its selected tribe gift. */
static void wolf_wendigo(CHAR_DATA *ch, long rank)
{
    HYBRID_PROGRESSION *p = &ch->pcdata->hybrid.secondary_progression;
    p->full_branch = HYBRID_TRAIN_TRIBE;
    p->selected_gifts[2] = TRIBE_WENDIGOS;
    p->tribes[TRIBE_WENDIGOS] = rank;
    assert(hybrid_state_valid(&ch->pcdata->hybrid) && hybrid_live_secondary(ch));
}

static void nightstalker(void)
{
    /* Native Nightstalker heighten: Sora 4 and 60 Ki. */
    CHAR_DATA *ch = fresh(CLASS_NINJA, CLASS_NONE);
    ch->pcdata->cland[0] = NINJA_BUILD_NIGHTSTALKER;
    assert(IS_NIGHTSTALKER(ch));
    ch->pcdata->ninja[NINJA_SORA] = 4;
    ch->pcdata->ninja[NINJA_KI] = 30;
    run(ch, "heighten");
    assert(strstr(output, "60 Ki") && !IS_SET(ch->act, PLR_HOLYLIGHT));
    ch->pcdata->ninja[NINJA_KI] = 100;
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT) && ch->pcdata->ninja[NINJA_KI] == 40);
    release(ch);

    /* A secondary Vampire's Auspex 1 supplies the toggle free: no Ki spent,
     * even without Sora 4 or 60 Ki. */
    ch = fresh(CLASS_NINJA, CLASS_VAMPIRE);
    ch->pcdata->cland[0] = NINJA_BUILD_NIGHTSTALKER;
    ch->pcdata->ninja[NINJA_KI] = 10;
    vamp_auspex(ch, 1);
    assert(IS_NIGHTSTALKER(ch));
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT) && ch->pcdata->ninja[NINJA_KI] == 10);
    run(ch, "heighten");                              /* dismissal stays free */
    assert(!IS_SET(ch->act, PLR_HOLYLIGHT) && ch->pcdata->ninja[NINJA_KI] == 10);

    /* Michi stays refused; the secondary's frenzy is never cleared as Michi. */
    run(ch, "michi");
    assert(strstr(output, "Nightstalkers cannot"));
    release(ch);
    cleanup_files();
    checks += 9;
}

static void gargoyle(void)
{
    /* A Gargoyle statue with a secondary Werewolf: the involuntary shift
     * waits rather than breaking the statue. */
    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_WEREWOLF);
    ch->pcdata->cland[0] = VAMPIRE_BUILD_GARGOYLE;
    ch->pcdata->powers[DISC_THAUMATURGY] = 3;
    SET_BIT(ch->polyaff, POLY_GARGOYLE_STATUE);
    assert(IS_GARGOYLE(ch) && gargoyle_statue(ch));
    ch->pcdata->hybrid.secondary_rage = 150;
    do_werewolf(ch, "");
    assert(!IS_SET(ch->act, PLR_WOLFMAN) && gargoyle_statue(ch));
    REMOVE_BIT(ch->polyaff, POLY_GARGOYLE_STATUE);
    do_werewolf(ch, "");
    assert(IS_SET(ch->act, PLR_WOLFMAN));
    do_unwerewolf(ch, "");
    release(ch);

    /* Camouflage: Skin of the Chameleon when trained; otherwise a secondary
     * Werewolf's Wendigo 1; with neither, the Gargoyle's own requirement. */
    ch = fresh(CLASS_VAMPIRE, CLASS_WEREWOLF);
    ch->pcdata->cland[0] = VAMPIRE_BUILD_GARGOYLE;
    ch->pcdata->powers[DISC_THAUMATURGY] = -1;
    run(ch, "camouflage");
    assert(strstr(output, "Visceratika 1") && !IS_AFFECTED(ch, AFF_HIDE));
    wolf_wendigo(ch, 1);
    ch->wait = 0;
    run(ch, "camouflage");
    assert(strstr(output, "Camouflage yourself") && IS_AFFECTED(ch, AFF_HIDE));
    REMOVE_BIT(ch->affected_by, AFF_HIDE);
    ch->pcdata->powers[DISC_THAUMATURGY] = 1;
    ch->wait = 0;
    run(ch, "camouflage");
    assert(strstr(output, "Skin of the Chameleon") && IS_AFFECTED(ch, AFF_HIDE));
    release(ch);

    /* A secondary Vampire is never a Gargoyle and has no stone form. */
    ch = fresh(CLASS_MONK, CLASS_VAMPIRE);
    vamp_auspex(ch, 1);
    ch->pcdata->cland[0] = VAMPIRE_BUILD_GARGOYLE;   /* foreign slot: ignored */
    assert(!IS_GARGOYLE(ch));
    run(ch, "stoneform on");
    assert(!IS_SET(ch->polyaff, POLY_GARGOYLE_STATUE));
    run(ch, "selfbrid vampire");
    assert(!strstr(output, "gargoyle") && !strstr(output, "visceratika"));
    release(ch);
    cleanup_files();
    checks += 10;
}

int main(void)
{
    char cwd[4096], root[] = "/tmp/anathema-subclasses-XXXXXX";
    assert(getcwd(cwd, sizeof(cwd)) && mkdtemp(root) && !chdir(root));
    assert(!mkdir("player", 0700) && !mkdir("backup", 0700) &&
           !mkdir("run", 0700) && !chdir("run"));
    string_space = malloc(4 * 1024 * 1024);
    assert(string_space);
    top_string = string_space;
    current_time = 123456;
    init_mm();
    fpReserve = fopen(NULL_FILE, "r");
    assert(fpReserve);
    room.vnum = 900; room.area = &area; room.name = "Subclass fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    nightstalker();
    gargoyle();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Subclasses with hybrids: %u checks passed (Nightstalker heighten "
           "Ki only on its own route, Michi refused; Gargoyle statue holds "
           "against a secondary Werewolf shift, camouflage routes, no "
           "secondary Gargoyle).\n", checks);
    return 0;
}
