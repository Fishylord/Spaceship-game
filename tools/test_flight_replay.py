"""Flies the starting scene in the real game with random keys and mouse, then replays the flight with 1 and 12 workers.
All three must end in exactly the same state. Usage: python tools/test_flight_replay.py [--minutes 5]"""
import json, os, random, re, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "mcp"))
import server

minutes = float(sys.argv[sys.argv.index("--minutes") + 1]) if "--minutes" in sys.argv else 1
name = "flight_test"


def run(cmd, **args):
    r = server.one(cmd, args)
    if not r["ok"]: raise SystemExit(f"FAIL {cmd}: {json.dumps(r['error'])}")
    return r["result"]


keep = server.subprocess.Popen
server.subprocess.Popen = lambda args, **k: keep(args + ["--scene", "first_flight"], **k)
server.games.start("offscreen", "dev")
server.subprocess.Popen = keep
game, dice, inputs, end = server.games.current, random.Random(5), 0, minutes * 3600
try:
    run("sim.set_speed", factor=16)
    broken, repaired = ["engine_s_d", "engine_p_v"], False
    while (tick := run("query.get", paths="/sim/time")["rows"][0]["value"]["tick"]) < end:
        key = dice.choice([*("key:" + k for k in "lshift lshift lctrl w s a d q e b z x v left right k g".split()), "mouse:left", "mouse:left", "mouse:left"])
        run("input.inject", input=key, ticks=dice.randint(5, 240))
        run("input.inject", input="mouse:move", value=dice.randint(-900, 900), y=dice.randint(-500, 500), ticks=dice.randint(10, 200))
        inputs += 2
        if tick > end * 0.4 and broken: run("damage.set_component", ship="/ships/red_1", component=broken.pop(), health_frac=0)
        if tick > end * 0.8 and not repaired: repaired = True; run("damage.set_component", ship="/ships/red_1", component="all", health_frac=1)
        time.sleep(0.03)
    saved = run("sim.save_replay", name=name)
finally: server.games.stop(game)

headless = os.path.join(server.BUILD, "dev", "bin", "headless.exe")
runs = [subprocess.Popen([headless, "--replay", saved["file"], "--workers", str(n)], cwd=ROOT, stdout=subprocess.PIPE, text=True, encoding="utf-8") for n in (1, 12)]
answers = [(r.communicate(timeout=100)[0], r.returncode) for r in runs]
good = all(code == 0 for _, code in answers)
print(("ok   " if good else "FAIL ") + f"{saved['seconds']:.0f} s of flight, {saved['commands']} commands and {inputs} inputs replay exactly with 1 and 12 workers")
if not good: print(*[a for a, _ in answers], sep="\n")
sys.exit(not good)
