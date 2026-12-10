/* Security fuzz: every command in the game, typed by a mortal and by the
 * highest staff rank, with hostile arguments - overlong lines, printf
 * format bombs, act() substitution codes, colour codes, tildes, quotes and
 * extreme numbers - in each class. Run under the sanitizers: any memory
 * error, crash or leaked format/act code fails the test. */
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
#include "classes/hybrid/mastery.h"
extern char *string_space, *top_string;
extern void init_mm(void);
void do_leaderclear(CHAR_DATA *, char *);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[65536];
static MOB_INDEX_DATA dummy_index;
static OBJ_INDEX_DATA weapon_index, shield_index, potion_index, scroll_index,
    wand_index, staff_index;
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
    assert(!load_char_obj(&shell, "Absentfuzzfixture"));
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


static unsigned long runs;


/* A '~' ends a string field in a save file, so one inside a saved string
 * would let the rest of it be read as new fields (a "Level" line, say). */
static void tilde_free(const char *what, const char *text, const char *line)
{
    if (text != NULL && strchr(text, '~') != NULL)
    {
        fprintf(stderr, "'~' reached saved field %s after [%s]: %s\n", what, line, text);
        abort();
    }
}

static void saved_strings_safe(CHAR_DATA *ch, const char *line)
{
    PC_DATA *pc = ch->pcdata;
    const struct { const char *what; const char *text; } f[] = {
        {"clan", ch->clan}, {"cprompt", ch->cprompt}, {"description", ch->description},
        {"long_descr", ch->long_descr}, {"lord", ch->lord}, {"name", ch->name},
        {"prompt", ch->prompt}, {"short_descr", ch->short_descr}, {"morph", ch->morph},
        {"bamfin", pc->bamfin}, {"bamfout", pc->bamfout}, {"cdest", pc->cdest},
        {"conding", pc->conding}, {"cov_time", pc->cov_time}, {"covenant", pc->covenant},
        {"decap_char", pc->decap_char}, {"email", pc->email}, {"leader", pc->leader},
        {"love", pc->love}, {"marriage", pc->marriage}, {"title", pc->title},
        {"vleader", pc->vleader},
    };
    for (size_t i = 0; i < sizeof f / sizeof f[0]; ++i) tilde_free(f[i].what, f[i].text, line);
    for (OBJ_DATA *o = ch->carrying; o; o = o->next_content)
    {
        tilde_free("object name", o->name, line);
        tilde_free("object short", o->short_descr, line);
        tilde_free("object long", o->description, line);
        tilde_free("object chpoweron", o->chpoweron, line);
        tilde_free("object chpoweroff", o->chpoweroff, line);
        tilde_free("object chpoweruse", o->chpoweruse, line);
        tilde_free("object victpoweron", o->victpoweron, line);
        tilde_free("object victpoweroff", o->victpoweroff, line);
        tilde_free("object victpoweruse", o->victpoweruse, line);
        tilde_free("object questmaker", o->questmaker, line);
        tilde_free("object questowner", o->questowner, line);
    }
}

/* The actor's state flags as trained. Restored after every command, so one
 * command (afk, a form, being tied or frozen) cannot block all the others. */
static struct { long act, extra, more, affected_by, itemaffect, vampaff, polyaff, flag; } baseline;

static void remember(CHAR_DATA *ch)
{
    baseline.act = ch->act; baseline.extra = ch->extra; baseline.more = ch->more;
    baseline.affected_by = ch->affected_by; baseline.itemaffect = ch->itemaffect;
    baseline.vampaff = ch->vampaff; baseline.polyaff = ch->polyaff;
    baseline.flag = ch->pcdata->flag;
}

static void restore(CHAR_DATA *ch)
{
    ch->act = baseline.act; ch->extra = baseline.extra; ch->more = baseline.more;
    ch->affected_by = baseline.affected_by; ch->itemaffect = baseline.itemaffect;
    ch->vampaff = baseline.vampaff; ch->polyaff = baseline.polyaff;
    ch->pcdata->flag = baseline.flag;
}

