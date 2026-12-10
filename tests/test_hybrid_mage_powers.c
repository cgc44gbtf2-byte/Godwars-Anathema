/* Secondary Mage completion: tradition, spheres, Arete, quintessence and
 * paradox in the hybrid record (never the original's spheres[], arete, quint
 * or paradox); every sphere's powers; senses; the selfbrid mage trainer. */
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
#include "classes/hybrid/training.h"
extern void mobile_update(void);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static MOB_INDEX_DATA dummy_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentmagefixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Magefixture");
    ch->desc = &shell;
    shell.connected = CON_PLAYING;
    shell.outbuf = output;
    shell.outsize = sizeof(output);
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

static void release(CHAR_DATA *ch)
{
    while (ch->carrying) extract_obj(ch->carrying);
    while (room.contents) extract_obj(room.contents);
    assert(char_list == ch && room.people == ch);
    char_list = ch->next;
    room.people = ch->next_in_room;
    ch->next = ch->next_in_room = NULL;
    ch->desc = NULL;
    ch->in_room = NULL;
    free_char(ch);
    shell.character = NULL;
}

static void run(CHAR_DATA *ch, const char *line)
{
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", line);
    shell.outtop = 0;
    output[0] = '\0';
    interpret(ch, buf);
    output[shell.outtop < (int)sizeof(output) ? shell.outtop : 0] = '\0';
}

/* A Hermetic secondary with one sphere in full: tradition, affinity and
 * focus on that sphere (cap 5), every other sphere at 2. */
static void mage(CHAR_DATA *ch, long full, long rank, long arete)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    if (!s->secondary_build) assert(hybrid_secondary_build_choose(s, 106));
    /* Hermes brings Forces as its affinity; any other full sphere fills slot 1. */
    s->secondary_branches[1] = full == s->secondary_branches[0] ? -1 : full;
    s->secondary_progression.full_branch = full;
    for (int i = 0; i < 9; ++i) s->secondary_progression.spheres[i] = i == full ? rank : 2;
    s->secondary_progression.arete = arete;
    s->secondary_progression.quint[BODY] = 100;
    assert(hybrid_state_valid(s) && hybrid_secondary_ranks_valid(s) &&
           hybrid_live_secondary(ch));
}
#define REC(ch) ((ch)->pcdata->hybrid.secondary_progression)

static CHAR_DATA *mob(ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    char_to_room(m, where);
    return m;
}

static void cleanup_files(void)
{
    unlink("../player/Magefixture");
    unlink("../backup/Magefixture");
}

static int refused(void)
{
    return strstr(output, "nowledge") || strstr(output, "knoweldge") ||
           strstr(output, "You need") || strstr(output, "Huh?");
}

static void training(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_MAGE);
    run(ch, "rift dummy");
    assert(strstr(output, "Huh?"));                 /* no tradition: not live */
    run(ch, "selfbrid mage");
    assert(strstr(output, "tradition not chosen") && strstr(output, "Arete 1"));
    run(ch, "selfbrid mage tradition hermes confirm");
    assert(ch->pcdata->hybrid.secondary_build == 106);
    assert(hybrid_power_parent(ch, CLASS_MAGE) && ch->arete == 0);
    run(ch, "selfbrid mage forces gain");
    assert(strstr(output, "Choose and confirm a full sphere"));
    run(ch, "selfbrid mage focus forces confirm");
    assert(REC(ch).full_branch == SPHERE_FORCES);
    long primal = ch->primal;
    run(ch, "selfbrid mage forces gain");
    assert(strstr(output, "lesson completed"));
    assert(REC(ch).spheres[SPHERE_FORCES] == 1);
    assert(ch->primal < primal && ch->spheres[MFOR] == 0);
    long exp = ch->exp = 10000000;
    run(ch, "selfbrid mage arete learn");
    assert(REC(ch).arete == 2 && ch->exp == exp - 1000000 && ch->arete == 0);
    release(ch);
    cleanup_files();
    checks += 9;
}

