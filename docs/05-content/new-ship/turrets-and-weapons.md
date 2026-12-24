---
title: Turrets and weapons of a new ship
area: 05-content/new-ship
milestones: [M3, M5]
depends_on: [02-simulation/weapons/turrets/aiming-and-arcs.md, 02-simulation/weapons/guided-weapons.md, 00-foundation/decisions.md]
status: draft
---

## Summary

Every ship gets its own turret models, copied from its own pictures. Gun figures follow four steps of size, from slow heavy guns that need half a minute to find the range down to quick defence guns. Missiles are made nimble by thrust and side jets, can be fired without turning the ship, and always leave a lasting line.

## Design

### Turret models

One function in `tools/blender/turrets.py` for each kind: `victory_heavy`, `victory_quad`. Borrow another ship's model only if the source shows exactly the same kind ([D-057](../../00-foundation/decisions.md)). Two ships may share figures, never looks.

1. Find the closest picture of each kind, and one from another side. Write one sentence that says what makes it recognisable: "a long house whose roof bends down over the front like a visor, a toothed wheel at each end, two short guns low beside the wheels". If your model does not fit the sentence, it is not done.
2. Build a `Gun`: `house` turns, `guns` tilt about `pivot`, `barrel()` adds a barrel and its muzzle. Both look forward and stand on their −y side.
3. Build the silhouette first (`loft`, `drum`, `block`), then wheels, fins, slits with lamps, hoops, vents and small gear.
4. Add solid bodies for the house, and one for each barrel. They stop shots and define where the gun may point.
5. Take two close views of every kind, `t…` in `views.json`, and compare.

Place them in `model.py` with position, normal of the ground below, heading and kind. Take the height from the hull formulas, so that they stand on it. Seat them as in the pictures: on a ring, in a pit, on a casing.

The build works out for each turret, for every 5° round it, how low it can fire without hitting its own ship. It prints how many degrees they can fire level on average: 246 for the Victory. A turret with a small number stands too deep or behind something; look at it before you accept that.

### Gun figures

Weapons stand in `data/weapons.json`, health and speed of the mounts under `turrets` in `zones.py`. Start from the nearest row, then change what the source says about this gun. A turret fires **all its barrels at once, each with the full damage of the weapon**: a quad does four times what the row says. Compare guns by barrels × damage ÷ interval.

| Step | Example | Damage of one barrel (pierce + heat) | Interval | Range | Spread | `tighten_s` | Turn | Health |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Heavy | `victory_heavy` | 620 + 430 | 3.8 s | 15 km | 0.18° | 34 s | 20°/s | 5,000 |
| Medium quad | `victory_quad` | 95 + 65 | 1.4 s | 11.5 km | 0.32° | 12 s | 30°/s | 2,200 |
| Medium twin | `victory_twin` | 100 + 68 | 1.6 s | 11 km | 0.30° | 10 s | 40°/s | 1,600 |
| Light, defence | `victory_light` | 26 + 17 | 0.7 s | 7 km | 0.40° | 2.5 s | 85°/s | 800 |

