# Engine core

The parts every other system stands on. Parent: [engine](../README.md).

| Document | One line |
| --- | --- |
| [app-loop-and-jobs](app-loop-and-jobs.md) | Threads, the 60 Hz tick, interpolation, time scale, input latency, job system |
| [entities-and-reflection](entities-and-reflection.md) | EnTT, ids and paths, one registration for JSON, queries, inspector, MCP and undo |
| [determinism-and-replay](determinism-and-replay.md) | Random numbers, ordering, state hash, command log, snapshots, rewind, bisecting |
| [build-and-hot-reload](build-and-hot-reload.md) | Bootstrap for this PC, dependencies, presets, reloading |
| [scripting](scripting.md) | Luau scenarios and tactics, sandbox, generated API |

## How they fit together

The loop runs the sim on its own thread. The sim is a set of systems over components that are registered once. Determinism rules apply to every one of those systems and to scripts. The build keeps the edit-to-running loop short, including restoring the battle that was running.
