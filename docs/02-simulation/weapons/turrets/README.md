# Turrets

A mount is one turret, launcher or fixed gun. It is the narrowest control scope in the [control model](../../../00-foundation/architecture.md#who-is-in-control).

| Document | Covers |
| --- | --- |
| [Aiming and arcs](aiming-and-arcs.md) | How a mount turns, what it can see, where it points |
| [Fire control](fire-control.md) | Which mount shoots what, and when |

Fire control writes a `WeaponIntent` for each mount. Aiming carries it out within the mount's limits. A player writes the same intent.
