---
title: Guided weapons
area: 02-simulation/weapons
milestones: [M3, M4, M9]
depends_on: [02-simulation/weapons/projectiles.md, 02-simulation/ship-systems/sensors.md]
status: draft
---

# Guided weapons

## Summary

Missiles and torpedoes fly with a motor, a tank that empties and a seeker with a limited view. They turn only by what they really have: a nozzle that swings while the motor burns, jets on the sides, or fins in air. A fast one that misses cannot come back, because its turn is kilometres wide. All of them can be shot down.

## Design

### Flight

Each missile has a place, a speed, a nose direction and a turn rate. It inherits the speed of its launcher, is pushed out of the tube for `eject_s`, and then its motor lights.

| What turns it | Works when | Who has it |
| --- | --- | --- |
| Swinging nozzle (`vector_dps`) | The motor burns | All |
| Side jets (`jet_dps`, `jet_mps2`), which also push it sideways | There is fuel | Concussion missile, heavy torpedo |
| Fins (`fin_dps`) | In air, better when fast | Proton torpedo, concussion missile, Fury missile |

The motor pushes along the nose. To bend its path a missile has to point its motor sideways, which costs forward push and takes time (`turn_s`). A missile without side jets must keep its motor burning just to turn. Without fuel in space it goes straight on, whatever its seeker sees.

```text
turn radius = speed^2 / thrust
proton torpedo  1020 m/s, 320 m/s2 : 3.3 km
heavy torpedo    950 m/s, 130 m/s2 : 6.9 km
plasma torpedo   800 m/s,  75 m/s2 : 8.5 km
X-wing           400 m/s           : about 0.3 km
```

So a fighter that turns hard in the last seconds is overshot. Fuel (`burn_s`), life (`life_s`) and the seeker's reach set the range: nothing flies for ever.

**In air** drag slows it by `drag * density * speed^2` along its path and 14 times that when it flies sideways, and fins turn it and lift it. A missile that has burnt out loses speed, and with it its turning. No planets exist yet, so air is a setting of the world (`weapon.set_air`) for tests.

### Guidance

Proportional navigation: it accelerates across the line of sight in proportion to how fast that line turns.

```text
omega = (r x v) / (r . r)        v: speed of the target seen from the missile
across = lead * closing speed * (omega x r_hat)          lead = 4
along  = what is missing to its best speed
```

What it wants is then cut down to what motor and jets can give, and the nose never turns so far that the seeker loses the target.

### Seeker and lock

A ship can send a missile off at any time, but it only follows a target that was in front of the tubes (`lock_deg`) and in range for `lock_s`. In flight the target must stay inside the cone (`see_deg` to each side) and reach (`see_m`). If it leaves, the missile steers on for `remember_s`, then gives up, flies straight and destroys itself after `give_up_s`.

On a great ship it goes for one spot: the section the pilot is attacking, the hull under the player's reticle, or else a section whose shield is worn ([batteries](turrets/fire-control.md) choose in the same way).

### Hits

Contact and near bursts use the path flown in the tick, not its end point. A direct hit goes through [shield layers](../defence-damage/shields/shield-net.md), as many as `layers` says, and then [armour](../defence-damage/armour-and-penetration.md). `proximity_m` bursts missiles made against fighters beside their target.

### Being shot down

A missile has `hp` and `size_m`. Enemy bolts, shells and flak bursts can hit it. The [point defence](point-defence.md) goes for it first. A few heavy torpedoes mostly die on the way, a dozen at once mostly arrive.

### Ammunition

| Ship | Gas or shells | Tubes | New ones |
| --- | --- | --- | --- |
| X-wing | 4,000 shots, about 17 minutes of holding the trigger with one gun after the other | 2 × 3 proton torpedoes | Only in a [hangar](../ship-systems/hangars.md) |
| TIE/ln | 2,600 shots | None | Only in a hangar |
| Falcon | Does not run dry | 2 × 4 concussion missiles | 75 s each per tube |
| Fury | Does not run dry | 2 × 2 missiles | 110 s each per tube |
| Mon Calamari cruiser | Does not run dry | 4 × 1 heavy proton torpedo | 130 s |
| Lunar cruiser | Does not run dry | 6 × 1 plasma torpedo | 150 s |

The six torpedoes of the X-wing and the eight missiles of the Falcon are the published numbers. How many shots the gas of a blaster gives is stated nowhere we found; it is set so that most fights end first. New missiles come up from a magazine only while the ship's magazine and power last. Falcon and Fury pay for guns that never run dry with weaker hits on great ships ([classes](../../04-control/ai/battle-pilots.md)), and the fixed guns of the Fury with less help in aiming ([fire adjustment](fire-adjustment.md)).

### Looks

Each kind has its own body, turned and dressed by `engine/missile_models.cpp`. The flame follows the motor, side jets fire where it pushes, and the trail stays where the motor burnt, so a hard turn draws its curve. Missiles that come for the player get a red mark with their distance, an arrow when they are off the picture, and a line on the [HUD](../../04-control/ui/hud.md).

![torpedo and missiles](../../images/guided-weapons/2026-12-23%20torpedo%20and%20missiles.png)

*2026-12-23: proton torpedo, concussion missile and Fury missile.*

![plasma torpedoes](../../images/guided-weapons/2026-12-23%20plasma%20torpedoes%20leave%20the%20prow.png)

*2026-12-23: six plasma torpedoes, 60 m long, leave the Lunar cruiser.*

### Later

- **Decoys and jamming.** A seeker that sees a decoy switches with `S_decoy / (S_decoy + S_target * resist)`.
- **Salvos that spread** and arrive together from several sides.

