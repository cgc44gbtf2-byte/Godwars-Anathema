# Shared combat cleanup

This is a staged refactor, not a completed replacement of the combat engine.
The baseline is PR #1 commit `d523e560f8a923e36e84b839a4186be212d8d9b3`.
Class powers remain owned by `Genesis/src/classes/`; they are not duplicated
in the shared engine.

## Current ownership

| File under `Genesis/src/` | Responsibility |
| --- | --- |
| `stance.c` | Stance commands, autostance, stance training, combined skill display and stance raw-damage modifiers |
| `style.c` | Equipment-driven styles, `grip`, bounded proficiency getter, style and weapon training |
| `combat_state.c` | Starting/stopping fights and linked fight-list membership |
| `combat_attack.c` | Fight pulse (`violence_update`), grouped attacks (`multi_hit`) and room-scoped NPC assist targeting |
| `combat_rules.c` | Explicit-command and automatic safety policies |
| `combat_status.c` | Target liveness, action pauses and immunity/reuse timers |
| `combat_initiative.c` | Pulse spacing from stats, class powers, stances and status effects |
| `combat_defense.c` | Soak, avoidance rolls, visibility penalties and avoidance-breaking |
| `combat_damage.c` | Shared damage, hit points, damage caps and safety/reaction boundaries |
| `combat_death.c` | Wound positions, corpse/head lifecycle, player/NPC death and announcements |
| `combat_rewards.c` | XP, group rewards and class points |
| `fight.c` | Single-strike resolution (`one_hit`), damage wording and combat action commands |
| `core.c` | General formatted output and legacy item/output helpers; no fight-list management |
| `handler.c` | Equipment-derived flags and effects; styles call its existing refresh helper after hand promotion |
| `save.c` | Save format and load-time normalization, not combat decisions |

Both production and full-engine tests link the new owners exactly once.
`tests/test_combat_layout.py` enforces ownership, build and cleanup boundaries.

## Strike callback safety

`one_hit` stops after counter and self-damage callbacks if its original room
no longer contains two live combatants. `multi_hit` checks both combatants
after each strike and spell proc, before reading weapon or character state.
The pulse checks that its actor is still present after `multi_hit`, and
validates cached fight/room-list entries before dereferencing them. If a
cached fighter is removed, the interrupted traversal resumes at the next
pulse. The damage and fighting-start paths revalidate after Mage
contingencies; auto-search never dereferences an NPC removed by its own death.
No per-hit RNG, valid-target damage formulas or persistent player fields
change. The full-engine extraction test deliberately frees a synthetic NPC at
the damage/death callback, including reflected NPC attacks; the production
engine normally recycles NPC structs instead. Pointer-address reuse during a
callback and every class-specific command remain separate audit work.

The generic `punch` and Black Furies' two-part `kill` charge also revalidate
their original combatants after callbacks. Punch does not apply its stun to
an extracted or relocated target; a charge does not start its second attack
after the first removes a fighter. The callback regression deliberately
heap-frees the synthetic NPC, reproducing invalid reads on the exact previous
source. Normal punch/charge HP, recovery and next-RNG snapshots are locked to
that baseline. The wider death/reward and other command audit is not complete.

## Confirmed repairs in this batch

1. The loader preserves the legacy inactive stance marker `-1`, repairs
   active stance indexes outside `[-1,10]`, autostance outside `[0,10]` and
   active style indexes outside `[1,6]`. Invalid/legacy `0` styles become
   Unarmed; the full loader reconciles this with equipment *after* restoring
   objects, preserving a valid Two-Hand grip. It clamps proficiency entries to the
   engine-wide supported `[0,200]` range. It does **not** impose a new
   class-specific load-time cap or alter the serialized field layout.
   `skill` and avoidance-breaking also guard their indexes independently.
2. An attacker relaxing to no stance no longer bypasses the defender's
   Crab/Dragon/Swallow raw-damage divisor. Named stance delays and existing
   coefficients are unchanged. Crab's separate soak interaction is unchanged.
3. Moving a held weapon into an empty main hand refreshes equipment-derived
   flags immediately, including silver's left/right hand markers. The
   existing Two-Hand grip retention and shield/natural style rules remain.
4. Safety entry points reject null actors/targets and missing rooms *before*
   dereferencing them. `multi_hit()` also now reads actor style only after
   its null/pause guard. Explicit `is_safe()` and automatic `auto_safe()` have
   intentionally different policies; those policies have not been merged.

5. A separate command audit identified `relevel` reachable at `LEV_SLE`
   that raised a character to top staff level from a match against a
   hard-coded, player-registerable name. The command registration, handler
   and declaration have been removed. The existing staff-only `delevel`
   command and persisted staff accounts are not changed. Inspect live
   account/audit records separately if this code has been exposed publicly;
   repository tests cannot determine whether anyone used it.
   The later operator-requested Luto-only `authorize` policy is explicit and
   separate: it intentionally trusts that account name, with no secret. Its
   current behavior and risks are documented in `deploy/INSTALL.md`.

