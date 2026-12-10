# Werewolf commands and advancement

## Advancement

`advance info` shows the next rank's requirements without spending anything.
`advance` buys one rank after every requirement is met. Completed quests and
quest points are not required or spent. Monster kills are **cumulative**:
they are checked, not deducted.

| New rank | Normal primal | Normal XP | Normal monster kills |
| --- | ---: | ---: | ---: |
| 2 | 100 | 1,000,000 | 1,000 |
| 3 | 200 | 2,000,000 | 2,000 |
| 4 | 300 | 3,000,000 | 3,000 |

Any valid hybrid with Werewolf as either parent uses double all three
requirements. These are per-purchase primal/XP prices, not lifetime totals.

| New rank | Hybrid primal | Hybrid XP | Hybrid monster kills |
| --- | ---: | ---: | ---: |
| 2 | 200 | 2,000,000 | 2,000 |
| 3 | 400 | 4,000,000 | 4,000 |
| 4 | 600 | 6,000,000 | 6,000 |

Rank 4 remains the solo advancement cap. Native advancement keeps
ordinary player-save timing: save after training; this is not a new journal or durable
payment transaction. The secondary Werewolf training backend uses the same
prices and its existing checked, single-player save transaction. That backend
does not itself enable player conversion or add a secondary advancement UI.

## Shifting

`shift werewolf` (also `shift wolf` or `shift crinos`) immediately enters the
native war form at exactly 100 rage. It retains the normal transformation
effects and recovery, but this explicit shift does not apply the Ahroun rank-4
300-rage override. Normal Rage and Primal Anger keep that existing behavior.

`shift human` (also `shift homid`) uses Calm: **Children of Gaia 1** is still
required and the player must stop fighting and stand. Explicit shift sets rage
below Calm's 100-rage return point, returning the player to human form
immediately. Bare `shift` keeps the existing incremental Rage/Calm behavior.
The command does not give secondary Werewolf hybrids access to a live form.

## Gift command listings

Use `gifts` for learned ranks, `tribegifts` for native gift choices, and
`wwpowers` for command names. Black Furies and Bone Gnawers now use their own
Tribe ratings in that listing, rather than unrelated Auspice ratings.
Bodywrack is listed at its actual rank-5 handler requirement. Use `spiritward`,
not the unrelated Mage `ward` command; `reshapeobject`, `spiritguardian`,
`halosun`, `formillusion`, `shroudnight`, `clapthunder`, and `paralyzingstare` are the explicit command
names rather than ambiguous or nonexistent abbreviations.

Fianna 3 `faeriekin` summons one modest, charmed spirit for ten minutes.
Only one follower can be active; the spirit's stats are fixed and the summon
expires automatically.

Metis 5 `totemgift` calls a stationary, non-combat totem named for the
selected primary tribe. It absorbs up to 10,000 incoming damage for its owner
over 10 pulses and costs 5,000 mana. The protection and totem end when the
pool is exhausted, the duration expires, the owner leaves the room, loses
Metis 5, or loses the Werewolf class. Rejected calls spend no mana or recovery;
successful calls impose 12 pulses of recovery. Only one totem can protect a
character at a time. This is an owner-only shield, not a fighting summon or a
replacement for normal damage safety.

Get of Fenris 4 `screamgaia` interrupts
eligible foes in the room for one pulse, costs 5000 mana, and gives the caster
two pulses of recovery. A target cannot be interrupted again for six pulses;
the shout does not damage, move, or stun allies, safe targets, non-PK players,
or anyone already recovering. Red Talons 4 Quicksand is a
single-target snare: `quicksand <target>` costs 1 mana and applies 12 pulses
of caster recovery. It blocks ordinary door movement for 20 pulses (about
five seconds), not attacks, spell travel or staff relocation. It clears on
expiry, room departure, logout/reload or copyover; it is never saved.
Self, missing, protected, staff and non-PK player targets are rejected before
payment or recovery. Safe rooms are always protected, and recasting cannot
refresh an active snare, including one applied by another attacker.
Loaded NPCs and link-dead characters use the same pulse expiry.
Red Talons 5 `lycaon <target>` temporarily changes an eligible PK target's
displayed appearance to “A wolf” for 30 pulses, costs 1000 mana, and cannot
refresh another active Lycaon. It does not grant wolf-form combat stats or
change class, race, saved identity, or powers. Targets already polymorphed or
with another morph, active wolfman form, AFK, offline, ethereal, or protected
status are rejected. The transient appearance is omitted from saves and
restored automatically on expiry; it does not clear when the target moves
rooms. Silent Striders 5 `reach <target>` pulls an eligible, non-fighting target
from the near Umbra,
while the caster stays in the normal plane. Safe rooms, deep Umbra, protected
NPCs, and non-PK, AFK, link-dead, or staff players are rejected. It retains the
existing no-cost/no-recovery behavior; no new saved state is added.

