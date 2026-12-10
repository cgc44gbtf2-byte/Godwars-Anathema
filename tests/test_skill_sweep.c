/* Robustness sweep over spells, stances, styles and combat skills: every
 * castable spell with every kind of target, magic items carrying valid and
 * invalid spell numbers, every stance/style/skill command with ordinary and
 * hostile arguments, for every class and a hybrid, standing and fighting.
 * Run under the sanitizers: any memory error, crash or broken invariant
 * (negative mana, a vanished actor) fails the test. */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[65536];
static MOB_INDEX_DATA dummy_index;
static OBJ_INDEX_DATA weapon_index, shield_index, potion_index, scroll_index,
    wand_index, staff_index;
static unsigned long runs;
/* Prototypes of the summoning spells' fixed mobiles, as their areas load. */
static const long summon_vnums[] = {3404, MOB_VNUM_GUARDIAN, MOB_VNUM_MOUNT,
    MOB_VNUM_FROG, MOB_VNUM_RAVEN, MOB_VNUM_CAT, MOB_VNUM_DOG, MOB_VNUM_EYE,
    MOB_VNUM_MOLERAT, MOB_VNUM_YAK, MOB_VNUM_ASTRAL, MOB_VNUM_CLONE};
static MOB_INDEX_DATA summons[sizeof(summon_vnums) / sizeof(summon_vnums[0])];
/* Every fixed object prototype (corpses, body parts, created items). */
static const long object_vnums[] = {OBJ_VNUM_MONEY_ONE, OBJ_VNUM_MONEY_SOME,
    OBJ_VNUM_CORPSE_NPC, OBJ_VNUM_CORPSE_PC, OBJ_VNUM_SEVERED_HEAD,
    OBJ_VNUM_MUSHROOM, OBJ_VNUM_LIGHT_BALL, OBJ_VNUM_SPRING,
    OBJ_VNUM_DROW_CROSSBOW, OBJ_VNUM_SHADOW_WEAPON, OBJ_VNUM_DROW_BOLT,
    OBJ_VNUM_SOULBLADE, OBJ_VNUM_PORTAL, OBJ_VNUM_SPILT_BLOOD,
    OBJ_VNUM_VOODOO_DOLL, OBJ_VNUM_PROTOPLASM, OBJ_VNUM_QUESTCARD,
    OBJ_VNUM_QUESTMACHINE};
static OBJ_INDEX_DATA objects[sizeof(object_vnums) / sizeof(object_vnums[0])];
/* The world's fixed rooms (recall, altar, limbo...), empty here. */
static const long room_vnums[] = {ROOM_VNUM_LIMBO, ROOM_VNUM_CHAT,
    ROOM_VNUM_TEMPLE, ROOM_VNUM_FREEZE, ROOM_VNUM_ALTAR, ROOM_VNUM_SCHOOL,
    ROOM_VNUM_HELL, ROOM_VNUM_CRYPT, ROOM_VNUM_DISCONNECTION, ROOM_VNUM_IN_OBJECT};
static ROOM_INDEX_DATA rooms[sizeof(room_vnums) / sizeof(room_vnums[0])];

static char *perm(const char *text)
{
    char *copy = top_string;
    strcpy(copy, text);
    top_string += strlen(text) + 1;
    return copy;
}

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    assert(!load_char_obj(&shell, "Absentsweepfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Sweeper");
    ch->desc = &shell;
    shell.connected = CON_PLAYING;
    shell.outbuf = output;
    shell.outsize = sizeof(output);
    ch->level = LEV_SOR;
    ch->position = POS_STANDING;
    ch->class = primary;
    ch->hit = ch->max_hit = 1000000000;
    ch->mana = ch->max_mana = 100000;
    ch->primal = 100000;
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
    stop_fighting(ch, TRUE);
    for (CHAR_DATA *w = char_list; w; w = w->next)
        if (w->in_room != NULL && w->in_room != &room) { char_from_room(w); char_to_room(w, &room); }
    while (ch->carrying) extract_obj(ch->carrying);
    while (room.contents) extract_obj(room.contents);
    for (CHAR_DATA *w = char_list, *next; w; w = next)
    {
        next = w->next;
        if (IS_NPC(w)) extract_char(w, TRUE);
    }
    if (ch->in_room != &room) { char_from_room(ch); char_to_room(ch, &room); }
    assert(char_list == ch && room.people == ch);
    char_list = NULL;
    room.people = NULL;
    ch->next = ch->next_in_room = NULL;
    ch->desc = NULL;
    ch->in_room = NULL;
    free_char(ch);
    shell.character = NULL;
}

