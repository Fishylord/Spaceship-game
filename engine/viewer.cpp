#include "engine/viewer.h"

namespace ssg {
namespace {

struct Open { std::string ship; bool toggle = false; };
struct None {};
struct SetMode { std::string mode; };
struct Select { std::string part; };
struct Group { std::string group; };
struct Turn { std::optional<float> az_deg, el_deg, distance; };
struct Apart { std::optional<float> share; };

constexpr const char* kModes[] = {"real", "components", "solid"};
constexpr const char* kSides[] = {"fore", "aft", "port", "starboard", "dorsal", "ventral"};  // same order as Shield::kPower and kFaces
constexpr const char* kTypes[] = {"plasma", "solid shot", "shells that burst inside", "blasts", "flak"};  // as DamageType

// Colours far apart from their neighbours in the list.
Vec3 hue(u32 i, float light = 1) {
    const float h = std::fmod(float(i) * 0.61803f + 0.08f, 1.f) * 6, x = 1 - std::abs(std::fmod(h, 2.f) - 1);
    const Vec3 c = h < 1 ? Vec3{1, x, 0} : h < 2 ? Vec3{x, 1, 0} : h < 3 ? Vec3{0, 1, x} : h < 4 ? Vec3{0, x, 1} : h < 5 ? Vec3{x, 0, 1} : Vec3{1, 0, x};
    const float full = i % 3 == 0 ? 0.75f : i % 3 == 1 ? 0.55f : 0.9f;
    return (c * full + Vec3{1, 1, 1} * (1 - full)) * light;
}
std::string hex(Vec3 c) { auto b = [](float v) { return int(std::clamp(v, 0.f, 1.f) * 255 + 0.5f); }; return std::format("#{:02x}{:02x}{:02x}", b(c.x), b(c.y), b(c.z)); }
std::string number(double v) {
    if (v >= 1e9) return std::format("{:.3g} billion", v / 1e9);
    if (v >= 1e6) return std::format("{:.3g} million", v / 1e6);
    std::string s = std::format("{:.0f}", v);
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
    return v < 10 && v != std::round(v) ? std::format("{:.2g}", v) : s;
}
std::string words(std::string id) {
    std::string side;
    for (const auto& [end, name] : {std::pair{"_s_d", ", starboard upper"}, {"_s_v", ", starboard lower"}, {"_p_d", ", port upper"}, {"_p_v", ", port lower"}, {"_s", ", starboard"}, {"_p", ", port"}})
        if (id.ends_with(end)) { id.resize(id.size() - std::string_view(end).size()); side = name; break; }
    std::ranges::replace(id, '_', ' ');
    if (!id.empty()) id[0] = char(std::toupper(id[0]));
    return id + side;
}

// Where a ray meets a box, or a number above 1e29.
double meets(DVec3 from, DVec3 way, Vec3 low, Vec3 high) {
    double t0 = 0, t1 = 1e30;
    const double p[3] = {from.x, from.y, from.z}, d[3] = {way.x, way.y, way.z}, a[3] = {low.x, low.y, low.z}, b[3] = {high.x, high.y, high.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(d[i]) < 1e-12) { if (p[i] < a[i] || p[i] > b[i]) return 1e30; continue; }
        double u = (a[i] - p[i]) / d[i], v = (b[i] - p[i]) / d[i];
        if (u > v) std::swap(u, v);
        t0 = std::max(t0, u);
        t1 = std::min(t1, v);
    }
    return t0 <= t1 ? t0 : 1e30;
}

}  // namespace

