/***************************************************************************
 *  Fae class for Godwars: Anathema.                                       *
 *                                                                         *
 *  Base code from Dragon provided by Aspertame; modifications and         *
 *  additions by Kaelas.  Converted to Anathema: ranks live in             *
 *  pcdata->powers[], training costs primal, forms add computed bonuses    *
 *  instead of rewriting saved hitroll/damroll/armor, and every power uses  *
 *  the shared safety, damage and travel checks.                           *
 ***************************************************************************/

#if defined(macintosh)
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"

/* Pending bloodpacts: a Fae offers, the recruit accepts in person. */
#define FAE_OFFER_LIMIT 16
#define FAE_OFFER_TTL   300  /* seconds */
static struct { char from[64]; char to[64]; time_t when; } fae_offers[FAE_OFFER_LIMIT];

long fae_rank(const CHAR_DATA *ch, int which)
{
    long rank;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL || ch->class != CLASS_FAE) return 0;
    rank = ch->pcdata->powers[which];
    return rank < 0 ? 0 : rank > FAE_MAX_RANK ? FAE_MAX_RANK : rank;
}

/* ---------------------------------------------------------- courts */

/*
 * The three Fae clans (courts) follow a main faestorm.  The court's own
 * storm opens at Attack 3 and strikes half again as hard; the other two
 * open at Attack 4 and 5, in fire, ice, lightning order.  A Fae without a
 * court keeps the original fire 3, ice 4, lightning 5.
 */
static const struct { const char *key; const char *name; const char *colour; } fae_courts[] =
{
    { "",          "",                "#g" },
    { "fire",      "Fire Court",      "#R" },
    { "ice",       "Ice Court",       "#C" },
    { "lightning", "Lightning Court", "#y" }
};

long fae_clan(const CHAR_DATA *ch)
{
    long court;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL || ch->class != CLASS_FAE) return FAE_CLAN_NONE;
    court = ch->pcdata->powers[FAE_CLAN];
    return court >= FAE_CLAN_FIRE && court <= FAE_CLAN_LIGHTNING ? court : FAE_CLAN_NONE;
}

long fae_clan_lookup(const char *name)
{
    if (name == NULL || name[0] == '\0') return FAE_CLAN_NONE;
    for (long c = FAE_CLAN_FIRE; c <= FAE_CLAN_LIGHTNING; c++)
	if (!str_prefix(name, fae_courts[c].key)) return c;
    return FAE_CLAN_NONE;
}

const char *fae_clan_name(long court)
{
    return court >= FAE_CLAN_FIRE && court <= FAE_CLAN_LIGHTNING ? fae_courts[court].name : "";
}

/* The Attack rank at which this Fae may call a storm (FAE_CLAN_* value). */
long fae_storm_rank(const CHAR_DATA *ch, long storm)
{
    long main = fae_clan(ch), next = 4;
    if (storm < FAE_CLAN_FIRE || storm > FAE_CLAN_LIGHTNING) return FAE_MAX_RANK + 1;
    if (main == FAE_CLAN_NONE) return storm + 2;     /* fire 3, ice 4, lightning 5 */
    if (storm == main) return 3;
    for (long c = FAE_CLAN_FIRE; c <= FAE_CLAN_LIGHTNING; c++)
    {
	if (c == main) continue;
	if (c == storm) return next;
	next++;
    }
    return FAE_MAX_RANK + 1;
}

static void fae_set_clan(CHAR_DATA *ch, long court)
{
    ch->pcdata->powers[FAE_CLAN] = court;
    free_string(ch->clan);
    ch->clan = str_dup(fae_clan_name(court));
}

static bool fae_shielded(const CHAR_DATA *ch)
{
    return IS_FAE(ch) && ch->pcdata != NULL && IS_SET(ch->pcdata->powers[FAE_FLAGS], FAE_EARTHSHIELD);
}

/* Elemental Defence: 2% per rank, Earthshield another 10%. */
long fae_resistance(const CHAR_DATA *ch)
{
    long pct;
    if (!IS_FAE(ch) || ch->pcdata == NULL) return 0;
    pct = 2 * fae_rank(ch, FAE_DEFENCE) + (fae_shielded(ch) ? 10 : 0);
    return pct > 75 ? 75 : pct;
}

long fae_resist(CHAR_DATA *victim, long dam)
{
    long pct = fae_resistance(victim);
    if (dam <= 0 || pct <= 0) return dam;
    return dam - dam / 100 * pct - (dam % 100) * pct / 100;
}

