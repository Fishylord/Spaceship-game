---
title: Observation
area: 01-engine/ai-access
milestones: [M0, M1, M2, M4]
depends_on: [01-engine/core/entities-and-reflection.md, 01-engine/core/app-loop-and-jobs.md]
status: draft
---

# Observation

## Summary

Claude can see the game as pictures, as numbers about pictures, as state queries, as an event history and as timings. Numbers are preferred where they answer the question; pictures are for how things look. Observing never changes the simulation or moves the player's camera.

## Design

### Screenshots

`render.screenshot` draws an extra view from its own camera into an off-screen target, then reads it back. The player's view is untouched. Camera forms, one per call:

```text
{"follow": "/ships/xwing_01"}
{"orbit": "/ships/isd_01", "distance_m": 3000, "az_deg": 45, "el_deg": 20}
{"frame": ["/ships/isd_01", "/ships/cr90_01"]}
{"pose": "bridge_port"}
{"player": true}
```

These arrive in M1, with a camera to move. In M0 a screenshot shows the one fixed view and takes `width`, `height`, `ui` and `path`.

`frame` picks a distance that fits all targets. It works with `game.exe` windowed or `--offscreen`; `headless.exe` has no graphics and says so in its error.

Two quality modes:

| Mode | Settings | For |
| --- | --- | --- |
| `play` | Exactly what the player sees | Judging looks |
| `fixed` | No DLSS, fixed exposure and noise seed, 32 accumulated frames of a paused scene | Comparing images |

### Debug views

`render.set_debug_view` swaps the output of a view. The mechanism is here; each view's content belongs to its system.

| Group | Views |
| --- | --- |
| Surface | albedo, normals, roughness, emissive, depth, motion vectors |
| Cost | overdraw, cluster detail level, triangle size, light count, shadow |
| Ships | heat, power, damage, shields, armour thickness |
| Physics and control | colliders, forces and thrust, velocity, firing arcs, sensor tracks, who controls what |
| Identity | entity ids in flat colours |

Views can be limited to one target, and labels can be drawn on entities so names in the image match query paths.

### Numbers about an image

`render.image_stats` returns, for a view or a saved file:

| Field | Meaning |
| --- | --- |
| `luminance` | Mean, 1st and 99th percentile |
| `black_frac`, `clipped_frac` | Crushed or blown-out pixels |
| `bad_px` | NaN or infinite values before tone mapping |
| `entities` | For each visible entity: pixel count and screen box, from the id buffer |
| `diff` | Against a reference: mean and worst FLIP error, changed fraction |

`entities` answers "is the turret on screen, and how big" without looking. A `pick` argument returns the entity and world position under a pixel. [FLIP](https://github.com/NVlabs/flip) is NVIDIA's BSD-licensed image difference measure built around what a viewer notices.

### Motion

A still cannot show a wobbling turret or a popping level of detail.

- `render.contact_sheet`: N frames a fixed number of ticks apart, tiled into one image with tick labels. A 3 × 3 sheet of 640 × 360 tiles is 1920 × 1080, about 2,700 tokens. The sim steps exactly, so the capture is repeatable.
- `render.record`: a frame sequence to disk for a person, with a few frames returned.
- `query.sample`: values over ticks as a table, for example a turret's azimuth and its target bearing every tick. This finds oscillation far more reliably than pictures.

### Queries

`query.get` reads paths with globs, field selection, a simple filter and paging:

```json
{"paths": ["/ships/*"], "fields": ["hull_frac", "speed_mps"],
 "where": "faction == 'empire' && hull_frac < 0.5", "limit": 50}
```

It reads the state at a tick boundary and returns that tick number. Aggregates (`count`, `min`, `max`, `mean`) avoid listing thousands of rows. `query.watch` asks for an event when a value changes or crosses a limit, and can pause the sim at that tick.

### Events

The log keeps every event with tick, type, subject, cause and values. `cause` links events into a chain, so `event.find` with `explain` walks back from `ship.destroyed` through the reactor failure to the torpedo and who fired it. The last 2,000,000 events are kept in memory; replays can rebuild older ones.

### Performance data

Always on: CPU time per sim system and render stage, GPU time per pass from timestamp queries, job busy fractions, memory by owner, over the last 600 frames. `perf.report` gives percentiles and the worst frame's breakdown. `perf.capture` records a [Tracy](https://github.com/wolfpld/tracy) trace for deeper study.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Accumulated frames in `fixed` mode | 32 | 1 to 256 | estimate |
| Contact sheet tiles | 9 | 2 to 16 | tuned |
| Event log in memory | 2,000,000 | 100,000 to 10,000,000 | estimate, about 128 MB at 64 B |
| Perf history | 600 frames | 60 to 6,000 | tuned |

## Data

```cpp
struct Event { uint64_t id, tick, cause; TypeId type; uint64_t subject, other; float value[4]; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `render.screenshot` | `camera`, `width`, `height`, `mode`, `view`, `ui`, `labels` | Save and return one image |
| `render.contact_sheet` | `camera`, `frames`, `every_ticks`, `tile_size` | Step the sim and return tiled frames |
| `render.record` | `camera`, `seconds`, `fps` | Write a frame sequence to `runs/` |
| `render.set_debug_view` | `view`, `target` | Change a view's debug output |
| `render.image_stats` | `image` or `camera`, `reference`, `pick` | Numbers about an image |
| `query.get` | `paths`, `fields`, `where`, `limit`, `cursor` | Read state |
| `query.sample` | `paths`, `fields`, `ticks`, `every_ticks` | Step and return a time series |
| `query.watch` | `path`, `condition`, `pause` | Raise an event when the condition holds |
| `event.find` | `types`, `subject`, `since_tick`, `explain`, `limit` | Search the event log |
| `perf.report` | `window_frames`, `detail` | Timing and memory summary |
| `perf.capture` | `seconds` | Save a Tracy trace |

`query.sample` and `render.contact_sheet` advance the sim, so they need the same permission as time control.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/perf/systems` | Milliseconds per sim system |
| `/perf/gpu` | Milliseconds per pass, memory use |
| `query.triggered` | Watch id, path, value, tick |
| `perf.budget_exceeded` | Budget name, measured value, scene |

## Performance

One 1280 × 720 screenshot adds under 16 ms to one frame in R3; `fixed` mode may take 1 s. Always-on timers cost under 0.1 ms per frame. The id buffer is only drawn when asked. Query replies are built from a copy so a large one cannot stall a tick.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Player view untouched | Agent screenshot while the player flies | Player camera and frame hash unaffected apart from timing |
| Sim untouched | 100 screenshots and queries | State hash equals a run without them |
| Repeatable image | Same `fixed` shot twice | Mean FLIP under 0.005 |
| Visibility | Ship behind a planet | Not listed in `entities` |
| Explain | Scripted torpedo kill | Chain ends at the firing ship |
| Sample | Turret tracking a crossing target | One row per tick, no gaps |

## Build steps

1. [x] M0: Window screenshot, `query.get`, event log.
2. [x] M1: Separate agent view, camera forms, `query.sample`, `perf.report`.
3. M2: Debug views, `fixed` mode, image stats and id buffer.
4. M4: Contact sheets, watches, event chains, Tracy capture.

## Sources

- [FLIP](https://github.com/NVlabs/flip)
- [Image token cost](https://platform.claude.com/docs/en/build-with-claude/vision)
- Tracy and GPU timestamp queries: from memory
