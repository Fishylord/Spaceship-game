---
title: Cluster detail levels
area: 01-engine/rendering/geometry
milestones: [M2, M5, M10]
depends_on: [01-engine/rendering/renderer-architecture.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

Hulls are cut into sections of 50 to 100 m, split into clusters of up to 128 triangles, and drawn with mesh shaders after two-pass occlusion culling. From M5 a continuous detail graph built with meshoptimizer's `demo/clusterlod.h` picks triangle density per cluster group. Ray tracing uses ordinary acceleration structures of a coarser mesh.

## Design

### Difficulty, stated plainly

The cluster graph is the hardest graphics work in the project. The library builds the data; the GPU traversal, memory management and crack-free selection are ours. So it arrives in stages.

| Stage | Contents |
| --- | --- |
| M2 | Meshlets; 4 fixed detail levels per section made with `meshopt_simplify` and locked section borders; two-pass occlusion culling; one BLAS per section per level. Everything resident |
| M5 | Cluster detail graph, GPU hierarchy traversal, 3 ray tracing levels. Still fully resident |
| M10 | Streaming, only if measured memory needs it; cluster acceleration structures, only if traced shadows need finer geometry |

### Sections

An asset is split at build time into sections 50 to 100 m across. A section is the unit of instance culling, damage masks and ray tracing. It is smaller than a simulation [zone](../../../02-simulation/defence-damage/ship-structure.md#relation-to-drawing) and never crosses a zone border, so a torn-off zone is a whole number of sections. A 1,600 m warship has about 2.0 million m² of surface (estimate), so at 75 × 75 m it has about 360 sections. Small repeated detail ("greeble") is not merged into the hull; it is instanced from a kit (see [instancing](instancing-and-turrets.md)).

### Building the graph (offline, cached)

1. Split the mesh into clusters (`meshopt_buildMeshlets` family).
2. Gather neighbouring clusters into groups, simplify each group to about half with its outer border locked, and cluster the result again.
3. Repeat with new group borders, so no edge stays locked for ever.
4. Store per group a bounding sphere and an error in metres. Build the spatial hierarchy with `clodBuildHierarchy`.

Output is a binary cache keyed by a hash of the recipe. Positions are quantised on one grid per asset so neighbouring clusters cannot crack.

### Choosing detail

The error of a group, projected to pixels:

```text
error_px = error_m / max(distance(camera, centre) - radius, near_m) * (proj_11 * 0.5 * render_height_px)
```

With a 60° vertical field of view and 960 render lines the factor is 831, so a 1 pixel limit allows 1.2 cm of error at 10 m, 12 cm at 100 m and 1.2 m at 1 km. A cluster is drawn when the simplified version of its own group is over the limit, and the group it was made from is within it (or it is original geometry). Every cluster can test this alone, which is why it runs in parallel on the GPU.

Camera position affects only drawing, never simulation (D-014).

### Culling, two passes

1. Test instances, then hierarchy nodes, then clusters: frustum, normal cone, and occlusion against last frame's depth pyramid using last frame's transforms.
2. Draw the survivors. Build a new pyramid.
3. Retest what was rejected for occlusion against the new pyramid; draw what is now visible.

A camera cut skips step 1's occlusion test for one frame. Mesh shaders do per-triangle back-face and tiny-triangle rejection. There is no software rasteriser; add one only if captures show sub-pixel triangles dominating.

### Streaming

Not at first. The memory estimate below fits the pool, because ships of one class share geometry. If it stops fitting, groups become the streaming unit: the coarsest levels stay resident, traversal requests missing groups, the CPU loads them through DirectStorage or plain async reads, and an unused-for-N-frames rule evicts them. A missing group always falls back to its resident parent, so there are no holes.

### Memory estimate, one 1,600 m hull

Assume 12 million unique triangles at full detail after kit instancing (estimate). The graph roughly doubles this (1 + 1/2 + 1/4 …). Per triangle: about one vertex of 16 bytes (position 8, normal and tangent 4, UV 4), 3 index bytes and 0.5 bytes of cluster data, so 19.5 bytes.

```text
12e6 × 2 × 19.5 B = 468 MB hull
 2e6 × 2 × 19.5 B =  78 MB greeble kit
```

A 5 km cruiser at 30 million unique triangles is about 1,170 MB. Two warship classes plus small craft fit a 2.5 GB pool. Hard-edged panels split vertices, so measure early: 1.5 vertices per triangle would add 40%.

### Ray tracing view of the same geometry

| Option | Verdict |
| --- | --- |
| One BLAS per section per level, built at load, compacted | **Chosen.** Simple, fast to trace, works through NVRHI today |
| Cluster acceleration structures (CLAS) matching the raster cut | Deferred. DXR clustered geometry is preview only (Agility SDK 1.722, shader model 6.10); NVAPI offers it now and NVRHI wraps that. meshoptimizer's notes say static geometry can trace slower this way |

Three traced levels per section, chosen by distance: about 100%, 25% and 6% of a 1.5 million triangle proxy (estimate). Because traced and drawn surfaces differ:

- Start rays offset along the normal by the proxy level's recorded error.
- Keep the near level's error at or under 0.25 m.
- Recover smaller shadows with short screen-space contact shadows.

Changing a section's level only changes a TLAS entry. Sun shadow leaks or acne at level switches are the failure to watch for.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `cluster_max_triangles` / vertices | 128 / 128 | 64/126 to 128/128 | meshoptimizer suggests 64/126 for NVIDIA raster; measure both |
| `group_clusters` | 16 | 8 to 32 | library default |
| `lod_error_px` | 1.0 | 0.5 to 4 | tuned |
| `section_size_m` | 75 | 50 to 100 | estimate |
| `rt_proxy_error_m` | 0.25 | 0.05 to 1 | estimate |

## Data

```cpp
struct GpuCluster { float4 sphere; float4 cone; uint32_t vertex_offset, index_offset;
                    uint16_t vertex_count, triangle_count; uint32_t refined_group; };
struct GpuGroup   { float4 sphere; float error_m; uint32_t first_cluster, cluster_count, depth; };
```

```json
{ "section": "hull_dorsal_012", "mesh": "isd_hull/012.bin", "rt_levels": 3,
  "bounds_radius_m": 54.0, "material_set": "imperial_hull" }
```

## Commands

None.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/stats/geometry` | Visible instances, clusters, triangles, culled counts, pool use |
| `/asset/meshes/{id}` | Sections, triangles per level, errors, bytes |
| `asset.cluster_build_finished` | Asset, time taken, warnings (stuck clusters, cracks) |

## Performance

R4 goal at DLSS Quality: culling and pyramid 0.6 ms, raster 1.0 ms, with 2 to 5 million rasterised triangles (estimate). Geometry pool 2.5 GB, acceleration structures 1.2 GB ([performance](../performance.md)).

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| No cracks | Hull against a magenta background, 200 camera positions | Zero magenta pixels inside the reference silhouette |
| Detail error | Each position at 1 px and at 0 px limit | Mean difference under 1.5 / 255 |
| Occlusion correct | Fast camera orbit; compare with culling off | No pixel differs by ID |
| Budget | R3 fly-by | Culling plus raster under 3 ms at the 99th percentile |
| Memory | Load R4 assets | Geometry pool under 2.5 GB |
| Traced match | Sun shadows with proxy and with full detail | Differing pixels under 1% |

## Build steps

1. M2: Section splitter, meshlet build, mesh shader draw.
2. M2: Depth pyramid and two-pass culling.
3. M2: Four fixed levels per section; BLAS per level.
4. M2: One section through `clodBuild` as a spike, to measure build time, bytes per triangle and stuck clusters.
5. M5: Offline graph builder and cache for all assets.
6. M5: GPU hierarchy traversal and cluster selection.
7. M10: Streaming and cluster acceleration structures, each only if a measurement calls for it.

## Open questions

- How well do hard-surface panels simplify? Flat plates with split normals can leave clusters stuck. Fallback is the library's permissive simplification, or authored coarse levels.

## Sources

- [meshoptimizer README](https://github.com/zeux/meshoptimizer) and [clusterlod.h](https://github.com/zeux/meshoptimizer/blob/master/demo/clusterlod.h)
- [vk_lod_clusters](https://github.com/nvpro-samples/vk_lod_clusters) and [RTX Mega Geometry](https://github.com/NVIDIA-RTX/RTXMG)
- [DXR clustered geometry preview](https://devblogs.microsoft.com/directx/clas-ptlas-preview/)
- Two-pass occlusion culling: from memory (described in Epic's Nanite talk, not reopened).
