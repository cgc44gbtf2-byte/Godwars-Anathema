#ifndef ANATHEMA_HYBRID_CONVERSION_H
#define ANATHEMA_HYBRID_CONVERSION_H
#include "hybrid.h"
struct char_data;

/* A second parent is "complete" once every one of its native powers, passives,
 * resources, gear and channels has a tested secondary adapter. Conversion is
 * offered only for hybrids whose second parent (relative to the player's
 * original class) is complete. Add a class here only after that audit. */
int hybrid_secondary_complete(long parent);

/* The other parent of 'hybrid' for an original class, or CLASS_NONE. */
long hybrid_other_parent(const HYBRID_DEFINITION *hybrid, long original);

/* Handles "selfbrid convert <hybrid> [confirm]"; returns 0 for other input.
 * Without 'confirm' nothing changes. With it, the atomic backend rechecks
 * every prerequisite, charges the approved quest-point price and saves. */
int hybrid_convert_command(struct char_data *ch, const char *argument);

/* Applied to the conversion shadow before the atomic save, so the new record,
 * payment and these fields commit together. Only fields the original class
 * never uses are touched:
 *  - Sorcerer: the Sorcerer command/spell tier (level LEV_SOR) and a fresh
 *    apprenticeship, exactly as a new native Sorcerer starts. */
void hybrid_conversion_native_setup(struct char_data *shadow, long secondary);
#endif
