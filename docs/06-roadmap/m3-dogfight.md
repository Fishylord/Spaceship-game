# M3: Dogfight

Needs: M1, M2. Back to the [roadmap](README.md).

## Goal

The first real game: X-wings against TIEs, with weapons, shields, damage and sound. You can hand your ship to the AI and take it back at any moment.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Bolts that hit, single-thickness armour, fighter parts, shields | Shots at 1,500 m/s never pass through a fighter |
| B | Bolt and explosion effects, clustered lights, sound | A fight can be read without the HUD |
| C | HUD, targeting, lead marker, full fighter controls | You can win a turning fight against a target drone |
| D | Pilot AI with limited senses and aim | AI against AI duels land near the [time to kill](../00-foundation/baselines.md#time-to-kill) target |
| E | Take, release, death hop, rewind | The exit test below |
| F | Torpedoes, S-foils, wingmen, scripts | You lead a flight of four |

## Exit test

- An X-wing can lose any one of its four wings, with the engine and cannon on it, and still fly.
- A duel can be won, lost, handed to the AI and taken back mid-fight, with no jump in motion.
- In 1,000 headless duels, the middle fight length is 30 to 90 s.
- After a loss, rewinding 30 s and trying again works.

## Risks

- **AI that is dull or unfair.** Skill changes senses, delay and aim only, never physics. The decision log shows why a pilot did something.
- **X-wing against TIE is one-sided on paper:** the simple model has the X-wing winning nearly always. The model ignores the TIE's better agility, so measure with real flight before changing numbers.

## Tasks

<!-- steps:start -->
25 of 62 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Command system](../01-engine/ai-access/command-system.md)
  - [ ] Authority and permission checks.
- [Audio](../01-engine/audio.md)
  - [x] device, buses, `audio.play`, weapon and impact recipes, priority.
  - [x] alerts and cockpit mode.
- [Determinism and replay](../01-engine/core/determinism-and-replay.md)
  - [ ] In-memory snapshot rings, as time control schedules them.
- [Scripting](../01-engine/core/scripting.md)
  - [ ] Embed Luau, sandbox, generated command bindings, `script.run`. All but `script.run` came early, in M0, because scenario tests need them. *(being built)*
  - [ ] State table, timers, event handlers, snapshot inclusion.
- [Engines, shields and re-entry](../01-engine/rendering/effects/engines-and-shields.md)
  - [ ] Deflector shield ripples, collapse, damaged engines.
- [Explosions and debris](../01-engine/rendering/effects/explosions-and-debris.md)
  - [ ] Sprite and particle explosions with lights.
- [Weapon fire and particles](../01-engine/rendering/effects/weapon-fire.md)
  - [ ] Muzzle flash, impacts, particle system core with JSON emitters. Flashes, sparks, fire, shield ripples and flak cones were built in M2, without the JSON emitters. *(being built)*
  - [x] Trails that outlast the motor and the missile, for every missile.
- [Many lights](../01-engine/rendering/lighting/many-lights.md)
  - [ ] Light list with stable ids; clustered grid shading. Built: a list of 48 without ids or grid. *(being built)*

### Simulation

- [Armour and penetration](../02-simulation/defence-damage/armour-and-penetration.md)
  - [x] Single thickness per ship, the rule, structure damage. Built in M2.
- [Component damage](../02-simulation/defence-damage/component-damage.md)
  - [ ] Fighter components, ray, states, events.
- [Hull break-up](../02-simulation/defence-damage/hull-breakup.md)
  - [ ] Joints with their own strength.
- [Flight computer](../02-simulation/flight/flight-computer.md)
  - [ ] Match, hold, go to; envelope probing. Face and stop were built in M1, since mouse aiming uses them.
- [Handling profiles](../02-simulation/flight/handling-profiles.md)
  - [ ] TIE profile, tuning of the aircraft bank mode (built in M1), handling scenarios.
- [Hangars](../02-simulation/ship-systems/hangars.md)
  - [x] Stock, launch, tractor beam, service, recall, loss.
  - [x] Doors, hatch, order by key.
- [Sensors](../02-simulation/ship-systems/sensors.md)
  - [x] What each side sees, by range and size; guns, pilots and orders use only that.
- [Fire adjustment](../02-simulation/weapons/fire-adjustment.md)
  - [x] Choosing targets by key. Built in M2.
  - [ ] Power and sensor damage make the area larger.
- [Guided weapons](../02-simulation/weapons/guided-weapons.md)
  - [x] Tubes behind hatches with wide arcs, both sides at a target ahead; a lasting line behind every missile; proton torpedo and missiles with proportional navigation, lock, fuel, side jets, air, ammunition and point defence.
- [Projectiles](../02-simulation/weapons/projectiles.md)
  - [ ] Swept relative tests, falloff, inherited velocity, damage hand-off. Built in M2 except falloff. *(being built)*
