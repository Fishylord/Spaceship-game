---
title: TIE/ln starfighter
area: 05-content/ships
milestones: [M3, M5, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

A light, fragile dogfighter: a ball cockpit between two tall flat wings, two ion engines, two chin cannons, no shields, no launchers and no hyperdrive. Built second, as the X-wing's opponent.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width, height | 7.2 × 6.7 × 8.8 m (used here) | [Wikipedia](https://en.wikipedia.org/wiki/TIE_fighter) | medium |
| Other published length | 8.99 m | [StarWars.com databank](https://www.starwars.com/databank/tie-fighter) | medium; not specific to the TIE/ln |
| Engines | twin ion engines, solar-fed | Wikipedia | high |
| Weapons | a pair of laser cannons | Wikipedia | high |
| Shields, hyperdrive | none | Wikipedia ("most variants" lack shields) | high |
| Mass | 9 t | [baselines](../../../00-foundation/baselines.md) | estimate |

## Layout

Origin is at the centre of the cockpit ball. All positions are estimates placed by eye. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Twin ion engine nozzle | 2 | ±0.4 | 0 | -1.55 | two ports at the back of the ball |
| L-s1 pattern laser cannon (muzzle) | 2 | ±0.4 | -0.85 | 1.9 | chin mounts; model name from memory |
| Manoeuvring jet cluster | 2 | ±1.2 | 0 | 0 | at the pylon roots |
| Reactor and power cells | 1 | 0 | 0 | -0.7 | small solar ionisation reactor |
| Solar collector wing | 2 | ±3.2 | 0 | 0 | also the radiators; each a component |
| Cockpit and pilot | 1 | 0 | 0.1 | 0.6 | eye point behind the round window |
| Sensor and targeting pod | 1 | 0 | -0.5 | 1.3 |  |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
6 zones and 7 joints. Generated from [layout.json](../../../../data/ships/tie_ln/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `ball_front` | 1 | -1.6 to 1.6 | -1.6 to 1.6 | 0.1 to 2 | 54 | Pilot, cannons, targeting |
| `ball_rear` | 1 | -1.6 to 1.6 | -1.6 to 1.6 | -1.7 to 0.1 | 52 | Twin engines, reactor, thrusters |
| `pylon` | 2 | ±1.6 to ±3.05 | -0.6 to 0.6 | -0.8 to 0.8 | 32 | Power lines from the wing |
| `wing` | 2 | ±3.05 to ±3.35 | -4.4 to 4.4 | -3.6 to 3.6 | 32 | Solar collector and radiator |
<!-- zones:end -->

## Shape recipe

- Ball: a sphere about 3.2 m across, flattened slightly fore and aft, with a round window of radial frames at the front.
- Pylons: one short thick tapered tube each side, from the ball to the middle of each wing.
- Wings: flat hexagon slabs, 8.8 m tall and about 7.2 m fore to aft, 0.25 m thick, with a raised frame, six spokes and a dark ribbed collector surface.
- Recognisable details: the window pattern, the top hatch, the two small chin guns, the two engine ports at the back.
- Almost entirely hard surface. Procedural modelling can reach very close to the reference.

## Combat character

Very quick to turn and accelerate, dies to a few hits, and relies on numbers.
- No shields: hull and components take hits from the first shot.
- The wings are large targets from the side and block the pilot's view left and right.
- Losing one wing unbalances mass and removes half the power input.
- Weak points: wings, pylons, the back of the ball.
- Blind spot: sides (wings) and rear.

## Build steps

1. M3: ship file and grey hull; pilot AI flies it against the X-wing.
2. M3: wing and pylon damage with mass change.
3. M5: instanced squadrons and low-detail versions, spawned beside the Star Destroyer; launching from its hangar was built in M3.
4. M10: materials and the engine sound and glow.

## Open questions

- Length sources disagree (7.2 m against 8.99 m). Archivum's TIE/ln page returned only a "being prepared" notice. Recheck later.

## Sources

- [Wikipedia: TIE fighter](https://en.wikipedia.org/wiki/TIE_fighter)
- [StarWars.com databank: TIE fighter](https://www.starwars.com/databank/tie-fighter)
