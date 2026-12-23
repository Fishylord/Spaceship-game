// Adds up everything that sounds. The drawing thread sends it orders; the sound thread asks it for the next few
// milliseconds. Neither ever waits for the other, and mixing allocates nothing.
#pragma once
#include "engine/synth.h"

namespace ssg {

enum class Bus : u8 { Weapons, Impacts, Engines, Alerts, kCount };
constexpr const char* kBusNames[] = {"weapons", "impacts", "engines", "alerts"};
constexpr u32 kVoices = 96;

struct Hearing {  // how one voice is heard
    float left = 0, right = 0, pitch = 1, cut_hz = 20000;  // cut_hz: higher tones are muffled
};

class Mixer {
public:
    // ---- drawing thread
    bool start(u32 voice, const Sound* sound, Bus bus, Hearing h, bool gentle);  // gentle: fades in. False if too much is waiting
    void change(u32 voice, Hearing h) { send({Order::Change, u16(voice), {}, h, nullptr, false}); }
    void stop(u32 voice) { send({Order::Stop, u16(voice), {}, {}, nullptr, false}); }  // fades out
    void set_volume(Bus bus, float v) { volume_[size_t(bus)] = v; }
    void set_master(float v) { master_ = v; }
    void set_world(float pitch, float volume) { world_pitch_ = pitch; world_volume_ = volume; }  // all but alerts: slow motion and pause
    void alive() { silent_for_ = 0; }  // once a frame. Half a second without it, such as with the window minimised, and the world goes quiet
    bool busy(u32 voice) const { return started_[voice] != ended_[voice].load(std::memory_order_acquire); }
    u64 sent() const { return sent_; }
    u64 heard() const { return heard_.load(std::memory_order_acquire); }                        // orders carried out
    std::array<float, size_t(Bus::kCount) + 1> peaks();  // since last asked; the last one is everything together
    u32 playing() const { return playing_; }

    // ---- sound thread
    void mix(std::span<float> stereo);

private:
    struct Order { enum Kind : u8 { Start, Change, Stop } kind; u16 voice; Bus bus; Hearing hearing; const Sound* sound; bool gentle; };
    struct Voice { const Sound* sound = nullptr; Bus bus{}; double at = 0; Hearing now, goal; float dull[2]{}; bool ending = false; };
    bool send(Order o);
    void carry_out(const Order& o);
    void limit(std::span<float> block);

    static constexpr u32 kOrders = 8192, kStep = 64;  // kStep: frames worked out at once
    std::vector<Order> orders_ = std::vector<Order>(kOrders);
    std::atomic<u32> first_{0}, last_{0};
    u64 sent_ = 0;
    std::atomic<u64> heard_{0};
    std::array<u32, kVoices> started_{};
    std::array<std::atomic<u32>, kVoices> ended_{};
    std::array<Voice, kVoices> voices_;
    std::array<std::atomic<float>, size_t(Bus::kCount)> volume_{1.f, 1.f, 1.f, 1.f};
    std::atomic<float> master_{1}, world_pitch_{1}, world_volume_{1};
    std::array<std::atomic<float>, size_t(Bus::kCount) + 1> peaks_{};
    std::atomic<u32> playing_{0};
    std::atomic<i64> silent_for_{-(i64(1) << 60)};  // frames mixed since alive()
    std::array<float, size_t(Bus::kCount)> volume_now_{};
    float master_now_ = 0, pitch_now_ = 1, aside_ = 1, hold_ = 1;  // aside_: the rest makes room for alerts
    std::array<float, kStep * 2> waiting_{};                       // one step kept back, so that the limiter sees what comes
    float waiting_gain_ = 1;
    std::array<float, kStep * 2> ready_{};
    u32 ready_at_ = kStep;
};

}  // namespace ssg
