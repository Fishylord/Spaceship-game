---
title: Post and upscaling
area: 01-engine/rendering
milestones: [M2, M5, M10]
depends_on: [01-engine/rendering/renderer-architecture.md]
status: draft
---

## Summary

DLSS Ray Reconstruction, reached through NVIDIA Streamline, denoises and upscales in one step. Thin emissive effects are added afterwards at full resolution, followed by motion blur, exposure, bloom and one tonemapper. Frame generation is an option that never counts towards frame-rate targets.

## Design

### Upscaler modes

| Mode | Render size at 1440p | Use |
| --- | --- | --- |
| Ray Reconstruction, Quality | 1707 × 960 | Default |
| Ray Reconstruction, DLAA | 2560 × 1440 | When budget allows |
| DLSS Super Resolution (no RR) | 1707 × 960 | Low preset, noise-free lighting only |
| Native with a simple temporal filter | 2560 × 1440 | Fault finding and Vulkan |

Ray Reconstruction replaces Super Resolution when on. Both need depth (reversed, flagged as inverted), motion vectors, jitter offset in pixels and camera matrices without jitter. Ray Reconstruction also needs diffuse albedo, specular albedo, normals, roughness, and reflection motion or hit distance. Transparent content is supplied as the optional transparency layer. Current Ray Reconstruction needs driver 580 or newer.

Jitter is a Halton (2,3) sequence of 18 phases at Quality (8 × the 1.5² area ratio).

### Motion vectors

| Content | Source |
| --- | --- |
| Static and moving rigid parts | Current and previous instance matrices plus camera delta, computed in the material resolve |
| Recoiling barrels, turrets | Same, per part |
| Sky | Camera rotation only |
| Terrain, clouds | Planet documents supply theirs |
| Smoke and shields | In the transparency layer; no own vectors |
| Bolts, beams, tracers | None: drawn after upscaling ([weapon fire](effects/weapon-fire.md)) |

History is reset on camera cuts, rewinds and large time-scale jumps.

### Exposure

Space has extreme contrast: sunlit paint, black sky, night sides, explosions. Work in physical units with pre-exposure from the last frame.

1. Build a log-luminance histogram (256 bins) of the upscaled image, ignoring pure sky pixels and weighting the centre.
2. Target the mean of the 40th to 95th percentile.
3. Clamp to `[ev_min, ev_max]` so a black view does not brighten into grey noise.
4. Adapt faster to bright (0.2 s) than to dark (1.5 s).
5. Local exposure: a low-resolution blurred luminance adjusts by at most ±1.5 EV, so a shadowed trench beside a sunlit plate keeps detail.

Stars are a separate sky layer with their own intensity so they do not vanish or blaze as exposure moves.

### Bloom, motion blur, tonemap, output

- **Bloom:** progressive downsample and upsample chain, no threshold, small energy-preserving mix.
- **Motion blur:** tile-based reconstruction using the motion vectors, at output size, 180° shutter. Off for the cockpit and HUD; bolts carry their own.
- **Tonemap:** AgX-style curve, chosen for how it handles very bright saturated colours such as bolts and plumes.
- **Output:** SDR sRGB first; HDR10 as an option if the display supports it, using the same scene-referred image and a different output transform.
- **No** film grain, chromatic aberration or sharpening by default.

### Frame generation

DLSS Frame Generation needs depth, motion vectors, a colour image without UI, UI colour and alpha, and Reflex. It is wired up late, off by default. Every benchmark in [performance](performance.md) runs with it off, and the stats overlay shows rendered and presented rates separately.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `ev_min` / `ev_max` | -4 / 17 | | tuned |
| `adapt_up_s` / `adapt_down_s` | 0.2 / 1.5 | 0.05 to 5 | tuned |
| `local_exposure_ev` | 1.5 | 0 to 3 | tuned |
| `bloom_mix_frac` | 0.04 | 0 to 0.2 | tuned |
| `shutter_deg` | 180 | 0 to 360 | from memory |

## Data

```cpp
struct UpscaleInputs { Tex color, depth, motion, diffuse_albedo, specular_albedo,
                       normal_roughness, spec_hit_distance, transparency;
                       float2 jitter_px; bool reset_history; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `render.set_upscaler` | `mode`: rr, sr, native; `quality`: dlaa, quality, balanced, performance | Changes upscaling and render resolution |
| `render.set_exposure` | `mode`: auto, manual; `ev`; `compensation_ev` | Fixes or frees exposure |
| `render.set_output` | `hdr`: bool; `paper_white_nits`; `vsync`: bool | Changes display output |
| `render.set_frame_generation` | `factor`: 0 (off), 2, 3, 4 | Turns frame generation on or off; stats keep rendered rate separate |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/settings/post` | Current mode, render size, exposure |
| `/render/stats/exposure` | Histogram, current EV |
| `render.feature_unavailable` | Feature, reason (driver, OS), fallback used |

## Performance

At 1440p output on an RTX 5080, NVIDIA's own figures for Ray Reconstruction in Performance mode are about 1.5 to 1.7 ms depending on preset, and 268 MB of memory for the current preset (212 MB older). Super Resolution is about 0.3 to 1.2 ms and 95 to 201 MB. Our default is Quality mode, which has more input pixels; budget 2.3 ms (estimate), DLAA about 3.3 ms (estimate). Motion blur, bloom, exposure and tonemap: 0.4 ms in R4.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Motion vectors | Camera and turrets moving | Warped previous frame error under 2 / 255 on opaque pixels |
| Convergence | Static R3 shot, 64 frames | PSNR to a native supersampled reference above 32 dB |
| Exposure clamp | Camera into empty sky | Sky stays under 3 / 255 |
| Adaptation | Cut from night side to sunlit hull | Within 5% of target in 0.6 s |
| Fallback | Force DLSS unavailable | Runs native and emits the event |

## Build steps

1. M2: Streamline with DLSS SR, then Ray Reconstruction with all guides.
2. [~] M2: Fixed exposure and tonemap; post-upscale effects layer. Exposure, tone curve and bloom are built; the layer needs upscaling first.
3. M5: Auto exposure, bloom, motion blur.
4. M10: Local exposure, HDR output, frame generation.

## Sources

- [Streamline DLSS](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS.md), [DLSS-RR](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_RR.md) and [Frame Generation](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_G.md) guides
- [DLSS programming guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf) and [DLSS-RR integration guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf) (times, memory, driver)
- AgX and tile motion blur: from memory.
