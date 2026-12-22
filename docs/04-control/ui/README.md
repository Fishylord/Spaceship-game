# Interface

Player screens are built with RmlUi from text files; developer panels use Dear ImGui and ImPlot ([D-011](../../00-foundation/decisions.md)). Every button submits a command.

| Document | Covers |
| --- | --- |
| [ui-framework](ui-framework.md) | Libraries, rendering, binding, hot reload, UI tree for Claude, layout and accessibility |
| [hud](hud.md) | Flight and bridge overlays, markers, damage |
| [tactical-view](tactical-view.md) | 3D battle map, selection and orders |
| [planning-view](planning-view.md) | Timeline, ghost ships, synchronised moves, preview |
| [ship-viewer](ship-viewer.md) | Any ship type on its own: real, by component, hit shape |
| [battle-screen](battle-screen.md) | Setting up battles: ships, teams, stances, scenes |
| [ship-inspector](ship-inspector.md) | X-ray and exploded ship, live state, control, damage, tuning |

The framework is the base. HUD and tactical view share one marker renderer. Planning view is tactical view plus a timeline. The inspector reuses the framework and the camera.
