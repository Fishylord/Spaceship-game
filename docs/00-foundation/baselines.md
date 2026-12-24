# Shared baselines

Starting numbers that several documents depend on. Use these exact values, or derive from them. They are tuned guesses unless a source is named, and the owning document may refine them later.

## Ship classes

Combat values, with the flight computer's assist on. "Time to turn" is the time to reach the full turn rate from rest.

| Ship | Length | Mass | Forward acceleration | Assist speed limit | Pitch rate | Time to turn |
| --- | --- | --- | --- | --- | --- | --- |
| TIE fighter | see its ship page | 9 t (estimate) | 70 m/s² | 420 m/s | 110°/s | 0.3 s |
| T-65B X-wing | 12.5 m | 10 t (listed) | 60 m/s² | 400 m/s | 90°/s | 0.4 s |
| Millennium Falcon | 34.75 m | 100 t (estimate) | 50 m/s² | 380 m/s | 50°/s | 0.8 s |
| Fury interceptor | 65 m | 400 t (estimate) | 45 m/s² | 350 m/s | 45°/s | 0.8 s |
| CR90 corvette | 150 m | 10,000 t (estimate) | 25 m/s² | 250 m/s | 12°/s | 3 s |
| Sword frigate | 1,600 m | 6 million t (reported) | 10 m/s² | 180 m/s | 2°/s | 8 s |
| Imperial I Star Destroyer | 1,600 m | 40 million t (estimate) | 8 m/s² | 120 m/s | 1.5°/s | 12 s |
| Lunar-class cruiser | 5,000 m | 28 million t (listed) | 5 m/s² | 100 m/s | 0.6°/s | 20 s |

