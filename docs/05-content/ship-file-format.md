---
title: Ship file format
area: 05-content
milestones: [M1, M4, M5]
depends_on: [00-foundation/conventions.md, 00-foundation/architecture.md]
status: draft
---

## Summary

Each ship is one [folder](asset-pipeline/adding-a-ship.md). Its `ship.json` lists every part and where it sits. Behaviour and strength values live in shared rules files that parts name by `class` or `weapon`, so a ship file is mostly placement. Arrays, mirroring, templates and inheritance keep large ships short, and the loader reports mistakes by path.

## Design

### Load order

1. Parse JSON (comments are not allowed; use `note` fields).
2. Resolve `extends`: load the parent, deep-merge the child. Objects merge by key. Arrays of parts merge by `id`: same id overrides fields, new id appends, `"remove": true` deletes. Cycles are errors.
3. Apply templates: a part with `use` starts from that template and overrides with its own fields.
4. Expand arrays, then mirrors.
5. Convert `right_m/up_m/fwd_m` to engine axes (`x = right`, `y = up`, `z = -fwd`) and degrees to radians, once.
6. Validate. Any error rejects the file; on hot reload the old version keeps running.

### Frames and directions

Positions are metres from the undamaged, fully loaded centre of mass. Azimuth 0 is forward and increases to starboard; elevation is positive upwards, always in the ship frame, also for ventral and side mounts. `axis` (`up`, `down`, `right`, `left`, `fwd`, `aft`) is the direction the turret ring faces. `arc.az_deg: [from, to]` runs clockwise from first to second, so `[230, 130]` passes through 0. `[0, 360]` is a full circle. Engine `thrust` is the direction of force on the ship, not of the exhaust.

### Which zone a part is in

The loader finds the zone from the part's position, so a ship file never states it. Zones live beside the ship file in `layout.json` and use the same axes and mirroring:

```json
{ "id": "cockpit", "right_m": [-0.9, 0.9], "up_m": [0.2, 1.3], "fwd_m": [-1.2, 0.6], "holds": "Pilot, canopy, controls" }
```

Optional in a zone: `material`, `armour`, `damage`, `reinforced`. Beside `zones`: `modules` (projectors, reactors, magazines, bridge), under `shield`: `sides`, `without_projectors`, `layers` ([nets one over the other](../02-simulation/defence-damage/shields/shield-net.md)), in a turret kind: `tighten_s`, `tighten_to` ([finding the range](../02-simulation/weapons/turrets/aiming-and-arcs.md)), and `caution` of its [captains](../04-control/ai/battle-pilots.md). They are explained in [materials and marks](../02-simulation/defence-damage/materials-and-marks.md), [component damage](../02-simulation/defence-damage/component-damage.md) and [deflector shields](../02-simulation/defence-damage/shields/deflector.md).

### Arrays and mirroring

| Form | Meaning |
| --- | --- |
| `"at": {...}` | one part |
| `"points": [{...}, ...]` | one part at each listed position |
| `"line": {"from": ..., "to": ..., "count": n}` | n parts evenly spaced, both ends included |
| `"mirror": ["right"]` | also a port copy; `arc.az_deg [a, b]` becomes `[360-b, 360-a]` |
| `"mirror": ["up"]` | also a copy below; elevation and `axis` flip |

Generated ids are stable: base id, then a two-digit index for `points` and `line` (`_01`), then `_s` or `_p` when mirrored right, then `_d` or `_v` when mirrored up: `xx9_dorsal_07_p`. Changing `count` never renames lower indexes. A per-part change after expansion uses `overrides`: `{"xx9_dorsal_07_p": {"class": "damaged_turret"}}`. A field written `{"right": ..., "left": ...}` picks by side.

### Parts

