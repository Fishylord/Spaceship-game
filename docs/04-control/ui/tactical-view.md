---
title: Tactical view
area: 04-control/ui
milestones: [M5, M6]
depends_on: [04-control/ui/ui-framework.md, 04-control/piloting/camera.md, 04-control/fleet/orders.md, 04-control/fleet/formations.md]
status: draft
---

## Summary

A live 3D map made of the real scene plus icons, with a reference plane and height stems to make depth readable. Orders are drawn with one drag: place, then facing, with height and roll on modifier keys.

## Design

### Screen

```text
+----------------------------------------------------------------------+
| [1 Line] [2 Escort] [3 Bombers]     filters: ships wings ordnance    |
| FLEET            |                                       CONTACTS    |
|  Line     4      |          .-''''''-.                    CR90 x2     |
|  Escort   6      |       <>--. 50 km  .                  Frigate ?   |
|  Bombers 24      |        |  \  (o)==>  ghost                        |
|                  |  ______|___`-...-'______ plane                    |
|                  |        o stem                                     |
|------------------+---------------------------------------------------|
| Selected: Line (4)  order: attack CR90  formation: wall   [Stop][..] |
| ▮▮▮▮ shields  ▮▮▮▯ hull      range 8/15 km   roll 0   ROE free      |
+----------------------------------------------------------------------+
```

### Depth

- A **reference plane** passes through the focus: the fleet plane in space, the local horizontal near a planet. It has range rings with labels.
- Each icon drops a **stem** to the plane ending in a small ring; dashed below the plane.
- Grid, rings and stems fade near the camera so they never cover ships.

### Zoom levels

| Distance | Shows |
| --- | --- |
| Close, under 5 km | Real hulls, part damage, arcs per turret |
| Battle, 5 to 100 km | Hulls or icons by pixel size, one icon per squadron |
| Theatre, over 100 km | Group icons with counts, planets, asteroid field outlines |

A ship turns into an icon when under 24 px. Icon shape gives class (fighter, corvette, frigate, capital), outline gives side, a tick gives facing.

### Selection

Click, box, double-click for same class on screen, `Shift` to add, number keys for stored groups, and the fleet list on the left. A box keeps only the largest class inside it (capital, frigate, corvette, then fighter wing), so dragging over a battle line never grabs its escorts by accident; `Shift` adds them.

### Drag to order

1. Press `RMB`: the destination is set on the plane under the cursor.
2. Drag: an arrow sets final facing; ghosts of the formation appear at true size.
3. Hold `Shift`: vertical mouse movement sets height. Hold `Alt`: sets roll.
4. Release: one [order](../fleet/orders.md) with position, facing, roll and formation. `Esc` cancels.

On an enemy the same button issues attack; dragging sets the side to attack from. `Ctrl` queues. The ghost shows estimated arrival time, and turns orange if the path crosses an obstacle. Formation shape and spacing come from [formations](../fleet/formations.md).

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
| `ui.select` | `paths[]`, `mode`: set, add, remove | Sets the player's selection |
| `ui.assign_group` | `slot`, `paths[]` | Stores a selection group |
| `ui.set_filter` | `name`, `visible` | Shows or hides a kind |
| `ui.set_overlay` | `name`, `enabled` | velocity, path, ranges, arcs, threat |
| `ui.set_plane` | `height_m`, `frame` | Moves the reference plane |

Move, attack and formation actions use `order` and `formation` commands.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ui/selection` | Selected paths |
| `/ui/markers` | Icons and positions (see [HUD](hud.md)) |
| `ui.selection_changed` | Old, new |

## Performance

R4: 150 ship icons, 500 lines and rings, 530 arcs when enabled. 0.6 ms CPU, 0.8 ms GPU (estimate). Predicted paths are computed for the selection only, at 4 Hz. Lines are instanced; arcs merge per group beyond Close zoom.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Drag order | `ui.drag` with `Shift` to a known point and facing | Order position within 1% of range, facing within 2° |
| Picking | 50 random ships at all zooms | Click selects the intended one in at least 99% |
| Box rule | Box over a capital and 36 fighters | Only the capital is selected |
| Fog | Untracked enemy | Absent from map and contact list |
| Image | R3 at each zoom | Under 0.5% pixels differ |

## Build steps

1. M5: tactical camera, icons, stems, plane, selection.
2. M5: velocity, ranges, filters, contact list.
3. M6: drag orders with facing, height and roll; ghosts.
4. M6: predicted paths, arcs, threat overlay, groups.

## Sources

- Movement disc with `Shift` for height, and the sensors manager: [Homeworld Remastered reference card](https://homeworldremastered.neocities.org/download/pdf/referenc.pdf).
- Heading and roll orders in 3D: Nebulous: Fleet Command [beginner's guide](https://wiki.hoodedhorse.com/NEBULOUS_Fleet_Command/Beginner's_Guide) (search excerpt only).
