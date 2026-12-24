---
title: Squadrons and drones
area: 04-control/fleet
milestones: [M3, M6]
depends_on: [04-control/fleet/formations.md, 04-control/fleet/orders.md, 04-control/ai/pilot-ai.md, 04-control/taking-and-releasing-control.md]
status: draft
---

# Squadrons and drones

## Summary

A squadron is a group of small craft with a home hangar, wingman pairs, and shared fuel, ammunition and replacement rules. Drones use the same machinery with cheaper AI, weaker sensors and a dependence on a control link.

## Design

### Built in M3

The craft of a hangar fly in squadrons of up to eight, numbered through all hangars of the carrier: two of eight and three of two on the Venator, two of six on the Victory. Every craft has a place in its squadron, and one that is lost is replaced in the same place.

| Order | What the squadron does |
| --- | --- |
| `hunt` | Goes for any enemy; this is what it does without an order |
| `attack` | Goes for one ship until it is destroyed, then protects the carrier |
| `protect` | Stays beside the carrier or another ship and fights who comes near |
| `circle` | Flies round the carrier in a chain and stays there, whoever comes |
| `home` | Lands and stays |

- **Standing order.** The squadron keeps its order, not the craft, so newcomers carry on with it. Whoever is told something and is still inside is sent out.
- **Single craft.** One craft can be told something else. It returns to the order of its squadron when that is done or the squadron is told something new. Orders from the command view count the same way.
- **Circle.** `1.15 × radius + 180 m` wide, 90 m from craft to craft, squadrons shared out evenly and at three heights. It is level with the system plane, whichever way the carrier turns.

**The panel.** While you fly a ship with fighters, its squadrons are on the right: who is out, what they do, how they are. It stays quiet until `Caps Lock` frees the mouse; the ship flies on meanwhile. Then click a squadron, `Ctrl` for several, `Shift` for a range, the arrow for its single fighters, and use the buttons. With nothing chosen they go to all. Attack takes your target, or asks for a click on a ship. The right button on any ship attacks it, or protects it if it is a friend. `Caps Lock` or a click on the view flies on.

![squadron panel](../../images/squadrons-and-drones/2026-12-24%20squadron%20panel.png)

*2026-12-24: squadron 1 attacks, squadron 2 protects a corvette, and one of its fighters has been told to circle the Venator.*

The rest of this page is the plan for more.

### Structure

A squadron has flights of four (two pairs). Each pair is a leader and a wingman. Squadron orders are ordinary [orders](orders.md) on the group. Extra squadron behaviours:

| Behaviour | Meaning |
| --- | --- |
| `cap` | Patrol around a carrier or point and intercept inside a radius |
| `intercept` | Run down bombers or torpedoes first |
| `strike` | Bombers attack; escorts stay with them |
| `sweep` | Clear fighters ahead of a strike |
| `cover` | Protect one ship, or the player |

### Wingmen

A wingman holds a loose slot (about 120 m, `loose` spacing) and watches the leader's rear. When the leader engages, the wingman takes the same target or the threat to the leader, fires only with a clear line, and rejoins afterwards. If separated by more than 2 km it rejoins before doing anything else. If the leader dies, the wingman joins another single ship as a pair.

### Carriers and the deck

Launching, landing and service are built in a simpler form: see [hangars](../../02-simulation/ship-systems/hangars.md). The rest of this section is the plan for whole squadrons.

A hangar has a capacity, a number of **launch bays** and **recovery bays**, and service spots. Each craft moves through states:

```text
stored -> preparing -> ready -> launching -> flying -> approach -> recovering -> servicing -> stored
```

With the starting values, one bay launches 12 craft in `8 × 11 + 8 = 96 s` if they are ready (8 s first launch, then one every 8 s), four bays in 24 s. A damaged bay closes; craft in it may be lost. The carrier must hold its turn rate under `recover_max_dps` during recovery, or approaches wave off. Launching craft inherit the carrier's velocity.

