/* Secondary Elementalist completion: ranks, focus and attunement in the
 * hybrid record (never the original's pcdata->powers[]); every element's
 * powers; Phoenix Form never stacking with another form; active-effect
 * passives; Quick Chant; channel; gear; the selfbrid element trainer. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/passives.h"
#include "classes/hybrid/training.h"
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA bracer_index;
static MOB_INDEX_DATA dummy_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentelemfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Elemfixture");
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

/* Secondary element ranks, focus and attunement live in the record only. */
static void elements(CHAR_DATA *ch, long focus, long choice, const long rank[9])
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    s->secondary_progression.full_branch = focus;
    s->secondary_powers[ELEM_CHOICE] = choice;
    for (long e = ELEM_FIRE; e <= ELEM_INFIN; ++e) s->secondary_powers[e] = rank[e];
    assert(hybrid_state_valid(s) && hybrid_secondary_ranks_valid(s));
}
/* Attuned: the focus at 10, its opposite at 3, every other element at 4. */
static void attuned(CHAR_DATA *ch, long focus, long opposite)
{
    long r[9] = {0, 4, 4, 4, 4, 4, 4, 4, 4};
    r[focus] = 10; r[opposite] = 3;
    elements(ch, focus, focus, r);
}
#define SEC(ch) ((ch)->pcdata->hybrid.secondary_powers)

static CHAR_DATA *mob(ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    char_to_room(m, where);
    return m;
}

static void training(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
    run(ch, "selfbrid element");
    assert(strstr(output, "full element: not selected"));
    run(ch, "selfbrid element fire gain");
    assert(strstr(output, "Choose and confirm"));
    run(ch, "selfbrid element focus fire confirm");
    long primal = ch->primal;
    run(ch, "selfbrid element fire gain");
    assert(strstr(output, "lesson completed"));
    assert(SEC(ch)[ELEM_FIRE] == 1 && ch->primal == primal - 10);
    assert(ch->pcdata->powers[ELEM_FIRE] == 0);
    run(ch, "selfbrid element attune confirm");
    assert(SEC(ch)[ELEM_CHOICE] == 0);      /* every element must be at cap */
    long r[9] = {0, 8, 4, 4, 4, 4, 4, 4, 4};
    elements(ch, ELEM_FIRE, 0, r);
    run(ch, "selfbrid element attune confirm");
    assert(SEC(ch)[ELEM_CHOICE] == ELEM_FIRE && SEC(ch)[ELEM_FIRE] == 10 &&
           SEC(ch)[ELEM_WATER] == 3);
    run(ch, "selfbrid element earth gain");
    assert(SEC(ch)[ELEM_EARTH] == 4 && strstr(output, "Nothing changed"));
    release(ch);
    unlink("../player/Elemfixture");
    unlink("../backup/Elemfixture");
    checks += 8;
}

static void fire_powers(void)
{
    /* A Vampire original's powers[] are its disciplines, never elements. */
    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_ELEM);
    ch->pcdata->powers[ELEM_FIRE] = 10;
    CHAR_DATA *dummy = mob(&room);
    long mana = ch->mana;
    run(ch, "flarearrow dummy");
    assert(ch->mana == mana && strstr(output, "Fire"));
    run(ch, "phoenixform");
    assert(!IS_POLYAFF(ch, POLY_PHOENIXFORM));
    assert(class_weapon_damage(ch, 1000) == 1000);
    extract_char(dummy, TRUE);
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
    attuned(ch, ELEM_FIRE, ELEM_WATER);
    dummy = mob(&room);
    dummy->hit = dummy->max_hit = 1000000000;
    mana = ch->mana;
    run(ch, "flarearrow dummy");
    assert(ch->mana == mana - 600);
    stop_fighting(ch, TRUE);
    extract_char(dummy, TRUE);
    /* Flame Aura: Fire x0.3 weapon damage, the larger of any two multipliers. */
    assert(class_weapon_damage(ch, 1000) == 3000);
    run(ch, "fireblade");
    assert(IS_ITEMAFF(ch, ITEMA_FLAMING));
    run(ch, "fireblade");
    assert(!IS_ITEMAFF(ch, ITEMA_FLAMING));
    run(ch, "phoenixform");
    assert(IS_POLYAFF(ch, POLY_PHOENIXFORM) && IS_AFFECTED(ch, AFF_POLYMORPH));
    run(ch, "phoenixform");
    assert(!IS_POLYAFF(ch, POLY_PHOENIXFORM) && !IS_AFFECTED(ch, AFF_POLYMORPH));
    release(ch);
    checks += 11;
}

