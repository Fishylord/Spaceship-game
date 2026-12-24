---
title: Building a ship, the workflow
area: 05-content/new-ship
milestones: [M2, M3, M5]
depends_on: [05-content/ship-file-format.md, 05-content/asset-pipeline/blender-recipes.md, 05-content/asset-pipeline/adding-a-ship.md]
status: draft
---

## Summary

A great ship is built in ten steps: look, measure, shape, turrets, zones, weapons, moving parts, light and sound, duels, merge. Most of the work is comparing our pictures with the reference pictures, again and again. A ship counts as finished when a person who knows the original finds nothing wrong from any side, not when the tests pass.

## Design

### What the user wants

These are the user's own corrections, gathered over four ships. They outrank anything else here.

| Asked for | What it means for the work |
| --- | --- |
| "Use every picture and consider every angle" | Look at all of them, work-in-progress pages and small ones too. Keep a list and tick them off |
| "Essentially 1:1, all the depth, heights etc." | Measure. The usual fault is how far things stand out of the hull, not the outline |
| "Way too bulbous" (Mon Calamari cruiser) | Our swellings stood out far too much; they ended at 6 to 14 m. Check a grazing view of every bulge |
| "Reuses a lot of squares and rectangles like a short cut" | No scattered boxes instead of real structures. Copy the actual fittings, where they are |
| "Plastic blocky" | Metal, roughness and tone must differ from plate to plate; hollows are dark; light comes from the ship itself |
| "Don't reuse turret designs of other ships unless they are exactly the same kind" | Each ship gets its own turret models, [D-057](../../00-foundation/decisions.md) |
| 80 to 100 components | A long front in one piece is a fault: it breaks off whole |
| "HP should be more in the main core points" | Top, tower, spine and middle front hold far more. When asked to strengthen the core, add to it; never take from the outer parts |
| "The hangar opens up. All the little structures" | Moving parts are real mechanics, and small gear is part of the job |
| "Look at the front and shoot all missiles" | Weapons must be usable without awkward turning |
| "No need to equalise their win rates" | Report duels honestly; do not tune for 50% |

Work without asking for decisions you can take yourself, but tell the user in a line or two what you are at. Never merge without a yes.

### The order

Each step ends with something you can check. Do not start the next while the last still looks wrong; faults in the shape cost most when turrets and zones already stand on them.

