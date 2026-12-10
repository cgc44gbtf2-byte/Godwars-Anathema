/* Secondary Ninja completion: Ki, Michi and Harakiri in the hybrid's own
 * record; every Sora, Chikyu and Ningenno power; Orimasu on its own timer
 * (never a Vampire original's regeneration); gear, channel and trainer. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/resources.h"
extern void regen(CHAR_DATA *ch);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA belt_index, blade_index;
static MOB_INDEX_DATA dummy_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentninjafixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Ninjafixture");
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

/* Secondary Ninja ranks, Ki and focus live in the record only. */
static void train(CHAR_DATA *ch, long focus, long sora, long chikyu,
                  long ningenno, long ki)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    s->secondary_progression.full_branch = focus;
    s->secondary_progression.ninja[NINJA_SORA] = sora;
    s->secondary_progression.ninja[NINJA_CHIKYU] = chikyu;
    s->secondary_progression.ninja[NINJA_NINGENNO] = ningenno;
    s->secondary_progression.ninja[NINJA_KI] = ki;
    assert(hybrid_state_valid(s));
}
#define REC(ch) ((ch)->pcdata->hybrid.secondary_progression.ninja)

static CHAR_DATA *mob(ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    char_to_room(m, where);
    return m;
}

static void ki_powers(void)
{
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_NINJA);
    train(ch, NINJA_SORA, 0, 0, 0, 100);
    run(ch, "michi");
    assert(strstr(output, "Huh?"));
    train(ch, NINJA_SORA, 10, 0, 0, 300);

    /* Michi: the secondary's own rage, never pcdata->wolf. */
    long hr = char_hitroll(ch), dr = char_damroll(ch);
    run(ch, "michi");
    assert(ch->pcdata->hybrid.secondary_rage == 250 && ch->pcdata->wolf == 0);
    assert(REC(ch)[NINJA_KI] == 200 && ch->pcdata->ninja[NINJA_KI] == 0);
    assert(char_hitroll(ch) == hr + 250 && char_damroll(ch) == dr + 250);
    run(ch, "score");
    assert(strstr(output, "200 out of 300 Ki") && strstr(output, "Michi:  Affects Hitroll and Damroll by +250"));
    run(ch, "calm");
    assert(ch->pcdata->hybrid.secondary_rage == 0);

    /* Kakusu: Ki cost, the flag, and shadows hide from non-Ninjas. */
    run(ch, "kakusu");
    assert(IS_AFFECTED(ch, AFF_KAKUSU) && REC(ch)[NINJA_KI] == 180);
    CHAR_DATA *dummy = mob(&room);
    assert(!can_see(dummy, ch));
    SET_BIT(dummy->affected_by, AFF_KAKUSU);
    assert(can_see(ch, dummy));
    run(ch, "kakusu");
    assert(!IS_AFFECTED(ch, AFF_KAKUSU));

    /* Bomuzite puts the target to sleep for 20 Ki. */
    ch->wait = 0;
    run(ch, "bomuzite dummy");
    assert(dummy->position == POS_SLEEPING && REC(ch)[NINJA_KI] == 160);
    extract_char(dummy, TRUE);

    /* Mizotamouyo travels to a distant target. */
    static ROOM_INDEX_DATA far;
    far.vnum = 911; far.area = &area; far.name = "Far fixture";
    far.description = ""; far.light = 1;
    room_index_hash[911 % MAX_KEY_HASH] = &far;
    CHAR_DATA *target = mob(&far);
    run(ch, "mizotamouyo dummy");
    assert(ch->in_room == &far);
    char_from_room(ch);
    char_to_room(ch, &room);
    extract_char(target, TRUE);

    /* Heighten (Kanzuite) is free at Sora 4. */
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    release(ch);

    /* A Werewolf original's Calm is its own; secondary Michi just fades. */
    ch = fresh(CLASS_WEREWOLF, CLASS_NINJA);
    train(ch, NINJA_SORA, 4, 0, 0, 300);
    run(ch, "michi");
    assert(ch->pcdata->hybrid.secondary_rage == 100 && ch->pcdata->wolf == 0);
    run(ch, "calm");
    assert(ch->pcdata->hybrid.secondary_rage == 100);
    release(ch);

    ch = fresh(CLASS_MONK, CLASS_SORCERER);
    run(ch, "michi");
    assert(strstr(output, "Huh?"));
    run(ch, "kakusu");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 20;
}

