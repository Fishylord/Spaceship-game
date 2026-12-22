# Weapons

Every gun, launcher and turret is a separate simulated part that aims, reloads, fires, takes damage and can be taken over by the player. All shots are real objects or real rays.

| Document | Covers |
| --- | --- |
| [Turret aiming and arcs](turrets/aiming-and-arcs.md) | Mount motion, own-hull masks, lead, aim error, convergence, recoil |
| [Fire control](turrets/fire-control.md) | Target choice, assignment, groups, fire modes, gunner skill |
| [Projectiles](projectiles.md) | Bolts and shells: storage, hit tests, gravity, falloff |
| [Fire adjustment](fire-adjustment.md) | Where a target can be, the odds of a hit, and spreading shots over it |
| [Beams and ion](beams-and-ion.md) | Lances, beam sweep, ion disable and recovery |
| [Guided weapons](guided-weapons.md) | Missiles and torpedoes, seekers, countermeasures |
| [Point defence](point-defence.md) | Threat ranking and saturation |

Flow in one tick: fire control picks targets, turrets move and fire, projectiles, beams and guided weapons move, then [defence and damage](../defence-damage/README.md) resolves the hits. Power, sensors and crews are in [ship systems](../ship-systems/README.md). Visuals are in [weapon fire effects](../../01-engine/rendering/effects/weapon-fire.md).
