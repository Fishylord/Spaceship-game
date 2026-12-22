---
title: CR90 corvette
area: 05-content/ships
milestones: [M4, M5, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

The first ship with turrets, power, heat and component damage, and the first test of loading a new ship with no code change. Two twin and four single turbolaser turrets, eleven engines, 150 m.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width, height | 150 × 48.6 × 32.6 m (height includes antenna) | [Archivum](https://starwars.archivum.wiki/article/CR90_corvette) | high |
| Engines | 11 Girodyne Ter58, "trireme" layout | Archivum | high |
| Turrets | 2 dual H9 (dorsal, ventral), 4 single H9 on dorsal escape pods | Archivum | high |
| Escape craft | 8 ventral pods, 4 armed dorsal life ships | Archivum | high |
| Sensors | 2 array units | Archivum | high |
| Crew | 30 to 165; baseline crew 46 | Archivum | high |
| Mass | 10,000 t | [baselines](../../../00-foundation/baselines.md) | estimate |

## Layout

Origin is the centre of mass, taken 65 m ahead of the stern because the engine block is heavy. All positions are estimates; the 5-3-3 nozzle arrangement is from memory. Turrets use weapon id `turbolaser_light`. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| H9 twin turbolaser turret, dorsal | 1 | 0 | 9.5 | 12 | on the neck |
| H9 twin turbolaser turret, ventral | 1 | 0 | -9.5 | 12 |  |
| H9 single turbolaser, forward pods | 2 | ±9.5 | 8.5 | 4 | on the dorsal escape pods |
| H9 single turbolaser, aft pods | 2 | ±9.5 | 8.5 | -10 |  |
| Ter58 engine, centre row | 5 | -18 to 18 | 0 | -64 | 5 large nozzles |
| Ter58 engine, upper row | 3 | -10 to 10 | 8 | -64 | 3 nozzles |
| Ter58 engine, lower row | 3 | -10 to 10 | -8 | -64 | 3 nozzles |
| RCS thruster block, bow | 2 | ±8 | 0 | 72 |  |
| RCS thruster block, stern | 2 | ±20 | 0 | -50 |  |
| Ionization reactor | 1 | 0 | 0 | -32 | engine block |
| Shield projector | 1 | 0 | 5 | -20 | one unit feeds all facings |
| Hyperdrive | 1 | 0 | -3 | -40 |  |
| Bridge | 1 | 0 | 3 | 70 | in the hammerhead |
| Sensor array | 2 | ±5 | 9 | 55 | 2 units |
| Upper communications antenna | 1 | 0 | 17 | 58 | top of the 32.6 m height |
| Docking collar | 2 | ±9 | 0 | 28 |  |
| Escape pods, ventral | 4 | -4 | -9 | -14 to 4 | port row |
| Escape pods, ventral | 4 | 4 | -9 | -14 to 4 | starboard row |
| Life ships, dorsal | 2 | ±7 | 9 | -7 | armed pods carrying the single guns; 4 in all with the forward pair |
| Life ships, dorsal forward | 2 | ±7 | 9 | 6 |  |

## Shape recipe

- Hammerhead: a wide flat bow block about 20 m across and 12 m tall, chamfered, from fwd +55 to +85.
- Neck: a slimmer octagonal tube about 10 m across from fwd +25 to +55.
- Body: a longer hull that steps up in width to the engine block; side fins and pod housings give the 48.6 m maximum width at the stern.
- Engine block: a broad slab carrying the eleven round nozzles.
- Recognisable details: hammerhead, red hull markings, round docking collars, the ring of pods.
- Boxes, cylinders and chamfers; procedural modelling suits it well.

## Combat character

A brave escort: fast for its size and hard on fighters from the flanks, but outmatched by capital guns.
- Dorsal and ventral twins cover the forward and side hemispheres; singles cover their own side.
- One reactor: hit it and everything fades together.
- Weak points: neck (break point), engine block, bridge.
- Blind spot: directly astern, behind the engines (Archivum notes this as a known weakness in the games).

## Build steps

1. M4: hull, 6 turrets with arcs, 11 engines, one reactor, power and heat.
2. M4: component damage and ship inspector view.
3. M5: break at the neck into two physics bodies.
4. M10: interior-lit windows, decals, wear.

## Open questions

- Exact nozzle arrangement and pod positions need a rear reference drawing.

## Sources

- [Archivum: CR90 corvette](https://starwars.archivum.wiki/article/CR90_corvette)
