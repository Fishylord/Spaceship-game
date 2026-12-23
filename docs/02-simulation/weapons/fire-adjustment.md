---
title: Fire adjustment
area: 02-simulation/weapons
milestones: [M2, M3, M4]
depends_on: [02-simulation/weapons/projectiles.md, 02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Fire adjustment

## Summary

A computer in the ship works out where the target **can** be when a shot arrives. The answer is an area with odds, not a point. Shots are spread over that area, and the pilot still has to point the ship. It is not an aim bot: a target that manoeuvres hard is still missed most of the time. `K` switches it off, and then the guns fire straight ahead.

## Design

### Where the target can be

Everything is relative to the shooter, because a shot keeps the speed of the ship that fired it.

```text
t      = |at| / shot speed                         solved 8 times over, since `at` depends on t
at     = way to target + relative velocity * t + target's acceleration * c(t)
c(t)   = T^2 * (e^(-t/T) - 1 + t/T)                pilots keep a manoeuvre up for about T; starts as t^2 / 2
```

The area is a spread (a covariance) seen across the line of fire. It adds up:

| Part | Size | Why |
| --- | --- | --- |
| Manoeuvres | the target's strongest push along its own right, up and forward axes × evasion × `c(t)` | A fighter can push harder forwards than sideways, so the area is stretched and turns with the target |
| Tracking | range × `track_error_mrad`, shrinking while the target is followed | A target just found is known badly |
| Speed | crossing speed × t × `speed_error` | Fast crossing targets are harder |
| Own turning | range × own turn rate × `own_turn_error` | Shooting while turning hard is worse |

Evasion goes from `evasion_calm` to `evasion_jinking` with how hard the target is manoeuvring right now.

### The chance

```text
size   = the target's outline as seen from here * silhouette_fill
chance = 1 - e^( -size / (2 * pi * sqrt(det(area + gun spread))) )
```

This is the number beside the ring on the screen.

### Aiming

Each shot is aimed at a random place inside the area, in proportion to the odds. The random numbers come from the shot's id, so replays agree. Guns can swing only `swing_deg` from straight ahead. Past that the correction fades and is gone at one and a half times the angle, so the ring turns from green to orange and the chance falls to zero.

![The ring and the target box](../../images/fire-adjustment/2026-12-22%20lead%20ring%20and%20target.png)

*2026-12-22: corners mark the target, the small ring marks where it can be, with the chance beside it.*

### Choosing the target

The nearest hostile to the nose within `find_deg` is followed until it leaves `keep_deg` or range. Each ship looks round five times a second, not all at once, so 1,200 armed ships stay cheap. Changing target starts the tracking error again. `T` [locks](turrets/fire-control.md) one ship instead, which is then kept wherever the ship points.

On ships with turrets the same prediction leads every turret, each from its own place and with its own shot speed.

### Fighters shoot tighter

Guns fixed in a fighter use only `fixed_area` (0.4) of the area's width, because the pilot points the whole ship and sees the target move. Larger ships with fixed guns, such as the Fury, use `fixed_area_large` (0.75): they need no such help, because their guns never run dry. Turrets use all of it. Against a TIE that flies straight, an X-wing now hits with about four of five shots; against one that turns hard, still far fewer.

## Parameters

All in `data/weapons.json` under `fire_control`. Saving the file changes the running game.

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `manoeuvre_memory_s` | 1.2 s | 0.3 to 4 | tuned |
| `evasion_calm`, `evasion_jinking` | 0.12, 0.45 | 0 to 1 | tuned |
| `track_error_mrad` | 6 | 0 to 30 | tuned |
| `track_settle_s`, `track_floor` | 1.0 s, 0.2 | — | tuned |
| `speed_error`, `own_turn_error` | 0.01, 0.02 | 0 to 0.1 | tuned |
| `silhouette_fill` | 0.23, measured on a TIE | 0.2 to 1 | tuned |
| `swing_deg` (per weapon) | 4° | 0 to 15° | tuned |

## Data

```json
{ "fire_control": { "find_deg": 15, "keep_deg": 22, "manoeuvre_memory_s": 1.2, "evasion_calm": 0.12, "evasion_jinking": 0.45 } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.set_adjust` | `ship`, `on` | Switches the adjustment (`K`) |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/weapons` | Target, `chance_pct`, `in_reach`, flight time, size of the area, shots and hits |

## Performance

One solution per armed ship per tick. With 100 ships and 5,000 shots the whole weapon step takes 1.1 ms.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Honest odds | 18 passes of a coasting TIE at 500 to 1,200 m, nose on the lead point, 864 shots | Hits per shot within 15% of the stated chance (measured 0.52 against 0.54) |
| Worth having | Same, adjustment off | Fewer hits (measured 0.33) |
| No aim bot | Nose 12° off | No hits at all |
| Factors | Jinking, range, time followed | Chance 0.52 helpless, 0.34 calm, 0.09 jinking, 0.03 at 2.5 km |

## Build steps

1. [x] M2: Prediction area, chance, spread of shots, limits, key and markers.
2. [x] M3: Choosing targets by key. Built in M2.
3. M3: Power and sensor damage make the area larger.
4. [~] M4: The same prediction for [turrets](turrets/aiming-and-arcs.md), done in M2; crew skill is missing.

## Open questions

- Whether the computer should cost power, so that switching it off gains something.

## Sources

- Manoeuvre that fades with time: the Singer model of target tracking, [overview](https://en.wikipedia.org/wiki/Kalman_filter).
- All starting values are our own and set by tests.
