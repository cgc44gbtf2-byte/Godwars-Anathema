/* Command groups: every command-table entry has exactly one category, the
 * grouped "commands" listing shows a character its own class groups (and
 * any category on request), staff groups only to staff, and "wizhelp"
 * lists staff and building commands by trust. */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "command_groups.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/build.h"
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


static int in_world(CHAR_DATA *who)
{
    for (CHAR_DATA *w = char_list; w; w = w->next) if (w == who) return 1;
    return 0;
}

int main(void)
{
    char root[] = "/tmp/anathema-staff-sweep-XXXXXX";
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
    area.filename = perm("fixture.are");
    area_first = &area;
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
    dummy_index.next = mob_index_hash[dummy_index.vnum % MAX_KEY_HASH];
    mob_index_hash[dummy_index.vnum % MAX_KEY_HASH] = &dummy_index;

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
        p->next = obj_index_hash[p->vnum % MAX_KEY_HASH];
        obj_index_hash[p->vnum % MAX_KEY_HASH] = p;
    }


    /* Coverage: every table entry is grouped; no stale group names. */
    long entries = 0;
    for (long i = 0; cmd_table[i].name[0] != '\0'; ++i, ++entries)
    {
        int g = command_group_of(cmd_table[i].name);
        if (g < 0) fprintf(stderr, "ungrouped command %s\n", cmd_table[i].name);
        assert(g >= 0 && g < COMMAND_GROUP_COUNT);
        /* Staff-level commands are grouped as staff, building or hidden. */
        if (cmd_table[i].level >= LEV_BUI)
            assert(g == COMMAND_GROUP_STAFF || g == COMMAND_GROUP_BUILDING ||
                   g == COMMAND_GROUP_HIDDEN);
    }
    assert(command_group_lookup("vamp") == COMMAND_GROUP_VAMPIRE);
    assert(command_group_lookup("nonsense") < 0);

    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_NONE);
    ch->level = LEV_AWA;
    run(ch, "commands");
    assert(strstr(output, "Movement:") && strstr(output, "Vampire:") &&
           strstr(output, "zuloform") && !strstr(output, "Werewolf:") &&
           !strstr(output, "Staff:") && !strstr(output, "mload"));
    run(ch, "commands werewolf");
    assert(strstr(output, "Werewolf:") && strstr(output, "rage"));
    run(ch, "commands staff");
    assert(strstr(output, "No such command category"));
    run(ch, "commands all");
    assert(strstr(output, "Elementalist:") && !strstr(output, "Staff:"));
    run(ch, "wizhelp");
    assert(!strstr(output, "mload"));
    release(ch);

    /* A hybrid sees both parents' groups. */
    ch = fresh(CLASS_MONK, CLASS_MAGE);
    ch->level = LEV_AWA;
    assert(hybrid_secondary_build_choose(&ch->pcdata->hybrid, 106));
    run(ch, "commands");
    assert(strstr(output, "Monk:") && strstr(output, "Mage:") && !strstr(output, "Vampire:"));
    release(ch);

    /* Staff: wizhelp by trust. */
    ch = fresh(CLASS_MAGE, CLASS_NONE);
    ch->level = LEV_BUI;
    run(ch, "wizhelp");
    assert(strstr(output, "Staff:") && strstr(output, "mload") &&
           strstr(output, "Building:") && !strstr(output, "shutdown"));
    ch->level = LEV_IMP;
    run(ch, "wizhelp");
    assert(strstr(output, "shutdown") && !strstr(output, "accep"));
    release(ch);
    unlink("../player/Sweeper");
    unlink("../backup/Sweeper");
    printf("Command groups: %ld commands grouped; listings by class, "
           "category and trust passed.\n", entries);
    return 0;
}
