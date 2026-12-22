---
title: Hull materials, reinforced sides and marks
area: 02-simulation/defence-damage
milestones: [M2, M4, M10]
depends_on: [02-simulation/defence-damage/armour-and-penetration.md, 02-simulation/defence-damage/ship-structure.md]
status: draft
---

# Hull materials, reinforced sides and marks

## Summary

What a hit does depends on what the hull is made of, which block it strikes and from which side. All of it is multipliers in data files. What a hit leaves behind can be seen: plasma chars and melts, solid shells punch bright holes, explosives leave soot. A block that is wrecked bursts open and shows its decks.

## Design

### From weapon to harm

Every hit goes through these steps in this order. Each step is a multiplier with one owner.

```text
1  shield    share that gets through the patch it lands on              shield-net.md
2  harm      = damage × material takes[type] × zone damage × side damage
3  plate     = ship armour × zone armour × side armour × softness from heat
4  inside    = harm × f(penetration / slanted plate)                    armour-and-penetration.md
5  outside   = harm × (1 − f) × 0.1
```

*Side damage* and *side armour* count only on the reinforced faces of a zone, picked by the direction the struck plate faces. A lance on the prow of a Lunar cruiser does 224 from ahead, 2,080 from above, and 2,145 amidships from above. The prow is a ram, not a shell round the ship.

### Materials

A material says how much each damage type hurts it, how it takes heat, and how it looks when bare.

| Material | Plasma | Piercing | Piercing, explosive | Explosive | Flak | Warms | Melts at | Used on |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Durasteel | 1 | 1 | 1 | 1 | 1 | 1 | 1 | Star Destroyer, CR90, Falcon |
| Titanium alloy | 1 | 1.1 | 1.1 | 1.15 | 1 | 1.1 | 0.95 | X-wing |
| Quadanium steel | 1 | 1 | 1.1 | 1.3 | 1.2 | 1 | 1 | TIE fighter |
| Plasteel | 1.1 | 0.85 | 0.9 | 0.9 | 0.7 | 1.1 | 1.1 | Lunar, Sword, Fury |
| Adamantium | 0.8 | 0.6 | 0.65 | 0.6 | 0.4 | 0.6 | 1.5 | Prows of the Imperial ships |
| Transparisteel | 1.2 | 1.5 | 1.6 | 1.7 | 1.8 | 1.3 | 0.8 | Shield domes, canopies |

*Warms* is how fast plasma heats it. *Melts at* scales the 800 K and 1,800 K at which plates soften and melt. A zone without a material has the ship's.

### Reinforced and weak zones

| Ship | Strong | Weak |
| --- | --- | --- |
| Star Destroyer | Bow tip 1.3× armour; from ahead, above and below another 1.4×, harm 0.7×. Bow blocks 1.25× and 0.85×. Reactor bulb 1.4× | Bridge 0.6×, domes 0.4×, tower neck 0.7× |
| Lunar | Adamantium prow 1.3×; from ahead and the sides another 1.6×, harm 0.5× | Spire 0.6×, keel 0.5× |
| Sword | Adamantium prow 1.2×; from ahead and the sides 1.5×, harm 0.5× | Tower 0.6×, fins 0.4× |
| Fury | Adamantium prow, from ahead 1.5×, harm 0.6× | Canopy 0.5× |
| CR90 | Head, from ahead 1.4×, harm 0.8× | Neck 0.8×, harm 1.15×; mast 0.3× |
| Falcon | Mandibles, from ahead 1.5×, harm 0.7× | Cockpit 0.5×, engine bank 0.7× |
| X-wing | Nose, from ahead 1.4×, harm 0.8× | — |
| TIE fighter | Ball, from ahead 1.2×, harm 0.95× | — |

Turrets take a hit whole, without these multipliers. An explosion inside a ship meets no armour.

### Marks

Each hit on a hull leaves a mark. It is part of the simulation, so it is saved, and pieces that break off keep theirs.

```text
width = mark_m × damage^mark_power × mark of the damage type        heavy turbolaser: 10 m or so
glow  = 2.2 for plasma, 0.8 for blasts, 0.4 for solid shot, fading in 3 to 30 s
```

A hit inside an old mark of its own kind makes that one larger and hotter. A ship keeps 260 marks; after that a new one replaces the smallest.

