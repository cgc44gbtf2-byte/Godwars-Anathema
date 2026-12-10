#if defined(macintosh)
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "classes/hybrid/access.h"

/* Ends Dragon Form if active: wings, horns, claws, nightsight and fangs
 * first, then the body. Only the Dragon parent sets POLY_DRAGONFORM. */
bool dragon_form_revert( CHAR_DATA *ch )
{
    if (ch == NULL || IS_NPC(ch) || !IS_POLYAFF(ch, POLY_DRAGONFORM)) return FALSE;
    if (hybrid_dragon_out(ch, DRAG_HORNSOUT)) do_horns(ch,"");
    if (hybrid_dragon_out(ch, DRAG_WINGSOUT)) do_wings(ch,"");
    if (IS_VAMPAFF(ch, VAM_CLAWS)) do_claws(ch,"");
    if (IS_VAMPAFF(ch, VAM_NIGHTSIGHT)) do_nightsight(ch,"");
    if (IS_VAMPAFF(ch, VAM_FANGS)) do_fangs(ch,"");
    free_string(ch->morph);
    ch->morph = str_dup("");
    REMOVE_BIT(ch->affected_by, AFF_POLYMORPH);
    REMOVE_BIT(ch->vampaff, VAM_DISGUISED);
    REMOVE_BIT(ch->polyaff, POLY_DRAGONFORM);
    ch->pcdata->atm = 0;
    refresh_equipment_state(ch);
    send_to_char("Your body shrinks back to its human form.\n\r",ch);
    act("A large dragon's body shrinks into the form of $n.",ch,NULL,NULL,TO_ROOM);
    update_style(ch);
    return TRUE;
}

