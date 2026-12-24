#include "engine/battles.h"
#include "base/files.h"

namespace ssg {
namespace {

struct Toggle { bool toggle = false; };
struct None {};
struct Choose { std::optional<std::string> type, side, stance; std::optional<u32> count; std::optional<float> apart_m; };
struct OnShip { std::string ship; };
struct Named { std::string name; };

const std::vector<std::string> kStances{"hostile", "neutral", "passive", "none"};
constexpr const char* kStanceNames[] = {"Nobody", "Neutral", "Hostile", "Passive"};  // as Stance
constexpr const char* kStanceIds[] = {"none", "neutral", "hostile", "passive"};

std::string short_name(const std::string& path) { return path.substr(path.rfind('/') + 1); }
Json place_json(DVec3 p) { return {{"right_m", std::round(p.x * 10) / 10}, {"up_m", std::round(p.y * 10) / 10}, {"fwd_m", std::round(-p.z * 10) / 10}}; }

}  // namespace

std::vector<DVec3> Battles::places(const std::vector<Spot>& taken, int team, u32 count, float radius, double apart_m) {
    const double yaw = heading(team) * kRadPerDeg;
    const DVec3 ahead{std::sin(yaw), 0, -std::cos(yaw)}, right{std::cos(yaw), 0, std::sin(yaw)};
    const double step = radius * 2.6 + 25;
    std::vector<Spot> all = taken;
    std::vector<DVec3> out;
    for (int row = 0; row < 400 && out.size() < count; ++row)
        for (int k = 0; k < 21 && out.size() < count; ++k) {
            const int side = k % 2 ? (k + 1) / 2 : -(k / 2);  // 0, 1, -1, 2, -2 ...
            const DVec3 at = ahead * -(apart_m * 0.5 + radius + row * step) + right * (side * step) + DVec3{0, (std::abs(side) + row) % 2 * radius * 0.6, 0};
            if (std::ranges::any_of(all, [&](const Spot& s) { return length(s.at - at) < (s.radius + radius) * 1.15 + 20; })) continue;
            out.push_back(at);
            all.push_back({at, radius});
        }
    return out;
}

std::pair<Json, Json> Battles::sort_out(const Json& scene, const CommandRegistry& commands) {
    Json edits = Json::array(), orders = Json::array();
    for (const Json& c : scene.value("commands", Json::array())) {
        const CommandDef* d = commands.find(c.value("cmd", ""));
        (d && d->kind != CommandKind::Edit ? orders : edits).push_back(c);
    }
    return {std::move(edits), std::move(orders)};
}

Battles::Battles(Access& access, SceneFeed& feed, Input& input, Camera& camera) : access_(access), feed_(feed), input_(input), camera_(camera) {
    using K = CommandKind;
    auto ship_known = [this](Context&, const OnShip& a) {
        if (feed_.scene().find(a.ship)) return ok();
        std::vector<std::string> all;
        for (const auto& s : feed_.scene().ships) all.push_back(s.path);
        Result r = fail("unknown_target", std::format("There is no ship at '{}'.", a.ship), "ship");
        r.error->did_you_mean = closest(a.ship, all);
        return r;
    };
    auto quiet = [this](const char* cmd, Json args) { send(cmd, std::move(args)); };
    {
        auto c = access.commands.add<Toggle>("battle.open", K::Session, "Opens the battle screen, where ships of any team are added, set up and removed. The player stops flying and watches, and time stands still until the start.");
        c.arg("toggle", &Toggle::toggle).doc("Close it if it is already open");
        c.example(Json::object()).see({"/battle"}).on_host();
        c.apply([this, quiet](Context&, const Toggle& a) {
            if (on && a.toggle) {
                on = false;
                quiet("ui.close", {{"screen", "battle"}});
                if (held_ && feed_.scene().paused) quiet("sim.pause", {{"paused", false}});
                held_ = false;
                return ok({{"open", false}});
            }
            if (role && !role().empty()) return fail("precondition_failed", "A player cannot change the battle. Switch to spectator command first: command.set_role with role spectator.");
            if (!on) {
                on = true;
                note_.clear();
                held_ = !feed_.scene().paused;
                if (held_) quiet("sim.pause", {{"paused", true}});
                next_ = 0;
                quiet("ui.open", {{"screen", "battle"}});
                if (opened) opened();
                input_.mouse_free = true;
            }
            return ok({{"open", true}});
        });
    }
    {
        auto c = access.commands.add<Choose>("battle.choose", K::Session, "Chooses what battle.add puts into space.");
        c.arg("type", &Choose::type).doc("Folder name in data/ships");
        c.arg("side", &Choose::side).doc("A team in data/battle.json");
        c.arg("stance", &Choose::stance).one_of(kStances).doc("How its pilot behaves; none: nobody flies it");
        c.arg("count", &Choose::count).range(1, 50);
        c.arg("apart_m", &Choose::apart_m).range(500, 100000).doc("Distance between the teams' first rows");
        c.example({{"type", "tie_ln"}, {"side", "empire"}, {"stance", "hostile"}, {"count", 5}}).see({"/battle"}).on_host();
        c.check([this](Context&, const Choose& a) {
            const auto& data = feed_.scene().catalog;
            if (a.type && data && !data->ships.contains(*a.type)) {
                std::vector<std::string> names;
                for (const auto& [id, t] : data->ships) names.push_back(id);
                Result r = fail("unknown_target", std::format("There is no ship type '{}'.", *a.type), "type");
                r.error->did_you_mean = closest(*a.type, names);
                return r;
            }
            return ok();
        });
        c.apply([this](Context&, const Choose& a) {
            type_ = a.type.value_or(type_);
            side_ = a.side.value_or(side_);
            stance_ = a.stance.value_or(stance_);
            count_ = a.count.value_or(count_);
            apart_m_ = a.apart_m.value_or(float(apart_m_));
            next_ = 0;
            return ok();
        });
    }
    {
        auto c = access.commands.add<None>("battle.add", K::Session, "Adds the chosen ships in rows on their team's side, facing the middle, clear of what is already there.");
        c.example(Json::object()).see({"/battle", "/ships"}).on_host();
        c.apply([this](Context&, const None&) {
            const Scene& scene = feed_.scene();
            const auto type = scene.catalog ? scene.catalog->ships.find(type_) : std::map<std::string, ShipType>::const_iterator{};
            if (!scene.catalog || type == scene.catalog->ships.end()) return fail("precondition_failed", "The ship files are not read yet.");
            std::vector<Spot> taken;
            for (const SceneShip& s : scene.ships) taken.push_back({s.pos1, s.type->radius_m});
            const auto spots = places(taken, team_index(side_), count_, type->second.radius_m, apart_m_);
            const size_t cut = type_.rfind('_');
            const std::string base = cut == std::string::npos ? type_ : type_.substr(0, cut);
            Json items = Json::array();
            u32 number = 1;
            for (const DVec3& at : spots) {
                std::string id;
                do id = std::format("{}_{}", base, number++); while (scene.find("/ships/" + id));
                items.push_back({{"cmd", "ship.spawn"}, {"args", {{"type", type_}, {"id", id}, {"side", side_}, {"stance", stance_}, {"at", place_json(at)}, {"face", {{"yaw_deg", heading(team_index(side_))}}}}}});
            }
            const size_t n = items.size();
            send("cmd.batch", {{"items", std::move(items)}}, [this](const Json& r) { if (!r.value("ok", false)) log_warn("battle: {}", r["error"].value("message", "")); });
            look_s_ = seconds_since_start() + 0.3;
            return ok({{"added", n}});
        });
    }
    {
        auto c = access.commands.add<OnShip>("battle.next_side", K::Session, "Moves a ship to the next team.");
        c.arg("ship", &OnShip::ship).need();
        c.example({{"ship", "/ships/red_1"}}).on_host();
        c.check(ship_known);
        c.apply([this, quiet](Context&, const OnShip& a) {
            const int n = int(teams_.size());
            if (!n) return fail("precondition_failed", "data/battle.json names no teams.");
            quiet("ship.set_side", {{"ship", a.ship}, {"side", teams_[size_t((team_index(feed_.scene().find(a.ship)->side) + 1) % n)].id}});
            next_ = 0;
            return ok();
        });
    }
    {
        auto c = access.commands.add<OnShip>("battle.next_stance", K::Session, "Gives a ship's pilot the next way to behave: hostile, neutral, passive, nobody.");
        c.arg("ship", &OnShip::ship).need();
        c.example({{"ship", "/ships/red_1"}}).on_host();
        c.check(ship_known);
        c.apply([this, quiet](Context&, const OnShip& a) {
            const std::string now = kStanceIds[size_t(feed_.scene().find(a.ship)->stance)];
            const auto at = std::ranges::find(kStances, now);
            quiet("pilot.set_stance", {{"ship", a.ship}, {"stance", at == kStances.end() || at + 1 == kStances.end() ? kStances.front() : *(at + 1)}});
            next_ = 0;
            return ok();
        });
    }
    {
        auto c = access.commands.add<OnShip>("battle.watch", K::Session, "Follows a ship with the camera while its pilot flies it. The mouse looks round it and the wheel moves closer.");
        c.arg("ship", &OnShip::ship).need();
        c.example({{"ship", "/ships/red_1"}}).on_host();
        c.check(ship_known);
        c.apply([this](Context&, const OnShip& a) { input_.watch(a.ship); return ok(); });
    }
    {
        auto c = access.commands.add<OnShip>("battle.fly", K::Session, "Closes the battle screen and puts the player in a ship.");
        c.arg("ship", &OnShip::ship).need();
        c.example({{"ship", "/ships/red_1"}}).on_host();
        c.check(ship_known);
        c.apply([this, quiet](Context&, const OnShip& a) {
            quiet("control.take", {{"paths", a.ship}});
            on = held_ = false;
            if (feed_.scene().paused) quiet("sim.pause", {{"paused", false}});
            quiet("ui.close", {{"screen", "battle"}});
            input_.mouse_free = false;
            return ok();
        });
    }
    {
        auto c = access.commands.add<None>("battle.show_all", K::Session, "Moves the camera back until every ship is in the picture.");
        c.example(Json::object()).on_host();
        c.apply([this](Context&, const None&) { show_all(); return ok(); });
    }
    {
        auto c = access.commands.add<None>("battle.start", K::Session, "Starts the fight, or holds it. The first start remembers how everything stood, for battle.restart.");
        c.example(Json::object()).see({"/battle"}).on_host();
        c.apply([this, quiet](Context&, const None&) {
            const bool paused = feed_.scene().paused;
            if (paused && !begun_) { start_ = as_commands(); begun_ = true; }
            quiet("sim.pause", {{"paused", !paused}});
            if (paused && on) { on = held_ = false; quiet("ui.close", {{"screen", "battle"}}); }  // the panels of the set-up make room for the fight
            next_ = 0;
            return ok({{"running", paused}});
        });
    }
    {
        auto c = access.commands.add<None>("battle.restart", K::Session, "Puts every ship back as it was when the fight began, whole again, and waits.");
        c.example(Json::object()).on_host();
        c.apply([this](Context&, const None&) {
            if (start_.is_null()) return fail("precondition_failed", "Nothing has been started yet.");
            auto [edits, orders] = sort_out({{"commands", start_}}, access_.commands);
            build(std::move(edits), std::move(orders), false);
            return ok();
        });
    }
    {
        auto c = access.commands.add<None>("battle.clear", K::Session, "Removes every ship and waits for new ones.");
        c.example(Json::object()).on_host();
        c.apply([this](Context&, const None&) { build(Json::array(), Json::array(), true); return ok(); });
    }
    {
        auto c = access.commands.add<Named>("scene.load", K::Session, "Replaces everything with a scene from data/scenes and waits for the start.");
        c.arg("name", &Named::name).need().doc("File name without .json");
        c.example({{"name", "first_flight"}}).see({"/battle"}).on_host();
        c.apply([this](Context&, const Named& a) {
            const fs::path file = project_root() / "data" / "scenes" / (a.name + ".json");
            if (a.name.find_first_of("/\\.") != std::string::npos || !fs::exists(file)) {
                std::vector<std::string> all;
                std::error_code ec;
                for (const auto& f : fs::directory_iterator(project_root() / "data" / "scenes", ec)) all.push_back(f.path().stem().string());
                Result r = fail("unknown_target", std::format("There is no scene called '{}'.", a.name), "name");
                r.error->did_you_mean = closest(a.name, all);
                return r;
            }
            const Json scene = Json::parse(read_text(file).value_or(""), nullptr, false);
            if (!scene.is_object()) return fail("bad_data", std::format("{} is not valid JSON.", shown_path(file)), "name");
            auto [edits, orders] = sort_out(scene, access_.commands);
            build(std::move(edits), std::move(orders), true);
            scene_name_ = a.name;
            return ok();
        });
    }
    {
        auto c = access.commands.add<Named>("scene.save", K::Session, "Saves the ships as they stand, with their teams and stances, as a scene in data/scenes.");
        c.arg("name", &Named::name).need().doc("Lowercase letters, digits and underscores");
        c.example({{"name", "my_battle"}}).on_host();
        c.check([](Context&, const Named& a) { return !a.name.empty() && a.name.size() <= 40 && std::ranges::all_of(a.name, [](char x) { return (x >= 'a' && x <= 'z') || (x >= '0' && x <= '9') || x == '_'; }) ? ok() : fail("bad_argument", "'name' may only have lowercase letters, digits and underscores.", "name"); });
        c.apply([this](Context& x, const Named& a) {
            if (x.dry_run) return ok();
            const fs::path file = project_root() / "data" / "scenes" / (a.name + ".json");
            const Json old = Json::parse(read_text(file).value_or(""), nullptr, false);
            if (fs::exists(file) && !(old.is_object() && old.value("saved_by_player", false))) return fail("precondition_failed", std::format("{} came with the game. Choose another name.", a.name), "name");
            std::string out = std::format("{{\n  \"title\": \"{}\",\n  \"saved_by_player\": true,\n  \"commands\": [", a.name);
            bool first = true;
            for (const Json& one : as_commands()) { out += (first ? "\n    " : ",\n    ") + one.dump(); first = false; }
            write_text(file, out + "\n  ]\n}\n");
            note_ = std::format("Saved as {}", a.name);
            reload_ = true;
            next_ = 0;
            return ok({{"file", shown_path(file)}});
        });
    }
}

void Battles::send(const std::string& cmd, Json args, std::function<void(const Json&)> then) {
    access_.submit({{"cmd", cmd}, {"args", std::move(args)}, {"input_s", seconds_since_start()}}, Caller::Player, [cmd, then](Json r) {
        if (!r.value("ok", false)) log_warn("battle: {} was refused: {}", cmd, r["error"].value("message", ""));
        if (then) then(r);
    });
}

// Takes everything away and builds something else, as one step.
void Battles::build(Json edits, Json orders, bool fresh) {
    if (fresh) { start_ = nullptr; scene_name_.clear(); }
    begun_ = false;
    if (!input_.watching) send("control.release", Json::object());
    send("sim.pause", {{"paused", true}});
    Json items = Json::array({{{"cmd", "ship.despawn_all"}, {"args", Json::object()}}});
    for (Json& c : edits) items.push_back(std::move(c));
    send("cmd.batch", {{"items", std::move(items)}});
    for (Json& c : orders) send(c.value("cmd", ""), c.value("args", Json::object()));
    look_s_ = seconds_since_start() + 0.3;
    next_ = 0;
}

namespace {
Json face_json(Quat q) {
    const Vec3 f = forward_of(q), r = rotate(q, {1, 0, 0}), u = rotate(q, {0, 1, 0});
    return {{"yaw_deg", std::atan2(f.x, -f.z) / kRadPerDeg}, {"pitch_deg", std::asin(std::clamp(f.y, -1.f, 1.f)) / kRadPerDeg}, {"roll_deg", -std::atan2(r.y, u.y) / kRadPerDeg}};
}
}  // namespace

Json Battles::as_commands() const {
    Json all = Json::array();
    for (const SceneShip& s : feed_.scene().ships) {
        if (s.wreck || s.destroyed) continue;
        all.push_back({{"cmd", "ship.spawn"}, {"args", {{"type", s.type->id}, {"id", short_name(s.path)}, {"side", s.side}, {"stance", kStanceIds[size_t(s.stance)]}, {"at", place_json(s.pos1)}, {"face", {{"yaw_deg", 0}}},
                                                       {"velocity", {{"right_mps", s.velocity.x}, {"up_mps", s.velocity.y}, {"fwd_mps", -s.velocity.z}}}}}});
        all.back()["args"]["face"] = face_json(s.rot1);
    }
    // What they were told, after all of them are there.
    for (const SceneShip& s : feed_.scene().ships) {
        if (s.wreck || s.destroyed) continue;
        if (s.fire_rule != FireRule::Free) all.push_back({{"cmd", "order.set_fire"}, {"args", {{"ships", s.path}, {"fire", s.fire_rule == FireRule::Answer ? "answer" : "hold"}}}});
        if (s.duty != Duty::Hunt) all.push_back({{"cmd", "order.set_duty"}, {"args", {{"ships", s.path}, {"duty", s.duty == Duty::Guard ? "guard" : "hold"}}}});
        for (const SceneOrder& o : s.orders) {
            const SceneShip* t = feed_.scene().find(o.target);
            if (o.kind != OrderKind::Move && !t) continue;
            Json args = {{"ships", s.path}, {"queue", true}};
            if (o.kind != OrderKind::Move) args["target"] = t->path;
            else {
                args["at"] = place_json(o.at);
                if (o.radius_m > 0) args["radius_m"] = o.radius_m;
                if (o.faces) args["face"] = face_json(o.face);
            }
            all.push_back({{"cmd", o.kind == OrderKind::Move ? "order.move" : o.kind == OrderKind::Attack ? "order.attack" : "order.protect"}, {"args", std::move(args)}});
        }
    }
    return all;
}

void Battles::show_all() {
    if (frame_all && frame_all()) return;
    DVec3 low{1e300, 1e300, 1e300}, high{-1e300, -1e300, -1e300};
    for (const SceneShip& s : feed_.scene().ships) {
        if (s.wreck) continue;
        const double r = s.type->radius_m;
        low = {std::min(low.x, s.pos1.x - r), std::min(low.y, s.pos1.y - r), std::min(low.z, s.pos1.z - r)};
        high = {std::max(high.x, s.pos1.x + r), std::max(high.y, s.pos1.y + r), std::max(high.z, s.pos1.z + r)};
    }
    if (low.x > high.x) return;
    const DVec3 middle = (low + high) * 0.5;
    const double away = std::max(60.0, 0.75 * length(high - low));
    const DVec3 from = normalized(DVec3{-1, 0.55, 0.25});
    camera_.go_to(middle + from * away, to_float(from * -1.0));
}

void Battles::load() {
    reload_ = false;
    const Json j = Json::parse(read_text(project_root() / "data" / "battle.json").value_or(""), nullptr, false);
    if (!j.is_object() || !j.value("teams", Json()).is_array()) { log_error("battle: data/battle.json needs a list of teams"); return; }
    teams_.clear();
    for (const Json& t : j["teams"]) teams_.push_back({t.value("id", ""), t.value("name", ""), t.value("colour", "#dbe6f0")});
}

int Battles::team_index(const std::string& side) const {
    for (size_t i = 0; i < teams_.size(); ++i) if (teams_[i].id == side) return int(i);
    return int(hash_bytes(side.data(), side.size()) % 4);
}
u32 Battles::colour_of(const std::string& side) const {
    for (const Team& t : teams_) if (t.id == side && t.colour.size() == 7) {
        const u32 c = u32(std::strtoul(t.colour.c_str() + 1, nullptr, 16));
        return 0xff000000u | (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff);
    }
    return 0xffdbe6f0u;
}
std::string Battles::name_of(const std::string& side) const {
    for (const Team& t : teams_) if (t.id == side) return t.name;
    return side;
}

#pragma warning(push)
#pragma warning(error : 4062)  // something new that pilots can do does not build until it has its words here
const char* doing_text(Doing doing) {
    switch (doing) {
        case Doing::Waiting: return "waiting";
        case Doing::Closing: return "closing in on";
        case Doing::Attacking: return "attacking";
        case Doing::BreakingOff: return "turning away from";
        case Doing::Fleeing: return "running from";
        case Doing::LookingBack: return "shooting back at";
        case Doing::Dodging: return "dodging a missile";
        case Doing::Moving: return "on its way";
        case Doing::Holding: return "in position";
        case Doing::Searching: return "searching";
        case Doing::Landing: return "flying home";
    }
    return "";
}
#pragma warning(pop)

void Battles::update() {
    if (reload_) load();
    const Scene& scene = feed_.scene();
    if (look_s_ > 0 && seconds_since_start() > look_s_) { look_s_ = -1; if (input_.watching) show_all(); }
    if ((!on && !shown_ && camera_.mode != CameraMode::Command) || seconds_since_start() < next_ || !scene.catalog) return;
    next_ = seconds_since_start() + 0.25;
    shown_ = on;  // once more after closing, so that /battle says so
    Json j = {{"open", on}, {"type", type_}, {"side", side_}, {"stance", stance_}, {"count", count_}, {"apart_m", apart_m_}, {"scene", scene_name_}, {"note", note_}, {"running", !scene.paused}, {"started", !start_.is_null()}, {"fighting", begun_}};
    const std::string mine = role ? role() : "";
    j["roles"] = Json::array({{{"side", ""}, {"role", "spectator"}, {"name", "Spectator"}, {"on", mine.empty()}}});
    for (const Team& t : teams_) if (std::ranges::any_of(scene.ships, [&](const SceneShip& s) { return s.side == t.id && !s.wreck; })) j["roles"].push_back({{"side", t.id}, {"role", "player"}, {"name", "Play " + t.name.substr(0, t.name.find(' '))}, {"on", mine == t.id}});
    j["types"] = Json::array();
    for (const auto& [id, t] : scene.catalog->ships) {
        const ShipClass* c = scene.catalog->rules.ship_class(t.ship_class);
        j["types"].push_back({{"id", id}, {"name", t.name}, {"class", c ? c->name : ""}, {"on", id == type_}});
    }
    std::map<std::string, std::array<int, 2>> tally;
    std::vector<const SceneShip*> order;
    for (const SceneShip& s : scene.ships) if (!s.wreck) { order.push_back(&s); auto& n = tally[s.side]; ++n[1]; n[0] += !s.destroyed; }
    std::ranges::stable_sort(order, [&](const SceneShip* a, const SceneShip* b) { return std::tuple(a->destroyed, team_index(a->side), -a->type->radius_m) < std::tuple(b->destroyed, team_index(b->side), -b->type->radius_m); });
    j["teams"] = Json::array();
    for (const Team& t : teams_) j["teams"].push_back({{"id", t.id}, {"name", t.name}, {"short", t.name.substr(0, t.name.find(' '))}, {"colour", t.colour}, {"on", t.id == side_}, {"ships", tally.contains(t.id) ? std::format("{} of {}", tally[t.id][0], tally[t.id][1]) : "none"}});
    j["stances"] = Json::array();
    for (const std::string& s : kStances) { const size_t k = size_t(std::ranges::find(kStanceIds, s) - std::begin(kStanceIds)); j["stances"].push_back({{"id", s}, {"name", kStanceNames[k]}, {"on", s == stance_}}); }
    j["counts"] = Json::array();
    for (const u32 n : {1u, 2u, 4u, 8u, 12u, 24u}) j["counts"].push_back({{"n", n}, {"on", n == count_}});
    j["distances"] = Json::array();
    for (const int km : {2, 4, 6, 10, 16}) j["distances"].push_back({{"m", km * 1000}, {"name", std::format("{} km", km)}, {"on", std::abs(apart_m_ - km * 1000) < 1}});
    j["scenes"] = Json::array();
    std::error_code ec;
    for (const auto& f : fs::directory_iterator(project_root() / "data" / "scenes", ec)) {
        const std::string id = f.path().stem().string();
        if (f.path().extension() != ".json") continue;
        static std::map<std::string, std::string> titles;
        if (!titles.contains(id)) { const Json s = Json::parse(read_text(f.path()).value_or(""), nullptr, false); titles[id] = s.is_object() ? s.value("title", id) : id; }
        j["scenes"].push_back({{"id", id}, {"name", titles[id]}, {"on", id == scene_name_}});
    }
    j["ships"] = Json::array();
    for (const SceneShip* s : order) {
        if (j["ships"].size() >= 80) break;
        std::string colour = "#dbe6f0";
        for (const Team& t : teams_) if (t.id == s->side) colour = t.colour;
        const std::string state = s->destroyed ? "lost" : std::format("hull {:.0f}%", 100 * s->hull_frac);
        j["ships"].push_back({{"path", s->path}, {"id", short_name(s->path)}, {"name", s->type->name}, {"colour", colour}, {"stance", s->manned ? "You" : kStanceNames[size_t(s->stance)]}, {"state", state}, {"lost", s->destroyed}, {"shield", !s->destroyed && s->shielded ? std::format("shield {:.0f}%", 100 * s->shield_frac) : ""},
                              {"doing", s->destroyed ? "" : s->manned ? "flown by you" : s->stance == Stance::None ? "" : std::string(doing_text(s->doing)) + (s->foe.empty() || s->doing == Doing::Dodging || s->doing == Doing::Landing ? "" : " " + short_name(s->foe))}, {"can_fly", s->can_fly && !s->destroyed}});
    }
    j["more"] = order.size() > 80 ? order.size() - 80 : 0;
    j["total"] = order.size();
    access_.publish("/battle", std::move(j));
}

}  // namespace ssg
