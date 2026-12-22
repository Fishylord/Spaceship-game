# M0: Foundation

Needs: none. Back to the [roadmap](README.md).

## Goal

An empty window that Claude can fully operate. There is nothing to play yet. Everything later is built and checked through this path, so it comes first.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Build scripts, presets, library list, empty game and headless programs | One script builds both from a clean folder |
| B | Reflection, commands, queries, event log, undo | A command sent from a test changes a value, and undo restores it |
| C | Fixed tick, job pool, repeatable random numbers, state hash | Two headless runs give the same hash |
| D | Window, graphics device, shader compile and reload, render graph, screenshot | A coloured triangle changes when its shader file is saved |
| E | Local pipe and MCP server | The exit test below |

## Exit test

From a new Claude Code session: start the game, find a command by searching, run it, read the changed value back, take a screenshot, rebuild, restart, and confirm the state came back.

## Risks

- **Library versions that do not build together.** Build all of them in stage A, with nothing else in the way. Jolt's vcpkg package lacks the double-precision option, so it needs our own small package recipe.
- **MCP SDK on Python 3.14** is unconfirmed. If it fails, use a separate Python 3.13 for the server only.

## Needs from you

- Permission to download vcpkg (Microsoft's free C++ library manager) to `C:\dev\vcpkg` and, through it, the libraries and the Slang shader compiler. Built libraries land in the project's `build` folder. CMake, Ninja, the C++ compiler and the Direct3D 12 SDK are already on the PC, and the Vulkan SDK is not needed ([D-003](../00-foundation/decisions.md)).

## Tasks

<!-- steps:start -->
0 of 19 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Command system](../01-engine/ai-access/command-system.md)
  - [ ] Registry, validation, queue with tick stamping, `cmd.search`, `cmd.describe`.
  - [ ] Errors with suggestions, `dry_run`, batch.
  - [ ] Undo and redo.
- [MCP server](../01-engine/ai-access/mcp-server.md)
  - [ ] Pipe endpoint in `access/`; bridge with `game_process`, `game_run`, `game_query`, `game_look`.
  - [ ] Search, describe, structured errors, `.mcp.json`.
- [Observation](../01-engine/ai-access/observation.md)
  - [ ] Window screenshot, `query.get`, event log.
- [Testing](../01-engine/ai-access/testing.md)
  - [ ] `tests.exe`, scenario runner, `expect`, `check.ps1`.
- [App loop and jobs](../01-engine/core/app-loop-and-jobs.md)
  - [ ] Main and sim threads, fixed tick with accumulator, headless loop.
  - [ ] enkiTS pool with three priorities; parallel loop helper with ordered merge.
- [Build and hot reload](../01-engine/core/build-and-hot-reload.md)
  - [ ] `bootstrap.ps1`, `dev.ps1`, presets, `vcpkg.json`, empty app and headless targets.
  - [ ] File watcher, data reload, snapshot-on-exit and restore.
- [Determinism and replay](../01-engine/core/determinism-and-replay.md)
  - [ ] Counter-based random, state hash, command log in headless.
- [Entities and reflection](../01-engine/core/entities-and-reflection.md)
  - [ ] Type registry, scalar and vector fields, JSON round trip.
  - [ ] Command registration, schema output, path index, queries.
  - [ ] `Tx` and undo.
- [Rendering performance](../01-engine/rendering/performance.md)
  - [ ] Pass timers and memory accounting.
- [Renderer architecture](../01-engine/rendering/renderer-architecture.md)
  - [ ] Window, device, swapchain, NVRHI validation, Slang compile and hot reload, screenshot readback.
  - [ ] Render graph with markers, timers and the crash JSON.

### Control

- [UI framework](../04-control/ui/ui-framework.md)
  - [ ] ImGui and `render.screenshot`.
<!-- steps:end -->
