/* OLC: builder permissions, editor commands, resets, shops and a real
 * save -> load -> save round trip of an area file. Run under the sanitizers:
 * the old editors wrote value[-1], walked freed lists and overflowed buffers. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
extern char *string_space, *top_string;
extern void init_mm(void);
extern bool fBootDb;
extern char strArea[MAX_INPUT_LENGTH];
void new_load_area(FILE *fp);
void load_mobiles(FILE *fp);
void load_objects(FILE *fp);
void load_rooms(FILE *fp);
void load_resets(FILE *fp);
void load_shops(FILE *fp);
void load_specials(FILE *fp);
bool save_area(AREA_DATA *pArea);
void do_aedit(CHAR_DATA *, char *);
void do_redit(CHAR_DATA *, char *);
void do_oedit(CHAR_DATA *, char *);
void do_medit(CHAR_DATA *, char *);
void do_resets(CHAR_DATA *, char *);
void do_rshow(CHAR_DATA *, char *);
void do_mshow(CHAR_DATA *, char *);

static AREA_DATA mine, theirs;
static ROOM_INDEX_DATA home, away;
static DESCRIPTOR_DATA shell;
static char output[65536];

static char *perm(const char *text)
{
    char *copy = top_string;
    strcpy(copy, text);
    top_string += strlen(text) + 1;
    return copy;
}

static void clear_output(void) { output[0] = '\0'; shell.outtop = 0; }
static bool said(const char *text) { return strstr(output, text) != NULL; }

/* Run one editor line the way comm.c does. */
static void line(CHAR_DATA *ch, const char *text)
{
    char buf[MAX_STRING_LENGTH];
    snprintf(buf, sizeof buf, "%s", text);
    clear_output();
    if (shell.pString) { string_add(ch, buf); return; }
    switch (shell.connected)
    {
    case CON_AEDITOR: aedit(ch, buf); break;
    case CON_REDITOR: redit(ch, buf); break;
    case CON_OEDITOR: oedit(ch, buf); break;
    case CON_MEDITOR: medit(ch, buf); break;
    default: interpret(ch, buf); break;
    }
}

static void room_setup(ROOM_INDEX_DATA *r, AREA_DATA *a, long vnum)
{
    r->vnum = vnum; r->area = a;
    r->name = perm("A room"); r->description = perm("");
    r->next = room_index_hash[vnum % MAX_KEY_HASH];
    room_index_hash[vnum % MAX_KEY_HASH] = r;
}

