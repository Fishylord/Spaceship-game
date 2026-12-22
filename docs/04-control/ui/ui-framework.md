---
title: UI framework
area: 04-control/ui
milestones: [M0, M1, M3, M6, M10]
depends_on: [00-foundation/architecture.md, 01-engine/rendering/renderer-architecture.md, 01-engine/ai-access/command-system.md]
status: draft
---

## Summary

Player screens are RmlUi documents (RML and RCSS text) drawn through our own NVRHI render interface; developer panels are Dear ImGui with docking and ImPlot. Screens read state through queries and act only through commands, so a person, a test and Claude all drive the same interface.

## Design

### Fit check for RmlUi

Checked against version 6.3 (August 2026); 6.4 is in progress.

| Need | Finding |
| --- | --- |
| Data binding | Built in (model, view, controller). Only top-level variables can be marked dirty, and bound documents must not be restructured by hand |
| Animation | CSS transitions, animations, transforms, filters |
| Hot reload | `ElementDocument::ReloadStyleSheet()`; markup by reloading the document; style and template caches can be cleared |
| Custom renderer | Small required interface (geometry, textures, scissor); optional layers, filters, clip masks and shaders. DirectX 12 sample backend exists |
| HDR | No support found. Colours and textures are 8-bit sRGB with premultiplied alpha |
| 3D markers | Not a feature. We build them |
| Controller navigation | Spatial navigation property |

Verdict: use it. None of the gaps blocks us.

### Render path

1. Implement `Rml::RenderInterface` on NVRHI: required functions first, then layers and filters for blur and shadow, using the GL3 backend as the reference.
2. Draw UI into its own premultiplied RGBA8 sRGB target at 2560 × 1440, after upscaling, so text is never resampled by DLSS.
3. Composite over the tonemapped scene. With HDR output, convert the UI to linear and place white at a "UI brightness" setting (nits).

### Markers

Hundreds of ship icons, stems, rings and arrows are not RML elements. A **marker renderer** draws them as instanced quads and lines from a list built each frame, with an SDF icon atlas and MSDF text. RmlUi holds panels and at most about 64 floating labels.

### Binding screens to queries and commands

Each panel declares its sources and actions in the markup. Attributes named `data-*` are reserved by RmlUi, so ours are `q-*` and `cmd`.

```html
<rml><head><link type="text/rcss" href="../base.rcss"/></head>
<body data-model="groups" q-source="/ships/{ship}/weapon_groups" q-rate="10">
  <div data-for="g : d.items" class="row">
    <span>{{g.name}} {{g.bearing}}/{{g.total}}</span>
    <button data-attr-id="'hold_' + g.id" cmd="weapon.set_mode" arg-ship="{ship}" data-attr-arg-group="g.id" arg-mode="hold">Hold</button>
  </div>
</body></rml>
```

(The command belongs to [fire control](../../02-simulation/weapons/turrets/fire-control.md).) A generic data model is built from the query result's reflected type, so a new panel needs no C++. A generic click handler validates `cmd` and `cmd-args` against the command schema and submits. A failed or refused command shows its error on the button. Command help text becomes the tooltip.

Panels refresh at `q-rate` (10 Hz default, 30 Hz for gauges) and mark variables dirty only when values change. Needles and markers are drawn by the marker renderer at frame rate.

### Claude and tests

- **Create:** write `data/ui/<screen>.rml` and `.rcss`, then `ui.open`. File watching reloads on save and keeps panel state.
- **Lint:** every clickable element needs a unique `id` and a `cmd`; unknown commands and missing query paths are load errors with file and line.
- **Read:** `/ui/tree` returns each visible element's path, role, text, bounds, enabled state and `cmd`.
- **Drive:** `ui.click` sends a real mouse move and button through RmlUi at the element's centre, so hidden or covered buttons fail as they would for a person. `ui.set_value` and `ui.drag` do the same for fields.
- **Check:** `render.screenshot` and image comparison.

### Developer panels

Dear ImGui (docking branch) and ImPlot hold timing graphs, entity browser, tuning sliders and AI traces. They submit commands too, but are not part of the player UI and need no styling. Dear ImGui states it has no accessibility features, one reason not to use it for the player. ImPlot needs 32-bit indices or vertex offsets for dense plots. ImGui Test Engine is not needed.

