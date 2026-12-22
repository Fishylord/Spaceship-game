# M1: First flight

Needs: M0. Back to the [roadmap](README.md).

## Goal

You fly one box-shaped X-wing with real mass, four real engines and eight thruster blocks. It should already feel good with grey boxes. If it does not, better graphics will not fix it.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Ship file loading, mass and inertia, 64-bit movement, rotation | Free-spin and momentum tests pass headless |
| B | Engines, thrusters, flight computer, X-wing handling | Measured acceleration and turn rates match the [handling table](../02-simulation/flight/handling-profiles.md#derived-figures) within 5% |
| C | Simple drawing, chase and cockpit cameras, mouse and keyboard | You can fly it |
| D | Pause, step, 0.05× to 16× speed, record and replay | A replay matches bit for bit |
| E | Inspector panel with a kill button for each engine | The exit test below |

## Exit test

- With rotation assist off, destroying one of the four engines turns the ship. With it on, the flight computer holds the nose steady and the ship loses acceleration.
- A recorded five-minute flight replays to the same hash with 1 and with 12 worker threads.
- Input to screen is measured. The estimate is about 25 ms.

### Result, 2026-12-22

| Check | Result |
| --- | --- |
| Engine out, assist off | Yaw 1.51 and pitch 1.10 rad/s²: the ship tumbles |
| Engine out, assist on | 45 instead of 60 m/s²; the nose moves 0.23° and holds |
| Five-minute replay | 300 s of random flying, 1,716 commands: every state check matches with 1 and with 12 workers |
| Key to finished picture | 9.2 ms median, 11.1 ms for 95%, at 180 pictures a second. Showing it on the monitor comes on top: up to 5.6 ms plus the monitor's own delay, which was not measured |
| 1,600 m ship at 300 km and 1 AU | Position noise under 1e-11 m |

Still open: whether it feels good. Only flying it can tell.

## Risks

- **Feel.** Plan several rounds of tuning in stage C. Every handling value reloads while flying.
- **Jolt with very large bodies.** Run the capital stability test now, with a plain 1,600 m box, long before the real ship exists.

## Needs from you

Your hands. Fly it, and say what feels wrong. This is the one thing no automated test can judge.

## Tasks

<!-- steps:start -->
30 of 30 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Command system](../01-engine/ai-access/command-system.md)
  - [x] Input bindings and UI submit commands.
- [MCP server](../01-engine/ai-access/mcp-server.md)
  - [x] `game_wait`, `game_events`, restart and restore.
- [Observation](../01-engine/ai-access/observation.md)
  - [x] Separate agent view, camera forms, `query.sample`, `perf.report`.
- [Testing](../01-engine/ai-access/testing.md)
  - [x] Determinism and replay checks; failure replays.
- [App loop and jobs](../01-engine/core/app-loop-and-jobs.md)
  - [x] Triple-buffered snapshot, event queue, render thread with interpolation.
  - [x] Own-ship extrapolation, late input read, latency timestamps.
- [Determinism and replay](../01-engine/core/determinism-and-replay.md)
  - [x] Snapshot save and load, including Jolt; replay file; M1 exit test.
- [Entities and reflection](../01-engine/core/entities-and-reflection.md)
  - [x] Inspector panel from reflection; binary snapshot runs.
- [Engines, shields and re-entry](../01-engine/rendering/effects/engines-and-shields.md)
  - [x] Simple additive plume and RCS puffs per thruster.
- [Renderer architecture](../01-engine/rendering/renderer-architecture.md)
  - [x] Simple forward drawing, thrown away in M2: box hulls, a starfield, a distance grid and one directional light, so there is something to fly.

### Simulation

- [Zones, components and parts](../02-simulation/defence-damage/ship-structure.md)
  - [x] Read zones from the layout file; use them for mass, inertia and collision boxes.
- [Flight computer](../02-simulation/flight/flight-computer.md)
  - [x] Rate and velocity loops, allocator, throttle and turn commands.
  - [x] Assist switches and saturation query.
- [Handling profiles](../02-simulation/flight/handling-profiles.md)
  - [x] Profile loading and X-wing values.
- [Propulsion](../02-simulation/flight/propulsion.md)
  - [x] Engine and thruster components, response model, force output.
  - [x] Torquers and fuel burn with mass update.
- [Rigid body and inertia](../02-simulation/flight/rigid-body-and-inertia.md)
  - [x] Mass sums and tensor from a ship file; query it.
  - [x] Jolt body with the settings above, force sink, 64-bit translation and the contact read-back.
  - [x] Midpoint rotation and the free-spin test.

### World

- [Scale and frames](../03-world/space/scale-and-frames.md)
  - [x] f64 `Transform`, sim-owned velocity, Jolt defaults overridden.

### Control

- [Camera](../04-control/piloting/camera.md)
  - [x] chase, cockpit, free, `set_view` for screenshots.
- [Flying fighters](../04-control/piloting/flying-fighters.md)
  - [x] throttle, strafe, roll, drift, decoupled.
- [Input and bindings](../04-control/piloting/input-and-bindings.md)
  - [x] actions, bindings files, keyboard and mouse, aim-to-point.
  - [x] `input.inject` and lint.
- [Time control](../04-control/time-control.md)
  - [x] pause, step, speed, achieved-speed readout.
  - [x] command recording and replay with hashes.
- [Ship inspector](../04-control/ui/ship-inspector.md)
  - [x] developer panel in ImGui listing engines, with kill buttons.
- [UI framework](../04-control/ui/ui-framework.md)
  - [x] NVRHI render interface, basic features; inspector panel.

### Content

- [Ship file format](../05-content/ship-file-format.md)
  - [x] parse, unit conversion, `at`, `mirror`, engines and thrusters; errors E001, E002, E104.
- [T-65B X-wing](../05-content/ships/star-wars/x-wing.md)
  - [x] ship file with 4 engines and 8 RCS blocks; box hull with correct mass. Test: remove one engine and the ship yaws and pitches.
<!-- steps:end -->