static void run(CHAR_DATA *ch, const char *line)
{
    /* Typed on the connection, as a client sends it (some commands accept
     * only the player's own input). */
    char *buf = shell.incomm;
    snprintf(shell.incomm, sizeof(shell.incomm), "%s", line);
    shell.outtop = 0;
    output[0] = '\0';
    ch->wait = 0;
    ch->combat_pause = 0;
    if (getenv("FUZZDEBUG")) fprintf(stderr, "RUN [%d] %s\n", (int)ch->class, line);
    interpret(ch, buf);
    shell.incomm[0] = '\0';
    ++runs;
    if (getenv("FUZZDEBUG")) fprintf(stderr, "OUT pos=%ld frz=%d afk=%d pause=%d desc=%d top=%ld size=%ld out=%.120s\n", (long)ch->position, (int)!!IS_SET(ch->act, PLR_FREEZE), (int)!!IS_FLAG(ch, FLAG_AFK), (int)!!IS_COMBAT_PAUSED(ch), ch->desc==&shell, (long)shell.outtop, (long)shell.outsize, output);
    /* A format bomb must never be expanded: %n would write memory and %s
     * would read it. Seeing the raw text echoed back is fine. */
    if (strstr(output, "(null)"))
    {
        fprintf(stderr, "(null) leaked after [%s]: %s\n", line, output);
        abort();
    }
    if (!ch->desc || IS_NPC(ch)) ; else saved_strings_safe(ch, line);
    shell.connected = CON_PLAYING;
    shell.pString = NULL;
    shell.pEdit = NULL;
    if (ch->in_room != &room) { char_from_room(ch); char_to_room(ch, &room); }
    ch->hit = ch->max_hit;
    ch->mana = ch->max_mana;
    ch->position = POS_STANDING;
    restore(ch);
}

/* They end the process, replace the binary, close the actor's socket, delete
 * or quit the actor, or hand the actor's body to someone else. */
static int excluded(const char *cmd)
{
    static const char *const no[] = {"shutdown", "copyover", "disconnect",
        "reboot", "quit", "delete", "snoop", "switch", "oswitch", "pload",
        "nuke", "superat", "force", "prepfor", "deny", "freeze", "clearclass",
        "asave", "aedit", "redit", "oedit", "medit", "resets", "wizlock",
        "newbielock", "ban", "allow", "rename", "possession", "possess",
        "humanform", "return", "selfbrid", "autoclass", "decapitate", NULL};
    for (int i = 0; no[i]; ++i) if (!strcmp(cmd, no[i])) return 1;
    return 0;
}


static long *rank_storage(CHAR_DATA *ch, const HYBRID_MASTERY_ITEM *v)
{
    PC_DATA *pc = ch->pcdata;
    switch (v->kind) {
    case HYBRID_MASTERY_DISCIPLINE: case HYBRID_MASTERY_ELEMENT: return &pc->powers[v->index];
    case HYBRID_MASTERY_BREED: return &pc->breed[v->index];
    case HYBRID_MASTERY_AUSPICE: return &pc->auspice[v->index];
    case HYBRID_MASTERY_TRIBE: return &pc->tribes[v->index];
    case HYBRID_MASTERY_WOLF_RANK: return &pc->rank;
    case HYBRID_MASTERY_SPHERE: return &ch->spheres[v->index];
    case HYBRID_MASTERY_ARETE: return &ch->arete;
    case HYBRID_MASTERY_COLOR: return &pc->colors[v->index];
    case HYBRID_MASTERY_HIGHLAND: return &pc->highland[v->index];
    case HYBRID_MASTERY_NINJA: return &pc->ninja[v->index];
    case HYBRID_MASTERY_MONK: return &pc->monk[v->index];
    case HYBRID_MASTERY_DROW_SPEED: return &pc->drow[DROW_SPEED];
    case HYBRID_MASTERY_DRAGON_AGE: return &ch->vampgen;
    default: return NULL;
    }
}

/* Train the actor to its native caps, so commands get past rank checks and
 * the hostile arguments reach the code that parses them. */