- **Spread tightens with fire**, and slowly for great guns: `tighten_s` 28 to 75 s for heavy, 10 to 18 for medium, 5 to 8 for light batteries, 1.5 to 3 for defence guns. `tighten_to` is the share left at best, 0.25 to 0.45. The user asked for this difference; every gun keeps its own value.
- `role` decides what a gun looks for: `main` great ships, `point_defence` missiles and fighters, `dual` both.
- Pick `pierce`, `heat` and `blast` by what the weapon is; damage types and class factors do the rest ([strength table](../../02-simulation/defence-damage/README.md#master-strength-table)).
- Give each weapon the colour of its faction: green for the Empire, `#46ff5a`.

### Missiles

What the user wanted from missiles, in this order: fast like real ones, able to turn, long reach, and visible.

- **Thrust makes the bend.** The radius of a turn is speed squared over sideways acceleration. A higher turn rate alone changed nothing; more thrust and side jets did ([D-059](../../00-foundation/decisions.md)).
- A missile more than 60° off its target cuts the motor and comes round on its jets; without jets only a weak push of the nozzle turns it. One that leaves a tube sideways therefore needs `jet_dps` and `jet_mps2`: 60 and 60 for the assault missile.
- Large ones that miss should find it hard to turn back. Keep great torpedoes sluggish: 5°/s from jets.
- Faster missiles spend less time under fire. If a defence test begins to fail, lower their `hp`; do not loosen the test.
- `life_s` must cover the way: range divided by speed, plus the time to turn.
- `layers` lets a missile break more than one layer of shield. That is what missiles are for, since they reload slowly: `restock_s` 240 for the Victory.
- A new missile needs a body in `engine/missile_models.cpp`, or it borrows a plain one. Fighters carry only as many as in their universe.
- **The lasting line** ([D-061](../../00-foundation/decisions.md)) is a shared rule: `trail_s` and `trail_light` under `missiles`. Every new missile has it without doing anything. Never add a switch for a single weapon.

### Tubes and arcs

A ship should not have to show its side to fire ([D-060](../../00-foundation/decisions.md)). For tubes on both sides:

- point them 70° out from the bow (`heading_deg`) and give the seeker `lock_deg` 100. Each side then reaches from 30° across the bow to 170° astern, and ahead both fire;
- give the seeker a wider look than that, `see_deg` 125, or it loses the target on the way round;
- sides fire in turn, and nothing is launched where no side reaches. This is done by the game for any ship.

Tubes behind leaves: name a hatch in `tube_hatches`, give its id without `_s` or `_p` as `hatch` of each tube, and add the leaves as doors with `tubes` ([hatches](../../02-simulation/weapons/guided-weapons.md#tubes-behind-hatches)). Place tubes a little outside the opening, along their heading, so that the missile clears the leaves.

### Sounds

Every weapon needs a line under `weapons` in `data/audio/sounds.json`, and the ship one under `engines`. Choose the nearest recording and change `pitch`: lower for larger. The user dislikes synthetic gun and engine sounds, so make no new ones by computation. Another session may own this file; keep edits there to your own lines.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `heading_deg` of side tubes | 70 | 60 to 90 | user's sketch |
| `lock_deg` | 100 | 14 for fighters, 30 for torpedoes in the bow | user's sketch |
| Thrust of a nimble great missile | 420 m/s² | 190 to 520 | tuned |
| `trail_s`, `trail_light` | 20 s, 0.3 | | tuned |

## Data

A turret kind in `zones.py`, and one tube:

```json
{ "heavy": {"name": "DBY-827 heavy turbolaser turret", "hp": 5000, "weapon": "victory_heavy", "turn_dps": 20, "turn_dps2": 26, "raise_dps": 14, "lowest_deg": -5, "highest_deg": 75} }
```

```json
{ "id": "tube_01_upper", "weapon": "assault_missile", "rounds": 1, "restock_s": 240, "at": {"right_m": 239.43, "up_m": 2.9, "fwd_m": -136.96}, "mirror": ["right"], "heading_deg": 69.85, "hatch": "tubes", "hp": 900 }
```

## Commands

None.

## Queries and events

None.

## Performance

The Victory's turrets have 2,000 to 8,300 triangles each. One model serves every place of its kind, so there is room for finer ones; measure the frame time when you use it. Many turrets cost simulation time, not picture time; 147 are the most so far.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Arcs | Add the ship to the list in `tests/test_turrets.cpp` | No turret hits its own ship |
| Whole salvo ahead | `pictures.py <ship> --salvo ahead` | `shots` equals the number of tubes, and lines come from both sides |
| Side and astern | `--salvo side`, `--salvo astern` | One side fires; straight astern nothing does |
| Figures live | Change a number in `data/weapons.json` while the game runs | It applies within a second |

## Build steps

1. [x] M3: Rules for own turrets, gun steps, missiles, arcs and lines, from the work on the Victory.
2. M5: Pictures of every turret kind beside its reference in the ship viewer.

## Sources

- User requests on turret spread (2026-12-23), turret designs, missile arcs and lines (2026-12-24).
- Missile figures: [guided weapons](../../02-simulation/weapons/guided-weapons.md#parameters).
