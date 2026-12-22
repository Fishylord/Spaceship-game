---
title: AI tuning and debugging
area: 04-control/ai
milestones: [M3, M6, M10]
depends_on: [01-engine/ai-access/testing.md, 01-engine/core/determinism-and-replay.md, 04-control/ai/pilot-ai.md]
status: draft
---

# AI tuning and debugging

## Summary

AI behaviour is tuned from data files with batches of headless battles, judged by fixed metrics and checked on scenarios the tuner never saw. Every AI decision is logged with its inputs, so "why did it do that" has an answer. Difficulty changes skill and judgement, never physics.

## Design

### Claude's two roles

| Role | How | Speed needed |
| --- | --- | --- |
| Developer | Reads logs and metrics, edits curves, doctrine, plan files, Luau and C++, runs batches | Offline |
| Commander | Through MCP as controller `agent`: queries a fleet summary, issues orders and plans | Seconds to minutes per decision |

Claude never writes per-tick control. In commander mode the game pauses (`sim` commands, [time control](../time-control.md)) at decision points: a set interval, a fired trigger, a new contact, a heavy loss. Claude gets the same fog of war as any side, answers with commands, and the sim resumes; or it runs at 0.25× and Claude's commands land when they arrive. Commands are stamped with their tick and recorded, so a replay needs no model. Built-in captains and pilots do everything else.

### Tuning loop

```text
1. State the goal as metrics with target bands.
2. Run a scenario matrix headless: mirrored sides and spawns, many seeds.
3. Read metrics and the worst-case replays.
4. Change parameters (by hand, or an optimiser).
5. Re-run; accept only if training improves AND holdout does not get worse.
```

For numeric weights use the cross-entropy method or CMA-ES over 10 to 40 parameters per behaviour set. Structural changes (a new manoeuvre or consideration) are made by hand.

Headless speed sets the budget. At the 4 ms tick budget on the whole machine, a 10-minute R4 battle is 36,000 ticks, 144 s. Small fights are far cheaper: assuming 0.2 ms a tick, a 60 s duel is 0.7 s, so 1,000 duels take 12 minutes, and several single-threaded runs in parallel should cut that. Measure at M3.

### Metrics

| Metric | Why |
| --- | --- |
| Time to kill against the [balance table](../../00-foundation/baselines.md#time-to-kill) | Overall pacing |
| Win rate by side, mirrored | Should be 50 ± 5% for equal forces |
| Collisions and ground strikes per 100 pilot-minutes | Flying quality |
| Shots hit / fired; fire on friends | Aim and discipline |
| Time with a firing solution; time being in one | Fighter skill |
| Manoeuvre shares and switch rate | Spot dithering and unused behaviour |
| Arc use: working guns bearing | Captain positioning |
| Formation error; sync error | Fleet control |
| Skill ladder: win rate between profiles | Difficulty is ordered |
| CPU time per decision | Budget |

### Against overfitting

- Keep **holdout** scenarios (different ships, terrain, numbers) that the optimiser never sees.
- Score against a pool of opponents: scripted baselines and older versions, not only the newest self.
- Randomise spawn, range and damage state.
- Penalise behaviour that wins by exploiting the sim (a shot-clipping spot, a perfect circle nobody can hit): flag high win rates from a single manoeuvre.
- Watch a few replays per change. Metrics do not measure whether it looks like the source setting.

### Difficulty

| Level | Changes |
| --- | --- |
| Easy | Rookie pilots, slow captain reviews, fleet AI uses one template at a time |
| Normal | Veteran pilots, full captain logic |
| Hard | Veteran and ace mix, rollouts before battle, coordinated focus |
| Ace | Aces, best doctrine settings |

Never extra health, damage, thrust or sight. A scenario may change forces, and the UI says so.

### Why did it do that

Each brain keeps a ring of decision records:

```text
tick, layer, chosen, top 3 options with every consideration's input and score,
target track, order id, overrides (avoidance, higher authority), skill delay applied
```

Tools built on it:

- The query `/ships/<id>/ai/explain` returns the last or a given tick's record in plain sentences.
- Inspector panel: live scores as bars, the sampler's candidate paths coloured by score, perceived tracks against true ones, exposure maps.
- Timeline scrubbing: jump to a `ai.behaviour_changed` event, step ticks. This follows the recorder idea in [Debugging AI with Instant In-Game Scrubbing](http://www.gameaipro.com/GameAIPro3/GameAIPro3_Chapter06_Debugging_AI_with_Instant_In-Game_Scrubbing.pdf); here replay determinism lets detail be regenerated after the fact.
- **What-if:** from a snapshot, change one weight, re-run, and compare the two event logs.
- Batch outliers save seed and tick, ready to replay.

Logging never affects the state hash. Full detail is off by default: record choices for all, considerations for watched ships, and replay to get the rest.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `log_seconds` | 60 | 10 to 600 | estimate |
| `batch_seeds` | 200 | 20 to 5,000 | estimate |
| `holdout_frac` | 0.3 | 0.1 to 0.5 | estimate |
| `cem_population` | 40 | 10 to 200 | estimate |

## Data

Parameters live in `data/rules/`: `pilot/`, `doctrine/`, `plans/`, and `difficulty.json`. A tuning job is a scenario list, metric bands, the parameter paths it may change and their limits:

```json
{ "id": "dogfight_v1", "train": ["duel_open", "4v4_open"], "holdout": ["4v4_debris"],
  "metrics": { "ttk_s": [30, 90], "collisions_per_100min": [0, 1] },
  "params": [ { "path": "pilot/veteran.hysteresis_frac", "min": 0.05, "max": 0.3 } ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ai.set_difficulty` | side, level | Apply skill and judgement presets |
| `ai.set_param` | scope, path, value | Change one tuning value live (recorded) |
| `ai.set_log` | scope, level | Choose decision log detail |
| `ai.reload` | path | Reload AI data files |

Batch runs use the `test` domain.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/ai/decisions` | Records, filtered by tick range and layer |
| `/ships/<id>/ai/explain` | One decision in sentences |
| `/ai/metrics` | Running metrics for the current battle |
| `ai.param_changed` | scope, path, old, new |

## Performance

Scene R4. Choice records of about 64 bytes at 10 Hz for 114 brains over 60 s are about 4 MB. Full detail (about 1 KB) for 8 watched brains is under 5 MB. Cost under 0.01 ms a tick.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `log_neutral` | Same battle with logging off and full | Identical state hashes |
| `explain` | Any `ai.behaviour_changed` | Record exists and names the winning inputs |
| `agent_replay` | Claude commands a battle, then replay without MCP | Identical hashes |
| `ladder` | Difficulty levels against each other | Each beats the one below over 60% |
| `batch_repeat` | Same batch twice | Identical metrics |

## Build steps

1. M3: Decision records, the explain query, duel metrics.
2. M3: Scenario matrix in the headless runner with mirroring and seeds.
3. M6: Inspector views, what-if, difficulty presets.
4. M6: Agent commander mode with pause at decision points.
5. M10: Optimiser with holdout gate.

## Sources

- [Game AI Pro 3, Debugging AI with Instant In-Game Scrubbing](http://www.gameaipro.com/GameAIPro3/GameAIPro3_Chapter06_Debugging_AI_with_Instant_In-Game_Scrubbing.pdf)
- [Game AI Pro 3, Choosing effective utility-based considerations](http://www.gameaipro.com/GameAIPro3/GameAIPro3_Chapter13_Choosing_Effective_Utility-Based_Considerations.pdf)