static bool fae_check(CHAR_DATA *ch)
{
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL || ch->in_room == NULL) return FALSE;
    if (!IS_FAE(ch))
    {
	send_to_char("Huh?\n\r", ch);
	return FALSE;
    }
    return TRUE;
}

static bool fae_need(CHAR_DATA *ch, int which, long rank, const char *msg)
{
    if (fae_rank(ch, which) >= rank) return TRUE;
    send_to_char(msg, ch);
    return FALSE;
}

/* Lower the caster's own Majesty for an attack, failing closed. */
static bool fae_attack_ready(CHAR_DATA *ch, CHAR_DATA *victim, const char *what)
{
    bool had_peace = IS_ITEMAFF(ch, ITEMA_PEACE) != 0, safe;
    char buf[MAX_STRING_LENGTH];

    if (victim == ch)
    {
	send_to_char("Not on yourself.\n\r", ch);
	return FALSE;
    }
    if (had_peace) REMOVE_BIT(ch->itemaffect, ITEMA_PEACE);
    safe = is_safe(ch, victim);
    if (had_peace) SET_BIT(ch->itemaffect, ITEMA_PEACE);
    if (safe)
    {
	if (!IS_NPC(victim) && IS_MORE(victim, MORE_GUARDIAN))
	{
	    guardian_message(victim);
	    snprintf(buf, sizeof buf, "$n just failed to use %s on you.", what);
	    act(buf, ch, NULL, victim, TO_VICT);
	}
	return FALSE;
    }
    if (had_peace)
    {
	do_majesty(ch, "");
	if (IS_ITEMAFF(ch, ITEMA_PEACE)) return FALSE;
    }
    return TRUE;
}

static CHAR_DATA *fae_target(CHAR_DATA *ch, char *arg, const char *prompt)
{
    CHAR_DATA *victim;
    if (arg[0] == '\0')
    {
	if (ch->fighting != NULL) return ch->fighting;
	send_to_char(prompt, ch);
	return NULL;
    }
    if ((victim = get_char_room(ch, arg)) == NULL)
	send_to_char("They aren't here.\n\r", ch);
    return victim;
}

/* ------------------------------------------------------------ training */

static const char *const fae_storm_lines[FAE_CLAN_LIGHTNING + 1] =
{
    NULL,
    "Fire Storm   - a faestorm that sets foes ablaze (faestorm fire)",
    "Ice Storm    - a freezing faestorm (faestorm ice)",
    "Lightning    - a faestorm of lightning (faestorm lightning)"
};

static const char *const fae_attack_powers[FAE_MAX_RANK + 1] =
{
    NULL,
    "Trueform     - release the glamour (trueform)",
    "Wing Slice   - slash with sharpened wings (wingslice)",
    NULL, NULL, NULL,   /* faestorms, by court */
    NULL,
    "Soar         - fly to a willing player (soar)",
    "Wail         - a wail that tears the mind (wail)",
    "Bloodpact    - with Defence 9, bring others to the fae (bloodpact)",
    NULL
};

static const char *const fae_defence_powers[FAE_MAX_RANK + 1] =
{
    NULL,
    "Earthshield  - wrap yourself in earth magic (earthshield)",
    NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    "Bloodpact    - with Attack 9, bring others to the fae (bloodpact)",
    NULL
};

static void fae_show(CHAR_DATA *ch)
{
    char buf[MAX_STRING_LENGTH];
    long atk = fae_rank(ch, FAE_ATTACK), def = fae_rank(ch, FAE_DEFENCE);

    snprintf(buf, sizeof buf,
	"Elemental Attack %ld/%d, Elemental Defence %ld/%d.\n\r"
	"Defence grants %ld%% damage and magic resistance%s.\n\r",
	atk, FAE_MAX_RANK, def, FAE_MAX_RANK, fae_resistance(ch),
	fae_shielded(ch) ? " (with Earthshield)" : "");
    send_to_char(buf, ch);
    if (fae_clan(ch) != FAE_CLAN_NONE)
    {
	snprintf(buf, sizeof buf, "You belong to the %s%s#n; your main faestorm is %s.\n\r",
	    fae_courts[fae_clan(ch)].colour, fae_clan_name(fae_clan(ch)), fae_courts[fae_clan(ch)].key);
	send_to_char(buf, ch);
    }
    else
	send_to_char("You have no court.  Choose one: faepower court <fire|ice|lightning>\n\r", ch);
    for (int r = 1; r <= atk; r++)
    {
	if (fae_attack_powers[r] != NULL)
	{
	    snprintf(buf, sizeof buf, "  Attack %2d:  %s\n\r", r, fae_attack_powers[r]);
	    send_to_char(buf, ch);
	}
	for (long c = FAE_CLAN_FIRE; c <= FAE_CLAN_LIGHTNING; c++)
	    if (fae_storm_rank(ch, c) == r)
	    {
		snprintf(buf, sizeof buf, "  Attack %2d:  %s%s\n\r", r, fae_storm_lines[c],
		    c == fae_clan(ch) ? " #y[court]#n" : "");
		send_to_char(buf, ch);
	    }
    }
    for (int r = 1; r <= def; r++)
	if (fae_defence_powers[r] != NULL)
	{
	    snprintf(buf, sizeof buf, "  Defence %2d: %s\n\r", r, fae_defence_powers[r]);
	    send_to_char(buf, ch);
	}
    send_to_char("Train: faepower <attack|defence>  (10 x next rank primal; maximum 10)\n\r", ch);
    if (fae_clan(ch) == FAE_CLAN_NONE)
	send_to_char("Court: faepower court <fire|ice|lightning>  (once)\n\r", ch);
}

