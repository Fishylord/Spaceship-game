#include "engine/input.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ssg {
namespace {

struct Inject { std::string input; float value = 1, y = 0; u32 ticks = 1; };
struct Bind { std::string context, input, action; bool replace = false; };
struct Unbind { std::string context, input; };
struct Take { std::vector<std::string> paths; };
struct Watch {};
struct SetAxis { std::string axis = "aim"; float sensitivity = 1; };

const std::map<int, std::string>& keys() {
    static const std::map<int, std::string> k = [] {
        std::map<int, std::string> m{{VK_ESCAPE, "esc"}, {VK_TAB, "tab"}, {VK_CAPITAL, "caps"}, {VK_SPACE, "space"}, {VK_RETURN, "enter"}, {VK_BACK, "backspace"}, {VK_DELETE, "delete"}, {VK_INSERT, "insert"},
            {VK_HOME, "home"}, {VK_END, "end"}, {VK_PRIOR, "pageup"}, {VK_NEXT, "pagedown"}, {VK_LEFT, "left"}, {VK_RIGHT, "right"}, {VK_UP, "up"}, {VK_DOWN, "down"},
            {VK_LSHIFT, "lshift"}, {VK_RSHIFT, "rshift"}, {VK_LCONTROL, "lctrl"}, {VK_RCONTROL, "rctrl"}, {VK_LMENU, "lalt"}, {VK_RMENU, "ralt"},
            {VK_OEM_PERIOD, "period"}, {VK_OEM_COMMA, "comma"}, {VK_OEM_MINUS, "minus"}, {VK_OEM_PLUS, "equals"}, {VK_OEM_5, "backslash"}, {VK_OEM_1, "semicolon"}, {VK_OEM_2, "slash"}, {VK_OEM_3, "backquote"},
            {VK_OEM_4, "lbracket"}, {VK_OEM_6, "rbracket"}, {VK_OEM_7, "quote"}};
        for (char c = 'A'; c <= 'Z'; ++c) m[c] = std::string(1, char(c + 32));
        for (char c = '0'; c <= '9'; ++c) m[c] = std::string(1, c);
        for (int i = 1; i <= 12; ++i) m[VK_F1 + i - 1] = "f" + std::to_string(i);
        return m;
    }();
    return k;
}
constexpr const char* kButtons[] = {"mouse:left", "mouse:right", "mouse:middle", "mouse:4", "mouse:5"};
constexpr const char* kFlightContext = "fighter";

bool known_input(const std::string& s) {
    if (s == "mouse:move" || s == "mouse:wheel") return true;
    for (const char* b : kButtons) if (s == b) return true;
    return s.starts_with("key:") && std::ranges::any_of(keys(), [&](const auto& k) { return k.second == s.substr(4); });
}

}  // namespace

std::string Input::key_name(const InputEvent& e) {
    if (e.kind == InputEvent::Button) return e.code >= 0 && e.code < 5 ? kButtons[e.code] : "";
    const auto it = keys().find(e.code);
    return e.kind == InputEvent::Key && it != keys().end() ? "key:" + it->second : "";
}

std::vector<std::string> Input::problems(const Json& b, const Json& a, const CommandRegistry& commands) {
    std::vector<std::string> out;
    const Json contexts = b.value("contexts", Json::object());
    const Json global = contexts.value("global", Json::object());
    for (const auto& [context, list] : contexts.items())
        for (const auto& [input, action] : list.items()) {
            if (!known_input(input)) out.push_back(std::format("{}: there is no input called {}", context, input));
            if (!action.is_string() || !a.contains(action)) out.push_back(std::format("{}: {} is bound to {}, which is not in actions.json", context, input, action.dump()));
            if (context != "global" && global.contains(input)) out.push_back(std::format("{}: {} is already used everywhere", context, input));
        }
    for (const char* section : {"aim", "speed"})
        if (b.contains(section)) for (const auto& [field, v] : b[section].items())
            if (!v.is_number() || v.get<double>() < 0) out.push_back(std::format("{}: {} should be a number, 0 or more", section, field));
    for (const auto& [name, action] : a.items()) {
        if (name == "note") continue;
        if (!action.is_object()) { out.push_back(name + " should be an object"); continue; }
        const std::string cmd = action.value("cmd", "");
        const CommandDef* d = commands.find(cmd);
        if (!cmd.empty() && !d) { out.push_back(std::format("{}: there is no command {}", name, cmd)); continue; }
        if (cmd.empty() && !action.contains("special")) out.push_back(name + " does nothing");
        for (const char* part : {"args", "hold", "rate", "notch", "list"})
            if (d && action.contains(part)) for (const auto& [field, v] : action[part].items()) if (!d->args.find(field)) out.push_back(std::format("{}: {} has no argument {}", name, cmd, field));
    }
    return out;
}

