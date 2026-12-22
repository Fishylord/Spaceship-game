---
title: Determinism and replay
area: 01-engine/core
milestones: [M0, M1, M3, M5, M6]
depends_on: [01-engine/core/app-loop-and-jobs.md, 01-engine/core/entities-and-reflection.md]
status: draft
---

# Determinism and replay

## Summary

The same build, data, seed and external commands give the same state, bit for bit, on this PC. A replay is a start snapshot plus the commands that came from outside the sim; AI and scripts are part of the sim and run again. A state hash proves it, and a bisect tool names the first tick, system, entity and field that differ.

## Design

### What is promised

Guaranteed: same executable, same data files, same scripts, same PC, any number of worker threads. Not guaranteed: between different builds (debug against release, or after a code change), or between PCs. So tests compare two runs of one build, or check outcomes with tolerances; they never store an expected hash across code changes.

### Random numbers

Counter-based, with no stored generator state:

```text
value = hash64(world_seed, entity_stable_id, stream, tick, draw_index)
```

`stream` is a fixed number per purpose (gun spread, AI choice, damage roll). Adding a draw in one system never shifts another system's numbers, and a snapshot needs no generator state. Effects use their own non-sim generator.

### Ordering

EnTT iterates a view in the order of its smallest component pool, which depends on the history of additions and removals. Therefore:

- Snapshots save pools in their packed order, and loading rebuilds them in that order.
- Parallel loops use fixed chunk sizes. Outputs (new shots, damage, events) go to per-chunk buffers, merged in chunk order.
- Where several writers hit one target, sort by `(target id, source id, sequence)` before applying. Damage is the main case.
- No iteration over pointer-keyed or unordered containers in `sim`.
- Floating-point sums run in index order. No atomic float addition.

### Floating point

- MSVC `/fp:precise`, no fused-multiply contraction, the same flags for every sim translation unit.
- Every thread that runs sim jobs sets the same rounding and denormal mode on entry.
- The C runtime is linked statically, so a Windows update cannot change `sin` or `pow` under a replay.
- No wall clock, thread id, address or uninitialised memory may reach a result.

### Jolt

Jolt's documentation says the simulation is deterministic when the same binary makes the same modifying calls in the same order. It lists these limits:

| Jolt limit | Our rule |
| --- | --- |
| Bodies and constraints must be added and changed in the same order | All body changes happen on the sim thread between steps, sorted by stable id |
| Contact and activation callbacks arrive in varying order | Listeners only append records; records are sorted before use |
| Broad-phase queries are not deterministic | Re-test every hit against the body's real bounds, then sort |
| Narrow-phase hit order can vary | Sort hits by (fraction, stable id) |
| `GetActiveBodies` order varies | Never used to drive logic |

"Deterministic mode" means `PhysicsSettings::mDeterministicSimulation` stays on. The separate `CROSS_PLATFORM_DETERMINISTIC` build option stays off: it costs about 8% and only matters across platforms.

### State hash

