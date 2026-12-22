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

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
42 zones and 105 joints. Generated from [layout.json](../../../../data/ships/isd_imperial_1/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `bow_tip` | 1 | -74 to 74 | -80 to 110 | 760 to 1000 | 27,000 | Forward sensors, navigation deflector |
| `bow_upper` | 1 | -157 to 157 | 0 to 110 | 490 to 760 | 33,000 | Auxiliary reactor, first batteries, medium turbolaser |
| `bow_lower` | 1 | -157 to 157 | -80 to 0 | 490 to 760 | 27,000 | Shuttle bay, medium turbolasers, bow tractor beams |
| `fore_core_upper` | 1 | -80 to 80 | 0 to 110 | 200 to 490 | 23,000 | Triple turbolasers |
| `fore_core_lower` | 1 | -80 to 80 | -80 to 0 | 200 to 490 | 19,000 | Stores |
| `fore_flank_upper` | 2 | ±80 to ±246 | 0 to 110 | 200 to 490 | 23,000 | Turbolaser batteries, ion cannons |
| `fore_flank_lower` | 2 | ±80 to ±246 | -80 to 0 | 200 to 490 | 20,000 | Turbolaser batteries, ion cannons |
| `mid_core_upper` | 1 | -110 to 110 | 0 to 110 | -90 to 200 | 27,000 | Quad turbolasers |
| `mid_core_lower` | 1 | -110 to 110 | -80 to 0 | -90 to 200 | 23,000 | TIE hangar, attack hangar, tractor beams |
| `mid_flank_upper` | 2 | ±110 to ±336 | 0 to 110 | -90 to 200 | 28,000 | Batteries, heavy ion turret |
| `mid_flank_lower` | 2 | ±110 to ±336 | -80 to 0 | -90 to 200 | 23,000 | Batteries, ion cannons |
| `aft_core_upper` | 1 | -140 to 140 | 0 to 110 | -390 to -90 | 39,000 | Weapons reactor |
| `aft_core_lower` | 1 | -140 to 140 | -80 to 0 | -390 to -90 | 32,000 | Main reactor feeds, rear hangar tractor |
| `aft_inner_upper` | 2 | ±140 to ±290 | 0 to 110 | -390 to -90 | 22,000 | Ion cannons |
| `aft_inner_lower` | 2 | ±140 to ±290 | -80 to 0 | -390 to -90 | 19,000 | Ion cannons |
| `aft_outer_upper` | 2 | ±290 to ±428 | 0 to 110 | -390 to -90 | 21,000 | Turbolaser batteries |
| `aft_outer_lower` | 2 | ±290 to ±428 | -80 to 0 | -390 to -90 | 19,000 | Turbolaser batteries |
| `stern_core_upper` | 1 | -130 to 130 | 0 to 110 | -600 to -390 | 30,000 | Centre main engine, hyperdrive |
| `stern_core_lower` | 1 | -130 to 130 | -80 to 0 | -600 to -390 | 25,000 | Two emergency engines, backup reactor, rear shield generator |
| `stern_inner_upper` | 2 | ±130 to ±310 | 0 to 110 | -600 to -390 | 20,000 | One main engine, ion cannons, tractor beam |
| `stern_inner_lower` | 2 | ±130 to ±310 | -80 to 0 | -600 to -390 | 18,000 | One emergency engine, ion cannons |
| `stern_outer_upper` | 2 | ±310 to ±492.5 | 0 to 110 | -600 to -390 | 21,000 | Turbolaser batteries |
| `stern_outer_lower` | 2 | ±310 to ±492.5 | -80 to 0 | -600 to -390 | 18,000 | Turbolaser batteries |
| `reactor_bulb` | 1 | -70 to 70 | -180 to -80 | -330 to -190 | 23,000 | Main reactor |
| `terrace_fwd` | 1 | -160 to 160 | 110 to 190 | -390 to -90 | 29,000 | Six heavy turbolaser turrets |
| `terrace_aft` | 1 | -160 to 160 | 110 to 190 | -560 to -390 | 21,000 | Crew, workshops |
| `tower_neck` | 1 | -60 to 60 | 190 to 225 | -500 to -390 | 9,500 | Lifts and power lines to the bridge |
| `bridge` | 1 | -30 to 30 | 225 to 275 | -470 to -390 | 9,100 | Command bridge, sensor mast |
| `dome` | 2 | ±30 to ±110 | 225 to 275 | -470 to -390 | 9,200 | One shield generator dome |
<!-- zones:end -->

## Shape recipe

- Hull: two shallow faceted pyramids joined at a horizontal side trench. Plan view is a triangle from the bow at fwd +1000 to a stern 985 m wide at fwd −600. Dorsal ridge rises to about 100 m at the stern; the ventral keel to about 80 m plus the reactor bulb.
- Superstructure: three or four stepped terraces on the aft third of the dorsal face, each a narrower extruded plate.
- Tower: a neck rising to a wide flat T-shaped head with the bridge windows, two geodesic domes and a mast. The top is up +275.
- Stern: a flat plate carrying three very large nozzles and four smaller ones.
- Trench: a recessed band around the edge with dense seeded greebles, docking vestibules and small lights.
- Scale cues matter most: thousands of window points, panel plates in three size bands, turrets visibly tiny against the hull.
- Break pieces follow the zones above, so a dome, the tower, a flank or the whole bow can come off.

## Combat character

A fortress that wins face to face and dies to what gets behind it.
- Ventral guns cannot fire upwards and dorsal guns cannot fire down; only centre and flank turrets concentrate broadside.
- Weak against fighters: the XX-9 batteries can shoot at them but rarely hit, so its TIE wing does that job. The source also mentions aft point-defence lasers without giving a number, so they are not modelled yet and are not part of the 135.
- Weak points: shield domes (lose a dome, lose facing strength), the reactor bulb (chain failure, about seven minutes to loss in the source), bridge, engines.
- Blind spot: the aft quarter. Gun arcs stop at azimuth 150° and resume at 210°.

![the deck with its moving turrets, from the recipe](../../../images/star-destroyer/2026-12-22%20deck%20and%20turrets.png)

*2026-12-22: the deck with its moving turrets, from the recipe.*

## Build steps

1. [x] M2: grey hull at true size, 135 instanced turret placeholders from this table, sun and shadows.
2. M4: ship file, arcs, fire control groups on a cut-down test version.
3. M5: full recipe, greebles, hangar openings, reactor, domes, section break-up.
4. M6: captain AI keeps the aft quarter covered; squadrons launch from the hangar.
5. M10: final materials, window lights, engine effects.

## Open questions

- Source lists differ on battery counts and types. This page follows the Archivum infobox.
- Do the side turbolaser batteries sit on the trench or on the dorsal face? Check reference views before final art.

## Sources

- [Archivum: Imperial I-class Star Destroyer](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer)
