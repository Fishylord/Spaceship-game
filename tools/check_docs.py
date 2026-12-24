"""Check the design documents and ship zones; build the command catalogue, task lists, zone tables and board data.

    python tools/check_docs.py            report problems, exit 1 if there are errors
    python tools/check_docs.py --write    also write docs/01-engine/ai-access/command-catalogue.md
                                          the task lists in docs/06-roadmap/m*.md, the zone tables in
                                          the ship pages, and the progress board, board/index.html

Uses only the Python standard library.
"""

import json
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_board  # noqa: E402
import shipdata  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs"
CATALOGUE = DOCS / "01-engine" / "ai-access" / "command-catalogue.md"

REQUIRED = [
    "Summary", "Design", "Parameters", "Data", "Commands",
    "Queries and events", "Performance", "Tests", "Build steps", "Sources",
]
REQUIRED_SHIP = ["Summary", "Reference facts", "Layout", "Zones", "Shape recipe",
                 "Combat character", "Build steps", "Sources"]

# Domain -> path prefixes (relative to docs/) allowed to define its commands.
OWNERS = {
    "battle": ["04-control/ui"],
    "command": ["04-control/ui"],
    "scene": ["04-control/ui"],
    "pilot": ["04-control/ai"],
    "sim": ["04-control/time-control"],
    "control": ["04-control/taking-and-releasing-control"],
    "helm": ["02-simulation/flight"],
    "ship": ["02-simulation/ship-systems", "02-simulation/flight"],
    "power": ["02-simulation/ship-systems"],
    "heat": ["02-simulation/ship-systems"],
    "sensor": ["02-simulation/ship-systems"],
    "weapon": ["02-simulation/weapons"],
    "shield": ["02-simulation/defence-damage"],
    "damage": ["02-simulation/defence-damage"],
    "world": ["03-world"],
    "fleet": ["04-control/fleet", "04-control/ai"],
    "group": ["04-control/fleet"],
    "formation": ["04-control/fleet"],
    "order": ["04-control/fleet"],
    "plan": ["04-control/fleet"],
    "squadron": ["04-control/fleet"],
    "hangar": ["02-simulation/ship-systems", "04-control/fleet"],
    "ai": ["04-control/ai"],
    "camera": ["04-control"],
    "ui": ["04-control"],
    "viewer": ["04-control"],
    "input": ["04-control"],
    "render": ["01-engine"],
    "audio": ["01-engine/audio"],
    "asset": ["01-engine", "05-content"],
    "data": ["01-engine", "05-content"],
    "test": ["01-engine"],
    "perf": ["01-engine"],
    "cmd": ["01-engine/ai-access"],
    "query": ["01-engine/ai-access"],
    "event": ["01-engine/ai-access"],
    "script": ["01-engine/core"],
}

LINK = re.compile(r"(?<!!)\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")
FENCE = re.compile(r"^```(\w*)[^\n]*\n(.*?)^```", re.M | re.S)
STEP = re.compile(r"^\s*\d+\.\s*(?:\[([xX~])\]\s*)?M(\d+):\s*(.+)$")
MARKS = ("<!-- steps:start -->", "<!-- steps:end -->")
MOJIBAKE = re.compile("[\u00c2\u00c3\u00e2][\u0080-\u00bf\u2000-\u2122\u0152-\u0192\u02c6\u02dc]")
COMMAND = re.compile(r"`([a-z][a-z0-9_]*\.[a-z][a-z0-9_]*)`")


def rel(path):
    return path.relative_to(DOCS).as_posix()


def slug(heading):
    text = re.sub(r"[`*_]", "", heading.strip().lower())
    text = re.sub(r"[^\w\s-]", "", text)
    return re.sub(r"\s", "-", text)


def split_header(text):
    match = re.match(r"^---\n(.*?)\n---\n", text, re.S)
    if not match:
        return None, text
    header = {}
    for line in match.group(1).splitlines():
        if ":" in line:
            key, value = line.split(":", 1)
            header[key.strip()] = value.strip()
    return header, text[match.end():]


def without_code(text):
    return FENCE.sub("", text)


def sections(body):
    parts = re.split(r"^##\s+(.+?)\s*$", without_code(body), flags=re.M)
    return {parts[i].strip(): parts[i + 1] for i in range(1, len(parts) - 1, 2)}


def table_rows(text):
    rows = []
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("|") and not re.match(r"^\|[\s:|-]+\|$", line):
            cells = re.split(r"(?<!\\)\|", line.strip("|"))
            rows.append([c.strip() for c in cells])
    return rows


AREAS = {"01-engine": "Engine", "02-simulation": "Simulation", "03-world": "World",
         "04-control": "Control", "05-content": "Content"}


