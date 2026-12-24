---
title: Audio
area: 01-engine
milestones: [M3, M5, M8, M10]
depends_on: [00-foundation/architecture.md, 04-control/time-control.md]
status: draft
---

## Summary

Audio uses our own small mixer on **WASAPI**, the sound system of Windows, with our own event-to-voice layer on top. In vacuum, sound is presented as a cockpit simulation or a stylised exterior mix; in atmosphere it obeys distance, delay and Mach effects. All original sounds are synthesised from text recipes, and audio only reads the simulation.

## Design

### What is built now

| Part | Where | What it does |
| --- | --- | --- |
| Recipes | `data/audio/sounds.json` | 48 sounds as text: layers of recordings, tones and noise. One without layers is silent until it has a recording. Also which weapon, hit, engine and alert uses which, and the mix. Saving the file changes the sounds in the running game |
| Synthesis | `engine/synth.cpp` | Makes the samples when the game starts, in about half a second on four threads. All come out equally loud; loops have no seam |
| Recordings | `engine/recordings.cpp` | WAV, MP3, FLAC and M4A, decoded by Windows. `data/audio/recordings` holds real recordings that recipes cut, slow down and layer; its README says where each is from |
| Own clips | [`data/audio/own`](../../data/audio/own/README.md) | A file named like a sound, such as `turbolaser_heavy 1.wav`, takes its place while the game runs |
| Mixer | `engine/mixer.cpp` | 96 voices, four buses, slow motion, a limiter that sees 1.3 ms ahead. Alerts turn the rest down to 55% |
| Output | `engine/sound_output.cpp` | WASAPI, about 30 ms behind the picture. Follows the device chosen in Windows. Without speakers it runs by the clock, so that a mix can still be recorded |
| Choice | `engine/sounds.cpp` | Turns muzzle flashes, hits, bursts, engines, missiles and events into voices |

- **Loudness.** `1 / (1 + (d / reach)^1.4)`. Each sound has its own `reach_m`: 150 m for a fighter's laser, 7 km for the end of a great ship. The own ship counts as 2.5 times nearer. High tones fade first.
- **Passing by.** Pitch follows the speed towards the listener, as if sound travelled at 700 m/s: strong enough to hear a TIE go past.
- **Too many.** Guns of one ship that fire in the same frame are one fuller sound. Each sound has a limit (`most`); the weakest gives way. What is left out feeds a distant rumble of battle.
- **Great ships** are heard from their nearest part, drawn a third of the way towards their engines.
- **Alerts:** missile coming (faster as it comes nearer), locked, lock lost, shield side down, shield torn, hull below 35%, part lost, guns empty, own missile struck, hangar.
- **Pause, ship viewer, minimised window:** silent, except alerts.

The player opens the sound screen with `F2` and turns sound off with `F3`. The choices are kept in `runs/settings/sound.json`. Tests and games without a window are silent: they make no samples until something asks to play or record.

The rest of this chapter also holds the plan for later: air, sonic booms, radio, music.

### Library

| Option | For | Against | Verdict |
| --- | --- | --- | --- |
| Own mixer on WASAPI | Nothing to download; every part can be read, tested and recorded; 600 lines | We look after it ourselves | **Chosen** |
| miniaudio | One C file, mixer, filters, 3D | A dependency whose node graph and 3D we would replace anyway | Was the plan |
| FMOD, Wwise | Strong tools | Content lives in authoring programs, not in text | No |

Steam Audio would add head-related filtering and occlusion, which space does not need; revisit if headphone positioning proves poor.

### Pipeline

```text
sim events + snapshot -> emitter table -> grouping -> priority -> voices -> buses -> output
```

Buses: `weapons`, `impacts`, `engines` and `alerts`; `radio` and `music` come later. `alerts` turns the rest down.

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

Alerts are tones with fixed meaning and priority (missile lock, shield down, hull breach, collision). Radio chatter is built from events: `order.accepted`, `ship.destroyed`, `missile.launched`. Lines are text templates with a speaker, spoken through a band-pass and crackle chain; voices start as subtitles with coded beeps. Offline text-to-speech for original voices is a later option. No film or game audio and no imitation of actors.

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

A recipe is a small synthesis patch.

```json
{ "laser_tie": {"bus": "weapons", "reach_m": 150, "gain": 1, "most": 8, "variants": 4, "length_s": 0.5, "drive": 2.2, "echo": {"size": 0.12, "mix": 0.18}, "layers": [
  {"src": "square", "freq_hz": [3600, 430], "sweep_s": 0.17, "voices": 2, "fm": {"ratio": 2.03, "depth": 3.2, "d": 0.1}, "env": {"a": 0.001, "d": 0.26}, "filter": {"type": "band", "freq_hz": [4200, 1100]}, "gain": 0.6}]} }
```

