---
title: Renderer architecture
area: 01-engine/rendering
milestones: [M0, M1, M2, M5, M8]
depends_on: [00-foundation/architecture.md, 00-foundation/conventions.md, 01-engine/rendering/performance.md]
status: draft
---

## Summary

A GPU-driven renderer on NVRHI over Direct3D 12, with all shaders written in Slang. Opaque geometry goes into a visibility buffer and is resolved to a small G-buffer in compute. One reversed-Z depth buffer and camera-relative coordinates cover everything from a cockpit strut to a planet's limb.

## Design

### API and shaders

NVRHI supplies resource state tracking, mesh shader ("meshlet") pipelines, ray tracing and a Vulkan 1.3 backend. The game runs on Direct3D 12. The Vulkan backend is only kept compiling, so a later switch stays possible; NVRHI fetches the headers it needs, so no Vulkan SDK is installed ([D-003](../../00-foundation/decisions.md)). Features NVRHI does not wrap are reached through its native object handles, kept inside one `gpu` module.

Shaders are **Slang**, compiled to DXIL through DXC for D3D12 and to SPIR-V for Vulkan. Reasons: modules and generics keep material and lighting variants readable, reflection output generates the C++ binding structs, and most HLSL (including vendor include files) compiles with little change. Compile errors are returned as text to the access layer. Risk: Slang may lag new shader model features. If a needed intrinsic is missing, that one shader is written in HLSL and compiled with DXC.

### Bindless

One global descriptor heap, indexed directly in shaders (shader model 6.6). Meshes, textures, material records and instance records are referenced by 32-bit index. No per-draw binding. Passes receive a few indices in push constants.

### Render graph

Each pass declares the resources it reads and writes. The graph orders passes, culls unused ones, overlaps transient memory, and writes a GPU marker and timer around each pass. The graph is built in C++ each frame; `render.set_option` can disable any optional pass. Async compute is supported by the graph but off until a measurement shows a gain.

### Visibility buffer

The raster pass writes only 32 bits per pixel plus depth: 25 bits of visible-cluster index and 7 bits of triangle index. A compute pass fetches the triangle, computes barycentrics and analytic texture gradients, evaluates the material and writes albedo, specular albedo, normal, roughness, emissive and motion vectors. This keeps shading cost independent of geometric density, and the G-buffer it writes is also the guide set DLSS Ray Reconstruction requires. Meshes that deform (none planned) and transparents are outside this path.

### Depth and precision

- Depth is `D32_FLOAT`, reversed (near = 1, far = 0), near plane 0.1 m, far plane at infinity.
- A float's relative step near zero is about 1.2e-7 or finer. Depth resolution is therefore roughly distance × 1.2e-7: 1.2 mm at 10 km, 12 cm at 1,000 km, 1.2 m at 10,000 km. One buffer is enough; there is no near/far split.
- Stars and other bodies beyond the planet draw in the sky pass wherever depth is 0.

### Camera-relative rendering

The CPU subtracts the camera's 64-bit position from each object's 64-bit position and uploads a 3×4 float matrix. The GPU never sees world coordinates. For motion vectors each instance also stores last frame's matrix relative to last frame's camera, plus one global camera displacement. Large static meshes (hull sections, terrain tiles) keep local float vertices around their own origin. Effects that persist, such as trails, store positions relative to a 64-bit anchor.

### One world, one light setup

Planets and ships share the camera, depth buffer and light list. The frame constants carry: sun direction, angular radius and irradiance; the planet's centre and radius relative to the camera; and, inside an atmosphere, the transmittance table from [atmosphere rendering](../../03-world/planets/atmosphere-rendering.md). Every surface, ship or ground, multiplies sunlight by the same transmittance and the same analytic planet-eclipse test. Terrain writes the same G-buffer as ships, then atmosphere and clouds are composited over everything by depth.

### Frame pass list

| # | Pass | Notes |
| --- | --- | --- |
| 0 | Snapshot interpolation and instance upload (CPU, then copy) | Only changed records are uploaded |
| 1 | Acceleration structure builds, TLAS rebuild | See [cluster detail](geometry/cluster-lod.md) |
| 2 | Particle simulation, atmosphere tables | Compute |
| 3 | Instance and cluster cull against last frame's depth pyramid | [Cluster detail](geometry/cluster-lod.md) |
| 4 | Visibility raster, first pass | Mesh shaders |
| 5 | Depth pyramid, second cull | Catches newly visible clusters |
| 6 | Visibility raster, second pass; final pyramid | |
| 7 | Material resolve, decals, motion vectors | [Materials](materials.md) |
| 8 | Light grid build | For transparents and low settings |
| 9 | Sun shadow rays | [Sun and shadows](lighting/sun-and-shadows.md) |
| 10 | Local light sampling (ReSTIR DI) | [Many lights](lighting/many-lights.md) |
| 11 | Bounce and reflection rays | Includes sky and hull bounce |
| 12 | Shading composite, sky | |
| 13 | Atmosphere and clouds | Planet documents |
| 14 | Transparency layer: smoke, fire, shields | Separate premultiplied target |
| 15 | DLSS Ray Reconstruction | Denoise and upscale |
| 16 | Additive effects at output resolution | Bolts, beams, tracers, plume cores |
| 17 | Motion blur | |
| 18 | Exposure and bloom | |
| 19 | Tonemap | |
| 20 | HUD and UI, present | |

### GPU-driven rules

The CPU records a fixed number of indirect dispatches per pass, whatever the object count. Instance visibility, detail selection and draw arguments are all produced on the GPU. Counts are read back a few frames late for statistics only, never to drive the current frame.