void do_dragonform( CHAR_DATA *ch, char *argument )
{
    char arg[MAX_INPUT_LENGTH];
    char c1[MAX_STRING_LENGTH];
    char c2[MAX_STRING_LENGTH];
    char age[MAX_STRING_LENGTH];

    argument = one_argument( argument, arg );

    if (IS_NPC(ch)) return;
    if (!hybrid_power_parent(ch, CLASS_DRAGON))
    {
        send_to_char("Huh?\n\r",ch);
        return;
    }
    /* A secondary grows into the form with its first bought age. */
    if (!IS_DRAGON(ch) && !IS_POLYAFF(ch,POLY_DRAGONFORM) &&
        hybrid_dragon_age(ch) >= AGE_HATCHLING)
    {
        send_to_char("Grow one age first (selfbrid dragon age learn).\n\r",ch);
        return;
    }
    /* Any other body (a hybrid's Chimera, Phoenix, Werewolf or Vampire
     * form) first: two forms never stack. */
    if ((IS_AFFECTED(ch,AFF_POLYMORPH) && !IS_POLYAFF(ch,POLY_DRAGONFORM))
     || (ch->polyaff & ~POLY_DRAGONFORM) != 0)
    {
	send_to_char( "You cannot change from this form.\n\r", ch );
	return;
    }
    if (IS_AFFECTED(ch,AFF_POLYMORPH) && !IS_VAMPAFF(ch,VAM_DISGUISED))
    {
        send_to_char( "Not while polymorphed.\n\r", ch );
        return;
    }
    if (dragon_form_revert(ch))
    {
	do_autosave(ch, "");
	return;
    }
    switch (hybrid_dragon_color(ch))
    {
	case RED_MAGIC:		sprintf(c1, "#R"); sprintf(c2, "Red");		break;
	case PURPLE_MAGIC:	sprintf(c1, "#o"); sprintf(c2, "Bronze");	break;
	case BLUE_MAGIC:	sprintf(c1, "#L"); sprintf(c2, "Blue");		break;
	case GREEN_MAGIC:	sprintf(c1, "#7"); sprintf(c2, "Silver");	break;
	case YELLOW_MAGIC:	sprintf(c1, "#y"); sprintf(c2, "Gold");		break;
	case BLACK_MAGIC:	sprintf(c1, "#0"); sprintf(c2, "Black");	break;
	default:		stc("Bug, report to Akuma(color).\n\r", ch); return;
    }
    switch (hybrid_dragon_age(ch))
    {
	case AGE_HATCHLING:	sprintf(age, "%sA Hatchling %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_VYOUNG:	sprintf(age, "%sA Very Young %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_YOUNG:		sprintf(age, "%sA Young %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_JUVENILE:	sprintf(age, "%sA Juvenile %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_YADULT:	sprintf(age, "%sA Young Adult %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_ADULT:		sprintf(age, "%sAn Adult %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_MATURE:	sprintf(age, "%sA Mature Adult %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_OLD:		sprintf(age, "%sAn Old %s Dragon#n[#0%s#n]", c1, c2, ch->name);		break;
	case AGE_VOLD:		sprintf(age, "%sA Very Old %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_ANCIENT:	sprintf(age, "%sAn Ancient %s Dragon#n[#0%s#n]", c1, c2, ch->name);	break;
	case AGE_WYRM:		sprintf(age, "%sA %s Wyrm#n[#0%s#n]", c1, c2, ch->name);		break;
	case AGE_AWYRM:		sprintf(age, "%sAn Ancient %s Wyrm#n[#0%s#n]", c1, c2, ch->name);	break;
	default:		stc("Bug, report to Akuma(age).\n\r", ch); return;
    }

    stc("Your body grows into a large dragon.\n\r", ch);
    act("$n's body grows and distorts into a large dragon.", ch, NULL, NULL, TO_ROOM);

    reset_form_stats(ch);
    SET_BIT(ch->affected_by, AFF_POLYMORPH);
    SET_BIT(ch->vampaff, VAM_DISGUISED);
    SET_BIT(ch->polyaff, POLY_DRAGONFORM);
    free_string(ch->morph);
    ch->morph = str_dup(age);

    refresh_equipment_state(ch);

    if (hybrid_power_dragon(ch, DRAG_CLAWS)) do_claws(ch,"");
    if (hybrid_power_dragon(ch, DRAG_HORNS)) do_horns(ch,"");
    if (hybrid_power_dragon(ch, DRAG_WINGS)) do_wings(ch,"");
    if (hybrid_power_dragon(ch, DRAG_FANGS)) do_fangs(ch,"");
    if (hybrid_power_dragon(ch, DRAG_NIGHT)) do_nightsight(ch,"");
    update_style(ch);
    do_autosave(ch, "");
    return;
}

void do_dbreath( CHAR_DATA *ch, char *argument )
{
    char arg[MAX_INPUT_LENGTH];
    CHAR_DATA *victim;

    one_argument(argument, arg);

    if (IS_NPC(ch)) return;
    if (!hybrid_power_parent(ch, CLASS_DRAGON))
    {
	stc("Huh?\n\r",ch);
        return;
    }
    if (!hybrid_power_dragon(ch, DRAG_BREATH))
    {
	stc("You do not have the breath ability yet.\n\r",ch);
	return;
    }
    if (!IS_POLYAFF(ch,POLY_DRAGONFORM))
    {
        stc("You must be in dragon form to use your breath weapon.\n\r",ch);
        return;
    }
    if (arg[0] == '\0' && ch->fighting == NULL)
    {
        send_to_char("Who do you wish to use breath on?\n\r",ch);
        return;
    }
    if ((victim = arg[0] ? get_char_room(ch, arg) : ch->fighting) == NULL)
    {
	send_to_char( "They aren't here.\n\r", ch );
	return;
    }
    if (is_safe(ch,victim)) return;

    one_hit(ch, victim, TYPE_HIT, "breath");
    WAIT_STATE(ch, 8);
    return;
}

void do_dust(CHAR_DATA *ch, char *argument)
{
    char arg[MAX_STRING_LENGTH];
    long sn;
    AFFECT_DATA af;
    CHAR_DATA *victim;

    one_argument(argument, arg);

    if(IS_NPC(ch)) return;
    if(!hybrid_power_parent(ch, CLASS_DRAGON))
    {
	stc("Huh?\n\r",ch);
	return;
    }
    if (!hybrid_power_dragon(ch, DRAG_DUST))
    {
	stc("You do not have the dust ability yet.\n\r",ch);
	return;
    }
    if (!IS_POLYAFF(ch,POLY_DRAGONFORM))
    {
        stc("You must be in dragon form to use dust.\n\r",ch);
        return;
    }
    if (!hybrid_dragon_out(ch, DRAG_WINGSOUT))
    {
	stc("You must have your wings to use dust.\n\r",ch);
	return;
    }
    if ((victim = arg[0] == '\0' ? ch->fighting : NULL) == NULL)
    {
	if(arg[0] == '\0')
	{
	    stc("Dust whom?\r\n",ch);
	    return;
	}
	if((victim = get_char_room(ch,arg)) == NULL)
	{
	    stc("How can you dust someone who is not here?\r\n",ch);
	    return;
	}
    }
    if (is_safe(ch,victim)) return;

    if (!IS_NPC(victim))
    {
	if (effective_holylight(victim)) strip_holylight(victim);
	else
	{
/*	    stc("They are unaffected by your dust",ch);
	    WAIT_STATE(ch,24);
	    return; */
	}
    }

    if (!IS_AFFECTED(victim, AFF_BLIND))
    {
	if ((sn = skill_lookup("blind")) < 0) return;
	af.type      = sn;
	af.location  = APPLY_HITROLL;
	af.modifier  = -50;
	af.duration  = 20;
	af.bitvector = AFF_BLIND;
	affect_to_char(victim, &af);
    }
    act("You use your wings to blow dust into $N's eyes!",ch,NULL,victim,TO_CHAR);
    act("$n uses $s wings to blow dust into $N's eyes!",ch,NULL,victim,TO_NOTVICT);
    act("$n uses $s wings to blow dust into your eyes!",ch,NULL,victim,TO_VICT);
    WAIT_STATE(ch,24);
    return;
}

void do_stail( CHAR_DATA *ch, char *argument )
{
    char arg [MAX_INPUT_LENGTH];
    CHAR_DATA *victim;
    long dam;

    one_argument( argument, arg );

    if (IS_NPC(ch)) return;
    if (!hybrid_power_parent(ch, CLASS_DRAGON))
    {
	stc("Huh?\n\r",ch);
	return;
    }
    if (!hybrid_power_dragon(ch, DRAG_TAIL))
    {
	stc("You do not have the spiked tail ability yet.\n\r",ch);
	return;
    }
    if (!IS_POLYAFF(ch,POLY_DRAGONFORM))
    {
	stc("You must be in dragon form to use your tail.\n\r",ch);
	return;
    }
    if (arg[0] == '\0' && ch->fighting == NULL)
    {
	stc("Who do you wish to use your spiked tail on?\n\r",ch);
	return;
    }
    if ((victim = arg[0] ? get_char_room(ch, arg) : ch->fighting) == NULL)
    {
	stc("They aren't here.\n\r",ch);
	return;
    }
    if (is_safe(ch,victim)) return;

    dam = 500 + char_damroll(ch);

    one_hit( ch, victim, TYPE_HIT, "spiked tail" );
    WAIT_STATE(ch,8);
    return;
}


void do_horns( CHAR_DATA *ch, char *argument )
{
    char arg[MAX_INPUT_LENGTH];

    one_argument( argument, arg );

    if (IS_NPC(ch)) return;

    if (!hybrid_power_parent(ch, CLASS_DRAGON))
    {
        stc("Huh?\n\r",ch);
        return;
    }

    if (hybrid_dragon_out(ch, DRAG_HORNSOUT) )
    {
        send_to_char("Your horns slide back into your skull.\n\r",ch);
        act("$n's horns slide back into $s skull.",ch,NULL,NULL,TO_ROOM);
        REMOVE_BIT(*hybrid_dragon_skill_bits(ch), DRAG_HORNSOUT);
        return;
    }

    if (!hybrid_power_dragon(ch, DRAG_HORNS))
    {
        stc("You do not have the horn ability yet.\n\r",ch);
        return;
    }

    if (!IS_POLYAFF(ch,POLY_DRAGONFORM))
    {
        stc("You must be in dragon form to use horns.\n\r",ch);
        return;
    }

    send_to_char("You grow horns from your skull.\n\r",ch);
    act("$n's horns sprout from $s skull.",ch,NULL,NULL,TO_ROOM);
    SET_BIT(*hybrid_dragon_skill_bits(ch), DRAG_HORNSOUT);
    return;
}

void do_dragonskill( CHAR_DATA *ch, char *argument )
{
    char arg[MIL];
    char buf[MSL];
    long age, skill, cost, qpcost = 0;

    one_argument(argument, arg);

    if (!IS_DRAGON(ch))
    {
	stc("Huh?\n\r", ch);
	return;
    }

    if (arg[0] == '\0')
    {
	stc("View eligible choices: dragonskill (free).\n\r"
    "Buy a skill: dragonskill <skill> (DP; required age applies).\n\r"
    "Buy the next age: dragonskill age (DP/QP).\n\r"
    "Purchases spend immediately; learning a skill does not activate it.\n\r"
    "Skill DP: fangs/nightsight 1000; claws/horns 2000; wings/breath 3000;\n\r"
    "tail 4000; truesight 5000; dust 6000; magic/scry 7000;\n\r"
    "readaura 8000; shield 9000. Known skills cannot be bought twice.\n\r"
    "Age DP/QP by current age: Hatchling 2500/0; Very Young 5000/0;\n\r"
    "Young 7500/0; Juvenile 10000/0; Young Adult 15000/500;\n\r"
    "Adult 25000/1000; Mature Adult 35000/1500; Old 50000/2000;\n\r"
    "Very Old 70000/2500; Ancient 100000/3000. Age purchases stop at Wyrm.\n\r"
    "Eligible choices:\n\r", ch);
	stc(" Age", ch);
	if (ch->vampgen <= AGE_VYOUNG)	stc(", Fangs, Nightsight", ch);
	if (ch->vampgen <= AGE_YOUNG)	stc(", Claws, Horns", ch);
	if (ch->vampgen <= AGE_JUVENILE)stc(", Wings, Breath", ch);
	if (ch->vampgen <= AGE_YADULT)	stc(", Tail", ch);
	if (ch->vampgen <= AGE_ADULT)	stc(", Truesight", ch);
	if (ch->vampgen <= AGE_MATURE)	stc(", Dust", ch);
	if (ch->vampgen <= AGE_OLD)	stc(", Magic, Scry", ch);
	if (ch->vampgen <= AGE_VOLD)	stc(", Readaura", ch);
	if (ch->vampgen <= AGE_ANCIENT)	stc(", Shield", ch);
	stc(".\n\r", ch);
	return;
    }

    if (!str_cmp(arg, "fangs"))			{age = AGE_VYOUNG; skill = DRAG_FANGS;}
    else if (!str_cmp(arg, "nightsight"))	{age = AGE_VYOUNG; skill = DRAG_NIGHT;}
    else if (!str_cmp(arg, "claws"))		{age = AGE_YOUNG; skill = DRAG_CLAWS;}
    else if (!str_cmp(arg, "horns"))		{age = AGE_YOUNG; skill = DRAG_HORNS;}
    else if (!str_cmp(arg, "wings"))		{age = AGE_JUVENILE; skill = DRAG_WINGS;}
    else if (!str_cmp(arg, "breath"))		{age = AGE_JUVENILE; skill = DRAG_BREATH;}
    else if (!str_cmp(arg, "tail"))		{age = AGE_YADULT; skill = DRAG_TAIL;}
    else if (!str_cmp(arg, "truesight"))	{age = AGE_ADULT; skill = DRAG_TRUESIGHT;}
    else if (!str_cmp(arg, "dust"))		{age = AGE_MATURE; skill = DRAG_DUST;}
    else if (!str_cmp(arg, "magic"))		{age = AGE_OLD; skill = DRAG_MAGIC;}
    else if (!str_cmp(arg, "scry"))		{age = AGE_OLD; skill = DRAG_SCRY;}
    else if (!str_cmp(arg, "readaura"))		{age = AGE_VOLD; skill = DRAG_READAURA;}
    else if (!str_cmp(arg, "shield"))		{age = AGE_ANCIENT; skill = DRAG_SHIELD;}
    else if (!str_cmp(arg, "age"))
    {
	switch(ch->vampgen)
	{
	    default: stc("You have attained the highest possible age.\n\r", ch); return;
	    case AGE_HATCHLING:	cost = 2500; break;
	    case AGE_VYOUNG:	cost = 5000; break;
	    case AGE_YOUNG:	cost = 7500; break;
	    case AGE_JUVENILE:	cost = 10000; break;
	    case AGE_YADULT:	cost = 15000; qpcost = 500; break;
	    case AGE_ADULT:	cost = 25000; qpcost = 1000; break;
	    case AGE_MATURE:	cost = 35000; qpcost = 1500; break;
	    case AGE_OLD:	cost = 50000; qpcost = 2000; break;
	    case AGE_VOLD:	cost = 70000; qpcost = 2500; break;
	    case AGE_ANCIENT:	cost = 100000; qpcost = 3000; break;
	}

	if (ch->pcdata->classpoints[CP_CURRENT] < cost || ch->pcdata->quest < qpcost)
	{
	    sprintf(buf, "You require %li DP and %li QP to advance to the next age.\n\r", cost, qpcost);
	    stc(buf, ch);
	    return;
	}
	ch->vampgen--;
	ch->pcdata->quest -= qpcost;
	ch->pcdata->classpoints[CP_CURRENT] -= cost;
        stc("You have now gone up in age.\n\r", ch);
	return;
    }
    else
    {
        do_dragonskill(ch, "");
        return;
    }
    if (ch->vampgen > age)
    {
	do_dragonskill(ch, "");
	return;
    }

    if (IS_DRAGAFF(ch, skill))
    {
	stc("You already have that skill.\n\r", ch);
	return;
    }

    cost = 1000 * (12 - age);
    if (ch->pcdata->classpoints[CP_CURRENT] < cost)
    {
	sprintf(buf, "You need %li dp to learn that skill.\n\r", cost);
	stc(buf, ch);
	return;
    }
    SET_BIT(ch->pcdata->dragskills, skill);
    ch->pcdata->classpoints[CP_CURRENT] -= cost;
    stc("You learn a Dragon skill.\n\r", ch);
    return;
}

void do_wings( CHAR_DATA *ch, char *argument )
{
    char arg [MAX_INPUT_LENGTH];

    one_argument( argument, arg );

    if (IS_NPC(ch)) return;
    if (!hybrid_power_parent(ch, CLASS_DRAGON))
    {
        stc("Huh?\n\r",ch);
        return;
    }
    if (!hybrid_power_dragon(ch, DRAG_WINGS))
    {
        stc("You do not have the wings ability yet.\n\r",ch);
        return;
    }
    if (!IS_POLYAFF(ch,POLY_DRAGONFORM))
    {
        stc("You must be in dragon form to use wings.\n\r",ch);
        return;
    }

    if (hybrid_dragon_out(ch, DRAG_WINGSOUT))
    {
        send_to_char("Your wings slide back into your back.\n\r",ch);
        act("$n's wings slide back into $s back.",ch,NULL,NULL,TO_ROOM);
        REMOVE_BIT(*hybrid_dragon_skill_bits(ch), DRAG_WINGSOUT);
        return;
    }

    send_to_char("You grow wings from your back.\n\r",ch);
    act("$n's wings protrude from $s back.",ch,NULL,NULL,TO_ROOM);
    SET_BIT(*hybrid_dragon_skill_bits(ch), DRAG_WINGSOUT);
    return;
}
