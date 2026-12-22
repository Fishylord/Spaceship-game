---
title: Planning view
area: 04-control/ui
milestones: [M6]
depends_on: [04-control/ui/tactical-view.md, 04-control/time-control.md, 04-control/fleet/battle-planning.md, 04-control/fleet/formations.md]
status: draft
---

## Summary

The tactical map plus a timeline: the player lays out who goes where and when, sees ghost ships at any future moment, links groups to arrive, turn and fire together, and checks the plan by simulating it ahead. The plan itself is defined in [battle planning](../fleet/battle-planning.md); this document is the screen.

## Design

### Screen

```text
+----------------------------------------------------------------------+
| PLAN "Pincer" (draft)   [Rollout 3:00] [Execute] [Undo]     PAUSED    |
|                                                                      |
|        3D map: solid = now, ghost = at playhead, line = path         |
|              (A)- - - >[A ghost]                                     |
|                               \                                      |
|                                X  enemy (assumed course)             |
|                               /                                      |
|              (B)- - - - - >[B ghost]        warnings: B late 4 s     |
|----------------------------------------------------------------------|
|         0:00      0:30      1:00    | 1:30      2:00      2:30       |
| Line    [move to P1.........][turn 90][=fire==========]              |
| Escort  [screen Line.......................................]         |
| Bombers [hold.....][run in............]*torps                        |
|                        arrive-together ^^       playhead |           |
+----------------------------------------------------------------------+
```

One row per group, expandable to ships. Blocks are plan steps. Their length is the estimated duration from the flight computer.

### Editing

- `RMB` on the map adds a step at the playhead for the selected group, with the same drag for facing, height and roll as [tactical view](tactical-view.md).
- Drag a ghost to move a destination; drag a block to change its start; drag its edge to set a required time.
- **Links** join steps across rows: arrive together, turn together, fire together. Select the steps and press `G`, `X` or `C`. A link is drawn as a bar across rows.
- **Triggers** let a step start on a condition instead of a time ("when shields down"). Its block is hatched because its time is a guess.
- The formation for a step is chosen from [formations](../fleet/formations.md); ghosts show each slot at true size.

For "arrive together" the planner asks each group for its fastest time, takes the longest, and slows the others. The row shows each group's slack. A time that cannot be met turns the block red and names the limiting ship.

### Two levels of preview

| Level | Method | Speed | Answers |
| --- | --- | --- | --- |
| Path preview | `plan.solve`: motion profiles and formation frames | Updates while dragging | Where and when ships will be |
| Rollout (`V`) | `plan.rollout`: a copy of the world runs ahead | Background, progress bar | Collisions, firing arcs, losses, whether triggers fire |

Both are defined in [battle planning](../fleet/battle-planning.md#preview-by-simulating-ahead). The screen's job is to show what was assumed: a rollout contains only what your side knows, so unseen ships are absent, and the panel names the enemy behaviour and seed count used. It is a possible outcome, not a promise.

After a rollout the playhead scrubs through its recorded samples: ghosts move and turn, shots appear as lines, and marks on the timeline show predicted events. With several seeds, one is shown and faint trails show the spread of the others. Editing a step marks later results as stale.

### Paused and live

While paused, everything is editable and `plan.execute` applies on the next tick. While running, a "now" line sweeps the timeline; blocks behind it are locked, the current block can be cut short, and later ones are edited freely. An edit to a committed plan shows as pending until `Enter`. When reality drifts from the plan by more than a tolerance, the row shows the lag and [auto-slow](../time-control.md) may pause.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Default horizon | 180 s | 30 to 900 s | tuned |
| Preview sample rate | 2 Hz | 1 to 10 Hz | tuned |
| Drift warning | 5 s or 500 m | | tuned |
| Arrival tolerance | 2 s | 0.5 to 10 s | [roadmap M6](../../06-roadmap/README.md) |

## Data

The plan model is owned by [battle planning](../fleet/battle-planning.md). The screen stores only view state:

```json
{ "plan": "pincer", "playhead_s": 90, "rows_expanded": ["line"], "horizon_s": 180 }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ui.open_plan` | `plan` | Shows it in the planning view |
| `ui.set_playhead` | `time_s` | Moves ghosts |
| `ui.play_ghosts` | `playing`, `rate` | Animates the preview |
| `ui.undo_edit` | | Reverses the last plan edit by submitting the opposite `plan` command |
| `ui.redo_edit` | | Applies it again |

Editing, linking, executing, saving and rollouts use [`plan` commands](../fleet/battle-planning.md#commands).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ui/plan_view` | Plan, playhead, warnings |
| `/plans/<id>/timeline`, `/plans/<id>/rollouts` | ETAs, paths, outcomes (owned by battle planning) |
| `ui.plan_warning` | Step, reason |

## Performance

The screen redraws from the last solved plan and never waits for `plan.solve`. A 180 s rollout is 10,800 ticks: about 11 s for R3 at 1 ms a tick, 43 s for R4 at 4 ms (estimates), so it runs in the background with progress. Ghosts are instanced low-detail hulls, under 0.5 ms GPU.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Arrival link | Three groups, different distances | Arrive within 2 s of each other |
| Ghost accuracy | Scrub to 90 s, then execute to 90 s with no enemy | Each ship within one hull length of its ghost |
| Isolation | Run a rollout during a battle | Battle hashes equal a run without one |
| Fog | Hidden enemy | No preview event involves it |
| Script-driven | Build the pincer only with `ui.drag` and clicks | Plan equals the reference JSON |

## Build steps

1. M6: timeline and rows from the plan model, playhead, instant ghosts.
2. M6: drag editing, links, warnings.
3. M6: rollout playback, spread trails and event marks.
4. M6: live editing, drift display.

## Open questions

- Battle planning needs a way to cancel a running rollout; no command exists yet.

## Sources

None beyond the linked documents. Timeline planning as in Frozen Synapse and similar games (from memory).
