# Shields

Two kinds, chosen per ship file, and one rule for both: a shield rips where it is hit. Strengths are in the [master table](../README.md#master-strength-table).

| Document | Covers |
| --- | --- |
| [The shield as a net](shield-net.md) | Patches by area, holes where fire lands, healing from the rim, every balance value |
| [Deflector](deflector.md) | Facings with energy pools, recharge, shifting (Star Wars) |
| [Void](void.md) | Stacked layers that collapse and re-raise (Warhammer) |

Both sit in front of [armour](../armour-and-penetration.md) and use one interface: given a segment that crosses the shield surface and a damage packet, return how much passes. Power comes from [power and heat](../../ship-systems/power-and-heat.md). Visuals are in [engines and shields](../../../01-engine/rendering/effects/engines-and-shields.md).
