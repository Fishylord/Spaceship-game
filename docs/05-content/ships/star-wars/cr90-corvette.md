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

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
17 zones and 28 joints. Generated from [layout.json](../../../../data/ships/cr90_corvette/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `head_upper` | 1 | -10 to 10 | 1 to 10 | 62 to 85 | 4,900 | Bridge |
| `head_lower` | 1 | -10 to 10 | -6 to 1 | 62 to 85 | 4,400 | Forward thrusters |
| `head_aft` | 1 | -10 to 10 | -6 to 10 | 48 to 62 | 5,100 | Both sensor arrays |
| `mast` | 1 | -2 to 2 | 10 to 20.3 | 52 to 62 | 1,400 | Communications antenna |
| `neck` | 1 | -9.5 to 9.5 | -6 to 6 | 24 to 48 | 4,500 | Docking collars; the usual break point |
| `mid_fwd_upper` | 1 | -10.5 to 10.5 | 0 to 11 | 0 to 24 | 5,700 | Upper twin turret, two armed life ships |
| `mid_fwd_lower` | 1 | -10.5 to 10.5 | -11 to 0 | 0 to 24 | 5,700 | Lower twin turret, escape pods |
| `mid_aft_upper` | 1 | -10.5 to 10.5 | 0 to 11 | -18 to 0 | 4,900 | Two armed life ships |
| `mid_aft_lower` | 1 | -10.5 to 10.5 | -11 to 0 | -18 to 0 | 4,900 | Escape pods |
| `reactor_room` | 1 | -13 to 13 | -12.3 to 12.3 | -46 to -18 | 15,000 | Reactor, shield projector, hyperdrive |
| `flank` | 2 | ±13 to ±24.3 | -6 to 6 | -46 to -18 | 4,700 | Fuel, stores |
| `engines_upper` | 1 | -13 to 13 | 4 to 12.3 | -65 to -46 | 4,900 | 3 engines |
| `engines_centre` | 1 | -13 to 13 | -4 to 4 | -65 to -46 | 4,800 | 3 engines |
| `engines_lower` | 1 | -13 to 13 | -12.3 to -4 | -65 to -46 | 4,900 | 3 engines |
| `engine_side` | 2 | ±13 to ±24.3 | -6 to 6 | -65 to -46 | 4,100 | 1 engine, stern thruster |
<!-- zones:end -->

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

1. [~] M4: the hull and 6 turrets with arcs are built (M2); 11 engines, one reactor, power and heat.
2. M4: component damage and ship inspector view.
3. M4: break at the neck into two physics bodies.
4. M10: interior-lit windows, decals, wear.

## Open questions

- Exact nozzle arrangement and pod positions need a rear reference drawing.

## Sources

- [Archivum: CR90 corvette](https://starwars.archivum.wiki/article/CR90_corvette)
