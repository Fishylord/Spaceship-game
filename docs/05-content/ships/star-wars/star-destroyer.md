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
| XX-9 heavy turbolaser battery, dorsal edge | 40 | ±104 to ±424 | 19 to 23 | 600 to -374 | inboard of the side trench |
| XX-9 heavy turbolaser battery, ventral edge | 20 | ±160 to ±410 | -22 to -26 | 400 to -370 | |
| NK-7 ion cannon, dorsal line | 30 | ±100 to ±344 | 26 to 43 | 520 to -430 | second row inboard |
| NK-7 ion cannon, ventral line | 30 | ±106 to ±330 | -30 to -47 | 450 to -430 | |
| Dual heavy turbolaser turret | 6 | ±240 | 44 to 53 | -106 to -238 | in stepped wells beside the superstructure, three to a side |
| Dual heavy ion turret | 2 | ±240 | 58 | -304 | behind the turbolasers, last in each row |
| Quad heavy turbolaser | 2 | ±70 | 57 | 200 | dorsal, ahead of the superstructure |
| Triple medium turbolaser | 3 | 0 | 60 to 45 | 318 to 560 | dorsal centreline |
| Medium turbolaser | 2 | 0 | -44 to -37 | 555 to 640 | ventral centreline |

60 + 60 + 6 + 2 + 2 + 3 + 2 = 135. Weapon ids: XX-9 uses `turbolaser_battery`, dual heavy `turbolaser_heavy`, quad `turbolaser_quad`, triple and medium `turbolaser_medium`, NK-7 `ion_battery`, dual ion `ion_heavy`.

### Tractor beams: exactly 10

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Q7 tractor projector, hangar ring | 6 | ±100 | -60 | 340 to 165 | around the ventral hangar |
| Q7 tractor projector, bow ventral | 2 | ±30 | -30 | 700 |  |
| Q7 tractor projector, dorsal aft | 2 | ±230 | 55 | -480 |  |

