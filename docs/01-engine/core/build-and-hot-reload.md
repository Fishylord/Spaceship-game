---
title: Build and hot reload
area: 01-engine/core
milestones: [M0, M2, M4]
depends_on: [00-foundation/decisions.md, 01-engine/core/determinism-and-replay.md]
status: draft
---

# Build and hot reload

## Summary

CMake and Ninja drive MSVC, and libraries come from vcpkg in manifest mode with a pinned baseline. Shaders, data, UI and scripts reload in the running game. C++ changes are handled by rebuilding, restarting and restoring the battle from a snapshot.

## Design

### This PC, checked on 2026-12-22

| Tool | State |
| --- | --- |
| MSVC 14.44.35207 | Present in `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` |
| CMake 3.31.6, Ninja 1.12.1 | Present inside Build Tools, not on the normal PATH. `vcvars64.bat` adds them |
| Windows SDK 10.0.26100.0, `dxc` 1.8 | Present, on the PATH after `vcvars64.bat` |
| git 2.52, Python 3.14.3, Node 24 | Present |
| vcpkg | A copy ships with Build Tools; we use our own clone for a fixed version |
| Slang, newer dxc | Missing; come from vcpkg |
| Blender | Missing; `winget install BlenderFoundation.Blender`, needed from [asset pipeline](../../05-content/asset-pipeline/blender-recipes.md) work onwards |

The Visual Studio Community 2022 install on this PC has no C++ tools, so only Build Tools is used.

### Bootstrap

`tools/bootstrap.ps1`, run once, does the equivalent of:

```powershell
git init                                   # in the project folder, if not already a repository
git clone https://github.com/microsoft/vcpkg C:\dev\vcpkg
git -C C:\dev\vcpkg checkout 0cd8f102740ded67d1f23db399054666f3b95c90   # master, 2026-12-22
C:\dev\vcpkg\bootstrap-vcpkg.bat -disableMetrics
```

`tools/dev.ps1` enters the build environment for every build. It keeps the answer of `vcvars64.bat` in `C:\b\ssg\env.txt`, since asking takes seconds. In short:

```powershell
cmd /c '"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" && set' |
  ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] } }
$env:VCPKG_ROOT = 'C:\dev\vcpkg'            # must come after vcvars, which sets its own
cmake --preset dev
cmake --build --preset dev
```

`tools/check.ps1` builds and runs every test, then prints one JSON summary. It takes about 25 s.

Build output goes to `C:\b\ssg`, outside the project, because the project path contains a space and some library build scripts fail on spaces.

### Dependencies

One choice: **vcpkg manifest mode** (`vcpkg.json` with `builtin-baseline`), our own triplet `x64-ssg` (`tools/vcpkg-triplets`): static libraries and one static runtime, optimised builds only, with Slang, the DXIL compiler and the Direct3D 12 runtime as separate DLLs because they cannot be linked in. Built libraries are kept in `C:\dev\vcpkg-cache`, so a clean build does not recompile them. The first build of all 29 packages took 6.5 minutes. CMake FetchContent would recompile them in every new build tree.

The pin is a commit on master, not the latest tagged release (2026.10.16), which is older than some versions wanted. Ports checked as present, with versions on the check date: `entt` 4.0.0, `joltphysics` 5.7.0 (needs an overlay, below), `nvrhi` 2026-02-26, `luau` 0.750, `shader-slang` 2026.24.2, `directx-dxc`, `directx12-agility` 1.621.0, `imgui` 1.93.1, `implot`, `rmlui` 6.3, `enkits` 1.12, `nlohmann-json`, `xxhash`, `zstd`, `meshoptimizer`, `libpng`, `doctest`. Tracy joins in M4, since it opens a network port that Windows asks about. NVIDIA DLSS and Streamline are fetched by the bootstrap script; the [renderer](../rendering/renderer-architecture.md) owns their versions. Shader language choice also belongs there.

Jolt must be built with `DOUBLE_PRECISION` ([D-004](../../00-foundation/decisions.md)). The vcpkg port has no option for it, so a copy of the port that adds `-DDOUBLE_PRECISION=ON` and the matching `JPH_DOUBLE_PRECISION` define lives in `tools/vcpkg-overlays/joltphysics`. A unit test checks that body positions are 64-bit.

### Presets

