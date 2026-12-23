#include "engine/mixer.h"

namespace ssg {

bool Mixer::send(Order o) {
    const u32 last = last_.load(std::memory_order_relaxed);
    if (last - first_.load(std::memory_order_acquire) >= kOrders) return false;
    orders_[last % kOrders] = o;
    last_.store(last + 1, std::memory_order_release);
    ++sent_;
    return true;
}

bool Mixer::start(u32 voice, const Sound* sound, Bus bus, Hearing h, bool gentle) {
    if (!send({Order::Start, u16(voice), bus, h, sound, gentle})) return false;
    ++started_[voice];
    return true;
}

void Mixer::carry_out(const Order& o) {
    Voice& v = voices_[o.voice];
    switch (o.kind) {
        case Order::Start:
            if (v.sound) ended_[o.voice].fetch_add(1, std::memory_order_release);  // whatever played there is cut off
            v = {o.sound, o.bus, 0, o.hearing, o.hearing, {}, false};
            if (o.gentle) v.now.left = v.now.right = 0;
            break;
        case Order::Change: if (!v.ending) v.goal = o.hearing; break;
        case Order::Stop: v.goal.left = v.goal.right = 0; v.ending = true; break;
    }
}

std::array<float, size_t(Bus::kCount) + 1> Mixer::peaks() {
    std::array<float, size_t(Bus::kCount) + 1> out{};
    for (size_t i = 0; i < out.size(); ++i) out[i] = peaks_[i].exchange(0);
    return out;
}

void Mixer::mix(std::span<float> stereo) {
    const u32 last = last_.load(std::memory_order_acquire);
    u32 first = first_.load(std::memory_order_relaxed);
    const u32 count = last - first;
    for (; first != last; ++first) carry_out(orders_[first % kOrders]);
    first_.store(first, std::memory_order_release);
    if (count) heard_.fetch_add(count, std::memory_order_release);

    for (size_t done = 0; done < stereo.size();) {
        if (ready_at_ == kStep) {
            std::array<float, kStep * 2> sum{};
            std::array<std::array<float, kStep * 2>, size_t(Bus::kCount)> buses{};
            pitch_now_ += (world_pitch_ - pitch_now_) * 0.05f;
            const float quiet = silent_for_.fetch_add(kStep) > kSoundRate / 2 ? 0.f : world_volume_.load();
            u32 playing = 0;
            for (u32 i = 0; i < kVoices; ++i) {
                Voice& v = voices_[i];
                if (!v.sound) continue;
                ++playing;
                const bool world = v.bus != Bus::Alerts;
                if (world && quiet <= 0 && volume_now_[size_t(v.bus)] < 1e-4f && !v.ending) continue;  // time stands still: it waits
                auto& out = buses[size_t(v.bus)];
                const auto& x = v.sound->samples;
                const double size = double(x.size());
                const Hearing from = v.now;
                v.now.left += (v.goal.left - from.left) * 0.12f;   // about 10 ms, so that nothing clicks
                v.now.right += (v.goal.right - from.right) * 0.12f;
                v.now.pitch += (v.goal.pitch - from.pitch) * 0.12f;
                v.now.cut_hz += (v.goal.cut_hz - from.cut_hz) * 0.12f;
                const float step_l = (v.now.left - from.left) / kStep, step_r = (v.now.right - from.right) / kStep;
                const double step = std::clamp(double(v.now.pitch) * (world ? pitch_now_ : 1.f), 0.01, 8.0);
                const float a = v.now.cut_hz >= 19000 ? 1.f : 1 - std::exp(-6.2831853f * v.now.cut_hz / float(kSoundRate));
                float l = from.left, r = from.right;
                bool over = v.ending && v.now.left + v.now.right < 1e-4f;
                for (u32 k = 0; k < kStep; ++k) {
                    if (v.at >= size) { if (!v.sound->loop) { over = true; break; } v.at -= size; }
                    const size_t n = size_t(v.at);
                    const float f = float(v.at - double(n)), next = n + 1 < x.size() ? x[n + 1] : v.sound->loop ? x[0] : 0;
                    v.dull[0] += (x[n] + (next - x[n]) * f - v.dull[0]) * a;
                    v.dull[1] += (v.dull[0] - v.dull[1]) * a;
                    out[k * 2] += v.dull[1] * l;
                    out[k * 2 + 1] += v.dull[1] * r;
                    l += step_l;
                    r += step_r;
                    v.at += step;
                }
                if (over) { v.sound = nullptr; ended_[i].fetch_add(1, std::memory_order_release); }
            }
            playing_ = playing;
            float alert = 0;
            for (float x : buses[size_t(Bus::Alerts)]) alert = std::max(alert, std::abs(x));
            aside_ += ((alert > 0.02f ? 0.55f : 1.f) - aside_) * (alert > 0.02f ? 0.08f : 0.004f);
            const float master = master_now_;
            master_now_ += (master_ - master_now_) * 0.06f;
            for (size_t b = 0; b < buses.size(); ++b) {
                const bool world = Bus(b) != Bus::Alerts;
                const float from = volume_now_[b];
                volume_now_[b] += (volume_[b] * (world ? quiet * aside_ : 1.f) - from) * 0.06f;
                if (volume_now_[b] < 1e-5f) volume_now_[b] = 0;
                float peak = 0;
                for (u32 k = 0; k < kStep * 2; ++k) {
                    const float x = buses[b][k] * (from + (volume_now_[b] - from) * float(k / 2) / kStep) * (master + (master_now_ - master) * float(k / 2) / kStep);
                    sum[k] += x;
                    peak = std::max(peak, std::abs(x));
                }
                if (peak > peaks_[b]) peaks_[b] = peak;
            }
            limit(sum);
            ready_at_ = 0;
        }
        const size_t n = std::min(size_t(kStep - ready_at_), (stereo.size() - done) / 2);
        std::copy_n(ready_.data() + ready_at_ * 2, n * 2, stereo.data() + done);
        done += n * 2;
        ready_at_ += u32(n);
    }
}

// Turns down in time for what is too loud, and slowly up again, so that nothing is ever cut off at the top.
void Mixer::limit(std::span<float> next) {
    float peak = 0;
    for (float x : next) peak = std::max(peak, std::abs(x));
    const float allowed = std::min(1.f, 0.95f / std::max(1e-6f, peak));
    const float from = hold_, to = std::min({waiting_gain_, allowed, hold_ + 0.004f});
    float top = 0;
    for (u32 k = 0; k < kStep * 2; ++k) {
        ready_[k] = waiting_[k] * (from + (to - from) * float(k / 2) / kStep);
        top = std::max(top, std::abs(ready_[k]));
        waiting_[k] = next[k];
    }
    if (top > peaks_.back()) peaks_.back() = top;
    hold_ = to;
    waiting_gain_ = allowed;
}

}  // namespace ssg
