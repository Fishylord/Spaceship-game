# Roadmap

Eleven milestones. Each ends in something that runs and a test it must pass. The order puts the riskiest question, whether a custom renderer can carry a Star Destroyer, near the front.

| Milestone | Delivers | Ends when |
| --- | --- | --- |
| [M0 Foundation](m0-foundation.md) | Build, reflection, command path, headless runner, MCP server, window, screenshot | Claude can start the game, send a command, read the result and see a screenshot |
| [M1 First flight](m1-first-flight.md) | One fighter with real mass, engines and flight computer; time control; inspector panel | With assist off, losing one of four engines turns the ship; a replay matches bit for bit |
| [M2 Renderer proof](m2-renderer-proof.md) | Grey 1,600 m hull, 135 instanced turrets, bolts, sun, ray-traced shadows, DLSS, and one hull section using continuous cluster detail levels | 60 fps at 1440p, the cluster test section shows no cracks or popping, and it looks good enough to continue with a custom engine |
| [M3 Dogfight](m3-dogfight.md) | Weapons, shields, damage, pilot AI, take and release control, HUD, sound | A duel can be won, lost, handed to AI and taken back mid-fight |
| [M4 Corvette](m4-corvette.md) | Turrets, fire control, power, heat, sensors, crew, component damage, ship files, ship inspector | Every engine and turret can be destroyed; a new ship loads with no code change |
| [M5 Capital ship](m5-capital-ship.md) | Full Star Destroyer, cluster detail levels, hull break-up, tactical view | R3 holds 60 fps with all guns firing |
| [M6 Fleet command](m6-fleet-command.md) | Formations, orders, planning timeline, squadrons, drones, captain and fleet AI | A planned three-group attack runs with ships arriving within 2 seconds of each other |
| [M7 Open space](m7-open-space.md) | Asteroid fields, debris, gravity, orbits, hyperdrive | R5 holds 60 fps with ticks averaging 4 ms or less; an orbit drifts under 1 m in 24 simulated hours |
| [M8 Planets](m8-planets.md) | Real-scale terrain, atmosphere, clouds, aerodynamics, ground-level combat | R6 and R7 hold 60 fps with no loading |
| [M9 Second setting](m9-second-setting.md) | Lunar cruiser, void shields, macrocannons, lances, torpedoes, warp drive | Both settings fight in one battle using only ship files and rule modules |
| [M10 Fidelity](m10-fidelity.md) | Materials, effects, audio, cinematic camera, optimisation | Every goal in the [vision](../00-foundation/vision.md#quality-bar) table is met |

## What depends on what

```text
M0 ─> M1 ─┬─> M2 ─┐
          └───────┴─> M3 ─> M4 ─> M5 ─> M6 ─┬─> M7 ─> M8 ─┬─> M10
                                            └─> M9 ───────┘
```

M9 does not need M7 or M8. If you want 40k ships before planets, swap them.

## Decision points

| When | Question | If the answer is no |
| --- | --- | --- |
| End of M1 | Does flying feel good with grey boxes? | Keep tuning; do not start M3 |
| End of M2 | Can the custom renderer carry the game? | Fix the named cause, or move only the renderer to Unreal |
| M5, stage B | Does light sampling with Ray Reconstruction look right and fit the budget? | Keep clustered lights |
| M5, stage E | Does Jolt behave with kilometre-long ships? | Our own contact handling for capital ships |
| M8, stage A | Is the exact-match terrain function fast enough? | Generate terrain on the CPU and upload it |

## How each milestone is run

1. Read the milestone document and the documents its tasks link to.
2. Build one stage. Write its tests first where the document gives them.
3. Pass the stage's check, then mark its steps done in their own documents.
4. Run the full test set and the benchmarks for every scene that exists so far. A slowdown over 5% is fixed before moving on.
5. Pass the exit test, save its replay and pictures, and note any changed decision in [decisions](../00-foundation/decisions.md).

The task list in each milestone is generated from the design documents by `python tools/check_docs.py --write`, so plan and design cannot drift apart. The same command rebuilds the progress board, `board/index.html`. No milestone has a date. Sizes will be known after M1, once there are real figures to judge by.
