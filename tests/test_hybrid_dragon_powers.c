/* Secondary Dragon completion: colour, age, skills and points in the hybrid
 * record (never the original's vampgen, dragskills, dragcol or class points);
 * Dragon Form needing one bought age; every skill; form exclusivity. */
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
#include "classes/hybrid/passives.h"
extern void dp_gain(CHAR_DATA *ch, CHAR_DATA *victim);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA gear_index;
static MOB_INDEX_DATA dummy_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentdragonfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Dragonfixture");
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

/* The secondary's colour, age, skills and points live in the record only. */
static void dragon(CHAR_DATA *ch, long age, long skills, long dp)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    if (!s->secondary_build) assert(hybrid_secondary_build_choose(s, 202));
    s->secondary_generation = age;
    s->secondary_progression.dragon_skills = skills;
    s->secondary_classpoints[CP_CURRENT] = dp;
    s->secondary_classpoints[CP_TOTAL] = dp;
    assert(hybrid_state_valid(s) && hybrid_live_secondary(ch));
}
#define REC(ch) ((ch)->pcdata->hybrid)

static CHAR_DATA *mob(ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    char_to_room(m, where);
    return m;
}

static void cleanup_files(void)
{
    unlink("../player/Dragonfixture");
    unlink("../backup/Dragonfixture");
}

static void training(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_DRAGON);
    run(ch, "morph");
    assert(strstr(output, "Huh?"));               /* no colour yet: not live */
    run(ch, "selfbrid dragon");
    assert(strstr(output, "not chosen") && strstr(output, "Hatchling"));
    run(ch, "selfbrid dragon age learn");
    assert(strstr(output, "Choose your colour first"));
    run(ch, "selfbrid dragon color red confirm");
    assert(REC(ch).secondary_build == 202 &&
           REC(ch).secondary_progression.dragon_color == RED_MAGIC);
    assert(hybrid_power_parent(ch, CLASS_DRAGON) && ch->pcdata->dragcol == 0);
    run(ch, "morph");
    assert(strstr(output, "Grow one age first") && !IS_POLYAFF(ch, POLY_DRAGONFORM));
    REC(ch).secondary_classpoints[CP_CURRENT] = 10000;
    run(ch, "selfbrid dragon age learn");
    assert(REC(ch).secondary_generation == AGE_VYOUNG && ch->vampgen == 0);
    assert(REC(ch).secondary_classpoints[CP_CURRENT] == 7500);
    run(ch, "selfbrid dragon fangs learn");
    assert(hybrid_power_dragon(ch, DRAG_FANGS) && ch->pcdata->dragskills == 0);
    assert(REC(ch).secondary_classpoints[CP_CURRENT] == 6500);
    run(ch, "selfbrid dragon claws learn");
    assert(strstr(output, "not old enough") && !hybrid_power_dragon(ch, DRAG_CLAWS));
    release(ch);
    cleanup_files();
    checks += 14;
}