Viewer::Viewer(Access& access, SceneFeed& feed) : access_(access), feed_(feed) {
    using K = CommandKind;
    auto known = [this](const std::string& id) {
        const auto& scene = feed_.scene();
        if (!scene.catalog) return fail("precondition_failed", "The ship files are not read yet.");
        if (id.empty() || scene.catalog->ships.contains(id)) return ok();
        std::vector<std::string> names;
        for (const auto& [name, t] : scene.catalog->ships) names.push_back(name);
        Result r = fail("unknown_target", std::format("There is no ship type '{}'.", id), "ship");
        r.error->did_you_mean = closest(id, names);
        return r;
    };
    {
        auto c = access.commands.add<Open>("viewer.open", K::Session, "Opens the ship viewer: one ship to look at from all sides, with its components. The game is paused meanwhile.");
        c.arg("ship", &Open::ship).doc("Folder name in data/ships; empty keeps the last one");
        c.arg("toggle", &Open::toggle).doc("Close it if it is already open");
        c.example({{"ship", "x_wing_t65b"}}).see({"/viewer"}).on_host();
        c.check([known](Context&, const Open& a) { return known(a.ship); });
        c.apply([this](Context&, const Open& a) {
            if (on && a.toggle) { close(); return ok({{"open", false}}); }
            if (!a.ship.empty() && a.ship != type_) { type_ = a.ship; part_.clear(); focus_.reset(); goal_far_ = far_ = 1; group_ = "zones"; }
            if (!on) {
                on = true;
                was_paused_ = feed_.scene().paused;
                if (!was_paused_) access_.submit({{"cmd", "sim.pause"}, {"args", {{"paused", true}}}}, Caller::Player, [](Json) {});
                access_.submit({{"cmd", "ui.close"}, {"args", {{"screen", "hud"}}}}, Caller::Player, [](Json) {});
                access_.submit({{"cmd", "ui.open"}, {"args", {{"screen", "viewer"}}}}, Caller::Player, [](Json) {});
                opened();
            }
            return ok({{"open", true}, {"ship", type_}});
        });
    }
    {
        auto c = access.commands.add<None>("viewer.close", K::Session, "Closes the ship viewer and goes on with the game.");
        c.example(Json::object()).on_host();
        c.apply([this](Context&, const None&) { close(); return ok(); });
    }
    {
        auto c = access.commands.add<SetMode>("viewer.set_mode", K::Session, "Chooses what the viewer shows: the real ship, its components in colours, or the solid shape that is hit and bumped into.");
        c.arg("mode", &SetMode::mode).need().one_of({"real", "components", "solid"});
        c.example({{"mode", "components"}}).on_host();
        c.apply([this](Context&, const SetMode& a) { mode = a.mode == "real" ? Real : a.mode == "components" ? Components : Solid; if (mode != Solid) goal_apart_ = 0; return ok(); });
    }
    {
        auto c = access.commands.add<Apart>("viewer.pull_apart", K::Session, "Pulls the solid shape apart along its components, or puts it together again.");
        c.arg("share", &Apart::share).range(0, 1).doc("How far; leave out to switch");
        c.example({{"share", 0.5}}).on_host();
        c.apply([this](Context&, const Apart& a) { goal_apart_ = a.share.value_or(goal_apart_ > 0 ? 0.f : 0.6f); if (goal_apart_ > 0) mode = Solid; return ok({{"share", goal_apart_}}); });
    }
    {
        auto c = access.commands.add<Select>("viewer.select", K::Session, "Picks a component of the ship in the viewer and shows its values.");
        c.arg("part", &Select::part).doc("Id of a zone, engine, gun or turret; empty picks none");
        c.example({{"part", "bridge"}}).see({"/viewer"}).on_host();
        c.check([this](Context&, const Select& a) {
            const ShipType* t = type();
            if (!t || a.part.empty()) return ok();
            std::vector<std::string> names;
            for (const Part& p : parts(*t)) { if (p.id == a.part) return ok(); names.push_back(p.id); }
            Result r = fail("unknown_target", std::format("{} has no part called '{}'.", t->name, a.part), "part");
            r.error->did_you_mean = closest(a.part, names);
            return r;
        });
        c.apply([this](Context&, const Select& a) {
            part_ = a.part == part_ ? "" : a.part;
            if (const ShipType* t = type()) for (const Part& p : parts(*t)) if (p.id == part_) { group_ = p.group; focus_ = (p.low + p.high) * 0.5f; }
            return ok();
        });
    }
    {
        auto c = access.commands.add<Group>("viewer.list", K::Session, "Chooses which components the viewer lists.");
        c.arg("group", &Group::group).need().one_of({"zones", "engines", "guns", "turrets", "modules"});
        c.example({{"group", "turrets"}}).on_host();
        c.apply([this](Context&, const Group& a) { group_ = a.group; return ok(); });
    }
    {
        auto c = access.commands.add<Turn>("viewer.look", K::Session, "Turns the ship in the viewer.");
        c.arg("az_deg", &Turn::az_deg).doc("0 looks at the bow; positive goes round to starboard");
        c.arg("el_deg", &Turn::el_deg).range(-89, 89);
        c.arg("distance", &Turn::distance).range(0.02, 5).doc("1 shows the whole ship");
        c.example({{"az_deg", 30}, {"el_deg", 20}, {"distance", 0.4}}).on_host();
        c.apply([this](Context&, const Turn& a) { az_ = a.az_deg.value_or(az_); el_ = a.el_deg.value_or(el_); goal_far_ = far_ = a.distance.value_or(goal_far_); return ok(); });
    }
}

