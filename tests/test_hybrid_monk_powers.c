/* Secondary Monk completion: Chimera Form (with its learned bonuses and
 * exclusivity against native forms), Invite Beast, Monk armor, Rejuvenation,
 * the non-compounding Arts multiplier, the Monk channel and meditation. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
extern void regen(CHAR_DATA *ch);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA armor_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentmonkfixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Monkfixture");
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

/* Secondary Monk ranks: 'focus' reaches 8, the other paths 4. */
static void ranks(CHAR_DATA *ch, long focus, long tech, long mantra, long art)
{
    HYBRID_PROGRESSION *p = &ch->pcdata->hybrid.secondary_progression;
    p->full_branch = focus;
    p->monk[MONK_TECH] = tech;
    p->monk[MONK_MANTRA] = mantra;
    p->monk[MONK_ART] = art;
    assert(hybrid_state_valid(&ch->pcdata->hybrid));
}

static void run(CHAR_DATA *ch, const char *line)
{
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", line);
    shell.outtop = 0;
    output[0] = '\0';
    interpret(ch, buf);
}

static void chimera(void)
{
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_MONK);
    ranks(ch, MONK_TECH, 7, 0, 0);
    run(ch, "chimera");
    assert(strstr(output, "Tech 8") && !IS_POLYAFF(ch, POLY_CHIMERA));

    ranks(ch, MONK_TECH, 8, 0, 0);
    long hr = char_hitroll(ch), dr = char_damroll(ch), ac = char_ac(ch);
    long cap = get_damcap(ch), avoid = avoidblow(ch);
    run(ch, "chimera");
    assert(IS_POLYAFF(ch, POLY_CHIMERA) && IS_AFFECTED(ch, AFF_POLYMORPH));
    assert(strstr(ch->morph, "Chimera"));
    assert(char_hitroll(ch) > hr && char_damroll(ch) > dr && char_ac(ch) != ac);
    assert(get_damcap(ch) == cap + 200 && avoidblow(ch) > avoid);
    run(ch, "chimera");
    assert(!IS_POLYAFF(ch, POLY_CHIMERA) && !IS_AFFECTED(ch, AFF_POLYMORPH));
    assert(char_hitroll(ch) == hr && get_damcap(ch) == cap);
    release(ch);

    /* No stacking on a native form: a polymorphed original is refused. */
    ch = fresh(CLASS_DRAGON, CLASS_MONK);
    ranks(ch, MONK_TECH, 8, 0, 0);
    SET_BIT(ch->affected_by, AFF_POLYMORPH);
    run(ch, "chimera");
    assert(strstr(output, "Not while polymorphed") && !IS_POLYAFF(ch, POLY_CHIMERA));
    REMOVE_BIT(ch->affected_by, AFF_POLYMORPH);
    release(ch);

    /* Unrelated hybrids cannot use it. */
    ch = fresh(CLASS_SORCERER, CLASS_NINJA);
    run(ch, "chimera");
    assert(strstr(output, "Huh?"));
    release(ch);
    checks += 10;
}

static void rage_shift_ends_chimera(void)
{
    CHAR_DATA *ch = fresh(CLASS_WEREWOLF, CLASS_MONK);
    ch->pcdata->rank = 2;
    ch->pcdata->hybrid.secondary_progression.monk[MONK_TECH] = 8;
    ch->pcdata->hybrid.secondary_progression.full_branch = MONK_TECH;
    assert(hybrid_state_valid(&ch->pcdata->hybrid));
    run(ch, "chimera");
    assert(IS_POLYAFF(ch, POLY_CHIMERA));
    ch->pcdata->wolf = 100;
    do_werewolf(ch, "");
    assert(!IS_POLYAFF(ch, POLY_CHIMERA));
    assert(IS_SET(ch->act, PLR_WOLFMAN));
    release(ch);
    checks += 2;
}

static void invite_and_armor(void)
{
    static MOB_INDEX_DATA beast_index;
    CHAR_DATA *ch = fresh(CLASS_DROW, CLASS_MONK);
    ranks(ch, MONK_TECH, 4, 0, 0);
    beast_index.vnum = 30995;
    beast_index.player_name = str_dup("beast");
    beast_index.short_descr = str_dup("a beast");
    beast_index.long_descr = str_dup("A beast is here.");
    beast_index.description = str_dup("");
    beast_index.act = ACT_IS_NPC;
    beast_index.level = 50;
    CHAR_DATA *beast = create_mobile(&beast_index);
    char_to_room(beast, &room);
    run(ch, "invite beast");
    assert(ch->pcdata->familiar == beast && beast->wizard == ch);
    ch->pcdata->familiar = NULL;
    beast->wizard = NULL;
    extract_char(beast, TRUE);

    long primal = ch->primal, quest = ch->pcdata->quest;
    run(ch, "monkarmor necklace");
    OBJ_DATA *armor = ch->carrying;
    assert(armor && armor->pIndexData == &armor_index);
    assert(IS_SET(armor->spectype, SITEM_MONK));
    assert(ch->primal == primal - 100 && ch->pcdata->quest == quest - 400);
    equip_char(ch, armor, WEAR_NECK_1);
    assert(armor->wear_loc == WEAR_NECK_1);
    release(ch);

    ch = fresh(CLASS_DROW, CLASS_NINJA);
    run(ch, "monkarmor necklace");
    assert(strstr(output, "Huh?") && ch->carrying == NULL);
    OBJ_DATA *other = create_object(&armor_index, 50);
    obj_to_char(other, ch);
    equip_char(ch, other, WEAR_NECK_1);
    assert(other->wear_loc == WEAR_NONE && strstr(output, "zapped"));
    release(ch);
    checks += 8;
}

