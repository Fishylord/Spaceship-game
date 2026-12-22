---
title: Rigid body and inertia
area: 02-simulation/flight
milestones: [M1, M4, M5, M7]
depends_on: [00-foundation/conventions.md, 00-foundation/baselines.md]
status: draft
---

## Summary

Each ship is one Jolt rigid body whose mass, centre of mass and inertia tensor are summed from hull [zones](../defence-damage/ship-structure.md), components, fuel and ammunition, and recomputed when any of them change. Jolt handles collision and translation. We integrate rotation ourselves with an implicit midpoint rule, because it holds energy far better than Jolt's explicit gyroscopic option.

## Design

### Mass model

Every part is a solid with mass `m_i`, centre `r_i` in the ship frame and its own inertia `I_i`: hull zones (convex solids), components (boxes), fuel tanks and magazines (boxes whose mass changes). Crew mass is ignored.

Keep three running sums about the ship origin. All three are additive, so a change costs O(1):

```text
M = Σ m_i
S = Σ m_i r_i
J = Σ ( I_i + m_i (|r_i|² E − r_i r_iᵀ) )          E = identity

c = S / M                                          centre of mass
I = J − M (|c|² E − c cᵀ)                          inertia about c
```

The asset build computes `I_i` for hull zones by splitting each convex solid into tetrahedra. Hull mass is shared by volume, unless the ship file gives a zone its own `mass_frac`. The full 3×3 tensor is kept, since a damaged ship is not symmetric.

Recompute when a part is added or removed, or when fuel and ammunition have moved total mass by 0.1% since the last update.

### Losing parts

- **Fuel or ammunition used:** mass and inertia shrink. Velocity and angular velocity of the centre of mass are unchanged to first order.
- **Part destroyed in place:** its mass stays. Wrecked metal still weighs.
- **Part torn off:** it leaves. With the old velocity `v` and rate `w`, each resulting body gets `v_k = v + w × (c_k − c)` and `w_k = w`. This conserves linear and angular momentum exactly. Separation impulses are added afterwards. See [hull break-up](../defence-damage/hull-breakup.md).

The ship's data origin stays fixed. The Jolt shape is wrapped in an `OffsetCenterOfMassShape` so that moving `c` does not move the geometry.

### Rotation

Torque-free rotation of an asymmetric body obeys Euler's equations in the body frame:

```text
I dω/dt = τ − ω × (I ω)
```

The `ω × Iω` term makes a damaged ship tumble and makes spin about the middle axis flip. Each tick, per ship:

```text
ω0 = body-frame angular velocity
repeat 4 times:  m  = (ω0 + ω1) / 2
                 ω1 = ω0 + dt · I⁻¹ (τ − m × (I m))
give Jolt the world-space m as angular velocity
after the step:  ω = ω_jolt + world(ω1 − m)        keeps any collision impulse
```

A throwaway check at 60 Hz, X-wing inertia, 1.92 rad/s (110°/s) for 60 s on mixed axes: worst energy error 2e-9 and angular momentum drift 0.005%. Jolt's scheme (`mApplyGyroscopicForce`: explicit Euler with the momentum length restored) gave 7.9% energy error and 1.1% drift in the same worst case. So that option stays off.

At 110°/s a ship turns 1.8° per tick, which needs no substeps.

### Translation

