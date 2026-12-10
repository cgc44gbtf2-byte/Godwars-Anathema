/* Player-facing 'selfbrid convert': preview, confirm, gating by completed
 * second parent, real save/reload, no repeats and no partial charges. */
#define ATOMIC_SAVE_TESTING
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "atomic_save.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/conversion.h"
#include "classes/sorcerer/components.h"

extern char *string_space, *top_string;
extern void init_mm(void);

static DESCRIPTOR_DATA shell;
static ROOM_INDEX_DATA room;
static AREA_DATA area;

static CHAR_DATA *fresh(void)
{
    memset(&shell, 0, sizeof(shell));
    assert(!load_char_obj(&shell, "Convfixture"));
    CHAR_DATA *ch = shell.character;
    ch->desc = NULL;
    ch->level = LEV_AWA;
    ch->in_room = &room;
    ch->class = CLASS_NONE;
    ch->hit = ch->max_hit = 50000;
    ch->mana = ch->max_mana = 51000;
    assert(!ch->pcdata->hybrid_present && !ch->pcdata->player_load_failed);
    return ch;
}

static void release(CHAR_DATA *ch)
{
    ch->desc = NULL;
    ch->in_room = NULL;
    free_char(ch);
    shell.character = NULL;
}

static void conversion_ready(CHAR_DATA *ch, long parent)
{
    ch->class = parent;
    ch->level = LEV_AWA;
    ch->position = POS_STANDING;
    ch->fighting = NULL;
    ch->hit = 1;                 /* Capacity, not current HP, is the gate. */
    ch->mana = 0;
    ch->max_hit = ch->max_mana = 50000;
    ch->pcdata->quest = HYBRID_DEFAULT_QUEST_COST;
    for (int stat = STAT_STR; stat <= STAT_WIS; ++stat)
        ch->stats[stat] = stat_max(ch, stat);
    for (long style = STYLE_UNARMED; style <= STYLE_TWOWEAPON; ++style) {
        ch->style[0] = style;
        ch->style[style] = LONG_MAX;
        improve_style(ch);
    }
    for (long skill = TYPE_UNARMED; skill <= TYPE_BLUNT; ++skill) {
        ch->weapon[skill] = LONG_MAX;
        improve_weapon(ch, skill);
    }
    for (long stance = STANCE_VIPER; stance <= STANCE_SWALLOW; ++stance) {
        ch->stance[0] = stance;
        ch->stance[stance] = LONG_MAX;
        improve_stance(ch);
    }
    if (parent == CLASS_MONK)
        for (int rank = 0; rank < 3; ++rank) ch->pcdata->monk[rank] = 8;
    else if (parent == CLASS_HIGHLANDER)
        for (int rank = 0; rank < 4; ++rank) ch->pcdata->highland[rank] = 6;
    else if (parent == CLASS_VAMPIRE) {
        /* A trained Gargoyle: its build slot, every discipline and
         * Visceratika (the Thaumaturgy slot) at 5. */
        ch->vampgen = 9;
        ch->pcdata->cland[0] = VAMPIRE_BUILD_GARGOYLE;
        ch->pcdata->cland[1] = ch->pcdata->cland[2] = -1;
        for (long d = 0; d <= DISC_MAX; ++d)
            ch->pcdata->powers[d] = (d == 4 || d == 8 || d == 16 || d == 19) ? 0 : 5;
    } else
        assert(0);
}

static void online(CHAR_DATA *ch)
{
    static char outbuf[32768];
    memset(outbuf, 0, sizeof(outbuf));
    shell.character = ch;
    shell.connected = CON_PLAYING;
    shell.original = NULL;
    shell.outbuf = outbuf;
    shell.outsize = sizeof(outbuf);
    ch->desc = &shell;
    descriptor_list = &shell;
    ch->next = char_list;
    char_list = ch;
}

static void offline_release(CHAR_DATA *ch)
{
    assert(ch && char_list == ch);
    char_list = ch->next;
    ch->next = NULL;
    descriptor_list = NULL;
    release(ch);
}

