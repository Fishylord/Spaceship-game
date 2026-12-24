---
title: Imperial I-class Star Destroyer
area: 05-content/ships
milestones: [M2, M4, M5, M6, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 02-simulation/weapons/turrets/aiming-and-arcs.md]
status: draft
---

## Summary

A 1,600 m wedge with 100 components, 135 gun mounts, 10 tractor beams, seven engines and three hangars for 72 fighters, each hangar behind doors that really open. The shape follows Ansel Hsiao's version of the ship, seen from all sides and measured on his straight-on views, with the details of the Imperial I. It is modelled in our own recipe.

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

The origin is the centre of mass, 600 m ahead of the stern. Half-width at a point is `22 + 0.3325 × (1000 − fwd)` m, less 21 to 24 m in the two steps of the edge (fwd 545 to 342 and 60 to 4). The upper hull rises 0.204 m for every metre inwards from the edge, the belly falls 0.208 m. Overall 1,600 × 985 × 455 m. A mirrored line lists one side; counts include both. Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

### Guns: exactly 135 mounts

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| XX-9 heavy turbolaser battery, dorsal | 40 | ±104 to ±424 | 23 to 24 | 600 to -374 | two thirds of the way out from the middle |
| XX-9 heavy turbolaser battery, ventral | 20 | ±160 to ±451 | -25 to -17 | 400 to -370 | |
| NK-7 ion cannon, dorsal | 30 | ±116 to ±448 | 17 | 640 to -360 | 26 m inside the edge |
| NK-7 ion cannon, ventral | 30 | ±124 to ±206 | -29 to -72 | 452 to -432 | beside the hangars and the reactor |
| Dual heavy turbolaser turret | 6 | ±233 | 42 to 54 | -120 to -218 | on eight-sided bases beside the terraces, three to a side |
| Dual heavy ion turret | 2 | ±233 | 59 | -267 | behind the turbolasers, last in each row |
| Quad heavy turbolaser | 2 | ±86 | -44 | 372 | under the hull, ahead of the main hangar |
| Triple medium turbolaser | 3 | 0 | 78 to 97 | 249 to 197 | in front of the terraces, each firing over the one ahead |
| Medium turbolaser | 2 | ±19 | -13 | 956 | under the bow |

60 + 60 + 6 + 2 + 2 + 3 + 2 = 135. Weapon ids: XX-9 uses `turbolaser_battery`, dual heavy `turbolaser_heavy`, quad `turbolaser_quad`, triple and medium `turbolaser_medium`, NK-7 `ion_battery`, dual ion `ion_heavy`.

### Tractor beams: exactly 10

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Q7 tractor projector, edge | 2 | ±330 | 0 | 25 | a ball of 8 m radius in the notch of the edge |
| Q7 tractor projector, bow | 2 | ±14 | 7 | 967 | on the round decks of the bow |
| Q7 tractor projector, hangar | 2 | ±93 | -72 | 128 | at the aft corners of the main hangar |
| Q7 tractor projector, reactor | 4 | ±40 | -90 to -106 | -79 to -211 | round the collar of the reactor |

### Engines and systems

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Destroyer-I main engine | 1 | 0 | -2 | -548 | centre, nozzle radius 50 m |
| Destroyer-I main engine | 2 | ±221 | -2 | -548 | outer pair |
| Gemon-4 emergency engine | 2 | ±110 | 38 | -532 | upper pair, nozzle radius 31 m |
| Gemon-4 emergency engine | 2 | ±110 | -40 | -532 | lower pair |
| ISD-72x shield generator dome | 2 | ±102 | 312 | -324 | on the head of the command tower, radius 16 m |
| Ventral deflector generator | 1 | 0 | -90 | -500 | ship rear |
| Navigational deflector generator | 1 | 0 | -10 | 935 | under the bow |
| Command bridge | 1 | 0 | 276 | -287 | front of the head |
| Tractor targeting array and scanner | 1 | 0 | 318 | -320 | between the domes |
| Main solar ionisation reactor | 1 | 0 | -100 | -145 | ball of 104 m across, 19 m below the hull |
| Weapons reactor | 1 | 0 | 20 | -120 | |
| Bow auxiliary reactor | 1 | 0 | -20 | 800 | |
| Hyperdrive | 1 | 0 | 70 | -480 | |