1. **Set up.** Work in a git worktree on a branch of its own, never in the main folder ([branches](checking-and-merging.md#branches)). Build the game and look at a ship that is done ([commands](#first-commands)).
2. **Look.** Read the page the user named, its text and comments. View every picture. Write down facts with their source ([references](references-and-shape.md#looking)).
3. **Measure.** Straight views first: above, below, side, front, stern. Turn points in the picture into metres with one scale. Settle length, width, height and the main planes.
4. **Shape.** Let `start.py` make a plain ship of the right size that already flies. Then rewrite its `model.py` from large to small: hull planes, terraces, tower, stern, belly, then fittings. Build, take pictures, compare, correct. Expect five to ten rounds.
5. **Turrets.** Count them by kind and place. Give each kind its own model ([turrets](turrets-and-weapons.md#turret-models)).
6. **Zones.** Divide the ship along lines one can see, after the Victory's `zones.py`, and give the core its strength ([components](components-and-strength.md#dividing-the-ship)).
7. **Weapons, engines, handling.** Figures in `data/weapons.json`, engines and mass in `zones.py` ([figures](turrets-and-weapons.md#gun-figures)).
8. **Moving parts, light, sound.** Doors, hatches, lamps, a sound for every weapon and the engines.
9. **Duels.** Eight fights against each great ship. See what falls off at half hull, not only who wins.
10. **Finish.** Page, pictures, tests, frame times, the final checks, then ask to merge ([merging](checking-and-merging.md#merging)).

The build cuts the solid shape along the zones, and the game wants zones, turrets and engines that fit together. That is why step 4 starts from a ship that works, and keeps it working after every change.

### First commands

In the new worktree, once. Copy the `model.mesh` files from the main folder too, or build them with `tools/models.ps1`:

```powershell
powershell -ExecutionPolicy Bypass -File tools/dev.ps1 -Preset dev
```

```powershell
powershell -ExecutionPolicy Bypass -File tools/dev.ps1 -Preset release
```

```powershell
python -X utf8 tools/ship/pictures.py venator
```

At step 4, with id, name, length, width and height in metres:

```powershell
python -X utf8 tools/ship/start.py dreadnought_heavy "Dreadnought heavy cruiser" 600 190 170
```

```powershell
powershell -ExecutionPolicy Bypass -File tools/models.ps1 dreadnought_heavy
```

```powershell
python -X utf8 tools/ship/pictures.py dreadnought_heavy
```

![what start.py makes](../../images/workflow/2026-12-24%20what%20start%20makes.png)

*2026-12-24: the plain ship that these three commands make. It flies, fights and breaks apart; everything one can see is yours to replace.*

### The files of a ship

| File | Written by | Holds |
| --- | --- | --- |
| `data/ships/<id>/model.py` | you | The shape, the places of the turrets, the moving leaves |
| `data/ships/<id>/zones.py` | you | Zones, shield, modules, doors, turret kinds, engines, tubes, lamps, hangars |
| `data/ships/<id>/views.json` | you | One camera place for each reference picture |
| `layout.json`, `ship.json` | `zones.py` | What the game reads. Never edit them by hand while `zones.py` exists |
| `shape.json`, `model.mesh` | the model build | Solid shape and turret places; the visible model, which is not in git |
| `data/weapons.json`, `data/audio/sounds.json` | you | Entries for new weapons and for the engines |
| `tools/blender/turrets.py` | you | A function for each new kind of turret |
| `docs/05-content/ships/<setting>/<ship>.md` | you | The page: facts, layout, recipe, combat character |

Older ships have no `zones.py`; their two JSON files are the source.

### A prompt to start with

Paste this into a new session and fill in the brackets:

```text
Build the [ship name] from [address of the page with its pictures] for this game.
Read docs/05-content/new-ship/README.md and all four documents it leads to first, and follow them step by step.
Work in a git worktree on a branch of its own. Use every picture on that page and on its work-in-progress pages.
I want about [100] components, its own turret designs, its moving parts working, and [anything special].
Show me pictures beside the reference as you go. Ask me before you merge.
```

### When a ship is done

- [ ] Every reference picture was viewed and has a view of ours beside it, or a reason why not.
- [ ] Length, width and height are within 3% of the stated size.
- [ ] Turrets are right in number, kind, place and look.
- [ ] 80 to 120 zones; `zones.py` prints no line that starts with `wrong`.
- [ ] 95% of the model lies within 0.4% of the ship's length of its solid shape.
- [ ] Doors and hatches open, shut, can be shot off, and nothing sticks through them on the way.
- [ ] All missiles leave at a target ahead: `pictures.py <ship> --salvo ahead`.
- [ ] At half hull bow, spine, bridge and tower still stand in most duels ([how to read them](components-and-strength.md#duels)).
- [ ] Every weapon and the engines have a sound; every missile leaves its line.
- [ ] The page is written, with new pictures and the duel table.
- [ ] `tools/check_all.ps1` ends with `done, 0 failed`, and the slowest view stays under 16.7 ms.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Zones of a great ship | 100 | 80 to 120, the most the game takes | user |
| Rounds of pictures while shaping | 8 | 5 to 15 | estimate |
| Build of a great ship | 1 to 3 min | | measured 2026-12-24: Victory 67 s |
| Picture round of 12 views | 16 s | | measured 2026-12-24 |
| All final checks | 6 min | 5 to 8 | measured 2026-12-24 |

## Data

Ids are lowercase with underscores and name the class: `vsd_victory_1`, `mc_cruiser`. The id is the folder name, the `type` of `ship.spawn` and the name in every tool.

## Commands

None. The tools run outside the game and use the commands of others, such as `ship.spawn` and `camera.set_view`.

## Queries and events

None.

## Performance

A great ship may have about 1.5 to 3.5 million triangles. The hardest view of any scene has to stay under 16.7 ms at 2560 × 1440.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Example still true | `python -X utf8 data/ships/vsd_victory_1/zones.py` | Exit 0 and no change in git |
| A new ship from nothing | The three commands of step 4 | The ship is built, shown, and `--salvo`, `--parts` and `duels.py` accept it |
| Tools run on any ship | `python -X utf8 tools/ship/pictures.py venator` | 12 pictures and 3 sheets |

## Build steps

1. [x] M3: Guide and tools taken from the work on four great ships.
2. M5: Build a ship by this guide in a new session, and correct the guide where it was not enough.

## Sources

- The user's requests of 2026-12-22 to 2026-12-24, quoted above in shortened form.
- [Fractalsponge, Victory-class Star Destroyer](https://fractalsponge.net/victory-class-star-destroyer-4k/), an example of a good reference page.