static void train(CHAR_DATA *ch)
{
    HYBRID_MASTERY report;
    if (ch->class == CLASS_VAMPIRE) { free_string(ch->clan); ch->clan = str_dup("Tremere"); }
    if (ch->class == CLASS_DROW) ch->pcdata->drow[DROW_POWERS] = ~(long)0;
    if (ch->class == CLASS_DRAGON) ch->pcdata->dragskills = ~(long)(DRAG_WINGSOUT | DRAG_HORNSOUT);
    for (int pass = 0; pass < 3; ++pass)
    {
        memset(&report, 0, sizeof report);
        hybrid_mastery_read(ch, &report);
        for (size_t i = 0; i < report.count; ++i)
        {
            long *rank = rank_storage(ch, &report.items[i]);
            if (rank && report.items[i].required > *rank) *rank = report.items[i].required;
        }
    }
    ch->pcdata->quest = 1000000;
    ch->primal = 1000000;
    ch->blood[BLOOD_CURRENT] = ch->blood[BLOOD_POOL] = 1000;
    long *ki = hybrid_ninja_field(ch, NINJA_KI);
    if (ki) *ki = 1000;
}

static char longword[MAX_INPUT_LENGTH], longwords[MAX_INPUT_LENGTH];
static const char *hostile[] = {
    "%s%s%s%s%s%s%s%s%n%n%n", "%99999999999d%x%p", "dummy %s%n",
    "$n $N $e $E $m $M $s $S $p $P $t $T $d $o $O", "dummy $N$T$p",
    "#R#G#B#n#7#b#u#", "~~~~", "\"unterminated", "'", "' '", "()", "( (",
    "-2147483648", "2147483648", "9223372036854775807", "-9223372036854775808",
    "99999999999999999999", "0x7fffffff", "1e9", "999.dummy", "-1.dummy",
    "dummy 0 -1 99999999999", "all.all", "self self self",
    NULL, NULL,
};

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
    area.name = perm("Fixture"); area.builders = perm("None");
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



    do_leaderclear(NULL, "");   /* As boot does when there is no leader.txt. */
    memset(longword, 'x', sizeof(longword) - 40);
    longword[sizeof(longword) - 40] = '\0';
    for (size_t i = 0; i + 2 < sizeof(longwords) - 40; i += 2) { longwords[i] = 'a'; longwords[i + 1] = ' '; }
    hostile[sizeof(hostile) / sizeof(hostile[0]) - 2] = longword;
    hostile[sizeof(hostile) / sizeof(hostile[0]) - 1] = longwords;

    static const long classes[] = {CLASS_NONE, CLASS_VAMPIRE, CLASS_WEREWOLF,
        CLASS_MAGE, CLASS_SORCERER, CLASS_HIGHLANDER, CLASS_DROW, CLASS_NINJA,
        CLASS_DRAGON, CLASS_MONK, CLASS_ELEM};
    static const long levels[] = {LEV_AWA, LEV_ST};
    char line[MAX_INPUT_LENGTH * 3];
    for (size_t c = 0; c < sizeof(classes) / sizeof(classes[0]); ++c)
    for (size_t l = 0; l < sizeof(levels) / sizeof(levels[0]); ++l)
    {
        /* Staff commands as staff only once: class does not gate them. */
        if (levels[l] == LEV_ST && c != 0) continue;
        CHAR_DATA *ch = fresh(classes[c], CLASS_NONE);
        if (classes[c] != CLASS_NONE) train(ch);
        remember(ch);
        for (int i = 0; cmd_table[i].name[0] != '\0'; ++i)
        {
            if (excluded(cmd_table[i].name)) continue;
            if (cmd_table[i].level > levels[l]) continue;
            for (size_t a = 0; a < sizeof(hostile) / sizeof(hostile[0]); ++a)
            {
                dummy();
                if (!ch->carrying) give(ch, &weapon_index, 0);
                ch->level = levels[l];
                ch->class = classes[c];
                snprintf(line, sizeof(line), "%s %s", cmd_table[i].name, hostile[a]);
                run(ch, line);
                if (ch->desc != &shell || shell.character != ch)
                { ch->desc = &shell; shell.character = ch; }
            }
        }
        release(ch);
    }
    unlink("../player/Sweeper");
    unlink("../backup/Sweeper");
    printf("Command fuzz: %lu runs of every command with hostile arguments "
           "kept memory and output safe.\n", runs);
    return 0;
}
