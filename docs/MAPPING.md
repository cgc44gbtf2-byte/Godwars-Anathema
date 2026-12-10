# Maps in MudForge and Mudlet

## In-game automap

Players without a client mapper can type `map` for an ASCII map of the
nearby rooms, with a key (`map large` covers six rooms east and west and
three north and south), or turn on `automap` (also `config +automap`) to
draw it beside the room text on every `look`. The map covers two rooms in
each compass direction. Each room appears once, at its shortest route from
the player. Closed doors are drawn as `#` and the rooms behind them are still
shown. A `u`, `d` or `B` just north-east of a room marks an exit up, down or
both. Dark rooms show as `?` unless the player can see in the dark. `brief`
switches the map off together with descriptions. The code is in
`Genesis/src/auto_map.c` and `tests/test_automap.c` covers it.

## Client mapping

Anathema sends authenticated GMCP `Room.Info` packets. Your client builds and
stores an explored map; the server does not supply coordinates or a complete
world atlas. For connection setup, see [CLIENTS.md](CLIENTS.md). For the packet
schema and visibility rules, see [GMCP.md](GMCP.md).

## MudForge

Enable GMCP and map data collection. In the map's three-dot menu, **Protocol
Configuration** should detect:

| Setting | Packet field |
| --- | --- |
| Room number | `num` |
| Room name | `name` |
| Area / zone | `area` or `zone` |
| Terrain | `terrain` or `environment` |
| Exits | `exits` |

Leave automatic detection unchanged when the displayed values are correct.
Walk between rooms to populate the map. Every exit carries its real room
number, closed doors included, so both sides of a door pair up; safe rooms are
flagged `safe` (MudForge then hides Attack there). Our terrain names
(`inside`, `city`, `field`, `forest`, `hills`, `mountain`, `swim`, `noswim`,
`underwater`, `air`, `desert`) are MudForge built-ins. Irregular geometry and
non-compass travel may need manual corrections (`mapper relayout`).

### Graphical RPG map

Turn on **Graphical RPG mode** under map settings → RPG tab (WebGL2 needed).
MudForge then subscribes with `MudForge.Map.Range` and the server answers with:

- `MudForge.Map.Env`: the game hour, and sky/wind from the game weather
  (clear, cloudy, rain, storm).
- `MudForge.Map.View`: who you can see **in your own room** (as `look` shows
  them), with door states. Neighbouring rooms are never listed, so the map
  cannot reveal hidden players or scout ahead; while you are blind, asleep or
  in darkness the list is empty. Creatures are marked aggressive, fighting,
  shopkeeper or in your group where that applies; players show no level.

Range is capped at 12. To inspect the traffic, type `#gmcpdebug 2` in
MudForge (`#gmcpdebug 0` turns it off).

### Optional clean 2D appearance

The photographed MudForge version has two settings controls:

- The gear in the **Map title bar** styles the widget frame, font and background.
- The gear **inside the map beside the room banner** opens General, Look,
  Motion, Data and Advanced. These controls may move in other client versions.

Suggested presentation settings, not server requirements:

- **General:** enable Node Mode for separate rooms and connector lines.
  Start at 1.2x zoom and 20px link length; keep Follow Player enabled.
- Reduce Recent Room Trail to 8–10 rooms, or set it to 0 to disable.
  Hide the banner VNUM if you prefer a simpler room title.
- **Look:** try Nord Night. Optional background `#111827` and room outline
  `#94A3B8` give a dark, muted presentation.
- Custom colors, terrain colors and room flags can override the palette.
  The small reset beside a color removes that override, not explored rooms.
- Resize the map panel before increasing zoom. Hide unused panels if needed.

These are appearance preferences, not changes to exits, terrain or gameplay.
Do not use **Clear Map Data** for cosmetic cleanup. Use **Export Map Data**
before deliberately deleting or replacing a map database.

## Mudlet

Enable GMCP and install/configure a mapping script in addition to the Mapper
display. The [Mudlet client guide](../clients/mudlet/README.md#mapper-compatibility)
lists the Anathema fields and environment names. Installing the optional vitals
HUD alone does not install a mapper.

## Verified scope and limitations

The operator supplied screenshots of the authenticated hosted MudForge map and
confirmed that explored connections remain when backtracking and after
reconnecting. This is a user-observed result, not automated certification of
every MudForge version. Specific Mudlet mapper import and GUI behavior remain
unverified.

Automated engine and real-copyover tests validate the server's packet data.
They do not validate a client's rendering, route planning or stored map layout.
No automatic walking is added. Visibility restrictions can suppress new room
packets while a client continues showing its last known room.