- [Turret aiming and arcs](../02-simulation/weapons/turrets/aiming-and-arcs.md)
  - [x] Muzzle velocity, constant-velocity lead, fighter gimbal and convergence. Built in M2 as fire adjustment.
- [Fire control](../02-simulation/weapons/turrets/fire-control.md)
  - [ ] Single-target choice and `hold`/`free` for fighters and simple turrets.

### Control

- [Battle pilots](../04-control/ai/battle-pilots.md)
  - [ ] Replaced for fighters by the manoeuvres of pilot AI.
- [Pilot AI](../04-control/ai/pilot-ai.md)
  - [ ] Perception with delay, pursue and break, gun solution, friendly-fire hold.
  - [ ] Utility data files, skill profiles, decision log.
- [AI tuning and debugging](../04-control/ai/tuning.md)
  - [ ] Decision records, the explain query, duel metrics.
  - [ ] Scenario matrix in the headless runner with mirroring and seeds.
- [Formations](../04-control/fleet/formations.md)
  - [x] Simple places for a group order: keep, line, wedge, wall, column, spaced by size.
  - [ ] Virtual frame, `wedge` and `finger_four`, wingmen holding slots behind a player.
- [Orders](../04-control/fleet/orders.md)
  - [x] Order records, queue, move, area, attack, protect, behaviour, fire rules.
- [Squadrons and drones](../04-control/fleet/squadrons-and-drones.md)
  - [x] Squadrons of a hangar with standing orders, and the panel to command them.
  - [ ] Pairs, wingman behaviour, quick commands.
- [Camera](../04-control/piloting/camera.md)
  - [ ] turret camera, transitions, picking.
- [Flying fighters](../04-control/piloting/flying-fighters.md)
  - [ ] targeting, lead marker, power and shield keys, boost.
- [Input and bindings](../04-control/piloting/input-and-bindings.md)
  - [ ] full Fighter table, schemes, gamepad.
  - [x] The command view has its own keys, and the key menu shows only the keys of the present view.
- [Taking and releasing control](../04-control/taking-and-releasing-control.md)
  - [ ] `ControlAuthority` stack, `take`, `release`, blend.
  - [ ] adopt-state rules and situation card.
  - [ ] killcam and death hop.
  - [ ] collision guard against hulls; M7 and M8 add rocks and terrain.
- [Time control](../04-control/time-control.md)
  - [ ] snapshot rings, rewind, auto-slow.
  - [ ] branches and rewind bar.
- [Battle screen and scenes](../04-control/ui/battle-screen.md)
  - [x] Drawer over the command view, ships placed by hand.
- [HUD](../04-control/ui/hud.md)
  - [x] reticle, lead, bracket, speed, shields, hull, off-screen arrows, alerts.
  - [ ] situation card and wing state.
- [Tactical view](../04-control/ui/tactical-view.md)
  - [x] Command view, plane, stems, signs, selection, groups, gun ranges, fleet list, views.
  - [x] Holograms with height, free direction and roll; routes, areas, attack, protect.
- [UI framework](../04-control/ui/ui-framework.md)
  - [ ] marker renderer, `ui.set_value`, `ui.drag`. Query and command binding, `/ui/tree` and `ui.click` were built in M1; markers are drawn with ImGui until then.

### Content

- [Checking and merging a new ship](../05-content/new-ship/checking-and-merging.md)
  - [x] One command for all final checks, and the list of earlier mistakes.
- [Components and strength of a new ship](../05-content/new-ship/components-and-strength.md)
  - [x] `zonekit.py`, `duels.py` and the Victory's source as the example.
- [Turrets and weapons of a new ship](../05-content/new-ship/turrets-and-weapons.md)
  - [x] Rules for own turrets, gun steps, missiles, arcs and lines, from the work on the Victory.
- [Building a ship, the workflow](../05-content/new-ship/workflow.md)
  - [x] Guide and tools taken from the work on four great ships.
- [Mon Calamari star cruiser](../05-content/ships/star-wars/mon-calamari-cruiser.md)
  - [x] Two flight decks with gates, lamps and 36 X-wings, four torpedo tubes in the bow.
- [TIE/ln starfighter](../05-content/ships/star-wars/tie-fighter.md)
  - [ ] ship file and grey hull; pilot AI flies it against the X-wing.
  - [ ] wing and pylon damage with mass change.
- [Venator Star Destroyer](../05-content/ships/star-wars/venator.md)
  - [x] Four hangars with doors, hatch, lamps, torpedo tubes.
- [Victory I Star Destroyer](../05-content/ships/star-wars/victory-star-destroyer.md)
  - [x] 80 tubes behind hatches, belly hangar with doors, 24 TIEs.
- [T-65B X-wing](../05-content/ships/star-wars/x-wing.md)
  - [ ] cannons with convergence, gas for 4,000 shots and launchers (built), shield generator, cockpit camera, astromech repair hook. *(being built)*
  - [ ] S-foil animation and both weapon states.
<!-- steps:end -->