static void chikyu_powers(void)
{
    /* Orimasu: the secondary's own timer; a Vampire original's
     * pcdata->regenerate (blood regeneration) is never touched. */
    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_NINJA);
    train(ch, NINJA_CHIKYU, 0, 10, 0, 300);
    run(ch, "orimasu");
    assert(hybrid_speed_timer(ch, CLASS_NINJA) == 10 && ch->pcdata->regenerate == 0);
    assert(REC(ch)[NINJA_KI] == 250);
    run(ch, "orimasu");
    assert(strstr(output, "already regenerating") && REC(ch)[NINJA_KI] == 250);
    ch->hit = 1000;
    regen(ch);
    assert(hybrid_speed_timer(ch, CLASS_NINJA) == 9 && ch->pcdata->regenerate == 0);

    /* Tsume never toggles a Vampire's own claws. */
    run(ch, "tsume");
    assert(strstr(output, "Huh?"));
    REC(ch)[NINJA_NINGENNO] = 1;
    run(ch, "tsume");
    assert(strstr(output, "already serve") && !IS_VAMPAFF(ch, VAM_CLAWS));

    /* Harakiri: the record's own ritual, worth +5 Strength. */
    ch->hit = ch->max_hit;
    long str = char_stat(ch, STAT_STR);
    run(ch, "harakiri");
    assert(REC(ch)[NINJA_HARAKIRI] > 0 && ch->pcdata->ninja[NINJA_HARAKIRI] == 0);
    assert(char_stat(ch, STAT_STR) == str + 5);
    release(ch);

    /* Tsumazuku trips the current opponent. */
    ch = fresh(CLASS_MONK, CLASS_NINJA);
    train(ch, NINJA_CHIKYU, 0, 8, 0, 300);
    CHAR_DATA *dummy = mob(&room);
    set_fighting(ch, dummy);
    run(ch, "tsumazuku");
    assert(strstr(output, "trip"));

    /* Mienaku: vanish from combat for 20 Ki through any open exit. */
    static ROOM_INDEX_DATA refuge;
    static EXIT_DATA exits[6];
    refuge.vnum = 912; refuge.area = &area; refuge.name = "Refuge fixture";
    refuge.description = ""; refuge.light = 1;
    room_index_hash[912 % MAX_KEY_HASH] = &refuge;
    for (int door = 0; door < 6; ++door)
    {
        exits[door].to_room = &refuge;
        exits[door].vnum = 912;
        exits[door].keyword = (char *)"";
        exits[door].description = (char *)"";
        room.exit[door] = &exits[door];
    }
    ch->wait = 0;
    assert(ch->fighting == dummy);
    run(ch, "mienaku");
    assert(ch->in_room == &refuge && ch->fighting == NULL);
    assert(REC(ch)[NINJA_KI] == 280);
    char_from_room(ch);
    char_to_room(ch, &room);
    for (int door = 0; door < 6; ++door) room.exit[door] = NULL;
    stop_fighting(dummy, TRUE);
    extract_char(dummy, TRUE);

    /* Chikyu multiplies weapon damage; the larger multiplier applies. */
    assert(class_weapon_damage(ch, 1000) == 2600);
    REC(ch)[NINJA_CHIKYU] = 0;
    assert(class_weapon_damage(ch, 1000) == 1000);

    /* Ninja gear: crafted from primal and quest points, worn unzapped. */
    REC(ch)[NINJA_CHIKYU] = 1;
    long primal = ch->primal;
    run(ch, "ninjaarmor belt");
    assert(ch->carrying && ch->carrying->pIndexData == &belt_index);
    assert(IS_SET(ch->carrying->spectype, SITEM_NINJA) && ch->primal == primal - 100);
    equip_char(ch, ch->carrying, WEAR_WAIST);
    assert(ch->carrying->wear_loc == WEAR_WAIST);
    release(ch);

    ch = fresh(CLASS_MONK, CLASS_HIGHLANDER);
    OBJ_DATA *belt = create_object(&belt_index, 50);
    obj_to_char(belt, ch);
    equip_char(ch, belt, WEAR_WAIST);
    assert(belt->wear_loc == WEAR_NONE && strstr(output, "zapped"));
    run(ch, "ninjaarmor belt");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 20;
}

static OBJ_DATA *blade(CHAR_DATA *ch)
{
    OBJ_DATA *o = create_object(&blade_index, 0);
    obj_to_char(o, ch);
    return o;
}

