# Engine

Everything under the game rules: the loop, data model, build, AI access, rendering and audio. The engine is assembled from libraries ([D-001](../00-foundation/decisions.md)) and follows the four layers in [architecture](../00-foundation/architecture.md).

## Folders

| Folder or file | Covers |
| --- | --- |
| [core/](core/README.md) | Game loop, threads, entities, reflection, determinism, build, scripting |
| [ai-access/](ai-access/README.md) | Commands, MCP server, screenshots and queries, testing |
| [rendering/](rendering/README.md) | Renderer, geometry, lighting, effects, performance |
| [audio.md](audio.md) | Sound |

## How they fit together

```text
input, UI, AI, scripts, Claude
          |
     commands  ──>  sim tick (60 Hz, deterministic)  ──>  snapshot + events  ──>  renderer, audio
          |                    |
     MCP bridge         state hash, command log, rewind
```

- [core/](core/README.md) decides when things run and what the data is.
- [ai-access/](ai-access/README.md) decides how anyone changes, reads and checks it.
- [rendering/](rendering/README.md) and [audio](audio.md) only read snapshots and events. They never write sim state.

## Build order

Milestone M0 in the [roadmap](../06-roadmap/README.md) needs, in this order: build, reflection, command system, headless runner, state hash, window, screenshot, MCP bridge.
