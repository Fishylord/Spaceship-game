---
title: Time control
area: 04-control
milestones: [M1, M3, M6]
depends_on: [00-foundation/architecture.md, 01-engine/core/determinism-and-replay.md, 01-engine/core/app-loop-and-jobs.md]
status: draft
---

## Summary

The player can pause, step one tick, run from 0.05× to 16×, rewind and branch. Speed only changes how many fixed 60 Hz ticks run per real second; a tick is never skipped, merged or lengthened.

## Design

### Speeds

```text
pause, 0.05, 0.1, 0.25, 0.5, 1, 2, 4, 8, 16
ticks owed = real_elapsed_s * 60 * speed   (accumulated on the simulation thread)
```

Rendering interpolates between the last two snapshots, so 0.05× (3 ticks a second) looks smooth. **Step** runs exactly one tick while paused; holding it steps ten times a second.

### Falling behind

The simulation has [its own thread](../01-engine/core/app-loop-and-jobs.md#sim-pacing), so a slow tick never holds up drawing. When it cannot keep up, the debt of owed ticks is capped at 0.25 s of real time and the rest is dropped from the debt, not from the battle: the battle simply advances more slowly. The HUD shows `8× (4.1 actual)`.

At the [R4 budget](../00-foundation/conventions.md#budgets) of 4 ms a tick, the ceiling is about 250 ticks a second, or 4×. So 8× needs a tick under 2 ms and 16× under 1 ms, which small scenes should reach (estimate). The UI never promises a speed; it reports the achieved one.

### Auto-slow

The player ticks events in a list. When one fires, the loop stops its batch after that tick and changes speed.

| Rule | Default |
| --- | --- |
| Capital torpedo inbound on a friendly capital | 0.5× |
| Friendly shield facing down | off |
| Friendly capital hull below 50% | 1× |
| New enemy contact | 1× |
| Plan phase started, slipped or missed a sync | pause |
| Missile locked on your ship | off |
| Your ship destroyed | 0.25× |

Rules only lower speed. A rule will not fire again for 10 s. A banner says why, with `J` to jump to the source. The old speed returns when you press faster, or after a per-rule time.

### While paused

Allowed: camera movement, selection, inspector, queries, orders, plan editing, [plan rollouts](fleet/battle-planning.md), taking and releasing control, settings. Commands that touch the simulation are stamped for the next tick and drawn as **pending** (dashed). Editing a pending order replaces it. Stepping or resuming applies them in issue order.

### Hand flying and speed

| Seat | Direct control allowed |
| --- | --- |
| Fighter or turret | 0.05× to 2× |
| Capital ship orders (heading, speed, groups) | any speed |

Above 2× a hand-flown fighter or turret is lent to the AI with "resume" and reclaimed when speed drops. In slow motion the reticle moves in real time while the ship turns in simulated time; this is intended.

### Rewind and branch

Two snapshot rings are kept in memory: one every second for the last 30 s, and one every 5 s for the last 10 minutes. A rewind loads the newest snapshot at or before the target and re-simulates to it using the recorded commands. Worst case is 300 ticks (about 1.2 s at 4 ms a tick); within the last 30 s, 60 ticks.

A snapshot must hold everything that affects the future: components, AI memory, order queues, random streams, and Jolt's state. See [determinism and replay](../01-engine/core/determinism-and-replay.md).

After a rewind, time is paused and the old future is kept. Playing with no new command follows it exactly. The first new command creates a **branch**: a new timeline that shares history up to that tick.

```text
main    0 ---------------- 4:10 ------------- 6:30 (kept)
                             \
branch 1                      `------ 5:40 (current)
```

The rewind bar shows event marks (deaths, kills, plan steps). `F9` opens it; dragging shows the nearest snapshot at once and finishes the exact tick on release.

### Replay viewer

A replay file is the scenario, seeds, build and data hashes, command stream, state hashes and optional snapshots. The viewer (`F10`) plays it with any camera and speed, and cannot issue simulation commands. "Take over here" turns that moment into a new battle branch. A hash mismatch, or a different build, is shown in red with the first bad tick.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Short ring | 1 s × 30 | | tuned |
| Long ring | 5 s × 120 | up to 30 min | tuned |
| Auto-slow repeat delay | 10 s | 0 to 60 s | tuned |
| Max direct-control speed | 2× | 1 to 4× | tuned |

## Data

```cpp
struct TimeState { float requested; float achieved; bool paused; uint64_t tick; };
struct SlowRule  { EventFilter filter; float speed; bool pause; float hold_s; };
struct Branch    { BranchId id, parent; uint64_t fork_tick; };
```

Rules are stored in `data/input/auto_slow.json`.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `sim.pause` | `paused` | Pause or resume |
| `sim.set_speed` | `factor` | Request a speed |
| `sim.step` | `ticks` (default 1) | Run that many ticks while paused |
| `sim.set_slow_rule` | `rule`, `enabled`, `speed`, `pause`, `hold_s` | Edit auto-slow |
| `sim.snapshot` | `label?` | Keep a named snapshot |
| `sim.rewind` | `tick` or `seconds_back` | Restore and pause at that tick |
| `sim.switch_branch` | `branch` | Go to another timeline |
| `sim.save_replay` | `name` | Write the current branch |
| `sim.open_replay` | `name` | Enter the viewer |
| `sim.close_replay` | | Return |
| `sim.seek` | `tick` | Move within a replay |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/sim/time` | Tick, requested and achieved speed, paused |
| `/sim/branches` | Timelines and fork ticks |
| `/sim/history` | Snapshot ticks and event marks |
| `sim.speed_changed` | Old, new, cause |
| `sim.rewound`, `sim.branched` | Ticks, branch ids |

## Performance

R4 snapshot: about 2.8 MB by the [itemised estimate](../01-engine/core/determinism-and-replay.md#snapshot-format), so both rings (150 snapshots) take about 420 MB. The cap is 2 GB. Capture is under 2 ms, spread so it never exceeds the worst tick budget. Snapshots compress on a background job.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Speed independence | R2, 60 s at 0.25×, 1×, 8× | Identical final hash |
| Step | Paused, `sim.step` 1 | Tick rises by exactly 1 |
| Rewind | R3, run 120 s, rewind 47 s, replay | Every hash matches the first run |
| Branch | Rewind, issue one order | Parent timeline still reaches its old final hash |
| Overload | R4 at 16× | No tick skipped; achieved speed reported within 10% |
| Auto-slow | Torpedo scenario | Speed changes on the tick of the event |

## Build steps

1. M1: pause, step, speed, achieved-speed readout.
2. M1: command recording and replay with hashes.
3. M3: snapshot rings, rewind, auto-slow.
4. M3: branches and rewind bar.
5. M6: replay viewer; world copies for plan rollouts.

## Open questions

- Does a Jolt state save and restore stay bit-exact with our custom forces? Test in M1.

## Sources

- Fixed time step and the "spiral of death": [Fiedler, Fix Your Timestep](https://gafferongames.com/post/fix_your_timestep/) (search excerpt only).
- Time compression as a player control: [FreeSpace 2 Open control list](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/controlconfig/controlsconfigcommon.cpp).
