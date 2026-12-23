---
title: Hangars
area: 02-simulation/ship-systems
milestones: [M3, M6]
depends_on: [02-simulation/weapons/guided-weapons.md, 02-simulation/defence-damage/ship-structure.md]
status: draft
---

# Hangars

## Summary

Carriers send out real fighters from the opening in their hull, take them back with a tractor beam, repair, fuel and arm them, and send them out again. What is lost is gone, and a hangar that is shot to pieces takes everything in it along. Orders to whole squadrons are in [squadrons and drones](../../04-control/fleet/squadrons-and-drones.md).

## Design

### Stock

A hangar belongs to a zone of the hull and holds a number of craft of one type. Craft inside are only a number; a craft becomes a ship when it leaves.

| Ship | Holds | Out at once | One every |
| --- | --- | --- | --- |
| Star Destroyer | 72 TIE fighters, six squadrons | 24 | 1.5 s |
| Mon Calamari cruiser | 36 X-wings (estimate) | 12 | 2.5 s |

### Going out

The craft appears in the opening and leaves with the speed of its carrier, plus `launch_mps` out and a little less forwards. For 4 s it cannot touch anything, so it does not scrape along the hull. It takes the side of the carrier and the stance of its captain; if a player commands the carrier, its fighters are hostile to the other sides.

A captain in a fight keeps `most_out` craft flying as long as the stock lasts. A player sends them out and calls them home with `H`.

### Coming home

```text
Out -> asks to land -> Coming (tractor beam, 3 s) -> Inside (service_s) -> Leaving -> Out
```

- A craft asks to land by itself when its hull is under `home_hull`, its gas is almost gone, or its last torpedo is used and a great ship is still there. The player asks with `L`.
- The next hangar of its side that is close enough (`catch_m`), below the opening and not faster than 160 m/s seen from the carrier takes it, if it fits (`most_m`). It need not be its own.
- The beam pulls it into the opening. Nothing can be done until it is let go.
- Service repairs hull, armour, shields and parts and fills gas, torpedoes and fuel. It takes `service_s`, for a player at most 12 s.
- Craft that were called home stay and go back to the stock.

Ships that are taken in, inside or just leaving do not collide and cannot be shot at.

### Loss

If its zone has no structure left, or breaks off, or the ship is lost, the hangar is lost with its stock. Craft on their way in are let go.

![a TIE leaves the hangar](../../images/hangars/2026-12-23%20tie%20leaves%20the%20star%20destroyer.png)

*2026-12-23: a TIE has just left the main hangar of a Star Destroyer, right of the opening.*

## Parameters

In `hangars` of a ship's `ship.json`; `home_hull` and `home_m` in `pilots` of `data/weapons.json`.

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Craft of a Star Destroyer | 72 | — | [Archivum](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer) |
| `service_s` | 30 TIE, 40 X-wing | 5 to 300 s | tuned |
| `catch_m` | 260, 220 | 50 to 1,000 m | tuned |
| `launch_mps` | 80, 70 | 20 to 200 m/s | tuned |
| `home_hull` | 0.4 | 0 to 0.9 | tuned |
| `home_m` | 15,000 | 2,000 to 60,000 m | tuned |

## Data

```cpp
struct Hangar { u32 index, stored, out, wanted; bool recall, lost; float wait_s; u32 made; };
struct Berth  { EntityRef home, hangar; BerthPhase phase; float timer_s; Vec3 from; bool asked; };
```

```json
{ "id": "tie_hangar", "name": "TIE hangar", "zone": "fore_core_lower", "craft": "tie_ln", "count": 72, "most_out": 24,
  "launch_s": 1.5, "launch_mps": 80, "service_s": 30, "catch_m": 260, "most_m": 40, "at": {"right_m": 0, "up_m": -45, "fwd_m": 252}, "way": "down" }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `hangar.launch` | `ship`, `count` | Sends small ships out, one after the other |
| `hangar.recall` | `ship` | Calls them home; they stay |
| `hangar.land` | `ship`, `on` | A small ship asks to land, or takes it back |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/hangars` | Stock, how many are out |
| `/ships/<id>/Berth` | Where a small ship belongs and what it is doing |
| `hangar.launched`, `hangar.caught`, `hangar.landed` | Craft, and whether it was out before |
| `hangar.lost` | Craft lost inside |

## Performance

Under 0.01 ms per tick in the fleet battle. The cost is in the fighters themselves.

## Tests

In `tests/test_missiles.cpp`.

| Test | Setup | Passes when |
| --- | --- | --- |
| Out and back | A Star Destroyer launches; one damaged, empty craft asks to land | It is caught, whole and full, and leaves again; recalled craft are in the stock |
| Loss | The hangar's zone breaks off | Stock lost, no more launches |
| Repeatable | Saved and loaded in the middle | Same result |

## Build steps

1. [x] M3: Stock, launch, tractor beam, service, recall, loss.
2. M6: Several squadrons of different craft, wingmen, orders to squadrons.
3. M6: Craft that stand in the lit bay and can be seen inside.

## Sources

- [Archivum: Imperial I-class Star Destroyer](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer): 72 TIEs, six squadrons
- [Star Wars Technical Commentaries: hangars](https://www.theforce.net/swtc/ds/hangars.html)
