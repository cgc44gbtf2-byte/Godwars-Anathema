/* Regressions for the December 2026 bug sweep: room action triggers,
 * Mage shatterwall, 'asave zone', Builder finger output and pload.
 * Only synthetic players, rooms and areas in a temporary runtime are used.
 */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <crypt.h>
#include "merc.h"

extern char *string_space, *top_string;
extern void init_mm(void);
extern void mobile_update(void);
extern void nanny(DESCRIPTOR_DATA *d, char *argument);

static AREA_DATA area_zero, area_one;
static ROOM_INDEX_DATA room, beyond, limbo;
static EXIT_DATA north_exit, south_exit;
static DESCRIPTOR_DATA d;
static char output[65536];

static char *intern(const char *text)
{
    char *s = top_string;
    strcpy(s, text);
    top_string += strlen(text) + 1;
    return s;
}

static void clear_output(void)
{
    output[0] = '\0';
    d.outtop = 0;
}

static CHAR_DATA *player(const char *name)
{
    DESCRIPTOR_DATA shell = {0};
    load_char_obj(&shell, (char *)name);
    CHAR_DATA *ch = shell.character;
    assert(ch != NULL);
    ch->desc = NULL;
    ch->position = POS_STANDING;
    ch->next = char_list;
    char_list = ch;
    char_to_room(ch, &room);
    return ch;
}

static void attach(CHAR_DATA *ch)
{
    memset(&d, 0, sizeof d);
    d.character = ch;
    d.connected = CON_PLAYING;
    d.fcommand = TRUE;
    d.outbuf = output;
    d.outsize = sizeof output;
    ch->desc = &d;
    clear_output();
}

static void test_room_action_trigger(CHAR_DATA *ch)
{
    static MOB_INDEX_DATA guard_index;
    static ROOMTEXT_DATA rt;

    guard_index.vnum = 30990;
    guard_index.player_name = intern("guard");
    guard_index.short_descr = intern("a guard");
    guard_index.long_descr = intern("A guard stands here.");
    guard_index.description = intern("");
    guard_index.act = ACT_IS_NPC;
    guard_index.level = 1;
    CHAR_DATA *guard = create_mobile(&guard_index);
    char_to_room(guard, &room);
    guard->position = POS_STANDING;

    rt.input = intern("|order*");
    rt.output = intern("sleep");
    rt.choutput = intern("copy");
    rt.name = intern("all");
    rt.type = RT_ACTION;
    room.roomtext = &rt;

    /* Speech used to be the sprintf format: this crashed or corrupted. */
    char speech[] = "order nobody %s%s%s%s%s%s%s%s%n%n";
    room_text(ch, speech);
    assert(guard->position == POS_STANDING);

    /* The mob is the second word; it used to be read from the first. */
    char order[] = "order guard";
    room_text(ch, order);
    assert(guard->position == POS_SLEEPING);

    room.roomtext = NULL;
    extract_char(guard, TRUE);
}

static OBJ_DATA *wall(OBJ_INDEX_DATA *index, ROOM_INDEX_DATA *where, long dir)
{
    OBJ_DATA *obj = create_object(index, 1);
    obj->value[0] = dir;
    obj_to_room(obj, where);
    return obj;
}

static long walls_left(void)
{
    long n = 0;
    for (OBJ_DATA *obj = object_list; obj != NULL; obj = obj->next)
        if (obj->item_type == ITEM_WALL) ++n;
    return n;
}

