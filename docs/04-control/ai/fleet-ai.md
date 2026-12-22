---
title: Fleet AI
area: 04-control/ai
milestones: [M6, M7, M9]
depends_on: [04-control/fleet/battle-planning.md, 04-control/fleet/orders.md, 04-control/ai/captain-ai.md]
status: draft
---

# Fleet AI

## Summary

The fleet AI reads its side's tracks, picks a plan template, fills it with its own groups and runs it through the same [Plan](../fleet/battle-planning.md) system the player uses. It can also only propose, leaving the player to approve.

## Design

### Loop

At 1 Hz per side.

```text
assess -> (keep, adapt or replace plan) -> allocate groups -> issue -> watch triggers
```

### Assessment

For each group on both sides, from tracks only:

| Measure | Meaning |
| --- | --- |
| `offence` | Damage per second it can apply, by target class |
| `staying` | Shields, armour and hull as effective health |
| `point_defence` | Ability to stop strike craft and torpedoes |
| `mobility` | Speed, acceleration, turn |
| `confidence` | Age and quality of the tracks |

Group power is `sqrt(offence × staying)`. Offence against staying power is the core of the [Hughes salvo model](https://en.wikipedia.org/wiki/Salvo_combat_model), which fits the salvo weapons here (torpedoes, macrocannon) well. A coarse **threat grid** of who can hurt what where is updated alongside, after [influence maps](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter30_Modular_Tactical_Influence_Maps.pdf), stored as spheres around groups rather than a 3D grid.

Unknown ships count at the class average, with a doctrine-set pessimism.

### Plan library

Templates are ordinary plan files with roles and conditions, in `data/rules/plans/`.

| Template | Idea | Good when |
| --- | --- | --- |
| `line_engagement` | Capitals in a broadside line, screens ahead | Even or better odds, open space |
| `pincer` | Two groups from separated bearings, time on target | Enemy is slow to turn |
| `strike_first` | Fighters and bombers strip shields before capitals close | Fighter advantage |
| `pin_and_flank` | Heavy group holds attention, fast group takes the stern | Speed advantage |
| `defend` | Screen a protectee, hold | Objective to protect |
| `ambush` | Wait behind a body or field, trigger on range | Terrain available |
| `withdraw` | Rear guard and staged retreat | Bad odds |

Each template states preconditions and roles with required capabilities.

### Choosing and allocating

1. Filter templates by preconditions.
2. For each, assign groups to roles by best suitability (minimum total mismatch, the same assignment solver as [formation slots](../fleet/formations.md#slot-assignment)); 20 groups is trivial.
3. Score with a quick estimate: salvo-style exchange over the plan's timeline, travel time from `eta`, doctrine bias.
4. Optionally run [rollouts](../fleet/battle-planning.md#preview-by-simulating-ahead) of the best three, only while paused or before the battle. A live game never waits for them.
5. Pick the best, with a seeded random pick among those within 5%.

Rollouts run on wall-clock time, so their choice enters the sim as a stamped `plan.execute` command. Replays repeat the command, not the search.

This is a hand-written plan library with scoring, in the spirit of [plan-space planning for multi-unit combat](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter13_Hierarchical_Plan-Space_Planning_for_Multi-unit_Combat_Maneuvers.pdf), without open-ended search: plans stay readable and editable.

### Reacting

| Observation | Response |
| --- | --- |
| Sync slipping | Handled by the plan runner |
| Group below strength | Pull it back, move a reserve into its role |
| Enemy splits | Re-assign focus; keep at least local parity |
| New large contact | Re-assess now; change posture |
| Flank exposed | Move the screen; turn the line (`together`) |
| Win odds below threshold | Switch to `withdraw` |

A plan is replaced only if the new one scores 25% better or the current one's preconditions fail, and no sooner than 60 s after the last change. Focus fire is limited to what is needed to kill, so fire is not wasted.

### Allocation rules

Keep a reserve of 15 to 25% of power. Screens stay with what they protect. Never send fighters alone into intact point defence unless the template is a saturation strike. A group holding any player-controlled ship, or given a player order, is left alone and counted as a fixed piece.

### Modes

| Mode | Behaviour |
| --- | --- |
| `command` | Issues and runs plans |
| `advise` | Builds proposals; the player approves or edits |
| `off` | Only captains and standing orders |

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `decision_hz` | 1 | 0.2 to 2 | estimate |
| `replace_margin_frac` | 0.25 | 0.05 to 1 | tuned |
| `min_plan_life_s` | 60 | 10 to 600 | tuned |
| `reserve_frac` | 0.2 | 0 to 0.5 | tuned |
| `tie_band_frac` | 0.05 | 0 to 0.2 | tuned |

## Data

```cpp
struct FleetBrain { SideId side; FleetAiMode mode; PlanId active; DoctrineId doctrine; u32 last_change_tick; DecisionRing log; };
```

```json
{ "id": "pincer", "preconditions": { "odds_min": 0.8, "groups_min": 2 },
  "roles": [ { "id": "hammer", "needs": { "staying": "high" } },
             { "id": "flank", "needs": { "mobility": "high" } } ],
  "plan": "data/plans/pincer.json" }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ai.set_fleet_mode` | fleet, mode | `command`, `advise` or `off` |
| `ai.set_fleet_goal` | fleet, goal (destroy, defend, delay, escape), subject | Objective to plan for |
| `ai.approve_proposal` | fleet, proposal id | Execute an advised plan |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/fleets/<id>/ai` | Assessment, odds, active template, scores |
| `/fleets/<id>/ai/proposals` | Plans with estimated outcome and reasons |
| `ai.plan_chosen` | fleet, template, scores |
| `ai.proposal_ready` | fleet, proposal |

## Performance

Scene R4. Assessment and template scoring at 1 Hz per side, estimate under 1 ms per decision, so under 0.04 ms a tick for two sides. Rollouts are outside the tick budget.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `beats_charge` | Fleet AI against attack-nearest, equal forces, mirrored | Wins over 65% |
| `withdraws` | Odds 0.3 | `withdraw` chosen within 10 s |
| `no_thrash` | 20-minute battle | No more than 1 replacement per 60 s |
| `respects_player` | Player takes one group | Fleet AI issues it no orders |
| `fair_sight` | Hidden flanking group | No reaction before detection |

## Build steps

1. M6: Assessment and three templates (`line_engagement`, `pin_and_flank`, `withdraw`).
2. M6: Role assignment, triggers, hysteresis, `advise` mode.
3. M6: Full template set; rollout scoring.
4. M7: Ambush and cover using bodies and fields.
5. M9: Imperium doctrine and salvo-weapon timing.

## Sources

- [Salvo combat model](https://en.wikipedia.org/wiki/Salvo_combat_model)
- [Game AI Pro 2, Modular tactical influence maps](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter30_Modular_Tactical_Influence_Maps.pdf) (introduction)
- [Game AI Pro, Hierarchical plan-space planning](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter13_Hierarchical_Plan-Space_Planning_for_Multi-unit_Combat_Maneuvers.pdf) (introduction)
