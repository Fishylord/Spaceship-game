---
title: HUD
area: 04-control/ui
milestones: [M2, M3, M4, M5]
depends_on: [04-control/ui/ui-framework.md, 04-control/piloting/camera.md, 02-simulation/ship-systems/sensors.md]
status: draft
---

## Summary

The HUD shows what needs action now, near the centre, and everything else at the edges or on demand. Fighter and capital layouts share the same markers and damage drawing.

## Design

### Priority

| Level | Content | Where | Never hidden |
| --- | --- | --- | --- |
| 1 Act now | Pull up, guard, missile inbound, collision | Centre, with sound | Yes |
| 2 Aim | Reticle, lead marker, target bracket, lock | World and centre | |
| 3 Status | Speed, throttle, boost, shields, hull, power, ammunition | Lower corners | |
| 4 Awareness | Contacts, off-screen arrows, wing state | World and edges | |
| 5 Context | Orders, objectives, messages | Upper corners, fades | |

### Fighter

```text
 ORDER: cover Red 1                                    2x (2.0)
 Wing 9/12                                             04:12
                          <! missile 3.1s
                              .
                   [TIE 2  1.4 km  +120]   o lead
                             -+-
                                                   TARGET
  SPD 310 |####--|          (  F 60  )             TIE 2 hull 45%
  BOOST |###   |            (  R 100 )             engine hit
  PWR W2 S1 E3              hull 82%               Torpedo 4
```

### Capital

The [bridge layout](../piloting/flying-capital-ships.md#bridge-screen): top line heading, roll and speed with time to reach; bottom strip shields, weapon groups, damage list and threat timers; 3D view above with ghost, salvo tracks and turret pips.

### Turret rings (built)

On a ship with turrets every turret shows where its barrels point **now**, at the distance it is aiming for, so the rings slide towards the cross as the turrets turn.

| Mark | Meaning |
| --- | --- |
| Green ring | On target: it hits what the cross is on |
| Amber ring | Still turning |
| Small red cross | Its own hull is in the way |
| Grey ring | The mark is out of range |
| Bright arc on the ring | Reload: empty after a shot, a full circle when loaded |
| Number | Turrets sharing this ring, when they aim at one spot |

Each kind of gun has its own ring size, so rings on one spot nest. A line under the cross counts the blocked turrets. The box at the lower left lists every weapon with its reload and how many turrets are on target. Corners with "Locked" mark the locked ship, and the small ring beside it is where to aim. The idea of one marker per turret follows naval games.

### 3D markers

A marker is drawn from a sensor track, never from truth, so fog of war holds.

- Hostile diamond, friendly circle, neutral square; size fixed in pixels once the hull is smaller than the icon.
- Bracket plus range, closing speed and class for the target only. Others show a label within 8° of the reticle.
- A stale track turns hollow and drifts along its last velocity with an uncertainty circle.
- Over 6 markers within 32 px merge into one with a count.
- Off-screen: an arrow on an ellipse at 80% of the screen, pointing by the direction in camera space (targets behind are mirrored outward so the arrow never flips at centre). Shown only for target, attackers, missiles, wing leader and plan marks.
- Incoming fire: a short arc around the reticle toward the source.

### Damage

A small top and side schematic built from the ship's parts. Each part is normal, damaged, failing or destroyed, shown by fill pattern as well as colour. Shield facings ring it. A hit flashes the facing and the part once. A change of state adds one log line: "Engine 3 destroyed". The [inspector](ship-inspector.md) is one key away for detail.

### What to hide

| Level | Shows |
| --- | --- |
| Full | Everything above |
| Clean | Levels 1 to 3 |
| Minimal | Level 1 and reticle |
| Off | Nothing (screenshots); level 1 sound stays |

Panels with nothing to say are hidden: full shields fade after 5 s, the heating bar shows only on entry, wing state only when it changes or a member is in trouble.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Arrow ellipse | 80% of screen | 50 to 95% | tuned |
| Marker merge radius | 32 px | 16 to 64 px | tuned |
| Calm fade delay | 5 s | 2 to 30 s | tuned |
| Hit flash | 0.2 s | 0 to 0.5 s | tuned |
| Max off-screen arrows | 8 | 4 to 16 | tuned |

## Data

```json
{ "seat": "fighter", "level": "full",
  "panels": [ { "screen": "speed", "anchor": "bottom_left", "priority": 3 } ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ui.set_hud_level` | `level` | full, clean, minimal or off |
| `ui.set_hud_element` | `name`, `visible`, `anchor?` | Shows, hides or moves one element |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ui/hud` | Visible elements and level |
| `/ui/markers` | Each marker: entity, screen position, kind, off-screen flag |
| `ui.alert_raised` | Kind, source, tick |

## Performance

R4: up to 300 markers in one instanced draw; 0.3 ms CPU and 0.2 ms GPU (estimate), inside the [UI budget](ui-framework.md#performance).

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Arrow direction | Target at 16 known bearings, including behind | Arrow angle within 2° |
| Fog | Enemy with no track | 0 markers for it |
| Missile alert | Missile launched at player | Alert within 0.2 s |
| Declutter | 40 contacts in 2° | Merged markers, none overlapping by over 50% |
| Golden images | Fighter and capital scenes | Under 0.5% pixels differ |

## Build steps

1. [x] M2: turret rings, reload, weapon list, lock corners.
2. M3: reticle, lead, bracket, speed, shields, hull, off-screen arrows, alerts.
3. M3: situation card and wing state.
4. M4: part schematic and message log.
5. M5: capital layout, merging, HUD levels.

## Sources

- [World of Warships: gunnery and aiming](https://wiki.wargaming.net/en/Ship:Gunnery_and_Aiming): marks for each turret, locking a target. Ideas only.
- The rest of the layout follows common space-sim practice (from memory).