static CHAR_DATA *dummy(void)
{
    for (CHAR_DATA *w = room.people; w; w = w->next_in_room)
        if (IS_NPC(w)) return w;
    CHAR_DATA *m = create_mobile(&dummy_index);
    m->hit = m->max_hit = 1000000000;
    char_to_room(m, &room);
    return m;
}

static OBJ_DATA *give(CHAR_DATA *ch, OBJ_INDEX_DATA *index, long sn)
{
    OBJ_DATA *obj = create_object(index, 10);
    obj->value[0] = 10;
    obj->value[1] = obj->value[2] = obj->value[3] = sn;
    if (index == &wand_index || index == &staff_index)
    {
        obj->value[1] = obj->value[2] = 5;     /* charges */
        obj->value[3] = sn;
    }
    obj_to_char(obj, ch);
    return obj;
}

/* One command, then the invariants: the actor is still here and whole. */
static void run(CHAR_DATA *ch, const char *line)
{
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", line);
    shell.outtop = 0;
    output[0] = '\0';
    ch->wait = 0;
    ch->combat_pause = 0;
    if (getenv("SWEEPDEBUG")) fprintf(stderr, "RUN %s\n", line);
    interpret(ch, buf);
    if (ch->mana < 0) fprintf(stderr, "negative mana after [%s]: %ld\n", line, ch->mana);
    assert(ch->mana >= 0);
    assert(ch->in_room != NULL && !IS_SET(ch->extra, EXTRA_OSWITCH) || ch->in_room != NULL);
    ++runs;
    /* Restore the actor for the next command. */
    if (ch->in_room != &room) { char_from_room(ch); char_to_room(ch, &room); }
    ch->hit = ch->max_hit;
    ch->mana = ch->max_mana;
    if (ch->position < POS_STANDING && ch->position != POS_FIGHTING)
        ch->position = POS_STANDING;
}

static const char *const targets[] = {
    "", "dummy", "Sweeper", "self", "nobody", "2.dummy", "sword",
    "potion", "-1", "99999999999999999999", "'", "dummy dummy dummy",
};

static void spells(CHAR_DATA *ch, int fighting)
{
    char line[256];
    for (long sn = 1; sn < MAX_SKILL; ++sn)
    {
        if (skill_table[sn].name == NULL) break;
        if (skill_table[sn].spell_fun == NULL) continue;
        for (size_t t = 0; t < sizeof(targets) / sizeof(targets[0]); ++t)
        {
            CHAR_DATA *m = dummy();
            if (fighting && ch->fighting == NULL) set_fighting(ch, m);
            if (!ch->carrying) { give(ch, &weapon_index, 0); give(ch, &potion_index, 0); }
            snprintf(line, sizeof(line), "cast '%s' %s", skill_table[sn].name, targets[t]);
            run(ch, line);
        }
    }
}

static void items(CHAR_DATA *ch)
{
    static const long bad[] = {0, -1, -1000, MAX_SKILL, MAX_SKILL + 5, LONG_MAX, LONG_MIN};
    for (long sn = -2; sn < MAX_SKILL + 2; ++sn)
    {
        give(ch, &potion_index, sn);
        run(ch, "quaff potion");
        give(ch, &scroll_index, sn);
        run(ch, "recite scroll dummy");
        give(ch, &wand_index, sn);
        run(ch, "hold wand");
        run(ch, "zap dummy");
        run(ch, "remove wand");
        give(ch, &staff_index, sn);
        run(ch, "hold staff");
        run(ch, "brandish");
        run(ch, "remove staff");
        while (ch->carrying) extract_obj(ch->carrying);
        (void)dummy();
    }
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
    {
        give(ch, &potion_index, bad[i]);
        run(ch, "quaff potion");
        while (ch->carrying) extract_obj(ch->carrying);
    }
}

