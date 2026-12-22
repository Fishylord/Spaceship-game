---
title: Instancing and turrets
area: 01-engine/rendering/geometry
milestones: [M2, M4, M5]
depends_on: [01-engine/rendering/renderer-architecture.md, 02-simulation/weapons/turrets/aiming-and-arcs.md]
status: draft
---

## Summary

Every drawn object is a record in one GPU instance buffer pointing at a shared mesh and material. A turret is a small chain of such instances whose angles come from the simulation snapshot. Damage changes per-instance fields or swaps the mesh, never the shared data.

## Design

### Instance buffer

The buffer is persistent. Each frame a list of changed slots is scattered into it by one compute pass. Slots are stable for an object's life, so ray tracing instance ids, decals and motion history can refer to them. Static parts of a moving ship still move relative to the camera, so their matrices are rewritten on the CPU from the ship transform: `part_world = ship_transform × part_local`, then subtract the camera position.

### Turret hierarchy

```text
ship → barbette (fixed) → turret (yaw) → cradle (pitch) → barrel[i] (recoil along its axis)
```

- Yaw and pitch come from the two latest snapshots and are interpolated by shortest angle.
- Recoil is cosmetic: `offset = recoil_m * pulse(time_since_shot / recover_s)`, started by the `weapon.fired` event, so barrels in a salvo move independently.
- Hatches, missile cells and sensor dishes use the same scheme with a named joint and one value.
- Muzzle positions used for effects come from the simulation's projectile spawn point, so art and physics cannot drift apart. A content check compares them.

Previous-frame matrices give exact motion vectors for rotating turrets and recoiling barrels.

### Counts

R4 has about 530 turrets. At 5 moving parts each that is about 2,650 instances. Hull sections add about 2,000, fighters (100 × 20 parts) 2,000, and greeble kit pieces about 100,000. The budget of 262,144 slots leaves room for debris and rocks. Transform work for 2,650 parts is under 0.2 ms on a few cores (estimate), so it stays on the CPU.

### Damage states per instance

| State | Shown as |
| --- | --- |
| Intact | Base mesh |
| Damaged | Base mesh with scorch and sparks; emissive flicker |
| Disabled | Lights off, turret holds its last angle (from sim) |
| Destroyed | Swap to a wreck mesh, burn-out glow that cools |
| Gone | Instance freed; debris spawned by [explosions and debris](../effects/explosions-and-debris.md) |

The simulation decides the state; the renderer maps `ComponentHealth` and events to it. Scorch and heat are per-instance values, so identical turrets look different after a fight.

### Ray tracing

Each shared part mesh has one BLAS. Each instance is a TLAS entry. Parts under 1 m are left out of the TLAS and rely on screen-space contact shadows. Greeble enters the TLAS only within `greeble_rt_m` of the camera. The TLAS is rebuilt every frame because camera-relative transforms all change; partitioned TLAS is a later option.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `recoil_recover_s` | 0.35 | 0.05 to 2 | tuned |
| `greeble_rt_m` | 600 | 100 to 2,000 | estimate |
| `rt_min_part_size_m` | 1.0 | 0.2 to 5 | estimate |
| `max_instances` | 262,144 | 65k to 1M | estimate |

## Data

```cpp
struct GpuInstance {                  // 128 bytes
    float3x4 world, prev_world;       // camera-relative, 96 B
    uint32_t mesh, material_set, flags, entity_id;
    float    scorch_frac, heat_k, emissive_scale;
    uint32_t damage_mask;             // texture slot, 0 = none
};
```

```json
{ "mount": "dorsal_07", "parts": [
  { "mesh": "turbo_base" },
  { "mesh": "turbo_head", "joint": "yaw" },
  { "mesh": "turbo_cradle", "joint": "pitch" },
  { "mesh": "turbo_barrel", "joint": "recoil", "count": 2, "recoil_m": 1.2 } ],
  "wreck": "turbo_wreck" }
```

## Commands

None. Turret control commands belong to the weapons documents.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/instances?entity={id}` | Slots, meshes, visibility and damage state for an entity |
| `weapon.fired` (consumed) | Mount, barrel index, tick |
| `damage.component_destroyed` (consumed) | Mount id, tick |

## Performance

R4: instance upload 262,144 × 128 B = 34 MB of GPU buffer; typical changed data under 1 MB a frame (estimate). CPU transforms under 0.2 ms. TLAS rebuild is inside the 0.7 ms scene update line.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Angle match | Command a turret to set angles | Rendered muzzle within 0.05 m of the sim muzzle |
| Motion vectors | Rotating turret, static camera | Reprojected previous frame differs under 2 / 255 on the turret |
| Damage isolation | Destroy one of 135 identical turrets | Only that turret's pixels change |
| Scale | 530 turrets all tracking | CPU transform job under 0.5 ms |
| Slot reuse | Destroy and spawn 1,000 objects | No one-frame ghosts in ID view |

## Build steps

1. [x] M2: Instance buffer, scatter upload, 135 turrets with scripted rotation.
2. M4: Joint data in ship files; yaw, pitch, recoil from snapshots and events.
3. M4: Damage states, wreck swap, per-instance scorch and heat.
4. M5: Greeble kit instancing and TLAS filtering.

## Sources

- [NVRHI programming guide](https://github.com/NVIDIA-RTX/NVRHI/blob/main/doc/ProgrammingGuide.md)
- Instance layout and counts: derived from [baselines](../../../00-foundation/baselines.md).