No new class powers, costs, gear stats, counters or save schema are introduced.
Malformed training values are repaired in memory; the usual successful
save path subsequently persists those repaired values.

## Regression coverage

`tests/test_stance_style.c` links the real engine with synthetic players,
descriptors, equipment and save fragments. It covers malformed indexes,
legacy `-1` and valid maxed training, defensive guards for values introduced
after loading, each affected defensive stance with an un-stanced attacker,
combat relaxation, silver hand promotion, grip toggling, shield versus claw
style selection, all eleven class/no-class style-cap profiles, five advanced
stance prerequisites, fight-list insertion/removal and safety entry guards.
It runs in both `make test` and `make sanitize`, without loading live accounts.
`tests/test_admin_gate.c` now tests the operator-requested, explicitly
name-based **Luto-only `authorize`** policy, direct-input guards, durable
highest rank and unchanged HP/mana. The old `relevel` and offline bootstrap
tool stay removed. This policy trusts control of the Luto name, not real-world
ownership; see [owner setup and risks](../deploy/INSTALL.md#owner-account-luto).
`tests/smoke_owner.py` tests actual TCP signup and promotion with synthetic
Luto/Yami accounts in an isolated world. `tests/test_setup.py` validates
world-only imports, fail-closed fresh-install handling and simulated host
orchestration; it does not execute root installation on a production host.

## Remaining staged work

The request covers the shared combat system, not just these initial owners.
Initiative, defense, damage, death and rewards now have explicit owners.
Next extract and characterize single-strike resolution, damage wording and generic
combat commands from `fight.c`. Keep legacy public entry points compatible. Spell dispatch remains
in `magic.c` and class abilities remain in their class modules; audit their
engine boundaries instead of moving unrelated code wholesale.

The first bounded attack-loop step isolated NPC assist target selection.
Its legacy room scan incorrectly followed `CHAR_DATA.next` (the global
character chain), not `next_in_room`. A real-engine regression reproduced a
foreign-room group member being selected and missed local candidates.
The owned helper now follows the room chain and excludes stale foreign-room
entries, with null/missing-room guards. Existing visibility/group checks and
the historical random-selection formula are preserved; this is not a class
balance or reservoir-sampling change. `tests/test_combat_calculations.c`
covers deliberately different global/room ordering, eligible local candidates,
foreign entries and invalid inputs.

The next step moves `violence_update()` and `multi_hit()` into `combat_attack.c`.
Both function bodies are byte-identical to a separately repaired baseline.
Public prototypes, initiative timings, attack order, style probabilities, class
bonus attacks and RNG consumption are unchanged by that move. `one_hit()`,
damage wording and generic commands remain in `fight.c`; this is not a claim
that the entire combat refactor is finished.

The separate repair addresses two reproduced defects:

- A weapon's `value[0] % 1000` was used as a skill-table index without an upper
  bound or callback check. The native sanitizer test fails on index 132.
  Procs now require `0 < sn < MAX_SKILL`, a spell callback and a non-object
  target type. Legacy `TAR_DEATH` spells still take character targets and
  remain allowed; ordinary and thousand-prefixed character spells still work.
- `one_hit()` duplicated weapon/unarmed labels without releasing them after
  a strike or early avoidance/counter return. It now tracks only its own
  duplicates and releases them on every post-allocation exit. Caller-owned
  labels are not freed, and shared world strings retain the allocator's
  existing non-owning behavior. The native test warms allocator pools then
  asserts that hundreds more weapon/unarmed strikes require no new permanent
  allocations. This proves bounded label reuse, not overall server leak freedom
  or a measured runtime speedup.

`tests/test_combat_attack.c` runs as the 35th native suite in normal and
ASan/UBSan builds. Fixed-seed HP/RNG snapshots were captured on `49c3511`
before repairs: six styles, five NPC attack thresholds and a fight pulse.
They pass before and after extraction. The suite also checks pause/missing-room
guards, malformed/empty/object-only procs, real Armor and `TAR_DEATH` procs,
and repeated label reuse. Broader callback-driven actor/target invalidation
and fight-list mutation during attack groups remain separate audit work.

Before each extraction, retain exact function-body comparisons and native
characterization tests. Keep callback instrumentation used by restored-spell
tests intact. Run the full normal/sanitizer suites, catalog/layout checks,
production build, isolated TCP/TERM and actual copyover smoke checks.
CI covers Debian 12/13 and Ubuntu 22.04/24.04.

## Defense and initiative follow-up

The follow-up baseline is private head
`5946f6c39f273e2c5993679b1f7e25a18ce3324e`. A new native-engine suite passed
against the original calculations before extraction, covering all ten
classes plus unclassed actors, all six styles, stance suppression,
per-operation integer truncation, NPC level thresholds and fixed-seed RNG
progression. Blindness/blind-fighting, unarmed penalties and beginner's
luck are checked without loading a world or real players.

Two additional assertions failed on that baseline and passed after fixes:

- `get_soak()` continued through an affect's replaced `next` link after
  `affect_strip()` recycled it. It could decrement unrelated recycled effects.
  Iteration now stops after stripping the matching effect type. Expiring one
  or several Brittle Bones effects leaves live unrelated effects and the
  recycled pool untouched. This is a recycled-list bug, not evidence of a
  confirmed heap use-after-free: this engine recycles rather than frees nodes.
- Werewolf damage caps queried `get_tribe(AUSPICE_PHILODOX)`, accidentally
  testing Children of Gaia. The existing +100 bonus now requires Philodox
  auspice rank 3; tribe rank alone no longer grants it. No price, rank
  threshold or bonus amount changed.

The five moved function bodies are byte-identical to the separately fixed
baseline. Four are also identical to the original baseline; only
`get_soak()` contains the deliberate recycled-list repair. The Philodox
repair remains in `get_damcap()` in `fight.c`. Existing NPC threshold
discontinuities, six-pulse speed floor and RNG order are preserved rather
than silently rebalanced.

`tests/test_combat_calculations.c` is included in normal and sanitizer gates.
`get_soak()` is not a pure getter: checking it can consume a Brittle Bones
charge. Do not cache, precompute or call it an extra time as an optimization.

## Damage, death and reward follow-up

The new baseline is private head `bbfd008d9347487ef99af54b489e96595bc503e0`.
The added real-engine suite passes baseline HP-position boundaries, normal
damage cap/soak, legacy signed healing, group XP, Drow class points and
custom messages before the file moves. Separate sanitizer probes reproduced
incorrect highest-kill records, NPC killer crash, unsafe `%n` custom
formatting, HP subtraction overflow, a null damage actor, long-corpse-name
stack overflow and missed online occupancy for a player in the area editor.

The fixes retain the normal formulas and per-hit RNG order. Highest-level
and highest-XP records now keep their actual maximum instead of accumulating
each new maximum. The existing in-world descriptor classifier counts editing
players toward the ten-online XP bonus and skips detached descriptors.
Death announcements render only two `%s` names and literal `%%`, rejecting
unsupported format directives without interpreting saved strings as code.
NPC killers use their short description without dereferencing PC data.
Corpse descriptions and fatality logs are bounded; malformed corpse
templates fall back to ordinary text. HP subtraction saturates on numeric
overflow but preserves ordinary damage and historical signed healing.

The 16 relocated function bodies match the independently fixed baseline:
12 byte-identical and four different only in whitespace, with every string
and character literal identical. The special restored-spell test still links
its callback-instrumented *damage* object, not the uninjected production
object. `tests/test_combat_damage_death.c` covers normal/ASan+UBSan native
cases, including corpse item/vanish transfer and shadow-plane flags with
synthetic objects. It loads no live accounts or world.

**Not claimed:** end-to-end live player death, decapitation, disk-failure
recovery, reward math at arbitrary malformed/huge values, all NPC corpse
templates, real multiplayer fairness, or a measured speedup. Existing NPC
level thresholds, Monk Cloak-of-Life recovery position, HP cap side effects
from Brittle Bones and normal reward multipliers remain intentionally
unchanged; character death/save interactions require separate live staging.

## Optimization rules

No throughput improvement is claimed for a file split. Profile real shared
combat paths before optimizing. Preserve RNG draw order, training side
effects, per-step floating-to-integer truncation, attack costs and safety
checks. Do not cache proficiency across a multi-hit round: training can change
it during that round. Natural, Two-Hand and Shield modifiers still apply
after the base damage cap; whether to rebalance that order is a separate
decision. Legacy warnings, long multiplayer sessions and live balance are
not proved safe by isolated unit tests.

## Spells, stances, styles and skills sweep

`tests/test_skill_sweep.c` casts every spell with every kind of target
(none, self, a mobile, an object, missing and malformed names) for every
class and a hybrid, standing and fighting; uses potions, scrolls, wands and
staves holding every valid and invalid spell number, also as a mobile; and
runs every stance, autostance, style, grip and combat skill command. It runs
under the sanitizers in the release check. Repairs it found:

- **Call Lightning**: one target's save no longer halves the bolt for every
  target struck after it.
- **Summoning spells** (gate, guardian, mount, find familiar): a missing
  mobile prototype refuses the spell instead of `create_mobile()` exiting the
  server; guardian and mount charge their follower slot only on success.
  Find Familiar never reads player data from a mobile.
- **Potions, scrolls, wands, staves**: a later spell, the item's charge or its
  extraction never touches a user, target or item that an earlier spell
  killed or destroyed; a staff's self or room-wide spell is cast once.
- **Hurl**: a hurl that does not kill no longer counts a mob kill (Werewolf
  advancement uses kills), and a fatal hurl is counted once, by `raw_kill`.
- **Decapitation retaliation**: the retaliation name is the decapitator's
  name copied, compared by value, and freed with the player. Loading it no
  longer overwrites the player's title and leaves a freed pointer that the
  next save wrote out. The death log names the room where it happened.
- **Flee**: a secondary Werewolf's Get of Fenris can halt a fleeing opponent,
  and a secondary Vampire's beast can refuse a flight, as for originals.

Stance and style code (`stance.c`, `style.c`) needed no change: invalid
stored stances/styles are already range-checked or reset on load.
