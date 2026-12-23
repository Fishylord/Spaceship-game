// Real recordings, read from data/audio/own (the player's own clips) or data/audio/recordings. Windows itself decodes them:
// WAV, MP3, FLAC, M4A and more.
#pragma once
#include "engine/synth.h"

namespace ssg {

using Samples = std::shared_ptr<const std::vector<float>>;  // one channel at kSoundRate
Samples read_recording(const fs::path& file);               // null if it cannot be read; kept in memory while in use
Samples find_recording(const std::string& name);            // by file name, in either folder
struct KeepRecordings {  // while one of these lives, a recording once read stays in memory
    KeepRecordings();
    ~KeepRecordings();
    KeepRecordings(const KeepRecordings&) = delete;
};
fs::path own_sounds_folder();
// The player's clips for a sound, in order: "tie_howl.wav", or "tie_howl 1.mp3", "tie_howl 2.mp3" ...
std::vector<fs::path> own_clips(const fs::path& folder, const std::string& sound_id);

}  // namespace ssg
