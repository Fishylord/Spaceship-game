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
| Physical gun counts | 4 twin battery turrets, 50 point defence | this page | estimate |
| Height | 500 m | this page | estimate |

## Layout

Origin is the centre of mass, 750 m ahead of the stern. No source gives physical gun counts, so the game strength 4 is read as 8 barrels and turret rating 2 as 50 point-defence mounts. All positions are estimates. The battery uses weapon id `laser_battery` ([baselines](../../../00-foundation/baselines.md#weapons)). Shield, armour and damage values: [defence and damage](../../../02-simulation/defence-damage/README.md). Flight numbers: [handling profiles](../../../02-simulation/flight/handling-profiles.md).

| Part | Count | right_m | up_m | fwd_m | Note |
| --- | --- | --- | --- | --- | --- |
| Laser weapons battery turret (twin) | 4 | 0 | 126 | 400, 315, 35, -165 | dorsal ridge; bears forward, port and starboard |
| Point defence turret, dorsal | 28 | ±70 | 85 | 600 to -600 |  |
| Point defence turret, ventral | 22 | ±70 | -85 | 600 to -600 |  |
| Plasma drive nozzle | 4 | ±45 | ±45 | -740 | four |
| Manoeuvring thruster bank, bow | 2 | ±75 | 0 | 620 |  |
| Manoeuvring thruster bank, stern | 2 | ±95 | 0 | -600 |  |
| Plasma reactor | 1 | 0 | -20 | -500 |  |
| Void shield generator | 1 | 0 | 20 | -300 | two layers; the tabletop rating is 1 |
| Warp drive | 1 | 0 | -40 | -380 |  |
| Command bridge | 1 | 0 | 260 | -420 | aft tower |
| Auspex and augur arrays | 1 | 0 | 40 | 780 |  |
| Shuttle bay | 2 | ±75 | -30 | -100 |  |

## Zones

The hull is divided into 3D blocks that can each be breached, gutted or torn off. The model is described in [zones, components and parts](../../../02-simulation/defence-damage/ship-structure.md).

<!-- zones:start -->
28 zones and 64 joints. Generated from [layout.json](../../../../data/ships/sword_frigate/layout.json); edit it there.

| Zone | Count | right_m | up_m | fwd_m | Structure, each | Holds |
| --- | --- | --- | --- | --- | --- | --- |
| `prow_tip` | 1 | -60 to 60 | -90 to 100 | 700 to 850 | 18,000 | Auspex and augur arrays |
| `prow_upper` | 1 | -90 to 90 | 0 to 110 | 480 to 700 | 21,000 | Point defence, bow thrusters |
| `prow_lower` | 1 | -90 to 90 | -110 to 0 | 480 to 700 | 21,000 | Point defence |
| `deck_fwd_spine` | 1 | -40 to 40 | 0 to 130 | 140 to 480 | 13,000 | Two battery turrets |
| `deck_fwd_keel` | 1 | -40 to 40 | -110 to 0 | 140 to 480 | 12,000 | Magazine |
| `deck_fwd_flank_upper` | 2 | ±40 to ±100 | 0 to 130 | 140 to 480 | 11,000 | Point defence |
| `deck_fwd_flank_lower` | 2 | ±40 to ±100 | -110 to 0 | 140 to 480 | 11,000 | Point defence |
| `deck_aft_spine` | 1 | -40 to 40 | 0 to 130 | -200 to 140 | 13,000 | Two battery turrets |
| `deck_aft_keel` | 1 | -40 to 40 | -110 to 0 | -200 to 140 | 12,000 | Magazine |
| `deck_aft_flank_upper` | 2 | ±40 to ±100 | 0 to 130 | -200 to 140 | 11,000 | Point defence |
| `deck_aft_flank_lower` | 2 | ±40 to ±100 | -110 to 0 | -200 to 140 | 11,000 | Point defence, shuttle bay |
| `core_upper` | 1 | -60 to 60 | 0 to 110 | -540 to -200 | 18,000 | Void shield generator |
| `core_lower` | 1 | -60 to 60 | -110 to 0 | -540 to -200 | 18,000 | Plasma reactor, warp drive |
| `aft_flank` | 2 | ±60 to ±110 | -110 to 110 | -540 to -200 | 14,000 | Point defence, crew |
| `tower_base` | 1 | -50 to 50 | 110 to 220 | -500 to -340 | 9,600 | Crew, lifts |
| `tower` | 1 | -30 to 30 | 220 to 350 | -500 to -340 | 6,800 | Command bridge |
| `drive_upper` | 2 | ±0 to ±110 | 0 to 110 | -750 to -540 | 11,000 | One plasma drive, stern thruster |
| `drive_lower` | 2 | ±0 to ±110 | -110 to 0 | -750 to -540 | 11,000 | One plasma drive |
| `fin` | 2 | ±110 to ±150 | -60 to 60 | -740 to -560 | 3,900 | Radiators |
| `keel_fin` | 1 | -20 to 20 | -150 to -110 | -700 to -560 | 3,200 | Antennas |
<!-- zones:end -->

## Shape recipe

- A narrow, deep hull: armoured wedge prow (the front 25%), a flat-sided gun deck, a stern drive block with fins reaching the 300 m beam.
- Aft command tower with a cathedral-like stepped spire.
- Buttresses at regular spacing along the flanks, long arched window rows, an eagle on the prow.
- Build from repeating bays (one buttress, one window row) from the kit so the whole side reads as architecture.

![battery turrets on the ridge](../../../images/blender-recipes/2026-12-22%20sword%20turrets.png)

*2026-12-22: the battery turrets on the ridge, with a row of shrines between the pairs. All 54 turrets aim and fire.*

## Combat character

A screen ship: stays near a cruiser, kills fighters and torpedoes, dies if it duels capital guns.
- Battery covers front and both sides; the aft arc is weak.
- Point defence is its main value.
- Weak points: drive block, tower, and only one void generator behind its two layers.
- Blind spot: directly astern.

## Build steps

1. [~] M9: hull from the bay kit; battery turrets, point defence, void shield. Built in M2 except the void layers.
2. M9: escort doctrine for captain AI.
3. M10: ornament and lit windows.

## Open questions

- Mount counts are interpretation; tune with time-to-kill tests.

## Sources

- [BFG Remastered fleet lists, a community compilation (PDF)](https://specialist-arms.com/bfg/BFG-Remastered-Official-Fleets_WIP.pdf)
- [40kwiki: Sword-class frigate](https://40kwiki.github.io/wiki/Sword-class_frigate/)
