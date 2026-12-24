"""Starts a new great ship: python -X utf8 tools/ship/start.py <id> "<Name>" <length> <width> <height>      metres, for example 1100 420 260

Writes data/ships/<id>/ with a zones.py, a model.py and a views.json that work together, then runs zones.py. The ship is a plain wedge with three
engines, a tower and four borrowed turrets, but it builds, flies, fights and breaks apart. Replace it piece by piece, and it stays that way.
"""
import os, re, subprocess, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

ZONES = '''"""Zones, doors, turret kinds, engines and lamps of the @NAME: writes layout.json and ship.json. Edit this, not those two.

    python -X utf8 data/ships/@ID/zones.py

Places are (right, up, fwd) in metres. The number after the three ranges is the structure wanted, in thousands. Everything here is a first guess to be
replaced; data/ships/vsd_victory_1/zones.py shows a finished one with doors, tubes, hangars and magazines."""
import os, sys
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "tools", "ship"))
from zonekit import Zones, at, faces, lamp, write

L, W, H = @L, @W, @H                        # length, width, height
HULL = @HULL                                # what the ship can lose before it is lost
BOW, STERN, TOP, KEEL = L / 2, -L / 2, H * .2, -H * .3        # the hull; the tower stands on it
BELL = H * .13                              # how wide an engine is
MASS_T, ACCEL, ENGINES = @MASS, 6.5, 3
M = True                                    # a zone on both sides: _s and _p

zones = Zones(); z = zones.add
z("bow", (-W * .1, W * .1), (KEEL, TOP), (L * .3, BOW), 20, "Sensors", armour=1.2, reinforced=faces("fwd"))
z("fore_core", (-W * .17, W * .17), (KEEL, TOP), (L * .05, L * .3), 60, "Gun crews, stores", reinforced=faces("up"))
z("fore_side", (W * .1, W * .4), (KEEL, TOP), (L * .05, L * .3), 10, "Quarters", M)
z("mid_core_upper", (-W * .2, W * .2), (0, TOP), (-L * .25, L * .05), 70, "Weapons reactor", armour=1.1)
z("mid_core_lower", (-W * .2, W * .2), (KEEL, 0), (-L * .25, L * .05), 60, "Main reactor", armour=1.1)
z("mid_side", (W * .2, W * .5), (KEEL, TOP), (-L * .25, L * .05), 12, "Stores", M)
z("stern_core", (-W * .2, W * .2), (KEEL, TOP), (STERN + BELL, -L * .25), 50, "Hyperdrive, fuel")
z("stern_side", (W * .2, W * .5), (KEEL, TOP), (STERN + BELL, -L * .25), 12, "Tanks", M)
z("tower", (-W * .06, W * .06), (TOP, H * .5), (-L * .32, -L * .2), 40, "Lifts, quarters", armour=1.1)
z("bridge", (-W * .13, W * .13), (H * .5, H * .7), (-L * .33, -L * .19), 35, "Command bridge", reinforced=faces("fwd", armour=1.4, damage=.5))
z("engine_centre", (-BELL * 1.2, BELL * 1.2), (KEEL, TOP), (STERN, STERN + BELL), 15, "Main engine", armour=.7)
z("engine_outer", (BELL * 1.2, BELL * 4), (KEEL, TOP), (STERN, STERN + BELL), 12, "Main engine", M, armour=.7)

layout = dict(id="@ID", name="@NAME",       # add page="docs/05-content/ships/<setting>/<ship>.md" once the page exists
    dimensions=dict(length_m=L, width_m=W, height_m=H), hull_structure=HULL, armour_mm=400, material="durasteel",
    shield=dict(facings=6, strength=round(HULL * .33, -3), recharge_per_s=round(HULL / 450), delay_s=10, per_m2=2.4, without_projectors=.4, sides=dict(fore=1.15, aft=.8)),
    parts=dict(engine_hp=14000, gun_hp=1300),
    modules=[dict(id="main_reactor", name="Main reactor", kind="reactor", zone="mid_core_lower", hp=30000, explodes=.3, blast_radius_m=200),
             dict(id="bridge", name="Command bridge", kind="bridge", zone="bridge", hp=6500)],
    zones=zones.balance(HULL),
    turrets=dict(medium=dict(name="Medium twin turbolaser", hp=1600, weapon="victory_twin", turn_dps=40, turn_dps2=70, raise_dps=32, lowest_deg=-5, highest_deg=82)))

ship = {"format_version": 1, "id": "@ID", "class": "capital", "name": "@NAME", "layout": "layout.json",
    "provenance": [dict(paths=["**"], kind="estimate")], "mass": dict(total_kg=MASS_T * 1000, inertia="from_zones"),
    "handling": dict(speed_limit_mps=110, pitch_dps=2.5, yaw_dps=3.3, roll_dps=3, time_to_turn_s=12, spool_s=3, velocity_gain=.2, accel_mps2=dict(fwd=ACCEL, rev=1.8, side=1.6, up=1.6, down=1.6), bank="flat",
        bank_strength=0, turn_build_s=7, thruster_turn_share=.1), "torquers": dict(share_frac=.1),
    "templates": dict(main={"class": "capital_engine", "max_thrust_kn": round(MASS_T * ACCEL / ENGINES), "reverse_frac": .36, "gimbal_deg": 3, "gimbal_dps": 3, "nozzle_radius_m": round(BELL * .9, 1), "glow": "#8cc8ff"},
        rcs={"class": "capital_rcs", "max_thrust_kn": "auto", "nozzles": ["up", "down", "right", "left"]}),
    "engines": [dict(id="main_centre", use="main", at=at(0, H * -.05, STERN + 1)), dict(id="main_outer", use="main", at=at(BELL * 2.5, H * -.05, STERN + 1), mirror=["right"])],
    "thrusters": [dict(id="rcs_bow", use="rcs", at=at(W * .05, 0, L * .4), mirror=["right"]), dict(id="rcs_stern", use="rcs", at=at(W * .35, 0, -L * .4), mirror=["right"])],
    "lamps": [lamp(0, H * .6, -L * .19 + 8, "#b4d0ff", 40, 3, .6, "bridge")]}

sys.exit(not write(HERE, layout, ship))
'''

