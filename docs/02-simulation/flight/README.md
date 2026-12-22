# Flight

Newtonian rigid bodies with a flight computer on top (D-008). A controller states what it wants, the computer picks engine settings within their limits, and physics does the rest.

| Document | Covers |
| --- | --- |
| [Rigid body and inertia](rigid-body-and-inertia.md) | Mass, centre of mass, inertia, integration, collisions, the force interface |
| [Propulsion](propulsion.md) | Engines, thrusters, torquers, spool-up, damage, fuel, exhaust |
| [Flight computer](flight-computer.md) | Control loops, thrust allocation, assist modes, autopilot |
| [Handling profiles](handling-profiles.md) | How each ship feels, with a profile and derived figures for every hull |

Order in one tick: the flight computer writes actuator commands (step 3), engines and world forces are gathered (step 5), Jolt steps (step 6).

Related: [piloting input](../../04-control/piloting/input-and-bindings.md), [pilot AI](../../04-control/ai/pilot-ai.md), [scale and frames](../../03-world/space/scale-and-frames.md).
