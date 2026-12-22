---
title: Captain AI
area: 04-control/ai
milestones: [M4, M5, M6, M9]
depends_on: [04-control/fleet/orders.md, 02-simulation/weapons/turrets/fire-control.md, 02-simulation/flight/flight-computer.md, 02-simulation/ship-systems/power-and-heat.md]
status: draft
---

# Captain AI

## Summary

A captain turns its ship's order into a range, a facing, a target list, a power setting and hangar actions. It picks the facing by scoring candidate attitudes for damage dealt against damage taken. Faction doctrine is a data file that weights these choices.

## Design

### Loop

At 2 Hz, spread across ticks; immediate reviews on a lost facing, a new large contact or a new order.

```text
1. Assess: own guns by sector, shields by facing, armour, components, heat; enemy tracks.
2. Choose stance: engage, standoff, close, screen, disengage, retreat (utility scored).
3. Choose main target.
4. Choose range and position, then attitude.
5. Set power, shields, fire priorities, hangar.
```

Stations held by a player are skipped: the captain still computes, but its output is ignored.

### Arcs and facing

For each enemy class keep a table: `guns(direction, range)` for own damage per second, built from the [firing arcs](../../02-simulation/weapons/turrets/fire-control.md) of working mounts and refreshed on damage. Score candidate attitudes (26 headings toward the threat frame, 4 rolls each):

```text
score = w_out * dps_on_target
      - w_in  * sum over threats of dps_in * weakness(facing hit)
      - w_turn * time_to_reach
weakness = (1 - shield_frac) + armour_thinness + exposed_critical_frac
```

Keep the current attitude unless another beats it by 10%. Roll is cheap and powerful: it brings dorsal turrets to bear, turns a stripped shield or breached flank away, and hides engines or a hangar. A broadside ship keeps the target near azimuth ±90°; a wedge hull prefers it ahead and above, where most mounts bear. These are results of the arc data, not special cases.

### Range and position

The preferred range maximises `dps_out(r) / dps_in(r)` over the two ships' weapon ranges, then doctrine biases it. A faster ship holds that range; a slower one points its strongest side and lets the enemy come. Against several threats, move so they fall in one hemisphere. Keep friendly hulls out of the fire lanes, and use planets or large wrecks as cover for a broken side. Spacing with friends follows the formation and the order's `pursue_km`.

### Targets

```text
value = threat_to_us_and_protectee * killability * order_priority * in_arc_factor
killability = expected damage through shields and armour / remaining strength
```

Fleet focus targets get a bonus. The captain sends a ranked list and allowed subsystems; [fire control](../../02-simulation/weapons/turrets/fire-control.md) assigns turrets. Switching needs a 20% better score.

### Shields, armour, power

Power presets sent as `PowerIntent`: `balanced`, `attack` (weapons), `defend` (shields), `manoeuvre` (engines). Shield power moves toward the facing under most fire, using only the commands owned by [shields](../../02-simulation/defence-damage/shields/deflector.md). Void shields (Warhammer) drop whole layers and recharge, so those captains manage exposure by time and vent heat during lulls. Ion hits and heat push toward `defend`.

### Fighters

Launch when an enemy is inside `launch_range`, bays are intact and the carrier is not about to turn hard. Keep a `cap_reserve_frac` for interception. Launch bombers only when a facing is down or about to fall, unless doctrine says to saturate. Recall before a retreat or jump, with a deadline.

### Retreat

```text
odds = own_group_power / enemy_group_power      power = sqrt(dps * effective_health)
retreat when odds < doctrine.retreat_odds, or hull < doctrine.retreat_hull,
or the engines needed to leave are nearly gone
```

Check first that the [drive](../../02-simulation/ship-systems/ftl.md) can work. If escape is impossible, fight to protect others. A retreat turns the strongest remaining shield to the enemy where the engines allow. An order with `hold` overrides doctrine unless the ship is lost anyway.

### Doctrine

| Doctrine | Range | Facing and movement | Fighters | Retreat |
| --- | --- | --- | --- | --- |
| Imperial (Star Wars) | Close to turbolaser range and stay | Bow on, hold the line, ventral side kept clear | Heavy screen, early launch | Late |
| Rebel | Medium, mobile | Roll often, strike subsystems, avoid fair fights | Bombers lead | Early |
| Imperium of Man | Line of battle, then close | Broadsides; torpedo and lance runs bow on; ram when doomed | After first salvo | Very late |
| Aeldari-style raiders (later) | Long, hit and run | Never present a flank while slow | Strike and recall | Very early |

```json
{ "id": "imperium_line", "preferred_range_frac": 0.7, "w_out": 1.2, "w_in": 0.8,
  "stance_bias": { "close": 0.2, "standoff": -0.2 }, "broadside": true,
  "retreat_odds": 0.25, "retreat_hull": 0.15, "allow_ram": true,
  "cap_reserve_frac": 0.3, "power_default": "attack" }
```

Files live in `data/rules/doctrine/`. Personality (`caution`, `aggression`) offsets doctrine per captain.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `decision_hz` | 2 | 0.5 to 10 | estimate |
| `attitude_candidates` | 104 | 26 to 256 | estimate |
| `attitude_switch_frac` | 0.10 | 0 to 0.5 | tuned |
| `target_switch_frac` | 0.20 | 0 to 0.5 | tuned |
| `retreat_odds` | 0.4 | 0 to 1 | tuned |
| `cap_reserve_frac` | 0.3 | 0 to 1 | tuned |

## Data

```cpp
struct CaptainBrain { DoctrineId doctrine; Personality traits; Stance stance; TargetList targets; Quat desired; DecisionRing log; };
```

The captain's helm output is a goal (point, velocity, attitude) for the [flight computer](../../02-simulation/flight/flight-computer.md), carried in `HelmIntent`.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ai.set_doctrine` | scope, doctrine id | Change how captains fight |
| `ai.set_posture` | scope, aggression, caution, retreat_odds | Override personality and limits |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/ai/captain` | Stance, target list, desired attitude, odds, reasons |
| `ai.stance_changed` | ship, old, new, scores |
| `ai.retreat_decided` | ship, odds, hull, drive state |

## Performance

Scene R4, 14 warships at 2 Hz is 28 decisions a second. Attitude scoring is 104 candidates × up to 20 threats × table lookups, estimated 100 µs; a whole decision under 200 µs, so 6 ms of CPU a second and 0.1 ms a tick. Arc tables are cached per class and patched on mount loss.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| `broadside` | Lunar against a static target | Target within 15° of the beam for 80% of the time |
| `roll_weak` | Drain one facing of a CR90 | Facing turned away within 2 × turn time |
| `ttk_capital` | Star Destroyer mirror, 50 seeds | Median 8 to 12 min |
| `retreat` | 1 CR90 against 1 Star Destroyer | Rebel doctrine leaves before hull 25% in most seeds |
| `doctrine_differs` | Same ships, two doctrines | Mean range differs by at least 20% |

## Build steps

1. M4: Target list, range keeping, roll to bring turrets to bear.
2. M5: Attitude scoring with shield and armour weakness; power presets.
3. M6: Doctrine files, fighter launch, retreat.
4. M9: Void shield handling, torpedo and lance runs, Imperium doctrine.

## Sources

- No external source was opened for this design. Doctrine rows are from memory of the two settings.
