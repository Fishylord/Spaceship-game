---
title: Zones, components and parts
area: 02-simulation/defence-damage
milestones: [M1, M2, M3, M4, M5, M9]
depends_on: [05-content/ship-file-format.md, 02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Zones, components and parts

## Summary

A ship is a 3D block of zones, each zone holds components, and important components are made of parts. Zones decide what breaks off and what burns, components decide what the ship can do, and parts decide how a component fails. No ship is cut into simple slices.

## Design

### Three levels

```text
SHIP       Star Destroyer
 └ ZONE        stern_inner_upper_s      a block of hull: structure, armour, crew, fire
    └ COMPONENT    main_engine_s            does a job: thrust, shoot, make power
       └ PART          nozzle                   fails in its own way: here, no more steering
```

| Level | Answers | Has | Star Destroyer |
| --- | --- | --- | --- |
| Zone | What is hit, burning, open to space or torn off? | Structure, outer armour, joints to its neighbours, crew, fire | 42 |
| Component | What still works? | A job, health, power, heat, a box inside one zone | about 300 |
| Part | How badly, and in which way? | A share of the component's health and one effect | about 900 |

Each level has one owner and one purpose, which keeps the balance: zones never know about thrust, and parts never know about hull. More detail than this (single pipes, rooms, bolts) is left out, because nobody could see or use it in a battle.

### Zones are 3D blocks

```text
Not this: slices                This: blocks in length, height and width

+----+----+----+----+           +--------+-------+------+
|    |    |    |    |           | upper  | upper | upper|   and each of these is also
|    |    |    |    |           +--------+-------+------+   split into port, centre
|    |    |    |    |           | lower  | lower | lower|   and starboard
+----+----+----+----+           +--------+-------+------+
```

A zone is a box in the ship's frame, with a range on each of the three axes. The build trims it to the hull shape, so a box at the edge of a wedge becomes a wedge. Rules:

- Boxes should not overlap. Round slanted parts they may, by up to a third of the smaller one, since the recipe names the zone of each solid body; a door lies in the box of its opening. `check_docs.py` makes sure that no engine or tube lies in two. Every component sits in exactly one zone, found from its position, so ship files do not repeat it. A position exactly on a shared face belongs to the higher side.
- Two zones that share a face are joined. **Joints are found, not written**, and each knows its contact area. This gives a 3D web: a Star Destroyer has 100 zones and 283 joints.
- A ship has at most 120 zones; the Star Destroyer has 100, the most so far.
- `doors` lists zones that move while a hangar opens ([hangars](../ship-systems/hangars.md#doors)).
- `apart` lists zones that touch but are not joined. An X-wing's upper and lower wings are the main case.
- Zones follow what people see: a wing, a tower, a dome, an engine quarter. They need not be equal, and they need not line up in a grid.
- `strength` scales a zone's structure: 1.6 for a ramming prow, 0.5 for an antenna mast.
- `material`, `armour`, `damage` and `reinforced` set what it is made of and which sides are stronger: [materials and marks](materials-and-marks.md).

| Ship | Zones | Joints | How it divides |
| --- | --- | --- | --- |
| TIE fighter | 6 | 7 | Front and back of the ball, 2 pylons, 2 wings |
| X-wing | 10 | 25 | 6 along the body (cockpit above belly), 4 wings, each with its engine and cannon |
| Millennium Falcon | 13 | 31 | Upper and lower core, 4 flanks, 2 mandibles, cockpit, engine room |
| Fury interceptor | 14 | 23 | Prow, canopy, core, roots, wings, fins, engines |
| CR90 corvette | 17 | 28 | Head, neck, 4 body blocks, reactor room, 5 engine blocks |
| Sword frigate | 28 | 64 | Prow, 2 gun decks of 6, core, tower, 4 drive quarters |
| Star Destroyer | 100 | 283 | Raised decks, core and belly in bands; 7 trench sections a side; each terrace, engine, dome and head wing; hangars and 4 doors; reactor bulb |
| Lunar cruiser | 46 | 103 | Prow, 3 gun decks of 6, 2 engineering decks of 6, spire, 4 drive quarters |

The boxes are in `data/ships/<ship>/layout.json`, and each ship page has the table. `python tools/shipdata.py` checks them.

### Zone structure

The hull number in the [master table](README.md#master-strength-table) is the damage that loses the ship. Its zones together hold more than that, because a ship is lost long before every zone is wrecked:

```text
total of all zones = hull number / 0.6
zone structure     = total * (half by volume * strength, half shared equally by strength)
ship lost          = 60% of the total gone, or the reactor explodes, or no zone with a bridge remains
```

| Zone state | Structure | Effect |
| --- | --- | --- |
| Sound | over 50% | None |
| Breached | 1 to 50% | Open to space on the hit side: fires go out, crew work at half speed, armour there counts for nothing where it was holed |
| Gutted | 0 | A wreck that still joins its neighbours. Components inside lose power. Later hits pass through at 80% to the zone behind |

**Core before edge.** `strength` in `layout.json` makes a zone hold more than its size says. On great ships the parts that take most of the fire hold most: on the Star Destroyer the tower, terraces, spine and bow, on the Mon Calamari cruiser the nose, spine, dorsal bulge and belly. Trenches, wings and sides stay at about 1. A new great ship is tuned with `DUEL_ZONES=1 tests.exe -ns -tc="duels between*"`, which prints what is left of each zone at 75, 50 and 25% hull. Its shape should still be whole at half hull.

So firing at one spot digs a hole through the ship, while spreading fire wears the whole side down. Both are real choices. For scale, one X-wing wing holds about 38 and a laser bolt does 10; a Star Destroyer zone holds 5,000 at the edge and up to 95,000 in the core.

### Components

A component is a box that does one job, placed in the ship file. [Component damage](component-damage.md) covers hits, chain effects and repair. A zone lists what it holds only by position, so moving a turret in the file moves it to the right zone.

### Turrets

Every turret is a part of the ship with its own shape and health. A direct hit that gets through the shield damages the turret and not the hull behind it. A blast close by hurts it too. At zero it stops where it points, sinks into its seat and burns; later hits go through to the hull. When the zone it stands on is gutted, or the ship is lost, its turrets go with it. Repair brings them back. Kinds and health are in `turrets` in `layout.json`:

| Ship | Turrets (health each) |
| --- | --- |
| Star Destroyer | 60 heavy batteries (1,500), 60 ion cannons (1,200), 6 twin heavy (6,000), 2 twin ion (5,000), 2 quad heavy (5,000), 5 medium (3,000) |
| Lunar cruiser | 86 lances and defence turrets (25,000 and 1,200) |
| Sword frigate | 54 batteries and defence turrets (4,000 and 600) |
| CR90 corvette | 2 twin turrets (120), 4 small ones (60) |

All values are estimates.

### Parts

Each component class lists 1 to 6 parts. A part has a small box inside the component's box, so the same ray that found the component finds the part. **An essential part at zero stops the component.** Other parts take away one ability each, in proportion to the health they have lost.

| Component | Parts (share of its health; what is lost at zero) |
| --- | --- |
| Engine | **core** 40%; nozzle 25% (steering, 30% of thrust); feed 20% (half of thrust, may burn); mounting 15% (thrust capped at half) |
| Turret | **ring** 35%; elevation drive 15% (stuck at its angle); barrels 25%, shared (each stops alone); loader or capacitor 15% (fires at 40% speed); sight 10% (aim error doubles) |
| Fixed gun | **breech** 50%; barrel 30% (accuracy); capacitor 20% (fires at 40% speed) |
| Launcher | **tube** 60%; loader 40% (no reload) |
| Reactor | **core** 50%; containment 20% (may explode); cooling 20% (output capped at 40%); coupling 10% (half of output) |
| Shield generator | **emitter** 45%; capacitor 30% (half of capacity); control 25% (cannot shift power between facings) |
| Sensor | **head** 60%; processor 40% (tracks build at a third of the speed) |
| Bridge | **command** 40%; helm 30% (orders take effect 2 s later); gunnery 30% (no focused fire) |
| Hangar | **deck** 50%; doors 30% (no launch); handling 20% (service time doubles) |
| Magazine, tank, radiator, thruster, conduit | One part |

Parts are defined once per class in `data/rules/components/`, never per ship. A ship file can name a different class, such as `reactor_armoured`.

### How power, crew and fire use zones

- **Power lines** run through zones. The route from a reactor to a component is the shortest path across joints. If a zone on it is gutted or a joint breaks, the line is rerouted after 10 s along another path. If there is none, everything beyond goes dark. See [power and heat](../ship-systems/power-and-heat.md).
- **Crew and repair teams** live in zones and walk across joints. See [crew and repair](../ship-systems/crew-and-repair.md).
- **Fire** spreads across joints, in any direction, more easily through a large contact area.
- **Break-up** happens when enough joints fail. See [hull break-up](hull-breakup.md).

### Relation to drawing

The renderer cuts hulls into smaller **sections** for detail and culling ([cluster detail](../../01-engine/rendering/geometry/cluster-lod.md)). A Star Destroyer has about 360. A section never crosses a zone border, so a zone can always be hidden, scorched or torn off as a whole. "Section" always means drawing and "zone" always means simulation.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Share that loses the ship | 0.6 | 0.4 to 0.9 | tuned |
| Pass-through of a gutted zone | 0.8 | 0.3 to 1 | tuned |
| Zones: fighter / corvette / capital | 6 to 14 / 15 to 20 / 28 to 48 | up to 96 | tuned |
| Parts per component | 1 to 6 | up to 8 | tuned |
| Power reroute time | 10 s | 2 to 60 s | tuned |

## Data

```json
{ "id": "wing_upper", "right_m": [0.9, 5.5], "up_m": [0, 2.2], "fwd_m": [-5, 1.5],
  "mirror": ["right"], "strength": 0.7, "apart": ["wing_lower"], "holds": "One engine and one cannon" }
```

```json
{ "class": "fighter_engine", "parts": [
  { "id": "core", "share": 0.4, "essential": true, "box": [[0.1, 0.1, 0.3], [0.9, 0.9, 0.8]] },
  { "id": "nozzle", "share": 0.25, "box": [[0, 0, 0], [1, 1, 0.3]], "effect": { "gimbal": 0, "thrust": 0.7 } },
  { "id": "feed", "share": 0.2, "box": [[0.3, 0.7, 0.6], [0.7, 1, 1]], "effect": { "thrust": 0.5, "fire": true } },
  { "id": "mounting", "share": 0.15, "box": [[0, 0, 0.8], [1, 0.7, 1]], "effect": { "thrust_cap": 0.5 } } ] }
```

```cpp
struct HullZone      { u16 id; Vec3 low, high; float structure, structure_max, mass_kg; Vec3 com; Mat3 inertia;
                       u32 crew, crew_needed; float fire; };
struct ZoneJoint     { u16 a, b; Vec3 at, normal; float area_m2, strength, strength_max; };
struct ComponentPart { float hp, hp_max; };          // class data holds the box, share and effect
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `damage.set_zone` | `ship`, `zone`, `structure_frac` | Sets a zone's structure (tests, scenarios) |
| `damage.set_part` | `ship`, `component`, `part`, `health_frac` | Sets one part's health (tests, scenarios) |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/zones` | Structure, state, fire, crew, neighbours, components inside |
| `/ships/<id>/zones/<zone>` | One zone, with its joints |
| `/ships/<id>/components/<component>/parts` | Health and effect of each part |
| `damage.zone_breached`, `damage.zone_gutted` | Ship, zone, side, cause, attacker |
| `damage.part_destroyed` | Ship, component, part, effect, cause |

## Performance

Scene R4 has about 1,150 zones, 2,300 joints and 11,000 parts, which adds about 0.15 MB to a snapshot. Finding the zones a shot crosses is a box test against at most 46 boxes, or a small tree for capital ships. Budget: 0.05 ms per tick, inside the damage budget.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Layout | Every ship file | No overlaps, no loose zones, every component in one zone |
| Wing loss | 4 laser bolts into one X-wing wing zone | The zone is gutted; its engine and cannon stop |
| Digging | 200 heavy bolts at one spot of a Star Destroyer | At least 2 zones along the line are gutted, zones to the side are sound |
| Part effects | Destroy each part of each class in turn | Only the listed ability changes |
| Same length fights | The duels of the [master table](README.md#results), with and without zones | Median fight length within 15% |

## Build steps

1. [x] M1: Read zones from the layout file; use them for mass, inertia and collision boxes.
2. [x] M2: Collisions and hits on the solid shape instead of boxes; turrets as parts that can be destroyed.
3. [x] M2: Zones with structure on every ship; gutted zones stop what is inside.
4. M4: Parts for every component class; zone states on the CR90; power routes across joints.
5. M5: Capital zones, digging, and the fight-length comparison.
6. M9: Zones for the three Warhammer ships.

## Open questions

- Is 60% the right share? It is chosen so the balance table still holds on paper. The fight-length test decides.

## Sources

- Design is own, after the request for 3D zones instead of slices. Box layouts are estimates placed by eye from the ship pages.
