# Fleet command

How the player, AI, scripts and Claude organise ships, shape them, order them and plan coordinated attacks. All of it goes through the [one command path](../../00-foundation/architecture.md#one-command-path).

| Document | Covers |
| --- | --- |
| [formations](formations.md) | Formation shapes, slots, spacing, turning, station-keeping, player-made formations |
| [orders](orders.md) | Fleet and group organisation, the order catalogue, queues, rules of engagement |
| [battle-planning](battle-planning.md) | Plans as data: phases, sync points, triggers, time-on-target, preview and replanning |
| [squadrons-and-drones](squadrons-and-drones.md) | Carriers, launch and recovery, fuel and ammunition, wingmen, drone swarms |

## How they fit

```text
Plan  ->  FleetOrder  ->  GroupOrder  ->  ShipOrder  ->  station intents
            formations shape where each ship in a group should be
```

A plan issues orders. An order to a group usually carries a formation. A squadron is a group with a hangar, fuel and wingman rules. AI that writes and runs plans is in [fleet-ai](../ai/fleet-ai.md). Screens are in [planning-view](../ui/planning-view.md) and [tactical-view](../ui/tactical-view.md).

Flight primitives (go to point, arrive at time and heading, hold slot) belong to the [flight computer](../../02-simulation/flight/flight-computer.md).
