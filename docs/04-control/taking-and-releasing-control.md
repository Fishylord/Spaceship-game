---
title: Taking and releasing control
area: 04-control
milestones: [M3, M4, M6]
depends_on: [00-foundation/architecture.md, 02-simulation/flight/flight-computer.md, 04-control/ai/pilot-ai.md]
status: draft
---

## Summary

The player can jump into any ship, station or turret on the next tick and leave just as fast. The AI never stops computing, the new pilot inherits the ship exactly as it is flying, and a collision guard stops a take-over from ending in a crash.

## Design

This follows the [control model](../00-foundation/architecture.md#who-is-in-control): five scopes, narrowest claim wins, release returns to the previous controller. It adds nothing to the scopes.

### Ways to jump in

| Way | How | Takes |
| --- | --- | --- |
| Selected or aimed-at ship | tap `J` | `ship` |
| Jump list (flagship, favourites, under attack) | hold `J` | chosen scope |
| Next fighter in squadron | `F7` | `ship`; the old one is released with "resume" |
| After death | automatic, see below | `ship` |
| One turret | `J` on a mount in turret camera or [ship inspector](ui/ship-inspector.md) | `mount` |
| Turret group | `J` on a weapon group | the listed mounts, as one claim |
| Helm only, weapons only, power only | station tabs on the jump list or HUD | `station` |

A group claim is a list of `mount` claims made and released together.

### What the AI keeps doing

Stations you do not hold carry on unchanged. The AI also keeps computing for stations you do hold; the output is ignored. On a fighter:

- **Helm only:** AI fires when your nose puts a target inside its fire cone.
- **Weapons only ("I aim, it flies"):** the [pilot AI](ai/pilot-ai.md) is told the gunner is human. It flies to keep your locked target inside the forward cone of the fixed guns, evades when threatened, and favours smooth approaches over hard breaks.
- **Both:** AI keeps only power, sensors and countermeasure advice.

### Timing and arrival

| Moment | What happens |
| --- | --- |
| Input pressed | `control.take` queued for the next tick (16.7 ms at most) |
| That tick | Authority changes; your controller adopts the ship's current state |
| 0 to 0.35 s | Camera flies to the new seat. Input is already live |
| 0 to 4 s | Situation card shows; any fire or menu input leaves it fading in the corner |

**Adopting state** means the aim reticle starts on the current nose direction, the throttle starts at the current setpoint, decoupled and assist flags stay as they are, the locked target stays locked and power settings stay. Until you touch a helm input, helm intent stays at the AI's last value for up to 1.0 s, then settles into "hold this throttle and nose". The ship never lurches.

**Collision guard.** Every tick the flight computer predicts the time to impact with rocks, terrain and large hulls. For the first 3 s after a take-over, if time to impact is less than reaction time plus time to avoid, the guard overrides helm with an avoidance turn and the HUD shows `GUARD`. It ends when the path is clear. Weapons are yours throughout. The guard runs in `sim`, so replays match. It can be switched off.

**Situation card**, built from one query:

```text
 RED 3  X-wing           hull 82%   shields F 60 R 100
 Was doing: attack run on CR90 "Tantive"   order 4 of 6
 Target: TIE 2  1.4 km        Threat: 2 behind, 0 missiles
 Squadron: 9 of 12    H hands back ("resume")
```

### Hand-back

Tap `H` to release with the default instruction. Hold `H` for the menu. Helm output blends over 0.5 s.

| Instruction | Effect |
| --- | --- |
| Resume (default) | Previous order queue continues from here |
| Defend me | Pushes `order.escort` on whatever you control next |
| Attack my target | Pushes `order.attack` on the locked target |
| Return to carrier | Pushes `order.dock` |
| Hold here | Pushes `order.hold` |

Each pushed order is a normal [order](fleet/orders.md), so it shows in the queue and can be cancelled. If you leave a ship by jumping elsewhere, "resume" applies. Orders that arrive while you hold a ship wait, as [orders](fleet/orders.md#conflict-with-control-authority) describes; a squadron you lead from the cockpit follows [these rules](fleet/squadrons-and-drones.md#taking-one-and-leading-the-rest).

### Death

1. `ship.destroyed` arrives for your ship. The camera holds on the wreck (killcam, 1.5 s, any fire button skips). Time drops to 0.25× if that [auto-slow](time-control.md) rule is on.
2. The game picks the next seat: same squadron, then same type, then nearest friendly fighter; it skips ships under collision guard or below 25% hull when another exists.
3. You arrive as above. `Esc` during the killcam goes to tactical view. With no candidate, you go to tactical view.

### Partial control and conflicts

Claims stack per scope, newest on top. A `script` or `agent` claim on a scope the player holds is refused unless the player allows it. `player` can always take any friendly scope. Taking an enemy ship is allowed only in sandbox scenarios.

### State diagram

```text
                  control.take
   [AI HOLDS] ------------------------> [PLAYER, ARRIVING]
      ^                                      | first helm input, or 1.0 s
      |                                      v
      |                                 [PLAYER HOLDS] <---+
      |                                   |    |   |       | path clear
      |          control.release          |    |   +--> [GUARD OVERRIDE]
      +----- [BLENDING 0.5 s] <-----------+    |
      |                                        | ship destroyed
      |          no candidate                  v
      +-------------------------------- [KILLCAM 1.5 s] --> take next seat
                                                             (ARRIVING)
```

The guard can also trigger from ARRIVING. Releasing while paused takes effect on the next tick.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Hand-back helm blend | 0.5 s | fixed | [architecture](../00-foundation/architecture.md#who-is-in-control) |
| Input grace before settling | 1.0 s | 0 to 3 s | tuned |
| Collision guard window | 3 s after take | 0 to 10 s | tuned |
| Guard reaction time | 0.6 s | 0.2 to 1.5 s | estimate |
| Killcam | 1.5 s | 0 to 5 s | tuned |
| Camera flight on take | 0.35 s | 0 to 0.6 s | tuned |

## Data

```cpp
struct ControlClaim   { Controller who; uint64_t since_tick; };
struct ControlAuthority { small_vector<ControlClaim, 3> stack; }; // top wins
struct ArrivalState   { uint64_t tick; bool helm_touched; bool guard_active; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `control.take` | `paths[]`, `controller?` | Claims the scopes; a mount list is one claim |
| `control.release` | `paths[]`, `instruction?`, `target?` | Pops the claim, pushes the instruction's order |
| `control.jump_next` | `set`: squadron, type, fleet; `direction` | Releases current ship, takes the next |
| `control.set_death_policy` | `mode`: next_seat, tactical, stay | What happens when your ship dies |
| `control.set_guard` | `enabled`, `window_s` | Collision guard settings |
| `control.set_external_access` | `controller`, `allowed` | Lets `script` or `agent` override player claims |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/control/claims` | Every scope with a non-AI controller |
| `/control/summary/{path}` | Situation card fields |
| `/control/seats?set=squadron` | Ranked jump candidates with reason |
| `control.taken`, `control.released` | Paths, controller, instruction, tick |
| `control.guard_triggered` | Ship, obstacle, time to impact |

## Performance

Authority lookup is one array read per station per tick: under 0.01 ms in R4. The guard runs only for player-held ships. Background AI for held stations costs what it cost before.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Take is immediate | R1, take during a turn | Claim applies on the next tick; heading rate changes by under 1°/s in the first 0.2 s with no input |
| Blend | Release with AI wanting full opposite turn | Helm intent reaches AI value in 30 ticks, monotonic |
| Guard | Take a fighter 2 s from a hull | No contact in 100 seeded runs |
| Death hop | Destroy player ship in a 12-fighter squadron | New claim within 2 s; candidate is in the squadron |
| Replay | R2 with 20 takes and releases | State hash matches bit for bit |

## Build steps

1. M3: `ControlAuthority` stack, `take`, `release`, blend.
2. M3: adopt-state rules and situation card.
3. M3: killcam and death hop.
4. M3: collision guard against hulls; M7 and M8 add rocks and terrain.
5. M4: mount and turret-group claims.
6. M6: hand-back instructions as orders; jump list.

## Sources

None beyond the foundation documents.
