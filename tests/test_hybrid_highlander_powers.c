/* Secondary Highlander completion: Twist on an owned timer, its DEX boost
 * and countdown, Forge, katana ownership, the non-compounding Weaponry
 * multiplier, Hightalk and Truesight. Original Highlanders are unchanged. */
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
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA katana_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentbladefixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Bladefixture");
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

/* Secondary ranks: 'focus' reaches its native cap of 6, the others 3. */
static void ranks(CHAR_DATA *ch, long focus, long weapon, long attack,
                  long defense, long powers)
{
    HYBRID_PROGRESSION *p = &ch->pcdata->hybrid.secondary_progression;
    p->full_branch = focus;
    p->highland[HIGH_WEAPON] = weapon;
    p->highland[HIGH_ATTACK] = attack;
    p->highland[HIGH_DEFENSE] = defense;
    p->highland[HIGH_ABILITY] = powers;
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

static void twist(void)
{
    /* A Vampire original keeps its own Celerity timer untouched. */
    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_HIGHLANDER);
    ch->pcdata->celerity = 7;
    ranks(ch, HIGH_ABILITY, 0, 0, 0, 3);
    run(ch, "htwist");
    assert(strstr(output, "Powers ability to level 4"));
    assert(hybrid_speed_timer(ch, CLASS_HIGHLANDER) == 0);

    ranks(ch, HIGH_ABILITY, 0, 0, 0, 4);
    int dex = char_stat(ch, STAT_DEX);
    run(ch, "htwist");
    assert(strstr(output, "supernatural speed"));
    assert(hybrid_speed_timer(ch, CLASS_HIGHLANDER) == 20);
    assert(ch->pcdata->celerity == 7);
    assert(char_stat(ch, STAT_DEX) == dex + 2);
    ch->wait = 0;
    run(ch, "htwist");
    assert(strstr(output, "already using increased speed"));
    assert(hybrid_speed_timer(ch, CLASS_HIGHLANDER) == 20);

    for (int second = 1; second <= 20; ++second)
        assert(hybrid_secondary_second_update(ch) == (second == 20));
    assert(hybrid_speed_timer(ch, CLASS_HIGHLANDER) == 0);
    assert(char_stat(ch, STAT_DEX) == dex);
    assert(!hybrid_secondary_second_update(ch));
    assert(ch->pcdata->celerity == 7);
    checks += 9;
    release(ch);

    /* An original Highlander still uses the native timer. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_NONE);
    ch->pcdata->highland[HIGH_ABILITY] = 4;
    run(ch, "htwist");
    assert(ch->pcdata->celerity == 20);
    assert(hybrid_speed_timer(ch, CLASS_HIGHLANDER) == 0);
    release(ch);

    /* A hybrid without a Highlander parent gains nothing. */
    ch = fresh(CLASS_MAGE, CLASS_MONK);
    run(ch, "htwist");
    assert(strstr(output, "Huh?"));
    assert(!hybrid_speed_timer_set(ch, CLASS_HIGHLANDER, 5));
    release(ch);
    checks += 3;
}

static void forge_and_katana(void)
{
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_HIGHLANDER);
    ranks(ch, HIGH_WEAPON, 1, 0, 0, 0);
    long primal = ch->primal, quest = ch->pcdata->quest, atm = ch->pcdata->atm;
    run(ch, "forge");
    OBJ_DATA *katana = ch->carrying;
    assert(katana && katana->pIndexData == &katana_index);
    assert(IS_SET(katana->spectype, SITEM_HIGHLANDER));
    assert(!str_cmp(katana->questowner, "Bladefixture"));
    assert(ch->primal == primal - 50 && ch->pcdata->quest == quest - 100);

    equip_char(ch, katana, WEAR_WEAPON);
    assert(katana->wear_loc == WEAR_WEAPON && katana->carried_by == ch);
    assert(ch->pcdata->atm == atm + 50);
    unequip_char(ch, katana);
    assert(ch->pcdata->atm == atm);
    release(ch);

    /* Non-Highlander hybrids cannot forge, and katanas still reject them. */
    ch = fresh(CLASS_MONK, CLASS_NINJA);
    primal = ch->primal;
    run(ch, "forge");
    assert(strstr(output, "Huh?") && ch->carrying == NULL && ch->primal == primal);
    OBJ_DATA *other = create_object(&katana_index, 50);
    obj_to_char(other, ch);
    equip_char(ch, other, WEAR_WEAPON);
    assert(other->wear_loc == WEAR_NONE && other->carried_by == NULL);
    assert(strstr(output, "zapped"));
    release(ch);
    checks += 8;
}

