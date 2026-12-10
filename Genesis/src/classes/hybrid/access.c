/* Effective access, not raw storage or permission to activate a shared form. */
#include <sys/types.h>
#include <stdio.h>
#include "../../merc.h"
#include "access.h"
#include "player.h"

const HYBRID_STATE *hybrid_live_secondary(const CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata ||
        ch->pcdata->hybrid_present != 1 || !hybrid_player_save_valid(ch))
        return NULL;
    const HYBRID_STATE *s=&ch->pcdata->hybrid;
    /* Old records remain unconfigured, not guessed into a free native build. */
    if ((s->secondary_class==CLASS_VAMPIRE ||
         s->secondary_class==CLASS_MAGE ||
         s->secondary_class==CLASS_DRAGON) && !s->secondary_build)
        return NULL;
    if (s->secondary_class==CLASS_VAMPIRE &&
        (s->secondary_generation<1 || s->secondary_blood[BLOOD_POOL]<1))
        return NULL;
    if (s->secondary_class==CLASS_DRAGON && s->secondary_generation<1)
        return NULL;
    if (s->secondary_class==CLASS_WEREWOLF &&
        s->secondary_progression.wolf_rank<1) return NULL;
    if (s->secondary_class==CLASS_MAGE &&
        s->secondary_progression.arete<1) return NULL;
    return s;
}

int hybrid_power_parent(const CHAR_DATA *ch,long parent)
{
    if (!ch || IS_NPC(ch) || !hybrid_parent_name(parent)) return 0;
    /* An original needs no player record for its own class, as natively. */
    if (ch->class==parent) return 1;
    if (!ch->pcdata) return 0;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    return s && s->secondary_class==parent;
}

static int discipline(size_t i)
{
    switch (i) {
    case DISC_ANIMALISM:case DISC_AUSPEX:case DISC_CELERITY:
    case DISC_CHIMERSTRY:case DISC_DOMINATE:
    case DISC_FORTITUDE:case DISC_NECROMANCY:
    case DISC_OBFUSCATE:case DISC_OBTENEBRATION:case DISC_POTENCE:
    case DISC_PRESENCE:case DISC_PROTEAN:case DISC_QUIETUS:
    case DISC_SERPENTIS:case DISC_THAUMATURGY:case DISC_VICISSITUDE:
        return 1;
    default:return 0;
    }
}

long hybrid_power_rank(CHAR_DATA *ch, long parent,
                       enum hybrid_training_tree tree, size_t i)
{
    if (!ch || IS_NPC(ch)) return 0;
    /* Power ownership is training-based, never body/form-based: trained
     * primary and secondary powers remain available in every hybrid form. */
    /* Validate before even a primary getter (some log bad indexes). */
    int valid=0;
    switch (tree) {
    case HYBRID_TRAIN_BREED:valid=parent==CLASS_WEREWOLF&&i<3;break;
    case HYBRID_TRAIN_AUSPICE:valid=parent==CLASS_WEREWOLF&&i<5;break;
    case HYBRID_TRAIN_TRIBE:valid=parent==CLASS_WEREWOLF&&i<=TRIBE_WENDIGOS;break;
    case HYBRID_TRAIN_DISCIPLINE:valid=parent==CLASS_VAMPIRE&&discipline(i);break;
    case HYBRID_TRAIN_SPHERE:valid=parent==CLASS_MAGE&&i<9;break;
    case HYBRID_TRAIN_ELEMENT:valid=parent==CLASS_ELEM&&i>=ELEM_FIRE&&i<=ELEM_INFIN;break;
    case HYBRID_TRAIN_COLOR:valid=parent==CLASS_SORCERER&&i<6;break;
    case HYBRID_TRAIN_HIGHLAND:valid=parent==CLASS_HIGHLANDER&&i<4;break;
    case HYBRID_TRAIN_NINJA:valid=parent==CLASS_NINJA&&i<3;break;
    case HYBRID_TRAIN_MONK:valid=parent==CLASS_MONK&&i<3;break;
    default:break;
    }
    if (!valid) return 0;
    if (ch->class==parent) {
        switch (tree) {
        case HYBRID_TRAIN_BREED:return get_breed(ch,i);
        case HYBRID_TRAIN_AUSPICE:return get_auspice(ch,i);
        case HYBRID_TRAIN_TRIBE:return get_tribe(ch,i);
        case HYBRID_TRAIN_DISCIPLINE:return get_disc(ch,i);
        case HYBRID_TRAIN_SPHERE:return ch->spheres[i];
        case HYBRID_TRAIN_ELEMENT:return ch->pcdata->powers[i];
        case HYBRID_TRAIN_COLOR:return get_color(ch,i);
        case HYBRID_TRAIN_HIGHLAND:return get_highland(ch,i);
        case HYBRID_TRAIN_NINJA:return get_ninja(ch,i);
        case HYBRID_TRAIN_MONK:return get_monk(ch,i);
        default:return 0;
        }
    }
    if (!ch->pcdata) return 0;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    long rank=0;
    if (!s || s->secondary_class!=parent ||
        !hybrid_parent_rank_read(ch,s,parent,tree,i,&rank)) return 0;
    return rank>0?rank:0; /* Unknown/first-learning markers never grant a power. */
}

