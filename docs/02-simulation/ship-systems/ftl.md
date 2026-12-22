---
title: FTL drives
area: 02-simulation/ship-systems
milestones: [M7, M9]
depends_on: [02-simulation/ship-systems/power-and-heat.md, 03-world/space/scale-and-frames.md]
status: draft
---

## Summary

FTL is a set of battle rules for leaving and arriving, not a physical model. A drive needs a plot, a spool-up and a place free of mass shadow; arrivals carry some error. Hyperdrive and warp drive use the same states with different numbers.

## Design

### States

```text
idle → plotting → spooling → jump → transit → arrival → cooldown → idle
```

- **Plotting:** choose an exit point, heading and speed. Longer plots give smaller error.
- **Spooling:** the drive draws power. Damage, losing power or `ship.ftl_abort` cancels it.
- **Jump:** needs the nose within 2° of the exit bearing (hyperdrive only), no mass shadow and no tractor lock. The ship leaves the world: no body, no sensor contact beyond a flash and a bearing.
- **Transit:** a timer. Nothing can touch the ship.
- **Arrival:** the ship appears with the plotted speed along the plotted heading. A flash is visible to everyone in the system.
- **Cooldown:** no new plot.

### Mass shadow

A sphere around a gravity source or interdictor where no jump starts and arrivals are pushed out to the edge.

| Source | Hyperdrive radius | Warp radius |
| --- | --- | --- |
| Planet of radius R | 5 R | 100 R |
| Star | 20 star radii | 40 AU from a Sun-like star |
| Gravity well projector | 50 km | 50 km |

All are estimates for play. The hyperdrive can join or leave battles near planets; the warp drive forces fleets to arrive far out and fly in. Scenarios may place a jump point closer.

### Arrival error

```text
position error = Gaussian, σ = σ0 · (1 + 1 / plot_quality) · drive_damage_factor
time error     = Gaussian, σ_t,  clamped at 3σ
```

`plot_quality` runs from 0.25 (rushed) to 1 (full plot time); crew skill scales it. Random numbers come from the ship's seeded stream, so replays match. If the exit point overlaps a body or ship, move outwards along the line from the overlap until clear. A ship that would land in a mass shadow arrives at its edge.

### The two drives

| Value | Hyperdrive (fighter, capital) | Warp drive |
| --- | --- | --- |
| Full plot | 10 s, 30 s | 600 s |
| Spool | 5 s, 20 s | 120 s |
| σ0 position | 200 m, 1 km | 500 km |
| σ_t | 0.5 s | 120 s |
| Cooldown | 30 s, 180 s | 1,800 s |
| Extra risk | none | 2% incident on a rushed plot: scatter ×10, or damage |

A Falcon or X-wing with a damaged hyperdrive fails the spool with a chance equal to the damage fraction. Ships without a drive (TIE) need a carrier.

The exit heading and speed may be any value up to the assist speed limit. This is a rule choice; momentum before the jump is not kept.

### Escape and interception

A jump is the main way to leave a losing fight, so it has clear counters:

- Destroy or disable the drive or the reactor that feeds it.
- Hold the target with a tractor beam.
- Bring a gravity well projector within 50 km.
- Keep hitting it: each hit on the drive section during spool-up adds 1 s (estimate).

While a hostile ship spools, any side with an identified track sees a "spooling" warning and, at quality over 0.8, the exit bearing. It never learns the exit point.

For the player and AI the interface shows one reason when a jump is blocked (`no_plot`, `mass_shadow`, `tractor`, `alignment`, `no_power`, `drive_damaged`, `cooldown`) and the time left in the current state. A ship in transit stays listed in its fleet with its expected arrival, and orders given to it apply on arrival.

### Planning

A [battle plan](../../04-control/fleet/battle-planning.md) may include an arrival with a time and point. The planner shows the error circle and time window, and a group jump plots as one, sharing one error so formations arrive intact.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Alignment tolerance | 2° | 0.5 to 10° | estimate |
| Drive power draw while spooling | weapons group demand | 0.5 to 2× | estimate |
| Shadow radii, times and errors | tables above | ±80% | estimate |

## Data

```cpp
struct FtlDrive { FtlKind kind; FtlState state; float timer_s, plot_quality, health_frac;
                  DVec3 exit_point_m; Vec3 exit_heading; float exit_speed_mps; };
```

```json
{ "ftl": { "kind": "hyperdrive", "class": "fighter", "component": "hyperdrive" } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ship.ftl_plot` | ship or group, exit point, heading, speed, plot time | Starts a plot |
| `ship.ftl_engage` | ship or group | Spools and jumps when conditions hold |
| `ship.ftl_abort` | ship or group | Cancels before the jump |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/ftl` | State, timer, blocking reason, error estimate |
| `ship.ftl_spooling`, `ship.ftl_departed`, `ship.ftl_arrived` | Ship, point, error |
| `ship.ftl_failed` | Ship, reason |

## Performance

Negligible: a few checks per spooling ship per tick.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Shadow | Plot from inside 5 R | Refused with reason `mass_shadow` |
| Scatter | 10,000 seeded arrivals | Measured σ within 3% |
| Overlap | Exit inside a hull | Arrives clear, no contact impulse |
| Replay | Jump during a battle | Identical hash |

## Build steps

1. M7: State machine, hyperdrive, shadow, commands.
2. M7: Group jumps and planner error display.
3. M9: Warp drive and incidents.

## Sources

- None opened. Both drives are game rules loosely following their settings, from memory.