static void test_shatterwall(CHAR_DATA *ch)
{
    static OBJ_INDEX_DATA wall_index;

    wall_index.vnum = 30991;
    wall_index.item_type = ITEM_WALL;
    wall_index.name = intern("wall granite");
    wall_index.short_descr = intern("a wall of granite");
    wall_index.description = intern("A wall of granite blocks the way.");

    north_exit.to_room = &beyond;
    south_exit.to_room = &room;
    room.exit[DIR_NORTH] = &north_exit;
    beyond.exit[DIR_SOUTH] = &south_exit;

    long old_class = ch->class, old_matter = ch->spheres[MMAT];
    ch->class = CLASS_MAGE;
    ch->spheres[MMAT] = 2;

    for (int round = 0; round < 2; ++round)
    {
        /* Two walls on our side: extracting the first one used to send the
         * loop into the object free list and leave the second standing. */
        SET_BIT(north_exit.exit_info, EX_WALL_GRANITE);
        SET_BIT(south_exit.exit_info, EX_WALL_GRANITE);
        wall(&wall_index, &room, DIR_NORTH);
        wall(&wall_index, &beyond, DIR_SOUTH);
        wall(&wall_index, &room, DIR_NORTH);
        assert(walls_left() == 3);

        clear_output();
        /* Round 0 names the direction; round 1 relies on auto-detection,
         * which used to stop at "Select direction". */
        char arg[16];
        strcpy(arg, round == 0 ? "north" : "");
        do_destroy_sculpture(ch, arg);

        assert(walls_left() == 0);
        assert(!IS_SET(north_exit.exit_info, EX_WALL_GRANITE));
        assert(!IS_SET(south_exit.exit_info, EX_WALL_GRANITE));
        assert(ch->in_room == &room);
        assert(strstr(output, "You destroy the wall to the north") != NULL);
    }

    room.exit[DIR_NORTH] = NULL;
    beyond.exit[DIR_SOUTH] = NULL;
    ch->class = old_class;
    ch->spheres[MMAT] = old_matter;
}

static void test_asave_zone(CHAR_DATA *ch)
{
    area_zero.vnum = 0;
    area_zero.name = intern("Zero");
    area_zero.builders = intern("None");
    area_zero.filename = intern("zero.are");
    area_zero.lvnum = area_zero.uvnum = 99990;
    area_zero.next = &area_one;
    area_one.vnum = 1;
    area_one.name = intern("One");
    area_one.builders = intern("None");
    area_one.filename = intern("one.are");
    area_one.lvnum = area_one.uvnum = 99991;
    area_first = &area_zero;

    SET_BIT(area_zero.area_flags, AREA_CHANGED);
    SET_BIT(area_one.area_flags, AREA_CHANGED);

    char zone[] = "zone";
    do_asave(ch, zone);

    /* The current zone is saved and clean; area 0 keeps its pending edits. */
    assert(access("one.are", F_OK) == 0);
    assert(!IS_SET(area_one.area_flags, AREA_CHANGED));
    assert(IS_SET(area_zero.area_flags, AREA_CHANGED));
    area_first = NULL;
}

/* A refused area write keeps the CHANGED flag, tells the builder, and never
 * touches a file outside the area directory. */
static void test_asave_failure_keeps_flag(CHAR_DATA *ch)
{
    FILE *fp = fopen("../outside.are", "w");
    assert(fp && fputs("ORIGINAL\n", fp) >= 0 && fclose(fp) == 0);
    area_one.filename = intern("../outside.are");
    area_one.next = NULL;
    area_first = &area_one;
    SET_BIT(area_one.area_flags, AREA_CHANGED);

    clear_output();
    char zone[] = "zone";
    do_asave(ch, zone);
    assert(strstr(output, "Zone was NOT saved") != NULL);
    assert(IS_SET(area_one.area_flags, AREA_CHANGED));

    clear_output();
    char changed[] = "changed";
    do_asave(ch, changed);
    assert(strstr(output, "NOT SAVED") != NULL);
    assert(IS_SET(area_one.area_flags, AREA_CHANGED));

    char buf[32] = "";
    fp = fopen("../outside.are", "r");
    assert(fp && fgets(buf, sizeof buf, fp) && fclose(fp) == 0);
    assert(strcmp(buf, "ORIGINAL\n") == 0);

    /* A valid name saves through a temporary and clears the flag. */
    area_one.filename = intern("one.are");
    clear_output();
    do_asave(ch, zone);
    assert(strstr(output, "Zone saved.") != NULL);
    assert(!IS_SET(area_one.area_flags, AREA_CHANGED));
    fp = fopen("one.are", "r");
    assert(fp && fgets(buf, sizeof buf, fp) && fclose(fp) == 0);
    assert(strcmp(buf, "#AREADATA\n") == 0);
    fp = fopen("area.lst", "r");
    assert(fp && fgets(buf, sizeof buf, fp) && fclose(fp) == 0);
    assert(strcmp(buf, "main.hlp\n") == 0);
    area_first = NULL;
}