static CHAR_DATA *fragile(void)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    m->hit = m->max_hit = 1;
    char_to_room(m, &room);
    return m;
}

static int in_world(CHAR_DATA *who)
{
    for (CHAR_DATA *w = char_list; w; w = w->next) if (w == who) return 1;
    return 0;
}

/* Spells cast from items that kill their user, their target or the room's
 * occupants: later spells and the item's own bookkeeping must stop. */
static void deaths_during_item_casting(CHAR_DATA *ch)
{
    const long quake = skill_lookup("earthquake"), harm = skill_lookup("harm"),
        acid = skill_lookup("acid blast");
    assert(quake > 0 && harm > 0 && acid > 0);
    while (ch->carrying) extract_obj(ch->carrying);
    for (CHAR_DATA *w = char_list, *next; w; w = next)
    { next = w->next; if (IS_NPC(w)) extract_char(w, TRUE); }

    /* A staff of earthquake: cast once for the room, one charge, even as
     * every occupant after the wielder dies. */
    CHAR_DATA *a = fragile(), *b = fragile(), *c = fragile();
    (void)a; (void)b; (void)c;
    OBJ_DATA *staff = give(ch, &staff_index, quake);
    run(ch, "hold staff");
    run(ch, "brandish");
    assert(staff->value[2] == 4);
    for (CHAR_DATA *w = room.people; w; w = w->next_in_room) assert(!IS_NPC(w));
    run(ch, "remove staff");
    extract_obj(staff);

    /* A mobile quaffing three deadly spells dies on the first. */
    CHAR_DATA *m = fragile();
    OBJ_DATA *potion = create_object(&potion_index, 10);
    potion->value[0] = 10;
    potion->value[1] = potion->value[2] = potion->value[3] = harm;
    obj_to_char(potion, m);
    char line[] = "potion";
    do_quaff(m, line);
    assert(!in_world(m));

    /* A scroll of three acid blasts: the target dies on the first. */
    m = fragile();
    OBJ_DATA *scroll = give(ch, &scroll_index, acid);
    run(ch, "recite scroll dummy");
    assert(!in_world(m));
    (void)scroll;
    while (ch->carrying) extract_obj(ch->carrying);
}

