# Conventions

These rules apply to all code, data files and documents. Where another document disagrees, this one wins.

## Units

SI everywhere. Every field name carries its unit as a suffix.

| Quantity | Suffix | Note |
| --- | --- | --- |
| Length | `_m`, `_km` | |
| Speed, acceleration | `_mps`, `_mps2` | |
| Mass | `_kg`, `_t` | tonne = 1,000 kg |
| Force, torque | `_n`, `_kn`, `_mn`, `_nm` | `_mn` = meganewton, `_nm` = newton metre |
| Power, energy | `_w`, `_mw`, `_j`, `_mj` | `_mw` = megawatt, `_mj` = megajoule |
| Temperature | `_k` | kelvin |
| Time | `_s`, `_ticks` | 60 ticks = 1 second |
| Angle, turn rate | `_deg`, `_dps` in data; `_rad`, `_radps` in code | converted once, on load |
| Fractions | `_frac` | 0 to 1 |

## Axes

Engine space is right-handed: **+X right, +Y up, −Z forward**. One unit is one metre.

Data files never use raw axes for positions on a ship. They use named directions, and the loader converts them:

```json
{ "at": { "right_m": 0, "up_m": 14, "fwd_m": 10 } }
```

- Azimuth 0° is forward and increases to the right (starboard). Elevation is positive upwards.
- In Blender, ships face +Y with +Z up. The exporter converts to engine space.
- A ship's origin is its centre of mass when undamaged and fully loaded.
- Firing arcs are written in the ship's frame, as `[from, to]` measured clockwise when looking along the mount's axis towards the hull.

## Positions

- Simulation positions are 64-bit, in one inertial frame per star system. At 1 AU from the origin this still resolves about 0.03 mm.
- Each planet also has a rotating, planet-fixed frame. Terrain, bases and ground units are stored in it, and ships below 100 km simulate in it.
- Speed limits and "stop" are measured against a **flight reference**: the ground when low, a circular orbit higher up, the star in deep space, or a chosen ship. Without this, assist would brake an orbiting ship until it fell.
- The renderer subtracts the camera position in 64-bit and sends 32-bit offsets to the graphics card.

## Ids and paths

Ids are lowercase with underscores and never change: `isd_01`, `red_squadron`, `dorsal_07`. Paths join them: `/ships/isd_01/turrets/dorsal_07`.

## Commands, queries and events

- Command: `domain.verb` or `domain.verb_noun`, such as `fleet.set_formation`.
- Event: `domain.past_tense`, such as `ship.destroyed`.
- Query: a path, optionally with a filter.

| Domain | Covers | Specified in |
| --- | --- | --- |
| `sim` | Time control, stepping, snapshots, rewind | 04-control/time-control |
| `control` | Taking and releasing control | 04-control |
| `helm` | Throttle, turn, translation, flight modes | 02-simulation/flight |
| `ship` | Spawning, ship-wide state | 02-simulation/ship-systems |
| `power`, `heat` | Allocation, cooling | 02-simulation/ship-systems |
| `sensor` | Scans, tracks, target lists | 02-simulation/ship-systems |
| `viewer` | The ship viewer | 04-control/ui |
| `battle`, `scene` | Battle screen, scene files | 04-control/ui |
| `command` | Command view: choosing ships, placing, whose eyes | 04-control/ui |
| `pilot` | Ships that fly themselves | 04-control/ai |
| `weapon` | Fire, target, groups, fire modes | 02-simulation/weapons |
| `shield`, `damage` | Facings, layers, repair, test damage | 02-simulation/defence-damage |
| `world` | Systems, planets, asteroids, gravity | 03-world |
| `fleet`, `group`, `formation`, `order`, `plan` | Fleet command | 04-control/fleet |
| `squadron`, `hangar` | Fighters and drones | 04-control/fleet |
| `ai` | Skill, doctrine, behaviour choice | 04-control/ai |
| `camera`, `ui`, `input` | View and interface | 04-control |
| `render`, `audio` | Screenshots, debug views, quality | 01-engine |
| `asset`, `data` | Loading, validation, hot reload | 01-engine, 05-content |
| `test`, `perf` | Assertions, benchmarks | 01-engine |
| `cmd`, `query`, `event` | Discovering commands, reading state, the event log | 01-engine/ai-access |
| `script` | Loading and running Luau scripts | 01-engine/core |

A command belongs to exactly one document, in the table called "Commands". Other documents link to it.

## Core component names

| Area | Components |
| --- | --- |
| Motion | `Transform`, `RigidBody`, `MassProperties`, `Engine`, `Thruster`, `FlightComputer`, `HandlingProfile` |
| Ship systems | `Reactor`, `PowerBus`, `PowerConsumer`, `HeatNode`, `Sensor`, `Track`, `FtlDrive` |
| Weapons | `WeaponMount`, `Weapon`, `FiringArc`, `FireControl`, `Projectile`, `Beam`, `Guided` |
| Defence | `ShieldFacing`, `VoidShield`, `ArmourPlate`, `HullZone`, `ZoneJoint`, `ComponentHealth`, `ComponentPart` |
| Command | `ControlAuthority`, `HelmIntent`, `WeaponIntent`, `Order`, `OrderQueue`, `Formation`, `FormationSlot`, `Squadron` |
| World | `GravitySource`, `Planet`, `Atmosphere`, `AsteroidField`, `SurfaceContact`, `Repulsor`, `AeroBody`, `Debris`, `Obscurant` |

## Reference scenes

Every performance number names one of these.

| Scene | Contents |
| --- | --- |
| R1 Duel | 2 fighters |
| R2 Corvettes | 2 corvettes, 12 fighters |
| R3 Capital | 1 Star Destroyer, 4 corvettes, 36 fighters |
| R4 Stress | 2 Star Destroyers, 2 Lunar cruisers, 10 corvettes, 100 fighters; about 530 turrets and 5,000 live shots. Until the Lunar exists (M9), a third and fourth Star Destroyer stand in, which gives 600 turrets |
| R5 Asteroids | R2 inside a field with 100,000 visible rocks, 2,000 of them moving under physics |
| R6 Atmosphere | 1 corvette, 24 fighters between 50 m and 20 km above a real-scale planet |
| R7 Orbit to ground | 1 Star Destroyer in low orbit, 24 fighters descending to the surface without loading |

## Budgets

| Budget | Value |
| --- | --- |
| One simulation tick, scene R4 | 4 ms average, 8 ms worst, across the job system |
| Graphics frame, floor | 16.6 ms |
| Graphics frame, goal in R4 and R6 | 10 ms |
| Graphics memory | 13 GB, leaving 3 GB for Windows and other apps |
| Main memory | 16 GB |

## Glossary

- **Tick:** one simulation step, 1/60 second.
- **Snapshot:** a read-only copy of the state that rendering uses, or a saved copy used to rewind.
- **Intent:** what a controller wants a station to do, before the ship's limits are applied.
- **Mount:** one weapon position, fixed or turning.
- **Facing:** one side of a ship covered by its own shield pool.
- **Handling profile:** the settings that make a ship fly like its source material.
- **Assist:** the flight computer cancelling unwanted drift.
- **Doctrine:** the rules that decide how an AI captain prefers to fight.
