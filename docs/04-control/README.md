# Control

How one person flies a fighter, runs a capital ship and commands a fleet in the same battle, and how AI covers everything they are not doing. Every action here is a [command](../00-foundation/architecture.md#one-command-path).

## Documents

| Document | Covers |
| --- | --- |
| [taking-and-releasing-control](taking-and-releasing-control.md) | Jumping in and out, partial control, hand-back instructions, death |
| [time-control](time-control.md) | Pause, speeds, auto-slow, rewind, branches, replays |
| [piloting/](piloting/README.md) | Input, fighter flying, capital ship handling, cameras |
| [ui/](ui/README.md) | UI libraries, HUD, tactical view, planning view, ship inspector |
| [fleet/](fleet/) | Formations, orders, battle planning, squadrons and drones |
| [ai/](ai/) | Pilot, captain and fleet AI, tuning |

## Moving between roles

The player is never "in a mode" that the game must load. They hold some [control scopes](../00-foundation/architecture.md#who-is-in-control), look through some camera, and everything else runs on AI.

```text
                 TACTICAL VIEW  (Tab)  <------>  PLANNING VIEW  (F4)
          select, order, set facing          timeline, ghosts, sync
                 |  J on a selected ship, squadron or turret
                 v
     +-----------+------------+--------------------+
     |                        |                    |
  FIGHTER                 CAPITAL SHIP          ONE MOUNT OR GROUP
  stick and guns          orders to helm,       turret camera,
  F7 next in squadron     weapon groups,        AI flies the ship
  5-0 squadron orders     damage control
     |                        |                    |
     +--------- H: hand back (resume, defend me, return) ----------+
                                  |
                                  v
                       AI carries on; camera stays where you choose
```

Typical loop: plan an attack while paused, run it, watch in tactical view, press `J` on a bomber to fly the run, die, get moved to the next bomber, press `Tab` to redirect the cruisers, press `J` on the flagship to roll its damaged side away.

## Ownership

This folder owns the `sim`, `control`, `camera`, `ui` and `input` [command domains](../00-foundation/conventions.md#commands-queries-and-events). `helm` commands belong to the [flight computer](../02-simulation/flight/flight-computer.md). Fleet, group, formation, order, plan, squadron and hangar commands belong to [fleet/](fleet/).

Two kinds of command matter for replays. `control` commands change the simulation and are recorded in the command stream. `sim`, `camera`, `ui` and `input` commands act on the host program only; they are logged but never change the state hash.
