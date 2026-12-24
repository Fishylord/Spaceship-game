---
title: Orders
area: 04-control/fleet
milestones: [M3, M6, M8, M9]
depends_on: [04-control/taking-and-releasing-control.md, 02-simulation/flight/flight-computer.md, 02-simulation/weapons/turrets/fire-control.md]
status: draft
---

# Orders

## Summary

An order is typed data in a queue on a fleet, group or ship, with a condition to start, a condition to end and rules of engagement. Higher orders expand into lower ones each AI tick (10 Hz), and a ship turns its current order into station intents.

## Design

### Built in M3

Each ship has a route of up to 32 orders: move (to a place, or guarding an area round it, with or without a direction), attack, protect. An attack fails after 60 s without seeing the target. Beside its orders a ship has a **behaviour** (hunt, guard, hold, avoid) and a **fire rule** (at will, if hit, hold fire); fighters take their carrier's rule. The commands are `order.move`, `order.attack`, `order.protect`, `order.stop`, `order.set_duty` and `order.set_fire`; the paths `/orders` and `/contacts/<side>`; the events `order.given`, `order.completed`, `order.failed`. Tests are in `tests/test_orders.cpp`. Everything below is the plan for M6.

### Organisation

A fleet holds groups; a group holds ships or other groups (up to the formation depth of 3). A squadron is a group of small craft ([squadrons](squadrons-and-drones.md)). Every ship is in exactly one group. An order to a fleet or group stays on that object, so a ship joining later picks it up.

### Order record

Each order has: id, type, scope, issuer (`player`, `ai`, `script`, `agent`, or a plan), parameters, `start_when`, `end_when`, rules of engagement, priority and state.

```text
queued -> waiting (start_when false) -> active -> completed | failed | cancelled
active <-> suspended (higher layer took over)
```

A target may be an entity, a subsystem (`/ships/lunar_01/turrets/lance_02`), a point, a point relative to an entity, or a group. Ship orders act on the side's **track** of a target, not on ground truth.

### Catalogue

| Order | Main parameters | Completes when | Fails when |
| --- | --- | --- | --- |
| `move` | points, speed_frac, turn mode | Within arrival radius | Unreachable |
| `move` with `facing` | point, heading, arrive_at_s | In place and within 2° | Deadline missed by tolerance |
| `attack` | target, range_band | Target destroyed | Target lost for 60 s |
| `attack` with `from` | direction or sector, cone_deg | As `attack` | As `attack` |
| `attack` with `subsystem` | target, part or part type | Part destroyed | Part cannot be hit from any reachable side |
| `escort` | protectee, ring radius | Cancelled | Protectee destroyed |
| `screen` | protectee, threat bearing, types | Cancelled | Protectee destroyed |
| `patrol` | route, loop, leash_km | Cancelled, or a loop count | Route blocked |
| `hold` | point, heading optional | Cancelled or `end_when` | Forced off by more than 2 km |
| `bombard` | ground or hull area, weapons, rounds | Rounds spent or area destroyed | No line of fire for 60 s |
| `present_broadside` | target, side | Cancelled | Turn impossible (engines lost) |
| `ram` | target, commit_range | Contact | Target dodges beyond turn ability |
| `board` | target | Reserved for later; rejected with `not_supported` | |
| `retreat` | rally point or jump | Out of sensor range or jumped | Drive destroyed |
| `dock` | carrier or station | Attached | Carrier destroyed or bay full |
| `launch` | carrier, squadron, count | All away | Bays destroyed |
| `regroup` | point or leader | 80% of living members on station | Leader and point both lost |