static CHAR_DATA *builder(const char *name)
{
    memset(&shell, 0, sizeof(shell));
    assert(!load_char_obj(&shell, "Absentolcfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup(name);
    ch->desc = &shell;
    shell.connected = CON_PLAYING;
    shell.outbuf = output;
    shell.outsize = sizeof(output);
    ch->level = LEV_BUI;
    ch->position = POS_STANDING;
    char_to_room(ch, &home);
    ch->next = char_list;
    char_list = ch;
    return ch;
}

static void permissions(CHAR_DATA *ch)
{
    /* Whole names only: "Al" is not "Alice". */
    mine.builders = str_dup("Alice Olcer");
    theirs.builders = str_dup("Alice");
    assert(olc_is_builder(ch, &mine));
    assert(!olc_is_builder(ch, &theirs));
    free_string(ch->name); ch->name = str_dup("Al");
    assert(!olc_is_builder(ch, &mine));
    free_string(ch->name); ch->name = str_dup("Olcer");
    free_string(theirs.builders); theirs.builders = str_dup("All");
    assert(olc_is_builder(ch, &theirs));
    free_string(theirs.builders); theirs.builders = str_dup("Someone");

    /* Opening another area's prototypes by vnum is refused. */
    clear_output();
    do_redit(ch, "2000");
    assert(said("cannot build") && shell.connected == CON_PLAYING && ch->in_room == &home);
    clear_output();
    do_oedit(ch, "create 2001");
    assert(said("cannot build") && get_obj_index(2001) == NULL);
    clear_output();
    do_medit(ch, "create 999999");
    assert(said("not assigned an area"));

    /* Walking into another area while editing carries no rights along. */
    do_redit(ch, "");
    assert(shell.connected == CON_REDITOR);
    char_from_room(ch); char_to_room(ch, &away);
    line(ch, "name Stolen");
    assert(said("cannot build") && !strcmp(away.name, "A room"));
    line(ch, "north link 1000");
    assert(said("cannot build") && away.exit[DIR_NORTH] == NULL);
    char_from_room(ch); char_to_room(ch, &home);
    line(ch, "done");
    assert(shell.connected == CON_PLAYING);

    /* A linked return exit in another builder's area needs their rights too. */
    do_redit(ch, "");
    line(ch, "east link 2000");
    assert(said("cannot build") && home.exit[DIR_EAST] == NULL && away.exit[DIR_WEST] == NULL);
    line(ch, "done");
}

static void editors(CHAR_DATA *ch)
{
    ROOM_INDEX_DATA *r;
    OBJ_INDEX_DATA *o;
    MOB_INDEX_DATA *m;

    do_redit(ch, "create 1001");
    assert(shell.connected == CON_REDITOR && (r = get_room_index(1001)) && ch->in_room == r);
    line(ch, "name A test hall");
    line(ch, "west dig 1002");
    assert(said("Exit linked") && r->exit[DIR_WEST] && r->exit[DIR_WEST]->to_room == get_room_index(1002));
    assert(get_room_index(1002)->exit[DIR_EAST]->to_room == r);
    line(ch, "west door");
    line(ch, "west pickproof");
    line(ch, "west locked");               /* Locked implies closed; both sides match. */
    assert(IS_SET(r->exit[DIR_WEST]->rs_flags, EX_CLOSED) && IS_SET(r->exit[DIR_WEST]->rs_flags, EX_LOCKED));
    assert(IS_SET(get_room_index(1002)->exit[DIR_EAST]->rs_flags, EX_LOCKED));
    assert(!IS_SET(get_room_index(1002)->exit[DIR_EAST]->rs_flags, EX_PICKPROOF));
    line(ch, "west closed");               /* Opening also unlocks, on both sides. */
    assert(!IS_SET(r->exit[DIR_WEST]->rs_flags, EX_CLOSED | EX_LOCKED));
    assert(!IS_SET(get_room_index(1002)->exit[DIR_EAST]->rs_flags, EX_CLOSED | EX_LOCKED));
    line(ch, "west locked");
    line(ch, "west name gate");
    line(ch, "north room 1");              /* No such room: no empty exit left behind. */
    assert(r->exit[DIR_NORTH] == NULL);
    line(ch, "ed add plaque");
    assert(shell.pString != NULL);
    line(ch, "First plaque."); line(ch, "@");
    line(ch, "ed add statue");
    line(ch, "A statue."); line(ch, "@");
    line(ch, "ed format nothing");
    assert(said("not found"));
    line(ch, "show");
    assert(said("A test hall") && said("plaque"));
    line(ch, "done");

    do_oedit(ch, "create 1001");
    assert(shell.connected == CON_OEDITOR && (o = get_obj_index(1001)));
    line(ch, "name rod test");
    line(ch, "short a test rod");
    line(ch, "long A test rod lies here.");
    line(ch, "wand");
    line(ch, "v0");                        /* Used to write value[-1]. */
    assert(said("Syntax:  value0"));
    line(ch, "v3 99999");                  /* Not a spell: still shown safely. */
    o->value[3] = 99999;
    line(ch, "show");
    assert(said("!BAD SPELL!"));
    line(ch, "v3 armor");
    assert(o->value[3] > 0);
    line(ch, "addaffect bogus 3");
    assert(said("Unknown affect location") && o->affected == NULL);
    line(ch, "addaffect hit 2");
    line(ch, "addaffect dam 5");
    line(ch, "ed add rune");
    line(ch, "Runes."); line(ch, "@");
    line(ch, "ed add grip");
    line(ch, "Leather."); line(ch, "@");
    line(ch, "weight 3");
    line(ch, "done");

    do_medit(ch, "create 1001");
    assert(shell.connected == CON_MEDITOR && (m = get_mob_index(1001)));
    line(ch, "name keeper test");
    line(ch, "short the keeper");
    line(ch, "long The keeper waits here.");
    line(ch, "level 57");
    line(ch, "female");
    line(ch, "cast_mage");
    assert(m->spec_fun != NULL && !strcmp(m->spec_name, "spec_cast_mage"));
    line(ch, "shop type 5 wand");          /* Slots are 0-4. */
    assert(m->pShop == NULL);
    line(ch, "shop type -1 wand");
    assert(m->pShop == NULL);
    for (int i = 0; i < 3; ++i)            /* Create/delete churn must stay clean. */
    {
        line(ch, "shop type 0 wand");
        assert(m->pShop && m->pShop->buy_type[0] == ITEM_WAND);
        line(ch, "shop delete");
        assert(m->pShop == NULL);
    }
    line(ch, "shop type 1 wand");
    line(ch, "shop hours 25 3");
    assert(said("Syntax") && m->pShop->open_hour == 0);
    line(ch, "shop hours 6 20");
    line(ch, "shop profit 120 80");
    clear_output();
    do_mshow(ch, "1001");
    if (!(said("Level: 57") && said("Description:") && said("Buys wands (slot 1)"))) { fputs(output, stderr); abort(); }
    line(ch, "done");

    /* Resets: validated, numbered, and they mark the area for saving. */
    REMOVE_BIT(mine.area_flags, AREA_CHANGED);
    clear_output(); do_resets(ch, "1 mob 9999");
    assert(said("No mobile") && mine.reset_first == NULL);
    clear_output(); do_resets(ch, "1 mob 1001 2");
    assert(said("Reset added") && IS_SET(mine.area_flags, AREA_CHANGED));
    clear_output(); do_resets(ch, "2 obj 1001 inv");
    clear_output(); do_resets(ch, "3 obj 1001 in 4242");
    assert(said("existing container"));
    clear_output(); do_resets(ch, "0 obj 1001 room");
    clear_output(); do_resets(ch, "");
    if (!(said(" 1- Loads the keeper") && said(" 3-    Loads a test rod (1001) in"))) { fputs(output, stderr); abort(); }
    clear_output(); do_resets(ch, "3 delete");
    assert(said("Reset deleted") && mine.reset_last->command == 'G');
    clear_output(); do_resets(ch, "0 obj 1001 room");
    assert(mine.reset_last->command == 'O');
    /* A broken reset is listed, not skipped. */
    mine.reset_last->arg1 = 4242;
    clear_output(); do_resets(ch, "");
    assert(said("Bad Object 4242"));
    mine.reset_last->arg1 = 1001;
}

static void area_commands(CHAR_DATA *ch)
{
    ch->level = LEV_IMP;
    do_aedit(ch, "");
    assert(shell.connected == CON_AEDITOR && shell.pEdit == &mine);
    line(ch, "builder Zed");
    assert(!strcmp(mine.builders, "Alice Olcer Zed"));
    line(ch, "builder Al");                /* Not a substring removal. */
    assert(!strcmp(mine.builders, "Alice Olcer Zed Al"));
    line(ch, "builder al");
    line(ch, "builder zed");
    assert(!strcmp(mine.builders, "Alice Olcer"));
    line(ch, "filename ../player/Olcer");
    assert(said("end with .are") && !strcmp(mine.filename, "olc.are"));
    line(ch, "filename away.are");
    assert(said("already uses") && !strcmp(mine.filename, "olc.are"));
    line(ch, "vnum 1500 1000");
    assert(said("must not exceed"));
    line(ch, "vnum 1050 2050");            /* Overlaps the other area. */
    assert(said("already assigned") && mine.lvnum == 1000 && mine.uvnum == 1099);
    line(ch, "uvnum 1199");
    assert(mine.uvnum == 1199);
    line(ch, "uvnum 1099");

    /* Creating areas keeps the list linked (area_last used to go stale). */
    AREA_DATA *saved_last = area_last;
    area_last = &theirs;
    line(ch, "create");
    AREA_DATA *one = shell.pEdit;
    line(ch, "create");
    AREA_DATA *two = shell.pEdit;
    assert(theirs.next == one && one->next == two && area_last == two);
    assert(strcmp(one->filename, two->filename) != 0);
    line(ch, "done");
    theirs.next = NULL;
    area_last = saved_last;
    ch->level = LEV_BUI;
}

static void load_file(const char *name)
{
    FILE *fp = fopen(name, "r");
    assert(fp);
    snprintf(strArea, sizeof strArea, "%s", name);
    fBootDb = TRUE;
    for (;;)
    {
        assert(fread_letter(fp) == '#');
        char *word = fread_word(fp);
        if (word[0] == '$') break;
        else if (!str_cmp(word, "AREADATA")) new_load_area(fp);
        else if (!str_cmp(word, "MOBILES"))  load_mobiles(fp);
        else if (!str_cmp(word, "OBJECTS"))  load_objects(fp);
        else if (!str_cmp(word, "ROOMS"))    load_rooms(fp);
        else if (!str_cmp(word, "SPECIALS")) load_specials(fp);
        else if (!str_cmp(word, "RESETS"))   load_resets(fp);
        else if (!str_cmp(word, "SHOPS"))    load_shops(fp);
        else assert(!"unknown section");
    }
    fBootDb = FALSE;
    fclose(fp);
}

static char *slurp(const char *name)
{
    FILE *fp = fopen(name, "r");
    assert(fp);
    static char data[2][65536];
    static int which;
    char *buf = data[which ^= 1];
    size_t n = fread(buf, 1, sizeof data[0] - 1, fp);
    buf[n] = '\0';
    fclose(fp);
    return buf;
}

static void round_trip(void)
{
    assert(save_area(&mine));
    char *first = slurp("olc.are");

    /* An unchanged area is not rewritten (same file, no new inode); a change
     * replaces it. */
    struct stat before, after;
    assert(stat("olc.are", &before) == 0);
    assert(save_area(&mine));
    assert(stat("olc.are", &after) == 0 && after.st_ino == before.st_ino);
    free_string(mine.name); mine.name = str_dup("Olc test changed");
    assert(save_area(&mine));
    assert(stat("olc.are", &after) == 0 && after.st_ino != before.st_ino);
    free_string(mine.name); mine.name = str_dup("Olc test");
    assert(save_area(&mine));
    first = slurp("olc.are");
    /* Vnum order, the room's two extra descriptions as entered. */
    assert(strstr(first, "#1001\n") < strstr(first, "#1002\n"));
    assert(strstr(first, "plaque") < strstr(first, "statue"));

    /* Forget the area and its prototypes, then load the file back. */
    memset(room_index_hash, 0, sizeof room_index_hash);
    memset(obj_index_hash, 0, sizeof obj_index_hash);
    memset(mob_index_hash, 0, sizeof mob_index_hash);
    area_first = area_last = NULL;
    load_file("olc.are");
    AREA_DATA *loaded = area_last;
    assert(loaded && !strcmp(loaded->name, "Olc test") && !strcmp(loaded->builders, "Alice Olcer"));
    assert(loaded->lvnum == 1000 && loaded->uvnum == 1099);

    MOB_INDEX_DATA *m = get_mob_index(1001);
    OBJ_INDEX_DATA *o = get_obj_index(1001);
    ROOM_INDEX_DATA *r = get_room_index(1001);
    assert(m && o && r);
    assert(m->level == 57);                /* No load-time fuzz drift. */
    assert(m->sex == SEX_FEMALE && m->spec_fun && m->pShop && m->pShop->buy_type[1] == ITEM_WAND);
    assert(m->pShop->open_hour == 6 && m->pShop->profit_buy == 120);
    assert(o->item_type == ITEM_WAND && o->value[3] > 0 && o->weight == 3);
    assert(o->affected && o->affected->location == APPLY_DAMROLL);
    assert(o->extra_descr && !strcmp(o->extra_descr->keyword, "grip"));
    assert(r->extra_descr && !strcmp(r->extra_descr->keyword, "statue"));
    EXIT_DATA *gate = r->exit[DIR_WEST];
    assert(gate && gate->vnum == 1002 && !strcmp(gate->keyword, "gate"));
    assert(IS_SET(gate->rs_flags, EX_ISDOOR) && IS_SET(gate->rs_flags, EX_PICKPROOF));
    /* Closed/locked doors survive a reboot (D resets used to be ignored). */
    assert(IS_SET(gate->rs_flags, EX_CLOSED) && IS_SET(gate->rs_flags, EX_LOCKED));
    assert(IS_SET(gate->exit_info, EX_LOCKED));
    EXIT_DATA *back = get_room_index(1002)->exit[DIR_EAST];
    assert(back && IS_SET(back->rs_flags, EX_LOCKED) && IS_SET(back->rs_flags, EX_ISDOOR));
    assert(loaded->reset_first && loaded->reset_first->command == 'M');

    /* Exits point at rooms by vnum until fix_exits; link them for the save. */
    for (int h = 0; h < MAX_KEY_HASH; ++h)
        for (ROOM_INDEX_DATA *x = room_index_hash[h]; x; x = x->next)
            for (int d = 0; d < MAX_DIR; ++d)
                if (x->exit[d]) x->exit[d]->to_room = get_room_index(x->exit[d]->vnum);

    /* Saving what was loaded gives the same file: no reordering, no drift. */
    free_string(loaded->filename);
    loaded->filename = str_dup("olc2.are");
    assert(save_area(loaded));
    assert(!strcmp(first, slurp("olc2.are")));

    /* A door line for an exit that is not a door is reported and skipped,
     * not a reason to stop the boot. */
    FILE *fp = fopen("bad.are", "w");
    assert(fp);
    fputs("#AREADATA\nName Bad~\nBuilders None~\nVNUMs 3000 3001\nEnd\n"
          "#ROOMS\n#3000\nPlain~\n~\n0 0 0\nD0\n~\n~\n0 0 3001\nS\n"
          "#3001\nOther~\n~\n0 0 0\nS\n#0\n"
          "#RESETS\nD 0 3000 0 2\nD 0 3999 1 1\nD 0 3001 9 1\nS\n#$\n", fp);
    assert(fclose(fp) == 0);
    load_file("bad.are");
    assert(get_room_index(3000)->exit[0]->rs_flags == 0);
}

int main(void)
{
    char root[] = "/tmp/anathema-olc-XXXXXX";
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
    for (long sn = 1; sn < MAX_SKILL && skill_table[sn].name; ++sn)
        if (skill_table[sn].pgsn) *skill_table[sn].pgsn = sn;

    mine.name = perm("Olc test"); mine.filename = perm("olc.are");
    mine.lvnum = 1000; mine.uvnum = 1099; mine.vnum = 0; mine.next = &theirs;
    theirs.name = perm("Theirs"); theirs.filename = perm("away.are");
    theirs.lvnum = 2000; theirs.uvnum = 2099; theirs.vnum = 1;
    area_first = &mine; area_last = &theirs;
    room_setup(&home, &mine, 1000);
    room_setup(&away, &theirs, 2000);

    CHAR_DATA *ch = builder("Olcer");
    permissions(ch);
    editors(ch);
    area_commands(ch);

    char_from_room(ch);
    char_list = NULL;
    ch->desc = NULL;
    free_char(ch);
    shell.character = NULL;

    round_trip();
    puts("olc: permissions, editors, shops, resets, aedit and save/load round trip passed");
    return 0;
}
