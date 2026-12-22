---
title: Ground-level combat
area: 03-world/planets
milestones: [M8, M10]
depends_on: [03-world/planets/terrain.md, 03-world/planets/atmospheric-flight.md, 02-simulation/weapons/projectiles.md, 04-control/ai/pilot-ai.md]
status: draft
---

## Summary

Ships fight at 50 m and below at 100 to 400 m/s, with terrain that hides, collides and deforms. Ground turrets and shield generators are ships that cannot move. Blast, dust and craters are simulation events with effects on top.

## Design

### Flying low

At 400 m/s a ship covers 6.7 m a tick and 1.6 km in 4 s. An X-wing pulling 120 m/s² needs a turn radius of 1.3 km. So help looks far ahead.

**Terrain warning.** At 10 Hz per ship, sample the height under the predicted path for the next 6 s (32 samples). Compute time to impact and the upward acceleration needed to clear it by the margin. Warn when time is under 3 s or the need exceeds 70% of what is available.

**Terrain following.** An optional helm assist mode: hold a set height (30 to 500 m) above the highest ground in the look-ahead, by adjusting pitch and vertical thrust. It is an assist inside [flight computer](../../02-simulation/flight/flight-computer.md); this document supplies the profile. It never overrides full manual input unless "pull up" protection is switched on.

**Canyons.** Clearance to walls comes from the same sweep service used for rocks.

### What AI gets

[Pilot AI](../../04-control/ai/pilot-ai.md) receives: height profile along a heading, safe altitude for a route, line of sight between points, and terrain-masked routes (A* on a 100 m height grid of the battle area, cost by exposure to known ground guns). AI obeys the same load limits as the player. Its margin depends on skill: 30 m for aces, 80 m for rookies.

### Line of sight

`/world/los` ray-marches terrain (max-height pyramid), structures, rocks, hulks and, for optical use, cloud and dust depth. Turrets, ground guns and sensors all use it. A fighter behind a ridge cannot be shot or locked by direct-fire weapons; guided weapons need their own [guidance](../../02-simulation/weapons/guided-weapons.md) to climb over.

### Ground defences

A ground turret, missile battery or shield generator is a ship file with no engines and a fixed `Transform` in the surface frame. It gets turrets, fire control, power, damage and control authority from the existing systems, so nothing new is needed. Theatre shields are large [deflector](../../02-simulation/defence-damage/shields/deflector.md) or [void](../../02-simulation/defence-damage/shields/void.md) domes: they stop shots and bombs from outside; slow fighters (under a shield speed set by the shield document) can fly in underneath to attack the generator.

### Weapons near the ground

- Energy bolts and lances fly straight. Shells, bombs, torpedoes and fragments follow gravity and drag.
- Air weakens energy weapons: multiply damage by `exp(-column / C)`, where `column` is air mass crossed and `C` is five sea-level columns. Straight down from space this gives 0.82.
- **Strafing** is normal cannon fire. The HUD shows where shots meet the ground.
- **Bombing** uses a ballistic prediction query: release point for a target (computed release), or impact point for an immediate release (continuous pipper). It includes wind and drag.
- **Orbital bombardment.** A Star Destroyer fires from low orbit at fixed targets or a marked area. From 200 km a 3,000 m/s bolt takes 67 s and baseline turbolaser ranges (15 km) do not reach. Proposed: a bombardment fire mode in the [weapons](../../02-simulation/weapons/README.md) documents with 10,000 m/s bolts (20 s), accuracy that spreads with range, and no use against moving ships. Planetary shields must be broken first.

### Blast in air

Explosions create a blast wave only where air exists. Peak overpressure from the Kinney-Graham fit:

```text
Z = R / W^(1/3)         R in m, W in kg of TNT (4.184 MJ per kg)
P/P0 = 808*(1+(Z/4.5)²) / sqrt((1+(Z/0.048)²) * (1+(Z/0.32)²) * (1+(Z/1.35)²))
Z = 1: 10 times ambient.  Z = 5: 0.29.  Z = 10: 0.099.
P0 = local air pressure.  Scale W by rho/rho0.
```