def write_steps(plan, steps):
    """Replace the generated task list in one milestone document."""
    text = plan.read_text(encoding="utf-8")
    before, rest = text.split(MARKS[0])
    after = rest.split(MARKS[1])[1]
    done = sum(1 for s in steps if s[3] == "done")
    lines = [f"{done} of {len(steps)} done. Generated from the Build steps in each document by "
             "`python tools/check_docs.py --write`. Mark a step done there, not here."]
    by_area = defaultdict(lambda: defaultdict(list))
    for path, title, what, finished in steps:
        by_area[rel(path).split("/")[0]][(path, title)].append((what, finished))
    for area in sorted(by_area):
        lines += ["", f"### {AREAS.get(area, area)}", ""]
        for (path, title), items in by_area[area].items():
            lines.append(f"- [{title}](../{rel(path)})")
            for what, finished in items:
                what = LINK.sub(lambda m: m.group(0)[1:].split("]")[0], what)
                lines.append(f"  - [{'x' if finished == 'done' else ' '}] {what}"
                             + (" *(being built)*" if finished == "doing" else ""))
    plan.write_text(before + MARKS[0] + "\n" + "\n".join(lines) + "\n" + MARKS[1] + after,
                    encoding="utf-8", newline="\n")


ZONE_MARKS = ("<!-- zones:start -->", "<!-- zones:end -->")


def write_zones(ship):
    """Replace the generated zone table in one ship page."""
    page, layout, zones = ship["page"], ship["layout"], ship["zones"]
    text = page.read_text(encoding="utf-8")
    if ZONE_MARKS[0] not in text:
        return
    span = lambda r, mirrored: f"{'±' if mirrored else ''}{r[0]:g} to {'±' if mirrored else ''}{r[1]:g}"
    file = f"data/ships/{layout['id']}/layout.json"
    lines = [f"{len(zones)} zones and {len(ship['joints'])} joints. Generated from [layout.json](../../../../{file}); edit it there.",
             "", "| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |",
             "| --- | --- | --- | --- | --- | --- | --- |"]
    for zone in layout["zones"]:
        both = "right" in zone.get("mirror", [])
        each = next(z["structure"] for z in zones if z["base"] == zone["id"])
        lines.append(f"| `{zone['id']}` | {2 if both else 1} | {span(zone['right_m'], both)} | {span(zone['up_m'], False)} | "
                     f"{span(zone['fwd_m'], False)} | {float(f'{each:.2g}'):,.0f} | {zone['holds']} |")
    before, rest = text.split(ZONE_MARKS[0])
    page.write_text(before + ZONE_MARKS[0] + "\n" + "\n".join(lines) + "\n" + ZONE_MARKS[1] + rest.split(ZONE_MARKS[1])[1],
                    encoding="utf-8", newline="\n")


