// Sound, without speakers: the recipes, the mixer, and how things are heard from a place.
#include <doctest/doctest.h>

#include "base/files.h"
#include "engine/recordings.h"
#include "engine/sounds.h"
#include "tests/shared.h"

using namespace ssg;

namespace {
Json sound_file() { return Json::parse(*read_text(project_root() / "data" / "audio" / "sounds.json")); }
Sound tone(float seconds, float level, bool loop) {
    Sound s;
    s.loop = loop;
    s.samples.resize(size_t(seconds * kSoundRate));
    for (size_t i = 0; i < s.samples.size(); ++i) s.samples[i] = level * float(std::sin(6.283185307 * 480 * double(i) / kSoundRate));
    return s;
}
}  // namespace

TEST_CASE("every sound has a recipe that works, and every weapon and ship has its sound") {
    std::vector<std::string> problems;
    const auto book = SoundBook::read(sound_file(), problems);
    for (const auto& p : problems) FAIL_CHECK(p);
    const Json weapons = Json::parse(*read_text(project_root() / "data" / "weapons.json"));
    for (const auto& [id, w] : weapons["weapons"].items()) CHECK_MESSAGE(book->weapons.contains(id), id);
    for (const auto& f : fs::directory_iterator(project_root() / "data" / "ships")) WARN_MESSAGE(book->engines.contains(f.path().filename().string()), f.path().filename().string(), " has no engine sound of its own");
    CHECK(book->engines.contains("other"));  // what such ships sound like
    const Json written = sound_file()["mix"];
    CHECK(book->mix.size() == 5);
    for (const auto& [name, v] : written.items()) CHECK(book->mix[name] == v.get<float>());
    CHECK(book->hit("burst", 5)->id == "explosion_small");
    CHECK(book->hit("burst", 5000)->id == "explosion_huge");
    CHECK(book->hit("nothing", 1) == nullptr);

    Json wrong = sound_file();
    wrong["sounds"]["explosion"]["layers"][0]["src"] = "trumpet";
    wrong["weapons"]["lance"]["sound"] = "lanse";
    problems.clear();
    SoundBook::read(wrong, problems);
    CHECK(problems.size() == 2);
}

TEST_CASE("sounds are made the same every time, equally loud, and loops have no seam") {
    std::vector<std::string> problems;
    auto book = SoundBook::read(sound_file(), problems);
    std::atomic<bool> quit{false};
    book->make_all(quit);
    for (const auto& [id, t] : book->types) {
        CAPTURE(id);
        for (const auto& made : t.made) {
            const auto& x = made->samples;
            if (x.empty()) continue;  // no recording for it yet
            CHECK(std::ranges::all_of(x, [](float v) { return std::isfinite(v); }));
            const SoundLook look = look_at_sound(x);
            CHECK(look.peak <= 1.41f);
            CHECK(look.loudness_db > -22);
            CHECK(look.loudness_db < -12);
            if (t.loop) {  // the step from its end to its start is like any other
                float most = 0;
                for (size_t i = 1; i < x.size(); ++i) most = std::max(most, std::abs(x[i] - x[i - 1]));
                CHECK(std::abs(x[0] - x.back()) <= most * 1.05f);
            } else CHECK(std::abs(x.back()) < 0.01f);
        }
        if (t.made.size() > 1 && !t.silent()) CHECK(t.made[0]->samples != t.made[1]->samples);
    }
    const Json& one = book->types.at("explosion").recipe;
    CHECK(make_sound(one, 2).samples == book->types.at("explosion").made[2]->samples);
}

TEST_CASE("the mixer keeps every voice apart and never goes over the top") {
    Mixer m;
    const Sound loud = tone(0.5f, 1, false), round = tone(0.1f, 0.2f, true);
    for (u32 i = 0; i < kVoices; ++i) REQUIRE(m.start(i, &loud, Bus::Weapons, {1, 1, 1, 20000}, false));
    std::vector<float> out(480 * 2);
    float top = 0;
    for (int i = 0; i < 30; ++i) { m.mix(out); for (float x : out) top = std::max(top, std::abs(x)); }
    CHECK(top > 0.7f);
    CHECK(top <= 1);
    CHECK(m.busy(5));
    for (int i = 0; i < 40; ++i) m.mix(out);
    for (u32 i = 0; i < kVoices; ++i) CHECK(!m.busy(i));  // each ended by itself

    // A loop goes on until it is stopped, on the side where it is.
    REQUIRE(m.start(7, &round, Bus::Engines, {1, 0, 1, 20000}, true));
    for (int i = 0; i < 300; ++i) m.mix(out);
    CHECK(m.busy(7));
    double left = 0, right = 0;
    for (size_t i = 0; i < out.size(); i += 2) { left += std::abs(out[i]); right += std::abs(out[i + 1]); }
    CHECK(left > 10);
    CHECK(right < left * 0.01);
    m.set_world(1, 0);  // paused: silent, but not over
    for (int i = 0; i < 60; ++i) m.mix(out);
    CHECK(std::ranges::all_of(out, [](float x) { return std::abs(x) < 1e-3f; }));
    CHECK(m.busy(7));
    m.set_world(1, 1);
    m.alive();
    for (int i = 0; i < 30; ++i) m.mix(out);
    CHECK(look_at_sound(out).peak > 0.1f);
    for (int i = 0; i < 60; ++i) m.mix(out);  // nobody draws any more
    CHECK(look_at_sound(out).peak < 1e-3f);
    m.alive();
    m.stop(7);
    for (int i = 0; i < 20; ++i) m.mix(out);
    CHECK(!m.busy(7));
}