void do_faepower(CHAR_DATA *ch, char *argument)
{
    char arg[MAX_INPUT_LENGTH];
    char buf[MAX_STRING_LENGTH];
    int which;
    long next, cost;

    if (!fae_check(ch)) return;
    one_argument(argument != NULL ? argument : "", arg);

    if (arg[0] == '\0')
    {
	fae_show(ch);
	return;
    }
    if (!str_cmp(arg, "court") || !str_cmp(arg, "clan"))
    {
	char court_arg[MAX_INPUT_LENGTH];
	long court;
	argument = one_argument(argument, arg);
	one_argument(argument, court_arg);
	if (fae_clan(ch) != FAE_CLAN_NONE)
	{
	    send_to_char("You already belong to a court.\n\r", ch);
	    return;
	}
	if ((court = fae_clan_lookup(court_arg)) == FAE_CLAN_NONE)
	{
	    send_to_char("Syntax: faepower court <fire|ice|lightning>\n\r", ch);
	    return;
	}
	fae_set_clan(ch, court);
	snprintf(buf, sizeof buf, "You swear yourself to the %s%s#n.\n\r", fae_courts[court].colour, fae_clan_name(court));
	send_to_char(buf, ch);
	return;
    }
    if (!str_prefix(arg, "attack")) which = FAE_ATTACK;
    else if (!str_prefix(arg, "defence") || !str_prefix(arg, "defense")) which = FAE_DEFENCE;
    else
    {
	send_to_char("Train Attack or Defence?\n\r", ch);
	return;
    }
    if (fae_rank(ch, which) >= FAE_MAX_RANK)
    {
	send_to_char("You cannot increase it any more.\n\r", ch);
	return;
    }
    next = fae_rank(ch, which) + 1;
    cost = 10 * next;
    if (ch->primal < cost)
    {
	snprintf(buf, sizeof buf, "It costs %ld primal to reach %s %ld.\n\r",
	    cost, which == FAE_ATTACK ? "Attack" : "Defence", next);
	send_to_char(buf, ch);
	return;
    }
    ch->primal -= cost;
    ch->pcdata->powers[which] = next;
    refresh_equipment_state(ch);
    snprintf(buf, sizeof buf, "Your elemental %s grows to %ld.\n\r",
	which == FAE_ATTACK ? "attack" : "defence", next);
    send_to_char(buf, ch);
}

/* -------------------------------------------------------------- forms */

bool fae_form_revert(CHAR_DATA *ch)
{
    if (ch == NULL || IS_NPC(ch) || !IS_POLYAFF(ch, POLY_FAE)) return FALSE;
    REMOVE_BIT(ch->polyaff, POLY_FAE);
    REMOVE_BIT(ch->affected_by, AFF_POLYMORPH);
    REMOVE_BIT(ch->vampaff, VAM_NIGHTSIGHT);
    REMOVE_BIT(ch->vampaff, VAM_CLAWS);
    REMOVE_BIT(ch->vampaff, VAM_FANGS);
    free_string(ch->morph);
    ch->morph = str_dup("");
    if (ch->hit < 1) ch->hit = 1;
    send_to_char("You draw the glamour of humankind about you once more.\n\r", ch);
    act("$n shifts and fades, appearing human.", ch, NULL, NULL, TO_ROOM);
    return TRUE;
}

