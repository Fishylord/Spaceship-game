---
title: Flight computer
area: 02-simulation/flight
milestones: [M1, M3, M6]
depends_on: [02-simulation/flight/propulsion.md, 02-simulation/flight/rigid-body-and-inertia.md, 00-foundation/architecture.md]
status: draft
---

## Summary

The flight computer turns a `HelmIntent` into actuator commands: an outer guidance step produces a desired force and torque, and a bounded weighted least squares allocator shares it between engines, thrusters and torquers within their limits. Player, AI, scripts and Claude use the same intent, so none of them can do anything the ship cannot.

## Design

### Pipeline (60 Hz, tick step 3)

```text
HelmIntent ─> mode/autopilot ─> wanted velocity and rate ─> wanted force and torque ─> allocator ─> commands
```

Who holds `helm` is decided by [control authority](../../00-foundation/architecture.md#who-is-in-control).

### Intent

One struct with a mode: `manual` (stick values) or an autopilot mode with a target. A player fills it from [input bindings](../../04-control/piloting/input-and-bindings.md), an AI pilot writes it at 10 Hz, a plan writes it from its current step. The autopilot modes run at 60 Hz here, so a 10 Hz brain still flies smoothly.

### Assist switches

| Switch | On | Off |
| --- | --- | --- |
| Rotation assist | Stick sets turn rate; torque is balanced | Stick drives thrusters; throttle goes evenly to the mains; asymmetry turns the ship |
| Translation assist (drift cancel) | Stick and throttle set velocity; sideways drift is removed | Stick and throttle set force; the ship coasts |
| Speed limit | Wanted speed is capped at the profile limit or lower | No cap |

Drift means rotation assist on and translation assist off: turn the nose and keep flying the old way.

### Loops

```text
rate:      α = clamp( k_ω (ω_cmd − ω), ±α_max )         α_max = ω_max / t_turn
           τ_des = I α + ω × (I ω) − τ_external

velocity:  a = clamp( k_v (v_cmd − v), profile limits per body axis )
           F_des = m a − m g − F_external

attitude:  θ, n = axis-angle of q_target · q⁻¹
           ω_cmd = n · min( ω_max, k_θ θ, sqrt(1.6 α_max θ) )
```

The square-root term is a braking curve with 20% in reserve. `k_ω = min(8, 1/(4 τ_thruster))` keeps the loop slower than the actuators: 8/s for an X-wing, 0.33/s for a Star Destroyer. `g`, `F_external` and `τ_external` are last tick's values from the force interface.

Velocity is always relative to a [flight reference](../../03-world/space/gravity-and-orbits.md#flight-reference-and-orbital-speeds). It is chosen automatically: the ground or air when low, a circular orbit higher up, the star in deep space. The pilot can lock it to a ship or body instead (`helm.set_reference`).

### Allocation

Each actuator `i` is one column `B_i = (force; torque)` at full output, with torque about the current centre of mass. A gimballed engine adds two more columns for sideways force, bounded by `±F sin δ` at present throttle. A torquer is three columns. Rows are divided by the ship's nominal force and torque so both are dimensionless.

```text
minimise   ‖W_u u‖² + γ ‖W_v (B u − d)‖²      subject to  u_min ≤ u ≤ u_max
W_v = 1 for force rows, 3 for torque rows     γ = 1000
```

`u_max` carries health and power limits. Disabled actuators drop out. `W_u` is 1 for thrusters, lower for mains and higher for torquers, so torquers are used last.

**Solver:** active set, as in Härkegård's weighted least squares method. With `F` the free set and `D = W_u⁻²`, each iteration solves only a 6×6 system, however many actuators there are:

```text
y   = ( B_F D_F B_Fᵀ + (γ W_v²)⁻¹ )⁻¹ ( d − B_fixed u_fixed )
u_F = D_F B_Fᵀ y
```

1. If `u_F` breaks a bound, step towards it until the first bound is hit, and fix that actuator.
2. Otherwise check the sign of the gradient on fixed actuators. Release the worst one, or stop if none is wrong.

Start from last tick's active set. Every iterate is inside bounds, so stopping at the cap is safe. Arithmetic is double precision, in a fixed order.

A throwaway test (24 random actuators, 3,000 changing demands) matched a reference optimum to 2e-16 relative cost, with 10 iterations on average, 33 at the 99th percentile and 45 worst. Real layouts are more regular (estimate). Cost is about 1,500 floating point operations per iteration.

Why not a pseudo-inverse with clipping or redistribution: it is cheap but only approximate at the limits, which is where a damaged ship lives.

### Saturation and degraded modes

Report wanted and achieved force and torque every tick. When the difference exceeds 5% on an axis, flag it saturated; the HUD shows which way the ship cannot push, and AI reads the same query.

When actuators change (damage, power), probe the envelope: run the allocator for a large demand along each of 12 signed axes. Then:

- `α_max` and acceleration limits become the smaller of profile and envelope, so the braking curves stay correct.
- If torque cannot be balanced at full thrust, the torque weight makes the allocator give up forward thrust first.
- With no thrusters, torquers turn the ship slowly. To stop, the autopilot flips and uses the mains.
- With no torque at all, the computer stops rate control and reports `helm.lost`.

### Stopping and arriving

```text
stop distance  d = v τ_spool + v² / (2 a_brake)
```

`a_brake` is the better of reverse thrust, or a flip with main engines when `v·T180 + v²/2a_fwd < v²/2a_rev`. See the figures in [handling profiles](handling-profiles.md).

### Autopilot

| Mode | Method |
| --- | --- |
| Hold position (station keeping) | Target velocity zero relative to reference, plus position correction `v = k_p e`, capped by `sqrt(1.6 a e)` |
| Match velocity | Velocity loop to the target's velocity |
| Face target | Attitude loop to the line of sight or a lead point |
| Go to point | Speed `min(limit, sqrt(1.6 a_brake · distance))` along the line; avoidance bends the direction |
| Arrive at time and heading | Trapezoid profile below |
| Orbit | Tangential speed `v ≤ sqrt(0.7 a_lat r)`, plus radial correction |
| Formation slot | Follow the slot state below |

**Timed arrival.** Given distance `D`, time `T`, start speed `v0`, end speed `vf`, acceleration `a` and braking `b`, the cruise speed `vc` is the smaller root of:

```text
−k vc² + (T + v0/a + vf/b) vc − (v0²/2a + vf²/2b + D) = 0        k = 1/2a + 1/2b
```

This form assumes `vc ≥ v0` and `vc ≥ vf`; otherwise swap the sign of that leg. No root or `vc` over the limit means the ship will be late: report it and give the earliest time. Replan every second. The final heading turn starts `T_turn` before arrival.

**Formation slot.** With leader position, rotation `R`, rate `ω` and slot offset `r`:

```text
p = p_L + R r      v = v_L + ω × (R r)      a = a_L + α × (R r) + ω × (ω × (R r))
command = a + k_p (p − own) + 2 sqrt(k_p) (v − own_v)
```

A slot 2 km from a Star Destroyer turning at 1.5°/s moves at 52 m/s relative to it, so [formations](../../04-control/fleet/formations.md) must check that followers can do that.

Collision avoidance for go-to and formation modes is a velocity adjustment from the nearest predicted contacts; pilot choices belong to [pilot AI](../../04-control/ai/pilot-ai.md).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `γ` | 1000 | 100 to 1e6 | tuned |
| Torque row weight | 3 | 1 to 10 | tuned |
| Iteration cap | 24 | 8 to 50 | tuned |
| `k_θ` | k_ω / 3 | k_ω/8 to k_ω/2 | estimate |
| Braking reserve | 20% | 10 to 40% | estimate |
| Saturation threshold | 5% | 1 to 20% | estimate |
| Helm handover blend | 0.5 s | fixed | [architecture](../../00-foundation/architecture.md#who-is-in-control) |

## Data

```cpp
struct HelmIntent { HelmMode mode; Vec3 turn, translate; float throttle;
                    EntityId target, reference; DVec3 point_m; Vec3 heading;
                    float range_m; uint64_t arrive_tick; uint8_t assists; };
struct FlightComputer { uint8_t assists; float speed_limit_mps; ActiveSet warm;
                        float wanted[6], achieved[6], envelope[12]; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `helm.set_throttle` | ship, value −1 to 1 | Forward speed or force |
| `helm.set_turn` | ship, pitch, yaw, roll | Turn rate or thruster demand |
| `helm.set_translation` | ship, right, up, forward | Sideways and vertical demand. With drift cancel on, full input asks for 25% of the speed limit; with it off, full force |
| `helm.set_assist` | ship, rotation, translation, limiter | Switches the three assists |
| `helm.set_speed_limit` | ship, speed_mps | Lowers the cap |
| `helm.set_reference` | ship, target | Frame for velocity |
| `helm.stop` | ship | Brakes to rest in the reference frame |
| `helm.hold_position` | ship, point | Station keeping |
| `helm.match_velocity` | ship, target | Matches velocity |
| `helm.face` | ship, target or direction, lead; yaw or pitch to turn by key on that axis | Turns and holds |
| `helm.go_to` | ship, point, end_speed, arrive_tick, heading | Flies there, optionally on time |
| `helm.orbit` | ship, target, range_m, plane | Circles the target |
| `helm.follow_slot` | ship, leader, offset | Holds a relative slot |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/helm` | Intent, mode, assists, controller |
| `/ships/{id}/helm/authority` | Wanted, achieved and envelope on six axes |
| `/ships/{id}/helm/prediction` | Stop distance, time to target, estimated arrival |
| `/ships/{id}/helm/eta` | `eta(goal position, goal heading, arrival speed, limits)`: travel time from the same motion profile the autopilot flies. [Battle planning](../../04-control/fleet/battle-planning.md#arrival-time) must use this |
| `/ships/{id}/helm/envelope` | Available acceleration and turn rate per axis now, including damage, power, air and gravity |
| `helm.saturated` | Ship, axis, shortfall |
| `helm.arrived`, `helm.arrival_late` | Ship, error in time and distance |
| `helm.lost` | Ship, cause |

## Performance

In R4, 115 computers at about 5 µs each is 0.6 ms of single-core work, under 0.1 ms spread across jobs. Budget 0.6 ms of CPU time. Envelope probes run only on change.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Allocator optimum | 10,000 random demands against a brute reference | Cost within 1e-6 relative |
| Turn step | Each ship, full pitch stick | 90% of rate within 1.2 × time to turn, overshoot under 3% |
| 180° turn | `helm.face` behind, each ship | Within 10% of the profile table |
| Stop | Each ship from limit speed | Distance within 5%, no reversal over 1 m/s |
| Timed arrival | 3 ships, 20 km, same arrive tick | All within 1 s and 100 m |
| Formation | 12 fighters on a turning corvette, 60 s | Error under 10 m |
| Damage | Remove half the thrusters at random, 100 seeds | No oscillation; reported envelope within 10% of measured |

## Build steps

1. [x] M1: Rate and velocity loops, allocator, throttle and turn commands.
2. [x] M1: Assist switches and saturation query.
3. M3: Match, hold, go to; envelope probing. Face and stop were built in M1, since mouse aiming uses them.
4. M6: Timed arrival, orbit, slot following, avoidance.

## Open questions

- Should atmospheric control surfaces be extra allocator columns? The interface allows it; [atmospheric flight](../../03-world/planets/atmospheric-flight.md) decides.

## Sources

- [Petersen and Bodson, Constrained quadratic programming techniques for control allocation](https://my.eng.utah.edu/~bodson/pdf/Constrained%20Quadratic%20Programming%20Techniques%20for%20Control%20Allocation.pdf): compares pseudo-inverse, fixed point, active set and interior point; reports Härkegård's weighted least squares as the most efficient active set method.
- Härkegård, "Efficient active set algorithms for solving constrained least squares problems in aircraft control allocation", CDC 2002: from memory.
- [Star Citizen: Flight model and input controls](https://api.star-citizen.wiki/comm-links/13951): layered control over real thrusters, automatic banking, damage moving the centre of mass.
- [FreeSpace Open physics.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/physics/physics.cpp): the arcade alternative, exponential damping towards wanted velocity, not used here.