static long regen_gain(CHAR_DATA *ch)
{
    ch->hit = 1000;
    ch->max_hit = 100000;
    ch->position = POS_RESTING;
    ch->fight_timer = 0;
    regen(ch);
    return ch->hit - 1000;
}

static void passives_and_regen(void)
{
    CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_MONK);
    ranks(ch, MONK_MANTRA, 0, 2, 0);
    long slow = regen_gain(ch);
    ranks(ch, MONK_MANTRA, 0, 3, 0);
    long fast = regen_gain(ch);
    assert(slow > 0 && fast > slow);

    /* Weapon multiplier: Arts 7 (x2.5) or Arts 1-6 (x1.5), never compounded. */
    ranks(ch, MONK_ART, 0, 0, 7);
    assert(class_weapon_damage(ch, 1000) == 2500);
    ranks(ch, MONK_ART, 0, 0, 3);
    assert(class_weapon_damage(ch, 1000) == 1500);
    release(ch);

    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    ch->pcdata->highland[HIGH_WEAPON] = 6;          /* x2.8 beats x1.5 */
    ranks(ch, MONK_ART, 0, 0, 3);
    assert(class_weapon_damage(ch, 1000) == 2800);
    release(ch);

    ch = fresh(CLASS_SORCERER, CLASS_MONK);       /* Sorcerers cannot meditate natively */
    run(ch, "monk hello");
    assert(!strstr(output, "aren't on that channel"));
    ch->position = POS_STANDING;
    run(ch, "meditate");
    assert(!strstr(output, "correct state of mind"));
    release(ch);
    ch = fresh(CLASS_SORCERER, CLASS_HIGHLANDER);  /* neither parent meditates */
    run(ch, "monk hello");
    assert(strstr(output, "aren't on that channel"));
    run(ch, "meditate");
    assert(strstr(output, "correct state of mind"));
    release(ch);
    checks += 9;
}

/* Adamantium Hands (Arts 6) names unarmed blows; Dragon Movement (Arts 8)
 * adds the Wave Fist attack. Random hits, so sample many rounds. */
static void unarmed_arts(void)
{
    static MOB_INDEX_DATA dummy_index;
    dummy_index.vnum = 30996;
    dummy_index.player_name = str_dup("dummy");
    dummy_index.short_descr = str_dup("a training dummy");
    dummy_index.long_descr = str_dup("A training dummy stands here.");
    dummy_index.description = str_dup("");
    dummy_index.act = ACT_IS_NPC;
    dummy_index.level = 1;

    for (int art = 5; art <= 8; art += 3)
    {
        CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_MONK);
        ranks(ch, MONK_ART, 0, 0, art);
        ch->style[0] = STYLE_UNARMED;
        CHAR_DATA *dummy = create_mobile(&dummy_index);
        char_to_room(dummy, &room);
        int adamantium = 0, wave = 0;
        for (int round = 0; round < 60; ++round)
        {
            dummy->hit = dummy->max_hit = 1000000000;
            dummy->position = POS_STANDING;
            shell.outtop = 0;
            output[0] = '\0';
            multi_hit(ch, dummy);
            output[shell.outtop] = '\0';
            if (strstr(output, "adamantium fist")) adamantium = 1;
            if (strstr(output, "wave fist")) wave = 1;
            stop_fighting(ch, TRUE);
            ch->wait = 0;
        }
        assert(adamantium == (art >= 6));
        assert(wave == (art >= 8));
        extract_char(dummy, TRUE);
        release(ch);
    }
    checks += 4;
}

int main(void)
{
    char cwd[4096], root[] = "/tmp/anathema-monk-powers-XXXXXX";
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
    room.vnum = 900;
    room.area = &area;
    room.name = "Monastery fixture";
    room.description = "";
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    armor_index.vnum = 29610;                /* create_object marks Monk gear */
    armor_index.item_type = ITEM_ARMOR;
    armor_index.wear_flags = ITEM_TAKE | ITEM_WEAR_NECK;
    armor_index.name = str_dup("necklace");
    armor_index.short_descr = str_dup("a monk necklace");
    armor_index.description = str_dup("A necklace lies here.");
    obj_index_hash[29610 % MAX_KEY_HASH] = &armor_index;

    chimera();
    rage_shift_ends_chimera();
    invite_and_armor();
    passives_and_regen();
    unarmed_arts();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Monk powers: %u checks passed (Chimera, rage-shift "
           "exclusivity, Invite, Monk armor, Rejuvenation, Arts multiplier, "
           "channel, meditation).\n", checks);
    return 0;
}
