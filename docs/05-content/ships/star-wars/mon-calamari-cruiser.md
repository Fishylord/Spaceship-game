---
title: Mon Calamari star cruiser
area: 05-content/ships
milestones: [M2, M3, M6, M10]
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

The blocks follow the shape: bulges are zones of their own and can be shot off. The bow has 23 of the 62 blocks since 2026-12-23. Before, seven large ones made it up, and it came off in one part; now it crumbles in blocks of 60 to 100 m.

<!-- zones:start -->
62 zones and 173 joints. Generated from [layout.json](../../../../data/ships/mc_cruiser/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `nose` | 1 | -84 to 84 | -88 to 28 | 655 to 720 | 40,000 | Navigation deflector, forward sensors |
| `cheek_upper` | 2 | ±0 to ±106 | -30 to 28 | 585 to 655 | 22,000 | Sensor rooms, forward gunnery |
| `cheek_lower` | 2 | ±0 to ±106 | -88 to -30 | 585 to 655 | 22,000 | Tractor beams, docking gear |
| `bow_upper` | 2 | ±0 to ±106 | -12 to 60 | 500 to 585 | 21,000 | Medium turbolasers |
| `bow_lower` | 2 | ±0 to ±106 | -88 to -12 | 500 to 585 | 21,000 | Torpedo rooms |
| `neck_upper` | 2 | ±0 to ±106 | -12 to 60 | 420 to 500 | 18,000 | Power lines to the bow, repair crews |
| `neck_lower` | 2 | ±0 to ±106 | -88 to -12 | 420 to 500 | 18,000 | Torpedo store, pumps |
| `fore_core_upper` | 1 | -52 to 52 | -4 to 72 | 215 to 420 | 28,000 | Crew quarters, some of them flooded |
| `fore_core_lower` | 1 | -52 to 52 | -88 to -4 | 215 to 420 | 27,000 | Stores, fighter lifts |
| `shoulder_upper` | 2 | ±52 to ±118 | -4 to 72 | 318 to 420 | 6,400 | Heavy turbolasers |
| `shoulder_lower` | 2 | ±52 to ±118 | -84 to -4 | 318 to 420 | 6,500 | Ion cannons, capacitors |
| `fore_flank_upper` | 2 | ±52 to ±118 | -4 to 72 | 215 to 318 | 6,400 | Heavy turbolasers |
| `fore_flank_lower` | 2 | ±52 to ±118 | -84 to -4 | 215 to 318 | 6,500 | Ion cannons, coolant |
| `waist_core_upper` | 1 | -55 to 55 | 0 to 80 | 30 to 215 | 28,000 | Hospital, crew quarters |
| `waist_core_lower` | 1 | -55 to 55 | -96 to 0 | 30 to 215 | 27,000 | Main hangar, three squadrons |
| `waist_flank_upper` | 2 | ±55 to ±136 | 0 to 80 | 30 to 215 | 11,000 | Side bulges: life support |
| `waist_flank_lower` | 2 | ±55 to ±136 | -84 to 0 | 30 to 215 | 11,000 | Side bulges: water tanks |
| `mid_core_upper` | 1 | -68 to 68 | 0 to 88 | -160 to 30 | 30,000 | Fire control, power lines |
| `mid_core_lower` | 1 | -68 to 68 | -88 to 0 | -160 to 30 | 28,000 | Workshops, magazines |
| `mid_flank_upper` | 2 | ±68 to ±210 | 0 to 88 | -160 to 30 | 15,000 | Heavy turbolasers |
| `mid_flank_lower` | 2 | ±68 to ±210 | -84 to 0 | -160 to 30 | 15,000 | Side sensors, stores |
| `aft_core_upper` | 1 | -90 to 90 | 0 to 92 | -380 to -160 | 34,000 | Second reactor |
| `aft_core_lower` | 1 | -90 to 90 | -86 to 0 | -380 to -160 | 32,000 | Main reactor feeds |
| `aft_flank_upper` | 2 | ±90 to ±190 | 0 to 92 | -380 to -160 | 14,000 | Heavy batteries |
| `aft_flank_lower` | 2 | ±90 to ±190 | -80 to 0 | -380 to -160 | 13,000 | Ion cannons, capacitors |
| `wing` | 2 | ±190 to ±284 | -46 to 46 | -420 to -160 | 15,000 | Fuel, outer batteries |
| `stern_core_upper` | 1 | -90 to 90 | 0 to 90 | -560 to -380 | 21,000 | Hyperdrive |
| `stern_core_lower` | 1 | -90 to 90 | -76 to 0 | -560 to -380 | 19,000 | Stern shield projector, engine feeds |
| `stern_flank` | 2 | ±90 to ±190 | -70 to 84 | -560 to -380 | 17,000 | Inner engine mounts |
| `stern_wing` | 2 | ±190 to ±284 | -46 to 46 | -560 to -420 | 11,000 | Outer engine mounts |
| `engine_core` | 1 | -76 to 76 | -72 to 84 | -682 to -560 | 19,000 | Centre main engine |
| `engine_inner` | 2 | ±76 to ±165 | -66 to 76 | -682 to -560 | 12,000 | Main engine, two small engines |
| `engine_outer` | 2 | ±165 to ±284 | -44 to 44 | -682 to -560 | 11,000 | Outer engine |
| `fore_blister` | 2 | ±2 to ±90 | 72 to 90 | 215 to 500 | 7,000 | Shield projector, gunnery |
| `dorsal_fore` | 1 | -90 to 90 | 92 to 134 | -180 to 60 | 32,000 | Officers' quarters, command rooms |
| `dorsal_aft` | 1 | -90 to 90 | 92 to 134 | -440 to -180 | 28,000 | Shield projector, sensors |
| `bridge` | 1 | -18 to 40 | 134 to 156 | -112 to 0 | 24,000 | Command bridge |
| `chin` | 1 | -64 to 64 | -116 to -88 | 230 to 460 | 26,000 | Shield projector, forward sensors |
| `belly_fore` | 1 | -94 to 94 | -152 to -96 | -160 to 60 | 24,000 | Landing craft, cargo |
| `belly_aft` | 1 | -94 to 94 | -152 to -86 | -420 to -160 | 32,000 | Main reactor |
<!-- zones:end -->

![sections](../../../images/mon-calamari-cruiser/2026-12-23%20sections.png)

*2026-12-23: the 62 zones in the ship viewer.*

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

- Shields of 330,000 a side against the Star Destroyer's 300,000, faster to recover, and in **three layers** that heal apart ([layers](../../../02-simulation/defence-damage/shields/shield-net.md#layers)). Each layer is weaker than a Star Destroyer's single one: 2 a square metre against 2.5. Hull 660,000 against 940,000, armour 340 mm against 500.
- Its guns stand on its sides, so its captain likes to lie across the line to the foe and shows the other side when one is beaten.
- Against a Star Destroyer it lost all eight duels, with guns alone after about eight and a half minutes, with fighters after about seven.
- **Hard core, soft edge.** Front, spine, bridge and belly hold two to five times what they did before 2026-12-24; flanks, wings and engines stayed as they were.
- Four shield projectors spread over the ship, so losing one costs little.
- Many small guns: far better against fighters than a Star Destroyer.
- Weak points: the belly bulge with the main reactor, and the open hangar in front of it.

![starboard bow](../../../images/mon-calamari-cruiser/2026-12-22%20starboard%20bow.png)

*2026-12-22: from the starboard bow.*

![belly](../../../images/mon-calamari-cruiser/2026-12-22%20belly%20and%20hangar.png)

*2026-12-22: the hangar between the two bulges of the belly.*

## Build steps

1. [x] M2: Hull, blisters, pods, turrets, engines, zones, flight and weapons.
2. [x] M3: Hangar with 36 X-wings and a tractor beam, four torpedo tubes in the bow.
3. M6: Craft that can be seen standing in the hangar.
4. M10: Final materials and window lights.

## Open questions

- How many torpedo tubes and which craft it carried is not known for this design; four tubes and three squadrons are estimates.

## Sources

- [Fractalsponge: Mon Calamari](https://fractalsponge.net/mon-calamari/), named by the user: twelve pictures looked at for proportions and character, and the comments read. Nothing was downloaded or copied.
- [Archivum: Home One](https://starwars.archivum.wiki/article/Home_One): figures of the MC80.