XXH3-64 over the canonical binary form of all non-transient sim components, script state and the tick number. Jolt keeps nothing between ticks ([why](../../02-simulation/flight/rigid-body-and-inertia.md#translation)), so it adds nothing to the hash. Sections are hashed separately (one per component type, plus scripts) and then combined, so a mismatch already says where to look. Hashed every 60 ticks, or every tick in tests.

### Command log

Only commands from outside the sim are recorded: player input and UI, and Claude through MCP. Commands from AI and Luau are reproduced by running them again. Session commands (camera, screenshots) are not recorded.

A `.sgreplay` file (JSON packed with zstd) holds: build id, copies of the ship files used, start snapshot, the log, and a hash every 60 ticks. The game always records, and writes `runs/replays/last_flight.sgreplay` when it closes. A ship file changed in flight is logged with its text, so the replay still matches. `headless.exe --replay <file> --workers <n>` checks one.

```json
{"tick": 5423, "seq": 0, "caller": "player", "cmd": "helm.set_throttle", "args": {"target": "/ships/xwing_01", "throttle_frac": 0.8}}
```

### Snapshot format

A `.sgsnap` file in `runs/snapshots/` is compressed with zstd: a small JSON part for program state, then the binary world below. `sim.snapshot` with `readable` writes JSON instead, for looking inside.

A header (magic, format version, build id, tick, seed), a type table (names and field layouts from reflection), then one block per component type: stable ids in packed order, then field runs. Then script state tables and pending scheduled commands. Blocks are compressed with zstd when written to disk.

Size estimate for R4:

| Part | Count and bytes | Size |
| --- | --- | --- |
| Sensor tracks | 114 ships × 114 contacts × 64 B | 812 KB |
| Shots and missiles | 5,000 × 96 B | 469 KB |
| Components (subsystems) | 3,700 × 64 B | 231 KB |
| AI memory | 114 × 2 KB | 228 KB |
| Weapon mounts | 930 × 200 B | 182 KB |
| Engines and thrusters | 1,908 × 96 B | 179 KB |
| [Zones, joints and parts](../../02-simulation/defence-damage/ship-structure.md) | 1,150 × 48 B + 2,300 × 8 B + 11,000 × 8 B | 158 KB |
| Ship roots and debris | 114 × 1.5 KB + 500 × 128 B | 229 KB |
| Total | about 12,000 entities | about 2.5 MB |

All per-item sizes are estimates. Tracks dominate, and could be shared per fleet if that grows.

### Rewind

The two snapshot rings are set by [time control](../../04-control/time-control.md): every 1 s for 30 s and every 5 s for 10 minutes. That is 30 + 120 = 150 snapshots, about 420 MB uncompressed at 2.8 MB each, or 1.5 GB if snapshots grow to the 10 MB that time control allows for. Rewinding loads the nearest earlier snapshot and re-simulates at most 59 ticks in the recent window (0.24 s at 4 ms) or 299 further back (1.2 s).

Restoring physics: Jolt's `RestoreState` requires the same set of bodies to exist. So loading first removes and recreates bodies with their saved body ids, in saved order, then calls `RestoreState`, which brings back velocities and the contact cache.

Taking a command after a rewind starts a new branch; the old log is kept under another name.

### Bisecting a divergence

1. Run the replay twice (or live against recorded) and compare hashes every 60 ticks.
2. From the last matching snapshot, rerun both with per-tick, per-system hashes.
3. At the first differing system, dump both states and diff them by field.

Result: `tick 8812, system projectiles, /shots/8f31/velocity, 1499.9998 against 1500.0000`. Running the two sides with 1 and 12 workers finds ordering bugs; running the same thread count twice finds uninitialised memory.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Hash interval | 60 ticks | 1 to 600 | [architecture](../../00-foundation/architecture.md) |
| Snapshot rings | 1 s for 30 s, 5 s for 10 min | see time control | [time control](../../04-control/time-control.md) |
| Rewind memory cap | 2 GB | 256 MB to 4 GB | estimate |

## Data

```cpp
struct LoggedCommand { uint64_t tick; uint32_t seq; Caller caller; std::string name; Json args; };
struct StateHash     { uint64_t tick, total; std::vector<std::pair<TypeId, uint64_t>> sections; };
```

## Commands

None. Rewind and replay are `sim` commands in [time control](../../04-control/time-control.md). Verify and bisect are `test` commands in [testing](../ai-access/testing.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/engine/hash` | Latest tick hash and section hashes |
| `/engine/rewind` | Oldest and newest reachable tick, memory used |
| `sim.diverged` | Tick, section, expected and actual hash |

## Performance

In R4: hashing 2.8 MB about 0.3 ms at 10 GB/s, once a second in play; a snapshot under 1 ms once a second. Compression runs in a low-priority job.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Repeat run | R2 twice, 3,600 ticks | All hashes equal |
| Thread count | R2 with 1 and 12 workers | All hashes equal |
| Save and load | Snapshot at tick 600, load, run to 1,200 | Hash equals an uninterrupted run |
| Replay | Record 2 min of scripted player input | Replay matches every hash |
| Rewind | R4, rewind 47 s | Under 1.5 s and hash matches the original at that tick |
| Bisect | Inject a one-bit change at tick 500 | Reports tick 500 and the right field |
| Size | R4 snapshot | Under 5 MB uncompressed |

## Build steps

1. [x] M0: Counter-based random, state hash, command log in headless.
2. [x] M1: Snapshot save and load, including Jolt; replay file; M1 exit test.
3. M3: In-memory snapshot rings, as time control schedules them.
4. M5: Bisect tool with per-system hashes.
5. M6: Script state in snapshots; branching after rewind.

## Sources

- [Jolt Physics architecture, deterministic simulation and rolling back](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md)
- [EnTT iteration order](https://github.com/skypjack/entt/blob/master/docs/md/entity.md)
- XXH3 speed and body creation with chosen ids: from memory