static void test_finger_builder(CHAR_DATA *ch, CHAR_DATA *builder)
{
    long old = builder->level;
    builder->level = LEV_BUI;
    clear_output();
    char name[] = "Builder";
    do_finger(ch, name);
    assert(strstr(output, "is a Builder") != NULL);
    assert(strstr(output, "is an Immortal") == NULL);
    builder->level = old;
}

static void test_pload_online(CHAR_DATA *imp, CHAR_DATA *builder)
{
    assert(pload_target_in_use("Builder"));
    assert(pload_target_in_use("builder"));
    assert(!pload_target_in_use("Nobody"));

    /* A player still at the login prompts exists only on a descriptor. */
    DESCRIPTOR_DATA login = {0};
    load_char_obj(&login, "Arriving");
    login.connected = CON_GET_OLD_PASSWORD;
    login.next = descriptor_list;
    descriptor_list = &login;
    assert(pload_target_in_use("Arriving"));
    descriptor_list = login.next;
    free_char(login.character);

    builder->level = LEV_AWA;   /* players below level 2 are never saved */
    save_char_obj(builder);
    assert(char_exists("Builder"));
    clear_output();
    char target[] = "Builder";
    do_pload(imp, target);
    assert(strstr(output, "already in the game") != NULL);
    assert(d.character == imp && imp->in_room == &room);

    long copies = 0;
    for (CHAR_DATA *wch = char_list; wch != NULL; wch = wch->next)
        if (!IS_NPC(wch) && !str_cmp(wch->name, "Builder")) ++copies;
    assert(copies == 1);
}

/* ---- Class powers ----------------------------------------------------- */

static MOB_INDEX_DATA rat_index;

static CHAR_DATA *rat(long hp)
{
    if (rat_index.vnum == 0)
    {
        rat_index.vnum = 30992;
        rat_index.player_name = intern("rat");
        rat_index.short_descr = intern("a rat");
        rat_index.long_descr = intern("A rat scurries here.");
        rat_index.description = intern("");
        rat_index.act = ACT_IS_NPC;
        rat_index.level = 1;
        rat_index.next = mob_index_hash[rat_index.vnum % MAX_KEY_HASH];
        mob_index_hash[rat_index.vnum % MAX_KEY_HASH] = &rat_index;
    }
    CHAR_DATA *mob = create_mobile(&rat_index);
    mob->hit = mob->max_hit = hp;
    mob->position = POS_STANDING;
    char_to_room(mob, &room);
    return mob;
}

static bool alive(CHAR_DATA *who)
{
    for (CHAR_DATA *wch = char_list; wch != NULL; wch = wch->next)
        if (wch == who) return TRUE;
    return FALSE;
}

static long world_size(void)
{
    long n = 0;
    for (CHAR_DATA *wch = char_list; wch != NULL; wch = wch->next) ++n;
    return n;
}

static void reset_class(CHAR_DATA *ch, long class_id)
{
    ch->class = class_id;
    memset(ch->pcdata->powers, 0, sizeof ch->pcdata->powers);
    ch->fighting = NULL;
    ch->position = POS_STANDING;
    ch->wait = 0;
    ch->hit = ch->max_hit = 100000;
    ch->mana = ch->max_mana = 1000000;
}

/* Local Quake: a lethal quake pools the NPC; it must not then be stunned. */
static void test_localquake_kill(CHAR_DATA *ch)
{
    reset_class(ch, CLASS_ELEM);
    ch->pcdata->powers[ELEM_EARTH] = 10;
    for (int i = 0; i < 40; ++i)
    {
        CHAR_DATA *mob = rat(1);
        ch->mana = 1000000; ch->fighting = NULL; ch->wait = 0;
        char arg[] = "rat";
        do_localquake(ch, arg);
        assert(!alive(mob));
        assert(mob->wait == 0 && mob->fighting == NULL);
        assert(ch->fighting != mob);
    }
}

