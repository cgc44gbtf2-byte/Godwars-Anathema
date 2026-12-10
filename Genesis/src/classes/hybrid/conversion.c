/* Player-facing hybrid conversion over the tested atomic backend. */
#include <sys/types.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "../../merc.h"
#include "hybrid.h"
#include "player.h"
#include "readiness.h"
#include "mastery.h"
#include "conversion.h"
#include "../sorcerer/components.h"

int hybrid_secondary_complete(long parent)
{
    switch (parent) {
    case CLASS_HIGHLANDER:
    case CLASS_MONK:
    case CLASS_SORCERER:
    case CLASS_DROW:
    case CLASS_NINJA:
    case CLASS_ELEM:
    case CLASS_DRAGON:
    case CLASS_WEREWOLF:
    case CLASS_MAGE:
    case CLASS_VAMPIRE:
        return 1;
    default:
        return 0;
    }
}

void hybrid_conversion_native_setup(CHAR_DATA *shadow, long secondary)
{
    if (!shadow || IS_NPC(shadow) || !shadow->pcdata) return;
    if (secondary == CLASS_SORCERER) {
        if (shadow->level < LEV_SOR) shadow->level = LEV_SOR;
        /* [3] (graduation reward already paid) is kept: never paid twice. */
        shadow->pcdata->apprentice[0] = APP_APPRENTICE;
        shadow->pcdata->apprentice[1] = 0;
        shadow->pcdata->apprentice[2] = 0;
    }
}

long hybrid_other_parent(const HYBRID_DEFINITION *hybrid, long original)
{
    if (!hybrid || !hybrid_has_parent(hybrid, original)) return CLASS_NONE;
    return hybrid->parents[0] == original ? hybrid->parents[1]
                                          : hybrid->parents[0];
}

static void open_list(CHAR_DATA *ch)
{
    char line[256];
    size_t n = 0;
    send_to_char("Second classes open for conversion:", ch);
    /* Class IDs are single bits (Vampire 1 ... Elementalist 512). */
    for (long parent = 1; parent > 0 && parent <= 0x8000; parent <<= 1) {
        if (!hybrid_secondary_complete(parent) || !hybrid_parent_name(parent))
            continue;
        snprintf(line, sizeof(line), "%s %s%s#n", n++ ? "," : "",
                 hybrid_parent_color(parent), hybrid_parent_name(parent));
        send_to_char(line, ch);
    }
    send_to_char(n ? ".\n\r" : " none yet.\n\r", ch);
}

int hybrid_convert_command(CHAR_DATA *ch, const char *argument)
{
    char name[128], line[MAX_STRING_LENGTH], display[128];
    const char *rest;
    size_t length;
    int confirm = 0;

    if (!ch || IS_NPC(ch) || !ch->pcdata || !argument) return 0;
    if (str_prefix("convert", argument) ||
        (argument[7] != '\0' && !isspace((unsigned char)argument[7])))
        return 0;
    rest = argument + 7;
    while (isspace((unsigned char)*rest)) ++rest;
    length = strlen(rest);
    while (length > 0 && isspace((unsigned char)rest[length - 1])) --length;
    if (length >= 8 && !str_cmp(rest + length - 7, "confirm") &&
        isspace((unsigned char)rest[length - 8])) {
        confirm = 1;
        length -= 8;
        while (length > 0 && isspace((unsigned char)rest[length - 1])) --length;
    }
    if (length == 0 || length >= sizeof(name)) {
        send_to_char("Syntax: selfbrid convert <full hybrid name> [confirm]\n\r", ch);
        open_list(ch);
        return 1;
    }
    memcpy(name, rest, length);
    name[length] = '\0';

    if (ch->pcdata->hybrid_present) {
        send_to_char("You are already a hybrid; conversion cannot be repeated.\n\r", ch);
        return 1;
    }
    const HYBRID_DEFINITION *hybrid = hybrid_by_name(name);
    if (!hybrid || !hybrid_has_parent(hybrid, ch->class)) {
        send_to_char("Unknown hybrid or unavailable to your current base class. "
                     "Use selfbrid list.\n\r", ch);
        return 1;
    }
    long second = hybrid_other_parent(hybrid, ch->class);
    if (!hybrid_display_name_for_parent(hybrid, ch->class, display, sizeof(display)))
        return 1;
    if (!hybrid_secondary_complete(second)) {
        snprintf(line, sizeof(line), "%s is not open yet: %s powers for hybrids "
                 "are still being finished.\n\r", display, hybrid_parent_name(second));
        send_to_char(line, ch);
        open_list(ch);
        return 1;
    }

    if (!confirm) {
        snprintf(line, sizeof(line),
            "Converting to %s keeps your %s training and adds %s, starting "
            "untrained.\n\r"
            "Price: %ld quest points. This is permanent: it cannot be undone or "
            "repeated by yourself.\n\r",
            display, hybrid_parent_name(ch->class), hybrid_parent_name(second),
            HYBRID_DEFAULT_QUEST_COST);
        send_to_char(line, ch);
        hybrid_readiness_show(ch);
        hybrid_mastery_show(ch);
        snprintf(line, sizeof(line), "To proceed: selfbrid convert %s confirm\n\r",
                 hybrid->name);
        send_to_char(line, ch);
        return 1;
    }

    switch (hybrid_player_convert_commit(ch, hybrid)) {
    case HYBRID_CONVERSION_COMMITTED:
    case HYBRID_CONVERSION_DURABILITY_UNCERTAIN:
        snprintf(line, sizeof(line),
            "You are now a %s. %ld quest points were spent and your character "
            "was saved.\n\r"
            "Train your %s powers with 'selfbrid %s'.\n\r",
            display, HYBRID_DEFAULT_QUEST_COST, hybrid_parent_name(second),
            second == CLASS_HIGHLANDER ? "highland" :
            second == CLASS_MONK ? "monk" :
            second == CLASS_SORCERER ? "colors" :
            second == CLASS_DROW ? "drow" :
            second == CLASS_NINJA ? "ninja" :
            second == CLASS_ELEM ? "element" :
            second == CLASS_DRAGON ? "dragon" :
            second == CLASS_WEREWOLF ? "wolf" :
            second == CLASS_MAGE ? "mage" :
            second == CLASS_VAMPIRE ? "vampire" : "list");
        send_to_char(line, ch);
        snprintf(line, sizeof(line), "%s converted to hybrid %s (id %ld).",
                 ch->name, hybrid->name, hybrid->id);
        log_string(line);
        break;
    case HYBRID_CONVERSION_NOT_READY:
        send_to_char("You do not meet every requirement yet; nothing was charged. "
                     "Use selfbrid info to see what is missing.\n\r", ch);
        break;
    case HYBRID_CONVERSION_UNSAFE_CONTEXT:
        send_to_char("You must be standing, out of combat and in your own body to "
                     "convert; nothing was charged.\n\r", ch);
        break;
    case HYBRID_CONVERSION_SAVE_PENDING:
        send_to_char("Your last save has not finished; try again shortly. Nothing "
                     "was charged.\n\r", ch);
        break;
    case HYBRID_CONVERSION_SAVE_FAILED:
        send_to_char("Your character could not be saved, so the conversion did "
                     "not happen and nothing was charged. Please tell staff.\n\r", ch);
        break;
    case HYBRID_CONVERSION_INVALID:
    default:
        send_to_char("That conversion is not possible for this character; nothing "
                     "was charged.\n\r", ch);
        break;
    }
    return 1;
}