/* Targeted regressions for the defects this sweep found. */
static void regressions(void)
{
    /* Hurl: only a fatal hurl counts a kill, and raw_kill counts it once. */
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_NONE);
    CHAR_DATA *m = create_mobile(&dummy_index);
    m->hit = m->max_hit = 1000000;
    char_to_room(m, &room);
    long kills = ch->mkill;
    run(ch, "hurl dummy");
    assert(strstr(output, "into the") && in_world(m) && ch->mkill == kills);
    m = create_mobile(&dummy_index);
    m->hit = m->max_hit = 1;
    char_to_room(m, &room);
    /* the fresh one is first in the room */
    run(ch, "hurl dummy");
    assert(!in_world(m) && ch->mkill == kills + 1);

    /* Flee: a secondary Werewolf's Get of Fenris 5 can halt the flight. */
    CHAR_DATA *wolf = create_mobile(&dummy_index);
    char_to_room(wolf, &room);
    release(ch);
    ch = fresh(CLASS_MONK, CLASS_WEREWOLF);
    HYBRID_PROGRESSION *p = &ch->pcdata->hybrid.secondary_progression;
    p->full_branch = HYBRID_TRAIN_TRIBE;
    p->selected_gifts[2] = TRIBE_GET_OF_FENRIS;
    p->tribes[TRIBE_GET_OF_FENRIS] = 5;
    assert(hybrid_state_valid(&ch->pcdata->hybrid) && get_tribe(ch, TRIBE_GET_OF_FENRIS) == 5);
    CHAR_DATA *runner = fresh(CLASS_SORCERER, CLASS_NONE);
    free_string(runner->name);
    runner->name = str_dup("Runner");
    /* fresh() relinked the shell; let the runner act without output. */
    runner->desc = NULL;
    shell.character = ch;
    ch->desc = &shell;
    int halted = 0;
    for (int i = 0; i < 60 && !halted; ++i)
    {
        runner->fighting = ch;          /* two PCs: no PK set_fighting */
        runner->position = POS_FIGHTING;
        runner->wait = 0;
        shell.outtop = 0; output[0] = '\0';
        do_flee(runner, "");
        halted = strstr(output, "Halt the Cowards Flight") != NULL;
        runner->fighting = NULL;
        runner->position = POS_STANDING;
    }
    assert(halted);
    /* runner shares no file; drop it before releasing the fixture actor */
    {
        CHAR_DATA **link;
        for (link = &char_list; *link != runner; link = &(*link)->next) ;
        *link = runner->next;
        for (link = &room.people; *link != runner; link = &(*link)->next_in_room) ;
        *link = runner->next_in_room;
        runner->in_room = NULL;
        free_char(runner);
    }
    release(ch);

    /* A summoning spell with its prototype missing refuses, instead of
     * create_mobile() exiting the server, and charges no follower slot. */
    ch = fresh(CLASS_SORCERER, CLASS_NONE);
    MOB_INDEX_DATA **slot = &mob_index_hash[MOB_VNUM_GUARDIAN % MAX_KEY_HASH];
    MOB_INDEX_DATA *saved = *slot;
    while (*slot && (*slot)->vnum != MOB_VNUM_GUARDIAN) slot = &(*slot)->next;
    MOB_INDEX_DATA *guardian = *slot;
    if (guardian) *slot = guardian->next;
    long followers = ch->pcdata->followers;
    run(ch, "cast 'guardian'");
    assert(strstr(output, "Nothing answers your call") && ch->pcdata->followers == followers);
    if (guardian) { guardian->next = *slot; *slot = guardian; }
    (void)saved;
    release(ch);

    /* A saved retaliation name reloads as itself, never as the title. */
    ch = fresh(CLASS_SORCERER, CLASS_NONE);
    free_string(ch->pcdata->title);
    ch->pcdata->title = str_dup(" the Patient");
    free_string(ch->pcdata->decap_char);
    ch->pcdata->decap_char = str_dup("Avenger");
    save_char_obj(ch);
    DESCRIPTOR_DATA again = {0};
    assert(load_char_obj(&again, "Sweeper"));
    assert(!strcmp(again.character->pcdata->title, " the Patient"));
    assert(!strcmp(again.character->pcdata->decap_char, "Avenger"));
    free_char(again.character);
    release(ch);
    unlink("../player/Sweeper");
    unlink("../backup/Sweeper");
    printf("Regressions: hurl kill counting, secondary Fenris flee halt, "
           "missing summoning prototype, retaliation name reload passed.\n");
}

static void combat_skills(CHAR_DATA *ch, int fighting)
{
    static const char *const commands[] = {
        "kill", "berserk", "disarm", "hurl", "kick", "punch", "redirect",
        "rescue", "decapitate", "sneak", "statcheck", "skill", "grip",
        "flee", "consider", "autostance",
    };
    static const char *const stances[] = {
        "", "viper", "crane", "crab", "mongoose", "bull", "mantis", "dragon",
        "tiger", "monkey", "swallow", "none", "bogus",
    };
    char line[256];
    for (size_t s = 0; s < sizeof(stances) / sizeof(stances[0]); ++s)
    {
        snprintf(line, sizeof(line), "stance %s", stances[s]);
        run(ch, line);
        snprintf(line, sizeof(line), "autostance %s", stances[s]);
        run(ch, line);
    }
    for (size_t c = 0; c < sizeof(commands) / sizeof(commands[0]); ++c)
        for (size_t t = 0; t < sizeof(targets) / sizeof(targets[0]); ++t)
        {
            CHAR_DATA *m = dummy();
            if (fighting && ch->fighting == NULL) set_fighting(ch, m);
            if (!ch->carrying) give(ch, &weapon_index, 0);
            snprintf(line, sizeof(line), "%s %s", commands[c], targets[t]);
            run(ch, line);
        }
    /* Styles: each wield/hold combination, then grip and the skill report. */
    OBJ_DATA *a = give(ch, &weapon_index, 0), *b = give(ch, &weapon_index, 0);
    OBJ_DATA *sh = give(ch, &shield_index, 0);
    (void)a; (void)b; (void)sh;
    static const char *const gear[] = {
        "wield sword", "grip", "hold sword", "grip", "remove sword",
        "hold shield", "grip", "remove all", "hold sword", "skill", "grip",
        "wield sword", "skill", "remove all", "skill",
    };
    for (size_t g = 0; g < sizeof(gear) / sizeof(gear[0]); ++g)
    {
        run(ch, gear[g]);
        assert(ch->style[0] >= STYLE_UNARMED && ch->style[0] <= STYLE_TWOWEAPON);
    }
    /* Raw style/stance values from damaged records never index out of range. */
    ch->stance[0] = -1; run(ch, "skill");
    ch->stance[0] = 11; run(ch, "skill");
    ch->style[0] = 0; run(ch, "skill");
    ch->style[0] = 99; run(ch, "skill");
    ch->style[0] = STYLE_UNARMED;
    ch->stance[0] = 0;
}

