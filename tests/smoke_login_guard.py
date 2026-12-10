#!/usr/bin/env python3
"""Real TCP: per-address pending-login limit, password lockout, and no
account details before authentication."""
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


def until(client, needle, timeout=25):
    data = b""
    deadline = time.monotonic() + timeout
    client.settimeout(.5)
    while needle.lower() not in data.lower():
        if time.monotonic() > deadline:
            raise AssertionError(f"no {needle!r} in {data[-300:]!r}")
        try:
            part = client.recv(65536)
        except socket.timeout:
            continue
        if not part:
            break
        data += part
    assert needle.lower() in data.lower(), (needle, data[-300:])
    return data


def connect(port):
    return socket.create_connection(("127.0.0.1", port), timeout=2)


with tempfile.TemporaryDirectory(prefix="anathema-login-") as directory:
    runtime = pathlib.Path(directory)
    for name in ("area", "player", "backup", "notes", "log", "clans"):
        (runtime / name).mkdir(mode=0o700)
    (runtime / "src").symlink_to(REPO / "Genesis/src", target_is_directory=True)
    stage_world(REPO, runtime)
    subprocess.run([str(REPO / "tests/test_restart"), "--seed",
                    str(runtime / "area")], check=True)
    with (runtime / "server.log").open("w") as log:
        process, port = start_server(REPO / "Genesis/src/merc", runtime / "area", log)
        held = []
        try:
            # Four connections may wait at the name prompt; the fifth is refused.
            for _ in range(4):
                c = connect(port)
                until(c, b"tombstone")
                held.append(c)
            extra = connect(port)
            until(extra, b"Too many connections from your address")
            extra.close()
            for c in held:
                c.close()
            held.clear()
            time.sleep(1.5)

            # Nothing about the account before the password.
            for attempt in range(5):
                c = connect(port)
                until(c, b"tombstone")
                c.sendall(b"Restarter\n")
                data = until(c, b"Password")
                assert b"Last connected" not in data and b"127.0.0.1" not in data, data
                c.sendall(b"wrong-guess\n")
                until(c, b"Wrong password")
                c.close()
            # The address is now locked: even the right password is refused
            # without being checked.
            c = connect(port)
            until(c, b"tombstone")
            c.sendall(b"Restarter\n"); until(c, b"Password")
            c.sendall(b"test-only-passphrase\n")
            until(c, b"Too many failed logins")
            c.close()
            process.send_signal(signal.SIGTERM)
            process.wait(timeout=15)
        except Exception:
            log.flush()
            print("\n".join((runtime / "server.log").read_text(
                errors="replace").splitlines()[-60:]), file=sys.stderr)
            raise
        finally:
            for c in held:
                c.close()
            if process.poll() is None:
                process.kill(); process.wait()
    text = (runtime / "server.log").read_text(errors="replace")
    assert "Login lockout: 127.0.0.1" in text
    assert "AddressSanitizer" not in text and "runtime error:" not in text
print("Login guard: pending limit, password lockout and no pre-login details passed")
