---
title: Clouds and weather
area: 03-world/planets
milestones: [M8, M10]
depends_on: [03-world/planets/atmosphere-rendering.md, 03-world/planets/atmospheric-flight.md, 02-simulation/ship-systems/sensors.md]
status: draft
---

## Summary

A global weather field drives both a simple cloud density for physics and sensors and a detailed volumetric picture. The same clouds are seen from the ground, flown through and viewed from orbit. Wind and storms are simulation state; wisps are decoration.

## Design

### Weather field (sim)

Per planet, a cube-face map at about 20 km per texel holds coverage, cloud type, base height, top height and precipitation. It is generated from the seed and rotated over time by the wind at a mean cloud level:

```text
coverage(dir, t) = map(rotate(dir, -drift_rate * t)) + cell contributions
density_sim(p, t) = coverage * type_profile(h) * extinction_max
```

No noise detail: smooth, cheap and identical on every run.

### Drawing

Based on the Guerrilla Nubis approach:

- **Layer clouds** (most of the sky): coverage and type from the weather map, shaped by tiling 3D Perlin-Worley noise, eroded by finer noise. Ray march with larger steps in empty air, lighting with a short march toward the sun plus the [atmosphere tables](atmosphere-rendering.md).
- **Hero volumes:** storm towers as voxel grids with a distance field, as in Nubis Cubed, placed on storm cells. Under 8 at once.
- **From orbit:** above 60 km the march is replaced by a shell with the same coverage and a precomputed thickness, with shadows on the ground. Crossfade between 30 and 60 km.

Clouds are traced at quarter resolution and rebuilt over 4 frames with motion vectors. Guerrilla reports about 2 ms for the 2015 layered system on PS4 and 2.2 to 4 ms for the 2023 voxel ray marcher at 960 × 540 on PS5. A near pass under 200 m runs at half that resolution to save about half.

### Flying through

Inside a cloud the march starts at the camera with fine steps to keep structure close to the canopy. Ships and missiles carve temporary tunnels (a small list of capsules that reduce render density) and leave contrails when air is cold. A kilometre ship casts a shadow into the deck through the cloud shadow map. None of this changes the sim density.

### Wind

```text
wind(p, t) = zonal(lat, h)                     jets: 50 m/s at 10 km, 30° to 60°
           + weather cells (seeded vortices)
           + storm inflow and updraft
           + gust(p, t) = seeded noise, scale 100 m, amplitude by turbulence
```

Surface wind is typically 0 to 15 m/s. Flight uses `v_air = v_planet_frame - wind`. A 30 m/s crosswind pushes a TIE's large panels hard and matters to landing and to bombs.

### Storms and lightning

A storm cell has a centre, radius (5 to 50 km), top (up to 16 km), intensity, velocity and a random stream. It produces updraughts up to 30 m/s, turbulence, rain and lightning. Lightning is a sim event with rate `intensity * 0.2 /s`. A bolt picks the highest nearby conductor with a seeded draw; a ship in the cell within 500 m of the path can be struck. A shielded ship takes a small ion hit; an unshielded fighter risks a short component outage (rules in [component damage](../../02-simulation/defence-damage/component-damage.md)). Thunder and flashes are drawn from the event.

### Cloud cover and sensors

Sensors ask for optical depth along a segment. The sim integrates `density_sim` with 32 samples (more if longer than 100 km):

```text
tau = sum(density_sim * ds)          visual transmission = exp(-tau)
```

A thick cloud (`tau` > 3) hides a ship from eyes, optical sights and line-of-sight lasers lose energy. Radar-like sensors are barely affected; heavy precipitation and lightning add noise. How each sensor uses the value belongs to [sensors](../../02-simulation/ship-systems/sensors.md). Because it uses only sim density, a gap seen on screen may differ by a few hundred metres from the sim's edge. The HUD marks "obscured" from the sim value.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `map_texel_km` | 20 | 5 to 50 | estimate |
| `extinction_max_per_m` | 0.03 | 0.005 to 0.1 | estimate |
| `trace_scale` | quarter | quarter to half | estimate |
| `shell_switch_km` | 30 to 60 | 20 to 100 | estimate |
| `jet_speed_mps` | 50 | 0 to 120 | estimate |
| `lightning_rate_per_s` | 0.2 × intensity | 0 to 1 | estimate |

## Data

```cpp
struct StormCell { uint32_t id; float2 latlon; float radius_m, top_m, intensity; float2 vel_mps; Rng rng; };
struct Weather   { uint64_t seed; float drift_radps, coverage_bias, wind_scale; vector<StormCell> storms; };
```

```json
{ "weather": { "seed": 5, "coverage": 0.45, "wind_scale": 1.0 } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.set_weather` | `planet`, `coverage`, `wind_scale` | Sets global weather |
| `world.spawn_storm` | `planet`, `lat_deg`, `lon_deg`, `radius_km`, `intensity` | Adds a storm cell |
| `world.remove_storm` | `storm` | Removes it |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/weather/at` | Wind, turbulence, density, precipitation at a point |
| `/world/weather/optical_depth` | `tau` along a segment |
| `world.lightning_struck` | Storm, start, end, ship hit if any |
| `world.storm_changed` | Cell added, removed or changed |

## Performance

Scene R6: cloud passes under 2.5 ms GPU, scene R7 under 3 ms (estimate). Sim: wind for 25 ships under 0.05 ms per tick; 200 optical depth queries at 10 Hz under 0.2 ms average per tick. Weather maps and noise textures under 150 MB; voxel storms under 100 MB.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Repeat | Run a storm for 10 minutes twice | Same lightning events and hashes |
| Optical depth | Segment through a known slab | Within 5% of `extinction * length` |
| Match | Render and sim cloud tops over 100 points | Differ by under 500 m |
| Wind | Hovering ship in 30 m/s wind, assist off | Accelerates downwind |
| Orbit view | Climb 0 to 400 km | No visible pop in cloud cover |
| Budget | R6 benchmark, fly-through | Cloud pass under 2.5 ms average |

## Build steps

1. M8: weather map, sim density, wind, queries.
2. M8: layered volumetric clouds and orbit shell.
3. M8: fly-through, cloud shadows.
4. M10: storms, lightning, voxel volumes, contrails.

## Sources

- [Schneider, Nubis Cubed, SIGGRAPH 2023 slides](https://advances.realtimerendering.com/s2023/Nubis%20Cubed%20(Advances%202023).pdf): ray-march and pass costs.
- The 2015 figure of about 2 ms comes from a search excerpt of [the 2015 talk](https://www.advances.realtimerendering.com/s2015/The%20Real-time%20Volumetric%20Cloudscapes%20of%20Horizon%20-%20Zero%20Dawn%20-%20ARTR.pdf), not from reading it.
