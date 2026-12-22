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
| Physical counts | 12 macrocannons and 2 lance turrets per side, 6 tubes, 72 point defence | this page | estimate |
| Height | 1,400 m | this page | estimate |

## Layout

Origin is the centre of mass, 2,300 m ahead of the stern. Counts are read from the game strengths: two macrocannons per battery point, one lance turret per lance point, one tube per torpedo point. 72 point-defence mounts give 100 turning mounts, which with two Star Destroyers and ten corvettes matches the 530 turrets of scene R4. All positions are estimates. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Macrocannon, port battery, upper deck | 6 | -330 | 60 | 900 to -600 |  |
| Macrocannon, port battery, lower deck | 6 | -330 | -80 | 900 to -600 |  |
| Macrocannon, starboard battery, upper deck | 6 | 330 | 60 | 900 to -600 |  |
| Macrocannon, starboard battery, lower deck | 6 | 330 | -80 | 900 to -600 |  |
| Lance turret, port | 2 | -300 | 180 | 100 to -300 |  |
| Lance turret, starboard | 2 | 300 | 180 | 100 to -300 |  |
| Prow torpedo tube | 3 | -90 to 90 | 40 | 2600 | upper row |
| Prow torpedo tube | 3 | -90 to 90 | -60 | 2600 | lower row |
| Point defence turret, dorsal | 36 | ±200 | 260 | 1500 to -1500 |  |
| Point defence turret, ventral | 36 | ±200 | -260 | 1500 to -1500 |  |
| Plasma drive nozzle | 4 | ±140 | ±140 | -2280 | four |
| Manoeuvring thruster bank, bow | 2 | ±280 | 0 | 1900 |  |
| Manoeuvring thruster bank, stern | 2 | ±300 | 0 | -1800 |  |
| Plasma reactor | 1 | 0 | -60 | -1500 |  |
| Void shield generator | 2 | 0 | 80 | -900 to -1100 | two layers each; the tabletop rating is 2 |
| Warp drive | 1 | 0 | -100 | -1200 |  |
| Command bridge | 1 | 0 | 700 | -1300 | spire |
| Augur array | 1 | 0 | 120 | 2500 |  |
| Shuttle and lighter bay | 2 | ±300 | -200 | -700 |  |

## Shape recipe

- Prow: a huge armoured ram wedge, the front 20% of length, taller than the hull behind it, with the six tube mouths.
- Gun deck: a long hull about 800 m wide with two rows of arched gun ports each side.
- Stern: drive housing with four nozzles, fins above and below, the command spire rising aft.
- Details: buttresses, galleries of lit windows, statues, eagle prow plate, antenna forests.
- Repeating 100 m bays from the kit, varied by seed; ornament instanced. This is the heaviest greeble load of any ship.

## Combat character

A broadside fighter: launch torpedoes while closing, then turn and circle. Its turn rate (0.6°/s) makes every manoeuvre a plan.
- Lances ignore much armour; macrocannons arrive in slow salvos.
- No guns cover astern; prow armour makes head-on approaches strong.
- Weak points: drives, spire, the unarmoured rear.

## Build steps

1. M9: hull bays, macrocannon salvos, lances, torpedoes, void layers.
2. M9: broadside doctrine; fight the Star Destroyer and tune to the 8 to 15 minute target.
3. M10: ornament, interior-lit ports, muzzle and drive effects.

## Open questions

- Height and all physical counts are estimates. Lexicanum pages refuse automated reading and were seen only as excerpts.

## Sources

- [BFG Remastered fleet lists, a community compilation (PDF)](https://specialist-arms.com/bfg/BFG-Remastered-Official-Fleets_WIP.pdf)
- [40kwiki: Lunar-class cruiser](https://40kwiki.github.io/wiki/Lunar-class_cruiser/), fan wiki
- [Baselines](../../../00-foundation/baselines.md)
