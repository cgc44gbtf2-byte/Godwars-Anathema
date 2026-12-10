#ifndef ANATHEMA_HYBRID_ACCESS_H
#define ANATHEMA_HYBRID_ACCESS_H
#include "specialization.h"
struct char_data;
struct hybrid_state;
/* Primary class predicates/getters stay native. Never broaden IS_* macros:
 * many native commands subsequently write a shared field or activation flag. */
const struct hybrid_state *hybrid_live_secondary(const struct char_data *ch);
int hybrid_power_parent(const struct char_data *ch,long parent);
long hybrid_power_rank(struct char_data *ch, long parent,
                       enum hybrid_training_tree tree, size_t index);
int hybrid_power_drow(struct char_data *ch, long power);
int hybrid_drow_globe_active(const struct char_data *ch);
int hybrid_drow_globe_set(struct char_data *ch, int active);
long hybrid_drow_points_current(const struct char_data *ch);
int hybrid_drow_points_charge(struct char_data *ch, long amount);
int hybrid_drow_points_set_current(struct char_data *ch, long amount);
/* Secondary-only upkeep: returns 1 while active, 0 when it fades, -1 if the
 * character is not a valid secondary Drow. */
int hybrid_drow_globe_upkeep(struct char_data *ch, long amount);
int hybrid_power_dragon(struct char_data *ch, long skill);
/* The Drow power/activation bits owned by the character's Drow parent: the
 * native field for an original Drow, the record for a secondary. Callers must
 * already have checked hybrid_power_parent(ch, CLASS_DROW). */
long *hybrid_drow_power_bits(struct char_data *ch);
/* Secondary-owned speed timer (Highlander Twist). Reads 0 and refuses writes
 * unless 'parent' is the live secondary; the native pcdata->celerity timer of
 * the original class is never read or changed here. */
long hybrid_speed_timer(const struct char_data *ch, long parent);
int hybrid_speed_timer_set(struct char_data *ch, long parent, long value);
/* The character's Ninja parent: native fields for an original Ninja, the
 * record for a secondary; NULL/0 otherwise. Field helpers accept only
 * NINJA_KI and NINJA_HARAKIRI. A secondary's Michi is its own rage scalar,
 * never pcdata->wolf (Werewolf rage, Vampire beast). Callers must keep Ki in
 * 0..300 and Michi/Harakiri non-negative. */
long hybrid_ninja_rank(struct char_data *ch, long principle);
long *hybrid_ninja_field(struct char_data *ch, long index);
long *hybrid_ninja_michi(struct char_data *ch);
/* Secondary-only reads for passive bonuses (0 for natives and others). */
long hybrid_ninja_michi_bonus(const struct char_data *ch);
long hybrid_ninja_harakiri(const struct char_data *ch);
/* The character's Dragon parent: native vampgen/dragskills/dragcol for an
 * original Dragon, the record for a secondary; 0/NULL/-1 otherwise. A
 * hybrid's original class may use vampgen (a Vampire's generation) for
 * itself, so shared code must never read it as a dragon age. */
long hybrid_dragon_age(const struct char_data *ch);
long *hybrid_dragon_skill_bits(struct char_data *ch);
/* Wings or horns currently out (DRAG_WINGSOUT / DRAG_HORNSOUT only). */
int hybrid_dragon_out(struct char_data *ch, long bit);
long hybrid_dragon_color(const struct char_data *ch);
/* 13 - age while in Dragon Form, else 0: the scale of every form bonus.
 * A secondary hatchling (no age bought yet) gets 0. Without any Dragon
 * parent the legacy 13 - vampgen is kept. */
long hybrid_dragon_form_bonus(const struct char_data *ch);
/* Current Dragon points of the Dragon parent (native or secondary pool). */
long hybrid_dragon_points(const struct char_data *ch);
/* The Werewolf parent's rage (native pcdata->wolf, or the record's own
 * rage for a secondary, never a Vampire's beast or a Ninja's Michi) and
 * rank (native pcdata->rank or the record's wolf_rank); NULL/0 otherwise. */
long *hybrid_ww_rage(struct char_data *ch);
long hybrid_ww_rank(const struct char_data *ch);
/* Only after a Werewolf-parent gate, where the pointer is never NULL. */
#define HYBRID_WW_RAGE(ch) (*hybrid_ww_rage(ch))
/* A secondary Ninja's Michi, Werewolf's rage or Vampire's frenzy (0 otherwise). */
long hybrid_secondary_rage_value(const struct char_data *ch);
/* The Mage parent's own Arete, quintessence (BODY/AVATAR/...), paradox and
 * paradox ward: native CHAR_DATA fields for an original Mage, the record for
 * a secondary; 0/NULL otherwise. Spheres read through hybrid_power_rank. */
long hybrid_mage_arete(struct char_data *ch);
long *hybrid_mage_quint(struct char_data *ch);
long *hybrid_mage_paradox(struct char_data *ch);
long *hybrid_mage_paradox_ward(struct char_data *ch);
/* The Vampire parent's own blood pool (BLOOD_CURRENT/BLOOD_POOL), beast,
 * frenzy rage and generation: the native fields for an original Vampire,
 * the record for a secondary. Without a secondary Vampire the native
 * fields are returned unchanged (every character keeps mortal blood), so
 * legacy reads never move. Rage needs pcdata; a scratch zero is returned
 * otherwise. Callers keep blood within 0..pool. */
long *hybrid_vamp_blood(struct char_data *ch);
long *hybrid_vamp_beast(struct char_data *ch);
long *hybrid_vamp_truebeast(struct char_data *ch);
long *hybrid_vamp_rage(struct char_data *ch);
long hybrid_vamp_gen(const struct char_data *ch);
/* A secondary Vampire only (never an original): its live record or NULL. */
int hybrid_vamp_secondary(const struct char_data *ch);
#define VAMP_PARENT(ch) hybrid_power_parent((ch), CLASS_VAMPIRE)
#define VAMP_BLOOD(ch) (hybrid_vamp_blood(ch))
#define VAMP_BEAST(ch) (*hybrid_vamp_beast(ch))
#define VAMP_TRUEBEAST(ch) (*hybrid_vamp_truebeast(ch))
#define VAMP_RAGE(ch) (*hybrid_vamp_rage(ch))
#define VAMP_GEN(ch) hybrid_vamp_gen(ch)
#endif