MODEL = '''"""@NAME, @L m. Built by tools/models.ps1. So far a plain wedge that shows how the parts fit together: replace it, function by function."""
import numpy as np
from shape import *
from kit import *
import turrets

L, W, H = @L, @W, @H                        # as in zones.py
BOW, STERN, TOP, KEEL, BELL = L / 2, -L / 2, H * .2, -H * .3, H * .13
HULL, PALE, GREY, DARK, STEEL = rgb("#abaeaf"), rgb("#bcbebd"), rgb("#8b8f91"), rgb("#363a3d"), rgb("#73787c")
rng = np.random.default_rng(1)              # one source of chance, so that every build gives the same ship

WIDEST = -L * .22                           # from here to the stern the hull keeps its width
full = lambda f: float(.1 + .9 * np.clip((BOW - f) / (BOW - WIDEST), 0, 1))     # how much of its full size the hull has at f
half = lambda f: W * .5 * full(f)                                               # half width of the hull at f
top = lambda x, f: full(f) * TOP * (1 - .8 * abs(x) / half(f))                  # height of the upper hull: ask this wherever something stands on it


def section(f):
    """Width and height shrink together: the corners of every face then lie in one plane. A twisted face swallows its own plates."""
    w, k = half(f), full(f); return [(x * w, y * k) for x, y in ((-.2, KEEL), (.2, KEEL), (1, -H * .03), (1, TOP * .2), (.2, TOP * .84), (-.2, TOP * .84), (-1, TOP * .2), (-1, -H * .03))]


def hull(p, skin):
    places = [STERN + BELL, WIDEST, L * .05, L * .3, BOW]
    loft(p, rng, skin, [(f, section(f)) for f in places], HULL, 40, 11, lift=.3, gap=.2)


def tower(p, skin):
    k = dict(lift=.2, gap=.15)
    loft(p, rng, skin, [(TOP * .8, [(-W * .055, -L * .315), (W * .055, -L * .315), (W * .055, -L * .205), (-W * .055, -L * .205)]), (H * .5, [(-W * .04, -L * .31), (W * .04, -L * .31), (W * .04, -L * .22), (-W * .04, -L * .22)])], GREY, 18, 6, axis=1, **k)
    loft(p, rng, skin, [(f, ring8(-W * .125, W * .125, H * .5, H * .7, H * .03)) for f in (-L * .325, -L * .195)], HULL, 18, 6, windows=60, lamp=.5, **k)


def stern(p, skin):
    for x in (-BELL * 2.5, 0, BELL * 2.5):
        nozzle(p, (x, -H * .05, STERN + BELL), BELL * .9, BELL, PALE, DARK, hot="#8cc8ff")
        skin.hull([[(x + BELL * np.cos(a), -H * .05 + BELL * np.sin(a), f) for a in np.arange(10) * np.pi / 5] for f in (STERN, STERN + BELL)])


def build():
    ship, skin = Part(), Skin()
    for part in (hull, tower, stern): part(ship, skin)
    guns = []                               # (kind, place, straight up from the ground there, heading)
    for f, share in ((L * .16, .45), (-L * .08, .55)):
        for s in (1, -1):
            x = s * share * half(f); n = unit((s * full(f) * TOP * .8 / half(f), 1, 0)); guns.append(("medium", np.array([x, top(x, f), f]) + n * .4, n, s * 60))
    finish("@ID", {"hull": ship, "medium": turrets.victory_twin()}, skin, guns)       # borrowed from the Victory: make your own in tools/blender/turrets.py
'''


def main():
    if len(sys.argv) != 6: sys.exit(__doc__)
    id, name = sys.argv[1:3]; long, wide, tall = map(float, sys.argv[3:])
    if not re.fullmatch(r"[a-z][a-z0-9_]*", id): sys.exit("the id takes small letters, digits and underscores")
    folder = os.path.join(ROOT, "data", "ships", id)
    if os.path.exists(folder): sys.exit(f"data/ships/{id} is there already")
    put = {"@ID": id, "@NAME": name, "@L": f"{long:g}", "@W": f"{wide:g}", "@HULL": str(round(600 * long, -4)).split(".")[0], "@H": f"{tall:g}", "@MASS": str(round(14000 * long))}
    os.makedirs(folder)
    for file, text in (("zones.py", ZONES), ("model.py", MODEL), ("views.json", "{\n}\n")):
        for a, b in put.items(): text = text.replace(a, b)
        with open(os.path.join(folder, file), "w", encoding="utf-8", newline="\n") as f: f.write(text)
    if subprocess.run([sys.executable, "-X", "utf8", os.path.join(folder, "zones.py")]).returncode: sys.exit("the zones have faults, see above")
    print(f"next: tools/models.ps1 {id}, then tools/ship/pictures.py {id}")


if __name__ == "__main__": main()
