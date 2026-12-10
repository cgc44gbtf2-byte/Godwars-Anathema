#!/usr/bin/env python3
"""Seeded network fuzz against a real server: random telnet negotiation, GMCP
subnegotiations, control bytes, overlong and split lines, thrown at every
login stage and at a logged-in player; then a clean shutdown. Run it with a
sanitizer build of the server to catch memory errors (CI does)."""
import os
import pathlib
import random
import signal
import socket
import subprocess
import sys
import tempfile
import time
from server_process import start_server
from world_fixture import stage_world

REPO = pathlib.Path(__file__).resolve().parents[1]
SEED = int(os.environ.get("NETFUZZ_SEED", "20261203"))
ROUNDS = int(os.environ.get("NETFUZZ_ROUNDS", "60"))
IAC, SB, SE, WILL, WONT, DO, DONT = 255, 250, 240, 251, 252, 253, 254
GMCP = 201


def drain(sock, seconds=0.05):
    """Read whatever is waiting; tolerate the server closing on us."""
    data = b""
    sock.settimeout(seconds)
    try:
        while True:
            part = sock.recv(65536)
            if not part:
                break
            data += part
            if len(data) > 4_000_000:
                break
    except (socket.timeout, BlockingIOError):
        pass
    except OSError:
        pass
    return data


def until(sock, needle, timeout=20):
    data = b""
    deadline = time.monotonic() + timeout
    sock.settimeout(0.5)
    while needle.lower() not in data.lower():
        if time.monotonic() > deadline:
            raise AssertionError(f"no {needle!r} in {data[-300:]!r}")
        try:
            part = sock.recv(65536)
        except socket.timeout:
            continue
        assert part, f"closed before {needle!r}"
        data += part
    return data


def junk(rng, flood=True):
    """One hostile chunk of the wire protocol. Without 'flood', stays under
    the input-overflow and repeat-spam guards, which disconnect by design."""
    kind = rng.randrange(12)
    while not flood and kind in (5, 7):
        kind = rng.randrange(12)
    if kind == 0:
        return bytes(rng.randrange(256) for _ in range(rng.randrange(1, 300))) + b"\n"
    if kind == 1:   # Negotiation for random options, including unpaired IACs.
        return b"".join(bytes([IAC, rng.choice([WILL, WONT, DO, DONT]), rng.randrange(256)])
                        for _ in range(rng.randrange(1, 40)))
    if kind == 2:   # GMCP subnegotiation with junk, maybe unterminated.
        body = bytes(rng.randrange(256) for _ in range(rng.randrange(0, 5000)))
        tail = bytes([IAC, SE]) if rng.random() < 0.7 else b""
        return bytes([IAC, SB, GMCP]) + body + tail
    if kind == 3:   # Plausible GMCP messages with hostile JSON.
        names = [b"Core.Hello", b"Core.Supports.Set", b"Char.Vitals", b"Room.Info",
                 b"Core.Ping", b"Char.Login", b"x" * 300, b"MudForge.Map.Range",
                 b"MudForge.Map.Range", b"MudForge.Map.Rangex"]
        payload = rng.choice([b'{"client":"' + b"A" * rng.randrange(5000) + b'"}',
                              b"[" * 2000, b'{"a":' * 500, b'["Char 1","Room 1"]',
                              b"\x00\xff\xff\x00", b"%s%n%n", b"",
                              b'{"x":%d,"y":%d}' % (rng.randrange(-99999, 99999), rng.randrange(-99999, 99999)),
                              b'{"x":99999999999999999999999,"y":-0}', b'{"x":"12","y":[]}',
                              b'{"y":5,"x":5,"x":-1}'])
        return bytes([IAC, SB, GMCP]) + rng.choice(names) + b" " + payload + bytes([IAC, SE])
    if kind == 4:   # IAC SB with other options, and a bare SE.
        return bytes([IAC, SB, rng.randrange(256)]) + os.urandom(rng.randrange(50)) + bytes([IAC, SE, IAC, SE])
    if kind == 5:   # Overlong line.
        return b"x" * rng.randrange(300, 9000) + b"\n"
    if kind == 6:   # Line endings in every combination.
        return rng.choice([b"\r", b"\n", b"\r\n", b"\n\r", b"\r\r\r", b"\x00\r\n"]) * rng.randrange(1, 50)
    if kind == 7:   # Backspaces, escapes, and repeat bombs.
        return rng.choice([b"\b" * 500 + b"look\n", b"\x1b[2J\x1b]0;x\x07\n", b"!\n" * 50,
                           b"look\n" * 45])
    if kind == 8:   # Format and act codes in a command.
        return rng.choice([b"say %s%n%n$N$T$p\n", b"%99999d\n", b"$n$N$e\n", b"#R#G#u#n\n"])
    if kind == 9:   # An escaped 0xFF in data.
        return bytes([IAC, IAC]) * rng.randrange(1, 200) + b"\n"
    if kind == 10:  # NULs mid-line.
        return b"lo\x00ok\x00\x00\n"
    return bytes(rng.randrange(32, 127) for _ in range(rng.randrange(1, 120))) + b"\n"