Silver Fangs 5 `mastery <garou> <action>` is registered again. It orders a
lower-ranked, awake, connected Garou who could be attacked here, and only to
move (north, east, south, west, up, down), stand, sit, rest, follow or flee;
every other order is refused before any recovery is charged. Staff, non-PK,
link-dead and sleeping targets, safe rooms and sleeping casters are refused.
Dominate resistance and willpower apply as for Obedience, a successful order
leaves the target briefly resistant, and the order runs at mortal trust
through `interpret_as`. It costs no mana and imposes 12 pulses of recovery
once the target and order pass every check. Commands that were never
implemented stay marked unavailable in the gift help.

Uktena 4 `invisibility` grants ordinary timed invisibility, not Obfuscate or
Mage mind concealment. It costs no mana, DP or primal and imposes 12 pulses of
recovery on success. Its duration is 24 ordinary affect updates, with removal
on the following update after zero. Detection and established special-vision
rules can reveal it; ordinary observers cannot see or target it through normal
character lookup. The caster must be awake, standing, present in the room,
not recovering or combat-paused, and have valid player data. Existing
invisibility cannot be refreshed or duplicated. The full command name avoids
ambiguity with the separate staff `invis` command.

Spell and worn-equipment invisibility sources now survive removal of another
source; removing the final source clears the flag. Normal `visible` still
explicitly reveals the character and strips ordinary invisibility spells.
Normal affect saves and duration handling are retained. Training or class
loss does not retroactively cancel an already-cast ordinary timed spell.

Silver Fangs 3 `wrath` frightens eligible hostile vampires in the room whose
Beast is positive. It applies normal fear and reduces hitroll and damroll by
the caster's Silver Fangs rank (3–5) for a random duration of 1–2 ordinary
affect updates; removal happens on the next update after duration reaches zero.
The effect uses normal fear behavior, not a stun or direct damage.
It costs no mana and imposes 20 pulses of caster recovery only if at least one
target is affected. Safe rooms, allies, non-PK/AFK/link-dead/staff players,
peace protection, incompatible planes, existing fear, and unsafe stat
subtraction are rejected without recovery. Existing fear cannot be stacked or
refreshed. The caster's Beast is irrelevant. Normal affect saves, expiry and
stat restoration are retained; no new save fields or secondary-parent
Werewolf permissions are added.

This review covers advancement, shift/Rage/Calm, command registration, gift
menu gates, malformed gift data and oversized selector/transformation input.
It is not a claim that every Werewolf gift's combat callbacks, target safety,
world dependencies, or live multiplayer balance have been fully validated.

## Help corrections and overlap audit

The bundled `class.hlp` now identifies Clap of Thunder as the active
`clapthunder` command, not an automatic effect. Its stun is a chance, not a
guarantee. The two placeholder gift descriptions are replaced with verified
behavior: Visage of Fenris adds 100 to the Werewolf damage cap, and the old
Open Wounds entry is replaced by the actual rank-4 Strength of the Dominator
command. The core Werewolf, Shift and Ranks entries now match the implemented
command names and advancement rules rather than unsupported five-form claims.

