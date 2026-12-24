#include "engine/camera.h"

namespace ssg {
namespace {
struct SetMode { CameraMode mode{}; std::string anchor; };
struct SetView { std::optional<DVec3> position; std::string anchor; DVec3 offset; std::optional<Quat> look; std::string look_at; float fov_deg = 70; };
struct SetOption { std::string name; float value{}; };
const std::vector<std::string> kModes{"chase", "cockpit", "free", "fixed", "command"};
}  // namespace

Quat facing(Vec3 forward, Vec3 up) {
    const Vec3 z = normalized(forward) * -1.f;
    Vec3 x = cross(up, z);
    if (length(x) < 1e-4f) x = cross(std::abs(z.y) > 0.9f ? Vec3{0, 0, 1} : Vec3{0, 1, 0}, z);
    x = normalized(x);
    const Vec3 y = cross(z, x);
    const float t = x.x + y.y + z.z;  // rotation matrix with columns x, y, z
    Quat q;
    if (t > 0) { const float s = std::sqrt(t + 1) * 2; q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, s / 4}; }
    else if (x.x > y.y && x.x > z.z) { const float s = std::sqrt(1 + x.x - y.y - z.z) * 2; q = {s / 4, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s}; }
    else if (y.y > z.z) { const float s = std::sqrt(1 + y.y - x.x - z.z) * 2; q = {(y.x + x.y) / s, s / 4, (z.y + y.z) / s, (z.x - x.z) / s}; }
    else { const float s = std::sqrt(1 + z.z - x.x - y.y) * 2; q = {(z.x + x.z) / s, (z.y + y.z) / s, s / 4, (x.y - y.x) / s}; }
    return normalized(q);
}

Camera::Camera(Access& access, SceneFeed& feed) : feed_(feed) {
    using K = CommandKind;
    auto ship_or_fail = [this](const std::string& path, const char* arg) {
        if (path.empty() || feed_.scene().find(path)) return ok();
        std::vector<std::string> all;
        for (const auto& s : feed_.scene().ships) all.push_back(s.path);
        Result r = fail("unknown_target", std::format("There is no ship at '{}'.", path), arg);
        r.error->did_you_mean = closest(path, all);
        return r;
    };
    {
        auto c = access.commands.add<SetMode>("camera.set_mode", K::Session, "Changes how the player's camera moves.");
        c.arg("mode", &SetMode::mode).need().one_of(kModes).doc("chase, cockpit, free, or fixed to stay where it is. For the command view use command.open");
        c.arg("anchor", &SetMode::anchor).doc("Path of the ship to follow; empty keeps the present one");
        c.example({{"mode", "chase"}}).see({"/camera"}).on_host();
        c.check([ship_or_fail](Context&, const SetMode& a) { return ship_or_fail(a.anchor, "anchor"); });
        c.apply([this](Context&, const SetMode& a) {
            if (!a.anchor.empty()) ship = a.anchor;
            if (a.mode == CameraMode::Free && mode != a.mode) toggle_free();
            mode = a.mode;
            if (mode == CameraMode::Fixed) { fixed_ = view_; fixed_anchor_.clear(); }
            return ok(json());
        });
    }
    {
        auto c = access.commands.add<SetView>("camera.set_view", K::Session, "Puts the player's camera at an exact place, for pictures and tests.");
        c.arg("position", &SetView::position).in("m").doc("Place in the star system");
        c.arg("anchor", &SetView::anchor).doc("Or a ship to stay beside");
        c.arg("offset", &SetView::offset).in("m").doc("From the anchor, in system axes");
        c.arg("look", &SetView::look).doc("Direction to look");
        c.arg("look_at", &SetView::look_at).doc("Or a ship to look at");
        c.arg("fov_deg", &SetView::fov_deg).range(5, 120).doc("Field of view from top to bottom");
        c.example({{"position", {{"right_m", 0}, {"up_m", 20}, {"fwd_m", -60}}}, {"look", {{"pitch_deg", -10}}}}).see({"/camera"}).on_host();
        c.check([ship_or_fail](Context&, const SetView& a) {
            if (Result r = ship_or_fail(a.anchor, "anchor"); !r) return r;
            return ship_or_fail(a.look_at, "look_at");
        });
        c.apply([this](Context&, const SetView& a) {
            View v = view_;
            v.hide.clear();
            v.fov_deg = a.fov_deg;
            if (a.position) v.pos = *a.position;
            if (const SceneShip* s = feed_.scene().find(a.anchor)) v.pos = s->pos1 + a.offset;
            if (a.look) v.rot = *a.look;
            if (const SceneShip* s = feed_.scene().find(a.look_at)) v.rot = facing(to_float(normalized(s->pos1 - v.pos)), {0, 1, 0});
            fixed_ = v;
            fixed_anchor_ = a.anchor;
            fixed_offset_ = a.offset;
            mode = CameraMode::Fixed;
            return ok();
        });
    }
    {
        auto c = access.commands.add<SetOption>("camera.set_option", K::Session, "Changes a camera setting: fov_deg, chase_lengths, lag_s or look_share.");
        c.arg("name", &SetOption::name).need().doc("fov_deg: field of view. chase_lengths: distance in ship lengths. lag_s: how loosely it follows. look_share: how far it turns towards the aim point");
        c.arg("value", &SetOption::value).need();
        c.example({{"name", "fov_deg"}, {"value", 80}}).see({"/camera"}).on_host();
        auto find = [this](const std::string& n) -> std::tuple<float*, float, float> {
            if (n == "fov_deg") return {&fov_deg, 40.f, 110.f};
            if (n == "chase_lengths") return {&chase_lengths, 1.f, 20.f};
            if (n == "lag_s") return {&lag_s, 0.f, 1.f};
            if (n == "look_share") return {&look_share, 0.f, 1.f};
            return {nullptr, 0.f, 0.f};
        };
        c.check([find](Context&, const SetOption& a) {
            const auto [p, low, high] = find(a.name);
            if (!p) return fail("bad_argument", "'name' should be fov_deg, chase_lengths, lag_s or look_share.", "name");
            return a.value >= low && a.value <= high ? ok() : fail("bad_argument", std::format("'value' should be from {} to {}.", low, high), "value");
        });
        c.apply([this, find](Context&, const SetOption& a) { *std::get<0>(find(a.name)) = a.value; return ok(json()); });
    }
}