### Layout, text, colour

- Sizes use `dp`; the ratio is 1.0 at 1440p and the UI scale setting runs 75 to 200%.
- Body text 24 px at 1440p, which matches the 18 px at 1080p PC minimum in Xbox guideline 101. Dense table and map labels may use 20 px and scale with the setting.
- One sans-serif face, tabular digits. Panels anchor to edges; the centre 50% stays clear in flight.
- Contrast at least 4.5:1 on a dark backing plate. Meaning never rests on colour alone: friendly is a circle and blue, hostile a diamond and orange, neutral a square and grey. Alternative palettes are style files.
- Every timed message can be read back in a log. No flashing faster than 3 per second.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Body text | 24 px | 20 to 48 px | [XAG 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) |
| Panel refresh | 10 Hz | 2 to 60 Hz | tuned |
| UI white in HDR | 200 nits | 80 to 500 | estimate |
| Floating RML labels | 64 | | estimate |

## Data

```text
data/ui/base.rcss           colours, sizes, shared templates
data/ui/themes/*.rcss       palettes
data/ui/screens/*.rml       one file per screen or panel
data/ui/layouts/*.json      which panels, where, per seat context
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ui.open` | `screen`, `args` | Shows a screen or panel |
| `ui.close` | `screen` | Hides it |
| `ui.reload` | `screen?` | Reloads markup and styles |
| `ui.click` | `element`, `button` | Real click on an element |
| `ui.set_value` | `element`, `value` | Sets a field |
| `ui.drag` | `from`, `to`, `button`, `modifiers` | Drag between elements or screen points |
| `ui.set_scale` | `frac` | UI scale |
| `ui.set_theme` | `name` | Palette |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ui/screens` | Open screens |
| `/ui/tree` | Element tree as above |
| `/ui/errors` | Load and binding errors |
| `ui.clicked` | Element, command, result |
| `ui.reloaded` | Screen, errors |

## Performance

R4 budget: 1.0 ms CPU and 0.8 ms GPU for all UI (estimate). Methods: refresh throttling, dirty-only updates, cached geometry, instanced markers. RmlUi 6.4 also skips hidden elements during update.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Lint | Load every screen | 0 errors; 0 clickable elements without `cmd` |
| Click through | For each button, `ui.click` in a test scenario | Exactly the declared command is logged |
| Reload | Edit a colour on disk | Visible within 1 s, panel state kept |
| Golden images | Each screen at 1440p, 100% and 200% | Under 0.5% pixels differ; no clipped text |
| Cost | R4 with tactical view open | UI CPU under 1.0 ms average |

## Build steps

1. [x] M0: ImGui and `render.screenshot`.
2. [x] M1: NVRHI render interface, basic features; inspector panel.
3. M3: marker renderer, `ui.set_value`, `ui.drag`. Query and command binding, `/ui/tree` and `ui.click` were built in M1; markers are drawn with ImGui until then.
4. M6: layers and filters, themes, scaling, golden images.
5. M10: HDR composite tuning.

## Open questions

- Text fields with IME and controller text entry are not planned. Is that acceptable?

## Sources

- [RmlUi readme](https://github.com/mikke89/RmlUi), [changelog](https://github.com/mikke89/RmlUi/blob/master/changelog.md), [RenderInterface.h](https://github.com/mikke89/RmlUi/blob/master/Include/RmlUi/Core/RenderInterface.h), [render interface guide](https://mikke89.github.io/RmlUiDoc/pages/cpp_manual/interfaces/render.html), [data binding](https://mikke89.github.io/RmlUiDoc/pages/data_bindings.html), [ElementDocument.h](https://github.com/mikke89/RmlUi/blob/master/Include/RmlUi/Core/ElementDocument.h)
- [Dear ImGui readme](https://github.com/ocornut/imgui), [ImPlot readme](https://github.com/epezent/implot), [ImGui Test Engine licence](https://github.com/ocornut/imgui_test_engine/blob/main/imgui_test_engine/LICENSE.txt)
- [Xbox Accessibility Guideline 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101)