/* Disintegrate / Mind Blast: a killing one_hit leaves no flag or engagement
 * on the pooled NPC. A miss simply leaves a live rat to retry against. */
static void test_vampire_kill_followups(CHAR_DATA *ch)
{
    int kills = 0;
    for (int power = 0; power < 2; ++power)
    {
        for (int i = 0; i < 200 && kills < 6 * (power + 1); ++i)
        {
            reset_class(ch, CLASS_VAMPIRE);
            ch->pcdata->powers[DISC_VICISSITUDE] = 7;
            ch->pcdata->powers[DISC_AUSPEX] = 7;
            ch->blood[BLOOD_POOL] = ch->blood[BLOOD_CURRENT] = 1000;
            CHAR_DATA *mob = rat(1);
            char arg[] = "rat";
            if (power == 0) do_disint(ch, arg);
            else do_mindblast(ch, arg);
            if (alive(mob)) { stop_fighting(ch, TRUE); extract_char(mob, TRUE); continue; }
            ++kills;
            assert(!IS_SET(mob->more, MORE_DISINT));
            assert(ch->fighting != mob && mob->fighting == NULL);
        }
    }
    assert(kills >= 12);
}

/* Earthquake hits grounded foes; flight protects the target, not the caster. */
static void test_earthquake_flight(CHAR_DATA *ch)
{
    reset_class(ch, CLASS_NONE);
    long sn = skill_lookup("earthquake");
    assert(sn >= 0);
    for (int caster_flies = 0; caster_flies < 2; ++caster_flies)
    {
        CHAR_DATA *grounded = rat(1000000);
        CHAR_DATA *flier = rat(1000000);
        SET_BIT(flier->affected_by, AFF_FLYING);
        if (caster_flies) SET_BIT(ch->affected_by, AFF_FLYING);
        else REMOVE_BIT(ch->affected_by, AFF_FLYING);
        spell_earthquake(sn, 50, ch, NULL);
        assert(grounded->hit < 1000000);
        assert(flier->hit == 1000000);
        stop_fighting(ch, TRUE);
        extract_char(grounded, TRUE);
        extract_char(flier, TRUE);
    }
    REMOVE_BIT(ch->affected_by, AFF_FLYING);
}

/* Dominator: no self-use and no draining rage inside a safe room. */
static void test_dominator_safety(CHAR_DATA *ch, CHAR_DATA *other)
{
    reset_class(ch, CLASS_WEREWOLF);
    reset_class(other, CLASS_WEREWOLF);
    ch->pcdata->tribes[TRIBE_SHADOW_LORDS] = 4;
    ch->pcdata->wolf = 0;
    other->pcdata->wolf = 100;

    clear_output();
    char self[] = "Tester";
    do_dominator(ch, self);
    assert(strstr(output, "cannot dominate yourself") != NULL);

    SET_BIT(room.room_flags, ROOM_SAFE);
    char name[] = "Builder";
    do_dominator(ch, name);
    assert(other->pcdata->wolf == 100 && ch->pcdata->wolf == 0);
    REMOVE_BIT(room.room_flags, ROOM_SAFE);
    reset_class(ch, CLASS_NONE);
    reset_class(other, CLASS_NONE);
}

/* Flesh Bond release: a vanished prototype must not exit the server, and a
 * refused release must not leave a roomless mobile in char_list. */
