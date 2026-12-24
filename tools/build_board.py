"""Build the progress board, board/index.html, from the design documents and the ship layouts.

Run by `python tools/check_docs.py --write`, or on its own. Standard library only.
The page is tools/board_template.html with the data put inside, so the one file works on its own.
board/data.js holds the same data: a board left open in a browser reads it to stay up to date.
"""

import json
import re
import time
from pathlib import Path

import shipdata

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs"
TEMPLATE = ROOT / "tools" / "board_template.html"
PAGE = ROOT / "board" / "index.html"
DATA = ROOT / "board" / "data.js"

AREAS = [("01-engine", "Engine"), ("02-simulation", "Ship simulation"), ("03-world", "Space and planets"),
         ("04-control", "Control and AI"), ("05-content", "Ships and art")]
CATEGORIES = {
    "01-engine/core": "Core", "01-engine/ai-access": "Claude access", "01-engine/rendering": "Graphics",
    "01-engine/rendering/geometry": "Graphics: hulls", "01-engine/rendering/lighting": "Graphics: light",
    "01-engine/rendering/effects": "Graphics: effects", "01-engine": "Sound",
    "02-simulation/flight": "Flight", "02-simulation/ship-systems": "Ship systems", "02-simulation/weapons": "Weapons",
    "02-simulation/weapons/turrets": "Weapons: turrets", "02-simulation/defence-damage": "Damage",
    "02-simulation/defence-damage/shields": "Damage: shields", "03-world/space": "Space", "03-world/planets": "Planets",
    "04-control": "Taking over and time", "04-control/piloting": "Flying by hand", "04-control/fleet": "Fleet command",
    "04-control/ai": "AI pilots and captains", "04-control/ui": "Screens",
    "05-content/ships/star-wars": "Star Wars ships", "05-content/ships/warhammer-40k": "Warhammer 40k ships",
    "05-content": "Ship files", "05-content/new-ship": "Building a new ship", "05-content/asset-pipeline": "Model and texture making",
}
STEP = re.compile(r"^\s*\d+\.\s*(?:\[([xX~])\]\s*)?M(\d+):\s*(.+)$")
LINK = re.compile(r"\[([^\]]*)\]\([^)]*\)")


def plain(text):
    text = LINK.sub(r"\1", text)
    return re.sub(r"[*`]", "", text).strip()


def section(body, name):
    match = re.search(rf"^## {re.escape(name)}\n(.*?)(?=^## |\Z)", body, re.S | re.M)
    return match.group(1).strip() if match else ""


def rows(text):
    lines = [l for l in text.splitlines() if l.startswith("|") and not re.match(r"^\|[\s:|-]+\|$", l)]
    return [[c.strip() for c in re.split(r"(?<!\\)\|", l.strip().strip("|"))] for l in lines[1:]]


def pictures(stem):
    """docs/images/<document>/<date> <caption>.png, newest first."""
    found = []
    for path in sorted((DOCS / "images" / stem).glob("*"), reverse=True):
        if path.suffix.lower() in (".png", ".jpg", ".jpeg", ".webp"):
            match = re.match(r"(\d{4}-\d{2}-\d{2})[ _-]+(.*)", path.stem)
            date, caption = match.groups() if match else ("", path.stem)
            found.append({"src": path.relative_to(ROOT).as_posix(), "date": date, "caption": caption})
    return found


def kind(name):
    name = name.lower()
    if re.search(r"engine|drive nozzle|thruster|rcs|jet|plasma drive", name) and "reactor" not in name:
        return "engine"
    if re.search(r"reactor|shield|deflector|hyperdrive|warp|power core|solar", name):
        return "power"
    if re.search(r"laser|cannon|turret|lance|launcher|torpedo|missile|defence|blaster|tubes?\b", name):
        return "weapon"
    return "crew"


