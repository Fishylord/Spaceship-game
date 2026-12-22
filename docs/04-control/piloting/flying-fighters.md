---
title: Flying fighters
area: 04-control/piloting
milestones: [M1, M3, M6, M8]
depends_on: [04-control/piloting/input-and-bindings.md, 02-simulation/flight/flight-computer.md, 02-simulation/flight/handling-profiles.md]
status: draft
---

## Summary

A fighter is flown by pointing where to go and setting a speed, with assist removing drift. Drift and decoupled flight turn assist off for skilled moves. Targeting, power and wing orders are one key each.

## Design

This is the player's side only. Forces and limits come from the [flight computer](../../02-simulation/flight/flight-computer.md) and each ship's [handling profile](../../02-simulation/flight/handling-profiles.md). Numbers per ship are in [baselines](../../00-foundation/baselines.md#ship-classes).

### Movement

- **Speed** (`LShift` faster, `LCtrl` slower) sets a speed from full reverse to the assist limit (−400 to 400 m/s for an X-wing). It [builds up while held](input-and-bindings.md) and stays when you let go. Below zero the ship flies backwards, and every turn key keeps its direction.
- **Boost** raises the limit and acceleration while it has charge. Charge refills from engine power.
- **Drift** (hold `B`) stops the assist correcting velocity, so you can swing the nose onto a target while sliding. Release and assist pulls the velocity back.
- **Decoupled** (`V`) is drift as a toggle: thrust adds velocity, there is no speed limit, and rotation is free.
- **Level** (`N`) rolls to the horizon near a planet, or to your fleet's plane in space.
- **Turning** (`A`, `D` sideways, `W` nose up, `S` nose down) uses the engines: one side pushes, the other reverses, and the nozzles swing. How well it works depends on [where the engines sit](../../02-simulation/flight/propulsion.md#turning-with-the-engines). The mouse aim uses the same turning. A tap nudges the nose; holding on [builds up](../../02-simulation/flight/propulsion.md#turning-with-the-engines) to a full turn.
- **Strafe** (left and right arrow; up and down have no key for now) is 50% of forward acceleration. With the assist on it settles at 25% of the speed limit, and letting go stops it.

### Targeting and the lead marker

`T` takes the ship nearest the reticle, `R` cycles hostiles, `Y` takes whoever is shooting at you, `U` steps through engines, turrets and shield parts. Targets come from [sensor tracks](../../02-simulation/ship-systems/sensors.md), so a lost track drops the lock after a coast time.

The lead marker solves for the time `t` at which a shot meets the target, with `p` and `v` the target's position and velocity relative to you and `s` the shot speed:

```text
(v.v - s^2) t^2 + 2 (p.v) t + p.p = 0      take the smallest t > 0
lead point = p + v t
```

This assumes shots inherit the shooter's velocity; the [projectile rules](../../02-simulation/weapons/projectiles.md) decide. Near a gravity source, add the drop `-g t² / 2`. Hide the marker beyond effective range. Missile lock builds while the target stays inside a 10° cone.

### Power

Four presets (`1` to `4`) move power between weapons (recharge), shields (regeneration) and engines (speed and boost), as in the [power rules](../../02-simulation/ship-systems/power-and-heat.md). Keys for moving shield strength forward, aft or even are still to be chosen, since the arrow keys now slide the ship. Easy scheme does both automatically.

### Wing orders in flight

Keys `5` to `0` send one [order](../fleet/orders.md) to your [squadron](../fleet/squadrons-and-drones.md#taking-one-and-leading-the-rest) without opening a menu: `order.attack`, `order.regroup`, `order.escort`, `order.set_rules`, `order.hold`, `order.dock`. The wingman answers on the HUD and by audio. Targeted orders use your locked target.

### Landing

Press `L` within 5 km of a friendly hangar. The hangar answers with a queue place and draws an approach corridor of rings. Fly it by hand (under 30 m/s at the mouth, within 15° of the axis) or press `L` again for autodock, which releases your helm with a dock order (orders never act on a helm you hold). On touchdown you choose: rearm and relaunch, or jump elsewhere. Rearm time belongs to [hangar rules](../fleet/squadrons-and-drones.md).

### Atmosphere and low level

Aerodynamic forces come from [atmospheric flight](../../03-world/planets/atmospheric-flight.md). The player gets:

| Aid | Behaviour |
| --- | --- |
| Height readout | Above ground (radar) and above datum, whichever matters |
| Floor hold | Assist refuses to sink below a set height unless you push through |
| Pull-up warning | Time to impact under 3 s: tone and arrow |
| Terrain path | A ribbon showing the next 5 s of flight |
| Stall or buffet cue | Shown only for ships whose profile has lift |
| Gravity assist | Coupled mode cancels gravity while engines can; the HUD shows engine load |
| Heating bar | Appears on fast entry |

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Boost speed multiplier | 1.4 | 1.2 to 2 | tuned |
| Boost duration | 4 s | 2 to 10 s | tuned |
| Boost refill | 8 s | 4 to 20 s | tuned |
| Lock cone | 10° | 5 to 20° | estimate |
| Missile lock time | 1.5 s | 0.5 to 3 s | estimate |
| Autodock range | 5 km | 1 to 10 km | tuned |
| Floor hold height | 30 m | 5 to 500 m | tuned |

## Data

Player preferences only; ship values live in the [ship file](../../05-content/ship-file-format.md).

```json
{ "floor_hold_m": 30, "auto_power": false, "auto_shields": false, "aim_nudge_deg": 0 }
```

## Commands

None. Flight uses `helm` commands, firing and targeting `weapon`, presets `power` and `shield`, wing orders and docking `order`, hand-over `control`.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/helm` | Setpoint, mode, boost charge (owned by the flight computer) |
| `/ships/{id}/target` | Target, range, closing speed, lead point |

## Performance

Lead and prediction are computed for the player's ship and its target only: under 0.05 ms a frame in R4.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Throttle hold | X-wing, set 50%, no input 10 s | Speed 200 ± 2 m/s |
| Drift | At 300 m/s, drift and yaw 90° | Velocity direction changes under 1° |
| Lead | Target crossing at 200 m/s, 2 km, fire at marker | Bolts hit within the target radius |
| Autodock | 50 seeded approaches | 0 hull contacts above 5 m/s |
| Floor hold | Dive at flat ground, no override | Minimum height at least 25 m |

## Build steps

1. [x] M1: throttle, strafe, roll, drift, decoupled.
2. M3: targeting, lead marker, power and shield keys, boost.
3. M6: wing orders, landing corridor, autodock.
4. M8: height aids, floor hold, heating bar.

## Sources

- Match target speed, subsystem targeting and wingman orders as single keys: [FreeSpace 2 Open control list](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/controlconfig/controlsconfigcommon.cpp).
- Power distribution as a flight decision: Elite Dangerous (from memory).
