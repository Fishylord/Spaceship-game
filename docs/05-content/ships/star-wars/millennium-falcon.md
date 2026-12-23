---
title: Millennium Falcon (YT-1300f)
area: 05-content/ships
milestones: [M5, M6, M8]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

A heavily armed, heavily shielded freighter that flies almost like a fighter. It is the test case for two manned turrets that a player, gunner AI or Claude can each control while someone else flies.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width, height | 34.75 × 25.61 × 7.8 m | [Archivum](https://starwars.archivum.wiki/article/Millennium_Falcon) | high |
| Engines | 2 Girodyne SRB42 | Archivum | high |
| Turrets | 2 quad lasers, dorsal and ventral | Archivum | high |
| Missiles | 2 tubes, 4 missiles each | Archivum | high |
| Blaster | 1 Ax-108 near the ramp | Archivum | high |
| Shields | 3 generators | Archivum | high |
| Mass | 100 t | [baselines](../../../00-foundation/baselines.md) | estimate |

## Layout

Origin is the centre of mass, taken slightly aft of the saucer centre. All positions are estimates placed by eye. Weapon ids: `quad_laser`, `concussion_missile`, `blaster_light` ([baselines](../../../00-foundation/baselines.md#weapons)). Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| AG-2G quad laser turret, dorsal | 1 | 0 | 3.3 | -1 | 4 barrels; hull hides the lower half |
| AG-2G quad laser turret, ventral | 1 | 0 | -3.3 | -1 | 4 barrels; hull hides the upper half |
| ST2 concussion missile tube | 2 | ±0.75 | 0 | 12 | between the mandibles, 4 missiles each |
| Ax-108 blaster cannon (retractable) | 1 | 3.2 | -2.7 | 3 | near the boarding ramp; anti-infantry |
| SRB42 sublight engine | 2 | ±3.6 | 0 | -15.2 | two engines behind one wide glowing slot |
| RCS thruster block | 2 | ±11 | 0 | -6 |  |
| RCS thruster block, mandible | 2 | ±3.4 | 0 | 16.5 |  |
| Quadex power core | 1 | 0 | 0 | -7 |  |
| Deflector generator, bow | 2 | ±3 | 0 | 13 | Torplex and Nordoxicon units |
| Deflector generator, stern | 1 | 0 | 0 | -12 | Kuat unit |
| Hyperdrive | 1 | -4 | 0 | -10 | port aft |
| Cockpit (pilot, co-pilot) | 1 | 10.6 | 0.2 | 7.5 | starboard outrigger tube |
| Sensor dish | 1 | -4.5 | 3.6 | 4 | breakable; round or rectangular variant |
| Boarding ramp | 1 | 4 | -3 | 2 |  |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
13 zones and 31 joints. Generated from [layout.json](../../../../data/ships/yt1300_falcon/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `mandible` | 2 | ±1.2 to ±6.5 | -1.2 to 1.2 | 5.5 to 19 | 94 | Forward shield generator, thrusters |
| `missile_bay` | 1 | -1.2 to 1.2 | -1.2 to 1.2 | 5.5 to 12.5 | 87 | Both missile tubes |
| `cockpit` | 1 | 9 to 12.8 | -1.5 to 1.5 | 5.5 to 11 | 92 | Pilot and co-pilot |
| `core_upper` | 1 | -4.2 to 4.2 | 0 to 3.9 | -6 to 5.5 | 160 | Upper gun turret, crew space |
| `core_lower` | 1 | -4.2 to 4.2 | -3.9 to 0 | -6 to 5.5 | 160 | Lower gun turret, ramp, blaster |
| `flank_fwd` | 2 | ±4.2 to ±12.8 | -3.9 to 3.9 | -3 to 5.5 | 210 | Hold; sensor dish on the port side |
| `flank_aft` | 2 | ±4.2 to ±12.8 | -3.9 to 3.9 | -13.5 to -3 | 240 | Fuel, thrusters |
| `engine_room` | 1 | -4.2 to 4.2 | -3.9 to 3.9 | -13.5 to -6 | 230 | Power core, hyperdrive, rear shield generator |
| `engine` | 2 | ±0 to ±8 | -1.5 to 1.5 | -15.75 to -13.5 | 90 | One sublight engine |
<!-- zones:end -->

## Shape recipe

- Saucer: a lens made by revolving a profile (two shallow cones with a rim trench), diameter about 25.6 m, centre near fwd -3.
- Mandibles: two tapering forward wedges from the saucer to fwd +19, with a notch between them.
- Cockpit: a tube leaving the starboard side of the saucer and angling forward, ending in a truncated cone with a framed window.
- Recognisable details: off-centre cockpit, offset dish, rim trench full of pipework, round maintenance pits, engine slot across the stern.
- The saucer and trench need the densest greeble work of any small ship.

## Combat character

Tough, fast and awkward. Turret gunners matter more than the pilot's aim.
- Turrets cover almost all directions between them; each has a blind half blocked by the hull.
- Missiles fire straight ahead.
- The rim and the mandibles are the thinnest shield areas when power is shifted elsewhere.
- Weak points: cockpit tube, sensor dish (track quality drops), engine slot.
- Blind spot: a thin band along the rim where neither turret can depress far enough.

## Build steps

1. M5: hull recipe, two turrets with occlusion masks, station control of each.
2. [~] M6: missiles (built in M3), shield facing management, gunner AI.
3. M6: cockpit and turret cameras.
4. M8: ventral blaster and landing on terrain.

## Open questions

- Mass is uncertain; it changes the feel more than any other value.

## Sources

- [Archivum: Millennium Falcon](https://starwars.archivum.wiki/article/Millennium_Falcon)
