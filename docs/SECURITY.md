# Security

What the server does to protect itself and its players, and how it is
checked.

## Connections and login

- **No DNS in the game loop.** Connections are identified by numeric IP. The
  old reverse lookup ran inside the single-threaded game loop, so anyone
  controlling a slow name server could freeze the game for every player by
  connecting repeatedly. Its answer is also chosen by whoever controls that
  address, so bans based on it could be dodged or used to frame others.
- **Bans** (`ban`, `allow`, `ban.txt`) are numeric addresses or prefixes,
  matched on whole octets: `203.0.113` bans `203.0.113.x` but not
  `203.0.11.x`, and `1.2.3.4` no longer also bans `11.2.3.4`. Host-name
  entries match nothing.
- **Pending logins.** One address may have at most 4 connections that have
  not finished logging in. Players already in the game do not count.
- **Login timeout.** A connection idle for 3 minutes at the login prompts is
  closed, so idle connections cannot exhaust the server's sockets.
- **Password guessing.** 5 wrong passwords from one address within 10 minutes
  lock that address out of password checks for 10 minutes (logged as
  `Login lockout`). A locked attempt is refused before any hashing, so
  guessing cannot load the game loop with password work. Tracking is bounded
  to 128 addresses.
- **Nothing before the password.** Typing a character's name no longer shows
  when or where that character last connected.
- Flood guards: more than about 1,600 bytes without a line end, or 40 repeats
  of one command, disconnect the sender (logged with its address).
- Passwords are stored with yescrypt and older hashes are upgraded on login.

The limits are constants in `Genesis/src/login_guard.h`.

## Commands acting for someone else

`order`, Dominate's `command`, `obedience`, `mastery`, familiar commands and
item action powers make another character run a command. That character acts
with its own trust, so `order all` on a staff member who was a weaker vampire
of the same clan (or `mastery` on a lower-ranked staff Werewolf) used to run
staff commands such as `wizlock` for the one giving the order.

All of these now go through `interpret_as()`: commanded input runs at most at
mortal level and never above the commander's own trust, even inside nested
commands. `delete`, `password`, `selfbrid`, `autoclass`, `email`,
`authorize` and `teachdisc` are refused unless the player types them.

## Text from players and builders

- Object descriptions are never used as `printf` formats. The money object
  and mummified corpses used to pass their (builder- or player-set) text to
  `sprintf`, where `%n` writes memory. `fill_template()` fills only the
  expected `%s` or number and copies any other `%` as text.
- Saved string fields end at `~`. Every player-settable field strips it, and
  the command fuzz checks after every command that no saved field holds one.
- Area files, notes and administrative files are written atomically.

## How it is checked

- `tests/test_command_fuzz.c` runs every command, in every class trained to
  its caps, as a mortal and as the highest staff rank, with hostile
  arguments: overlong lines, `%s%n` format bombs, `$N`-style act codes,
  colour codes, tildes, unbalanced quotes and extreme numbers (about 151,000
  runs). It checks that no `(null)` or format expansion leaks into output
  and that no `~` reaches a saved field. CI also runs it under the address
  and undefined-behaviour sanitizers, which report any memory error.
- `tests/test_security.c` covers the commanded-input ceiling, account
  commands, templates, ban matching and the login guard.
- `tests/smoke_network_fuzz.py` throws seeded random input at a real server
  over TCP: telnet negotiation for every option, broken and oversized GMCP
  subnegotiations, control bytes, NULs, overlong and split lines, at every
  login stage and in a logged-in session. The server must stay up, keep the
  session working and shut down cleanly; CI runs it against the sanitizer
  build too. `NETFUZZ_SEED` and `NETFUZZ_ROUNDS` choose the run.
- `tests/smoke_login_guard.py` checks the pending-login limit, the password
  lockout and the pre-login output against a real server over TCP.