| Preset | Settings | Use |
| --- | --- | --- |
| `dev` | `/O2`, asserts on, symbols, incremental link | Everyday work and tests |
| `debug` | `/Od`, asserts, sanitiser option | Hunting one bug |
| `release` | `/O2`, link-time optimisation, asserts off | Benchmarks and play |

All presets use the same floating-point flags ([determinism](determinism-and-replay.md)). In M0 all three give the same hashes. That may end once real physics arrives, so it is checked but not promised. Each build writes `compile_commands.json`.

Build-time targets: one `.cpp` changed, linked, under 15 s; full build of our code under 5 min; first library build once, about 30 min (estimate). Kept by: a precompiled header for EnTT, Jolt and the standard library; registration and templates in `.cpp` files; `base`, `sim`, `access`, `engine`, `game` as separate static libraries.

### Hot reload

A file watcher in `base` (Windows change notifications) batches changes for 100 ms.

| What | On change | Failure behaviour | Target |
| --- | --- | --- | --- |
| Shaders | Compile in a background job, swap pipelines at a frame boundary | Keep the old pipeline, show the error on screen and as an event | under 2 s |
| Data files | Parse and validate, apply at a tick boundary as a logged edit | Keep old values, report file, line and field | under 1 s |
| Luau scripts | Compile, reload, keep the script `state` table | Keep the old version | under 0.5 s |
| UI layouts | Reload the RmlUi documents | Keep the old ones | under 0.5 s |
| Generated meshes and textures | Re-run the recipe, stream in | Keep the old asset | depends on the recipe |

Data and script reloads change the sim, so they are written into the replay log with the new file content.

### C++ changes: restart and restore

One choice: **no code patching**. `game_process restart` builds while the old game keeps running, then saves a snapshot, ends the old game, starts the new one and loads the snapshot, camera and time scale. If the build fails, the old game is still there. Windows does not let the linker overwrite a running program, but does let it be renamed, which is what the bridge does first. Reflection matches fields by name, so layout changes load. Target under 30 s in total; 3 s in M0.

DLL swapping was rejected: stale function pointers and changed layouts cause crashes that look like game bugs. A commercial live patcher could be added later without changing this.

Note that a restored battle continues under new code, so it is for looking, not for comparing hashes.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| File change batching | 100 ms | 30 to 500 | tuned |
| Parallel compile jobs | Ninja's default | 8 to 18 | 8 cores, 16 threads |

## Data

```json
{ "name": "spaceship", "version-string": "0.1",
  "builtin-baseline": "0cd8f102740ded67d1f23db399054666f3b95c90",
  "dependencies": ["entt", "joltphysics", "nvrhi", "luau", "enkits", "nlohmann-json", "xxhash", "zstd"] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `asset.reload` | `path` or `all` | Rebuild and swap the named asset or shader |
| `asset.list` | `filter` | Loaded assets with size and source file |
| `data.reload` | `path` or `all` | Re-read data files and apply at the next tick |
| `data.validate` | `path` or `all` | Check files against schemas without applying |

C++ rebuild and restart is the bridge tool `game_process` in the [MCP server](../ai-access/mcp-server.md), since a game cannot restart itself reliably.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/engine/build` | Build id, preset, compiler, library versions |
| `asset.reloaded` | Path, time taken |
| `asset.load_failed` | Path, line, compiler or validator message |
| `data.reloaded` | Paths, changed entities |

## Performance

Watching and reloading must not add more than 1 ms to any frame in R3; compiles run at low job priority.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Fresh bootstrap | Empty build folder | `dev` builds with no manual step |
| Incremental time | Touch one sim `.cpp` | Linked in under 15 s |
| Bad data file | Save a broken ship file | Game keeps running, error names file and line |
| Shader reload | Change a colour in a shader | Golden-region colour changes within 2 s |
| Restart and restore | R2 mid-fight | Back at the same tick and entity count in under 30 s |

## Build steps

1. [x] M0: `bootstrap.ps1`, `dev.ps1`, presets, `vcpkg.json`, empty app and headless targets.
2. [x] M0: File watcher, data reload, snapshot-on-exit and restore.
3. [x] M2: Shader reload with error overlay.
4. M4: Ship-file reload that rebuilds a live ship; validate command.

## Sources

- Local tool check on this PC, 2026-12-22
- [vcpkg ports](https://github.com/microsoft/vcpkg/tree/master/ports) and [releases](https://github.com/microsoft/vcpkg/releases)
- Problems with spaces in build paths: from memory
