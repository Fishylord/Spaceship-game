---
title: Turret aiming and arcs
area: 02-simulation/weapons
milestones: [M2, M3, M4, M5]
depends_on: [02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Turret aiming and arcs

## Summary

Each mount is a two-axis servo with rate, acceleration and stop limits, working in the frame of a moving, rotating ship. Two small tables per mount keep shots and barrels clear of the ship's own hull. Lead is solved exactly for constant velocity and then corrected for target acceleration and gravity.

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

### Clear of its own hull

A turret must neither hit its own ship nor push its barrels through it. Both are measured on the [solid shape](../../../05-content/asset-pipeline/blender-recipes.md) when the model is built (`tools/blender/arcs.py`), with every other turret standing in the way as well.

- Each turret gets two tables of 72 whole degrees, one entry per 5° of turn: `shot_free`, the lowest angle at which a shot from every barrel clears the ship, and `barrel_free`, the lowest angle at which the barrels themselves are free.
- 144 bytes per turret, kept in `shape.json`. They replace the planned bit mask of 8,100 bytes: hulls block from below, so one lowest angle per direction says it all ([D-033](../../../00-foundation/decisions.md)).
- On the way to a mark the barrels rise in time for what is coming, and take the other way round where an obstacle is higher than they can lift.
- Before each shot the turret also looks along every barrel at the exact angle. If its own ship is there, it does not fire.
- A turret whose mark lies behind the hull goes as near as it can and reports `hull_in_the_way`. So port turrets never swing across the deck to fire to starboard.
- When a hull zone leaves the ship, the tables stay as they are. They are then too careful, never too bold.

States: `rest`, `turning`, `on_target`, `hull_in_the_way`, `too_far`, `no_target`.

### Who points a turret

| Order | Then |
| --- | --- |
| The pilot looks at a spot (`weapon.aim`) and the turret's weapon is among the chosen ones | It turns there, with the lead of the ship whose hull is under the reticle added, or else of the target |
| The pilot has it, but it cannot turn or reach there, and `self_choose` is `idle` or `all` | It chooses for itself |
| Its weapon is not among the chosen ones, and `self_choose` is `idle` or `all` | It chooses for itself |
| `self_choose` is `all` | Every turret chooses for itself, also those the pilot could point. The locked target comes first |
| Otherwise | It goes back to its rest direction |

All barrels of a turret fire together. Reloading runs on while it turns.

**Choosing.** Looks round every 0.5 s: enemies in range that its own arcs reach, nearest first, weighted by the chance to hit, so heavy guns leave fighters to light ones when there is something better. On a great ship its battery picks the spot, see below. It never chooses its own side, and holds fire while a friend is in the line. Who counts as an enemy depends on the [stance](../../../04-control/ai/battle-pilots.md) of the ship. `Y` goes through `off`, `idle` and `all`; ships without a player at the helm always act as `all`.

**Spread.** A turret is a heavy thing on a bearing, so it shoots less exactly than guns fixed in a fighter. Two errors add up: `aim_error_mrad` once per salvo (the whole turret is a little off) and the weapon's `spread_deg` for each shot. Fighter guns have 0.02 to 0.05 degrees, turrets 0.17 (heavy) to 0.7 (defence guns); flak keeps its cone.

**Finding the range.** Both errors shrink while a turret keeps firing at the same target, as real gunners correct from one salvo to the next. Every turret keeps its own count, `ranged`, from 0 to 1:

```text
each salvo:   ranged += (1 - ranged) * (1 - exp(-interval / tighten_s))
spread now  = spread at first * (1 - (1 - tighten_to) * ranged)
```

`tighten_s` and `tighten_to` belong to the weapon in `data/weapons.json`; a turret kind in a ship's `layout.json` may set its own.

| Weapon | `tighten_s` | `tighten_to` |
| --- | --- | --- |
| Quad laser, defence gun, flak | 1.5 to 2 s | 0.45 to 0.6 |
| Light turbolaser, small batteries | 5 to 8 s | 0.35 |
| Medium turbolaser, laser battery | 14 to 18 s | 0.3 |
| Quad turbolaser | 28 s | 0.28 |
| Heavy turbolaser, heavy ion | 38 to 45 s | 0.25 to 0.3 |
| Macrocannon, lance | 60 to 75 s | 0.3, 0.4 |

It is lost when the target changes, over `range_forget_s` without fire, by a target that weaves (`range_dodge`: how far it can stray while the shot flies, against its size) and by the ship's own turning (`range_turn`). Aiming at another section of the same target keeps `range_shift_keep`. So a ship that holds still shoots best, and a fighter that jinks never gets a gun's full aim.

**Batteries.** Turrets of one weapon on the same side of the hull and the same deck are sorted from bow to stern into batteries of up to `battery_size`. Every `section_s` a battery that fires at a great ship picks one section of it, and all its turrets aim at one spot there:

```text
worth = how squarely it can be seen
      * how large it looks from there           (1 - section_size at worst; full from section_large x the radius of the ship)
      * (1 + section_hurt * hull lost)          (section_gutted if it is empty already)
      * (1 + section_worn * shield worn there)
      * 1.2 with a machine inside
      * (1 + section_join * other batteries on it, up to 3), but 0.3 once section_share of all are there
      * a preference of its own, 0.8 to 1.2
      * share of its turrets that can reach it
      * section_keep if it is there already
```

So a ship's fire gathers on about three to five sections, moves to where the shield is torn, and moves on when a section is empty. Turrets that cannot reach the spot choose one among themselves.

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

![the turret ring](../../../images/aiming-and-arcs/2026-12-22%20one%20ring.png)

*2026-12-22: one [ring](../../../04-control/ui/hud.md) for all turrets, with a part for each kind of gun; 117 of 135 are on the mark.*

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `range_forget_s`, `range_shift_keep` | 20 s, 0.6 | 1 to 300, 0 to 1 | tuned |
| `range_dodge`, `range_turn` | 0.5, 0.5 | 0 to 5 | tuned |
| `battery_size`, `section_s` | 6, 2 s | 1 to 30, 0.5 to 30 | tuned |
| `section_worn`, `section_hurt`, `section_gutted` | 2.5, 1.5, 0.08 | 0 to 10 | tuned |
| `section_size`, `section_large` | 0.8, 0.15 | 0 to 1, 0.01 to 1 | tuned |
| `section_join`, `section_share`, `section_keep` | 0.5, 0.4, 1.6 | 0 to 3, 0 to 1, 1 to 5 | tuned |
| Fighter gimbal | ±3° | 0 to 10° | tuned |
| XX-9 and NK-7 batteries, traverse / accel | 45°/s, 90°/s² | 20 to 90 | estimate |
| Heavy turbolaser turret | 14°/s, 16°/s² | 5 to 30 | estimate |
| Heavy ion, quad, medium | 12, 16 and 28°/s | 5 to 40 | estimate |
| Lance turret | 8°/s, 8°/s² | 3 to 20 | estimate |
| Defence turret | 70°/s, 200°/s² | 60 to 200 | estimate |
| CR90 turret | 40°/s, 80°/s² | 20 to 90 | estimate |
| Macrocannon broadside | 3°/s, arc ±30° | 1 to 10 | estimate |
| Fire tolerance, `on_target_deg` | 0.6° | 0.05 to 2° | tuned |
| Dispersion, light / heavy / fighter / PD | 1.5 / 1.0 / 2 / 4 mrad | 0.2 to 10 | tuned |
| Solution bias start / floor (regular) | 6 / 2 mrad | 0.5 to 20 | tuned |
| Settling time (regular) | 4 s | 1 to 10 s | tuned |

## Data

```cpp
struct Turret { Vec3 pos_m, up; float heading_deg, health_frac, turn_deg, raise_deg, turn_dps, raise_dps, wait_s;
                TurretState state; ShipRef target; float aim_m; };
```

```json
{ "heavy_dual": { "name": "Dual heavy turbolaser turret", "hp": 6000, "weapon": "turbolaser_heavy",
  "turn_dps": 14, "turn_dps2": 16, "raise_dps": 10, "lowest_deg": -4, "highest_deg": 70 } }
```

This is per kind of turret, in `layout.json` of the ship. Places, rest directions and tables come from the model.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.aim` | `ship`, `point`, `on` | Points the turrets at a spot; without a point they go to rest. With `on` the point is a place on the hull of that ship, and the turrets stay on it however it moves |
| `weapon.set_self_choose` | `ship`, `mode?`: off, idle, all | Which turrets choose targets and fire: none, those the pilot is not using, or all; without `mode` the next one |
| `weapon.fire` | `ship`, `on` | Holds or releases the trigger |
| `weapon.set_convergence` | `ship`, `distance_m` | Sets fixed-gun convergence range |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/turrets/<mount>` | Angles, rates, reload, state, target, distance and health |
| `weapon.fired` | Projectile id, mount, barrel index, weapon id, muzzle position and velocity, target, tick |

## Performance

Scene R4: 530 servos and lead solves at 60 Hz, under 0.1 ms. Mounts are stored as arrays grouped by ship, processed in parallel by ship. The tables take 144 bytes each.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Slew time | A heavy turret, 14°/s, turns 94.7° | Within 0.3 s of the reckoned 7.6 s (measured 7.4), no overshoot |
| Hold while rolling | Fixed target, ship rolls 10°/s | Error < 0.1° after 1 s |
| Lead | No error, target at constant velocity, 5 km | 100 of 100 bolts pass within 1 m |
| Accelerating target | Constant 10 m/s², `k_a` = 1 | Miss < 2 m at 5 km |
| Own hull | All turrets of four ships aim all round and fire | No hit on the own ship in 12,737 shots |
| Barrels | The same, looking along each barrel at each step | No barrel inside the hull in 70,980 looks |
| Led fire | A target crossing at 300 m/s, 6 km away | 12% of shots hit; none without the lead |
| Finding the range | A Star Destroyer fires steadily at another, 5 km away | `ranged` after 20 s: batteries 0.92, medium 0.72, heavy 0.30 |
| Batteries | The same, target broadside on | 83 turrets on 3 sections, 32 on the busiest; few batteries split |
| Own choice | One hostile on each side | Port turrets take port, starboard take starboard, none across |

## Build steps

1. [x] M2: Mount components and servo, tilting barrels, aiming by the pilot or by themselves, firing and reloading.
2. [x] M3: Muzzle velocity, constant-velocity lead, fighter gimbal and convergence. Built in M2 as [fire adjustment](../fire-adjustment.md).
3. [x] M4: Tables of free directions and the look along the barrels. Built in M2.
4. M4: Acceleration correction, recoil. [x] Aim error that shrinks with steady fire, and batteries that share a section: built in M2.
5. M5: New tables after hull zones separate.

## Sources

- Servo, intercept quadratic and error model are from memory (standard methods).
- [Naval Ordnance and Gunnery, chapter 18](https://eugeneleeslover.com/USNAVY/CHAPTER-18-C.html) and [Naval Gazing: spotting](https://www.navalgazing.net/Spotting): guns correct salvo by salvo until they straddle the target, then fire fast. Read as search summaries. The formulas and values are our own.
