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
| Star Destroyer, main hangar | 48 TIE fighters | 16 | 1.5 s |
| Star Destroyer, dropship and shuttle bays | 12 TIE fighters each | 4 each | 2.5 s |
| Mon Calamari cruiser, two flight decks | 18 X-wings each | 6 each | 2.5 s |
| Venator, flight deck | 120 X-wings (estimate) | 16 | 1.2 s |
| Venator, two side hangars and docking bay | 12 each | 2 each | 2.5 s |

### Doors

A hangar may have doors. Each is a zone of the ship: it is hit, breaks off and is bumped into like any other part, and all of that moves with it. Hangars without doors are always open.

```text
shut --(craft want out or in, or order open)--> opening (doors_s) --> open --(8 s without craft)--> closing --> shut
```

- **Automatic.** Doors open when craft are to leave or come in, and shut when nobody has used them for 8 s. Craft wait until the doors stand open.
- **Hatch.** The flight deck of the Venator has small doors within the great ones. If at most `hatch_for` craft are to pass, only the hatch opens, in `hatch_s`.
- **Orders.** The player opens and shuts them with `O`; `hangar.doors` can also give them back to the hangar.
- **Open means open.** Where a door stood, shots, missiles and ships go through and hit what is inside.
- **Lost doors.** A door that breaks off no longer closes the way. The hangar goes on.

Doors swing about an axis or slide, and can ride on another door, as the hatch does. The axis is a direction such as `up`, or three numbers (right, up, fwd) for a hinge that lies askew. Doors can also stand before missile tubes ([hatches](../weapons/guided-weapons.md#tubes-behind-hatches)).

![hatch](../../images/hangars/2026-12-23%20hatch%20open%20for%20three%20fighters.png)

*2026-12-23: the hatch is open and the great doors are shut; a fighter is on its way out.*

### Going out

The craft appears in the opening and leaves with the speed of its carrier, plus `launch_mps` out and a little less forwards. For 4 s it cannot touch anything, so it does not scrape along the hull. It takes the side of the carrier and the stance of its captain; if a player commands the carrier, its fighters are hostile to the other sides.

A captain in a fight keeps `most_out` craft flying as long as the stock lasts. A player sends them out and calls them home with `H`.

### Coming home

```text
Out -> asks to land -> Coming (tractor beam, 3 s) -> Inside (service_s) -> Leaving -> Out
```

- A craft asks to land by itself when its hull is under `home_hull`, its gas is almost gone, or its last torpedo is used and a great ship is still there. The player asks with `L`.
- The next hangar of its side that is close enough (`catch_m`), below the opening and not faster than 160 m/s seen from the carrier takes it, if it fits (`most_m`). Craft go to their own hangar as long as it exists; a guest may land in any.
- At a carrier with doors every craft has its own waiting place in front of the opening, in a spiral with eight heights. It slows down as early as its brakes need, hovers there, dodges others with its side thrusters and flies round the carrier's hull.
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
| `doors_s` | 14 flight deck, 6 side, 8 bay | 0 to 120 s | tuned; 0 is no doors |
| `hatch_s`, `hatch_for` | 5 s, 4 craft | 0 to 60 s, 0 to 50 | tuned |
| `home_hull` | 0.4 | 0 to 0.9 | tuned |
| `home_m` | 15,000 | 2,000 to 60,000 m | tuned |

## Data

```cpp
struct Hangar { u32 index, stored, out, wanted; bool recall, lost; float wait_s; u32 made; float doors, hatch, idle_s; DoorOrder order; };
struct Berth  { EntityRef home, hangar; BerthPhase phase; float timer_s; Vec3 from; bool asked; u32 place; };
```

```json
{ "id": "tie_hangar", "name": "Main hangar", "zone": "main_bay", "craft": "tie_ln", "count": 48, "most_out": 16,
  "launch_s": 1.5, "launch_mps": 80, "service_s": 30, "catch_m": 260, "most_m": 40, "at": {"right_m": 0, "up_m": -45, "fwd_m": 252}, "way": "down" }
```

Doors, in `layout.json`:

```json
{ "doors": [
{ "id": "bay_s", "hangar": "main_hangar", "zone": "bay_door_s", "pivot": {"right_m": 0, "up_m": 0, "fwd_m": 790}, "axis": "up", "swing_deg": 3.2 },
{ "id": "hatch_s", "hangar": "main_hangar", "zone": "bay_hatch_s", "on": "bay_s", "hatch": true, "slide": {"right_m": 28, "up_m": -12, "fwd_m": 0} } ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `hangar.launch` | `ship`, `count` | Sends small ships out, `count` from each hangar, one after the other |
| `hangar.recall` | `ship` | Calls them home; they stay |
| `hangar.doors` | `ship`, `order`: `auto`, `open`, `shut`, `toggle`; `hangar` | Opens or shuts the doors of one hangar or one group of tubes, or of all |
| `hangar.land` | `ship`, `on` | A small ship asks to land, or takes it back |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/hangars` | Stock, how many are out |
| `/ships/<id>/Berth` | Where a small ship belongs and what it is doing |
| `hangar.launched`, `hangar.caught`, `hangar.landed` | Craft, and whether it was out before |
| `hangar.opening`, `hangar.closed` | Which hangar, and whether it is the hatch |
| `hangar.lost` | Craft lost inside |

## Performance

Under 0.01 ms per tick in the fleet battle. The cost is in the fighters themselves.

## Tests

In `tests/test_missiles.cpp` and `tests/test_doors.cpp`.

| Test | Setup | Passes when |
| --- | --- | --- |
| Out and back | A Star Destroyer launches; one damaged, empty craft asks to land | It is caught, whole and full, and leaves again; recalled craft are in the stock |
| Loss | The hangar's zone breaks off | Stock lost, no more launches |
| Hatch and doors | 3 craft leave, then 12; all called home | Hatch for 3, great doors for 12; nobody bumps into the ship; shut again afterwards |
| Coming home | 16 craft called back at six different moments | All are in; at most 2 touches among 96 craft |
| Open doors | Shots and a ship at the closed, then the open deck | Stopped by the door, then let through |
| Lost doors | Both halves shot off | The way stays free and craft still leave |
| Repeatable | Saved and loaded in the middle | Same result |

## Build steps

1. [x] M3: Stock, launch, tractor beam, service, recall, loss.
2. [x] M3: Doors, hatch, order by key.
3. M6: Several squadrons of different craft, wingmen, orders to squadrons.
4. M6: Craft that stand in the lit bay and can be seen inside.

## Sources

- [Archivum: Imperial I-class Star Destroyer](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer): 72 TIEs, six squadrons
- [Star Wars Technical Commentaries: hangars](https://www.theforce.net/swtc/ds/hangars.html)