int main(void)
{
    static const long classes[] = {
        CLASS_VAMPIRE, CLASS_WEREWOLF, CLASS_SORCERER, CLASS_HIGHLANDER,
        CLASS_DROW, CLASS_NINJA, CLASS_DRAGON, CLASS_MAGE, CLASS_MONK, CLASS_ELEM,
    };
    char root[] = "/tmp/anathema-skill-sweep-XXXXXX";
    assert(mkdtemp(root) && !chdir(root));
    assert(!mkdir("player", 0700) && !mkdir("backup", 0700) &&
           !mkdir("run", 0700) && !chdir("run"));
    string_space = malloc(8 * 1024 * 1024);
    assert(string_space);
    top_string = string_space;
    current_time = 123456;
    init_mm();
    fpReserve = fopen(NULL_FILE, "r");
    assert(fpReserve);
    room.vnum = 900; room.area = &area; room.name = perm("Sweep fixture");
    room.description = perm(""); room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;
    for (long sn = 1; sn < MAX_SKILL && skill_table[sn].name; ++sn)
        if (skill_table[sn].pgsn) *skill_table[sn].pgsn = sn;
    for (size_t i = 0; i < sizeof(room_vnums) / sizeof(room_vnums[0]); ++i)
    {
        rooms[i].vnum = room_vnums[i]; rooms[i].area = &area;
        rooms[i].name = perm("Fixed room"); rooms[i].description = perm("");
        rooms[i].next = room_index_hash[room_vnums[i] % MAX_KEY_HASH];
        room_index_hash[room_vnums[i] % MAX_KEY_HASH] = &rooms[i];
    }

    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    for (size_t i = 0; i < sizeof(object_vnums) / sizeof(object_vnums[0]); ++i)
    {
        OBJ_INDEX_DATA *o = &objects[i];
        o->vnum = object_vnums[i];
        o->name = perm("thing corpse head"); o->short_descr = perm("a thing");
        o->description = perm("A thing lies here.");
        o->item_type = object_vnums[i] == OBJ_VNUM_SOULBLADE ? ITEM_WEAPON :
            object_vnums[i] == OBJ_VNUM_CORPSE_NPC || object_vnums[i] == OBJ_VNUM_CORPSE_PC ?
            ITEM_CORPSE_NPC : ITEM_TRASH;
        o->wear_flags = ITEM_TAKE;
        o->weight = 1;
        o->next = obj_index_hash[o->vnum % MAX_KEY_HASH];
        obj_index_hash[o->vnum % MAX_KEY_HASH] = o;
    }
    for (size_t i = 0; i < sizeof(summon_vnums) / sizeof(summon_vnums[0]); ++i)
    {
        summons[i] = dummy_index;
        summons[i].vnum = summon_vnums[i];
        summons[i].player_name = perm("summoned beast");
        summons[i].next = mob_index_hash[summon_vnums[i] % MAX_KEY_HASH];
        mob_index_hash[summon_vnums[i] % MAX_KEY_HASH] = &summons[i];
    }

    struct { OBJ_INDEX_DATA *index; const char *name; long type; long wear; } protos[] = {
        {&weapon_index, "sword", ITEM_WEAPON, ITEM_WEAR_HOLD},
        {&shield_index, "shield", ITEM_ARMOR, ITEM_WEAR_HOLD},
        {&potion_index, "potion", ITEM_POTION, ITEM_WEAR_HOLD},
        {&scroll_index, "scroll", ITEM_SCROLL, ITEM_WEAR_HOLD},
        {&wand_index, "wand", ITEM_WAND, ITEM_WEAR_HOLD},
        {&staff_index, "staff", ITEM_STAFF, ITEM_WEAR_HOLD},
    };
    for (size_t i = 0; i < sizeof(protos) / sizeof(protos[0]); ++i)
    {
        OBJ_INDEX_DATA *p = protos[i].index;
        p->vnum = 31000 + (long)i;
        p->name = perm(protos[i].name);
        p->short_descr = perm(protos[i].name);
        p->description = perm("An object lies here.");
        p->item_type = protos[i].type;
        p->wear_flags = ITEM_TAKE | protos[i].wear;
        p->value[1] = 5; p->value[2] = 10; p->value[3] = TYPE_SLASH;
        p->weight = 1;
    }

    regressions();
    for (size_t c = 0; c < sizeof(classes) / sizeof(classes[0]); ++c)
        for (int fighting = 0; fighting < 2; ++fighting)
        {
            CHAR_DATA *ch = fresh(classes[c], CLASS_NONE);
            spells(ch, fighting);
            combat_skills(ch, fighting);
            if (!fighting) { items(ch); deaths_during_item_casting(ch); }
            release(ch);
        }
    /* Mobiles cannot cast, but they quaff, recite, zap and brandish: every
     * spell from an item with a mobile caster must never read player-only
     * data. */
    {
        CHAR_DATA *pc = fresh(CLASS_MAGE, CLASS_NONE);
        static const char *const uses[] = {"quaff potion", "recite scroll Sweeper",
            "recite scroll", "hold wand", "zap Sweeper", "remove wand",
            "hold staff", "brandish", "remove staff"};
        for (long sn = 1; sn < MAX_SKILL && skill_table[sn].name; ++sn)
        {
            if (skill_table[sn].spell_fun == NULL) continue;
            CHAR_DATA *m = dummy();
            OBJ_INDEX_DATA *kinds[] = {&potion_index, &scroll_index, &scroll_index,
                &wand_index, &staff_index};
            for (size_t k = 0; k < sizeof(kinds) / sizeof(kinds[0]); ++k)
            {
                OBJ_DATA *obj = create_object(kinds[k], 10);
                obj->value[0] = 10;
                obj->value[1] = obj->value[2] = obj->value[3] = sn;
                if (kinds[k] == &wand_index || kinds[k] == &staff_index)
                    obj->value[1] = obj->value[2] = 5;
                obj_to_char(obj, m);
            }
            for (size_t u = 0; u < sizeof(uses) / sizeof(uses[0]); ++u)
            {
                if (!in_world(m)) break;
                char line[64];
                snprintf(line, sizeof(line), "%s", uses[u]);
                if (getenv("SWEEPDEBUG")) fprintf(stderr, "NPC sn %ld %s\n", sn, line);
                m->wait = 0;
                m->position = POS_STANDING;
                interpret(m, line);
                ++runs;
                stop_fighting(pc, TRUE);
                pc->hit = pc->max_hit;
                if (pc->in_room != &room) { char_from_room(pc); char_to_room(pc, &room); }
            }
            if (in_world(m)) extract_char(m, TRUE);
        }
        release(pc);
    }

    /* A hybrid actor through the same paths. */
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_DRAGON);
    spells(ch, 1);
    combat_skills(ch, 1);
    release(ch);
    unlink("../player/Sweeper");
    unlink("../backup/Sweeper");

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Skill sweep: %lu spell, magic-item, stance, style and skill commands "
           "across every class and a hybrid, standing and fighting, kept every "
           "invariant.\n", runs);
    return 0;
}