static void forms_never_stack(void)
{
    /* Monk original's Chimera and a secondary's Phoenix, either order. */
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_ELEM);
    ch->pcdata->monk[MONK_TECH] = 8;
    attuned(ch, ELEM_FIRE, ELEM_WATER);
    run(ch, "chimera");
    assert(IS_POLYAFF(ch, POLY_CHIMERA));
    run(ch, "phoenixform");
    assert(strstr(output, "Not while polymorphed") && !IS_POLYAFF(ch, POLY_PHOENIXFORM));
    run(ch, "chimera");
    assert(!IS_POLYAFF(ch, POLY_CHIMERA));
    run(ch, "phoenixform");
    assert(IS_POLYAFF(ch, POLY_PHOENIXFORM));
    run(ch, "chimera");
    assert(strstr(output, "Not while polymorphed") && !IS_POLYAFF(ch, POLY_CHIMERA));
    release(ch);

    /* The Werewolf rage shift ends Phoenix Form first. */
    ch = fresh(CLASS_WEREWOLF, CLASS_ELEM);
    ch->pcdata->rank = 2;
    attuned(ch, ELEM_FIRE, ELEM_WATER);
    run(ch, "phoenixform");
    assert(IS_POLYAFF(ch, POLY_PHOENIXFORM));
    ch->pcdata->wolf = 100;
    do_werewolf(ch, "");
    assert(!IS_POLYAFF(ch, POLY_PHOENIXFORM) && IS_SET(ch->act, PLR_WOLFMAN));
    release(ch);
    checks += 8;
}

static void water_wind_powers(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
    attuned(ch, ELEM_WATER, ELEM_FIRE);
    long avoid = hybrid_secondary_passive(ch, HYBRID_PASSIVE_AVOID, 0);
    run(ch, "aquabarrier");
    assert(IS_ITEMAFF(ch, ITEMA_AQUABARRIER));
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_AVOID, 0) == avoid + 10);

    /* Water Travel to a distant target. */
    static ROOM_INDEX_DATA far;
    far.vnum = 921; far.area = &area; far.name = "Far fixture";
    far.description = ""; far.light = 1;
    room_index_hash[921 % MAX_KEY_HASH] = &far;
    CHAR_DATA *target = mob(&far);
    run(ch, "watertravel dummy");
    assert(ch->in_room == &far);
    char_from_room(ch);
    char_to_room(ch, &room);
    extract_char(target, TRUE);

    /* Wind Wings toggles the raw flight bit, whatever item affects say. */
    SET_BIT(ch->itemaffect, AFF_FLYING);
    run(ch, "windwings");
    assert(IS_SET(ch->affected_by, AFF_FLYING));
    run(ch, "windwings");
    assert(!IS_SET(ch->affected_by, AFF_FLYING));
    REMOVE_BIT(ch->itemaffect, AFF_FLYING);
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    run(ch, "windwings");
    assert(strstr(output, "Huh?"));
    run(ch, "aquabarrier");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 8;
}

static void sun_and_sight(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
    attuned(ch, ELEM_SUN, ELEM_MOON);
    long dr = char_damroll(ch);
    long brk = hybrid_secondary_passive(ch, HYBRID_PASSIVE_BREAK, 0);
    run(ch, "holyaura");
    assert(IS_ITEMAFF(ch, ITEMA_AURA));
    assert(char_damroll(ch) == dr + 250);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_BREAK, 0) == brk + 10);
    long soak = hybrid_secondary_passive(ch, HYBRID_PASSIVE_SOAK, 0);
    run(ch, "solarlight");
    assert(IS_ITEMAFF(ch, ITEMA_SUNSHIELD));
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_SOAK, 0) == soak + 100);
    run(ch, "cloakofsight");
    assert(IS_MORE(ch, MORE_SHIELDED));
    run(ch, "farsight");
    assert(!strstr(output, "Huh?") && !strstr(output, "not learned"));
    run(ch, "spiritspeak hello");
    assert(!strstr(output, "aren't on that channel"));
    release(ch);

    /* An original's own Sun Shield flag grants nothing without Sun 10. */
    ch = fresh(CLASS_WEREWOLF, CLASS_ELEM);
    SET_BIT(ch->itemaffect, ITEMA_SUNSHIELD | ITEMA_AURA);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_SOAK, 0) == 0);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_DAMROLL, 0) == 0);
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
    attuned(ch, ELEM_INFIN, ELEM_TIME);
    run(ch, "infinitesight");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    run(ch, "spiritspeak hello");
    assert(strstr(output, "aren't on that channel"));
    run(ch, "holyaura");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 14;
}

