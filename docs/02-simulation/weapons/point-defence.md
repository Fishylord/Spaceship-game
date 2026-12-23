---
title: Point defence
area: 02-simulation/weapons
milestones: [M4, M5, M6, M9]
depends_on: [02-simulation/weapons/turrets/fire-control.md, 02-simulation/weapons/guided-weapons.md]
status: draft
---

# Point defence

## Summary

Point defence mounts run a faster assignment against incoming weapons and close craft, choosing only threats they can still stop. Every shot is a real projectile; there is no statistical kill roll.

## Design

### Why real shots

Real shots let a fighter screen a torpedo, let friendly ships be hit, let damaged mounts leave a real gap, and look right with no extra code. The cost is bounded: 300 mounts at 10 shots a second living 2 s is about 6,000 live shots, inside the [projectile buffer](projectiles.md) and costing under 0.5 ms. A statistical model is therefore not used, at any distance from the camera. If profiling at M5 fails, the fallback is one heavier shot standing for a short burst, the same everywhere.

### Built so far: roles

Every weapon in `data/weapons.json` has a `role`, and a kind of turret can have another in its ship's `layout.json`. The table `roles` says how much a role likes each class. A target counts as if it were that many times nearer; 0 means never.

| Role | Missiles | Fighter | Gunship | Corvette | Frigate | Capital |
| --- | --- | --- | --- | --- | --- | --- |
| `point_defence` | 12 | 8 | 5 | 1 | 0.4 | 0.2 |
| `dual` (light turbolasers) | 1.5 | 4 | 4 | 1.5 | 1 | 0.6 |
| `main` (heavy guns) | 0 | 0.05 | 0.2 | 1.2 | 2.5 | 3 |

So the light guns leave the battery fire on a great ship as soon as fighters come near, and heavy guns stay on it unless it is out of their arc. Turrets spread: every `crowd` turrets on one fighter, or one per 60 hit points on a missile, make it look twice as far to the others.

### Who is point defence

The planned rest: ranking by time to impact, and one list for the whole ship.


A mount has a role: `main`, `pd` or `dual`. Dedicated guns are `pd`. Light turbolasers are `dual`: they take a torpedo when its gain beats their other targets. This matters for a Star Destroyer, whose listed armament has no dedicated point defence.

### Threat ranking

Ten times a second the ship (or an escort group) lists incoming weapons and hostile craft inside 1.5 times point defence range.

```text
cpa      = closest approach of the threat to the hull, assuming current velocity
relevant = cpa < hull radius + 100 m   (guided: also if it is homing on us or a friend)
t_i      = time to impact
t_k      = slew + flight time + (HP_threat / (p_hit * damage)) * interval / mounts
rank     = damage_potential / max(t_i, 0.5)
skip if t_k > t_i with every mount that can reach it
```

### Assignment

Sort threats by rank, ties by id. For each, add mounts that can bear (best `p_hit` first) until the expected kill probability inside `t_i` reaches 0.9 or four times the single-gun need is committed. Then move to the next. This is the same ledger as [fire control](turrets/fire-control.md), so main guns and point defence do not double up.

**Saturation** follows from this: each mount engages one threat, traverse takes time, and each kill needs many hits. When threats outnumber free mounts, the lowest ranked get through. Salvos from several directions beat ships because mounts cannot all bear.

Worked case, capital torpedo (600 hit points, 75 hits of 8): about 5 point defence guns per torpedo in the 10 s window, from [guided weapons](guided-weapons.md). A 6-torpedo salvo needs about 30 bearing mounts.

### Cooperation with fighters and escorts

- **Zones.** Fighters on combat air patrol are given threats beyond point defence range. The ledger records their claims, and ship guns ignore a claimed threat while it is further than 3 km.
- **Fire discipline.** The [friendly-fire check](turrets/fire-control.md) applies. A friendly fighter chasing a bomber into the envelope blocks some guns. Doctrine setting `pd_tight` stops fire within 200 m of friendlies; `pd_free` accepts the risk.
- **Escort screening.** Escorts add their mounts to the protected ship's threat list, ranked by the protected ship's loss.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Shot speed, range, damage, interval | 1,800 m/s, 3 km, 8, 0.1 s | — | [baselines](../../00-foundation/baselines.md#weapons) |
| Target kill probability | 0.9 | 0.5 to 0.99 | tuned |
| Threat list radius | 4.5 km | 3 to 8 km | tuned |
| Friendly exclusion (`pd_tight`) | 200 m | 0 to 500 m | tuned |
| Point defence mounts per Lunar side | 20 | 8 to 60 | estimate |

## Data

```cpp
struct PointDefence { u8 role, doctrine; u32 threat; };
struct Threat { u32 entity; float t_impact_s, rank, committed_kill_p; };
```

```json
{ "id": "pd_12", "weapon": "pd_gun", "role": "pd", "barrels": 2 }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.set_pd_role` | `mounts`, `main`, `pd`, `dual` | Sets roles |
| `weapon.set_pd_doctrine` | `ship` or `group`, `tight`, `free`, `off` | Sets fire discipline |
| `weapon.set_screen` | `escort`, `protected` | Adds an escort's guns to another ship's defence |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/pd/threats` | Threats, rank, time to impact, assigned mounts |
| `weapon.intercepted` | Declared in [guided weapons](guided-weapons.md) |
| `weapon.pd_saturated` | Ship, number of unassigned threats |

## Performance

Scene R4: threat ranking and assignment under 0.1 ms per tick, spread by ship over 6 ticks. Shots are counted in the projectile budget.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Single torpedo | 30 mounts, one capital torpedo | Killed beyond 1 km in 99 of 100 seeds |
| Saturation curve | 2, 6, 12, 24 torpedoes against 30 mounts | Leak share never falls as salvo grows; 24 leaks more than 50% |
| Direction | Same 6 torpedoes from 1 and from 3 directions | Three directions leak at least as much |
| Fighter screen | Friendly fighter inside envelope, `pd_tight` | No hits on it from own point defence |

## Build steps

1. [~] M4: Roles and turrets that shoot torpedoes and fighters first (built in M3); threat list by time to impact, assignment against proton torpedoes and fighters.
2. M5: Profile 300 mounts; decide on burst shots only if over budget.
3. M6: Fighter zones and escort screening.
4. M9: Capital torpedo saturation tuning.

## Sources

- Design is own, from memory of naval and space combat games.
