# M6: Fleet command

Needs: M5. Back to the [roadmap](README.md).

## Goal

You command fleets: formations and facings, orders, a plan drawn before the fight, squadrons, drones, and AI captains and admirals who can run any part of it.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Groups, orders, formations, turn modes | 12 mixed ships turn together without collisions |
| B | Travel-time estimate that matches real flight | Predicted and flown times agree within 2% |
| C | Squadrons, hangars, launch, recovery, drones | 72 TIEs launch, fight, return and rearm |
| D | Plans: phases, sync points, triggers, fallbacks | The [worked example](../04-control/fleet/battle-planning.md#worked-example) runs as calculated |
| E | Planning view: timeline, ghosts, dragging, preview by simulating ahead | You can build that plan with the mouse alone |
| F | Captain AI, then fleet AI, then Claude as an admiral | Fleet AI writes plans you can open and edit |

## Exit test

- A planned three-group attack arrives within 2 seconds of each other.
- During it, you jump into a fighter, fly it, and hand it back; the plan continues.
- R4 with stand-in ships holds 60 fps, and its achieved speed at the 4× setting is recorded.

## Risks

- **Planning screen too complex.** Build stage D as data and commands first. Claude and scripts can use it before the screen exists, which shows what the screen needs.
- **4× speed in R4 has almost no spare time.** If ticks run over 4 ms, it reaches a lower speed and says so. Fixed-step accuracy is never traded for speed.

## Tasks

<!-- steps:start -->
0 of 54 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [App loop and jobs](../01-engine/core/app-loop-and-jobs.md)
  - [ ] Load test at 4× and 16×; event merging.
- [Determinism and replay](../01-engine/core/determinism-and-replay.md)
  - [ ] Script state in snapshots; branching after rewind.
- [Scripting](../01-engine/core/scripting.md)
  - [ ] Group tactics at 10 Hz.

### Simulation

- [Flight computer](../02-simulation/flight/flight-computer.md)
  - [ ] Timed arrival, orbit, slot following, avoidance.
- [Hangars](../02-simulation/ship-systems/hangars.md)
  - [ ] Several squadrons of different craft, wingmen, orders to squadrons.
  - [ ] Craft that stand in the lit bay and can be seen inside.
- [Sensors](../02-simulation/ship-systems/sensors.md)
  - [ ] Datalink, designation, jamming.
- [Point defence](../02-simulation/weapons/point-defence.md)
  - [ ] Fighter zones and escort screening.
- [Fire control](../02-simulation/weapons/turrets/fire-control.md)
  - [ ] Time on target and fleet-wide ledger sharing.

### Control

- [Captain AI](../04-control/ai/captain-ai.md)
  - [ ] Doctrine files, fighter launch, retreat.
- [Fleet AI](../04-control/ai/fleet-ai.md)
  - [ ] Assessment and three templates (`line_engagement`, `pin_and_flank`, `withdraw`).
  - [ ] Role assignment, triggers, hysteresis, `advise` mode.
  - [ ] Full template set; rollout scoring.
- [Pilot AI](../04-control/ai/pilot-ai.md)
  - [ ] Formation, strike and escort behaviour; path sampler at full strength.
- [AI tuning and debugging](../04-control/ai/tuning.md)
  - [ ] Inspector views, what-if, difficulty presets.
  - [ ] Agent commander mode with pause at decision points.
- [Battle planning](../04-control/fleet/battle-planning.md)
  - [ ] `eta` with tests against flight.
  - [ ] Plan data, phases, tasks, `plan.execute`.
  - [ ] Sync solver and correction loop.
  - [ ] Conditions, triggers, fallbacks.
  - [ ] Save, load, bindings, live edits.
  - [ ] Path preview; then rollouts using world snapshots.
- [Formations](../04-control/fleet/formations.md)
  - [ ] File format, spacing rule, generators for all named shapes.
  - [ ] Role buckets and Hungarian assignment with the separation test.
  - [ ] Orientation rules and the four turn modes.
  - [ ] Avoidance shares, loss policies, nesting.
  - [ ] `formation.save` from a live group; editor in the planning view.
- [Orders](../04-control/fleet/orders.md)
  - [ ] Groups and fleets, expansion to child orders.
  - [ ] `escort`, `screen`, `patrol`, `regroup`, `retreat`, `dock`, rules of engagement.
  - [ ] Conditions, suspension, `order.preview`, progress queries.
  - [ ] `present_broadside`, attack direction and subsystem, `bombard` against hulls.
- [Squadrons and drones](../04-control/fleet/squadrons-and-drones.md)
  - [ ] Squadrons, behaviours, fuel and stores.
  - [ ] Hangar states, launch and recovery.
  - [ ] Guide swap on taking control.
  - [ ] Drones, lost-link rules, swarm cells.
- [Flying capital ships](../04-control/piloting/flying-capital-ships.md)
  - [ ] the same helpers callable by captain AI.
- [Flying fighters](../04-control/piloting/flying-fighters.md)
  - [ ] wing orders, landing corridor, autodock.
- [Input and bindings](../04-control/piloting/input-and-bindings.md)
  - [ ] Planning table; HOTAS capture screen.
- [Taking and releasing control](../04-control/taking-and-releasing-control.md)
  - [ ] hand-back instructions as orders; jump list.
- [Time control](../04-control/time-control.md)
  - [ ] replay viewer; world copies for plan rollouts.
- [Battle screen and scenes](../04-control/ui/battle-screen.md)
  - [ ] Placing ships by hand on the tactical view.
- [Planning view](../04-control/ui/planning-view.md)
  - [ ] timeline and rows from the plan model, playhead, instant ghosts.
  - [ ] drag editing, links, warnings.
  - [ ] rollout playback, spread trails and event marks.
  - [ ] live editing, drift display.
- [Tactical view](../04-control/ui/tactical-view.md)
  - [ ] drag orders with facing, height and roll; ghosts.
  - [ ] predicted paths, arcs, threat overlay, groups.
- [UI framework](../04-control/ui/ui-framework.md)
  - [ ] layers and filters, themes, scaling, golden images.

### Content

- [Millennium Falcon (YT-1300f)](../05-content/ships/star-wars/millennium-falcon.md)
  - [ ] missiles (built in M3), shield facing management, gunner AI. *(being built)*
  - [ ] cockpit and turret cameras.
- [Mon Calamari star cruiser](../05-content/ships/star-wars/mon-calamari-cruiser.md)
  - [ ] Craft on the deck that are really the ones that leave.
- [Imperial I-class Star Destroyer](../05-content/ships/star-wars/star-destroyer.md)
  - [ ] captain AI keeps the aft quarter covered. TIEs launch from the hangar since M3; orders to squadrons are missing.
- [Venator Star Destroyer](../05-content/ships/star-wars/venator.md)
  - [ ] Republic fighters of its own, and craft that can be seen standing on the flight deck.
- [Victory I Star Destroyer](../05-content/ships/star-wars/victory-star-destroyer.md)
  - [ ] captains that call their targets for whole salvos together.
<!-- steps:end -->
