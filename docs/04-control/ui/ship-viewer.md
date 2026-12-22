---
title: Ship viewer
area: 04-control/ui
milestones: [M2, M4]
depends_on: [04-control/ui/ui-framework.md, 05-content/ship-file-format.md, 02-simulation/defence-damage/ship-structure.md]
status: draft
---

## Summary

`F8` opens one ship on its own in empty space, to turn round, zoom into and take apart. It shows the real model, the same model coloured by component, or the solid shape that shots and collisions use, and lists every hull zone, turret, engine and gun with its values. It is for looking at ship files; the [ship inspector](ship-inspector.md) is for a ship in a fight.

## Design

### Views

| View | Shows |
| --- | --- |
| Real ship | The model as in the game, with its paint and turning turrets |
| Components | The model with every hull zone, turret, engine and gun in its own colour, and a dark line where zones meet |
| Hit shape | The convex bodies that shots, collisions and aiming use, coloured by zone |
| Pull apart | The hit shape with its zones moved away from each other |

The colours cannot disagree with the simulation. Every point of a model carries the number of the zone whose solid body it lies in, worked out when the model is built. Where a large plate crosses a border, the zone boxes decide.

Engines and guns are inside the hull's solid shape, so they are shown by a box round each. They still have health of their own, but a shot counts for them only through the zone they are in.

### Controls

Drag with the left mouse button to turn, wheel to zoom, click a part to pick it, click again to let go. A picked part is highlighted, named at its place and explained in the panel on the right. The wheel then moves towards it. `Esc`, `F8` or "Back to flying" closes the viewer. The game is paused meanwhile, unless it already was.

### Facts shown

The left panel lists all ships in `data/ships` and, for the shown one, its size, hull, armour, shield, mass, top speed, triangles, number of solid bodies, and how closely these follow the model. The right panel gives the values of the picked part: structure and mass of a zone and what it holds, health of a turret and what it stands on, thrust and swing of an engine, the weapon of a gun. For a zone it also names the material, what each damage type does to it and which sides are reinforced. **Inside** lists the machines in the hull, such as shield projectors and reactors, with the sides they cover and how hard they explode.

![the Star Destroyer by component](../../images/ship-viewer/2026-12-22%20components.png)

*2026-12-22: the Star Destroyer by component.*

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Distance | 2.4 times the ship's radius | 0.02 to 5 times that | tuned |
| Field of view | 40° | 20 to 70° | tuned |
| Pull apart | 0.6 | 0 to 1 | tuned |

## Data

`data/ui/screens/viewer.rml` is the screen. It reads `/viewer`:

```json
{ "open": true, "ship": "isd_imperial_1", "mode": "components", "group": "turrets", "part": "heavy_dual_02",
  "facts": [{"k": "Armour", "v": "500 mm"}], "parts": [{"id": "heavy_dual_02", "title": "Dual heavy turbolaser turret 02"}] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `viewer.open` | `ship`, `toggle` | Opens the viewer on a ship type |
| `viewer.close` |  | Closes it and goes on with the game |
| `viewer.set_mode` | `mode`: real, components, solid | Chooses the view |
| `viewer.pull_apart` | `share` | Moves the zones of the hit shape apart, or together again |
| `viewer.list` | `group`: zones, turrets, engines, guns | Chooses which parts are listed |
| `viewer.select` | `part` | Picks a part |
| `viewer.look` | `az_deg`, `el_deg`, `distance` | Turns the ship and moves closer |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/viewer` | What is shown, the facts, the parts and the picked part |

## Performance

One ship is drawn instead of the whole scene, so it costs no more than flying near it. The part table is at most 2,048 boxes; only engines, guns and zones are searched per pixel.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Mouse | Look straight down on the Star Destroyer and click the middle | `terrace_front` is picked; a drag turns the ship and picks nothing; the wheel moves closer |
| Every ship | Open each type | Name, facts and parts are there |
| Screen | Open over a running game, click a part and a view | Flight display goes and comes back, every id is used once, no layout errors |

## Build steps

1. [x] M2: Real, component, hit shape and pulled-apart views, part list with values, picking with the mouse, `F8`.
2. M4: Parts inside turrets and engines, armour thickness as colours.

## Sources

None beyond the linked documents.