The 105 named Breed/Auspice/Tribe entries contain no repeated power names.
Available entries in `wwpowers` also have unique canonical command names.
This does not mean every mechanical benefit is unique: Get of Fenris 1,
Shadow Lords 1 and Philodox 3 each contribute a separate 100 damage-cap bonus.
Those existing, additive bonuses are retained; an overlap is not evidence of
an accidental duplicate grant. Shared commands such as `heighten`, `scry`,
`nightsight` and `readaura` are shared entry points, not extra power copies.
No existing ranks, prices, or combat bonuses were removed by this audit.
Reach is a separate restoration of an existing rank-5 handler, not a new rank
or training-price change.

All 105 gift slots now have a source-review classification; see
[the gift audit](WEREWOLF_GIFT_AUDIT.md) for evidence and remaining gaps.
Source review is not a claim that every command is safe in every combat state.

## Disquiet

Use `disquiet <target>` with Homid 4. It lowers hitroll and damroll by
`5 × Homid rank` each with standard affect duration 4 or 5.
Normal zero-duration cleanup occurs on the following affect update.
It cannot stack or refresh an active Disquiet. There is no new mana/primal
charge; success or Presence resistance imposes a three-second caster wait.
Only eligible NPCs or PK-enabled players may be targeted; safe rooms, staff,
self and normal combat protections are respected. Presence resistance can
consume ten willpower under the existing resistance-toggle policy.

The effect is saved, expires through ordinary affect ticks, and can be
removed through normal dispelling. Offline time does not age it. This does
not grant secondary-parent Werewolf access. See `deploy/UPDATING.md` before
updating: save epoch 4 blocks unsafe rollback to older effect readers.
Binary updates preserve live area files. These are bundled help corrections,
not an automatic replacement of a server's customized `class.hlp`: review and
merge the help changes separately before reloading the live world.

## Combat callback safety

### Mother's Touch healing

`mother <target>` retains Theurge 1 access, Theurge 2 for self-healing,
the shared 15-second healing cooldown, and its existing three-percent-per-rank
formula. HP arithmetic is bounded at extreme values; nonpositive maximum HP
is rejected without consuming the cooldown. Native rank clamping is unchanged.
This repair does not enable secondary-parent Werewolf healing or add costs.
Eight hundred ordinary native/original-parent cases retain HP, messages,
cooldowns and RNG; extreme-HP cases are checked separately.

### Wyrm call and Song of Rage

`wyrmcall` (Galliard 3) and `songofrage <target>` (Galliard 4)
now stop using a character if a triggered form command removes, moves or
interrupts them. The howl also stops if its next room member disappears.
Song of Rage caps an extreme Vampire rage counter rather than overflowing.
Neither command adds a form, overrides form-removal restrictions, changes
native rank gates, or grants secondary-parent Werewolves new access.
The 2,432 ordinary original-parent, native and secondary-denial snapshots
retain HP, messages, form flags, wait states and RNG. Controlled callback
tests reproduce old unsafe boundaries; they do not prove every form
implementation or live death-script path is safe.

`do_werewolf` now checks each participant and the cached world-list successor
between its three attack groups. A dead, moved or reverted actor stops;
a removed or dead target receives no further strikes. Existing form entry,
reversion, fang/claw ranks and hybrid eligibility remain as before. The 6,080
ordinary native/primary/secondary-denial entry-and-revert snapshots stay
unchanged. Synthetic combat extraction does not prove every live mob script
or same-address recycling case is safe.

Reversion removes Nightsight even when the Metis rank that enabled it has
since been lost. It retains the ordinary green/red messages and does not
grant access to a new class. `clearclass` also clears `PLR_WOLFMAN` while
preserving unrelated player flags, and releases the previous morph string.
Repeated entry/revert and dead-player cleanup retain 9,120 native snapshots.
These fixes do not add provenance for pre-existing claw/fang/vision flags,
automatically repair old saved characters, or enable hybrid forms.

Elemental Gift's earth sequence and Invoke's lightning sequence stop further
hits if the actor or target is removed, changes rooms or can no longer continue.
Cutting Wind does not roll for or apply a stun to a removed/moved target.
Power Surge validates the actor and cached next room member before continuing;
it stops safely if a callback removes that cached next member.

