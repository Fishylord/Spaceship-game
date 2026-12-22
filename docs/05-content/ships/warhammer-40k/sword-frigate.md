---
title: Sword-class frigate
area: 05-content/ships
milestones: [M9, M10]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

A 1.6 km escort with a dorsal laser battery, dense point defence and a light void shield. It is the Imperial counterpart to the corvette role, at Star Destroyer length but a seventh of the mass.

## Reference facts

| Fact | Value | Source | Confidence |
| --- | --- | --- | --- |
| Length, beam at fins | about 1.6 km × 0.3 km | [40kwiki](https://40kwiki.github.io/wiki/Sword-class_frigate/), fan wiki | medium |
| Mass, crew | about 6 million t, 26,000 | 40kwiki | medium |
| Tabletop profile | weapons battery strength 4 (left, front, right), turrets 2, shields 1 | [BFG Remastered fleets](https://specialist-arms.com/bfg/BFG-Remastered-Official-Fleets_WIP.pdf) | medium: community copy of the game profile |
| Battery type | laser-based | BFG Remastered fleets | medium |
| Physical gun counts | 4 twin battery turrets, 32 point defence | this page | estimate |
| Height | 500 m | this page | estimate |

## Layout

Origin is the centre of mass, 750 m ahead of the stern. No source gives physical gun counts, so the game strength 4 is read as 8 barrels and turret rating 2 as 32 point-defence mounts. All positions are estimates. The battery uses weapon id `laser_battery` ([baselines](../../../00-foundation/baselines.md#weapons)). Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Laser weapons battery turret (twin) | 4 | 0 | 110 | 450 to -90 | dorsal ridge; bears forward, port and starboard |
| Point defence turret, dorsal | 16 | ±70 | 85 | 600 to -600 |  |
| Point defence turret, ventral | 16 | ±70 | -85 | 600 to -600 |  |
| Plasma drive nozzle | 4 | ±45 | ±45 | -740 | four |
| Manoeuvring thruster bank, bow | 2 | ±75 | 0 | 620 |  |
| Manoeuvring thruster bank, stern | 2 | ±95 | 0 | -600 |  |
| Plasma reactor | 1 | 0 | -20 | -500 |  |
| Void shield generator | 1 | 0 | 20 | -300 | two layers; the tabletop rating is 1 |
| Warp drive | 1 | 0 | -40 | -380 |  |
| Command bridge | 1 | 0 | 260 | -420 | aft tower |
| Auspex and augur arrays | 1 | 0 | 40 | 780 |  |
| Shuttle bay | 2 | ±75 | -30 | -100 |  |

## Shape recipe

- A narrow, deep hull: armoured wedge prow (the front 25%), a flat-sided gun deck, a stern drive block with fins reaching the 300 m beam.
- Aft command tower with a cathedral-like stepped spire.
- Buttresses at regular spacing along the flanks, long arched window rows, an eagle on the prow.
- Build from repeating bays (one buttress, one window row) from the kit so the whole side reads as architecture.

## Combat character

A screen ship: stays near a cruiser, kills fighters and torpedoes, dies if it duels capital guns.
- Battery covers front and both sides; the aft arc is weak.
- Point defence is its main value.
- Weak points: drive block, tower, and only one void generator behind its two layers.
- Blind spot: directly astern.

## Build steps

1. M9: hull from the bay kit; battery turrets, point defence, void shield.
2. M9: escort doctrine for captain AI.
3. M10: ornament and lit windows.

## Open questions

- Mount counts are interpretation; tune with time-to-kill tests.

## Sources

- [BFG Remastered fleet lists, a community compilation (PDF)](https://specialist-arms.com/bfg/BFG-Remastered-Official-Fleets_WIP.pdf)
- [40kwiki: Sword-class frigate](https://40kwiki.github.io/wiki/Sword-class_frigate/)
