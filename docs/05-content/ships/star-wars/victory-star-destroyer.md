---
title: Victory I Star Destroyer
area: 05-content/ships
milestones: [M2, M3, M6, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 02-simulation/weapons/guided-weapons.md, 02-simulation/ship-systems/hangars.md]
status: draft
---

# Victory I Star Destroyer

## Summary

The small, older cousin of the Imperial Star Destroyer: 900 m, three great engines, a head with two geodesic domes, and 80 missile tubes in its wings behind hatches that really open. It has 101 components, 50 turrets and a belly hangar with 24 TIE fighters. The shape follows Ansel Hsiao's version on the page the user named, measured from his pictures and modelled in our own recipe. Every turret has its own design from those pictures; none is borrowed from another ship.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, width | about 900 m, 750 m; ours 903 and 725 | [Fractalsponge](https://fractalsponge.net/victory-class-star-destroyer-4k/) | high for that design |
| Height | 322 m from the belly to the tips of the domes | ours, measured on the pictures | medium |
| Heavy guns | 9 twin turrets: three behind each other on the middle line, three on each side | Fractalsponge | high |
| Medium guns | 10 quad turrets; 3 twin turrets at the bow, two above and one below | same | high |
| Light guns | 28 twin turrets | same | high |
| Missiles | 80 heavy tubes, 40 on each side in two rows, behind hatches that carry the antennae which guide them | same | high |
| Fighters | 24 | same | high |
| Reactor | about a third of an Imperator's | same | high |
| Speed | slow for its size | same | medium |
| Mass | 13 million t | — | estimate |

## Layout

The origin lies 450 m behind the bow. Overall 920 × 725 × 319 m with antennae and engine rims.

### Guns: 50 turrets

| Part | Count | Weapon | Design |
| --- | --- | --- | --- |
| Twin DBY-827 | 9 | `victory_heavy` | A long house whose roof bends down over the front like a visor, a toothed wheel at each end, a lit slit, two short guns low beside the wheels |
| Medium quad turbolaser | 10 | `victory_quad` | A round hump with a disc wheel on each shoulder and two thin guns on each. Four on each side sit in six-sided pits, one more under each wing root |
| Medium twin turbolaser | 3 | `victory_twin` | A small hood of bent ribs, on wide dishes at the bow |
| Light twin turbolaser | 28 | `victory_light` | A ball with a flat box across it, in a round tray |

On average a turret fires level over 246 of 360 degrees. Bolts are green.

### Missiles

