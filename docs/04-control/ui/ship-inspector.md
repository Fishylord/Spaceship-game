---
title: Ship inspector
area: 04-control/ui
milestones: [M1, M4, M5]
depends_on: [04-control/ui/ui-framework.md, 05-content/ship-file-format.md, 02-simulation/defence-damage/component-damage.md]
status: draft
---

## Summary

A view of any ship as x-ray, exploded or cut open, with every [zone, component and part](../../02-simulation/defence-damage/ship-structure.md) listed with live state. Each part can be selected, controlled, damaged or tuned, and the ship file can be edited while the game runs.

## Design

### Screen

```text
+----------------------------------------------------------------------+
| ISD Vanquisher   view: [hull][x-ray][zones][exploded]  layers: EWPS  |
| by: [job][zone] |                               | turret dorsal_07   |
|  Engines   7/7  |        (ship, orbitable,      |  health 62%        |
|  Reactor   1/1  |         selected part lit,    |  heat 410 K        |
|  Shields   2/2  |         arcs and power lines) |  power 18 MW       |
|  Turrets 58/60  |                               |  target CR90 eng 2 |
|   > dorsal_07   |                               |  arc 210° / 80°    |
|   > dorsal_08   |                               | [Take] [Camera]    |
|  Hangar    ...  |                               | [Damage] [Repair]  |
| search: ____    |  power flow / heat / damage   | [Tune]             |
+----------------------------------------------------------------------+
```

### Views

- **Hull:** as rendered, with damage.
- **X-ray:** hull drawn transparent with internal parts solid, coloured and patterned by state.
- **Zones:** the hull as its 3D blocks, coloured and patterned by structure left, fire and breaches. A cut plane on any axis slides through the ship to look inside; joints show as lines, thinner as they weaken.
- **Exploded:** zones move apart on all three axes, then components out of their zones; lines join them to their place.

Overlays: power links, heat, damage, firing arcs, thrust vectors with current output, armour plates, shield facings. The list groups by job (engines, turrets) or by zone, and opens down to parts, such as a turret's ring, barrels and sight. The list and the 3D view select each other. The inspector can open beside flight (small) or full screen; time keeps running unless paused.

### Actions

| Action | Command owner | Allowed |
| --- | --- | --- |
| Take control of a mount, group or station | `control` | Any friendly ship |
| Turn on or off, set power priority | `power` | Friendly |
| Assign to weapon group | `weapon` | Friendly |
| Damage, destroy, repair | `damage` test commands | Sandbox only |
| Tune a value | `data` | Sandbox only |

Sandbox is a scenario flag. Damage in the inspector goes through the normal damage path, so chain effects happen.

### Live ship file editing

The tune panel shows the fields of the selected part, generated from reflection, with units from the suffix. Editing writes the ship file through the [data commands](../../05-content/ship-file-format.md); the file is the truth, and editing it in any text editor does the same.

1. The file is saved and validated.
2. A valid change is applied at a tick boundary to every ship of that type, keeping health fractions, control claims and part ids.
3. An invalid change is rejected with file, line and reason; the old ship keeps running.
4. The change and new content hash are recorded in the command stream, so replays stay true.
5. Adding or removing parts respawns the ship in place with the same state where ids match.

"Compare" shows current against file defaults, and against another ship. Readouts that follow from the values (mass, turn time, broadside damage per second) update at once, so balancing is direct.

### For Claude

`/ships/{id}/parts` returns the same tree as the left panel, so Claude can audit a new ship without looking: every engine has thrust, every turret an arc, mass adds up. `ui.inspect` plus `render.screenshot` checks placement by eye.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Explode distance | 0.15 ship lengths | 0 to 0.5 | tuned |
| X-ray hull opacity | 0.15 | 0 to 0.5 | tuned |
| Live value refresh | 10 Hz | 2 to 30 Hz | tuned |

## Data

```json
{ "ship": "/ships/isd_01", "view": "xray", "overlays": ["arcs","power"], "selected": "turrets/dorsal_07" }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ui.inspect` | `ship`, `part?` | Opens the inspector on it |
| `ui.set_inspector_view` | `view`, `explode_frac`, `cut_axis?`, `cut_frac?` | hull, xray, zones or exploded |
| `ui.set_inspector_overlay` | `name`, `enabled` | power, heat, damage, arcs, thrust, armour, shields |

Part selection uses [`ui.select`](tactical-view.md#commands).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/parts` | Tree of parts with type, state, position (owned by ship systems) |
| `/ui/inspector` | Ship, view, selected part |
| `data.reloaded` | File, ships affected, errors (owned by the data pipeline) |

## Performance

One inspected ship: ISD with 42 zones, about 300 components and 900 parts, most of them folded away. Under 0.5 ms CPU at 10 Hz and 1.0 ms GPU for x-ray (estimate) in R3. Hidden rows are not updated.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Complete | Every ship file | Parts in tree equal parts in file |
| Pick part | Click each CR90 turret in x-ray | Correct part id selected |
| Live edit | Change one engine's thrust mid-battle | Applied within 1 s; acceleration changes by the expected amount; health kept |
| Bad edit | Save a negative mass | Error reported; hash unaffected |
| Replay | Battle with one live edit | Hash matches |

## Build steps

1. [x] M1: developer panel in ImGui listing engines, with kill buttons.
2. M4: RmlUi inspector, tree by job and by zone, zone view with cut plane, x-ray, live state, take control.
3. M4: live file reload and tune panel.
4. M5: exploded view and overlays for the Star Destroyer.

## Sources

None beyond the linked documents.
