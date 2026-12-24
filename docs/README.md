# Master document

A private spaceship simulator. Star Wars and Warhammer 40k ships at real size, with every engine, gun and turret simulated, in our own engine, built so that Claude can operate every part of it.

## Where to start

| You want to | Read |
| --- | --- |
| Understand the aim and the limits | [Vision](00-foundation/vision.md) |
| Understand how it all fits together | [Architecture](00-foundation/architecture.md), then [decisions](00-foundation/decisions.md) |
| See what gets built and when | [Roadmap](06-roadmap/README.md) |
| Know how you will play it | [Control](04-control/README.md) |
| Build a new ship | [Building a new ship](05-content/new-ship/README.md) |
| Change a ship | [Ship file format](05-content/ship-file-format.md) |
| Find a command | [Command catalogue](01-engine/ai-access/command-catalogue.md) |
| Know the shared numbers | [Baselines](00-foundation/baselines.md), [strength table](02-simulation/defence-damage/README.md#master-strength-table) |

## Your questions, and where they are answered

| Topic | Document |
| --- | --- |
| Rotation, inertia, mass, losing parts | [Rigid body and inertia](02-simulation/flight/rigid-body-and-inertia.md) |
| Engine strength, thrusters, movement | [Propulsion](02-simulation/flight/propulsion.md), [flight computer](02-simulation/flight/flight-computer.md), [handling profiles](02-simulation/flight/handling-profiles.md) |
| How a ship is divided: zones, components, parts | [Zones, components and parts](02-simulation/defence-damage/ship-structure.md) |
| Every gun and turret | [Aiming and arcs](02-simulation/weapons/turrets/aiming-and-arcs.md), [fire control](02-simulation/weapons/turrets/fire-control.md) |
| Asteroids | [Asteroids](03-world/space/asteroids.md) |
| Gravity and orbits | [Gravity and orbits](03-world/space/gravity-and-orbits.md) |
| Planets and fighting in atmosphere | [Terrain](03-world/planets/terrain.md), [atmospheric flight](03-world/planets/atmospheric-flight.md) |
| Fighting close to the ground | [Ground-level combat](03-world/planets/ground-level-combat.md) |
| When AI fights and when you jump in | [Taking and releasing control](04-control/taking-and-releasing-control.md) |
| Simulation speed, pause, rewind | [Time control](04-control/time-control.md) |
| Flying fighters, capital ships, drones | [Fighters](04-control/piloting/flying-fighters.md), [capital ships](04-control/piloting/flying-capital-ships.md), [squadrons and drones](04-control/fleet/squadrons-and-drones.md) |
| Planning where ships meet and coordinate | [Battle planning](04-control/fleet/battle-planning.md), [planning view](04-control/ui/planning-view.md) |
| Fleet orientations and layouts | [Formations](04-control/fleet/formations.md) |
| How Claude works with the engine | [AI access](01-engine/ai-access/README.md) |
| Keeping it fast and beautiful | [Rendering performance](01-engine/rendering/performance.md) |

## Map

```text
docs/
  00-foundation/            the rules everything else follows
    vision.md  architecture.md  conventions.md  baselines.md  decisions.md  doc-standard.md

  01-engine/
    core/                   app-loop-and-jobs  entities-and-reflection  determinism-and-replay
                            build-and-hot-reload  scripting
    ai-access/              command-system  mcp-server  observation  testing
                            command-catalogue (generated)
    rendering/              renderer-architecture  materials  post-and-upscaling  performance
      geometry/             cluster-lod  instancing-and-turrets
      lighting/             sun-and-shadows  many-lights
      effects/              weapon-fire  explosions-and-debris  engines-and-shields
    audio.md

  02-simulation/
    flight/                 rigid-body-and-inertia  propulsion  flight-computer  handling-profiles
    ship-systems/           power-and-heat  sensors  ftl  crew-and-repair
    weapons/                projectiles  beams-and-ion  guided-weapons  point-defence
      turrets/              aiming-and-arcs  fire-control
    defence-damage/         ship-structure  armour-and-penetration  component-damage  hull-breakup
      shields/              deflector  void

  03-world/
    space/                  scale-and-frames  gravity-and-orbits  asteroids  debris
    planets/                terrain  atmosphere-rendering  clouds-and-weather
                            atmospheric-flight  ground-level-combat

  04-control/
    taking-and-releasing-control.md  time-control.md
    piloting/               input-and-bindings  flying-fighters  flying-capital-ships  camera
    fleet/                  formations  orders  battle-planning  squadrons-and-drones
    ai/                     pilot-ai  captain-ai  fleet-ai  tuning
    ui/                     ui-framework  hud  tactical-view  planning-view  ship-inspector

  05-content/
    ship-file-format.md
    new-ship/               workflow  references-and-shape  turrets-and-weapons  components-and-strength  checking-and-merging
    asset-pipeline/         blender-recipes  adding-a-ship  textures
    ships/star-wars/        x-wing  tie-fighter  millennium-falcon  cr90-corvette  star-destroyer  mon-calamari-cruiser  venator  victory-star-destroyer
    ships/warhammer-40k/    fury-interceptor  sword-frigate  lunar-cruiser

  06-roadmap/               one document per milestone, m0 to m10
```

Each folder also has a `README.md` index.

## How sure is any of this?

Nothing here has been built or run yet. Values marked *listed* come from a named source. Values marked *estimate* or *tuned* are starting guesses. A few were checked with small test calculations: orbit drift, spinning ships, thrust sharing and fight lengths. Frame times, memory sizes and tick times are budgets to aim for, not measurements.

After changing any document, run `python tools/check_docs.py --write`. It checks links, names, required sections and examples, then rebuilds the command catalogue, the roadmap task lists, the zone tables and the progress board.

**Progress board:** open `board/index.html` in a browser. It has one card per document, with what is built, what is next and what it looks like. Nothing is typed into it; it reads the build steps of these documents. A board left open refreshes itself within 10 seconds of the command above.
