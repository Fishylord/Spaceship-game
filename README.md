# Spaceship Game

A private spaceship simulation on its own engine: every engine, gun and turret simulated, and everything operable by Claude.

- **What it will be, and how:** [master documents](docs/README.md)
- **How far it is:** the [roadmap](docs/06-roadmap/README.md), or the board in `board/index.html` (`python tools/check_docs.py --write` refreshes both)

## Build and run

```powershell
tools\bootstrap.ps1            # once on a new PC: fetches the library manager
tools\dev.ps1                  # builds; the first time also builds the libraries, about 7 minutes
C:\b\ssg\dev\bin\game.exe      # F1 hides the panels
tools\check.ps1                # builds, runs every test and prints one summary, about 25 seconds
```

If PowerShell refuses to run scripts, put `powershell -ExecutionPolicy Bypass -File` in front.

## With Claude

Open this folder in Claude Code and approve the `ssg` server when asked. Claude can then start the game, look at it, change it and rebuild it. Files in `data/` and `shaders/` apply to the running game as soon as they are saved.

## Folders

| Folder | Holds |
| --- | --- |
| `base` | Maths, files, jobs, random numbers, reflection |
| `sim` | The simulated world. No graphics, windows or real time |
| `access` | Commands, queries, undo, scripts, replay and the pipe that Claude uses |
| `engine` | Window, Direct3D 12, shaders, panels |
| `game`, `headless`, `tests` | The three programs |
| `data`, `shaders` | Ship files, scenarios, shaders |
| `tools` | Build, checks, MCP server |
| `runs` | Logs, screenshots and snapshots, not in git |
