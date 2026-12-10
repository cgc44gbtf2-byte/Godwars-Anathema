# Online building (OLC)

Builders edit areas in the game with `aedit`, `redit`, `oedit`, `medit` and
`resets`, then save with `asave`. In-game help: `help aedit`, `help redit`,
`help oedit`, `help medit`, `help resets`.

## Who can edit what

- An area's builder list is space-separated names. A player can edit an area
  when their name is on it, when it lists `All`, or when they are Immortal or
  higher. Names match whole, so `Al` cannot edit an area built by `Alice`.
- `redit <vnum>`, `oedit <vnum>` and `medit <vnum>` refuse prototypes in areas
  you cannot build in. The room editor works on the room you stand in, so it
  checks again on every change: walking into another area while editing does
  not carry rights along.
- `<direction> link <vnum>` also writes the return exit in the other room, so
  it needs rights in both areas, and marks both for saving.
- `resets` lists for anyone with the command; adding or deleting needs rights
  in the area.

## Saving

`asave changed` saves every area marked changed, `asave zone` the one you are
in, `asave world` all of them, and `asave list` writes `area.lst`. Each file is
written to a temporary file and renamed into place.

Each file is first built in memory. If its bytes already match the file on
disk, the file is left alone, so `asave world` after editing one area writes
and syncs one file instead of all of them. On the shipped world an unchanged
`asave world` went from about 53 ms (122 fsyncs) to about 3 ms (none) on a
fast disk; on a slow disk the old cost could stall the game for over a
second. Saves of several areas index every prototype once instead of scanning
all tables for each area, and files are built with a small append buffer
rather than stdio, which was most of the remaining time.

Area files are written with prototypes in vnum order, and saving an area that
was loaded from a save produces the same bytes, so a saved file only changes
where the area changed. `tests/test_world_save.c` boots the shipped world,
saves every area, boots the saved files, checks that every room, object,
mobile, reset and shop loaded the same, and checks that a second save is
byte-identical.

## Fixes in this cleanup

- Extra descriptions, object affects and room triggers kept flipping order on
  every save and reboot. They now keep their order.
- Mobile levels drifted by up to one on every save and reboot, because the
  loader fuzzed the prototype level and each mobile is fuzzed again when it is
  created. The prototype level is now loaded exactly.
- Long descriptions over the old fixed save buffer are no longer cut.
- `aedit create` twice lost the first new area; areas are now always linked.
  Vnum ranges may not overlap another area or be reversed, and file names
  are checked when set.
- `oedit v0` with no number wrote outside the object's values. Unknown spell
  numbers no longer read past the spell table when shown.
- Shops: deleting and recreating a shop corrupted the boot shop list, slot
  numbers allowed writing past the end, and hours/margins were unchecked.
  `mshow` lost the slot numbers to colour codes; it now prints `slot N`, plus
  the level and description it never showed.
- `resets` checks that vnums exist, marks the area for saving, keeps the last
  reset pointer right after a delete, and lists broken resets instead of
  hiding them.
- `rshow` on a crowded room with a long description overflowed its buffer.
- Freeing a room, object or area walked its lists after relinking them, and
  freeing a mobile without a shop crashed.
- The line editor's `.c` (clear) wrote into shared boot strings.
- The editors return safely when the character has no connection
  (switched or forced).

## Doors

Closed and locked doors set in `redit` now stay that way after a reboot.
The `D` lines that record them were always saved but had been switched off
when loading, so every door started open. The shipped world has no such lines,
so nothing in it changes.

- `<direction> locked` also closes the exit and makes it a door; `closed`
  makes it a door; turning `closed` off also unlocks; turning `door` off
  opens and unlocks it.
- The other side of the door is set to match when it links back and you may
  build there, so a door is never shut from one side only.
- A `D` line for a missing room or an exit that is not a door is logged and
  skipped instead of stopping the boot.
