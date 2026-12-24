"""Pictures of one ship from many sides, to hold beside the reference pictures: python -X utf8 tools/ship/pictures.py <ship> [view ...]

    --tag NAME          put in the file names, so that rounds can be compared (default: now)
    --doors open|shut   hangar doors and hatches; default: as the ship keeps them
    --flip, --turn      rolls the ship on its back, or turns it round, so that the sun lights the belly or the bow
    --parts             the ship viewer instead: model, components, solid shape, pulled apart
    --salvo WHERE       fires every missile at a Star Destroyer 9 km off: ahead, side or astern
    --list              names the views

Views that every ship has are worked out from its size. More belong in data/ships/<ship>/views.json: {"name": [[eye], [target], fov_deg]}, with
places as (right, up, fwd) in metres. Give each reference picture one, from the same place and with the same angle of view.
Runs the dev build without a window. Writes runs/screenshots/<ship>/<tag>_<view>.png and sheets of four, sheet_<tag>_<first view>.png.
"""
import argparse, json, math, os, subprocess, sys, time

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path[:0] = [os.path.join(ROOT, "tools", "mcp"), os.path.join(ROOT, "tools")]
import server, shipdata

HOME = (20000, 3000, 0)
at = lambda q: dict(zip(("right_m", "up_m", "fwd_m"), map(float, q)))


def run(cmd, **args):
    r = server.one(cmd, args)
    if not r.get("ok"): raise SystemExit(f"{cmd}: {json.dumps(r.get('error', r))[:600]}")
    return r["result"]


def views_of(ship):
    folder = os.path.join(ROOT, "data", "ships", ship)
    if not os.path.exists(folder): raise SystemExit(f"no folder data/ships/{ship}")
    with open(os.path.join(folder, "layout.json"), encoding="utf-8") as f: boxes = [z["box"] for z in shipdata.expand_zones(json.load(f))]
    low, high = [min(b[a][0] for b in boxes) for a in range(3)], [max(b[a][1] for b in boxes) for a in range(3)]
    W, H, L = [h - l for l, h in zip(low, high)]; c = [(l + h) / 2 for l, h in zip(low, high)]
    far = lambda tall, wide, fov: 1.12 * max(tall, wide * 9 / 16) / 2 / math.tan(math.radians(fov / 2))  # so that it fills the picture
    rel = lambda x, y, z: [c[0] + x * L, c[1] + y * L, c[2] + z * L]
    out = {"side": [[c[0] + W / 2 + far(H, L, 6), c[1], c[2]], c, 6], "front": [[c[0], c[1], high[2] + far(H, W, 6)], c, 6], "stern": [[c[0], c[1], low[2] - far(H, W, 6)], c, 6],
           "top": [[c[0], high[1] + far(L, W, 12), c[2] - .1], c, 12], "bottom": [[c[0], low[1] - far(L, W, 12), c[2] - .1], c, 12],
           "hero": [rel(.5, .2, .95), rel(0, 0, .02), 32], "heroaft": [rel(.5, .28, -.95), rel(0, 0, -.1), 32], "above": [rel(-.68, .6, .92), c, 30], "belly": [rel(.45, -.55, .8), c, 32],
           "bow": [rel(.12, .08, .72), rel(0, 0, .4), 48], "engines": [rel(.22, .06, -.78), rel(0, 0, -.42), 52], "flank": [rel(.62, .08, .12), rel(0, 0, 0), 50]}
    own = os.path.join(folder, "views.json")
    if os.path.exists(own):
        with open(own, encoding="utf-8") as f: out.update(json.load(f))
    return out


class Shots:
    def __init__(self, ship, tag): self.folder, self.tag, self.names = f"runs/screenshots/{ship}", tag, []; os.makedirs(os.path.join(ROOT, self.folder), exist_ok=True)

    def look(self, eye, target, fov, **where):
        d = [b - a for a, b in zip(eye, target)]
        run("camera.set_view", look={"pitch_deg": math.degrees(math.atan2(d[1], math.hypot(d[0], d[2]))), "yaw_deg": math.degrees(math.atan2(d[0], d[2]))}, fov_deg=max(5, fov), **where)

    def take(self, name, wait=.45):
        time.sleep(wait); run("render.screenshot", width=1600, height=900, path=f"{self.folder}/{self.tag}_{name}.png"); time.sleep(.2); self.names.append(name)

    def sheets(self):
        for i in range(0, len(self.names), 4):
            out = f"{self.folder}/sheet_{self.tag}_{self.names[i]}.png"
            subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", os.path.join(ROOT, "tools", "ship", "sheet.ps1"), "-Out", out,
                            "-Pictures", "|".join(f"{self.folder}/{self.tag}_{n}.png" for n in self.names[i:i + 4])], cwd=ROOT, check=True)
            print(out, " ".join(self.names[i:i + 4]))


