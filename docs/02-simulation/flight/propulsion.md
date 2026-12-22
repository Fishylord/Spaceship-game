---
title: Propulsion
area: 02-simulation/flight
milestones: [M1, M4, M5, M8]
depends_on: [02-simulation/flight/rigid-body-and-inertia.md, 02-simulation/ship-systems/power-and-heat.md, 00-foundation/baselines.md]
status: draft
---

## Summary

A ship moves only through parts: main engines, manoeuvring thrusters and torquers, each with a position, direction, limits, lag, health and power draw. Sizes are derived from baseline acceleration and turn rates. Fuel is tracked as mass and as a hazard, but does not run out in an ordinary battle.

## Design

### Actuators

| Kind | Gives | Notes |
| --- | --- | --- |
| Main engine | Force along its axis, at its nozzle | Throttle 0 to 1, reverse down to `-reverse_frac`, nozzle swing up to `gimbal_deg` |
| Thruster | Force along a fixed axis, at its position | Throttle 0 to 1, fast response |
| Torquer | Pure torque on three axes | Reaction wheel or gyro drive; small, but works with every thruster dead |

Force always acts at the actuator's position, so `torque = (p − c) × F` comes out of the same numbers. Nothing is faked: a dead engine on the left makes the ship pull.

### Response

```text
target = command · limit            limit = health_frac · power_frac · atmosphere_frac
u += clamp( (target − u) · dt / τ , −rate · dt , +rate · dt )
F  = u · F_max · axis(gimbal)
```

`τ` is the spool time constant from the [handling profile](handling-profiles.md), so all main engines of a ship share it. Thrusters use a quarter of the main engine `τ`. Nozzles swing at 90°/s on fighters and 3°/s on capitals. An engine that was shut down needs a restart time (fighters 2 s, capitals 30 s).

### Main engine sizes

Forward force is `mass × forward acceleration` from [baselines](../../00-foundation/baselines.md), with all mains at full.

| Ship | Total force | Layout | Per engine |
| --- | --- | --- | --- |
| TIE | 9e3 × 70 = 630 kN | 2 | 315 kN |
| X-wing | 1e4 × 60 = 600 kN | 4 | 150 kN |
| Falcon | 1e5 × 50 = 5 MN | 2 | 2.5 MN |
| Fury | 4e5 × 45 = 18 MN | 4 (estimate) | 4.5 MN |
| CR90 | 1e7 × 25 = 250 MN | 11 | 22.7 MN |
| Sword | 6e9 × 10 = 60 GN | 4 (estimate) | 15 GN |
| ISD | 4e10 × 8 = 320 GN | 3 main + 4 auxiliary | 93.3 GN and 10 GN |
| Lunar | 2.8e10 × 5 = 140 GN | 4 (estimate) | 35 GN |

A Star Destroyer on its four auxiliaries alone makes 40 GN, or 1 m/s².

### Thrusters and torque

Thrusters are sized by the larger of two needs: the translation acceleration in the handling profile, and the torque for its turn rate. Required torque is:

```text
α = ω_max / t_turn          τ_req = I_axis · α
```

| Ship (pitch) | I, kg m² | α, rad/s² | Torque |
| --- | --- | --- | --- |
| X-wing, 90°/s in 0.4 s | 1.46e5 | 3.93 | 575 kNm |
| CR90, 12°/s in 3 s | 1.96e10 | 0.0698 | 1.37 GNm |
| ISD, 1.5°/s in 12 s | 4.15e15 | 0.00218 | 9.06 TNm |

X-wing and CR90 inertia use a solid box `I = m(L² + h²)/12` (estimate); the ISD uses the wedge from [rigid body](rigid-body-and-inertia.md). A thruster couple at arms `d1` and `d2` gives `τ = F (d1 + d2)` with no net force.

| Ship | Arms | Couple force needed per end | Force installed per end for translation |
| --- | --- | --- | --- |
| X-wing | 5 m + 5 m | 575 kNm / 10 m = 57.5 kN | 600 kN up, 150 kN down |
| CR90 | 60 m + 60 m | 1.37 GNm / 120 m = 11.4 MN | 31 MN (62.5 MN lateral total) |
| ISD | 800 m + 350 m | 9.06 TNm / 1,150 m = 7.9 GN | 24 GN fore, 56 GN aft (80 GN total) |

