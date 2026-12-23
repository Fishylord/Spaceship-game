---
title: Camera
area: 04-control/piloting
milestones: [M1, M3, M5, M8, M10]
depends_on: [00-foundation/conventions.md, 01-engine/rendering/renderer-architecture.md]
status: draft
---

## Summary

One camera system with seven modes spans a 12 m fighter to a fleet spread over hundreds of kilometres with no loading. It reads snapshots only and never affects the simulation.

## Design

### Modes

| Mode | Anchor and behaviour |
| --- | --- |
| Cockpit | Fixed seat; free look on `LAlt` |
| Chase | Behind and above, distance scaled to ship length, lags rotation slightly |
| Turret | On a mount, looking along the barrels |
| Bridge | Fixed bridge viewpoint |
| Free | Unattached, or following or orbiting a selection |
| Tactical | Orbit around a focus point on the [reference plane](../ui/tactical-view.md) |
| Cinematic | Director picks shots from events; keyframed paths for replays |

### Position and frames

Camera position is 64-bit, stored as `anchor entity + offset`. In an anchored mode the offset is in the ship's or formation's frame, so a fast ship does not leave the camera behind. Near a planet, "up" blends from the fleet plane to local vertical between 100 km and 10 km altitude. The renderer subtracts the camera position before sending data to the GPU, per [conventions](../../00-foundation/conventions.md#positions). Depth precision across these scales is the [renderer's](../../01-engine/rendering/renderer-architecture.md) job.

### Moving between scales

Distance from focus runs from 5 m to 2,000 km and the wheel changes it by a constant factor, not a constant step. Mode changes and jumps interpolate:

```text
focus(t)   = mix(focus_a, focus_b, s(t))
dist(t)    = exp(mix(ln dist_a, ln dist_b, s(t)) + bump(t))
bump(t)    = 4 s (1 - s) * ln(max(1, |focus_b - focus_a| / max(dist_a, dist_b)))
s(t)       = smoothstep(t / duration)
```

The bump pulls back far enough to see both ends on long jumps, so the player keeps their bearings. Duration is 0.35 to 0.8 s and any input cuts it short.

### Picking at any scale

Picking works in screen space from the current snapshot.

1. Project every entity's bounding sphere. Its pick radius is the larger of its projected radius and 12 px.
2. Among circles under the cursor prefer: current selection filter, then icons over hulls when zoomed out, then nearest to the cursor, then nearest in depth.
3. When a hull covers more than 200 px, ray-test its collision shapes to pick turrets, engines and other parts.
4. Overlaps under one cursor position cycle on repeated clicks. Holding the button shows a list.

### Smoothing and comfort

Smoothing uses a critically damped spring on real time, so it behaves the same while paused or at 16×. Options: field of view 60 to 100°, shake 0 to 1, chase lag 0 to 1, horizon lock (chase camera ignores ship roll), acceleration head movement off, motion blur off, a fixed centre dot, and "no automatic camera moves" (cuts instead of flights). Shake is cosmetic noise from events, never sim state.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Vertical field of view, flight | 70° | 60 to 100° | tuned |
| Chase distance | 1.6 ship lengths for ships up to 100 m, 2.5 for great ones | 0.75 to 15, on great ships 0.3 to 15 | tuned; the wheel changes it, and each of the two sizes keeps its own |
| Distance per wheel notch | × 0.85 | 0.6 to 0.9 | tuned |
| Lift up close | Half the ship's height and 0.7 m, less 15% of the distance | — | tuned, so that the view passes over the ship |
| Position spring time | 0.12 s | 0 to 0.5 s | estimate |
| Transition time | 0.5 s | 0 to 0.8 s | tuned |
| Minimum pick radius | 12 px | 8 to 24 px | estimate |
| Shake scale | 0.5 | 0 to 1 | tuned |

## Data

```cpp
struct CameraState { Mode mode; EntityId anchor; dvec3 offset_m; quat look; double dist_m; float fov_rad; };
```

Bookmarks and keyframe paths are saved as JSON beside the scenario.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `camera.set_mode` | `mode`, `anchor?` | Changes mode |
| `camera.focus` | `paths[]` | Frames the objects |
| `camera.set_view` | `position_m` or `anchor` and `offset_m`, `look`, `fov_deg`, `instant` | Exact placement, for screenshots and tests |
| `camera.move` | `delta`, `frame` | Pans, orbits or flies |
| `camera.zoom` | `factor` or `dist_m` | Changes distance |
| `camera.follow` | `path`, `style` | follow or orbit |
| `camera.set_bookmark` | `name` | Saves the view |
| `camera.recall_bookmark` | `name` | Returns to it |
| `camera.set_option` | `name`, `value` | Comfort settings |
| `camera.set_director` | `enabled`, `style` | Automatic cinematic |
| `camera.add_keyframe` | `tick`, `path_name` | Adds to a replay camera path |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/camera` | Mode, anchor, position, look, field of view |
| `/camera/pick?x=&y=` | Ordered hits at a screen point |
| `/camera/project?path=` | Screen position and pixel size, or off-screen |
| `camera.mode_changed` | Old, new |

## Performance

Update under 0.1 ms. Picking over 5,000 shots and 150 ships (R4) under 0.3 ms on click; shots are not pickable.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| No sim effect | R3, fly the camera at random for 60 s | Hash equals a run with a fixed camera |
| Jitter | Cockpit at 1 AU from origin | Image of a static cockpit differs by under 1 level between frames |
| Pick small | Fighter at 100 km under cursor | Picked |
| Transition | Fighter to fleet 300 km away | Both ends visible mid-flight; ends within 1 px of target framing |
| Speed independence | Transition at pause and at 16× | Same duration in real time |

## Build steps

1. [x] M1: chase, cockpit, free, `set_view` for screenshots.
2. M3: turret camera, transitions, picking.
3. M5: tactical and bridge.
4. M8: planet up-vector blend.
5. M10: director and keyframe paths.

## Sources

- Motion comfort options: [Xbox Accessibility Guideline 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117) (search excerpt).
- Smooth zoom and pan: van Wijk and Nuij, 2003 (from memory); the formula above is a simpler version.
