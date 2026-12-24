#include "engine/command.h"
#include "base/files.h"

#include <numbers>

namespace ssg {
namespace {

constexpr float kPi = std::numbers::pi_v<float>, kGreatM = 60, kFov = 50;
constexpr double kFarthest = 120000, kClosest = 15;
constexpr u32 kWhite = 0xfff5ede4u, kMove = 0xffd8c25au, kAttack = 0xff4a5effu, kProtect = 0xffffb060u, kZone = 0xff8fe07au, kDim = 0xffa89a8cu;  // 0xAABBGGRR
u32 faded(u32 c, float a) { return (c & 0xffffffu) | u32(std::clamp(a, 0.f, 1.f) * float(c >> 24)) << 24; }

struct OpenArgs { bool toggle = false; };
struct RoleArgs { std::string role, side; };
struct PickArgs { std::vector<std::string> ships; std::string row; bool add = false, range = false, unfold = false; };
struct ToolArgs { std::string tool; };
struct TellArgs { std::string what, value, row; };
struct LookArgs { std::string ship; std::optional<DVec3> at; std::optional<float> away_m, yaw_deg, pitch_deg; bool follow = false; };
struct MouseArgs { float x = 0.5f, y = 0.5f; std::string button = "none", act = "move"; float wheel = 0; };
struct Nothing {};

const std::vector<std::string> kTools{"none", "move", "zone", "attack", "protect"}, kFormations{"keep", "line", "wedge", "wall", "column"};
Json place_json(DVec3 p) { return {{"right_m", p.x}, {"up_m", p.y}, {"fwd_m", -p.z}}; }
std::string km(double m) { return distance_text(m); }
std::string time_text(double s) { return s < 90 ? std::format("{:.0f} s", s) : std::format("{:.0f} min", s / 60); }
int percent(float f) { return f <= 0 ? 0 : std::max(1, int(std::lround(f * 100))); }
std::string web(u32 c) { return std::format("#{:02x}{:02x}{:02x}", c & 255, c >> 8 & 255, c >> 16 & 255); }
float heading_of(DVec3 v) { const float a = float(std::atan2(v.x, -v.z)) / kRadPerDeg; return a < 0 ? a + 360 : a; }
std::string condition(const SceneShip& s) {  // what can be told from outside
    if (s.destroyed) return "Destroyed";
    return s.hull_frac > 0.9f ? "Undamaged" : s.hull_frac > 0.6f ? "Damaged" : s.hull_frac > 0.3f ? "Badly damaged" : "Breaking up";
}

}  // namespace

std::string Commander::nice_name(std::string_view path) {
    static const std::set<std::string, std::less<>> short_ones{"isd", "tie", "mc", "ln", "xg"};
    path = path.substr(path.rfind('/') + 1);
    for (const auto& [from, to] : {std::pair{"isd_imperial", "Star Destroyer"}, std::pair{"mc_cruiser", "Mon Calamari cruiser"}, std::pair{"x_wing", "X-wing"}, std::pair{"yt1300", "Falcon"}})  // names that battle.add makes from the ship files
        if (path.starts_with(from)) { std::string rest(path.substr(std::string_view(from).size())); std::ranges::replace(rest, '_', ' '); return to + rest; }
    std::string out;
    for (const auto part : std::views::split(path, '_')) {
        std::string word(part.begin(), part.end());
        if (word.empty()) continue;
        const bool digits = std::ranges::any_of(word, [](char c) { return c >= '0' && c <= '9'; }), letters = std::ranges::any_of(word, [](char c) { return c >= 'a' && c <= 'z'; });
        if (short_ones.contains(word) || (digits && letters)) for (char& c : word) c = char(std::toupper(c));
        else if (out.empty()) word[0] = char(std::toupper(word[0]));
        out += (out.empty() ? "" : " ") + word;
    }
    return out;
}

DVec3 Commander::on_plane(DVec3 eye, DVec3 way, double height, double farthest) {
    const double t = std::abs(way.y) > 1e-9 ? (height - eye.y) / way.y : -1;
    DVec3 flat{way.x, 0, way.z};
    const double level = length(flat);
    if (t > 0 && t * level <= farthest) return {eye.x + way.x * t, height, eye.z + way.z * t};
    flat = level > 1e-9 ? flat * (farthest / level) : DVec3{};  // at or above the horizon: as far out as it goes
    return {eye.x + flat.x, height, eye.z + flat.z};
}

DVec3 Commander::on_ball(DVec3 eye, DVec3 way, DVec3 middle, double radius, bool other) {
    const DVec3 from = eye - middle, off = from - way * dot(from, way);  // off: from the middle to where the look passes closest
    const double d = length(off), share = d / radius;
    DVec3 out;
    if (share < 1) {
        const double deep = std::sqrt(radius * radius - d * d);
        const DVec3 near = (off - way * deep) * (1 / radius), far = (off + way * deep) * (1 / radius);
        out = (std::abs(near.y) < std::abs(far.y)) != other ? near : far;
    } else {
        const DVec3 at = on_plane(eye, way, middle.y, 1e6) - middle;
        const DVec3 rim = off * (1 / d), level = length(at) > 1e-6 ? normalized(DVec3{at.x, 0, at.z}) : rim;
        const double k = std::clamp((share - 1) / 0.6, 0.0, 1.0), soft = k * k * (3 - 2 * k);
        const DVec3 mix = rim * (1 - soft) + level * soft;
        out = length(mix) > 1e-6 ? normalized(mix) : level;
    }
    if (std::abs(out.y) < 0.07) { out.y = 0; if (length(out) > 1e-6) out = normalized(out); }  // within 4 degrees: exactly level
    return out;
}

Commander::Commander(Access& access, SceneFeed& scenes, Input& input, Camera& camera, Battles& battles) : access_(access), feed_(scenes), input_(input), camera_(camera), battles_(battles) {
    input_.command_key = [this](const std::string& what, const Json& action) { key(what, action); };
    battles_.opened = [this] { open(true); };
    battles_.role = [this] { return side_; };
    battles_.frame_all = [this] {
        if (!on()) return false;
        std::vector<const SceneShip*> all;
        for (const SceneShip& s : feed_.scene().ships) if (!s.wreck && !s.inside) all.push_back(&s);
        frame(all);
        return true;
    };
    using K = CommandKind;
    {
        auto c = access.commands.add<OpenArgs>("command.open", K::Session, "Opens the command view: the battle from above, where ships are chosen and given orders. The ship being flown goes back to its pilot and is taken again on closing.");
        c.arg("toggle", &OpenArgs::toggle).doc("Close it if it is already open");
        c.example(Json::object()).see({"/command", "/orders"}).on_host();
        c.apply([this](Context&, const OpenArgs& a) { open(!(on() && a.toggle)); return ok({{"open", on()}}); });
    }
    {
        auto c = access.commands.add<RoleArgs>("command.set_role", K::Session, "Switches between the two ways to command. Spectator command sees and orders every ship, sets up battles and changes the speed of time. Player command plays for one side: its ships, what they have found, and nothing else. Without arguments the choice is shown on the screen, or put away.");
        c.arg("role", &RoleArgs::role).one_of({"spectator", "player"}).doc("How to command");
        c.arg("side", &RoleArgs::side).doc("For a player: the side to play for, such as rebel");
        c.example({{"role", "player"}, {"side", "rebel"}}).see({"/command", "/contacts/<side>"}).on_host();
        c.apply([this](Context&, const RoleArgs& a) {
            next_ = 0;
            if (a.role.empty()) { switching_ = !switching_; wants_setup_ = false; return ok({{"choosing", switching_}}); }
            const bool player = a.role == "player";
            if (player && !std::ranges::any_of(battles_.teams(), [&](const auto& t) { return t.id == a.side; }) && !known_.contains(a.side)) return fail("unknown_target", "A player needs a side to play for. The sides are in /command under roles.", "side");
            const bool setup = wants_setup_ && !player;
            switching_ = wants_setup_ = false;
            side_ = player ? a.side : "";
            if (battles_.on) return ok();  // still setting up: it begins with the fight
            chosen_.clear();
            take_tool(Tool::None);
            if (setup) send("battle.open", Json::object());
            if (player) {
                send("sim.set_speed", {{"factor", 1}});
                if (const SceneShip* s = input_.ship.empty() ? nullptr : feed_.scene().find(input_.ship); s && s->side != side_) send("control.release", Json::object());
            }
            return ok();
        });
    }
    {
        auto c = access.commands.add<PickArgs>("command.select", K::Session, "Chooses ships in the command view. Orders given with the mouse go to them.");
        c.arg("ships", &PickArgs::ships).doc("Paths; none: choose nothing");
        c.arg("row", &PickArgs::row).doc("Or a row of the fleet list, from /command; f: and a side is a whole team. Again: look at it");
        c.arg("add", &PickArgs::add).doc("As well as those already chosen, as with Ctrl; a row that is chosen already is taken out");
        c.arg("range", &PickArgs::range).doc("Every row from the one chosen last to this one, as with Shift");
        c.arg("unfold", &PickArgs::unfold).doc("Only show the ships of the row one by one, or together again");
        c.example({{"ships", "/ships/red_1"}}).see({"/command"}).on_host();
        c.apply([this](Context&, const PickArgs& a) {
            std::vector<u64> ids;
            const Scene& scene = feed_.scene();
            for (const std::string& p : a.ships) if (const SceneShip* s = scene.find(p)) ids.push_back(s->id);
            next_ = 0;
            if (a.unfold) { if (!unfolded_.erase(a.row)) unfolded_.insert(a.row); return ok(); }
            const auto end = std::ranges::find(rows_, a.row), begin = std::ranges::find(rows_, anchor_);
            const bool range = !a.row.empty() && (a.range || holding("command_add")) && end != rows_.end() && begin != rows_.end(), more = a.add || holding("command_queue");
            if (range) for (auto r = std::min(begin, end); r != std::max(begin, end) + 1; ++r) { for (const SceneShip* s : of_row(*r)) ids.push_back(s->id); }
            else { for (const SceneShip* s : of_row(a.row)) ids.push_back(s->id); if (!a.row.empty()) anchor_ = a.row; }
            if (!a.row.empty() && !more && !range && ids == chosen_) { key("command_follow", {}); return ok(); }
            const bool taken = !ids.empty() && std::ranges::all_of(ids, [&](u64 id) { return std::ranges::find(chosen_, id) != chosen_.end(); });
            if (!a.row.empty() && more && !range && taken) { std::erase_if(chosen_, [&](u64 id) { return std::ranges::find(ids, id) != ids.end(); }); return ok({{"chosen", chosen_.size()}}); }
            if (!more) chosen_.clear();
            for (const u64 id : ids) if (std::ranges::find(chosen_, id) == chosen_.end()) chosen_.push_back(id);
            next_ = 0;
            return ok({{"chosen", chosen_.size()}});
        });
    }
    {
        auto c = access.commands.add<ToolArgs>("command.set_tool", K::Session, "What the next click in the command view does: place the chosen ships, guard an area, attack or protect the ship clicked.");
        c.arg("tool", &ToolArgs::tool).need().one_of(kTools);
        c.example({{"tool", "move"}}).see({"/command"}).on_host();
        c.apply([this](Context&, const ToolArgs& a) { take_tool(Tool(std::ranges::find(kTools, a.tool) - kTools.begin())); return ok(); });
    }
    {
        auto c = access.commands.add<TellArgs>("command.tell", K::Session, "Tells the chosen ships something: how to behave, when to fire, to stop, or what their fighters and hangar doors do.");
        c.arg("what", &TellArgs::what).need().one_of({"none", "duty", "fire", "formation", "stop", "launch", "recall", "doors", "fly", "follow", "ranges", "side", "stance", "remove"});
        c.arg("value", &TellArgs::value).doc("duty: hunt, guard, hold, avoid. fire: free, answer, hold. formation: keep, line, wedge, wall, column. side: a team, or next. stance: hostile, neutral, passive, none, or next");
        c.arg("row", &TellArgs::row).doc("Only the ships of this row of the fleet list; if it is among the chosen ones, all of those");
        c.example({{"what", "duty"}, {"value", "guard"}}).see({"/command"}).on_host();
        c.apply([this](Context&, const TellArgs& a) { tell(a.what, a.value, a.row); return ok(); });
    }
    {
        auto c = access.commands.add<LookArgs>("command.look", K::Session, "Moves the camera of the command view.");
        c.arg("ship", &LookArgs::ship).doc("Look at this ship");
        c.arg("at", &LookArgs::at).in("m").doc("Or at this place");
        c.arg("away_m", &LookArgs::away_m).in("m").range(kClosest, kFarthest);
        c.arg("yaw_deg", &LookArgs::yaw_deg).doc("Which way: 0 is forward, 90 right");
        c.arg("pitch_deg", &LookArgs::pitch_deg).range(-89, 89).doc("-90 looks straight down");
        c.arg("follow", &LookArgs::follow).doc("Stay with the ship");
        c.example({{"ship", "/ships/red_1"}, {"away_m", 400}}).see({"/camera"}).on_host();
        c.apply([this](Context&, const LookArgs& a) {
            follow_ = 0;
            if (a.at) focus_goal_ = *a.at;
            if (const SceneShip* s = feed_.scene().find(a.ship)) { focus_goal_ = s->pos1; if (a.follow) follow_ = s->id; }
            away_goal_ = a.away_m.value_or(float(away_goal_));
            yaw_goal_ = a.yaw_deg.value_or(yaw_goal_);
            pitch_goal_ = a.pitch_deg.value_or(pitch_goal_);
            focus_ = focus_goal_; away_ = away_goal_; yaw_ = yaw_goal_; pitch_ = pitch_goal_;
            update(0, w_, h_);
            return ok();
        });
    }
    {
        auto c = access.commands.add<MouseArgs>("command.mouse", K::Session, "Uses the pointer in the command view as a person would. For tests and for Claude. Keys are held with input.inject.");
        c.arg("x", &MouseArgs::x).range(0, 1).doc("Share of the width, from the left");
        c.arg("y", &MouseArgs::y).range(0, 1).doc("Share of the height, from the top");
        c.arg("button", &MouseArgs::button).one_of({"none", "left", "right", "middle"});
        c.arg("act", &MouseArgs::act).one_of({"move", "press", "release", "click"});
        c.arg("wheel", &MouseArgs::wheel).doc("Notches, up is closer");
        c.example({{"x", 0.5}, {"y", 0.4}, {"button", "right"}, {"act", "click"}}).see({"/command"}).on_host();
        c.apply([this](Context&, const MouseArgs& a) {
            const double now = seconds_since_start();
            const int code = a.button == "left" ? 0 : a.button == "right" ? 1 : 2;
            update(0, w_, h_);
            feed({InputEvent::MousePlace, now, 0, a.x * w_, a.y * h_, false}, false);
            update(0, w_, h_);
            if (a.wheel != 0) feed({InputEvent::Wheel, now, 0, 0, a.wheel, false}, false);
            if (a.button != "none" && (a.act == "press" || a.act == "click")) feed({InputEvent::Button, now, code, 0, 0, true}, false);
            if (a.button != "none" && (a.act == "release" || a.act == "click")) feed({InputEvent::Button, now, code, 0, 0, false}, false);
            next_ = 0;
            return ok();
        });
    }
    {
        auto c = access.commands.add<Nothing>("command.show_all", K::Session, "Moves the camera of the command view until every ship is in the picture.");
        c.example(Json::object()).on_host();
        c.apply([this](Context&, const Nothing&) { battles_.frame_all(); return ok(); });
    }
}

void Commander::send(const std::string& cmd, Json args) {
    access_.submit({{"cmd", cmd}, {"args", std::move(args)}, {"input_s", seconds_since_start()}}, Caller::Player, [this, cmd](const Json& r) {
        if (r.value("ok", false)) return;
        log_warn("command: {} was refused: {}", cmd, r["error"].value("message", ""));
    });
}

void Commander::order(const std::string& cmd, Json args) {
    Json names = Json::array();
    for (const SceneShip* s : led()) names.push_back(s->path);
    if (names.empty()) return;
    args["ships"] = std::move(names);
    send(cmd, std::move(args));
    next_ = 0;
}

void Commander::open(bool yes) {
    if (yes == on()) return;
    switching_ = wants_setup_ = false;
    take_tool(Tool::None);
    box_ = orbiting_ = left_ = false;
    if (!yes) {
        const SceneShip* back = feed_.scene().find(was_flying_);
        if (back && !back->destroyed && back->can_fly) send("control.take", {{"paths", was_flying_}});
        else { camera_.mode = CameraMode::Chase; camera_.toggle_free(); }
        was_flying_.clear();
        input_.mouse_free = false;
        return;
    }
    const Scene& scene = feed_.scene();
    const SceneShip* s = scene.find(input_.ship);
    if (!input_.ship.empty()) was_flying_ = input_.ship;
    if (!input_.watching) input_.leave();
    const Vec3 look = forward_of(camera_.view().rot);
    yaw_ = yaw_goal_ = std::atan2(look.x, -look.z) / kRadPerDeg;
    pitch_ = std::asin(std::clamp(look.y, -1.f, 1.f)) / kRadPerDeg;
    pitch_goal_ = -34;
    camera_.mode = CameraMode::Command;
    input_.mouse_free = true;
    if (s) {
        if (chosen_.empty()) chosen_ = {s->id};
        away_ = std::max(20.0, length(camera_.view().pos - s->pos1));
        focus_ = focus_goal_ = s->pos1;
        away_goal_ = std::max(600.0, 9.0 * s->type->radius_m);
    } else battles_.frame_all();
}

void Commander::frame(const std::vector<const SceneShip*>& ships) {
    if (ships.empty()) return;
    DVec3 low{1e300, 1e300, 1e300}, high = low * -1.0;
    for (const SceneShip* s : ships) {
        const double r = s->type->radius_m;
        low = {std::min(low.x, s->pos1.x - r), std::min(low.y, s->pos1.y - r), std::min(low.z, s->pos1.z - r)};
        high = {std::max(high.x, s->pos1.x + r), std::max(high.y, s->pos1.y + r), std::max(high.z, s->pos1.z + r)};
    }
    follow_ = 0;
    focus_goal_ = (low + high) * 0.5;
    away_goal_ = std::clamp(0.95 * length(high - low), 60.0, kFarthest);
    pitch_goal_ = std::min(pitch_goal_, -28.f);
}

std::vector<const SceneShip*> Commander::chosen() const {
    std::vector<const SceneShip*> out;
    for (const u64 id : chosen_) if (const SceneShip* s = feed_.scene().find(id); s && !s->inside) out.push_back(s);
    return out;
}

std::vector<const SceneShip*> Commander::led() const {
    std::vector<const SceneShip*> out = chosen();
    std::erase_if(out, [&](const SceneShip* s) { return s->destroyed || s->wreck || !s->can_fly || !may_order(*s); });
    std::map<std::string_view, int> sides;
    for (const SceneShip* s : out) ++sides[s->side];
    if (sides.size() > 1) { const auto most = std::ranges::max_element(sides, {}, [](const auto& p) { return p.second; })->first; std::erase_if(out, [&](const SceneShip* s) { return s->side != most; }); }
    return out;
}

DVec3 Commander::way_at(float x, float y) const {
    const View& v = camera_.view();
    const float t = std::tan(v.fov_deg * 0.5f * kRadPerDeg);
    return normalized(to_double(rotate(v.rot, {(x / w_ * 2 - 1) * t * w_ / h_, (1 - y / h_ * 2) * t, -1})));
}

std::optional<Commander::Picture> Commander::picture(DVec3 at, float radius) const {
    const View& v = camera_.view();
    const Vec3 p = rotate(conjugate(v.rot), to_float(at - v.pos));
    const float far = length(p), t = std::tan(v.fov_deg * 0.5f * kRadPerDeg);
    if (p.z > -0.02f * far || p.z > -0.1f) return std::nullopt;
    return Picture{w_ * 0.5f + p.x / -p.z / t * h_ * 0.5f, h_ * 0.5f - p.y / -p.z / t * h_ * 0.5f, far, radius / far / t * h_ * 0.5f};
}

const SceneShip* Commander::under(float x, float y) const {
    const SceneShip* best = nullptr;
    float least = 1e9f;
    const float s = h_ / 1080;
    const DVec3 eye = camera_.view().pos, way = way_at(x, y) * 400000.0;
    for (const SceneShip& o : feed_.scene().ships) {
        if (o.wreck || o.inside) continue;
        const Pose at = feed_.pose(o, false);
        const auto p = picture(at.pos, o.type->radius_m);
        if (!p) continue;
        const float off = std::hypot(p->x - x, p->y - y), near = std::max(16 * s, std::min(p->size * 0.35f, 40 * s));
        float score = off / near;
        if (score > 1 && off < p->size) {  // a large picture: does the pointer really lie on the hull?
            const DQuat to = conjugate(normalized(to_double(at.rot)));
            if (!o.type->first(rotate(to, eye - at.pos), rotate(to, eye + way - at.pos), o.now)) continue;
            score = 1 + p->far * 1e-7f;
        } else if (score > 1) continue;
        if (o.destroyed) score += 5;
        if (score < least) { least = score; best = &o; }
    }
    return best;
}

void Commander::take_tool(Tool t) {
    if (t != Tool::None && led().empty()) { note_ = "Choose ships first"; note_until_ = seconds_since_start() + 2.5; t = Tool::None; }
    tool_ = t;
    placing_ = {};
    if (t != Tool::Move && t != Tool::Zone) return;
    placing_.on = true;
    for (const SceneShip* s : led()) placing_.base += s->pos1.y / double(led().size());
    placing_.spot = {0, placing_.base, 0};
}

void Commander::feed(const InputEvent& e, bool over) {
    const float s = h_ / 1080;
    switch (e.kind) {
        case InputEvent::MousePlace: {
            const float dx = e.x - x_, dy = e.y - y_;
            x_ = e.x; y_ = e.y;
            over_panel_ = over;
            if (orbiting_) { yaw_goal_ += dx * 0.25f / s; pitch_goal_ = std::clamp(pitch_goal_ - dy * 0.25f / s, -89.f, 60.f); return; }
            if (left_ && !box_ && tool_ == Tool::None && std::hypot(x_ - box_x_, y_ - box_y_) > 6 * s) box_ = true;
            if (!placing_.on) return;
            const bool lifts = holding("command_height");
            if (placing_.pressed) {
                if (std::hypot(x_ - placing_.press_x, y_ - placing_.press_y) > 10 * s) placing_.turned = true;
                if (!placing_.turned) return;
                if (tool_ == Tool::Zone) placing_.radius = std::max(200.0, length(on_plane(camera_.view().pos, way_at(x_, y_), placing_.spot.y, kFarthest) - placing_.spot));
            } else if (placing_.locked) {
                if (std::hypot(x_ - placing_.press_x, y_ - placing_.press_y) > 10 * s) placing_.turned = true;
            } else if (lifts) {  // up and down with the mouse, about as fast as the pointer
                const double far = length(placing_.spot - camera_.view().pos), per_px = 2 * far * std::tan(kFov * 0.5 * kRadPerDeg) / h_;
                placing_.spot.y -= dy * per_px / std::max(0.35, std::cos(double(pitch_) * kRadPerDeg));
            }
            return;
        }
        case InputEvent::Wheel: {
            if (placing_.on && !placing_.locked && !placing_.pressed && holding("command_height")) { placing_.spot.y += e.y * std::max(10.0, away_ * 0.03); return; }
            const SceneShip* with = follow_ ? feed_.scene().find(follow_) : nullptr;
            const double before = away_goal_;
            away_goal_ = std::clamp(away_goal_ * std::pow(0.82, double(e.y)), with ? std::max(kClosest, 1.25 * with->type->radius_m) : 40.0, kFarthest);
            if (!with && e.y > 0 && !over) {  // closer to what the pointer lies on
                const DVec3 at = on_plane(camera_.view().pos, way_at(x_, y_), focus_goal_.y, 3 * before);
                focus_goal_ = focus_goal_ + (at - focus_goal_) * (1 - away_goal_ / before);
            }
            return;
        }
        case InputEvent::Button:
            if (e.code == 2) { orbiting_ = e.down; return; }
            if (e.code > 1) return;
            if (e.down) press(e.code == 1); else release(e.code == 1);
            return;
        default: return;
    }
}

void Commander::press(bool right) {
    if (placing_.on) {
        if (placing_.pressed) return;
        if (placing_.locked) { place(); return; }  // the second click: this way
        placing_.pressed = true;
        placing_.press_x = x_; placing_.press_y = y_;
        return;
    }
    if (!right) {
        left_ = true;
        box_x_ = x_; box_y_ = y_;
        return;
    }
    if (tool_ != Tool::None) { take_tool(Tool::None); return; }
    if (led().empty()) return;
    const SceneShip* on = under(x_, y_);
    if (on && !on->destroyed && !(led().size() == 1 && led()[0] == on)) {
        const bool ours = on->side == led()[0]->side;
        order(ours ? "order.protect" : "order.attack", {{"target", on->path}, {"queue", holding("command_queue")}});
        note_ = (ours ? "Protect " : "Attack ") + nice_name(on->path);
        note_until_ = seconds_since_start() + 2;
        return;
    }
    // Straight into placing: pressed here, turned by dragging, sent on letting go.
    take_tool(Tool::Move);
    if (!placing_.on) return;
    placing_.spot = on_plane(camera_.view().pos, way_at(x_, y_), placing_.base, kFarthest);
    placing_.pressed = placing_.quick = true;
    placing_.press_x = x_; placing_.press_y = y_;
}

void Commander::release(bool right) {
    if (placing_.on) {
        if (!placing_.pressed) return;
        // A click with the tool sets the place and then asks for the direction; dragging does both at once. The right button alone just goes there.
        if (tool_ == Tool::Move && !placing_.turned && !placing_.quick) { placing_.pressed = false; placing_.locked = true; next_ = 0; return; }
        place();
        return;
    }
    if (right || !left_) return;
    left_ = false;
    const bool more = holding("command_add") || holding("command_queue");
    const double now = seconds_since_start();
    if (tool_ == Tool::Attack || tool_ == Tool::Protect) {
        const SceneShip* on = under(x_, y_);
        if (!on) return;
        const bool ours = !led().empty() && on->side == led()[0]->side;
        if (ours != (tool_ == Tool::Protect)) { note_ = ours ? "That is one of yours" : "That is an enemy"; note_until_ = now + 2; return; }
        order(ours ? "order.protect" : "order.attack", {{"target", on->path}, {"queue", holding("command_queue")}});
        if (!holding("command_queue")) take_tool(Tool::None);
        return;
    }
    if (box_) {
        box_ = false;
        const float x0 = std::min(box_x_, x_), x1 = std::max(box_x_, x_), y0 = std::min(box_y_, y_), y1 = std::max(box_y_, y_);
        std::vector<const SceneShip*> in;
        for (const SceneShip& o : feed_.scene().ships) {
            if (o.wreck || o.inside || o.destroyed || !may_order(o)) continue;
            if (const auto p = picture(feed_.pose(o, false).pos); p && p->x >= x0 && p->x <= x1 && p->y >= y0 && p->y <= y1) in.push_back(&o);
        }
        // A spectator who draws a box round a fight gets the side with most ships in it.
        std::map<std::string_view, int> sides;
        for (const auto* o : in) ++sides[o->side];
        if (sides.size() > 1) { const auto most = std::ranges::max_element(sides, {}, [](const auto& p) { return p.second; })->first; std::erase_if(in, [&](const auto* o) { return o->side != most; }); }
        if (!more) chosen_.clear();
        for (const auto* o : in) if (std::ranges::find(chosen_, o->id) == chosen_.end()) chosen_.push_back(o->id);
        next_ = 0;
        return;
    }
    const SceneShip* on = under(x_, y_);
    const bool twice = now - click_s_ < 0.35 && std::hypot(x_ - click_x_, y_ - click_y_) < 8 * h_ / 1080;
    click_s_ = now; click_x_ = x_; click_y_ = y_;
    next_ = 0;
    if (!on) { if (!more) chosen_.clear(); return; }
    if (twice && may_order(*on)) {  // all of its kind in the picture
        for (const SceneShip& o : feed_.scene().ships)
            if (o.type == on->type && o.side == on->side && !o.destroyed && !o.inside && !o.wreck && std::ranges::find(chosen_, o.id) == chosen_.end())
                if (const auto p = picture(o.pos1); p && p->x > 0 && p->x < w_ && p->y > 0 && p->y < h_) chosen_.push_back(o.id);
        return;
    }
    if (const auto at = std::ranges::find(chosen_, on->id); more) { if (at != chosen_.end()) chosen_.erase(at); else chosen_.push_back(on->id); }
    else chosen_ = {on->id};
}

double Commander::ball_m() const {
    double most = 0;
    for (const SceneShip* s : led()) most = std::max<double>(most, s->type->radius_m);
    const double per_px = 2 * length(placing_.spot - camera_.view().pos) * std::tan(kFov * 0.5 * kRadPerDeg) / h_;
    return std::max(most * 1.25, per_px * 0.17 * h_);
}

void Commander::point() {
    const DVec3 d = on_ball(camera_.view().pos, way_at(x_, y_), placing_.spot, ball_m(), holding("command_height"));
    placing_.faces = true;
    if (std::hypot(d.x, d.z) > 0.02) placing_.yaw = yaw_to({}, d);
    placing_.pitch = float(std::clamp(std::asin(std::clamp(d.y, -1.0, 1.0)) / kRadPerDeg, -89.0, 89.0));
}

void Commander::place() {
    const auto ships = led();
    const Placing p = placing_;
    if (ships.empty()) { take_tool(Tool::None); return; }
    const bool queue = holding("command_queue");
    if (battles_.arranging()) {  // before the fight begins ships are simply put there
        make_ghosts();
        Json items = Json::array();
        for (size_t i = 0; i < ships.size() && i < ghosts_.size(); ++i) {
            const Vec3 f = forward_of(ghosts_[i].rot), r = rotate(ghosts_[i].rot, {1, 0, 0}), u = rotate(ghosts_[i].rot, {0, 1, 0});
            items.push_back({{"cmd", "ship.set_kinematics"}, {"args", {{"ship", ships[i]->path}, {"at", place_json(ghosts_[i].at)}, {"velocity", {{"right_mps", 0}, {"up_mps", 0}, {"fwd_mps", 0}}},
                {"face", {{"yaw_deg", std::atan2(f.x, -f.z) / kRadPerDeg}, {"pitch_deg", std::asin(std::clamp(f.y, -1.f, 1.f)) / kRadPerDeg}, {"roll_deg", -std::atan2(r.y, u.y) / kRadPerDeg}}}}}});
        }
        send("cmd.batch", {{"items", std::move(items)}});
    } else {
        Json args = {{"at", place_json(p.spot)}, {"queue", queue}, {"formation", kFormations[size_t(formation_)]}};
        if (p.faces) args["face"] = {{"yaw_deg", p.yaw}, {"pitch_deg", p.pitch}, {"roll_deg", p.roll}};
        if (tool_ == Tool::Zone) args["radius_m"] = p.radius;
        order("order.move", std::move(args));
    }
    const Tool same = tool_;
    take_tool(Tool::None);
    if (queue) { take_tool(same); placing_.spot = p.spot; placing_.base = p.spot.y; }
}

std::vector<const SceneShip*> Commander::of_row(const std::string& row) const {
    std::vector<const SceneShip*> out;
    if (row.size() < 2) return out;
    for (const SceneShip& s : feed_.scene().ships) {
        if (s.wreck || s.destroyed || s.inside) continue;
        if (row[0] == 's' ? row == std::format("s{}", s.id) : row[0] == 'f' ? row == "f:" + s.side : row == "t:" + s.type->id + ":" + s.side) out.push_back(&s);
    }
    return out;
}

void Commander::tell(const std::string& what, const std::string& value, const std::string& row) {
    if (!row.empty()) {  // a button on a row: like choosing that row first, unless it is one of several chosen
        const auto those = of_row(row);
        if (those.empty()) return;
        if (!std::ranges::all_of(those, [&](const SceneShip* s) { return std::ranges::find(chosen_, s->id) != chosen_.end(); }) || what == "follow" || what == "fly") {
            chosen_.clear();
            for (const SceneShip* s : those) chosen_.push_back(s->id);
            anchor_ = row;
        }
    }
    if (what == "none") { chosen_.clear(); next_ = 0; return; }
    // Changing the battle itself is for the spectator, and goes for ships of several teams at once.
    if (what == "side" || what == "stance" || what == "remove") {
        next_ = 0;
        if (!eyes().empty()) { note_ = "Only in spectator command: use Switch at the top left"; note_until_ = seconds_since_start() + 3; return; }
        const auto all = chosen();
        if (all.empty()) return;
        std::string to = value;
        if (value == "next") {
            constexpr std::array kMinds{"hostile", "neutral", "passive", "none"};
            constexpr std::array kStances{Stance::Hostile, Stance::Neutral, Stance::Passive, Stance::None};
            if (what == "stance") to = kMinds[size_t(std::ranges::find(kStances, all[0]->stance) - kStances.begin() + 1) % kMinds.size()];
            else {
                const auto& teams = battles_.teams();
                if (teams.empty()) return;
                to = teams[size_t(std::ranges::find(teams, all[0]->side, &Battles::Team::id) - teams.begin() + 1) % teams.size()].id;
            }
        }
        for (const SceneShip* s : all) {
            if (what == "remove") send("ship.despawn", {{"ship", s->path}});
            else if (what == "side") send("ship.set_side", {{"ship", s->path}, {"side", to}});
            else send("pilot.set_stance", {{"ship", s->path}, {"stance", to}});
        }
        if (what == "remove") chosen_.clear();
        return;
    }
    const auto ships = led();
    if (what == "duty") order("order.set_duty", {{"duty", value}});
    else if (what == "fire") order("order.set_fire", {{"fire", value}});
    else if (what == "stop") order("order.stop", Json::object());
    else if (what == "ranges") ranges_ = !ranges_;
    else if (what == "follow") key("command_follow", {});
    else if (what == "formation") { if (const auto at = std::ranges::find(kFormations, value); at != kFormations.end()) formation_ = Formation(at - kFormations.begin()); }
    else if (what == "fly") { for (const SceneShip* s : ships) { was_flying_.clear(); send("control.take", {{"paths", s->path}}); if (battles_.on) send("battle.open", {{"toggle", true}}); input_.mouse_free = false; break; } }
    else for (const SceneShip* s : ships) {
        if (s->bays.empty()) continue;
        if (what == "launch") send("hangar.launch", {{"ship", s->path}});
        else if (what == "recall") send("hangar.recall", {{"ship", s->path}});
        else if (what == "doors") send("hangar.doors", {{"ship", s->path}, {"order", "toggle"}});
    }
    next_ = 0;
}

void Commander::key(const std::string& what, const Json& action) {
    if (what == "command_view") { open(!on()); return; }
    if (what == "command_setup") {  // a player asks for the battle set-up: that needs the other command, so offer the change
        open(true);
        hidden = false;
        switching_ = wants_setup_ = true;
        next_ = 0;
        return;
    }
    if (what == "command_locked") { note_ = on() ? "Only in spectator command: use Switch at the top left" : "Only in spectator command: Tab, then Switch"; note_until_ = seconds_since_start() + 3; next_ = 0; return; }
    if (!on()) return;
    if (what == "command_cancel") { if (switching_) switching_ = wants_setup_ = false; else if (placing_.locked) { placing_.locked = placing_.turned = placing_.faces = false; placing_.roll = 0; } else if (tool_ != Tool::None) take_tool(Tool::None); else if (box_) box_ = left_ = false; else if (hidden) hidden = false; else chosen_.clear(); }
    else if (what == "command_move") take_tool(tool_ == Tool::Move ? Tool::None : Tool::Move);
    else if (what == "command_zone") take_tool(tool_ == Tool::Zone ? Tool::None : Tool::Zone);
    else if (what == "command_attack") take_tool(tool_ == Tool::Attack ? Tool::None : Tool::Attack);
    else if (what == "command_protect") take_tool(tool_ == Tool::Protect ? Tool::None : Tool::Protect);
    else if (what == "command_stop") tell("stop", "");
    else if (what == "command_remove") tell("remove", "");
    else if (what == "command_ranges") ranges_ = !ranges_;
    else if (what == "command_hide") hidden = !hidden;
    else if (what == "command_fly") tell("fly", "");
    else if (what == "command_all") { chosen_.clear(); for (const SceneShip& s : feed_.scene().ships) if (!s.wreck && !s.destroyed && !s.inside && s.can_fly && (eyes().empty() ? !led().empty() && s.side == led()[0]->side : s.side == eyes())) chosen_.push_back(s.id); }
    else if (what == "command_follow") {
        const auto ships = chosen();
        if (ships.empty()) { battles_.frame_all(); return; }
        if (ships.size() == 1) {
            const bool again = follow_ == ships[0]->id;
            follow_ = ships[0]->id;
            const double near = 2.6 * ships[0]->type->radius_m;
            if (again && away_goal_ <= near * 1.05) { follow_ = 0; away_goal_ = std::max(2000.0, 8 * near); }  // once more: back out
            else away_goal_ = again ? near : std::min(away_goal_, std::max(near, 5.0 * ships[0]->type->radius_m));
        } else frame(ships);
    } else if (what == "command_group") {
        const int n = action.value("args", Json::object()).value("n", 0);
        if (holding("command_queue")) { groups_[n] = chosen_; note_ = std::format("Group {} set", n); note_until_ = seconds_since_start() + 2; }
        else if (groups_.contains(n)) { if (chosen_ == groups_[n]) { key("command_follow", {}); return; } chosen_ = groups_[n]; }
    }
    next_ = 0;
}

void Commander::make_ghosts() {
    ghosts_.clear();
    if (!placing_.on || (over_panel_ && !placing_.pressed)) return;
    const auto ships = led();
    std::vector<float> radii;
    std::vector<DVec3> at;
    DVec3 middle;
    for (const SceneShip* s : ships) { radii.push_back(s->type->radius_m); at.push_back(s->pos1); middle = middle + s->pos1 * (1.0 / double(ships.size())); }
    const DVec3 way = placing_.spot - middle;
    const bool along = !placing_.faces && !battles_.arranging();
    const Quat face = along ? from_yaw_pitch_roll(length(way) > 1 ? yaw_to(middle, placing_.spot) : 0, 0, 0) : from_yaw_pitch_roll(placing_.yaw, placing_.pitch, placing_.roll);
    const auto places = formation_places(formation_, radii, at, placing_.spot, to_double(face));
    for (size_t i = 0; i < ships.size(); ++i) {
        // Red where it would stand in another ship that stays.
        const bool blocked = std::ranges::any_of(feed_.scene().ships, [&](const SceneShip& o) { return !o.inside && !o.wreck && o.type->radius_m > 12 && length(o.velocity) < 5 && std::ranges::find(ships, &o) == ships.end() && length(o.pos1 - places[i]) < 0.8 * (o.type->radius_m + radii[i]); });
        const Quat rot = placing_.faces || along ? face : ships[i]->rot1;
        ghosts_.push_back({ships[i]->type, places[i], rot, blocked ? Vec3{1.f, 0.22f, 0.12f} : Vec3{0.12f, 0.5f, 1.f}});
    }
}

void Commander::update(double dt, float width, float height) {
    w_ = width; h_ = height;
    feed_.see_as(eyes());
    if (on() != was_on_) { was_on_ = on(); input_.mouse_free = was_on_; }
    if (!on()) { ghosts_.clear(); return; }
    const Scene& scene = feed_.scene();
    std::erase_if(chosen_, [&](u64 id) { const SceneShip* s = scene.find(id); return !s || (s->destroyed && chosen_.size() > 1); });

    const float turn = (float(holding("command_turn_right")) - float(holding("command_turn_left"))) * float(dt);
    if (placing_.on) { placing_.roll += turn * 45; if (turn != 0) placing_.faces = true; } else yaw_goal_ += turn * 80;
    if (placing_.on && !placing_.pressed) placing_.spot.y += (double(holding("command_raise")) - double(holding("command_lower"))) * dt * away_ * 0.3;
    const DVec3 go{double(holding("camera_right")) - double(holding("camera_left")), 0, double(holding("camera_back")) - double(holding("camera_forward"))};
    if (length(go) > 0) { follow_ = 0; focus_goal_ = focus_goal_ + rotate(to_double(from_yaw_pitch_roll(yaw_, 0, 0)), go) * (away_ * 0.9 * dt * (holding("command_add") ? 2.5 : 1)); }
    if (follow_) {
        if (const SceneShip* s = scene.find(follow_)) { const DVec3 at = feed_.pose(*s, false).pos; focus_ = focus_ + (at - focus_goal_); focus_goal_ = at; } else follow_ = 0;
    }
    const double near = 1 - std::exp(-dt * 11);
    focus_ = focus_ + (focus_goal_ - focus_) * near;
    away_ += (away_goal_ - away_) * near;
    yaw_ += (yaw_goal_ - yaw_) * float(near);
    pitch_ += (pitch_goal_ - pitch_) * float(near);
    View v;
    v.fov_deg = kFov;
    v.rot = from_yaw_pitch_roll(yaw_, pitch_, 0);
    v.pos = focus_ - to_double(forward_of(v.rot)) * away_;
    camera_.command(v);
    camera_.update(0, std::nullopt);

    if (placing_.on && tool_ == Tool::Move && placing_.turned && (placing_.pressed || placing_.locked) && !orbiting_ && !over_panel_) point();
    if (placing_.on && !placing_.pressed && !placing_.locked && !holding("command_height") && !over_panel_) {
        const double up = placing_.spot.y;
        placing_.spot = on_plane(v.pos, way_at(x_, y_), up, std::max(4 * away_, 2000.0));
    }
    double level = focus_.y;
    if (placing_.on) level = placing_.base;
    else if (const auto ships = chosen(); !ships.empty()) { level = 0; for (const auto* s : ships) level += s->pos1.y / double(ships.size()); }
    plane_ += (level - plane_) * (dt > 0 ? 1 - std::exp(-dt * 8) : 1);
    hover_ = 0;
    if (!over_panel_ && !orbiting_ && !box_ && !(placing_.on)) if (const SceneShip* s = under(x_, y_)) hover_ = s->id;
    make_ghosts();
    if (const double now = seconds_since_start(); now > next_) { next_ = now + 0.12; publish(); }
}

// ---- words

std::string Commander::doing_of(const SceneShip& s) const {
    if (s.destroyed) return "Lost";
    if (s.manned) return "Flown by you";
    if (s.stance == Stance::None) return "No pilot";
    const bool alone = s.foe.empty() || s.doing == Doing::Dodging || s.doing == Doing::Landing || s.doing == Doing::Moving || s.doing == Doing::Holding || s.doing == Doing::Searching;
    std::string t = std::string(doing_text(s.doing)) + (alone ? "" : " " + nice_name(s.foe));
    t[0] = char(std::toupper(t[0]));
    return t;
}
std::string Commander::task_of(const SceneShip& s) const {
    if (s.orders.empty()) return "";
    const SceneOrder& o = s.orders[0];
    const SceneShip* t = feed_.scene().find(o.target);
    const std::string whom = t ? nice_name(t->path) : "a ship out of sight";
    const std::string text = o.kind == OrderKind::Attack ? "Attack " + whom : o.kind == OrderKind::Protect ? "Protect " + whom
        : std::format("{} {}", o.radius_m > 0 ? "Guard an area," : "Move,", km(length(o.at - s.pos1)) + " to go");
    return s.orders.size() > 1 ? text + std::format("  +{}", s.orders.size() - 1) : text;
}
std::string Commander::trouble_of(const SceneShip& s) const {
    if (s.destroyed) return "";
    if (s.manned && !s.orders.empty()) return "Waits: you fly it";
    if (s.engines_frac <= 0) return "Cannot move: all main engines are out";
    if (!s.orders.empty() && s.orders[0].kind == OrderKind::Attack && !feed_.scene().find(s.orders[0].target)) return "Cannot see its target, searching";
    if (s.engines_frac < 0.6f) return std::format("Slow: {}% of its engines work", percent(s.engines_frac));
    if (s.has_guns && s.fire.rounds_max && s.fire.rounds == 0) return "Out of ammunition";
    if (!s.turrets.empty() && std::ranges::none_of(s.turrets, [](const SceneTurret& t) { return t.health_frac > 0; })) return "No turret is left";
    return "";
}

Json Commander::details(const SceneShip& s) const {
    const Scene& scene = feed_.scene();
    const bool ours = may_order(s);
    const ShipClass* c = scene.catalog->rules.ship_class(s.type->ship_class);
    const double speed = length(s.velocity);
    const Vec3 nose = forward_of(s.rot1);
    const float climb = std::asin(std::clamp(nose.y, -1.f, 1.f)) / kRadPerDeg;
    Json j = {{"path", s.path}, {"name", nice_name(s.path)}, {"type", s.type->name}, {"class", c ? c->name : ""}, {"picture", "ship:" + s.type->id}, {"side", battles_.name_of(s.side)}, {"colour", web(battles_.colour_of(s.side))}, {"ours", ours},
              {"speed", std::format("{:.0f}", speed)}, {"heading", std::format("{:03.0f}", std::fmod(std::round(heading_of(to_double(nose))), 360.f))}, {"climb", int(std::lround(climb))}, {"height", i64(std::llround(s.pos1.y))},
              {"lost", s.destroyed}, {"following", follow_ == s.id}, {"condition", condition(s)}, {"bays", Json::array()}, {"has_bays", false}, {"has_doors", false}, {"orders", Json::array()}, {"limit", ""}, {"arms", Json::array()}};
    j["trouble"] = "";
    if (!ours) {
        double near = 1e300;
        for (const SceneShip& o : scene.ships) if (o.side == side_ && !o.destroyed && !o.inside) near = std::min(near, length(o.pos1 - s.pos1));
        j["doing"] = near < 1e299 ? km(near) + " from your nearest ship" : "";
        return j;
    }
    j["doing"] = doing_of(s);
    j["trouble"] = trouble_of(s);
    j["hull"] = percent(s.hull_frac);
    j["shield"] = percent(s.shield_frac);
    j["shielded"] = s.shielded;
    j["limit"] = std::format("{:.0f}", s.handling.speed_limit_mps);
    if (!s.turrets.empty()) j["arms"].push_back({{"k", "Turrets"}, {"v", std::format("{} of {}", std::ranges::count_if(s.turrets, [](const SceneTurret& t) { return t.health_frac > 0; }), s.turrets.size())}});
    if (s.fire.rounds_max) j["arms"].push_back({{"k", "Ammunition"}, {"v", std::format("{}%", percent(float(s.fire.rounds) / float(s.fire.rounds_max)))}});
    if (s.launchers) j["arms"].push_back({{"k", "Missiles"}, {"v", std::format("{} left, {} tube{}", s.missiles, s.launchers, s.launchers == 1 ? "" : "s")}});
    if (s.engines_frac < 0.995f) j["arms"].push_back({{"k", "Engines"}, {"v", std::format("{}%", percent(s.engines_frac))}});
    u32 inside = 0, out = 0, all = 0;
    for (size_t i = 0; i < s.bays.size(); ++i) {
        const SceneHangar& b = s.bays[i];
        const HangarType* kind = i < s.type->hangars.size() ? &s.type->hangars[i] : nullptr;
        const auto craft = kind ? scene.catalog->ships.find(kind->craft) : scene.catalog->ships.end();
        const u32 count = kind ? kind->count : b.stored + b.out;
        inside += b.lost ? 0 : b.stored; out += b.out; all += count;
        j["bays"].push_back({{"name", kind ? kind->name : b.name}, {"craft", craft == scene.catalog->ships.end() ? "" : craft->second.name}, {"in", b.lost ? 0 : b.stored}, {"out", b.out}, {"gone", count - std::min(count, (b.lost ? 0 : b.stored) + b.out)},
                             {"state", b.lost ? "Destroyed" : b.recall ? "Coming home" : b.wanted ? std::format("Launching {}", b.wanted) : b.has_doors ? (b.doors > 0.98f ? "Doors open" : b.doors > 0.01f ? "Doors moving" : "Doors shut") : "Ready"}});
        if (b.has_doors) j["has_doors"] = true;
    }
    j["has_bays"] = !s.bays.empty();
    j["craft_in"] = inside; j["craft_out"] = out; j["craft_gone"] = all - std::min(all, inside + out); j["craft_all"] = all;
    j["craft_in_pct"] = all ? 100 * inside / all : 0; j["craft_out_pct"] = all ? 100 * out / all : 0;
    for (const SceneOrder& o : s.orders) {
        if (j["orders"].size() >= 5) break;
        const SceneShip* t = scene.find(o.target);
        const std::string whom = t ? nice_name(t->path) : "unseen ship";
        j["orders"].push_back({{"text", o.kind == OrderKind::Attack ? "Attack " + whom : o.kind == OrderKind::Protect ? "Protect " + whom : o.radius_m > 0 ? std::format("Guard {} round a point", km(o.radius_m)) : o.faces ? std::format("Move {}, then face {:03.0f}", km(length(o.at - s.pos1)), heading_of(to_double(forward_of(o.face)))) : "Move " + km(length(o.at - s.pos1))},
                               {"colour", web(o.kind == OrderKind::Attack ? kAttack : o.kind == OrderKind::Protect ? kProtect : o.radius_m > 0 ? kZone : kMove)}});
    }
    return j;
}

void Commander::publish() {
    const Scene& scene = feed_.scene();
    if (!scene.catalog) return;
    const auto ships = chosen(), mine = led();
    const double game_s = double(scene.tick) * kTickSeconds;
    Json j = {{"open", on() && !hidden}, {"setup", battles_.on}, {"side", side_}, {"spectator", side_.empty()}, {"paused", scene.paused}, {"clock", std::format("{:02d}:{:02d}", int(game_s) / 60, int(game_s) % 60)},
              {"slow", !scene.paused && scene.achieved < 0.95 * scene.speed}, {"note", seconds_since_start() < note_until_ ? note_ : ""}, {"tool", kTools[size_t(tool_)]}, {"ranges", ranges_}, {"arranging", battles_.arranging()}};
    j["speeds"] = Json::array();
    if (eyes().empty()) for (const double f : {0.25, 0.5, 1.0, 2.0, 4.0}) j["speeds"].push_back({{"f", f}, {"name", f < 1 ? (f < 0.4 ? "\u00bc\u00d7" : "\u00bd\u00d7") : std::format("{:.0f}\u00d7", f)}, {"on", std::abs(scene.speed - f) < 1e-6}});

    // Whose eyes: the sides that take part.
    std::map<std::string, u32> sides;
    for (const SceneShip& s : scene.ships) if (!s.wreck && !s.destroyed) ++sides[s.side];
    if (!side_.empty()) sides.try_emplace(side_, 0);
    for (const auto& [name, n] : known_) sides.try_emplace(name, 0);
    known_ = sides;
    const bool player = !eyes().empty();
    j["player"] = player;
    j["switching"] = switching_;
    j["wants_setup"] = wants_setup_;
    j["role"] = player ? "Player command" : "Spectator command";
    j["role_note"] = player ? "You play for " + battles_.name_of(side_) : "You command every ship";
    j["role_colour"] = player ? web(battles_.colour_of(side_)) : "#e4edf5";
    j["roles"] = Json::array();
    for (const auto& [name, n] : sides) if (!name.empty()) j["roles"].push_back({{"id", name}, {"name", battles_.name_of(name)}, {"on", name == side_}, {"colour", web(battles_.colour_of(name))}});

    // The fleet list: large ships one by one, small craft by type.
    struct Row { std::string id, label, note, trouble; u32 colour; float hull = 1, shield = 0; bool shielded = false, on = false, ours = true; int count = 1, busy = 0; float radius = 0; std::string mind; int picked = 0; };
    std::map<std::string, std::vector<Row>> lists, single;  // single: the ships of rows that are unfolded
    auto mind_of = [](const SceneShip& s) -> std::string { return s.manned ? "You" : s.stance == Stance::Hostile ? "Hostile" : s.stance == Stance::Neutral ? "Neutral" : s.stance == Stance::Passive ? "Passive" : "Nobody"; };
    for (const SceneShip& s : scene.ships) {
        if (s.wreck || s.destroyed || s.inside) continue;
        auto& list = lists[s.side];
        const bool picked = std::ranges::find(chosen_, s.id) != chosen_.end(), ours = may_order(s);
        if (s.type->radius_m > 12 || s.manned) {
            const std::string task = ours ? task_of(s) : "";
            list.push_back({std::format("s{}", s.id), nice_name(s.path), !ours ? condition(s) : task.empty() || s.manned ? doing_of(s) : task, ours ? trouble_of(s) : "", battles_.colour_of(s.side), ours ? s.hull_frac : 0, s.shield_frac, s.shielded && ours, picked, ours, 1, 0, s.type->radius_m, mind_of(s)});
            continue;
        }
        const std::string id = "t:" + s.type->id + ":" + s.side;
        auto at = std::ranges::find(list, id, &Row::id);
        if (at == list.end()) { list.push_back({id, s.type->name, "", "", battles_.colour_of(s.side), 0, 0, false, true, ours, 0, 0, s.type->radius_m, mind_of(s)}); at = list.end() - 1; }
        ++at->count;
        at->hull += ours ? s.hull_frac : 0;
        at->on &= picked;
        at->picked += picked;
        if (at->mind != mind_of(s)) at->mind = "Mixed";
        if (unfolded_.contains(id)) single[id].push_back({std::format("s{}", s.id), nice_name(s.path), !ours ? condition(s) : doing_of(s), ours ? trouble_of(s) : "", battles_.colour_of(s.side), ours ? s.hull_frac : 0, s.shield_frac, s.shielded && ours, picked, ours, 1, 0, s.type->radius_m, mind_of(s)});
        at->busy += !s.foe.empty();
    }
    auto rows = [&](const std::string& side) {
        Json out = Json::array();
        auto& list = lists[side];
        auto put = [&](const Row& r, bool many, bool child) {
            rows_.push_back(r.id);
            out.push_back({{"id", r.id}, {"label", r.label}, {"note", r.trouble.empty() ? r.note : r.trouble}, {"trouble", !r.trouble.empty()}, {"hull", percent(r.hull)}, {"shield", percent(r.shield)}, {"shielded", r.shielded}, {"on", r.on}, {"ours", r.ours},
                           {"count", many ? std::format("\u00d7{}", r.count) : ""}, {"many", many}, {"child", child}, {"unfolded", many && unfolded_.contains(r.id)}, {"mind", r.mind}});
        };
        std::ranges::stable_sort(list, [](const Row& a, const Row& b) { return a.radius > b.radius; });
        for (Row& r : list) {
            if (out.size() >= 60) break;
            const bool many = r.id[0] == 't';
            if (many) { r.hull /= float(r.count); r.note = r.ours ? (r.busy ? std::format("{} fighting", r.busy) : "Ready") : "Fighters"; }
            if (many && r.picked && !r.on) r.note = std::format("{} of {} chosen", r.picked, r.count);
            put(r, many, false);
            if (many && unfolded_.contains(r.id)) for (const Row& k : single[r.id]) if (out.size() < 120) put(k, false, true);
        }
        return out;
    };
    j["fleets"] = Json::array();
    rows_.clear();
    std::vector<std::string> order;
    if (!eyes().empty()) order.push_back(eyes());
    for (const auto& [name, n] : lists) if (name != eyes()) order.push_back(name);
    for (const std::string& name : order) {
        int n = 0;
        for (const Row& r : lists[name]) n += r.count;
        j["fleets"].push_back({{"id", "f:" + name}, {"name", name.empty() ? "No side" : battles_.name_of(name)}, {"title", eyes().empty() ? "" : name == eyes() ? "Your fleet" : "Found"}, {"colour", web(battles_.colour_of(name))}, {"ships", std::format("{}", n)}, {"rows", rows(name)}});
    }
    j["contacts"] = Json::array();
    for (const SceneContact& c : scene.contacts) {
        if (j["contacts"].size() >= 8) break;
        j["contacts"].push_back({{"label", c.type ? c.type->name : "Unknown signal"}, {"note", c.now == Sight::Signal ? "weak signal" : std::format("lost {} ago", time_text(c.age_s))}});
    }

    j["count"] = ships.size();
    j["led"] = mine.size();
    if (ships.size() == 1 || one_.is_null()) one_ = ships.size() == 1 ? details(*ships[0]) : Json{{"name", ""}, {"colour", "#ffffff"}, {"picture", ""}};
    j["one"] = one_;  // the last one stays, so that a hidden panel has something to hold
    j["many"] = Json::array();
    if (ships.size() > 1) {
        std::map<const ShipType*, std::pair<int, float>> kinds;
        for (const SceneShip* s : ships) { auto& k = kinds[s->type]; ++k.first; k.second += s->hull_frac; }
        std::vector<std::pair<const ShipType*, std::pair<int, float>>> list(kinds.begin(), kinds.end());
        std::ranges::sort(list, [](const auto& a, const auto& b) { return std::pair(-a.first->radius_m, a.first->id) < std::pair(-b.first->radius_m, b.first->id); });
        for (const auto& [t, k] : list) if (j["many"].size() < 8) j["many"].push_back({{"name", t->name}, {"picture", "ship:" + t->id}, {"count", k.first}, {"hull", percent(k.second / float(k.first))}});
    }
    auto same = [&](auto get) { if (mine.empty()) return -1; const int v = get(*mine[0]); return std::ranges::all_of(mine, [&](const SceneShip* s) { return get(*s) == v; }) ? v : -1; };
    const int duty = same([](const SceneShip& s) { return s.stance == Stance::Passive ? 3 : s.stance == Stance::None ? 9 : int(s.duty); }), fire = same([](const SceneShip& s) { return int(s.fire_rule); });
    j["duties"] = Json::array();
    for (const auto& [i, id, name] : {std::tuple{0, "hunt", "Hunt"}, {1, "guard", "Guard"}, {2, "hold", "Hold"}, {3, "avoid", "Avoid"}}) j["duties"].push_back({{"id", id}, {"name", name}, {"on", i == duty}});
    j["duty_help"] = duty == 0 ? "Goes after any enemy" : duty == 1 ? "Fights near its post, then returns" : duty == 2 ? "Stays exactly in place and shoots" : duty == 3 ? "Runs from enemies" : duty == 9 ? "Nobody steers it until it has an order" : "Mixed";
    j["teams"] = Json::array();
    for (const auto& t : battles_.teams()) j["teams"].push_back({{"id", t.id}, {"name", t.name.substr(0, t.name.find(' '))}, {"colour", t.colour}, {"on", !ships.empty() && std::ranges::all_of(ships, [&](const SceneShip* s) { return s->side == t.id; })}});
    j["pilots"] = Json::array();
    const int mind = !ships.empty() && std::ranges::all_of(ships, [&](const SceneShip* s) { return s->stance == ships[0]->stance; }) ? int(ships[0]->stance) : -1;
    for (const auto& [i, id, name] : {std::tuple{int(Stance::Hostile), "hostile", "Hostile"}, {int(Stance::Neutral), "neutral", "Neutral"}, {int(Stance::Passive), "passive", "Passive"}, {int(Stance::None), "none", "Nobody"}}) j["pilots"].push_back({{"id", id}, {"name", name}, {"on", i == mind}});
    j["fires"] = Json::array();
    for (const auto& [i, id, name] : {std::tuple{0, "free", "At will"}, {1, "answer", "If hit"}, {2, "hold", "Hold fire"}}) j["fires"].push_back({{"id", id}, {"name", name}, {"on", i == fire}});
    j["formations"] = Json::array();
    for (size_t i = 0; i < kFormations.size(); ++i) { std::string name = kFormations[i]; name[0] = char(std::toupper(name[0])); j["formations"].push_back({{"id", kFormations[i]}, {"name", name}, {"on", i == size_t(formation_)}}); }

    j["hint"] = tool_ == Tool::Move ? (placing_.pressed || placing_.locked ? (placing_.locked ? "Point the bow anywhere, up and down too   \u00b7   Shift: the other side of the ball   \u00b7   Q E: roll   \u00b7   click to confirm   \u00b7   Esc: move it again" : "Point the bow anywhere, up and down too   \u00b7   Shift: the other side of the ball   \u00b7   Q E: roll   \u00b7   let go to confirm") : "Click to set the place, then point the bow   \u00b7   Shift or R C: height   \u00b7   Ctrl: add to route   \u00b7   Esc")
        : tool_ == Tool::Zone ? "Click the middle and drag the size   \u00b7   Shift or R C: height   \u00b7   Esc" : tool_ == Tool::Attack ? "Click an enemy   \u00b7   Ctrl: after its other orders   \u00b7   Esc" : tool_ == Tool::Protect ? "Click the ship to stay with   \u00b7   Esc" : "";
    if (placing_.on && !mine.empty()) {
        DVec3 middle;
        for (const auto* s : mine) middle = middle + s->pos1 * (1.0 / double(mine.size()));
        j["placing"] = {{"at", place_json(placing_.spot)}, {"locked", placing_.locked}, {"faces", placing_.faces}, {"yaw_deg", placing_.yaw}, {"pitch_deg", placing_.pitch}, {"roll_deg", placing_.roll}, {"radius_m", placing_.radius}, {"distance_m", length(placing_.spot - middle)}};
    }
    access_.publish("/command", std::move(j));
}

// ---- drawing over the picture

void Commander::line(Panels& p, DVec3 a, DVec3 b, u32 colour, float width, bool dashed) const {
    const View& v = camera_.view();
    const DQuat to = conjugate(to_double(v.rot));
    DVec3 x = rotate(to, a - v.pos), y = rotate(to, b - v.pos);
    constexpr double near = -1;
    if (x.z > near && y.z > near) return;
    if (x.z > near) x = y + (x - y) * ((near - y.z) / (x.z - y.z));
    if (y.z > near) y = x + (y - x) * ((near - x.z) / (y.z - x.z));
    const double t = std::tan(v.fov_deg * 0.5 * kRadPerDeg);
    auto flat = [&](DVec3 q) { return std::pair{float(w_ * 0.5 + q.x / -q.z / t * h_ * 0.5), float(h_ * 0.5 - q.y / -q.z / t * h_ * 0.5)}; };
    const auto [ax, ay] = flat(x);
    const auto [bx, by] = flat(y);
    if (!dashed) { p.path({{ax, ay}, {bx, by}}, colour, width, false); return; }
    const float s = h_ / 1080, step = 13 * s, all = std::hypot(bx - ax, by - ay);
    if (all < 1 || all > 20000) return;
    for (float d = float(std::fmod(seconds_since_start() * 22 * s, step)) - step; d < all; d += step) {  // runs towards the place
        const float from = std::max(0.f, d) / all, to_ = std::min(all, d + step * 0.55f) / all;
        if (to_ > from) p.path({{ax + (bx - ax) * from, ay + (by - ay) * from}, {ax + (bx - ax) * to_, ay + (by - ay) * to_}}, colour, width, false);
    }
}

void Commander::circle(Panels& p, DVec3 m, double r, u32 colour, float width, bool dashed) const {
    const auto seen = picture(m, float(r));
    const int n = std::clamp(int((seen ? seen->size : h_) * 0.35f), 28, 128);
    for (int i = 0; i < n; i += 1) {
        if (dashed && i % 2) continue;
        const double a = 2 * std::numbers::pi * i / n, b = 2 * std::numbers::pi * (i + 1.02) / n;
        line(p, m + DVec3{std::sin(a) * r, 0, std::cos(a) * r}, m + DVec3{std::sin(b) * r, 0, std::cos(b) * r}, colour, width);
    }
}

// A small sign for a ship too far away to be seen, pointing where it flies: a dart for a fighter, a kite for middle ones, a wedge for great ones.
void Commander::badge(Panels& p, const ShipType& type, Quat rot, float x, float y, float size, u32 colour, bool filled) const {
    const Vec3 way = rotate(conjugate(camera_.view().rot), forward_of(rot));
    const float n = std::hypot(way.x, way.y), dx = n > 0.05f ? way.x / n : 0, dy = n > 0.05f ? -way.y / n : -1;
    auto at = [&](float along, float aside) { return std::pair{x + (dx * along - dy * aside) * size, y + (dy * along + dx * aside) * size}; };
    std::vector<std::pair<float, float>> shape;
    if (type.radius_m < 25) shape = {at(1, 0), at(-0.8f, 0.7f), at(-0.4f, 0), at(-0.8f, -0.7f)};
    else if (type.radius_m < 150) shape = {at(1.2f, 0), at(-0.3f, 0.65f), at(-1, 0), at(-0.3f, -0.65f)};
    else shape = {at(1.5f, 0), at(-1, 0.8f), at(-0.75f, 0), at(-1, -0.8f)};
    p.shape(shape, faded(colour, filled ? 0.95f : 0.35f));
    p.path(shape, colour, 1.3f * h_ / 1080, true);
}

void Commander::draw(Panels& p) {
    const Scene& scene = feed_.scene();
    const float s = h_ / 1080;
    const auto ships = chosen();
    const std::set<u64> picked(chosen_.begin(), chosen_.end());
    auto pos_of = [&](const SceneShip& o) { return feed_.pose(o, false).pos; };

    // Under everything: what the chosen ships are told, where they lie on the plane, and how far they reach.
    size_t drawn = 0;
    for (const SceneShip& o : scene.ships) {
        if (o.wreck || o.inside || o.destroyed) continue;
        const bool on = picked.contains(o.id);
        if (!on && !(may_order(o) && !o.orders.empty() && o.type->radius_m > 25)) continue;
        const DVec3 at = pos_of(o);
        const float strong = on ? 0.95f : 0.28f;
        if (on && ++drawn <= 60) {
            const auto seen = picture(at, o.type->radius_m);
            if (std::abs(at.y - plane_) > 0.02 * away_) { line(p, at, {at.x, plane_, at.z}, faded(kWhite, 0.35f), 1 * s); circle(p, {at.x, plane_, at.z}, std::max<double>(o.type->radius_m * 0.25, away_ * 0.006), faded(kWhite, 0.35f), 1 * s); }
            if (seen && seen->size > 14 * s) circle(p, at, o.type->radius_m * 1.12, faded(battles_.colour_of(o.side), 0.8f), 1.6f * s);
            if (const double v = length(o.velocity); v > 3 && o.type->radius_m > 12) line(p, at, at + o.velocity * std::clamp(0.12 * away_ / v, 2.0, 30.0), faded(kWhite, 0.55f), 1.2f * s);
            if (ranges_ && may_order(o) && drawn <= 6) {
                const float guns = o.type->gun_range_m;
                if (guns > 0) {
                    circle(p, at, guns, faded(kAttack, 0.45f), 1.1f * s);
                    if (const auto q = picture(at + to_double(rotate(camera_.view().rot, Vec3{1, 0, 0})) * double(guns))) p.tag(o.id ^ (1ull << 63), q->x, q->y, 0, "", km(guns), kAttack, 0.9f, false);
                }
            }
        }
        if (!may_order(o) || (on && drawn > 60)) continue;
        DVec3 from = at;
        for (const SceneOrder& one : o.orders) {
            const SceneShip* t = one.target ? scene.find(one.target) : nullptr;
            const DVec3 to = one.kind == OrderKind::Move ? one.at : t ? pos_of(*t) : from;
            const u32 c = one.kind == OrderKind::Attack ? kAttack : one.kind == OrderKind::Protect ? kProtect : one.radius_m > 0 ? kZone : kMove;
            line(p, from, to, faded(c, strong), (on ? 1.8f : 1.1f) * s, true);
            if (one.kind == OrderKind::Move) {
                if (const auto q = picture(to)) p.ring(q->x, q->y, 4 * s, faded(c, strong), 1.6f * s);
                if (one.radius_m > 0) circle(p, to, one.radius_m, faded(c, strong * 0.8f), 1.4f * s);
                if (one.faces && on) line(p, to, to + to_double(forward_of(one.face)) * std::max<double>(o.type->radius_m * 1.6, away_ * 0.03), faded(c, 0.9f), 2.2f * s);
            }
            from = to;
        }
    }

    // Placing: the hologram stands on a stem over the plane; the line shows the way, the arrow the bow.
    if (placing_.on && !ghosts_.empty()) {
        const u32 c = tool_ == Tool::Zone ? kZone : 0xffffc060u;
        const DVec3 spot = placing_.spot, foot{spot.x, placing_.base, spot.z};
        DVec3 middle;
        float slowest = 1e9f, slow_up = 1;
        const auto mine = led();
        for (const auto* o : mine) { middle = middle + o->pos1 * (1.0 / double(mine.size())); if (o->handling.speed_limit_mps < slowest) { slowest = o->handling.speed_limit_mps; slow_up = std::max(0.5f, std::min(o->handling.fwd_mps2, 2 * o->handling.rev_mps2)); } }
        const double ring = away_ * 0.012;
        circle(p, foot, ring, faded(c, 0.9f), 1.5f * s);
        const double rise = spot.y - placing_.base;
        if (std::abs(rise) > 1) {
            line(p, foot, spot, faded(c, 0.95f), 2.2f * s);
            for (int i = 1; i < 5; ++i) if (std::abs(rise) > away_ * 0.03) circle(p, foot + DVec3{0, rise * i / 5, 0}, ring * 0.35, faded(c, 0.4f), 1 * s);
        }
        if (!battles_.arranging()) line(p, middle, spot, faded(c, 0.8f), 1.6f * s, true);
        if (tool_ == Tool::Zone) {
            circle(p, spot, placing_.radius, faded(c, 0.95f), 2 * s);
            for (const double q : {-0.7, 0.7}) circle(p, spot + DVec3{0, placing_.radius * q, 0}, placing_.radius * std::sqrt(1 - q * q), faded(c, 0.3f), 1 * s);
        }
        for (const Ghost& g : ghosts_)  // too small to be seen from here: a sign instead
            if (const auto q = picture(g.at, g.type->radius_m); q && q->size < 13 * s) badge(p, *g.type, g.rot, q->x, q->y, (g.type->radius_m < 25 ? 7.5f : 10.f) * s, g.colour.x > 0.5f ? 0xff4a5effu : 0xffffc060u, false);
        const Quat face = ghosts_[0].rot;
        double wide = ghosts_[0].type->radius_m;
        for (const Ghost& g : ghosts_) wide = std::max(wide, length(g.at - spot) + g.type->radius_m);
        if (tool_ == Tool::Move && placing_.faces) {
            const double ball = ball_m();
            const Vec3 bow = forward_of(face);
            const DVec3 tip = spot + to_double(bow) * std::max(ball, wide * 1.2);
            if (placing_.pressed || placing_.locked) {  // the ball on which the bow rides, its level ring, and how far the bow is above or below that
                if (const auto m = picture(spot, float(ball))) p.ring(m->x, m->y, m->size, faded(c, 0.35f), 1.2f * s);
                circle(p, spot, ball, faded(c, 0.6f), 1.2f * s);
                const DVec3 level = std::hypot(bow.x, bow.z) > 0.01f ? normalized(DVec3{bow.x, 0, bow.z}) : DVec3{0, 0, -1};
                if (std::abs(placing_.pitch) > 0.5f) {
                    line(p, spot, spot + level * ball, faded(c, 0.45f), 1.1f * s);
                    const int n = std::max(3, int(std::abs(placing_.pitch) / 6));
                    auto on_arc = [&](int i) { const double a = placing_.pitch * kRadPerDeg * i / n; return spot + level * (ball * std::cos(a)) + DVec3{0, ball * std::sin(a), 0}; };
                    for (int i = 0; i < n; ++i) line(p, on_arc(i), on_arc(i + 1), faded(0xffffe0b0u, 0.9f), 1.8f * s);
                }
            }
            line(p, spot, tip, faded(0xffffe0b0u, 1), 2.4f * s);
            if (const auto a = picture(spot), b = picture(tip); a && b) {
                const float dx = b->x - a->x, dy = b->y - a->y, n = std::max(1.f, std::hypot(dx, dy)), ux = dx / n * 13 * s, uy = dy / n * 13 * s;
                p.shape({{b->x + ux, b->y + uy}, {b->x - uy * 0.6f, b->y + ux * 0.6f}, {b->x + uy * 0.6f, b->y - ux * 0.6f}}, 0xffffe0b0u);
                p.text(b->x + ux * 1.5f, b->y + uy * 1.5f - 8 * s, std::format("{:03.0f}\u00b0{}", heading_of(to_double(forward_of(face))), std::abs(placing_.pitch) > 0.5f ? std::format("  {:.0f}\u00b0 {}", std::abs(placing_.pitch), placing_.pitch > 0 ? "up" : "down") : "  level"), 0xffffe0b0u, 16 * s, 0);
            }
        }
        if (const auto at = picture(spot, float(wide))) {
            const double far = length(spot - middle), pace = std::max(1.f, slowest), time = far > pace * pace / slow_up ? far / pace + pace / slow_up : 2 * std::sqrt(far / slow_up);
            std::string text = tool_ == Tool::Zone ? "Guard " + km(placing_.radius) + " round here" : battles_.arranging() ? "Put here" : std::format("{}   about {}", km(far), time_text(time));
            const float x = at->x + std::min(at->size, 0.16f * h_) * 0.75f + 26 * s, y = at->y;
            p.text(x, y - 20 * s, text, kWhite, 18 * s, 0);
            p.text(x, y + 2 * s, std::abs(rise) < 1 ? mine.size() == 1 ? "Level with the ship" : "Level with the ships" : std::format("{} {}", km(std::abs(rise)), rise > 0 ? "above" : "below"), faded(c, 0.95f), 16 * s, 0);
        }
    }

    // Contacts: a weak signal is a question mark in the circle where it may be; a lost ship stays as an empty sign.
    for (const SceneContact& c : scene.contacts) {
        const auto at = picture(c.at);
        if (!at) continue;
        const float left = c.now == Sight::Signal ? 0.8f : std::clamp(1.1f - c.age_s / std::max(1.f, scene.catalog->rules.sight.remember_s), 0.2f, 0.8f);
        const u32 tone = faded(0xff6a9cffu, left);
        circle(p, c.at, std::max<double>(c.error_m, away_ * 0.008), faded(tone, 0.5f), 1.2f * s, true);
        p.text(at->x, at->y - 11 * s, "?", tone, 21 * s, 0.5f);
        p.text(at->x, at->y + 14 * s, c.type ? std::format("{}, {} ago", c.type->name, time_text(c.age_s)) : "Signal", tone, 15 * s, 0.5f);
    }

    // The ships. Small ones that lie on top of each other become one sign with a number.
    struct Sign { float x, y; const SceneShip* first; int count; bool on; };
    std::vector<Sign> signs;
    struct Named { const SceneShip* o; Picture at; int rank; };
    std::vector<Named> names;
    for (const SceneShip& o : scene.ships) {
        if (o.wreck || o.inside) continue;
        const auto at = picture(pos_of(o), o.type->radius_m);
        if (!at || at->x < -60 || at->y < -60 || at->x > w_ + 60 || at->y > h_ + 60) continue;
        const bool on = picked.contains(o.id), hover = o.id == hover_, small = o.type->radius_m < 25;
        if (o.destroyed) { if (at->size > 5 * s && !hover) continue; if (hover) names.push_back({&o, *at, 0}); continue; }
        if (at->size < 13 * s) {
            const auto near = !small ? signs.end() : std::ranges::find_if(signs, [&](const Sign& g) { return g.first->side == o.side && g.first->type->radius_m < 25 && std::hypot(g.x - at->x, g.y - at->y) < 38 * s; });
            if (near != signs.end()) { ++near->count; near->on |= on; } else signs.push_back({at->x, at->y, &o, 1, on});
        }
        if (hover || (on && ships.size() <= 12) || !small) names.push_back({&o, *at, hover ? 0 : on ? 1 : 2});
        if (hover || (on && at->size >= 13 * s && ships.size() <= 40)) {  // corners round it
            const float r = std::clamp(at->size * 0.75f, 13 * s, h_ * 0.4f), k = std::min(r * 0.35f, 16 * s);
            for (const auto& [sx, sy] : {std::pair{-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
                p.path({{at->x + sx * r, at->y + sy * (r - k)}, {at->x + sx * r, at->y + sy * r}, {at->x + sx * (r - k), at->y + sy * r}}, faded(on ? kWhite : battles_.colour_of(o.side), hover && !on ? 0.8f : 0.95f), 1.6f * s, false);
        }
    }
    for (const Sign& g : signs) {
        const u32 c = battles_.colour_of(g.first->side);
        const float size = (g.first->type->radius_m < 25 ? 6.5f : g.first->type->radius_m < 150 ? 9.f : 11.f) * s;
        badge(p, *g.first->type, g.first->rot1, g.x, g.y, size, c, true);
        if (g.on) p.ring(g.x, g.y, size + 6 * s, kWhite, 1.6f * s);
        if (g.count > 1) p.text(g.x + size + 4 * s, g.y - 8 * s, std::format("{}", g.count), c, 15 * s, 0);
    }
    std::ranges::stable_sort(names, {}, &Named::rank);
    for (const Sign& g : signs) p.keep_clear(g.x - 9 * s, g.y - 9 * s, g.x + (g.count > 1 ? 24 : 9) * s, g.y + 9 * s);
    for (const Named& n : names) {
        const SceneShip& o = *n.o;
        if (n.rank == 1 && o.type->radius_m < 25 && n.at.size < 13 * s && std::ranges::any_of(signs, [&](const Sign& g) { return g.count > 1 && g.first->side == o.side && std::hypot(g.x - n.at.x, g.y - n.at.y) < 38 * s; })) continue;  // the shared sign says how many
        const bool near = n.rank < 2, bars = !o.destroyed && may_order(o) && (near || o.type->radius_m > 25);
        std::pair<float, float> under;
        const std::string state = o.destroyed ? "Lost" : near && !bars ? condition(o) : "";
        if (!p.tag(o.id, n.at.x, n.at.y, std::clamp(n.at.size * 0.42f, 11 * s, h_ * 0.3f), nice_name(o.path), state, near ? kWhite : battles_.colour_of(o.side), o.destroyed ? 0.5f : 1.f, n.rank == 0, bars ? &under : nullptr) || !bars) continue;
        p.gauge(under.first, under.second, 56 * s, o.shielded ? o.shield_frac : -1.f, o.hull_frac);
    }
    if (box_) {
        const float x0 = std::min(box_x_, x_), x1 = std::max(box_x_, x_), y0 = std::min(box_y_, y_), y1 = std::max(box_y_, y_);
        p.shape({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, 0x18ffc060u);
        p.path({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, 0xd0ffc060u, 1.2f * s, true);
    }
    if (hidden) p.text(w_ * 0.5f, h_ - 34 * s, "H shows the panels again", faded(kWhite, 0.5f), 15 * s, 0.5f);
}

}  // namespace ssg
