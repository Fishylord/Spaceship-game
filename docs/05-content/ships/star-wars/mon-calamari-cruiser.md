---
title: Mon Calamari star cruiser
area: 05-content/ships
milestones: [M2, M5, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 02-simulation/weapons/turrets/aiming-and-arcs.md]
status: draft
---

# Mon Calamari star cruiser

## Summary

A 1,400 m cruiser of the late Alliance with the smooth, grown look of its builders: no edges, many bulges, guns in streamlined pods. It has 116 turrets, nine engines and stronger shields but a softer hull than a Star Destroyer. The design follows the kind of ship shown on the page the user named, modelled from nothing in our own recipe.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Role | Between the MC80 and MC90 cruisers and the smaller MC40 and MC60, late Alliance to early New Republic | [Fractalsponge](https://fractalsponge.net/mon-calamari/) | high for that design |
| Length | about 1,400 m | readers' comments there; the page gives no figure | medium |
| Firepower | about two thirds of an Imperial II Star Destroyer, about 30 heavy turbolasers, similar shields | the artist, in the comments | high for that design |
| Fighters | about three squadrons | same | medium |
| Bridge | hidden among the bulges | same | high |
| MC80 for comparison | 1,200 m, 48 turbolasers, 20 ion cannons, 6 tractor beams | [Archivum: Home One type](https://starwars.archivum.wiki/article/Home_One) | medium |
| Mass | 24 million t | — | estimate, by volume against the Star Destroyer |

## Layout

Origin is 680 m ahead of the stern end of the nozzles. Overall 1,400 × 575 × 314 m with all pods and turrets.

### Guns: 116 turrets

| Part | Count | Weapon | Note |
| --- | --- | --- | --- |
| Twin heavy turbolaser | 16 | `mc_turbolaser_heavy` | 32 barrels, on the largest pods |
| Heavy ion cannon | 8 | `ion_heavy` | |
| Twin turbolaser | 22 | `mc_turbolaser_medium` | |
| Twin ion cannon | 18 | `ion_battery` | |
| Twin light turbolaser | 24 | `turbolaser_light` | against corvettes and fighters |
| Quad point-defence laser | 28 | `quad_laser` | against fighters, 3 km |

Every turret stands on the low front of a pod; the hump behind it blocks shots straight aft at low angles. On average a turret fires level over 230 of 360 degrees, so there is no blind side, but fewer guns reach any one target than on a wedge. Turbolasers are red.

### Engines

One nozzle of 45 m radius in the centre, two of 34 m beside it, two of 23 m outside, and four trim engines of about 9 m between them, all in one row. Their glow is blue-white (`"glow": "#8fd0ff"`). Because the row is wide and flat, the ship turns left and right better than up and down.

## Zones

As many zones per length as the Star Destroyer has, so that it breaks into pieces of the same feel. The blocks follow the shape: bulges are zones of their own and can be shot off.

<!-- zones:start -->
42 zones and 116 joints. Generated from [layout.json](../../../../data/ships/mc_cruiser/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `bow_tip` | 1 | -84 to 84 | -88 to 28 | 585 to 720 | 20,000 | Forward sensors, navigation deflector |
| `bow_upper` | 1 | -106 to 106 | -12 to 60 | 420 to 585 | 19,000 | Medium turbolasers, sensors |
| `bow_lower` | 1 | -106 to 106 | -88 to -12 | 420 to 585 | 20,000 | Torpedo rooms, tractor beams |
| `fore_core_upper` | 1 | -52 to 52 | -4 to 72 | 215 to 420 | 16,000 | Crew quarters, some of them flooded |
| `fore_core_lower` | 1 | -52 to 52 | -88 to -4 | 215 to 420 | 16,000 | Stores, fighter lifts |
| `fore_flank` | 2 | ±52 to ±118 | -84 to 72 | 215 to 420 | 18,000 | Heavy turbolasers, ion cannons |
| `waist_core_upper` | 1 | -55 to 55 | 0 to 80 | 30 to 215 | 16,000 | Hospital, crew quarters |
| `waist_core_lower` | 1 | -55 to 55 | -96 to 0 | 30 to 215 | 17,000 | Main hangar, three squadrons |
| `waist_flank` | 2 | ±55 to ±136 | -84 to 80 | 30 to 215 | 19,000 | Side bulges: life support, water tanks |
| `mid_core_upper` | 1 | -68 to 68 | 0 to 88 | -160 to 30 | 18,000 | Fire control, power lines |
| `mid_core_lower` | 1 | -68 to 68 | -88 to 0 | -160 to 30 | 18,000 | Workshops, magazines |
| `mid_flank` | 2 | ±68 to ±210 | -84 to 88 | -160 to 30 | 28,000 | Heavy turbolasers, side sensors |
| `aft_core_upper` | 1 | -90 to 90 | 0 to 92 | -380 to -160 | 29,000 | Second reactor |
| `aft_core_lower` | 1 | -90 to 90 | -86 to 0 | -380 to -160 | 28,000 | Main reactor feeds |
| `aft_flank_upper` | 2 | ±90 to ±190 | 0 to 92 | -380 to -160 | 17,000 | Heavy batteries |
| `aft_flank_lower` | 2 | ±90 to ±190 | -80 to 0 | -380 to -160 | 16,000 | Ion cannons, capacitors |
| `wing` | 2 | ±190 to ±284 | -46 to 46 | -420 to -160 | 18,000 | Fuel, outer batteries |
| `stern_core_upper` | 1 | -90 to 90 | 0 to 90 | -560 to -380 | 25,000 | Hyperdrive |
| `stern_core_lower` | 1 | -90 to 90 | -76 to 0 | -560 to -380 | 23,000 | Stern shield projector, engine feeds |
| `stern_flank` | 2 | ±90 to ±190 | -70 to 84 | -560 to -380 | 20,000 | Inner engine mounts |
| `stern_wing` | 2 | ±190 to ±284 | -46 to 46 | -560 to -420 | 14,000 | Outer engine mounts |
| `engine_core` | 1 | -76 to 76 | -72 to 84 | -682 to -560 | 23,000 | Centre main engine |
| `engine_inner` | 2 | ±76 to ±165 | -66 to 76 | -682 to -560 | 15,000 | Main engine, two small engines |
| `engine_outer` | 2 | ±165 to ±284 | -44 to 44 | -682 to -560 | 14,000 | Outer engine |
| `fore_blister` | 2 | ±2 to ±90 | 72 to 90 | 215 to 500 | 9,800 | Shield projector, gunnery |
| `dorsal_fore` | 1 | -90 to 90 | 92 to 134 | -180 to 60 | 15,000 | Officers' quarters, command rooms |
| `dorsal_aft` | 1 | -90 to 90 | 92 to 134 | -440 to -180 | 15,000 | Shield projector, sensors |
| `bridge` | 1 | -18 to 40 | 134 to 156 | -112 to 0 | 7,700 | Command bridge |
| `chin` | 1 | -64 to 64 | -116 to -88 | 230 to 460 | 11,000 | Shield projector, forward sensors |
| `belly_fore` | 1 | -94 to 94 | -152 to -96 | -160 to 60 | 19,000 | Landing craft, cargo |
| `belly_aft` | 1 | -94 to 94 | -152 to -86 | -420 to -160 | 29,000 | Main reactor |
<!-- zones:end -->

## Shape recipe

[model.py](../../../../data/ships/mc_cruiser/model.py) with `tools/blender/smooth.py`.

- **Bodies.** Fourteen long bodies with oval sections run into each other: the hull with a drooping bow, a flat body that widens to the stern like a ray's fins, two long bulges side by side on the foredeck, a great one on the back with two smaller at its sides, one on each flank, one under the chin, one under the belly, and a small one on top with the bridge windows.
- **Cladding.** Each body is covered with curved plates of uneven size, longer than wide, thin seams, some with a second plate on top. Plates inside another body are left out. The colour drifts between blue-grey, pale grey and brown, with streaks that run aft.
- **Pods.** One under each turret and 22 without guns, a different set on each side, because no ship of this kind is quite symmetrical. Ten long fairings run out over the stern above and below the engines.
- **Small forms.** 1,500 smooth ovals, all lying fore and aft; 46 sunken bays full of machinery; rows of small white windows along the flanks and bulges.
- **Hangar.** An opening between chin and belly, lit blue-white from inside.
- **Turrets** (`shell` in `tools/blender/turrets.py`). An egg-shaped house, blunt in front, with rounded cheeks and a deep slit for the barrels.

`$env:SSG_DRAFT = 1` leaves out the sky-openness step while the shape is being worked on.

## Combat character

- Shields 380,000 against the Star Destroyer's 300,000, and faster to recover. Hull 460,000 against 550,000, armour 380 mm against 500.
- Four shield projectors spread over the ship, so losing one costs little.
- Many small guns: far better against fighters than a Star Destroyer.
- Weak points: the belly bulge with the main reactor, and the open hangar in front of it.

![starboard bow](../../../images/mon-calamari-cruiser/2026-12-22%20starboard%20bow.png)

*2026-12-22: from the starboard bow.*

![belly](../../../images/mon-calamari-cruiser/2026-12-22%20belly%20and%20hangar.png)

*2026-12-22: the hangar between the two bulges of the belly.*

## Build steps

1. [x] M2: Hull, blisters, pods, turrets, engines, zones, flight and weapons.
2. M5: Hangar one can fly into, tractor beams, torpedoes.
3. M10: Final materials and window lights.

## Open questions

- Fighters do not launch from it yet, as from no other ship.

## Sources

- [Fractalsponge: Mon Calamari](https://fractalsponge.net/mon-calamari/), named by the user: twelve pictures looked at for proportions and character, and the comments read. Nothing was downloaded or copied.
- [Archivum: Home One](https://starwars.archivum.wiki/article/Home_One): figures of the MC80.
