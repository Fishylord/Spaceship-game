"""Talks to server.py exactly as Claude Code does, over stdin and stdout, and runs the M0 exit test.
Usage: python tools/mcp/test_server.py [--no-build]    Prints one line per check; exit code 1 if any fails."""
import base64, json, os, queue, struct, subprocess, sys, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
META = {"io.modelcontextprotocol/protocolVersion": "2026-07-28", "io.modelcontextprotocol/clientInfo": {"name": "test", "version": "1"}, "io.modelcontextprotocol/clientCapabilities": {}}
failures = 0


def check(name, good, detail=""):
    global failures
    failures += not good
    print(("ok   " if good else "FAIL ") + name + ("" if good else f"   {str(detail)[:600]}"), flush=True)
    return good


class Client:
    def __init__(self):
        self.p = subprocess.Popen([sys.executable, "-I", "-X", "utf8", os.path.join(HERE, "server.py")], cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.inbox, self.next, self.progress = queue.Queue(), 0, []
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.p.stdout: self.inbox.put(json.loads(line))
        self.inbox.put(None)

    def raw(self, method, params=None, timeout=200):
        self.next += 1
        self.p.stdin.write((json.dumps({"jsonrpc": "2.0", "id": self.next, "method": method, "params": params or {}}) + "\n").encode())
        self.p.stdin.flush()
        while True:
            m = self.inbox.get(timeout=timeout)
            if m is None: raise SystemExit("the server ended")
            if m.get("id") == self.next: return m
            self.progress.append(m)

    def tool(self, name, **args):
        r = self.raw("tools/call", {"name": name, "arguments": args, "_meta": {**META, "progressToken": "t"}})["result"]
        texts = [json.loads(c["text"]) for c in r["content"] if c["type"] == "text"]
        return r["isError"], texts[-1], r


c = Client()
# ---- protocol
r = c.raw("server/discover", {"_meta": META})["result"]
check("discover (2026-07-28)", r["resultType"] == "complete" and r["supportedVersions"] == ["2026-07-28"] and len(r["instructions"]) < 4096, r)
r = c.raw("tools/list", {"_meta": {**META, "io.modelcontextprotocol/protocolVersion": "2099-01-01"}})
check("an unknown revision is refused", r.get("error", {}).get("code") == -32022, r)
r = c.raw("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "t", "version": "1"}})["result"]
check("older handshake", r["protocolVersion"] == "2025-06-18" and "tools" in r["capabilities"], r)
r = c.raw("tools/list", {"_meta": META})["result"]
check("eight tools", len(r["tools"]) == 8 and r["ttlMs"] > 0, r)
check("unknown method", c.raw("nonsense")["error"]["code"] == -32601)

# ---- before a game runs
bad, r, _ = c.tool("game_query", paths=["/"])
check("without a game the error says how to start one", bad and r["error"]["fix"]["arguments"]["action"] == "start", r)
bad, r, _ = c.tool("game_look", size=3)
check("a wrong argument is explained", bad and "size" in r["error"]["message"], r)

# ---- the M0 exit test
bad, first, _ = c.tool("game_process", action="start", mode="offscreen", paused=True)
if not check("start the game", not bad, first): sys.exit(1)
bad, r, _ = c.tool("game_search", text="spawn ship")
check("find a command by searching", not bad and r["commands"][0]["name"] == "ship.spawn", r)
bad, r, _ = c.tool("game_describe", names=["ship.spawn"])
check("describe it", not bad and "type" in json.dumps(r["commands"][0]["args"]), r)
ships = [{"cmd": "ship.spawn", "args": {"type": "x_wing_t65b", "id": "red_1", "side": "rebel", "velocity": {"fwd_mps": 60}}},
         {"cmd": "ship.spawn", "args": {"type": "tie_ln", "id": "alpha_1", "at": {"fwd_m": 500, "up_m": 50}}},
         {"cmd": "ship.set_kinematics", "args": {"ship": "/ships/alpha_1", "yaw_dps": 33, "pitch_dps": 7}}]
bad, r, _ = c.tool("game_run", commands=ships)
check("run it", not bad and r["ok"], r)
bad, r, _ = c.tool("game_wait", ticks=600)
check("wait exactly 600 ticks", not bad and r["waited_ticks"] == 600, r)
bad, r, _ = c.tool("game_query", paths=["/ships/red_1/Transform/pos_m"])
check("read the changed value back", not bad and abs(r["rows"][0]["value"]["fwd_m"] - 600) < 1e-6, r)
bad, r, whole = c.tool("game_look")
png = base64.b64decode(whole["content"][0]["data"]) if not bad else b""
check("take a picture", png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", png[16:24]) == (1280, 720) and r["stats"]["brightness_p99"] > 0.2, r)
_, before, _ = c.tool("game_query", paths=["/engine/hash", "/sim/time"])
for _ in range(20): c.tool("game_look", width=320, height=180, ui=True)
_, r, _ = c.tool("game_query", paths=["/engine/hash", "/sim/time"])
check("looking changes nothing", before["rows"] == r["rows"], r)
start = time.time()
bad, r, _ = c.tool("game_process", action="restart", **({"build": False} if "--no-build" in sys.argv else {}))
check(f"rebuild and restart ({time.time() - start:.1f} s)", not bad and r["pid"] != first["pid"], r)
if "--no-build" not in sys.argv: check("a new build is running", r.get("new_build") != first["build_id"], r)
_, after, _ = c.tool("game_query", paths=["/engine/hash", "/sim/time"])
check("the state came back exactly", before["rows"] == after["rows"], (before, after))

# ---- mistakes and limits
bad, r, _ = c.tool("game_run", commands=[{"cmd": "ship.spwan", "args": {}}])
check("a misspelt command gets a suggestion", bad and r["error"]["did_you_mean"][0] == "ship.spawn", r)
bad, r, _ = c.tool("game_look", path="C:\\Windows\\x.png")
check("saving outside the project is refused", bad, r)
bad, r, _ = c.tool("game_look", path="../x.png")
check("also with ..", bad, r)
many = [{"cmd": "ship.spawn", "args": {"type": "tie_ln", "id": f"t_{i}"}} for i in range(500)]
c.tool("game_run", commands=many)
seen, cursor, biggest = 0, 0, 0
for _ in range(80):
    bad, r, whole = c.tool("game_query", paths=["/ships/*"], limit=1000, cursor=cursor)
    seen += len(r["rows"])
    biggest = max(biggest, len(whole["content"][0]["text"]))
    if "next_cursor" not in r: break
    cursor = r["next_cursor"]
check("502 ships arrive in pages under the size limit", seen == 502 and biggest <= 28_000, (seen, biggest))
bad, r, _ = c.tool("game_wait", until={"path": "/ships/red_1", "where": "pos_m.fwd_m > 650"}, ticks=600)
check("wait until something is true", not bad and r["done"] and 50 <= r["waited_ticks"] <= 60, r)
bad, r, _ = c.tool("game_events", types=["ship.*"], limit=5)
check("read events", not bad and len(r["events"]) == 5, r)
t = [c.tool("game_query", paths=["/sim/time"]) and time.perf_counter() for _ in range(51)]
check(f"a call takes {(t[-1] - t[0]) / 50 * 1000:.1f} ms", (t[-1] - t[0]) / 50 < 0.010)

_, status, _ = c.tool("game_process", action="status")
pid = next(g["pid"] for g in status["games"] if g["current"])
subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)
bad, r, _ = c.tool("game_query", paths=["/sim/time"])
check("a crashed game gives a clear error with its log", bad and "not running" in r["error"]["message"] and r["error"]["log"], r)
bad, r, _ = c.tool("game_process", action="start", mode="headless", paused=True)
check("the bridge is still up and starts another", not bad, r)
c.tool("game_run", commands=ships)
c.tool("game_wait", ticks=600)
_, r, _ = c.tool("game_query", paths=["/engine/hash"])
check("the same run without graphics ends in the same state", r["rows"][0] == before["rows"][0], (r, before))
bad, r, _ = c.tool("game_look")
check("headless says it has no graphics", bad and "graphics" in r["error"]["message"], r)
last = c.tool("game_process", action="status")[1]["games"]
c.p.stdin.close()
check("the bridge ends when Claude Code does", c.p.wait(20) == 0)
time.sleep(0.3)
check("and leaves no unseen game behind", not [g for g in last if g["started_here"] and f"ssg-{g['pid']}" in os.listdir("\\\\.\\pipe\\")])
print(f"{failures} failed")
sys.exit(1 if failures else 0)
