/* Security regressions: commanded input cannot borrow a staff member's
 * trust, account commands need the player's own input, description
 * templates are never printf formats, bans match numeric addresses, and the
 * login guard limits pending logins, locks out password guessing and
 * expires idle login prompts. */
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "login_guard.h"
#include "classes/hybrid/access.h"
extern char *string_space, *top_string;
extern void init_mm(void);
extern bool wizlock;
void mummify_corpse(CHAR_DATA *ch, OBJ_DATA *obj);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[65536];
static OBJ_INDEX_DATA money_one, money_some, corpse_pc;

static char *perm(const char *text)
{
    char *copy = top_string;
    strcpy(copy, text);
    top_string += strlen(text) + 1;
    return copy;
}

static CHAR_DATA *loaded(const char *name, long class, long level)
{
    DESCRIPTOR_DATA scratch;
    memset(&scratch, 0, sizeof scratch);
    assert(!load_char_obj(&scratch, "Absentsecurityfixture"));
    CHAR_DATA *ch = scratch.character;
    free_string(ch->name);
    ch->name = str_dup(name);
    ch->desc = NULL;
    ch->class = class;
    ch->level = level;
    ch->position = POS_STANDING;
    ch->hit = ch->max_hit = 10000;
    char_to_room(ch, &room);
    ch->next = char_list;
    char_list = ch;
    return ch;
}

static int in_room_check(CHAR_DATA *ch) { return ch->in_room == &room; }

static void typed(CHAR_DATA *ch, const char *line)
{
    shell.outtop = 0;
    output[0] = '\0';
    snprintf(shell.incomm, sizeof shell.incomm, "%s", line);
    ch->wait = 0;
    interpret(ch, shell.incomm);
    shell.incomm[0] = '\0';
}

static void commanded_input(void)
{
    CHAR_DATA *elder = loaded("Elder", CLASS_VAMPIRE, LEV_AWA);
    memset(&shell, 0, sizeof shell);
    shell.outbuf = output;
    shell.outsize = sizeof output;
    shell.connected = CON_PLAYING;
    shell.character = elder;
    elder->desc = &shell;
    free_string(elder->clan); elder->clan = str_dup("Tremere");
    elder->vampgen = 3;

    /* A staff member who plays a weaker vampire of the same clan. */
    CHAR_DATA *staff = loaded("Staffer", CLASS_VAMPIRE, LEV_IMP);
    free_string(staff->clan); staff->clan = str_dup("Tremere");
    staff->vampgen = 6;

    wizlock = FALSE;
    typed(elder, "order all wizlock");
    assert(!wizlock);                      /* Used to wizlock the game. */

    /* Lovers can be ordered, but not into account-level commands. */
    free_string(staff->pcdata->love); staff->pcdata->love = str_dup("Elder");
    staff->level = LEV_AWA;
    interpret_as(elder, staff, "password a b");
    interpret_as(elder, staff, "delete secret");
    interpret_as(elder, staff, "selfbrid convert x");
    interpret_as(elder, staff, "autoclass vampire");
    assert(staff->class == CLASS_VAMPIRE && in_room_check(staff));

    /* A ceiling never rises inside a nested command. */
    staff->level = LEV_ST;
    wizlock = FALSE;
    interpret_as(elder, staff, "wizlock");
    assert(!wizlock);
    /* Staff typing it themselves still works. */
    interpret(staff, "wizlock");
    assert(wizlock);
    wizlock = FALSE;

    /* Mastery orders a lower-ranked werewolf, staff included. */
    CHAR_DATA *alpha = elder;
    alpha->class = CLASS_WEREWOLF;
    alpha->pcdata->tribes[TRIBE_SILVER_FANGS] = 5;
    alpha->pcdata->rank = 6;
    staff->class = CLASS_WEREWOLF;
    staff->pcdata->rank = 1;
    staff->level = LEV_IMP;
    typed(alpha, "mastery Staffer wizlock");
    assert(!wizlock);
}

static void templates(void)
{
    char buf[128];
    fill_template(buf, sizeof buf, "%d gold coins", NULL, 42);
    assert(!strcmp(buf, "42 gold coins"));
    fill_template(buf, sizeof buf, "the corpse of %s", "Bob", 0);
    assert(!strcmp(buf, "the corpse of Bob"));
    /* Hostile templates: no conversion beyond the one expected. */
    fill_template(buf, sizeof buf, "%n%s%s%p%x%99999d %li", "A", 7);
    assert(!strcmp(buf, "%nA%s%p%x7 %li") || !strcmp(buf, "%nA%s%p%x%99999d 7"));
    fill_template(buf, 8, "%s", "longer than the buffer", 0);
    assert(strlen(buf) == 7);

    /* The real callers, with a builder-set template full of conversions. */
    money_some.short_descr = perm("%n%n%n%s%s%s %d coins");
    OBJ_DATA *money = create_money(5);
    assert(strstr(money->short_descr, "5") && strstr(money->short_descr, "%n"));
    extract_obj(money);

    CHAR_DATA *victim = char_list;
    OBJ_DATA *corpse = create_object(&corpse_pc, 0);
    free_string(corpse->short_descr); corpse->short_descr = str_dup("%n%n the corpse of %s %s");
    free_string(corpse->description); corpse->description = str_dup("%s%n%n");
    obj_to_room(corpse, &room);
    mummify_corpse(victim, corpse);
    assert(strstr(corpse->short_descr, "%n") && strstr(corpse->short_descr, victim->name));
}

