---
title: Battle pilots
area: 04-control/ai
milestones: [M2, M3, M4]
depends_on: [02-simulation/flight/flight-computer.md, 02-simulation/weapons/turrets/aiming-and-arcs.md, 02-simulation/weapons/fire-adjustment.md]
status: draft
---

# Battle pilots

## Summary

The first pilots that fly and fight by themselves, for every ship from TIE to Star Destroyer. A ship has a side and a stance: hostile, neutral or passive. The pilot chooses a foe a few times a second and steers with the same helm and trigger a player uses, so it obeys the same engines, mass and gun arcs. It is the simple forerunner of [pilot AI](pilot-ai.md) and [captain AI](captain-ai.md), and stays as the opponent of the [battle screen](../ui/battle-screen.md).

## Design

### Sides and stances

A side is a word such as `rebel` or `empire`. Ships of one side never choose each other, and a turret holds its fire while a ship of its own side is in the line of fire. Two different sides are enemies.

| Stance | Fights | Moves |
| --- | --- | --- |
| `none` | Nothing by itself; turrets do what the pilot's setting says | As the last orders say |
| `hostile` | Any ship of another side that it can see | Closes in and attacks |
| `neutral` | Only a side that hit it, for `calm_s` after the last hit | Stays about where it was, returns there afterwards |
| `passive` | Whoever hunts it or hit it, with what bears | Runs, and turns now and then to shoot back |

A hit counts against the whole side of the shooter, not only against the ship. When a player takes a ship, `manned` is set and the pilot lets go of the helm; when the player leaves, it takes over again. Turrets of a neutral or passive ship follow the same rule of who may be shot at.

### Choosing a foe

Every 15 ticks, each ship on its own tick. Lowest score wins:

```text
score = distance + 400 m
      * 1 + 0.35 * |log2(size ratio)|          its own size is preferred
      * 6 if a great ship looks at one under an eighth of its size   (those are for its turrets)
      * 1 + 0.4 * other hunters of that foe     (a sixth of that for great ships as foe)
      * 0.7 if it is the foe it already has
      * 0.6 if it was the one that hit in the last 8 s
```

### Fighters

Ships with fixed guns point the whole ship. The pilot flies to the point where a shot would meet the target and fires when the nose is inside the swing of its guns, within 80% of their range, with no friend ahead.

- **Against small ships** it follows the target's speed and stays about 260 m behind. After a head-on pass, or when it is about to fly into the target, it breaks off, runs a short way and turns round.
- **Against great ships** it picks a spot on the hull, runs in at full speed, fires, and leaves along the surface at `pass_m`. At `turn_back_m` it turns round for the next run.

### Weak places

A fighter chooses the spot for each run on a great ship by the same worth that batteries use: near, hurt, or with a torn shield. `spot_dice` adds chance, so a wing does not fly in one line. When it breaks off it goes a little (`seek_worn`) towards the side that is worn. A captain slides a little towards the worn side of the foe too, and gives it up after `seek_s`. The pull is kept small on purpose: with a strong one, one ship circles and the other turns away for ever.

### Missiles and torpedoes

A pilot sends some off when the seeker has locked, the target is of a class they are made for, and the distance leaves room to turn.

- **At a great ship** a fighter sends two on a run whose spot has a worn shield (`torpedo_worn`), and else only on some runs (`torpedo_anyway`). Two of three fighters with torpedoes go for great ships.
- **At a fighter** one at a time, never at one that crosses fast.
- **A great ship** waits until most tubes are loaded and sends all. Its captain keeps the foe where most loaded tubes reach it (`angle_tubes`): ahead for tubes in the bow, and also for the Victory, whose sides overlap ahead.
- **Dodging.** A small ship turns hard across the path of a missile that is less than `dodge_s` away. The missile is faster, turns wider and flies past.

![falcon and missile](../../images/battle-pilots/2026-12-23%20falcon%20sends%20a%20missile%20after%20a%20TIE.png)

*2026-12-23: the Falcon sends a concussion missile after a TIE.*

### Going home