def outside(a, shots, views):
    run("ship.spawn", type=a.ship, id="v", side="a", stance="none", at=at(HOME), face={"roll_deg": 180 if a.flip else 0, "yaw_deg": 180 if a.turn else 0}); time.sleep(1.5)
    if a.doors: run("hangar.doors", ship="/ships/v", order=a.doors)
    run("sim.step", ticks=600); time.sleep(1.2)  # doors and hatches take a few seconds
    for name in a.views or views:
        eye, target, fov = views[name]
        if a.flip: eye, target = [(-q[0], -q[1], q[2]) for q in (eye, target)]
        if a.turn: eye, target = [(-q[0], q[1], -q[2]) for q in (eye, target)]
        shots.look(eye, target, fov, anchor="/ships/v", offset=at(eye)); shots.take(name + ("_flip" if a.flip else "") + ("_turn" if a.turn else ""))


def parts(a, shots):
    run("viewer.open", ship=a.ship); time.sleep(1.5); shots.take("model")
    run("viewer.set_mode", mode="components"); shots.take("components", 1.2)
    run("viewer.set_mode", mode="solid"); shots.take("solid", 1.2)
    run("viewer.pull_apart", share=.6); shots.take("apart", 1.5); run("viewer.close")


def salvo(a, shots):
    place, turned = {"ahead": ((0, 0, 9000), 180), "side": ((9000, 0, 0), 270), "astern": ((0, 0, -9000), 0)}[a.salvo]
    run("ship.spawn", type=a.ship, id="v", side="a", stance="none", at=at(HOME))
    run("ship.spawn", type="isd_imperial_1", id="t", side="b", stance="none", at=at([p + q for p, q in zip(HOME, place)]), face={"yaw_deg": turned})
    run("weapon.set_target", ship="/ships/v", target="/ships/t"); run("sim.step", ticks=300); run("weapon.launch", ship="/ships/v", count=100)
    s = 2000; way = [p / 9000 for p in place]
    eye = [HOME[0] - way[0] * s - s * .7 * way[2], HOME[1] + s * .8, HOME[2] - way[2] * s + s * .7 * way[0]]
    shots.look(eye, [h + w * 2500 for h, w in zip(HOME, way)], 62, position=at(eye)); time.sleep(1.5)  # the camera glides to its place
    for k, ticks in enumerate((300, 400, 500, 500)): run("sim.step", ticks=ticks); shots.take(f"{a.salvo}{k + 1}", .8)
    print("  missiles after 28 s:", json.dumps(run("query.get", paths="/ships/v/weapons")["rows"][0]["value"])[:500])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("ship"); p.add_argument("views", nargs="*"); p.add_argument("--tag", default="now"); p.add_argument("--doors", choices=("open", "shut")); p.add_argument("--flip", action="store_true")
    p.add_argument("--turn", action="store_true"); p.add_argument("--parts", action="store_true"); p.add_argument("--salvo", choices=("ahead", "side", "astern")); p.add_argument("--list", action="store_true")
    a = p.parse_args(); views = views_of(a.ship)
    if a.list: return print("\n".join(f"{n:12} {v}" for n, v in views.items()))
    unknown = [v for v in a.views if v not in views]
    if unknown: raise SystemExit(f"no view {', '.join(unknown)}; there are: {' '.join(views)}")
    shots = Shots(a.ship, a.tag)
    server.games.start("offscreen", "dev")
    try:
        run("sim.pause"); run("battle.clear")
        parts(a, shots) if a.parts else salvo(a, shots) if a.salvo else outside(a, shots, views)
    finally: server.games.stop(server.games.current)  # only the game started here
    shots.sheets()


if __name__ == "__main__": main()
