---
title: Guided weapons
area: 02-simulation/weapons
milestones: [M3, M4, M9]
depends_on: [02-simulation/weapons/projectiles.md, 02-simulation/ship-systems/sensors.md]
status: draft
---

# Guided weapons

## Summary

Missiles and torpedoes are entities that fly with limited thrust and fuel, steer by augmented proportional navigation, see through a seeker that can lose or be fooled, and can be shot down. Capital torpedoes are large objects with their own hit points.

## Design

### Flight

A guided weapon has position, velocity, a facing, and a `Guided` component. It is moved by the weapons system, not Jolt, and is inserted into the [target grid](projectiles.md) so guns can hit it. It inherits the launcher's velocity.

Phases: `eject` (0.3 s, no steering) → `boost` → `homing` → `coast` (fuel out).

### Guidance

```text
r = p_target - p_missile          v = v_target - v_missile
omega = (r x v) / (r . r)                     line-of-sight rotation
Vc    = -(r . v) / |r|                        closing speed
a_cmd = N * Vc * (omega x r_hat)              proportional navigation
      + (N/2) * a_target_normal_to_line_of_sight       augmented term
a_cmd is clamped to a_lateral_max
```

`N` is 4. Proportional navigation with N = 3 is optimal for a target that does not manoeuvre; the augmented term covers one that does, and is only used when the sensor track gives a usable acceleration. If `Vc <= 0` the weapon points its thrust along `r_hat` instead. Before homing range, long-range torpedoes steer to the computed intercept point.

Fuel is a Δv budget. Both forward thrust and lateral steering spend it. With none left the weapon coasts in a straight line and can still hit.

### Seeker

| Type | Sees | Weakness |
| --- | --- | --- |
| Heat | Engine heat | Flares; poor head-on against cold targets |
| Auspex or radar | Returns from the hull | Chaff, jamming |
| Command | The launcher's track | Lost if the launcher loses its track |

The seeker has a cone (half-angle 45°), a range and a maximum tracking rate. Outside any of these it loses lock, holds its last solution for 2 s, then searches its cone and takes the strongest signal of the right side. It updates at 30 Hz.

### Countermeasures

A decoy is a short-lived point with a signature, ejected backwards at 30 m/s, burning 3 s. Every 0.2 s a seeker that sees a decoy rolls, on the weapon's own random stream:

```text
P(switch) = S_decoy / (S_decoy + S_target * resist)
```

`resist` is 1 for basic seekers, 4 for capital torpedoes. A jammer component reduces seeker range by its strength factor.

### Fusing and damage

Contact fuses use the swept test. Proximity fuses trigger at closest approach inside the radius, computed from the segment, not from tick samples. The warhead then enters the [armour](../defence-damage/armour-and-penetration.md) path, or damages by sphere for fragmentation.

### Salvos

A salvo order launches several weapons with a spread of approach points: each gets an offset angle around the line of sight, removed at 2 km from impact, so point defence faces several directions. Launch ticks can be set so different launchers arrive together.

### Capital torpedoes

A Warhammer ship torpedo is about 60 m long (estimate), with 600 hit points, a hull shape, an engine that can be shot out (then it coasts), and a warhead with a 30% chance to detonate when destroyed. It flies at 300 m/s to 40 km, 133 s, so there is real time to dodge, intercept or screen. Lunar prow tubes: 6 (estimate, count not found). Each does 40,000 every 90 s: 6 tubes = 2,670 per second if all hit.

Killing one takes 75 point defence hits or 4 light turbolaser hits. Point defence hit chance on it at 2 km with 4 mrad error: σ = 8 m, area 78 m², p = 1 − exp(−78 / (2π × 64)) = 0.18. One gun then does 0.18 × 10 × 8 = 14 per second, and the torpedo is inside 3 km for 10 s. About 5 guns are needed per torpedo, 30 for a salvo. See [point defence](point-defence.md).

## Parameters

| Weapon | Speed | Lateral accel | Burn | Hit points | Source |
| --- | --- | --- | --- | --- | --- |
| Proton torpedo | 600 m/s | 200 m/s² | 10 s | 30 | speed [baselines](../../00-foundation/baselines.md#weapons), rest tuned |
| Concussion missile (Falcon, Fury) | 900 m/s | 300 m/s² | 8 s | 15 | estimate |
| Capital torpedo | 300 m/s | 15 m/s² | 150 s | 600 | speed baselines, rest estimate |

A warhead can break several [layers of a shield](../defence-damage/shields/shield-net.md) with one hit (`layers` in `data/weapons.json`). That is what makes up for few shots and slow or no reloading; the numbers are set when they fly.

`N` = 4 (range 3 to 5, [JHU/APL](https://www.jhuapl.edu/sites/default/files/2024-09/29-01-Palumbo_Homing.pdf), [Wikipedia](https://en.wikipedia.org/wiki/Proportional_navigation)). Turn radius at full speed is v²/a: 1.8 km for the proton torpedo, 6 km for the capital torpedo, so agile targets can out-turn both.

## Data

```cpp
struct Guided { u32 target, launcher; u8 phase, seeker; float dv_left_mps, a_lat_max,
                lost_s, hp; DVec3 last_solution; RandomStream rng; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.launch_salvo` | `group`, `target`, `count`, `spread_deg`, `arrive_tick` | Launches a shaped salvo |
| `weapon.deploy_countermeasure` | `ship`, `kind`, `count` | Ejects decoys |
| `weapon.set_jammer` | `ship`, `on` | Switches jamming |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/guided?target=<id>` | Incoming weapons with time to impact |
| `weapon.missile_launched`, `weapon.lock_lost`, `weapon.decoyed` | Weapon, launcher, target |
| `weapon.intercepted` | Weapon, interceptor |

## Performance

Scene R4: up to 300 guided weapons, under 0.1 ms. Guidance at 60 Hz is a few vector operations; seeker searches are spread over ticks.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Crossing target | 200 m/s crossing, 4 km | Miss under 3 m |
| Manoeuvring target | 30 m/s² turn | Augmented version misses by less than plain |
| Fuel | Launch with no target | Coasts after 10 s ± 1 tick |
| Decoys | 1,000 seeded launches, equal signatures | Switch share matches formula ± 3% |
| Salvo timing | Two launchers, one arrival tick | Impacts within 0.5 s |

## Build steps

1. M3: Proton torpedo with proportional navigation, lock and fuel.
2. M4: Seeker limits, decoys, augmented term, proximity fuse.
3. M9: Capital torpedoes, hit points, salvo shaping.

## Sources

- [Palumbo and others, Modern homing missile guidance theory, JHU/APL](https://www.jhuapl.edu/sites/default/files/2024-09/29-01-Palumbo_Homing.pdf)
- [Proportional navigation, Wikipedia](https://en.wikipedia.org/wiki/Proportional_navigation)