A fighter flies back to a [hangar](../../02-simulation/ship-systems/hangars.md) of its side when it is badly hurt, out of gas, called back, or out of torpedoes while a great ship still stands. Captains keep their fighters flying while they have a foe.

### Great ships

Ships whose guns are turrets lay themselves. From the arcs of all guns the catalogue works out at which bearing most of them reach (`best_bearing_deg`: about ahead for a wedge, on the beam for a ship with broadsides) and how far they reach (`gun_range_m`). The pilot closes to `fight_share` of that range, braking in time, and then its captain decides how to lie. The turrets choose and fire for themselves.

**How to lie.** Every `angle_every_s` the captain weighs 24 or more ways to lie: up to 120° to either side of the line to the foe, and for the best four also 15° up or down and rolled up to 40°.

```text
score = share of its firepower that would bear
      - angle * caution * sum over threats of (0.6 * hull worn there + 0.4 * shield missing there)
      - angle_stern if the engines would show        (from 96 degrees off the bow, full from 120)
      - angle_small * outline shown
      + angle_range * (too far: point at the foe, too near: away)
      - angle_turn * turn needed, going round by the bow
```

- **Threats** are all great ships of other sides in range, by their firepower and how far off they are. The foe counts always.
- **Worn** looks at the zones and shield sides that would face the threat: hull and armour lost, energy, and holes in the net. So a beaten bow turns away and a fresh side takes over, and damage spreads over the ship.
- **Guns lost** no longer count, so a ship whose port guns are gone shows its starboard side.
- It keeps the way it lies unless another is `angle_keep` better. That stops it from wavering, and lets its guns find the range.
- From one side to the other it turns past the bow, never past the engines.
- It also slides towards or away from the foe with its side thrusters, whichever way it points.
- `caution` in a ship's `layout.json` (1) makes its captains more or less careful.

![cruiser broadside on](../../images/battle-pilots/2026-12-23%20cruiser%20turned%20broadside.png)

*2026-12-23: after its bow was hurt the cruiser shows its fresh side to the Star Destroyer.*

Real warships had the same choice: a full broadside, or a bow that shows less and hides what is hurt. The planned [captain AI](captain-ai.md) scores in the same way with more to choose from.

### Running away

A passive ship points its engines at whoever hunts it. Fighters drift for `look_back_s` out of every few seconds with the nose turned back to the hunter, and shoot. Ships with turrets just run; their turrets shoot backwards all the time.

### Not flying into things

Before any of this reaches the helm, the wanted direction is checked against every body that is larger than a fighter: the hull box plus a margin that grows with speed and turning circle. If the way is blocked, the nearest free direction round the box is taken instead. A great ship that lies in a fight looks at where it is really drifting, not where it points. Wrecks count with the box round what is left of them; great ships ignore their own pieces and anything under an eighth of their size.

### Fighters against great ships

A fighter's shot is tiny next to a Star Destroyer's hull points, but if its guns were simply stronger, fighters would kill each other in one pass. So each ship has a class (`class` in its ship file), and `classes` in [weapons.json](../../../data/weapons.json) multiplies what one class does to another.

| Harm, times | Fighter | Gunship | Corvette | Frigate | Capital |
| --- | --- | --- | --- | --- | --- |
| Fighter | 1 | 1.5 | 4 | 7 | 8 |
| Gunship | 1 | 1 | 2 | 3 | 3.5 |
| Corvette | 1 | 1 | 1 | 2 | 2.5 |
| Frigate | 1 | 1 | 1 | 1 | 1.3 |

Rows shoot at columns. Gunships (Falcon, Fury) get much less than fighters, because their guns never run dry and their missiles come back. It applies to hull, turrets and machines, not to shields. `through` is the least share that gets past armour however thick it is, because small ships pick seams, vents and windows: 0.5 for a fighter against anything from a corvette up. Twenty X-wing bolts on a Star Destroyer's bare hull now do 475 damage instead of 11.

## Parameters

