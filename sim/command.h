// How a command is described. One description gives checking, help, schemas, undo, script functions and the MCP tool.
#pragma once
#include "sim/world.h"

namespace ssg {

enum class CommandKind : u8 { Intent, Edit, Session };  // gameplay as a controller; change to sim data; view and tools
enum class Caller : u8 { Player, Agent, Script, Ai, Test };
const char* name_of(CommandKind k);
const char* name_of(Caller c);

struct Context {
    World& world;
    Tx* tx{};  // set for edits
    Caller caller{};
    bool dry_run{};
    std::optional<u64> reply_at_tick;  // answer only once the simulation has reached this tick
    std::function<Json()> late_result; // and then with this result instead
    std::optional<Json> log_args;      // what a replay should run, if not the arguments as given
};

using Handler = std::function<Result(Context&, const void* args)>;

struct CommandDef {
    std::string name, help;
    CommandKind kind{};
    bool on_host{};  // runs on the window thread, not the simulation thread
    bool history{};  // undo and redo: they are not themselves undone, and cannot be in a batch
    TypeDef args;
    std::vector<Json> examples;
    std::vector<std::string> events, queries;
    Handler check, apply;
    std::string domain() const { return name.substr(0, name.find('.')); }
    Json json() const;  // everything cmd.describe shows
};

struct NoArgs {};

template <class A>
struct CommandBuilder {
    CommandDef& def;
    template <class M> FieldDef& arg(std::string name, M A::*member) { return def.args.field(std::move(name), member); }
    CommandBuilder& example(Json args) { def.examples.push_back(std::move(args)); return *this; }
    CommandBuilder& raises(std::vector<std::string> events) { def.events = std::move(events); return *this; }
    CommandBuilder& see(std::vector<std::string> queries) { def.queries = std::move(queries); return *this; }
    CommandBuilder& on_host() { def.on_host = true; return *this; }
    CommandBuilder& history() { def.history = true; return *this; }
    template <class Fn> CommandBuilder& check(Fn fn) {
        def.check = [fn](Context& c, const void* a) -> Result { return fn(c, *static_cast<const A*>(a)); };
        return *this;
    }
    template <class Fn> CommandBuilder& apply(Fn fn) {
        def.apply = [fn](Context& c, const void* a) -> Result { return fn(c, *static_cast<const A*>(a)); };
        return *this;
    }
};

class CommandRegistry {
public:
    template <class A = NoArgs>
    CommandBuilder<A> add(std::string name, CommandKind kind, std::string help) {
        CommandDef& d = commands_[name];
        if (!d.name.empty()) throw std::logic_error("command registered twice: " + name);
        d.name = name;
        d.help = std::move(help);
        d.kind = kind;
        d.args = describe<A>(name, d.help);
        return {d};
    }
    const CommandDef* find(std::string_view name) const {
        const auto it = commands_.find(name);
        return it == commands_.end() ? nullptr : &it->second;
    }
    const std::map<std::string, CommandDef, std::less<>>& all() const { return commands_; }

private:
    std::map<std::string, CommandDef, std::less<>> commands_;
};

void register_ship_commands(CommandRegistry& r);
void register_helm_commands(CommandRegistry& r);
void register_weapon_commands(CommandRegistry& r);
void register_order_commands(CommandRegistry& r);
void register_squadron_commands(CommandRegistry& r);

// Gives a ship the parts, mass and handling of its type. Used on spawning, and again when the ship file changes.
void fit_out(Tx& tx, u64 ship, const ShipType& type);
void make_whole(Tx& tx, u64 ship);  // everything repaired, nothing broken off
void rearm(Tx& tx, u64 ship);       // guns, tubes and tanks full

// Values worked out from several parts, such as /ships/red_1/motion. Null if this object has no such view.
std::optional<Json> ship_view(const World& world, u64 id, std::string_view name);
const std::vector<std::string>& ship_view_names();

}  // namespace ssg
