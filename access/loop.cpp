#include "access/loop.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <timeapi.h>

namespace ssg {
namespace {
struct Pause { bool paused = true; };
struct Speed { double factor = 1; };
struct Step { u32 ticks = 1; };
constexpr double kMaxDebt = 0.25;  // seconds of real time
}  // namespace

Loop::Loop(Access& access) : access_(access) {
    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    wake_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    access_.wake_sim = [this] { wake(); };
    access_.step_until = [this](u64 tick) { if (paused_) steps_until_ = std::max(steps_until_, tick); };
    using K = CommandKind;
    {
        auto c = access_.commands.add<Pause>("sim.pause", K::Session, "Pauses or resumes the simulation.");
        c.arg("paused", &Pause::paused).doc("false resumes");
        c.example({{"paused", true}}).see({"/sim/time"});
        c.apply([this](Context&, const Pause& a) { paused_ = a.paused; debt_s_ = 0; steps_until_ = 0; return ok(status()); });
    }
    {
        auto c = access_.commands.add<Speed>("sim.set_speed", K::Session, "Asks for a speed. The speed actually reached is in /sim/time.");
        c.arg("factor", &Speed::factor).need().range(0.05, 16).doc("1 is real time");
        c.example({{"factor", 0.25}}).raises({"sim.speed_changed"}).see({"/sim/time"});
        c.apply([this](Context& x, const Speed& a) {
            x.world.emit("sim.speed_changed", 0, {{"old", speed_}, {"new", a.factor}, {"cause", name_of(x.caller)}});
            speed_ = a.factor;
            debt_s_ = 0;
            return ok(status());
        });
    }
    {
        auto c = access_.commands.add<Step>("sim.step", K::Session, "Runs this many ticks as fast as possible while paused, then answers.");
        c.arg("ticks", &Step::ticks).range(1, 600'000).doc("60 ticks are one second");
        c.example({{"ticks", 60}}).see({"/sim/time"});
        c.check([this](Context&, const Step&) {
            if (paused_) return ok();
            Result r = fail("precondition_failed", "The simulation is running. Pause it before stepping.");
            r.error->fix = {{"cmd", "sim.pause"}, {"args", {{"paused", true}}}};
            return r;
        });
        c.apply([this](Context& x, const Step& a) {
            steps_until_ = std::max(steps_until_, x.world.tick) + a.ticks;
            x.reply_at_tick = steps_until_;
            return ok({{"ticks", a.ticks}});
        });
    }
    access_.provide("/sim/time", [this](std::string_view) { return status(); });
    access_.provide("/engine/loop", [this](std::string_view) -> std::optional<Json> {
        std::vector<float> t(tick_ms_.begin(), tick_ms_.end());
        std::ranges::sort(t);
        auto at = [&](double q) { return t.empty() ? 0.0 : double(t[size_t(q * double(t.size() - 1))]); };
        return Json{{"tick", access_.world.tick}, {"asked_speed", speed_}, {"achieved_speed", achieved_}, {"tick_ms_p50", at(0.5)}, {"tick_ms_p99", at(0.99)}, {"entities", access_.world.ordered().size()}};
    });
    access_.provide("/engine/hash", [this](std::string_view) { return access_.world.hash().json(); });
    access_.snapshot_extras["time"] = {[this] { return Json{{"paused", paused_}, {"speed", speed_}}; },
                                       [this](const Json& j) { paused_ = j.value("paused", paused_); speed_ = j.value("speed", speed_); debt_s_ = 0; }};
}

Loop::~Loop() {
    stop();
    CloseHandle(timer_);
    CloseHandle(wake_event_);
}

void Loop::wake() { SetEvent(wake_event_); }

Json Loop::status() const {
    return {{"tick", access_.world.tick}, {"seconds", double(access_.world.tick) * kTickSeconds}, {"paused", paused_}, {"speed", speed_}, {"achieved", paused_ ? 0.0 : achieved_}};
}

void Loop::start(bool paused) {
    paused_ = paused_ || paused;  // a restored game may already be paused
    quit_ = false;
    thread_ = std::thread([this] { run(); });
}

void Loop::stop() {
    if (!thread_.joinable()) return;
    quit_ = true;
    wake();
    thread_.join();
}

void Loop::tick_once() {
    const double before = seconds_since_start();
    access_.run_scheduled();
    access_.world.step(access_.jobs);
    access_.after_tick();
    if (access_.world.tick % 60 == 0) last_hash_ = access_.world.hash();
    tick_ms_.push_back(float((seconds_since_start() - before) * 1000));
    if (tick_ms_.size() > 600) tick_ms_.pop_front();
}

void Loop::run() {
    SetThreadDescription(GetCurrentThread(), L"sim");
    timeBeginPeriod(1);
    access_.jobs.register_thread();
    double last = seconds_since_start();
    window_start_ = last;
    window_tick_ = access_.world.tick;
    while (!quit_) {
        access_.pump();
        const double now = seconds_since_start();
        if (!paused_) debt_s_ += (now - last) * speed_;
        last = now;
        // In real time, no more than 8 ms of ticks in one go, so that commands are answered quickly even when behind.
        const double until = now + 0.008;
        if (paused_)
            while (access_.world.tick < steps_until_ && !quit_ && seconds_since_start() < until) tick_once();
        else
            while (debt_s_ >= kTickSeconds && !quit_ && seconds_since_start() < until) { tick_once(); debt_s_ -= kTickSeconds; }

        const bool behind = !paused_ && debt_s_ > kMaxDebt * speed_;
        if (behind) debt_s_ = kMaxDebt * speed_;
        const double after = seconds_since_start();
        if (after - window_start_ >= 0.5) {
            achieved_ = std::round(double(access_.world.tick - window_tick_) * kTickSeconds / (after - window_start_) * 100) / 100;
            window_start_ = after;
            window_tick_ = access_.world.tick;
            if (behind && !behind_) access_.world.emit("engine.fell_behind", 0, {{"asked", speed_}, {"achieved", achieved_}});
            behind_ = behind;
        }
        const bool more = paused_ ? access_.world.tick < steps_until_ : debt_s_ >= kTickSeconds;
        if (more) continue;
        double wait_s = paused_ ? 0.1 : (kTickSeconds - debt_s_) / speed_;
        wait_s = std::clamp(wait_s, 0.0002, 0.1);
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(wait_s * 1e7);
        SetWaitableTimerEx(timer_, &due, 0, nullptr, nullptr, nullptr, 0);
        const HANDLE handles[2] = {timer_, wake_event_};
        WaitForMultipleObjects(2, handles, FALSE, INFINITE);
    }
    access_.pump();
    access_.jobs.unregister_thread();
    timeEndPeriod(1);
}

}  // namespace ssg
