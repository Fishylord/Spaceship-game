# M10: Fidelity

Needs: M9 and M8. Back to the [roadmap](README.md).

## Goal

Everything works by now. This milestone makes it beautiful and fast, and it has no fixed end: stop whenever you are happy.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Measure every reference scene and list the largest costs | A ranked list, from real numbers |
| B | Final materials, decals, lit windows, wear | Side-by-side with reference pictures |
| C | Storms, lightning, dust, far haze, HDR | Reference pictures approved by you |
| D | Radio voices, music, final mix | A battle can be followed with eyes closed |
| E | Director camera, keyframe paths | A one-minute film of a battle from a replay |
| F | Speed: work down the list from stage A | The exit test below |

## Exit test

Every goal in the [quality bar](../00-foundation/vision.md#quality-bar) is met without frame generation: 144 fps in R3, 100 fps in R4 and R6.

## Risks

- **Speed work that breaks pictures.** Every change is checked against the saved reference images.
- **No natural end.** Pick from the list in order of what you notice most while playing.

## Tasks

<!-- steps:start -->
0 of 23 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Audio](../01-engine/audio.md)
  - [ ] radio voices, music states, final mix.
- [Cluster detail levels](../01-engine/rendering/geometry/cluster-lod.md)
  - [ ] Streaming and cluster acceleration structures, each only if a measurement calls for it.
- [Materials](../01-engine/rendering/materials.md)
  - [ ] Texture streaming, detail layers, weathering.
- [Rendering performance](../01-engine/rendering/performance.md)
  - [ ] Tune to the vision goals.
- [Post and upscaling](../01-engine/rendering/post-and-upscaling.md)
  - [ ] Local exposure, HDR output, frame generation.

### Simulation

- [Hull materials, reinforced sides and marks](../02-simulation/defence-damage/materials-and-marks.md)
  - [ ] Molten metal that runs and drips, smoke that drifts, sparks from cut cables.

### World

- [Atmosphere rendering](../03-world/planets/atmosphere-rendering.md)
  - [ ] volumetric shadows, planet presets, half-resolution far haze.
- [Clouds and weather](../03-world/planets/clouds-and-weather.md)
  - [ ] storms, lightning, voxel volumes, contrails.
- [Ground-level combat](../03-world/planets/ground-level-combat.md)
  - [ ] bombardment mode, routes, dust polish.

### Control

- [AI tuning and debugging](../04-control/ai/tuning.md)
  - [ ] Optimiser with holdout gate.
- [Camera](../04-control/piloting/camera.md)
  - [ ] director and keyframe paths.
- [UI framework](../04-control/ui/ui-framework.md)
  - [ ] HDR composite tuning.

### Content

- [Textures](../05-content/asset-pipeline/textures.md)
  - [ ] final sets for all families, detail normals.
- [CR90 corvette](../05-content/ships/star-wars/cr90-corvette.md)
  - [ ] interior-lit windows, decals, wear.
- [Mon Calamari star cruiser](../05-content/ships/star-wars/mon-calamari-cruiser.md)
  - [ ] Final materials and window lights.
- [Imperial I-class Star Destroyer](../05-content/ships/star-wars/star-destroyer.md)
  - [ ] final materials, window lights, engine effects.
- [TIE/ln starfighter](../05-content/ships/star-wars/tie-fighter.md)
  - [ ] materials and the engine sound and glow.
- [Venator Star Destroyer](../05-content/ships/star-wars/venator.md)
  - [ ] Final materials, crew-sized detail on the flight deck.
- [Victory I Star Destroyer](../05-content/ships/star-wars/victory-star-destroyer.md)
  - [ ] final materials and window lights.
- [T-65B X-wing](../05-content/ships/star-wars/x-wing.md)
  - [ ] final materials, decals, wear.
- [Fury interceptor](../05-content/ships/warhammer-40k/fury-interceptor.md)
  - [ ] materials and ornament.
- [Lunar-class cruiser](../05-content/ships/warhammer-40k/lunar-cruiser.md)
  - [ ] ornament, interior-lit ports, muzzle and drive effects.
- [Sword-class frigate](../05-content/ships/warhammer-40k/sword-frigate.md)
  - [ ] ornament and lit windows.
<!-- steps:end -->
