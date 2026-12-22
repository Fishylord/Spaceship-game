# Decision log

Each decision states what was chosen, why, and what would change it. Add new ones at the end; never delete one, mark it replaced.

| Id | Decision | Why | Revisit if |
| --- | --- | --- | --- |
| D-001 | Custom engine assembled from libraries, not Unreal | Private game, one PC, space-first scenes, and AI works better on plain text code | The renderer proof (milestone M2) fails |
| D-002 | C++20, CMake with Ninja, MSVC from Visual Studio 2022 | NVRHI, Jolt and Streamline are all C++ | Never, in practice |
| D-003 | Direct3D 12 through NVRHI, with NVRHI's Vulkan backend kept compiling | Speed on an RTX 5080 should be about the same, so other things decide. Direct3D 12 needs nothing installed (its SDK is on the PC), its crash files can be opened by command-line tools and by Claude, and some DLSS frame generation features are not offered on Vulkan. Confirmed after the user asked, 2026-12-22 | A needed feature exists only on Vulkan. NVRHI keeps the switch to one module |
| D-004 | Jolt Physics, double precision, with its deterministic simulation setting on (the slower cross-platform option stays off) | Large worlds, repeatable results, MIT licence | Capital ships prove unstable: Jolt advises moving bodies of 0.1 to 10 m, and ours reach 5 km. Tested at M1 and M5; the fallback is our own contact handling for large ships |
| D-005 | EnTT for entities, with our own reflection on top | Fast, small, MIT licence | Reflection cannot cover a needed type |
| D-006 | One command path for player, AI, scripts and Claude | Makes the engine AI-first and replayable | Never |
| D-007 | 60 Hz fixed tick with interpolated rendering | Allows 4× speed in real time; swept tests cover fast shots | Low flight near terrain proves unstable |
| D-008 | Newtonian physics underneath, a flight computer on top | Real mass and inertia with handling that suits each setting | Never |
| D-009 | Published acceleration for travel, tuned acceleration for combat | A CR90 at its listed 2,100 G covers about 10 km in its first second | Never |
| D-010 | Ship size is true; Warhammer weapon ranges are compressed by one global setting | Lore ranges put both ships out of sight of each other | Playtest at M9 |
| D-011 | RmlUi for player screens, Dear ImGui and ImPlot for developer panels | Layouts are text files, so Claude can edit them and reload them live | RmlUi cannot reach the needed quality |
| D-012 | Luau for scenarios, missions and tactics; C++ for hot loops | Text, sandboxed, reloads live | Determinism problems |
| D-013 | Planets are real scale, seamless from orbit to ground | 64-bit positions make it possible | Terrain streaming cannot hold the floor frame rate |
| D-014 | The camera never affects the simulation | Keeps replays and tests valid | Never |
| D-015 | Text sources for everything; Blender models built by script | Claude can create and change ships without a mouse | A hull needs hand sculpting; then the .blend file is stored beside its recipe |
| D-016 | Slang as the shader language | Runs on both Direct3D 12 and Vulkan, reflects its own bindings, text files reload live | Slang blocks a needed shader feature |
| D-017 | Visibility buffer, resolved to a G-buffer | Very dense hulls cost little overdraw; one lighting path for ships and planets | M2 shows the resolve pass is too slow |
| D-018 | ReSTIR DI (RTXDI) for local lights with DLSS Ray Reconstruction as the only denoiser; clustered lights until M5 | Thousands of moving bolt and explosion lights with shadows | The M5 test fails on image quality or time |
| D-019 | A small Python MCP server with about eight general tools, connected to the game over a local pipe | The server survives game restarts, and a few general tools cost Claude less than hundreds of specific ones. Standard library only, so there is nothing to install | The pipe is too slow for screenshots, or the protocol grows past what one file can hold |
| D-020 | The simulation owns position and velocity in 64-bit and integrates them itself; Jolt handles contacts and collision queries | Jolt keeps velocity in 32-bit even in double-precision builds. Tested over 24 hours in a 400 km orbit: about 4 km of drift with 32-bit velocity, 0.08 m with 64-bit | Never |
| D-021 | Jolt's defaults for speed cap (500 m/s) and damping (0.05) are always overridden | Left alone, they would slow every ship and cap its speed without warning | Never |
| D-022 | Planets and moons spin but stay in place; one body pulls on a ship at a time | Simple, stable, and exact enough for combat | A scenario needs moving planets |
| D-023 | Physics runs in local regions, each with a 64-bit anchor | Jolt's first collision pass uses 32-bit positions, which step by 16 km at Earth's distance from the sun | Never |
| D-024 | One weapon id list and one ship strength table, in baselines and defence-damage | Two spellings and two gun counts had already appeared in the first draft | Never |
| D-025 | Ships are divided in 3D: zones (what breaks), components (what works), parts (how they fail) | The user asked for blocks in three dimensions instead of slices along the hull. A break can now run in any direction, fire and crew spread naturally, and joints are found from touching faces, so there is nothing extra to write | Fights get longer or shorter by over 15% and tuning cannot fix it |
| D-026 | Turning comes from the main engines: reverse thrust and swinging nozzles, by where they sit. Small thrusters only add a tenth | The user asked for this logic after the first flight: engines spread wide turn a ship left and right, stacked high up and down | It makes a ship unplayable that balancing values cannot fix |
| D-027 | Models are written to our own mesh file, not glTF | It holds exactly what the renderer needs, including openness, glow and turret places, and loads with one copy. Nothing outside our tools reads it | A model has to come from or go to another program |
| D-028 | Guns are helped by odds, not by lock-on: a probability area from both ships' motion, and a key to switch it off | The user asked for a computer that calculates, not an aim bot | The user finds hitting too easy or too hard and values cannot fix it |
| D-029 | M2 keeps forward drawing with 4× MSAA; the visibility buffer waits | The worst view takes 4.6 ms of 16.7 at 2560 × 1440 without upscaling, so it is not needed yet | A view goes over 12 ms, or cluster detail is started |
| D-030 | One solid shape per ship, built with its model and measured against it, serves shots, collisions, aiming, distant drawing and the component view | The user found that hits did not match the visible ship: three hand-made shapes had drifted apart | A ship needs so many bodies that collisions show up in the frame time |
| D-031 | A shield is a net: it rips where it is hit and heals, on top of the energy of each side | The user asked for it: steady fire on one spot should reach the armour, and wide salvos should drain more but rip less | Fights are decided by one lucky hole and values cannot fix it |
| D-032 | On ships with turrets the mouse points the turrets and the keys steer. Every turret shows its own ring | The user wants to look round and see where each turret aims, how far it has turned and when it is loaded | Steering great ships by keys feels wrong after the first captain controls |
| D-033 | Each turret has two tables of 72 directions, made with the model: how low a shot is free, how low the barrels are | Exact enough that no turret hit its own ship in 12,000 shots, small enough to read in one step, and a last exact look before firing covers the rest | Ships lose parts that open or block arcs |