long hybrid_speed_timer(const CHAR_DATA *ch, long parent)
{
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=parent ||
        (parent!=CLASS_HIGHLANDER && parent!=CLASS_VAMPIRE && parent!=CLASS_NINJA))
        return 0;
    return s->secondary_speed_timer>0?s->secondary_speed_timer:0;
}

int hybrid_speed_timer_set(CHAR_DATA *ch, long parent, long value)
{
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=parent || value<0 ||
        (parent!=CLASS_HIGHLANDER && parent!=CLASS_VAMPIRE && parent!=CLASS_NINJA))
        return 0;
    return hybrid_secondary_value_write(&ch->pcdata->hybrid,parent,
                                        HYBRID_VALUE_SPEED_TIMER,0,value);
}

int hybrid_power_drow(CHAR_DATA *ch, long power)
{
    const long learned=DROW_ACID|DROW_WEB|DROW_DARK|DROW_FIRE|DROW_BITE|
        DROW_DUALWIELD|DROW_BFIGHT|DROW_SPIDER|DROW_EYES|DROW_READ|DROW_NIGHT|
        DROW_SIGHT|DROW_PIMM|DROW_SKIP|DROW_ATTUNE|DROW_MIGHT|DROW_TOUGH;
    if (!ch || IS_NPC(ch) || !ch->pcdata || power<=0 ||
        (power&(power-1)) || (power&~learned)) return 0;
    if (IS_DROW(ch)) return get_drow(ch,power)!=0;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    return s && s->secondary_class==CLASS_DROW &&
        (s->secondary_progression.drow[DROW_POWERS]&power)!=0;
}

int hybrid_power_dragon(CHAR_DATA *ch, long skill)
{
    const long learned=DRAG_FANGS|DRAG_NIGHT|DRAG_CLAWS|DRAG_HORNS|DRAG_WINGS|
        DRAG_BREATH|DRAG_TAIL|DRAG_TRUESIGHT|DRAG_DUST|DRAG_MAGIC|DRAG_SCRY|
        DRAG_READAURA|DRAG_SHIELD;
    if (!ch || IS_NPC(ch) || !ch->pcdata || skill<=0 ||
        (skill&(skill-1)) || (skill&~learned)) return 0;
    if (IS_DRAGON(ch)) return IS_DRAGAFF(ch,skill)!=0;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    return s && s->secondary_class==CLASS_DRAGON &&
        (s->secondary_progression.dragon_skills&skill)!=0;
}

long hybrid_ninja_rank(CHAR_DATA *ch, long principle)
{
    if (principle<NINJA_SORA || principle>NINJA_NINGENNO) return 0;
    return hybrid_power_rank(ch,CLASS_NINJA,HYBRID_TRAIN_NINJA,(size_t)principle);
}

long *hybrid_ninja_field(CHAR_DATA *ch, long index)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata ||
        (index!=NINJA_KI && index!=NINJA_HARAKIRI)) return NULL;
    if (IS_NINJA(ch)) return &ch->pcdata->ninja[index];
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_NINJA) return NULL;
    return &ch->pcdata->hybrid.secondary_progression.ninja[index];
}

long *hybrid_ninja_michi(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata) return NULL;
    if (IS_NINJA(ch)) return &ch->pcdata->wolf;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_NINJA) return NULL;
    return &ch->pcdata->hybrid.secondary_rage;
}

long hybrid_ninja_michi_bonus(const CHAR_DATA *ch)
{
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_NINJA) return 0;
    return s->secondary_rage>0?s->secondary_rage:0;
}

long hybrid_ninja_harakiri(const CHAR_DATA *ch)
{
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_NINJA) return 0;
    long h=s->secondary_progression.ninja[NINJA_HARAKIRI];
    return h>0?h:0;
}

long hybrid_dragon_age(const CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata) return 0;
    if (IS_DRAGON(ch)) return ch->vampgen;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_DRAGON) return 0;
    return s->secondary_generation;
}

long *hybrid_dragon_skill_bits(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata) return NULL;
    if (IS_DRAGON(ch)) return &ch->pcdata->dragskills;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_DRAGON) return NULL;
    return &ch->pcdata->hybrid.secondary_progression.dragon_skills;
}

int hybrid_dragon_out(CHAR_DATA *ch, long bit)
{
    long *bits=hybrid_dragon_skill_bits(ch);
    return bits && (bit==DRAG_WINGSOUT || bit==DRAG_HORNSOUT) && (*bits&bit)!=0;
}

