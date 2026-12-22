---
title: Turret aiming and arcs
area: 02-simulation/weapons
milestones: [M2, M3, M4, M5]
depends_on: [02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Turret aiming and arcs

## Summary

Each mount is a two-axis servo with rate, acceleration and stop limits, working in the frame of a moving, rotating ship. Own-hull blocking is baked into one bit mask per mount, so the runtime check is one bit read. Lead is solved exactly for constant velocity and then corrected for target acceleration and gravity.

## Design

### Frames and kinematics

A mount has a fixed base pose in the hull: position, up axis and zero-azimuth direction. Ship files write arcs in the ship's frame ([format](../../../05-content/ship-file-format.md#frames-and-directions)); the loader converts them to the mount frame once. A target direction is converted world → ship → mount. Then:

```text
d      = unit aim direction in the mount frame (+X right, +Y up, -Z forward)
az_des = atan2(d.x, -d.z)
el_des = asin(d.y)
```

The barrel tip is not at the pivot. The muzzle position and velocity are computed from the current angles, and the velocity includes ship rotation:

```text
p_muzzle = p_ship + R_ship * r_muzzle
v_muzzle = v_ship + w_ship x (R_ship * r_muzzle)
```

### Servo

Both axes use the same step, once per tick. `ff` is the rate the desired angle is already moving at, mostly from the ship turning, so a turret holds a target while its ship rolls.

```text
e       = shortest_allowed(angle_des - angle)
brake   = min( sqrt(2 * accel * |e|), |e| / dt )
w_des   = clamp(ff + sign(e) * brake, -w_max, +w_max)
w      += clamp(w_des - w, -accel*dt, +accel*dt)
angle  += w * dt            (at a stop: clamp angle, set w = 0)
```

- A full-circle mount takes the short way. A limited arc never crosses its dead zone.
- Near the zenith the azimuth rate needed grows without limit. No special case: the turret lags and cannot fire until it catches up. This is a real blind spot.
- Power loss scales `w_max` and `accel`. A degraded traverse component does the same.
- A mount is **on target** when the angle between barrel and aim direction is below `max(fire_tolerance, target angular radius)`.

### Own-hull occlusion mask

One bit per direction: can a shot leave this mount without hitting its own ship.

- Grid: 360 azimuth × 180 elevation cells of 1°. 64,800 bits = 8,100 bytes per mount.
- 135 mounts = 1.09 MB. 530 mounts unshared = 4.3 MB. Ships of the same type share masks.
- Bake: a data tool casts rays from the muzzle arc against the hull collision shapes. Each neighbouring turret is added as a fixed cylinder covering its whole sweep. Blocked cells are grown by one cell to cover muzzle offset.
- File: `data/ships/<ship>/arcs.bin`, a built output keyed by a hash of the hull recipe.
- Runtime: fire is allowed only if the bit at the current barrel angle is set. Target choice reads the bit at the desired angle.
- Damage: when a hull zone leaves the ship, affected masks are rebaked on a job. The new mask takes effect exactly 120 ticks later (the tick waits if the job is late), so replays match. A full mount is 64,800 rays, about 65 ms on one core (estimate).

Turrets do not block each other exactly. The fixed cylinder is conservative.

### Lead

Let `p` be target position minus muzzle position, `v` be target velocity minus muzzle velocity, and `s` the muzzle speed. The shot inherits `v_muzzle`, so:

```text
|p + v t| = s t
(v.v - s^2) t^2 + 2 (p.v) t + p.p = 0

A = v.v - s^2,  B = 2 p.v,  C = p.p
if |A| < 1e-6:  t = -C / B
else:  q = -(B + sign(B) sqrt(B^2 - 4AC)) / 2;  roots q/A and C/q
take the smallest positive root; none means no solution
```

Then correct for acceleration with two fixed iterations:

```text
a_rel = k_a * a_target_estimate - g_at_shot      (g is zero for bolts without gravity)
repeat 2 times:
    p' = p + 0.5 * a_rel * t^2
    t  = solve quadratic(p', v)
aim_dir = normalize(p + v t + 0.5 * a_rel * t^2)
```

`k_a` is the gunner's trust in the acceleration estimate (0 to 1). Target position, velocity and acceleration come from the ship's [sensor track](../../ship-systems/sensors.md), not from true state. A poor track means a poor shot.

Why range matters: a light turbolaser at 8 km takes 3.2 s. A fighter changing direction at 60 m/s² moves ½ × 60 × 3.2² = 307 m in that time. Heavy guns cannot snipe fighters, and no rule is needed to say so.

### Aim error

Two parts, both from the mount's own random stream:

- **Solution bias:** a slowly wandering offset, the same for every barrel. Its size settles while the gunner holds one target.

```text
sigma(t) = sigma_min + (sigma_0 - sigma_min) * exp(-t_on_target / tau)
sigma   *= (1 + damage_frac) * (1 + track_rate / w_max)
bias     = first-order random walk with standard deviation sigma and time constant 1 s
```

- **Dispersion:** a fresh cone angle per shot, a property of the weapon.

### Convergence

Multi-barrel turrets toe each barrel in to the intercept point, limited to 2°. Fighter guns have a 3° gimbal: with a lock inside the cone they aim at the lead point, otherwise they cross at `convergence_m` (default 500 m).

### Recoil

Weapons with `shot_mass_kg > 0` apply `-shot_mass * s * dir` as an impulse at the mount, which pushes and turns the ship. Energy weapons have zero mass. A 1 t macrocannon shell at 2,000 m/s on a 28-million-tonne ship changes its speed by 0.07 mm/s, so this matters only for small ships with big guns.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Fighter gimbal | ±3° | 0 to 10° | tuned |
| Light turbolaser traverse / accel | 45°/s, 90°/s² | 20 to 90 | estimate |
| Heavy turbolaser turret | 15°/s, 20°/s² | 5 to 30 | estimate |
| Point defence mount | 120°/s, 360°/s² | 60 to 200 | estimate |
| CR90 turret | 40°/s, 80°/s² | 20 to 90 | estimate |
| Macrocannon broadside | 3°/s, arc ±30° | 1 to 10 | estimate |
| Fire tolerance | 0.2° | 0.05 to 2° | tuned |
| Dispersion, light / heavy / fighter / PD | 1.5 / 1.0 / 2 / 4 mrad | 0.2 to 10 | tuned |
| Solution bias start / floor (regular) | 6 / 2 mrad | 0.5 to 20 | tuned |
| Settling time (regular) | 4 s | 1 to 10 s | tuned |

## Data

```cpp
struct WeaponMount { u32 ship; Vec3 pivot; Quat base; float az, el, w_az, w_el;
                     u32 mask_id; u8 barrels; RandomStream rng; };
struct FiringArc   { float az_min, az_max, el_min, el_max; };
```

```json
{ "id": "dorsal_07", "weapon": "turbolaser_heavy", "barrels": 2, "axis": "up",
  "at": { "right_m": 62, "up_m": 118, "fwd_m": -240 },
  "arc": { "az_deg": [-170, 170], "el_deg": [-5, 85] },
  "traverse_dps": 15, "traverse_accel_dps2": 20, "hp": 6000 }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.aim` | `mount`, `direction` or `point` | Sets a manual aim intent for a controlled mount |
| `weapon.fire` | `mount` or `group`, `down` | Holds or releases the trigger |
| `weapon.set_convergence` | `ship`, `distance_m` | Sets fixed-gun convergence range |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/turrets/<mount>` | Angles, rates, on-target flag, reload, target, `shots_fired`, and `blocked_by`: `none`, `outside_arc`, `own_hull`, `friendly`, `no_target`, `out_of_range`, `traversing`, `reloading`, `no_power`, `no_ammo`, `destroyed`, `hold_fire` |
| `/ships/<id>/turrets/<mount>/arc` | The mask, for the firing-arc debug view |
| `weapon.fired` | Projectile id, mount, barrel index, weapon id, muzzle position and velocity, target, tick |

## Performance

Scene R4: 530 servos and lead solves at 60 Hz, under 0.1 ms. Mounts are stored as arrays grouped by ship, processed in parallel by ship. Masks cost at most 4.3 MB.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Slew time | 15°/s, 20°/s² turret turns 90° | Settles in 6.75 s ± 0.05, overshoot < 0.1° |
| Hold while rolling | Fixed target, ship rolls 10°/s | Error < 0.1° after 1 s |
| Lead | No error, target at constant velocity, 5 km | 100 of 100 bolts pass within 1 m |
| Accelerating target | Constant 10 m/s², `k_a` = 1 | Miss < 2 m at 5 km |
| Own hull | Every mount fires across its whole arc | Zero hits on own ship |
| Arc image | Debug view of one Star Destroyer mount | Matches reference image |

## Build steps

1. [~] M2: Mount components and servo, driven by a fixed direction, 135 instances. They are parts with health that turn the same way for the eye and for hits; the servo and aiming are missing.
2. [x] M3: Muzzle velocity, constant-velocity lead, fighter gimbal and convergence. Built in M2 as [fire adjustment](../fire-adjustment.md).
3. M4: Mask bake tool, runtime bit test, debug view.
4. M4: Acceleration correction, aim error, recoil.
5. M5: Rebake after hull zones separate.

## Sources

- Servo, intercept quadratic and error model are from memory (standard methods).