`sim` owns position and velocity in 64-bit ([D-020](../../00-foundation/decisions.md)) and integrates them with [velocity Verlet](../../03-world/space/gravity-and-orbits.md#integration). Jolt only resolves contacts, and only for ships that are close enough to touch this tick.

**Jolt keeps nothing between ticks.** Our own 64-bit broad phase sweeps a sphere round each ship and joins ships that could meet into small groups. Each group gets a fresh Jolt world, placed at its heaviest ship and moving with it. So a saved game holds no Jolt state, it works the same at 1 AU as at the origin, and a fighter beside a moving Star Destroyer is solved in the big ship's own frame. Groups run in parallel on the job system. Each tick, per body in a group:

```text
x1, v1 = verlet(x, v, forces)                  64-bit
anchor        = the heaviest ship of the group, moving with it
Jolt pose     = (x  - anchor), rotation
Jolt velocity = (x1 - x) / dt - anchor velocity     32-bit, so Jolt sweeps the same path
step Jolt
no contact:   x = x1, v = v1                   Jolt's own result is ignored
contact:      dv = v_jolt_after - v_jolt_before
              v = v1 + dv,  x = anchor + x_jolt
```

A ship moving faster than 50 km/s in its region is taken out of Jolt until it slows. At that speed only the sim's own swept tests against planets and large rocks apply.

### Jolt settings

| Setting | Value | Why |
| --- | --- | --- |
| Build | `JPH_DOUBLE_PRECISION`, deterministic use | D-004 |
| `mOverrideMassProperties` | `MassAndInertiaProvided` | Our mass model |
| `mLinearDamping`, `mAngularDamping` | 0 | Default 0.05 would drag ships in vacuum |
| `mMaxLinearVelocity` | 100,000 m/s | Default 500 m/s is below fighter assist-off speeds |
| `mGravityFactor` | 0 | Gravity comes through our interface |
| `mAllowSleeping` | false | Ships are always live |
| `mMotionQuality` | `LinearCast` for bodies under 100 m, else `Discrete` | An X-wing at 420 m/s covers 7 m per tick |
| Collision steps | 1 | |
| Warm start, contact cache | off | They would be state carried between ticks |

- **Local origin.** Jolt's broad phase uses 32-bit floats. At 1 AU one float step is 16 km, so Jolt cannot work in star-system coordinates. The per-group worlds above avoid this. For planets, each [physics region](../../03-world/space/scale-and-frames.md#physics-regions) is its own Jolt system with a 64-bit anchor, and the sim converts on the way in and out. Near a planet the anchor is the planet's centre, where broad-phase boxes are coarse to about 0.5 m: a few extra tests, no lost accuracy. In open space, keep bodies within 1,000 km of the anchor (step about 0.06 m). Changing region depends only on ship state, never the camera.
- **Size.** Jolt advises dynamic bodies of 0.1 to 10 m and speeds under 500 m/s. Ships of 150 m to 5 km are outside that. M1 and M5 carry explicit tests, and the fallback for capitals is our own contact handling.
- **Accumulation.** Forces from all sources are summed by us in 64-bit, in a fixed order, and used by our own integrator. Jolt is never given forces.
- **Listeners** are called from several threads. Sort contacts by body and sub-shape id before using them.
- **Body count** is no limit here: ids allow about 8 million. Projectiles are not Jolt bodies.

### Collision shapes

The shape is the same [solid shape](../../05-content/asset-pipeline/blender-recipes.md#one-solid-shape) that shots hit: its convex bodies and the turret houses in a `StaticCompoundShape`. Mesh shapes are not used on ships: Jolt cannot collide two meshes and cannot compute their mass. A break rebuilds the compound on a job. Pieces smaller than 2.5 m, or 4.5% of the ship's length, are joined into clusters first, which leaves 37 bodies for a TIE and 60 for an X-wing: 24 X-wings jammed together with a corvette then take 1.3 ms a tick.

### Fighter against capital ship

Jolt solves it normally with continuous collision. The mass ratio (10 t against 40 million t) means the fighter bounces or breaks and the capital barely moves. We emit `collision.impact` with the reduced mass and normal speed:

```text
E = ½ · (m1 m2 / (m1 + m2)) · v_n²        X-wing at 400 m/s on a capital: 800 MJ
```

[Component damage](../defence-damage/component-damage.md) converts energy to damage.

### Ramming

A rigid solver would stop two capitals dead in one tick. For pairs where both exceed 100 m, the contact listener sets `ContactSettings::mIsSensor` and we apply a crush model instead:

```text
F = σ_crush · A_contact          along the contact normal, at the contact centre
crushed volume per tick = F · d_closing / σ_crush      removed from the zones touched
```

With `σ_crush` = 100 MPa (estimate) and 100 m × 100 m of contact, `F` = 1 TN. Each Star Destroyer then loses 25 m/s², so a 240 m/s head-on meeting stops in about 5 s and 580 m of closing distance. Both bows are wrecked.

### Scale

Star Destroyer as a wedge (nose, two stern corners, top of stern), 40 million t:

| Quantity | Value |
| --- | --- |
| Inertia: pitch, yaw, roll | 4.2e15, 4.8e15, 1.3e15 kg m² |
| Angular momentum at 1.5°/s pitch | 1.09e14 kg m²/s |
| Rotational energy at that rate | 1.4 TJ |
| Linear momentum at 120 m/s | 4.8e12 kg m/s |
| Torque to reach the rate in 12 s | 9.1e12 Nm |

A solid box of the same size gives 9.2e15 in pitch, 2.2 times too high, so real zone shapes matter. For comparison, an X-wing has about 1.5e5 kg m² in pitch.

### Force gathering

```cpp
struct ForceSink {
  void force_at(Vec3 force_n, Vec3 point_ship_m);  // adds force and its torque
  void torque(Vec3 torque_nm);
  void acceleration(Vec3 a_mps2);                  // gravity: same on every part, not felt
};
struct ForceProvider { virtual void gather(const BodyView&, ForceSink&) const = 0; };
```

Providers run in fixed order: engines, thrusters, torquers, gravity, aerodynamics, plume, crush, tractor. [Gravity](../../03-world/space/gravity-and-orbits.md) and [atmospheric flight](../../03-world/planets/atmospheric-flight.md) implement this. The non-engine total is stored so the [flight computer](flight-computer.md) can feed it forward next tick.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Midpoint iterations | 4 | 2 to 8 | tuned |
| Mass update threshold | 0.1% | 0.01 to 1% | estimate |
| Crush strength | 100 MPa | 20 to 500 | estimate |
| Crush model minimum length | 100 m | 50 to 300 | estimate |
| Open-space distance from region anchor | 1,000 km | 100 to 5,000 | [Jolt big worlds](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md) |
| Convex radius | 0.05 m | 0 to 0.1 | estimate |

## Data

```cpp
struct MassProperties { double mass_kg; DVec3 first_moment; DMat33 second_moment;   // sums
                        Vec3 com_m; Mat33 inertia_kgm2, inv_inertia; };
struct RigidBody      { JPH::BodyID body; DVec3 pos_m; Quat rot; DVec3 vel_mps; Vec3 rate_radps;
                        Vec3 ext_force_n, ext_torque_nm; };
struct ZoneShape      { uint16_t zone; float mass_kg; ConvexSet shape; };
```

```json
{ "zone": "bow_tip", "mass_frac": 0.04, "hull": "bow_tip_a" }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `ship.spawn` | `type`, `id`, `side`, `stance`, `at`, `face`, `velocity` | Creates a ship from its ship file |
| `ship.despawn` | `ship` | Removes a ship |
| `ship.despawn_all` |  | Removes every ship in one step |
| `ship.set_side` | `ship`, `side` | Moves a ship to another team |
| `ship.set_kinematics` | `ship`, `at`, `face`, `velocity`, `pitch_dps`, `yaw_dps`, `roll_dps` | Test and scenario placement; logged |
| `ship.set_fuel` | ship, fraction | Sets fuel load, for tests and scenarios |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/motion` | Position, orientation, velocity, body rate |
| `/ships/{id}/mass` | Mass, centre of mass, inertia tensor |
| `ship.spawned`, `ship.despawned` | Ship, type, tick |
| `ship.mass_changed` | Old and new mass and centre of mass, cause |
| `collision.impact` | Two ships, zones, point, normal speed, energy |
| `collision.crush` | Two ships, force, crushed volume per zone |

## Performance

In R4 (about 115 ships): mass updates, rotation and force gathering 0.2 ms; Jolt step 0.8 ms on the job system. Sleeping is off, but the body count is small. Compounds keep a capital's narrow phase to the touched zones.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Free spin | X-wing, 1.92 rad/s on mixed axes, 60 s | Energy error under 1e-4, momentum drift under 0.1% |
| Middle axis | Spin about the middle axis with 1% disturbance | Axis flips at least once in 60 s |
| Momentum on split | Cut a spinning hull in two | Total linear and angular momentum within 1e-4 |
| Capital stability | ISD at 120 m/s and 1.5°/s, 300 km and 1 AU from the origin, a fighter beside it | No jitter: position noise under 0.01 m. Measured in M1: under 1e-11 m |
| Fighter tunnelling | X-wing at 420 m/s into a CR90 wing from 200 angles | No pass-through |
| Ramming | Two ISDs, 120 m/s each, head on | Stop takes 3 to 10 s; no launch above entry speed |
| Determinism | Replay of the above | Identical state hash |

## Build steps

1. [x] M1: Mass sums and tensor from a ship file; query it.
2. [x] M1: Jolt body with the settings above, force sink, 64-bit translation and the contact read-back.
3. [x] M1: Midpoint rotation and the free-spin test.
4. M4: Recompute on component and fuel change; offset shape.
5. M5: Zone compounds, split with momentum conservation.
6. M5: Fighter impacts and the crush model.
7. M7: Several regions and moving between them, with [scale and frames](../../03-world/space/scale-and-frames.md).

## Open questions

- Answered in M1: a fighter at full speed never passed through a moving corvette in 200 tries from different angles.
- Should crush depth feed back into the collision shape every tick, or only when a zone is gutted?

## Sources

- [Jolt architecture: big worlds, space, shapes, determinism](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md)
- [BodyCreationSettings.h](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Body/BodyCreationSettings.h), [MotionProperties.inl](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Body/MotionProperties.inl), [MotionQuality.h](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Body/MotionQuality.h), [ContactListener.h](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Collision/ContactListener.h)
- Euler's equations and implicit midpoint conserving quadratic invariants: from memory, confirmed by the throwaway calculation above.