| Part | Count | Points | Note |
| --- | --- | --- | --- |
| Tube with one assault missile | 80 | 70° to either side of the bow; reaches from 30° across the bow to 170° astern | A new one after 240 s, while a magazine lives. Reaches 24 km and turns harder than any other missile of its size ([figures](../../../02-simulation/weapons/guided-weapons.md#parameters)) |
| Hatch | 2 pairs | — | The upper leaf rises 13.5°, the lower one drops 24°, in 4 s |

The tubes lie side by side in groups of 2, 6, 6 and 6, two rows high. Ahead the arcs of both sides overlap by 30° to either side, so with the bow on the target all 80 can go. How hatches work is in [guided weapons](../../../02-simulation/weapons/guided-weapons.md#tubes-behind-hatches).

![open hatches](../../../images/victory-star-destroyer/2026-12-24%20open%20hatches.png)

*2026-12-24: the starboard hatches stand open, 40 tubes behind them.*

![both sides fire ahead](../../../images/victory-star-destroyer/2026-12-24%20both%20sides%20fire%20ahead.png)

*2026-12-24: the target is straight ahead, and both sides fire at it.*

### Engines and hangar

Three bells of 42 m radius in a row, 135 m apart, pale at the rim and blue inside, each with a ring of blades and a toothed throat round a white core.

The hangar is a long bay in the belly ahead of the reactor, open below. The fighters hang in a room above its ceiling, behind two leaves that slide apart in 8 s ([doors](../../../02-simulation/ship-systems/hangars.md#doors)). `O` opens and shuts them together with the hatches of the tubes.

![belly and hangar](../../../images/victory-star-destroyer/2026-12-24%20belly.png)

*2026-12-24: hangar, crane and reactor ball from below.*

## Zones

The components follow what one can see: every terrace, the tower, neck, bridge, each half of the head and each dome, the wings above and below the tubes, the tubes in three stretches, every engine, and all six doors can be shot off alone.

<!-- zones:start -->
101 zones and 332 joints. Generated from [layout.json](../../../../data/ships/vsd_victory_1/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `bow_head` | 1 | -17 to 17 | -18 to 18 | 425 to 455 | 12,000 | Forward sensors, navigation deflector, three medium turrets |
| `bow_ridge` | 1 | -92 to 92 | 9 to 33 | 245 to 425 | 12,000 | Crew of the bow turrets, sensors |
| `bow_keel` | 1 | -92 to 92 | -30 to -7 | 245 to 425 | 11,000 | Tanks, stores |
| `bow_trench` | 2 | ±0 to ±92 | -7 to 9 | 245 to 425 | 2,900 | Edge machinery, lookouts |
| `fore_ridge` | 1 | -60 to 60 | 9 to 48 | 104 to 245 | 16,000 | Quarters of the troops, gun crews |
| `fore_core` | 1 | -60 to 60 | -7 to 9 | 144 to 245 | 13,000 | Armoury, water |
| `fore_keel` | 1 | -60 to 60 | -42 to -7 | 144 to 245 | 13,000 | Fuel for the bow thrusters, bow tractor beam |
| `fore_deck` | 2 | ±60 to ±150 | 9 to 36 | 104 to 245 | 4,100 | Workshops |
| `fore_belly` | 2 | ±60 to ±150 | -30 to -7 | 104 to 245 | 3,800 | Tanks, stores |
| `trench_notch` | 2 | ±60 to ±150 | -7 to 9 | 104 to 245 | 2,700 | Open repair yard in the notch of the edge, tractor beams |
| `hangar` | 1 | -27 to 27 | -50 to 3 | 40 to 144 | 8,200 | Main hangar: two squadrons, crane, fighter racks |
| `hangar_wall` | 2 | ±27 to ±60 | -44 to -7 | 40 to 144 | 3,600 | Pilots, fighter spares |
| `ridge_core` | 1 | -70 to 70 | 3 to 50 | -47 to 104 | 31,000 | Gunnery, spine of the ship |
| `prow_battery` | 1 | -15 to 15 | 44 to 63 | -26 to 42 | 12,000 | Foremost heavy turret and its magazine |
| `shoulder_deck` | 2 | ±70 to ±215 | 9 to 42 | -47 to 104 | 4,600 | Crew quarters |
| `shoulder_core` | 2 | ±60 to ±215 | -7 to 9 | -47 to 104 | 3,600 | Edge machinery, docking ports |
| `shoulder_belly` | 2 | ±60 to ±215 | -40 to -7 | -47 to 104 | 4,200 | Ventral quad turret, tanks |
| `mid_keel` | 1 | -60 to 60 | -58 to 3 | -47 to 40 | 15,000 | Hangar machinery, reactor feeds to the bow |
| `aft_core_upper_fore` | 1 | -90 to 90 | 0 to 44 | -210 to -47 | 20,000 | Weapons reactor |
| `aft_core_upper_aft` | 1 | -90 to 90 | 0 to 56 | -390 to -210 | 19,000 | Hyperdrive, power lines |
| `reactor_core` | 1 | -70 to 70 | -66 to 0 | -210 to -47 | 22,000 | Mount of the main reactor |
| `reactor_bulb` | 1 | -43 to 43 | -82 to -66 | -200 to -116 | 18,000 | Main reactor |
| `aft_core_lower` | 1 | -70 to 70 | -90 to 0 | -390 to -210 | 18,000 | Engine feeds, coolant |
| `side_core` | 2 | ±90 to ±196 | 0 to 20 | -390 to -138 | 5,500 | Capacitors of the great turrets |
| `aft_belly_fore` | 2 | ±70 to ±180 | -62 to 0 | -210 to -47 | 5,000 | Coolant, supplies |
| `aft_belly_aft` | 2 | ±70 to ±180 | -76 to 0 | -390 to -210 | 5,000 | Fuel |
| `outer_belly` | 2 | ±180 to ±262 | -46 to -13 | -390 to -170 | 3,600 | Fuel, airlocks |
| `gun_deck` | 2 | ±118 to ±196 | 20 to 58 | -306 to -138 | 6,800 | Three heavy turrets |
| `outer_deck_fore` | 2 | ±118 to ±205 | 0 to 38 | -138 to -47 | 4,000 | Turret control |
| `outer_deck_aft` | 2 | ±168 to ±340 | 8 to 46 | -421 to -306 | 3,600 | Radiators, stores |
| `wing_root` | 2 | ±196 to ±250 | 8 to 36 | -306 to -138 | 4,000 | Hinges and pumps of the hatches |
| `wing_upper_fore` | 2 | ±165 to ±300 | 7 to 30 | -170 to -47 | 3,600 | Upper wing plate, missile guidance |
| `wing_upper_rear` | 2 | ±250 to ±364 | 7 to 30 | -379 to -170 | 3,600 | Upper wing plate, missile guidance |
| `wing_lower_fore` | 2 | ±180 to ±300 | -36 to -13 | -170 to -47 | 3,600 | Lower wing plate, missile guidance |
| `wing_lower_rear` | 2 | ±262 to ±364 | -36 to -13 | -379 to -170 | 3,600 | Lower wing plate, missile guidance |
| `tubes_fore` | 2 | ±180 to ±300 | -13 to 7 | -170 to -47 | 4,100 | Eleven missile tubes, their pumps |
| `tubes_mid` | 2 | ±196 to ±325 | -13 to 7 | -270 to -170 | 4,600 | Sixteen missile tubes and their magazine |
| `tubes_aft` | 2 | ±230 to ±364 | -13 to 7 | -380 to -270 | 4,100 | Thirteen missile tubes |
| `low_deck_fore` | 1 | -118 to 118 | 44 to 76 | -120 to -16 | 55,000 | Troop decks, two heavy turrets |
| `low_deck_mid` | 1 | -118 to 118 | 44 to 80 | -250 to -120 | 35,000 | Troop decks, workshops |
| `low_deck_aft` | 1 | -118 to 118 | 56 to 84 | -396 to -250 | 29,000 | Crew, supplies |
| `aft_house` | 2 | ±118 to ±168 | 46 to 84 | -396 to -306 | 4,100 | Power for the great turrets |
| `mid_deck_fore` | 1 | -93 to 93 | 76 to 94 | -215 to -72 | 36,000 | Quad turrets, gun crews |
| `mid_deck_aft` | 1 | -93 to 93 | 84 to 104 | -396 to -215 | 26,000 | Quad turrets, officers' decks |
| `top_deck` | 1 | -64 to 64 | 88 to 108 | -204 to -112 | 18,000 | Fleet command, planning rooms |
| `upper_house` | 1 | -68 to 68 | 92 to 136 | -326 to -204 | 29,000 | Officers' decks, computers, power for the tower |
| `command_post` | 1 | -28 to 28 | 108 to 140 | -204 to -174 | 13,000 | Second bridge, gunnery command |
| `tower_back` | 1 | -29 to 29 | 100 to 172 | -410 to -374 | 22,000 | Lifts, cooling |
| `tower_neck` | 1 | -29 to 29 | 104 to 148 | -374 to -306 | 26,000 | Lifts and power lines to the bridge |
| `head_neck` | 1 | -24 to 24 | 136 to 150 | -313 to -230 | 16,000 | Lifts to the bridge |
| `bridge` | 1 | -30 to 30 | 138 to 186 | -196 to -164 | 22,000 | Command bridge |
| `head_mid` | 1 | -35 to 35 | 146 to 196 | -375 to -196 | 22,000 | Command staff, scanners |
| `head_wing_fore` | 2 | ±35 to ±85 | 148 to 190 | -290 to -180 | 9,100 | Command staff, sensors |
| `head_wing_aft` | 2 | ±35 to ±85 | 148 to 190 | -375 to -290 | 9,100 | Communications |
| `dome` | 2 | ±41 to ±83 | 184 to 234 | -293 to -250 | 9,100 | One shield generator dome |
| `stern_core_upper` | 1 | -85 to 85 | 42 to 90 | -430 to -390 | 11,000 | Backup reactor, pipes |
| `stern_core_lower` | 1 | -85 to 85 | -88 to -42 | -430 to -390 | 11,000 | Rear shield generator |
| `stern_deck` | 2 | ±85 to ±178 | 43 to 70 | -430 to -390 | 3,200 | Radiators |
| `stern_belly` | 2 | ±85 to ±178 | -66 to -43 | -430 to -390 | 3,200 | Radiators |
| `stern_link` | 2 | ±43 to ±92 | -42 to 42 | -430 to -385 | 4,600 | Fuel pumps |
| `stern_flank` | 2 | ±178 to ±346 | -42 to 43 | -440 to -390 | 4,100 | Manoeuvring thrusters, tractor beam |
| `engine_centre` | 1 | -43 to 43 | -43 to 43 | -450 to -385 | 11,000 | Main engine |
| `engine_outer` | 2 | ±92 to ±178 | -43 to 43 | -450 to -385 | 8,200 | Main engine |
| `rack_door` | 2 | ±0 to ±10.4 | -12 to -10.5 | 60 to 128 | 730 | Fighter doors in the ceiling of the hangar |
| `hatch_upper` | 2 | ±212.1 to ±350.2 | 6.6 to 20 | -337.9 to -114.3 | 3,100 | Upper hatch of twenty columns of tubes, ten guidance antennae |
| `hatch_lower` | 2 | ±212.1 to ±350.2 | -24.6 to -11 | -337.9 to -114.3 | 3,100 | Lower hatch, ten guidance antennae |
<!-- zones:end -->

![components](../../../images/victory-star-destroyer/2026-12-24%20components.png)

*2026-12-24: the 101 components in the ship viewer.*

## Shape recipe

[model.py](../../../../data/ships/vsd_victory_1/model.py), 1.7 million triangles. What it shares with the Star Destroyer, such as walls full of machinery and plates, lies in `tools/blender/imperial.py`. All views of the page were looked at; lengths, widths and heights were read off those from straight above, below, ahead, behind and the sides.

- **Hull.** Two shallow pyramids over an open slit. The edge has two steps ahead of the wings with machinery standing in the open notch between them. The plates are calmer than on the Star Destroyer: large, thin and quiet, with gear only where the pictures show it.
- **Wings.** Two plates on each side that reach out over the tubes. A bright ramp leads down from them to the hull.
- **Hatches.** Four leaves that hinge on their inner edge. Inside, ribs with holes carry ten antennae each; behind them stand the tubes with round caps in eight-sided frames, bulkheads, pumps and the rams that lift the leaves.
- **Terraces.** Two wide decks, a short one and the upper house. Their fronts lean back in a frame, full of tanks, blocks, trays and pumps that stand out of it. Along the sides lie casings, buttresses, a slit of machinery and one great barrel.
- **Tower and head.** A fin with a ribbed grille up its back carries a broad flat head on a narrow neck. Its walls are machinery under a thin roof, with few windows. The bridge sits in a recess in the middle; two balls of flat plates stand on ten legs with a spike over each.
- **Bow.** Cut off blunt: a lintel between two drums, a plate with bolts, round tanks in dark recesses, and a great casing with a hub on each side.
- **Stern.** Open, with tiers of machinery between, over and under the engines, and a frame of thick plates held by clamps.
- **Belly.** A raised band along the keel with the smooth ball of the reactor in it.
- **Light sources.** 43 lamps in `ship.json`: warm in the hangar and before the tubes, cold at bridge and stern, dim in the edge ([lamps](../../../01-engine/rendering/lighting/many-lights.md#lamps-on-ships)).

![the terraces, tower and turrets](../../../images/victory-star-destroyer/2026-12-24%20terraces.png)

*2026-12-24: terraces, tower and the starboard turrets.*

![engines](../../../images/victory-star-destroyer/2026-12-24%20engines.png)

*2026-12-24: the stern.*

## Combat character

A missile ship: strong in the first two salvos, then a slow gun platform that needs others around it.

| Eight duels of ten minutes, 2026-12-24 | Guns only | With fighters and missiles |
| --- | --- | --- |
| Against the Venator | won 7, no winner in 1 | won 1, lost 7 after four and a half to eight minutes, three of them narrowly |
| Against the Star Destroyer | lost 8, after five to seven minutes | lost 8, after four to seven minutes |
| Against the Mon Calamari cruiser | lost 8, after three to five minutes | lost 8, after about two minutes |
| Against the Lunar cruiser | lost 8, after four to eight minutes | lost 8, after five to seven minutes |

- Its guns alone beat a Venator. The 156 fighters of the Venator turn that round: 24 TIEs cannot hold them off, and they go for the head and the domes.
- In those duels about nine of ten missiles hit. A salvo of 80 takes about 50,000 off the hull of a Star Destroyer or a Venator, 34,000 off a Mon Calamari cruiser with its three layers of shield, and 12,000 off a Lunar: it hurts what is already weakened.
- **Hard core, soft edge.** Terraces, tower, bridge, reactor and the middle of the bow hold roughly two to ten times as much for their size as wings, trenches and hatches.
- Weak points: the magazines behind the middle tubes, the domes, and the open sides while the hatches stand up.
- Slow: 100 m/s, and it takes well over half a minute to turn a quarter.

![from the bow](../../../images/victory-star-destroyer/2026-12-24%20from%20the%20bow.png)

*2026-12-24: the whole ship.*

## Build steps

1. [x] M2: hull, wings, terraces, tower, engines, own turrets, 101 zones, lamps.
2. [x] M3: 80 tubes behind hatches, belly hangar with doors, 24 TIEs.
3. M6: captains that call their targets for whole salvos together.
4. M10: final materials and window lights.

## Open questions

- Which missiles it carries, and how long a new one takes, is not stated. One assault missile in each tube and four minutes are ours.

## Sources

- [Fractalsponge: Victory-class Star Destroyer](https://fractalsponge.net/victory-class-star-destroyer-4k/) by Ansel Hsiao, named by the user: all pictures, final and in progress, looked at and measured for proportions and detail, and the text read. Nothing was copied, and no model was downloaded.
