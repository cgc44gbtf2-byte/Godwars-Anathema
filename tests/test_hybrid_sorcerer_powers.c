/* Secondary Sorcerer completion: the Sorcerer command/spell tier, its
 * conversion setup, an apprenticeship counted on the hybrid's own colors,
 * casting speed (never compounded), mana regeneration, Sorctalk and Umbra. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/conversion.h"
#include "classes/sorcerer/components.h"
extern void regen(CHAR_DATA *ch);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentsorcfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Sorcfixture");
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
}

/* Secondary color ranks: the focus color reaches 5, the others 3. */
static void colors(CHAR_DATA *ch, long focus, long rank)
{
    HYBRID_PROGRESSION *p = &ch->pcdata->hybrid.secondary_progression;
    p->full_branch = focus;
    for (int i = 0; i < 6; ++i) p->colors[i] = 0;
    p->colors[focus] = rank;
    assert(hybrid_state_valid(&ch->pcdata->hybrid));
}

static void tier_and_delevel(void)
{
    /* Sorcerer-tier commands need level LEV_SOR, which conversion grants. */
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_SORCERER);
    ch->level = LEV_AWA;
    run(ch, "sorccreate pen");
    assert(strstr(output, "Huh?"));
    do_delevel(ch, "");                    /* staff command, acts on self */
    assert(ch->level == LEV_SOR);
    long primal = ch->primal;
    run(ch, "sorccreate");
    assert(!strstr(output, "Huh?"));
    assert(ch->primal == primal);
    /* Every Sorcerer-tier command now reaches its handler. */
    const char *tier[] = { "chant", "vision", "enchant", "learn", "recipe", "apprentice" };
    for (size_t i = 0; i < sizeof tier / sizeof *tier; ++i)
    {
        run(ch, tier[i]);
        if (strstr(output, "Huh?")) { fprintf(stderr, "%s refused\n", tier[i]); assert(0); }
    }
    release(ch);

    ch = fresh(CLASS_MONK, CLASS_NINJA);
    ch->level = LEV_SOR;
    do_delevel(ch, "");                    /* staff command, acts on self */
    assert(ch->level == LEV_AWA);
    release(ch);

    /* The setup the conversion commit applies. */
    ch = fresh(CLASS_MONK, CLASS_NONE);
    ch->level = LEV_AWA;
    ch->pcdata->apprentice[3] = 1;          /* reward already paid once */
    hybrid_conversion_native_setup(ch, CLASS_SORCERER);
    assert(ch->level == LEV_SOR);
    assert(ch->pcdata->apprentice[0] == APP_APPRENTICE);
    assert(ch->pcdata->apprentice[1] == 0 && ch->pcdata->apprentice[3] == 1);
    ch->level = LEV_AWA;
    ch->pcdata->apprentice[0] = APP_NONE;
    hybrid_conversion_native_setup(ch, CLASS_HIGHLANDER);
    assert(ch->level == LEV_AWA && ch->pcdata->apprentice[0] == APP_NONE);
    release(ch);
    checks += 10;
}

static void apprenticeship(void)
{
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_SORCERER);
    ch->level = LEV_SOR;
    ch->pcdata->apprentice[0] = APP_APPRENTICE;
    ch->pcdata->apprentice[1] = 5;
    ch->pcdata->components[SORC_RUNE] = 7;      /* three runes */
    ch->pcdata->components[SORC_GLYPH] = 1;
    ch->pcdata->components[SORC_SIGIL] = 1;
    ch->pcdata->colors[0] = 5;                  /* foreign native field: ignored */
    colors(ch, 0, 2);
    run(ch, "apprentice graduate");
    assert(strstr(output, "do not meet") && ch->pcdata->apprentice[0] == APP_APPRENTICE);
    run(ch, "apprentice teach nobody");
    assert(strstr(output, "Only a graduated Sorcerer can teach"));

    colors(ch, 0, 3);
    long primal = ch->primal;
    run(ch, "apprentice graduate");
    assert(strstr(output, "graduated as a full Sorcerer"));
    assert(ch->pcdata->apprentice[0] == APP_GRADUATED && ch->primal > primal);
    release(ch);
    checks += 5;
}

static void casting_and_regen(void)
{
    long sn = skill_lookup("armor");
    assert(sn >= 0);
    long color = skill_table[sn].target;
    assert(color >= 0 && color < 6);
    long waits[2];
    for (int trained = 0; trained < 2; ++trained)
    {
        CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_SORCERER);
        ch->level = LEV_SOR;
        colors(ch, color, trained ? 5 : 0);
        ch->wait = 0;
        run(ch, "cast armor self");
        waits[trained] = ch->wait;
        release(ch);
    }
    assert(waits[0] > 0 && waits[1] == waits[0] - waits[0] / 2);

    long gain[2];
    const long second[2] = { CLASS_NINJA, CLASS_SORCERER };
    for (int i = 0; i < 2; ++i)
    {
        CHAR_DATA *ch = fresh(CLASS_MONK, second[i]);
        ch->mana = 1000;
        ch->max_mana = 100000;
        ch->hit = ch->max_hit;
        ch->position = POS_RESTING;
        ch->fight_timer = 0;
        regen(ch);
        gain[i] = ch->mana - 1000;
        release(ch);
    }
    assert(gain[0] > 0 && gain[1] > gain[0]);
    checks += 3;
}

static void channel_and_umbra(void)
{
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_SORCERER);
    run(ch, "sorctalk hello");
    assert(!strstr(output, "aren't on that channel"));
    run(ch, "umbra");
    assert(!strstr(output, "only transfer to the Umbra at Temple"));
    release(ch);
    ch = fresh(CLASS_MONK, CLASS_NINJA);
    run(ch, "sorctalk hello");
    assert(strstr(output, "aren't on that channel"));
    run(ch, "umbra");
    assert(strstr(output, "only transfer to the Umbra at Temple"));
    release(ch);
    checks += 4;
}

int main(void)
{
    char cwd[4096], root[] = "/tmp/anathema-sorcerer-powers-XXXXXX";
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
    room.vnum = 900;
    room.area = &area;
    room.name = "Sanctum fixture";
    room.description = "";
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    tier_and_delevel();
    apprenticeship();
    casting_and_regen();
    channel_and_umbra();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Sorcerer: %u checks passed (Sorcerer tier, delevel, "
           "conversion setup, apprenticeship, casting speed, mana regen, "
           "Sorctalk, Umbra).\n", checks);
    return 0;
}
