---
title: Atmospheric flight
area: 03-world/planets
milestones: [M8]
depends_on: [02-simulation/flight/rigid-body-and-inertia.md, 02-simulation/flight/propulsion.md, 02-simulation/flight/flight-computer.md, 03-world/space/scale-and-frames.md]
status: draft
---

## Summary

Air adds drag, lift, moment and heating to the same physics used in space, computed per ship from a short `aero` block. Engines work as they do in vacuum; there are no control surfaces. Thrusters remain far stronger than gravity for fighters, so aerodynamics shapes how ships feel rather than whether they can fly.

## Design

### Air

Earth-like planets use the US Standard Atmosphere 1976, stored as a table and interpolated in `ln(density)`. Density is zero above 100 km.

| Altitude | Density kg/m³ | Speed of sound m/s |
| --- | --- | --- |
| 0 | 1.225 | 340 |
| 5 km | 0.736 | 321 |
| 10 km | 0.414 | 300 |
| 20 km | 0.0889 | 295 |
| 30 km | 0.0184 | 302 |
| 50 km | 0.00103 | 330 |
| 70 km | 0.0000828 | 297 |

### Forces

Added in the force gathering step of [flight](../../02-simulation/flight/README.md), in the ship's body frame:

```text
v_air = v_ship - wind(p, t)                 in the planet frame
q     = 0.5 * rho * |v_air|²
alpha = angle of attack, beta = sideslip
CL    = clamp(cl_slope * alpha) below stall, sin(2*alpha) well past it, blended over 8°
CD    = cd0 * wave(M) + k * CL²  (+ 1.2 * sin²alpha past stall)
L = q * S * CL        D = q * S * CD        side = q * S_side * cs * beta
M = r_cp x (L + D)  - q * S * len² * c_damp * w / |v_air|
k = 1 / (pi * e * AR),  AR = span² / S
wave(M) = 1 below M 0.8, rising to 1.8 at M 1.2, falling to 1.4 at M 5
```

Drag is applied implicitly (`v1 = v / (1 + k_d*|v|*dt)`) so light debris cannot reverse in one tick. Shielded hulls get the same aero forces; the shield is inside the hull outline.

### Controls