void Viewer::close() {
    if (!on) return;
    on = down_ = false;
    access_.submit({{"cmd", "ui.close"}, {"args", {{"screen", "viewer"}}}}, Caller::Player, [](Json) {});
    access_.submit({{"cmd", "ui.open"}, {"args", {{"screen", "hud"}}}}, Caller::Player, [](Json) {});
    if (!was_paused_) access_.submit({{"cmd", "sim.pause"}, {"args", {{"paused", false}}}}, Caller::Player, [](Json) {});
}

const ShipType* Viewer::type() const {
    const auto& c = catalog_ ? catalog_ : feed_.scene().catalog;
    if (!c) return nullptr;
    const auto it = c->ships.find(type_);
    return it == c->ships.end() ? nullptr : &it->second;
}

std::vector<Viewer::Part> Viewer::parts(const ShipType& t) const {
    std::vector<Part> out;
    for (const auto& e : t.engines) {  // the barrel of a main engine; a small box for a thruster
        const float r = e.radius_m > 0 ? e.radius_m : t.length_m * 0.008f, long_ = std::max(e.length_m, r * 1.3f);
        const Vec3 a = e.pos_m - e.axis * (e.thruster ? 0.f : r * 0.4f), b = e.pos_m + e.axis * (e.thruster ? 0.f : long_), side{r, r, r};
        const Vec3 pad = side * (e.thruster ? 1.f : 1.08f) - Vec3{std::abs(e.axis.x), std::abs(e.axis.y), std::abs(e.axis.z)} * (e.thruster ? 0.f : r);
        if (e.thruster) {  // the nozzles of one block share a place
            const std::string base = e.id.substr(0, e.id.rfind('_'));
            if (!out.empty() && out.back().id == base) continue;
            out.push_back({base, "engines", words(base), a - side, a + side});
            continue;
        }
        out.push_back({e.id, "engines", words(e.id), Vec3{std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)} - pad, Vec3{std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)} + pad});
    }
    for (const auto& g : t.guns) {  // from the muzzle back along the barrel
        const float r = t.length_m * 0.02f;
        out.push_back({g.id, "guns", words(g.id), g.pos_m - Vec3{r, r, r}, g.pos_m + Vec3{r, r, t.length_m * 0.46f}});
    }
    for (const auto& m : t.modules) {
        const float r = m.size_m * 0.5f;
        out.push_back({"module_" + m.id, "modules", m.name, m.pos_m - Vec3{r, r, r}, m.pos_m + Vec3{r, r, r}});
    }
    for (const auto& z : t.zones) out.push_back({z.id, "zones", words(z.id), z.low, z.high});
    for (const auto& u : t.turrets) {
        const float r = t.turret_kinds[u.kind].reach_m * 0.6f;
        out.push_back({u.id, "turrets", t.turret_kinds[u.kind].name, u.pos_m - Vec3{r, r, r}, u.pos_m + Vec3{r, r, r}});
    }
    return out;
}