def split_send(sock, rng, data):
    """Send in random fragments so framing state crosses reads."""
    i = 0
    try:
        while i < len(data):
            n = rng.randrange(1, 64) if rng.random() < 0.5 else rng.randrange(64, 4096)
            sock.sendall(data[i:i + n])
            i += n
    except OSError:
        pass


def login_stage_session(port, rng, round_no):
    """Junk at the name, password and new-character prompts."""
    sock = socket.create_connection(("127.0.0.1", port), timeout=2)
    try:
        drain(sock, 0.2)
        stage = rng.randrange(5)
        if stage >= 1:
            name = rng.choice([b"Netfuzz", b"Restarter", b"Zx" + bytes([97 + round_no % 26]) * 4])
            split_send(sock, rng, name + b"\n")
            drain(sock, 0.1)
        if stage >= 2:
            split_send(sock, rng, rng.choice([b"y\n", b"n\n", b"wrongpass\n"]))
            drain(sock, 0.1)
        for _ in range(rng.randrange(1, 12)):
            split_send(sock, rng, junk(rng))
            drain(sock, 0.02)
    finally:
        sock.close()


def player_session(port, rng):
    """Log in for real, then mix junk with ordinary commands."""
    sock = socket.create_connection(("127.0.0.1", port), timeout=2)
    until(sock, b"tombstone")
    sock.sendall(b"Restarter\n"); until(sock, b"Password")
    sock.sendall(b"test-only-passphrase\n"); until(sock, b"Wizinvis")
    sock.sendall(b"n\n"); until(sock, b"Welcome to Godwars")
    commands = [b"look\n", b"score\n", b"who\n", b"inventory\n", b"help index\n",
                b"commands\n", b"say hi\n", b"north\n", b"affects\n"]
    for _ in range(ROUNDS * 3):
        split_send(sock, rng, junk(rng, flood=False) if rng.random() < 0.6 else rng.choice(commands))
        drain(sock, 0.01)
    # Still a working session after all that.
    sock.sendall(b"\nscore\n")
    until(sock, b"Restarter")
    return sock


with tempfile.TemporaryDirectory(prefix="anathema-netfuzz-") as directory:
    runtime = pathlib.Path(directory)
    for name in ("area", "player", "backup", "notes", "log", "clans"):
        (runtime / name).mkdir(mode=0o700)
    (runtime / "src").symlink_to(REPO / "Genesis/src", target_is_directory=True)
    stage_world(REPO, runtime)
    subprocess.run([str(REPO / "tests/test_restart"), "--seed",
                    str(runtime / "area")], check=True)
    rng = random.Random(SEED)
    with (runtime / "server.log").open("w") as log:
        process, port = start_server(REPO / "Genesis/src/merc", runtime / "area", log)
        player = None
        try:
            player = player_session(port, rng)
            for round_no in range(ROUNDS):
                login_stage_session(port, rng, round_no)
                assert process.poll() is None, "server exited during the fuzz"
                if round_no % 10 == 9:
                    time.sleep(0.3)   # Let closed sockets clear the pending-login limit.
            # The logged-in player still works, then a clean shutdown.
            player.sendall(b"\nscore\n")
            until(player, b"Restarter")
            player.sendall(b"shutdown\n")
            assert process.wait(timeout=30) == 0
        except Exception:
            log.flush()
            lines = (runtime / "server.log").read_text(errors="replace").splitlines()
            keep = [l for l in lines if os.environ.get("NETFUZZ_GREP", "") in l]
            print("\n".join(keep[-80:]), file=sys.stderr)
            raise
        finally:
            if player is not None:
                player.close()
            if process.poll() is None:
                process.send_signal(signal.SIGTERM)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill(); process.wait()
    text = (runtime / "server.log").read_text(errors="replace")
    assert "Normal termination of game." in text
    assert "AddressSanitizer" not in text and "runtime error:" not in text
print(f"Network fuzz: seed {SEED}, {ROUNDS} login sessions and a player session "
      "of hostile telnet/GMCP/line input; server stayed up and shut down cleanly")