### Engines, systems and hangars

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Destroyer-I main engine | 1 | 0 | 0 | -596 | centre |
| Destroyer-I main engine | 2 | ±221 | 0 | -545 | outer pair |
| Gemon-4 emergency engine | 2 | ±112 | 47 | -540 | upper pair, between the main engines |
| Gemon-4 emergency engine | 2 | ±112 | -47 | -540 | lower pair |
| ISD-72x shield generator dome | 2 | ±102 | 312 | -331 | on the head of the command tower, radius about 16 m |
| Ventral deflector generator | 1 | 0 | -60 | -520 | ship rear |
| Navigational deflector generator | 1 | 0 | -10 | 820 | under the tip |
| Command bridge | 1 | 0 | 268 | -304 | front of the head |
| Tractor targeting array and scanner | 1 | 0 | 318 | -340 | between the domes |
| Forward sensor arrays | 1 | 0 | 5 | 940 |  |
| Main solar ionisation reactor | 1 | 0 | -110 | -170 | ventral bulb, 150 m wide, 37 m below the hull |
| Backup engine reactor | 1 | 0 | -20 | -500 |  |
| Weapons reactor | 1 | 0 | 20 | -120 |  |
| Bow auxiliary reactor | 1 | 0 | 0 | 620 |  |
| Hyperdrive | 1 | 0 | 0 | -520 |  |
| TIE hangar (72 craft) | 1 | 0 | -60 | 252 | main ventral opening, fwd 165 to 340 |
| Attack and shuttle hangar | 1 | 0 | -50 | 442 | forward ventral opening, fwd 373 to 511 |
| Forward shuttle bay | 1 | 0 | -30 | 600 |  |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
42 zones and 114 joints. Generated from [layout.json](../../../../data/ships/isd_imperial_1/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `bow_tip` | 1 | -84 to 84 | -32 to 32 | 760 to 1000 | 17,000 | Forward sensors, navigation deflector |
| `bow_upper` | 1 | -178 to 178 | 0 to 52 | 490 to 760 | 23,000 | Auxiliary reactor, first batteries, medium turbolaser |
| `bow_lower` | 1 | -178 to 178 | -52 to 0 | 490 to 760 | 23,000 | Shuttle bay, medium turbolasers, bow tractor beams |
| `fore_core_upper` | 1 | -90 to 90 | 0 to 72 | 200 to 490 | 20,000 | Triple turbolasers |
| `fore_core_lower` | 1 | -90 to 90 | -72 to 0 | 200 to 490 | 20,000 | TIE hangar, forward shuttle bay |
| `fore_flank_upper` | 2 | ±90 to ±280 | 0 to 72 | 200 to 490 | 21,000 | Turbolaser batteries, ion cannons |
| `fore_flank_lower` | 2 | ±90 to ±280 | -72 to 0 | 200 to 490 | 21,000 | Turbolaser batteries, ion cannons |
| `mid_core_upper` | 1 | -120 to 120 | 0 to 92 | -90 to 200 | 27,000 | Quad turbolasers |
| `mid_core_lower` | 1 | -120 to 120 | -92 to 0 | -90 to 200 | 27,000 | TIE racks, attack hangar, tractor beams |
| `mid_flank_upper` | 2 | ±120 to ±380 | 0 to 92 | -90 to 200 | 28,000 | Batteries, heavy ion turret |
| `mid_flank_lower` | 2 | ±120 to ±380 | -92 to 0 | -90 to 200 | 28,000 | Batteries, ion cannons |
| `aft_core_upper` | 1 | -150 to 150 | 0 to 92 | -390 to -90 | 38,000 | Weapons reactor |
| `aft_core_lower` | 1 | -150 to 150 | -92 to 0 | -390 to -90 | 38,000 | Main reactor feeds, rear hangar tractor |
| `aft_inner_upper` | 2 | ±150 to ±310 | 0 to 92 | -390 to -90 | 22,000 | Three heavy turbolaser turrets, ion cannons |
| `aft_inner_lower` | 2 | ±150 to ±310 | -92 to 0 | -390 to -90 | 22,000 | Ion cannons |
| `aft_outer_upper` | 2 | ±310 to ±492.5 | 0 to 60 | -480 to -90 | 21,000 | Turbolaser batteries |
| `aft_outer_lower` | 2 | ±310 to ±492.5 | -60 to 0 | -480 to -90 | 21,000 | Turbolaser batteries |
| `stern_core_upper` | 1 | -140 to 140 | 0 to 92 | -600 to -390 | 29,000 | Centre main engine, two emergency engines, hyperdrive |
| `stern_core_lower` | 1 | -140 to 140 | -127 to 0 | -600 to -390 | 35,000 | Two emergency engines, backup reactor, rear shield generator |
| `stern_inner_upper` | 2 | ±140 to ±310 | 0 to 92 | -560 to -390 | 17,000 | One main engine, ion cannons, tractor beam |
| `stern_inner_lower` | 2 | ±140 to ±310 | -92 to 0 | -560 to -390 | 17,000 | Outer engine mounts, ion cannons |
| `reactor_bulb` | 1 | -88 to 88 | -135 to -92 | -258 to -82 | 21,000 | Main reactor |
| `terrace_front` | 1 | -120 to 120 | 92 to 128 | 26 to 232 | 15,000 | Lower forward deck, gallery |
| `terrace_side` | 2 | ±168 to ±228 | 92 to 118 | -492 to 26 | 13,000 | Crew quarters, turret control |
| `terrace_fwd` | 1 | -168 to 168 | 92 to 152 | -250 to 26 | 25,000 | Troop decks, workshops |
| `terrace_aft` | 1 | -168 to 168 | 92 to 152 | -536 to -250 | 25,000 | Crew, workshops, supplies |
| `terrace_top` | 1 | -125 to 125 | 152 to 212 | -476 to -4 | 28,000 | Officers' decks, power for the tower |
| `tower_neck` | 1 | -38 to 38 | 212 to 240 | -600 to -346 | 9,700 | Lifts and power lines to the bridge |
| `bridge` | 1 | -50 to 50 | 240 to 330 | -436 to -298 | 11,000 | Command bridge, scanner |
| `dome` | 2 | ±50 to ±136 | 240 to 328 | -434 to -298 | 11,000 | One shield generator dome |
<!-- zones:end -->

## Shape recipe

[model.py](../../../../data/ships/isd_imperial_1/model.py), 2.5 million triangles. Proportions were measured off pictures of the film model and of careful fan models, listed under Sources; nothing was copied from them.

- Hull: two shallow pyramids, 12 m thick at the edge, that meet over a recessed trench. The stern is swept forwards towards the corners. The slanted edge carries four rows of long plates, the decks have large thin plates cut to follow the edges of the hull.
- Superstructure: eight sloping roofs in tiers, each with overhanging edges over a wall of broken ledges, ribs, tanks and short rows of lights. A gallery runs along the ridge in front, and a block with five deep slots stands in the prow of the second tier.
- Tower: a fin with a ribbed, ladder-like back, and a six-sided head whose front is a frame around layers of machinery. The bridge is a block in its middle with one dark band of windows. Two geodesic domes stand on rings of struts with a scanner between them.
- Roof and deck details are things, not scattered boxes: sunken bays with machinery and beams, bundles of pipes that bend and end in junction boxes, plates with cut corners and bolts, round hatches, and a few groups of small gear (`fittings` in `tools/blender/kit.py`).
- Stern: three nozzles of 58 m radius and four of 27 m, on a wall of machinery under the overhanging plates.
- Belly: two hangars with lit walls, and the reactor bulb: a dome of eight petals with a cap, in a raised collar.
- Turrets (`tools/blender/turrets.py`): the great ones are flat, eight-sided houses with two heavy barrels and ribbed sleeves, sunk in round wells beside the superstructure; the ion pair carries balls with wide, short muzzles; the quads and triples stand on low drums; the small batteries are narrow houses with thin barrels. Barrels tilt apart from the house.
- Every one of the 135 turrets is a part of its own with its own health. See [turret damage](../../../02-simulation/defence-damage/ship-structure.md).

## Combat character

A fortress that wins face to face and dies to what gets behind it.
- Ventral guns cannot fire upwards and dorsal guns cannot fire down; only centre and flank turrets concentrate broadside.
- Weak against fighters: the XX-9 batteries can shoot at them but rarely hit, so its TIE wing does that job. The source also mentions aft point-defence lasers without giving a number, so they are not modelled yet and are not part of the 135.
- Weak points: shield domes (lose a dome, lose facing strength), the reactor bulb (chain failure, about seven minutes to loss in the source), bridge, engines.
- Blind spot: the aft quarter. Gun arcs stop at azimuth 150° and resume at 210°.

![the terraces, tower and turrets](../../../images/star-destroyer/2026-12-22%20terraces.png)

*2026-12-22: the rebuilt terraces, with one turret shot out.*

![turrets](../../../images/star-destroyer/2026-12-22%20turrets%20tracking.png)

*2026-12-22: the starboard batteries follow a cruiser; ion bolts leave at the upper left.*

![components](../../../images/star-destroyer/2026-12-22%20components.png)

*2026-12-22: the same model in the ship viewer, coloured by component.*

## Build steps

1. [x] M2: grey hull at true size, 135 instanced turret placeholders from this table, sun and shadows.
2. [~] M4: ship file, arcs, fire control groups on a cut-down test version. The guns aim, fire and stay clear of the hull since M2; groups are missing.
3. M5: full recipe, greebles, hangar openings, reactor, domes, section break-up.
4. M6: captain AI keeps the aft quarter covered. TIEs launch from the hangar since M3; orders to squadrons are missing.
5. M10: final materials, window lights, engine effects.

## Open questions

- Source lists differ on battery counts and types. This page follows the Archivum infobox.
- Where exactly the 120 small batteries sit is a guess: pictures show hardly any of them.

## Sources

- [Archivum: Imperial I-class Star Destroyer](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer)
- [Star Wars Technical Commentaries: towers](https://www.theforce.net/swtc/towers.html): shape of the tower, the domes and the scanner. Looked at only.
- [Star Wars Technical Commentaries: Star Destroyers](https://www.theforce.net/swtc/isd.html): the order and shape of the heavy turrets, the reactor dome. Looked at only.
- [Fractalsponge: Imperator class](https://fractalsponge.net/imperator-class-star-destroyer/): drawings from all sides, used for proportions. Looked at only.
