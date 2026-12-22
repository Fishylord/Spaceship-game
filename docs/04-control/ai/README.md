# AI

The built-in controllers that fly, command and plan. They use the same intents, orders and plans as the player ([who is in control](../../00-foundation/architecture.md#who-is-in-control)) and see only what their side's sensors know.

| Document | Covers |
| --- | --- |
| [pilot-ai](pilot-ai.md) | Flying fighters and drones: dogfights, attack runs, avoidance, skill |
| [battle-pilots](battle-pilots.md) | What flies ships today: sides, stances, simple attacks, damage between classes |
| [captain-ai](captain-ai.md) | One warship: facing, shields, targets, power, fighters, retreat, faction doctrine |
| [fleet-ai](fleet-ai.md) | A side: assessing, choosing plans, allocating groups, reacting |
| [tuning](tuning.md) | Metrics, batch runs, difficulty, decision logs, Claude's role |

## Layers

```text
fleet AI    1 Hz    writes Plans and fleet orders
captain AI  2 Hz    turns a ShipOrder into helm goal, power, targets
pilot AI    10 Hz   turns a ShipOrder into HelmIntent and WeaponIntent
fire control, flight computer   60 Hz   owned by 02-simulation
```

All built-in AI is C++, with data files and Luau tactics, running inside the deterministic tick. A language model takes seconds to answer, which is hundreds of ticks, so it never flies or shoots. Claude works as a developer of this AI, or as an occasional high-level commander ([tuning](tuning.md#claudes-two-roles)).