void Camera::orbit(bool on, Vec3 nose) {
    if (on && !orbit_) { free_yaw_ = std::atan2(nose.x, -nose.z) / kRadPerDeg; free_pitch_ = std::asin(std::clamp(nose.y, -1.f, 1.f)) / kRadPerDeg; }
    if (!on && orbit_) free_yaw_ = free_pitch_ = 0;
    if (!on) sighted_ = false;
    orbit_ = on;
}

void Camera::next_mode() { mode = mode == CameraMode::Chase ? CameraMode::Cockpit : CameraMode::Chase; }

void Camera::toggle_free() {
    if (mode == CameraMode::Free) { mode = before_free_; free_yaw_ = free_pitch_ = 0; return; }
    before_free_ = mode;
    mode = CameraMode::Free;
    const Vec3 f = forward_of(view_.rot);
    free_yaw_ = std::atan2(f.x, -f.z) / kRadPerDeg;
    free_pitch_ = std::asin(std::clamp(f.y, -1.f, 1.f)) / kRadPerDeg;
}

void Camera::go_to(DVec3 place, Vec3 f) {
    if (mode != CameraMode::Free) toggle_free();
    view_.pos = place;
    free_yaw_ = std::atan2(f.x, -f.z) / kRadPerDeg;
    free_pitch_ = std::asin(std::clamp(f.y, -1.f, 1.f)) / kRadPerDeg;
}

void Camera::move(Vec3 own) { if (mode == CameraMode::Free) view_.pos = view_.pos + to_double(rotate(view_.rot, own)); }

void Camera::step_distance(float notches) { float& goal = distance_goal_[great_]; goal = std::clamp(goal * std::pow(0.85f, notches), great_ ? 0.12f : 0.3f, 6.f); }