### Hangars and doors

| Hangar | Opening | Holds | Out at once | Doors |
| --- | --- | --- | --- | --- |
| Main hangar | the great bay in the belly, always open; the racks lie above its ceiling | 48 | 16 | Two ribbed leaves of 91 by 26 m in the ceiling slide apart in 10 s |
| Dropship bay | through the aft wall of the main hangar | 12 | 4 | One gate of 62 by 34 m rises, 9 s |
| Shuttle bay | the small bay ahead of it | 12 | 4 | One gate of 34 by 21 m rises in its aft wall, 7 s |

The main bay is 187 m long, 144 m wide and up to 57 m deep, with eight arched docks on each side and control rooms in its front wall. How doors work is in [hangars](../../../02-simulation/ship-systems/hangars.md#doors). In play, `O` opens and shuts them.

![main hangar](../../../images/star-destroyer/2026-12-23%20main%20hangar%20open.png)

*2026-12-23: the main hangar with all doors open: fighter racks above, dropship bay behind.*

## Zones

The 100 components follow the parts one can see: each terrace, trench section, dome, engine, low house and door can be breached, gutted or torn off alone. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
100 zones and 283 joints. Generated from [layout.json](../../../../data/ships/isd_imperial_1/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `bow_head` | 1 | -40 to 40 | -34 to 26 | 930 to 1000 | 28,000 | Forward sensors, navigation deflector, two medium turrets, small tractor beams |
| `bow_ridge` | 1 | -125 to 125 | 8 to 50 | 690 to 930 | 40,000 | Crest with its rail, sensor masts |
| `bow_keel` | 1 | -125 to 125 | -50 to -8 | 690 to 930 | 28,000 | Auxiliary reactor, stores |
| `trench_bow` | 2 | ±13 to ±104 | -8 to 8 | 760 to 944 | 5,500 | Sensors, signal lamps |
| `ridge_fore` | 1 | -76 to 76 | 0 to 60 | 513 to 690 | 32,000 | Crew of the bow batteries |
| `keel_fore` | 1 | -80 to 80 | -60 to 0 | 513 to 690 | 22,000 | Ammunition gas, bow tractor beams |
| `fore_deck` | 2 | ±76 to ±186 | 8 to 48 | 513 to 690 | 7,000 | Turbolaser batteries, ion cannons |
| `fore_belly` | 2 | ±80 to ±186 | -48 to -8 | 513 to 690 | 6,900 | Tanks |
| `trench_fore` | 2 | ±75 to ±172 | -8 to 8 | 545 to 760 | 5,700 | Edge machinery, lookouts |
| `ridge_mid` | 1 | -100 to 100 | -18 to 84 | 262 to 513 | 42,000 | Officers' mess, fighter control, gun crews |
| `fore_core_lower` | 1 | -28 to 28 | -74 to -18 | 343 to 513 | 14,000 | Shuttle bay and its workshop |
| `dock_house` | 2 | ±28 to ±84 | -76 to -18 | 385 to 526 | 6,100 | Quarters of the hangar crews |
| `shoulder_deck` | 2 | ±100 to ±238 | 8 to 64 | 343 to 513 | 8,600 | Turbolaser batteries, workshops |
| `shoulder_belly` | 2 | ±84 to ±238 | -68 to -8 | 343 to 513 | 9,300 | Quad turbolaser turret, batteries, ion cannons |
| `trench_works` | 2 | ±140 to ±240 | -8 to 8 | 342 to 545 | 5,600 | Open repair yard in the notch of the edge |
| `prow_battery` | 1 | -20 to 20 | 72 to 102 | 165 to 272 | 24,000 | Three triple turrets, each above the one ahead |
| `main_bay` | 1 | -72 to 72 | -96 to 8 | 150 to 343 | 24,000 | Main hangar: fighter racks, lifts, control rooms |
| `bay_wall` | 2 | ±72 to ±112 | -92 to -8 | 112 to 350 | 7,000 | Eight small docks, tractor beams |
| `side_deck_fore` | 2 | ±100 to ±290 | 8 to 40 | 130 to 343 | 8,500 | Batteries, ion cannons |
| `deck_house` | 2 | ±122 to ±230 | 40 to 64 | 118 to 218 | 5,500 | Turret control |
| `side_belly_fore` | 2 | ±112 to ±290 | -80 to -8 | 130 to 343 | 13,000 | Batteries, ion cannons, fuel |
| `trench_mid` | 2 | ±212 to ±334 | -8 to 8 | 62 to 342 | 6,300 | Edge machinery, docking ports |
| `mid_core_upper` | 1 | -150 to 150 | 8 to 78 | 0 to 262 | 40,000 | Troop decks, workshops |
| `mid_core_lower` | 1 | -112 to 112 | -100 to -8 | -60 to 112 | 24,000 | Transports, ground vehicles, gate to the main hangar |
| `side_deck_mid` | 2 | ±163 to ±300 | 8 to 58 | -84 to 130 | 8,900 | Ion cannons, stores |
| `side_belly_mid` | 2 | ±112 to ±214 | -88 to -8 | -84 to 130 | 9,800 | Ion cannons, supplies |
| `wing_deck_fore` | 2 | ±300 to ±440 | 8 to 42 | -230 to 130 | 9,700 | Turbolaser batteries |
| `wing_belly_fore` | 2 | ±214 to ±440 | -30 to -8 | -230 to 130 | 9,900 | Turbolaser batteries |
| `trench_notch` | 2 | ±300 to ±354 | -14 to 14 | 0 to 62 | 5,000 | Great tractor beam projector |
| `trench_aft` | 2 | ±325 to ±421 | -8 to 8 | -200 to 0 | 5,600 | Edge machinery |
| `trench_stern` | 2 | ±392 to ±492.5 | -8 to 8 | -440 to -200 | 5,800 | Edge machinery, manoeuvring thrusters |
| `bunker_s_fore` | 1 | 212 to 297 | -54 to -30 | -78 to -6 | 5,200 | Repair droids |
| `bunker_s_aft` | 1 | 311 to 434 | -54 to -28 | -361 to -289 | 5,400 | Garbage and airlocks |
| `bunker_p` | 1 | 248 to 342 | -58 to -30 | -258 to -183 | 5,300 | Boarding craft, round airlock |
| `terrace_front` | 1 | -163 to 163 | 78 to 130 | 0 to 172 | 95,000 | Lower forward deck, gallery |
| `command_block` | 1 | -47 to 47 | 124 to 166 | -9 to 62 | 32,000 | Gunnery command, observation post |
| `side_gallery` | 2 | ±150 to ±206 | 50 to 82 | -84 to 14 | 13,000 | Gallery, crew quarters |
| `terrace_fore` | 1 | -168 to 168 | 100 to 152 | -250 to 9 | 56,000 | Troop decks, workshops |
| `terrace_aft` | 1 | -168 to 168 | 100 to 162 | -527 to -250 | 46,000 | Crew, workshops, supplies |
| `side_terrace` | 2 | ±150 to ±206 | 56 to 118 | -466 to -84 | 17,000 | Power for the great turrets |
| `aft_block` | 2 | ±196 to ±250 | 54 to 114 | -455 to -302 | 13,000 | Ammunition gas, turret control |
| `top_fore` | 1 | -111 to 111 | 150 to 178 | -107 to -20 | 26,000 | Officers' decks |
| `top_terrace` | 1 | -130 to 130 | 158 to 208 | -467 to -107 | 44,000 | Officers' decks, power for the tower |
| `gun_deck` | 2 | ±204 to ±336 | 36 to 74 | -347 to -74 | 8,700 | Three heavy turbolaser turrets and one of ion cannons |
| `aft_core_upper` | 1 | -150 to 150 | 0 to 100 | -444 to 0 | 52,000 | Weapons reactor |
| `aft_core_lower` | 1 | -112 to 112 | -100 to 0 | -444 to -60 | 36,000 | Main reactor feeds, rear hangar tractor |
| `reactor_bulb` | 1 | -78 to 78 | -119 to -92 | -225 to -65 | 15,000 | Main reactor |
| `aft_flank_upper` | 2 | ±150 to ±290 | 8 to 44 | -420 to -84 | 9,600 | Capacitors |
| `aft_flank_lower` | 2 | ±112 to ±248 | -88 to -8 | -444 to -84 | 16,000 | Ion cannons, coolant |
| `wing_deck_aft` | 2 | ±290 to ±480 | 8 to 36 | -415 to -230 | 7,600 | Turbolaser batteries |
| `wing_belly_aft` | 2 | ±248 to ±480 | -28 to -8 | -415 to -230 | 7,200 | Turbolaser batteries |
| `tower_neck` | 1 | -26 to 26 | 170 to 285 | -450 to -336 | 40,000 | Lifts and power lines to the bridge |
| `tower_back` | 1 | -26 to 26 | 126 to 284 | -600 to -450 | 24,000 | Lifts, cooling |
| `bridge` | 1 | -46 to 46 | 225 to 306 | -388 to -286 | 47,000 | Command bridge |
| `head_wing` | 2 | ±46 to ±134 | 232 to 297 | -384 to -286 | 31,000 | Command staff, sensors |
| `scanner` | 1 | -46 to 46 | 302 to 331 | -346 to -306 | 11,000 | Tractor beam targeting array |
| `dome` | 2 | ±84 to ±120 | 284 to 329 | -342 to -306 | 22,000 | One shield generator dome |
| `stern_core_upper` | 1 | -160 to 160 | 50 to 126 | -600 to -400 | 23,000 | Hyperdrive, pipes |
| `stern_core_lower` | 1 | -160 to 160 | -127 to -54 | -600 to -400 | 22,000 | Backup reactor, rear shield generator |
| `stern_flank` | 2 | ±273 to ±434 | -60 to 60 | -520 to -400 | 11,000 | Radiators, tractor beam |
| `engine_centre` | 1 | -52 to 52 | -54 to 50 | -552 to -440 | 8,200 | Main engine |
| `engine_outer` | 2 | ±169 to ±273 | -54 to 50 | -552 to -420 | 8,800 | Main engine |
| `engine_small` | 2 | ±78 to ±143 | -73 to 71 | -536 to -444 | 7,200 | Two emergency engines |
| `tie_door` | 2 | ±0 to ±26 | -18 to -16 | 212 to 303 | 2,300 | Fighter doors in the ceiling of the main hangar |
| `dropship_door` | 1 | -31 to 31 | -66 to -32 | 153 to 155.6 | 2,300 | Aft gate of the main hangar |
| `boat_door` | 1 | -17 to 17 | -48 to -27 | 453 to 455.6 | 2,300 | Gate of the shuttle bay |
<!-- zones:end -->

![components](../../../images/star-destroyer/2026-12-23%20components.png)

*2026-12-23: the 100 components in the ship viewer.*

## Shape recipe

[model.py](../../../../data/ships/isd_imperial_1/model.py), 3.3 million triangles. Widths, heights and depths were read off six straight-on views of the same ship; nothing was copied from them.

- **Hull.** Two shallow pyramids, 12 m thick at the edge, over an open slit. Raised plates lie on the upper one: a crest with its rail, a strip along the ridge, wide plates beside the terraces, and two low houses with lit sides.
- **Edge.** The slit is full of tanks, drums, pipes, lattices and houses with windows, up to 28 m deep. It is open to the side in the long step ahead of the terraces, and a tractor projector hangs in the notch behind it. Teeth, hoods and caps run along the rims, clamps along the stern.
- **Bow.** Cut off blunt: a channel with a column of lamps between two stacks of round decks.
- **Terraces.** Eight sloping roofs with thin rims over recessed walls. The walls are put together from sections, each with storeys and ledges of its own height, so that no line runs on for long. The end walls are smooth, one of them with a great wheel in a six-sided frame.
- **Tower.** A fin with two ribbed rails up its back, and a lens-shaped head: a face of machinery with six dark windows between two beams, the bridge over a lit grille, two balls of flat plates on struts, and the crossed scanner of the Imperial I.
- **Stern.** Hollow. Three bells of 50 m radius and four cones of 31 m, ribbed inside, with bright cores; leaning plates above and below a second slit; fans and cylinders over and under the middle engine.
- **Belly.** Raised band along the keel, the reactor ball of eight petals in its collar, three low houses that differ from side to side, long houses beside the shuttle bay, and the hangars.
- **Light sources.** 51 lamps in `ship.json`: warm in the main hangar, cold in the shuttle bay and at the bridge, dim in the edge. Those behind doors shine only as far as the doors are open ([lamps](../../../01-engine/rendering/lighting/many-lights.md#lamps-on-ships)).
- **Turrets** (`tools/blender/turrets.py`): the great ones are flat houses on wide rings with two barrels in cradles, the ion pair has balls with wide muzzles, the triples have eight-sided houses, the small batteries narrow ones. Barrels tilt apart from the house. Every one of the 135 has its own health, see [turret damage](../../../02-simulation/defence-damage/ship-structure.md).

![engines](../../../images/star-destroyer/2026-12-23%20engines.png)

*2026-12-23: the hollow stern.*

## Combat character

A fortress that wins face to face and dies to what gets behind it.

| Eight duels of ten minutes, 2026-12-24 | Guns only | With fighters and torpedoes |
| --- | --- | --- |
| Against the Venator | won 8 | won 8 |
| Against the Mon Calamari cruiser, after its rework | won 1, lost 1, no winner in 6 | lost 8, after four and a half to six and a half minutes |
| Against the Lunar cruiser | no winner in 8; 15 to 32% of its own hull left | no winner in 8; 43 to 80% of its own hull left |
| Against the Victory | won 8 | won 8, after four to six minutes |

- Ventral guns cannot fire upwards and dorsal guns cannot fire down; only centre and flank turrets concentrate broadside.
- Weak against fighters: the XX-9 batteries can shoot at them but rarely hit, so its TIE wing does that job. The source also mentions aft point-defence lasers without giving a number, so they are not modelled yet and are not part of the 135.
- **Hard core, soft edge.** Tower, terraces, spine and bow hold three to ten times what they did before 2026-12-24; trenches, wings and sides stayed as they were. The front of the tower and the terraces is reinforced as well. At 75% hull the bridge head and the domes still stand in most fights, where they used to be gone in all.
- Weak points: shield domes (lose a dome, lose facing strength), the reactor bulb (chain failure, about seven minutes to loss in the source), bridge, engines.
- Blind spot: the aft quarter. Gun arcs stop at azimuth 150° and resume at 210°.
- The hangars lie in the belly, so whatever comes from below finds them. A door that is shot off leaves its opening free for good, and the hangar goes on.

![the terraces, tower and turrets](../../../images/star-destroyer/2026-12-23%20terraces.png)

*2026-12-23: terraces, tower and the starboard row of great turrets.*

![from the bow](../../../images/star-destroyer/2026-12-23%20from%20the%20bow.png)

*2026-12-23: the whole ship.*

## Build steps

1. [x] M2: grey hull at true size, 135 instanced turret placeholders from this table, sun and shadows.
2. [~] M4: ship file, arcs, fire control groups on a cut-down test version. The guns aim, fire and stay clear of the hull since M2; groups are missing.
3. [x] M5: full recipe, small structures, 100 zones, three hangars with doors, lamps, reactor, domes, break-up.
4. M6: captain AI keeps the aft quarter covered. TIEs launch from the hangar since M3; orders to squadrons are missing.
5. M10: final materials, window lights, engine effects.

## Open questions

- Source lists differ on battery counts and types. This page follows the Archivum infobox.
- Where exactly the 120 small batteries sit is a guess: pictures show hardly any of them.

## Sources

- [Archivum: Imperial I-class Star Destroyer](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer): size, armament, systems.
- [Fractalsponge](https://fractalsponge.net/) by Ansel Hsiao, named by the user: all pictures of his Star Destroyer (final version, its stages, the older model and the Devastator) looked at for proportions and detail. Nothing was copied, and no model was downloaded.
- [Star Wars Technical Commentaries: towers](https://www.theforce.net/swtc/towers.html) and [Star Destroyers](https://www.theforce.net/swtc/isd.html): tower, domes, order of the heavy turrets. Looked at only.