void do_trueform(CHAR_DATA *ch, char *argument)
{
    char buf[MAX_STRING_LENGTH];

    if (!fae_check(ch)) return;
    if (!fae_need(ch, FAE_ATTACK, 1, "You need Elemental Attack 1 to release the glamour.\n\r")) return;

    if (fae_form_revert(ch))
    {
	do_autosave(ch, "");
	return;
    }
    if (IS_AFFECTED(ch, AFF_POLYMORPH) || ch->polyaff != 0)
    {
	send_to_char("You can't release the glamour while changed.\n\r", ch);
	return;
    }

    send_to_char("You release the glamour.\n\r"
		 "Sharp fangs extend from your gums and claws from your fingers.\n\r"
		 "Large translucent wings unfold from your back, glittering horns curl about your head,\n\r"
		 "and your eyes glow red.\n\r", ch);
    act("$n changes, becoming fae.", ch, NULL, NULL, TO_ROOM);
    SET_BIT(ch->polyaff, POLY_FAE);
    SET_BIT(ch->affected_by, AFF_POLYMORPH);
    SET_BIT(ch->vampaff, VAM_NIGHTSIGHT);
    SET_BIT(ch->vampaff, VAM_CLAWS);
    SET_BIT(ch->vampaff, VAM_FANGS);
    snprintf(buf, sizeof buf, "#G%s#n the #gFae#n", ch->name);
    free_string(ch->morph);
    ch->morph = str_dup(buf);
    do_autosave(ch, "");
}

/* ------------------------------------------------------------ attacks */

void do_wingslice(CHAR_DATA *ch, char *argument)
{
    CHAR_DATA *victim;
    char arg[MAX_INPUT_LENGTH];
    long dam, cap;

    if (!fae_check(ch)) return;
    one_argument(argument != NULL ? argument : "", arg);
    if (!fae_need(ch, FAE_ATTACK, 2, "Your wings aren't sharp enough yet.\n\r")) return;
    if ((victim = fae_target(ch, arg, "Who do you wish to attack?\n\r")) == NULL) return;
    if (!fae_attack_ready(ch, victim, "a wing slice")) return;

    dam = fae_rank(ch, FAE_ATTACK) * 150 + char_damroll(ch);
    dam = dambonus(ch, victim, dam);
    cap = mod_damcap(ch, victim);
    if (dam > cap) dam = cap;
    if (dam < 0) dam = 0;
    if (IS_AFFECTED(victim, AFF_SANCTUARY)) dam /= 2;

    act("Your wings slice into $N!", ch, NULL, victim, TO_CHAR);
    act("$n's wings slice into you!", ch, NULL, victim, TO_VICT);
    act("$n's wings slice into $N!", ch, NULL, victim, TO_NOTVICT);
    WAIT_STATE(ch, 5);
    damage(ch, victim, dam, TYPE_SLASH, "wing slice");
}