static void ningenno_powers(void)
{
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_NINJA);
    train(ch, NINJA_NINGENNO, 0, 0, 1, 300);
    run(ch, "tsume");
    assert(IS_VAMPAFF(ch, VAM_CLAWS));
    run(ch, "tsume");
    assert(!IS_VAMPAFF(ch, VAM_CLAWS));

    /* Shuurai needs a piercing weapon and Ningenno 4. */
    CHAR_DATA *dummy = mob(&room);
    OBJ_DATA *w1 = blade(ch);
    equip_char(ch, w1, WEAR_WEAPON);
    run(ch, "shuurai dummy");
    assert(strstr(output, "Huh?"));
    train(ch, NINJA_NINGENNO, 0, 0, 8, 300);
    ch->wait = 0;
    dummy->hit = dummy->max_hit = 1000000000;
    run(ch, "shuurai dummy");
    assert(!strstr(output, "Huh?") && ch->wait == 9);
    stop_fighting(ch, TRUE);
    ch->wait = 0;

    /* Tsuin Ittou: a second weapon goes to the off hand. */
    ch->style[0] = STYLE_ONEHAND;
    OBJ_DATA *w2 = blade(ch);
    wear_obj(ch, w2, TRUE);
    assert(w2->wear_loc == WEAR_HOLD);
    unequip_char(ch, w2);

    /* Hakunetsu: the Ningenno 10 backstab. */
    train(ch, NINJA_NINGENNO, 0, 0, 10, 300);
    ch->wait = 0;
    dummy->hit = dummy->max_hit = 1000000000;
    run(ch, "hakunetsu dummy");
    assert(!strstr(output, "Huh?") && ch->wait == 12);
    stop_fighting(ch, TRUE);
    ch->wait = 0;
    unequip_char(ch, w1);

    /* Shuriken: an extra thrown attack. */
    ch->style[0] = STYLE_UNARMED;
    int thrown = 0;
    for (int round = 0; round < 60 && !thrown; ++round)
    {
        dummy->hit = dummy->max_hit = 1000000000;
        dummy->position = POS_STANDING;
        shell.outtop = 0;
        multi_hit(ch, dummy);
        output[shell.outtop] = '\0';
        if (strstr(output, "shuriken")) thrown = 1;
        stop_fighting(ch, TRUE);
        ch->wait = 0;
    }
    assert(thrown);
    extract_char(dummy, TRUE);

    /* Channel, meditation and the secondary trainer. */
    run(ch, "mikt hello");
    assert(!strstr(output, "aren't on that channel"));
    run(ch, "meditate");
    assert(!strstr(output, "correct state of mind"));
    release(ch);

    ch = fresh(CLASS_MONK, CLASS_NINJA);
    run(ch, "selfbrid ninja");
    assert(strstr(output, "Secondary Ninja principles") && strstr(output, "Ki 0/300"));
    run(ch, "selfbrid ninja sora gain");
    assert(strstr(output, "Choose and confirm"));
    run(ch, "selfbrid ninja focus sora confirm");
    long primal = ch->primal;
    run(ch, "selfbrid ninja sora gain");
    assert(strstr(output, "lesson completed"));
    assert(REC(ch)[NINJA_SORA] == 1 && ch->primal == primal - 10);
    assert(ch->pcdata->ninja[NINJA_SORA] == 0);
    run(ch, "selfbrid ninja chikyu");
    assert(strstr(output, "0/5"));
    release(ch);
    unlink("../player/Ninjafixture");
    unlink("../backup/Ninjafixture");

    ch = fresh(CLASS_MONK, CLASS_HIGHLANDER);
    run(ch, "mikt hello");
    assert(strstr(output, "aren't on that channel"));
    release(ch);
    checks += 17;
}

static void ki_tick(void)
{
    /* The online tick: Ki grows, combat ends Kakusu, Michi decays. */
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_NINJA);
    train(ch, NINJA_SORA, 6, 0, 0, 100);
    run(ch, "kakusu");
    assert(IS_AFFECTED(ch, AFF_KAKUSU) && REC(ch)[NINJA_KI] == 80);
    hybrid_secondary_mobile_update(ch);
    assert(REC(ch)[NINJA_KI] == 80);
    ch->position = POS_FIGHTING;
    hybrid_secondary_mobile_update(ch);
    assert(!IS_AFFECTED(ch, AFF_KAKUSU) && REC(ch)[NINJA_KI] == 82);
    ch->position = POS_STANDING;
    release(ch);
    checks += 3;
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
    char cwd[4096], root[] = "/tmp/anathema-ninja-powers-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = "Dojo fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    belt_index.vnum = 29600;              /* Ninja relic range */
    belt_index.item_type = ITEM_ARMOR;
    belt_index.wear_flags = ITEM_TAKE | ITEM_WEAR_WAIST;
    belt_index.name = perm("belt"); belt_index.short_descr = perm("a ninja belt");
    belt_index.description = perm("A belt lies here.");
    obj_index_hash[belt_index.vnum % MAX_KEY_HASH] = &belt_index;
    blade_index.vnum = 30996;
    blade_index.item_type = ITEM_WEAPON;
    blade_index.wear_flags = ITEM_TAKE | ITEM_WEAR_HOLD;
    blade_index.value[1] = 10; blade_index.value[2] = 20;
    blade_index.value[3] = TYPE_PIERCE;
    blade_index.name = perm("blade"); blade_index.short_descr = perm("a tanto");
    blade_index.description = perm("A tanto lies here.");
    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    ki_powers();
    chikyu_powers();
    ningenno_powers();
    ki_tick();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Ninja: %u checks passed (Michi, Calm, Kakusu, shadow sight, "
           "Bomuzite, Mizotamouyo, Kanzuite, Orimasu, Tsume, Harakiri, Tsumazuku, "
           "Mienaku, Hakunetsu, "
           "Chikyu damage, gear, Shuurai, dual wield, Shuriken, channel, "
           "meditation, trainer, Ki tick).\n", checks);
    return 0;
}