An explicit target for Elemental Gift or storm lightning is now honored even
while fighting someone else. An unknown named target fails rather than silently
substituting the current opponent. Omitting the target still uses the current
opponent, provided both characters remain in the same room.

No new gifts, secondary-parent permissions, damage ranges, rank requirements,
prices or ordinary cooldowns are added. Save epoch 4 and handoff 2 are unchanged.
Surviving native encounters retain their recorded HP, messages and RNG results.
The callback tests deliberately model extraction, movement and interruption:
they are not a claim that every native death script or live PvP interaction has
been exhaustively tested. Other gift arithmetic and callback paths still need
separate review.

### Body Wrack and Clap retaliation

Body Wrack and Clap now validate the caster after kill/retaliation callbacks;
Clap also validates its cached next room member before dereferencing it. A moved,
removed or interrupted caster cannot continue the room attack. Dead/nonpositive
HP targets are rejected or skipped before direct subtraction. Clap's stun
feedback now goes to the stunned victim instead of telling the caster they fell.

The real-engine suite records 1,216 native/original-parent/secondary-denial cases,
including actual NPC retaliation. HP, wait, position, fight links and RNG match
the old engine in every ordinary case. Exactly 210 message hashes change for the
intentional stun-feedback correction; the corrected full-output hash is pinned.
Separate test-only callback wrappers model removal/movement/interruption and
cached-next extraction. These are callback-contract tests, not proof that every
native death path frees its killer. Damage, stun odds, cooldowns and access remain
unchanged. The legacy protected-target policy still ends Clap's room wave rather
than skipping that target; this patch does not rebalance it. No new power or
secondary Werewolf access is enabled. Save epoch 4 and handoff 2 are unchanged.

### Other room-wide effects

Howl of the Banshee and both Obedience paths validate room membership after
flee/command callbacks. A vanished cached next target ends the wave safely.
Banshee restores the living caster's temporary autofollow setting even after
movement; Obedience clears a surviving NPC's temporary commanded flag in its
new room. Removed characters are not dereferenced during cleanup. An interrupted
or moved caster cannot continue imposing the room effect.

Breath of the Wyld keeps its healing formula and max-HP cap, with checked
addition at extreme HP and fail-closed malformed rank arithmetic. Obedience
rejects oversized command input and bounds its announcement formatting.
Normal targets, rank gates, cooldowns, immunity/resistance and resource policies
are unchanged. Secondary-parent Werewolf access is not added.

The real-engine suite pins 912 ordinary native/original-hybrid/secondary-denial
cases, including messages and RNG. Ten pre-fix failures were reproduced with
sanitizers (healing/input boundaries and test-only flee/command callbacks).
These injections establish callback contracts, not a claim that every ordinary
flee or forced command frees its participants.

Call of the Wyrm and the then-undispatched Wrath of Gaia were inspected but
left unchanged in that pass. Wrath was subsequently restored with the guards
described above; Wyrm's existing visibility/shape toggles are not redesigned.
Power Surge and Clap
retain the earlier safeguards and targeting policies. Character-list integrity,
same-address recycling, broader forced-command authorization and live scripted
multiplayer interactions still require separate review.

### Galliard communication and travel

Call of the Wyld validates its caller, room and current opponent before
formatting a bounded report. Wounded callers still work; wolf/builder recipients
and ordinary messages remain unchanged. Missing names have safe fallbacks.

Bridge Walker correctly identifies its Galliard 5 requirement. It preserves
the original random destination attempts for the first 4,096 misses, then scans
the same 15,901 room numbers with the original landing restrictions. An empty
or wholly restricted world now fails without movement, wait or removing Blissful
Ignorance. The rare deterministic fallback can change landing distribution in a
very sparse world; normal target checks and successful/fallback wait policies
are not redesigned. Oversized destination input is rejected rather than silently
treated as a different target.

The real-engine tests pin 800 ordinary native/original-parent hybrid cases,
including room changes, messages, flags and RNG, and cover empty/restricted
worlds, the last eligible room and bounded lookup failures. No new powers or
secondary-parent Werewolf access are enabled by the Galliard follow-up. Call of
the Wyrm's transformation policies remained outside that change; Wrath's
separate restoration is described above.