void do_faestorm(CHAR_DATA *ch, char *argument)
{
    CHAR_DATA *victim;
    char arg[MAX_INPUT_LENGTH];
    long rank, dam, cap, wait, kind;
    const char *storm;

    if (!fae_check(ch)) return;
    one_argument(argument != NULL ? argument : "", arg);
    if (fae_rank(ch, FAE_ATTACK) < 3)
    {
	send_to_char("You can't wield a faestorm yet.\n\r", ch);
	return;
    }
    if (!IS_POLYAFF(ch, POLY_FAE))
    {
	send_to_char("You cannot wield the elements like that under the glamour.\n\r", ch);
	return;
    }
    if (arg[0] == '\0')
    {
	send_to_char("Syntax: faestorm <fire|ice|lightning>\n\r", ch);
	return;
    }
    if ((victim = ch->fighting) == NULL || ch->position != POS_FIGHTING)
    {
	send_to_char("You need the power of battle to release the faestorm.\n\r", ch);
	return;
    }
    rank = fae_rank(ch, FAE_ATTACK);
    if ((kind = fae_clan_lookup(arg)) == FAE_CLAN_NONE)
    {
	send_to_char("Syntax: faestorm <fire|ice|lightning>\n\r", ch);
	return;
    }
    storm = fae_courts[kind].key;
    if (rank < fae_storm_rank(ch, kind))
    {
	char need[MAX_STRING_LENGTH];
	snprintf(need, sizeof need, "You need Elemental Attack %ld to wield a faestorm of %s.\n\r",
	    fae_storm_rank(ch, kind), storm);
	send_to_char(need, ch);
	return;
    }
    if (!fae_attack_ready(ch, victim, "a faestorm")) return;

    dam = char_damroll(ch) * (rank / 3);
    if (dam < 0) dam = 0;
    cap = 2000;
    wait = 10;
    if (storm[0] == 'f')
    {
	if (!IS_ITEMAFF(victim, ITEMA_FIRESHIELD) || number_range(1, 5) == 1)
	{
	    dam *= 2;
	    if (!IS_AFFECTED(victim, AFF_FLAMING)
	     && (IS_NPC(victim) || number_percent() > victim->pcdata->atm))
	    {
		SET_BIT(victim->affected_by, AFF_FLAMING);
		act("Your faestorm ignites $N!", ch, NULL, victim, TO_CHAR);
		act("$n's faestorm ignites you!", ch, NULL, victim, TO_VICT);
		act("The faestorm ignites $N!", ch, NULL, victim, TO_NOTVICT);
	    }
	}
    }
    else if (storm[0] == 'i')
    {
	wait = 15;
	if (!IS_ITEMAFF(victim, ITEMA_ICESHIELD) || number_range(1, 3) == 1)
	{
	    dam *= 2;
	    WAIT_STATE(victim, 20);
	    act("Your faestorm freezes $N!", ch, NULL, victim, TO_CHAR);
	    act("$n's faestorm freezes you!", ch, NULL, victim, TO_VICT);
	    act("The faestorm freezes $N!", ch, NULL, victim, TO_NOTVICT);
	}
    }
    else
    {
	cap = 3000;
	if (!IS_ITEMAFF(victim, ITEMA_SHOCKSHIELD) || number_range(1, 4) == 1) dam *= 3;
    }
    /* The court's own storm strikes half again as hard. */
    if (kind == fae_clan(ch))
    {
	dam += dam / 2;
	cap += cap / 2;
    }
    if (dam > cap) dam = cap;

    act("Your faestorm consumes $N!", ch, NULL, victim, TO_CHAR);
    act("$n's faestorm consumes you!", ch, NULL, victim, TO_VICT);
    act("$n's faestorm consumes $N!", ch, NULL, victim, TO_NOTVICT);
    WAIT_STATE(ch, wait);
    damage(ch, victim, dam, TYPE_SPELL, "faestorm");
}

void do_wail(CHAR_DATA *ch, char *argument)
{
    CHAR_DATA *victim;
    char arg[MAX_INPUT_LENGTH];
    long dam;

    if (!fae_check(ch)) return;
    one_argument(argument != NULL ? argument : "", arg);
    if (!fae_need(ch, FAE_ATTACK, 8, "You are not skilled enough with the elements to use the wail.\n\r")) return;
    if ((victim = fae_target(ch, arg, "Who do you wish to use the wail upon?\n\r")) == NULL) return;
    if (!fae_attack_ready(ch, victim, "a wail")) return;

    /* One time in ten the wail strips a foe's battle state. */
    if (!IS_NPC(victim) && number_range(1, 10) == 1)
    {
	if (IS_NINJA(victim) && victim->pcdata->wolf > 0)
	{
	    victim->pcdata->wolf = 0;
	    act("$n's wail drives you from the path of michi!", ch, NULL, victim, TO_VICT);
	    act("Your wail drives $N from michi!", ch, NULL, victim, TO_CHAR);
	}
	if (IS_WEREWOLF(victim) && IS_SET(victim->act, PLR_WOLFMAN))
	{
	    do_unwerewolf(victim, "");
	    act("$n's wail drives the wolf from your mind!", ch, NULL, victim, TO_VICT);
	    act("Your wail drives out $N's wolf!", ch, NULL, victim, TO_CHAR);
	}
    }

    dam = char_damroll(ch);
    if (dam < 0) dam = 0;
    if (!IS_AFFECTED(victim, AFF_SANCTUARY)) dam *= 2;
    act("Your wail tears through the mind of $N!", ch, NULL, victim, TO_CHAR);
    act("$n's wail tears through your mind!", ch, NULL, victim, TO_VICT);
    act("$n's wail tears through the mind of $N!", ch, NULL, victim, TO_NOTVICT);
    WAIT_STATE(ch, 12);
    damage(ch, victim, dam, TYPE_SPELL, "wail");
}

/* ------------------------------------------------------------- travel */