| Block | Holds | Values owned by |
| --- | --- | --- |
| `layout` | file with the 3D zones, their strength, and the hull outline | [zones, components and parts](../02-simulation/defence-damage/ship-structure.md) |
| `engines`, `thrusters` | position, force direction, thrust, reverse, nozzle swing | [propulsion](../02-simulation/flight/propulsion.md) |
| `turrets`, `guns`, `launchers` | mount, weapon id, barrels, arc, slew rate, ammunition | [turrets](../02-simulation/weapons/turrets/aiming-and-arcs.md), [guided weapons](../02-simulation/weapons/guided-weapons.md) |
| `reactors`, `power`, `heat` | sources, buses, capacitors, radiators | [power and heat](../02-simulation/ship-systems/power-and-heat.md) |
| `shields`, `armour` | profile id, facings, generators, armour plates by zone | [defence and damage](../02-simulation/defence-damage/README.md) |
| `components` | anything that can be hit and fail: bridge, computer, magazine, tank | component damage |
| `hangars`, `crew`, `sensors`, `ftl` | bays, launch direction, complement, stations, arrays, drive | ship-systems documents |
| `handling` | the flight feel: limits, turn rates, spool, banking | [handling profiles](../02-simulation/flight/handling-profiles.md) |
| `visual`, `cameras` | recipe, mesh, material slots, damage states, view points | this folder |

`"max_thrust_kn": "auto"` asks the loader to size thrusters so the handling profile's accelerations and turn times are reachable. It fails if the positions cannot produce the torque.

### Class and glow

`"class"` names the ship's class (`starfighter`, `gunship`, `corvette`, `frigate`, `capital`), which sets the [damage between classes](../04-control/ai/battle-pilots.md#fighters-against-great-ships). An engine template may have `"glow": "#8fd0ff"`, the colour of its flame; without it the flame is orange. The size of the flame follows `nozzle_radius_m`.

### Provenance

Values stay plain. The `provenance` list labels them by path: `listed` (from a named source), `estimate`, or `tuned` (chosen for play; a `source` or `note` says from what). Paths use part ids (`engines.engine.max_thrust_kn`); `*` matches one segment, `**` any number. The most specific rule wins. Every number must match a rule, and `listed` needs a `source` key that exists in `sources`. The ship inspector shows the label beside each value.

### Validation

Errors name the file, path, value, limit and a likely fix:

```text
E104 data/ships/x_wing_t65b/ship.json guns.laser_s_d.at.right_m = 6.3
     is outside bounds.right_m [-5.5, 5.5]. Did you mean 5.3?
```

| Code | Rule |
| --- | --- |
| E001 | JSON syntax, with line and column |
| E002 | unknown field (suggests the closest name) or wrong unit suffix |
| E101 | duplicate or malformed id (lowercase, digits, underscores) |
| E102 | missing reference: template, weapon, class, zone, parent |
| E103 | zone `mass_frac` values add up to more than 1 |
| E104 | part outside `bounds`, or `bounds` disagrees with `dimensions` by more than 2% |
| E105 | empty arc, or elevation outside -90 to 90 |
| E106 | component outside every zone |
| E110 | two zones overlap, or a zone touches no other |
| E107 | consumer on no power bus; bus with no source |
| E108 | thrusters cannot give the slide or turn the handling profile asks for, where they are |
| E109 | value with no provenance rule |
| W201 | turret arc fully blocked by own hull (after occlusion bake) |
| W202 | two parts overlap by more than half their size |

### Ammunition, tubes and hangars as built

