---
title: Battle planning
area: 04-control/fleet
milestones: [M6, M7]
depends_on: [04-control/fleet/orders.md, 04-control/fleet/formations.md, 02-simulation/flight/flight-computer.md, 04-control/time-control.md]
status: draft
---

# Battle planning

## Summary

A plan is data: groups, phases, tasks, sync points, triggers and fallbacks. A solver works backwards from when and how each group must arrive, gets each ship's travel time from the same motion profile the flight computer flies, and then keeps correcting as the battle runs. Players, scripts, fleet AI and Claude edit and run the same object.

## Design

### Parts of a plan

| Part | Meaning |
| --- | --- |
| `groups` | Named roles bound to groups (`hammer`, `flank`), so a saved plan can be reused |
| `anchors` | Reference points: a point, a ship, a planet, a track |
| `phases` | Ordered stages with an entry condition and an exit condition |
| `tasks` | An [order](orders.md) for one group within a phase, with its arrival constraint and optional `start_when` |
| `syncs` | Sets of tasks that must `arrive`, `turn` or `fire` together (`kind`) |
| `triggers` | Condition to action, active in named phases |
| `fallbacks` | What to do when a task or tolerance fails |

### Conditions

Conditions are trees of `all`, `any`, `not` and predicates. No free-form code, so they can be drawn in the UI, checked and replayed. They are evaluated at 10 Hz on the side's own tracks, so a plan cannot know what its sensors do not.

| Predicate | True when |
| --- | --- |
| `time_since` | Seconds since plan or phase start |
| `in_position` | A fraction of a group is inside position and heading tolerance |
| `shields_below` | A target facing is below a fraction |
| `strength_below` | A group or enemy falls below a fraction |
| `destroyed` | A ship or subsystem is gone |
| `enemy_within` | A hostile track is inside a range of an anchor |
| `signal` | The player, a script or an agent raised a named signal |
| `query` | Any query path compared with a value (escape hatch) |

### Arrival time

The solver must call the flight computer's estimator, `eta(ship, start_state, goal_state, limits)`, so that plan and flight agree. This is the version 1 model, using [baselines](../../00-foundation/baselines.md#ship-classes).

Turning through angle θ from rest, with full turn rate ω reached in time t_r:

```text
T_turn = θ/ω + t_r            if θ >= ω t_r
T_turn = 2 sqrt(θ t_r / ω)    otherwise
```

Covering distance d with forward acceleration a, braking b, cruise speed v and arrival speed v_f:

```text
T_move = v/a + (v - v_f)/b + d_cruise / v
d_cruise = d - v^2/(2a) - (v^2 - v_f^2)/(2b)
If d_cruise < 0:  v^2 = (d + v_f^2/(2b)) * 2ab/(a+b), d_cruise = 0
```

`T = turn onto track + move + turn to final heading`. The three are added, which is safe but pessimistic: a capital can often turn during cruise, and the estimator should use that once the flight computer does. It also compares braking on reverse thrusters with flip-and-burn (turn 180°, brake on main engines) and takes the faster. Plans use 90% of acceleration, braking and speed limit, leaving 10% to correct errors.

### Time on target

1. For each task in a sync, get the earliest arrival `T_min`, then subtract its **effect lead** (torpedo flight, shell flight) so that effects coincide.
2. `T* = max` over tasks. The slowest task sets the time.
3. Every other task absorbs the slack. Fighters and drones **depart late** (they stay screened and rested). Capitals **cruise slower** (they keep formation and can still speed up).
4. For slower cruise, with `k = 1/(2a) + 1/(2b)`, `c = d + v_f²/(2b)` and `M = T_move + v_f/b`: `v = (M − sqrt(M² − 4kc)) / (2k)`. This holds for `v ≥ v_f`; otherwise depart late.
5. A group's time is its slowest ship's, plus the time to form up.

For moving anchors, predict the anchor at `T*`, recompute, and repeat three times. A `turn` sync aligns the start of turns the same way. A `fire` sync holds fire until every task reports a firing solution, or its tolerance runs out.

### Worked example

A Star Destroyer, a CR90 and 12 X-wings strike a cruiser. All start at rest in formation. Values below are after the 90% margin; turn rates are full.

| | Star Destroyer | CR90 | X-wings |
| --- | --- | --- | --- |
| a / b (m/s²) | 7.2 / 1.8 | 22.5 / 5.625 | 54 / 27 |
| speed (m/s) | 108 | 225 | 360 |
| Travel | 12 km, to 10 km range | 30 km, to 7 km | 60 km, to 6 km release |
| Turn on / final | 40° / 90° | 120° / 30° | 20° / none |
| Arrival speed | 0 | 0 | 300 m/s |
| Turn on (s) | 38.7 | 13.0 | 0.6 |
| Accelerate / cruise / brake (s) | 15.0 / 73.6 / 60.0 | 10.0 / 108.3 / 40.0 | 6.7 / 161.3 / 2.2 |
| Final turn (s) | 72.0 | 5.5 | 0 |
| `T_min` (s) | **259.3** | 176.8 | 170.8 |

