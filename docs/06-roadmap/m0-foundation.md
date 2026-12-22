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

`python tools/mcp/test_server.py` runs it by speaking to the MCP server exactly as Claude Code does. It passes as of 2026-12-22, together with every other check in `tools/check.ps1`. Still open: the first connection from a new Claude Code session, which asks the user to approve the server.

## Risks

- **Library versions that do not build together.** Build all of them in stage A, with nothing else in the way. Jolt's vcpkg package lacks the double-precision option, so it needs our own small package recipe.
- **Direct3D's own debug layer** only works once the Windows optional feature "Graphics Tools" is installed ([renderer](../01-engine/rendering/renderer-architecture.md#crash-diagnosis-an-agent-can-read)). Until then only NVRHI's checks run.

## Needs from you

- Given on 2026-12-22: permission to download vcpkg (Microsoft's free C++ library manager) to `C:\dev\vcpkg` and, through it, the libraries and the Slang shader compiler. Built libraries land in `C:\b\ssg`. CMake, Ninja, the C++ compiler and the Direct3D 12 SDK are already on the PC, and the Vulkan SDK is not needed ([D-003](../00-foundation/decisions.md)).

## Tasks

<!-- steps:start -->
19 of 19 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Command system](../01-engine/ai-access/command-system.md)
  - [x] Registry, validation, queue with tick stamping, `cmd.search`, `cmd.describe`.
  - [x] Errors with suggestions, `dry_run`, batch.
  - [x] Undo and redo.
- [MCP server](../01-engine/ai-access/mcp-server.md)
  - [x] Pipe endpoint in `access/`; bridge with `game_process`, `game_run`, `game_query`, `game_look`.
  - [x] Search, describe, structured errors, `.mcp.json`.
- [Observation](../01-engine/ai-access/observation.md)
  - [x] Window screenshot, `query.get`, event log.
- [Testing](../01-engine/ai-access/testing.md)
  - [x] `tests.exe`, scenario runner, `expect`, `check.ps1`.
- [App loop and jobs](../01-engine/core/app-loop-and-jobs.md)
  - [x] Main and sim threads, fixed tick with accumulator, headless loop.
  - [x] enkiTS pool with three priorities; parallel loop helper with ordered merge.
- [Build and hot reload](../01-engine/core/build-and-hot-reload.md)
  - [x] `bootstrap.ps1`, `dev.ps1`, presets, `vcpkg.json`, empty app and headless targets.
  - [x] File watcher, data reload, snapshot-on-exit and restore.
- [Determinism and replay](../01-engine/core/determinism-and-replay.md)
  - [x] Counter-based random, state hash, command log in headless.
- [Entities and reflection](../01-engine/core/entities-and-reflection.md)
  - [x] Type registry, scalar and vector fields, JSON round trip.
  - [x] Command registration, schema output, path index, queries.
  - [x] `Tx` and undo.
- [Rendering performance](../01-engine/rendering/performance.md)
  - [x] Pass timers and memory accounting.
- [Renderer architecture](../01-engine/rendering/renderer-architecture.md)
  - [x] Window, device, swapchain, NVRHI validation, Slang compile and hot reload, screenshot readback.
  - [x] Render graph with markers, timers and the crash JSON.

### Control

- [UI framework](../04-control/ui/ui-framework.md)
  - [x] ImGui and `render.screenshot`.
<!-- steps:end -->