def main():
    errors, warnings = [], []
    ships = shipdata.load_all()
    if "--write" in sys.argv:
        for ship in ships:
            write_zones(ship)
    for ship in ships:
        errors += shipdata.problems(ship)
    covered = {ship["page"] for ship in ships}
    for page in (DOCS / "05-content" / "ships").glob("*/*.md"):
        if page.name != "README.md" and page not in covered:
            errors.append(f"{rel(page)}: no layout.json names this page")
    anchors, bodies, commands = {}, {}, defaultdict(list)
    steps = defaultdict(list)  # milestone number -> (document, title, text, done)
    files = sorted(p for p in DOCS.rglob("*.md") if p != CATALOGUE)

    for path in files:
        text = path.read_text(encoding="utf-8").replace("\r\n", "\n")
        header, body = split_header(text)
        bodies[path] = body
        anchors[path] = {slug(h) for h in re.findall(r"^#{1,6}\s+(.+?)\s*$", without_code(body), re.M)}
        name = rel(path)
        in_area = not name.startswith(("00-foundation", "06-roadmap")) and path.name != "README.md"

        if MOJIBAKE.search(text):
            errors.append(f"{name}: garbled characters, file was saved with the wrong encoding")

        for language, code in FENCE.findall(body):
            if language == "json":
                try:
                    json.loads(code)
                except json.JSONDecodeError as exc:
                    errors.append(f"{name}: JSON block does not parse ({exc})")

        if not in_area:
            continue

        if header is None:
            errors.append(f"{name}: missing header")
        else:
            for key in ("title", "area", "milestones", "depends_on", "status"):
                if key not in header:
                    errors.append(f"{name}: header lacks '{key}'")
            for dep in re.findall(r"[\w./-]+\.md", header.get("depends_on", "")):
                if not (DOCS / dep).exists():
                    errors.append(f"{name}: depends_on points to missing {dep}")

        found = sections(body)
        is_ship = "/ships/" in name
        for wanted in REQUIRED_SHIP if is_ship else REQUIRED:
            if wanted not in found:
                errors.append(f"{name}: missing section '{wanted}'")

        for row in table_rows(found.get("Commands", "")):
            match = COMMAND.search(row[0]) if row else None
            if match:
                args = row[1] if len(row) > 1 else ""
                effect = row[2] if len(row) > 2 else ""
                commands[match.group(1)].append((name, args, effect))

        listed = set(re.findall(r"M(\d+)", (header or {}).get("milestones", "")))
        for line in found.get("Build steps", "").splitlines():
            step = STEP.match(line)
            if step:
                mark, number, what = step.groups()
                state = {"x": "done", "~": "doing"}.get((mark or "").lower(), "todo")
                steps[int(number)].append((path, (header or {}).get("title", name), what, state))
                if number not in listed:
                    errors.append(f"{name}: step for M{number}, but the header does not list it")
            elif re.match(r"^\s*(\d+\.|-)\s", line):
                errors.append(f"{name}: build step without a milestone: {line.strip()[:60]}")

        words = len(re.findall(r"\w+", without_code(body)))
        if words < 500:
            warnings.append(f"{name}: only {words} words")

    for path, body in bodies.items():
        for target in LINK.findall(without_code(body)):
            if re.match(r"^[a-z]+:", target):
                continue
            file_part, _, anchor = target.partition("#")
            dest = (path.parent / file_part).resolve() if file_part else path
            if dest == CATALOGUE:
                continue
            if not dest.exists():
                errors.append(f"{rel(path)}: broken link {target}")
            elif anchor and dest.suffix == ".md" and anchor not in anchors.get(dest, set()):
                warnings.append(f"{rel(path)}: no heading for {target}")

    for command, uses in sorted(commands.items()):
        domain = command.split(".")[0]
        if len(uses) > 1:
            errors.append(f"command {command} defined in {', '.join(u[0] for u in uses)}")
        if domain not in OWNERS:
            errors.append(f"command {command}: unknown domain ({uses[0][0]})")
        else:
            for where, _, _ in uses:
                if not any(where.startswith(prefix) for prefix in OWNERS[domain]):
                    errors.append(f"command {command} defined in {where}, outside its owner")

    # Any `domain.verb` mentioned anywhere should be defined somewhere.
    known_events = set()
    for path, body in bodies.items():
        for row in table_rows(sections(body).get("Queries and events", "")):
            known_events.update(COMMAND.findall(row[0]) if row else [])
    unknown = defaultdict(set)
    for path, body in bodies.items():
        for name in COMMAND.findall(without_code(body)):
            domain = name.split(".")[0]
            if name.endswith((".json", ".md", ".py")):
                continue
            if domain in OWNERS and name not in commands and name not in known_events:
                unknown[name].add(rel(path))
    for name, places in sorted(unknown.items()):
        warnings.append(f"{name} is used but never defined ({', '.join(sorted(places))})")

    if "--write" in sys.argv:
        lines = [
            "# Command catalogue", "",
            "Generated by `python tools/check_docs.py --write` from the Commands table in every "
            "document. Do not edit by hand.", "",
            f"{len(commands)} commands in {len({c.split('.')[0] for c in commands})} domains.", "",
        ]
        by_domain = defaultdict(list)
        for command in sorted(commands):
            by_domain[command.split(".")[0]].append(command)
        for domain, names in by_domain.items():
            lines += [f"## {domain}", "", "| Command | Arguments | Effect | Specified in |",
                      "| --- | --- | --- | --- |"]
            for command in names:
                where, args, effect = commands[command][0]
                strip = lambda s: LINK.sub(lambda m: m.group(0)[1:].split("]")[0], s)
                link = f"[{Path(where).stem}](../../{where})"
                lines.append(f"| `{command}` | {strip(args)} | {strip(effect)} | {link} |")
            lines.append("")
        CATALOGUE.write_text("\n".join(lines), encoding="utf-8", newline="\n")

    plans = {int(re.match(r"m(\d+)", p.name).group(1)): p for p in (DOCS / "06-roadmap").glob("m*.md")}
    for number in sorted(steps):
        if number not in plans:
            errors.append(f"M{number} has build steps but no document in 06-roadmap")
    if "--write" in sys.argv:
        for number, plan in plans.items():
            write_steps(plan, steps.get(number, []))
        build_board.build()

    total = sum(len(s) for s in steps.values())
    finished = sum(1 for s in steps.values() for step in s if step[3] == "done")
    print(f"{len(files)} documents, {len(commands)} commands, {finished} of {total} build steps done")
    for label, items in (("ERROR", errors), ("warning", warnings)):
        for item in items:
            print(f"{label}: {item}")
    print(f"{len(errors)} errors, {len(warnings)} warnings")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
