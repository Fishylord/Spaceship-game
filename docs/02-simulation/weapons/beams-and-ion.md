---
title: Beams and ion
area: 02-simulation/weapons
milestones: [M4, M5, M9]
depends_on: [02-simulation/weapons/projectiles.md, 02-simulation/weapons/turrets/aiming-and-arcs.md]
status: draft
---

# Beams and ion

## Summary

A beam is a ray recast every tick from a moving mount, delivering damage over its burn time, so a turning ship or target drags the hit across the hull. Ion weapons add an ion load to components that switches them off until it drains, without removing hull.

## Design

### Lance beams

States: `idle → charging → burning → cooling`. The lance in [baselines](../../00-foundation/baselines.md#weapons) burns 2 s at 6,000 per second and repeats every 25 s. That is 12,000 per burn (100 per tick) and 480 per second on average.

Each burning tick:

1. Aim the mount. A lance turns slowly (start: 4°/s), so a burn is placed, not flicked.
2. Cast from the muzzle along the barrel to maximum range, using the same [grid and local-frame tests](projectiles.md) as shots. The beam arrives instantly: 18 km takes light 60 µs.
3. Give the tick's damage to the first thing hit. Shields absorb it like any damage. Range falloff is linear from 100% at effective range to 50% at 1.5 times.

**Sweep.** The hit point can jump between ticks. If it moves more than 5 m, cast up to 8 rays between last and current barrel direction and split the tick's damage among them. This draws a continuous cut and catches small craft crossing the beam. Gaps under 5 m remain, which is smaller than any craft.

**Scripted sweep.** A doctrine may order a lance to draw a line from one aim point to another during the burn. The mount's rate limit still applies.

**Heat on armour.** A beam dwells, so it wears armour away. Each hull hit adds to an ablation value on a 4 m patch of that plate:

```text
thickness_here = plate_thickness - ablation
ablation      += ablation_rate_mm_per_damage * damage_this_tick * (1 - f)
```

`f` is the penetrating share from [armour](../defence-damage/armour-and-penetration.md). Patches are stored only where hit (at most 4,096 per ship, oldest merged).

Recoil is zero. Power draw and heat go to [power and heat](../ship-systems/power-and-heat.md): a lance needs its full charge energy before it can fire.

### Ion weapons

Ion cannons fire bolts (2,500 m/s, 1,000 ion, every 5 s) through the normal projectile path.

- **Against shields:** ion drains a deflector facing or void layer at half its value (`ion_shield_factor` 0.5). See [deflector](../defence-damage/shields/deflector.md).
- **Against hull:** no structure damage and no penetration test. The charge spreads to components within `ion_radius_m` of the hit, weighted by `1 - distance/radius`, after the hull attenuates it by `exp(-depth / 30 m)`. Depth is the distance from the hit surface.

Each component has an ion load:

```text
capacity = component_max_hp
load    += ion_received
if load >= capacity:  disabled = true
load    -= (capacity / recovery_s) * dt
if disabled and load <= 0.25 * capacity:  disabled = false
load clamped to 2 * capacity
```

The gap between the two thresholds stops flicker. With `recovery_s` = 20, a component at the clamp stays dark for (2 − 0.25) × 20 = 35 s.

A disabled engine gives no thrust, a disabled gun cannot traverse or fire, a disabled reactor drops the power bus, and a disabled shield generator stops recharging. One ion bolt (1,000) disables everything on a fighter, whose components have 15 to 40 hit points. Against a Star Destroyer it takes at least 60 bolts on one spot (more with spread and depth) to switch off a 60,000 reactor, so fleets must concentrate fire.

**Reactor restart.** After a reactor comes back, the bus ramps to full over 5 s.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Lance turn rate | 4°/s | 1 to 15 | estimate |
| Sweep subdivision distance / limit | 5 m / 8 | 1 to 20 m | tuned |
| Ablation rate | 0.05 mm per damage | 0.01 to 0.2 | tuned |
| `ion_shield_factor` | 0.5 | 0 to 2 | tuned |
| `ion_radius_m` | 20 | 3 to 60 | tuned |
| Ion attenuation length | 30 m | 10 to 200 | tuned |
| `recovery_s` | 20 s | 5 to 60 | tuned |

## Data

```cpp
struct Beam { u32 mount; u8 state; float timer_s, damage_per_s; DVec3 last_hit; Vec3 last_dir; };
struct IonState { float load; bool disabled; };   // part of ComponentHealth
```

```json
{ "id": "prow_lance", "kind": "beam", "damage_per_s": 6000, "burn_s": 2,
  "interval_s": 25, "range_m": 18000, "penetration_mm": 1500, "depth_m": 200 }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.sweep_beam` | `mount`, `from`, `to` | Draws a line between two aim points during the next burn |

Firing and targeting use [`weapon.fire`](turrets/aiming-and-arcs.md) and [`weapon.set_target`](turrets/fire-control.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/turrets/<mount>/beam` | State, timer, hit point |
| `weapon.beam_started`, `weapon.beam_ended` | Mount, target, total delivered |
| `damage.component_disabled`, `damage.component_restored` | Ship, component, cause `ion` |

## Performance

Scene R4: 8 lances, at most 64 rays per tick, under 0.05 ms. Ion load decay runs at 10 Hz over components with non-zero load only.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Burn total | Lance on a still target inside range | 12,000 ± 1% delivered in 120 ticks |
| Sweep | Fighter crosses a sweeping beam at 400 m/s | Hit registered on at least 19 of 20 passes |
| Ablation | Beam held on 1,500 mm plate | Penetrating share rises every tick |
| Ion recovery | Component loaded to the clamp, then left | Restored after 35 s ± 0.1 |
| Ion no hull | 100 ion bolts on a corvette | Structure unchanged |

## Build steps

1. M4: Ion load on components, ion bolts, recovery.
2. M5: Ion against capital ships at scale.
3. M9: Lance state machine, per-tick ray, sweep, ablation.

## Open questions

- Should an ablated patch also weaken the armour against bolts? The plan says yes, since both read the same thickness. Check in playtest that it does not let fighters exploit old lance scars too strongly.

## Sources

- Design is own, from memory of how space combat games treat beams and ion.