The wave front moves at about the speed of sound (supersonic near the centre). Bodies and components are hit when it arrives: `impulse = 0.5 * P * A_facing * t_pos`, with `t_pos = 1.2 ms * W^(1/3)` (estimate). This pushes light ships, breaks exposed parts and rattles the camera. In vacuum there is no wave, only fragments and radiation. Terrain between source and target blocks most of it (90% reduction, one ray).

### Dust and smoke

Impacts, crashes, blasts and low passes (under 20 m, over 100 m/s) raise dust by surface type. The sim keeps **obscurant volumes**: spheres with density, radius growth, wind drift and lifetime (20 to 120 s), used in line of sight like cloud. At most 256; the oldest merges into a neighbour. The GPU draws far richer particles from the same events.

### Craters: deformation or decals

Both, by size. A blast that would dig 2 m radius or more adds a real [crater stamp](terrain.md#craters-and-stamps): it gives cover, wrecks a runway and matches physics. Smaller hits and scorch marks are decals, kept in a ring buffer of 8,000. Bolts digging real holes everywhere would cost collision rebuilds for no gameplay.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `warn_time_s` | 3 | 2 to 6 | estimate |
| `follow_alt_m` | 60 | 30 to 500 | estimate |
| `air_column_scale` | 5 sea-level columns | 2 to 20 | tuned |
| `blast_block_frac` | 0.9 | 0.5 to 1 | estimate |
| `max_obscurants` | 256 | 64 to 1,000 | estimate |
| `crater_min_r_m` | 2 | 1 to 10 | estimate |

## Data

```cpp
struct Obscurant { dvec3 pos_m; float radius_m, growth_mps, density; uint32_t end_tick; };
struct BlastWave { dvec3 pos_m; float w_tnt_kg; uint32_t start_tick; };
```

```json
{ "structure": "ion_battery", "ship_file": "ground/ion_battery", "lat_deg": 12.5, "lon_deg": 40.1 }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.detonate` | `pos`, `tnt_kg` | Test or scripted explosion with blast, dust and crater |
| `world.add_obscurant` | `pos`, `radius_m`, `duration_s` | Places smoke or dust |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/los` | Clear or blocked, first blocker, optical transmission |
| `/world/terrain/profile` | Heights along a path |
| `/world/predict_ballistic` | Impact point and time for a release state |
| `/world/terrain/route` | Masked route between two points |
| `world.blast_started` | Position, yield |
| `world.terrain_warning` | Ship, seconds to impact |

## Performance

Scene R6: terrain warnings for 24 fighters under 0.1 ms per tick; 500 line of sight queries under 0.3 ms per tick across jobs; blast and obscurants under 0.1 ms. Dust particles under 1 ms GPU ([effects](../../01-engine/rendering/effects/explosions-and-debris.md)).

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Follow | X-wing at 300 m/s over hills for 5 minutes, assist on | No contact; height within 20% of target on flat ground |
| Warning | Fly level at a cliff | Warning at 3 s ± 0.2 s |
| Masking | Turret behind a ridge | No fire while blocked |
| Bombing | Release on the computed cue, 1 km up | Miss under 10 m in still air |
| Blast | 100 kg at 46 m | Overpressure equals the formula within 1% |
| Replay | Bombardment with 200 craters | Identical hashes |

## Build steps

1. M8: line of sight, profile and warning.
2. M8: terrain following with flight computer.
3. M8: static ground defences and ballistic prediction.
4. M8: blast, obscurants, craters.
5. M10: bombardment mode, routes, dust polish.

## Open questions

- Does bombardment from orbit get its own faster bolt, or should the ship have to descend? Decide with the weapons documents.

## Sources

- Kinney-Graham overpressure fit: from memory; its values at Z = 1 and 5 agree with commonly quoted figures, also from memory.
