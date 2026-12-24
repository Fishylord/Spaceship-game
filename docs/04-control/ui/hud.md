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

### Other ships (built)

Letters have one size at every distance: 14 px for a name, 12.5 px below it for the distance, at 1080 lines.

- A ship too small to see has a small sign: a filled diamond for others, a ring for your own side. Fighters close together share one with their number.
- Great ships have a name in a light tint of their team's colour. Fighters show a distance within 2.5 km, and a name when you aim near them.
- A label takes the first free side of its ship and stays there. It never covers another label or the reticle.
- Your target has corners, thin bars for shield and hull, and an arrow with its distance when it is outside the picture.
- Distances have two figures: 490 m, 7.4 km, 13 km.

![range markers](../../images/hud/2026-12-24%20range%20markers.png)

*2026-12-24: from a corvette, the Venator is locked.*

### Turrets: one ring (built)

On a ship with turrets one ring round the reticle shows all of them. It has a part for each kind of gun, the biggest first, clockwise from the top. With 135 turrets, a ring for each one hid the target.

| Mark | Meaning |
| --- | --- |
| Part filled all round | Loaded; it empties with a shot and fills again |
| Green | At least 9 in 10 of those that can reach the mark point at it |
| Amber | Still turning |
| Dim red | The own hull is in the way for all of them |
| Grey | The mark is out of range |
| Small amber dots | Turrets on their way, where their barrels point now |
| "87 of 135" | How many are on target |

With `G` only the chosen kind is shown. The box at the lower left lists every weapon with its reload and how many turrets are on target. Corners with "Locked" mark the locked ship, and the small ring beside it is where to aim.

### Ammunition, missiles and hangar (built)

The box at the lower left shows how many shots the gas gives, and the torpedoes left with the state of their lock. On a carrier the [squadron panel](../fleet/squadrons-and-drones.md#built-in-m3) on the right shows its fighters. A red line in the middle counts the seconds to the next missile that comes for you; a red arrow points to it when it is off the picture. When landing, a line says what the hangar is doing.

![gas and torpedoes](../../images/hud/2026-12-23%20gas%20and%20torpedoes.png)

*2026-12-23: an X-wing with a locked Star Destroyer and three torpedoes left.*

### Gunsight (built)

Holding the right mouse button looks along the line of fire from just outside the hull, so the own ship is never in the way. The wheel then magnifies 2 to 30 times, and the mouse slows down to match. The reticle stays on the same spot when the sight goes up or down.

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

1. [x] M2: turret ring, reload, weapon list, lock corners, gunsight.
2. [x] M3: reticle, lead, bracket, speed, shields, hull, off-screen arrows, alerts.
3. M3: situation card and wing state.
4. M4: part schematic and message log.
5. M5: capital layout, merging, HUD levels.

## Sources

- [World of Warships: gunnery and aiming](https://wiki.wargaming.net/en/Ship:Gunnery_and_Aiming): marks for turrets, locking a target. Ideas only.
- Names only where they matter, in two lines: [EVE Online overview](https://www.eveonline.com/news/view/new-default-overview-in-testing); edge arrows with a distance: [Star Citizen players' notes](https://robertsspaceindustries.com/spectrum/community/SC/forum/4/thread/hud-improvements-to-increase-situational-awareness) (search excerpts only).
- The rest of the layout follows common space-sim practice (from memory).