Translation sets the size in every case, so turning has a margin of 2.6 or more. That margin is what lets a damaged ship still turn. The unequal ISD split puts net translation through the centre of mass.

Yaw and roll are sized the same way. Fighters need thrusters far out on the wings for roll: the X-wing needs 766 kNm, which is 70 kN at ±5.5 m.

Torquers supply 10% of the torque of the highest turn rate (estimate).

The table above is the torque of the highest allowed rate. The thrusters are sized for only a tenth of it (`thruster_turn_share`), plus translation. The rest has to come from the main engines.

### Turning with the engines

Decided with the user after the first flight ([D-026](../../00-foundation/decisions.md)): **how well a ship turns follows from where its engines sit.** Two effects, both worked out every tick from the engines that still work:

- **Push and pull.** Engines on one side push while those on the other reverse. The torque is thrust times distance from the centre of mass. Engines spread wide turn the ship left and right; engines stacked high turn it up and down; engines bunched together do neither.
- **Nozzle swing.** Each main engine can swing its push sideways by `gimbal_deg`. The torque is `F sin δ` times the distance behind the centre of mass, the same for both directions. It needs a running engine, so a ship under power turns better than a coasting one.

```text
spread     = clamp(level + reverse, reverse, (1 + reverse) / 2)      level: mean output now
α_push     = 2 · min(Σ torque one way, Σ torque the other way) · spread / I
α_swing    = Σ F · |output| · sin(gimbal) · arm / I
α          = min(highest rate / time to turn, α_push + α_swing + thrusters + gyros)
turn rate  = α · time to turn
```

| Ship | At rest: left and right, up and down | Under full push |
| --- | --- | --- |
| X-wing, engines ±1.15 m wide and ±0.7 m high | 87 and 67°/s | 90 and 90°/s, the highest allowed |
| Star Destroyer, one row ±170 m wide | 1.3 and 0.3°/s | 2.4 and 1.2°/s |
| X-wing with 3 engines, with none | 53°/s, 18°/s left and right | |

**Turns build up.** A turn starts at a small first step and grows for as long as it is asked for, reaching the full rate after `turn_build_s`. So a tap makes a small correction and holding on makes a full turn. The mouse aim builds up the same way. Letting go is not held back: the ship stops turning as fast as its engines can stop it.

```text
built += dt / turn_build_s      starts at 0.15, or at the rate the ship already has
rate   = full rate · built^1.5
```

| Ship | `turn_build_s` | Held for 0.2, 0.4, 0.6, 0.8, 1 s | A 0.1 s tap |
| --- | --- | --- | --- |
| X-wing | 0.9 | 12, 30, 53, 79, 88°/s | turns 0.9° |
| Star Destroyer | 10 | 0.03°/s after 1.6 s, of 1.4 | |

**Push over mass** decides speeding up and stopping: the thrust of the working engines over the ship's mass now, and their reverse thrust for braking. The handling values can only ask for less. The same X-wing at twice the mass gets half of both, and turns more slowly because its inertia doubles too.

To balance a ship, change in its ship file: `turn_build_s`, `reverse_frac`, `gimbal_deg`, engine positions and thrust, `thruster_turn_share`, `time_to_turn_s`, or the highest rates. `/ships/<id>/turning` and the inspector show what each part adds.

### Thrust loss and asymmetry

- Damage lowers `limit` in steps given by [component damage](../defence-damage/component-damage.md): degraded engines also get a slower `τ`.
- Low power lowers `power_frac` ([power and heat](../ship-systems/power-and-heat.md)).
- With rotation assist on, the [flight computer](flight-computer.md) cancels the torque. With it off, the ship turns.

X-wing losing one of four engines at 3 m right and 1.5 m up from the axis (estimate): yaw torque `150 kN × 3 = 450 kNm` over `I_yaw` = 2.31e5 gives 1.95 rad/s². Pitch torque 225 kNm over 1.46e5 gives 1.54 rad/s². Thrusters can cancel both, leaving 45 m/s² forward.

### Exhaust

Each main engine has a plume cone: length `L_p`, half angle 10°. Every 6 ticks, bodies and exposed components inside it take:

```text
heat flux  q(d) = q0 · ( r_n / (r_n + d tan θ) )²        q0 at the nozzle, r_n nozzle radius
push       F    = F_engine · throttle · min(1, A_target / A_plume(d))
```

