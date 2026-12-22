# World

Everything a ship flies through: distances and reference frames, gravity, asteroids, debris, planet terrain, air, weather and the ground fight. All of it is simulation state or a pure function of simulation state. The camera never changes it.

| Folder | Covers |
| --- | --- |
| [space/](space/README.md) | Frames and precision, gravity and orbits, asteroid fields, debris |
| [planets/](planets/README.md) | Terrain, atmosphere, clouds and weather, flight in air, combat near the ground |

The command domain `world` belongs to this folder. Flight physics is in [flight](../02-simulation/flight/README.md), sensors in [sensors](../02-simulation/ship-systems/sensors.md), drawing basics in [rendering](../01-engine/rendering/README.md) and pilot behaviour in [pilot AI](../04-control/ai/pilot-ai.md).

Delivery: frames from [M1](../06-roadmap/README.md), space content in M7, planets in M8.
