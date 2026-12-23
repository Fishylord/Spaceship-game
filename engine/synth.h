// Makes every sound from a short text recipe in data/audio/sounds.json: recordings, tones and noise in layers, each with
// its own rise and fall. The same recipe always gives the same samples. See docs/01-engine/audio.md.
#pragma once
#include "base/base.h"

#include <span>

namespace ssg {

constexpr u32 kSoundRate = 48000;

struct Sound {
    std::vector<float> samples;  // one channel
    bool loop = false;           // its end runs on into its beginning
    float seconds() const { return float(samples.size()) / kSoundRate; }
};

// A recipe without layers is silent. Every other sound comes out equally loud, so that how loud things are is decided in one place, the mix.
Sound make_sound(const Json& recipe, u32 variant);
std::vector<std::string> recipe_problems(const Json& recipe);  // in words, empty if it is fine

// What can be measured of a sound, since Claude cannot hear it.
struct SoundLook {
    float peak = 0, loudness_db = -120;     // loudness: of its loudest 50 ms, against a full square wave
    float low = 0, middle = 0, high = 0;    // shares of the energy below 250 Hz, up to 2 kHz, and above
    float half_s = 0;                       // when half of the energy has passed
    Json json() const;
};
SoundLook look_at_sound(std::span<const float> samples);
bool save_wav(const fs::path& path, std::span<const float> samples, u32 channels);

}  // namespace ssg
