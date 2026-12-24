---
title: Checking and merging a new ship
area: 05-content/new-ship
milestones: [M3, M5]
depends_on: [01-engine/ai-access/testing.md, 00-foundation/doc-standard.md]
status: draft
---

## Summary

Check in small rounds while you build: change, build, take the same pictures, compare. At the end run everything once, write the page, and ask before merging. The second half of this page lists the mistakes that cost the most time, so that nobody makes them again.

## Design

### A round

```powershell
powershell -ExecutionPolicy Bypass -File tools/models.ps1 vsd_victory_1
```

```powershell
python -X utf8 tools/ship/pictures.py vsd_victory_1 --tag r1
```

The build prints triangles, average arc and the fit. The pictures land in `runs/screenshots/<ship>/`, with sheets of four. Look at the sheets, then at single pictures of what you changed.

![a round of pictures](../../images/checking-and-merging/2026-12-24%20a%20round%20of%20pictures.png)

*2026-12-24: the first sheet of a round, here of the Venator. Every ship has these views without preparing anything.*

- Name only the views you need while you work on one part: `pictures.py <ship> dome nose --tag r2`.
- `--flip` lights the belly, `--turn` the bow or stern. Never judge a part that lies in the dark.
- `--doors open`, `--parts` and `--salvo` show the rest.
- Enlarge a piece to compare it with the reference:

```powershell
powershell -ExecutionPolicy Bypass -File tools/ship/sheet.ps1 -Out runs/piece.png -Pictures runs/screenshots/vsd_victory_1/r1_hero.png -Crop 600,200,480,270
```

- For every view write down what differs from the reference: missing, moved, too large, stands out too far, too busy, too calm. Fix the largest first. Then go round the whole ship again, since a fix on one side is often wrong from the other.
- Send the user a sheet now and then, before it is finished. Early words from them are worth more than another round.

### Before merging

1. Build the model once more, and run its `zones.py`; git must show no change you did not mean.
2. Add the ship where lists name ships: the count in `tests/test_flight.cpp`, the types in `tests/test_turrets.cpp`, views in `tools/bench.py`, the tables in the two `README.md` files under `docs/05-content/ships/`, and the map in `docs/README.md`.
3. Write a test for each new mechanic. Switch the mechanic off once and see the test fail; a test that cannot fail proves nothing.
4. Run the [duels](components-and-strength.md#duels) on the final state.
5. Write the page like [the Victory's](../ships/star-wars/victory-star-destroyer.md), with pictures in `docs/images/<page>/<date> <caption>.png`. New choices that later ships must follow become [decisions](../../00-foundation/decisions.md).
6. Fill the tables, the roadmap and the progress board:

```powershell
python -X utf8 tools/check_docs.py --write
```

7. Run everything. It takes about six minutes, so run it in the background; do not touch sources while it builds:

```powershell
powershell -ExecutionPolicy Bypass -File tools/check_all.ps1
```

The last line must be `done, 0 failed`. If frame times are suddenly twice as long, look at `nvidia-smi` before you blame your change: the user's own game or another session may be using the card. Say so in the report, and measure again later.

### Branches

- The main folder belongs to the user, who may be playing from it. Work in a worktree under `.claude/worktrees/`; it builds into a folder of its own.
- A fresh worktree has no `model.mesh` files. Copy them from the main folder, or build all with `tools/models.ps1`.
- Other sessions work at the same time. Tell them before you touch the main folder and after, and ask which files they are changing. Shared files that clash: `sounds.json`, `weapons.json`, `decisions.md`, `sim/pilot.cpp`.
- Commit small, on the branch. No bare `git stash`, since all worktrees share one.
- The repository is on GitHub and public. Push only when the user asks. No personal details, no reference pictures of others and no recordings belong in it.
- Stop only programs you started, by their id. Any other `game.exe` is the user's.
- Game windows open on the second monitor, never on the main one. The picture tools open none.

### Merging

Only after the user says yes, for this branch:

1. Merge `main` into the branch, solve clashes there (decision numbers often clash), and run the checks again.
2. In the main folder: `git merge --ff-only <branch>`.
3. Copy the new `model.mesh` files over.
4. Build dev and release there. If the user's game is running, its file cannot be replaced: rename `game.exe` to `game.running-1.exe` first and leave the program alone.
5. Run `check_docs.py --write` there. The progress board is not in git, so it stays old otherwise.
6. Run a few tests there, tell the user what they can now see and how, and tell the other session.

### Mistakes made before

| What went wrong | What to do instead |
| --- | --- |
| Outline right, but swellings far too fat | Check with grazing views how far things stand out |
| Every second reference picture was blank on the sheet, and nobody noticed | Wait until pictures are decoded and painted; count them |
| Strength was moved from outer parts to the core | Add to the core and raise the total |
| More structure in the bridge did not save it | Half of all guns aimed at it. Look at why a part falls before raising numbers |
| Hatches opened at the start, or swung into the hull | Take pictures right after the ship appears, shut, and open |
| Dark patches where plates should be | The four corners of the face do not lie in one plane. Let width and height shrink together, or split the face |
| Curved leaves lost their corners in the solid shape | Keep each body convex |
| Hull showed through engine bells | Leave holes for the bells, and look in from behind |
| Lamps shone through the hull | Shorter reach, further from walls |
| Missiles got a higher turn rate and flew as before | More thrust and side jets |
| Both sides had tubes, but one fired first until empty | Sides take turns; watch a whole salvo |
| Faster torpedoes slipped past the defence test | Lower their health, keep the test strict |
| Duels were run on a half finished model | Run them again on the last state, then write the table |
| A ship was missing from the turret test for two merges | Go through the list in "Before merging" one by one |
| A tool reported "won 0, lost 0" though nothing had run | A check must fail when it has nothing to check |
| A figure in a page was out of date | Take figures for pages from a fresh run, never from memory |

### Reporting

Say in plain words what is new and what the user can try, with the key to press. Then what is not as wished or not tested. Give duel results as they are. Ask for the merge in one question at the end.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Slowest view | 16.7 ms | | [vision](../../00-foundation/vision.md#quality-bar) |
| Size of the pictures in the frame time run | 2560 × 1440 | | user's screen |
| Fights for a duel table | 8 for each pair | 8 or more | tuned |

## Data

A full run as `runs/logs/check_all.txt` shows it. A step after a change of C++ takes longer, since it builds:

```text
0105179 2026-12-24T11:42:22
dev exit 0, 85 s, runs\logs\check_dev.txt
release exit 0, 19 s, runs\logs\check_release.txt
debug exit 0, 169 s, runs\logs\check_debug.txt
bench exit 0, 85 s, runs\logs\check_bench.txt
done, 0 failed
```

## Commands

None.

## Queries and events

None.

## Performance

The frame time run needs the graphics card for itself. Builds, checks and duels each use all cores; run them one after the other.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Everything | `tools/check_all.ps1` | Last line `done, 0 failed` |
| Pages | `tools/check_docs.py` | 0 errors |

## Build steps

1. [x] M3: One command for all final checks, and the list of earlier mistakes.
2. M5: A picture test that compares each ship with approved pictures and shows what changed.

## Sources

- Work on the Venator, Star Destroyer, Mon Calamari cruiser and Victory, 2026-12-23 and 2026-12-24.
