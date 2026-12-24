---
title: Sensors
area: 02-simulation/ship-systems
milestones: [M3, M4, M6, M7]
depends_on: [00-foundation/architecture.md, 02-simulation/ship-systems/power-and-heat.md]
status: draft
---

## Summary

Nothing knows a target's true state except physics. Sensors turn signatures into tracks with error and quality, and fire control, AI and the player all work from those tracks. Line of sight, distance, emissions and jamming decide how good they are.

## Design

### Built in M3

Six times a second each side finds out what it sees. The range follows the sizes of both ships and how fast the other one goes:

```text
r = 53 km · (own radius / 10 m)^0.08 · (its radius / 10 m)^0.08 · (0.9 at rest to 1 at full speed)
```

| Pair | Range |
| --- | --- |
| Fighter and fighter | 51 km |
| Fighter and Star Destroyer | 75 km |
| Two Star Destroyers | 111 km |

Battles start 6 to 20 km apart, so nothing is hidden there. The range only keeps teams from shooting at each other's starting places. Hulls hide nothing. Within 0.7 of the range type and course are known; up to 1.5 times the range there is a weak signal with a rough place. A lost ship is remembered for 45 s. A side shares all it sees, and guns, pilots and orders use only that. The values are in `data/weapons.json` under `sight`. The rest of this document is the plan for M4 and later.

### Signatures

Each ship has:

- **Thermal:** radiated heat from [power and heat](power-and-heat.md), so running hard or venting shows.
- **Reflective:** cross-section `σ` in m² (ship file), for active sensors.
- **Emission:** its own active sensor or jammer, detectable at twice the range it is useful.

### Detection

```text
passive:  r_det = r_ref · sqrt( P_radiated / P_ref )      r_ref = 40 km at P_ref = 10 MW
active:   r_det = r_ref · ( σ / σ_ref )^(1/4)             r_ref = 100 km at σ_ref = 50 m²
snr = (r_det / r)^n / (1 + J)                             n = 2 passive, 4 active
```

Examples: an X-wing at full power is seen passively at 40 km, a Star Destroyer (2.67 GW) at 650 km. Actively, a Star Destroyer (600,000 m², estimate) is seen at about 1,050 km. Detection needs `snr ≥ 1` and line of sight.

**Jamming:** `J = Σ j_k (r_j / r_k)²` over hostile jammers in the sensor's facing, so jamming weakens with distance and close range burns through.

### Line of sight

Test in this order and stop at the first block:

1. Planets and moons: ray against sphere (terrain only near the surface).
2. Asteroids: ray against the rock grid from [asteroids](../../03-world/space/asteroids.md), rocks over 20 m.
3. Capital hulls: Jolt ray cast.

Debris clouds and engine plumes add to `J` and do not block. Results are cached per pair for 0.5 s.

### Tracks

Each observer-target pair with contact holds a track. Sides on a datalink share the best measurement of each target.

```text
quality target = clamp( log10(snr) / 2, 0, 1 )          q moves towards it, rising over 1 s, falling over 3 s
σ_pos = r · σ_angle / sqrt(snr)
measurement = true position + noise(σ_pos)              seeded stream per sensor
filter: alpha-beta-gamma on position, velocity, acceleration at 10 Hz
```

Between updates the track is extrapolated. On losing sight it coasts, with `σ_pos(t) = σ_pos + σ_vel t + ½ a_max t²`, and drops after 30 s.

| q | Level | Player sees | Weapons may |
| --- | --- | --- | --- |
| Under 0.2 | Bearing | A direction marker | Nothing |
| 0.2 to 0.6 | Track | Position marker with error circle, size class | Fire in manual or area modes |
| Over 0.6 | Identified | Ship type, facing, shield and damage state, inspector | Aimed fire, subsystem targeting |

### Lead error

Fire control gets `Track { pos, vel, accel, σ_pos, σ_vel, q, age }`. Error at impact is about:

```text
e = sqrt( σ_pos² + (σ_vel · t_flight)² + (½ a_target · t_flight²)² )
```

At 2.5 km a fighter bolt takes 1.67 s. A good dogfight track (`σ_angle` 5 mrad, `snr` 256) has `σ_pos` 0.8 m. With `σ_vel` 1 m/s the sensor part is 1.9 m, inside an X-wing's half span of 5.5 m. A target jinking at 30 m/s² adds 42 m: that is how pilots dodge. Turret solutions are in [fire control](../weapons/turrets/fire-control.md); guided weapons use their own seeker built from the same rules ([guided weapons](../weapons/guided-weapons.md)).

### Damage and power

Range scales with `sqrt(health_frac · power_frac)`. Losing the main sensor leaves eyes: a passive visual sensor with 10 km range that cannot be jammed. A ship without its own track can fire on a datalink track with `q` capped at 0.6.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Passive reference range | 40 km at 10 MW | 10 to 200 km | tuned |
| Active reference range | 100 km at 50 m² | 20 to 500 km | tuned |
| `σ_angle` fighter, capital | 5 mrad, 1 mrad | 0.1 to 20 | estimate |
| Track update | 10 Hz | fixed | [conventions of the tick](../../00-foundation/architecture.md#the-tick) |
| Coast time | 30 s | 5 to 120 s | estimate |
| Line of sight cache | 0.5 s | 0.1 to 1 s | estimate |
| Warhammer range scale | 1.0 here | with D-010 | [decisions](../../00-foundation/decisions.md) |

## Data

```cpp
struct Sensor { SensorKind kind; float ref_range_m, sigma_angle_rad, power_frac;
                Vec3 facing; float arc_rad; bool active; };
struct Track  { EntityId target; DVec3 pos_m; Vec3 vel_mps, accel_mps2;
                float sigma_pos_m, sigma_vel_mps, quality; uint64_t last_seen_tick; };
struct Signature { float thermal_w, cross_section_m2, emission; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `sensor.set_mode` | ship, passive or active | Active sees further and can be seen further |
| `sensor.set_jammer` | ship, on, bearing | Jams one sector |
| `sensor.set_datalink` | ship, on | Shares and receives tracks |
| `sensor.scan` | ship, target | Focuses on one contact: quality rises 3 times faster, others slower |
| `sensor.designate` | ship or side, target, priority | Marks a target in the shared list |
| `sensor.reveal` | side, on | Test and spectator aid: perfect tracks; logged |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/sensors/tracks` | Tracks, filterable by side, range, quality |
| `/sides/{side}/picture` | The fused datalink picture |
| `/ships/{id}/signature` | Present signature and who detects it |
| `sensor.contact_gained`, `sensor.contact_lost` | Observer, target, reason |
| `sensor.identified` | Observer, target, type |

## Performance

R4: about 120 observers and 200 targets including torpedoes, 24,000 pairs at 10 Hz spread over 6 ticks. Range rejection first, line of sight from cache. Budget 0.3 ms per tick.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Range | X-wing full power, no noise | Detected between 39 and 41 km |
| Occlusion | Target passes behind a planet | Contact lost and regained at the computed times within 0.5 s |
| Track accuracy | Fighter at 2.5 km, constant velocity | RMS position under 2 m, velocity under 3 m/s after 3 s |
| Jamming | Jammer on, closing from 100 km | Burn-through at the computed range within 5% |
| Determinism | Same seed replayed | Identical tracks |
| Honesty | AI code audit test: hide a target | AI behaviour does not change until a sensor sees it |

## Build steps

1. [x] M3: What each side sees, by range and size; guns, pilots and orders use only that.
2. M4: Signatures, ranges, noise, filter, quality levels.
3. M6: Datalink, designation, jamming.
4. M7: Asteroid and planet occlusion.

## Sources

- Radar fourth-root range law and alpha-beta filtering: from memory. All ranges are game values.