TEST_CASE("sounds fade with distance, come from their side, and change pitch as they pass") {
    const SoundBook book;
    Ear ear;
    const Hearing close = hear(book, ear, {0, 0, -10}, {}, 100, false), far = hear(book, ear, {0, 0, -1000}, {}, 100, false);
    CHECK(far.left < close.left * 0.1f);
    CHECK(far.cut_hz < close.cut_hz * 0.5f);
    CHECK(close.left == doctest::Approx(close.right));
    const Hearing right = hear(book, ear, {200, 0, 0}, {}, 100, false);
    CHECK(right.right > right.left * 2);
    ear.rot = Quat{0, 1, 0, 0};  // turned round: now it is on the left
    CHECK(hear(book, ear, {200, 0, 0}, {}, 100, false).left > right.left * 2);
    ear.rot = {};
    CHECK(hear(book, ear, {0, 0, -100}, {0, 0, 300}, 100, false).pitch > 1.3f);   // towards us
    CHECK(hear(book, ear, {0, 0, -100}, {0, 0, -300}, 100, false).pitch < 0.8f);
    ear.velocity = {0, 0, -300};
    CHECK(hear(book, ear, {0, 0, -100}, {0, 0, -300}, 100, false).pitch == doctest::Approx(1));  // flying along
    ear.cockpit = true;
    CHECK(hear(book, ear, {0, 0, -10}, {}, 100, false).left < close.left);
    ear.silent = true;
    CHECK(hear(book, ear, {0, 0, -10}, {}, 100, false).left == 0);
    CHECK(hear(book, ear, {0, 0, -10}, {}, 100, true).left > 0);
}

TEST_CASE("the output runs on whatever this computer has, and records what it plays") {
    Mixer m;
    const Sound quiet = tone(1, 0, true), round = tone(1, 0.2f, true);
    REQUIRE(m.start(0, &quiet, Bus::Weapons, {1, 1, 1, 20000}, false));  // silence, so that a test never makes a noise
    {
        SoundOutput out(m, true);
        const double start = seconds_since_start();
        while (m.heard() != m.sent() && seconds_since_start() < start + 15) std::this_thread::sleep_for(std::chrono::milliseconds(5));  // Windows takes its time to open the speakers
        MESSAGE("first sound after ", seconds_since_start() - start, " s");
        const double end = seconds_since_start() + 0.6;
        while (seconds_since_start() < end) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        MESSAGE("device: ", out.device(), ", ran dry ", out.gaps.load(), " times, 10 ms take ", out.cost_ms.load(), " ms");
        CHECK(m.heard() == m.sent());
        CHECK(out.gaps <= 3);
    }
    REQUIRE(m.start(1, &round, Bus::Weapons, {1, 1, 1, 20000}, false));
    SoundOutput clock(m, false);  // no speakers: runs by the clock
    CHECK(clock.device() == "none");
    REQUIRE(clock.record(0.2));
    CHECK(!clock.record(0.2));
    std::optional<std::vector<float>> tape;
    for (int i = 0; i < 100 && !tape; ++i) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); tape = clock.recorded(); }
    REQUIRE(tape);
    CHECK(tape->size() == size_t(0.2 * kSoundRate) * 2);
    CHECK(look_at_sound(*tape).peak > 0.1f);
}