Attitude comes from thrusters and engine gimbals, as in space. The [flight computer](../../02-simulation/flight/flight-computer.md) sees the aero force and moment and counters them up to engine authority. It also limits angle of attack so load stays under the ship's structural and crew limit (start: 150 m/s² for fighters, a little above an X-wing's 120 m/s² of upward thrust), because at 400 m/s at sea level `q` is 98 kPa and an X-wing wing could make 376 m/s². Assist speed limits are measured against the air near the ground; a [flight reference](../space/gravity-and-orbits.md#flight-reference-and-orbital-speeds) higher up.

### X-wing worked examples

Mass 10 t, 12.5 m long, 11 m span ([baselines](../../00-foundation/baselines.md)). Aero values are estimates: `S` = 40 m², AR = 3.0, `e` = 0.7, so `k` = 0.150.

| S-foils | `cd0` | `cl_slope` per rad | `CLmax` | Effect |
| --- | --- | --- | --- | --- |
| Closed | 0.045 | 2.5 | 0.96 | Fast, cannons cannot fire |
| Attack (open) | 0.070 | 2.5 | 0.96 | More drag and yaw damping, better sideslip stability |

**Terminal velocity**, `v = sqrt(2 m g / (rho * S * CD))`, sea level:

| Attitude | `CD` | Speed |
| --- | --- | --- |
| Belly first | 1.2 | 58 m/s |
| Nose first, closed | 0.045 | 298 m/s |
| Nose first, open | 0.070 | 239 m/s |

At 10 km, multiply by 1.72.

**Glide, engines out.** Best lift-to-drag is `1 / (2 * sqrt(cd0 * k))`:

| S-foils | L/D | Speed | Sink | Alpha | Range from 10 km |
| --- | --- | --- | --- | --- | --- |
| Closed | 6.1 | 86 m/s | 14 m/s | 12.5° | about 61 km |
| Open | 4.9 | 77 m/s | 16 m/s | 15.6° | about 49 km |

**Stall:** `v = sqrt(2 m g / (rho * S * CLmax))` = 65 m/s at sea level, 111 m/s at 10 km. With engines, stall only means lift is replaced by thrust: upward thrust is 120 m/s², twelve times gravity.

**Top speed in air** with 600 kN (60 m/s²) and wave drag: 550 m/s closed, 440 m/s open at sea level. The 400 m/s assist limit holds in either.

### Ship classes

| Ship | `S` m² (estimate) | Behaviour in air |
| --- | --- | --- |
| X-wing | 40 | As above; S-foils take 2 s to move |
| TIE | front area 8, side 45 | Almost no lift. Panels act as sails: weathervanes, drifts in wind, slow at about 55 m/s belly-down. Holds itself up on thrust |
| Falcon | 700 | Lifting disc, `cd0` 0.05, rolls steadily, repulsors for low speed |
| Fury | 900 | Stubby wings, stall 94 m/s, terminal 77 m/s flat; wide turns above 200 m/s |
| CR90 | 2,500 | No useful lift; repulsors carry it |
| Star Destroyer | 788,000 planform | Hovers on [repulsorlift](../space/gravity-and-orbits.md#repulsorlift). Drag at 120 m/s is 0.6 GN against 320 GN of thrust: negligible. A dead one falls almost as in vacuum (terminal about 820 m/s) |
| Sword, Lunar | none needed | Built for vacuum. No entry: below 80 km they take structural damage from load and heat |

### Heating and re-entry

```text
flux = 1.74e-4 * sqrt(rho / r_nose) * |v_air|³      W/m²   (Sutton-Graves)
T_surface = (flux / (0.85 * 5.67e-8))^(1/4)
```

X-wing at 70 km and 7.8 km/s with 1 m nose radius: 750 kW/m², about 2,000 K. At 400 m/s at sea level: 12 kW/m², harmless. Heat goes to the hull's `HeatNode` ([power and heat](../../02-simulation/ship-systems/power-and-heat.md)). A live deflector takes the load and drains; with no shield, parts facing the flow take damage above their rating. Fighters can brake with engines to enter slowly; heating is a price for speed, not a fixed cost. Plasma glow is drawn from the flux value and blinds sensors above 300 kW/m² (published as a flag).

### Sound and engine changes

Passing Mach 1 raises `world.sonic_boom`; audio delays it by distance. Below 100 m a boom shakes the camera and kicks up dust. Ion engines keep their thrust in air. Effects and sound change with density. Twin ion engines scream; 40k plasma drives roar.

### Crash and belly landing

At contact, with `vn` the speed into the surface and `vt` along it:

| Condition | Result |
| --- | --- |
| Gear down, `vn` ≤ 5, `vt` ≤ 40, slope ≤ 10° | Landed |
| `vn` ≤ 10, `vt` ≤ 80, slope ≤ 10°, belly first | Belly landing: skid with friction 0.4, hull and lower components damaged |
| Otherwise | Impact damage from `0.5 * m * vn²` plus tangential share; over hull strength, destroyed |
| Water | Same rules with limits halved; the ship then sinks |

Skidding ships plough dust and leave a scorch decal.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `load_limit_mps2` | 150 | 50 to 200 | estimate |
| `stall_deg` | 22 | 15 to 30 | estimate |
| `oswald_e` | 0.7 | 0.5 to 0.9 | estimate |
| `skin_emissivity` | 0.85 | 0.5 to 0.95 | estimate |
| `skid_friction` | 0.4 | 0.2 to 0.8 | estimate |

## Data

```cpp
struct AeroBody { float s_m2, span_m, cd0, cl_slope, stall_rad, s_side_m2, nose_r_m; vec3 cp_m; };
```

```json
{ "aero": { "s_m2": 40, "span_m": 11, "cd0": 0.045, "cl_slope": 2.5, "stall_deg": 22,
  "configs": { "foils_open": { "cd0": 0.07 } } } }
```

## Commands

None. S-foils are a ship configuration set by `helm` or `ship` commands owned elsewhere; this document only reads the state.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/air/{ship}` | Density, airspeed, Mach, `q`, alpha, flux, load |
| `world.sonic_boom` | Ship, position, Mach |
| `world.ship_landed` | Ship, kind (gear, belly), speeds |
| `world.ship_crashed` | Ship, speeds, point |

## Performance

Scene R6: 25 ships under 0.05 ms per tick; 1,000 debris pieces use drag only, under 0.2 ms.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Terminal | X-wing dropped belly first, engines off | 58 m/s ± 3% at sea level |
| Glide | Engines off from 10 km, closed foils | Range 55 to 65 km |
| Stall | Level flight without thrust, slowing | Lift lost below 65 m/s ± 5% |
| Top speed | Full thrust, sea level, closed | 550 m/s ± 5% with assist off |
| Re-entry | 7.8 km/s at 70 km | Flux 750 kW/m² ± 2% |
| Landing | The table rows | Each gives its stated result |

## Build steps

1. M8: density table, drag and implicit integration.
2. M8: lift, moments, stall, S-foil configurations.
3. M8: heating and re-entry damage.
4. M8: crash, landing and skid; sonic events.

## Sources

- US Standard Atmosphere 1976 layer formulas: from memory, recomputed in Python.
- Sutton-Graves constant: from a search excerpt of secondary papers citing [NASA TR R-376](https://ntrs.nasa.gov/citations/19720003329); not read in full.
- Aerodynamic formulas: from memory. Aero coefficients are estimates.
