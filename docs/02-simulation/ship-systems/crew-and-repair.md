---
title: Crew and repair
area: 02-simulation/ship-systems
milestones: [M4, M5, M9]
depends_on: [02-simulation/ship-systems/power-and-heat.md, 00-foundation/architecture.md]
status: draft
---

## Summary

Crew are numbers per compartment with one skill value, not people walking about. Fewer or worse crew make stations slower and less accurate. A limited number of damage control teams travel to damage and repair it, up to a field limit. There is no morale system.

## Design

### Crew

Each compartment (a hull section or a station) has `required` and `alive`. Casualties come from damage events (computed by [component damage](../defence-damage/component-damage.md)). The ship has one `skill` from 0 to 1 per department: helm, gunnery, engineering, sensors.

```text
manning      = min(1, alive / required)
effectiveness = sqrt(manning) · (0.7 + 0.6 · skill)          skill 0.5 gives 1.0
```

| Department | Effectiveness scales |
| --- | --- |
| Gunnery | Turret reload time and tracking error for crewed mounts |
| Engineering | Repair rate, restart time, FTL plot quality |
| Sensors | Time to build track quality |
| Helm | Delay before a new order takes effect (capital ships only) |

Crew never changes physics: thrust and turn rate come from parts. A manually flown ship does not get worse handling. Lost crew move from less important posts to empty ones at walking speed, set by the posture. Droids and automatic systems have fixed manning; an astromech is a repair team that rides along. A fighter pilot's death leaves `control` with `none` unless an astromech or remote controller exists.

| Ship | Crew | Damage control teams |
| --- | --- | --- |
| X-wing | 1 pilot, 1 astromech | 1 (astromech) |
| CR90 | 30 to 165; 100 used | 4 |
| Star Destroyer | 37,085 | 60 |
| Lunar cruiser | about 95,000 | 120 |

Crew figures are from [baselines](../../00-foundation/baselines.md#published-facts); team counts are estimates.

**Morale** is left out. It would add randomness to control without a decision for the player. If boarding or surrender is ever wanted, add it then.

### Damage control

A team has a position (section), a task and a state: `idle → travelling → working`.

```text
travel time = path length between sections / 8 m/s       graph of sections from the ship file
progress/s  = effectiveness / work_s                      work_s = time to restore a component from zero health
health      = min(field_cap, health + progress · dt)
```

| Component size | work_s | Examples |
| --- | --- | --- |
| Small | 60 | Point defence gun, sensor head |
| Medium | 300 | Turbolaser turret, shield projector |
| Large | 1,200 | Main engine, reactor |

- **Field cap** 0.6: full health needs a dock.
- **Destroyed or torn off** components cannot be repaired in battle. Health zero with structure intact can.
- **Tasks:** repair a component, fight a fire, seal a breach, restore a bus link. Fires and breaches are created by [component damage](../defence-damage/component-damage.md).
- **Paths** through destroyed sections are closed; a cut-off block keeps only its own teams.
- A team in a section that takes a hit can lose members and work slower.
- Fighters: the astromech gives a quick fix, restoring one damaged system to 0.6 in 20 s, one at a time.

### Automatic priority

Idle teams choose by score, so a ship looks after itself:

```text
score = posture_weight · value · urgency / (travel_s + work_s)
```

Fires near magazines and reactors come first, then power, then what the posture favours: `fight` (weapons, shields), `escape` (engines, FTL), `survive` (fires, breaches, reactors). Ties break by component id, so it is deterministic. A player order overrides the score until done.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Skill term | 0.7 + 0.6 skill | 0.5 to 1.5 overall | tuned |
| Team travel speed | 8 m/s (includes lifts) | 2 to 20 | estimate |
| Field repair cap | 0.6 | 0.3 to 0.9 | estimate |
| Work times | table above | ±70% | estimate |

## Data

```cpp
struct Compartment { uint16_t section; uint32_t required, alive; };
struct CrewState   { float skill[4]; Posture posture; };
struct RepairTeam  { uint16_t at_section, target; TeamState state; float timer_s, strength_frac; };
```

## Commands

Orders to repair a given component belong to the `damage` domain ([component damage](../defence-damage/component-damage.md)); these set how the crew behaves.

| Command | Arguments | Effect |
| --- | --- | --- |
| `ship.set_damage_posture` | ship, fight, escape or survive | Changes automatic priorities |
| `ship.set_crew_skill` | ship, department, skill | Scenario setup and balance |
| `ship.abandon` | ship | Crew leave; the hull drifts under `none` |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/crew` | Manning and effectiveness by department and compartment |
| `/ships/{id}/repair_teams` | Position, task, time left |
| `ship.casualties` | Ship, section, number, cause |
| `ship.repair_started`, `ship.repair_completed` | Ship, team, component |
| `ship.abandoned` | Ship |

## Performance

R4: under 500 teams and 1,000 compartments at 10 Hz. Under 0.05 ms per tick.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Repair time | Medium component at 0, one team at skill 0.5, same section | Reaches 0.6 in 180 s within 1 s |
| Manning | Halve gunnery crew | Reload time grows by 1.41 times |
| Cut off | Split a hull | Teams do not cross the break |
| Priority | Reactor fire and turret damage at once | Fire is taken first |

## Build steps

1. M4: Compartments, effectiveness, casualties.
2. M4: Teams, travel, repair, posture.
3. M5: Section graph for capitals, fires and breaches.
4. M9: Lunar cruiser scale and balance.

## Sources

- Crew numbers: [baselines](../../00-foundation/baselines.md). Model and values: estimates, from memory of common game practice.
