---
title: Components and strength of a new ship
area: 05-content/new-ship
milestones: [M3, M5]
depends_on: [02-simulation/defence-damage/ship-structure.md, 05-content/ship-file-format.md, 02-simulation/ship-systems/hangars.md]
status: draft
---

## Summary

A great ship is divided into about 100 zones along lines one can see, each a component that is hit, gutted and shot off alone. The core and the top hold many times what the edges hold, so that a ship at half its hull still looks like a ship. All of it is written in one file, `zones.py`, where you name the strength you want and the tool works out the rest.

## Design

### Dividing the ship

`start.py` writes a first `zones.py` with 16 zones; [the Victory's](../../../data/ships/vsd_victory_1/zones.py) shows a finished one. A zone is a box along the ship's axes with an id, a wanted structure in thousands and a line on what it holds.

- Cut where the eye sees an edge: each terrace, tower, neck, bridge, each half of the head, each dome, every engine, stretches of the trench, wings above and below.
- Cut long parts into lengths. The bow of the Mon Calamari cruiser was one zone at first, and the user rejected it because it broke off whole.
- Mirror with `M`; it makes `_s` and `_p`. Parts on the middle line are one zone.
- Doors and hatch leaves are zones of their own.
- Say something true and specific in `holds`. The player reads it when the part is hit.
- Boxes round slanted parts may share up to 35% of the smaller one. If a solid body then lands in the wrong zone, name its zones in `skin.add(..., zones=[...])`.

Run it, and repeat until it prints no line with `wrong`:

```powershell
python -X utf8 data/ships/vsd_victory_1/zones.py
```

Then look at `pictures.py <ship> --parts`. In the pulled apart view every piece should be something you can name.

![from model to parts](../../images/components-and-strength/2026-12-24%20from%20model%20to%20parts.png)

*2026-12-24: the Victory as `--parts` shows it: model, components, solid shape, pulled apart.*

### Hard core, soft edge

This was the user's strongest wish on balance ([D-055](../../00-foundation/decisions.md)). At first structure followed size, and halfway through a fight the bridge, domes and terraces were gone.

| Part | Wanted in the Victory, thousands | For its size |
| --- | --- | --- |
| Lowest terrace, front | 60 | very high |
| Middle and rear terraces, upper house | 28 to 40 | very high |
| Spine ahead of the terraces | 34 | high |
| Tower, neck, bridge, head | 18 to 28 | very high |
| Reactor and its mounts | 20 to 24 | high |
| Bow, top and keel | 12 to 17 | middling |
| Engines | 9 to 12 | middling, `armour` .7 |
| Domes | 10, `armour` .5 | meant to fall |
| Decks beside the core, wings, belly | 4 to 5.5 | low |
| Trench, stern radiators, hatches | 3 to 3.5 | low |

- When a finished ship needs a stronger core, **raise** the wanted values there, then raise `HULL` until `zones.py` prints the same percentage as before. Then the outer parts keep exactly what they had. The user said this twice.
- `reinforced=faces("fwd", "up", armour=1.4, damage=.5)` strengthens sides of a zone: bridge front, terrace fronts, bow.
- Gunners prefer sections that look large, so a small bridge no longer draws half of all guns.
- `hull_structure` is what the ship loses before it is lost: 60% of all zones together.

### Hull and shield of the whole ship

Compare with the ships that are done, by size and by what the source says of it.

| Ship | Length | Zones | Hull | Shield, each side | Per second | Layers | On the middle line |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Star Destroyer | 1,600 m | 100 | 940,000 | 300,000 | 2,000 | 1 | 58% |
| Mon Calamari cruiser | 1,422 m | 100 | 900,000 | 330,000 | 2,800 | 3 | 63% |
| Victory | 903 m | 101 | 560,000 | 170,000 | 1,150 | 1 | 67% |
| Venator | 1,137 m | 80 | 310,000 | 215,000 | 1,700 | 1 | 26% |
| Lunar cruiser | 5,000 m | 46 | 700,000 | 200,000 | 300 | 1 | 37% |

The last column is the share of structure in zones on the middle line; aim for 55 to 67%. The Venator and the Lunar cruiser were made before that rule. Shields are a matter of each ship and never one value for all: strength, recovery, `layers`, and `sides` such as fore 1.15 and aft .8.

`modules` tie organs to zones: reactors that can blow up, projectors that carry part of the shield, bridge, magazines. Losing the zone loses the organ.

### Doors and hatches

What opens in the original opens here, and it is a real mechanic: the leaves move, are hit and let shots in. A leaf is a part `door_<id>` in `model.py`, drawn shut, plus an entry in `doors` with either `slide` or `pivot`, `axis` and `swing_deg` ([doors](../../02-simulation/ship-systems/hangars.md#doors)).

- Take pictures shut and open. The usual faults: the leaf swings the wrong way (turn the sign), sticks out through another part, or leaves a gap.
- A ship may have 12 leaves at most.
- A leaf must be convex, or its solid shape loses its corners.
- Build the room behind it completely, with lamps that belong to the hangar.
- The place of the hangar, `at`, is the middle of its opening, and `way` the direction in which craft leave.

### Mass, engines and handling

- Mass from the source, else by comparing volumes: 13 to 40 million t for ships of 900 to 1,600 m.
- Thrust of one engine in kN = mass in t × acceleration in m/s² ÷ number of engines. Great ships reach 5.5 to 11 m/s² forwards and turn 3 to 4° a second.
- Engines at their true places: they decide how a ship turns, and how it limps when one is lost. Place them, tubes and guns inside a zone and not on a border between two.
- Thrusters with `"max_thrust_kn": "auto"` size themselves. If the game refuses the ship with E108, move them further from the middle.
- `bank` is `flat` for great ships.

### Duels

```powershell
python -X utf8 tools/ship/duels.py vsd_victory_1
```

fights eight times against each other great ship. Read two things.

- **Who wins.** Report it, compare it with what the source says, and leave it; the user does not want equal odds. `--guns` tells what missiles and fighters add.
- **What is torn off** when the hull stands at 75, 50 and 25%. That changes the look of the ship; parts that are burnt out are black but still there. If bow, spine, bridge or tower are torn off in more than half of the fights at 50%, strengthen what carries them: a head falls with its neck, a tower with the house below.

The Victory is a warning here. At half hull 12 of its 101 zones are gone on average, bow and spine stand, but its `upper_house` is torn off in 72% of the fights and takes the head along. A new ship should do better.

Fights are random. Run them on the finished ship, after the last change of model or figures, and never compare single fights.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Zones | 100 | 80 to 120, more is refused | user, D-054 |
| Share on the middle line | 60% | 55 to 67% | measured on three ships |
| Main part against edge part | 6 to 1 | 3 to 1 up to 20 to 1 | tuned |
| Engine health `engine_hp` | 14,000 | 14,000 to 20,000 | our five great ships |
| Hatch `open_s`, great doors `doors_s` | 4 s, 8 s | | tuned |

## Data

A zone, a door and a module, as `zones.py` writes them:

```json
{ "id": "bridge", "right_m": [-30, 30], "up_m": [138, 186], "fwd_m": [-196, -164], "armour": 0.9, "strength": 2.5, "holds": "Command bridge" }
```

```json
{ "id": "rack_s", "hangar": "tie_hangar", "zone": "rack_door_s", "slide": {"right_m": 10.2, "up_m": 0, "fwd_m": 0} }
```

```json
{ "id": "main_reactor", "name": "Main reactor", "kind": "reactor", "zone": "reactor_bulb", "hp": 36000, "explodes": 0.3, "blast_radius_m": 200 }
```

## Commands

None.

## Queries and events

None.

## Performance

100 zones cost nothing that shows. Eight duels against each of four ships take about a minute and a half; `--again` reads the last results once more. Do not run them beside the frame time measurement.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Zones | `python -X utf8 tools/shipdata.py` | No line under the ship |
| Half a fight | `duels.py <ship>` | At 50% hull, tower, bridge and middle front are torn off in fewer than half of the fights |
| Doors | `pictures.py <ship> --doors open`, then `--doors shut` | Open is open and shut is shut in every view |
| Fit of the parts | `pictures.py <ship> --parts` | Every colour ends at an edge one can see |

## Build steps

1. [x] M3: `zonekit.py`, `duels.py` and the Victory's source as the example.
2. M5: Bring the Venator and the Lunar cruiser to the same rule of a hard core, if the user wants it.

## Sources

- User requests: components (2026-12-22, 2026-12-23), core strength (2026-12-23, twice), win rates (2026-12-23).
- Figures from the files in `data/ships`, 2026-12-24.