`launch` is issued as [`hangar.launch`](squadrons-and-drones.md#commands) and appears in the queue like any order. `ram` needs `confirm: true` from a player or agent.

An `attack` order says what to achieve. Positioning belongs to the [captain](../ai/captain-ai.md) or [pilot](../ai/pilot-ai.md); turret aim points belong to [fire control](../../02-simulation/weapons/turrets/fire-control.md). The order passes it a target priority list.

### Rules of engagement

| Setting | Values |
| --- | --- |
| `fire` | `free` (any hostile track), `tight` (the order's targets and anything attacking us), `return`, `hold` (point defence against missiles only), `silent` (nothing) |
| `pursue_km` | How far a ship may leave its slot or point to engage; 0 keeps station |
| `evade` | `free`, `limited` (stay within 1 gap), `none` |
| `formation` | `keep`, `break_on_contact`, `loose_on_contact` |
| `collateral` | Do not fire within a margin of listed ships or ground areas |

Rules inherit downwards: a ship uses its own setting, else its group's, else its fleet's, else side defaults.

### Queues, conditions, interruption

A new order replaces the queue unless `queue: "append"` (shift-click) or `"front"` (do now, then resume). `start_when` and `end_when` use the same condition trees as plan triggers ([battle planning](battle-planning.md#conditions)).

What may override what, highest first:

1. Flight safety: collision avoidance inside the flight computer. Never cancels an order.
2. Direct input on a taken station.
3. Player and agent orders.
4. Plan orders (keeping the authority of whoever executed the plan).
5. AI and script orders.
6. Doctrine reflexes: evade a torpedo, roll a weak shield away, break off when nearly dead.

Level 6 **suspends** an order for a bounded time and then resumes it. It does not replace it. A lower level cannot cancel a higher level's order; it gets `order.rejected` with the reason. A `scripted` flag lets scenarios force an order.

### Fleet order to ship orders

```text
1. Pick the formation and frame goal from the order.
2. Give each group a role (main, flank, screen, reserve), by class and state.
3. Give each group a GroupOrder relative to the formation slot.
4. Give each ship a ShipOrder: slot, target list, range band, rules.
5. Re-expand when a member, target or parameter changes; keep ids stable.
```

A child order records its parent id. Parent progress is the mass-weighted share of children done. A parent fails when surviving capability is below its `min_strength_frac`; one child failing only reassigns work.

### Conflict with control authority

Orders never take control. See [the shared model](../../00-foundation/architecture.md#who-is-in-control) and [taking control](../taking-and-releasing-control.md).

| Player holds | An order arrives |
| --- | --- |
| `helm` only | Weapons part runs; the helm part shows as a marker and ghost heading |
| `weapons` only | Ship manoeuvres as ordered; fire rules are advisory |
| Whole ship | Queued and shown; nothing acts on it |
| Nothing | Normal |

On release the previous controller resumes the queue from the ship's current state. Orders whose end condition became true meanwhile complete at once. A formation slot left by a player-held ship is marked `detached` and is not refilled.

### Feedback to the UI

Every command returns `accepted` or `rejected` with a reason code and a sentence (`out_of_fuel`, `no_weapon_bears`, `higher_authority`, `not_supported`). Before commit, `order.preview` returns path, arrival time and the arcs that will bear. Active orders expose progress, ETA and a `doing` phrase ("turning to broadside, 14 s"). Failures raise a notification and follow `on_fail` (`hold`, `retreat`, `next`, `ask`).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `arrive_radius_m` | 2 × ship length, at least 50 | 10 to 10,000 | estimate |
| `facing_tolerance_deg` | 2 | 0.5 to 10 | estimate |
| `target_lost_s` | 60 | 5 to 600 | tuned |
| `min_strength_frac` | 0.3 | 0 to 1 | tuned |
| `order_tick_hz` | 10 | fixed | [architecture](../../00-foundation/architecture.md#the-tick) |
| `queue_max` | 32 | 8 to 128 | estimate |

## Data

```cpp
struct Order {
  OrderId id, parent; OrderType type; Issuer issuer; TargetRef target;
  OrderParams params;                 // one struct per type, all reflected
  Condition start_when, end_when;
  Rules rules; OnFail on_fail; OrderState state; FailReason reason;
};
struct OrderQueue { OrderId active; small_vector<OrderId, 4> pending; };
```

```json
{ "cmd": "order.attack", "scope": "/groups/blue_strike", "queue": "append",
  "args": { "target": "/ships/lunar_01", "subsystem": "lance",
            "from": { "right_m": -1, "up_m": 0, "fwd_m": 0, "frame": "target", "cone_deg": 30 },
            "rules": { "fire": "tight", "pursue_km": 2 } } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `fleet.create` | id, side, name | Make a fleet |
| `fleet.assign` | fleet, groups | Put groups in a fleet |
| `group.create` | id, fleet, ships | Make a group |
| `group.assign` | group, ships | Move ships into a group |
| `group.disband` | group | Ships return to the parent |
| `order.move` | scope, points, facing, arrive_at_s, speed_frac, queue | Move, optionally with heading and time |
| `order.attack` | scope, target, subsystem, from, range_band, queue | Attack |
| `order.escort` | scope, protectee, radius_m | Stay with and defend |
| `order.screen` | scope, protectee, bearing, types | Stand between protectee and threats |
| `order.patrol` | scope, route, loop, leash_km | Patrol |
| `order.hold` | scope, point, heading | Hold position |
| `order.bombard` | scope, area, weapons, rounds | Fire on an area |
| `order.present_broadside` | scope, target, side | Turn and keep a side to the target |
| `order.ram` | scope, target, confirm | Collision course |
| `order.retreat` | scope, rally or jump | Withdraw |
| `order.dock` | scope, carrier | Dock or land |
| `order.regroup` | scope, point or leader | Re-form |
| `order.set_rules` | scope, rules | Set rules of engagement |
| `order.protect` | ships, target | Stay beside a ship and fight what comes near |
| `order.stop` | ships | Take all orders back |
| `order.set_duty` | ships, duty | hunt, guard, hold or avoid |
| `order.set_fire` | ships, rule | free, answer or hold |
| `order.cancel` | order id, or scope and all | Cancel |
| `order.reorder` | scope, order ids | Change queue order |
| `order.preview` | any order as data | Return path, ETA and arcs without issuing |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/orders/<id>` | All fields, progress, ETA, `doing` |
| `/ships/<id>/orders` | Active and queued orders |
| `/fleets/<id>` | Groups, strength, current order |
| `order.given` | ship, kind |
| `order.accepted`, `order.rejected` | order, scope, issuer, reason |
| `order.started`, `order.suspended` | order, cause |
| `order.completed`, `order.failed` | order, reason, time taken |

## Performance

Scene R4. Budget 0.05 ms a tick average, estimate. Orders are evaluated at 10 Hz spread by entity id; conditions read cached values; expansion runs only on change.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `order_queue` | Append three moves to a CR90 | Visited in order, events in order |
| `order_authority` | AI order against an active player order | `order.rejected`, reason `higher_authority` |
| `helm_taken` | Player takes helm during `attack`, releases after 20 s | Turrets fire throughout; order resumes |
| `rules_tight` | Neutral ship passes a `tight` group | Zero shots at it |
| `subsystem_attack` | X-wings ordered onto one turret | That turret destroyed; order completes |
| `fleet_expand` | Fleet attack with 3 groups, destroy 1 | Work reassigned within 1 s |

## Build steps

1. [x] M3: Order records, queue, move, area, attack, protect, behaviour, fire rules.
2. M6: Groups and fleets, expansion to child orders.
3. M6: `escort`, `screen`, `patrol`, `regroup`, `retreat`, `dock`, rules of engagement.
4. M6: Conditions, suspension, `order.preview`, progress queries.
5. M6: `present_broadside`, attack direction and subsystem, `bombard` against hulls.
6. M8: `bombard` against ground areas.
7. M9: `ram` with damage from the contact model.

## Sources

- [Homeworld Remastered update notes](https://support.gearboxsoftware.com/hc/en-us/articles/205281840-Homeworld-Remastered-Collection-Update-Information), on stances changing whether ships hold formation
