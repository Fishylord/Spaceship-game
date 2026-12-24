---
title: Formations
area: 04-control/fleet
milestones: [M3, M6]
depends_on: [02-simulation/flight/flight-computer.md, 02-simulation/flight/rigid-body-and-inertia.md, 04-control/fleet/orders.md]
status: draft
---

# Formations

## Summary

A formation is a text file of slots laid out around a virtual guide frame that moves no faster and turns no harder than its slowest member allows. Ships are assigned to slots of their class by minimum total squared distance, and each ship holds its slot with its own [flight computer](../../02-simulation/flight/flight-computer.md).

## Design

### Guide frame

The formation flies a **virtual frame** (position, velocity, acceleration, orientation, turn rate), not the leader's hull. A jinking or damaged leader therefore does not whip a ship 5 km out. The frame follows the group's order within these limits, over members that keep station:

```text
v_guide   = 0.85 * min(v_max)          headroom so followers can catch up
a_guide   = 0.70 * min(a_forward)
a_lateral = 0.70 * min(a_side)         50% of forward for fighters, 25% from 150 m
```

With `guide: ship` (a player flying lead), the frame tracks that ship through a 1.5 s low-pass filter and ignores the limits above. Followers that cannot keep up fall back and rejoin.

### Slots and spacing

A slot has a position in the frame, a role, an orientation rule, a priority and, optionally, a child formation. Positions are written in **spacing units**, not metres. The metric gap between neighbours depends on their sizes:

```text
gap(a, b) = k * (r_a + r_b) + 20 m        r = half the ship length
k: tight 1.5, normal 3, loose 8
```

| Pair | Tight | Normal | Loose |
| --- | --- | --- | --- |
| X-wing and X-wing (r 6.25 m) | 39 m | 58 m | 120 m |
| Star Destroyer pair (r 800 m) | 2.4 km | 4.8 km | 12.8 km |
| Lunar pair (r 2,500 m) | 7.5 km | 15.0 km | 40.0 km |

Arm and line shapes add up gaps outwards from slot 0, so mixed sizes never overlap. Grid and sphere shapes use the largest gap among their members.

### Orientation rules

| Rule | Ship heading |
| --- | --- |
| `follow_guide` | Same as the frame (default) |
| `fixed` | A heading given in the frame or the world |
| `velocity` | Along own velocity |
| `face` | Nose at a target or point |
| `broadside` | Target at azimuth +90° or −90°; `side: auto` picks the smaller turn or the side with stronger shields |
| `outward` | Away from the formation centre, for screens |

```text
broadside: f = normalize(cross(up, to_target))   sign chosen by side
```

A rule sets attitude only. The velocity still follows the slot, so a ship can fly sideways.

### Named formations

`g` is the gap, `i` counts from 1 outwards, `s` is −1 for odd `i` and +1 for even, `n = ceil(i / 2)`. Axes are right (R), up (U), forward (F).

| Formation | Use | Slot maths |
| --- | --- | --- |
| `line_abreast` | All forward guns bear; wide search | R = s·n·g |
| `line_astern` | Passing gaps; simple to steer | F = −i·g |
| `wedge` | Default attack; wingmen see the leader | R = s·n·g·sin 45°, F = −n·g·cos 45° |
| `echelon_right` / `_left` | Clear turns to one side | R = ±i·g·0.707, F = −i·g·0.707 |
| `finger_four` | Fighter flight as two pairs | (R, F) in g: (0, 0), (−1, −0.7), (1.5, −0.7), (2.5, −1.4) |
| `diamond` | Four to five escorts, all-round cover | (0, +g), (±g, 0), (0, −g) |
| `wall` | Maximum fire on one bearing | columns c = ceil(√(2N)); R and U on a c-wide grid |
| `box` | Compact 3D block, mutual point defence | n = ceil(N^⅓); n×n×n lattice |
| `sphere_screen` | All-round defence of a centre | i from 0: y = 1 − 2(i + 0.5)/N, θ = i·2.39996 rad, radius ρ = max(protect_radius, g·√(N/4π)) |
| `crescent` | Envelop: horns forward | S = span (120°), ρ = Σg/S, θ from −S/2 to S/2: R = ρ sin θ, F = ρ(1 − cos θ) |
| `cone` | Converging fire from many angles | rings of radius ρ_k = k·g at F = −k·g, φ evenly spaced |
| `broadside_line` | Capital line of battle | line_astern along the axis across the bearing to the enemy; rule `broadside` |
| `staggered_line` | Two lines that fire past each other | two broadside lines, second offset 0.5 g along and 1 g up |
| `picket_wall` | Early warning ahead of a body | wall at F = +standoff, loose |
| `carrier_group` | Protect a carrier | carrier at 0; capital escorts on a ring ρ = 2 g; child `sphere_screen` of pickets; fighter patrol slots at ρ = 5 km |