| Setting of a layer | Meaning |
| --- | --- |
| `src` | `sine`, `saw`, `square`, `noise`, `brown` (deep noise), `crackle`, `metal` (a struck plate) |
| `freq_hz`, `sweep_s` | One pitch, or from and to |
| `env` | Seconds to rise `a`, stay `h` and fall `d` |
| `fm`, `am`, `wobble` | Rougher tone, beating loudness, wavering pitch |
| `filter` | `low`, `band` or `high`, with its own sweep |
| `voices`, `spread` | Several of the same, slightly out of tune |

A `file` layer has `takes`, a list of files with a start in seconds, one for each variant, and `speed`: below 1 is deeper and longer. Each recording is first made equally loud, so `gain` says how strong the layer is. Two more settings:

- `cable`: sends the recording along a steel cable, where high notes run faster than low ones. A knock arrives as a falling note, which is how the film blasters were made. `stages` is the length, `stiff` how deep the note falls, `echoes` and `kept` the way to the far end and back.
- `grains`: weaves an endless loop from a short stretch, such as one elephant call: `from_s`, `to_s`, `size_s` of each piece, `spread` in semitones.

| Sound | Made of |
| --- | --- |
| Turbolasers | A 175 mm gun slowed to about two thirds, a deeper copy below it, a tank gun's crack, a Bofors shot along a cable |
| Ion cannons | The 175 mm gun without its crack, struck metal and a tank shot along long cables |
| X-wing, TIE and quad cannons | Tank and Bofors shots, whole and along two uneven cables; the TIE's are higher and harder |
| Star Destroyer, Mon Calamari cruiser | A submarine's air conditioning slowed to half or less, over a slowed rocket launch |
| TIE | An elephant and cars on a wet road, as in the film |
| X-wing, Falcon | A Vampire jet passing, over a rocket launch |

Making all sounds takes about a second. The 40k guns and engines are still silent.

**Guns and engines come from recordings only.** The first version made them from tones; the user found them artificial, one-dimensional and "techno", and the engines like drones, so all of those are gone (D-053). The film sounds began as recordings too: struck cables, an elephant and cars on a wet road, a slowed air conditioner. No film or game recording is downloaded or shipped; the player can add their own clips.

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `audio.set_mix` | `bus`, `gain_frac` | How loud everything (`master`) or one bus is; kept |
| `audio.set_mute` | `on?` | Sound off or on; switches over without `on` |
| `audio.set_mode` | `mode` (`auto`, `cockpit`, `exterior`, `silent`) | Chooses the space presentation; kept |
| `audio.play` | `sound_id`, `at?`, `gain_frac?` | Plays a sound to try it |
| `audio.render_recipe` | `sound_id`, `variant?` | Makes one sound, returns its WAV file and levels |
| `audio.capture` | `duration_s?`, `path?` | Records what is heard to WAV, also without speakers |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/audio/voices` | active voices with class, priority, gain |
| `/audio` | device, volumes, peaks, mode, mistakes in the recipes |
| `/audio/stats` | voices playing, played and dropped, time to mix 10 ms, times the speakers ran dry |
| `audio.captured` | file, peak, loudness, shares of low, middle and high tones |

Claude cannot hear. It checks sound through these queries, captured WAV levels and pictures from `tools/sound_sheet.py`; taste is the user's call.

## Performance

In R4: mixing under 1.5 ms of each 10 ms block on one thread, grouping under 0.3 ms per frame, sound memory under 256 MB. The audio callback allocates nothing and takes no locks; it reads a lock-free command queue.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Recipes (`tests/test_sound.cpp`) | every sound, twice | identical, equally loud, no seam in loops, every weapon has one; ships without their own engine sound use `other` |
| Voice limit | 96 voices at full level | never above 0 dBFS, each ends by itself |
| Hearing | places round a listener | fades with distance, right side, pitch rises and falls in passing |
| Output | the computer's own speakers, with silence | no more than 3 gaps in 0.6 s |
| Window (`tools/test_graphics.py --window`) | the real game, muted | sounds made, under 2 ms to mix 10 ms |
| No simulation effect | sound reads the same copy of the state as the picture | nothing to write to |
| Delay | gun at 3,430 m in air | onset 10.0 s ± 0.1 s |
| Boom | pass at Mach 1.5 | one boom within 0.2 s of predicted time |
| Stability | R4 for 10 min | zero underruns |

## Build steps

1. [x] M3: device, buses, `audio.play`, weapon and impact recipes, priority.
2. [x] M3: alerts and cockpit mode.
3. [~] M5: clustering, battle bed, capital engine layers, time-scale rules. Built in M3 in a simple form: salvos, one far rumble, loops for great ships, slow motion.
4. M8: air effects, delay, sonic boom.
5. M10: radio voices, music states, final mix.

## Open questions

- Should the exterior view default to stylised sound or silence? The user's taste.

## Sources

- [miniaudio README](https://github.com/mackron/miniaudio), looked at for the comparison
- [Steam Audio licence](https://github.com/ValveSoftware/steam-audio/blob/master/LICENSE.md)
- FMOD and Wwise workflow, and the speed of sound: from memory