const SceneShip* Viewer::ship(double now) {
    const double dt = std::clamp(now - last_, 0.0, 0.1);
    last_ = now;
    far_ += (goal_far_ - far_) * float(1 - std::exp(-dt * 12));
    apart_ += (goal_apart_ - apart_) * float(1 - std::exp(-dt * 6));
    if (mode != Solid || (std::abs(apart_) < 1e-3f && goal_apart_ == 0)) apart_ = 0;
    refresh();
    const ShipType* t = type();
    if (!t) return nullptr;
    if (shown_.type != t) {
        shown_ = {};
        shown_.path = "viewer";
        shown_.type = t;
        for (u32 i = 0; i < t->turrets.size(); ++i) shown_.turrets.push_back({i, 1, t->turrets[i].heading_deg, std::max(0.f, std::min(60.f, arc_at(t->turrets[i].barrel_free, t->turrets[i].heading_deg)))});
    }
    return &shown_;
}

View Viewer::view() const {
    View v;
    v.fov_deg = 40;
    const ShipType* t = type();
    const float r = t ? t->radius_m : 10;
    const Vec3 out = forward_of(from_yaw_pitch_roll(az_, el_, 0));
    const Vec3 middle = t ? (t->low + t->high) * 0.5f : Vec3{};
    const Vec3 to = middle + (focus_.value_or(middle) - middle) * std::clamp(1.4f - far_, 0.f, 1.f);
    v.pos = to_double(to + out * (r * 2.4f * far_ * (1 + 0.45f * apart_)));
    v.rot = facing(out * -1.f, {0, 1, 0});
    return v;
}

Vec3 Viewer::pulled(u32 zone) const {
    const ShipType* t = type();
    if (!t || zone >= t->zones.size() || apart_ <= 0) return {};
    const Vec3 c = (t->zones[zone].low + t->zones[zone].high) * 0.5f;
    return Vec3{c.x, c.y * 1.6f, c.z} * apart_;
}

void Viewer::table(std::vector<PartBox>& rows, u32& first_zone, u32& first_turret) const {
    rows.clear();
    const ShipType* t = type();
    if (!t) { first_zone = first_turret = 0; return; }
    const auto all = parts(*t);
    const bool picked = !part_.empty();
    const float beat = 0.75f + 0.25f * std::sin(float(std::fmod(last_ * 5, 6.2831853)));
    auto add = [&](const Part& p, Vec3 colour) {
        const bool mine = p.id == part_;
        float cover = mode == Real ? 0.f : mode == Components ? 0.82f : 0.9f;
        if (mine) { cover = mode == Real ? 0.7f * beat : 1.f; colour = mode == Real ? Vec3{1.f, 0.62f, 0.15f} : (colour * 0.4f + Vec3{0.6f, 0.6f, 0.6f}) * (0.9f + 0.6f * beat); }
        else if (picked && mode != Real) colour = colour * 0.4f + Vec3{0.05f, 0.055f, 0.06f};
        rows.push_back({{p.low.x, p.low.y, p.low.z, 0}, {p.high.x, p.high.y, p.high.z, 0}, {colour.x, colour.y, colour.z, cover}});
    };
    u32 n = 0;
    for (const Part& p : all) if (p.group == "engines" || p.group == "guns") add(p, p.group == "guns" ? Vec3{1.f, 0.25f, 0.2f} : p.id.starts_with("rcs") ? Vec3{0.35f, 0.75f, 1.f} : Vec3{1.f, 0.5f, 0.1f});
    for (const Part& p : all) if (p.group == "modules" && (group_ == "modules" || p.id == part_)) add(p, {0.75f, 0.45f, 1.f});  // inside the hull: shown on the plates over them
    first_zone = u32(rows.size());
    for (const Part& p : all) if (p.group == "zones") add(p, hue(n++, 0.75f));
    first_turret = u32(rows.size());
    for (const auto& u : t->turrets) for (const Part& p : all) if (p.id == u.id) { add(p, u.kind % 2 ? Vec3{1.f, 0.2f, 0.45f} : Vec3{1.f, 0.16f, 0.12f}); break; }
}

