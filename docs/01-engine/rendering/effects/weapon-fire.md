---
title: Weapon fire and particles
area: 01-engine/rendering/effects
milestones: [M2, M3, M5, M9]
depends_on: [01-engine/rendering/renderer-architecture.md, 02-simulation/weapons/projectiles.md, 02-simulation/weapons/beams-and-ion.md, 02-simulation/weapons/guided-weapons.md]
status: draft
---

## Summary

Bolts, beams and tracers are analytic shapes drawn after upscaling, so they stay sharp and never ghost. Trails, sparks and flak use one GPU particle system defined in text files. Positions and timing come only from the simulation.

## Design

### From sim to screen

Snapshots list live projectiles and beams (id, type, position, velocity). Events give the instants: fired, hit, detonated. The renderer interpolates between the last two snapshots. A bolt born between them is extrapolated back from its spawn tick and muzzle; a bolt that died is drawn up to its hit point. When time is scaled, paused or rewound, effect age follows simulation time, not wall time.

### Bolts and tracers

One instanced quad per bolt, shaded as the distance from the view ray to a segment:

```text
segment = [pos - dir * length, pos]
length  = max(bolt_length_m, speed * shutter_s)     // motion blur built in
radiance = core * step(d < core_r) + glow * exp(-d^2 / glow_r^2)
```

Far bolts are held at 1 pixel wide with brightness scaled down by the true coverage, so a distant firefight twinkles correctly instead of flickering. At 2,500 m/s a bolt moves 17 m per frame at 144 fps.

**Why after upscaling:** temporal upscalers smear thin fast objects. Drawn at 2560 × 1440 with analytic edges, bolts need no jitter or motion vectors. They depth-test against the render-resolution depth, taking the nearest of a 2 × 2 neighbourhood to avoid edge flicker. Their light on surfaces is separate, through [many lights](../lighting/many-lights.md).

### Beams

Lances and tractor or ion beams are segments from muzzle to hit, with scrolling noise, a bright core, a wider halo, and a ramp-up and fade from the weapon's charge state. A beam hitting a shield or hull ends there and spawns continuous impact particles.

### Torpedoes and missiles

The body is a normal instanced mesh with motion vectors. The drive flare is additive. The trail is a chain of points added every 1/10 s of simulation time, stored relative to a 64-bit origin. For two seconds it is glowing smoke, then a [thin pale line](../../../02-simulation/weapons/guided-weapons.md#the-line-every-missile-leaves) that lasts, also when the missile is gone. Points that a straight line can do without are left out after two seconds, so a long line costs a few dozen quads. In atmosphere it will become long lit smoke in the transparency layer.

### Muzzle flash, impacts, flak

- **Muzzle flash:** one light, one shaped sprite, a few particles, along the barrel axis.
- **Hull impact:** flash, ricochet sparks around the reflection direction, molten droplets, and a damage stamp ([materials](../materials.md)).
- **Flak or point defence burst:** flash, fragment streaks, a short puff. In vacuum the puff expands and vanishes; in air it lingers and drifts with wind.

### Particle system

GPU simulated, emitters described as JSON, hot reloaded, validated against a schema. Each emitter is a list of modules from a fixed set: spawn, velocity, forces (gravity, drag from local air density, wind), size, colour and temperature curves, collision against the depth buffer, render type (additive streak, lit sprite, mesh chip, ribbon). Modules compile into shared compute shaders selected by parameter, not generated code, so a new effect needs no build. A seed derived from the event id makes replays look the same.

Additive particles need no sorting. Lit, blended ones are sorted per tile by the GPU. Particles can be thinned by screen size and budget, never by gameplay.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `shutter_s` | 1/300 | 0 to 1/60 | tuned |
| `bolt_length_m` (light turbolaser) | 25 | 5 to 80 | tuned |
| `core_r_m` / `glow_r_m` (light) | 0.4 / 2.0 | | tuned |
| `max_particles` | 2,000,000 | 0.25M to 4M | estimate |
| bright smoke (vacuum) | 2 s | 0.2 to 10 | tuned |
| `trail_s`, `trail_light`: the line after it | 20 s, 0.3 | 0 to 60, 0 to 1 | tuned |

## Data

```json
{ "id": "impact_turbolaser_hull",
  "emitters": [
    { "render": "streak", "count": 120, "life_s": [0.2, 1.2],
      "velocity": { "cone_deg": 50, "speed_mps": [20, 90], "about": "reflect" },
      "drag": "air", "temperature_k": { "from": 3000, "to": 900 } } ],
  "light": { "power_w": 2.0e7, "life_s": 0.15, "colour_k": 4000 } }
```

Particle record: 48 bytes, so 2,000,000 use 96 MB, double-buffered 192 MB.

## Commands

None. Effect files reload through the asset domain.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/stats/effects` | Live bolts, particles by emitter, thinned count |
| `weapon.fired`, `weapon.hit`, `weapon.detonated` (consumed) | Ids, positions, normal, type, tick |
| `render.effect_invalid` | File and schema error |

## Performance

R4 goal: particle simulation 0.3 ms, additive drawing 0.2 ms, share of the transparency layer 0.4 ms. 5,000 bolt quads are trivial; the cost is overdraw from large glows, so glow radius is clamped to 200 pixels.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Position | Bolt at known time | Head within 1 pixel of projection of the sim position |
| No ghost | Bolt crossing black sky | No pixel above 2 / 255 where the bolt was two frames ago |
| Pause and rewind | Pause mid-salvo, rewind 1 s | Frames identical while paused; match on replay |
| Load | 5,000 bolts, 2M particles | Effect passes under 1.5 ms total |
| Hot reload | Edit an effect file | Change visible within 1 s without restart |

## Build steps

1. [x] M2: Instanced bolts with depth test.
2. [~] M3: Muzzle flash, impacts, particle system core with JSON emitters. Flashes, sparks, fire, shield ripples and flak cones were built in M2, without the JSON emitters.
3. [x] M3: Trails that outlast the motor and the missile, for every missile.
4. M5: Flak, sorting of lit particles.
5. M9: Lance beams, macrocannon shell and capital torpedo effects.

## Sources

- [Streamline DLSS-RR guide](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_RR.md) (transparency inputs)
- Weapon speeds: [baselines](../../../00-foundation/baselines.md). Capsule rendering: from memory.
