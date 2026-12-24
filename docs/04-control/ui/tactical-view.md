---
title: Tactical view
area: 04-control/ui
milestones: [M3, M5, M6]
depends_on: [04-control/ui/ui-framework.md, 04-control/piloting/camera.md, 04-control/fleet/orders.md, 04-control/fleet/formations.md]
status: draft
---

## Summary

`Tab` opens the command view: the real scene from above, with a plane and stems that make depth readable. You choose ships, place them as blue holograms with a height and any direction in space, and set how they behave. In spectator command you see and control everything; in player command you play for one team.

## Design

### Screen (built)

- **Top.** Left: spectator or player command, and `Switch`. Middle: clock, pause and speed. Right: set up battle, gun ranges, show all, keys, back.
- **Left.** The ship list. Great ships have a row each; fighters of a type share one that opens into single ships.
- **Right.** The chosen ship: picture, shield, hull, speed, heading, bow angle, height, what it does, weapons, and fighters aboard, out and lost with `Launch`, `Recall` and `Doors`. For several ships, a list by type.
- **Bottom.** Orders, behaviour, fire rule and, for groups, formation.

During the set-up of a battle the ship list is on the right.

Panels are flat and dark, without frames; colour marks only teams, warnings and what is switched on. `H` hides them.

### Placing in three dimensions (built)

1. `M`, then move the mouse: the hologram follows on the plane through the ship. `Shift` with the mouse, or `R` and `C`, sets the height, shown by a stem and in words.
2. Click: the place is locked.
3. Move the mouse: the bow follows it on a ball round the ship, so it points up and down as well as round. `Shift` takes the far side of the ball, `Q` and `E` roll. An arc shows the angle above or below level, and within 4° it is exactly level.
4. Click again to confirm. `Esc` goes back to moving the place.

Pressing, dragging and letting go does steps 2 to 4 at once. The right button is the short way: a click moves there, a drag also points, on an enemy it attacks, on a friend it protects. `Ctrl` adds to the route. Before a battle starts the same actions put ships down at once instead of ordering them.

Far away or outside the ball the direction is level, so a plain compass direction needs no care.

### Spectator command and player command (built)

Two separate ways to command. Changing from one to the other is a step of its own: `Switch` at the top left, then a choice; or before a battle, under "You command as" in the [set-up](battle-screen.md). `F9` in player command offers the change and then opens the set-up.

| | Spectator command | Player command |
| --- | --- | --- |
| For | Watching fights and simulations | Playing for one team |
| Ships seen | All | Own ones, and what [sensors](../../02-simulation/ship-systems/sensors.md) find |
| Enemy details | Everything | Type, course, speed, rough condition |
| Orders and flying | Every ship | Own team only |
| Following with the camera | Any | Any that is seen |
| Setting up battles | Yes | No |
| Speed of time | 1/20 to 16 times | Normal, and pause |

![player command](../../images/tactical-view/2026-12-24%20player%20command.png)

*2026-12-24: playing for the Rebel Alliance, with the choice open.*

A weak signal is a question mark in the circle where it may be. A ship that was lost leaves an empty sign for 45 s.

### Depth

- A **reference plane** passes through the chosen ships, with lines every 1 and 10 km.
- Each chosen ship drops a **stem** to the plane ending in a small ring.
- The grid is fainter here than in flight, so it never covers ships.

### Zoom levels

| Distance | Shows |
| --- | --- |
| Close, under 5 km | Real hulls, part damage, arcs per turret |
| Battle, 5 to 100 km | Hulls or icons by pixel size, one icon per squadron |
| Theatre, over 100 km | Group icons with counts, planets, asteroid field outlines |

A ship turns into an icon when under 24 px. Icon shape gives class (fighter, corvette, frigate, capital), outline gives side, a tick gives facing.

### Ship list (built)

- A click chooses a row, `Ctrl` and a click one more or one less, `Shift` and a click every row between. The name of a team chooses the whole team.
- Pointing at a row shows small buttons at its right end: watch, fly, next team, next pilot, remove. They act on that row, or on all chosen ones if it is one of them. The rest of the row only chooses, so that a second click changes nothing.
- Below the list is what can be done with all chosen ships: team, pilot, watch, remove (`Del`). Team, pilot and remove are for spectator command.

![ship list](../../images/tactical-view/2026-12-24%20ship%20list.png)

*2026-12-24: four of twelve TIEs chosen with `Shift`, their pilots made passive.*

### Selection

