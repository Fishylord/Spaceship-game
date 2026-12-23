---
title: Fury interceptor
area: 05-content/ships
milestones: [M9, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

A 65 m heavy interceptor with a crew of three, four lascannons and two missile bays. It is the Imperium's fighter here, much bigger and heavier than any Star Wars fighter.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length | 60 to 70 m (65 m used) | [Lexicanum](https://wh40k.lexicanum.com/wiki/Fury_interceptor), search excerpt | medium |
| Crew | pilot, navigator, gunner | Lexicanum, search excerpt | medium |
| Armament | wing lascannons and anti-fighter missiles; "banks" of both | Lexicanum, search excerpt | medium |
| Gun and missile counts | 4 lascannons, 2 bays of 2 | this page | estimate |
| Width, height | 40 m, 18 m | this page | estimate |
| Mass | 400 t | [baselines](../../../00-foundation/baselines.md) | estimate |

## Layout

Origin is the centre of mass, 30 m ahead of the stern. All positions are estimates. The guns use weapon id `lascannon` and the bays `fury_missile` ([baselines](../../../00-foundation/baselines.md#weapons)). Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Lascannon, wing mounts | 2 | ±16 | -1 | 2 | fixed forward |
| Lascannon, nose | 2 | ±2 | -2 | 24 | fixed forward |
| Missile bay | 2 | ±6 | -3 | 0 | 2 missiles each |
| Main thruster | 4 | ±3.5 to ±9.5 | 2 | -28 | four oversized nozzles |
| Retro thruster | 2 | ±8 | 0 | 18 |  |
| Attitude jet cluster, bow | 4 | ±4 | 0 | 26 |  |
| Attitude jet cluster, stern | 4 | ±12 | 0 | -22 |  |
| Plasma reactor | 1 | 0 | 0 | -14 |  |
| Void-proof armoured hull core | 1 | 0 | 0 | -4 | crew compartment |
| Cockpit: pilot | 1 | 0 | 4.5 | 14 |  |
| Navigator station | 1 | 0 | 3.5 | 10 |  |
| Gunner station | 1 | 0 | 3.5 | 6 |  |
| Auspex array | 1 | 0 | 0 | 33 | nose |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
14 zones and 23 joints. Generated from [layout.json](../../../../data/ships/fury_interceptor/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `prow` | 1 | -5 to 5 | -4 to 4 | 22 to 35 | 400 | Two lascannons, targeting array, thrusters |
| `canopy` | 1 | -4 to 4 | 2 to 6 | 3 to 22 | 240 | Pilot, navigator, gunner |
| `forebody` | 1 | -9 to 9 | -5 to 2 | 3 to 22 | 500 | Retro thrusters, fuel |
| `core` | 1 | -5 to 5 | -5 to 6 | -9 to 3 | 450 | Armoured crew core |
| `wing_root` | 2 | ±5 to ±10 | -5 to 3 | -9 to 3 | 230 | One missile bay |
| `wing` | 2 | ±10 to ±20 | -3 to 3 | -12 to 3 | 230 | One lascannon |
| `reactor_room` | 1 | -10 to 10 | -5 to 6 | -19 to -9 | 560 | Plasma reactor |
| `engine` | 2 | ±0 to ±13 | -5 to 6 | -30 to -19 | 380 | Two main thrusters |
| `fin` | 2 | ±4 to ±8 | 6 to 9 | -30 to -19 | 89 | Stabiliser |
| `keel` | 1 | -3 to 3 | -9 to -5 | -19 to 3 | 160 | Landing gear, stores |
<!-- zones:end -->

## Shape recipe

- A long armoured wedge body with a blunt ram-like prow, a raised canopy block and a heavy stern.
- Two short, thick swept wings carrying gun housings; vertical stabiliser fins (Gothic aircraft shape, useful in atmosphere).
- Four large thruster bells and many small jet blocks, the feature the class is known for.
- Gothic detail: ribbed armour plates, rivet rows, an eagle plate on the prow, pipework.
- The eagle and ornament are hand-made kit pieces; the body is procedural.

## Combat character

Fast for its bulk and hard to kill by fighter standards; turns worse than any Star Wars fighter.
- Hit and run: a lascannon pass, missiles, extend, turn.
- Three stations: AI can run gunner and navigator while the player flies.
- Weak points: thruster bank, canopy.
- Blind spot: rear hemisphere (fixed forward guns).

## Build steps

1. M9: ship file and recipe; lascannon and missile rules. Two bays with two missiles each fire since M3.
2. M9: squadron behaviour against TIE and X-wing to check cross-setting balance.
3. M10: materials and ornament.

## Open questions

- No width, height or gun counts were found. Replace estimates if a datasheet or plan view turns up.

## Sources

- [Lexicanum: Fury interceptor](https://wh40k.lexicanum.com/wiki/Fury_interceptor) (read only as a search excerpt)
- [Baselines](../../../00-foundation/baselines.md)