View Camera::chase(const SceneShip& s, const Pose& p) const {
    // The camera turns with the ship, a little late, and partly towards where the player aims.
    const float d = std::max({chase_lengths * s.type->length_m * distance_, orbit_ ? 6.f : std::max(5.f, s.type->length_m * 0.75f)});
    const float above = std::max(0.f, s.type->height_m * 0.5f + 0.7f - d * 0.15f);  // up close it looks over the ship, not into its engines
    View v;
    v.fov_deg = fov_deg;
    v.rot = orbit_ ? from_yaw_pitch_roll(free_yaw_, free_pitch_, 0) : normalized(chase_rot_ * from_yaw_pitch_roll(looking_ ? free_yaw_ : 0, looking_ ? free_pitch_ : 0, 0));
    if (sighted_) v.pos = p.pos + to_double(forward_of(v.rot)) * double(s.type->radius_m * 1.02f);
    else if (orbit_) {  // up close the view rides above the hull instead of inside it
        const float near = std::clamp(1.4f - d / (1.6f * s.type->length_m), 0.f, 1.f);
        v.pos = p.pos + to_double(rotate(p.rot, {0, s.type->height_m * 0.62f * near, 0}) + rotate(v.rot, {0, d * 0.22f, d}));
    } else v.pos = p.pos + to_double(rotate(v.rot, {0, d * 0.22f + above, d}));
    return v;
}

void Camera::update(double dt, std::optional<Vec3> aim) {
    const Scene& scene = feed_.scene();
    const SceneShip* s = scene.find(ship);
    if (!s) for (const auto& o : scene.ships) if (o.can_fly) { ship = o.path; s = &o; break; }
    view_.hide.clear();
    if (mode == CameraMode::Free) {
        view_.rot = from_yaw_pitch_roll(free_yaw_, free_pitch_, 0);
        view_.fov_deg = fov_deg;
        return;
    }
    if (mode == CameraMode::Command) { view_ = command_; return; }
    if (mode == CameraMode::Fixed && fixed_) {
        view_ = *fixed_;
        if (const SceneShip* a = scene.find(fixed_anchor_)) view_.pos = feed_.pose(*a, a->path == ship).pos + fixed_offset_;
        return;
    }
    if (!s) { view_.pos = {0, 30, 120}; view_.rot = {}; view_.fov_deg = fov_deg; return; }
    const Pose p = feed_.pose(*s, true);
    zoomed_ += (zoom - zoomed_) * float(1 - std::exp(-dt * 14));
    if (const bool great = s->type->length_m > 100; great != great_) { great_ = great; distance_ = distance_goal_[great]; }
    distance_ += (distance_goal_[great_] - distance_) * float(1 - std::exp(-dt * 10));
    auto narrow = [&] { view_.fov_deg = 2 * std::atan(std::tan(view_.fov_deg * 0.5f * kRadPerDeg) / zoomed_) / kRadPerDeg; };
    if (sighted() && !orbit_) {
        const Vec3 nose = forward_of(p.rot);
        view_.fov_deg = fov_deg;
        view_.rot = facing(aim.value_or(nose), rotate(p.rot, {0, 1, 0}));
        view_.pos = p.pos + to_double(nose) * double(s->type->radius_m * 1.05f);
        narrow();
        return;
    }
    if (mode == CameraMode::Cockpit && !(orbit_ && sighted())) {
        Vec3 eye{0, s->type->height_m * 0.25f, 0};
        view_.fov_deg = fov_deg;
        if (s->type->cameras.is_array())
            for (const auto& c : s->type->cameras)
                if (c.value("kind", "") == "cockpit" && c.contains("at")) { eye = {c["at"].value("right_m", 0.f), c["at"].value("up_m", 0.f), -c["at"].value("fwd_m", 0.f)}; }
        view_.rot = orbit_ ? from_yaw_pitch_roll(free_yaw_, free_pitch_, 0) : normalized(p.rot * from_yaw_pitch_roll(looking_ ? free_yaw_ : 0, looking_ ? free_pitch_ : 0, 0));
        view_.pos = p.pos + rotate(to_double(p.rot), to_double(eye));
        view_.hide = s->path;
        narrow();
        return;
    }
    Quat goal = p.rot;
    if (aim && look_share > 0) {
        const Vec3 nose = forward_of(p.rot), look = nose * (1 - look_share) + *aim * look_share;
        if (length(look) > 0.1f) goal = facing(look, rotate(p.rot, {0, 1, 0}));
    }
    if (chased_ != s->path) { chased_ = s->path; chase_rot_ = goal; }
    chase_rot_ = slerp(chase_rot_, goal, lag_s > 0 ? float(1 - std::exp(-dt / lag_s)) : 1.f);
    if (const bool on = sighted() && orbit_; on != sighted_) {  // the reticle stays on the same spot when the eye moves to the sight and back
        const View old = chase(*s, p);
        const DVec3 spot = old.pos + to_double(forward_of(old.rot)) * spot_m_;
        sighted_ = on;
        for (int i = 0; i < 4; ++i) {
            const Vec3 way = to_float(normalized(spot - chase(*s, p).pos));
            free_yaw_ = std::atan2(way.x, -way.z) / kRadPerDeg;
            free_pitch_ = std::asin(std::clamp(way.y, -1.f, 1.f)) / kRadPerDeg;
        }
    }
    view_ = chase(*s, p);
    narrow();
}