- Reverse, sideways and vertical acceleration are 50% of forward for fighters and 25% for ships of 150 m or more, unless a handling profile says otherwise.
- Fighters do use that exception: they get upward thrust of 1.33 to 2 times forward, so they can pull through turns like aircraft. Yaw and roll rates are also set there. See [handling profiles](../02-simulation/flight/handling-profiles.md#profiles).
- Ships of 150 m or more cannot hold themselves up in 1 g on thrust. Star Wars ships use repulsorlifts; 40k capital ships stay in orbit.
- With assist off there is no speed limit, only acceleration.

## Weapons

The id is the name used in ship files and rules. No other spelling is allowed.

| Weapon | Id | Shot speed | Effective range | Damage per shot | Interval |
| --- | --- | --- | --- | --- | --- |
| Fighter laser cannon | `fighter_laser` | 1,500 m/s | 2.5 km | 10 | 0.25 s per barrel |
| Falcon quad laser | `quad_laser` | 1,500 m/s | 3 km | 15 | 0.25 s per barrel |
| Light blaster (Falcon Ax-108) | `blaster_light` | 1,000 m/s | 0.5 km | 2 | 0.2 s |
| Light and medium turbolaser | `turbolaser_light` | 2,500 m/s | 8 km | 150 | 1.5 s per barrel |
| XX-9 battery (Star Destroyer, 60 mounts) | `turbolaser_battery` | 2,500 m/s | 8 km | 150 | 3 s per barrel, 2 barrels in turn |
| Heavy turbolaser turret | `turbolaser_heavy` | 3,000 m/s | 15 km | 1,500 | 4 s per barrel |
| Ion cannon | `ion_cannon` | 2,500 m/s | 10 km | 1,000 ion | 5 s per barrel |
| Proton torpedo | `proton_torpedo` | 1,020 m/s, guided | 7.5 km | 700 | 1.5 s |
| Concussion missile | `concussion_missile` | 1,360 m/s, guided | 6.5 km | 320 | 1 s |
| Point defence gun | `pd_gun` | 1,800 m/s | 3 km | 8 | 0.1 s |
| Lascannon (Fury) | `lascannon` | 2,500 m/s | 4 km | 60 | 1 s per barrel |
| Laser battery (Sword) | `laser_battery` | 3,000 m/s | 12 km | 1,000 | 4 s per barrel |
| Macrocannon shell | `macrocannon` | 2,000 m/s | 20 km | 4,000 | salvo every 12 s |
| Lance | `lance` | instant beam | 18 km | 6,000 per second for 2 s | 25 s |
| Fury missile | `fury_missile` | 1,190 m/s, guided | 7.5 km | 680 | 1.2 s |
| Heavy proton torpedo (Mon Calamari) | `heavy_torpedo` | 950 m/s, guided | 20 km | 9,000 | 130 s per tube |
| Plasma torpedo (Lunar) | `plasma_torpedo` | 800 m/s, guided | 23 km | 20,000 | 150 s per tube |
| Assault concussion missile (Victory) | `assault_missile` | 900 m/s, guided | 24 km | 1,320 | 240 s per tube |

The source calls the XX-9 a "heavy" battery. It gets its own row because 60 of them at full heavy-turret strength would multiply the ship's firepower about seven times and break the fight lengths below. The Falcon, Fury and Sword weapon rows are estimates that no balance model has tested.

Damage is an abstract unit. The anchor is one fighter laser bolt = 10. Ion damage disables components and does not remove hull.

## Time to kill

Shield, armour and component strength are set so that these fights last about this long. This table is the balance target; individual strengths are derived from it.

| Fight | Target length |
| --- | --- |
| X-wing against TIE, equal pilots | 30 to 90 s |
| 12 X-wings against 1 CR90 | 3 to 5 min |
| Star Destroyer against 1 CR90, at 8 km | 1 to 2 min |
| Star Destroyer against Star Destroyer, at 10 km | 8 to 12 min |
| Lunar cruiser against Star Destroyer, at 10 km | 8 to 15 min, either side can win |

## Published facts

Values from sources already read. Cite them as listed.

| Ship | Facts | Source |
| --- | --- | --- |
| T-65B X-wing | 12.5 × 11 × 4.4 m, 4 engines (Incom 4L4), listed 3,700 G, 4 laser cannons, 2 launchers with 6 torpedoes, 1 pilot and 1 astromech. StarWars.com gives 13.4 m | [Archivum](https://starwars.archivum.wiki/article/T-65B_X-wing_starfighter), [StarWars.com](https://www.starwars.com/databank/x-wing-starfighter) |
| Millennium Falcon | 34.75 × 25.61 × 7.8 m, 2 engines, 2 quad lasers (top and bottom), 2 missile tubes with 4 each, 1 blaster cannon | [Archivum](https://starwars.archivum.wiki/article/Millennium_Falcon) |
| CR90 corvette | 150 × 48.6 × 32.6 m, 11 engines, listed 2,100 G, 2 twin turbolaser turrets (top and bottom), 4 single turbolasers (2 each side), crew 30 to 165 | [Archivum](https://starwars.archivum.wiki/article/CR90_corvette) |
| Imperial I Star Destroyer | 1,600 × 985 × 455 m, 3 main and 4 emergency engines, 60 turbolaser batteries, 60 ion cannons, 6 twin heavy turbolaser turrets, 2 twin heavy ion turrets, 2 quad heavy turbolasers, 3 triple medium turbolasers, 2 medium turbolasers, 10 tractor beams, 2 shield domes, crew 37,085 | [Archivum](https://starwars.archivum.wiki/article/Imperial_I-class_Star_Destroyer) |
| Lunar-class cruiser | 5 km × 0.8 km, 28 million tonnes, crew about 95,000, 2.5 G. Weapon and lance batteries on each side, prow torpedoes. Counts not found | [Lexicanum](https://wh40k.lexicanum.com/wiki/Lunar_Cruiser_Cruiser), from a search excerpt |
| Fury interceptor | 60 to 70 m, pilot, navigator and gunner, banks of lascannon and missile bays | [Lexicanum](https://wh40k.lexicanum.com/wiki/Fury_interceptor), from a search excerpt |
