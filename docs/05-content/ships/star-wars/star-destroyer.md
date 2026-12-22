---
title: Imperial I-class Star Destroyer
area: 05-content/ships
milestones: [M2, M4, M5, M6, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 02-simulation/weapons/turrets/aiming-and-arcs.md]
status: draft
---

## Summary

A 1,600 m wedge with 135 gun mounts, 10 tractor beams, seven engines and hangars for 72 fighters. Its grey hull and 135 instanced turrets are the renderer proof at M2; the full ship arrives at M5.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width, height | 1,600 × 985 × 455 m | [Archivum](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer) | high |
| Engines | 3 Destroyer-I, 4 Gemon-4 emergency | Archivum | high |
| Guns | 60 XX-9 heavy turbolaser batteries, 60 NK-7 ion cannons, 6 twin heavy turbolaser and 2 twin heavy ion turrets, 2 quad heavy, 3 triple medium, 2 medium turbolasers | Archivum | high for this list; sources disagree |
| Tractor beams | 10 Q7 | Archivum | high |
| Defences | 2 shield domes, ventral and navigational generators | Archivum | high |
| Main reactor | solar ionisation, protrudes as a ventral bulb | Archivum | high |
| Complement | 72 TIE craft (48 TIE/ln, 12 bombers, 12 interceptors) | Archivum | high |
| Crew | 37,085 | Archivum | high |
| Aft blind spot | no weapon reaches the aft quarter | Archivum | high |
| Mass | 40 million t | [baselines](../../../00-foundation/baselines.md) | estimate |

## Layout

Origin is the centre of mass, 600 m ahead of the stern. Half-width at any point is `492.5 × (1000 − fwd) / 1600` m; every mount is inside that outline. All positions are estimates placed by eye. A mirrored line lists one side; counts include both. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

### Guns: exactly 135 mounts

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| XX-9 heavy turbolaser battery, dorsal edge | 40 | ±110.8 to ±421.1 | 9 | 600 to -520 | inboard of the side trench |
| XX-9 heavy turbolaser battery, ventral edge | 20 | ±162.5 to ±406.3 | -9 | 400 to -500 |  |
| NK-7 ion cannon, dorsal line | 30 | ±104.7 to ±297.2 | 22 | 500 to -420 | second row inboard |
| NK-7 ion cannon, ventral line | 30 | ±111.7 to ±288.5 | -24 | 450 to -420 |  |
| Dual heavy turbolaser turret | 6 | ±150 | 110 | -150 to -370 | flanking the superstructure |
| Dual heavy ion turret | 2 | ±140 | 104 | -40 | just ahead of the turbolaser rows |
| Quad heavy turbolaser | 2 | ±70 | 75 | 140 | dorsal, ahead of the superstructure |
| Triple medium turbolaser | 3 | 0 | 75 to 42 | 360 to 620 | dorsal centreline |
| Medium turbolaser | 2 | 0 | -48 to -35 | 450 to 620 | ventral centreline |

60 + 60 + 6 + 2 + 2 + 3 + 2 = 135. Weapon ids: XX-9 uses `turbolaser_battery`; dual and quad heavy use `turbolaser_heavy`; triple and medium use `turbolaser_light`; NK-7 and dual ion use `ion_cannon`.

### Tractor beams: exactly 10

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Q7 tractor projector, hangar ring | 6 | ±70 | -80 | 90 to -110 | around the ventral hangar |
| Q7 tractor projector, bow ventral | 2 | ±30 | -30 | 700 |  |
| Q7 tractor projector, dorsal aft | 2 | ±230 | 55 | -480 |  |

### Engines, systems and hangars

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Destroyer-I main engine | 1 | 0 | 10 | -595 | centre |
| Destroyer-I main engine | 2 | ±170 | 10 | -595 | outer pair |
| Gemon-4 emergency engine | 2 | ±80 | -15 | -595 | inner pair |
| Gemon-4 emergency engine | 2 | ±265 | -5 | -595 | outer pair |
| ISD-72x shield generator dome | 2 | ±45 | 261 | -430 | top of the command tower, radius about 13 m |
| Ventral deflector generator | 1 | 0 | -60 | -520 | ship rear |
| Navigational deflector generator | 1 | 0 | -10 | 820 | under the tip |
| Command bridge | 1 | 0 | 235 | -415 |  |
| Tractor targeting array and sensor mast | 1 | 0 | 262 | -440 |  |
| Forward sensor arrays | 1 | 0 | 5 | 940 |  |
| Main solar ionisation reactor | 1 | 0 | -115 | -260 | ventral bulb, radius about 60 m |
| Backup engine reactor | 1 | 0 | -20 | -500 |  |
| Weapons reactor | 1 | 0 | 20 | -120 |  |
| Bow auxiliary reactor | 1 | 0 | 0 | 620 |  |
| Hyperdrive | 1 | 0 | 0 | -520 |  |
| TIE hangar (72 craft) | 1 | 0 | -65 | -20 | ventral opening |
| Attack and shuttle hangar | 1 | 0 | -62 | 170 | opening takes a CR90 |
| Forward shuttle bay | 1 | 0 | -30 | 600 |  |

## Shape recipe

- Hull: two shallow faceted pyramids joined at a horizontal side trench. Plan view is a triangle from the bow at fwd +1000 to a stern 985 m wide at fwd −600. Dorsal ridge rises to about 100 m at the stern; the ventral keel to about 80 m plus the reactor bulb.
- Superstructure: three or four stepped terraces on the aft third of the dorsal face, each a narrower extruded plate.
- Tower: a neck rising to a wide flat T-shaped head with the bridge windows, two geodesic domes and a mast. The top is up +275.
- Stern: a flat plate carrying three very large nozzles and four smaller ones.
- Trench: a recessed band around the edge with dense seeded greebles, docking vestibules and small lights.
- Scale cues matter most: thousands of window points, panel plates in three size bands, turrets visibly tiny against the hull.
- Sections for break-up: bow, forward mid, aft mid, engine block, superstructure, tower.

## Combat character

A fortress that wins face to face and dies to what gets behind it.
- Ventral guns cannot fire upwards and dorsal guns cannot fire down; only centre and flank turrets concentrate broadside.
- Weak against fighters: the XX-9 batteries can shoot at them but rarely hit, so its TIE wing does that job. The source also mentions aft point-defence lasers without giving a number, so they are not modelled yet and are not part of the 135.
- Weak points: shield domes (lose a dome, lose facing strength), the reactor bulb (chain failure, about seven minutes to loss in the source), bridge, engines.
- Blind spot: the aft quarter. Gun arcs stop at azimuth 150° and resume at 210°.

## Build steps

1. M2: grey hull at true size, 135 instanced turret placeholders from this table, sun and shadows.
2. M4: ship file, arcs, fire control groups on a cut-down test version.
3. M5: full recipe, greebles, hangar openings, reactor, domes, section break-up.
4. M6: captain AI keeps the aft quarter covered; squadrons launch from the hangar.
5. M10: final materials, window lights, engine effects.

## Open questions

- Source lists differ on battery counts and types. This page follows the Archivum infobox.
- Do the side turbolaser batteries sit on the trench or on the dorsal face? Check reference views before final art.

## Sources

- [Archivum: Imperial I-class Star Destroyer](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer)
