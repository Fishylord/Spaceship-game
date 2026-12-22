// Runs one Luau scenario inside a world: setup, timers and event handlers, with sg.<domain>.<verb>{} for every command.
#pragma once
#include "access/access.h"

struct lua_State;

namespace ssg {

class Script {
public:
    explicit Script(Access& access);
    ~Script();
    Script(const Script&) = delete;

    std::optional<std::string> load(const fs::path& file);  // runs the file and its setup; returns the error
    void before_tick();                                     // due timers and new events
    void time_limit();                                      // calls on_time_limit, or fails

    bool done = false, passed = false;
    std::string message;
    double limit_s = 180;
    u32 checks = 0;

private:
    friend struct ScriptApi;
    void call(const std::string& handler, const Json* argument);
    void fail(std::string why);

    struct Timer { u64 tick; std::string handler; };
    Access& access_;
    lua_State* L_{};
    std::string file_;
    size_t memory_ = 0;
    u32 work_ = 0, draws_ = 0;
    u64 seen_event_ = 0;
    int handlers_ = 0;  // registry reference
    std::vector<Timer> timers_;
    std::map<std::string, std::string> on_;
};

struct ScenarioResult {
    std::string name, message, replay;  // replay: the file, if it failed
    bool passed{};
    u32 checks{};
    u64 ticks{};
    StateHash hash;
    std::vector<StateHash> hashes;  // every 60 ticks
};
ScenarioResult run_scenario(const fs::path& file, Jobs& jobs);

}  // namespace ssg
