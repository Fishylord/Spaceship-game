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
    std::function<void()> wake_sim = [] {};                     // set by the loop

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
    std::string save_snapshot(const std::string& label);        // returns the file
    std::optional<Error> load_snapshot(const fs::path& file);
    std::map<std::string, std::pair<std::function<Json()>, std::function<void(const Json&)>>> snapshot_extras;
    CatalogLoad reload_data();

    const std::deque<Event>& events() const { return events_; }
    const std::vector<LoggedCommand>& replay_log() const { return replay_log_; }

private:
    struct Transaction { u64 tick; std::string command; Changes changes; std::vector<std::pair<std::function<void(World&)>, std::function<void(World&)>>> extras; };
    struct Waiting { u64 tick; Reply reply; Json value; };
    struct Scheduled { u64 tick; Json envelope; Caller caller; };
    struct HostWork { const CommandDef* def; Instance args; bool dry_run; Caller caller; Reply reply; };

    void register_core_commands();
    Result invoke(const CommandDef& def, const Json& args, Context& ctx);
    std::optional<Error> prepare(const CommandDef& def, const Json& args, Context& ctx, void* out);
    Json finish(const Json& envelope, const CommandDef* def, Caller caller, Json reply);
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
    std::deque<LoggedCommand> recent_;
    std::deque<std::pair<std::string, Json>> answered_;  // replies by request_id, so a repeated request is harmless
    u64 seq_tick_ = 0;
    u32 seq_ = 0;
};

}  // namespace ssg