std::optional<Viewer::Label> Viewer::label() const {
    const ShipType* t = type();
    if (!t || part_.empty()) return std::nullopt;
    for (const Part& p : parts(*t)) {
        if (p.id != part_) continue;
        Vec3 at = (p.low + p.high) * 0.5f;
        for (u32 i = 0; i < t->zones.size(); ++i) if (t->zones[i].id == part_) at = at + pulled(i);
        for (const auto& u : t->turrets) if (u.id == part_) at = at + pulled(u.zone);
        return Label{at, p.title};
    }
    return std::nullopt;
}

void Viewer::click(float x, float y, float width, float height) {
    const ShipType* t = type();
    if (!t || apart_ > 0.02f) return;
    const View v = view();
    const float tan_y = std::tan(v.fov_deg * 0.5f * kRadPerDeg);
    const DVec3 way = to_double(normalized(rotate(v.rot, {(x / width * 2 - 1) * tan_y * width / height, (1 - y / height * 2) * tan_y, -1})));
    const DVec3 to = v.pos + way * double(t->radius_m * 20);
    double nearest = 1e30;
    std::string found;
    if (const auto hull = t->shape.first(v.pos, to)) { nearest = hull->when * t->radius_m * 20; found = t->zones[hull->zone].id; }
    for (const auto& u : t->turrets) {
        const TurretKind& k = t->turret_kinds[u.kind];
        const DQuat turn = normalized(to_double(turret_rotation(u.up, u.heading_deg)));
        const DVec3 a = rotate(conjugate(turn), v.pos - to_double(u.pos_m)), b = rotate(conjugate(turn), to - to_double(u.pos_m));
        for (const HitShape* shape : {&k.shape, &k.guns}) if (const auto hit = shape->empty() ? std::nullopt : shape->first(a, b); hit && hit->when * t->radius_m * 20 < nearest) { nearest = hit->when * t->radius_m * 20; found = u.id; }
    }
    // Engines and guns are inside the hull's shape: the box that holds the point that was hit.
    if (!found.empty()) {
        const DVec3 at = v.pos + way * nearest;
        for (const Part& p : parts(*t))
            if ((p.group == "engines" || p.group == "guns") && meets(at, way * -1.0, p.low, p.high) < 1e-6) { found = p.id; break; }
    }
    part_ = found == part_ ? "" : found;
    for (const Part& p : parts(*t)) if (p.id == part_) { group_ = p.group; focus_ = (p.low + p.high) * 0.5f; }
}

void Viewer::feed(const InputEvent& e, float width, float height) {
    switch (e.kind) {
        case InputEvent::MousePlace:
            if (down_) {
                moved_ += std::abs(e.x - x_) + std::abs(e.y - y_);
                az_ = std::fmod(az_ - (e.x - x_) * 0.25f, 360.f);
                el_ = std::clamp(el_ + (e.y - y_) * 0.2f, -89.f, 89.f);
            }
            x_ = e.x;
            y_ = e.y;
            break;
        case InputEvent::Button:
            if (e.code != 0) break;
            if (e.down) { down_ = true; moved_ = 0; }
            else { if (down_ && moved_ < 6) click(x_, y_, width, height); down_ = false; }
            break;
        case InputEvent::Wheel: goal_far_ = std::clamp(goal_far_ * std::pow(0.85f, e.y), 0.02f, 3.f); break;
        case InputEvent::Focus: down_ = false; break;
        default: break;
    }
}

void Viewer::refresh() {
    const auto& fresh = feed_.scene().catalog;
    if (!fresh || fresh == catalog_) return;
    catalog_ = fresh;
    shown_ = {};
    sent_.clear();
}