static char *say(CHAR_DATA *ch, const char *argument)
{
    char line[256];
    snprintf(line, sizeof(line), "selfbrid %s", argument);
    shell.outtop = 0;
    shell.outbuf[0] = '\0';
    interpret(ch, line);
    shell.outbuf[shell.outtop] = '\0';
    return shell.outbuf;
}

static void unchanged_after(CHAR_DATA *ch, const char *argument, const char *expect)
{
    long quest = ch->pcdata->quest, class = ch->class;
    char *out = say(ch, argument);
    if (!strstr(out, expect)) { fprintf(stderr, "%s\n---\n%s\n", argument, out); assert(0); }
    assert(!ch->pcdata->hybrid_present);
    assert(ch->pcdata->quest == quest && ch->class == class);
}

int main(void)
{
    char root[] = "/tmp/anathema-hybrid-convert-XXXXXX", cwd[4096];
    assert(getcwd(cwd, sizeof(cwd)) && mkdtemp(root) && chdir(root) == 0);
    assert(mkdir("player", 0700) == 0 && mkdir("backup", 0700) == 0 &&
           mkdir("run", 0700) == 0 && chdir("run") == 0);
    string_space = malloc(4*1024*1024); assert(string_space);
    top_string = string_space; current_time = 123456; init_mm();
    fpReserve = fopen(NULL_FILE, "r"); assert(fpReserve);
    room.vnum = 900; room.area = &area;
    room.name = "Conversion fixture room"; room.description = "";
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    assert(hybrid_secondary_complete(CLASS_HIGHLANDER));
    assert(hybrid_secondary_complete(CLASS_MONK));
    assert(hybrid_secondary_complete(CLASS_SORCERER));
    assert(hybrid_secondary_complete(CLASS_DROW));
    assert(hybrid_secondary_complete(CLASS_NINJA));
    assert(hybrid_secondary_complete(CLASS_ELEM));
    assert(hybrid_secondary_complete(CLASS_DRAGON));
    assert(hybrid_secondary_complete(CLASS_WEREWOLF));
    assert(hybrid_secondary_complete(CLASS_MAGE));
    assert(hybrid_secondary_complete(CLASS_VAMPIRE));
    for (long c = CLASS_NONE; c < 1024; ++c)
        if (c != CLASS_HIGHLANDER && c != CLASS_MONK && c != CLASS_SORCERER &&
            c != CLASS_DROW && c != CLASS_NINJA && c != CLASS_ELEM &&
            c != CLASS_DRAGON && c != CLASS_WEREWOLF && c != CLASS_MAGE &&
            c != CLASS_VAMPIRE)
            assert(!hybrid_secondary_complete(c));

    /* A qualified Monk: Iron Disciple (Monk + Highlander) is open. */
    CHAR_DATA *ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;

    char *out = say(ch, "list");
    assert(strstr(out, "Iron Disciple"));
    assert(strstr(out, "(open)"));
    size_t open_rows = 0;
    for (char *p = out; (p = strstr(p, "(open)")) != NULL; ++p) ++open_rows;
    /* Every second class is open: all nine Monk hybrids. */
    assert(open_rows == 9 && strstr(out, "Mystic Channeler") && strstr(out, "Spider Sage") &&
           strstr(out, "Shadow Disciple") && strstr(out, "Elemental Fist") &&
           strstr(out, "Draconic Ascetic") && strstr(out, "Spirit Claw") &&
           strstr(out, "Astral Adept") && strstr(out, "Blood Ascetic"));
    unchanged_after(ch, "info Iron Disciple", "Conversion: open.");
    unchanged_after(ch, "info Blood Ascetic", "Conversion: open.");

    unchanged_after(ch, "convert", "Syntax: selfbrid convert");
    unchanged_after(ch, "convert", "Highlander");
    unchanged_after(ch, "convert", "Monk");
    unchanged_after(ch, "convert Iron Disciple", "To proceed: selfbrid convert Iron Disciple confirm");
    unchanged_after(ch, "convert Iron Disciple", "50000 quest points");

    /* Short by one quest point: commit rechecks and charges nothing. */
    ch->pcdata->quest--;
    unchanged_after(ch, "convert Iron Disciple confirm", "do not meet every requirement");
    ch->pcdata->quest++;

    out = say(ch, "convert Iron Disciple confirm");
    assert(strstr(out, "You are now a"));
    assert(ch->pcdata->hybrid_present == 1);
    assert(ch->class == CLASS_MONK);
    assert(ch->pcdata->hybrid.secondary_class == CLASS_HIGHLANDER);
    assert(ch->pcdata->quest == 0);
    for (int i = 0; i < 4; ++i)
        assert(ch->pcdata->hybrid.secondary_progression.highland[i] == 0);
    for (int i = 0; i < 3; ++i) assert(ch->pcdata->monk[i] == 8);

    out = say(ch, "convert Iron Disciple confirm");
    assert(strstr(out, "already a hybrid"));
    assert(ch->pcdata->quest == 0);

    /* The committed file reloads as the same hybrid. */
    DESCRIPTOR_DATA again = {0};
    assert(load_char_obj(&again, "Convfixture"));
    assert(again.character->pcdata->hybrid_present == 1);
    assert(again.character->pcdata->hybrid.secondary_class == CLASS_HIGHLANDER);
    assert(again.character->class == CLASS_MONK);
    assert(again.character->pcdata->quest == 0);
    free_char(again.character);
    offline_release(ch);
    assert(unlink("../player/Convfixture") == 0);
    unlink("../backup/Convfixture");

    /* A qualified Highlander can take any second class. */
    ch = fresh();
    conversion_ready(ch, CLASS_HIGHLANDER);
    online(ch);
    ch->position = POS_STANDING;
    out = say(ch, "list");
    open_rows = 0;
    for (char *p = out; (p = strstr(p, "(open)")) != NULL; ++p) ++open_rows;
    assert(open_rows == 9 && strstr(out, "Iron Disciple") && strstr(out, "Runebreaker") &&
           strstr(out, "Gloomblade") && strstr(out, "Silent Blade") &&
           strstr(out, "Stormforged") && strstr(out, "Wyrmblade") &&
           strstr(out, "Fangblade") && strstr(out, "Spellblade") &&
           strstr(out, "Crimson Duelist"));
    unchanged_after(ch, "convert Crimson Duelist", "To proceed: selfbrid convert Crimson Duelist confirm");
    out = say(ch, "convert Iron Disciple confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid monk"));
    assert(ch->class == CLASS_HIGHLANDER && ch->pcdata->hybrid_present == 1);
    assert(ch->pcdata->hybrid.secondary_class == CLASS_MONK);
    assert(ch->pcdata->quest == 0);
    offline_release(ch);
    assert(unlink("../player/Convfixture") == 0);
    unlink("../backup/Convfixture");

    /* Sorcerer second: the Sorcerer tier and a fresh apprenticeship commit
     * with the record, in memory and on disk. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    assert(ch->level == LEV_AWA);
    out = say(ch, "convert Mystic Channeler confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid colors"));
    assert(ch->pcdata->hybrid.secondary_class == CLASS_SORCERER);
    assert(ch->level == LEV_SOR);
    assert(ch->pcdata->apprentice[0] == APP_APPRENTICE);
    DESCRIPTOR_DATA sorc = {0};
    assert(load_char_obj(&sorc, "Convfixture"));
    assert(sorc.character->level == LEV_SOR);
    assert(sorc.character->pcdata->apprentice[0] == APP_APPRENTICE);
    assert(sorc.character->pcdata->hybrid.secondary_class == CLASS_SORCERER);
    free_char(sorc.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Drow second: no powers and an empty Drow point pool; native Monk
     * progression and classpoints stay as they were. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    long native_points = ch->pcdata->classpoints[CP_CURRENT];
    out = say(ch, "convert Spider Sage confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid drow"));
    assert(ch->class == CLASS_MONK);
    assert(ch->pcdata->hybrid.secondary_class == CLASS_DROW);
    assert(ch->pcdata->hybrid.secondary_progression.drow[DROW_POWERS] == 0);
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT] == 0);
    assert(ch->pcdata->classpoints[CP_CURRENT] == native_points);
    DESCRIPTOR_DATA drow = {0};
    assert(load_char_obj(&drow, "Convfixture"));
    assert(drow.character->pcdata->hybrid.secondary_class == CLASS_DROW);
    assert(drow.character->class == CLASS_MONK);
    free_char(drow.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Ninja second: empty principles, Ki and Michi in the record; the
     * original's own pcdata->wolf and Ki fields are untouched. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    out = say(ch, "convert Shadow Disciple confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid ninja"));
    assert(ch->class == CLASS_MONK);
    assert(ch->pcdata->hybrid.secondary_class == CLASS_NINJA);
    for (int i = 0; i < 5; ++i)
        assert(ch->pcdata->hybrid.secondary_progression.ninja[i] == 0);
    assert(ch->pcdata->hybrid.secondary_rage == 0 && ch->pcdata->wolf == 0);
    DESCRIPTOR_DATA ninja = {0};
    assert(load_char_obj(&ninja, "Convfixture"));
    assert(ninja.character->pcdata->hybrid.secondary_class == CLASS_NINJA);
    free_char(ninja.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Elementalist second: no element, focus or attunement; the original's
     * own powers[] (a Monk's are unused, but kept) are untouched. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    ch->pcdata->powers[ELEM_FIRE] = 7;
    out = say(ch, "convert Elemental Fist confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid element"));
    assert(ch->pcdata->hybrid.secondary_class == CLASS_ELEM);
    for (int i = ELEM_CHOICE; i <= ELEM_INFIN; ++i)
        assert(ch->pcdata->hybrid.secondary_powers[i] == 0);
    assert(ch->pcdata->hybrid.secondary_progression.full_branch == -1);
    assert(ch->pcdata->powers[ELEM_FIRE] == 7);
    DESCRIPTOR_DATA elem = {0};
    assert(load_char_obj(&elem, "Convfixture"));
    assert(elem.character->pcdata->hybrid.secondary_class == CLASS_ELEM);
    free_char(elem.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Dragon second: a hatchling with no colour (chosen later with selfbrid
     * dragon), no skills and no points; the original's vampgen stays. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    long vampgen = ch->vampgen;
    out = say(ch, "convert Draconic Ascetic confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid dragon"));
    assert(ch->pcdata->hybrid.secondary_class == CLASS_DRAGON);
    assert(ch->pcdata->hybrid.secondary_build == 0);
    assert(ch->pcdata->hybrid.secondary_generation == AGE_HATCHLING);
    assert(ch->pcdata->hybrid.secondary_progression.dragon_skills == 0);
    assert(ch->pcdata->hybrid.secondary_classpoints[CP_CURRENT] == 0);
    assert(ch->vampgen == vampgen && ch->pcdata->dragskills == 0);
    DESCRIPTOR_DATA wyrm = {0};
    assert(load_char_obj(&wyrm, "Convfixture"));
    assert(wyrm.character->pcdata->hybrid.secondary_class == CLASS_DRAGON);
    free_char(wyrm.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Werewolf second: rank 1 with no family, gifts or rage; the original's
     * own pcdata->wolf, rank and gift arrays are untouched. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    out = say(ch, "convert Spirit Claw confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid wolf"));
    assert(ch->pcdata->hybrid.secondary_class == CLASS_WEREWOLF);
    assert(ch->pcdata->hybrid.secondary_progression.wolf_rank == 1);
    assert(ch->pcdata->hybrid.secondary_progression.full_branch == -1);
    assert(ch->pcdata->hybrid.secondary_rage == 0 && ch->pcdata->wolf == 0);
    assert(ch->pcdata->rank == 0 && get_tribe(ch, TRIBE_UKTENA) == 0);
    DESCRIPTOR_DATA garou = {0};
    assert(load_char_obj(&garou, "Convfixture"));
    assert(garou.character->pcdata->hybrid.secondary_class == CLASS_WEREWOLF);
    free_char(garou.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Mage second: Arete 1 with no tradition (chosen later with selfbrid
     * mage), spheres, quintessence or paradox; the original's own spheres,
     * Arete and quintessence are untouched. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    out = say(ch, "convert Astral Adept confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid mage"));
    assert(ch->pcdata->hybrid.secondary_class == CLASS_MAGE);
    assert(ch->pcdata->hybrid.secondary_build == 0);
    assert(ch->pcdata->hybrid.secondary_progression.arete == 1);
    for (int i = 0; i < 9; ++i)
        assert(ch->pcdata->hybrid.secondary_progression.spheres[i] == 0);
    assert(ch->arete == 0 && ch->quint[BODY] == 0 && ch->spheres[MFOR] == 0);
    DESCRIPTOR_DATA magus = {0};
    assert(load_char_obj(&magus, "Convfixture"));
    assert(magus.character->pcdata->hybrid.secondary_class == CLASS_MAGE);
    free_char(magus.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* Vampire second: generation 9, an empty 300 pool, the native starting
     * beast and no clan (chosen later with selfbrid vampire); the
     * original's own blood, beast, generation and disciplines untouched. */
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    const long native_blood = ch->blood[BLOOD_CURRENT], native_beast = ch->beast;
    out = say(ch, "convert Blood Ascetic confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid vampire"));
    assert(ch->pcdata->hybrid.secondary_class == CLASS_VAMPIRE);
    assert(ch->pcdata->hybrid.secondary_build == 0);
    assert(ch->pcdata->hybrid.secondary_generation == 9);
    assert(ch->pcdata->hybrid.secondary_blood[BLOOD_POOL] == 300 &&
           ch->pcdata->hybrid.secondary_blood[BLOOD_CURRENT] == 0);
    assert(ch->pcdata->hybrid.secondary_beast == 20);
    assert(ch->blood[BLOOD_CURRENT] == native_blood && ch->beast == native_beast &&
           ch->vampgen == 0 && ch->pcdata->powers[DISC_CELERITY] == 0);
    assert(!hybrid_power_parent(ch, CLASS_VAMPIRE));   /* no clan yet */
    DESCRIPTOR_DATA kindred = {0};
    assert(load_char_obj(&kindred, "Convfixture"));
    free_char(kindred.character);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");

    /* A Gargoyle original converts like any Vampire; its build survives and
     * its Visceratika is never read as a secondary or a Thaumaturgy rank. */
    ch = fresh();
    conversion_ready(ch, CLASS_VAMPIRE);
    online(ch);
    ch->position = POS_STANDING;
    assert(IS_GARGOYLE(ch));
    out = say(ch, "convert Crimson Duelist confirm");
    assert(strstr(out, "You are now a") && strstr(out, "selfbrid highland"));
    assert(IS_GARGOYLE(ch) && gargoyle_visceratika(ch) == 5);
    assert(ch->pcdata->hybrid.secondary_class == CLASS_HIGHLANDER);
    assert(get_disc(ch, DISC_THAUMATURGY) == 0);
    offline_release(ch);
    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");
    ch = fresh();
    conversion_ready(ch, CLASS_MONK);
    online(ch);
    ch->position = POS_STANDING;
    out = say(ch, "convert Blood Ascetic confirm");
    assert(strstr(out, "You are now a"));
    kindred = (DESCRIPTOR_DATA){0};
    assert(load_char_obj(&kindred, "Convfixture"));
    assert(kindred.character->pcdata->hybrid.secondary_class == CLASS_VAMPIRE &&
           kindred.character->pcdata->hybrid.secondary_beast == 20);
    free_char(kindred.character);
    offline_release(ch);

    unlink("../player/Convfixture");
    unlink("../backup/Convfixture");
    assert(fclose(fpReserve) == 0 && chdir("..") == 0);
    assert(rmdir("player") == 0 && rmdir("backup") == 0 &&
           rmdir("run") == 0 && chdir(cwd) == 0 && rmdir(root) == 0);
    puts("selfbrid convert: open-list, preview, recheck, closed pairs, commit, "
         "reload and no-repeat tests passed");
    return 0;
}