Input::Input(Access& access, SceneFeed& scenes, Camera& camera) : access_(access), feed_(scenes), camera_(camera) {
    using K = CommandKind;
    {
        auto c = access_.commands.add<Inject>("input.inject", K::Session, "Acts as if a key, mouse button or the mouse itself was used. For tests and for Claude.");
        c.arg("input", &Inject::input).need().doc("Such as key:w, mouse:left, mouse:move or mouse:wheel");
        c.arg("value", &Inject::value).doc("Mouse movement to the right in counts, or wheel notches. For keys, 0 lets go");
        c.arg("y", &Inject::y).doc("Mouse movement down in counts");
        c.arg("ticks", &Inject::ticks).range(1, 36'000).doc("How long to hold it, or to spread the movement over");
        c.example({{"input", "key:lshift"}, {"ticks", 60}}).see({"/input"}).on_host();
        c.check([](Context&, const Inject& a) { return known_input(a.input) ? ok() : fail("bad_argument", std::format("There is no input called '{}'.", a.input), "input"); });
        c.apply([this](Context&, const Inject& a) {
            const double now = seconds_since_start(), until = double(feed_.scene().tick) + a.ticks;
            if (a.input == "mouse:move") mouse_inject_.push_back({a.value / float(a.ticks), a.y / float(a.ticks), until, feed_.scene().tick});
            else if (a.input == "mouse:wheel") feed({InputEvent::Wheel, now, 0, 0, a.value, false});
            else if (a.value == 0) held_.erase(a.input);
            else { press(a.input, now); if (held_.contains(a.input)) held_[a.input] = {now, until, true}; }
            return ok();
        });
    }
    {
        auto c = access_.commands.add<Bind>("input.bind", K::Session, "Binds a key to an action until the game ends. Edit data/input/standard.json to keep it.");
        c.arg("context", &Bind::context).need().doc("global, fighter, free or command");
        c.arg("input", &Bind::input).need().doc("Such as key:w");
        c.arg("action", &Bind::action).need().doc("A name in data/input/actions.json");
        c.arg("replace", &Bind::replace).doc("Take the key even if it does something else");
        c.example({{"context", "fighter"}, {"input", "key:r"}, {"action", "throttle_full"}}).see({"/input"}).on_host();
        c.apply([this](Context&, const Bind& a) {
            Json next = bindings_;
            Json& contexts = next["contexts"];
            if (!contexts.contains(a.context)) return fail("bad_argument", "'context' should be global, fighter or free.", "context");
            if (contexts[a.context].contains(a.input) && !a.replace) return fail("precondition_failed", std::format("{} already does {}. Use replace to change it.", a.input, contexts[a.context][a.input].dump()), "input");
            contexts[a.context][a.input] = a.action;
            if (const auto p = problems(next, actions_, access_.commands); !p.empty()) return fail("bad_argument", p[0], "action");
            bindings_ = std::move(next);
            return ok();
        });
    }
    {
        auto c = access_.commands.add<Unbind>("input.unbind", K::Session, "Takes a binding away until the game ends.");
        c.arg("context", &Unbind::context).need();
        c.arg("input", &Unbind::input).need();
        c.example({{"context", "fighter"}, {"input", "key:v"}}).see({"/input"}).on_host();
        c.apply([this](Context&, const Unbind& a) {
            Json& contexts = bindings_["contexts"];
            if (!contexts.contains(a.context) || !contexts[a.context].contains(a.input)) return fail("unknown_target", std::format("{} is not bound in {}.", a.input, a.context), "input");
            contexts[a.context].erase(a.input);
            held_.erase(a.input);
            return ok();
        });
    }
    {
        auto c = access_.commands.add<SetAxis>("input.set_axis", K::Session, "Sets how far the aim point moves with the mouse.");
        c.arg("axis", &SetAxis::axis).doc("Only aim for now");
        c.arg("sensitivity", &SetAxis::sensitivity).need().range(0.05, 20).doc("1 is the value in data/input/standard.json");
        c.example({{"axis", "aim"}, {"sensitivity", 1.5}}).see({"/input"}).on_host();
        c.check([](Context&, const SetAxis& a) { return a.axis == "aim" ? ok() : fail("bad_argument", "'axis' should be aim.", "axis"); });
        c.apply([this](Context&, const SetAxis& a) { bindings_["aim"]["sensitivity"] = a.sensitivity; return ok(); });
    }
    {
        auto c = access_.commands.add<Take>("control.take", K::Session, "Puts the player in a ship: keys and mouse fly it, and the camera follows.");
        c.arg("paths", &Take::paths).need().doc("One ship");
        c.example({{"paths", "/ships/red_1"}}).see({"/input", "/camera"}).on_host();
        c.check([this](Context&, const Take& a) {
            if (a.paths.size() != 1) return fail("bad_argument", "'paths' should be one ship for now.", "paths");
            const SceneShip* s = feed_.scene().find(a.paths[0]);
            if (!s) {
                std::vector<std::string> all;
                for (const auto& o : feed_.scene().ships) all.push_back(o.path);
                Result r = fail("unknown_target", std::format("There is no ship at '{}'.", a.paths[0]), "paths");
                r.error->did_you_mean = closest(a.paths[0], all);
                return r;
            }
            if (const std::string& eyes = feed_.scene().eyes; !eyes.empty() && s->side != eyes) return fail("precondition_failed", "Only ships of your own side can be flown. In spectator command every ship can: command.set_role with role spectator.", "paths");
            return s->can_fly ? ok() : fail("precondition_failed", std::format("{} has no engines or handling in its ship file yet.", s->type->name), "paths");
        });
        c.apply([this](Context&, const Take& a) {
            lose_focus();
            let_go_of_ship();
            ship = camera_.ship = a.paths[0];
            send_ship("pilot.set_manned", {{"on", true}}, 0);
            aim.reset();
            watching = false;
            if (camera_.mode == CameraMode::Free || camera_.mode == CameraMode::Fixed || camera_.mode == CameraMode::Command) camera_.mode = CameraMode::Chase;
            return ok({{"flying", ship}});
        });
    }
    {
        auto c = access_.commands.add<Watch>("control.release", K::Session, "Gives the ship back to its pilot. The player flies none and the camera is free.");
        c.example(Json::object()).see({"/input", "/camera"}).on_host();
        c.apply([this](Context&, const Watch&) {
            leave();
            if (camera_.mode != CameraMode::Free && camera_.mode != CameraMode::Command) camera_.toggle_free();
            return ok();
        });
    }
}

void Input::load() {
    reload_ = false;
    const fs::path folder = project_root() / "data" / "input";
    Json b, a;
    std::vector<std::string> wrong;
    for (auto& [name, to] : {std::pair{"standard.json", &b}, std::pair{"actions.json", &a}}) {
        try { *to = Json::parse(read_text(folder / name).value_or("")); } catch (const std::exception& e) { wrong.push_back(std::string("data/input/") + name + ": " + e.what()); }
    }
    if (wrong.empty()) wrong = problems(b, a, access_.commands);
    for (const auto& p : wrong) log_error("input: {}", p);
    problems_ = wrong;
    if (wrong.empty() || bindings_.is_null()) { bindings_ = b; actions_ = a; }  // a mistake keeps the last good keys
    if (!bindings_.is_object()) bindings_ = Json::object();
    if (!actions_.is_object()) actions_ = Json::object();
    show_keys();
}

void Input::show_keys() {
    shown_for_ = context();
    Json shown = Json::object();
    std::map<std::string, std::vector<std::string>> keys_of;  // by action
    const Json contexts = bindings_.value("contexts", Json::object());
    for (const auto& [context, list] : contexts.items())
        for (const auto& [input, action] : list.items()) {
            static const std::map<std::string, std::string> nicer{{"lctrl", "Left Ctrl"}, {"rctrl", "Right Ctrl"}, {"lshift", "Left Shift"}, {"rshift", "Right Shift"}, {"lalt", "Left Alt"}, {"ralt", "Right Alt"},
                {"period", ". (full stop)"}, {"comma", ", (comma)"}, {"minus", "- (minus)"}, {"equals", "= (equals)"}, {"backslash", "\\ (backslash)"}, {"left", "Left arrow"}, {"right", "Right arrow"}, {"up", "Up arrow"}, {"down", "Down arrow"}, {"move", "Mouse"}, {"wheel", "Mouse wheel"}};
            std::string key = input.substr(input.find(':') + 1);
            if (const auto n = nicer.find(key); n != nicer.end() && input != "mouse:left" && input != "mouse:right") key = n->second;
            else if (input.starts_with("mouse:")) key = input == "mouse:left" || input == "mouse:right" ? key + " mouse button" : "Mouse " + key;
            key[0] = char(std::toupper(key[0]));
            if (context == "global" || context == shown_for_) keys_of[action.get<std::string>()].push_back(key);
            shown[context].push_back({{"key", key}, {"input", input}, {"action", action}, {"help", actions_.value(action.get<std::string>(), Json::object()).value("help", "")}});
        }
    // The key menu: groups in the order they first appear in actions.json, in two columns of about the same height.
    std::vector<Json> groups;
    size_t rows = 0, so_far = 0;
    if (shown_for_ == "command") {  // what the mouse does there is not bound to anything
        groups.push_back({{"title", "Mouse"}, {"rows", {{{"key", "Left"}, {"help", "Choose a ship; twice: all of its kind; drag: a box round several"}}, {{"key", "Right"}, {"help", "Move there, attack an enemy, or protect a friend"}},
            {{"key", "Right, held"}, {"help", "Move there, and drag to say which way they lie"}}, {{"key", "Middle, held"}, {"help", "Turn the view"}}, {{"key", "Wheel"}, {"help", "Closer or farther"}}}}});
        rows += 7;
    }
    for (const auto& [name, action] : actions_.items()) {
        const auto k = keys_of.find(name);
        if (k == keys_of.end() || !action.is_object() || name.starts_with("command_group_")) continue;
        const std::string title = action.value("group", "Other");
        auto g = std::ranges::find_if(groups, [&](const Json& o) { return o["title"] == title; });
        if (g == groups.end()) { groups.push_back({{"title", title}, {"rows", Json::array()}}); g = groups.end() - 1; rows += 2; }
        std::string all;
        for (const auto& one : k->second) all += (all.empty() ? "" : " or ") + one;
        (*g)["rows"].push_back({{"key", all}, {"help", action.value("help", "")}});
        ++rows;
    }
    shown["menu"] = {{"left", Json::array()}, {"right", Json::array()}};
    for (auto& g : groups) {
        const size_t size = g["rows"].size() + 2;
        shown["menu"][2 * so_far + size <= rows + 2 ? "left" : "right"].push_back(std::move(g));
        so_far += size;
    }
    access_.publish("/input/bindings", std::move(shown));
}

std::string Input::context() const { return camera_.mode == CameraMode::Free ? "free" : camera_.mode == CameraMode::Command ? "command" : kFlightContext; }

std::string Input::action_of(const std::string& input) const {
    const auto contexts = bindings_.find("contexts");
    if (contexts == bindings_.end()) return {};
    for (const std::string& c : {std::string("global"), context()})
        if (contexts->contains(c) && (*contexts)[c].contains(input)) return (*contexts)[c][input];
    return {};
}

void Input::send(const std::string& cmd, Json args, double time_s) {
    access_.submit({{"cmd", cmd}, {"args", std::move(args)}, {"input_s", time_s}}, Caller::Player, [cmd](const Json& r) {
        if (!r.value("ok", false)) log_warn("input: {} was refused: {}", cmd, r["error"].value("message", ""));
    });
}
void Input::send_ship(const std::string& cmd, Json args, double time_s) {
    if (ship.empty()) return;
    args["ship"] = ship;
    sent_s_ = seconds_since_start();
    send(cmd, std::move(args), time_s);
}

void Input::feed(const InputEvent& e) {
    if (reload_) load();
    switch (e.kind) {
        case InputEvent::Key:
        case InputEvent::Button: {
            const std::string name = key_name(e);
            if (name.empty()) return;
            if (e.down) press(name, e.time_s);
            else if (const auto h = held_.find(name); h != held_.end() && !h->second.injected) held_.erase(h);
            return;
        }
        case InputEvent::MouseMove: mouse_x_ += e.x; mouse_y_ += e.y; mouse_s_ = e.time_s; return;
        case InputEvent::Wheel: {
            const std::string name = action_of("mouse:wheel");
            if (camera_.sight) sight_zoom_ = std::clamp(sight_zoom_ * std::pow(1.25f, e.y), 2.f, 30.f);
            else if (name == "camera_distance") { if (camera_.mode == CameraMode::Chase) camera_.step_distance(e.y); }
            else if (name == "camera_speed") camera_speed_ = std::clamp(camera_speed_ * std::pow(1.25f, e.y), 1.f, 1e6f);
            else if (const Json a = actions_.value(name, Json::object()); a.contains("notch")) {
                const float to = throttle_ + e.y * a["notch"].value("value", 0.f);
                set_throttle(to * throttle_ < 0 || std::abs(to) < 0.001f ? 0 : to, e.time_s);  // always stops at zero on the way through
            }
            return;
        }
        default: return;
    }
}

void Input::press(const std::string& input, double time_s) {
    if (reload_) load();
    held_[input] = {time_s, 0, false};
    const std::string name = action_of(input);
    if (!name.empty() && actions_.contains(name)) act(name, actions_[name], time_s);
}

void Input::let_go_of_ship() {
    if (feed_.scene().find(ship)) {
        if (sent_[0] != 0 || sent_[1] != 0) send_ship("helm.set_translation", {{"right", 0}, {"up", 0}}, 0);
        if (sent_[2] != 0) send_ship("helm.set_turn", {{"roll", 0}}, 0);
        if (turn_[0] != 0 || turn_[1] != 0) send_ship("helm.set_turn", {{"yaw", 0}, {"pitch", 0}}, 0);
        if (drift_ && !decoupled_) send_ship("helm.set_assist", {{"translation", true}}, 0);
        if (firing_) send_ship("weapon.fire", {{"on", false}}, 0);
        if (gunner_ && look_sent_) send_ship("weapon.aim", Json::object(), 0);
        send_ship("pilot.set_manned", {{"on", false}}, 0);
    }
    firing_ = gunner_ = false;
    look_sent_.reset();
    sent_[0] = sent_[1] = sent_[2] = turn_[0] = turn_[1] = 0;
    turning_[0] = turning_[1] = drift_ = aim_changed_ = false;
    sent_s_ = -1;  // so that the new ship's own settings are read
}

void Input::leave() {
    lose_focus();
    let_go_of_ship();
    ship.clear();
    aim.reset();
    watching = true;
}

void Input::watch(const std::string& path) {
    if (!ship.empty()) { let_go_of_ship(); ship.clear(); aim.reset(); }
    watching = true;
    camera_.ship = path;
    camera_.mode = CameraMode::Chase;
}

void Input::lose_focus() { held_.clear(); mouse_x_ = mouse_y_ = 0; }

void Input::set_throttle(float v, double time_s) {
    throttle_ = std::clamp(v, -1.f, 1.f);
    (void)time_s;
    sent_s_ = seconds_since_start();
}

void Input::act(const std::string& name, const Json& a, double time_s) {
    const std::string cmd = a.value("cmd", ""), special = a.value("special", "");
    const Scene& scene = feed_.scene();
    if (!scene.eyes.empty() && (cmd == "battle.open" || (cmd.starts_with("sim.") && special != "pause"))) { if (command_key) command_key(cmd == "battle.open" ? "command_setup" : "command_locked", a); }  // a player plays: no set-up, normal time
    else if (special.starts_with("command_")) { if (command_key) command_key(special, a); }
    else if (special == "free_mouse" && camera_.mode == CameraMode::Command) { if (command_key) command_key("command_cancel", a); }
    else if (special == "pause") send(cmd, {{"paused", !scene.paused}}, time_s);
    else if (special == "free_mouse" || special == "squadron_mouse") mouse_free = !mouse_free;
    else if (special == "developer_panels") { developer_panels = !developer_panels; mouse_free = developer_panels; }
    else if (special == "free_camera") camera_.toggle_free();
    else if (special == "next_ship") {
        std::vector<std::string> all;
        for (const auto& s : scene.ships) if (s.can_fly && (scene.eyes.empty() || s.side == scene.eyes)) all.push_back(s.path);
        if (all.empty()) return;
        const auto at = std::ranges::find(all, ship);
        send(cmd, {{"paths", at == all.end() || at + 1 == all.end() ? all.front() : *(at + 1)}}, time_s);
    }
    else if (special == "adjust") { if (const SceneShip* s = scene.find(ship); s && s->has_guns) send_ship(cmd, {{"on", !s->fire.adjust}}, time_s); }
    else if (special == "next_weapon") { if (const SceneShip* s = scene.find(ship); s && s->has_guns) send_ship(cmd, Json::object(), time_s); }
    else if (special == "lock_target") {
        const SceneShip* s = scene.find(ship);
        if (!s || !s->has_guns) return;
        const SceneShip* o = pointed_at(*s);
        if (o && !(s->fire.locked && s->fire.target.id == o->id)) send_ship(cmd, {{"target", o->path}}, time_s);
        else if (s->fire.locked) send_ship("weapon.clear_target", Json::object(), time_s);
    }
    else if (special == "self_choose") { if (const SceneShip* s = scene.find(ship); s && s->has_guns) send_ship(cmd, Json::object(), time_s); }
    else if (special == "launch") { if (const SceneShip* s = scene.find(ship); s && s->missiles) send_ship(cmd, {{"count", std::max<size_t>(1, s->type->launchers.size() / 10)}}, time_s); }  // a ship with eighty tubes sends off a few at a time
    else if (special == "land") { if (const SceneShip* s = scene.find(ship); s && s->type->radius_m < 60) send_ship(cmd, {{"on", !s->asked}}, time_s); }
    else if (special == "hangar") {
        const SceneShip* s = scene.find(ship);
        if (s && s->hangars) send_ship(s->recalled || std::ranges::none_of(scene.ships, [&](const SceneShip& o) { return o.home == s->id && !o.inside && !o.destroyed; }) ? cmd : "hangar.recall", Json::object(), time_s);
    }
    else if (special == "doors") { if (const SceneShip* s = scene.find(ship); s && !s->type->doors.empty()) send_ship(cmd, {{"order", "toggle"}}, time_s); }
    else if (special == "next_camera") camera_.next_mode();
    else if (special == "decoupled") {
        decoupled_ = !decoupled_;
        send_ship(cmd, {{"translation", !decoupled_}, {"limiter", !decoupled_}}, time_s);
        if (decoupled_) throttle_ = 0;  // engines rest until a key is held; coupling again keeps the speed you have
        else if (const SceneShip* s = scene.find(ship)) throttle_ = std::clamp(float(dot(s->velocity, to_double(forward_of(s->rot1))) / s->handling.speed_limit_mps), -1.f, 1.f);
    } else if (a.contains("list")) {
        const auto& list = a["list"].begin().value();
        const std::string field = a["list"].begin().key();
        size_t at = 0;
        for (size_t i = 0; i < list.size(); ++i) if (std::abs(list[i].get<double>() - scene.speed) < std::abs(list[at].get<double>() - scene.speed)) at = i;
        const i64 to = std::clamp<i64>(i64(at) + a.value("move", 1), 0, i64(list.size()) - 1);
        send(cmd, {{field, list[size_t(to)]}}, time_s);
    } else if (cmd == "helm.set_throttle" && a.contains("args")) set_throttle(a["args"].value("value", 0.f), time_s);
    else if (a.contains("args") && !(name == "step" && !scene.paused)) {
        if (cmd.starts_with("helm.")) send_ship(cmd, a["args"], time_s); else send(cmd, a["args"], time_s);
        if (a.contains("repeat_s")) repeat_at_[name] = seconds_since_start() + 0.3;
    }
}

float Input::held_sum(const std::string& cmd, const char* field) const {
    float sum = 0;
    for (const auto& [input, h] : held_) {
        const auto a = actions_.find(action_of(input));
        if (a != actions_.end() && a->value("cmd", "") == cmd && a->contains("hold")) sum += (*a)["hold"].value(field, 0.f);
    }
    return std::clamp(sum, -1.f, 1.f);
}

const SceneShip* Input::pointed_at(const SceneShip& s) const {
    const View& view = camera_.view();
    const Vec3 way = gunner_ || !aim ? forward_of(gunner_ ? view.rot : s.rot1) : *aim;
    const DVec3 from = gunner_ ? view.pos : s.pos1;
    const SceneShip* best = nullptr;
    float least = 12;  // degrees past its edge
    for (const SceneShip& o : feed_.scene().ships) {
        if (o.id == s.id || o.destroyed) continue;
        const Vec3 d = to_float(o.pos1 - from);
        const float reach = length(d), off = std::atan2(length(cross(way, d)), dot(way, d)) / kRadPerDeg, edge = std::asin(std::min(1.f, 0.6f * o.type->radius_m / std::max(1.f, reach))) / kRadPerDeg;
        const float miss = off - edge;
        if (miss < least) { least = std::max(miss, off * 0.02f - 1); best = &o; }
    }
    return best;
}

// The spot under the reticle, as the picture shows it. On a hull the turrets are told which ship and where on it, so that they stay
// there however it moves. Beside one: as far away as the ship it only just misses, else as the target, else somewhere far off.
void Input::point_turrets(const SceneShip& s) {
    const Scene& scene = feed_.scene();
    if (scene.tick == look_tick_) return;
    const View& view = camera_.view();
    const DVec3 way = to_double(forward_of(view.rot));
    const double most = 60000;
    double nearest = most, beside = 4 * kRadPerDeg, reach = 9000;
    const SceneShip* on = nullptr;
    if (const auto o = std::ranges::find(scene.ships, s.fire.target.id, &SceneShip::id); s.fire.target.id && o != scene.ships.end())
        if (const double along = dot(o->pos1 - view.pos, way); along > 0) reach = along;
    for (const SceneShip& o : scene.ships) {
        if (o.id == s.id || o.inside) continue;
        const Pose at = feed_.pose(o, false);
        const DVec3 d = at.pos - view.pos;
        const double along = dot(d, way), off = length(d - way * along), radius = o.type->radius_m;
        if (along > 0 && !o.destroyed) if (const double gap = std::atan2(std::max(0.0, off - radius), along) + 0.1 * std::atan2(off, along); gap < beside) { beside = gap; reach = along; }
        if (along < -radius || along - radius > nearest || off > radius) continue;
        const DQuat to = conjugate(normalized(to_double(at.rot)));
        if (const auto hit = o.type->first(rotate(to, d * -1.0), rotate(to, way * most - d), o.now); hit && hit->when * most < nearest) { nearest = hit->when * most; on = &o; }  // not what has broken off
    }
    if (on) reach = nearest;
    camera_.reticle_on(reach);
    const DVec3 place = view.pos + way * reach;
    Vec3 spot;
    if (on) { const Pose at = feed_.pose(*on, false); spot = to_float(rotate(conjugate(normalized(to_double(at.rot))), place - at.pos)); }
    else spot = to_float(place - feed_.pose(s, true).pos);
    const u64 whose = on ? on->id : 0;
    if (look_sent_ && s.fire.looking && whose == look_on_ && length(spot - *look_sent_) < 3e-4 * reach) return;
    look_sent_ = spot;
    look_on_ = whose;
    look_tick_ = scene.tick;
    Json args = {{"point", {{"right_m", spot.x}, {"up_m", spot.y}, {"fwd_m", -spot.z}}}};
    if (on) args["on"] = on->path;
    send_ship("weapon.aim", std::move(args), mouse_s_);
}

void Input::update(double dt) {
    if (reload_) load();
    if (shown_for_ != context()) show_keys();
    const Scene& scene = feed_.scene();
    const double now = seconds_since_start();
    std::erase_if(held_, [&](const auto& h) { return h.second.injected && double(scene.tick) >= h.second.until_tick; });
    for (auto& m : mouse_inject_) {
        const double steps = std::min(double(scene.tick), m.until_tick) - double(m.last_tick);
        mouse_x_ += m.x * float(steps);
        mouse_y_ += m.y * float(steps);
        if (steps > 0) mouse_s_ = now;
        m.last_tick = scene.tick;
    }
    std::erase_if(mouse_inject_, [&](const auto& m) { return double(scene.tick) >= m.until_tick; });

    double newest = mouse_s_;
    std::set<std::string> doing;  // specials being held
    float rate = 0;
    for (const auto& [input, h] : held_) {
        const std::string name = action_of(input);
        const auto a = actions_.find(name);
        if (a == actions_.end()) continue;
        newest = std::max(newest, h.since);
        if (a->contains("special")) doing.insert((*a)["special"].get<std::string>());
        if (a->contains("rate") && !(choosing && (input == "key:lctrl" || input == "key:lshift"))) rate += (*a)["rate"].value("value", 0.f);
        if (a->contains("repeat_s") && scene.paused && now >= repeat_at_[name]) { repeat_at_[name] = now + a->value("repeat_s", 0.1); send(a->value("cmd", ""), (*a)["args"], now); }
    }

    holding.clear();
    if (camera_.mode == CameraMode::Command) {
        holding = std::move(doing);
        mouse_x_ = mouse_y_ = 0;
        access_.publish("/input", {{"context", context()}, {"flying", ship}, {"mouse_free", mouse_free}, {"problems", problems_}});
        return;
    }

    if (const bool fire = doing.contains("fire"); fire != firing_)
        if (const SceneShip* s = scene.find(ship); s && s->has_guns) { send_ship("weapon.fire", {{"on", fire}}, newest); firing_ = fire; }

    camera_.look_around(doing.contains("look_around"));
    if (sight_zoom_ <= 0) sight_zoom_ = bindings_.value("aim", Json::object()).value("zoom", 5.f);
    camera_.sight = doing.contains("zoom") && camera_.mode != CameraMode::Free && camera_.mode != CameraMode::Fixed;
    camera_.zoom = camera_.sight ? sight_zoom_ : 1.f;
    const float per_count = 1 / camera_.zoom * bindings_.value("aim", Json::object()).value("deg_per_count", 0.05f) * bindings_.value("aim", Json::object()).value("sensitivity", 1.f);
    const float turn_right = mouse_x_ * per_count, turn_up = -mouse_y_ * per_count;
    mouse_x_ = mouse_y_ = 0;
    if (camera_.mode == CameraMode::Free) {
        camera_.look(turn_right, turn_up);
        Vec3 go{float(doing.contains("camera_right")) - float(doing.contains("camera_left")), float(doing.contains("camera_up")) - float(doing.contains("camera_down")), float(doing.contains("camera_back")) - float(doing.contains("camera_forward"))};
        camera_.move(go * float(camera_speed_ * (doing.contains("camera_fast") ? 8 : 1) * dt));
        return;
    }

    // Whose ship: the one taken, or the first that can fly.
    const SceneShip* s = scene.find(ship);
    if (!s || !s->can_fly) {
        ship.clear();
        s = nullptr;
        gunner_ = false;
        if (watching) {
            if (const SceneShip* o = scene.find(camera_.ship); o && camera_.mode == CameraMode::Chase) { camera_.orbit(true, forward_of(o->rot1)); camera_.look(turn_right, turn_up); }
            return;
        }
        for (const auto& o : scene.ships) if (o.can_fly && !o.destroyed && (scene.eyes.empty() || o.side == scene.eyes)) { s = &o; ship = camera_.ship = o.path; aim.reset(); throttle_ = o.helm.throttle; break; }
        if (!s) return;
    }
    // Ships that fly themselves have to know which one the player has. Without any, looking on must not change the simulation.
    if (!s->manned && now > manned_sent_s_ + 0.5 && std::ranges::any_of(scene.ships, [](const SceneShip& o) { return o.stance != Stance::None; })) {
        send_ship("pilot.set_manned", {{"on", true}}, 0);
        manned_sent_s_ = now;
    }
    const Pose pose = feed_.pose(*s, true);
    const Vec3 nose = forward_of(pose.rot);
    gunner_ = s->has_guns && s->type->guns.empty();
    camera_.orbit(gunner_, nose);

    // Someone else may fly it too: follow what they set, unless we have just set something ourselves.
    if (now - sent_s_ > 0.5 && !drift_) {
        decoupled_ = !s->helm.assist_translation;
        if (!decoupled_) throttle_ = sent_throttle_ = s->helm.throttle;
        if (aim && s->helm.aiming && !aim_changed_) aim = s->helm.aim;
        else if (!s->helm.aiming) aim.reset();
    }

    if (gunner_) {
        camera_.look(turn_right, turn_up);
        if (!doing.contains("look_around") && camera_.mode != CameraMode::Fixed) point_turrets(*s);  // a camera set down somewhere is not the gunner's view
    } else if (doing.contains("look_around")) camera_.look(turn_right, turn_up);
    else if (turn_right != 0 || turn_up != 0) {
        if (!aim) aim = nose;
        const Quat view = camera_.view().rot;
        Vec3 a = rotate(axis_angle(rotate(view, {0, 1, 0}), -turn_right * kRadPerDeg) * axis_angle(rotate(view, {1, 0, 0}), turn_up * kRadPerDeg), *aim);
        const float limit = bindings_["aim"].value(camera_.mode == CameraMode::Cockpit ? "cockpit_limit_deg" : "limit_deg", 60.f) * kRadPerDeg;
        const float angle = std::acos(std::clamp(dot(a, nose), -1.f, 1.f));
        if (angle > limit) a = nose * std::cos(limit) + normalized(a - nose * dot(a, nose)) * std::sin(limit);
        aim = normalized(a);
        aim_changed_ = true;
    }
    // The turn keys steer with the engines. On the axis being turned the aim point stays on the nose until the turn has
    // died down, so letting go stops the turn instead of swinging back. The other axis stays as the mouse left it.
    const float turn[2]{held_sum("helm.face", "yaw"), held_sum("helm.face", "pitch")};
    if (turn[0] != 0 || turn[1] != 0 || turning_[0] || turning_[1]) {
        const Quat to_ship = conjugate(pose.rot);
        const Vec3 spin = rotate(to_ship, s->spin_radps);
        Vec3 a = rotate(to_ship, aim.value_or(nose));
        const bool side = turn[0] != 0 || turning_[0], up = turn[1] != 0 || turning_[1];
        a = {side ? 0 : a.x, up ? 0 : a.y, -std::max(0.05f, std::hypot(side ? a.x : 0, up ? a.y : 0, a.z))};
        aim = normalized(rotate(pose.rot, a));
        aim_changed_ = true;
        turning_[0] = turn[0] != 0 || (turning_[0] && std::abs(spin.y) > 0.02f * s->handling.yaw_dps * kRadPerDeg);
        turning_[1] = turn[1] != 0 || (turning_[1] && std::abs(spin.x) > 0.02f * s->handling.pitch_dps * kRadPerDeg);
        if (turn[0] != turn_[0] || turn[1] != turn_[1]) mouse_s_ = newest;
    }
    if (aim_changed_ && aim && scene.tick != face_tick_) {  // at most once a tick; it carries a direction, so the camera does not matter to a replay
        send_ship("helm.face", {{"direction", {{"right", aim->x}, {"up", aim->y}, {"fwd", -aim->z}}}, {"yaw", turn[0]}, {"pitch", turn[1]}}, mouse_s_);
        turn_[0] = turn[0];
        turn_[1] = turn[1];
        face_tick_ = scene.tick;
        aim_changed_ = false;
    }

    const bool drift = doing.contains("drift");
    if (drift != drift_) {
        drift_ = drift;
        if (!decoupled_) send_ship("helm.set_assist", {{"translation", !drift}}, now);
    }
    // The speed keys start gently and grow while held, equally for every ship. Slowing down stops at zero for a moment, so
    // that stopping is easy; holding on, or pressing again, goes into reverse.
    const float way = rate > 0 ? 1.f : rate < 0 ? -1.f : 0.f;
    if (way != speed_way_) { speed_way_ = way; speed_held_s_ = zero_wait_s_ = 0; }
    if (way != 0 && !drift_ && !decoupled_) {
        const Json feel = bindings_.value("speed", Json::object());
        const float first = feel.value("first_per_s", 0.2f), most = feel.value("most_per_s", 1.f), build_s = feel.value("build_s", 1.2f);
        sent_s_ = now;
        if (zero_wait_s_ > 0) zero_wait_s_ -= float(dt);
        else {
            speed_held_s_ += float(dt);
            const float grown = build_s > 0 ? std::min(1.f, speed_held_s_ / build_s) : 1.f;
            const float to = throttle_ + rate * (first + (most - first) * std::pow(grown, 1.5f)) * float(dt);
            if (throttle_ * to < 0) { throttle_ = speed_held_s_ = 0; zero_wait_s_ = feel.value("wait_at_zero_s", 0.4f); }
            else throttle_ = std::clamp(to, -1.f, 1.f);
        }
    }
    // While drifting or decoupled the throttle keys push only while held.
    const float throttle = drift_ || decoupled_ ? (rate > 0 ? 1.f : rate < 0 ? -1.f : 0.f) : throttle_;
    if (decoupled_) throttle_ = 0;
    if (throttle != sent_throttle_ && scene.tick != throttle_tick_) {
        send_ship("helm.set_throttle", {{"value", throttle}}, newest);
        sent_throttle_ = throttle;
        throttle_tick_ = scene.tick;
    }
    const float right = held_sum("helm.set_translation", "right"), up = held_sum("helm.set_translation", "up"), roll = held_sum("helm.set_turn", "roll");
    if (right != sent_[0] || up != sent_[1]) { send_ship("helm.set_translation", {{"right", right}, {"up", up}}, newest); sent_[0] = right; sent_[1] = up; }
    if (roll != sent_[2]) { send_ship("helm.set_turn", {{"roll", roll}}, newest); sent_[2] = roll; }

    access_.publish("/input", {{"context", context()}, {"flying", ship}, {"mouse_free", mouse_free}, {"throttle", throttle_}, {"drift", drift_}, {"decoupled", decoupled_}, {"problems", problems_}});
}

}  // namespace ssg
