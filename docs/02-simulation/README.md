# Simulation

Everything that happens to a ship: how it moves, how its systems work, how it shoots and how it breaks. All of it lives in the `sim` library and runs headless ([architecture](../00-foundation/architecture.md)).

| Folder | Covers |
| --- | --- |
| [flight](flight/README.md) | Mass and inertia, engines, the flight computer, per-ship handling |
| [ship-systems](ship-systems/README.md) | Power, heat, sensors, FTL, crew |
| [weapons](weapons/README.md) | Turrets, fire control, projectiles, beams, missiles |
| [defence-damage](defence-damage/README.md) | Shields, armour, component damage, hull break-up |

## How they fit

Flight turns intent into force. Ship systems decide how much power and health each part has. Weapons take tracks from sensors and power from the power bus. Damage removes mass and capability, which flight and power then read back. All parts meet through components on the ship entity, not by calling each other.

Aerodynamics and gravity live with the world: [atmospheric flight](../03-world/planets/atmospheric-flight.md), [gravity and orbits](../03-world/space/gravity-and-orbits.md). They plug into the force interface in [rigid body and inertia](flight/rigid-body-and-inertia.md#force-gathering).
