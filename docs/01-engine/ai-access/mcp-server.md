---
title: MCP server
area: 01-engine/ai-access
milestones: [M0, M1, M4]
depends_on: [01-engine/ai-access/command-system.md, 01-engine/ai-access/observation.md]
status: draft
---

# MCP server

## Summary

Claude Code launches a small Python MCP server over stdio, which forwards to the game through a local named pipe. It offers eight general tools and reaches every command through search and describe. Keeping it outside the game means the tools stay connected while the game is rebuilt and restarted.

## Design

### Protocol and transport

The current specification is [2026-07-28](https://modelcontextprotocol.io/specification/2026-07-28/changelog). It is stateless (no `initialize` handshake), defines stdio and Streamable HTTP transports, and moves long-running tasks into an extension. Claude Code supports this revision.

Choice: **stdio**, in one Python file that uses only the standard library. It answers revision 2026-07-28 (`server/discover`, version in each request) and the older `initialize` handshake. The official [Python SDK](https://github.com/modelcontextprotocol/python-sdk) was planned, but the server needs only five methods, so writing them out saves an install step, a virtual environment and version upkeep. HTTP was rejected: it needs a port and origin checks, and an in-game server disappears at every restart.

```text
Claude Code <── MCP over stdio ──> tools/mcp/server.py <── JSON lines ──> \\.\pipe\ssg-<pid>
                                                                          access/ in game or headless
```

The pipe protocol is one JSON message per line, `{"id", "method", "params"}`, with four methods: `hello` (build id and mode), `run` (a list of commands), `log` and `shutdown` (with an optional snapshot). Queries, events and screenshots are commands too, so `run` covers them. Each running instance writes `runs/instances/<pid>.json`, so the bridge finds them. The pipe allows only the current Windows user and no remote clients.

### Connecting Claude Code

`.mcp.json` in the project root, approved once when Claude Code asks:

```json
{ "mcpServers": { "ssg": {
    "type": "stdio",
    "command": "python",
    "args": ["-I", "-X", "utf8", "${CLAUDE_PROJECT_DIR:-.}/tools/mcp/server.py"],
    "timeout": 600000 } } }
```

The server's `instructions` text (kept under 4,096 characters, where Claude Code cuts it) says: what the game is, to search before guessing names, units in field names, and the edit and test loop.

### Tools

| Tool | Arguments | Does |
| --- | --- | --- |
| `game_process` | `action` (start, stop, restart, build, status, attach), `mode` (offscreen, window, headless), `preset`, `paused`, `checks` | Manage instances; `restart` rebuilds, saves and restores |
| `game_search` | `text`, `domain` | `cmd.search` plus matching query paths |
| `game_describe` | `names` | Schemas and examples |
| `game_run` | `commands`, `dry_run` | One command or a batch |
| `game_query` | `paths`, `fields`, `where`, `limit`, `cursor` | Read state |
| `game_events` | `types`, `since_tick`, `subject`, `limit` | Read the event log |
| `game_look` | `width`, `height`, `ui`, `path`; from M1 `camera`, `view`, `frames` | Returns images and image numbers |
| `game_wait` | `ticks` or `until`, `timeout_s`; from M4 `job` | Advance or wait, with progress |

Hundreds of per-command tools would fill the context and change with every build. Claude Code already defers tool definitions until needed, but eight stable tools plus search also work for any other MCP client. Command schemas are discovered at run time through `game_describe`, so a new C++ command is usable after a restart with no bridge change.

`game_run` cannot express each command's types in its own schema, so the game validates and returns [errors with fixes](command-system.md#errors), marked `isError` in the tool result.

### Long operations

Builds, benchmarks, balance batches and long fights return a job handle at once. `game_wait` blocks for up to 300 s, sends progress, and returns partial status if unfinished. Explicit handles work on every client; the tasks extension can be added later without changing the game.

### Size and safety limits

- Text results are capped near 8,000 tokens with a `cursor`. Claude Code's default maximum for a tool result is 25,000 tokens.
- Images default to 1280 × 720, about 1,200 tokens. Full 2560 × 1440 is about 4,800 and is asked for explicitly. Full files are saved under `runs/` and their paths returned.
- The bridge has no shell tool and no file read or write tool; Claude Code already has those. `build` only runs the fixed presets.
- File arguments must resolve inside the project or `runs/`.
- Limits: 500 commands per call, 20,000 entities, 600,000 ticks per wait, 8 headless processes.
- The bridge stops only processes it started. It starts its own instance by default and attaches to the player's window only when asked. Instances without a window end with the bridge, even if it is killed, so none keep running unseen.
- If the game crashes, the next call returns the end of its log, which holds the function, file and line of the crash.
- Text from data files and logs is returned as data fields, never merged into instructions.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Result cap | 8,000 tokens | 2,000 to 25,000 | [Claude Code MCP docs](https://code.claude.com/docs/en/mcp) |
| Wait timeout per call | 300 s | 1 to 600 | tuned |
| Default image size | 1280 × 720 | 640 × 360 to 2560 × 1440 | tuned |

## Data

A worked session. The user says a turret on the Star Destroyer never fires. Command and field names from other areas are illustrative.

```text
game_process {action:"start", mode:"offscreen"}
game_search  {text:"spawn ship"}              -> ship.spawn, ...
game_run     {commands:[
   {cmd:"ship.spawn", args:{type:"isd_imperial_1", id:"isd_01", side:"empire"}},
   {cmd:"ship.spawn", args:{type:"cr90_corvette", id:"cr90_01", side:"rebel",
                            at:{right_m:2000, up_m:600, fwd_m:3000}}},
   {cmd:"order.attack", args:{who:"/ships/isd_01", target:"/ships/cr90_01"}}]}
game_wait    {ticks:1200}
game_query   {paths:["/ships/isd_01/turrets/*"], fields:["shots_fired","blocked_by"]}
   -> dorsal_07: shots_fired 0, blocked_by "outside_arc"; its neighbours fire
game_run     {commands:[{cmd:"render.set_debug_view", args:{view:"firing_arcs", target:".../dorsal_07"}}]}
game_look    {camera:{orbit:"/ships/isd_01/turrets/dorsal_07", distance_m:150}}
   -> image shows the arc pointing aft, into the hull
(Claude edits data/ships/star_destroyer_i/ship.json: arc centre 180 -> 0 degrees)
game_run     {commands:[{cmd:"data.reload", args:{path:"data/ships/star_destroyer_i"}}]}
game_wait    {ticks:600}
game_query   {paths:[".../turrets/dorsal_07"], fields:["shots_fired","blocked_by"]}
   -> shots_fired 6
game_look    {camera:{orbit:".../dorsal_07", distance_m:150}, frames:{count:6, every_ticks:5}}
game_run     {commands:[{cmd:"test.run", args:{filter:"turrets"}}]}
game_wait    {job:"test-3"}                   -> 14 passed, 0 failed
```

## Commands

None. The bridge's tools wrap commands owned elsewhere.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/engine/instances` | Running instances, mode, build id, who attached |
| `/engine/jobs_long` | Job handles with progress |

## Performance

Bridge plus pipe overhead under 10 ms per call; measured at about 1 ms in M0. A query reply is assembled between ticks from the last completed state and must not add more than 0.5 ms to a tick in R4.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Connect | `claude mcp list` in the project | `ssg` shows connected |
| M0 exit | Start, send a command, query, look | All four succeed |
| Restart | `game_process restart` | Same bridge process, new build id, scene restored |
| Game crash | Kill the game | Next call returns a clear error with the log tail; bridge stays up |
| Large query | All R4 entities | Paged, each page under the cap |
| Outside path | Screenshot to `C:\Windows` | Refused |

## Build steps

1. [x] M0: Pipe endpoint in `access/`; bridge with `game_process`, `game_run`, `game_query`, `game_look`.
2. [x] M0: Search, describe, structured errors, `.mcp.json`.
3. [x] M1: `game_wait`, `game_events`, restart and restore.
4. M4: Job handles for builds, benches and batches; paging.

## Sources

- [MCP 2026-07-28 key changes](https://github.com/modelcontextprotocol/modelcontextprotocol/blob/main/docs/specification/2026-07-28/changelog.mdx) and [stdio transport](https://github.com/modelcontextprotocol/modelcontextprotocol/blob/main/docs/specification/2026-07-28/basic/transports/stdio.mdx)
- [MCP SDK list](https://modelcontextprotocol.io/docs/sdk)
- [Claude Code MCP documentation](https://code.claude.com/docs/en/mcp)
- [Image token cost](https://platform.claude.com/docs/en/build-with-claude/vision)