long hybrid_dragon_color(const CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata) return -1;
    if (IS_DRAGON(ch)) return ch->pcdata->dragcol;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_DRAGON) return -1;
    return s->secondary_progression.dragon_color;
}

long hybrid_dragon_form_bonus(const CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !IS_POLYAFF(ch,POLY_DRAGONFORM)) return 0;
    long age=hybrid_dragon_age(ch);
    /* Only a Dragon parent can set the flag; without one (a state play can't
     * reach) keep the legacy native reading of vampgen unchanged. */
    if (!age) return 13-ch->vampgen;
    /* A secondary's form needs one bought age: a hatchling secondary (its
     * free starting age) gets nothing, so the flag alone grants nothing. */
    if (!IS_DRAGON(ch) && age>=AGE_HATCHLING) return 0;
    return age>=1 && age<=AGE_HATCHLING ? 13-age : 0;
}

long hybrid_dragon_points(const CHAR_DATA *ch)
{
    long points=0;
    if (!ch || IS_NPC(ch) || !ch->pcdata) return 0;
    if (IS_DRAGON(ch)) return ch->pcdata->classpoints[CP_CURRENT];
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_DRAGON) return 0;
    points=s->secondary_classpoints[CP_CURRENT];
    return points;
}

long *hybrid_ww_rage(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata) return NULL;
    if (IS_WEREWOLF(ch)) return &ch->pcdata->wolf;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_WEREWOLF) return NULL;
    return &ch->pcdata->hybrid.secondary_rage;
}

long hybrid_ww_rank(const CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata) return 0;
    if (IS_WEREWOLF(ch)) return ch->pcdata->rank;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_WEREWOLF) return 0;
    return s->secondary_progression.wolf_rank;
}

long hybrid_secondary_rage_value(const CHAR_DATA *ch)
{
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || (s->secondary_class!=CLASS_NINJA && s->secondary_class!=CLASS_WEREWOLF &&
               s->secondary_class!=CLASS_VAMPIRE))
        return 0;
    return s->secondary_rage>0?s->secondary_rage:0;
}

static HYBRID_PROGRESSION *mage_record(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata || IS_MAGE(ch)) return NULL;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if (!s || s->secondary_class!=CLASS_MAGE) return NULL;
    return &ch->pcdata->hybrid.secondary_progression;
}

long hybrid_mage_arete(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch)) return 0;
    if (IS_MAGE(ch)) return ch->arete;
    HYBRID_PROGRESSION *p=mage_record(ch);
    return p?p->arete:0;
}

long *hybrid_mage_quint(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch)) return NULL;
    if (IS_MAGE(ch)) return ch->quint;
    HYBRID_PROGRESSION *p=mage_record(ch);
    return p?p->quint:NULL;
}

long *hybrid_mage_paradox(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch)) return NULL;
    if (IS_MAGE(ch)) return &ch->paradox;
    HYBRID_PROGRESSION *p=mage_record(ch);
    return p?&p->paradox:NULL;
}

long *hybrid_mage_paradox_ward(CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch)) return NULL;
    if (IS_MAGE(ch)) return &ch->paradox_ward;
    HYBRID_PROGRESSION *p=mage_record(ch);
    return p?&p->paradox_ward:NULL;
}

int hybrid_vamp_secondary(const CHAR_DATA *ch)
{
    if (!ch || IS_NPC(ch) || !ch->pcdata || IS_VAMPIRE(ch)) return 0;
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    return s && s->secondary_class==CLASS_VAMPIRE;
}

long *hybrid_vamp_blood(CHAR_DATA *ch)
{
    if (hybrid_vamp_secondary(ch)) return ch->pcdata->hybrid.secondary_blood;
    return ch->blood;
}

long *hybrid_vamp_beast(CHAR_DATA *ch)
{
    if (hybrid_vamp_secondary(ch)) return &ch->pcdata->hybrid.secondary_beast;
    return &ch->beast;
}

long *hybrid_vamp_truebeast(CHAR_DATA *ch)
{
    if (hybrid_vamp_secondary(ch)) return &ch->pcdata->hybrid.secondary_truebeast;
    return &ch->truebeast;
}

long *hybrid_vamp_rage(CHAR_DATA *ch)
{
    static long scratch;
    if (hybrid_vamp_secondary(ch)) return &ch->pcdata->hybrid.secondary_rage;
    if (!ch || !ch->pcdata) { scratch=0; return &scratch; }
    return &ch->pcdata->wolf;
}

long hybrid_vamp_gen(const CHAR_DATA *ch)
{
    if (hybrid_vamp_secondary(ch)) return ch->pcdata->hybrid.secondary_generation;
    return ch?ch->vampgen:0;
}
