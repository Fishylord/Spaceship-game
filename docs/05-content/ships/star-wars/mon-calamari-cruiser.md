---
title: Mon Calamari star cruiser
area: 05-content/ships
milestones: [M2, M3, M6, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 02-simulation/weapons/turrets/aiming-and-arcs.md]
status: draft
---

# Mon Calamari star cruiser

## Summary

A 1,400 m cruiser of the late Alliance with the smooth, grown look of its builders: one flowing hull, seven low bulges, guns in the mouths of long pods. It has 100 components, 147 turrets, nine engines, three layers of shields and two flight decks behind gates that open. Its shape was measured on Ansel Hsiao's pictures and modelled in our own recipe.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Role | Between the MC80 and MC90 cruisers and the smaller MC40 and MC60, late Alliance to early New Republic | [Fractalsponge](https://fractalsponge.net/mon-calamari/) | high for that design |
| Length | "a made-up 1.4km ship" | the artist, in the comments | high for that design |
| Firepower | about two thirds of an Imperial II Star Destroyer, about 30 heavy turbolasers, similar shields | same | high for that design |
| Fighters | about three squadrons | same | medium |
| Bridge | hidden among the bulges | same | high |
| MC80 for comparison | 1,200 m, 48 turbolasers, 20 ion cannons, 6 tractor beams | [Archivum: Home One type](https://starwars.archivum.wiki/article/Home_One) | medium |
| Mass | 24 million t | — | estimate |

## Layout

The origin is 680 m ahead of the rim of the centre engine. Overall 1,423 × 522 × 225 m with all pods; the hull with its bulges is 210 m high.

### Guns: 147 turrets

| Part | Count | Weapon | Note |
| --- | --- | --- | --- |
| Twin heavy turbolaser | 21 | `mc_turbolaser_heavy` | ball of 6 m radius in a pod 88 m long |
| Heavy ion cannon | 9 | `ion_heavy` | the same pods, one thick barrel |
| Twin turbolaser | 30 | `mc_turbolaser_medium` | nine pods have a gun at each end |
| Twin ion cannon | 20 | `ion_battery` | |
| Twin light turbolaser | 27 | `turbolaser_light` | against corvettes and fighters |
| Quad point-defence laser | 40 | `quad_laser` | on small domes all over the ship, 3 km |

21 + 9 are the 30 heavy guns of the source. A shell or a hood stands behind most balls, so they fire best forward and to the sides; some pods on the stern look aft. Turbolasers are red.

### Engines

| Part | Count | right_m | up_m | Rim, fwd_m | Radius |
| --- | --- | --- | --- | --- | --- |
| Centre engine | 1 | 0 | 0 | -680 | 54 m |
| Inner engine | 2 | ±99 | 0 | -700 | 33 m |
| Outer engine | 2 | ±165 | 0 | -662 | 22 m |
| Trim engine | 4 | ±63 | ±28 | -679 | 8 m |

Each is a smooth casing with two lips inside its rim, a pale blue bell and a white heart. The row is wide and flat, so the ship turns left and right better than up and down.

### Hangars and doors

| Hangar | Holds | Out at once | Doors |
| --- | --- | --- | --- |
| Starboard flight deck | 18 X-wings | 6 | One gate of 43 by 30 m rises into the hull, 8 s |
| Port flight deck | 18 X-wings | 6 | The same to port |

Both open into one bay in the housing between chin and belly. Its mouth looks aft: a curved lip that runs out into a tongue below the ship. Craft leave to the side, past the edge of the tongue. How doors work is in [hangars](../../../02-simulation/ship-systems/hangars.md#doors). In play, `O` opens and shuts them.

![flight deck](../../../images/mon-calamari-cruiser/2026-12-24%20flight%20deck.png)

*2026-12-24: through the open starboard gate.*

## Zones

Every bulge is a component of its own, and so are engines, bridge, flight decks and gates. Along the ship the hull is cut into sections of about 100 m, each with a core above, a core below and flanks.

<!-- zones:start -->
100 zones and 368 joints. Generated from [layout.json](../../../../data/ships/mc_cruiser/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `nose` | 1 | -33 to 33 | -25 to 27 | 685 to 721 | 75,000 | Navigation deflector, forward sensors |
| `prow` | 1 | -46 to 46 | -38 to 38 | 635 to 685 | 75,000 | Sensor rooms, tractor beams |
| `cheek_upper` | 2 | ±0 to ±61 | 0 to 53 | 580 to 635 | 17,000 | Forward gunnery |
| `cheek_lower` | 2 | ±0 to ±61 | -56 to 0 | 580 to 635 | 17,000 | Torpedo rooms |
| `bow_core_upper` | 1 | -44 to 44 | 0 to 64 | 515 to 580 | 32,000 | Medium turbolasers |
| `bow_core_lower` | 1 | -44 to 44 | -58 to 0 | 515 to 580 | 28,000 | Torpedo store |
| `bow_flank` | 2 | ±44 to ±81 | -58 to 64 | 515 to 580 | 5,000 | Docking ports, pumps |
| `neck_core_upper` | 1 | -50 to 50 | 0 to 62 | 445 to 515 | 38,000 | Power lines to the bow |
| `neck_core_lower` | 1 | -50 to 50 | -58 to 0 | 445 to 515 | 33,000 | Repair crews, pumps |
| `neck_flank` | 2 | ±50 to ±94 | -58 to 62 | 445 to 515 | 5,500 | Escape pods, outer cabins |
| `shoulder_core_upper` | 1 | -54 to 54 | 0 to 62 | 362 to 445 | 38,000 | Gun crews, magazines |
| `shoulder_core_lower` | 1 | -54 to 54 | -58 to 0 | 362 to 445 | 32,000 | Stores, fighter spares |
| `shoulder_flank` | 2 | ±54 to ±105 | -58 to 62 | 362 to 445 | 6,500 | Heavy turbolasers of the flank |
| `fore_core_upper` | 1 | -56 to 56 | 0 to 62 | 275 to 362 | 34,000 | Crew quarters, some of them flooded |
| `fore_core_lower` | 1 | -56 to 56 | -58 to 0 | 275 to 362 | 28,000 | Fighter lifts, workshops |
| `fore_flank` | 2 | ±56 to ±116 | -58 to 62 | 275 to 362 | 7,000 | Ion cannons, coolant |
| `waist_core_upper` | 1 | -58 to 58 | 0 to 62 | 190 to 275 | 27,000 | Hospital, crew quarters |
| `waist_core_lower` | 1 | -58 to 58 | -58 to 0 | 190 to 275 | 23,000 | Pilots' quarters, briefing rooms |
| `waist_flank` | 2 | ±58 to ±112 | -58 to 62 | 190 to 275 | 7,000 | Life support |
| `bay_core_upper` | 1 | -60 to 60 | 0 to 62 | 95 to 190 | 25,000 | Fighter control, crew quarters |
| `bay_core_lower` | 1 | -60 to 60 | -58 to 0 | 95 to 190 | 21,000 | Ceiling of the hangar, fuel lines |
| `bay_flank` | 2 | ±60 to ±112 | -58 to 62 | 95 to 190 | 7,500 | Water tanks |
| `mid_fore_core_upper` | 1 | -62 to 62 | 0 to 62 | 0 to 95 | 25,000 | Fire control, power lines |
| `mid_fore_core_lower` | 1 | -62 to 62 | -58 to 0 | 0 to 95 | 21,000 | Magazines |
| `mid_fore_flank` | 2 | ±62 to ±112 | -58 to 62 | 0 to 95 | 7,500 | Side sensors, stores |
| `mid_aft_core_upper` | 1 | -64 to 64 | 0 to 62 | -100 to 0 | 25,000 | Fire control, computers |
| `mid_aft_core_lower` | 1 | -64 to 64 | -60 to 0 | -100 to 0 | 21,000 | Workshops, magazines |
| `mid_aft_flank` | 2 | ±64 to ±112 | -60 to 62 | -100 to 0 | 7,500 | Capacitors |
| `aft_fore_core_upper` | 1 | -66 to 66 | 0 to 62 | -205 to -100 | 24,000 | Second reactor |
| `aft_fore_core_lower` | 1 | -66 to 66 | -62 to 0 | -205 to -100 | 21,000 | Reactor feeds |
| `aft_fore_flank_upper` | 2 | ±66 to ±130 | 0 to 62 | -205 to -100 | 7,000 | Heavy batteries |
| `aft_fore_flank_lower` | 2 | ±66 to ±130 | -62 to 0 | -205 to -100 | 7,000 | Ion cannons, capacitors |
| `aft_fore_wing` | 2 | ±130 to ±189 | -47 to 48 | -205 to -100 | 6,500 | Fuel, outer batteries |
| `aft_core_upper` | 1 | -68 to 68 | 0 to 62 | -310 to -205 | 19,000 | Second reactor, shield power |
| `aft_core_lower` | 1 | -68 to 68 | -62 to 0 | -310 to -205 | 18,000 | Main reactor feeds |
| `aft_flank_upper` | 2 | ±68 to ±140 | 0 to 62 | -310 to -205 | 7,000 | Medium batteries |
| `aft_flank_lower` | 2 | ±68 to ±140 | -62 to 0 | -310 to -205 | 7,000 | Coolant, pumps |
| `aft_wing` | 2 | ±140 to ±226 | -47 to 48 | -310 to -205 | 6,500 | Fuel tanks |
| `stern_fore_core_upper` | 1 | -68 to 68 | 0 to 62 | -420 to -310 | 17,000 | Hyperdrive |
| `stern_fore_core_lower` | 1 | -68 to 68 | -62 to 0 | -420 to -310 | 16,000 | Hyperdrive, back-up power |
| `stern_fore_flank_upper` | 2 | ±68 to ±145 | 0 to 62 | -420 to -310 | 7,000 | Gun crews, stores |
| `stern_fore_flank_lower` | 2 | ±68 to ±145 | -62 to 0 | -420 to -310 | 7,000 | Tank rooms |
| `stern_fore_wing` | 2 | ±145 to ±255 | -47 to 48 | -420 to -310 | 6,500 | Fuel tanks, thrusters |
| `stern_core_upper` | 1 | -68 to 68 | 0 to 74 | -530 to -420 | 14,000 | Hyperdrive coils |
| `stern_core_lower` | 1 | -68 to 68 | -62 to 0 | -530 to -420 | 14,000 | Stern shield projector, engine feeds |
| `stern_flank_upper` | 2 | ±68 to ±150 | 0 to 74 | -530 to -420 | 6,500 | Inner engine feeds |
| `stern_flank_lower` | 2 | ±68 to ±150 | -62 to 0 | -530 to -420 | 6,500 | Pumps, cooling |
| `stern_wing` | 2 | ±150 to ±263 | -47 to 48 | -530 to -420 | 6,500 | Outer engine feeds, thrusters |
| `stern_aft_core` | 1 | -62 to 62 | -60 to 69 | -645 to -530 | 19,000 | Mount and fuel pumps of the centre engine |
| `stern_aft_flank` | 2 | ±62 to ±150 | -58 to 64 | -645 to -530 | 7,500 | Inner engine mounts |
| `stern_aft_wing` | 2 | ±150 to ±263 | -44 to 46 | -645 to -530 | 7,000 | Outer engine mounts |
| `engine_centre` | 1 | -60 to 60 | -60 to 60 | -694 to -645 | 12,000 | Centre main engine, four small engines |
| `engine_inner` | 2 | ±60 to ±136 | -56 to 60 | -701 to -645 | 8,000 | Main engine |
| `engine_outer` | 2 | ±136 to ±206 | -26 to 26 | -668 to -645 | 6,000 | Outer engine |
| `fore_blister_fore` | 2 | ±0 to ±104 | 62 to 92 | 320 to 545 | 18,000 | Forward shield projector, gunnery |
| `fore_blister_aft` | 2 | ±0 to ±104 | 62 to 96 | 78 to 320 | 17,000 | Living quarters, gunnery |
| `dorsal_fore` | 1 | -116 to 116 | 62 to 100 | -110 to 62 | 40,000 | Officers' quarters, command rooms |
| `dorsal_mid` | 1 | -120 to 120 | 62 to 122 | -270 to -110 | 40,000 | Sensors, fleet command |
| `dorsal_aft` | 1 | -112 to 112 | 62 to 112 | -476 to -270 | 18,000 | Dorsal shield projector |
| `bridge` | 1 | -12 to 20 | 98 to 108 | -82 to 36 | 26,000 | Command bridge |
| `chin_fore` | 1 | -66 to 70 | -87 to -58 | 470 to 642 | 22,000 | Ventral sensors, gunnery |
| `chin_aft` | 1 | -66 to 70 | -87 to -58 | 298 to 470 | 20,000 | Ventral shield projector |
| `main_hangar` | 1 | -88 to 88 | -106 to -58 | 6 to 258 | 14,000 | Two flight decks, three squadrons |
| `belly_fore` | 1 | -98 to 98 | -104 to -60 | -130 to 6 | 18,000 | Landing craft, cargo |
| `belly_mid` | 1 | -100 to 100 | -106 to -62 | -270 to -130 | 22,000 | Main reactor |
| `belly_aft` | 1 | -96 to 96 | -104 to -62 | -476 to -270 | 17,000 | Reactor shielding, fuel |
| `side_fore` | 2 | ±112 to ±180 | -38 to 40 | 46 to 232 | 7,000 | Life support, water gardens |
| `side_aft` | 2 | ±112 to ±190 | -44 to 42 | -100 to 46 | 7,000 | Workshops, side batteries |
| `starboard_gate` | 1 | 3 to 46 | -93 to -62 | 95 to 97 | 1,200 | Gate of the starboard flight deck |
| `port_gate` | 1 | -46 to -3 | -93 to -62 | 95 to 97 | 1,200 | Gate of the port flight deck |
<!-- zones:end -->

![components](../../../images/mon-calamari-cruiser/2026-12-24%20components.png)

*2026-12-24: the 100 components in the ship viewer.*

## Shape recipe

[form.py](../../../../data/ships/mc_cruiser/form.py) holds the large forms, [model.py](../../../../data/ships/mc_cruiser/model.py) what stands on them, 1.7 million triangles. Both use `tools/blender/smooth.py`.

- **Measured, not guessed.** The same points, such as engine rims, bow and the ends of the bulges, were found in eight of the artist's pictures. From these the places of his cameras follow, and from the cameras the outline seen from above, below and the side. Points agree to about 4 pixels of 1,280, or 3 m.
- **One hull.** A long body and a flat one that spreads like the fins of a ray are blended into a single skin (`merged`), so nothing shows where one ends. It carries nearly all the bulk.
- **Low bulges.** Seven swellings rise only 6 to 14 m out of it, except the chin: two on the foredeck, a great one behind, one on each flank, chin and belly. A fine line (`crease`) runs where each comes out. The first version had full ovals on a thin hull, and the user found it "way too bulbous".
- **Plating.** Large plates with wide seams, each cut into small ones with fine seams, and a third layer of covers. They follow the flow of the hull. Colours drift between blue-grey, pale and brown.
- **Pods.** Each lies along the hull and follows its curve: hardly half as high as wide, with a low tongue in front, a ball turret (`pearl` in `tools/blender/turrets.py`) in its mouth, behind it a ribbed shell with radiators and machinery. 33 more have no gun. The two sides of the ship differ.
- **Stern.** The outer skin hangs over a smaller plated hull, and from this the engines stand out. Long fairings run out above and below them.
- **Small forms.** 900 smooth ovals, 2,400 vents, hatches and angles, and about 3,000 windows strewn in swarms.
- **Light sources.** 15 lamps in `ship.json` light flight decks, hangar mouth and stern ([lamps](../../../01-engine/rendering/lighting/many-lights.md#lamps-on-ships)).

`$env:SSG_DRAFT = 1` leaves out the sky-openness step while the shape is being worked on.

![stern](../../../images/mon-calamari-cruiser/2026-12-24%20stern.png)

*2026-12-24: engines, fairings and the fins.*

![pods](../../../images/mon-calamari-cruiser/2026-12-24%20pods%20on%20the%20foredeck.png)

*2026-12-24: gun pods on the foredeck.*

## Combat character

- Shields of 330,000 a side against the Star Destroyer's 300,000, faster to recover, and in **three layers** that heal apart ([layers](../../../02-simulation/defence-damage/shields/shield-net.md#layers)). Each layer is weaker than a Star Destroyer's single one: 2 a square metre against 2.5. Hull 900,000 against 940,000, armour 340 mm against 500.
- **Hard core, soft edge.** Nose, spine, dorsal bulge, bridge and belly hold three to twelve times as much as flanks, fins and engines.
- Its guns stand on all sides, so its captain likes to lie across the line to the foe and shows the other side when one is beaten.

| Eight duels of ten minutes, 2026-12-24 | Guns only | With fighters |
| --- | --- | --- |
| Against the Star Destroyer | won 1, lost 1, no winner in 6 | won 8, after four and a half to seven minutes |
| Against the Lunar cruiser | lost 1, no winner in 7 | won 8, after four to ten minutes |
| Against the Victory | won 8 | won 8, after about two minutes |

- Many small guns: far better against fighters than a Star Destroyer.
- Weak points: the belly bulge with the main reactor, and the flight decks while their gates are open.

![starboard bow](../../../images/mon-calamari-cruiser/2026-12-24%20starboard%20bow.png)

*2026-12-24: from the starboard bow.*

## Build steps

1. [x] M2: Hull, bulges, pods, turrets, engines, 100 zones, flight and weapons.
2. [x] M3: Two flight decks with gates, lamps and 36 X-wings, four torpedo tubes in the bow.
3. M6: Craft on the deck that are really the ones that leave.
4. M10: Final materials and window lights.

## Open questions

- How many torpedo tubes it carried is not known for this design; four are an estimate. The gates are ours too, because the artist shows an open bay.

## Sources

- [Fractalsponge: Mon Calamari](https://fractalsponge.net/mon-calamari/) by Ansel Hsiao, named by the user: all pictures, final and in progress, looked at and measured for proportions and detail, and the comments read. Nothing was copied, and no model was downloaded.
- [Archivum: Home One](https://starwars.archivum.wiki/article/Home_One): figures of the MC80.
