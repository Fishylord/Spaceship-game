# Vision

A private, single-machine space combat simulator. Ships from Star Wars and Warhammer 40,000 are built at true size, with every engine, gun, turret, reactor and shield working as a separate part. The player can fly one fighter by hand, command a whole fleet, or watch AI fight, and move between those at any moment.

## What the player can do

1. **Fly.** Take direct control of any fighter, drone, corvette or capital ship. Feel its mass, its engine strength and its limits.
2. **Command.** Draw formations, set orientations, plan coordinated moves on a timeline, then watch the plan run.
3. **Delegate.** Give any ship, squadron, turret group or whole fleet to AI, and take it back instantly without a jump or a pause.
4. **Control time.** Pause, step one tick, run slow motion or fast forward, rewind and replay.
5. **Go anywhere.** Fight in open space, inside asteroid fields, in orbit, through an atmosphere and metres above the ground, with no loading screens.

## What Claude can do

The engine is built so that an AI agent can work on it directly. Claude can do everything the player can do, plus build, inspect, test, photograph and change the running game, through one documented interface. See [architecture](architecture.md#one-command-path).

## Quality bar

Simulation depth and image quality come first. Optimisation exists to protect them, not to replace them.

| Measure | Floor | Goal |
| --- | --- | --- |
| Frame rate, typical battle (scene R3) | 60 fps | 144 fps or more |
| Frame rate, stress battle (scene R4) | 60 fps | 100 fps |
| Frame rate, low over a planet (scene R6) | 60 fps | 100 fps |
| Output | 2560 × 1440, DLSS Quality | 2560 × 1440, DLAA in small scenes (R1 and R2) |
| Simulation | 60 ticks a second, never dropped to save frames | R4 at 4× speed in real time, which needs ticks under 4.2 ms; the 4 ms budget leaves almost no margin |

Frame generation never counts towards these numbers.

The reference PC is the only supported PC: RTX 5080 (16 GB), Ryzen 7 9800X3D (8 cores, 16 threads), 32 GB RAM, Windows 11, one 2560 × 1440 display at 180 Hz.

## Out of scope

- Public release, store builds, other graphics cards, consoles.
- Multiplayer. The deterministic command stream keeps it possible, but no work is planned.
- Walking around ship interiors. Bridges and hangars are modelled where a camera can see them.
- Extracting models or audio from other games. Everything is made from scratch.

Replicas of licensed ships are for private use only. Do not publish builds, models or footage without revisiting this.
