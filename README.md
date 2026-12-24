# Spaceship Game

A private spaceship simulation on its own engine: every engine, gun and turret simulated, and everything operable by Claude.

- **What it will be, and how:** [master documents](docs/README.md)
- **How far it is:** the [roadmap](docs/06-roadmap/README.md), or the board in `board/index.html` (`python tools/check_docs.py --write` refreshes both)

## Build and run

```powershell
tools\bootstrap.ps1            # once on a new PC: fetches the library manager
tools\dev.ps1                  # builds; the first time also builds the libraries, about 7 minutes
C:\b\ssg\dev\bin\game.exe      # fly an X-wing on the second monitor (--main-screen for the main one); Alt+F4 closes it
tools\models.ps1               # builds the ship models with Blender, about 2 minutes; name a ship to build only that one
tools\add_ship.ps1 -Model my.glb -Id my_ship -LengthM 20    # makes a ship out of a 3D model
tools\check.ps1                # builds, runs every test and prints one summary, about a minute
```

If PowerShell refuses to run scripts, put `powershell -ExecutionPolicy Bypass -File` in front.

## Flying

The mouse aims and the nose follows. `Left Shift` goes faster, `Left Ctrl` slower and then backwards, `W` `S` nose up and down, `A` `D` turn left and right, left and right arrow slide, `Q` `E` roll, left mouse button fires, `K` switches fire adjustment, `G` takes the next weapon, `T` locks the ship nearest to where you look, `F` launches a torpedo or missile, `L` asks to land for repairs and new ammunition, `H` sends a carrier's fighters out or calls them home, right mouse button is the gunsight (wheel to magnify), `B` drift while held, `V` decoupled, `C` cockpit or chase view.
`P` pauses, `-` and `=` change the speed of time, `Caps Lock` frees the mouse for the squadron panel of a carrier, `F7` moves you to the next ship, also the Star Destroyer, `F5` opens the ship inspector with a Destroy button for each engine, `F8` opens the ship viewer (real view, components, hit shape), `F9` opens the battle screen (add ships, set teams and how their pilots behave, start, watch, fly), `Esc` frees the mouse, and `F1` shows every key.
On a ship with turrets (`F7` to the Star Destroyer) the mouse points the turrets and the keys steer. One ring shows how many point at the mark and how far each kind has reloaded, and the wheel moves the view closer or farther. `G` chooses which turrets follow you, `Y` sets which turrets choose targets themselves (none, those you are not using, all), `Left Alt` looks round without moving them.

- Command: `Tab` shows the battle from above ([explained here](docs/04-control/ui/tactical-view.md)). Click ships, press `M`, click a place, point the bow, click again. The right button moves, attacks or protects at once. `Switch` at the top left changes between spectator command (everything) and player command (one team).
- Battles: `F9`, or a scene file in `data/scenes` ([explained here](docs/04-control/ui/battle-screen.md)). Teams and their colours are in `data/battle.json`, damage between ship classes, whom each kind of gun prefers, missiles and pilot behaviour are `classes`, `roles`, `missiles` and `pilots` in `data/weapons.json`.
- Sound: `F2` sets how loud everything is, `F3` turns it off. Every sound is a recipe in `data/audio/sounds.json` ([explained here](docs/01-engine/audio.md)); saving the file changes it in the running game.
- Each ship is one folder in `data/ships`: [adding a ship](docs/05-content/asset-pipeline/adding-a-ship.md).
- Weapons, damage types, heat, fire adjustment and how shields rip and heal (`shield_net`, [explained here](docs/02-simulation/defence-damage/shields/shield-net.md)) are in `data/weapons.json`. How much shield a ship has per square metre is `per_m2` in its `layout.json`.
- What hulls are made of is in `data/materials.json`; reinforced sides, shield projectors and reactors are in each `layout.json`; how ships burst and break is `hull` in `data/weapons.json` ([explained here](docs/02-simulation/defence-damage/materials-and-marks.md)).
- Handling values are in `data/ships/x_wing_t65b/ship.json` and keys in `data/input/`. Saving either changes the running game.
- The last flight is kept in `runs/replays/last_flight.sgreplay`. `headless.exe --replay <file>` checks that it still gives the same result.

## With Claude

Open this folder in Claude Code and approve the `ssg` server when asked. Claude can then start the game, look at it, change it and rebuild it. Files in `data/` and `shaders/` apply to the running game as soon as they are saved.

## Folders

| Folder | Holds |
| --- | --- |
| `base` | Maths, files, jobs, random numbers, reflection |
| `sim` | The simulated world. No graphics, windows or real time |
| `access` | Commands, queries, undo, scripts, replay and the pipe that Claude uses |
| `engine` | Window, Direct3D 12, shaders, cameras, keys, screens |
| `game`, `headless`, `tests` | The three programs |
| `data`, `shaders` | Ship files, keys, screens, starting scene, scenarios, shaders |
| `tools` | Build, checks, MCP server |
| `runs` | Logs, screenshots and snapshots, not in git |