static void form_and_age(void)
{
    /* A Vampire original's vampgen is its generation, never a dragon age. */
    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_DRAGON);
    ch->vampgen = 4;
    dragon(ch, AGE_VYOUNG, DRAG_FANGS | DRAG_NIGHT, 0);
    run(ch, "morph");
    assert(IS_POLYAFF(ch, POLY_DRAGONFORM) && strstr(ch->morph, "Very Young Red Dragon"));
    assert(IS_VAMPAFF(ch, VAM_FANGS) && IS_VAMPAFF(ch, VAM_NIGHTSIGHT));
    assert(hybrid_dragon_form_bonus(ch) == 2);
    /* Hitroll/damroll +bonus x 50 in form, measured against the same body. */
    long hr = char_hitroll(ch), dr = char_damroll(ch);
    REMOVE_BIT(ch->polyaff, POLY_DRAGONFORM);
    long hr0 = char_hitroll(ch), dr0 = char_damroll(ch);
    SET_BIT(ch->polyaff, POLY_DRAGONFORM);
    assert(hr == hr0 + 100 && dr == dr0 + 100);
    /* Form scale: 13 - 11 = 2 for every bonus, by the record's age. */
    assert(class_weapon_damage(ch, 1000) == 1400);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_SOAK, 0) == 50);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_DAMCAP, 0) == 200);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_SPEED, 0) == -2);
    assert(ch->vampgen == 4);
    run(ch, "morph");
    assert(!IS_POLYAFF(ch, POLY_DRAGONFORM) && !IS_VAMPAFF(ch, VAM_FANGS));
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_SOAK, 0) == 0);
    release(ch);
    cleanup_files();

    /* An Old dragon's form resists by its own age: (7 - 5) x 10. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_DRAGON);
    dragon(ch, AGE_OLD, 0, 0);
    run(ch, "morph");
    assert(IS_POLYAFF(ch, POLY_DRAGONFORM) && ch->pcdata->atm == 20);
    assert(char_ac(ch) > 0);
    run(ch, "morph");
    assert(ch->pcdata->atm == 0);
    release(ch);
    cleanup_files();
    checks += 14;
}

static void form_powers(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_DRAGON);
    dragon(ch, AGE_MATURE, DRAG_CLAWS | DRAG_HORNS | DRAG_WINGS | DRAG_BREATH |
           DRAG_TAIL | DRAG_DUST, 0);
    CHAR_DATA *dummy = mob(&room);
    run(ch, "breath dummy");
    assert(strstr(output, "dragon form"));
    run(ch, "morph");
    /* Wings, horns and claws come out with the form, in the record. */
    assert(hybrid_dragon_out(ch, DRAG_WINGSOUT) && hybrid_dragon_out(ch, DRAG_HORNSOUT));
    assert(ch->pcdata->dragskills == 0 && IS_VAMPAFF(ch, VAM_CLAWS));
    assert(ch->style[0] == STYLE_NATURAL);
    run(ch, "horns");
    assert(!hybrid_dragon_out(ch, DRAG_HORNSOUT));
    run(ch, "horns");
    assert(hybrid_dragon_out(ch, DRAG_HORNSOUT));

    /* Gear: only artifacts can be worn in this form. */
    OBJ_DATA *g = create_object(&gear_index, 50);
    obj_to_char(g, ch);
    run(ch, "wear ring");
    assert(strstr(output, "cannot wear anything") && g->wear_loc == WEAR_NONE);

    dummy->hit = dummy->max_hit = 1000000000;
    ch->wait = 0;
    run(ch, "breath dummy");
    assert(ch->wait == 8);
    stop_fighting(ch, TRUE);
    ch->wait = 0;
    run(ch, "stail dummy");
    assert(ch->wait == 8);
    stop_fighting(ch, TRUE);
    ch->wait = 0;
    run(ch, "dust dummy");
    assert(IS_AFFECTED(dummy, AFF_BLIND) && ch->wait == 24);
    ch->wait = 0;

    /* Horns and wing buffets join the attack round. */
    int horns = 0, wings = 0;
    for (int round = 0; round < 80 && !(horns && wings); ++round)
    {
        dummy->hit = dummy->max_hit = 1000000000;
        dummy->position = POS_STANDING;
        shell.outtop = 0;
        multi_hit(ch, dummy);
        output[shell.outtop] = '\0';
        if (strstr(output, "horns")) horns = 1;
        if (strstr(output, "wing buffet")) wings = 1;
        stop_fighting(ch, TRUE);
        ch->wait = 0;
    }
    assert(horns && wings);
    extract_char(dummy, TRUE);

    /* A Werewolf rage shift would end the form; here: Chimera is refused. */
    run(ch, "morph");
    assert(!IS_POLYAFF(ch, POLY_DRAGONFORM) && !hybrid_dragon_out(ch, DRAG_WINGSOUT));
    assert(!IS_VAMPAFF(ch, VAM_CLAWS));
    release(ch);
    cleanup_files();

    ch = fresh(CLASS_WEREWOLF, CLASS_DRAGON);
    ch->pcdata->rank = 2;
    dragon(ch, AGE_VYOUNG, 0, 0);
    run(ch, "morph");
    assert(IS_POLYAFF(ch, POLY_DRAGONFORM));
    ch->pcdata->wolf = 100;
    do_werewolf(ch, "");
    assert(!IS_POLYAFF(ch, POLY_DRAGONFORM) && IS_SET(ch->act, PLR_WOLFMAN));
    release(ch);
    cleanup_files();

    ch = fresh(CLASS_MONK, CLASS_DRAGON);
    ch->pcdata->monk[MONK_TECH] = 8;
    dragon(ch, AGE_VYOUNG, 0, 0);
    run(ch, "chimera");
    assert(IS_POLYAFF(ch, POLY_CHIMERA));
    run(ch, "morph");
    assert(!IS_POLYAFF(ch, POLY_DRAGONFORM));
    run(ch, "chimera");
    run(ch, "morph");
    assert(IS_POLYAFF(ch, POLY_DRAGONFORM));
    run(ch, "chimera");
    assert(!IS_POLYAFF(ch, POLY_CHIMERA));
    run(ch, "morph");
    assert(!IS_POLYAFF(ch, POLY_DRAGONFORM));
    /* Any other body bit, even without the polymorph flag, blocks the form. */
    SET_BIT(ch->polyaff, POLY_ZULO);
    run(ch, "morph");
    assert(strstr(output, "cannot change") && !IS_POLYAFF(ch, POLY_DRAGONFORM));
    REMOVE_BIT(ch->polyaff, POLY_ZULO);
    release(ch);
    cleanup_files();
    checks += 23;
}

