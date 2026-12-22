# M9: Second setting

Needs: M5, M6. Back to the [roadmap](README.md).

## Goal

Warhammer 40k ships join: the Lunar cruiser, Sword frigate and Fury interceptor, with void shields, macrocannons, lances and capital torpedoes. This proves the engine is not a Star Wars engine.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Void shields, as a rule module | Layers fall and return as [specified](../02-simulation/defence-damage/shields/void.md) |
| B | Lances, macrocannon salvos, capital torpedoes | Point defence stops some torpedoes, not all |
| C | Gothic hull kit; Fury, then Sword, then Lunar | Each loads from files alone |
| D | Imperium tactics for captains and fleets | A Lunar turns its broadside without being told |
| E | Balance runs across both settings | The exit test below |

## Exit test

- Both settings fight in one battle, and no file in `sim/` mentions a setting or ship by name.
- Lunar against Star Destroyer lasts 8 to 15 minutes and either side can win. The paper model gives 11.1 minutes and 48% Lunar wins.
- R4 now runs with its real ships at 60 fps.

## Risks

- **Ornament.** Gothic hulls carry far more surface detail than Star Wars ones. Watch memory.
- **The balance model ignores movement.** Expect to retune after watching real fights.

## Tasks

<!-- steps:start -->
0 of 27 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Engines, shields and re-entry](../01-engine/rendering/effects/engines-and-shields.md)
  - [ ] Void shield layers.
- [Weapon fire and particles](../01-engine/rendering/effects/weapon-fire.md)
  - [ ] Lance beams, macrocannon shell and capital torpedo effects.
- [Many lights](../01-engine/rendering/lighting/many-lights.md)
  - [ ] Beam and salvo lights for the second setting; retune.

### Simulation

- [Hull break-up](../02-simulation/defence-damage/hull-breakup.md)
  - [ ] Warhammer ships, and breaks driven by reactor explosions.
- [The shield as a net](../02-simulation/defence-damage/shields/shield-net.md)
  - [ ] How tears act on stacked void layers.
- [Void shields](../02-simulation/defence-damage/shields/void.md)
  - [ ] Layers, absorb, dissipation, re-raise, events.
  - [ ] Pass-through, generator damage, venting.
  - [ ] Retune against the time-to-kill scenarios.
- [Zones, components and parts](../02-simulation/defence-damage/ship-structure.md)
  - [ ] Zones for the three Warhammer ships.
- [Handling profiles](../02-simulation/flight/handling-profiles.md)
  - [ ] Fury, Sword, Lunar.
- [Crew and repair](../02-simulation/ship-systems/crew-and-repair.md)
  - [ ] Lunar cruiser scale and balance.
- [FTL drives](../02-simulation/ship-systems/ftl.md)
  - [ ] Warp drive and incidents.
- [Power and heat](../02-simulation/ship-systems/power-and-heat.md)
  - [ ] Vents and overcharge.
- [Beams and ion](../02-simulation/weapons/beams-and-ion.md)
  - [ ] Lance state machine, per-tick ray, sweep, ablation.
- [Guided weapons](../02-simulation/weapons/guided-weapons.md)
  - [ ] Capital torpedoes, hit points, salvo shaping.
- [Point defence](../02-simulation/weapons/point-defence.md)
  - [ ] Capital torpedo saturation tuning.
- [Projectiles](../02-simulation/weapons/projectiles.md)
  - [ ] Shells with mass and recoil.

### Control

- [Captain AI](../04-control/ai/captain-ai.md)
  - [ ] Void shield handling, torpedo and lance runs, Imperium doctrine.
- [Fleet AI](../04-control/ai/fleet-ai.md)
  - [ ] Imperium doctrine and salvo-weapon timing.
- [Orders](../04-control/fleet/orders.md)
  - [ ] `ram` with damage from the contact model.

### Content

- [Blender recipes](../05-content/asset-pipeline/blender-recipes.md)
  - [ ] Gothic kit with hand-made ornament. A first scripted kit was built in M2. *(being built)*
- [Fury interceptor](../05-content/ships/warhammer-40k/fury-interceptor.md)
  - [ ] ship file and recipe; lascannon and missile rules.
  - [ ] squadron behaviour against TIE and X-wing to check cross-setting balance.
- [Lunar-class cruiser](../05-content/ships/warhammer-40k/lunar-cruiser.md)
  - [ ] hull bays, macrocannon salvos, lances, torpedoes, void layers. Hull and lances were built in M2. *(being built)*
  - [ ] broadside doctrine; fight the Star Destroyer and tune to the 8 to 15 minute target.
- [Sword-class frigate](../05-content/ships/warhammer-40k/sword-frigate.md)
  - [ ] hull from the bay kit; battery turrets, point defence, void shield. Built in M2 except the void layers. *(being built)*
  - [ ] escort doctrine for captain AI.
<!-- steps:end -->