TEST_CASE("recordings are read, cut, slowed and looped, and the player's own clips are found") {
    const fs::path folder = own_temp() / "clips";
    std::vector<float> x(kSoundRate, 0.f);  // half a second of nothing, then a tone in two channels
    for (size_t i = kSoundRate / 2; i < x.size(); ++i) x[i] = 0.5f * float(std::sin(6.283185307 * 1000 * double(i / 2) / kSoundRate));
    for (const char* name : {"gun 2.wav", "gun 1.wav", "gun.wav", "gunner.wav", "gun heavy.wav"}) REQUIRE(save_wav(folder / name, x, 2));
    const auto clips = own_clips(folder, "gun");
    REQUIRE(clips.size() == 3);
    CHECK(clips[0].filename() == "gun 1.wav");
    CHECK(own_clips(folder / "nowhere", "gun").empty());

    const Samples tape = read_recording(clips[0]);
    REQUIRE(tape);
    CHECK(tape->size() == doctest::Approx(kSoundRate / 2).epsilon(0.01));
    CHECK(read_recording(clips[0]) == tape);  // read once
    CHECK(!read_recording(folder / "missing.wav"));

    const Json clip = Json::array({Json::array({clips[0].string(), 1})}), take = Json::array({Json::array({clips[0].string(), 0.25})});
    const Sound shot = make_sound({{"own", clip}}, 0);
    CHECK(shot.seconds() == doctest::Approx(0.25).epsilon(0.05));  // the silence is cut off
    const Sound loop = make_sound({{"loop", true}, {"own", clip}}, 0);
    CHECK(loop.seconds() < shot.seconds());
    CHECK(make_sound({{"layers", Json::array()}}, 0).samples.empty());
    const Json absent = {{"src", "file"}, {"takes", Json::array({Json::array({"not on this computer.wav", 0})})}};
    CHECK(make_sound({{"length_s", 1}, {"layers", Json::array({absent})}}, 0).samples.empty());

    auto crossings = [](const Sound& s) { int n = 0; for (size_t i = 1; i < s.samples.size(); ++i) n += s.samples[i - 1] < 0 && s.samples[i] >= 0; return float(n) / s.seconds(); };
    const Json layer = {{"src", "file"}, {"takes", take}, {"speed", 0.5}, {"vary", 0}, {"env", {{"d", 9}}}};
    CHECK(crossings(make_sound({{"length_s", 0.4}, {"layers", Json::array({layer})}}, 0)) == doctest::Approx(500).epsilon(0.05));  // half as fast is an octave lower
    CHECK(recipe_problems({{"length_s", 1}, {"layers", Json::array({Json{{"src", "file"}}})}}).size() == 1);
}

TEST_CASE("a knock along a cable arrives as a falling note, and a short call becomes a steady one") {
    const fs::path folder = own_temp() / "cable";
    std::vector<float> knock(kSoundRate / 2, 0.f), call(kSoundRate, 0.f);
    knock[10] = 0.9f;
    for (size_t i = 0; i < call.size(); ++i) call[i] = 0.6f * float(std::sin(6.283185307 * 600 * double(i) / kSoundRate) * std::sin(3.14159265 * double(i) / double(call.size())));
    REQUIRE(save_wav(folder / "knock.wav", knock, 1));
    REQUIRE(save_wav(folder / "call.wav", call, 1));
    auto takes = [&](const char* name) { return Json::array({Json::array({(folder / name).string(), 0})}); };

    const Json shot = {{"src", "file"}, {"takes", takes("knock.wav")}, {"env", {{"a", 0.0001}, {"d", 9}}}, {"cable", {{"stages", 600}, {"stiff", 0.9}}}};
    const Sound s = make_sound({{"length_s", 0.5}, {"layers", Json::array({shot})}}, 0);
    auto crossings = [&](float from, float to) { int n = 0; for (size_t i = size_t(from * kSoundRate) + 1; i < size_t(to * kSoundRate); ++i) n += s.samples[i - 1] < 0 && s.samples[i] >= 0; return float(n) / (to - from); };
    const float early = crossings(0.02f, 0.05f), middle = crossings(0.08f, 0.12f), late = crossings(0.17f, 0.21f);
    CHECK(early > middle * 1.4f);
    CHECK(middle > late * 1.4f);

    const Json howl = {{"src", "file"}, {"takes", takes("call.wav")}, {"grains", {{"from_s", 0.3}, {"to_s", 0.7}, {"size_s", 0.2}, {"spread", 0.0}}}};
    const Sound loop = make_sound({{"length_s", 4}, {"loop", true}, {"layers", Json::array({howl})}}, 0);
    REQUIRE(loop.seconds() == doctest::Approx(4));
    int silent = 0;
    for (size_t at = 0; at + 4800 <= loop.samples.size(); at += 4800) { float sum = 0; for (size_t i = at; i < at + 4800; ++i) sum += loop.samples[i] * loop.samples[i]; silent += std::sqrt(sum / 4800) < 0.02f; }
    CHECK(silent <= 1);  // a one-second call fills four seconds
}