static void test_fleshbond_release(CHAR_DATA *ch)
{
    reset_class(ch, CLASS_VAMPIRE);
    ch->pcdata->powers[DISC_ANIMALISM] = 7;
    ch->pcdata->absorb[ABS_MOB_VNUM] = 30999;      /* no such prototype */
    ch->pcdata->absorb[ABS_MOB_HP] = 10;
    ch->pcdata->absorb[ABS_MOB_MAX_HP] = 10;
    long before = world_size();
    char none[] = "";
    clear_output();
    do_fleshbond(ch, none);
    assert(strstr(output, "no longer exists") != NULL);
    assert(world_size() == before && ch->pcdata->absorb[ABS_MOB_VNUM] == 30999);

    extract_char(rat(1), TRUE);       /* registers the rat prototype */
    ch->pcdata->absorb[ABS_MOB_VNUM] = rat_index.vnum;
    ch->pcdata->absorb[ABS_MOB_HP] = ch->hit + 1;   /* release would kill */
    clear_output();
    do_fleshbond(ch, none);
    assert(strstr(output, "unable to survive") != NULL);
    assert(world_size() == before);
    for (CHAR_DATA *wch = char_list; wch != NULL; wch = wch->next)
        assert(wch->in_room != NULL);
    memset(ch->pcdata->absorb, 0, sizeof ch->pcdata->absorb);
    reset_class(ch, CLASS_NONE);
}

/* Feeding on a Get of Fenris 3 werewolf burns the drinker, not the donor. */
static void test_poisoned_blood(CHAR_DATA *ch, CHAR_DATA *donor)
{
    static DESCRIPTOR_DATA donor_d;
    static char donor_out[8192];

    reset_class(ch, CLASS_VAMPIRE);
    reset_class(donor, CLASS_WEREWOLF);
    donor->pcdata->tribes[TRIBE_GET_OF_FENRIS] = 3;
    ch->blood[BLOOD_POOL] = 1000; ch->blood[BLOOD_CURRENT] = 0;
    donor->blood[BLOOD_POOL] = donor->blood[BLOOD_CURRENT] = 1000;
    memset(&donor_d, 0, sizeof donor_d);
    donor_d.character = donor; donor_d.connected = CON_PLAYING;
    donor_d.outbuf = donor_out; donor_d.outsize = sizeof donor_out;
    donor->desc = &donor_d;
    ch->embrace = donor; ch->embraced = ARE_EMBRACING;
    donor->embrace = ch; donor->embraced = ARE_EMBRACED;

    long drinker = ch->hit, donor_hp = donor->hit;
    mobile_update();
    assert(ch->blood[BLOOD_CURRENT] > 0);           /* the feed happened */
    assert(donor->hit >= donor_hp);
    assert(ch->hit <= drinker - 150 * 20);

    donor->desc = NULL;
    ch->embrace = donor->embrace = NULL;
    ch->embraced = donor->embraced = ARE_NONE;
    reset_class(ch, CLASS_NONE);
    reset_class(donor, CLASS_NONE);
}

/* Spells/powers that hit and then touch the victim: a killing blow pools the
 * NPC, which must come back with no affect, flag or engagement attached. */
static void assert_pooled_clean(CHAR_DATA *ch, CHAR_DATA *mob)
{
    assert(!alive(mob));
    assert(mob->affected == NULL && !IS_AFFECTED(mob, AFF_SHADOW));
    assert(mob->fighting == NULL && mob->wait == 0);
    assert(ch->fighting != mob);
}

static void test_spell_kill_followups(CHAR_DATA *ch)
{
    const char *spells[] = { "burning hands", "tendrils", "lightning breath" };
    for (unsigned i = 0; i < sizeof spells / sizeof *spells; ++i)
    {
        long sn = skill_lookup(spells[i]);
        assert(sn >= 0);
        int kills = 0;
        for (int n = 0; n < 200 && kills < 5; ++n)
        {
            reset_class(ch, i == 1 ? CLASS_VAMPIRE : CLASS_NONE);
            ch->pcdata->powers[DISC_OBTENEBRATION] = 5;   /* tendrils */
            CHAR_DATA *mob = rat(1);
            (*skill_table[sn].spell_fun)(sn, 50, ch, mob);
            if (alive(mob)) { stop_fighting(ch, TRUE); extract_char(mob, TRUE); continue; }
            ++kills;
            assert_pooled_clean(ch, mob);
        }
        assert(kills == 5);
    }

    int kills = 0;
    for (int n = 0; n < 200 && kills < 5; ++n)
    {
        reset_class(ch, CLASS_MAGE);
        ch->spheres[MMAT] = 5;
        ch->spheres[MCOR] = 5;
        ch->arete = 10;
        CHAR_DATA *mob = rat(1);
        char arg[] = "rat";
        clear_output();
        do_alterweight(ch, arg);
        if (alive(mob)) { stop_fighting(ch, TRUE); extract_char(mob, TRUE); continue; }
        ++kills;
        assert_pooled_clean(ch, mob);
    }
    assert(kills == 5);
    ch->spheres[MMAT] = ch->spheres[MCOR] = 0;
    ch->arete = 0;
    reset_class(ch, CLASS_NONE);
}

