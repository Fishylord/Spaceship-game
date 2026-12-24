"""How long a picture takes in the hard places: python tools/bench.py [--size 2560x1440]. Writes runs/bench/<time>.json.

Runs without a window at 60 pictures a second and reads the card's own timers, so the numbers do not depend on the monitor.
"""
import json, math, os, statistics, sys, time

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "mcp"))
import server

size = sys.argv[sys.argv.index("--size") + 1] if "--size" in sys.argv else "2560x1440"
width, height = size.split("x")
LIMIT_MS = 1000 / 60


def run(cmd, **args):
    r = server.one(cmd, args)
    if not r.get("ok"): sys.exit(f"{cmd}: {r['error']['message']}")
    return r["result"]


def value(path):
    return run("query.get", paths=path)["rows"][0]["value"]


def at(right, up, fwd): return {"right_m": right, "up_m": up, "fwd_m": fwd}


def measure(name):
    time.sleep(0.6)
    rows, tick, cpu = [], [], []
    for _ in range(8):
        time.sleep(0.26)
        rows.append({k: v["last_ms"] for k, v in value("/render/stats/passes").items() if k != "total"})
        cpu.append(value("/render/stats/frame")["cpu"]["median_ms"])
    passes = {k: round(statistics.median(r.get(k, 0) for r in rows), 3) for k in rows[-1]}
    gpu = [sum(r.values()) for r in rows]
    out = {"gpu_ms": round(statistics.median(gpu), 2), "gpu_worst_ms": round(max(gpu), 2), "cpu_ms": round(statistics.median(cpu), 2), "passes": passes}
    out["ok"] = max(out["gpu_worst_ms"], out["cpu_ms"]) < LIMIT_MS
    print(f"  {name:28} card {out['gpu_ms']:6.2f} ms (worst {out['gpu_worst_ms']:.2f}), program {out['cpu_ms']:.2f} ms, ships pass {passes['ships']:.2f} ms")
    return out


keep = server.subprocess.Popen
server.subprocess.Popen = lambda a, **k: keep(a + ["--scene", "first_flight", "--width", width, "--height", height], **k)
server.games.start("offscreen", "dev")
server.subprocess.Popen = keep
try:
    report = {"size": size, "card": value("/render/device")["name"], "views": {}}
    print(f"{size} on {report['card']}")
    views = report["views"]
    time.sleep(1)
    views["first flight"] = measure("first flight")
    d = "/ships/destroyer"
    for name, offset in (("destroyer, whole", at(700, 500, -1300)), ("destroyer, over the deck", at(120, 190, -260)), ("destroyer, at the terraces", at(-60, 330, 150)), ("destroyer, engines", at(-500, 60, 700))):
        run("camera.set_view", anchor=d, offset=offset, look_at=d)
        views[name] = measure(name)
    run("camera.set_view", anchor="/ships/cruiser", offset=at(900, 300, -900), look_at="/ships/cruiser")
    views["cruiser, broadside"] = measure("cruiser, broadside")
    v = "/ships/venator_0"  # its 37 lamps, and the longest shadows inside the open flight deck
    run("ship.spawn", type="venator", id="venator_0", side="none", at=at(-4000, 1500, 4000))
    run("hangar.doors", ship=v, order="open")
    time.sleep(18)
    for name, offset, look in (("venator, whole", at(700, 450, 900), at(0, 0, 0)), ("venator, open flight deck", at(8, 70, 470), at(0, 5, 100)), ("venator, engines", at(300, 60, -800), at(0, 0, -400))):
        run("camera.set_view", anchor=v, offset=offset, look={"yaw_deg": math.degrees(math.atan2(look["right_m"] - offset["right_m"], look["fwd_m"] - offset["fwd_m"])), "pitch_deg": math.degrees(math.atan2(look["up_m"] - offset["up_m"], math.hypot(look["right_m"] - offset["right_m"], look["fwd_m"] - offset["fwd_m"])))})
        views[name] = measure(name)
        if "--pictures" in sys.argv: run("render.screenshot", width=1280, height=720, path=f"runs/bench/{name}.png")
    k = "/ships/victory_0"  # open hatches with 40 tubes and their lamps, then the bay with the hangar
    run("ship.spawn", type="vsd_victory_1", id="victory_0", side="none", at=at(4000, 1500, 4000))
    run("hangar.doors", ship=k, order="open")
    time.sleep(10)
    for name, offset, look in (("victory, open hatches", at(640, 40, 60), at(240, 0, -160)), ("victory, terraces", at(260, 200, 260), at(0, 70, -120)), ("victory, engines", at(300, 60, -760), at(0, 0, -400))):
        run("camera.set_view", anchor=k, offset=offset, look={"yaw_deg": math.degrees(math.atan2(look["right_m"] - offset["right_m"], look["fwd_m"] - offset["fwd_m"])), "pitch_deg": math.degrees(math.atan2(look["up_m"] - offset["up_m"], math.hypot(look["right_m"] - offset["right_m"], look["fwd_m"] - offset["fwd_m"])))})
        views[name] = measure(name)
        if "--pictures" in sys.argv: run("render.screenshot", width=1280, height=720, path=f"runs/bench/{name}.png")
    run("weapon.launch", ship=k, count=80)  # and the lines they leave
    time.sleep(16)
    run("camera.set_view", anchor=k, offset=at(0, 900, -1500), look={"yaw_deg": 0, "pitch_deg": -8})
    views["victory, 80 missiles"] = measure("victory, 80 missiles")
    ships = []
    for i in range(60):
        rebel = i % 2
        ships.append(f"/ships/b_{i}")
        run("ship.spawn", type="x_wing_t65b" if rebel else "tie_ln", id=f"b_{i}", side="rebel" if rebel else "empire", at=at((i % 10) * 45 - 200, 160 + (i // 10) * 30, 300 if rebel else 1100), face={"yaw_deg": 0 if rebel else 180})
    for i, s in enumerate(ships):
        run("helm.set_throttle", ship=s, value=0.3)
        run("helm.set_turn", ship=s, yaw=0.15 * (-1) ** (i // 2), pitch=0.04 * (-1) ** i)
        run("weapon.fire", ship=s, on=True)
    run("camera.set_view", position=at(0, 260, 100), look={"yaw_deg": 0, "pitch_deg": -4})
    views["60 fighters shooting"] = measure("60 fighters shooting")
    report["frame"] = value("/render/stats/frame")
    report["memory"] = value("/render/stats/memory")
finally:
    server.games.stop(server.games.current)
report["ok"] = all(v["ok"] for v in views.values())
folder = os.path.join(ROOT, "runs", "bench")
os.makedirs(folder, exist_ok=True)
with open(os.path.join(folder, time.strftime("%Y%m%d-%H%M%S") + ".json"), "w", encoding="utf-8") as f: json.dump(report, f, indent=2)
print("every view stays under", round(LIMIT_MS, 1), "ms" if report["ok"] else "ms: NO")
sys.exit(0 if report["ok"] else 1)
