---
title: Explosions and debris
area: 01-engine/rendering/effects
milestones: [M3, M5, M7, M8]
depends_on: [01-engine/rendering/effects/weapon-fire.md, 03-world/space/debris.md, 02-simulation/defence-damage/hull-breakup.md]
status: draft
---

## Summary

Large near explosions are raymarched volumes played from a small library of baked 3D sequences; small or distant ones are sprites and particles. Vacuum and atmosphere use different looks. Debris that can hit things belongs to the simulation; purely visual chips belong to the renderer.

## Design

### Choice: volume, with sprite fallback

Sprites look flat when a fighter flies past or through a fireball and cannot self-shadow. Real-time fluid simulation is costly and hard to replay. Baked volumes are stable, replayable and light the scene correctly.

| Screen size of the blast | Technique |
| --- | --- |
| Over 120 px | Raymarched density and temperature volume |
| 8 to 120 px | Flipbook sprite baked from the same volume, plus particles |
| Under 8 px | One emissive point and its light |

Cross-fade between them over 20 px.

### Volumes

Sequences are made offline by a Blender script (a text recipe per type), stored as two channels, density and temperature, at 96³ voxels × 48 frames, block compressed to about 0.5 B per voxel per channel. One type is about 42 MB; 6 types are about 255 MB.

Each instance has a transform, random rotation, scale, time scale and seed, so repeats are hard to spot. Marching: at most 64 steps, jittered start, early exit, at half render resolution, into the transparency layer. Emission comes from a blackbody curve of temperature. Smoke takes sunlight through 6 short shadow steps plus the light grid.

### Vacuum and air

| | Vacuum | Atmosphere |
| --- | --- | --- |
| Shape | Spherical shells and jets, no billowing rise | Mushrooming, buoyant |
| Life | Flash and fireball gone in 1 to 3 s | Smoke for tens of seconds, drifting with wind |
| Debris | Straight lines at constant speed | Curves under gravity and drag, smoke trails |
| Shock | Faint expanding shell for large reactors | Visible ring and dust from the ground |

The switch is by local air density, blending between the two.

### Staged ship death

The simulation emits failures over time (component, section, reactor). Each maps to an effect by size: venting jet, internal glow from holes, secondary pops along the hull, then the main blast. The renderer never invents a break: sections separate only when [hull break-up](../../../02-simulation/defence-damage/hull-breakup.md) says so, and their torn faces use pre-built cap meshes with glowing edges ([materials](../materials.md)).

### Debris

| Kind | Owner | Count budget | Notes |
| --- | --- | --- | --- |
| Hull pieces, large wreckage | Sim, see [debris](../../../03-world/space/debris.md) | per sim | Normal instances, in TLAS |
| Medium chunks | Renderer | 4,000 | Instanced from a 20-mesh kit, no collision with ships |
| Chips and sparks | Particles | within 2M | Screen depth collision |

Visual debris inherits the parent's velocity plus a radial burst, which keeps the momentum of a moving ship readable. It never touches gameplay.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `volume_min_px` | 120 | 60 to 300 | tuned |
| `march_steps` | 64 | 24 to 128 | estimate |
| `max_live_volumes` | 32 | 8 to 128 | estimate |
| `visual_debris_max` | 4,000 | 1k to 20k | estimate |
| `smoke_life_air_s` | 40 | 5 to 180 | tuned |

## Data

```json
{ "id": "blast_reactor_large", "size_m": 180, "duration_s": 3.5,
  "volume_vacuum": "vol/sphere_jets_a", "volume_air": "vol/mushroom_a",
  "layers": ["spark_burst_large", "shock_shell"], "debris": { "kit": "plate_kit", "count": 300 },
  "light": { "power_w": 5.0e11, "curve": "flash_then_decay" } }
```

## Commands

None.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/stats/explosions` | Live volumes, sprites, debris, pixels marched |
| `ship.destroyed`, `damage.component_destroyed` (consumed) | Entity, cause, position, tick |

## Performance

R4 goal: the transparency layer is 0.4 ms, shared with smoke and shields; the floor allows 1.0 ms. A full-screen fireball is the worst case: scale march resolution and steps down when the pass exceeds budget. Volume library 0.3 GB.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Fly-through | Camera passes through a large blast | No hard clipping edge or frame-to-frame pop (difference under limit) |
| Transition | Zoom from 300 px to 4 px | No frame-to-frame luminance step over 10% |
| Worst case | 16 large blasts filling the view | Pass under 3 ms with automatic scaling |
| Replay | Same battle twice | Same types, seeds and positions in stats |
| Separation | Ship breaks in two | Visual pieces follow sim transforms within 0.1 m |

## Build steps

1. M3: Sprite and particle explosions with lights.
2. M5: Volume playback, baked library recipe, debris kit, staged ship death.
3. M7: Debris in asteroid fields, dust clouds from rock impacts.
4. M8: Atmosphere variants, ground dust and smoke columns.

## Open questions

- Is Blender's smoke solver good enough for space-style fireballs, or are procedural noise volumes better? Try both at M5.

## Sources

- From memory: flipbook and raymarched volume techniques. Memory sizes are derived above.
