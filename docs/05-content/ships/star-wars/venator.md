---
title: Venator Star Destroyer
area: 05-content/ships
milestones: [M2, M3, M6, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 02-simulation/ship-systems/hangars.md]
status: draft
---

# Venator Star Destroyer

## Summary

The Republic's carrier and warship, 1,137 m long, with twin command pods on one tower and a flight deck under red doors that run half the length of the ship. It has 80 components, 68 turrets, ten engines, four hangars and 156 fighters in them. Its doors really open, and shots and fighters go through where they stood. The shape follows Ansel Hsiao's version of the ship on the page the user named, measured from his pictures and modelled in our own recipe.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length | 1,137 to 1,155 m | [Archivum](https://starwars.archivum.wiki/article/Venator-class_Star_Destroyer) | high |
| Width, height | 548 m, 268 m; ours 572 and 290 with everything that sticks out | same; ours measured on the pictures | medium |
| Heavy guns | 8 twin DBY-827 turrets, four on each side of the tower | same | high |
| Medium guns | 2 pairs of twin turbolasers in the hull trench near the bow | same | medium |
| Point defence | at least 52 laser cannons | same | high |
| Torpedoes | 4 heavy tubes | same | high |
| Hangar | A passage of 500 m under doors in the deck, bays on both sides; late ships had smaller doors in the deck | same | high |
| Tower | Two bridges: one runs the ship, one the fighters | same | high |
| Fighters | Several types, hundreds in all; ours 156 X-wings, the only fighter of that side we have | same | estimate |
| Mass | 16 million t | — | estimate, by volume against the Star Destroyer |

## Layout

The origin lies about 590 m behind the bow. Overall 1,137 × 572 × 290 m.

### Guns: 68 turrets

| Part | Count | Weapon | Note |
| --- | --- | --- | --- |
| Twin DBY-827 | 8 | `dby_heavy` | On the shoulders beside the tower. Turns 20° a second, fast for its size |
| Medium twin turbolaser | 8 | `republic_medium` | In the edge trench; more than the source lists, as the pictures show more places |
| Twin point-defence laser | 52 | `republic_defence` | On deck, belly, tower, pods and wings |

On average a turret fires level over 295 of 360 degrees. Bolts are blue.

### Engines

Four large nozzles of 19 m radius, two of 9.5 m beside the spine and four small ones, all with blue-white flames. The outer large ones sit 106 m ahead of the inner ones.

### Hangars and doors

| Hangar | Opening | Holds | Out at once | Doors |
| --- | --- | --- | --- | --- |
| Flight deck | up, between the red doors | 120 | 16 | Two halves of 520 m swing apart in 14 s, the bow gate folds down with them. For four craft or fewer only the hatch opens, in 5 s |
| Side hangars | port and starboard, ahead of the wings | 12 each | 2 each | One slab each slides forwards, 6 s |
| Docking bay | down, in the belly | 12 | 2 | One slab slides aft, 8 s |

How doors work is in [hangars](../../../02-simulation/ship-systems/hangars.md#doors). In play, `O` opens and shuts them.

![flight deck](../../../images/venator/2026-12-23%20flight%20deck%20open.png)

*2026-12-23: the doors stand open for a dozen fighters.*

## Zones

The 80 components follow the parts one can see: each half of a door, each command pod, dome and neck, the large engines and the wings can be shot off alone.

<!-- zones:start -->
80 zones and 247 joints. Generated from [layout.json](../../../../data/ships/venator/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `bow_shelf` | 1 | -22 to 22 | -22 to -5 | 560 to 600 | 3,700 | Lower lip of the bow gate, landing lights |
| `bow_cheek` | 2 | ±20 to ±62 | -22 to 28 | 530 to 600 | 4,400 | Bow tractor beams, sensor drums |
| `keel_bow` | 1 | -30 to 30 | -36 to -10 | 440 to 560 | 4,600 | Bow shield projector, hangar floor |
| `keel_fore` | 1 | -30 to 30 | -46 to -10 | 300 to 440 | 5,300 | Torpedo magazine and tubes |
| `keel_mid` | 1 | -30 to 30 | -52 to -10 | 170 to 300 | 5,500 | Fighter fuel, workshops |
| `keel_bay` | 1 | -44 to 44 | -58 to -10 | 71 to 170 | 6,000 | Walkers and gunships, lifts |
| `flank_bow_upper` | 2 | ±18 to ±95 | 0 to 32 | 440 to 530 | 4,800 | Point defence, pilots' quarters |
| `flank_bow_lower` | 2 | ±30 to ±95 | -32 to 0 | 440 to 530 | 4,600 | Point defence, stores |
| `flank_fore_upper` | 2 | ±25 to ±130 | 0 to 40 | 300 to 440 | 7,000 | Fighter lifts, edge machinery |
| `flank_fore_lower` | 2 | ±30 to ±130 | -42 to 0 | 300 to 440 | 7,000 | Docking ports, fuel |
| `flank_mid_upper` | 2 | ±32 to ±162 | 0 to 46 | 170 to 300 | 8,200 | Fighter hangars along the great bay |
| `flank_mid_lower` | 2 | ±30 to ±162 | -48 to 0 | 170 to 300 | 8,400 | Vehicle decks |
| `shoulder_upper` | 2 | ±40 to ±190 | 0 to 56 | 50 to 170 | 9,600 | Fighter hangars, dorsal machinery slot |
| `shoulder_lower` | 2 | ±44 to ±190 | -52 to 0 | 50 to 170 | 9,000 | Troop quarters |
| `hangar_fore` | 1 | -34 to 34 | -10 to 40 | 300 to 575 | 6,400 | Forward half of the flight deck |
| `hangar_aft` | 1 | -44 to 44 | -10 to 50 | 56 to 300 | 7,900 | Aft half of the flight deck, launch control |
| `bay_door` | 2 | ±0 to ±49 | 20 to 56 | 59 to 593 | 5,500 | Half of the great dorsal door |
| `bay_hatch` | 2 | ±0 to ±32 | 38 to 46 | 200 to 288 | 1,800 | Half of the small hatch in the door |
| `bow_gate` | 1 | -18.5 to 18.5 | -7 to 20 | 573.6 to 575 | 1,700 | Blast gate of the bow opening |
| `mid_core_upper` | 1 | -58 to 58 | -10 to 62 | -130 to 56 | 15,000 | Flight control, main lifts |
| `mid_core_lower` | 1 | -58 to 58 | -30 to -10 | -130 to 56 | 7,300 | Hyperdrive, power lines |
| `ventral_bay` | 1 | -44 to 44 | -66 to -30 | -94 to 71 | 6,600 | Docking bay in the belly |
| `ventral_door` | 1 | -15 to 15 | -27 to -25 | -36 to 40 | 1,800 | Sliding door of the docking bay |
| `mid_flank_upper` | 2 | ±58 to ±185 | 0 to 58 | -46 to 50 | 7,700 | First heavy turret, waist machinery |
| `mid_flank_lower` | 2 | ±44 to ±185 | -52 to -16 | -130 to 50 | 9,000 | Stores, side hangar machinery |
| `side_hangar` | 2 | ±58 to ±132 | -16 to 24 | -122 to -46 | 3,400 | Side hangar |
| `side_door` | 2 | ±108.6 to ±110 | -12 to 19 | -115 to -52 | 1,700 | Blast door of the side hangar |
| `gun_deck` | 2 | ±58 to ±152 | 24 to 62 | -130 to -46 | 5,300 | Second heavy turret, capacitors |
| `aft_core_upper` | 1 | -58 to 58 | -10 to 62 | -330 to -130 | 16,000 | Gun deck reactor |
| `reactor` | 1 | -36 to 36 | -40 to -10 | -330 to -130 | 9,100 | Main reactor |
| `aft_inner_upper` | 2 | ±58 to ±130 | 0 to 58 | -335 to -130 | 8,600 | Third and fourth heavy turret |
| `aft_inner_lower` | 2 | ±36 to ±130 | -66 to 0 | -380 to -130 | 13,000 | Engine feeds, coolant |
| `wing_upper` | 2 | ±130 to ±287 | 0 to 42 | -335 to -130 | 12,000 | Wing machinery, point defence |
| `wing_lower` | 2 | ±130 to ±287 | -45 to 0 | -375 to -130 | 14,000 | Wing tanks, point defence |
| `ramp` | 1 | -16 to 16 | 60 to 136 | -165 to 14 | 6,100 | Lifts and cooling along the front of the tower |
| `tower_base` | 2 | ±16 to ±58 | 60 to 134 | -186 to -5 | 6,900 | Crew decks, tower machinery |
| `cross_deck` | 1 | -22 to 22 | 60 to 152 | -283 to -165 | 6,400 | Deck between the necks |
| `buttress` | 2 | ±22 to ±58 | 60 to 134 | -312 to -186 | 5,500 | Officers' decks, power for the necks |
| `neck` | 2 | ±22 to ±42 | 134 to 181 | -285 to -165 | 3,300 | Lifts and power lines to one bridge |
| `pod` | 2 | ±13 to ±51 | 181 to 210 | -212 to -138 | 3,200 | One of the two bridges: helm to port, fighter control to starboard |
| `dome` | 2 | ±11 to ±53 | 176 to 220 | -254 to -212 | 3,200 | One shield generator dome |
| `sensor_block` | 2 | ±16 to ±48 | 181 to 210 | -304 to -254 | 2,600 | Sensors, communications |
| `radiator` | 1 | -28 to 28 | 62 to 154 | -350 to -283 | 5,600 | Reactor radiators |
| `spine` | 1 | -28 to 28 | 8 to 90 | -537 to -350 | 8,700 | Power trunk to the engines |
| `fin` | 1 | -10 to 10 | -60 to 8 | -485 to -375 | 4,400 | Mount of the inner engines |
| `keel_aft` | 1 | -36 to 36 | -70 to -40 | -415 to -94 | 7,700 | Open keel trench: tanks, pipes, keel shield projector |
| `engine_inner` | 2 | ±30 to ±92 | -48 to 14 | -530 to -330 | 8,100 | Large inner engine, small engine beside the fin |
| `engine_outer` | 2 | ±92 to ±150 | -36 to 18 | -424 to -330 | 5,300 | Large outer engine |
| `engine_medium` | 2 | ±30 to ±64 | 22 to 56 | -448 to -330 | 4,300 | Medium engine beside the spine |
| `engine_small` | 2 | ±86 to ±114 | 18 to 40 | -356 to -325 | 3,600 | Small engine under the deck |
<!-- zones:end -->

![components](../../../images/venator/2026-12-23%20components.png)

*2026-12-23: the 80 components in the ship viewer.*

## Shape recipe

[model.py](../../../../data/ships/venator/model.py), 2.5 million triangles.

- **Planes.** Each half of the deck is two flat planes that meet in a crease, and so is each half of the belly. Everything else stands on these, so heights and depths agree everywhere.
- **Cladding.** Plates of uneven size with thin seams, thicker second plates, frames, hatches and clutter in groups, not spread evenly.
- **Edge.** Between deck and belly runs a trench of tanks, pipes, ribs and dark rooms with windows. The wings are open in front and behind and show their machinery.
- **Flight deck.** Ribbed walls with light panels, dashed deck lights, a control room and inner gate at the aft end, all really there and seen only when the doors open.
- **Tower.** Wedge with side fins and radiators, two ribbed necks, a bridge between them, two pods with window bands, sensor domes and masts.
- **Belly.** Keel trench with pipes, docking bay with its door, radiators.
- **Light sources.** 37 lamps in `ship.json` light the flight deck, side hangars, bay, engine rooms and tower. Those of a hangar shine out only as far as its doors are open ([lamps](../../../01-engine/rendering/lighting/many-lights.md#lamps-on-ships)).

![engines](../../../images/venator/2026-12-23%20engines%20and%20tower.png)

*2026-12-23: engines, spine and tower.*

## Combat character

- A carrier with real guns. Shields 215,000 a side against a Star Destroyer's 300,000, hull 310,000 against 940,000, armour 350 mm against 500.
- With guns alone it lost all eight duels with a Star Destroyer, after five minutes or so. Since the Star Destroyer got a harder core on 2026-12-24 its fighters no longer turn that: it lost all eight with them too, after three and a half to five minutes.
- Weak points: the two shield domes on top of the pods, and the flight deck while it is open. Whatever comes through the doors hits the hull from inside.
- A door that is shot off leaves its opening free for good, and the hangar goes on.

![port bow](../../../images/venator/2026-12-23%20from%20the%20port%20bow.png)

*2026-12-23: from the bow.*

## Build steps

1. [x] M2: Hull, tower, engines, turrets, 80 zones, flight and weapons.
2. [x] M3: Four hangars with doors, hatch, lamps, torpedo tubes.
3. M6: Republic fighters of its own, and craft that can be seen standing on the flight deck.
4. M10: Final materials, crew-sized detail on the flight deck.

## Sources

- [Fractalsponge: Venator-class Star Destroyer](https://fractalsponge.net/venator-class-star-destroyer/) by Ansel Hsiao, named by the user: all pictures looked at for proportions and detail. Nothing was copied, and no model was downloaded.
- [Archivum: Venator-class Star Destroyer](https://starwars.archivum.wiki/article/Venator-class_Star_Destroyer): size, armament, hangars.
