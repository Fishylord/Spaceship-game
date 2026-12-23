# M4: Corvette

Needs: M3. Back to the [roadmap](README.md).

## Goal

The first ship with crewed turrets, a power network, heat, sensors and internal parts, all from a text file. After this, adding a ship means writing files, not code.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Complete ship file format, with checks and clear errors | A broken file is refused with a message that says how to fix it |
| B | Turrets with arcs and own-hull blocking, fire control | No turret ever shoots its own ship |
| C | Power, heat, component damage, crew and repair | Killing the reactor shuts parts down in a sensible order |
| D | Real sensors in place of perfect knowledge, decoys, ion, point defence | Turrets miss when the sensor track is poor |
| E | Capital helm controls, ship inspector, taking over one turret | You can fire a turret while the AI flies |
| F | CR90 hull, Falcon handling, textures and damage marks | The exit test below |

## Exit test

- The CR90's 17 zones can each be breached and gutted, and enough damage at the neck breaks it in two.
- Every engine and turret on the CR90 can be selected, taken over and destroyed on its own, with the right effect.
- A second ship loads with no code change.
- 12 X-wings against one CR90 takes 3 to 5 minutes.

## Risks

- **Too many systems at once.** Each has a switch that replaces it with a perfect version (unlimited power, perfect sensors), so faults can be isolated.
- **Balance rests on assumed hit rates.** Measure real ones here, then correct the [strength table](../02-simulation/defence-damage/README.md#master-strength-table) before building bigger ships on it.

## Tasks

<!-- steps:start -->
1 of 53 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [MCP server](../01-engine/ai-access/mcp-server.md)
  - [ ] Job handles for builds, benches and batches; paging.
- [Observation](../01-engine/ai-access/observation.md)
  - [ ] Contact sheets, watches, event chains, Tracy capture.
- [Build and hot reload](../01-engine/core/build-and-hot-reload.md)
  - [ ] Ship-file reload that rebuilds a live ship; validate command.
- [Entities and reflection](../01-engine/core/entities-and-reflection.md)
  - [ ] Arrays, nested structs, name migration, ship-file loading through the same registry.
- [Scripting](../01-engine/core/scripting.md)
  - [ ] `sg.d.luau` output, hot reload, test helpers.
- [Instancing and turrets](../01-engine/rendering/geometry/instancing-and-turrets.md)
  - [ ] Joint data in ship files; yaw, pitch, recoil from snapshots and events.
  - [ ] Damage states, wreck swap, per-instance scorch and heat.
- [Materials](../01-engine/rendering/materials.md)
  - [ ] Tiling, trim and section masks; decals. Built: the tiling metal, plates and wear. *(being built)*
  - [ ] Damage masks, scorch, melt, cooling glow.

### Simulation

- [Armour and penetration](../02-simulation/defence-damage/armour-and-penetration.md)
  - [ ] Plates, depth, deposit, warheads, debug view.
- [Component damage](../02-simulation/defence-damage/component-damage.md)
  - [ ] Corvette components, warheads, magazines, fires, bridge, repair hook.
- [Hull break-up](../02-simulation/defence-damage/hull-breakup.md)
  - [ ] Loads after a joint is lost.
- [Hull materials, reinforced sides and marks](../02-simulation/defence-damage/materials-and-marks.md)
  - [ ] Marks on turrets; the bridge windows of a dead ship go dark.
- [Deflector shields](../02-simulation/defence-damage/shields/deflector.md)
  - [ ] Distribution, shift.
- [The shield as a net](../02-simulation/defence-damage/shields/shield-net.md)
  - [ ] Crews choose what to mend first.
- [Zones, components and parts](../02-simulation/defence-damage/ship-structure.md)
  - [ ] Parts for every component class; zone states on the CR90; power routes across joints.
- [Handling profiles](../02-simulation/flight/handling-profiles.md)
  - [ ] CR90 and Falcon, `level` mode.
- [Propulsion](../02-simulation/flight/propulsion.md)
  - [ ] Health and power limits, restart, thruster sets from ship files.
- [Rigid body and inertia](../02-simulation/flight/rigid-body-and-inertia.md)
  - [ ] Recompute on component and fuel change; offset shape.
- [Crew and repair](../02-simulation/ship-systems/crew-and-repair.md)
  - [ ] Crew per zone, effectiveness, casualties.
  - [ ] Teams, travel, repair, posture.
- [Power and heat](../02-simulation/ship-systems/power-and-heat.md)
  - [ ] Reactor, bus, consumers, tiers and group levels.
  - [ ] Capacitors, brownout, commands and HUD queries.
  - [ ] Heat nodes, radiators, thresholds.
- [Sensors](../02-simulation/ship-systems/sensors.md)
  - [ ] Signatures, ranges, noise, filter, quality levels.
- [Beams and ion](../02-simulation/weapons/beams-and-ion.md)
  - [ ] Ion load on components, ion bolts, recovery.
- [Fire adjustment](../02-simulation/weapons/fire-adjustment.md)
  - [ ] The same prediction for turrets, done in M2; crew skill is missing. *(being built)*
- [Guided weapons](../02-simulation/weapons/guided-weapons.md)
  - [ ] Decoys, augmented term, jamming.
- [Point defence](../02-simulation/weapons/point-defence.md)
  - [ ] Roles and turrets that shoot torpedoes and fighters first (built in M3); threat list by time to impact, assignment against proton torpedoes and fighters. *(being built)*
- [Turret aiming and arcs](../02-simulation/weapons/turrets/aiming-and-arcs.md)
  - [x] Tables of free directions and the look along the barrels. Built in M2.
  - [ ] Acceleration correction, recoil. [x] Aim error that shrinks with steady fire, and batteries that share a section: built in M2.
- [Fire control](../02-simulation/weapons/turrets/fire-control.md)
  - [ ] Scoring, lazy greedy, ledger, friendly check.
  - [ ] Groups, fire modes, gunner skill, player takeover.

### Control

- [Battle pilots](../04-control/ai/battle-pilots.md)
  - [ ] Replaced for great ships by captain AI.
- [Captain AI](../04-control/ai/captain-ai.md)
  - [ ] Target list, range keeping, roll to bring turrets to bear.
- [Pilot AI](../04-control/ai/pilot-ai.md)
  - [ ] Exposure map, attack runs, egress.
- [Flying capital ships](../04-control/piloting/flying-capital-ships.md)
  - [ ] heading, roll, speed orders with ghost and countdown (on the corvette).
  - [ ] weapon groups and fire modes.
- [Taking and releasing control](../04-control/taking-and-releasing-control.md)
  - [ ] mount and turret-group claims.
- [HUD](../04-control/ui/hud.md)
  - [ ] part schematic and message log.
- [Ship inspector](../04-control/ui/ship-inspector.md)
  - [ ] RmlUi inspector, tree by job and by zone, zone view with cut plane, x-ray, live state, take control.
  - [ ] live file reload and tune panel.
- [Ship viewer](../04-control/ui/ship-viewer.md)
  - [ ] Parts inside turrets and engines, armour thickness as colours.

### Content

- [Adding a ship](../05-content/asset-pipeline/adding-a-ship.md)
  - [ ] Turrets and engines taken from named objects in the model.
- [Blender recipes](../05-content/asset-pipeline/blender-recipes.md)
  - [ ] panels, kit, trim UVs, zone cuts and collision; CR90.
- [Textures](../05-content/asset-pipeline/textures.md)
  - [ ] recipe evaluator, first trim sheet, decals.
- [Ship file format](../05-content/ship-file-format.md)
  - [ ] templates, `points`, `line`, turrets, power, heat, component classes with parts, armour, all validation codes.
  - [ ] provenance check and ship inspector display.
  - [ ] `extends` and `overrides`; load a second ship with no code change.
- [CR90 corvette](../05-content/ships/star-wars/cr90-corvette.md)
  - [ ] the hull and 6 turrets with arcs are built (M2); 11 engines, one reactor, power and heat. *(being built)*
  - [ ] component damage and ship inspector view.
  - [ ] break at the neck into two physics bodies.
- [Imperial I-class Star Destroyer](../05-content/ships/star-wars/star-destroyer.md)
  - [ ] ship file, arcs, fire control groups on a cut-down test version. The guns aim, fire and stay clear of the hull since M2; groups are missing. *(being built)*
<!-- steps:end -->
