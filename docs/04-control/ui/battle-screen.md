---
title: Battle screen and scenes
area: 04-control/ui
milestones: [M2, M6]
depends_on: [04-control/ui/ui-framework.md, 04-control/ai/battle-pilots.md]
status: draft
---

# Battle screen and scenes

## Summary

`F9` opens a screen for making a battle: choose ships, teams and how their pilots behave, start the fight, watch or fly any ship, and put everything back to try again. A battle is saved as a scene file, which is a list of ordinary commands. Everything the screen does is a command, so Claude can set up the same battle without the mouse.

## Design

### The screen

Opening it holds the game. Closing it, or starting to fly a ship, lets time run again.

- **Left: add ships.** Type, team, what its pilot is (hostile, neutral, passive, nobody), how many, and how far the teams are apart. `Add` places them. Below are the scenes that can be loaded.
- **Right: the ships.** Team colour, what each is doing and whom it fights, hull and shield. `Team` moves it to the next team, the stance button goes through the stances, `Watch` brings the camera to it, `Fly` puts you in it, `Remove` takes it away. Lost ships go to the end of the list.
- **Bottom.** `Start` or `Hold`, `Back to start`, `Show all`, `Save`, `Clear`, `Close`.

While you only watch, the mouse turns the camera and the wheel zooms. Nobody sits at any helm then.

### Where ships go

The first two teams face each other, the next two come in from the sides. New ships stand in rows on their team's side, half the chosen distance from the middle, larger ones further back, and never closer than 1.15 × both radii + 20 m to anything that is there already.

### Starting and going back

`Start` remembers every ship as it stands: type, name, team, stance, place, direction. `Back to start` removes everything and builds that again, undamaged and with the clock held. Changes made after the start are forgotten.

### Scene files

`data/scenes/<name>.json` holds a title, a note and a list of commands. Commands that build (kind Edit) run together as one step, so a scene with a mistake builds nothing; orders for the ships run after them.

```json
{ "title": "Raid on a convoy",
  "commands": [
    {"cmd": "ship.spawn", "args": {"type": "cr90_corvette", "id": "trader_1", "side": "rebel", "stance": "passive",
                                   "at": {"right_m": -250, "up_m": 0, "fwd_m": 0}}} ] }
```

| Scene | What happens |
| --- | --- |
| `first_flight` | Where the game starts |
| `fleet_battle` | Mon Calamari cruiser, two corvettes, the Falcon and eight X-wings against a Star Destroyer and twelve TIEs |
| `imperium_battle` | Lunar cruiser, two Sword frigates and three Furies against two Star Destroyers and twelve TIEs |
| `venator_battle` | Two Venators and a corvette against a Star Destroyer, a Sword frigate, a corvette and eight TIEs |
| `raid` | Raiders attack passive traders with an escort, while a neutral frigate looks on |

### Teams

Names and colours are in `data/battle.json`. Markers in space use the same colours: a ring for your own side, a diamond for the others.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Distance between teams | 6 km | 2 to 16 km | tuned |
| How many at once | 1 | 1 to 24 | tuned |
| Ships listed | 80 | — | estimate |

## Data

`/battle` holds everything the screen shows: `types`, `teams`, `stances`, `counts`, `distances`, `scenes`, `ships`, `running`, `started`.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `battle.open` | `toggle` | Opens the screen, or closes it again |
| `battle.choose` | `type`, `side`, `stance`, `count`, `apart_m` | What `battle.add` will add; any of them |
| `battle.add` |  | Adds the chosen ships |
| `battle.next_side` | `ship` | Moves a ship to the next team |
| `battle.next_stance` | `ship` | Gives a ship the next stance |
| `battle.watch` | `ship` | Brings the camera to a ship without flying it |
| `battle.fly` | `ship` | Takes a ship and closes the screen |
| `battle.show_all` |  | Moves the camera back until every ship is in view |
| `battle.start` |  | Lets the fight run, or holds it |
| `battle.restart` |  | Everything as it was at the start |
| `battle.clear` |  | Removes every ship |
| `scene.load` | `name` | Replaces all ships by those of a scene file |
| `scene.save` | `name` | Writes the ships as they stand to a scene file |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/battle` | What the screen shows, four times a second while it is open |

## Performance

The list is put together four times a second, only while the screen is open.

## Tests

In `tests/test_pilots.cpp`.

| Test | Setup | Passes when |
| --- | --- | --- |
| Places | Four teams, great and small ships mixed | All behind their own line, none touching |
| Scenes | Every file in `data/scenes` | Builds in one step, ships start clear of each other |

![fleet battle](../../images/battle-screen/2026-12-22%20fleet%20battle.png)

*2026-12-22: thirty seconds into the fleet battle.*

## Build steps

1. [x] M2: Screen, teams, scenes, start and back, watching, markers in team colours.
2. M6: Placing ships by hand on the [tactical view](tactical-view.md).

## Sources

- No external source was opened. Asked for by the user on 2026-12-22.
