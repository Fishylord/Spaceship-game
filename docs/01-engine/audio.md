---
title: Audio
area: 01-engine
milestones: [M3, M5, M8, M10]
depends_on: [00-foundation/architecture.md, 04-control/time-control.md]
status: draft
---

## Summary

Audio uses **miniaudio 0.11.26**, with our own event-to-voice layer on top. In vacuum, sound is presented as a cockpit simulation or a stylised exterior mix; in atmosphere it obeys distance, delay and Mach effects. All original sounds are synthesised from text recipes, and audio only reads the simulation.

## Design

### Library

miniaudio is one C file, public domain or MIT-0, with a mixer, a node graph, filters and 3D spatialisation, all of which Claude can read and change. Version 0.11.26 was released on 31 October 2026. FMOD and Wwise are not used: their content lives in authoring tools rather than text. Steam Audio would add head-related filtering and occlusion, which space does not need; revisit if headphone positioning proves poor.

### Pipeline

```text
sim events + snapshot -> emitter table -> grouping -> priority -> voices -> buses -> output
```

Buses: `weapons`, `engines`, `impacts`, `world`, `cockpit`, `alerts`, `radio`, `music`, `ui`. Each has gain, low-pass and a limiter; `alerts` and `radio` duck the rest.

### Sound in space

| Mode | What is heard |
| --- | --- |
| `cockpit` (default when piloting) | own ship through the hull; other objects as the flight computer's synthetic cues, placed in 3D, no delay |
| `exterior` | stylised sound with distance low-pass and attenuation, no delay |
| `silent` | hull contact and interface only |

A hit on your own ship is always a structural sound from the hit point. The listener is the camera, so mode and camera change what is heard, never what happens.

### Engines by size

Each engine group is layers driven by throttle, spool and damage.

| Layer | 12 m fighter | 5 km cruiser |
| --- | --- | --- |
| Fundamental | 80 to 400 Hz tone, fast pitch response | 20 to 60 Hz rumble |
| Body | filtered noise, 1 to 3 kHz | broad low noise with slow beating |
| Detail | turbine whine, thruster puffs | hull groans, distant machinery |
| Response | 0.1 s | 3 s |
| Emitters | one per ship, per nozzle when very close | several along the hull, 100 m or more apart |

Large ships are line or area sources: gain is taken from the nearest point on the hull, so flying along a cruiser never leaves it silent.

### Thousands of shots

Scene R4 can fire a few thousand shots a second. Rules:

1. Events with the same sound class are clustered by direction and distance from the listener in 50 ms windows. A cluster of n plays one "volley" variant with gain proportional to the square root of n and random timing inside it.
2. Priority = base class weight × estimated loudness × relevance (own ship 4, targeting own ship 2, on screen 1.2).
3. Hard limits per class; beyond them sounds are folded into a continuous battle bed whose level follows the event rate.
4. A voice that loses keeps a silent position ("virtual") and may return.
5. Each class has at least 6 seeded variants with ±6% pitch.

### Atmosphere

Density from the [atmosphere](../03-world/planets/atmosphere-rendering.md) model blends between space presentation and air. In air: delay = distance / speed of sound (about 343 m/s at sea level), Doppler from relative speed, high-frequency loss with distance, ground reflection below 30 m. A supersonic ship emits a sonic boom when its Mach cone sweeps the listener; the boom is found from the ship's position history, two sharp pulses spaced by ship length. Wind noise follows dynamic pressure.

### Alerts and radio

Alerts are tones with fixed meaning and priority (missile lock, shield down, hull breach, collision). Radio chatter is built from events: `order.accepted`, `ship.destroyed`, `weapon.missile_launched`. Lines are text templates with a speaker, spoken through a band-pass and crackle chain; voices start as subtitles with coded beeps. Offline text-to-speech for original voices is a later option. No film or game audio and no imitation of actors.

### Music

Game states (`calm`, `tension`, `combat`, `victory`, `defeat`) drive stems that fade on bar lines. Music is user-supplied files in `data/audio/music/`; the engine ships none.

### Time scale

