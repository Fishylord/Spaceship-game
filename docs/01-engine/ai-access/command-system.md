---
title: Command system
area: 01-engine/ai-access
milestones: [M0, M1, M3]
depends_on: [01-engine/core/entities-and-reflection.md, 00-foundation/architecture.md]
status: draft
---

# Command system

## Summary

Every change to the game is a typed command registered once, checked the same way for every caller, and stamped with the tick it takes effect. Failures return structured errors that say how to correct the call. Claude finds commands by searching the registry instead of memorising a list.

## Design

### Kinds

| Kind | Changes | In replay log | Undo | Examples |
| --- | --- | --- | --- | --- |
| Intent | Gameplay, as a controller | yes, if external | no, use rewind | Throttle, fire, order |
| Edit | Sim data directly | yes | yes | Spawn, set a value, repair |
| Session | View, tools, rendering | no | no | Camera, screenshot, reload a shader |

A fourth thing, the **query**, never changes anything ([observation](observation.md)).

Reloading data or scripts changes the sim, so those count as edits even though they read files.

### Envelope

```json
{"cmd": "ship.spawn", "args": {"type": "cr90_corvette", "id": "cr90_02"},
 "caller": "agent", "at_tick": null, "dry_run": false, "request_id": "a41"}
```

`caller` is set by the connection, never by the sender's text.

### Order of checks

1. Name exists.
2. Arguments match the schema: types, required fields, ranges, no unknown fields.
3. References resolve and have the needed components.
4. Caller is allowed (permissions).
5. Caller holds the station, for intent commands ([control](../../04-control/taking-and-releasing-control.md)).
6. The command's own `check` (cannot spawn a duplicate id, turret destroyed).
7. `apply`.

`dry_run` stops after step 6 and returns what would change. Every command therefore splits into `check` (read-only) and `apply`.

### Tick stamping

Commands arrive on any thread into a queue. At the start of tick T the sim takes them, orders them by (caller priority, arrival order), records external ones as `(T, seq)`, and applies them. `at_tick` schedules a future tick; a past tick is an error. The reply is sent after the tick has applied the command, so the caller reads its own result. While paused, **edits still apply at once**, in the gap between two ticks, so Claude can set up a scene and read it back without stepping; the state is the same as if they had applied at the start of the next tick. Intents are held and shown as pending, as [time control](../../04-control/time-control.md) sets out: the reply is `{"ok": true, "pending": true, "tick": T}` after the checks have passed, and they apply on resume or `sim.step`. Session commands run at once.

`request_id` makes a resend harmless: a repeated id returns the first result.

### Errors

```json
{"ok": false, "error": {
  "code": "unknown_target",
  "message": "No ship '/ships/cr90_2'.",
  "arg": "target",
  "did_you_mean": ["/ships/cr90_02"],
  "fix": {"cmd": "helm.set_throttle", "args": {"target": "/ships/cr90_02", "throttle_frac": 0.5}}
}}
```

| Code | Carries |
| --- | --- |
| `unknown_command` | Closest names |
| `bad_argument` | Argument, expected type or range, received value |
| `unknown_target` | Close paths, or how to list them |
| `missing_component` | What the target lacks, targets that have it |
| `not_in_control` | Who holds the station, the `control.take` call |
| `not_allowed` | Which permission is needed |
| `precondition_failed` | The unmet condition and the current value |
| `conflict` | Value changed since, so undo refused |

`fix` is filled only when the correction is certain. Every error includes the `cmd.describe` name to read next if it is not.

### Batches and undo

`cmd.batch` runs a list in order within one tick. Edit commands share one transaction: if item 7 fails, items 1 to 6 are rolled back and the error gives the index. Batches containing intent commands check all items first and are not rolled back. A list argument may use a glob (`/ships/isd_01/turrets/*`); the result reports each match.

`cmd.undo` restores the before-images of the last edit transaction by that caller, including removing spawned entities. If the sim has since changed one of those fields, it refuses with `conflict` and suggests rewinding instead. Undo is itself logged.

### Permissions

| Caller | Intent | Edit | Session |
| --- | --- | --- | --- |
| `player` | yes | yes, from tools and console | yes |
| `ai` | own stations | no | no |
| `script` | claimed stations | yes in scenarios and tests; no in tactics | limited: camera cues |
| `agent` | claimed stations | yes | yes |

`agent` commands never override a station the player holds. `control.take` by the agent on a player-held station fails unless the player grants it.

The built-in AI is C++ inside the sim and writes intents through the same structs, without JSON parsing.

### Discovery

`cmd.search` matches words against names, docs and argument names and returns name plus one line. `cmd.describe` returns the schema, examples, kind, events it can raise and related queries. Because both come from the registry, they cannot drift from the code. The in-game console uses the same two for completion.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Commands per batch | 500 | 1 to 5,000 | tuned |
| Glob matches per command | 2,000 | 100 to 20,000 | tuned |
| `request_id` memory | 1,000 | 100 to 10,000 | tuned |

## Data

```cpp
struct CommandDef {
    std::string name, doc; CommandKind kind; TypeId args, result;
    Result (*check)(const World&, const void* args);
    Result (*apply)(Tx&, const void* args);
};
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `cmd.search` | `text`, `domain`, `limit` | Matching commands with one-line help |
| `cmd.describe` | `names` | Full schema, examples and kind |
| `cmd.batch` | `items`, `dry_run` | Run several commands in one tick |
| `cmd.undo` | `count` | Reverse the caller's last edit transactions |
| `cmd.redo` | `count` | Apply undone transactions again |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/commands` | All names, grouped by domain |
| `/engine/command_log` | Recent commands with tick, caller, result |
| `cmd.rejected` | Caller, command, error code |

## Performance

Parsing and checking one JSON command: under 20 µs. AI intents skip JSON and cost the same as a struct write. A 500-item spawn batch: under 50 ms, mostly asset lookups.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Every command described | Walk the registry | Each has a doc and an example that passes `dry_run` in a fixture scene |
| Bad input | Fuzz 10,000 random argument sets | No crash, every reply is a structured error or success |
| Dry run | All examples | State hash unchanged |
| Atomic batch | 10 edits, the last invalid | Hash unchanged, index 9 reported |
| Authority | Agent steers a player-held helm | `not_in_control`, no change |
| Path typo | `cr90_2` | `did_you_mean` contains `cr90_02` |

## Build steps

1. [x] M0: Registry, validation, queue with tick stamping, `cmd.search`, `cmd.describe`.
2. [x] M0: Errors with suggestions, `dry_run`, batch.
3. [x] M0: Undo and redo.
4. [x] M1: Input bindings and UI submit commands.
5. M3: Authority and permission checks.

## Sources

- [Architecture: one command path](../../00-foundation/architecture.md#one-command-path)