| Kind | What it leaves |
| --- | --- |
| Plasma | Wide charring, a molten rim that glows and cools, a hole with a smooth edge |
| Piercing | A small clean hole with a star of torn, shining metal |
| Piercing and explosive | A jagged hole, bent lips, soot |
| Explosive | A star of soot, paint blown off, the plate dished in |
| Flak | Many small pits |
| Burst zone | A large ragged hole, glowing edges, fire for 45 s, decks behind it |

Soot reaches three times as far as the mark and adds up. One bolt leaves a spot; a barrage burns the whole area black. `chars` of the material scales it, and `bare` is the colour under the paint. Lamps in a charred place go out.

![a flank after a barrage](../../images/materials-and-marks/2026-12-22%20charred%20by%20plasma.png)

*2026-12-22: 28 s of fire from another Star Destroyer, four seconds after the last shot. The shield is growing back over it.*

![marks by weapon](../../images/materials-and-marks/2026-12-22%20marks%20by%20weapon.png)

*2026-12-22: single hits two seconds old. The large ones: macrocannon (jagged) and heavy turbolaser (round). The small ones from the top: medium turbolaser, defence gun, high-explosive cannon, fighter laser.*

### How marks are drawn

```text
1  depth of all ships
2  one box per mark, drawn over that depth: burnt, bare, hole, glow, bent surface, soot
3  the ship shader reads the result for each pixel
```

Marks work in the space of the hull, not on its triangles, so they wrap round edges and turret rings and need no extra geometry. A hole is not cut into the model. Behind its edge the shader follows the line of sight into a grid of rooms, so decks, walls and fire shift as the camera moves.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `takes` per type | 0.4 to 1.8 | 0 to 100 | tuned |
| `warms`, `melts` | 0.6 to 1.3, 0.8 to 1.5 | 0.01 to 100 | tuned |
| `chars` | 0.6 to 1 | 0 to 1 | tuned |
| Zone `armour`, `damage` | 1 | 0 to 100 | tuned |
| Reinforced `armour`, `damage` | 1 | 0 to 100 | tuned |
| `mark_m`, `mark_power` | 0.26, 0.5 | — | tuned |
| `most_marks` | 260 per ship | — | tuned |

## Data

Materials are in `data/materials.json`, zones in each ship's `layout.json`, the rest under `hull` and `damage_types` in `data/weapons.json`. Saving any of them changes the running game, ships in flight included.

```json
{ "adamantium": { "name": "Adamantium", "takes": { "plasma": 0.8, "piercing": 0.6, "piercing_explosive": 0.65, "explosive": 0.6, "flak": 0.4 },
                  "warms": 0.6, "melts": 1.5, "chars": 0.6, "bare": "#5f666e" } }
```

```json
{ "id": "prow_upper", "material": "adamantium", "armour": 1.3,
  "reinforced": { "faces": ["fwd", "left", "right"], "armour": 1.6, "damage": 0.5 } }
```

A mark is `{ship, zone, kind, at, normal, size_m, depth, heat, tick}`.

## Commands

None. `damage.repair` removes all marks of a ship.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/damage` | Structure, armour and temperature of each zone |
| `/viewer` | Material, multipliers and reinforced sides of the picked zone (`F8`) |

## Performance

About 260 marks in view cost 0.02 ms at 1600 × 900. Marks smaller than about a pixel are skipped, and at most 8,192 are drawn.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Side | Lance on a Lunar prow from ahead and from above | Ahead does under a quarter of above |
| Material | Same shot on adamantium and plasteel | Harm follows the table |
| Marks | One hit of each type | Each leaves its own kind; hits on one spot share a mark |
| Limits | Corvette against a Star Destroyer, 25 s | 450 marks in all, same result with 1 and 12 workers |
| Picture | Corvette before, burst and broken | Each picture differs, no validation errors |

## Build steps

1. [x] M2: Materials, reinforced sides, zone multipliers, marks by weapon, holes with decks behind them.
2. M4: Marks on turrets; the bridge windows of a dead ship go dark.
3. M10: Molten metal that runs and drips, smoke that drifts, sparks from cut cables.

## Sources

- The request is the user's (2026-12-22): charring by plasma, surface by material, hulls reinforced only in front.
- Material names come from the two settings, from memory. The values are our own.
