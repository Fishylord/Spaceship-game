---
title: Testing
area: 01-engine/ai-access
milestones: [M0, M1, M2, M5]
depends_on: [01-engine/core/scripting.md, 01-engine/core/determinism-and-replay.md, 01-engine/ai-access/observation.md]
status: draft
---

# Testing

## Summary

Behaviour is proved by headless Luau scenarios with assertions, looks by golden images with a tolerance, speed by benchmarks over scenes R1 to R7, and balance by many seeded fights. One script builds, runs the relevant tests and reports in under a minute for a typical change.

## Design

### Layers

| Layer | Runs | Checks |
| --- | --- | --- |
| Unit | `tests.exe` (doctest) | Maths, reflection, parsing |
| Scenario | `headless.exe` | Rules, physics, AI outcomes |
| Determinism | `headless.exe` | Hash equality across runs and thread counts |
| Image | `game.exe --offscreen` | Rendering against references |
| Benchmark | `game.exe --offscreen` and headless | Budgets |
| Balance | Many `headless.exe` | [Time-to-kill table](../../00-foundation/baselines.md#time-to-kill) |

### Scenario tests

A test is a scenario with assertions, in `data/scenarios/tests/`, tagged in a header comment (`-- tags: turrets, m4`, `-- covers: data/ships/star_destroyer_i`).

| Helper | Meaning |
| --- | --- |
| `sg.test.expect(cond, msg)` | Fail now if false |
| `sg.test.eventually(path, op, value, within_s)` | Must become true in time |
| `sg.test.always(path, op, value)` | Checked every tick |
| `sg.test.expect_event(type, filter, within_s)` | An event must occur |
| `sg.test.near(a, b, tolerance)` | Numeric comparison |

Each test starts from an empty world with a fixed seed and a sim-time limit. A failure report holds the message, tick, seed, the last events about the subjects and a replay file that stops 2 s before the failure.

Outcome tests must allow ranges ("dies between 30 and 90 s over 20 seeds"), because any rule change shifts exact results.

### Golden images

References live in `tests/images/<name>.png` with a JSON file giving scene, tick, camera, debug view and limits. They are rendered in `fixed` mode ([observation](observation.md#screenshots)).

```text
pass if  mean_flip < 0.02  and  fraction of pixels with flip > 0.2  < 0.001
         and  bad_px == 0
```

Thresholds are starting values to tune at M2. A failure writes actual, reference and a difference heat map side by side, which Claude can view as one image. References are only replaced by `test.accept_image`, never automatically, and the change is shown to the user. Driver updates can move pixels, so the driver version is stored with each reference.

### Benchmarks

Each [reference scene](../../00-foundation/conventions.md#reference-scenes) has a scenario with a scripted camera path and a fixed seed. A run warms up 10 s, then measures 60 s at 2560 × 1440.

| Reported | Compared with |
| --- | --- |
| Frame time p50, p95, p99, worst | [Quality bar](../../00-foundation/vision.md#quality-bar) and budgets |
| Tick p50, p99, worst, per system | 4 ms average and 8 ms worst in R4 |
| GPU memory, main memory peak | 13 GB and 16 GB |

A run fails if a budget is exceeded or p95 is more than 10% worse than `tests/bench_baseline.json`. Benchmarks use the `release` preset, one at a time, with nothing else running. Results are appended to `runs/bench/history.jsonl`.

### Balance batches

`test.balance` runs one scenario over many seeds in up to 8 processes, one sim thread each; thread count cannot change results. It reports win rate, time to kill (median, 10th and 90th percentile) and which components failed first.

| Batch | Cost estimate | Total on 8 processes |
| --- | --- | --- |
| 1,000 duels of 60 s sim at 0.3 ms a tick | 3,600 ticks, 1.1 s each | about 2.3 min |
| 100 Star Destroyer duels of 10 min at 1.5 ms a tick | 36,000 ticks, 54 s each | about 11 min |

A win rate from 200 fights is only good to about ±7% (95%); 1,000 fights give about ±3%. The report prints that margin so small differences are not over-read.

### The edit, build, test, look loop

| Change | Steps | Target |
| --- | --- | --- |
| Data or script | Reload, one scenario, one screenshot | 10 s |
| Shader | Reload, image test | 10 s |
| C++ in one system | Incremental build, tagged tests, restore, look | 60 s |
| Before a commit | All unit, scenario, determinism and image tests | 5 min |
| Milestone check | Plus benchmarks and balance | 30 min |

`tools/check.ps1 [-Changed]` runs the right set and prints one JSON summary. `-Changed` picks tests by tag and `covers` lines; it runs everything when `base` or `access` changed. The same script runs `tools/check_docs.py` for the document tables.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Mean FLIP limit | 0.02 | 0.005 to 0.05 | estimate |
| Benchmark regression limit | 10% | 5 to 20% | tuned |
| Parallel headless processes | 8 | 1 to 16 | 8 cores |
| Scenario time limit | 180 s sim | 1 to 3,600 | tuned |

## Data

```json
{ "name": "turret_arc_view", "scene": "tests/turret.luau", "tick": 120,
  "camera": {"pose": "turret_close"}, "mean_flip_max": 0.02, "driver": "<version>" }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `test.list` | `filter`, `tags` | Available tests |
| `test.run` | `filter`, `tags`, `seeds` | Run tests, return a job handle |
| `test.results` | `job` | Passes, failures, replay paths |
| `test.accept_image` | `name` | Replace a golden image with the last result |
| `test.balance` | `scenario`, `runs`, `seed`, `params` | Batch of fights with statistics |
| `test.replay_verify` | `replay`, `threads` | Replay and compare every hash |
| `test.bisect` | `replay`, `threads` | Find the first differing tick and field |
| `perf.bench` | `scenes`, `seconds`, `save_baseline` | Run reference scenes against budgets |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/tests/last` | Last run's summary |
| `test.finished` | Job, passed, failed |
| `test.failed` | Name, message, tick, replay path |

## Performance

Headless R2 should run at 20× real time or better (under 0.8 ms a tick), so 100 tests of 60 s sim on 8 processes finish within 40 s. Image tests share one game process.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Harness catches failure | A test that must fail | Reported failed, with replay |
| Replay of failure | Load that replay | Same failure at the same tick |
| Image noise floor | Same golden shot 10 times | All pass with mean FLIP under 0.005 |
| Image sensitivity | Remove one turret | The comparison fails |
| Bench stability | R2 three times | p95 within 3% |

## Build steps

1. [x] M0: `tests.exe`, scenario runner, `expect`, `check.ps1`.
2. [x] M1: Determinism and replay checks; failure replays.
3. M2: Golden images; R3-style renderer benchmark.
4. M5: All reference scenes present so far, baselines, balance batches.

## Sources

- [FLIP](https://github.com/NVlabs/flip)
- Win-rate margins: normal approximation, 1.96 × sqrt(0.25 / n)