/* Arete 0 rolls no successes, so power = -correspondence. Alter Weight and
 * Electrical Chaos used to heal for that much; Brittle Bones attached a
 * debuff with negative duration and counter that never expired. */
static void test_mage_failed_rolls(CHAR_DATA *ch)
{
    void (*powers[])(CHAR_DATA *, char *) =
        { do_alterweight, do_electrical_chaos, do_brittle_bones };
    for (unsigned i = 0; i < sizeof powers / sizeof *powers; ++i)
    {
        reset_class(ch, CLASS_MAGE);
        ch->arete = 0;
        ch->spheres[MMAT] = ch->spheres[MCOR] = 5;
        ch->spheres[MFOR] = ch->spheres[MENT] = 5;
        CHAR_DATA *mob = rat(5000);
        mob->hit = 100;
        char arg[] = "rat";
        clear_output();
        powers[i](ch, arg);
        assert(strstr(output, "You failed to cast") != NULL);
        assert(alive(mob) && mob->hit == 100 && mob->affected == NULL);
        stop_fighting(ch, TRUE);
        extract_char(mob, TRUE);
    }
    memset(ch->spheres, 0, sizeof ch->spheres);
    reset_class(ch, CLASS_NONE);
}

/* Rift and Spirit Gate honour the same destination rules as Celestial Path:
 * no private, solitary or no-teleport rooms. */
static long portals_in(ROOM_INDEX_DATA *where)
{
    long n = 0;
    for (OBJ_DATA *obj = where->contents; obj != NULL; obj = obj->next_content)
        if (obj->pIndexData != NULL && obj->pIndexData->vnum == OBJ_VNUM_PORTAL) ++n;
    return n;
}

static void test_travel_restrictions(CHAR_DATA *ch, OBJ_INDEX_DATA *corpse_index)
{
    static OBJ_INDEX_DATA portal;
    portal.vnum = OBJ_VNUM_PORTAL;
    portal.item_type = ITEM_PORTAL;
    portal.name = intern("portal");
    portal.short_descr = intern("a portal");
    portal.description = intern("A portal hangs here.");
    portal.next = obj_index_hash[portal.vnum % MAX_KEY_HASH];
    obj_index_hash[portal.vnum % MAX_KEY_HASH] = &portal;

    const long flags[] = { ROOM_NO_TELEPORT, ROOM_PRIVATE, ROOM_SOLITARY, 0 };
    for (unsigned i = 0; i < sizeof flags / sizeof *flags; ++i)
    {
        beyond.room_flags = flags[i];

        /* Mage Rift (no quintessence: step straight through). */
        reset_class(ch, CLASS_MAGE);
        ch->spheres[MCOR] = 5;
        CHAR_DATA *mob = rat(10);
        char_from_room(mob);
        char_to_room(mob, &beyond);
        char who[] = "rat";
        do_rift(ch, who);
        assert(ch->in_room == (flags[i] ? &room : &beyond));
        if (ch->in_room != &room) { char_from_room(ch); char_to_room(ch, &room); }
        extract_char(mob, TRUE);
        ch->spheres[MCOR] = 0;

        /* Vampire Spirit Gate from a corpse that died beyond the wall. */
        reset_class(ch, CLASS_VAMPIRE);
        ch->pcdata->powers[DISC_NECROMANCY] = 3;
        OBJ_DATA *corpse = create_object(corpse_index, 0);
        corpse->specpower = beyond.vnum;
        obj_to_room(corpse, &room);
        long before = portals_in(&room);
        clear_output();
        char what[] = "corpse";
        do_spiritgate(ch, what);
        if (flags[i])
        {
            assert(portals_in(&room) == before);
            assert(strstr(output, "refuse to open a way") != NULL);
        }
        else
            assert(portals_in(&room) == before + 1);
    }
    beyond.room_flags = 0;
    reset_class(ch, CLASS_NONE);
}

