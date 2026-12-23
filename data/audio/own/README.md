# Your own clips

Put a sound file here, named like the sound it should be, and it takes the place of the built-in one. The running game picks it up within a second or two.

- `turbolaser_heavy.wav`, or several that take turns: `turbolaser_heavy 1.wav`, `turbolaser_heavy 2.mp3` ...
- WAV, MP3, FLAC and M4A work. Silence at both ends is cut off, and all are made equally loud.
- Engine sounds should be steady, a few seconds or longer; the game loops them.

| Name | Used for |
| --- | --- |
| `laser_fighter`, `laser_tie`, `laser_quad` | X-wing cannons, TIE cannons, the Falcon's quad guns |
| `turbolaser_light`, `turbolaser`, `turbolaser_heavy` | Turbolasers, small to big |
| `ion_cannon`, `ion_heavy` | Ion cannons |
| `torpedo_launch`, `missile_launch`, `great_torpedo_launch` | Launches |
| `engine_x_wing`, `engine_tie`, `engine_falcon`, `engine_corvette`, `engine_star_destroyer`, `engine_venator`, `engine_mon_calamari` | Engines |
| `macrocannon`, `lance`, `laser_battery`, `defence_gun`, `lascannon`, `plasma_cannon`, `autocannon`, `cannon`, `flak`, `engine_fury`, `engine_gothic` | Warhammer 40k and other guns |
| `doors_opening`, `doors_shut` | Hangar doors of your ship |
| `explosion_small`, `explosion`, `explosion_large`, `explosion_huge`, `shield_hit`, `shield_hit_big`, `hull_hit`, `hull_hit_big`, `ricochet`, `own_hull` | Hits |

Every name is in `data/audio/sounds.json`. Files in this folder are never put into git: they stay on this computer.
