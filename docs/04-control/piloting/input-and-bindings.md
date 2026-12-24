---
title: Input and bindings
area: 04-control/piloting
milestones: [M1, M3, M5, M6]
depends_on: [00-foundation/architecture.md, 02-simulation/flight/flight-computer.md]
status: draft
---

## Summary

Devices map to named actions, and actions map to commands, all in text files. Mouse and keyboard come first; gamepad and HOTAS are supported. Three schemes (Easy, Standard, Full) change only fighter handling; the default is Standard with aim-to-point mouse flight.

## Design

### Contexts

Exactly one **seat context** is active: Fighter, Capital, Tactical, Planning or Free camera. **Global** bindings are always active and no seat context may reuse them. A text field or open menu captures the keyboard above both. Turret seats use the Fighter context with helm actions ignored.

Switching follows what you hold and view: taking a fighter selects Fighter, taking a capital selects Capital, `Tab` selects Tactical. On a switch, held keys are released, so nothing sticks.

Rules: no global binding uses a modifier. Fighter and Free camera use `LShift` and `LCtrl` as held movement keys, so they have no chords. "Tap" is under 0.25 s; "hold" is longer.

### Global

| Input | Action | Goes to |
| --- | --- | --- |
| `Esc` | Back, close, menu | `ui` |
| `Tab` | [Command view](../ui/tactical-view.md) and back to your seat; `F1` lists its keys there | `command` |
| `F1` | Key menu: every key, in groups | `ui` |
| `F2` | [Sound](../../01-engine/audio.md): how loud everything is | `ui` |
| `F3` | Sound off or on | `audio` |
| `F2` | Return to your seat | `camera` |
| `F3` | Tactical view | `ui` |
| `F4` | Planning view | `ui` |
| `F5` | Ship inspector | `ui` |
| `F6` | Free camera | `camera` |
| `F7` | Next ship you can fly (later: next fighter in squadron) | `control` |
| `F8` | Ship viewer | `viewer.open` |
| `F9` | Set up a battle | `battle` |
| `F10` | Replay viewer | `sim` |
| `F12` | Developer panels | `ui` |
| `P` | Pause | `sim.pause` |
| `.` | Step one tick | `sim.step` |
| `-` | Slower | `sim.set_speed` |
| `=` | Faster | `sim.set_speed` |
| `\` | Speed 1× | `sim.set_speed` |
| `J` | Tap: take control. Hold: jump list | `control.take` |
| `H` | Tap: hand back. Hold: instruction menu | `control.release` |

### Fighter (Standard)

| Input | Action | Goes to |
| --- | --- | --- |
| Mouse move | Aim point | `helm` |
| `LMB` | Fire primary | `weapon` |
| `RMB` | [Gunsight](../ui/hud.md) (hold), 5 times; the wheel magnifies 2 to 30 times | `camera` |
| `MMB` | Target under reticle | `weapon` |
| Wheel | View closer or farther. Fine throttle (`throttle_fine`) can be put on it instead | `camera` |
| `LShift` | Faster | `helm` |
| `LCtrl` | Slower, then backwards | `helm` |
| `W` | Nose up | `helm` |
| `S` | Nose down | `helm` |
| `X` | Throttle zero | `helm` |
| `Z` | Throttle full | `helm` |
| `A` | Turn left with the engines | `helm` |
| `D` | Turn right with the engines | `helm` |
| Left and right arrow | Slide left, right | `helm` |
| `Q` | Roll left | `helm` |
| `E` | Roll right | `helm` |
| `Space` | Boost (hold), from M3 | `helm` |
| `B` | Drift (hold) | `helm` |
| `V` | Decoupled toggle | `helm` |
| `N` | Level to horizon or surface | `helm` |
| `F` | Launch a torpedo or missile | `weapon` |
| `T` | Lock the ship nearest to the line of sight, again to let go | `weapon` |
| `R` | Next hostile | `weapon` |
| `Y` | Turrets that choose their own targets: none, those you are not using, all | `weapon` |
| `U` | Next subsystem | `weapon` |
| `G` | Next weapon; on a ship with turrets, which of them follow you | `weapon` |
| `K` | [Fire adjustment](../../02-simulation/weapons/fire-adjustment.md) on or off | `weapon` |
| `Mouse4` | Countermeasure, from M3 | `weapon` |
| `1` | Power to weapons | `power` |
| `2` | Power to shields | `power` |
| `3` | Power to engines | `power` |
| `4` | Power balanced | `power` |
| `Up` | Shields forward | `shield` |
| `Down` | Shields aft | `shield` |
| `Left` / `Right` | Shields even | `shield` |
| `5` | Wing: attack my target | `order` |
| `6` | Wing: form on me | `order` |
| `7` | Wing: cover me | `order` |
| `8` | Wing: engage freely | `order` |
| `9` | Wing: hold position | `order` |
| `0` | Wing: return to carrier | `order` |
| `L` | In a fighter: ask to land, again to take it back | `hangar` |
| `H` | On a carrier: send fighters out, or call them home | `hangar` |
| `Caps` | On a carrier: free the mouse for the [squadron panel](../fleet/squadrons-and-drones.md#built-in-m3), or fly on. `Ctrl` and `Shift` choose there meanwhile and leave the speed alone | `squadron_mouse` |
| `O` | On a carrier with doors: open the hangar doors, or shut them | `hangar_doors` |
| `C` | Cycle cockpit, chase | `camera` |
| `LAlt` | Free look (hold) | `camera` |

Sliding up and down has no key for now (the user's choice, 2026-12-22). The actions `strafe_up` and `strafe_down` still exist and can be bound.

**Ships with turrets.** The mouse looks round and points the turrets, and only the keys steer the ship ([D-032](../../00-foundation/decisions.md)). `LAlt` lets you look round without moving them; letting go brings the view back.

**Speed keys.** `LShift` and `LCtrl` move the set speed, slowly at first and faster while held. The pace is the same for every ship; how fast the ship then follows depends on its engines and mass. Slowing down waits at zero for a moment before going into reverse, so stopping is easy. The values are under `speed` in `data/input/standard.json`:

| Value | Now | Meaning |
| --- | --- | --- |
| `first_per_s` | 0.2 | Change at first, in shares of top speed per second |
| `most_per_s` | 1.0 | Change once built up |
| `build_s` | 1.2 | How long that takes |
| `wait_at_zero_s` | 0.4 | Stop at zero before reverse |

```text
change per second = first + (most − first) · min(1, held / build)^1.5      0 to 100% in about 1.6 s
```

### Scheme differences

| Input | Easy | Standard | Full six-axis |
| --- | --- | --- | --- |
| Mouse | Aim point | Aim point | Virtual joystick: pitch and yaw |
| `LShift`, `LCtrl` | Speed | Speed | Thrust forward and back while held |
| `W`, `S` | Nose up, down | Nose up, down | Nose up, down |
| Wheel | Throttle | Throttle | Speed limit setpoint |
| `A`, `D` | Turn left, right | Turn left, right | Turn left, right |
| Roll | Automatic | `Q`, `E` | `Q`, `E` |
| Assist | On, locked | On, `V` toggles | On, `V` toggles |
| Extra help | Auto power, auto shields, aim nudge 2° | None | None |

### Capital ship

| Input | Action | Goes to |
| --- | --- | --- |
| `LMB` | Select or target | `ui`, `weapon` |
| `RMB` | Heading toward point | `helm` |
| Wheel | Zoom | `camera` |
| `MMB` | Orbit camera (drag) | `camera` |
| `W` / `S` | Speed order up / down | `helm` |
| `X` | All stop | `helm` |
| `A` / `D` | Heading left / right 5° | `helm` |
| `R` / `F` | Heading up / down 5° | `helm` |
| `Q` / `E` | Roll order left / right 15° | `helm` |
| `Left` / `Right` | Translate sideways | `helm` |
| `PageUp` / `PageDown` | Translate vertical | `helm` |
| `B` | Broadside helper | `helm` |
| `N` | Protect damaged side | `helm` |
| `M` | Keep range to target | `helm` |
| `1` `2` `3` `4` `5` | Select weapon group | `ui` |
| `Shift+1` to `Shift+5` | Group on or off | `weapon` |
| `G` | Cycle fire mode of group | `weapon` |
| `Space` | Salvo from selected group | `weapon` |
| `K` | Point defence mode | `weapon` |
| `T` | Target under cursor | `weapon` |
| `Y` | Next threat | `weapon` |
| `U` | Next subsystem | `weapon` |
| `I` | Damage control panel | `ui` |
| `O` | Power panel | `ui` |
| `L` | Hangar panel (`hangar` commands) | `ui` |
| `C` | Cycle bridge, chase, turret | `camera` |

### Tactical

| Input | Action | Goes to |
| --- | --- | --- |
| `LMB` | Select; drag for box | `ui.select` |
| `RMB` | Move or attack; drag sets facing | `order` |
| `Shift+LMB` | Add to or remove from selection | `ui.select` |
| `Ctrl+RMB` | Queue the order | `order` |
| `Shift` (hold, while dragging) | Set height | `ui` |
| `Alt` (hold, while dragging) | Set roll | `ui` |
| `MMB` | Orbit view (drag) | `camera` |
| Wheel | Zoom | `camera` |
| `W` `A` `S` `D` | Pan | `camera` |
| `Q` / `E` | Rotate view | `camera` |
| `R` / `F` | Raise / lower reference plane | `ui` |
| `Space` | Focus on selection | `camera` |
| `Z` | Attack order, then click | `order` |
| `C` | Guard order, then click | `order` |
| `X` | Stop | `order` |
| `M` | Move order, then click | `order` |
| `G` | Formation menu | `formation` |
| `1` to `9` | Recall selection group | `ui` |
| `Ctrl+1` to `Ctrl+9` | Assign selection group | `ui` |
| `V` | Velocity and paths | `ui` |
| `B` | Weapon ranges | `ui` |
| `N` | Firing arcs | `ui` |
| `K` | Filter menu | `ui` |
| `T` | Next threat | `ui` |

### Planning

| Input | Action | Goes to |
| --- | --- | --- |
| `LMB` | Select, drag ghost or step | `plan`, `ui` |
| `RMB` | Add waypoint; drag sets facing | `plan` |
| `Shift` (hold, while dragging) | Set height | `ui` |
| `MMB` | Orbit view | `camera` |
| Wheel | Zoom map or timeline under cursor | `camera`, `ui` |
| `W` `A` `S` `D` | Pan | `camera` |
| `Q` / `E` | Rotate view | `camera` |
| `R` / `F` | Raise / lower plane | `ui` |
| `Left` / `Right` | Scrub 1 s | `ui` |
| `Shift+Left` / `Shift+Right` | Scrub 10 s | `ui` |
| `Home` / `End` | Now / plan end | `ui` |
| `Space` | Play ghost animation | `ui` |
| `V` | Run rollout | `plan.rollout` |
| `G` | Link: arrive together | `plan.set_item` |
| `X` | Link: rotate together | `plan.set_item` |
| `C` | Link: fire together | `plan.set_item` |
| `T` | Add trigger to step | `plan.set_item` |
| `Delete` | Delete step | `plan.remove_item` |
| `Enter` | Execute plan | `plan.execute` |
| `Ctrl+Z` / `Ctrl+Y` | Undo / redo | `ui.undo_edit`, `ui.redo_edit` |
| `Ctrl+S` | Save plan | `plan.save` |

### Free camera

| Input | Action | Goes to |
| --- | --- | --- |
| Mouse with `RMB` held | Look | `camera` |
| `LMB` | Pick object | `ui.select` |
| `W` `A` `S` `D` | Move | `camera` |
| `Space` / `LCtrl` | Up / down | `camera` |
| `Q` / `E` | Roll | `camera` |
| `LShift` | Fast | `camera` |
| Wheel | Speed | `camera` |
| `F` | Follow selection | `camera` |
| `O` | Orbit selection | `camera` |
| `R` | Level roll | `camera` |
| `V` | Cycle field of view | `camera` |
| `B` | Set bookmark | `camera` |
| `G` | Next bookmark | `camera` |
| `T` | Director (automatic cinematic) | `camera` |

### Gamepad

| Control | Fighter | Capital | Tactical and planning |
| --- | --- | --- | --- |
| Left stick | Roll, throttle | Heading | Pan |
| Right stick | Aim point | Camera | Orbit view |
| `RT` / `LT` | Fire primary / secondary | Salvo / next group | Order / height |
| `RB` / `LB` | Boost / drift | Speed up / down | Zoom |
| `A` | Target at reticle | Target | Select |
| `B` | Countermeasure | Broadside | Cancel |
| `X` | Match speed | Protect side | Order wheel |
| `Y` | Cycle camera | Cycle camera | Focus |
| D-pad | Power | Panels | Scrub or groups |
| `LS` held + right stick | Strafe | Translate | Set facing |
| `RS` held | Wing order wheel | Fire mode wheel | Filter wheel |
| `View` / `Menu` | Tap: tactical / pause. Hold: take control / hand back | same | same |

### HOTAS

Devices are read through raw input or DirectInput-class APIs and identified by vendor and product id. Default axes: stick X roll or yaw (swappable), stick Y pitch, twist yaw, throttle axis to speed setpoint, mini-stick strafe, hat target and power. Buttons are bound by the player with "press the control" capture.

### Mouse flight

| Model | Behaviour | Used by |
| --- | --- | --- |
| **Aim-to-point (default)** | The mouse moves a world-direction reticle; the flight computer turns the nose to it within ship limits | Easy, Standard |
| Virtual joystick | Mouse offset from centre is a turn-rate request; optional spring return | Full |

Aim-to-point is the default because it feels the same across a 0.3 s TIE and a 0.8 s Falcon, and the command carries a world direction, so replays do not depend on the camera. The reticle is limited to 60° off the nose. In decoupled mode the same reticle turns the ship while velocity is unchanged.

### Curves

```text
if |x| < dz: y = 0
else:        y = sign(x) * ((|x| - dz) / (1 - dz - outer)) ^ gamma,  clamped to 1
```

Sticks use a radial dead zone. Each axis has `dz`, `outer`, `gamma`, `invert` and `sensitivity`.

### Files and replay

Input is sampled once per frame and turned into one command per changed value per tick. The recorded stream holds commands, not keys, so rebinding never breaks a replay.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Stick dead zone | 0.10 | 0 to 0.4 | estimate |
| HOTAS dead zone | 0.03 | 0 to 0.2 | estimate |
| Stick gamma | 1.6 | 1 to 3 | tuned |
| Aim reticle limit | 60° | 20 to 120° | tuned |
| Aim speed | 0.05° per mouse count | 0.01 to 0.3 | estimate |
| Tap or hold threshold | 0.25 s | 0.15 to 0.5 s | tuned |

## Data

`data/input/standard.json`:

```json
{ "contexts": { "global": { "key:p": "pause" }, "fighter": { "mouse:move": "aim", "key:lshift": "throttle_up" } },
  "aim": { "deg_per_count": 0.05, "limit_deg": 60, "cockpit_limit_deg": 32 } }
