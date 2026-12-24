"""How a ship does against others, and which of its zones it loses: python -X utf8 tools/ship/duels.py <ship> [--against a b ...]

    --against   the others; default: every ship of the class capital, and itself is left out
    --guns      without missiles and fighters
    --seeds 8   fights for each pair. One fight says nothing: with 8, a result of 5 to 3 is still a draw
    --seconds   longest fight in game time, default 600
    --again     no fights: reads the results of the last run

Uses the release build of the tests (tools/dev.ps1 -Preset release -Target tests), two pairs at a time: four pairs take a minute and a half.
The zones are the average over all fights, when the hull of the ship stood at 75, 50 and 25%. Torn off is what changes the look of a ship; a burnt out
part is black and dead, but there. If tower, bridge or the middle front are often torn off at 50%, raise them in the ship's zones.py.
"""
import argparse, json, os, re, subprocess, sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path[:0] = [os.path.join(ROOT, "tools"), os.path.join(ROOT, "tools", "mcp")]
import shipdata
from server import BUILD

read = lambda *p: json.load(open(os.path.join(ROOT, "data", "ships", *p), encoding="utf-8"))
p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument("ship"); p.add_argument("--against", nargs="*"); p.add_argument("--guns", action="store_true"); p.add_argument("--seeds", type=int, default=8); p.add_argument("--seconds", type=int, default=600); p.add_argument("--again", action="store_true")
a = p.parse_args()
others = a.against or [s for s in sorted(os.listdir(os.path.join(ROOT, "data", "ships"))) if s != a.ship and read(s, "ship.json").get("class") == "capital"]
way, tests = "guns only" if a.guns else "all", os.path.join(BUILD, "release", "bin", "tests.exe")
if not a.again and not os.path.exists(tests): sys.exit("no release tests: run tools/dev.ps1 -Preset release -Target tests")


def pair(other):
    env = {**os.environ, "DUEL": way, "DUEL_PAIR": f"{a.ship} {other}", "DUEL_SEEDS": str(a.seeds), "DUEL_S": str(a.seconds), "DUEL_ZONES": "1"}
    done = subprocess.run([tests, "-ns", "-tc=duels between*"], cwd=ROOT, env=env, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if done.returncode: sys.exit(f"{other}: the test failed\n{done.stdout[-1500:]}")
    if done.stdout.count(f"{way}: {a.ship} against {other}:") != a.seeds: sys.exit(f"{other}: not every fight ran. Are the release tests older than the ship?\n{done.stdout[-1500:]}")
    return other, done.stdout


zones = {z["id"]: z for z in shipdata.expand_zones(read(a.ship, "layout.json"))}
lost = {m: [] for m in ("75", "50", "25")}
log = os.path.join(ROOT, "runs", "logs", f"duels_{a.ship}.txt"); os.makedirs(os.path.dirname(log), exist_ok=True)
if not a.again:
    with ThreadPoolExecutor(2) as crew, open(log, "w", encoding="utf-8") as f:
        for other, text in crew.map(pair, others): f.write(text); print(other, "done", flush=True)
if not os.path.exists(log): sys.exit("there is no last run")
won, times = defaultdict(lambda: defaultdict(int)), defaultdict(list)
for line in open(log, encoding="utf-8"):
    m = re.match(r"([\w ]+): \S+ against (\S+): (nobody|a|b)(?: won after (\d+))?", line)
    if m: won[m[1], m[2]][m[3]] += 1; times[m[1], m[2]] += [int(m[4])] if m[4] else []
    if line.startswith(f"ZONES {a.ship} "):
        hull, at_s = line.split()[2:4]; lost[hull].append((int(at_s), dict(q.split("=") for q in line.split(":", 1)[1].split())))
for (kind, other), w in won.items():
    t = times[kind, other]; print(f"{kind}, against {other}: won {w['a']}, lost {w['b']}, undecided {w['nobody']}" + (f"; a fight took {sum(t) / len(t):.0f} s" if t else ""))
sides = defaultdict(int)
for z in zones.values(): sides[z["base"]] += 1
for hull, fights in lost.items():
    if not fights: continue
    n, gone, off = len(fights), defaultdict(float), defaultdict(float)
    for _, left in fights:
        for z, v in left.items():
            base = zones[z]["base"]; part = 100 / n / sides[base]
            if v == "off": off[base] += part
            if v == "off" or float(v) == 0: gone[base] += part
    count = lambda what: sum(v * sides[z] for z, v in what.items()) / 100
    print(f"hull at {hull}% ({n} fights, after {sum(t for t, _ in fights) / n:.0f} s): {count(off):.1f} of {len(zones)} zones torn off, {count(gone) - count(off):.1f} burnt out but still in place")
    print("  torn off, in % of fights:", ", ".join(f"{z} {v:.0f}" for z, v in sorted(off.items(), key=lambda q: -q[1])[:12]))
    print("  torn off or burnt out:   ", ", ".join(f"{z} {v:.0f}" for z, v in sorted(gone.items(), key=lambda q: -q[1])[:12]))
print("every line of the fights:", os.path.relpath(log, ROOT))