static void every_power(void)
{
    static const struct { const char *cmd; long sphere, rank; } powers[] = {
        {"rift dummy", SPHERE_CORRESPONDENCE, 4},
        {"beginnersluck", SPHERE_ENTROPY, 2},
        {"brittlebones dummy", SPHERE_ENTROPY, 3},
        {"mutateephemera dummy", SPHERE_ENTROPY, 5},
        {"mageinvis", SPHERE_MIND, 5},
        {"spiritsense", SPHERE_SPIRIT, 1},
        {"stepsideways", SPHERE_SPIRIT, 3},
        {"heartsblood", SPHERE_PRIME, 1},
        {"holysmote", SPHERE_PRIME, 2},
        {"ward 10", SPHERE_PRIME, 5},
        {"mageheal", SPHERE_LIFE, 2},
        {"betterbody", SPHERE_LIFE, 3},
        {"friction dummy", SPHERE_FORCES, 3},
        {"electricalchaos dummy", SPHERE_FORCES, 2},
        {"contingency", SPHERE_TIME, 3},
    };
    for (size_t i = 0; i < sizeof(powers) / sizeof(powers[0]); ++i)
    {
        CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
        run(ch, powers[i].cmd);
        assert(strstr(output, "Huh?"));               /* no Mage parent */
        release(ch);
        ch = fresh(CLASS_HIGHLANDER, CLASS_MAGE);
        ch->spheres[powers[i].sphere] = 5;            /* decoy: not the record's */
        mage(ch, powers[i].sphere, 0, 3);
        CHAR_DATA *dummy = mob(&room);
        dummy->hit = dummy->max_hit = 1000000000;
        ch->mana = ch->max_mana = 100000;
        run(ch, powers[i].cmd);
        if (!refused()) fprintf(stderr, "untrained %s: [%s]\n", powers[i].cmd, output);
        assert(refused());
        mage(ch, powers[i].sphere, powers[i].rank, 3);
        ch->wait = 0;
        run(ch, powers[i].cmd);
        if (refused()) fprintf(stderr, "trained %s: [%s]\n", powers[i].cmd, output);
        assert(!refused());
        stop_fighting(ch, TRUE);
        for (CHAR_DATA *w = char_list, *next; w; w = next)
        {
            next = w->next;
            if (IS_NPC(w)) extract_char(w, TRUE);
        }
        if (ch->in_room != &room) { char_from_room(ch); char_to_room(ch, &room); }
        release(ch);
        cleanup_files();
        checks += 3;
    }
}

static void resources_and_senses(void)
{
    /* Quintessence, paradox and Arete are the record's own. */
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_MAGE);
    mage(ch, SPHERE_PRIME, 1, 3);
    ch->quint[BODY] = 7; ch->paradox = 9; ch->arete = 4;   /* decoys */
    run(ch, "heartsblood");
    assert(IS_XTRA(ch, XTRA_HEARTS_BLOOD));
    run(ch, "score");
    assert(strstr(output, "Arete: 3") && strstr(output, "point of quintessence stored"));
    /* The tick refills the record's quintessence up to its Arete. */
    REC(ch).quint[BODY] = 0;
    for (int i = 0; i < 40; ++i) mobile_update();
    assert(REC(ch).quint[BODY] == 3 && ch->quint[BODY] == 7);
    assert(ch->paradox == 9 && ch->arete == 4);
    release(ch);

    /* Mind 1 heighten is free; Mind 2 scry and Life 1 readaura cost the
     * native Mage's 500 mana; Forces 1 nightsight; Mind 3 shield. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_MAGE);
    mage(ch, SPHERE_MIND, 3, 3);
    REC(ch).spheres[SPHERE_FORCES] = 1;
    REC(ch).spheres[SPHERE_LIFE] = 1;
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    run(ch, "nightsight");
    assert(IS_VAMPAFF(ch, VAM_NIGHTSIGHT));
    run(ch, "shield");
    assert(IS_MORE(ch, MORE_SHIELDED));
    CHAR_DATA *dummy = mob(&room);
    ch->mana = 1000;
    run(ch, "readaura dummy");
    assert(ch->mana == 500 && !strstr(output, "Huh?"));
    run(ch, "scry dummy");
    assert(ch->mana == 0 && !strstr(output, "Huh?"));
    run(ch, "scry dummy");
    assert(strstr(output, "not have enough mana"));
    extract_char(dummy, TRUE);
    run(ch, "magetalk hello");
    assert(!strstr(output, "aren't on that channel"));
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    run(ch, "magetalk hello");
    assert(strstr(output, "aren't on that channel"));
    release(ch);
    checks += 14;
}

static void entropy_damage(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_MAGE);
    mage(ch, SPHERE_ENTROPY, 0, 3);
    assert(class_weapon_damage(ch, 1000) == 1000);
    mage(ch, SPHERE_ENTROPY, 1, 3);
    assert(class_weapon_damage(ch, 1000) == 2000);
    release(ch);
    checks += 2;
}

/* Prototype strings live in string_space, as boot-loaded ones do, so mobs
 * and objects that share them never free them. */
static char *perm(const char *text)
{
    char *copy = top_string;
    strcpy(copy, text);
    top_string += strlen(text) + 1;
    return copy;
}

int main(void)
{
    char cwd[4096], root[] = "/tmp/anathema-mage-powers-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = "Chantry fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    training();
    every_power();
    resources_and_senses();
    entropy_damage();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Mage: %u checks passed (tradition, focus, sphere and "
           "Arete lessons, record spheres over native decoys, every sphere's "
           "powers, own quintessence/paradox/Arete and tick, heighten, "
           "nightsight, shield, paid scry and readaura, channel, Entropy "
           "damage).\n", checks);
    return 0;
}
