#include "engine/recordings.h"
#include "base/files.h"

#include <span>

namespace ssg {
namespace {

constexpr double kTau = 6.283185307179586;
constexpr float kRate = float(kSoundRate);

struct Dice {  // small and the same everywhere
    u64 state;
    u32 next() { state = state * 6364136223846793005ull + 1442695040888963407ull; return u32((state ^ (state >> 22)) >> (22 + (state >> 61))); }
    float unit() { return float(next() >> 8) / 16777216.f; }            // 0 to 1
    float both() { return unit() * 2 - 1; }
};

// A value that moves from the first number to the second, quickly at first.
struct Glide {
    float from = 0, to = 0, over_s = 1;
    float at(float t) const {
        if (from == to || from <= 0 || to <= 0) return to;
        return to * std::pow(from / to, std::exp(-3 * std::max(0.f, t) / over_s));
    }
};
Glide glide(const Json& j, float fallback, float over_s) {
    if (j.is_number()) return {j.get<float>(), j.get<float>(), over_s};
    if (j.is_array() && j.size() == 2) return {j[0].get<float>(), j[1].get<float>(), over_s};
    return {fallback, fallback, over_s};
}

struct Filter {  // low, band or high pass; steady even while it moves
    int kind = 0;
    float g = 0, k = 1, a = 0, s1 = 0, s2 = 0;
    void tune(float hz, float q) {
        g = std::tan(float(kTau) * 0.5f * std::clamp(hz, 10.f, kRate * 0.45f) / kRate);
        k = 1 / std::max(0.3f, q);
        a = 1 / (1 + g * (g + k));
    }
    float run(float x) {
        const float v3 = x - s2, v1 = a * s1 + g * a * v3, v2 = s2 + g * v1;
        s1 = 2 * v1 - s1;
        s2 = 2 * v2 - s2;
        return kind == 0 ? v2 : kind == 1 ? v1 * k : x - k * v1 - v2;
    }
};

float softened(float phase, float step) {  // takes the harsh edge off a jump in a wave
    if (phase < step) { const float t = phase / step; return t + t - t * t - 1; }
    if (phase > 1 - step) { const float t = (phase - 1) / step; return t * t + t + t + 1; }
    return 0;
}

const std::vector<std::string> kSources{"file", "sine", "saw", "square", "noise", "brown", "crackle", "metal"};
constexpr float kMetal[] = {1, 1.47f, 2.09f, 2.56f, 3.39f, 4.08f, 5.18f, 6.71f};  // of a struck plate: not in tune with each other

// Adds one layer. For a loop, everything that swings does so a whole number of times, and noise is blended into its own start.
float loudest(std::span<const float> x) {  // the loudest 50 ms, with the deep bass counting less, as in the ear
    const size_t window = size_t(0.05f * kRate);
    float most = 0, sum = 0, low = 0;
    size_t n = 0;
    for (float v : x) {
        low += (v - low) * 0.012f;  // about 90 Hz
        const float y = v - low * 0.8f;
        sum += y * y;
        if (++n == window) { most = std::max(most, sum / float(window)); sum = 0; n = 0; }
    }
    if (n > 0) most = std::max(most, sum / float(window));
    return std::sqrt(most);
}

// A knock sent along a steel cable. High notes run faster than low ones, so it arrives as a falling note: the blaster shot of
// the films was made this way. Each stage is a short piece of cable; echoes run to the far end and back again.
void along_cable(std::vector<float>& x, const Json& j) {
    const int stages = std::clamp(j.value("stages", 600), 1, 3000), echoes = std::clamp(j.value("echoes", 0), 0, 3);
    const float a = std::clamp(j.value("stiff", 0.9f), 0.f, 0.98f), kept = j.value("kept", 0.4f), mix = j.value("mix", 1.f);
    std::vector<float> run = x;
    for (float& v : x) v *= 1 - mix;
    float level = mix;
    for (int e = 0; e <= echoes; ++e, level *= kept) {
        for (int s = 0; s < (e ? 2 * stages : stages); s += 8) {  // eight stages at a time: the processor overlaps them
            std::array<float, 9> held{};                          // held[k]: what stage k let in last, and stage k - 1 let out
            for (float& v : run) {
                float x0 = v;
                for (int k = 0; k < 8; ++k) { const float y = held[k] - a * (x0 - held[k + 1]); held[k] = x0; x0 = y; }
                held[8] = v = x0;
            }
        }
        for (size_t i = 0; i < x.size(); ++i) x[i] += run[i] * level;
    }
}

void add_layer(std::vector<float>& out, const Json& j, Dice dice, float vary, bool loop, u32 variant) {
    const float length = float(out.size()) / kRate;
    const std::string src = j.value("src", "sine");
    const Json env = j.value("env", Json::object()), filter = j.value("filter", Json::object()), fm = j.value("fm", Json::object()), am = j.value("am", Json::object()), wobble = j.value("wobble", Json::object());
    const float sweep = j.value("sweep_s", 0.3f), gain = j.value("gain", 1.f), delay = loop ? 0 : j.value("delay_s", 0.f);
    const float rise = env.value("a", 0.002f), hold = env.value("h", 0.f), fall = env.value("d", length) * (1 + 0.08f * vary);
    auto whole = [&](float hz) { return loop ? std::max(1.f, std::round(hz * length)) / length : hz; };
    Glide pitch = glide(j.value("freq_hz", Json()), 440, sweep);
    pitch.from *= std::pow(2.f, vary * j.value("vary", 0.6f) / 12);
    pitch.to *= std::pow(2.f, vary * j.value("vary", 0.6f) / 12);
    if (loop) pitch.from = pitch.to;
    Glide colour = glide(filter.value("freq_hz", Json()), 20000, filter.value("sweep_s", sweep));
    if (loop) colour.from = colour.to;
    // A recording: which one, where it starts, and how fast it runs. Slower is deeper and longer.
    Samples tape;
    double tape_at = 0;
    Glide speed = glide(j.value("speed", Json()), 1, sweep);
    if (src == "file") {
        const Json takes = j.value("takes", Json::array());
        if (takes.empty()) return;
        const Json& take = takes[variant % takes.size()];
        tape = find_recording(take.at(0).get<std::string>());
        if (!tape || tape->empty()) return;
        tape_at = take.size() > 1 ? take.at(1).get<double>() * kSoundRate : 0;
        for (float* v : {&speed.from, &speed.to}) *v *= std::pow(2.f, vary * j.value("vary", 0.6f) / 12);
        if (loop) speed.from = speed.to;
    }
    // An endless sound out of a short one: many short pieces from the same stretch, laid over each other.
    std::vector<float> woven;
    const Json grains = j.value("grains", Json());
    if (tape && grains.is_object()) {
        const double first = grains.value("from_s", 0.0) * kSoundRate, last = std::min(double(tape->size()) - 2, grains.value("to_s", 1.0) * kSoundRate);
        const size_t size = size_t(std::clamp(grains.value("size_s", 0.3f), 0.02f, 4.f) * kRate), step = size / 4;
        const double room = std::max(0.0, last - first - double(size) * speed.to);
        woven.assign(out.size() + size_t(1.2f * kRate), 0.f);
        for (size_t at = 0; at + size < woven.size() + size; at += step) {
            const double from = first + room * dice.unit(), rate = speed.to * std::pow(2.0, dice.both() * grains.value("spread", 0.2f) / 12);
            for (size_t i = 0; i < size && at + i < woven.size(); ++i) {
                const double p = from + double(i) * rate;
                const size_t n = size_t(p);
                if (n + 1 >= tape->size()) break;
                woven[at + i] += ((*tape)[n] + ((*tape)[n + 1] - (*tape)[n]) * float(p - double(n))) * (0.5f - 0.5f * float(std::cos(kTau * double(i) / double(size))));
            }
        }
    }
    const bool noise = src == "noise" || src == "brown" || src == "crackle" || src == "file", metal = src == "metal";
    const int voices = metal ? int(std::size(kMetal)) : noise ? 1 : std::clamp(j.value("voices", 1), 1, 8);
    const float spread = j.value("spread", 0.3f);  // semitones between the outermost voices
    const float ratio = fm.value("ratio", 1.f), depth = fm.value("depth", 0.f), fade = fm.value("d", 0.f), am_hz = whole(am.value("hz", 0.01f)), am_depth = am.value("depth", 0.f), wobble_hz = whole(wobble.value("hz", 0.01f)), semis = wobble.value("semis", 0.f);
    const bool am_square = am.value("shape", "sine") == "square";
    const float density = j.value("per_s", 200.f), q = filter.value("q", 0.8f);

    const size_t blend = loop && noise ? size_t(std::min(0.35f, length * 0.3f) * kRate) : 0, lead = loop ? size_t(0.4f * kRate) : 0, count = out.size() + blend;
    std::vector<float> made(count);
    Filter f[2];
    const std::string way = filter.value("type", "none");
    for (Filter& one : f) one.kind = way == "band" ? 1 : way == "high" ? 2 : 0;
    const bool steep = filter.value("steep", false), filtered = way != "none";

    std::array<double, 8> phase{}, second{};
    std::array<float, 8> tune{}, level{};
    for (int v = 0; v < voices; ++v) {
        phase[v] = loop || voices > 1 ? dice.unit() : 0;
        tune[v] = metal ? kMetal[v] * (1 + 0.012f * dice.both()) : voices > 1 ? std::pow(2.f, (float(v) / float(voices - 1) - 0.5f) * spread / 12) : 1;
        level[v] = metal ? 1 / (1 + 0.45f * float(v)) : 1 / std::sqrt(float(voices));
    }
    float brown = 0, spark = 0;
    double am_phase = 0, wobble_phase = 0;
    if (loop) { am_phase = -double(lead) / kRate * am_hz; wobble_phase = -double(lead) / kRate * wobble_hz; }
    const size_t skip = size_t(delay * kRate);
    float hz = pitch.from, run = speed.from;
    for (size_t i = 0; i < count + lead; ++i) {
        const float t = float(i) / kRate;
        if (i % 16 == 0) {
            hz = pitch.at(t);
            run = speed.at(t);
            if (filtered) for (Filter& one : f) one.tune(colour.at(t), q);
        }
        float x = 0;
        if (!woven.empty()) x = woven[std::min(i, woven.size() - 1)];
        else if (tape) {
            const double size = double(tape->size());
            if (tape_at >= size - 1) { if (!loop) { if (i >= lead) made[i - lead] = 0; continue; } tape_at = std::fmod(tape_at, size - 1); }
            const size_t n = size_t(tape_at);
            x = (*tape)[n] + ((*tape)[n + 1] - (*tape)[n]) * float(tape_at - double(n));
            tape_at += run;
        }
        else if (src == "noise") x = dice.both();
        else if (src == "brown") { brown += (dice.both() - brown) * 0.02f; x = brown * 7; }
        else if (src == "crackle") { if (dice.unit() < density / kRate) spark = dice.both() * (0.3f + 0.7f * dice.unit()) * 3; x = spark; spark *= 0.86f; }
        else {
            wobble_phase += wobble_hz / kRate;
            const float bend = semis != 0 ? std::pow(2.f, semis / 12 * float(std::sin(kTau * wobble_phase))) : 1;
            const float index = depth * (fade > 0 && !loop ? std::exp(-4 * t / fade) : 1);
            for (int v = 0; v < voices; ++v) {
                const float own = whole(hz * tune[v]) * bend, step = own / kRate;
                if (step > 0.45f) continue;
                phase[v] += step;
                float p = float(phase[v] - std::floor(phase[v]));
                if (index != 0) { second[v] += whole(hz * tune[v] * ratio) * bend / kRate; p += index / float(kTau) * float(std::sin(kTau * second[v])); p -= std::floor(p); }
                const float w = src == "saw" ? 2 * p - 1 - softened(p, step) : src == "square" ? (p < 0.5f ? 1.f : -1.f) + softened(p, step) - softened(p < 0.5f ? p + 0.5f : p - 0.5f, step) : float(std::sin(kTau * p));
                x += w * level[v] * (metal ? std::exp(-4.6f * t / fall * (0.6f + 0.55f * float(v))) : 1);
            }
        }
        if (filtered) { x = f[0].run(x); if (steep) x = f[1].run(x); }
        if (am_depth > 0) {
            am_phase += am_hz / kRate;
            const float s = float(std::sin(kTau * am_phase));
            x *= 1 - am_depth * (am_square ? (s > 0 ? 0.f : 1.f) : 0.5f - 0.5f * s);
        }
        if (!loop) x *= std::min(1.f, t / std::max(rise, 1e-4f)) * (metal ? 1 : std::exp(-4.6f * std::max(0.f, t - rise - hold) / std::max(fall, 0.005f)));
        if (i >= lead) made[i - lead] = x * gain;
    }
    if (tape) {  // recordings differ in loudness: gain says how loud this layer is, whatever the file
        if (const Json cable = j.value("cable", Json()); cable.is_object() && !loop) along_cable(made, cable);
        const float now = loudest(made);
        for (float& x : made) x *= now > 1e-6f ? 0.3f * gain / now : 0;
    }
    for (size_t i = 0; i < out.size() - std::min(skip, out.size()); ++i) {
        float x = made[i];
        if (i < blend) { const float a = float(i) / float(blend) * float(kTau) * 0.25f; x = x * std::sin(a) + made[out.size() + i] * std::cos(a); }
        out[i + skip] += x;
    }
}

void echo(std::vector<float>& x, float size, float mix) {  // a small hall
    constexpr float kDelays[] = {0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f};
    std::vector<float> wet(x.size());
    for (float d : kDelays) {
        std::vector<float> line(size_t(d * (0.4f + 1.8f * size) * kRate) + 1);
        const float keep = std::pow(0.001f, float(line.size()) / kRate / (0.3f + 3.2f * size));
        float dull = 0;
        size_t at = 0;
        for (size_t i = 0; i < x.size(); ++i) {
            const float back = line[at];
            dull += (back - dull) * 0.35f;
            line[at] = x[i] + dull * keep;
            at = (at + 1) % line.size();
            wet[i] += back;
        }
    }
    for (float d : {0.0053f, 0.0017f}) {  // smears the echoes into one another
        std::vector<float> line(size_t(d * kRate));
        size_t at = 0;
        for (float& v : wet) { const float back = line[at], in = v + back * 0.6f; line[at] = in; v = back - in * 0.6f; at = (at + 1) % line.size(); }
    }
    for (size_t i = 0; i < x.size(); ++i) x[i] = x[i] * (1 - mix * 0.5f) + wet[i] * mix * 0.4f;
}


}  // namespace

std::vector<std::string> recipe_problems(const Json& r) {
    std::vector<std::string> out;
    if (!r.is_object() || !r.contains("layers") || !r["layers"].is_array() ) return {"needs a list of layers"};
    if (r["layers"].empty()) return out;  // silent for now
    if (const Json l = r.value("length_s", Json()); !l.is_number() || l.get<float>() < 0.02f || l.get<float>() > 20) out.push_back("length_s should be from 0.02 to 20");
    static const std::set<std::string> known{"src", "freq_hz", "sweep_s", "env", "filter", "fm", "am", "wobble", "voices", "spread", "vary", "gain", "delay_s", "per_s", "takes", "speed", "cable", "grains"};
    for (const Json& l : r["layers"]) {
        if (!l.is_object()) { out.push_back("a layer should be an object"); continue; }
        if (const std::string src = l.value("src", "sine"); std::ranges::find(kSources, src) == kSources.end()) out.push_back("there is no src called " + src);
        if (l.value("src", "") == "file") {
            const Json takes = l.value("takes", Json());
            if (!takes.is_array() || takes.empty() || !std::ranges::all_of(takes, [](const Json& t) { return t.is_array() && !t.empty() && t[0].is_string() && (t.size() < 2 || t[1].is_number()); })) out.push_back("a file layer needs takes, such as [[\"gun.wav\", 1.5]]: file and start in seconds");
        }
        for (const auto& [key, v] : l.items()) if (!known.contains(key)) out.push_back("a layer has no setting called " + key);
        if (l.contains("filter")) if (const std::string t = l["filter"].value("type", ""); t != "low" && t != "band" && t != "high") out.push_back("filter type should be low, band or high");
    }
    return out;
}

// A finished clip of the player's: only trimmed, and made as loud as the rest.
static void use_clip(Sound& s, const fs::path& file) {
    const Samples tape = read_recording(file);
    if (!tape) return;
    size_t first = 0, last = std::min(tape->size(), size_t(30 * kSoundRate));
    float peak = 0;
    for (size_t i = 0; i < last; ++i) peak = std::max(peak, std::abs((*tape)[i]));
    while (first < last && std::abs((*tape)[first]) < peak * 0.01f) ++first;
    while (last > first && std::abs((*tape)[last - 1]) < peak * 0.002f) --last;
    first -= std::min(first, size_t(0.003f * kRate));
    if (last - first < 64) return;
    if (!s.loop) { s.samples.assign(tape->begin() + i64(first), tape->begin() + i64(last)); return; }
    const size_t blend = std::min((last - first) / 3, size_t(0.5f * kRate)), size = last - first - blend;  // the end runs into the start
    s.samples.assign(tape->begin() + i64(first), tape->begin() + i64(first + size));
    for (size_t i = 0; i < blend; ++i) { const float a = float(i) / float(blend) * float(kTau) * 0.25f; s.samples[i] = s.samples[i] * std::sin(a) + (*tape)[first + size + i] * std::cos(a); }
}

Sound make_sound(const Json& r, u32 variant) {
    Sound s;
    s.loop = r.value("loop", false);
    const Json own = r.value("own", Json::array());
    if (!own.empty()) use_clip(s, fs::path(own[variant % own.size()].at(0).get<std::string>()));
    else if (r["layers"].empty()) return s;
    else {
        s.samples.resize(size_t(r.value("length_s", 1.f) * kRate));
        Dice dice{(u64(r.value("seed", 1u)) << 20) + variant * 7919ull + 17};
        for (int i = 0; i < 8; ++i) dice.next();
        const float vary = variant ? dice.both() : 0;
        for (const Json& l : r["layers"]) { Dice mine{dice.state ^ (u64(dice.next()) << 32)}; mine.next(); add_layer(s.samples, l, mine, vary, s.loop, variant); }
        if (loudest(s.samples) < 1e-6f) { s.samples.clear(); return s; }  // its recordings are not on this computer: no sound, like one without layers
        if (const float drive = r.value("drive", 0.f); drive > 0) {  // pushed until it bends: louder, fuller and rougher
            const float level = std::max(1e-6f, loudest(s.samples));
            for (float& x : s.samples) x = std::tanh(x / level * drive * 0.5f);
        }
        if (const Json e = r.value("echo", Json()); e.is_object() && !s.loop) echo(s.samples, e.value("size", 0.3f), e.value("mix", 0.2f));
    }
    if (s.samples.empty()) return s;
    if (!s.loop) {
        Filter deep;  // nothing below what speakers can move
        deep.kind = 2;
        deep.tune(24, 0.7f);
        for (float& x : s.samples) x = deep.run(x);
        const size_t fade = std::min(s.samples.size() / 4, size_t(0.03f * kRate));
        for (size_t i = 0; i < fade; ++i) s.samples[s.samples.size() - 1 - i] *= float(i) / float(fade);
    }
    const float level = loudest(s.samples);
    float peak = 0;
    for (float x : s.samples) peak = std::max(peak, std::abs(x));
    const float scale = level > 1e-6f ? std::min(0.22f / level, 1.4f / peak) : 0;
    for (float& x : s.samples) x *= scale;
    return s;
}

Json SoundLook::json() const {
    auto round = [](float v) { return std::round(double(v) * 1000) / 1000; };
    return {{"peak", round(peak)}, {"loudness_db", round(loudness_db)}, {"low", round(low)}, {"middle", round(middle)}, {"high", round(high)}, {"half_s", round(half_s)}};
}

SoundLook look_at_sound(std::span<const float> x) {
    SoundLook o;
    double all = 0, sums[3]{}, half = 0;
    float low = 0, low2 = 0, mid = 0, mid2 = 0;
    const float a = 1 - std::exp(float(-kTau) * 250 / kRate), b = 1 - std::exp(float(-kTau) * 2000 / kRate);
    for (float v : x) {
        o.peak = std::max(o.peak, std::abs(v));
        low += (v - low) * a; low2 += (low - low2) * a;
        mid += (v - mid) * b; mid2 += (mid - mid2) * b;
        const float parts[3] = {low2, mid2 - low2, v - mid2};
        for (int i = 0; i < 3; ++i) sums[i] += double(parts[i]) * parts[i];
        all += double(v) * v;
    }
    const double parts = std::max(1e-30, sums[0] + sums[1] + sums[2]);
    o.low = float(sums[0] / parts);
    o.middle = float(sums[1] / parts);
    o.high = float(sums[2] / parts);
    o.loudness_db = 20 * std::log10(std::max(1e-6f, loudest(x)));
    for (size_t i = 0; i < x.size(); ++i) if ((half += double(x[i]) * x[i]) >= all * 0.5) { o.half_s = float(i) / kRate; break; }
    return o;
}

bool save_wav(const fs::path& path, std::span<const float> samples, u32 channels) {
    std::string out;
    auto put = [&](auto v) { out.append(reinterpret_cast<const char*>(&v), sizeof v); };
    const u32 bytes = u32(samples.size() * 2);
    out += "RIFF"; put(u32(36 + bytes)); out += "WAVEfmt "; put(u32(16)); put(u16(1)); put(u16(channels)); put(kSoundRate); put(u32(kSoundRate * channels * 2)); put(u16(channels * 2)); put(u16(16)); out += "data"; put(bytes);
    for (float x : samples) put(std::int16_t(std::lround(std::clamp(x, -1.f, 1.f) * 32767)));
    std::error_code ignored;
    fs::create_directories(path.parent_path(), ignored);
    return write_text(path, out);
}

}  // namespace ssg
