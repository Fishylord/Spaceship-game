---
title: Pilot AI
area: 04-control/ai
milestones: [M3, M4, M6, M7, M8]
depends_on: [02-simulation/flight/flight-computer.md, 02-simulation/weapons/turrets/fire-control.md, 04-control/fleet/orders.md]
status: draft
---

# Pilot AI

## Summary

Each pilot scores a small set of manoeuvres by utility ten times a second, then tests a few candidate flight paths for safety and aim before writing `HelmIntent` and `WeaponIntent`. Skill limits what the pilot notices and how fast and precisely it reacts. It never changes the ship's physics.

## Design

### Decision approach

Utility scoring picks a manoeuvre; a short path sampler flies it. Utility handles many competing pressures smoothly, is data the tuner can change, and can report why it chose. A behaviour tree needs a hand-ordered priority that dogfights do not have. A goal planner such as [F.E.A.R.'s](https://pages.cs.wisc.edu/~dyer/cs540/handouts/gdc2006_orkin_jeff_fear.pdf) suits sequences of discrete actions, not continuous geometry. A learned policy cannot be explained or edited by hand.

Each manoeuvre multiplies considerations (inputs mapped to 0..1 by preset curves), with a compensation factor for their number (from memory, Dave Mark's method), and gets a rank: survival 3, order 2, opportunity 1. The highest rank with a score above 0.05 wins, then the best score, with a 15% bonus for the current choice to stop flicker. See [utility theory](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter09_An_Introduction_to_Utility_Theory.pdf) and [dual utility](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter03_Dual-Utility_Reasoning.pdf).

| Manoeuvre | Chosen when |
| --- | --- |
| `pursue_lead` | In range, small angle: get guns on |
| `pursue_lag` | Closing too fast; stay behind without overshooting |
| `reposition` | Cannot turn inside the target: trade distance for angle |
| `extend` | Losing the turn fight: open range, then re-engage |
| `break` | Attacker has a firing solution |
| `jink` | Under fire at medium range |
| `attack_run`, `egress` | Strike on a large ship |
| `hold_slot`, `rejoin` | Formation orders |
| `evade_missile` | Guided weapon inbound |
| `return` | Bingo fuel, empty stores, heavy damage |

### Space combat geometry

In vacuum the nose and the velocity are separate. The velocity vector turns at most at `a/v`, with a circle of `v²/a`. An X-wing at 300 m/s using main engines at 60 m/s² turns its path at 11.5°/s on a 1.5 km circle, while its nose turns at 90°/s. So:

- Slower is tighter. The pilot picks a combat speed for the geometry, not the maximum.
- Turning the velocity means pointing main engines across it, which takes the guns off target. The pilot alternates **move** and **shoot** windows.
- With assist off (skilled pilots only), it keeps velocity and turns freely to fire sideways or backwards.

Pursuit terms (lead, lag, yo-yo) come from [basic fighter manoeuvres](https://en.wikipedia.org/wiki/Basic_fighter_maneuvers), rebuilt for no gravity. "Energy" here means speed in a useful direction and spare room to turn.

### Aiming

Fixed guns need the nose on the lead point. Solve `|p + v t| = s t` for the smallest positive `t` (`p`, `v` relative position and velocity, `s` bolt speed 1,500 m/s); aim along `p + v t`, plus half the estimated acceleration times `t²` for skilled pilots. Fire when the error is inside `atan(target_radius / range)`: 0.43° for a 6 m radius at 800 m, 0.14° at 2.5 km.

A 10 Hz intent cannot track that. `HelmIntent` therefore needs a **point-at** mode (target track, lead rule, error offset) that the flight computer follows at 60 Hz.

### Evasion

A sideways jink moves the ship `½ a t²` during the bolt's flight. At 1.5 km (`t` = 1 s, `a` = 30 m/s²) that is 15 m, enough to miss. At 800 m it is 4 m, so close in the only answer is to break so hard that the attacker overshoots. Jinks use the pilot's random stream and random durations of 0.3 to 1 s.

### Attacking capital ships

Each capital has an **exposure map**, shared by all attackers: for 642 directions and three ranges, the expected point-defence damage per second from turrets whose [arcs](../../02-simulation/weapons/turrets/fire-control.md) reach there. Destroyed turrets open real holes. It is built from what the side has identified; unknown ships use the class outline.

The run is: pick the lowest-exposure approach that still reaches the ordered subsystem, fly in weaving, release at weapon range, break away along the next low-exposure line. Very skilled pilots fly inside the shield radius and hug the hull below turret depression limits.

### Avoidance

Two layers, checked every decision.

1. **Sampler.** Make about 32 candidate intents around the manoeuvre's wish. Roll each forward with a simple kinematic model for 1.5 to 8 s. Score collision time, progress, aim and exposure. This is close to [context steering](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter18_Context_Steering_Behavior-Driven_Steering_at_the_Macro_Scale.pdf): danger masks, interest chooses.
2. **Hard limit.** If time to impact is under the time needed to dodge, override. Dodging `D` sideways takes `sqrt(2D/a)`: 500 m at 30 m/s² is 5.8 s, or 2.3 km of travel at 400 m/s. Look-ahead scales with this.

| Hazard | Source |
| --- | --- |
| Capital ships | Hull proxy boxes, not the render mesh |
| [Asteroids](../../03-world/space/asteroids.md) | Spatial query of rocks in the swept volume; in dense fields, cap speed to sensor range |
| [Terrain](../../03-world/planets/terrain.md) | Height samples along the path, plus pull-up height `v_down²/(2a_up)` |
| Friends | Share the dodge by agility, as in [formations](../fleet/formations.md#collisions-inside-the-formation) |
| Friendly fire | Hold fire when a friend is inside the shot cone |

For large obstacles far ahead, a coarse path goes around first ([3D flight navigation](http://www.gameaipro.com/GameAIPro3/GameAIPro3_Chapter21_3D_Flight_Navigation_Using_Sparse_Voxel_Octrees.pdf) is the model if proxies are not enough).

### Atmosphere and gravity

The pilot asks the flight computer for the current envelope: available acceleration per axis, stall and structural limits, drag. It does not model aerodynamics itself. In air, altitude and speed are true energy: climb to store it, avoid slow turns near the ground, and use terrain to break line of sight ([atmospheric flight](../../03-world/planets/atmospheric-flight.md)).

### Skill

| Trait | Rookie | Veteran | Ace |
| --- | --- | --- | --- |
| Reaction delay | 0.6 s | 0.3 s | 0.15 s |
| Tracks attended | 2 | 4 | 8 |
| Aim error (1 sigma) | 0.6° | 0.25° | 0.1° |
| Rear awareness chance per look | 0.2 | 0.5 | 0.8 |
| Sampler horizon / candidates | 1.5 s / 16 | 3 s / 32 | 5 s / 48 |
| Manoeuvres | no assist-off | most | all |

Perception reads the side's tracks through a delay buffer, sees best in the forward cone, and needs time to notice an attacker behind. Aim error is slow filtered noise, not per-shot jitter. Stress (damage, pursuers) widens error. No pilot reads true state or exceeds a limit a human has.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `decision_hz` | 10 | fixed | [architecture](../../00-foundation/architecture.md#the-tick) |
| `hysteresis_frac` | 0.15 | 0 to 0.5 | tuned |
| `min_score` | 0.05 | 0 to 0.3 | tuned |
| `candidates` | 32 | 8 to 64 | estimate |
| `exposure_refresh_s` | 2 | 0.5 to 10 | estimate |

## Data

```cpp
struct PilotBrain { SkillProfile skill; Manoeuvre current; TargetId target; float stress; u32 since_tick; DecisionRing log; };
```

```json
{ "id": "break", "rank": 3, "considerations": [
    { "input": "attacker_solution", "curve": "logistic", "min": 0, "max": 1 },
    { "input": "range_m", "curve": "inverse", "min": 200, "max": 2500 } ] }
```

Manoeuvre sets live in `data/rules/pilot/`.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ai.set_skill` | scope, profile or trait values | Set skill |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/ai/pilot` | Manoeuvre, target, stress, skill |
| `ai.behaviour_changed` | ship, old, new, scores |
| `ai.avoidance_override` | ship, hazard, time to impact |

## Performance

Scene R4, 100 pilots. Estimate per decision: perception 3 µs, scoring 2 µs, sampler 15 µs; about 20 µs. 1,000 decisions a second is 20 ms of CPU, or 0.33 ms a tick, spread over threads by entity id. Budget 0.4 ms. Exposure maps: 642 directions × 135 turrets is 87,000 checks per Star Destroyer every 2 s, a background job. Drones use 16 candidates.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `duel_time` | X-wing against TIE, equal skill, 200 seeds | Median 30 to 90 s |
| `skill_order` | Ace against rookie, mirrored | Ace wins over 85% |
| `no_crash` | 50 pilots in an asteroid field, 5 min | Fewer than 1 collision per 100 pilot-minutes |
| `blind_spot` | Destroy turrets on one side | Over 70% of runs use that side |
| `no_cheat` | Enemy outside sensor range | No heading change toward it |
| `human_limits` | Log intents and accelerations | Never exceed the ship's limits |

## Build steps

1. M3: Perception with delay, pursue and break, gun solution, friendly-fire hold.
2. M3: Utility data files, skill profiles, decision log.
3. M4: Exposure map, attack runs, egress.
4. M6: Formation, strike and escort behaviour; path sampler at full strength.
5. M7: Asteroid avoidance.
6. M8: Terrain and atmosphere.

## Sources

- The linked Game AI Pro chapters and F.E.A.R. paper
- [Basic fighter maneuvers](https://en.wikipedia.org/wiki/Basic_fighter_maneuvers)
