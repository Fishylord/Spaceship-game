---
title: Gravity and orbits
area: 03-world/space
milestones: [M7, M8]
depends_on: [03-world/space/scale-and-frames.md, 02-simulation/flight/rigid-body-and-inertia.md, 02-simulation/flight/propulsion.md]
status: draft
---

## Summary

One body pulls on each ship at a time: the innermost sphere of influence that contains it. The sim integrates gravity in double precision with velocity Verlet at 60 Hz. Star Wars ships can cancel weight with repulsorlifts; Warhammer 40k ships hold themselves up with thrust or stay in orbit.

## Design

### Which bodies pull

Sphere of influence, not summed gravity. With planets fixed in place, summing the star's pull would drag ships away from a planet that never follows. With one dominant body the result is what a real free-falling system would show, apart from tides.

```text
r_soi = a * (m / M_parent)^(2/5)
Earth-like planet round a sun:  925,000 km
Moon round that planet:          66,000 km
```

The pull is chosen per ship: deepest body whose sphere contains it, else the star. At the moon's boundary the acceleration jumps by 0.0011 m/s², which is smaller than any thruster and is left unsmoothed.

```text
a_g = -mu * r_vec / |r_vec|^3           Earth-like mu = 3.986004e14 m³/s²
below the surface radius:  mu * r_vec / R^3 (never infinite)
```

Ships do not pull on each other. Tides and gravity-gradient torque are ignored: on a 1.6 km ship at 400 km altitude the difference end to end is under 0.005 m/s². Oblateness is ignored. Planet spin is included through the rotating frame.

### Integration

```text
x1 = x + v*dt + 0.5*a(x)*dt²
v1 = v + 0.5*(a(x) + a(x1))*dt + a_other*dt      a_other = thrust, drag, lift for the tick
```

Gravity is evaluated per body at the centre of mass, inside the force gathering step of [flight](../../02-simulation/flight/README.md). Projectiles, torpedoes, bombs and debris use the same function. Energy bolts and beams ignore gravity; shells, torpedoes, bombs and fragments obey it.

### Measured drift

Throwaway Python test: circular orbit 400 km up (7,672.6 m/s, period 92.4 min), 24 simulated hours (15.6 orbits), compared with the exact solution.

| Method | Step | Largest radius error | Position error at 24 h |
| --- | --- | --- | --- |
| Semi-implicit Euler, f64 | 1/60 s | 64 m | 241 m |
| Semi-implicit Euler, f32 velocity (what Jolt would do) | 1/60 s | 159 m | 5,589 m |
| Velocity Verlet, f64 | 1/60 s | 0.0012 m | 0.08 m |
| RK4, f64 | 1/60 s | 0.000003 m | 0.00002 m |
| Velocity Verlet | 1 s | 4.3 m | 286 m |
| Velocity Verlet | 10 s | 435 m | 28.6 km |
| RK4 | 10 s | 0.007 m | 0.5 m |
| RK4 | 60 s | 28 m | 2.3 km |

So: velocity Verlet with f64 velocity every tick. Time acceleration runs more of the same ticks and gives identical results. Only `world.advance_coast` uses a longer step, RK4 at 10 s.

### Orbit prediction lines

A query, not a simulation change. RK4 with a step of `min(10 s, 0.01 * r / v)`, up to 2,000 points or one orbit, assuming no thrust, or a planned burn supplied by the planning view. Drag is included below 100 km. The line ends at a surface or sphere-of-influence change, and the query returns apoapsis, periapsis, period and time to impact. One line costs well under 0.5 ms; 100 ships are refreshed over 10 frames.

### Holding altitude

| Way | Cost | Notes |
| --- | --- | --- |
| Orbit | None | 7.67 km/s at 400 km; 3.07 km/s at 35,786 km |
| Hover by thrust | `m * (g - v_h²/r)` of upward force | Draws power and heat all the time |
| Repulsorlift | Power only | Star Wars |
| Aerodynamic lift | Forward speed | Only in air |

