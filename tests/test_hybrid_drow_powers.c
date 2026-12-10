/* Secondary Drow completion: skip disc on the owned record, Drow points paid
 * and earned in the hybrid's own pool, crafting, relic gear, Dimensional Door,
 * Summon Spider, Might, dual wield, Spider Bite, upkeep list, sign, meditation. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
extern void dp_gain(CHAR_DATA *ch, CHAR_DATA *victim);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA bolt_index, relic_index;
static MOB_INDEX_DATA spider_index, dummy_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentdrowfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Drowfixture");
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

/* Secondary Drow powers and points live in the record, never native fields. */
static void learn(CHAR_DATA *ch, long powers, long dp)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    s->secondary_progression.drow[DROW_POWERS] = powers;
    s->secondary_classpoints[CP_CURRENT] = dp;
    s->secondary_classpoints[CP_TOTAL] = dp;
    assert(hybrid_state_valid(s));
}

static CHAR_DATA *mob(MOB_INDEX_DATA *index, ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(index);
    char_to_room(m, where);
    return m;
}

static void skip_disc(void)
{
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_DROW);
    learn(ch, 0, 0);
    run(ch, "skipdisc");
    assert(strstr(output, "obtain skip disc first") && !IS_AFFECTED(ch, AFF_FLYING));
    learn(ch, DROW_SKIP, 0);
    run(ch, "skipdisc");
    assert(strstr(output, "leap onto") && IS_AFFECTED(ch, AFF_FLYING));
    assert(hybrid_state_valid(&ch->pcdata->hybrid));
    assert(!IS_SET(ch->pcdata->drow[DROW_POWERS], DROW_DISC));   /* native untouched */
    run(ch, "skipdisc");
    assert(strstr(output, "leap off") && !IS_AFFECTED(ch, AFF_FLYING));
    release(ch);

    ch = fresh(CLASS_SORCERER, CLASS_MONK);
    run(ch, "skipdisc");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 6;
}

static void points_and_crafting(void)
{
    /* A Dragon original's native points never pay for Drow crafting. */
    CHAR_DATA *ch = fresh(CLASS_DRAGON, CLASS_DROW);
    learn(ch, 0, 50);
    ch->pcdata->classpoints[CP_CURRENT] = 100000;
    run(ch, "drowarmor bolts 1");
    assert(strstr(output, "not have enough") && ch->carrying == NULL);
    learn(ch, 0, 300);
    run(ch, "drowarmor bolts 2");
    assert(ch->carrying && ch->carrying->pIndexData == &bolt_index);
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT] == 100);
    assert(ch->pcdata->classpoints[CP_CURRENT] == 100000);
    run(ch, "shoot north");
    assert(strstr(output, "at least 500 dp"));

    /* Kills fill both class-point parents from one roll. */
    exp_info.bit = 0;
    exp_info.exp = 100;
    CHAR_DATA *rat = mob(&dummy_index, &room);
    rat->level = 40;
    long native = ch->pcdata->classpoints[CP_CURRENT];
    long secondary = ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT];
    long lifetime = ch->pcdata->hybrid.secondary_classpoints[CP_TOTAL];
    dp_gain(ch, rat);
    assert(ch->pcdata->classpoints[CP_CURRENT] == native + 40);
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT] == secondary + 40);
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_TOTAL] == lifetime + 40);
    extract_char(rat, TRUE);
    release(ch);

    /* A Sorcerer original has no native points; only the Drow pool grows. */
    ch = fresh(CLASS_SORCERER, CLASS_DROW);
    learn(ch, 0, 0);
    rat = mob(&dummy_index, &room);
    rat->level = 40;
    dp_gain(ch, rat);
    assert(ch->pcdata->classpoints[CP_CURRENT] == 0);
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT] == 40);
    extract_char(rat, TRUE);
    release(ch);

    ch = fresh(CLASS_SORCERER, CLASS_MONK);
    rat = mob(&dummy_index, &room);
    rat->level = 40;
    dp_gain(ch, rat);
    assert(ch->pcdata->classpoints[CP_CURRENT] == 0);
    extract_char(rat, TRUE);
    release(ch);
    checks += 12;
}

static void relic_gear(void)
{
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_DROW);
    learn(ch, 0, 0);
    long atm = ch->pcdata->atm;
    OBJ_DATA *relic = create_object(&relic_index, 50);
    assert(IS_SET(relic->spectype, SITEM_DROW));
    obj_to_char(relic, ch);
    equip_char(ch, relic, WEAR_NECK_1);
    assert(relic->wear_loc == WEAR_NECK_1 && ch->pcdata->atm == atm + 10);
    unequip_char(ch, relic);
    assert(ch->pcdata->atm == atm);
    release(ch);

    ch = fresh(CLASS_MONK, CLASS_NINJA);
    relic = create_object(&relic_index, 50);
    obj_to_char(relic, ch);
    equip_char(ch, relic, WEAR_NECK_1);
    assert(relic->wear_loc == WEAR_NONE && strstr(output, "zapped"));
    release(ch);
    checks += 4;
}

static void door_and_spider(void)
{
    static ROOM_INDEX_DATA far;
    far.vnum = 901; far.area = &area; far.name = "Far fixture"; far.description = "";
    far.light = 1;
    room_index_hash[901 % MAX_KEY_HASH] = &far;
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_DROW);
    learn(ch, DROW_SPIDER, 0);
    CHAR_DATA *target = mob(&dummy_index, &far);
    run(ch, "dimensiondoor dummy");
    assert(ch->in_room == &far);
    char_from_room(ch);
    char_to_room(ch, &room);
    extract_char(target, TRUE);

    run(ch, "summonspider");
    assert(ch->pcdata->followers == 1);
    CHAR_DATA *spider = NULL;
    for (CHAR_DATA *w = room.people; w; w = w->next_in_room)
        if (IS_NPC(w) && w->pIndexData == &spider_index) spider = w;
    assert(spider != NULL && !str_cmp(spider->lord, "Drowfixture"));
    extract_char(spider, TRUE);
    ch->pcdata->followers = 0;
    release(ch);

    ch = fresh(CLASS_SORCERER, CLASS_MONK);
    run(ch, "dimensiondoor dummy");
    assert(strstr(output, "Huh?"));
    run(ch, "summonspider");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 5;
}

