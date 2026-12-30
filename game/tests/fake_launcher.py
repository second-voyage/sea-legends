#!/usr/bin/env python3
"""Stands in for RecompLauncher's achievements: opens the channel, runs a command with RL_SESSION and checks what it says there.
Usage: fake_launcher.py godot --headless --path game -s tests/achievements.gd
It hangs up in the middle, so what is said meanwhile has to come through the second connection."""
import json, os, subprocess, sys, tempfile, threading

if os.name == "nt":
    import _winapi
    SESSION = r"\\.\pipe\RecompLauncher-test%d" % os.getpid()

    class Line:
        def __init__(self): self.at = _winapi.CreateNamedPipe(SESSION, _winapi.PIPE_ACCESS_DUPLEX, 0, 2, 4096, 4096, 0, 0)
        def wait(self):
            try: _winapi.ConnectNamedPipe(self.at)
            except OSError as e:
                if e.winerror != 535: raise  # it is connected already
        def read(self):
            try: return _winapi.ReadFile(self.at, 4096)[0]
            except OSError: return b""
        def write(self, data): _winapi.WriteFile(self.at, data)
        def close(self): _winapi.CloseHandle(self.at)
else:
    import socket
    SESSION = os.path.join(tempfile.mkdtemp(), "rl.sock")
    server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    server.bind(SESSION)
    server.listen(2)

    class Line:
        def wait(self): self.at = server.accept()[0]
        def read(self): return self.at.recv(4096)
        def write(self, data): self.at.sendall(data)
        def close(self): self.at.close()

heard = [[], []]


def serve():
    line = Line()
    for n in range(2):
        line.wait()
        following = Line() if n == 0 else None  # there is always one ready
        rest = b""
        while data := line.read():
            rest += data
            *whole, rest = rest.split(b"\n")
            heard[n] += [json.loads(one) for one in whole]
            if heard[n][0]["t"] == "hello" and len(heard[n]) == len(whole):
                line.write(b'{"t":"quiet"}\n{"t":"list","achievements":[],"unlocked":[]}\n')
            if n == 0 and any(one.get("name") == "hang_up" for one in heard[n]): break
        line.close()
        line = following


thread = threading.Thread(target=serve, daemon=True)
thread.start()
code = subprocess.run(sys.argv[1:], env=dict(os.environ, RL_SESSION=SESSION), timeout=120).returncode
thread.join(5)
failed = 0


def check(what, ok):
    global failed
    failed += not ok
    print("ok   " if ok else "FAIL ", what)


first, second = heard
print("\n".join(json.dumps(one) for one in first + ["-"] + second[:6] + ["... %d in all" % len(second)]))
check("the command went well", code == 0)
check("each connection begins with hello", all(h and h[0]["t"] == "hello" and h[0]["game"] == "sea-legends" and h[0]["sdk"] == 1 and h[0]["memory"] is False for h in heard))
check("the list is answered", any(one["t"] == "list_ok" and one["rules"] == 0 for one in first))
check("an event comes, with its picture", any(one["t"] == "event" and one["name"] == "duel" and "earlier" not in one and isinstance(one["frame"], int) for one in first))
check("one of a loaded game says so", any(one.get("name") == "treasure_1" and one["earlier"] is True for one in first))
check("a save that was loaded, and how", {"save_loaded", "casual"} <= {one["t"] for one in first})
names = [one["name"] for one in second if one["t"] == "event" and one["name"].startswith("away_")]
check("what was said without a connection comes later, whole and in order", names == ["away_%d" % n for n in range(500)])
check("the last line comes before it ends", bool(second) and second[-1].get("name") == "last")
sys.exit(1 if failed else 0)