The Star Destroyer sets `T* = 259.3 s`. The CR90 has 240.8 s for its move and cruises at 133 m/s. The X-wings' torpedoes need 6 km / 600 m/s = 10 s, so they must release at 249.3 s: they wait 78.5 s, then fly the full profile. Turbolaser flight (about 3 s) is within tolerance, but the solver includes it as a fire-delay offset.

Flip-and-burn would take the CR90 143 s for the move instead of 158 s, and the Star Destroyer 155 s instead of 149 s, so only the corvette would flip when hurrying. It does not need to here.

### Preview by simulating ahead

| Level | What it does | Use |
| --- | --- | --- |
| Path preview | Motion profiles and formation frames only; ghosts on a timeline scrubber | Live while editing |
| Rollout | Copy a snapshot and run the full sim headless with a chosen enemy AI, several seeds | On request: "how does this go?" |

A rollout runs as a separate low-priority job on a copy and never writes to the live world. At the 4 ms tick budget, 120 s of R4 is 7,200 ticks, about 29 s of full-machine time, so it runs best while [paused](../time-control.md). The preview must use only what the side knows: enemy ships come from tracks, unseen ships are absent, and the screen says so.

### Meeting reality

Each second, per task, the runner compares predicted arrival with `T*`.

```text
error <= tolerance / 2     adjust cruise speed only
speed margin exhausted     apply the sync policy
path blocked or part lost  re-solve this task
```

| Sync policy | Effect |
| --- | --- |
| `slip` | Move `T*` later; others slow down or loiter |
| `press` | The late task comes when it can; others keep time |
| `gate` | Hold at an assembly point until the trigger is true |
| `abort` | Run the fallback |

`slip` has a limit (`max_slip_s`), after which the fallback runs. Fallbacks are ordinary phases: `retreat`, `regroup`, `press`, or `ask_player` (with a timeout and a default, and optional auto-pause). A group that loses its guide or falls under `min_strength_frac` raises the same path.

### Live edits and saving

Every edit is a `plan.*` command with a tick, so replays reproduce it. A plan has a revision number; editing a running plan re-solves only affected tasks. Completed phases are read-only. Dragging one group off the plan creates a manual override: its task is `detached` until `plan.rejoin`.

Plans save to `data/plans/<id>.json`. Saved plans store roles and anchors relative to the objective, not ship ids or world positions; loading binds them.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `performance_margin_frac` | 0.10 | 0 to 0.3 | estimate |
| `sync_tolerance_s` | 2 | 0.5 to 30 | [roadmap M6](../../06-roadmap/README.md) |
| `in_position_m` | 1 × ship length, at least 100 | 25 to 5,000 | estimate |
| `in_position_deg` | 5 | 1 to 20 | estimate |
| `max_slip_s` | 60 | 0 to 600 | tuned |
| `replan_hz` | 1 | 0.2 to 10 | estimate |

## Data

A complete plan. Positions are relative to `objective`, in a frame fixed when the plan starts.

