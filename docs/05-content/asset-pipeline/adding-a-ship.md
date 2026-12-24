---
title: Adding a ship
area: 05-content/asset-pipeline
milestones: [M2, M4]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md]
status: draft
---

## Summary

A ship is one folder in `data/ships`. Copy the folder and someone else has the ship; delete it and the ship is gone. A 3D model made elsewhere becomes such a folder with one command, and flies straight away with estimated numbers. For a ship built here from reference pictures, see [building a new ship](../new-ship/README.md).

## Design

### What is in the folder

| File | Holds | Needed |
| --- | --- | --- |
| `layout.json` | Name, size, hull, armour, shield, the 3D zones, kinds of turret and their health | yes |
| `ship.json` | Mass, engines, thrusters, guns, handling | yes; without engines the ship cannot fly |
| `shape.json` | The solid shape, places of the turrets, how well the shape fits | made by the build; without it the zone boxes are used |
| `model.mesh` | The visible model | made by the build, not in git; without it the solid shape is drawn |
| `model.py` | Recipe of a ship built by script | one of these two |
| `source.glb` (or `.fbx`, `.obj`, `.stl`, `.ply`) and `import.json` | A model made elsewhere, its length and which way it faces | one of these two |

Weapons are shared by all ships in `data/weapons.json`. A ship that uses a new weapon needs an entry there too. The shared Blender tools are only needed to build a model again, not to fly it.

### A model made elsewhere

```powershell
tools\add_ship.ps1 -Model C:\models\shuttle.glb -Id lambda_shuttle -LengthM 20 -Name "Lambda shuttle"
```

The build then:

1. reads the file, puts the longest side along the flight direction, sizes it to `LengthM` and centres it. If the nose is at the wrong end, run it again with `-Turn 180`;
2. takes colour, roughness, metalness and glow from the materials. Colour pictures are stored in the corners of the model, which is cut finer for that, up to 1.5 million triangles;
3. fills the model with convex bodies: a box round it is halved again and again wherever the body in it would cover empty space. These are what shots hit and ships bump into;
4. divides it into three to six blocks along its length, each with a middle and two sides;
5. writes `layout.json` and `ship.json` with values between those of a fighter and a Star Destroyer, by length. Files that are already there are kept.

A running game shows the new ship within seconds. Look at it in the [ship viewer](../../04-control/ui/ship-viewer.md), then improve the numbers.

### What it cannot do yet

- Detail finer than the corners of the model is lost: normal maps, small writing, decals. Real textures wait for the [texture](textures.md) work.
- Turrets in the model do not turn and are part of the hull. To make them parts, they have to be separated and placed in a recipe.
- Engine places are guessed: two at the stern. Move them in `ship.json`, since they decide how the ship turns.
- `.gltf` with loose files and `.blend` are not read. Save them as `.glb`.

Only use models you may use. Files from other games are not taken apart for this ([decisions](../../00-foundation/decisions.md)).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Most triangles | 1.5 million | 0.5 to 5 million | tuned |
| Most solid bodies | 900 | 200 to 2,000 | tuned |
| Smallest cell | length / 90 | length / 200 to / 40 | tuned |
| Mass per solid volume | 400 kg/m³ | 100 to 1,000 | estimate, fits the TIE and the Star Destroyer |

## Data

```json
{ "name": "Lambda shuttle", "length_m": 20, "turn_deg": null }
```

## Commands

None. The tool runs outside the game.

## Queries and events

None.

## Performance

A 12 m test ship with a texture takes 20 seconds. The solid shape of 600 bodies adds nothing measurable to a frame.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Fit | Every ship in `data/ships` | 95 of 100 looks at the model hit the solid shape within 0.6% of the ship's length, or 0.25 m, and the other way round |
| Import | A textured test model with rings, a mirrored wing and a glowing engine | Colours kept, holes of the rings open, flies straight at the stated acceleration. Done by hand on 2026-12-22 |

## Build steps

1. [x] M2: One folder per ship, `tools\add_ship.ps1`, automatic solid shape, zones and first numbers.
2. M4: Turrets and engines taken from named objects in the model.

## Sources

None beyond the linked documents.