In `pilots` of `data/weapons.json`; a change applies while the game runs.

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `sight_m` | 60,000 | 5,000 to 200,000 | estimate |
| `flee_m` | 9,000 | 2,000 to 30,000 | tuned |
| `calm_s` | 30 | 5 to 300 | tuned |
| `fight_share` | 0.4 | 0.2 to 0.9 | tuned |
| `pass_m` | 220 | 80 to 600 | tuned |
| `turn_back_m` | 1,700 | 800 to 4,000 | tuned |
| `look_back_s`, `run_s` | 3, 6 | 1 to 20 | tuned |
| `angle` | 1; 0 turns the captain off | 0 to 3 | tuned |
| `angle_every_s`, `angle_keep` | 2, 0.08 | 0.5 to 20, 0 to 0.5 | tuned |
| `angle_stern` | 3 | 0 to 10 | tuned |
| `angle_small`, `angle_range`, `angle_turn`, `angle_tubes` | 0.15, 0.6, 0.25, 0.3 | 0 to 2 | tuned |
| `seek_worn`, `seek_s` | 0.35, 20 | 0 to 1, 5 to 120 | tuned |
| `spot_dice` | 0.55 | 0 to 1 | tuned |
| `torpedo_worn`, `torpedo_anyway` | 0.25, 0.35 | 0 to 1 | tuned |

## Data

```cpp
struct Pilot { Stance stance; bool manned; Doing doing; EntityRef foe, hit_by; std::string angry_at; float angry_s, hurt_s; /* where it waits, timers */ };
```

`Doing` is `waiting`, `closing`, `attacking`, `breaking_off`, `fleeing`, `looking_back`, `dodging` or `landing`. Everything is part of the saved state, so a replay gives the same battle.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `pilot.set_stance` | `ship`, `stance` | How it behaves: none, neutral, hostile, passive |
| `pilot.set_manned` | `ship`, `on` | A player flies it, or lets go |

`ship.spawn` takes `side` and `stance`, and `ship.set_side` moves a ship to another team ([rigid body and inertia](../../02-simulation/flight/rigid-body-and-inertia.md)).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/Pilot` | Stance, what it is doing, its foe |

## Performance

All pilots run in parallel over a picture of the world taken at the start of the tick, so the order of ships does not matter and results are the same with 1 and 12 workers.

## Tests

`tests/test_pilots.cpp`. `tests/test_duels.cpp` lets great ships fight for minutes with single rules switched off and prints who wins, how many guns bear and where the hull goes; it is for balancing and runs only when asked: `tests.exe -tc="duels*" -ns`, with `DUEL`, `DUEL_PAIR`, `DUEL_SEED`, `DUEL_S` and `DUEL_TRACE` in the environment.

| Test | Setup | Passes when |
| --- | --- | --- |
| Every ship flies | Full throttle and full turn, each type | Reaches its speed limit and turn rate |
| Class harm | Fighter bolts on a Star Destroyer | At least ten times the damage without classes |
| Neutral | Passed by, then shot at | Attacks only after the hit, and only that side |
| Passive | Hunted by a fighter | Gets farther away and still scores hits |
| Friends in line | A friend between turret and foe | Friend unharmed |
| Own weight | Cruiser, Star Destroyer and four near TIEs | The cruiser's foe is the Star Destroyer, turrets shoot at TIEs |
| Captain | One side of a Mon Calamari cruiser wrecked | It shows the other side, and the engines at no time |
| Great battle | 50 s of fleet battle | No ship flies into a great one more than twice |

## Build steps

1. [x] M2: Sides, stances, weak places, missiles, dodging, going home, fighters, great ships, running away, avoidance, classes, captains that choose how to lie.
2. M3: Replaced for fighters by the manoeuvres of [pilot AI](pilot-ai.md).
3. M4: Replaced for great ships by [captain AI](captain-ai.md).

## Open questions

- Whether some sides should be allied. Now every other side is an enemy.

## Sources

- The behaviour was asked for by the user on 2026-12-22 and 2026-12-23.
- [Wargaming: gunnery and armour](https://wiki.wargaming.net/en/Ship:Gunnery_%26_Armor_Penetration): bow-on shows less and gives up guns, the trade the score makes. Read as a search summary.