### Crash diagnosis an agent can read

1. **DirectX dump files** (`.dxdmp`), retail since Agility SDK 1.620, are captured when GPU work stops progressing. NVIDIA supports Turing and newer on R620+ drivers. They can be read through the PIX API, command-line tools and a PIX MCP server, so Claude can open one directly. The engine attaches a blob (up to 2 MB) with the pass list, shader hashes and frame settings.
2. **Breadcrumbs and page fault reporting (DRED)** stay on in development builds.
3. On device removal the engine writes `runs/crash/gpu_<date>_<time>.json`: removed reason, last completed marker, first incomplete pass, faulting resource name, active options, dump file path. Every resource has a readable debug name.
4. A debug launch flag enables the D3D12 debug layer, GPU-based validation and NVRHI's validation layer. Messages go to the engine log and are counted in `/render/stats/frame`. The flag is `--checks`. The D3D12 layer needs the Windows optional feature "Graphics Tools", even though its file ships beside the game; [Microsoft requires this on purpose](https://github.com/microsoft/DirectX-Specs/blob/master/d3d/D3D12Redistributable.md). Without it the log says so and only NVRHI's checks run.
5. The device can vanish in the middle of a frame, and NVRHI then reads a null pointer. Drawing runs inside a guard that treats such a fault as a lost device, but only if the device really is gone. `--fail-gpu-after <seconds>` removes it on purpose, to test all this.

Nsight Aftermath is the fallback if dump files prove too thin. Do not assume it can run together with DRED; check first.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `near_m` | 0.1 | 0.05 to 1 | tuned |
| `frames_in_flight` | 2 | 1 to 3 | estimate |
| `vertical_fov_deg` | 60 | 30 to 90 | tuned |
| `max_instances` | 262,144 | 65k to 1M | estimate |
| `max_visible_clusters` | 2,097,152 | up to 2^25 | estimate |

## Data

```cpp
struct FrameConstants {
    float4x4 view_proj, prev_view_proj, inv_view_proj;  // camera-relative
    float3 camera_delta_m;  float near_m;
    float3 sun_dir;         float sun_angular_radius_rad;
    float3 sun_irradiance;  uint32_t frame_index;
    float3 planet_centre_m; float planet_radius_m;       // camera-relative
    float2 jitter_px;       uint2 render_size;
};
```

## Commands

None. Quality commands are in [performance](performance.md); screenshots and debug views are in [observation](../ai-access/observation.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/device` | Adapter, driver, API, supported features |
| `/render/graph` | Pass list, reads and writes, skipped passes |
| `/render/shaders` | Loaded shaders with file, size and hash |
| `/render/stats/frame` | Frame and CPU time percentiles, picture size, validation errors |
| `/render/crash/last` | Contents of the latest GPU crash JSON |
| `render.device_lost` | Reason, crash file path, tick |
| `render.shader_failed` | File, line, compiler message; the previous shader stays in use |

## Performance

CPU render thread and jobs: at most 3 ms in R4 (estimate), with no per-object draw calls. GPU time per pass and memory are in [performance](performance.md). NVRHI's upload and scratch pools never shrink, so bulk loading uses its own command list that is released afterwards.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Vulkan builds | Build both backends | Zero compile or link errors |
| Depth precision | Two quads 5 cm apart at 100 km, moving camera | No pixel changes winner over 600 frames |
| Camera-relative | Scene rendered at origin and at 1 AU offset | Mean image difference under 0.5 / 255 |
| Shader hot reload | Break a shader, then fix it | Event fires; frames keep rendering; fix applies without restart |
| Crash report | Remove the device on purpose, 48 times at different moments | The game survives every time; JSON lists passes and shaders |
| Validation clean | R4 with debug layer, 600 frames | Zero errors |

## Build steps

1. [x] M0: Window, device, swapchain, NVRHI validation, Slang compile and hot reload, screenshot readback.
2. [x] M0: Render graph with markers, timers and the crash JSON.
3. [x] M1: Simple forward drawing, thrown away in M2: box hulls, a starfield, a distance grid and one directional light, so there is something to fly.
4. [~] M2: Bindless heap, instance buffer, camera-relative transforms, reversed-Z. No bindless heap yet.
5. M2: Visibility buffer, two-pass cull, material resolve.
6. [~] M2: TLAS build, ray pass plumbing, Streamline integration. Streamline is downloaded, not connected.
7. M5: Cluster DAG selection (see cluster detail).
8. M8: Planet constants, atmosphere composite, terrain into the G-buffer.

## Open questions

- Dump files: checked in M0. This Windows supports them, but driver 32.0.16.1088 reports tier 0, so none are written. `/render/device` shows it; look again after driver updates.
- Test coverage of NVRHI mesh shader and ray tracing paths on Vulkan is unknown.

## Sources

- Direct3D 12 or Vulkan: [NVIDIA Streamline frame generation guide](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_G.md) (vertical sync with frame generation is Direct3D 12 only) and [NVRHI](https://github.com/NVIDIA-RTX/NVRHI) (mesh shaders and ray tracing on both).
- [NVRHI README](https://github.com/NVIDIA-RTX/NVRHI) and [programming guide](https://github.com/NVIDIA-RTX/NVRHI/blob/main/doc/ProgrammingGuide.md)
- [Slang README](https://github.com/shader-slang/slang)
- [DirectX Dump Files release post](https://devblogs.microsoft.com/directx/directx-dump-files-are-now-released/)
- Reversed-Z precision and visibility buffers: from memory; the precision figures are derived above.