static void bans(void)
{
    assert(login_ban_matches("10.1.2.3", "10.1.2.3"));
    assert(login_ban_matches("10.1.2", "10.1.2.3"));
    assert(login_ban_matches("10.1.2.", "10.1.2.3"));
    assert(!login_ban_matches("10.1.2", "10.1.20.3"));   /* Octet boundary. */
    assert(!login_ban_matches("1.2.3.4", "11.2.3.4"));    /* No suffix matching. */
    assert(!login_ban_matches("evil.example.com", "10.1.2.3"));
    assert(!login_ban_matches("", "10.1.2.3"));
}

static DESCRIPTOR_DATA pending[LOGIN_PENDING_PER_HOST + 1];
static char pending_out[LOGIN_PENDING_PER_HOST + 1][256];

static void login_guard(void)
{
    login_guard_reset();
    descriptor_list = NULL;
    /* Pending logins per address. */
    for (int i = 0; i < LOGIN_PENDING_PER_HOST; ++i)
    {
        assert(login_admit("192.0.2.7"));
        int pair[2];
        assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
        close(pair[1]);
        memset(&pending[i], 0, sizeof pending[i]);
        pending[i].descriptor = pair[0];
        pending[i].host = str_dup("192.0.2.7");
        pending[i].connected = CON_GET_NAME;
        pending[i].outsize = 256;
        pending[i].outbuf = alloc_mem(256);
        pending[i].login_activity = 1000;
        pending[i].next = descriptor_list;
        descriptor_list = &pending[i];
    }
    assert(!login_admit("192.0.2.7"));
    assert(login_admit("192.0.2.8"));                    /* Other addresses unaffected. */
    /* A player already in the game does not count against the address. */
    pending[0].connected = CON_PLAYING;
    assert(login_admit("192.0.2.7"));
    pending[0].connected = CON_GET_NAME;

    /* Idle login prompts close after the limit; fresh ones stay. */
    pending[1].login_activity = 1000 + LOGIN_IDLE_SECONDS;
    login_expire_idle(1000 + LOGIN_IDLE_SECONDS);
    int left = 0;
    for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) ++left;
    assert(left == 1 && descriptor_list == &pending[1]);
    close_socket(&pending[1]);
    assert(descriptor_list == NULL);

    /* Password guessing locks the address for a while. */
    time_t now = 5000;
    for (int i = 0; i < LOGIN_FAILURE_LIMIT - 1; ++i)
    {
        login_failed("198.51.100.4", now + i);
        assert(!login_locked("198.51.100.4", now + i));
    }
    login_failed("198.51.100.4", now + 10);
    assert(login_locked("198.51.100.4", now + 11));
    assert(!login_locked("198.51.100.5", now + 11));
    assert(!login_locked("198.51.100.4", now + 10 + LOGIN_LOCKOUT_SECONDS));
    /* Failures spread beyond the window never lock; a success clears. */
    for (int i = 0; i < LOGIN_FAILURE_LIMIT * 2; ++i)
        login_failed("203.0.113.9", 20000 + (time_t)i * (LOGIN_FAILURE_WINDOW / 2 + 1));
    assert(!login_locked("203.0.113.9", 20000 + (time_t)LOGIN_FAILURE_LIMIT * 2 * LOGIN_FAILURE_WINDOW));
    for (int i = 0; i < LOGIN_FAILURE_LIMIT - 1; ++i) login_failed("203.0.113.10", 30000);
    login_succeeded("203.0.113.10");
    login_failed("203.0.113.10", 30001);
    assert(!login_locked("203.0.113.10", 30002));
    /* Many addresses cannot grow the table without bound. */
    char ip[32];
    for (int i = 0; i < 5000; ++i)
    {
        snprintf(ip, sizeof ip, "10.%d.%d.1", i / 250, i % 250);
        login_failed(ip, 40000 + i);
    }
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);  /* As the server does. */
    char root[] = "/tmp/anathema-security-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = perm("Security fixture");
    room.description = perm("");
    room_index_hash[900 % MAX_KEY_HASH] = &room;
    area.name = perm("Fixture"); area.builders = perm("None"); area.filename = perm("fixture.are");
    area_first = &area;
    struct { OBJ_INDEX_DATA *index; long vnum; const char *s; long type; } protos[] = {
        {&money_one, OBJ_VNUM_MONEY_ONE, "a gold coin", ITEM_MONEY},
        {&money_some, OBJ_VNUM_MONEY_SOME, "%d gold coins", ITEM_MONEY},
        {&corpse_pc, OBJ_VNUM_CORPSE_PC, "the corpse of %s", ITEM_CORPSE_PC},
    };
    for (size_t i = 0; i < sizeof protos / sizeof protos[0]; ++i)
    {
        OBJ_INDEX_DATA *o = protos[i].index;
        o->vnum = protos[i].vnum; o->name = perm("thing");
        o->short_descr = perm(protos[i].s); o->description = perm("It lies here.");
        o->item_type = protos[i].type;
        o->next = obj_index_hash[o->vnum % MAX_KEY_HASH];
        obj_index_hash[o->vnum % MAX_KEY_HASH] = o;
    }

    commanded_input();
    templates();
    bans();
    login_guard();
    puts("security: commanded-input ceiling, account commands, templates, bans and login guard passed");
    return 0;
}
