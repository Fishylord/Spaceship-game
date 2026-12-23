// The speakers: asks the mixer for sound through WASAPI, the sound system of Windows, on its own thread. Follows the
// device chosen in Windows. Without speakers it can run by the clock, so that the mix can be recorded and measured.
#pragma once
#include "engine/mixer.h"

namespace ssg {

class SoundOutput {
public:
    SoundOutput(Mixer& mixer, bool speakers);
    ~SoundOutput();
    std::string device() const;
    bool record(double seconds);                        // false if it already does
    std::optional<std::vector<float>> recorded();       // once it is done
    std::atomic<u32> gaps{0};                           // times the speakers ran dry
    std::atomic<float> cost_ms{0}, worst_ms{0};         // to mix 10 ms

private:
    void run(bool speakers);
    bool play_on_device();                              // until the device goes away; false if there is none
    void fill(std::span<float> stereo);
    Mixer& mixer_;
    std::atomic<bool> quit_{false};
    mutable std::mutex mutex_;
    std::string device_ = "none";
    std::vector<float> tape_;
    std::atomic<int> taping_{0};                        // 0 no, 1 yes, 2 done
    size_t tape_at_ = 0;
    std::thread thread_;
};

}  // namespace ssg