```json
{
  "id": "hammer_and_flank", "revision": 1, "side": "blue",
  "anchors": { "objective": { "track": "/ships/lunar_01", "axes": "fixed_at_start" } },
  "groups": { "hammer": "/groups/blue_isd", "flank": "/groups/blue_cr90", "strike": "/groups/red_squadron" },
  "phases": [
    { "id": "approach",
      "exit": { "any": [ { "in_position": { "group": "hammer", "frac": 1.0 } },
                         { "time_since": { "phase_s": 420 } } ] },
      "tasks": [
        { "id": "h1", "group": "hammer", "order": "order.move",
          "to": { "anchor": "objective", "right_m": 0, "up_m": 0, "fwd_m": -10000 },
          "facing": { "rule": "broadside", "target": "objective", "side": "auto" },
          "arrive_speed_mps": 0, "formation": "broadside_line", "rules": { "fire": "hold" } },
        { "id": "f1", "group": "flank", "order": "order.move",
          "to": { "anchor": "objective", "right_m": 7000, "up_m": 0, "fwd_m": 0 },
          "facing": { "rule": "face", "target": "objective" }, "arrive_speed_mps": 0 },
        { "id": "s1", "group": "strike", "order": "order.move",
          "to": { "anchor": "objective", "right_m": 0, "up_m": 6000, "fwd_m": 0 },
          "facing": { "rule": "face", "target": "objective" },
          "arrive_speed_mps": 300, "formation": "finger_four", "effect_lead_s": 10 }
      ] },
    { "id": "strike",
      "tasks": [
        { "id": "h2", "group": "hammer", "order": "order.attack", "target": "objective",
          "rules": { "fire": "free" } },
        { "id": "f2", "group": "flank", "order": "order.attack", "target": "objective",
          "subsystem": "engine" },
        { "id": "s2", "group": "strike", "order": "order.attack", "target": "objective",
          "subsystem": "lance" }
      ],
      "exit": { "any": [ { "destroyed": "objective" },
                         { "strength_below": { "group": "hammer", "frac": 0.4 } } ] } }
  ],
  "syncs": [ { "id": "tot", "kind": "arrive", "tasks": ["h1", "f1", "s1"], "policy": "slip", "tolerance_s": 2, "max_slip_s": 60 } ],
  "triggers": [
    { "id": "torps_on_shields_down", "phases": ["strike"], "once": true,
      "when": { "shields_below": { "target": "objective", "facing": "aft", "frac": 0.1 } },
      "then": [ { "signal": "aft_open" }, { "order": "order.attack", "group": "strike", "subsystem": "engine" } ] }
  ],
  "fallbacks": [
    { "id": "broken", "when": { "strength_below": { "group": "hammer", "frac": 0.4 } },
      "then": [ { "order": "order.retreat", "group": "all" } ] }
  ]
}
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `plan.create` | id, side, template | New plan |
| `plan.set_item` | plan, path, value | Add or change a group, anchor, phase, task, sync, trigger or fallback |
| `plan.remove_item` | plan, path | Remove one |
| `plan.solve` | plan | Compute paths, departure times, `T*` and warnings |
| `plan.rollout` | plan, seeds, horizon_s, enemy_ai | Run headless previews |
| `plan.cancel_rollout` | plan, job | Stop a preview |
| `plan.execute` | plan, bindings | Start |
| `plan.signal` | plan, name | Raise a signal |
| `plan.advance` | plan, phase | Force a phase change |
| `plan.rejoin` | plan, group | Return a detached group |
| `plan.pause` | plan | Hold: finish turns, stop advancing |
| `plan.abort` | plan, fallback | Stop, optionally running a fallback |
| `plan.save` | plan, id | Write to `data/plans` |
| `plan.load` | id, bindings | Load and bind |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/plans/<id>` | Full plan, state, revision |
| `/plans/<id>/timeline` | Per task: departure, ETA, slack, path points |
| `/plans/<id>/warnings` | Infeasible tasks, collisions of paths, fuel shortfall |
| `/plans/<id>/rollouts` | Per seed: outcome, losses, sync errors |
| `plan.phase_started` | plan, phase |
| `plan.trigger_fired` | plan, trigger, values that made it true |
| `plan.slipped`, `plan.sync_missed` | plan, sync, seconds |
| `plan.fallback_started` | plan, fallback, cause |

## Performance

Scene R4. Solving 100 ships is closed-form arithmetic, estimate under 1 ms; path checks against large obstacles may spread over several ticks. Running plans cost under 0.02 ms a tick. A rollout needs a second world in memory and stays within the 16 GB main memory budget by allowing one at a time.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `eta_unit` | The three ships above | `T_min` within 0.5 s of 259.3, 176.8, 170.8 |
| `eta_vs_flight` | 100 random start and goal states | Estimator within 2% of flown time |
| `tot_three` | Plan above, no enemy | All three effects within 2 s |
| `slip` | Damage one main engine during approach | `plan.slipped`; others still within 2 s |
| `trigger_replay` | Replay a battle with triggers | Same state hashes |
| `live_edit` | Move a waypoint mid-phase | Only affected tasks re-solved |
| `no_leak` | Hidden enemy present during rollout | Rollout does not contain it |

## Build steps

1. M6: `eta` with tests against flight.
2. M6: Plan data, phases, tasks, `plan.execute`.
3. M6: Sync solver and correction loop.
4. M6: Conditions, triggers, fallbacks.
5. M6: Save, load, bindings, live edits.
6. M6: Path preview; then rollouts using world snapshots.
7. M7: Paths around asteroids and gravity wells; orbit-aware `eta`.

## Open questions

- In a gravity well the closed-form `eta` is wrong. The likely answer is numerical integration of the same profile; confirm at M7.
- Should rollouts share the job system with the live game while it runs, or only run when paused? Measure at M6.

## Sources

- Ship figures: [shared baselines](../../00-foundation/baselines.md). The motion, turn and arrival formulas are derived here; no external source was used.
