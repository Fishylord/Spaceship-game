---
title: Handling profiles
area: 02-simulation/flight
milestones: [M1, M3, M4, M5, M9]
depends_on: [02-simulation/flight/flight-computer.md, 02-simulation/flight/propulsion.md, 00-foundation/baselines.md]
status: draft
---

## Summary

A handling profile is the data that makes one ship feel different from another over the same physics. Star Wars fighters get strong belly thrusters and automatic banking, so they roll and pull like aircraft. Capital ships get slow spool, weak side thrust and low gains, so they commit early and drift through turns.

## Design

### Aircraft feel over Newtonian flight

Turning the nose does not turn the flight path. The path bends only as fast as thrust can push across it:

```text
path turn rate = min( pitch rate, a_up / v )        turn radius = v² / a_up
corner speed   = a_up / pitch rate                  below it the path follows the nose
```

With the default 50% side thrust an X-wing at 400 m/s could bend its path at only 4.3°/s. So fighters override the up axis to twice forward. These are real thrusters, under the profile override that [baselines](../../00-foundation/baselines.md#ship-classes) allow. Because up is much stronger than sideways, the fastest turn is to roll the belly outward from the turn and pull: banking follows from the thrust layout.

Bank modes:

| Mode | Behaviour with rotation assist on | Used by |
| --- | --- | --- |
| `aircraft` | Yaw input also commands roll towards the needed thrust direction | Fighters |
| `flat` | Stick maps straight to pitch, yaw, roll | Falcon option, any ship |
| `level` | Holds roll to a chosen up direction (fleet plane or planet) | Capital ships |

```text
a_need = wanted change of velocity, body frame, sideways and up parts
roll_error = atan2(a_need.right, a_need.up)
roll_cmd = bank_strength · k_θ · roll_error          added to the pilot's roll
```

It works only in a hard turn at speed: it fades out below 20% of the speed limit forwards, below 75% of the yaw rate (none at 35%), and when the pilot rolls, strafes or holds a turn key (sideways or up and down). Without those limits a plain strafe rolled the ship right over (found in M1). In gravity, `a_need` includes holding against it, so hovering ships sit level.

### Ponderous capitals

Four things, all visible in the numbers: long time to turn; spool `τ` of seconds, so orders take effect late; translation at 25%; and low velocity gain `k_v`, so drift dies slowly after a turn. No extra damping or speed scaling is added.

### Profiles

Acceleration in m/s². All ships keep baseline forward acceleration, speed limit, pitch rate and time to turn. Yaw and roll rates are choices made here.

| Ship | Fwd | Rev | Side | Up | Down | Limit m/s |
| --- | --- | --- | --- | --- | --- | --- |
| TIE | 70 | 35 | 35 | 140 | 35 | 420 |
| X-wing | 60 | 30 | 30 | 120 | 30 | 400 |
| Falcon | 50 | 25 | 25 | 75 | 25 | 380 |
| Fury | 45 | 22.5 | 22.5 | 60 | 22.5 | 350 |
| CR90 | 25 | 6.25 | 6.25 | 10 | 6.25 | 250 |
| Sword | 10 | 2.5 | 2.5 | 2.5 | 2.5 | 180 |
| ISD | 8 | 2 | 2 | 2 | 2 | 120 |
| Lunar | 5 | 1.25 | 1.25 | 1.25 | 1.25 | 100 |

| Ship | Pitch, yaw, roll °/s | Time to turn s | Spool τ s | k_v 1/s | k_ω 1/s | Bank mode, strength |
| --- | --- | --- | --- | --- | --- | --- |
| TIE | 110, 75, 180 | 0.3 | 0.08 | 4 | 8 | aircraft, 0.6 |
| X-wing | 90, 90, 150 | 0.4 | 0.10 | 3 | 8 | aircraft, 1.0 |
| Falcon | 50, 35, 90 | 0.8 | 0.25 | 2 | 4.2 | aircraft, 0.7 |
| Fury | 45, 25, 70 | 0.8 | 0.35 | 1.5 | 2.8 | aircraft, 1.0 |
| CR90 | 12, 10, 20 | 3 | 0.8 | 0.5 | 1.25 | level |
| Sword | 2, 1.6, 3 | 8 | 2.5 | 0.25 | 0.42 | level |
| ISD | 2.1, 3.4, 2.8 | 12 | 3 | 0.2 | 0.33 | level |
| Lunar | 0.6, 0.5, 1 | 20 | 4 | 0.15 | 0.25 | level |

Turn rates are the highest allowed. What a ship reaches depends on where its engines sit and whether they run: see [turning with the engines](propulsion.md#turning-with-the-engines). The table is right for a ship under power.

`k_ω = min(8, 1/(4 τ_thruster))` with thruster `τ` = spool/4, so it is computed, not typed.

Built on 2026-12-22 and now flyable; their ship files count, not the first design above:

| Ship | Fwd, rev, side, up m/s² | Limit m/s | Pitch, yaw, roll °/s | Time to turn s |
| --- | --- | --- | --- | --- |
| Falcon | 46, 23, 20, 60 | 380 | 62, 62, 110 | 0.6 |
| Fury | 36, 18, 14, 40 | 340 | 48, 48, 85 | 0.8 |
| CR90 | 20, 8, 6, 7 | 230 | 11, 13, 24 | 2.5 |
| Sword | 11, 4, 3, 3 | 160 | 3.2, 4.2, 5 | 8 |
| Mon Calamari cruiser | 9.5, 2.5, 2.5, 2.5 | 130 | 2.6, 3.6, 3.4 | 11 |
| Venator | 11, 3, 2.5, 2.5 | 150 | 2.8, 4, 3.6 | 10 |
| Lunar | 5, 2, 1.2, 1.2 | 100 | 1.1, 1.6, 1.6 | 16 |

### Derived figures

```text
T180 (rest to rest)  = 180 / best rate + time to turn, plus about half of turn_build_s
stop time            = limit / a_rev
stop distance        = limit² / (2 a_rev)  + limit · τ
flip-and-burn        = limit · T180 + limit² / (2 a_fwd)
path rate at speed v = min(pitch rate, a_up / v)
```

| Ship | 0 to limit s | T180 s | Stop s | Stop distance m | Flip-and-burn m |
| --- | --- | --- | --- | --- | --- |
| TIE | 6.0 | 1.9 | 12.0 | 2,554 | 2,073 |
| X-wing | 6.7 | 2.4 | 13.3 | 2,707 | 2,293 |
| Falcon | 7.6 | 4.4 | 15.2 | 2,983 | 3,116 |
| Fury | 7.8 | 4.8 | 15.6 | 2,845 | 3,041 |
| CR90 | 10 | 18 | 40 | 5,200 | 5,750 |
| Sword | 18 | 98 | 72 | 6,930 | 19,260 |
| ISD | 15 | 132 | 60 | 3,960 | 16,740 |
| Lunar | 20 | 320 | 80 | 4,400 | 33,000 |

| Ship | Corner speed m/s | Path rate at limit °/s | Radius at limit m | Path rate at half limit °/s | Radius at half limit m |
| --- | --- | --- | --- | --- | --- |
| TIE | 73 | 19.1 | 1,260 | 38.2 | 315 |
| X-wing | 76 | 17.2 | 1,333 | 34.4 | 333 |
| Falcon | 86 | 11.3 | 1,925 | 22.6 | 481 |
| Fury | 76 | 9.8 | 2,047 | 19.6 | 512 |
| CR90 | 48 | 2.3 | 6,250 | 4.6 | 1,563 |
| Sword | 72 | 0.8 | 12,960 | 1.6 | 3,240 |
| ISD | 55 | 1.0 | 7,200 | 1.9 | 1,800 |
| Lunar | 119 | 0.6 | 8,000 | 0.6 | 2,000 |

What this means in play: fighters have to slow down to turn tight; only TIE and X-wing gain by flipping to brake; a Star Destroyer takes over a minute to reverse its heading, so facing is a decision made early.

### Tuning method

1. Change one profile field.
2. Run `headless` scenario `handling_<ship>`: full-stick step, 180° turn, stop from limit, steady turn at half and full limit.
3. It writes a table of measured against derived values and fails on any outside tolerance.
4. Hand fly it. Feel changes go into `k_v`, spool, bank strength and roll rate first; change baseline numbers only in [baselines](../../00-foundation/baselines.md).

Every profile field hot-reloads, so steps 1 and 4 can happen in a running game.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Fighter up-thrust multiple | 2.0 (TIE, X-wing), 1.5 (Falcon), 1.33 (Fury) | 1 to 3 | tuned |
| Bank strength | table above | 0 to 1 | tuned |
| Bank fade speed | 20% of limit | 0 to 50% | estimate |
| Yaw and roll rates | table above | ±50% | estimate |
| Spool τ | table above | ±50% | estimate |
| `k_v` | table above | 0.05 to 8 | estimate |

## Data

```cpp
struct HandlingProfile {
  float accel_mps2[6];          // fwd, rev, right, left, up, down
  float speed_limit_mps;
  Vec3  rate_max_dps;           // pitch, yaw, roll
  float time_to_turn_s, spool_s, velocity_gain;
  BankMode bank; float bank_strength;
};
```

```json
{
  "handling": { "speed_limit_mps": 400, "pitch_dps": 90, "yaw_dps": 90, "roll_dps": 150,
    "time_to_turn_s": 0.4, "spool_s": 0.1, "velocity_gain": 3,
    "accel_mps2": { "fwd": 60, "rev": 30, "side": 30, "up": 120, "down": 30 },
    "bank": "aircraft", "bank_strength": 1.0, "turn_build_s": 0.9, "thruster_turn_share": 0.1 }
}
```

The block sits in the ship file itself. Accelerations are for a full tank; a lighter ship gets proportionally more. Thruster sizes are generated from `accel_mps2` unless the ship file lists them.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `helm.set_bank_mode` | ship, mode, strength | Changes banking behaviour for one ship |
| `helm.set_profile_value` | ship, field, value | Live tuning; logged so replays stay valid |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/handling` | Active profile and derived figures for present damage and mass |

## Performance

No cost of its own. Derived figures are computed on load and when mass or the envelope changes.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Profile figures | `handling_<ship>` for all eight | T180 and stop within 5% after adding spool delay; radius within 10% |
| Bank | X-wing, aim 45° to the side at 240 m/s | Rolls into the turn, then stops rolling; a held turn key or a strafe never rolls it |
| Level | ISD yawing for 60 s | Roll error under 1° |
| Ponderous | ISD ordered to full thrust | Under 35% of peak acceleration after 1 s |

## Build steps

1. [x] M1: Profile loading and X-wing values.
2. M3: TIE profile, tuning of the aircraft bank mode (built in M1), handling scenarios.
3. M4: CR90 and Falcon, `level` mode.
4. M5: Star Destroyer.
5. M9: Fury, Sword, Lunar.

## Open questions

- Capital down-thrust for hovering in atmosphere is far below 9.8 m/s². How they stay up belongs to [atmospheric flight](../../03-world/planets/atmospheric-flight.md) (repulsors are the likely answer).

## Sources

- [Baselines](../../00-foundation/baselines.md) for masses, accelerations, limits, pitch rates.
- [Star Citizen: Flight model and input controls](https://api.star-citizen.wiki/comm-links/13951): automatic banking because side and belly thrusters turn harder than yaw alone.
- Turn formulas: from memory (basic mechanics). All derived values were computed with a script.
