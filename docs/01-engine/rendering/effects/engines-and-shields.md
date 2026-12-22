---
title: Engines, shields and re-entry
area: 01-engine/rendering/effects
milestones: [M1, M3, M8, M9]
depends_on: [02-simulation/flight/propulsion.md, 02-simulation/defence-damage/shields/deflector.md, 02-simulation/defence-damage/shields/void.md, 03-world/planets/atmospheric-flight.md]
status: draft
---

## Summary

Each engine and thruster draws its own plume from its live throttle and health. Shields are invisible until they act, then show where and how hard they were hit. Re-entry glow follows the simulated heating, not altitude.

## Design

### Engine plumes

Per nozzle, from the snapshot: throttle, health, type, and air density.

- **Core:** a raymarched cone inside a bounding mesh, analytic density with scrolling noise, additive, drawn after upscaling for large nozzles and as a sprite plus glow for small ones.
- **Length:** `length = base_length_m * sqrt(throttle)`; brightness follows throttle with a 0.1 s rise.
- **Damage:** sputtering noise, colour shift, sparks; a dead engine goes dark and cools through the heat curve.
- **Atmosphere:** plume shortens and narrows with pressure, and adds heat distortion and condensation trails.
- **Light:** one disc light per large nozzle; small nozzles of one ship are merged.

RCS thrusters are short puffs only when firing, so a player can read what the flight computer is doing. That is a direct M1 debugging aid.

### Deflector shields

A simplified ellipsoid or offset mesh per ship, drawn only where it has activity. Each `shield.hit` adds an entry: local point, energy, time. The shader sums up to 32 ripples:

```text
r = surface_distance(p, hit)
glow = energy * exp(-(r - v*t)^2 / w^2) * exp(-t / fade_s)
```

Plus a hex or noise pattern and a rim term. Colour and flicker reflect the facing's remaining strength from the snapshot; collapse is a one-off dissolve. Entries live in a ring buffer per ship.

### Void shields

Layered bubbles around the whole vessel, a different silhouette from deflectors: a hit shows a deep, violet-tinged distortion spreading over the outer layer with crackling arcs, and losing a layer flashes and removes that shell. Layer count and strength come from [void shields](../../../02-simulation/defence-damage/shields/void.md). Refraction samples the lit scene behind, so it sits in the transparency layer.

Both kinds draw before upscaling, with their ripples written to the transparency input so Ray Reconstruction does not smear them.

### Re-entry glow

[Atmospheric flight](../../../03-world/planets/atmospheric-flight.md) supplies heat flux and skin temperature. On hull pixels:

```text
windward = saturate(dot(normal, -velocity_dir))
T_surface = T_skin + (T_stagnation - T_skin) * windward^2
```

Emissive is the blackbody colour of `T_surface`. Past a threshold, a bow shell (offset mesh) glows and a particle trail streams back. Sunlight and glow combine in the normal lighting; the shell is also a large light for wingmen. Below about Mach 1 it is off; a vapour cone appears near Mach 1 in humid air (estimate).

### Scale and edge cases

One description serves a fighter and a 5 km cruiser, with sizes in metres in the effect file.

- **Distance:** below about 8 pixels a plume becomes a point sprite whose brightness keeps the same total light, so a fleet stays readable at 100 km.
- **Camera inside a plume or shield:** the march starts at the near plane, and shields are drawn two-sided with the inner side dimmer.
- **Plume hits hull:** the raymarch stops at scene depth. Exhaust damage to nearby objects, if any, is a simulation rule, not a visual one.
- **Time control:** ripples and noise are functions of simulation time, so pause, slow motion and rewind show the same frame each time.
- **Many hits:** when a ship has more than 32 live ripples, the two closest and oldest are merged, keeping total energy.
- **Hull break-up:** each separated piece keeps its own nozzles and loses shield visuals when the simulation removes the facing.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `plume_rise_s` | 0.1 | 0.02 to 1 | tuned |
| `ripple_speed_mps` (scaled per ship) | 200 | 20 to 2,000 | tuned |
| `fade_s` | 0.8 | 0.2 to 3 | tuned |
| `max_ripples_per_ship` | 32 | 8 to 128 | estimate |
| `glow_start_k` | 800 | 700 to 1,200 | from memory |

## Data

```json
{ "engine_fx": "ion_large", "nozzle_radius_m": 14, "base_length_m": 120,
  "core_colour_k": 12000, "rcs": false }
```

```json
{ "shield_fx": "deflector", "mesh": "shields/isd_hull_offset", "colour": [0.3, 0.6, 1.0] }
```

## Commands

None.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/stats/plumes` | Active nozzles and draw cost |
| `shield.hit`, `shield.facing_collapsed`, `shield.layer_collapsed` (consumed) | Ship, facing or layer, point, energy, tick |

## Performance

R4: about 100 fighters × 4 nozzles plus capital engines. Small plumes are sprites; only the few large ones raymarch. Target 0.1 ms inside the additive pass and 0.1 ms for shields inside the transparency layer.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Engine out | Destroy 1 of 4 engines | That plume disappears within 1 frame |
| Ripple position | Hit a shield at a known point | Glow peak within 1 m or 2 px at t = 0 |
| Facing strength | Drain one facing | Only that side's colour changes |
| Re-entry | Fixed speed and angle | Windward luminance exceeds leeward by at least 10× |
| Cost | R4 engines all at full | Plumes under 0.3 ms |

## Build steps

1. [x] M1: Simple additive plume and RCS puffs per thruster.
2. M3: Deflector shield ripples, collapse, damaged engines.
3. M8: Atmospheric plume behaviour, contrails, re-entry glow.
4. M9: Void shield layers.

## Sources

- Shield and plume techniques, blackbody glow threshold: from memory.
