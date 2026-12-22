# Architecture

Four layers, each only allowed to know about the ones below it. The simulation knows nothing about graphics, and everything that changes the world goes through one command path.

```text
game.exe  (window, player UI, camera)          headless.exe  (tests, balance runs, no window)
   |                                                |
   +---------------------+--------------------------+
                         |
                 access layer      command registry, queries, events, MCP server, replay
                         |
        +----------------+----------------+
        |                                 |
   sim library                       engine library
   ships, weapons, physics,          rendering, audio, UI, input,
   planets, AI, orders               assets, jobs, hot reload
   (no graphics, no window)          (reads snapshots, never writes sim state)
        |                                 |
        +----------------+----------------+
                         |
                    base library     maths, reflection, ids, logging, files, random numbers
```

## Modules

| Module | Contains | Must not contain |
| --- | --- | --- |
| `base` | Maths, reflection, ids, logging, file watching, random streams | Game rules |
| `sim` | Components, systems, rules, AI, orders, planets as physics | Graphics, audio, window, wall-clock time |
| `access` | Command registry, queries, event log, replay, and the local pipe that the MCP server connects to | Game rules |
| `engine` | Renderer, audio, player UI, input devices, asset loading | Any write to sim state |
| `game` | Camera, HUD, tactical view, planning view | Rules that also matter to headless runs |
| `headless` | Scenario runner, simulation tests, balance batches, simulation benchmarks | Graphics, UI or a window |

## One command path

This rule makes the engine AI-first: **if it cannot be done through a command, the feature is not finished.**

- A **command** is a typed struct with a name such as `helm.set_throttle`. Registering it produces its JSON schema, its help text, its UI binding, its script function and its MCP tool, all from one definition.
- Keyboard, gamepad, UI buttons, AI captains, Luau scripts, replays and Claude all submit the same commands.
- Commands come in two kinds. **Sim commands** change the world, are stamped with a tick, recorded and replayed. **Host commands** (`sim`, `camera`, `ui`, `input`, `render`, `audio`, `asset`, `data`, `test`, `perf`, `cmd`, `query`, `event`) change only the program around it, take effect at once and never enter the state hash.
- While paused, sim commands are stamped for the next tick and shown as pending. Host commands still work.
- A **query** reads state by path, such as `/ships/isd_01/turrets/dorsal_07`. Queries never change anything.
- An **event** records what happened, such as `damage.component_destroyed`. Events are logged with their tick, so "why did this ship explode" has an answer.
- Every component and command field is registered with the reflection system. That one registration drives JSON, the inspector, queries, documentation and undo.

Claude works through these:

| Need | How |
| --- | --- |
| See the game | `render.screenshot`, plus debug views (normals, overdraw, shadow, heat, firing arcs) |
| See the state | Queries, event log, per-system timing |
| Change the game | Commands, ship files, Luau scripts, shaders, all hot-reloaded |
| Prove a change works | Headless scenarios with pass or fail assertions, replay hashes, image comparison |
| Undo a mistake | World snapshots, replay to an earlier tick |

## The tick

The simulation runs at a fixed 60 ticks a second. Slower systems run on dividers of that rate. Rendering is separate: it interpolates between the last two snapshots and runs as fast as it can.

Order inside one tick:

1. Apply commands stamped for this tick.
2. Run AI and orders (10 Hz, spread across ticks by entity id).
3. Run flight computers: turn intent into engine and thruster settings.
4. Run power, heat and shield recharge (10 Hz).
5. Gather forces: engines, gravity, aerodynamics.
6. Move ships in 64-bit, then let Jolt find and resolve contacts.
7. Aim turrets (60 Hz), choose targets (10 Hz), fire.
8. Move projectiles, guided weapons and beams with swept tests.
9. Apply damage, then failures and chain effects.
10. Write events and the snapshot for rendering.
11. Hash the state (every 60 ticks, or every tick in tests).

**The camera never affects the simulation.** Detail may drop with distance to the nearest enemy or with contact risk, never with what is on screen. Otherwise replays break.

## Determinism

The same build, start state and commands give the same result, bit for bit, on this PC. That requires seeded random streams per entity, fixed iteration order, no wall-clock reads inside `sim`, precise floating-point mode, and Jolt's deterministic mode. The state hash proves it in every test.

## Who is in control

This model is shared by flight, weapons, AI, UI and Claude, and must not be reinvented in any of them.

Control has five scopes: `fleet` > `group` > `ship` > `station` > `mount`. The stations are `helm`, `weapons`, `power`, `sensors` and `hangar`. A mount is one turret or launcher.

Each scope has a `ControlAuthority` holding one controller:

| Controller | Meaning |
| --- | --- |
| `ai` | The built-in captain, pilot or gunner |
| `player` | Direct human input |
| `script` | A Luau scenario or tactic |
| `agent` | Claude, through MCP |
| `none` | Drifts, or holds its last setting |

Rules:

- The narrowest claim wins. The player can hold `helm` while AI keeps `weapons`.
- One claim can list several mounts, so a turret group is taken in a single step.
- `script` and `agent` cannot take a scope the player holds unless the player has allowed it.
- `control.take` works at once. The AI keeps computing in the background, but its output is ignored.
- `control.release` hands back to the previous controller, which resumes its order queue from the ship's current state. Helm output blends over 0.5 seconds.
- All controllers produce the same intents (`HelmIntent`, `WeaponIntent`, `PowerIntent`, `SensorIntent`, `HangarIntent`). Physics cannot tell who is flying.
- `HelmIntent` can carry either turn rates or a point to aim at. The flight computer follows an aim point at 60 Hz, so a pilot AI thinking at 10 Hz can still hold a gunsight on target.

Orders have a rank too: `player` > `agent` > `script` > plan > `ai`. A lower rank cannot replace a higher one's active order and gets `order.rejected` with the reason `higher_authority`. Details are in [orders](../04-control/fleet/orders.md).

Orders flow down: `Plan` → `FleetOrder` → `GroupOrder` → `ShipOrder` → station intents → engines and turrets.

## Repository layout

```text
base/  sim/  access/  engine/  game/  headless/   C++ source
shaders/            shader source, hot-reloaded
data/ships/         one folder per ship: ship file, source sheet, hull recipe
data/rules/         weapon, shield and faction rules
data/formations/    formation shapes
data/plans/         saved battle plans
data/textures/      texture recipes
data/audio/         sound recipes
data/scenarios/     battles and tests, in Luau
data/ui/            player UI layouts and styles
data/input/         control bindings
tools/              Blender scripts, importers, doc checks
tools/mcp/          MCP server that Claude Code starts; talks to the game over a local pipe
tests/              unit tests, scenario tests, reference images
docs/               this folder
runs/               outputs: screenshots, logs, benchmarks (not kept in git)
.mcp.json           tells Claude Code how to start the MCP server
```

Tests that need pictures, UI or graphics timings run through `game.exe --offscreen`, which renders to a hidden target with no visible window. Everything else runs through `headless.exe`.

Everything a person or Claude edits is text. Binary files are only built outputs or generated textures and meshes, and each has a text recipe that recreates it.