Check: 100 drones in a sphere at g = 100 m give ρ = 282 m. Around a Star Destroyer, `protect_radius` (at least 1,000 m) takes over.

### Nesting

A slot may hold a child formation. The child's frame sits at the parent slot, and its bounding radius replaces `r` in the gap formula. Depth is limited to 3: fleet, group, flight. A child uses its own shape and limits; the parent frame uses the child's limits as one member.

### Slot assignment

1. Split members and slots into buckets by role and size class. A bomber never takes a screen slot while a screen ship is free.
2. In each bucket, solve minimum total **squared** distance with the Hungarian (Jonker-Volgenant) algorithm, O(N³).
3. Reassign only on formation change, loss or `formation.reassign`, never every tick.

Squared distance matters. In an optimal result, `(start_i − start_j)·(slot_i − slot_j) ≥ 0`, or swapping the two would be cheaper. If both ships fly straight with the same timing, and both starts and slots are at least D apart, their separation never drops below D/√2. This is the idea behind [CAPT](https://publications.ri.cmu.edu/capt-concurrent-assignment-and-planning-of-trajectories-for-multiple-robots). It does not cover unequal ships, which is why buckets come first and avoidance stays on.

### Turning very unequal ships

The order or the solver picks one of four turn modes.

| Mode | What happens | When |
| --- | --- | --- |
| `wheel` | Frame rotates rigidly; outer ships travel faster | Small formations, small angles |
| `together` | Each ship turns in place; slot positions stay fixed in the world | Capital lines changing facing |
| `reslot` | Frame rotates at once; ships are reassigned | Spheres, boxes, fighters |
| `column` | Each ship turns at the same point in space | `line_astern`, asteroid gaps |

The wheel rate is the minimum over members:

```text
w <= turn_rate_i
w <= (v_max_i - v) / radius_i
w <= sqrt(a_lat_i / radius_i)
```

Example: Star Destroyers, outer slot 6 km, guide at 80 m/s. The speed term gives 40/6000 rad/s = 0.38°/s, so 90° takes 236 s. `together` needs 90/1.5 + 12 = 72 s. The default is `reslot` for fighters, `together` for capitals turning more than 30°, else `wheel`.

### Station keeping

The formation system sends each member a moving target; the control loop is the flight computer's `hold slot` primitive.

```text
p = P + R r
v = V + w x (R r)
a = A + alpha x (R r) + w x (w x (R r))
```

Feeding forward `v` and `a` avoids the lag of chasing a point. Tight formations correct hard; loose ones use a wider dead band (5% of gap) and save fuel. A member more than 3 gaps out is `rejoining`: it flies a normal go-to path and the frame ignores it.

### Collisions inside the formation

Each member predicts closest approach with neighbours within 4 gaps. If it falls below `r_a + r_b + 20 m` within the stopping horizon, both sidestep. The more agile ship takes the larger share: `share_a = agility_a / (agility_a + agility_b)`, where agility is side acceleration. So a fighter gets out of a Star Destroyer's way. The sharing idea comes from [ORCA](https://gamma.cs.unc.edu/ORCA/); the full velocity-obstacle solver is not needed for slot keeping.

### Losses

- **Member lost:** default `hold`, leaving the gap. `close_up` moves ships behind forward one at a time. Fighters default to `close_up`, capitals to `hold`.
- **Guide ship lost:** the virtual frame carries on. A `guide: ship` formation passes to the next living slot by priority, blending over 2 s.
- **Ship cannot keep station** (engines shot): it is released as `straggler`. An order flag chooses whether the frame slows for it.

### Player-made formations

In the [planning view](../ui/planning-view.md) the player drags ghost ships, sets a role and orientation rule per slot, previews with real members, then saves. `formation.save` with `from_group` converts current positions into spacing units around the leader. Mirroring and radial repeat are editor helpers.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `spacing_k` (tight, normal, loose) | 1.5, 3, 8 | 1 to 20 | tuned |
| `min_clearance_m` | 20 | 5 to 200 | estimate |
| `guide_speed_frac` | 0.85 | 0.5 to 1 | estimate |
| `guide_accel_frac` | 0.70 | 0.3 to 0.9 | estimate |
| `rejoin_gaps` | 3 | 2 to 10 | tuned |
| `dead_band_frac` | 0.05 | 0 to 0.2 | tuned |
| `guide_filter_s` | 1.5 | 0.5 to 5 | estimate |

## Data

`data/formations/wedge.json`. A file has either a `generator` or explicit `slots`.

```json
{
  "id": "strike_wing", "version": 1, "spacing": "normal", "turn_mode": "auto",
  "on_loss": "close_up",
  "slots": [
    { "id": "lead", "at_u": { "right": 0, "up": 0, "fwd": 0 }, "role": "leader",
      "orientation": { "rule": "follow_guide" }, "priority": 0 },
    { "id": "left", "at_u": { "right": -0.7, "up": 0, "fwd": -0.7 }, "role": "strike",
      "orientation": { "rule": "follow_guide" }, "priority": 1 },
    { "id": "cover", "at_u": { "right": 0, "up": 3, "fwd": -2 }, "role": "escort",
      "child": "finger_four", "priority": 2 }
  ]
}
```

```cpp
struct Formation     { FormationDefId def; FrameState frame; Spacing spacing; TurnMode turn; LossPolicy on_loss; };
struct FormationSlot { EntityId formation; SlotId slot; SlotState state; }; // on_station, rejoining, straggler
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `fleet.set_formation` | fleet, formation, spacing, turn_mode | Arrange the fleet's groups in a shape |
| `group.set_formation` | group, formation, spacing, turn_mode, guide | Arrange a group's ships |
| `formation.set_spacing` | group, spacing or k | Tighten or loosen |
| `formation.set_slot` | group, slot, ship, orientation | Pin a ship or override a slot's rule |
| `formation.reassign` | group | Solve slot assignment again |
| `formation.save` | id, slots or from_group | Write a formation file |
| `formation.delete` | id | Remove a player formation |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/formations/<id>` | Definition: slots, rules, spacing |
| `/groups/<id>/formation` | Frame state, limits, turn mode, per-slot ship and error_m |
| `formation.formed` | group, seconds taken |
| `formation.member_lost` | group, ship, slot |
| `formation.guide_changed` | group, old, new |
| `formation.straggled` | group, ship, reason |

## Performance

Scene R4 (114 ships). Budget 0.05 ms a tick, estimate: frame updates and slot targets are a few hundred vector operations, avoidance uses the shared spatial grid. One 100-ship assignment is about 1,000,000 inner steps, estimated under 2 ms; it runs on a job, one bucket at a time, and is applied at a fixed later tick so replays match.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `form_wedge` | 12 X-wings start in a random 2 km cube | All within 10% of gap in 40 s, no collision |
| `assign_separation` | 100 random starts and slots, spaced 100 m, 1,000 seeds | Straight-line minimum separation ≥ 70.7 m |
| `capital_turn` | 3 Star Destroyers, 90° `together` | All headings within 1° after 75 s |
| `wheel_limit` | Mixed CR90 and Star Destroyer wheel | No member exceeds its speed or side acceleration limit |
| `lose_leader` | Destroy the guide ship in a turn | No slot error above 2 gaps; no collision |
| `sizes_mixed` | Every named formation with fighter and Lunar members | Minimum hull separation ≥ 20 m |

## Build steps

1. [x] M3: Simple places for a group order: keep, line, wedge, wall, column, spaced by size.
2. M3: Virtual frame, `wedge` and `finger_four`, wingmen holding slots behind a player.
3. M6: File format, spacing rule, generators for all named shapes.
4. M6: Role buckets and Hungarian assignment with the separation test.
5. M6: Orientation rules and the four turn modes.
6. M6: Avoidance shares, loss policies, nesting.
7. M6: `formation.save` from a live group; editor in the planning view.

## Open questions

- Should a fleet-scale formation in a gravity well keep shape in the rotating orbit frame? Decide with [gravity and orbits](../../03-world/space/gravity-and-orbits.md) at M7.

## Sources

- [CAPT: concurrent assignment and planning of trajectories](https://publications.ri.cmu.edu/capt-concurrent-assignment-and-planning-of-trajectories-for-multiple-robots) (abstract); the D/√2 bound above is derived here
- [ORCA project page](https://gamma.cs.unc.edu/ORCA/)
- [Game AI Pro 3, RVO and ORCA](http://www.gameaipro.com/GameAIPro3/GameAIPro3_Chapter19_RVO_and_ORCA_How_They_Really_Work.pdf)
- [Game AI Pro 2, group navigation](http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter20_Hierarchical_Architecture_for_Group_Navigation_Behaviors.pdf)
- [Game AI Pro, formation movement with steering circles](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter21_Techniques_for_Formation_Movement_Using_Steering_Circles.pdf)
- [Hungarian algorithm](https://en.wikipedia.org/wiki/Hungarian_algorithm)
