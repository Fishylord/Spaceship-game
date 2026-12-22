---
title: App loop and jobs
area: 01-engine/core
milestones: [M0, M1, M2, M6]
depends_on: [00-foundation/architecture.md]
status: draft
---

# App loop and jobs

## Summary

The simulation runs at a fixed 60 ticks per simulated second on its own thread, and the render thread draws as fast as the display allows by interpolating published snapshots. Both split their work into jobs on one shared worker pool. The ship the player flies by hand is drawn slightly ahead of the snapshot to remove one tick of input lag.

## Design

### Threads

| Thread | Does | Never does |
| --- | --- | --- |
| Main | Windows messages, raw input, window | Simulation, GPU work |
| Sim | Tick pacing, command application, system order | Read the window or the GPU |
| Render | Takes the newest snapshot, builds and submits GPU work, UI. Part of the main thread until M1 | Write sim state |
| 12 workers | Jobs from sim, render and asset loading | Hold state between jobs |
| Audio, pipe | Owned by the audio library and the [MCP](../ai-access/mcp-server.md) endpoint | Touch sim state directly |

The CPU has 16 logical cores: 12 workers plus sim and render (which also run jobs while waiting) leaves 2 for main, audio and Windows. All 8 cores share one large cache, so no thread pinning is used.

### Job system