Recovery is a queue ordered by damage, then fuel. A craft too damaged to dock ejects its pilot or is written off.

### Fuel and ammunition

Each small craft has `propellant_frac` and weapon stores. Burn rate is proportional to thrust used, so cruising costs nothing and dogfighting is expensive. The full-throttle endurance is a gameplay setting.

```text
propellant_used_per_s = throttle_sum_frac / endurance_s
bingo = fuel to brake, return, stop and dock, times 1.3
```

At `bingo` the craft reports and returns unless the order says `press`. At zero it drifts. Lasers draw on the craft's power system; torpedoes and missiles are counted (an X-wing carries 6, per [baselines](../../00-foundation/baselines.md#published-facts)). Rearming takes place in a service spot.

### Losses and replacement

A dead craft is gone for the battle. The hangar may hold reserves, and `hangar.replenish` sends them to fill squadrons under a threshold. Two weak squadrons can merge. Scenarios set reserve counts.

### Taking one and leading the rest

[Taking control](../taking-and-releasing-control.md) of a craft affects that craft alone, never the rest of its squadron. The squadron then, by default:

1. Makes the player's ship the formation guide (`guide: ship`, filtered; see [formations](formations.md#guide-frame)).
2. Keeps the current order and rules.
3. Accepts quick commands from the cockpit: attack my target, cover me, break and engage, form on me, return.

Hard manoeuvres by the player do not drag wingmen: beyond 0.5 of side acceleration the followers switch to combat spread and follow loosely. Releasing restores the previous leader.

### Drones

| | Crewed fighter | Drone |
| --- | --- | --- |
| Decisions | 10 Hz | 5 Hz, plus 10 Hz when threatened |
| Perception | Own sensors and datalink | Mostly the controller's tracks |
| Acceleration | Ship file | Higher allowed: no crew limit |
| Defences | Shields as built | Usually none |
| Link lost | Carries on | `lost_link`: hold, return, or attack last target, set per type |
| Cost of loss | A pilot | Stores only |

Drones are AI-only by default, but any one can be taken like any craft.

### Swarms (100 or more)

Do not give 100 drones 100 independent plans.