Click, box, twice for all of a type, `Shift` to add, `Ctrl` and a number to store a group, and the ship list. Later, a box should keep only the largest class inside it, so that dragging over a battle line never grabs its escorts.

![command view](../../images/tactical-view/2026-12-24%20command%20view.png)

*2026-12-24: eight X-wings get a place in wedge formation.*

![pointing a hologram](../../images/tactical-view/2026-12-24%20pointing%20a%20hologram.png)

*2026-12-24: the place is set, the bow points 19° down.*

### Motion and weapons overlays

| Overlay | Drawing |
| --- | --- |
| Velocity | Line of 10 s of travel |
| Predicted path | 60 s from the flight computer, a dot every 10 s |
| Ranges | Ring on the plane per weapon group, faint sphere for the selection |
| Arcs | Cones per group; with a target, bearing arcs light up |
| Threat | Enemy maximum ranges, known contacts only |

### Filters and lists

Toggle by class, side, ordnance, debris, stale tracks. Contacts sort by threat or range; clicking one selects it, double-click focuses. Unknown contacts show only what [sensors](../../02-simulation/ship-systems/sensors.md) know.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Icon switch size | 24 px | 12 to 48 px | tuned |
| Velocity line | 10 s | 2 to 60 s | tuned |
| Predicted path | 60 s | 10 to 300 s | tuned |
| Ring spacing | 1, 5, 10, 50, 100 km by zoom | | tuned |

## Data

```json
{ "filters": { "ordnance": true, "stale": true }, "overlays": ["velocity","ranges"],
  "groups": { "1": ["/fleets/blue/line"] } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `command.open` | `toggle` | Opens the command view, or goes back |
| `command.set_role` | `role`, `side` | Spectator or player command; without arguments shows the choice |
| `command.select` | `ships`, `row`, `add`, `range`, `unfold` | Chooses ships, or opens a row of the list |
| `command.set_tool` | `tool` | Move, area, attack, protect or none |
| `command.tell` | `what`, `value`, `row` | Behaviour, fire rule, formation, hangars, stop, fly, follow; team, pilot and remove before the start |
| `command.look` | `ship`, `away_m`, `yaw_deg`, `pitch_deg`, `follow` | Places the camera |
| `command.mouse` | `x`, `y`, `button`, `act` | The pointer, for tests and Claude |
| `command.show_all` |  | Every ship in view |

Orders themselves are [order commands](../fleet/orders.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/command` | Everything the panels show, also what is being placed |
| `/contacts/<side>` | What a side detects |

## Performance

R4: 150 ship icons, 500 lines and rings, 530 arcs when enabled. 0.6 ms CPU, 0.8 ms GPU (estimate). Predicted paths are computed for the selection only, at 4 Hz. Lines are instanced; arcs merge per group beyond Close zoom.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Pointer (`tests/test_orders.cpp`) | Looks at the plane, the horizon and the ball | Place exact; bow under the pointer within 1°; level far outside |
| One side's picture (same file) | Enemies at 6, 60 and 90 km | One seen, one signal without type or name, one absent |
| Mouse (`tools/test_graphics.py`) | Choose, place, point, route, height, attack, change view | Orders as placed; enemy cannot be flown; panels without mistakes |
| Picking | 50 random ships at all zooms | Click selects the intended one in at least 99% |
| Box rule | Box over a capital and 36 fighters | Only the capital is selected |

## Build steps

1. [x] M3: Command view, plane, stems, signs, selection, groups, gun ranges, fleet list, views.
2. [x] M3: Holograms with height, free direction and roll; routes, areas, attack, protect.
3. M5: Filters, contact list by threat, box rule.
4. M6: Predicted paths, arcs, threat overlay, orders to parts of a ship.

## Sources

- Movement disc with `Shift` for height, and the sensors manager: [Homeworld Remastered reference card](https://homeworldremastered.neocities.org/download/pdf/referenc.pdf).
- Ideas for the look of panels and the use of the mouse: [Homeworld 3 controls](https://gamepressure.com/newsroom/homeworld-3-all-controls-and-keybinds/z66d6f) and [Sins of a Solar Empire 2 discussion](https://forums.sinsofasolarempire2.com/537876/reply/3977817) (search excerpts only).
- Heading and roll orders in 3D: Nebulous: Fleet Command [beginner's guide](https://wiki.hoodedhorse.com/NEBULOUS_Fleet_Command/Beginner's_Guide) (search excerpt only).