static void weapon_multiplier(void)
{
    /* Monk Arts 7 (x2.5) beats Weaponry 3 (x1.9): the larger, not both. */
    CHAR_DATA *ch = fresh(CLASS_MONK, CLASS_HIGHLANDER);
    ch->pcdata->monk[MONK_ART] = 7;
    ranks(ch, HIGH_ABILITY, 3, 0, 0, 0);
    assert(class_weapon_damage(ch, 1000) == 2500);
    release(ch);

    /* An original with no multiplier now gets Weaponry 3: 1000 * 1.9. */
    ch = fresh(CLASS_SORCERER, CLASS_HIGHLANDER);
    ranks(ch, HIGH_ABILITY, 3, 0, 0, 0);
    assert(class_weapon_damage(ch, 1000) == 1900);
    /* Weaponry 6 requires the focus: 1000 * 2.8. */
    ranks(ch, HIGH_WEAPON, 6, 0, 0, 0);
    assert(class_weapon_damage(ch, 1000) == 2800);
    release(ch);

    /* Native Highlander and unrelated hybrids are unchanged. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_NONE);
    ch->pcdata->highland[HIGH_WEAPON] = 6;
    assert(class_weapon_damage(ch, 1000) == 2800);
    release(ch);
    ch = fresh(CLASS_SORCERER, CLASS_MONK);
    assert(class_weapon_damage(ch, 1000) == 1000);
    release(ch);
    checks += 5;
}

static void channel_and_truesight(void)
{
    CHAR_DATA *ch = fresh(CLASS_DROW, CLASS_HIGHLANDER);
    run(ch, "hightalk hello");
    assert(!strstr(output, "aren't on that channel"));
    REMOVE_BIT(ch->act, PLR_HOLYLIGHT);
    run(ch, "heighten");                    /* no learned Drow or Highlander source */
    assert(!IS_SET(ch->act, PLR_HOLYLIGHT));
    ranks(ch, HIGH_ABILITY, 0, 0, 0, 1);
    REMOVE_BIT(ch->act, PLR_HOLYLIGHT);
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    release(ch);

    ch = fresh(CLASS_DROW, CLASS_MONK);
    run(ch, "hightalk hello");
    assert(strstr(output, "aren't on that channel"));
    release(ch);
    checks += 3;
}

int main(void)
{
    char cwd[4096], root[] = "/tmp/anathema-highlander-powers-XXXXXX";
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
    room.name = "Blade fixture";
    room.description = "";
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    katana_index.vnum = 29650;               /* create_object marks katanas */
    katana_index.item_type = ITEM_WEAPON;
    katana_index.wear_flags = ITEM_TAKE;
    katana_index.value[1] = katana_index.value[2] = 10;
    katana_index.value[3] = TYPE_SLASH;
    katana_index.name = str_dup("katana");
    katana_index.short_descr = str_dup("a katana");
    katana_index.description = str_dup("A katana lies here.");
    obj_index_hash[29650 % MAX_KEY_HASH] = &katana_index;

    twist();
    forge_and_katana();
    weapon_multiplier();
    channel_and_truesight();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Highlander powers: %u checks passed (Twist timer, DEX, "
           "Forge, katana, Weaponry max-rule, Hightalk, Truesight).\n", checks);
    return 0;
}