The push uses the force interface; heat goes to damage as thermal damage. An X-wing 100 m behind a Star Destroyer main engine dies. Fighter plumes are 20 m and only matter in contact. A ship's own parts are excluded by the model data.

### Fuel

Fuel matters as mass, range and explosion risk, not as a battle timer.

- Burn rate `= fuel_capacity / endurance × throttle`. X-wing: 1,000 kg over 1,800 s is 0.56 kg/s (estimate).
- A dry X-wing is 10% lighter and 11% quicker.
- Empty tanks leave torquers only. Scenarios may start ships low on fuel.
- Hit tanks leak or burn: [component damage](../defence-damage/component-damage.md).

### Atmosphere hook

`atmosphere_frac` defaults to 1 and is written by [atmospheric flight](../../03-world/planets/atmospheric-flight.md) (intake, back-pressure, or repulsor behaviour). Aerodynamic forces are not propulsion.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Thruster spool | main τ / 4 | τ/8 to τ | estimate |
| Nozzle swing | fighters 15°, capitals 3° | 0 to 30° | tuned |
| Reverse push | fighters 50%, capitals 25% | 0 to 100% | tuned |
| Torquer authority | 15% of required torque | 5 to 30% | estimate |
| Fighter fuel mass | 10% of ship mass | 5 to 20% | estimate |
| Fighter endurance at full | 30 min | 10 to 120 min | estimate |
| Capital endurance at full | 3 days | 1 to 30 days | estimate |
| Plume half angle | 10° | 5 to 20° | estimate |
| X-wing and CR90 engine counts | 4 and 11 | fixed | [baselines, published facts](../../00-foundation/baselines.md#published-facts) |

## Data

```cpp
struct Engine   { Vec3 pos_m, axis; float force_max_n, tau_s, rate_per_s, gimbal_max_rad;
                  float command, output; Vec2 gimbal_rad; uint16_t component, group; };
struct Thruster { Vec3 pos_m, axis; float force_max_n, tau_s, command, output; uint16_t component; };
```

```json
{ "id": "engine_ul", "kind": "main", "at": { "right_m": -3, "up_m": 1.5, "fwd_m": -5 },
  "max_thrust_kn": 150, "reverse_frac": 0.5, "gimbal_deg": 15, "power_mw": 15, "plume_m": 20 }
```

A `thruster_set` entry expands into mirrored thrusters so a ship file does not list each one. Capital thrusters are grouped into at most 24 clusters for control; every cluster member can still be destroyed.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `helm.set_engine_enabled` | ship, engine or group, on | Shuts down or restarts engines |
| `helm.set_gimbal_lock` | ship, locked | Holds all gimbals at zero |
| `helm.set_engine_override` | ship, engine, throttle | Manual throttle for one engine; the computer works around it |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/engines/{eid}` | Command, output, limit and its cause, gimbal |
| `/ships/{id}/turning` | Turn rate now on each axis, and how much comes from push, swing, thrusters and gyros |
| `/ships/{id}/fuel` | Mass, fraction, burn rate, time left at present throttle |
| `engine.disabled`, `engine.restored` | Ship, engine, cause |
| `engine.fuel_empty` | Ship |
| `engine.plume_hit` | Source ship, target, flux |

## Performance

R4 has about 2,500 actuators. Updating them is under 0.1 ms. Plume tests run every 6 ticks against a spatial query, under 0.1 ms.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Baseline acceleration | Each ship, full throttle from rest, assist on | Within 2% of baselines after spool |
| Engine out, direct mode | X-wing loses its upper right engine, gimbals locked | Yaw 1.51 and pitch 1.08 rad/s² within 5% |
| Engine out, assisted | Same, assist on | Drift under 1°, acceleration 45 m/s² within 5% |
| Spool | Step command on each ship | 63% of output at τ within one tick |
| Plume | X-wing 100 m behind an ISD main at full | Destroyed within 3 s |
| Fuel | X-wing full throttle 1,800 s | Empties within 1% |

## Build steps

1. [x] M1: Engine and thruster components, response model, force output.
2. [x] M1: Torquers and fuel burn with mass update.
3. M4: Health and power limits, restart, thruster sets from ship files.
4. M5: Capital clusters and auxiliary engines, plumes.
5. M8: Atmosphere fraction hook.

## Sources

- Ship masses, accelerations and engine counts: [baselines](../../00-foundation/baselines.md).
- Actuator and plume models: from memory; values are estimates.