- A **swarm controller** (1 Hz) splits the swarm into cells of 8 to 16 and gives each cell a target and an approach direction. Targets are filled up to the number needed, so 100 drones do not all chase one fighter.
- A **cell** shares one behaviour and a loose moving shape.
- A **drone** steers by separation, alignment with its cell, attraction to the cell point, obstacle avoidance and a gun solution, in the style of [Reynolds steering](https://www.red3d.com/cwr/steer/gdc99/). Neighbours come from the shared spatial grid, capped at 8.
- Cells approach capital ships from several directions at once to split point defence.

Losses shrink cells; cells under 4 merge.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `launch_interval_s` (per bay) | 8 | 2 to 60 | estimate |
| `recover_interval_s` (per bay) | 20 | 5 to 120 | estimate |
| `rearm_s` | 120 | 10 to 900 | tuned |
| `refuel_s` | 90 | 10 to 600 | tuned |
| `endurance_s` (fighter, full thrust) | 600 | 120 to 3,600 | tuned |
| `recover_max_dps` | 1 | 0 to 10 | estimate |
| `rejoin_m` | 2,000 | 500 to 10,000 | tuned |
| `cell_size` | 12 | 4 to 24 | tuned |

## Data

```cpp
struct Squadron { SquadronKind kind; EntityId carrier; small_vector<Pair, 6> pairs; SwarmPolicy swarm; };
struct Hangar   { u16 capacity; u8 launch_bays, recovery_bays; vector<CraftRecord> craft; DeckQueue queue; };
```

```json
{
  "hangar": {
    "capacity": 72, "launch_bays": 2, "recovery_bays": 2, "service_spots": 12,
    "complement": [ { "type": "tie_fighter", "squadrons": 6, "size": 12 } ]
  }
}
```

The complement of 72 TIE fighters for a Star Destroyer is from memory; the ship page must confirm it.

## Commands

Built: `squadron.order`, and on the player's side `squadron.select`, `squadron.tell` and `squadron.click`. The others are planned.

| Command | Arguments | Effect |
| --- | --- | --- |
| `squadron.order` | `ship`, `squadron` or `craft`, `order`, `target` | Gives a standing order; `launch` only fills up the squadron |
| `squadron.select` | `row`, `add`, `range`, `unfold` | Chooses in the panel |
| `squadron.tell` | `what`, `row`, `target` | A button of the panel |
| `squadron.click` | `x`, `y`, `button` | A click in the view, for tests |
| `squadron.create` | id, carrier, craft, kind | Form a squadron |
| `squadron.spawn` | id, class, count, faction, at | Create craft and their squadron, for scenarios |
| `squadron.set_behaviour` | squadron, behaviour, subject, radius | Choose cap, strike and so on |
| `squadron.set_spread` | squadron, tight or combat or loose | Wingman spacing |
| `squadron.merge` | from, into | Combine weak squadrons |
| `hangar.launch_squadron` | carrier, squadron, count, after_launch_order | Queue launches |
| `hangar.recover` | carrier, squadron | Call home |
| `hangar.cancel` | carrier, queue item | Cancel a deck action |
| `hangar.set_loadout` | carrier, squadron, stores | Choose torpedoes, missiles and so on |
| `hangar.replenish` | carrier, squadron | Fill from reserve |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/squadrons` | Built: every squadron with its order, target and craft |
| `/squadron_panel` | Built: what the panel shows |
| `squadron.done` | Built: its target is gone, it returns to the carrier |
| `/squadrons/<id>` | Members, state, propellant, stores, behaviour |
| `/ships/<id>/hangar` | Craft by state, bay status, queue, ETAs |
| `squadron.launched`, `squadron.recovered` | squadron, count |
| `squadron.bingo` | craft |
| `squadron.depleted` | squadron, strength |
| `hangar.bay_damaged` | carrier, bay, craft lost |

## Performance

Scene R4, 100 fighters: squadron and deck logic under 0.02 ms a tick. For swarms, 200 drones at 5 Hz is 1,000 decisions a second; at an estimated 5 µs each that is 5 ms of CPU a second, under 0.1 ms a tick. Physics and projectiles, not AI, limit swarm size.

## Tests

The first three are built, in `tests/test_squadrons.cpp`; the panel is tested in `tools/test_graphics.py`.

| Test | Setup | Passes when |
| --- | --- | --- |
| Circle | A squadron of six round a Victory, 40 s | Within 25% of the circle, more than 30 m apart |
| Standing orders | Two squadrons, one loss, the target removed | Replacement has the same order; the attackers return |
| Home | One squadron called home | It stays inside, the other flies on; the same after saving |
| `launch_time` | 12 ready craft, 1 bay | All flying in 96 ± 2 s |
| `bingo_return` | Strike with limited fuel | All reach the carrier with propellant above 0 |
| `lead_swap` | Take a wingman, fly hard, release | No wingman collision; original leader restored |
| `lost_link` | Destroy the drone controller | Drones follow their policy within 1 s |
| `swarm_200` | 200 drones against a corvette | No drone-drone collisions; attacks from 4 or more sectors |

## Build steps

1. [x] M3: Squadrons of a hangar with standing orders, and the panel to command them.
2. M3: Pairs, wingman behaviour, quick commands.
3. M6: Squadrons, behaviours, fuel and stores.
4. M6: Hangar states, launch and recovery.
5. M6: Guide swap on taking control.
6. M6: Drones, lost-link rules, swarm cells.

## Sources

- [Reynolds, Steering Behaviors for Autonomous Characters](https://www.red3d.com/cwr/steer/gdc99/)
