---
title: Fire control
area: 02-simulation/weapons
milestones: [M2, M3, M4, M5, M6]
depends_on: [02-simulation/weapons/turrets/aiming-and-arcs.md, 02-simulation/ship-systems/sensors.md]
status: draft
---

# Fire control

## Summary

Each ship assigns its mounts to tracked targets ten times a second with a greedy method that lowers a target's value as damage is committed to it, so turrets spread out instead of all killing the same fighter. Weapon groups, fire modes and gunner skill shape the result. AI and player use the same intents.

## Design

### Locking a target (built)

`T` locks the ship nearest to the line of sight, `T` again on it lets go. The computer then works out distance, time of flight and movement for that ship only, wherever the pilot looks, and every turret adds that lead to the spot the pilot points at. So you choose the part to hit and the computer chooses how far ahead to shoot. The odds are those of [fire adjustment](../fire-adjustment.md). A lock ends when the target is destroyed or farther than `lock_range_factor` (3) times the longest gun range; the event `target.lost` says so.

The rest of this page is the plan for many targets at once. Until then, turrets that [choose for themselves](aiming-and-arcs.md#who-points-a-turret) take the nearest hostile they can reach.

### Scoring

For mount `m` and target `t`, over a horizon `H` = 5 s:

```text
t_f     = flight time to the intercept point
sigma^2 = (R * sigma_aim)^2 + (0.5 * a_evade * t_f^2)^2
p_hit   = 1 - exp( -A / (2 pi sigma^2) )          A = target area seen from the mount
D_eff   = damage that gets through facing and armour (estimate from last known state)
n       = shots possible inside H after slew and reload
p_mt    = min(1, p_hit * n * D_eff / HP_t)        share of the target this mount removes

V_t     = class_value * (1 + threat_t) * order_weight_t
h       = 1.2 if t is the current target, else 1.0

gain    = V_t * ( min(p_mt, q_t) + 0.1 * p_mt ) * h / (1 + t_ready / H)
```

- `q_t` is the share of the target not yet covered. It starts at 1 minus damage already committed by other ships and in-flight shots, and falls as mounts are assigned.
- The `0.1 * p_mt` term stops guns going idle when every target is covered.
- `threat_t` is the damage per second the target can do to this ship or its escort group, divided by this ship's remaining strength, clamped to 4.
- A target blocked by the [arc mask](aiming-and-arcs.md), out of range, or under a `hold` order scores zero.
- Matching weapons to targets needs no special table: ion cannons get `D_eff` from ion damage, and heavy guns score near zero against fighters because `p_hit` is tiny.

Class values (start): fighter 1, bomber 3, torpedo 6 (point defence only, see [point defence](../point-defence.md)), corvette 8, frigate 20, capital 60.

Large targets carry **aim points**: hull centre, engines, bridge, shield generator, a chosen turret. The aim point is picked by doctrine or order, not by the assignment.

### Assignment

This is the weapon-target assignment problem. An exact solution is not worth its cost, so use lazy greedy:

```text
1. For each mount: the best K = 16 candidates from the ship's track list (arc, range).
2. Push each mount's best (gain, mount, target) into a max-heap.
3. Pop the top. Recompute its gain with the current q_t.
4. If it is now below the next item, push it back. Else assign it and set q_t -= p_mt.
5. Repeat until every mount has a target or no positive gain.
```

Gains only fall as `q_t` falls, so the lazy check gives the same answer as full greedy. Ties break by mount id, then target id.

Cost for 530 mounts: 530 × 16 = 8,480 gain evaluations plus about 530 × 9 heap steps. At about 150 ns per evaluation that is 1.3 ms per full pass. Ships are independent jobs and are spread over 6 ticks, so about 0.2 ms per tick (estimate). Damage committed by other ships comes from a table frozen at the end of the last pass, so job order cannot change results.

Mounts on automatic point defence or under manual control are left out. Their committed damage is still counted.

### Groups and fire modes

A group is a named list of mounts on one ship, or a list of groups across ships. A mount belongs to one group.

| Mode | Behaviour |
| --- | --- |
| `free` | Each mount fires when on target and loaded (default) |
| `salvo` | Waits until a set share (0.8) of the group is ready and on target, then fires together |
| `ripple` | Fires in sequence, one every `interval / count` |
| `barrage` | Fires into a volume around the predicted position, spread by the target's possible evasion |
| `hold` | Tracks but does not fire |
| `point` | Every mount in the group aims at one designated point or subsystem |

Point defence is a role set on the mount, not a fire mode.

### Friendly-fire check

Before each shot, test the segment to the intercept point against friendly ships' bounding spheres, grown by `3 * sigma`. If it crosses one, test the hull shapes. If blocked, the shot is skipped and the mount reports `blocked`. A mount blocked for 1 s drops the target. Guided weapons check only the first 300 m. Fighters flying into an already fired shot are hit: there is no magic.

### Time on target

An order gives an impact tick `T`. Each mount computes `t_fire = T - t_f` (torpedoes use their boost profile), re-solved every 6 ticks. Mounts that cannot reach the angle in time report late. Direct guns arrive within ±0.2 s. Fleet-wide timing is planned in [battle planning](../../../04-control/fleet/battle-planning.md).

### Gunner skill

| Level | Bias floor | Settling | Reaction to new target | `k_a` |
| --- | --- | --- | --- | --- |
| Rookie | 4 mrad | 7 s | 1.5 s | 0.3 |
| Regular | 2 mrad | 4 s | 0.8 s | 0.6 |
| Veteran | 1 mrad | 2.5 s | 0.5 s | 0.8 |
| Elite | 0.6 mrad | 1.5 s | 0.3 s | 0.9 |

Skill is set by the [`ai` commands](../../../04-control/ai/tuning.md). Crew losses lower it (see [crew and repair](../../ship-systems/crew-and-repair.md)).

### Sharing turrets with the player

Control follows the [control model](../../../00-foundation/architecture.md#who-is-in-control). The player can take one mount, a group or the whole `weapons` station. Taken mounts leave the assignment at once. AI turrets can be told to follow the player's target (`order_weight` × 5). On release the mount keeps its angles and rejoins at the next pass.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Horizon `H` | 5 s | 2 to 20 s | tuned |
| Candidates `K` | 16 | 8 to 64 | tuned |
| Keep-target bonus `h` | 1.2 | 1 to 2 | tuned |
| Overkill floor | 0.1 | 0 to 0.3 | tuned |
| Salvo ready share | 0.8 | 0.5 to 1 | tuned |
| Reassignment rate | 10 Hz | 5 to 20 Hz | [architecture](../../../00-foundation/architecture.md#the-tick) |

## Data

```cpp
struct FireControl { u32 target; u16 aim_point; u8 mode, group; u8 skill; float t_on_target; };
struct TargetLedger { u32 target; float committed_damage; };   // frozen between passes
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.set_target` | `ship`, `target` | Locks a target |
| `weapon.clear_target` | `ship` | Lets it go |
| `weapon.select` | `ship`, `weapon` | Which turrets follow the pilot: one weapon or `all` |
| `weapon.set_group` | `ship`, `group`, `mounts` | Defines a group |
| `weapon.set_mode` | `group`, `mode` | Sets the fire mode |
| `weapon.set_point` | `group`, `position` | Sets the point for `point` or `barrage` |
| `weapon.time_on_target` | `group`, `target`, `tick` | Schedules impact |
| `weapon.set_rules` | `ship` or `group`, `free`, `return_fire`, `tight` | Sets engagement rules |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/weapons/assignments` | Mount, target, gain, `p_hit`, blocked or late |
| `/ships/<id>/weapons/ledger` | Committed damage per target |
| `weapon.target_changed` | Mount, old, new, tick |
| `weapon.fire_blocked` | Mount, friendly ship |

## Performance

Scene R4: 0.25 ms per tick average, using per-ship jobs, a 6-tick spread and a capped candidate list.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Spread | 40 turrets, 10 identical fighters | All 10 targeted within 1 s, no fighter has over 6 mounts |
| Heavy versus small | Heavy and light guns, fighters and one corvette | ≥ 90% of heavy mounts on the corvette |
| No friendly hits | Friendly ship held between gun and target, 60 s | Zero shots fired into it |
| Time on target | Three ships, 4 to 12 km, one tick `T` | All hits within ±0.2 s of `T` |
| Cost | R4 assignment in headless | Average under 0.3 ms per tick |
| Takeover | Take and release a group mid-fight | No mount resets its angle or reload |

## Build steps

1. [x] M2: Locking, and turrets that choose the nearest target.
2. M3: Single-target choice and `hold`/`free` for fighters and simple turrets.
3. M4: Scoring, lazy greedy, ledger, friendly check.
4. M4: Groups, fire modes, gunner skill, player takeover.
5. M5: Aim points and profiling at R3 scale.
6. M6: Time on target and fleet-wide ledger sharing.

## Sources

- The weapon-target assignment problem and the lazy greedy method are from memory. The scoring formula is own design.
