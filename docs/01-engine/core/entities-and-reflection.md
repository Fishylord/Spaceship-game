---
title: Entities and reflection
area: 01-engine/core
milestones: [M0, M1, M4]
depends_on: [00-foundation/architecture.md, 00-foundation/conventions.md]
status: draft
---

# Entities and reflection

## Summary

Game state lives in [EnTT](https://github.com/skypjack/entt) components. Each component and command is described once with a small builder of our own, and that single description drives JSON, queries, the inspector, MCP schemas, Luau bindings, state hashing, snapshots and undo. A field that is not described does not exist to any of them, so the build fails if one is missed.

## Design

### Entities and ids

An EnTT handle is fast but recycled, so it is never stored in files, commands or logs.

| Id | Form | Used for |
| --- | --- | --- |
| Handle | `entt::entity` | Inside one running process |
| Stable id | 64-bit counter, never reused | Snapshots, references between entities, events |
| Path | `/ships/isd_01/turrets/dorsal_07` | Commands, queries, people and Claude |

A `Name` component holds the last path segment and `Parent` holds the owner. A path index maps both ways. Ships, mounts, engines, components and missiles are separate entities. Plain bolts are entities too, with a generated name, so they can be queried like anything else.

### One registration

C++20 has no built-in reflection, so fields are listed by hand next to the type. This is the whole job for a component:

```cpp
// sim/power/reactor.h
struct Reactor { float output_mw; float max_output_mw; float heat_frac; bool online; };

// sim/power/reactor.cpp
REFLECT(Reactor, "Reactor") {
    t.doc("Makes power for one ship.");
    t.field("output_mw",     &Reactor::output_mw).range(0, 1e9).doc("Power made this tick").derived();
    t.field("max_output_mw", &Reactor::max_output_mw).range(0, 1e9).doc("Power when undamaged");
    t.field("heat_frac",     &Reactor::heat_frac).range(0, 1).doc("Stored heat").derived();
    t.field("online",        &Reactor::online);
}
```

and for a command (an example of the pattern, not a real command):

```cpp
struct SetMaxOutput { EntityRef target; float max_output_mw; };

COMMAND(SetMaxOutput, "power.set_max_output", CommandKind::Edit) {
    c.doc("Change a reactor's rated output.");
    c.arg("target", &SetMaxOutput::target).has<Reactor>();
    c.arg("max_output_mw", &SetMaxOutput::max_output_mw).range(0, 1e9);
    c.example(R"({"target":"/ships/cr90_01/reactor","max_output_mw":900})");
    c.handle([](Tx& tx, const SetMaxOutput& a) -> Result {
        tx.edit<Reactor>(a.target).max_output_mw = a.max_output_mw;
        return ok();
    });
}
```

(This command is only an illustration; real power commands belong to [ship systems](../../02-simulation/ship-systems/power-and-heat.md).)

From these lines the engine produces:

| Product | How |
| --- | --- |
| JSON read and write | Walk the field list. Units stay in the names, as [conventions](../../00-foundation/conventions.md) require |
| JSON Schema 2020-12 | Types, ranges, enums, docs, examples |
| Query | `/ships/cr90_01/reactor/max_output_mw` resolves entity, component, field |
| Inspector | Dear ImGui widget by type; `range` sets slider limits; `derived` is read-only |
| MCP | The schema is returned by [command discovery](../ai-access/command-system.md#discovery) |
| Luau | `sg.power.set_max_output{...}` ([scripting](scripting.md)) |
| Undo | `tx.edit` copies the component before the first write |
| Hash and snapshot | All stored fields, in declared order |

Supported field types: bool, integers, float, double, vectors, quaternion, string id, enum, `EntityRef`, asset reference, and fixed or growable arrays and structs of these. Raw pointers cannot be registered. A sim component holds only reflected data; caches such as Jolt body handles live in separate components marked `transient`, rebuilt after a load.

**Guard against missed fields.** Each registration checks that the listed field sizes plus padding add up to `sizeof(T)`, and a unit test round-trips every type with random values.

`entt::meta` is not used: the registry needs units, ranges, docs, derived and transient flags, and our own type ids that survive a rebuild.

### Change tracking

EnTT signals `on_construct`, `on_update` and `on_destroy` exist, but `on_update` only fires through `patch` or `replace`. Hot loops write components directly, so value changes are not tracked globally.

| Need | Method |
| --- | --- |
| Create or remove physics bodies, render instances, path index entries | `on_construct` and `on_destroy` signals |
| Undo | `Tx` before-images |
| Inspector and UI | Re-read only what is visible, at UI rate |
| "Tell me when this changes" for Claude | Hash the watched field each tick ([observation](../ai-access/observation.md)) |
| Render and state hash | Read everything; 2.8 MB in R4 is cheap |

This keeps the hot loops free of bookkeeping.

### Order and structural changes

Systems do not create or destroy entities during a parallel loop. They write requests to per-chunk buffers, which are applied between tick steps in chunk order. Iteration rules that affect results are in [determinism](determinism-and-replay.md#ordering).

### Versions

Snapshots and data files match fields by name. A new field takes its default, a removed one is ignored with a warning, and a renamed one declares `.was("old_name")`. That lets a battle survive a C++ rebuild.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Entities in R4 | about 12,000 | 2,000 to 50,000 | estimate, see snapshot table in [determinism](determinism-and-replay.md) |
| Undo history | 200 commands | 50 to 1,000 | tuned |

## Data

```json
{ "type": "Reactor", "version": 1,
  "fields": [ { "name": "max_output_mw", "type": "float", "min": 0, "max": 1e9, "doc": "Power when undamaged" } ] }
```

`tools/` can dump every type and command to `docs`-friendly JSON with `headless.exe --dump-schema`.

## Commands

None. Reading is `query.get` in [observation](../ai-access/observation.md); undo is `cmd.undo` in [command system](../ai-access/command-system.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/types` | All registered component names |
| `/types/Reactor` | Field list with types, ranges, docs |
| `/ships/cr90_01` | The entity, its components and child paths |

## Performance

Field walks are only used for tools, snapshots and hashing, never inside physics or AI loops. Serialising R4 (about 2.8 MB) must take under 1 ms using precompiled copy runs: adjacent plain fields are copied as one block. Schema documents are built once at startup.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Round trip | Every registered type, 1,000 random values | Binary and JSON round trips are exact |
| Field coverage | All types | No size check fails |
| Schema validity | Dump all command schemas | A JSON Schema 2020-12 validator accepts all, and every `example` validates |
| Undo | 100 random edit commands, then undo all | State hash equals the starting hash |
| Old snapshot | Load a snapshot after adding a field | Loads, new field has its default, one warning |

## Build steps

1. [x] M0: Type registry, scalar and vector fields, JSON round trip.
2. [x] M0: Command registration, schema output, path index, queries.
3. [x] M0: `Tx` and undo.
4. [x] M1: Inspector panel from reflection; binary snapshot runs.
5. M4: Arrays, nested structs, name migration, ship-file loading through the same registry.

## Sources

- [EnTT entity documentation](https://github.com/skypjack/entt/blob/master/docs/md/entity.md): signals, reactive storage, iteration order, threading
- [EnTT releases](https://github.com/skypjack/entt/releases): 4.0.0, needs C++20
