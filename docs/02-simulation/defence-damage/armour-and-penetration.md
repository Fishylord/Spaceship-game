---
title: Armour and penetration
area: 02-simulation/defence-damage
milestones: [M3, M4, M5]
depends_on: [02-simulation/weapons/projectiles.md]
status: draft
---

# Armour and penetration

## Summary

Hull surfaces carry armour plates with a thickness. Each weapon has a penetration value, and the ratio between penetration and slanted thickness decides how much damage gets inside. The rule is a smooth curve with no dice. What the plate is made of, and stronger sides, come on top: [materials and marks](materials-and-marks.md).

## Design

### Plates

Each collision triangle carries a plate id. A plate has a thickness in millimetres (a game unit, "as tough as this much steel"), a material and a surface health for decals. Plates cover the outside of one or more [zones](ship-structure.md); a zone can have different plates on different sides. Typical Star Destroyer plates: belt, dorsal plates, ventral plates, superstructure, engine bells, turret housings, bridge windows. Small fittings are thin and can be shot off.

### The rule

```text
theta = angle between shot velocity (in the target's frame) and surface normal
t_eff = thickness / max(cos(theta), 0.17)          line-of-sight thickness, capped at about 6x
r     = penetration / t_eff
f     = clamp((r - 0.8) / 0.4, 0, 1)               penetrating share
inside  = damage * f
surface = damage * (1 - f) * 0.1                   chips structure from outside
```

- **Ricochet.** For solid shells only: if `theta > 70°` and `penetration < 3 * thickness`, the shell glances off with its speed reflected and halved, and can hit something else. Energy bolts and warheads do not ricochet.
- **Overmatch.** If `penetration >= 3 * thickness`, `f = 1` at any angle.
- **Range.** Penetration scales with the same [falloff](../weapons/projectiles.md) as damage.

Thickness is slant-adjusted by cosine, as in tank games. War Thunder adds per-shell slope curves; that detail needs data that does not exist for turbolasers, so it is left out.

### What continues inside

```text
depth_m = weapon.depth_m * f
```

The [internal ray](component-damage.md) starts at the hit point, runs along the shot direction for up to `depth_m`, and damages the parts it crosses.

**Overpenetration.** If the ray leaves the far side before using its depth, only part of the damage stays:

```text
deposit = min(1, path_inside_hull / depth_m)
```

A heavy turbolaser (depth 60 m) through a 30 m corvette leaves about half to 0.6 of its damage and can leave by the other side. Big guns are wasteful against small ships, with no special rule.

**Warheads** (torpedoes, high-explosive shells) travel `fuse_depth_m` along the ray and then damage everything in a sphere. If `f = 0` they burst on the surface and do 25% as surface damage.

### Small ships against great ones

`classes` in `data/weapons.json` sets for each pair of ship classes a `harm` (times the damage) and a `through` (the least share past armour). See [battle pilots](../../04-control/ai/battle-pilots.md#fighters-against-great-ships).

### Weapon values

| Weapon | Penetration (mm) | Depth (m) | Type |
| --- | --- | --- | --- |
| Point defence gun | 15 | 1 | bolt |
| Fighter laser, quad laser | 30 | 3 | bolt |
| Light blaster | 5 | 0.5 | bolt |
| Lascannon | 60 | 6 | bolt |
| Light turbolaser, XX-9 battery | 200 | 20 | bolt |
| Laser battery (Sword) | 600 | 45 | bolt |
| Heavy turbolaser | 800 | 60 | bolt |
| Proton torpedo | 600 | 8, then 6 m blast | warhead |
| Concussion missile | 250 | 4, then 5 m blast | warhead |
| Macrocannon | 900 | 80, then 25 m blast | shell |
| Lance | 1,500 | 200 | beam, also ablates |
| Capital torpedo | 1,200 | 100, then 60 m blast | warhead |

Worked values at 0°, 45° and 60°:

| Case | f at 0° | f at 45° | f at 60° |
| --- | --- | --- | --- |
| Fighter laser on CR90 (20 mm) | 1 | 0.65 | 0 |
| Heavy turbolaser on ISD (500 mm) | 1 | 0.83 | 0 |
| Heavy turbolaser on Lunar side (700 mm) | 0.86 | 0.02 | 0 |
| Light turbolaser on ISD | 0 | 0 | 0 |

So light guns cannot hurt a capital hull. They still strip shields, kill thin fittings and intercept torpedoes. Angling a ship against heavy fire is a real tactic.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Penetration window | 0.8 to 1.2 | 0.5 to 1.5 | tuned |
| Surface factor | 0.1 | 0 to 0.3 | tuned |
| Cosine floor | 0.17 | 0.05 to 0.3 | tuned |
| Ricochet angle | 70° | 60 to 85° | estimate |
| Overmatch ratio | 3 | 2 to 7 | tuned |
| Ship armour | per ship | — | [master table](README.md#master-strength-table) |
| Weapon penetration | table above | — | tuned |

## Data

```cpp
struct ArmourPlate { u16 id; float thickness_mm, surface_hp; u8 material; };
```

```json
{
  "armour": [ { "plate": "belt", "thickness_mm": 500 },
              { "plate": "engine_bell", "thickness_mm": 200 } ]
}
```

The hull recipe tags surfaces with plate names. See [ship file format](../../05-content/ship-file-format.md).

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `damage.test_hit` | `ship`, `point`, `direction`, `weapon`, `apply` | Resolves a hit and returns each step; applies it only if `apply` |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/armour` | Plates, thickness, ablated patches |
| `damage.hit_resolved` | Ship, plate, zone, angle, `f`, deposit, tick |
| `damage.ricochet` | Ship, point, new velocity |

A debug view colours the hull by effective thickness from the camera direction.

## Performance

Scene R4: a few hundred hull hits per tick at most. The rule is constant time; the cost is in the internal ray, budgeted in [component damage](component-damage.md). Under 0.02 ms.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Table | Each weapon and case above by `damage.test_hit` | `f` within 0.01 of the table |
| Overpenetration | Heavy bolt through a 30 m slab | Deposit 0.50 |
| Ricochet | Shell at 75° on equal plate | Deflected, no internal damage |
| Ray continuity | Plate hit at grazing angles 80 to 90° | No jumps above 0.05 per degree in `f` for bolts |

## Build steps

1. [x] M3: Single thickness per ship, the rule, structure damage. Built in M2.
2. M4: Plates, depth, deposit, warheads, debug view.
3. [~] M5: Ricochet, ablated patches. Ricochet, heating and melting per zone were built in M2.

## Sources

- [War Thunder wiki: shell normalisation](https://wiki.warthunder.com/661-shell-normalization-against-angled-armor-in-war-thunder): line-of-sight thickness and slope modifiers.
- Nebulous: Fleet Command uses armour first, then depth through the interior, with less damage on overpenetration. Seen only as a search excerpt; its wiki refused automated access.