| Field in `ship.json` | Holds |
| --- | --- |
| `gun_rounds` | Shots of the fixed guns together; left out: they never run dry |
| `launchers` | `id`, `weapon`, `rounds`, `restock_s` (0: only a hangar loads new ones), `at`, `mirror`, `hp` |
| `hangars` | See [hangars](../02-simulation/ship-systems/hangars.md) |
| `lamps` | Lights that are part of the ship: `at`, `colour`, `reach_m`, `size_m`, `strength`, `mirror`; with `hangar` it shines as far as those doors are open, with `zone` it goes out with that part. See [lamps](../01-engine/rendering/lighting/many-lights.md#lamps-on-ships) |

`doors` stand in `layout.json`, because they are zones: see [hangars](../02-simulation/ship-systems/hangars.md#doors).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `format_version` | 1 | integer | tuned |
| Inheritance depth limit | 4 | 1 to 8 | tuned |
| Index digits | 2 (3 above 99) | 2 to 4 | tuned |
| Bounds tolerance | 2% | 0 to 5% | tuned |
| Parts per ship after expansion | 5,000 maximum | 100 to 20,000 | estimate |

## Data

### X-wing (complete)

Power, heat and damage strengths come from the named classes. Turrets and hangars are empty because it has none.

```json
{
  "format_version": 1,
  "id": "x_wing_t65b",
  "name": "T-65B X-wing",
  "setting": "star_wars",
  "class": "starfighter",
  "dimensions": {"length_m": 12.5, "width_m": 11, "height_m": 4.4},
  "bounds": {"right_m": [-5.5, 5.5], "up_m": [-2.2, 2.2], "fwd_m": [-5, 7.5]},
  "mass": {"total_kg": 10000, "inertia": "from_zones"},
  "handling": {"speed_limit_mps": 400, "pitch_dps": 90, "yaw_dps": 90, "roll_dps": 150, "time_to_turn_s": 0.4, "spool_s": 0.1,
    "velocity_gain": 3, "accel_mps2": {"fwd": 60, "rev": 30, "side": 30, "up": 120, "down": 30}, "bank": "aircraft", "bank_strength": 1.0, "turn_build_s": 0.9, "thruster_turn_share": 0.1},
  "sources": {
    "arch": "https://starwars.archivum.wiki/article/T-65B_X-wing_starfighter",
    "base": "docs/00-foundation/baselines.md"
  },
  "provenance": [
    {"paths": ["**"], "kind": "estimate"},
    {"paths": ["dimensions.*"], "kind": "listed", "source": "arch"},
    {"paths": ["mass.total_kg"], "kind": "listed", "source": "base"},
    {
      "paths": ["engines.*.max_thrust_kn"],
      "kind": "tuned",
      "source": "base",
      "note": "10 t x 60 m/s2 / 4 engines"
    },
    {"paths": ["guns.*.convergence_m"], "kind": "listed", "source": "arch"}
  ],
  "templates": {
    "incom_4l4": {
      "kind": "main",
      "class": "fighter_engine",
      "thrust": {"az_deg": 0, "el_deg": 0},
      "max_thrust_kn": 150,
      "reverse_frac": 0.5,
      "gimbal_deg": 15,
      "nozzle_radius_m": 0.3
    },
    "rcs": {"class": "fighter_rcs", "max_thrust_kn": "auto", "nozzles": ["up", "down", "right", "left"]},
    "rcs_wing": {"class": "fighter_rcs", "max_thrust_kn": "auto", "nozzles": ["up", "down"]},
    "kx9": {
      "class": "fighter_cannon",
      "weapon": "fighter_laser",
      "barrel_length_m": 4.0,
      "convergence_m": 500,
      "group": "primary"
    },
    "mg7": {"class": "torpedo_tube", "weapon": "proton_torpedo", "ammo": 3, "group": "secondary"}
  },
  "layout": "layout.json",
  "engines": [
    {
      "id": "engine",
      "use": "incom_4l4",
      "at": {"right_m": 1.15, "up_m": 0.7, "fwd_m": -4.6},
      "mirror": ["right", "up"]
    }
  ],
  "thrusters": [
    {
      "id": "rcs_nose",
      "use": "rcs",
      "at": {"right_m": 0.45, "up_m": 0, "fwd_m": 4.8},
      "mirror": ["right"]
    },
    {
      "id": "rcs_tail",
      "use": "rcs",
      "at": {"right_m": 0.7, "up_m": 0, "fwd_m": -3.6},
      "mirror": ["right"]
    },
    {
      "id": "rcs_wing",
      "use": "rcs_wing",
      "at": {"right_m": 4.9, "up_m": 1.75, "fwd_m": -3.0},
      "mirror": ["right", "up"]
    }
  ],
  "turrets": [],
  "guns": [
    {
      "id": "laser",
      "use": "kx9",
      "at": {"right_m": 5.3, "up_m": 1.9, "fwd_m": 1.4},
      "aim": {"az_deg": 0, "el_deg": 0},
      "mirror": ["right", "up"]
    }
  ],
  "launchers": [
    {
      "id": "torpedo",
      "use": "mg7",
      "at": {"right_m": 0.45, "up_m": -0.35, "fwd_m": 2.2},
      "aim": {"az_deg": 0, "el_deg": 0},
      "mirror": ["right"]
    }
  ],
  "reactors": [
    {
      "id": "reactor",
      "class": "fighter_reactor",
      "at": {"right_m": 0, "up_m": 0, "fwd_m": -1.6}
    }
  ],
  "power": {
    "buses": [{"id": "main", "sources": ["reactor"], "consumers": ["*"]}],
    "capacitors": [{"id": "cap", "class": "fighter_capacitor", "at": {"right_m": 0, "up_m": 0, "fwd_m": -2.4}}]
  },
  "heat": {
    "radiators": [
      {
        "id": "radiator",
        "class": "fighter_radiator",
        "at": {"right_m": 0.9, "up_m": 0.4, "fwd_m": -3.0},
        "area_m2": 1.5,
        "mirror": ["right"]
      }
    ]
  },
  "shields": {"profile": "sw_fighter", "facings": ["fore", "aft"], "generators": ["shield_gen"]},
  "armour": [
    {"id": "hull", "class": "fighter_hull", "zones": ["*"]},
    {"id": "canopy", "class": "transparisteel", "zones": ["cockpit"]}
  ],
  "components": [
    {
      "id": "shield_gen",
      "class": "fighter_shield_generator",
      "at": {"right_m": 0, "up_m": 0.25, "fwd_m": -3.9}
    },
    {"id": "pilot", "class": "cockpit", "at": {"right_m": 0, "up_m": 0.55, "fwd_m": -0.4}},
    {
      "id": "astromech",
      "class": "astromech_socket",
      "at": {"right_m": 0, "up_m": 0.95, "fwd_m": -1.8}
    },
    {
      "id": "targeting",
      "class": "targeting_computer",
      "at": {"right_m": 0, "up_m": 0.1, "fwd_m": 0.8}
    }
  ],
  "hangars": [],
  "crew": {"total": 1, "stations": {"helm": "pilot", "weapons": "pilot"}},
  "sensors": [
    {
      "id": "nose_sensor",
      "class": "fighter_sensor",
      "at": {"right_m": 0, "up_m": 0, "fwd_m": 6.6}
    },
    {
      "id": "tail_sensor",
      "class": "tail_warning",
      "at": {"right_m": 0, "up_m": 0.3, "fwd_m": -4.4}
    }
  ],
  "ftl": {"class": "hyperdrive_class_1", "at": {"right_m": 0, "up_m": 0.35, "fwd_m": -3.2}},
  "visual": {
    "recipe": "hull.py",
    "mesh": "x_wing_t65b.glb",
    "materials": {"hull": "painted_hull_white", "stripe": "squadron_red", "engine": "dark_metal", "glass": "canopy_glass"},
    "damage_states": [
      {"at_health_frac": 0.6, "overlay": "scorch_light"},
      {"at_health_frac": 0.25, "overlay": "scorch_heavy", "effect": "sparks"},
      {"at_health_frac": 0.0, "mesh_variant": "wrecked", "effect": "fire"}
    ]
  },
  "cameras": [
    {
      "id": "cockpit",
      "kind": "cockpit",
      "at": {"right_m": 0, "up_m": 0.75, "fwd_m": -0.3},
      "az_deg": 0,
      "el_deg": 0,
      "fov_deg": 75
    },
    {
      "id": "chase",
      "kind": "chase",
      "at": {"right_m": 0, "up_m": 4, "fwd_m": -18},
      "az_deg": 0,
      "el_deg": -8,
      "fov_deg": 65
    }
  ]
}
```

### Imperial Star Destroyer (excerpt: all 135 gun mounts)

Nine entries make 135 mounts. Positions match the [ship page](ships/star-wars/star-destroyer.md). The other blocks and the provenance list are left out here.

```json
{
  "format_version": 1,
  "id": "isd_imperial_1",
  "name": "Imperial I-class Star Destroyer",
  "dimensions": {"length_m": 1600, "width_m": 985, "height_m": 455},
  "bounds": {"right_m": [-492.5, 492.5], "up_m": [-180, 275], "fwd_m": [-600, 1000]},
  "mass": {"total_kg": 40000000000.0, "inertia": "from_zones"},
  "handling_profile": "isd_imperial_1",
  "templates": {
    "xx9": {
      "class": "battery_turret",
      "weapon": "turbolaser_battery",
      "barrels": 2,
      "barrel_spacing_m": 3,
      "yaw_dps": 20,
      "pitch_dps": 20,
      "group": "turbolaser_battery"
    },
    "nk7": {
      "class": "ion_turret",
      "weapon": "ion_cannon",
      "barrels": 1,
      "barrel_spacing_m": 0,
      "yaw_dps": 25,
      "pitch_dps": 25,
      "group": "ion_cannon"
    },
    "htl_twin": {
      "class": "large_turret",
      "weapon": "turbolaser_heavy",
      "barrels": 2,
      "barrel_spacing_m": 9,
      "yaw_dps": 12,
      "pitch_dps": 12,
      "group": "turbolaser_heavy"
    },
    "ion_twin": {
      "class": "large_turret",
      "weapon": "ion_cannon",
      "barrels": 2,
      "barrel_spacing_m": 9,
      "yaw_dps": 12,
      "pitch_dps": 12,
      "group": "ion_cannon"
    },
    "htl_quad": {
      "class": "large_turret",
      "weapon": "turbolaser_heavy",
      "barrels": 4,
      "barrel_spacing_m": 7,
      "yaw_dps": 10,
      "pitch_dps": 10,
      "group": "turbolaser_heavy"
    },
    "mtl3": {
      "class": "medium_turret",
      "weapon": "turbolaser_light",
      "barrels": 3,
      "barrel_spacing_m": 4,
      "yaw_dps": 20,
      "pitch_dps": 20,
      "group": "turbolaser_light"
    },
    "mtl1": {
      "class": "medium_turret",
      "weapon": "turbolaser_light",
      "barrels": 1,
      "barrel_spacing_m": 0,
      "yaw_dps": 25,
      "pitch_dps": 25,
      "group": "turbolaser_light"
    }
  },
  "turrets": [
    {
      "id": "xx9_dorsal",
      "use": "xx9",
      "line": {
        "from": {"right_m": 110.8, "up_m": 9, "fwd_m": 600},
        "to": {"right_m": 421.1, "up_m": 9, "fwd_m": -520},
        "count": 20
      },
      "mirror": ["right"],
      "axis": "up",
      "arc": {"az_deg": [10, 150], "el_deg": [-5, 85]}
    },
    {
      "id": "xx9_ventral",
      "use": "xx9",
      "line": {
        "from": {"right_m": 162.5, "up_m": -9, "fwd_m": 400},
        "to": {"right_m": 406.3, "up_m": -9, "fwd_m": -500},
        "count": 10
      },
      "mirror": ["right"],
      "axis": "down",
      "arc": {"az_deg": [10, 150], "el_deg": [-85, 5]}
    },
    {
      "id": "ion_dorsal",
      "use": "nk7",
      "line": {
        "from": {"right_m": 104.7, "up_m": 22, "fwd_m": 500},
        "to": {"right_m": 297.2, "up_m": 22, "fwd_m": -420},
        "count": 15
      },
      "mirror": ["right"],
      "axis": "up",
      "arc": {"az_deg": [10, 150], "el_deg": [-5, 85]}
    },
    {
      "id": "ion_ventral",
      "use": "nk7",
      "line": {
        "from": {"right_m": 111.7, "up_m": -24, "fwd_m": 450},
        "to": {"right_m": 288.5, "up_m": -24, "fwd_m": -420},
        "count": 15
      },
      "mirror": ["right"],
      "axis": "down",
      "arc": {"az_deg": [10, 150], "el_deg": [-85, 5]}
    },
    {
      "id": "htl_twin",
      "use": "htl_twin",
      "line": {
        "from": {"right_m": 150, "up_m": 110, "fwd_m": -150},
        "to": {"right_m": 150, "up_m": 110, "fwd_m": -370},
        "count": 3
      },
      "mirror": ["right"],
      "axis": "up",
      "arc": {"az_deg": [330, 150], "el_deg": [0, 85]}
    },
    {
      "id": "ion_twin",
      "use": "ion_twin",
      "at": {"right_m": 140, "up_m": 104, "fwd_m": -40},
      "mirror": ["right"],
      "axis": "up",
      "arc": {"az_deg": [330, 150], "el_deg": [0, 85]}
    },
    {
      "id": "htl_quad",
      "use": "htl_quad",
      "at": {"right_m": 70, "up_m": 75, "fwd_m": 140},
      "mirror": ["right"],
      "axis": "up",
      "arc": {"az_deg": [300, 150], "el_deg": [0, 85]}
    },
    {
      "id": "mtl_triple",
      "use": "mtl3",
      "line": {
        "from": {"right_m": 0, "up_m": 75, "fwd_m": 360},
        "to": {"right_m": 0, "up_m": 42, "fwd_m": 620},
        "count": 3
      },
      "axis": "up",
      "arc": {"az_deg": [230, 130], "el_deg": [0, 85]}
    },
    {
      "id": "mtl_keel",
      "use": "mtl1",
      "line": {
        "from": {"right_m": 0, "up_m": -48, "fwd_m": 450},
        "to": {"right_m": 0, "up_m": -35, "fwd_m": 620},
        "count": 2
      },
      "axis": "down",
      "arc": {"az_deg": [230, 130], "el_deg": [-85, 0]}
    }
  ]
}
```

A variant needs only its differences:

```json
{ "format_version": 1, "id": "x_wing_t65b_no_shield", "extends": "x_wing_t65b",
  "name": "X-wing, shields removed",
  "shields": { "facings": [], "generators": [] },
  "components": [ { "id": "shield_gen", "remove": true } ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `asset.expand_ship` | `ship_id`, `filter?` | Returns the ship after inheritance, templates, arrays and mirrors, with provenance per value |

Loading, validation and hot reload use the generic `asset.*` and `data.*` commands in [command system](../01-engine/ai-access/command-system.md). Spawning is `ship.spawn`.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/assets/ships/<id>` | resolved file, errors, warnings, part counts |
| `/assets/ships/<id>/provenance` | counts of listed, estimate, tuned values |
| `asset.load_failed` | Ship id, file, error codes. Defined in [build and hot reload](../01-engine/core/build-and-hot-reload.md) |

## Performance

Parsing and expanding a Star Destroyer file takes under 50 ms and under 2 MB (estimate), off the simulation thread. Parts become fixed arrays at load; the tick never reads JSON. Scene R4 reuses one parsed definition per ship type.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Example parses | load both examples above | no errors |
| Counts | expand the Star Destroyer | exactly 135 turrets, ids unique |
| Round trip | load, save expanded, reload | identical state hash |
| Errors | 13 broken fixture files | each gives its own code and path |
| Mirror | expand an arc `[10, 150]` | port copy is `[210, 350]` |
| Hot reload | break a live file | ship keeps running, one error event |

## Build steps

1. [x] M1: parse, unit conversion, `at`, `mirror`, engines and thrusters; errors E001, E002, E104.
2. M4: templates, `points`, `line`, turrets, power, heat, component classes with parts, armour, all validation codes.
3. M4: provenance check and ship inspector display.
4. M4: `extends` and `overrides`; load a second ship with no code change.
5. [~] M5: hangars and launchers (built in M3), damage states, the full Star Destroyer.

## Open questions

- Should the `buses` list in the `power` block name consumers by id or by class? Settle with the power document.

## Sources

- [Conventions](../00-foundation/conventions.md), [baselines](../00-foundation/baselines.md)
- Ship facts: the pages under [ships](ships/README.md)