Json Camera::json() const {
    const FieldDef* rot = component_of<Transform>().type.find("rot");
    const Transform t{view_.pos, view_.rot};
    return {{"mode", kModes[size_t(mode)]}, {"anchor", ship}, {"at", {{"right_m", view_.pos.x}, {"up_m", view_.pos.y}, {"fwd_m", -view_.pos.z}}}, {"look", field_json(*rot, &t, nullptr, JsonMode::People)}, {"fov_deg", view_.fov_deg},
            {"options", {{"fov_deg", fov_deg}, {"chase_lengths", chase_lengths}, {"lag_s", lag_s}, {"look_share", look_share}}}};
}

Result Camera::view_for(const Json& form, float aspect) const {
    const Scene& scene = feed_.scene();
    View v;
    auto done = [&] { const_cast<Camera*>(this)->made = v; return ok(); };
    auto ship_at = [&](const Json& path) { return path.is_string() ? scene.find(path.get_ref<const std::string&>()) : nullptr; };
    auto missing = [](const Json& path) { return fail("unknown_target", std::format("There is no ship at {}.", path.dump()), "camera"); };
    if (form.is_null() || form.empty() || (form.is_object() && form.contains("player"))) { v = view_; return done(); }
    if (!form.is_object()) return fail("bad_argument", "'camera' should be an object, such as {\"orbit\": \"/ships/red_1\"}.", "camera");
    v.fov_deg = form.value("fov_deg", 50.f);
    if (form.contains("follow")) {
        const SceneShip* s = ship_at(form["follow"]);
        if (!s) return missing(form["follow"]);
        const float d = std::max(chase_lengths * s->type->length_m, 6.f);
        v.fov_deg = fov_deg;
        v.rot = s->rot1;
        v.pos = s->pos1 + to_double(rotate(v.rot, {0, d * 0.22f, d}));
        return done();
    }
    if (form.contains("orbit") || form.contains("frame")) {
        std::vector<const SceneShip*> ships;
        const Json names = form.contains("orbit") ? Json::array({form["orbit"]}) : form["frame"].is_array() ? form["frame"] : Json::array({form["frame"]});
        for (const auto& n : names) { ships.push_back(ship_at(n)); if (!ships.back()) return missing(n); }
        if (ships.empty()) return fail("bad_argument", "'frame' needs at least one ship.", "camera");
        DVec3 low{1e300, 1e300, 1e300}, high{-1e300, -1e300, -1e300};
        for (const auto* s : ships) {
            const double r = s->type->radius_m;
            low = {std::min(low.x, s->pos1.x - r), std::min(low.y, s->pos1.y - r), std::min(low.z, s->pos1.z - r)};
            high = {std::max(high.x, s->pos1.x + r), std::max(high.y, s->pos1.y + r), std::max(high.z, s->pos1.z + r)};
        }
        const DVec3 middle = (low + high) * 0.5;
        const double radius = ships.size() == 1 ? ships[0]->type->radius_m : length(high - low) * 0.5;
        const double half = std::atan(std::tan(v.fov_deg * 0.5 * kRadPerDeg) * std::min(1.f, aspect));
        const double d = form.value("distance_m", radius / std::sin(half));
        // Azimuth 0 looks at the bow; positive goes round to starboard, elevation up.
        const Quat turn = ships.size() == 1 && form.value("ship_axes", true) ? ships[0]->rot1 : Quat{};
        const Vec3 out = rotate(turn, forward_of(from_yaw_pitch_roll(form.value("az_deg", 35.f), form.value("el_deg", 20.f), 0)));
        v.pos = middle + to_double(out) * d;
        v.rot = facing(out * -1.f, rotate(turn, {0, 1, 0}));
        return done();
    }
    return fail("bad_argument", "'camera' should be {\"follow\": ship}, {\"orbit\": ship, \"distance_m\", \"az_deg\", \"el_deg\"}, {\"frame\": [ships]} or {\"player\": true}.", "camera");
}

}  // namespace ssg