void Viewer::publish() {
    refresh();
    const ShipType* t = type();
    if (!t) return;
    Json j = {{"open", on}, {"ship", type_}, {"name", t->name}, {"mode", kModes[mode]}, {"apart", goal_apart_ > 0}, {"group", group_}, {"part", part_}};
    const std::string now = j.dump();
    if (now == sent_) return;
    sent_ = now;
    j["ships"] = Json::array();
    for (const auto& [id, s] : catalog_->ships) j["ships"].push_back({{"id", id}, {"name", s.name}, {"on", id == type_}});
    auto row = [](std::string k, std::string v) { return Json{{"k", std::move(k)}, {"v", std::move(v)}}; };
    std::map<std::string, float> made_of;  // by structure; the most common one names the ship's armour
    for (const auto& z : t->zones) made_of[catalog_->material(z.material).name] += z.structure;
    const std::string main_material = made_of.empty() ? "" : std::ranges::max_element(made_of, {}, [](const auto& m) { return m.second; })->first;
    j["facts"] = Json::array({row("Size", std::format("{:g} x {:g} x {:g} m", t->length_m, t->width_m, t->height_m)), row("Hull", number(t->hull_structure)), row("Armour", std::format("{:g} mm {}", t->armour_mm, main_material))});
    if (t->shield.strength > 0) j["facts"].push_back(row("Shield", std::format("{} on {} side{}", number(t->shield.strength), t->shield.facings, t->shield.facings == 1 ? "" : "s") + (t->shield.layers > 1 ? std::format(", {} layers", t->shield.layers) : "")));
    std::string sides;
    for (u32 i = 0; i < 6; ++i) if (t->side_power[i] != 1) sides += std::format("{}{} x{:g}", sides.empty() ? "" : ", ", kSides[i], t->side_power[i]);
    if (!sides.empty()) j["facts"].push_back(row("Shield sides", sides));
    if (t->mass_kg > 0) j["facts"].push_back(row("Mass", number(t->mass_kg / 1000) + " t"));
    if (t->handling) j["facts"].push_back(row("Top speed", std::format("{:g} m/s", t->handling->speed_limit_mps)));
    else j["facts"].push_back(row("Flying", "no engines in its file yet"));
    const Json model = model_facts(type_);
    if (model.contains("triangles")) j["facts"].push_back(row("Model", number(model["triangles"]) + " triangles"));
    j["facts"].push_back(row("Solid shape", std::format("{} bodies", t->bodies.size())));
    if (t->fit.is_object() && t->fit.contains("model")) j["facts"].push_back(row("Fits the model", std::format("within {:.2g} m (95%)", t->fit["model"].value("p95_m", 0.0))));
    const auto all = parts(*t);
    std::map<std::string, int> count;
    for (const Part& p : all) ++count[p.group];
    j["groups"] = Json::array();
    for (const auto& [id, title] : {std::pair{"zones", "Hull"}, {"turrets", "Turrets"}, {"engines", "Engines"}, {"guns", "Guns"}, {"modules", "Inside"}})
        if (count[id]) j["groups"].push_back({{"id", id}, {"title", std::format("{} {}", title, count[id])}, {"on", group_ == id}});
    j["parts"] = Json::array();
    u32 n = 0;
    for (const Part& p : all) {
        const Vec3 colour = p.group == "zones" ? hue(n++, 0.95f) : p.group == "turrets" ? Vec3{1.f, 0.3f, 0.3f} : p.group == "guns" ? Vec3{1.f, 0.35f, 0.3f} : p.group == "modules" ? Vec3{0.75f, 0.45f, 1.f} : p.id.starts_with("rcs") ? Vec3{0.35f, 0.75f, 1.f} : Vec3{1.f, 0.55f, 0.15f};
        if (p.group == group_) j["parts"].push_back({{"id", p.id}, {"title", p.group == "turrets" ? p.title + " " + p.id.substr(p.id.rfind('_') + 1) : p.title}, {"colour", hex(colour)}, {"on", p.id == part_}});
    }
    j["about"] = Json::array();
    j["about_title"] = "";
    for (const Part& p : all) {
        if (p.id != part_) continue;
        j["about_title"] = p.title;
        auto& about = j["about"];
        about.push_back(row("Part id", p.id));
        for (const auto& z : t->zones) if (z.id == p.id) {
            about.push_back(row("Structure", number(z.structure)));
            const Material& m = catalog_->material(z.material);
            about.push_back(row("Armour", std::format("{:g} mm {}", t->armour_mm * z.armour, m.name)));
            std::string takes;
            for (u32 i = 0; i < m.takes.size(); ++i) if (m.takes[i] != 1) takes += std::format("{}{} x{:g}", takes.empty() ? "" : ", ", kTypes[i], m.takes[i]);
            if (!takes.empty()) about.push_back(row("Harm by type", takes));
            if (z.damage != 1) about.push_back(row("Harm taken", std::format("x{:g}", z.damage)));
            if (z.faces) {
                std::string from;
                for (u32 i = 0; i < 6; ++i) if (z.faces >> i & 1) from += (from.empty() ? "" : ", ") + std::string(kSides[i]);
                about.push_back(row("Reinforced", std::format("{}: armour x{:g}, harm x{:g}", from, z.face_armour, z.face_damage)));
            }
            if (z.mass_kg > 0) about.push_back(row("Mass", number(z.mass_kg / 1000) + " t"));
            if (!z.holds.empty()) about.push_back(row("Holds", z.holds));
            int standing = 0;
            for (const auto& u : t->turrets) standing += t->zones[u.zone].id == z.id;
            if (standing) about.push_back(row("Turrets on it", std::format("{}", standing)));
            const Vec3 s = z.high - z.low;
            about.push_back(row("Block", std::format("{:.3g} x {:.3g} x {:.3g} m", s.z, s.x, s.y)));
        }
        for (const auto& m : t->modules) if ("module_" + m.id == p.id) {
            about.push_back(row("Health", number(m.hp)));
            about.push_back(row("Inside", words(t->zones[m.zone].id)));
            if (m.kind == ModuleKind::ShieldProjector) {
                std::string over;
                for (u32 i = 0; i < 6; ++i) if (m.covers >> i & 1) over += (over.empty() ? "" : ", ") + std::string(kSides[i]);
                about.push_back(row("Shield", std::format("+{:g}% on {}", m.boost * 100, m.covers == 63 ? "every side" : over)));
            }
            if (m.explodes > 0) about.push_back(row("Explodes", std::format("{:g}% of the hull within {:g} m", m.explodes * 100, m.blast_radius_m)));
        }
        for (const auto& u : t->turrets) if (u.id == p.id) {
            const TurretKind& k = t->turret_kinds[u.kind];
            about.push_back(row("Health", number(k.hp)));
            if (const WeaponType* w = feed_.scene().catalog ? feed_.scene().catalog->weapon(k.weapon) : nullptr) {
                about.push_back(row("Weapon", k.muzzles.size() > 1 ? std::format("{} x {}", k.muzzles.size(), w->name) : w->name));
                about.push_back(row("Turns", std::format("{:g}\u00b0/s", k.turn_dps)));
                about.push_back(row("Reloads in", std::format("{:g} s", w->interval_s)));
                const auto free = std::ranges::count_if(u.shot_free, [](i8 q) { return q <= 10; });
                about.push_back(row("Can fire level over", std::format("{:.0f}\u00b0", 360.0 * double(free) / kArcSteps)));
            }
            about.push_back(row("Stands on", words(t->zones[u.zone].id)));
            about.push_back(row("Destroyed by", "hits on it, blasts near it, or losing the hull under it"));
        }
        for (const auto& e : t->engines) if (e.id == p.id || (e.thruster && e.id.substr(0, e.id.rfind('_')) == p.id)) {
            about.push_back(row(e.thruster ? "Pushes " + e.id.substr(e.id.rfind('_') + 1) : "Thrust", number(e.force_max_n / 1000) + " kN"));
            if (e.gimbal_deg > 0) about.push_back(row("Swings", std::format("{:g} degrees", e.gimbal_deg)));
            if (!e.thruster) about.push_back(row("Health", number(t->engine_hp)));
        }
        for (const auto& g : t->guns) if (g.id == p.id) {
            const WeaponType* w = catalog_->weapon(g.weapon);
            about.push_back(row("Weapon", w ? w->name : g.weapon));
            about.push_back(row("Health", number(t->gun_hp)));
        }
        break;
    }
    access_.publish("/viewer", std::move(j));
}

}  // namespace ssg