/* ---- Core: items and login ------------------------------------------ */

static OBJ_INDEX_DATA bag_index;

static OBJ_DATA *bag(const char *name, const char *owner)
{
    if (bag_index.vnum == 0)
    {
        bag_index.vnum = 30993;
        bag_index.item_type = ITEM_CONTAINER;
        bag_index.wear_flags = ITEM_TAKE;
        bag_index.name = intern("bag");
        bag_index.short_descr = intern("a bag");
        bag_index.description = intern("A bag lies here.");
        bag_index.value[0] = 100000;
    }
    OBJ_DATA *obj = create_object(&bag_index, 1);
    free_string(obj->name);
    obj->name = str_dup(name);
    free_string(obj->questowner);
    obj->questowner = str_dup(owner);
    return obj;
}

static bool in_room_list(OBJ_DATA *obj, ROOM_INDEX_DATA *where)
{
    for (OBJ_DATA *o = where->contents; o != NULL; o = o->next_content)
        if (o == obj) return TRUE;
    return FALSE;
}

/* 'sacrifice all' destroyed whole containers; a claimed item at any depth
 * inside an unclaimed one must drop to the floor instead. */
static void test_sacrifice_rescues_claimed(CHAR_DATA *ch)
{
    for (int all = 0; all < 2; ++all)
    {
        OBJ_DATA *outer = bag("crate", "");
        OBJ_DATA *inner = bag("pouch", "");
        OBJ_DATA *prize = bag("heirloom", "Builder");
        obj_to_obj(prize, inner);       /* two levels down */
        obj_to_obj(inner, outer);
        obj_to_room(outer, &room);
        char arg[16];
        strcpy(arg, all ? "all" : "crate");
        do_sacrifice(ch, arg);
        assert(prize->in_room == &room && prize->in_obj == NULL);
        assert(in_room_list(prize, &room));
        assert(!in_room_list(outer, &room));
        obj_from_room(prize);
        extract_obj(prize);
    }
}

/* Unbounded container nesting let a player make another player's file
 * unloadable (the loader stops at 100 levels). */
static void test_put_nesting_cap(CHAR_DATA *ch)
{
    OBJ_DATA *bags[12];
    char name[16];
    for (int i = 0; i < 12; ++i)
    {
        snprintf(name, sizeof name, "sack%c", 'a' + i);
        bags[i] = bag(name, "Tester");
        obj_to_char(bags[i], ch);
    }
    for (int i = 0; i <= 9; ++i)       /* sackj would hold 10 layers */
    {
        char what[16], into[16];
        snprintf(what, sizeof what, "sack%c", 'a' + i);
        snprintf(into, sizeof into, "sack%c", 'a' + i + 1);
        char cmd[40];
        snprintf(cmd, sizeof cmd, "%s %s", what, into);
        clear_output();
        do_put(ch, cmd);
        if (i < 9) assert(bags[i]->in_obj == bags[i + 1]);
        else
        {
            assert(bags[i]->carried_by == ch && bags[i]->in_obj == NULL);
            assert(strstr(output, "that many layers") != NULL);
        }
    }
    for (int i = 11; i >= 0; --i)
        if (bags[i]->carried_by == ch) extract_obj(bags[i]);
}