## Parameters

In `weapons` of `data/weapons.json`, under `flight`; a change applies while the game runs.

| Weapon | Best speed | Thrust | Burn | Life | Turning | Hit points | Source |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Proton torpedo | 1,020 m/s (Mach 3) | 320 m/s² | 6 s | 12 s | 80°/s | 14 | tuned |
| Concussion missile | 1,360 m/s (Mach 4) | 480 m/s² | 5 s | 9 s | 110°/s and 60 from jets | 9 | tuned |
| Fury missile | 1,190 m/s (Mach 3.5) | 360 m/s² | 6 s | 11 s | 70°/s | 20 | tuned |
| Heavy proton torpedo | 950 m/s (Mach 2.8) | 130 m/s² | 16 s | 36 s | 14°/s and 3 from jets | 280 | tuned |
| Plasma torpedo | 800 m/s (Mach 2.4) | 75 m/s² | 22 s | 50 s | 6°/s | 720 | tuned |

The speeds follow real missiles, with Mach 1 as 340 m/s: [AIM-120](https://en.wikipedia.org/wiki/AIM-120_AMRAAM) about Mach 4, [SM-6](https://www.globalmilitary.net/compare/missiles/rim-161-sm-3-vs-rim-174-sm-6/) Mach 3.5, the heavy anti-ship missile [P-800](https://en.wikipedia.org/wiki/P-800_Oniks) Mach 2 to 2.9. The great torpedoes have fewer hit points than when they were slow, because they spend a third of the time under fire.

`lead` is 4 (3 to 5, [JHU/APL](https://www.jhuapl.edu/sites/default/files/2024-09/29-01-Palumbo_Homing.pdf), [Wikipedia](https://en.wikipedia.org/wiki/Proportional_navigation)).

## Data

```cpp
struct Launcher { Vec3 pos_m, axis; std::string weapon; float hp_max, health_frac; u32 loaded, most; float wait_s, restock_s, restocked_s; };
struct Missile  { u64 id; EntityRef owner; u32 weapon; EntityRef target; i32 zone; Vec3 spot; DVec3 pos_m, velocity_mps; Vec3 nose, turn_radps; float fuel_s, hp, lost_s; };
```

In a ship file:

```json
{ "gun_rounds": 4000,
  "launchers": [ {"id": "torpedo", "weapon": "proton_torpedo", "rounds": 3, "restock_s": 0, "at": {"right_m": 0.45, "up_m": -0.35, "fwd_m": 2.2}, "mirror": ["right"]} ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.launch` | `ship`, `count` | Sends missiles off, one tube after the other |
| `weapon.spawn_missile` | `weapon`, `at`, `face`, `velocity`, `owner`, `target`, `side` | One missile in space, for tests |
| `weapon.set_rounds` | `ship`, `share` | How full guns and tubes are, for tests |
| `weapon.set_air` | `density` | Air everywhere, for tests |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/missiles` | Every missile: target, what it sees, speed, fuel |
| `/ships/<id>/weapons` | Rounds, lock time and every tube |
| `missile.launched`, `missile.hit`, `missile.shot_down`, `missile.spent` | Weapon, who, target or damage |
| `weapon.empty` | The guns have run dry |

## Performance

Scene R4: up to 300 guided weapons, under 0.1 ms.

## Tests

`tests/test_missiles.cpp`.

| Test | Setup | Passes when |
| --- | --- | --- |
| Crossing target | A ship flies steadily across | The torpedo hits |
| Speed | Each kind flies straight on | Between Mach 2 and 4.5 after 5 to 14 s |
| Overshoot | The target turns away late | It passes, cannot come back, and gives up |
| Turning | Without fuel; with and without side jets | Straight on without fuel, slow turns without jets |
| Air | Burnt out at full speed | It slows down in air and not in space |
| Ammunition | X-wing and Falcon fire everything | The X-wing is empty, the Falcon gets two new missiles after 80 s |
| Salvo | 3 and 12 heavy torpedoes at a Mon Calamari cruiser | At most two thirds of 3 arrive, and a larger share of 12 |
| Repeatable | Saved and loaded in flight, 1 and 12 workers | Same result |

## Build steps

1. [x] M3: Proton torpedo and missiles with proportional navigation, lock, fuel, side jets, air, ammunition and point defence.
2. M4: Decoys, augmented term, jamming.
3. [~] M9: Capital torpedoes with hit points; salvos that arrive from several sides are missing.

## Sources

- [Palumbo and others, Modern homing missile guidance theory, JHU/APL](https://www.jhuapl.edu/sites/default/files/2024-09/29-01-Palumbo_Homing.pdf)
- [Proportional navigation, Wikipedia](https://en.wikipedia.org/wiki/Proportional_navigation)
- [War Thunder forum: missiles and overload](https://forum.warthunder.com/t/manpads-missiles-and-overload-the-technical-details/61158/1): turning falls as speed is lost after burnout
- [Aerospaceweb: missile control systems](https://aerospaceweb.org/question/weapons/q0158.shtml): thrust vectoring needs a burning motor, fins need air
- [FreeSpace wiki: GTM-13](https://wiki.hard-light.net/index.php/GTM-13): heavy torpedoes that are slow and slow to reload
- [X-wing torpedoes, D6 stat block](https://rpggamer.org/printpage.php?page=7750), [Falcon missile tubes](https://starwars.archivum.wiki/article/ST2_concussion_missile_tube), [Tibanna gas](https://starwars.fandom.com/wiki/Tibanna)
