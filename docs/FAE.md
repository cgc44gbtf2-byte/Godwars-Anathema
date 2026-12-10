# Fae

The Fae are the eleventh base class, converted from the Dystopia `fae.c`
snippet (Aspertame's Dragon base, Kaelas's Fae). The code is in
`Genesis/src/classes/fae/fae.c` and `tests/test_fae.c` covers it.

## Joining

- `autoclass fae <fire|ice|lightning>`: an avatar without a class who has
  2 Str, 3 Dex, 2 Con, 2 Int and 3 Wis. The last word picks the court.
- `bloodpact <player>`: a Fae with Attack 9 and Defence 9 offers fae blood to
  a classless avatar who meets the same requirements. The recruit has five
  minutes to type `bloodpact accept <fae>` with the Fae present, and joins the
  Fae's court. It costs the Fae 100 primal and the recruit nothing.
- Staff can use `pset <player> class fae`. That Fae has no court yet and
  chooses one, once, with `faepower court <fire|ice|lightning>`.

## Courts

The Fae clans are three courts, each sworn to a main faestorm. The court is
saved in `pcdata->powers[3]` and as the clan name, which `who` shows. Managed
clan recruits use `fae fire`, `fae ice` or
`fae lightning`.

| Court | Attack 3 | Attack 4 | Attack 5 |
| --- | --- | --- | --- |
| Fire Court | fire (court) | ice | lightning |
| Ice Court | ice (court) | fire | lightning |
| Lightning Court | lightning (court) | fire | ice |
| no court | fire | ice | lightning |

The court's own storm deals half again as much damage, and its cap rises by
half as well (fire and ice 3000, lightning 4500). The `who` list shows the
court, as in "Fire Fae Knight".

The Fae are a standalone class. `selfbrid` refuses them, and they are not part
of any hybrid build. Their class ID is 1024.

## Training

`faepower` lists the two paths. `faepower attack` and `faepower defence` each
buy one rank for 10 x the next rank in primal (rank 10 costs 100), up to 10.
The snippet's experience prices were converted to primal. Ranks are kept in
`pcdata->powers[0]` (Attack), `[1]` (Defence), `[2]` (Earthshield toggle) and
`[3]` (court), so no save format changed.

| Rank | Attack | Defence |
| --- | --- | --- |
| 1 | `trueform` | `earthshield` |
| 2 | `wingslice` | |
| 3 | `faestorm` of the court's element | |
| 4 | the second faestorm | |
| 5 | the third faestorm | |
| 7 | `soar` | |
| 8 | `wail` | |
| 9 | `bloodpact` (with Defence 9) | `bloodpact` (with Attack 9) |

Each Defence rank turns aside 2% of incoming damage (in `hurt_person`) and adds
2% magic resistance (in `refresh_equipment_state`). Earthshield adds 10% to
each, and the total is capped at 75%.

## Powers

- **Trueform** releases the glamour. While released the Fae has claws, fangs
  and nightsight, and gains +150 hitroll and damroll and +200 armor. These are
  computed in `char_hitroll`, `char_damroll` and `char_ac`, so the saved values
  never drift. Decapitation reverts the form. The snippet's grant of staff
  holylight was removed.
- **Wing Slice** deals 150 per Attack rank plus damroll, with stance bonuses,
  capped by the normal damage cap.
- **Faestorm** needs trueform and an ongoing fight. Fire may set the foe ablaze
  (magic resistance applies). Ice freezes the foe for 20 pulses. Lightning
  strikes hardest. A matching elemental shield usually blunts the storm.
- **Soar** needs trueform and no recent fighting. It reaches only players who
  allow summoning, and respects private, solitary and no-teleport rooms.
- **Wail** deals double damroll (single without sanctuary on the target), and
  one time in ten breaks a Ninja's michi or a Werewolf's wolf form.

Every attack uses the shared `is_safe` checks and lowers the caster's own
Majesty first, failing closed, then deals its damage through `damage()`.

## Other commands

- `faeequipment <crown|cape|talisman|pendant|rapier>` makes a relic (vnums
  29663 to 29667 in `relic.are`) owned by the maker, for 100 primal and 400
  quest points.
- `windwhisper <message>` is the Fae channel (`channels +/-windwhisper`).
- `scry` and `readaura` are free to every Fae.
- `upkeep` shows trueform, Earthshield and the current resistance.
- `who` titles run from Changeling (status 0) to Seelie Monarch (25+).