static void quick_chant(void)
{
    long sn = skill_lookup("armor");
    assert(sn >= 0);
    long waits[2];
    for (int trained = 0; trained < 2; ++trained)
    {
        CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
        if (trained) attuned(ch, ELEM_TIME, ELEM_INFIN);
        ch->wait = 0;
        run(ch, "cast armor self");
        waits[trained] = ch->wait;
        release(ch);
    }
    assert(waits[0] > 0 && waits[1] == (long)(waits[0] * .7));
    checks += 1;
}

static void every_attack(void)
{
    /* Each remaining power passes its gate and rank check on the record. */
    static const struct { const char *cmd; long element, opposite; } powers[] = {
        {"iciclestorm dummy", ELEM_WATER, ELEM_FIRE},
        {"watercontrol dummy", ELEM_WATER, ELEM_FIRE},
        {"windblades dummy", ELEM_WIND, ELEM_EARTH},
        {"atoningwinds dummy", ELEM_WIND, ELEM_EARTH},
        {"stoneblast", ELEM_EARTH, ELEM_WIND},
        {"localquake", ELEM_EARTH, ELEM_WIND},
        {"liquifyearth dummy", ELEM_EARTH, ELEM_WIND},
        {"solarflash dummy", ELEM_SUN, ELEM_MOON},
        {"sunbath self", ELEM_SUN, ELEM_MOON},
        {"mirageslice dummy", ELEM_MOON, ELEM_SUN},
        {"nightblade dummy", ELEM_MOON, ELEM_SUN},
        {"spiralmoon dummy", ELEM_MOON, ELEM_SUN},
        {"slow dummy", ELEM_TIME, ELEM_INFIN},
        {"ultimawave dummy", ELEM_INFIN, ELEM_TIME},
    };
    for (size_t i = 0; i < sizeof(powers) / sizeof(powers[0]); ++i)
    {
        CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
        run(ch, powers[i].cmd);
        assert(strstr(output, "Huh?"));        /* no Elementalist parent */
        release(ch);
        ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
        CHAR_DATA *dummy = mob(&room);
        dummy->hit = dummy->max_hit = 1000000000;
        ch->mana = 50000;
        run(ch, powers[i].cmd);
        assert(ch->mana == 50000 && !ch->fighting);   /* untrained record */
        attuned(ch, powers[i].element, powers[i].opposite);
        ch->wait = 0;
        ch->mana = ch->max_mana = 50000;
        set_fighting(ch, dummy);
        run(ch, powers[i].cmd);
        if (strstr(output, "Huh?") || ch->mana == 50000)
            fprintf(stderr, "%s: [%s]\n", powers[i].cmd, output);
        assert(!strstr(output, "Huh?") && ch->mana < 50000);
        stop_fighting(ch, TRUE);
        if (dummy->in_room) extract_char(dummy, TRUE);
        release(ch);
        checks += 3;
    }
}

static void gear(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_ELEM);
    long primal = ch->primal;
    run(ch, "elemarmor bracer");
    assert(ch->carrying && ch->carrying->pIndexData == &bracer_index);
    assert(IS_SET(ch->carrying->spectype, SITEM_ELEM) && ch->primal == primal - 100);
    equip_char(ch, ch->carrying, WEAR_WRIST_L);
    assert(ch->carrying->wear_loc == WEAR_WRIST_L);
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_NINJA);
    OBJ_DATA *bracer = create_object(&bracer_index, 50);
    obj_to_char(bracer, ch);
    equip_char(ch, bracer, WEAR_WRIST_L);
    assert(bracer->wear_loc == WEAR_NONE && strstr(output, "zapped"));
    release(ch);
    checks += 4;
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
    char cwd[4096], root[] = "/tmp/anathema-elem-powers-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = "Grove fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    bracer_index.vnum = 29620;            /* Elementalist relic range */
    bracer_index.item_type = ITEM_ARMOR;
    bracer_index.wear_flags = ITEM_TAKE | ITEM_WEAR_WRIST;
    bracer_index.name = perm("bracer"); bracer_index.short_descr = perm("a starsilver bracer");
    bracer_index.description = perm("A bracer lies here.");
    obj_index_hash[bracer_index.vnum % MAX_KEY_HASH] = &bracer_index;
    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    training();
    fire_powers();
    forms_never_stack();
    water_wind_powers();
    sun_and_sight();
    quick_chant();
    every_attack();
    gear();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Elementalist: %u checks passed (trainer and attunement, "
           "rank isolation from powers[], Flare Arrow, Flame Aura, Fire Blade, "
           "Phoenix Form, form exclusivity, Aqua Barrier, Water Travel, Wind "
           "Wings, Holy Aura, Solar Light, Cloak of Sight, Far Sight, Infinite "
           "Sight, channel, Quick Chant, gear).\n", checks);
    return 0;
}
