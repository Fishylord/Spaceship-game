---
title: Power and heat
area: 02-simulation/ship-systems
milestones: [M4, M5, M9]
depends_on: [00-foundation/architecture.md, 02-simulation/flight/propulsion.md]
status: draft
---

## Summary

Reactors supply buses, and consumers draw from them by priority and by the player's split between engines, shields and weapons. Capacitors cover peaks. A tenth of the power used becomes heat, which radiators dump by the Stefan-Boltzmann law; lose them and the ship must throttle back.

## Design

### Network

`Reactor → PowerBus → PowerConsumer`. A fighter has one bus. Capital ships have one bus per group of [zones](../defence-damage/ship-structure.md) plus tie links, so a severed group keeps only what its own reactors give. Each component sits on one bus (ship file). Power reaches it along the shortest path through joined zones; if that path is cut, it is rerouted after 10 s, or goes dark if no path is left. The update runs at 10 Hz (tick step 4).

### Allocation

1. Available power `P` = sum of reactor outputs on the bus (health and heat applied).
2. Tier 0 is paid first: life support, flight computer, sensors, torquers.
3. The rest is split between engines, shields and weapons. Each group has a level `L` from 0 to 1.25 of its full demand `D`, with `Σ L D ≤ P − tier0`.
4. Power a group is not using now (engines while coasting) flows to the others, up to their 1.25.
5. Within a group, components get equal fractions unless one has a priority set.

The player sets the three levels with a preset (balanced, engines, shields, weapons) or a three-way slider; raising one lowers the others in proportion. Over 1.0 boosts output and doubles the heat on the extra part.

A component's `power_frac = supplied / demand` scales thrust, recharge or fire rate. Below 0.3 it switches off and needs a restart time.

### Budgets

Values are game units chosen for good trade-offs, not physics. The rule: reactor output covers engines and tier 0 in full plus 63% of shields and weapons.

| MW | X-wing | CR90 | Star Destroyer |
| --- | --- | --- | --- |
| Engines at full | 60 | 1,200 | 16,000 |
| Shields recharging | 30 | 500 | 10,000 |
| Weapons, all firing | 24 | 150 | 4,200 |
| Tier 0 and utility | 6 | 150 | 1,800 |
| Peak demand | 120 | 2,000 | 32,000 |
| Reactor output | 100 | 1,760 | 26,700 |
| Balanced levels (engines, shields, weapons) | 1.0, 0.63, 0.63 | 1.0, 0.63, 0.63 | 1.0, 0.63, 0.63 |

Check for the X-wing: `60 + 6 + 0.63 × 54 = 100`. Under the weapons preset: weapons 24, engines 60, shields 10.

Weapon demand assumes energy per shot of 0.15 MJ per damage point, proposed to [weapons](../weapons/README.md):

```text
X-wing:  4 cannons × 1.5 MJ / 0.25 s = 24 MW
CR90:    8 barrels × 22.5 MJ / 1.5 s = 120 MW        (150 budgeted)
ISD:     turbolasers 900, ion 1,800, heavy twin 675, heavy ion 120,
         quad heavy 450, medium 275 = 4,220 MW       (mount counts from baselines; barrel counts estimate)
```

### Capacitors

Weapons and shields each have a capacitor that shots draw from and their bus share refills.

| Ship | Weapon capacitor | Full fire at balanced before it runs low |
| --- | --- | --- |
| X-wing | 48 MJ | 48 / (24 × 0.37) = 5.4 s |
| CR90 | 1,200 MJ | 1,200 / (150 × 0.37) = 22 s |
| ISD | 60,000 MJ | 60,000 / (4,200 × 0.37) = 39 s |

An empty capacitor means fire at the supplied rate. Shield pool behaviour is in [deflector shields](../defence-damage/shields/deflector.md) and [void shields](../defence-damage/shields/void.md); this document only supplies their power.

### Brownouts and failures

A sudden loss (reactor hit, bus cut) drops levels within one update. If tier 0 cannot be paid, the flight computer runs on a 30 s backup battery and then the helm is lost. A badly damaged reactor can be shut down or scrammed; restart takes 10 s (fighter) to 120 s (capital). Reactor breach effects belong to [component damage](../defence-damage/component-damage.md).

### Heat

One heat node per ship for fighters, one per bus block for capitals.

```text
C dT/dt = Q_in − Q_out
Q_in    = 0.10 × power delivered + weapon shot waste + damage heat + external heat
Q_out   = ε σ A_eff (T⁴ − T_env⁴)          ε = 0.9, σ = 5.67e-8 W/m²K⁴
```

