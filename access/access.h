// The one door to the game. Keyboard, screens, scripts, tests and Claude all send commands and queries through here.
#pragma once
#include "sim/command.h"

namespace ssg {

using Reply = std::function<void(Json)>;

struct LoggedCommand {
    u64 tick{};
    u32 seq{};
    Caller caller{};
    std::string name;
    Json args;
    bool ok{};
    std::string error;
    bool replayed{};  // part of the replay log: from outside, changed the simulation, and succeeded
    Json json() const;
};

class Access {
public:
    Access(World& world, Jobs& jobs);

    World& world;
    Jobs& jobs;
    CommandRegistry commands;

    // ---- any thread
    void submit(Json envelope, Caller caller, Reply reply);
    Json call(Json envelope, Caller caller);                    // submits and waits
    void post(std::function<void()> work);                      // runs on the simulation thread between two ticks
    void publish(std::string path, Json value);                 // values other threads offer to queries, such as frame times
    void emit_from_outside(std::string type, std::string subject, Json data);
    struct Clock { bool paused = false; double speed = 1, achieved = 0; } clock;  // kept by the loop, read on the simulation thread
    std::function<void()> on_state = [] {};                     // called when the state may have changed; the renderer takes its copy here
    double newest_input_s = 0;                                  // when the player last did something that has reached the simulation
    std::function<void()> wake_sim = [] {};                     // set by the loop
    std::function<void(u64)> step_until = [](u64) {};           // set by the loop: runs on to that tick if paused

    // ---- window thread
    void pump_host();                                           // runs commands that need the window or graphics card
    void open_host();                                           // game.exe calls this; headless.exe has no window thread
    void close();                                               // answers everyone still waiting with an error, before the program ends

    // ---- simulation thread, between ticks
    void pump();                                                // handles everything waiting
    Json run(const Json& envelope, Caller caller, Reply later = {});  // one command now; null means the reply comes later
    void run_scheduled();                                       // commands stamped for this tick
    void after_tick();                                          // collects events, sends replies that waited for this tick
    Json query(const Json& args);                               // the arguments of query.get
    void provide(std::string prefix, std::function<std::optional<Json>(std::string_view rest)> fn);
    std::string save_snapshot(const std::string& label, bool readable = false);  // returns the file
    std::optional<Error> load_snapshot(const fs::path& file);
    std::map<std::string, std::pair<std::function<Json()>, std::function<void(const Json&)>>> snapshot_extras;
    CatalogLoad reload_data();                                  // from the files in data/
    CatalogLoad use_data(std::map<std::string, std::string> texts);
    void start_recording();                                     // from the state as it is now
    Json recording() const;                                     // everything needed to run it again
    std::string save_replay(const std::string& name) const;     // returns the file
    bool record_scripts = false;                                // scenario tests: their commands come from outside too
    std::vector<std::pair<u64, std::function<void()>>> each_tick;  // run after every tick until that tick

    const std::deque<Event>& events() const { return events_; }
    const std::vector<LoggedCommand>& replay_log() const { return replay_log_; }

private:
    struct Transaction { u64 tick; std::string command; Changes changes; std::vector<std::pair<std::function<void(World&)>, std::function<void(World&)>>> extras; };
    struct Waiting { u64 tick; Reply reply; Json value; std::function<Json()> late; };
    struct Scheduled { u64 tick; Json envelope; Caller caller; };
    struct HostWork { const CommandDef* def; Instance args; bool dry_run; Caller caller; Reply reply; };

    void register_core_commands();
    Result invoke(const CommandDef& def, const Json& args, Context& ctx);
    std::optional<Error> prepare(const CommandDef& def, const Json& args, Context& ctx, void* out);
    Json finish(const Json& envelope, const CommandDef* def, Caller caller, Json reply, const std::optional<Json>& log_args = {});
    Result step_history(Caller caller, u32 count, bool undo);
    Json rows_for(std::string_view path, bool& known) const;
    Json entity_json(u64 id) const;

    std::mutex mutex_;
    std::vector<std::function<void()>> inbox_;
    std::vector<HostWork> host_inbox_;
    std::map<std::string, Json, std::less<>> published_;
    std::vector<Event> outside_events_;
    bool host_open_ = false;

    std::map<std::string, std::function<std::optional<Json>(std::string_view)>, std::less<>> providers_;
    std::map<Caller, std::deque<Transaction>> undo_, redo_;
    std::vector<Waiting> waiting_;
    bool closing_ = false;
    std::vector<Scheduled> scheduled_;
    std::deque<Event> events_;
    u64 next_event_ = 1;
    std::vector<LoggedCommand> replay_log_;
    Json record_start_;
    std::vector<StateHash> record_hashes_;
    std::deque<LoggedCommand> recent_;
    std::deque<std::pair<std::string, Json>> answered_;  // replies by request_id, so a repeated request is harmless
    u64 seq_tick_ = 0, last_tick_ = 0;
    u32 seq_ = 0;
};

}  // namespace ssg
