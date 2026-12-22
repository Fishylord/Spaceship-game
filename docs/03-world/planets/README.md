# Planets

| Document | Covers |
| --- | --- |
| [terrain](terrain.md) | Real-scale cube-sphere ground, one height function for drawing and physics, craters, bases |
| [atmosphere-rendering](atmosphere-rendering.md) | Sky, aerial perspective and sunlight from ground to orbit |
| [clouds-and-weather](clouds-and-weather.md) | Clouds, wind, storms, lightning and sensor cover |
| [atmospheric-flight](atmospheric-flight.md) | Air density, drag, lift, heating, crash and landing |
| [ground-level-combat](ground-level-combat.md) | Low flying, ground defences, strafing, bombing, bombardment, blast and dust |

Terrain and air are physics first (in `sim`) and pictures second (in `engine`). Both read the same planet file.
