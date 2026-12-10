#!/usr/bin/env python3
"""Real TCP, behaving as MudForge does: accept GMCP, send Core.Hello and
Core.Supports.Set, log in, check the mapping packages, subscribe to the
graphical map with MudForge.Map.Range, walk, and unsubscribe."""
import pathlib
import signal
import socket
import subprocess
import sys
import tempfile
import time
from gmcp_probe import GMCPProbe
from server_process import start_server
from world_fixture import stage_world

REPO = pathlib.Path(__file__).resolve().parents[1]
IAC, SB, SE, DO = 255, 250, 240, 253


def gmcp(package, payload):
    return bytes([IAC, SB, 201]) + package.encode() + b" " + payload.encode() + bytes([IAC, SE])


class Session:
    def __init__(self, port):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=2)
        self.probe = GMCPProbe()
        self.text = b""

    def pump(self, seconds=0.3):
        end = time.monotonic() + seconds
        self.sock.settimeout(0.1)
        while time.monotonic() < end:
            try:
                data = self.sock.recv(65536)
            except socket.timeout:
                continue
            if not data:
                break
            self.probe.feed(data)
            self.text += data

    def until(self, needle, timeout=20):
        end = time.monotonic() + timeout
        while needle.lower() not in self.text.lower():
            assert time.monotonic() < end, f"no {needle!r}"
            self.pump(0.2)

    def wait_record(self, package, test=lambda v: True, timeout=10):
        end = time.monotonic() + timeout
        while True:
            for name, value in reversed(self.probe.records):
                if name == package and test(value):
                    return value
            assert time.monotonic() < end, f"no {package} record"
            self.pump(0.2)

    def send(self, data):
        self.sock.sendall(data)


with tempfile.TemporaryDirectory(prefix="anathema-mudforge-") as directory:
    runtime = pathlib.Path(directory)
    for name in ("area", "player", "backup", "notes", "log", "clans"):
        (runtime / name).mkdir(mode=0o700)
    (runtime / "src").symlink_to(REPO / "Genesis/src", target_is_directory=True)
    stage_world(REPO, runtime)
    subprocess.run([str(REPO / "tests/test_restart"), "--seed",
                    str(runtime / "area")], check=True)
    with (runtime / "server.log").open("w") as log:
        process, port = start_server(REPO / "Genesis/src/merc", runtime / "area", log)
        s = None
        try:
            s = Session(port)
            s.until(b"tombstone")
            assert s.probe.offers >= 1, "server did not offer GMCP"
            # What MudForge sends after IAC WILL GMCP.
            s.send(bytes([IAC, DO, 201]))
            s.send(gmcp("Core.Hello", '{"client":"MudForge","version":"2.0"}'))
            s.send(gmcp("Core.Supports.Set",
                        '["Char 1","Room 1","Comm 1","Group 1","Client.Media 1","Client.Package 1"]'))
            s.send(b"Restarter\n"); s.until(b"Password")
            assert not [r for r in s.probe.records if r[0] == "Char.Base"], "data before login"
            s.send(b"test-only-passphrase\n"); s.until(b"Wizinvis")
            s.send(b"n\n"); s.until(b"Welcome to Godwars")

            base = s.wait_record("Char.Base", lambda v: v.get("name") == "Restarter")
            assert set(("name", "race", "class")) <= set(base), base
            vitals = s.wait_record("Char.Vitals")
            assert "hp" in vitals and "maxhp" in vitals
            room = s.wait_record("Room.Info")
            assert isinstance(room["num"], int) and room["num"] > 0
            assert isinstance(room["exits"], dict) and isinstance(room.get("flags"), list)
            assert all(isinstance(v, int) and v > 0 for v in room["exits"].values()), room
            assert "#" not in room["name"] and "#" not in room["area"], room

            # Nothing from the graphical map until the client subscribes.
            assert not [r for r in s.probe.records if r[0].startswith("MudForge.Map")]
            s.send(gmcp("MudForge.Map.Range", '{"x":64,"y":64}'))
            env = s.wait_record("MudForge.Map.Env")
            assert all(isinstance(env[k], int) for k in ("hour", "sky", "wind"))
            assert 0 <= env["hour"] <= 23 and 0 <= env["sky"] <= 5 and 0 <= env["wind"] <= 5
            view = s.wait_record("MudForge.Map.View")
            assert view["range"] == [12, 12], view            # Clamped to the server's cap.
            for ent in view["ents"]:
                assert isinstance(ent[0], int) and ent[1] == room["num"] and isinstance(ent[3], int)
                assert ent[4] != "Restarter"

            # Walking sends Room.Info for every arrival, and the map follows.
            exits = room["exits"]
            if exits:
                direction, target = next(iter(exits.items()))
                long_name = {"n": "north", "e": "east", "s": "south", "w": "west",
                             "u": "up", "d": "down"}[direction]
                before = len(s.probe.records)
                s.send(long_name.encode() + b"\n")
                s.pump(1.0)
                arrived = [v for n, v in s.probe.records[before:] if n == "Room.Info"]
                if arrived:          # A closed door may stop the walk.
                    assert arrived[-1]["num"] == target
                    assert any(n == "MudForge.Map.View" for n, _ in s.probe.records[before:]) \
                        or all(v["ents"] == [] for n, v in s.probe.records if n == "MudForge.Map.View")

            # Unsubscribe: no further map packets.
            s.send(gmcp("MudForge.Map.Range", '{"x":0,"y":0}'))
            s.pump(0.5)
            count = len([r for r in s.probe.records if r[0].startswith("MudForge.Map")])
            s.send(b"look\n"); s.pump(1.0)
            assert count == len([r for r in s.probe.records if r[0].startswith("MudForge.Map")])
            assert s.probe.state == 0, "unterminated telnet frame"
            s.send(b"shutdown\n")
            assert process.wait(timeout=20) == 0
        except Exception:
            log.flush()
            print("\n".join((runtime / "server.log").read_text(
                errors="replace").splitlines()[-60:]), file=sys.stderr)
            raise
        finally:
            if s is not None:
                s.sock.close()
            if process.poll() is None:
                process.send_signal(signal.SIGTERM)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill(); process.wait()
    text = (runtime / "server.log").read_text(errors="replace")
    assert "AddressSanitizer" not in text and "runtime error:" not in text
print("MudForge: GMCP handshake, Char.Base/Vitals, Room.Info, map subscription, "
      "clamped View/Env, walking and unsubscribe passed")