[enkiTS](https://github.com/dougbinks/enkiTS), a small C++ task scheduler with task priorities.

| Priority | Work |
| --- | --- |
| High | Sim tick jobs |
| Normal | Render culling, instance updates, command recording |
| Low | Asset loading, terrain generation, shader compiling |

- Jolt gets a `JobSystem` adapter that submits to the same pool, so two pools never fight for cores.
- Sim parallel loops use a fixed chunk size, not one derived from the worker count. Each chunk writes to its own buffer, and buffers merge in chunk order ([determinism](determinism-and-replay.md)).
- A low-priority job must finish or yield within 2 ms, so it cannot delay a tick.

### Sim pacing

```text
debt_s += real_elapsed_s * time_scale
while debt_s >= 1/60 and not paused:
    tick()                      # dt is always exactly 1/60 s
    debt_s -= 1/60
debt_s = min(debt_s, 0.25 * time_scale)
```

The thread sleeps on a high-resolution waitable timer. If the sim cannot keep up, debt is capped and simulated time runs slower than asked. It never enlarges `dt` and never skips a tick, and it reports the achieved speed.

Time controls are specified in [time control](../../04-control/time-control.md). The loop behaves like this across the range:

| Speed | Ticks per real second | Wall time per tick | R4 load at 4 ms a tick |
| --- | --- | --- | --- |
| 0.05× | 3 | 333 ms | 1% |
| 0.25× | 15 | 67 ms | 6% |
| 1× | 60 | 16.7 ms | 24% |
| 4× | 240 | 4.2 ms | 96% |
| 16× | 960 | 1.0 ms | 384%, so about 4× is reached |

So 4× on R4 has almost no spare time, and 16× is only reachable in smaller scenes. In slow motion the renderer still runs at full rate and interpolates across the long gaps, so motion stays smooth. A new flight input waits up to one wall-time tick, which is inherent in slow motion. Camera input never waits.

### Worlds

All sim state, including random seeds, the physics system and the script VM, hangs off one `World` object with no global variables. That lets the [preview fork](../../04-control/time-control.md) load a snapshot into a second world and run it in low-priority jobs without touching the battle.

### Snapshots and events

At the end of a tick the sim writes a render snapshot: for every visible thing, its previous and current pose, plus the values effects need (throttle, heat, shield level, turret angles). Because both poses are inside one snapshot, the renderer only ever holds one.

Three buffers are used. The sim fills the back buffer and atomically swaps it with the middle one. The renderer swaps the middle one with its front buffer when a newer one exists. Neither side waits.

Events (shot fired, hull breached) travel in a separate single-producer queue, not in the snapshot. At high speed, several snapshots may be skipped, and no muzzle flash, sound or explosion may be lost with them. If the queue passes 16,000 entries, effects for minor events are merged.

### Interpolation

The renderer keeps a smooth clock in sim time that advances at `time_scale` and is gently pulled towards one tick behind the newest snapshot.

```text
alpha    = clamp((render_time - time_of_previous) / (1/60), 0, 1)
position = lerp(previous.position, current.position, alpha)
rotation = slerp(previous.rotation, current.rotation, alpha)
```

Positions stay 64-bit until the camera position is subtracted. A teleport or spawn sets `previous = current`, so nothing smears.

### Input latency for hand flying

Interpolation shows the world about one tick late. For the player's own ship and its camera rig, the renderer instead extrapolates from the current state:

```text
position = current.position + current.velocity * alpha * (1/60)
rotation = integrate(current.rotation, current.angular_velocity, alpha * (1/60))
```

The error is what acceleration adds within one tick: at 70 m/s² it is 0.5 × 70 × (1/60)² = 9.7 mm, and for a TIE fighter's turn-rate build-up (110°/s in 0.3 s) about 0.05°. Neither is visible. A collision can make the drawn ship overshoot for one frame; extrapolation is switched off for the frame after a contact event.

| Stage | Interpolated | Extrapolated |
| --- | --- | --- |
| Wait for next tick (average) | 8.3 ms | 8.3 ms |
| Tick | 4 ms | 4 ms |
| Interpolation delay | 16.7 ms | 0 |
| Render and GPU | 10 ms | 10 ms |
| Display (average half refresh at 180 Hz) | 2.8 ms | 2.8 ms |
| Total | about 42 ms | about 25 ms |

These are estimates, to be measured at M1. The render thread also reads the newest mouse state just before building the view and the aim reticle, so looking and aiming feel immediate. The sim still only acts on input sampled at the start of a tick, turned into [commands](../ai-access/command-system.md). NVIDIA Reflex belongs to the [renderer](../rendering/renderer-architecture.md).

### Headless

`headless.exe` runs the same tick in a plain loop with no pacing, no snapshot and no render thread.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Tick rate | 60 Hz | fixed | [D-007](../../00-foundation/decisions.md) |
| Worker threads | 12 | 1 to 14 | estimate |
| Frame cap | 180 fps | 60 to 180 | display |
| Sim debt cap | 0.25 s real | 0.1 to 1 | tuned |
| Low-priority job slice | 2 ms | 0.5 to 4 | estimate |
| Event queue length | 16,000 | 4,000 to 64,000 | estimate |

## Data

```cpp
struct RenderInstance { dvec3 prev_pos, cur_pos; quat prev_rot, cur_rot; vec3 velocity, ang_velocity; uint32_t entity, asset, flags; };
struct RenderSnapshot { uint64_t tick; double sim_time_s; float time_scale; Span<RenderInstance> instances; Span<TurretPose> turrets; Span<ShotPose> shots; };
```

## Commands

None. Time commands belong to [time control](../../04-control/time-control.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/engine/loop` | Tick number, asked and achieved speed, tick time p50 and p99, frame time |
| `/engine/jobs` | Per worker busy fraction, longest job by priority |
| `engine.fell_behind` | Asked speed, achieved speed, slowest system |

## Performance

| Item | Budget, scene R4 |
| --- | --- |
| Job dispatch and waiting overhead per tick | 0.2 ms |
| Snapshot write | 0.3 ms |
| Render snapshot size (114 ships, 530 turrets, 5,000 shots, 1,000 debris) | about 320 KB, under 1 MB for three |

The tick budget of 4 ms average and 8 ms worst is from [conventions](../../00-foundation/conventions.md#budgets).

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Frame rate does not change the sim | Same scenario rendered at 30, 144 and 180 fps | Final state hashes are equal |
| Thread count does not change the sim | Run R2 with 1 and 12 workers | State hashes are equal every 60 ticks |
| Overload | Ask for 16× on R4 | No tick is skipped, `achieved speed` is reported, the app still answers commands within 100 ms |
| Slow motion smoothness | Ship at constant 100 m/s, 0.05×, record 60 frames | Per-frame movement varies by under 5% |
| Extrapolation error | TIE at full thrust and turn | Drawn pose is within 2 cm and 0.2° of the next tick's true pose |
| Latency | Timestamped input to submitted frame | Median under 30 ms in R1 at 144 fps or more |

## Build steps

1. [x] M0: Main and sim threads, fixed tick with accumulator, headless loop.
2. [x] M0: enkiTS pool with three priorities; parallel loop helper with ordered merge.
3. [x] M1: Triple-buffered snapshot, event queue, render thread with interpolation.
4. [x] M1: Own-ship extrapolation, late input read, latency timestamps.
5. M2: Jolt job adapter; per-system timing counters.
6. M6: Load test at 4× and 16×; event merging.

## Sources

- [enkiTS README](https://github.com/dougbinks/enkiTS)
- High-resolution waitable timers on Windows: from memory