/* Login records the connection's real host for every name. */
static void test_login_records_real_host(void)
{
    DESCRIPTOR_DATA shell = {0};
    load_char_obj(&shell, "Zadmar");
    shell.character->level = LEV_AWA;
    const char *salt = crypt_gensalt("$y$", 0, NULL, 0);
    const char *hash = salt ? crypt("trustno1", salt) : NULL;
    assert(hash && hash[0] == '$');
    free_string(shell.character->pcdata->pwd);
    shell.character->pcdata->pwd = str_dup(hash);
    SET_BIT(shell.character->extra, EXTRA_NEWPASS);
    shell.character->in_room = &room;       /* saving records the room */
    save_char_obj(shell.character);
    shell.character->in_room = NULL;
    free_char(shell.character);

    static char zout[16384];
    DESCRIPTOR_DATA zd = {0};
    load_char_short(&zd, "Zadmar");
    assert(zd.character != NULL);
    zd.character->desc = &zd;
    zd.host = str_dup("203.0.113.7");
    zd.outbuf = zout;
    zd.outsize = sizeof zout;
    zd.connected = CON_GET_OLD_PASSWORD;
    zd.next = descriptor_list;
    descriptor_list = &zd;
    char password[] = "trustno1";
    nanny(&zd, password);
    assert(zd.character != NULL && zd.connected != CON_GET_OLD_PASSWORD);
    assert(!strcmp(zd.character->lasthost, "203.0.113.7"));
    descriptor_list = zd.next;
}

int main(void)
{
    char root[] = "/tmp/anathema-bugfix-XXXXXX";
    assert(mkdtemp(root) && chdir(root) == 0);
    assert(mkdir("player", 0700) == 0 && mkdir("backup", 0700) == 0 &&
           mkdir("run", 0700) == 0 && chdir("run") == 0);
    string_space = malloc(4 * 1024 * 1024);
    assert(string_space);
    top_string = string_space;
    current_time = time(NULL);
    init_mm();
    fpReserve = fopen(NULL_FILE, "r");
    assert(fpReserve);

    room.vnum = ROOM_VNUM_TEMPLE;
    room.area = &area_one;
    room.name = intern("Bugfix test");
    room.description = intern("");
    room.light = 1;
    room_index_hash[room.vnum % MAX_KEY_HASH] = &room;
    beyond.vnum = ROOM_VNUM_TEMPLE + 1;
    beyond.area = &area_one;
    beyond.name = intern("Beyond the wall");
    beyond.description = intern("");
    beyond.light = 1;
    room_index_hash[beyond.vnum % MAX_KEY_HASH] = &beyond;

    limbo.vnum = ROOM_VNUM_DISCONNECTION;         /* NPC deaths pass here */
    limbo.area = &area_one;
    limbo.name = intern("Limbo");
    limbo.description = intern("");
    limbo.next = room_index_hash[limbo.vnum % MAX_KEY_HASH];
    room_index_hash[limbo.vnum % MAX_KEY_HASH] = &limbo;

    static OBJ_INDEX_DATA corpse;                 /* raw_kill() needs one */
    corpse.vnum = OBJ_VNUM_CORPSE_NPC;
    corpse.name = intern("corpse");
    corpse.short_descr = intern("the corpse of %s");
    corpse.description = intern("The corpse of %s lies here.");
    corpse.item_type = ITEM_CORPSE_NPC;
    corpse.next = obj_index_hash[corpse.vnum % MAX_KEY_HASH];
    obj_index_hash[corpse.vnum % MAX_KEY_HASH] = &corpse;

    CHAR_DATA *builder = player("Builder");
    CHAR_DATA *ch = player("Tester");
    ch->level = LEV_IMP;
    attach(ch);

    test_room_action_trigger(ch);
    test_shatterwall(ch);
    test_asave_zone(ch);
    test_asave_failure_keeps_flag(ch);
    test_finger_builder(ch, builder);
    test_pload_online(ch, builder);

    test_localquake_kill(ch);
    test_vampire_kill_followups(ch);
    test_earthquake_flight(ch);
    test_dominator_safety(ch, builder);
    test_fleshbond_release(ch);
    test_poisoned_blood(ch, builder);
    test_spell_kill_followups(ch);
    test_mage_failed_rolls(ch);
    test_travel_restrictions(ch, &corpse);
    test_sacrifice_rescues_claimed(ch);
    test_put_nesting_cap(ch);
    test_login_records_real_host();

    puts("bugfix regressions: ok");
    return 0;
}
