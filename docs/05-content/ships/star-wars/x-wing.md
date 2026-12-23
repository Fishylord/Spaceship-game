---
title: T-65B X-wing
area: 05-content/ships
milestones: [M1, M2, M3, M5, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

The first ship built and the reference for every fighter system: four engines that can each fail, four cannons that converge, two torpedo launchers and S-foils that move. True length 12.5 m, mass 10 t.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width, height | 12.5 × 11 × 4.4 m | [Archivum](https://starwars.archivum.wiki/article/T-65B_X-wing_starfighter) | high |
| Other published length | 13.4 m | [StarWars.com](https://www.starwars.com/databank/x-wing-starfighter), as recorded in baselines | noted, not used |
| Engines | 4 Incom 4L4 | Archivum | high |
| Weapons | 4 Taim & Bak KX9 laser cannons, 2 Krupx MG7 launchers, 6 torpedoes | Archivum | high |
| Cannon convergence | 500 m by default | Archivum | high |
| Crew | 1 pilot, 1 astromech | baselines | high |
| Systems | 1 deflector generator, 4 hyperdrive motivators, nose sensors, rear mini sensor | Archivum | high |

## Layout

Origin is the centre of mass, taken as 5.0 m ahead of the stern. All positions are estimates placed by eye. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Incom 4L4 engine (exhaust) | 4 | ±1.15 | ±0.7 | -4.6 | one above and one below each wing root; thrust forward |
| KX9 laser cannon (muzzle) | 4 | ±5.3 | ±1.9 | 1.4 | wingtips, S-foils open |
| MG7 torpedo launcher | 2 | ±0.45 | -0.35 | 2.2 | 3 torpedoes each, in the fuselage cheeks |
| RCS thruster block, nose | 2 | ±0.45 | 0 | 4.8 | 4 nozzles each |
| RCS thruster block, tail | 2 | ±0.7 | 0 | -3.6 | 4 nozzles each |
| RCS thruster block, wing | 4 | ±4.9 | ±1.75 | -3 | 2 nozzles each: up and down. They give the roll; braking comes from the engines in reverse |
| Reactor (Novaldex 04-Z) | 1 | 0 | 0 | -1.6 | power generator, mid fuselage |
| Deflector generator (Chempat) | 1 | 0 | 0.25 | -3.9 | rear fuselage |
| Cockpit and pilot | 1 | 0 | 0.55 | -0.4 | camera eye point 0.2 m higher |
| Astromech socket | 1 | 0 | 0.95 | -1.8 | behind the canopy |
| Sensor package | 1 | 0 | 0 | 6.6 | nose cone |
| Tail-warning sensor | 1 | 0 | 0.3 | -4.4 |  |
| Hyperdrive motivators | 4 | ±0.8 | ±0.35 | -3.2 | 4 units beside the engines |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
10 zones and 25 joints. Generated from [layout.json](../../../../data/ships/x_wing_t65b/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `nose` | 1 | -0.9 to 0.9 | -0.8 to 0.8 | 3 to 7.5 | 23 | Nose sensors, forward thrusters |
| `forebody` | 1 | -0.9 to 0.9 | -0.8 to 0.8 | 0.6 to 3 | 19 | Both torpedo launchers |
| `cockpit` | 1 | -0.9 to 0.9 | 0.2 to 1.3 | -1.2 to 0.6 | 17 | Pilot, canopy, controls |
| `belly` | 1 | -0.9 to 0.9 | -0.8 to 0.2 | -1.2 to 0.6 | 17 | Fuel, landing gear |
| `core` | 1 | -0.9 to 0.9 | -0.8 to 1.3 | -2.6 to -1.2 | 18 | Reactor, astromech |
| `tail` | 1 | -0.9 to 0.9 | -0.8 to 1.3 | -5 to -2.6 | 21 | Shield generator, hyperdrive, rear thrusters |
| `wing_upper` | 2 | ±0.9 to ±5.5 | 0 to 2.2 | -5 to 1.5 | 38 | One engine and one cannon |
| `wing_lower` | 2 | ±0.9 to ±5.5 | -2.2 to 0 | -5 to 1.5 | 38 | One engine and one cannon |
<!-- zones:end -->

## Shape recipe

- Fuselage: one loft along the forward axis. Cross-section is a flattened octagon, about 1.6 m wide at the cockpit, tapering to a blunt nose 0.45 m wide at fwd +7.5. The nose is roughly 55% of the length ahead of the canopy.
- Wings: four thin trapezoid slabs hinged along the fuselage side, rear third of the ship. Open angle about 13° above and below the horizontal (estimate). The hinge is a named joint so the S-foils animate.
- Engines: four cylinders (diameter 0.9 m) with a larger round intake in front and a narrower exhaust nozzle behind.
- Cannons: a long thin barrel with a stepped base and a flared emitter, extending about 4 m from each wingtip.
- Recognisable details: long nose, coloured squadron stripes on nose and wings, astromech dome, canopy frame with flat panes.
- Break pieces follow the zones above: four wings, nose, forebody, cockpit, belly, core and tail. Engines and cannons can also be destroyed without losing their wing.

## Combat character

Balanced and forgiving. Turns well but loses to the TIE at turning; wins by shields, torpedoes and staying power.
- Cannons fire together, in pairs or singly. Convergence range is a pilot setting.
- S-foils closed: cannons stowed, higher travel speed (handling doc decides).
- Losing one engine gives an off-centre thrust that the flight computer trims, at reduced acceleration.
- Losing a wing removes its cannon and engine together.
- Weak points: engines from behind, astromech (repair and power switching), canopy.
- Blind spot: everything outside a narrow forward cone; the fixed guns cannot turn.

![the detailed hull, from the recipe](../../../images/x-wing/2026-12-22%20detailed%20hull.png)

*2026-12-22: the detailed hull, from the recipe.*

## Build steps

1. [x] M1: ship file with 4 engines and 8 RCS blocks; box hull with correct mass. Test: remove one engine and the ship yaws and pitches.
2. [x] M2: recipe for the hull, with paint.
3. [~] M3: cannons with convergence, gas for 4,000 shots and launchers (built), shield generator, cockpit camera, astromech repair hook.
4. M3: S-foil animation and both weapon states.
5. M5: torn edges and inner structure where a wing or the nose breaks off.
6. M10: final materials, decals, wear.

## Open questions

- Closed S-foil cannon positions and the wing open angle need a side-by-side check against film stills.

## Sources

- [Archivum: T-65B X-wing](https://starwars.archivum.wiki/article/T-65B_X-wing_starfighter)
- [Baselines](../../../00-foundation/baselines.md)