void do_soar(CHAR_DATA *ch, char *argument)
{
    CHAR_DATA *victim;
    char arg[MAX_INPUT_LENGTH];

    if (!fae_check(ch)) return;
    one_argument(argument != NULL ? argument : "", arg);
    if (!fae_need(ch, FAE_ATTACK, 7, "Your wings are not yet strong enough to carry you.\n\r")) return;
    if (!IS_POLYAFF(ch, POLY_FAE))
    {
	send_to_char("You cannot soar under the glamour.\n\r", ch);
	return;
    }
    if (ch->fight_timer > 0 || ch->fighting != NULL)
    {
	send_to_char("You need to recover from your fight before you can fly.\n\r", ch);
	return;
    }
    if (arg[0] == '\0')
    {
	send_to_char("Whom do you wish to fly to?\n\r", ch);
	return;
    }
    if ((victim = get_char_world(ch, arg)) == NULL || victim == ch || victim->in_room == NULL
     || (IS_NPC(victim) && victim->level > 500))
    {
	send_to_char("You search the winds, but can find no such entity.\n\r", ch);
	return;
    }
    if (victim->in_room == ch->in_room)
    {
	send_to_char("But you are already there!\n\r", ch);
	return;
    }
    if (IS_SET(victim->in_room->room_flags, ROOM_PRIVATE)
     || IS_SET(victim->in_room->room_flags, ROOM_SOLITARY)
     || IS_SET(victim->in_room->room_flags, ROOM_NO_TELEPORT)
     || IS_SET(ch->in_room->room_flags, ROOM_NO_TELEPORT)
     || IS_SET(victim->extra, EXTRA_ILLUSION)
     || (!IS_NPC(victim) && !IS_EXTRA(victim, EXTRA_SUMMON)))
    {
	send_to_char("You are unable to focus on their location.\n\r", ch);
	if (!IS_NPC(victim) && IS_MORE(victim, MORE_GUARDIAN))
	{
	    guardian_message(victim);
	    act("$n just failed to soar to you.", ch, NULL, victim, TO_VICT);
	}
	return;
    }

    act("$n untucks $s wings and leaps into the air.", ch, NULL, NULL, TO_ROOM);
    send_to_char("You leap into the air.\n\r", ch);
    char_from_room(ch);
    char_to_room(ch, victim->in_room);
    do_look(ch, "auto");
    send_to_char("You land gracefully.\n\r", ch);
    act("$n drops from the sky into a soft crouch.", ch, NULL, NULL, TO_ROOM);
    WAIT_STATE(ch, 8);
}

/* ------------------------------------------------------------ defence */

void do_earthshield(CHAR_DATA *ch, char *argument)
{
    if (!fae_check(ch)) return;
    if (!fae_need(ch, FAE_DEFENCE, 1, "You don't possess the ability to wrap yourself in earth magic.\n\r")) return;

    if (fae_shielded(ch))
    {
	REMOVE_BIT(ch->pcdata->powers[FAE_FLAGS], FAE_EARTHSHIELD);
	send_to_char("The earth magic returns to the mother.\n\r", ch);
    }
    else
    {
	SET_BIT(ch->pcdata->powers[FAE_FLAGS], FAE_EARTHSHIELD);
	send_to_char("You wrap yourself in the protective embrace of earth magic!\n\r", ch);
	act("Earth magic wraps protectively about $n.", ch, NULL, NULL, TO_ROOM);
    }
    refresh_equipment_state(ch);
}

/* ---------------------------------------------------------- equipment */