static void combat_powers(void)
{
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_DROW);
    learn(ch, DROW_MIGHT, 0);
    assert(class_weapon_damage(ch, 1000) == 2500);
    learn(ch, 0, 0);
    assert(class_weapon_damage(ch, 1000) == 1000);

    /* Dual wield puts a second weapon in the off hand. */
    learn(ch, DROW_DUALWIELD, 0);
    ch->style[0] = STYLE_ONEHAND;
    OBJ_DATA *w1 = create_object(&bolt_index, 0), *w2 = create_object(&bolt_index, 0);
    w1->item_type = w2->item_type = ITEM_WEAPON;
    w1->wear_flags = w2->wear_flags = ITEM_TAKE | ITEM_WEAR_HOLD;
    obj_to_char(w1, ch); obj_to_char(w2, ch);
    equip_char(ch, w1, WEAR_WEAPON);
    wear_obj(ch, w2, TRUE);
    assert(w2->wear_loc == WEAR_HOLD);

    /* Spider Bite adds a fang attack. */
    unequip_char(ch, w1); unequip_char(ch, w2);
    learn(ch, DROW_BITE, 0);
    ch->style[0] = STYLE_UNARMED;
    CHAR_DATA *dummy = mob(&dummy_index, &room);
    int fangs = 0;
    for (int round = 0; round < 60 && !fangs; ++round)
    {
        dummy->hit = dummy->max_hit = 1000000000;
        dummy->position = POS_STANDING;
        shell.outtop = 0; output[0] = '\0';
        multi_hit(ch, dummy);
        output[shell.outtop] = '\0';
        if (strstr(output, "spider fangs")) fangs = 1;
        stop_fighting(ch, TRUE);
        ch->wait = 0;
    }
    assert(fangs);
    extract_char(dummy, TRUE);
    release(ch);
    checks += 5;
}

static void social_and_upkeep(void)
{
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_DROW);
    learn(ch, DROW_ACID | DROW_TOUGH, 0);
    ch->pcdata->hybrid.secondary_progression.drow[DROW_SPEED] = 2;
    assert(hybrid_state_valid(&ch->pcdata->hybrid));
    run(ch, "drowupkeep");
    assert(strstr(output, "Acid bolt") && strstr(output, "Toughness") && strstr(output, "Speed 2"));
    learn(ch, DROW_ACID | DROW_TOUGH, 77);
    ch->pcdata->classpoints[CP_CURRENT] = 5;
    run(ch, "score");
    assert(strstr(output, "You currently have 77 drow points"));
    run(ch, "sign hello");
    assert(!strstr(output, "aren't on that channel"));
    run(ch, "meditate");
    assert(!strstr(output, "correct state of mind"));
    release(ch);
    /* Every completed power can be learned through selfbrid drow. */
    ch = fresh(CLASS_SORCERER, CLASS_DROW);
    learn(ch, 0, 8000);
    run(ch, "selfbrid drow might learn");
    assert(hybrid_power_drow(ch, DROW_MIGHT));
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT] == 0);
    release(ch);
    unlink("../player/Drowfixture");
    unlink("../backup/Drowfixture");

    ch = fresh(CLASS_SORCERER, CLASS_HIGHLANDER);
    run(ch, "sign hello");
    assert(strstr(output, "aren't on that channel"));
    release(ch);
    checks += 7;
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
    char cwd[4096], root[] = "/tmp/anathema-drow-powers-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = "Underdark fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    bolt_index.vnum = OBJ_VNUM_DROW_BOLT;
    bolt_index.item_type = ITEM_AMMO;
    bolt_index.wear_flags = ITEM_TAKE;
    bolt_index.name = perm("bolt"); bolt_index.short_descr = perm("a drow bolt");
    bolt_index.description = perm("A bolt lies here.");
    obj_index_hash[bolt_index.vnum % MAX_KEY_HASH] = &bolt_index;
    relic_index.vnum = 29651;                 /* Drow relic range */
    relic_index.item_type = ITEM_ARMOR;
    relic_index.wear_flags = ITEM_TAKE | ITEM_WEAR_NECK;
    relic_index.name = perm("amulet"); relic_index.short_descr = perm("a drow amulet");
    relic_index.description = perm("An amulet lies here.");
    obj_index_hash[relic_index.vnum % MAX_KEY_HASH] = &relic_index;
    spider_index.vnum = MOB_VNUM_GUARDIAN;
    spider_index.player_name = perm("spider"); spider_index.short_descr = perm("a spider");
    spider_index.long_descr = perm("A spider is here."); spider_index.description = perm("");
    spider_index.act = ACT_IS_NPC; spider_index.level = 10;
    mob_index_hash[spider_index.vnum % MAX_KEY_HASH] = &spider_index;
    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    skip_disc();
    points_and_crafting();
    relic_gear();
    door_and_spider();
    combat_powers();
    social_and_upkeep();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Drow: %u checks passed (skip disc flight, owned points, "
           "crafting, kill income, relic gear, door, spider, Might, dual wield, "
           "bite, upkeep list, score, sign, meditation).\n", checks);
    return 0;
}
