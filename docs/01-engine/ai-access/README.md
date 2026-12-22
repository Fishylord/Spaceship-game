# AI access

How Claude, scripts, the UI and the player act on the game, and how results are checked. Parent: [engine](../README.md).

| Document | One line |
| --- | --- |
| [command-system](command-system.md) | The one path for changes: registry, validation, errors, batches, undo, permissions |
| [mcp-server](mcp-server.md) | How Claude Code connects, the small set of tools, a worked session |
| [observation](observation.md) | Screenshots, debug views, image numbers, queries, events, performance data |
| [testing](testing.md) | Scenarios, assertions, golden images, benchmarks, balance batches |

## How they fit together

```text
Claude Code ──stdio MCP──> bridge (Python) ──named pipe──> access layer in game.exe or headless.exe
                                                              commands, queries, events
player UI, input, Luau ───────────────────────────────────────┘
```

Commands change things, queries read, events explain, tests prove. Everything Claude can do is also visible to the player in the in-game console.