Weight at 400 km is still 8.69 m/s². A ship that is slow there falls. Upward thrust comes from the [handling profiles](../../02-simulation/flight/handling-profiles.md#profiles):

| Ship | Upward thrust | Can hover at 1 g by thrust |
| --- | --- | --- |
| X-wing | 120 m/s² | Yes, easily |
| Fury | 60 m/s² | Yes |
| CR90 | 10 m/s² | Only just (1 g is 9.81), with nothing left to climb; uses repulsors |
| Sword frigate | 2.5 m/s² | No; nose-up gives 10 m/s², barely |
| Star Destroyer | 2 m/s² | No, needs repulsors |
| Lunar cruiser | 1.25 m/s² | No, not even nose-up (5 m/s²) |

This is kept on purpose. 40k capital ships fight from orbit. A Lunar cruiser that loses orbital speed low down is lost.

### Repulsorlift

A ship component that pushes along local "up" at the centre of mass, cancelling up to its rating:

```text
F = m * g_local * min(command, capacity(h)) * health_frac
capacity(h) = 1 up to h_full, falling linearly to 0 at h_max
damping: extra -c * v_up, c = 0.5 1/s, so hovering settles
```

It gives no sideways force. Damage removes capacity and the ship sinks; losing all of it above ground is a fall. Power draw is set with [power and heat](../../02-simulation/ship-systems/power-and-heat.md). Warhammer ships have none, except small skimmers if ever added.

### Flight reference and orbital speeds

The assist speed limit needs something to measure speed against. In a surface region it is the ground. Higher up it is the flight reference: a circular orbit at the ship's altitude, or a chosen ship. Without this rule, assist would brake an orbiting fighter from 7.7 km/s and drop it. This is an interface requirement on [flight computer](../../02-simulation/flight/flight-computer.md).

### Gravity wells as tactics

- **Mass shadow.** FTL cannot engage inside `ftl_block_radius` of a body (default 2 planet radii from the centre). Fleeing ships must climb out first.
- **Interdictor.** A ship component creating a `GravitySource` with `pull = false` and a radius. It blocks FTL and pulls ships out of it, without moving anything else. Its reactor draw and destruction matter as targets. Rules are in [FTL](../../02-simulation/ship-systems/ftl.md).
- **High ground.** Bombs and torpedoes dropped from orbit gain speed; climbing shots lose it. A ship with dead engines in low orbit keeps orbiting, but one hovering falls.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `mu` | 3.986004e14 | per body | estimate |
| `ftl_block_radius` | 2 planet radii | 1.2 to 10 | estimate |
| `repulsor_h_full_km` | 50 | 1 to 200 | estimate |
| `repulsor_h_max_km` | 300 | above h_full | estimate |
| `repulsor_damping` | 0.5 1/s | 0.1 to 2 | estimate |
| `predict_max_points` | 2,000 | 200 to 10,000 | estimate |

## Data

```cpp
struct GravitySource { double mu; double radius_m; double soi_m; bool pull; double ftl_block_m; };
struct Repulsor      { float capacity_frac, command_frac, h_full_m, h_max_m, health_frac; };
```

```json
{ "lift": { "type": "repulsor", "h_full_km": 50, "h_max_km": 300 } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.set_gravity` | `body`, `mu` | Changes a body's strength (tests, scenarios) |
| `world.set_interdiction` | `ship`, `on`, `radius_km` | Switches a ship's gravity well |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/gravity/at` | Given a position: acceleration, dominant body, FTL blocked |
| `/world/orbit/{ship}` | Predicted points, apoapsis, periapsis, period, time to impact |
| `world.soi_changed` | Ship, old body, new body |
| `world.impact_predicted` | Ship, body, seconds to impact (raised once under 60 s) |

## Performance

Scene R7: gravity for 25 ships and 5,000 shots under 0.1 ms per tick (one square root each, job system). Prediction runs on render-side copies, under 1 ms per frame.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Orbit 24 h | 400 km circular orbit, 5,184,000 ticks | Radius stays within 1 m (M7 exit) |
| Time speed | Same at 1× and 4× | State hashes identical |
| Energy | Ellipse 200 by 2,000 km, 24 h | Energy change < 1e-9 relative |
| Hover | Star Destroyer with repulsor at 5 km | Altitude within 1 m after 60 s |
| Repulsor loss | Set health to 0 | Falls at 9.8 m/s² within 1% |
| Prediction | Predict 30 min, then simulate | End points within 10 m |

## Build steps

1. M7: `GravitySource`, sphere-of-influence choice and velocity Verlet.
2. M7: orbit test and prediction query.
3. M7: interdiction and FTL block query.
4. M8: repulsorlift and flight reference.

## Sources

- Orbit and sphere-of-influence formulas: from memory. Drift figures: own Python test.
- [Jolt architecture](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md)