Radiators are components; `A_eff` falls as they are destroyed or retracted. At 1,200 K one square metre dumps 106 kW. So, with full power use:

| Ship | Heat to dump | Radiator area | Heat capacity `C` | Time from 1,200 to 1,600 K with none |
| --- | --- | --- | --- | --- |
| X-wing | 10 MW | 95 m² | 750 kJ/K | 30 s |
| CR90 | 176 MW | 1,660 m² | 26 MJ/K | 60 s |
| ISD | 2.67 GW | 25,200 m² | 800 MJ/K | 120 s |

`A_eff` also covers hull vents. Atmosphere adds convective cooling or re-entry heating through `external_heat_w`, set by [atmospheric flight](../../03-world/planets/atmospheric-flight.md). `T_env` rises near a star.

| Temperature | Effect |
| --- | --- |
| Under 1,300 K | None |
| 1,300 K | Warning; weapon interval +25% |
| 1,450 K | Components take slow damage; reactor capped at 70% |
| 1,600 K | Reactor shuts down until below 1,200 K |

### Settings

The same model, different numbers. Star Wars ships use heat sinks and hidden radiators: modest `C`, quick recovery. Warhammer ships have plasma reactors with large `C`, visible vents, an emergency `heat.vent` that dumps heat as a bright plume, and reactor overcharge to 1.3 output at triple heat. Void shield heat is defined by their document.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Reactor coverage of shields and weapons | 0.63 | 0.4 to 1 | tuned |
| Max group level | 1.25 | 1 to 1.5 | estimate |
| Component cut-off | 0.3 | 0.1 to 0.5 | estimate |
| Waste heat fraction | 0.10 | 0.05 to 0.3 | estimate |
| Radiator design temperature | 1,200 K | 800 to 1,500 | estimate |
| Energy per damage point | 0.15 MJ | owned by weapons | estimate |

## Data

```cpp
struct Reactor       { float output_mw, level; uint16_t bus, component; };
struct PowerBus      { float supply_mw, demand_mw; float group_level[3]; };
struct PowerConsumer { uint16_t bus; PowerGroup group; float demand_mw, power_frac;
                       float capacitor_mj, capacity_mj; };
struct HeatNode      { float temp_k, capacity_j_per_k, radiator_m2; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `power.set_levels` | ship, engines, shields, weapons | Sets the split, scaled to fit supply |
| `power.set_preset` | ship, preset | Balanced, engines, shields or weapons |
| `power.set_priority` | ship, component, priority | Order inside a group |
| `power.set_enabled` | ship, component, on | Switches a consumer |
| `power.set_reactor` | ship, reactor, level | 0 to 1.3, zero is shutdown |
| `power.set_tie` | ship, link, closed | Joins or isolates buses |
| `heat.set_radiators` | ship, fraction | Retracts radiators: less target, less cooling |
| `heat.vent` | ship | Emergency dump where the ship has vents |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/power` | Supply, demand, levels, capacitors per bus |
| `/ships/{id}/heat` | Temperature, in and out, time to next threshold |
| `power.brownout` | Ship, bus, shortfall |
| `power.component_off` | Ship, component, cause |
| `power.reactor_scrammed` | Ship, reactor |
| `heat.threshold_crossed` | Ship, node, temperature, direction |

## Performance

R4: about 3,000 consumers at 10 Hz, spread across ticks. Under 0.1 ms per tick.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Balanced budget | Three ships, everything demanding | Levels 1.0, 0.63, 0.63 within 0.01; supply never exceeded |
| Idle flow | X-wing coasting and firing | Weapons get 24 MW |
| Capacitor | X-wing continuous fire, full thrust | Fire rate drops at 5.4 s within 0.5 s |
| Thermal | Radiators destroyed, full power | 1,600 K at 30, 60, 120 s within 5% |
| Bus cut | Split a CR90 | Each half uses only its own reactors |

## Build steps

1. M4: Reactor, bus, consumers, tiers and group levels.
2. M4: Capacitors, brownout, commands and HUD queries.
3. M4: Heat nodes, radiators, thresholds.
4. M5: Multiple buses and tie links.
5. M9: Vents and overcharge.

## Sources

- Stefan-Boltzmann law: from memory. Ship mount counts: [baselines](../../00-foundation/baselines.md). All power values are estimates chosen here.
