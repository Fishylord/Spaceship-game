---
title: Scripting
area: 01-engine/core
milestones: [M3, M4, M6]
depends_on: [01-engine/ai-access/command-system.md, 01-engine/core/determinism-and-replay.md]
status: draft
---

# Scripting

## Summary

[Luau](https://luau.org/) runs scenarios, missions, tests and fleet tactics inside the sim, with an API generated from the command registry. Scripts are event handlers over a plain `state` table, with no suspended coroutines, so a running script can be saved, rewound and hot-reloaded.

## Design

### Where scripts run

| Kind | Example | Runs |
| --- | --- | --- |
| Scenario | Spawn fleets, set win conditions | Tick step 2, on events and timers |
| Test | Scenario plus assertions ([testing](../ai-access/testing.md)) | Same |
| Tactic | "Bombers attack when shields drop" | Tick step 2, at 10 Hz per group |
| One-off | Claude or the console runs a snippet | Once, at a tick boundary |

Hot loops (flight, aiming, projectiles) stay in C++ ([D-012](../../00-foundation/decisions.md)).

### One VM per world, isolated scripts

One Luau VM belongs to each sim world (the battle, and any preview fork), used by one thread at a time. It calls `luaL_sandbox` to make the libraries and global table read-only, and each script gets its own global table with `luaL_sandboxthread`. Luau already removes `io`, `package`, `loadfile` and `dofile`. We also remove or replace:

| Removed or replaced | Why |
| --- | --- |
| `os` | Wall clock |
| `math.random`, `math.randomseed` | Luau seeds from time and address; replaced by `sg.random(stream)` |
| `collectgarbage`, `gcinfo` | Results depend on memory timing |
| Weak tables (`__mode` in `setmetatable`) | Contents depend on collection timing |
| `coroutine` | Suspended stacks cannot be saved |
| `getfenv`, `setfenv` | Isolation |

`require` resolves only inside `data/scripts/` and `data/scenarios/`.

### Determinism rules

- Entities are addressed by path strings or stable numeric ids, never used as table keys by reference. Iteration over keys that hash by address has no fixed order.
- API lists are returned as arrays sorted by stable id.
- Persistent data goes in the script's `state` table: numbers, strings, booleans and nested tables of these. A check at save time rejects anything else and names the key.
- Timers are data: `sg.after(5.0, "wave_two")` stores a handler name, not a function.
- A lint pass at load rejects writes to module-level variables inside handlers.

Script commands are applied at the next tick, like everyone's. They are not logged, because a replay runs the same scripts again; the replay file carries their source ([determinism](determinism-and-replay.md#command-log)). Run-once snippets from Claude are external, so their resulting commands are logged.

### Limits

The VM interrupt callback stops a handler after 2 ms of work measured as a safepoint count, not time, so the cut-off is repeatable. A custom allocator caps memory at 256 MB. A failing script is disabled, raises `script.failed` with a stack trace, and the sim carries on.

### Generated API

At startup each registered command becomes `sg.<domain>.<verb>{...}` with the same argument names, validation and error messages. Queries are `sg.get(path, filter)`. The engine also writes `data/scripts/sg.d.luau`, a type definition file, so Claude can read the whole API as one text file and type-check scripts with `luau-analyze`.

Errors raise with the structured error from the [command system](../ai-access/command-system.md#errors); `pcall` can catch it.

### Example

```lua
-- data/scenarios/tests/convoy_ambush.luau
local state = { wave = 0 }

local function setup()
    sg.ship.spawn{ type = "cr90_corvette", id = "convoy_01", side = "rebel", at = { right_m = 0, up_m = 0, fwd_m = 0 } }
    sg.squadron.spawn{ class = "tie_fighter", count = 6, id = "hunters", faction = "empire",
                       at = { right_m = 0, up_m = 500, fwd_m = 8000 } }
    sg.order.attack{ who = "/squadrons/hunters", target = "/ships/convoy_01" }
    sg.after(45, "reinforce")
end

local function reinforce()
    state.wave += 1
    sg.squadron.spawn{ class = "x_wing", count = 4, id = "rescue_" .. state.wave, faction = "rebel",
                       at = { right_m = -3000, up_m = 0, fwd_m = 0 } }
end

local function on_destroyed(e)
    if e.path == "/ships/convoy_01" then sg.test.fail("convoy lost at " .. sg.time_s()) end
end

local function on_time_limit()
    sg.test.expect(sg.get("/ships/convoy_01/hull_frac") > 0.25, "convoy should survive")
    sg.test.finish()
end

sg.on("ship.destroyed", "on_destroyed")
sg.scenario{ seed = 7, state = state, setup = setup, limit_s = 180,
             handlers = { reinforce = reinforce, on_destroyed = on_destroyed, on_time_limit = on_time_limit } }
```

The `ship`, `squadron` and `order` names are illustrations; their owners are [ship systems](../../02-simulation/ship-systems/README.md) and [fleet](../../04-control/fleet/orders.md). Scripts controlling a ship claim it with the `script` controller from the [control model](../../04-control/taking-and-releasing-control.md).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Work limit per handler call | about 2 ms of safepoints | 0.5 to 20 ms | estimate |
| VM memory cap | 256 MB | 64 to 1,024 | estimate |

## Data

```cpp
struct ScriptInstance { std::string id, file; uint64_t source_hash; SerialTable state; std::vector<Timer> timers; std::vector<Subscription> subs; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `script.run` | `file`, `params`, `seed` | Load a scenario or tactic |
| `script.eval` | `code`, `dry_run` | Run a snippet once and return its value and printed output |
| `script.stop` | `id` | Unload and release anything it controls |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/scripts` | Running scripts, work used, memory |
| `/scripts/convoy_ambush/state` | The state table |
| `script.failed` | File, line, message, stack |
| `script.logged` | Script id and printed text |

## Performance

All scripts together: under 0.3 ms per tick on average in R4. Luau native code generation may be turned on for tactic files if profiling shows a need.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Sandbox | Script tries `os`, file access, global writes, weak tables | Each is refused with an error |
| Repeat run | Convoy scenario twice | Hashes equal |
| Save mid-scenario | Snapshot at 30 s, load | Reinforcement still arrives at 45 s; hashes match |
| Runaway loop | `while true do end` | Script disabled in one tick, sim continues |
| Reload | Edit a handler while running | New behaviour, `state` kept |

## Build steps

1. [~] M3: Embed Luau, sandbox, generated command bindings, `script.run`. All but `script.run` came early, in M0, because scenario tests need them.
2. M3: State table, timers, event handlers, snapshot inclusion.
3. M4: `sg.d.luau` output, hot reload, test helpers.
4. M6: Group tactics at 10 Hz.

## Sources

- [Luau sandboxing guide](https://luau.org/sandbox)
- [Luau releases](https://github.com/luau-lang/luau/releases) and the `lua.h`, `lualib.h`, `lmathlib.cpp` sources