def ship_data(ship):
    zones = [{"id": z["id"], "box": z["box"], "holds": z["holds"], "hp": round(z["structure"])} for z in ship["zones"]]
    index = {z["id"]: n for n, z in enumerate(ship["zones"])}
    parts = []
    for name, *point in ship["parts"]:
        zone = shipdata.zone_at(ship["zones"], point)
        parts.append([name, kind(name), *[round(p, 2) for p in point], index[zone["id"]] if zone else -1])
    return {"zones": zones, "parts": parts, "joints": len(ship["joints"]), "outline": ship["layout"]["outline"],
            "size": ship["layout"]["dimensions"]}


def card(path, ships):
    text = path.read_text(encoding="utf-8")
    header = dict(l.split(":", 1) for l in re.match(r"---\n(.*?)\n---", text, re.S).group(1).splitlines() if ":" in l)
    folder = path.parent.relative_to(DOCS).as_posix()
    steps = []
    for line in section(text, "Build steps").splitlines():
        match = STEP.match(line)
        if match:
            mark, number, what = match.groups()
            what = plain(what)
            steps.append({"m": int(number), "s": {"x": "done", "~": "doing"}.get((mark or "").lower(), "todo"),
                          "t": what[:1].upper() + what[1:]})
    screens = [c for c in re.findall(r"^```text\n(.*?)^```", text, re.S | re.M) if c.startswith("+--")]
    result = {
        "id": path.stem, "title": header["title"].strip(), "area": folder.split("/")[0], "cat": CATEGORIES.get(folder, folder),
        "doc": path.relative_to(ROOT).as_posix(), "summary": plain(" ".join(section(text, "Summary").split())), "steps": steps,
        "tests": [[plain(r[0]), plain(r[-1])] for r in rows(section(text, "Tests")) if len(r) > 1],
        "commands": [[plain(r[0]), plain(r[-1])] for r in rows(section(text, "Commands")) if len(r) > 1 and "." in r[0]],
        "pics": pictures(path.stem), "screen": screens[0].rstrip() if screens else "",
    }
    if path in ships:
        result["ship"] = ship_data(ships[path])
    return result


def milestone(path):
    text = path.read_text(encoding="utf-8")
    number, name = re.search(r"^# M(\d+): (.+)$", text, re.M).groups()
    goal = plain(section(text, "Goal").split("\n\n")[0])
    exit_test = section(text, "Exit test")
    tests = [plain(l[2:]) for l in exit_test.splitlines() if l.startswith("- ")] or [plain(" ".join(exit_test.split()))]
    return {"n": int(number), "name": name, "goal": goal, "tests": tests, "doc": path.relative_to(ROOT).as_posix()}


def build():
    ships = {s["page"]: s for s in shipdata.load_all()}
    paths = [p for a, _ in AREAS for p in sorted((DOCS / a).rglob("*.md"))
             if p.name not in ("README.md", "command-catalogue.md")]
    order = list(CATEGORIES.values())
    cards = sorted((card(p, ships) for p in paths), key=lambda c: (c["area"], order.index(c["cat"])))
    data = {"areas": [{"id": a, "name": n} for a, n in AREAS], "cards": cards,
            "milestones": sorted((milestone(p) for p in (DOCS / "06-roadmap").glob("m*.md")), key=lambda m: m["n"])}
    body = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
    script = DATA.read_text(encoding="utf-8") if DATA.exists() else ""
    if body not in script:  # keep the old stamp when nothing changed, so an open board does not redraw
        script = f"window.BOARD={body};window.BOARD_STAMP=\"{time.strftime('%d %b %Y, %H:%M:%S')}\";\n"
    PAGE.parent.mkdir(exist_ok=True)
    DATA.write_text(script, encoding="utf-8", newline="\n")
    page = TEMPLATE.read_text(encoding="utf-8").replace("/*BOARD_DATA*/", script)
    PAGE.write_text(page, encoding="utf-8", newline="\n")
    return data


if __name__ == "__main__":
    built = build()
    print(f"{len(built['cards'])} cards, {sum(len(c['steps']) for c in built['cards'])} steps -> {PAGE.relative_to(ROOT)}")