| Time scale | Behaviour |
| --- | --- |
| Paused or stepping | world buses freeze; interface stays |
| 0.1× to 0.5× | world sounds pitched by max(scale, 0.25); alerts and radio at normal pitch |
| 1× | normal |
| 2× to 4× | normal pitch, shots clustered harder |
| Above 4× up to 16× | no per-shot sounds; battle bed, engines and alerts only |
| Rewind | flush world voices |

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Sample rate | 48 kHz, stereo | 48 to 96 | estimate |
| Device block | 10 ms | 5 to 20 ms | estimate |
| Real voices | 96 | 32 to 256 | estimate |
| Tracked emitters | 2,048 | 512 to 8,192 | estimate |
| Cluster window | 50 ms | 20 to 100 | tuned |
| Per-class voices | 8 | 2 to 24 | tuned |
| Speed of sound at sea level | 343 m/s | from atmosphere model | from memory |

## Data

A recipe is a small synthesis patch, rendered to a cached WAV at build time.

```json
{ "id": "turbolaser_heavy_fire", "length_s": 1.4, "variants": 6, "seed": 3,
  "layers": [
    { "src": "sine", "freq_hz": [900, 60], "sweep_s": 0.5, "env": { "a_s": 0.002, "d_s": 0.5 }, "gain": 0.8 },
    { "src": "noise", "filter": { "type": "bandpass", "freq_hz": [4000, 300], "q": 1.2 }, "env": { "a_s": 0.001, "d_s": 0.9 }, "gain": 0.5 },
    { "src": "sine", "freq_hz": [55, 35], "env": { "a_s": 0.01, "d_s": 1.2 }, "gain": 0.7 } ],
  "post": [ { "fx": "saturate", "drive": 1.6 }, { "fx": "reverb", "size": 0.3, "mix": 0.15 } ] }
```

Starting set: fighter cannon (fast downward saw chirp plus click), ion cannon (ring-modulated tone with crackle), torpedo (noise whoosh with rising tone), shield hit (filtered bell partials), armour hit (noise burst with metallic resonances), explosion (brown noise with sub drop), lance (sustained detuned saws), macrocannon (double thump). Entity components: `AudioEmitter { sound_class, offset_m, size_m }`, kept in the engine, never in `sim`.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `audio.set_mix` | `bus`, `gain_frac` | Sets a bus volume |
| `audio.set_mode` | `mode` (`auto`, `cockpit`, `exterior`, `silent`) | Chooses the space presentation |
| `audio.play` | `sound_id`, `at?`, `gain_frac?` | Plays a sound for testing |
| `audio.set_music` | `state`, `track?` | Overrides the music state |
| `audio.render_recipe` | `sound_id`, `variant?` | Rebuilds a sound and returns its file path and levels |
| `audio.capture` | `duration_s`, `path` | Records the final mix to WAV |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/audio/voices` | active voices with class, priority, gain |
| `/audio/buses` | gains and peak levels |
| `/audio/stats` | emitters, clusters, dropped, callback time |
| `audio.underrun` | tick, block duration |

Claude cannot hear. It checks sound through these queries, captured WAV levels and spectrograms; taste is the user's call.

## Performance

In R4: mixing under 1.5 ms of each 10 ms block on one thread, grouping under 0.3 ms per frame, sound memory under 256 MB. The audio callback allocates nothing and takes no locks; it reads a lock-free command queue.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| No simulation effect | run a scenario with audio on and off | identical state hashes |
| Voice limit | 5,000 shot events in 1 s | at most 96 voices, no clipping above 0 dBFS |
| Priority | missile alert during R4 | alert always has a voice |
| Delay | gun at 3,430 m in air | onset 10.0 s ± 0.1 s |
| Boom | pass at Mach 1.5 | one boom within 0.2 s of predicted time |
| Stability | R4 for 10 min | zero underruns |
| Recipes | render twice | identical files |

## Build steps

1. M3: device, buses, `audio.play`, weapon and impact recipes, priority.
2. M3: alerts and cockpit mode.
3. M5: clustering, battle bed, capital engine layers, time-scale rules.
4. M8: air effects, delay, sonic boom.
5. M10: radio voices, music states, final mix.

## Open questions

- Should the exterior view default to stylised sound or silence? The user's taste.

## Sources

- [miniaudio README](https://github.com/mackron/miniaudio) and [change log](https://github.com/mackron/miniaudio/blob/master/CHANGES.md)
- [Steam Audio licence](https://github.com/ValveSoftware/steam-audio/blob/master/LICENSE.md)
- FMOD and Wwise workflow, and the speed of sound: from memory