void do_faeequipment(CHAR_DATA *ch, char *argument)
{
    static const struct { const char *name; long vnum; long wear; } pieces[] =
    {
	{ "crown",    OBJ_VNUM_FAE_CROWN,    ITEM_WEAR_HEAD  },
	{ "cape",     OBJ_VNUM_FAE_CAPE,     ITEM_WEAR_ABOUT },
	{ "cloak",    OBJ_VNUM_FAE_CAPE,     ITEM_WEAR_ABOUT },
	{ "talisman", OBJ_VNUM_FAE_TALISMAN, ITEM_WEAR_HOLD  },
	{ "pendant",  OBJ_VNUM_FAE_PENDANT,  ITEM_WEAR_NECK  },
	{ "rapier",   OBJ_VNUM_FAE_RAPIER,   0               },  /* a weapon */
	{ NULL, 0, 0 }
    };
    OBJ_INDEX_DATA *pObjIndex;
    OBJ_DATA *obj;
    char arg[MAX_INPUT_LENGTH];
    int n;

    if (!fae_check(ch)) return;
    one_argument(argument != NULL ? argument : "", arg);
    for (n = 0; pieces[n].name != NULL; n++)
	if (arg[0] != '\0' && !str_cmp(arg, pieces[n].name)) break;
    if (pieces[n].name == NULL)
    {
	send_to_char("Which piece of fae equipment: Crown, Cape, Talisman, Pendant or Rapier?\n\r"
		     "Each costs 100 primal and 400 quest points.\n\r", ch);
	return;
    }
    if (ch->primal < 100 || ch->pcdata->quest < 400)
    {
	send_to_char("It costs 100 points of primal and 400 quest points to create fae equipment.\n\r", ch);
	return;
    }
    if ((pObjIndex = get_obj_index(pieces[n].vnum)) == NULL
     || !IS_SET(pObjIndex->wear_flags, ITEM_TAKE)
     || (pieces[n].wear != 0 && !IS_SET(pObjIndex->wear_flags, pieces[n].wear))
     || (pieces[n].wear == 0 && pObjIndex->item_type != ITEM_WEAPON)
     || pObjIndex->weight < 0)
    {
	send_to_char("The fae relic template is missing; please tell staff.\n\r", ch);
	return;
    }
    if (ch->carry_weight < 0 || ch->carry_weight > LONG_MAX - pObjIndex->weight)
    {
	send_to_char("You cannot safely carry that.\n\r", ch);
	return;
    }

    obj = create_object(pObjIndex, 50);
    obj_to_char(obj, ch);
    ch->primal -= 100;
    ch->pcdata->quest -= 400;
    obj->points += 400;
    free_string(obj->questmaker);
    obj->questmaker = str_dup(ch->name);
    free_string(obj->questowner);
    obj->questowner = str_dup(ch->name);
    act("$p appears in your hands.", ch, obj, NULL, TO_CHAR);
    act("$p appears in $n's hands.", ch, obj, NULL, TO_ROOM);
}

/* ---------------------------------------------------------- bloodpact */

/* The stat floor for a new Fae, shared by autoclass and bloodpact. */
bool fae_requirements(CHAR_DATA *ch)
{
    return raw_stat(ch, STAT_STR) >= 2 && raw_stat(ch, STAT_DEX) >= 3
	&& raw_stat(ch, STAT_CON) >= 2 && raw_stat(ch, STAT_INT) >= 2
	&& raw_stat(ch, STAT_WIS) >= 3;
}

void fae_initialize(CHAR_DATA *ch, long court)
{
    ch->class = CLASS_FAE;
    ch->pcdata->powers[FAE_ATTACK] = 0;
    ch->pcdata->powers[FAE_DEFENCE] = 0;
    ch->pcdata->powers[FAE_FLAGS] = 0;
    fae_set_clan(ch, court >= FAE_CLAN_FIRE && court <= FAE_CLAN_LIGHTNING ? court : FAE_CLAN_NONE);
    refresh_equipment_state(ch);
}

static bool fae_recruitable(CHAR_DATA *ch, CHAR_DATA *victim, bool tell)
{
    const char *why = NULL;

    if (victim == NULL || IS_NPC(victim) || victim->pcdata == NULL) why = "Only players can share fae blood.\n\r";
    else if (victim == ch) why = "You cannot form a bloodpact with yourself.\n\r";
    else if (IS_BUI(victim)) why = "Not on staff.\n\r";
    else if (victim->class != CLASS_NONE || victim->pcdata->hybrid_present) why = "They already follow another path.\n\r";
    else if (!IS_AWA(victim)) why = "They must reach avatar first.\n\r";
    else if (victim->pcdata->player_load_failed || victim->desc == NULL) why = "They are in no state to accept.\n\r";
    else if (!fae_requirements(victim)) why = "They do not meet the requirements of the fae.\n\r";
    if (why != NULL && tell) send_to_char(why, ch);
    return why == NULL;
}