static void senses_and_points(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_DRAGON);
    dragon(ch, AGE_ANCIENT, DRAG_TRUESIGHT | DRAG_SCRY | DRAG_READAURA |
           DRAG_SHIELD | DRAG_NIGHT, 300);
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    run(ch, "shield");
    assert(IS_MORE(ch, MORE_SHIELDED));
    run(ch, "nightsight");
    assert(IS_VAMPAFF(ch, VAM_NIGHTSIGHT));
    CHAR_DATA *dummy = mob(&room);
    run(ch, "readaura dummy");
    assert(!strstr(output, "Huh?") && !strstr(output, "ability"));
    extract_char(dummy, TRUE);
    run(ch, "telepathy hello");
    assert(!strstr(output, "aren't on that channel"));
    run(ch, "score");
    assert(strstr(output, "You currently have 300 dragon points"));
    release(ch);

    /* Kills fill a Drow original's points and its secondary Dragon's pool. */
    ch = fresh(CLASS_DROW, CLASS_DRAGON);
    dragon(ch, AGE_VYOUNG, 0, 0);
    exp_info.bit = 0;
    exp_info.exp = 100;
    CHAR_DATA *rat = mob(&room);
    rat->level = 40;
    dp_gain(ch, rat);
    assert(ch->pcdata->classpoints[CP_CURRENT] == 40);
    assert(REC(ch).secondary_classpoints[CP_CURRENT] == 40);
    extract_char(rat, TRUE);
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    run(ch, "telepathy hello");
    assert(strstr(output, "aren't on that channel"));
    run(ch, "morph");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 10;
}

static void dragon_magic(void)
{
    long waits[2];
    for (int trained = 0; trained < 2; ++trained)
    {
        CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_DRAGON);
        dragon(ch, AGE_OLD, trained ? DRAG_MAGIC : 0, 0);
        ch->wait = 0;
        run(ch, "cast armor self");
        waits[trained] = ch->wait;
        release(ch);
    }
    assert(waits[0] > 0 && waits[1] == (long)(waits[0] * .7));
    checks += 1;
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
    char cwd[4096], root[] = "/tmp/anathema-dragon-powers-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = "Lair fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    gear_index.vnum = 30995;
    gear_index.item_type = ITEM_ARMOR;
    gear_index.wear_flags = ITEM_TAKE | ITEM_WEAR_FINGER;
    gear_index.name = perm("ring"); gear_index.short_descr = perm("a ring");
    gear_index.description = perm("A ring lies here.");
    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    training();
    form_and_age();
    form_powers();
    senses_and_points();
    dragon_magic();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Dragon: %u checks passed (colour, age and skill lessons, "
           "form needing a bought age, age isolation from vampgen, form scale, "
           "resistance, fangs/nightsight/claws/wings/horns, gear limit, breath, "
           "tail, dust, horn and wing attacks, rage shift, form exclusivity, "
           "truesight, shield, nightsight, readaura, telepathy, score, kill "
           "points, Dragon Magic).\n", checks);
    return 0;
}