```

`data/input/actions.json` maps each action to a command and arguments, with a `help` text for the keys screen: `args` sends once, `hold` while pressed, `rate` changes a value per second, `list` with `move` steps through values. A mistake is reported and the last good keys stay. Stick axes get their own block in M3. User overrides go in `data/input/user/`. All reload live.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `input.bind` | `context`, `input`, `action` | Adds a binding; refuses a conflict unless `replace` |
| `input.unbind` | `context`, `input` | Removes it |
| `input.set_scheme` | `scheme` | easy, standard or full |
| `input.set_axis` | `axis`, `dz_frac`, `outer_frac`, `gamma`, `invert`, `sensitivity` | Tunes an axis |
| `input.set_mouse_model` | `model` | aim or virtual_stick |
| `input.load` | `file` | Loads a bindings file |
| `input.inject` | `input`, `value`, `ticks` | Synthetic device input, for tests and Claude |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/input/context` | Active contexts |
| `/input/bindings?context=fighter` | Resolved bindings |
| `/input/devices` | Devices and axis values |
| `input.context_changed` | Old, new |

## Performance

Under 0.1 ms per frame in any scene. No per-entity work.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| No conflicts | Load every shipped file | 0 inputs bound twice in a context; 0 context uses a global input |
| Every action resolves | Lint `actions.json` against the command registry | 0 unknown commands |
| Curve | Axis values 0, dz, 0.5, 1 | Outputs match the formula within 0.001 |
| Inject | `input.inject` for `LShift` for 60 ticks | Throttle rises and matches the recorded-command replay |
| Stuck key | Switch context while holding boost | Boost ends within 1 tick |

## Build steps

1. [x] M1: actions, bindings files, keyboard and mouse, aim-to-point.
2. [x] M1: `input.inject` and lint.
3. M3: full Fighter table, schemes, gamepad.
4. [x] M3: The command view has its own keys, and the key menu shows only the keys of the present view.
5. M5: Capital table.
6. M6: Planning table; HOTAS capture screen.

## Sources

- FreeSpace 2 style targeting, match speed and wingman keys: [FreeSpace 2 Open control list](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/controlconfig/controlsconfigcommon.cpp).
- Virtual joystick against relative mouse: [Star Citizen flight model post](https://robertsspaceindustries.com/comm-link/engineering/13951-Flight-Model-And-Input-Controls) (search excerpt only).
