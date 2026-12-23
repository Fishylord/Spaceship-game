---
title: Lunar-class cruiser
area: 05-content/ships
milestones: [M9, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

A 5 km line cruiser with broadside macrocannons and lances, six prow torpedo tubes, four void shield layers and about 95,000 crew. It is the second setting's proof: it fights using only ship files and rule modules.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width | 5 km × 0.8 km | [Lexicanum](https://wh40k.lexicanum.com/wiki/Lunar_Cruiser_Cruiser), search excerpt | medium |
| Mass, crew | 28 million t, about 95,000 | Lexicanum, search excerpt | medium |
| Tabletop profile | per side: weapons battery strength 6 and lance strength 2; prow torpedoes strength 6; shields 2; turrets 2 | [BFG Remastered fleets](https://specialist-arms.com/bfg/BFG-Remastered-Official-Fleets_WIP.pdf) | medium: community copy of the game profile |
| Physical counts | 12 macrocannons and 2 lance turrets per side, 6 tubes, 80 point defence | this page | estimate |
| Height | 1,400 m | this page | estimate |

## Layout

Origin is the centre of mass, 2,300 m ahead of the stern. Counts are read from the game strengths: two macrocannons per battery point, one lance turret per lance point, one tube per torpedo point. 72 point-defence mounts give 100 turning mounts, which with two Star Destroyers and ten corvettes matches the 530 turrets of scene R4. All positions are estimates. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Macrocannon, port battery, upper deck | 6 | -330 | 60 | 900 to -600 |  |
| Macrocannon, port battery, lower deck | 6 | -330 | -80 | 900 to -600 |  |
| Macrocannon, starboard battery, upper deck | 6 | 330 | 60 | 900 to -600 |  |
| Macrocannon, starboard battery, lower deck | 6 | 330 | -80 | 900 to -600 |  |
| Lance turret, port | 2 | -262 | 296 | 250 and -450 | on drums, above the battlements |
| Lance turret, starboard | 2 | 262 | 296 | 250 and -450 |  |
| Prow torpedo tube | 3 | -90 to 90 | 40 | 2600 | upper row |
| Prow torpedo tube | 3 | -90 to 90 | -60 | 2600 | lower row |
| Point defence turret, dorsal | 36 | ±130 to ±230 | about 290 | 2150 to -1650 |  |
| Point defence turret, ventral | 44 | ±130 to ±230 | about -300 | 2150 to -1650 |  |
| Plasma drive nozzle | 4 | ±140 | ±140 | -2280 | four |
| Manoeuvring thruster bank, bow | 2 | ±280 | 0 | 1900 |  |
| Manoeuvring thruster bank, stern | 2 | ±300 | 0 | -1800 |  |
| Plasma reactor | 1 | 0 | -60 | -1500 |  |
| Void shield generator | 2 | 0 | 80 | -900 to -1100 | two layers each; the tabletop rating is 2 |
| Warp drive | 1 | 0 | -100 | -1200 |  |
| Command bridge | 1 | 0 | 700 | -1300 | spire |
| Augur array | 1 | 0 | 120 | 2500 |  |
| Shuttle and lighter bay | 2 | ±300 | -200 | -700 |  |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
46 zones and 103 joints. Generated from [layout.json](../../../../data/ships/lunar_cruiser/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `prow_tip_upper` | 1 | -200 to 200 | 0 to 300 | 2250 to 2700 | 39,000 | Three torpedo tubes, augur array |
| `prow_tip_lower` | 1 | -200 to 200 | -300 to 0 | 2250 to 2700 | 39,000 | Three torpedo tubes |
| `prow_upper` | 2 | ±0 to ±320 | 0 to 300 | 1650 to 2250 | 41,000 | Torpedo magazine, bow thrusters |
| `prow_lower` | 2 | ±0 to ±320 | -300 to 0 | 1650 to 2250 | 41,000 | Torpedo handling |
| `fore_core` | 1 | -180 to 180 | -300 to 300 | 1000 to 1650 | 45,000 | Crew, stores |
| `fore_flank` | 2 | ±180 to ±360 | -300 to 300 | 1000 to 1650 | 28,000 | Point defence |
| `gun_fwd_spine` | 1 | -180 to 180 | 0 to 300 | 450 to 1000 | 26,000 | Crew, power lines |
| `gun_fwd_keel` | 1 | -180 to 180 | -300 to 0 | 450 to 1000 | 26,000 | Shell magazine |
| `gun_fwd_flank_upper` | 2 | ±180 to ±400 | 0 to 300 | 450 to 1000 | 20,000 | Two macrocannons, point defence |
| `gun_fwd_flank_lower` | 2 | ±180 to ±400 | -300 to 0 | 450 to 1000 | 20,000 | Two macrocannons, point defence |
| `gun_mid_spine` | 1 | -180 to 180 | 0 to 300 | -150 to 450 | 27,000 | Crew, power lines |
| `gun_mid_keel` | 1 | -180 to 180 | -300 to 0 | -150 to 450 | 27,000 | Shell magazine |
| `gun_mid_flank_upper` | 2 | ±180 to ±400 | 0 to 300 | -150 to 450 | 21,000 | Two macrocannons, lance turret, point defence |
| `gun_mid_flank_lower` | 2 | ±180 to ±400 | -300 to 0 | -150 to 450 | 21,000 | Two macrocannons, point defence |
| `gun_aft_spine` | 1 | -180 to 180 | 0 to 300 | -750 to -150 | 27,000 | Crew, power lines |
| `gun_aft_keel` | 1 | -180 to 180 | -300 to 0 | -750 to -150 | 27,000 | Shell magazine |
| `gun_aft_flank_upper` | 2 | ±180 to ±400 | 0 to 300 | -750 to -150 | 21,000 | Two macrocannons, lance turret, point defence |
| `gun_aft_flank_lower` | 2 | ±180 to ±400 | -300 to 0 | -750 to -150 | 21,000 | Two macrocannons, point defence, shuttle bay |
| `eng_fwd_spine` | 1 | -180 to 180 | 0 to 300 | -1250 to -750 | 24,000 | Both void shield generators |
| `eng_fwd_keel` | 1 | -180 to 180 | -300 to 0 | -1250 to -750 | 24,000 | Warp drive |
| `eng_fwd_flank_upper` | 2 | ±180 to ±400 | 0 to 300 | -1250 to -750 | 20,000 | Point defence, crew |
| `eng_fwd_flank_lower` | 2 | ±180 to ±400 | -300 to 0 | -1250 to -750 | 20,000 | Point defence, stores |
| `eng_aft_spine` | 1 | -180 to 180 | 0 to 300 | -1700 to -1250 | 23,000 | Engineering control |
| `eng_aft_keel` | 1 | -180 to 180 | -300 to 0 | -1700 to -1250 | 23,000 | Plasma reactor |
| `eng_aft_flank_upper` | 2 | ±180 to ±400 | 0 to 300 | -1700 to -1250 | 19,000 | Point defence, radiators |
| `eng_aft_flank_lower` | 2 | ±180 to ±400 | -300 to 0 | -1700 to -1250 | 19,000 | Point defence, radiators |
| `citadel` | 1 | -180 to 180 | 300 to 600 | -1600 to -900 | 30,000 | Crew, chapels, lifts |
| `spire` | 1 | -120 to 120 | 600 to 950 | -1500 to -1100 | 16,000 | Command bridge |
| `drive_upper` | 2 | ±0 to ±360 | 0 to 300 | -2300 to -1700 | 27,000 | One plasma drive, stern thrusters |
| `drive_lower` | 2 | ±0 to ±360 | -300 to 0 | -2300 to -1700 | 27,000 | One plasma drive |
| `keel` | 1 | -80 to 80 | -450 to -300 | -900 to 900 | 13,000 | Ventral antennas and sensors |
<!-- zones:end -->

## Shape recipe

- Prow: a huge armoured ram wedge, the front 20% of length, taller than the hull behind it, with the six tube mouths.
- Gun deck: a long hull about 800 m wide with two rows of arched gun ports each side.
- Stern: drive housing with four nozzles, fins above and below, the command spire rising aft.
- Details: buttresses, galleries of lit windows, statues, eagle prow plate, antenna forests.
- Repeating 100 m bays from the kit, varied by seed; ornament instanced. This is the heaviest greeble load of any ship.

**As built.** 84 turrets aim and fire: 4 lances and 80 defence turrets. The lances are armoured domes with three ribbed barrels, lit windows and a skull boss, on drums high enough to fire over the buttresses. The prow has a ram, gilded bands, a gallery and torpedo tubes; the flanks have flying buttresses and window tracery. The 24 broadside macrocannons and the torpedo tubes are part of the hull and do not fire yet.

## Combat character

A broadside fighter: launch torpedoes while closing, then turn and circle. Its turn rate (0.6°/s) makes every manoeuvre a plan.
- Lances ignore much armour; macrocannons arrive in slow salvos.
- No guns cover astern; prow armour makes head-on approaches strong.
- Weak points: drives, spire, the unarmoured rear.

## Build steps

1. [~] M9: hull bays, macrocannon salvos, lances, torpedoes, void layers. Hull and lances were built in M2, the six torpedo tubes in M3.
2. M9: broadside doctrine; fight the Star Destroyer and tune to the 8 to 15 minute target.
3. M10: ornament, interior-lit ports, muzzle and drive effects.

## Open questions

- Height and all physical counts are estimates. Lexicanum pages refuse automated reading and were seen only as excerpts.

## Sources

- [BFG Remastered fleet lists, a community compilation (PDF)](https://specialist-arms.com/bfg/BFG-Remastered-Official-Fleets_WIP.pdf)
- [40kwiki: Lunar-class cruiser](https://40kwiki.github.io/wiki/Lunar-class_cruiser/), fan wiki
- [Warhammer 40,000 ship artwork on ArtStation](https://www.artstation.com/artwork/EVr8mn), sent by the user: the style of prow and turrets. Looked at only.
- [Baselines](../../../00-foundation/baselines.md)
