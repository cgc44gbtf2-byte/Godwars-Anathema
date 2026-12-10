#!/usr/bin/env python3
"""Real boot: every help file loads, help lookups and grouped command lists work."""
import pathlib
import signal
import socket
import subprocess
import sys
import tempfile
import time
from server_process import start_server
from world_fixture import stage_world

REPO = pathlib.Path(__file__).resolve().parents[1]


def until(client, needle):
    data = b""
    deadline = time.monotonic() + 25
    client.settimeout(.5)
    while needle.lower() not in data.lower():
        if time.monotonic() > deadline:
            raise AssertionError(f"no {needle!r} in {data[-400:]!r}")
        try:
            part = client.recv(65536)
        except socket.timeout:
            continue
        assert part, "Connection closed before help response"
        data += part
        assert len(data) < 2_000_000
    return data


def ask(client, command, needle):
    client.sendall(command + b"\n")
    return until(client, needle)


with tempfile.TemporaryDirectory(prefix="anathema-help-") as directory:
    runtime = pathlib.Path(directory)
    for name in ("area", "player", "backup", "notes", "log", "clans"):
        (runtime / name).mkdir(mode=0o700)
    (runtime / "src").symlink_to(REPO / "Genesis/src", target_is_directory=True)
    stage_world(REPO, runtime)
    assert (runtime / "area/commands.hlp").exists()
    subprocess.run([str(REPO / "tests/test_restart"), "--seed",
                    str(runtime / "area")], check=True)
    with (runtime / "server.log").open("w") as log:
        process, port = start_server(REPO / "Genesis/src/merc", runtime / "area", log)
        client = None
        try:
            client = socket.create_connection(("127.0.0.1", port), timeout=2)
            until(client, b"tombstone")
            client.sendall(b"Restarter\n"); until(client, b"Password")
            client.sendall(b"test-only-passphrase\n"); until(client, b"Wizinvis")
            client.sendall(b"n\n"); until(client, b"Welcome to Godwars")
            # Player command help from commands.hlp, with requirement lines.
            out = ask(client, b"help fist", b"Group: Vampire")
            assert b"Syntax: fist <person>" in out and b"Potence 7" in out
            ask(client, b"help stunfist", b"Tech 7")
            # Exact match wins over an earlier keyword that merely starts with it.
            out = ask(client, b"help stance", b"Group: Combat")
            assert b"Syntax: stance <stance|none>" in out
            # Index topic and grouped command lists.
            out = ask(client, b"help index", b"Player commands")
            assert b"commands movement" in out
            ask(client, b"commands movement", b"north")
            # Staff help, readable at staff level.
            ask(client, b"help setflag", b"PK, RP or Tester")
            ask(client, b"wizhelp", b"Staff")
            # Hybrid topics are still served by the hybrid catalog.
            out = ask(client, b"help hybrid", b"Hybrid catalog: 45 hybrids")
            assert b"Conversion is disabled" not in out
            ask(client, b"help Wyrmblade", b"selfbrid convert <name>")
            ask(client, b"help nosuchtopicword", b"No help on that word")
            client.sendall(b"shutdown\n")
            assert process.wait(timeout=15) == 0
        except Exception:
            log.flush()
            print("\n".join((runtime / "server.log").read_text(
                errors="replace").splitlines()[-80:]), file=sys.stderr)
            raise
        finally:
            if client is not None:
                client.close()
            if process.poll() is None:
                process.send_signal(signal.SIGTERM)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill(); process.wait()
    text = (runtime / "server.log").read_text(errors="replace")
    assert "Normal termination of game." in text
    assert "AddressSanitizer" not in text and "runtime error:" not in text
print("Help files load; help, index, commands, wizhelp and hybrid topics passed")