void do_bloodpact(CHAR_DATA *ch, char *argument)
{
    char arg1[MAX_INPUT_LENGTH];
    char arg2[MAX_INPUT_LENGTH];
    CHAR_DATA *victim;
    time_t now = time(NULL);
    int n, slot = -1;

    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL || ch->in_room == NULL) return;
    argument = one_argument(argument != NULL ? argument : "", arg1);
    one_argument(argument, arg2);

    /* The recruit's half: bloodpact accept <fae>. */
    if (!str_cmp(arg1, "accept"))
    {
	if (arg2[0] == '\0' || (victim = get_char_room(ch, arg2)) == NULL || IS_NPC(victim))
	{
	    send_to_char("Accept a bloodpact from whom?  They must be here.\n\r", ch);
	    return;
	}
	for (n = 0; n < FAE_OFFER_LIMIT; n++)
	    if (fae_offers[n].from[0] && !str_cmp(fae_offers[n].from, victim->name)
	     && !str_cmp(fae_offers[n].to, ch->name) && now - fae_offers[n].when <= FAE_OFFER_TTL)
		break;
	if (n == FAE_OFFER_LIMIT)
	{
	    send_to_char("They have not offered you a bloodpact.\n\r", ch);
	    return;
	}
	fae_offers[n].from[0] = '\0';
	if (!IS_FAE(victim) || fae_rank(victim, FAE_ATTACK) < 9 || fae_rank(victim, FAE_DEFENCE) < 9
	 || victim->primal < 100)
	{
	    send_to_char("The bloodpact fails; they can no longer complete it.\n\r", ch);
	    return;
	}
	if (!fae_recruitable(victim, ch, FALSE))
	{
	    send_to_char("You cannot take fae blood now.\n\r", ch);
	    return;
	}
	victim->primal -= 100;
	fae_initialize(ch, fae_clan(victim));   /* the recruit joins the Fae's court */
	act("You form a bloodpact with $N, and fae blood runs in $S veins.", victim, NULL, ch, TO_CHAR);
	act("$n forms a bloodpact with you; fae blood runs in your veins.", victim, NULL, ch, TO_VICT);
	act("$n forms a bloodpact with $N.", victim, NULL, ch, TO_NOTVICT);
	if (fae_clan(ch) != FAE_CLAN_NONE)
	{
	    char joined[MAX_STRING_LENGTH];
	    snprintf(joined, sizeof joined, "You are now one of the #gFae#n, of the %s%s#n.\n\r",
		fae_courts[fae_clan(ch)].colour, fae_clan_name(fae_clan(ch)));
	    send_to_char(joined, ch);
	}
	else
	    send_to_char("You are now one of the #gFae#n.\n\r", ch);
	save_char_obj(victim);
	save_char_obj(ch);
	return;
    }

    if (!IS_FAE(ch))
    {
	send_to_char("You want to slit your palm and share your blood?  Why?\n\r", ch);
	return;
    }
    if (fae_rank(ch, FAE_ATTACK) < 9 || fae_rank(ch, FAE_DEFENCE) < 9)
    {
	send_to_char("You need Attack 9 and Defence 9 to form a bloodpact.\n\r", ch);
	return;
    }
    if (arg1[0] == '\0')
    {
	send_to_char("Form a bloodpact with whom?\n\r", ch);
	return;
    }
    if ((victim = get_char_room(ch, arg1)) == NULL)
    {
	send_to_char("They aren't here.\n\r", ch);
	return;
    }
    if (!fae_recruitable(ch, victim, TRUE)) return;
    if (ch->primal < 100)
    {
	send_to_char("A bloodpact costs you 100 primal.\n\r", ch);
	return;
    }

    for (n = 0; n < FAE_OFFER_LIMIT; n++)
    {
	if (fae_offers[n].from[0] && !str_cmp(fae_offers[n].from, ch->name)
	 && !str_cmp(fae_offers[n].to, victim->name)) { slot = n; break; }
	if (slot < 0 && (!fae_offers[n].from[0] || now - fae_offers[n].when > FAE_OFFER_TTL)) slot = n;
    }
    if (slot < 0) slot = 0;
    snprintf(fae_offers[slot].from, sizeof fae_offers[slot].from, "%s", ch->name);
    snprintf(fae_offers[slot].to, sizeof fae_offers[slot].to, "%s", victim->name);
    fae_offers[slot].when = now;
    act("You slit your palm and offer $N a bloodpact.", ch, NULL, victim, TO_CHAR);
    act("$n slits $s palm and offers you a bloodpact.  Type 'bloodpact accept $n' to become fae.",
	ch, NULL, victim, TO_VICT);
    act("$n slits $s palm and offers $N a bloodpact.", ch, NULL, victim, TO_NOTVICT);
}

/* ----------------------------------------------------------- channel */

void do_windwhisper(CHAR_DATA *ch, char *argument)
{
    if (ch == NULL) return;
    if ((!IS_FAE(ch) && !IS_IMM(ch)) || IS_SET(ch->deaf, CHANNEL_WINDWHISPER))
    {
	send_to_char("You aren't on that channel!\n\r", ch);
	return;
    }
    talk_channel(ch, argument, CHANNEL_WINDWHISPER, "windwhisper");
}
