#include "sim/catalog.h"
#include "base/files.h"
#include "sim/allocator.h"
#include "sim/motion.h"

namespace ssg {
namespace {

// Walks one JSON object and remembers which fields were read, so that the rest can be reported as mistakes.
struct Reader {
    const Json* j;
    std::string file, path;
    std::vector<Error>* errors;
    std::set<std::string> known;

    Reader(const Json& json, std::string f, std::string p, std::vector<Error>& e) : j(&json), file(std::move(f)), path(std::move(p)), errors(&e) {
        if (!json.is_object()) { report("E002", "", "should be an object", json); static const Json none = Json::object(); j = &none; }
    }
    std::string at(const std::string& key) const { return path.empty() ? key : key.empty() ? path : path + "." + key; }
    void report(const char* code, const std::string& key, const std::string& what, const Json& value = nullptr) const {
        Error e{"bad_data", std::format("{} {} {}{} {}.", code, file, at(key), value.is_null() ? "" : " = " + value.dump(), what), {}, {}, {}, {}};
        e.detail = {{"rule", code}, {"file", file}, {"path", at(key)}};
        errors->push_back(std::move(e));
    }
    const Json* get(const std::string& key, bool need = false) {
        known.insert(key);
        const auto it = j->find(key);
        if (it != j->end()) return &*it;
        if (need) report("E002", key, "is missing");
        return nullptr;
    }
    double number(const std::string& key, std::optional<double> otherwise = {}, double low = -1e30, double high = 1e30) {
        const Json* v = get(key, !otherwise);
        if (!v) return otherwise.value_or(0);
        if (!v->is_number()) { report("E002", key, "should be a number", *v); return 0; }
        const double x = v->get<double>();
        if (!(x >= low && x <= high)) report("E002", key, std::format("should be from {} to {}", low, high), *v);
        return x;
    }
    std::string text(const std::string& key, bool need = true) {
        const Json* v = get(key, need);
        if (!v) return {};
        if (!v->is_string()) { report("E002", key, "should be text", *v); return {}; }
        return *v;
    }
    std::vector<std::string> texts(const std::string& key) {
        const Json* v = get(key);
        std::vector<std::string> out;
        if (!v) return out;
        if (!v->is_array()) { report("E002", key, "should be a list of texts", *v); return out; }
        for (const auto& i : *v) if (i.is_string()) out.push_back(i); else report("E002", key, "should be a list of texts", *v);
        return out;
    }
    Reader inside(const std::string& key, bool need = true) {
        static const Json none = Json::object();
        const Json* v = get(key, need);
        return Reader(v ? *v : none, file, at(key), *errors);
    }
    Vec3 point(const std::string& key, bool size = false) {  // {right_m, up_m, fwd_m} into engine axes
        Reader r = inside(key);
        const Vec3 p{float(r.number("right_m")), float(r.number("up_m")), float(r.number("fwd_m"))};
        r.finish();
        return {p.x, p.y, size ? p.z : -p.z};
    }
    void finish() const {
        for (const auto& [key, v] : j->items()) {
            if (known.contains(key) || key == "note") continue;
            const auto near = closest(key, {known.begin(), known.end()}, 1);
            report("E002", key, near.empty() ? "is not a known field" : std::format("is not a known field. Did you mean {}?", near[0]));
        }
    }
};

const std::map<std::string, Vec3> kDirections{{"up", {0, 1, 0}}, {"down", {0, -1, 0}}, {"right", {1, 0, 0}}, {"left", {-1, 0, 0}}, {"fwd", {0, 0, -1}}, {"aft", {0, 0, 1}}};

constexpr const char* kSideNames[6]{"fore", "aft", "port", "starboard", "dorsal", "ventral"};
constexpr const char* kModuleKinds[4]{"shield_projector", "reactor", "magazine", "bridge"};

// A part and its mirror images, with stable names: _s and _p for starboard and port, then _d and _v for dorsal and ventral.
struct Copy { std::string suffix; Vec3 flip; };
std::vector<Copy> copies(Reader& r, Vec3 at) {
    bool right = false, up = false;
    for (const auto& m : r.texts("mirror")) {
        if (m == "right") right = true;
        else if (m == "up") up = true;
        else r.report("E002", "mirror", "may only hold right and up", m);
    }
    std::vector<Copy> out;
    for (const float x : right ? std::vector{1.f, -1.f} : std::vector{1.f})
        for (const float y : up ? std::vector{1.f, -1.f} : std::vector{1.f})
            out.push_back({std::string(right ? (at.x * x >= 0 ? "_s" : "_p") : "") + (up ? (at.y * y >= 0 ? "_d" : "_v") : ""), {x, y, 1}});
    return out;
}
Vec3 flipped(Vec3 v, Vec3 f) { return {v.x * f.x, v.y * f.y, v.z * f.z}; }

struct Build {
    ShipType t;
    std::vector<Error> errors;
    const std::map<std::string, WeaponType>* weapons{};
    const std::map<std::string, Material>* materials{};

    std::optional<Json> parse(const std::string& file, const std::string& text) {
        try {
            return Json::parse(text, nullptr, true, true);
        } catch (const nlohmann::json::parse_error& e) {
            const size_t at = std::min(e.byte, text.size());
            const auto line = 1 + std::count(text.begin(), text.begin() + std::ptrdiff_t(at), '\n');
            Error x{"bad_data", std::format("E001 {}:{}: not valid JSON.", file, line), {}, {}, {}, {}};
            x.detail = {{"rule", "E001"}, {"file", file}, {"line", line}, {"reason", e.what()}};
            errors.push_back(std::move(x));
            return std::nullopt;
        }
    }

    void layout(const Json& j, const std::string& file) {
        Reader r(j, file, "", errors);
        if (r.text("id") != t.id) r.report("E002", "id", "should be the same as its folder name");
        t.name = r.text("name");
        {
            Reader d = r.inside("dimensions");
            t.length_m = float(d.number("length_m", {}, 0.1));
            t.width_m = float(d.number("width_m", {}, 0.1));
            t.height_m = float(d.number("height_m", {}, 0.1));
        }
        t.hull_structure = float(r.number("hull_structure", {}, 1e-6));
        t.armour_mm = float(r.number("armour_mm", 0, 0));
        t.caution = float(r.number("caution", 1, 0, 10));
        if (r.get("shield")) {
            Reader s = r.inside("shield");
            t.shield.facings = u32(s.number("facings", {}, 1, 6));
            t.shield.strength = float(s.number("strength", {}, 0));
            t.shield.recharge_per_s = float(s.number("recharge_per_s", {}, 0));
            t.shield.delay_s = float(s.number("delay_s", {}, 0));
            t.shield.per_m2 = float(s.number("per_m2", {}, 1e-3));
            t.shield.layers = u32(s.number("layers", 1, 1, kMostLayers));
            const float alone = float(s.number("without_projectors", 1, 0, 10));
            for (u32 i = 0; i < 6; ++i) t.shield.*Shield::kPower[i] = alone;
            if (s.get("sides")) {  // stronger and weaker sides
                Reader sides = s.inside("sides");
                for (u32 i = 0; i < 6; ++i) t.side_power[i] = float(sides.number(kSideNames[i], 1, 0.01, 100));
                sides.finish();
            }
            s.finish();
        }
        if (r.get("parts")) {
            Reader p = r.inside("parts");
            t.engine_hp = float(p.number("engine_hp", {}, 0.1));
            t.gun_hp = float(p.number("gun_hp", {}, 0.1));
            p.finish();
        }
        if (const Json* kinds = r.get("turrets")) {
            if (!kinds->is_object()) r.report("E002", "turrets", "should name kinds of turret");
            else for (const auto& [name, v] : kinds->items()) {
                Reader k(v, file, "turrets." + name, errors);
                TurretKind one;
                one.id = name;
                one.name = k.text("name");
                one.hp = float(k.number("hp", {}, 0.1));
                if (k.get("weapon")) {
                    one.weapon = k.text("weapon");
                    if (weapons && !weapons->contains(one.weapon)) k.report("E102", "weapon", std::format("is {}, which is not in data/weapons.json", one.weapon));
                }
                one.turn_dps = float(k.number("turn_dps", 20, 0.1, 720));
                one.turn_dps2 = float(k.number("turn_dps2", 30, 0.1, 5000));
                one.raise_dps = float(k.number("raise_dps", 15, 0.1, 720));
                if (k.get("tighten_s")) one.own_tighten_s = float(k.number("tighten_s", {}, 0.1, 1000));
                if (k.get("role")) one.own_role = k.text("role");
                if (k.get("tighten_to")) one.own_tighten_to = float(k.number("tighten_to", {}, 0, 1));
                one.lowest_deg = float(k.number("lowest_deg", -5, -30, 30));
                one.highest_deg = float(k.number("highest_deg", 80, 10, 89));
                k.finish();
                t.turret_kinds.push_back(std::move(one));
            }
        }
        const std::string material = r.get("material") ? r.text("material") : "";
        const Json* zones = r.get("zones", true);
        if (!zones || !zones->is_array() || zones->empty()) { r.report("E002", "zones", "should be a list with at least one zone"); return; }
        for (size_t i = 0; i < zones->size(); ++i) {
            Reader z((*zones)[i], file, std::format("zones[{}]", i), errors);
            ZoneBox b;
            b.id = z.text("id");
            if (const Json* h = z.get("holds"); h && h->is_string()) b.holds = h->get<std::string>();
            z.path = "zones." + b.id;
            b.apart = z.texts("apart");
            auto span = [&](const char* key, float& low, float& high) {
                const Json* v = z.get(key, true);
                if (!v) return;
                if (!v->is_array() || v->size() != 2 || !(*v)[0].is_number() || !(*v)[1].is_number() || (*v)[0].get<double>() >= (*v)[1].get<double>()) { z.report("E002", key, "should be [from, to], smaller first", *v); return; }
                low = (*v)[0].get<float>();
                high = (*v)[1].get<float>();
            };
            float from = 0, to = 0;
            span("right_m", b.low.x, b.high.x);
            span("up_m", b.low.y, b.high.y);
            span("fwd_m", from, to);
            b.low.z = -to;
            b.high.z = -from;
            b.strength = float(z.number("strength", 1, 0.01, 100));
            b.material = z.get("material") ? z.text("material") : material;
            if (!b.material.empty() && materials && !materials->contains(b.material)) z.report("E102", "material", std::format("is {}, which is not in data/materials.json", b.material));
            b.armour = float(z.number("armour", 1, 0, 100));
            b.damage = float(z.number("damage", 1, 0, 100));
            if (z.get("reinforced")) {
                Reader f = z.inside("reinforced");
                for (const auto& name : f.texts("faces")) {
                    const auto at = std::ranges::find_if(kFaces, [&](const auto& k) { return name == k.first; });
                    if (at == kFaces.end()) f.report("E002", "faces", "may hold fwd, aft, left, right, up and down", name); else b.faces |= 1u << (at - kFaces.begin());
                }
                b.face_armour = float(f.number("armour", 1, 0, 100));
                b.face_damage = float(f.number("damage", 1, 0, 100));
                f.finish();
            }
            const Vec3 mid = (b.low + b.high) * 0.5f;
            for (const auto& c : copies(z, mid)) {
                ZoneBox m = b;
                m.id = b.id + c.suffix;
                if (c.flip.x < 0) { m.low.x = -b.high.x; m.high.x = -b.low.x; m.faces = (b.faces & ~12u) | (b.faces & 4) << 1 | (b.faces & 8) >> 1; }
                if (c.flip.y < 0) { m.low.y = -b.high.y; m.high.y = -b.low.y; m.faces = (m.faces & ~48u) | (m.faces & 16) << 1 | (m.faces & 32) >> 1; }
                t.zones.push_back(m);
            }
        }
        if (t.zones.size() > ZoneSet::kMost) r.report("E002", "zones", std::format("may be at most {} with their mirror images", ZoneSet::kMost));
        doors(r);
        if (const Json* list = r.get("modules")) for (size_t i = 0; list->is_array() && i < list->size(); ++i) {
            Reader m((*list)[i], file, std::format("modules[{}]", i), errors);
            ModuleType one;
            one.id = m.text("id");
            m.path = "modules." + one.id;
            one.name = m.text("name");
            const std::string kind = m.text("kind"), zone = m.text("zone");
            const auto k = std::ranges::find_if(kModuleKinds, [&](const char* n) { return kind == n; });
            if (k == std::end(kModuleKinds)) m.report("E002", "kind", "should be shield_projector, reactor, magazine or bridge", kind); else one.kind = ModuleKind(k - kModuleKinds);
            const auto z = std::ranges::find(t.zones, zone, &ZoneBox::id);
            if (z == t.zones.end()) { m.report("E102", "zone", std::format("is {}, which is not one of the zones", zone)); continue; }
            one.zone = u32(z - t.zones.begin());
            one.pos_m = m.get("at") ? m.point("at") : (z->low + z->high) * 0.5f;
            one.hp = float(m.number("hp", {}, 0.1));
            const Vec3 room = z->high - z->low;
            one.size_m = float(m.number("size_m", 0.5 * std::min({room.x, room.y, room.z}), 0.01));
            if (one.kind == ModuleKind::ShieldProjector) {
                one.boost = float(m.number("boost", {}, 0, 100));
                for (const auto& side : m.texts("covers")) {
                    const auto at = std::ranges::find_if(kSideNames, [&](const char* n) { return side == n; });
                    if (at == std::end(kSideNames)) m.report("E002", "covers", "may hold fore, aft, port, starboard, dorsal and ventral", side); else one.covers |= 1u << (at - kSideNames);
                }
                if (!one.covers) one.covers = 63;
            }
            one.explodes = float(m.number("explodes", 0, 0, 10));
            one.blast_radius_m = float(m.number("blast_radius_m", t.length_m * 0.15, 0.1));
            m.finish();
            t.modules.push_back(std::move(one));
        }
        // The hull number is what loses the ship; the zones together hold more. Half goes by size, half is shared equally.
        double total = 0, weight = 0;
        auto volume = [](const ZoneBox& b) { const Vec3 s = b.high - b.low; return double(s.x) * s.y * s.z; };
        for (const auto& b : t.zones) { total += volume(b) * b.strength; weight += b.strength; }
        for (auto& b : t.zones) b.structure = float(t.hull_structure / 0.6 * (0.5 * volume(b) * b.strength / total + 0.5 * b.strength / weight));
        join();
        box_skin();
    }

    void doors(Reader& r) {
        const Json* list = r.get("doors");
        if (!list) return;
        if (!list->is_array() || list->size() > kMostDoors) { r.report("E002", "doors", std::format("should be a list of at most {}", kMostDoors)); return; }
        for (const auto& own : *list) {
            Reader d(own, r.file, "doors", errors);
            DoorType one;
            one.id = d.text("id");
            d.path = "doors." + one.id;
            one.hangar_id = d.text("hangar", false);
            one.tubes_id = d.text("tubes", false);
            if (one.hangar_id.empty() == one.tubes_id.empty()) d.report("E002", "hangar", "or \"tubes\" is needed, and only one of them: what the door belongs to");
            const std::string zone = d.text("zone"), on = d.text("on", false);
            const auto z = std::ranges::find(t.zones, zone, &ZoneBox::id);
            if (z == t.zones.end()) d.report("E102", "zone", std::format("is {}, which is not one of the zones", zone)); else one.zone = u32(z - t.zones.begin());
            if (std::ranges::any_of(t.doors, [&](const DoorType& o) { return o.zone == one.zone; })) d.report("E002", "zone", "belongs to another door already", zone);
            if (!on.empty()) {
                const auto o = std::ranges::find(t.doors, on, &DoorType::id);
                if (o == t.doors.end()) d.report("E102", "on", std::format("is {}, which is not a door listed before it", on)); else one.on = i32(o - t.doors.begin());
            }
            if (const Json* h = d.get("hatch")) one.hatch = h->is_boolean() && h->get<bool>();
            if (d.get("pivot")) one.pivot = d.point("pivot");
            if (d.get("slide")) one.slide = d.point("slide");
            one.swing_deg = float(d.number("swing_deg", 0, -180, 180));
            if (d.get("axis")) {
                const Json& axis = *d.get("axis");
                if (axis.is_array() && axis.size() == 3 && std::ranges::all_of(axis, [](const Json& n) { return n.is_number(); }) && length(Vec3{axis[0], axis[1], axis[2]}) > 0.1f) one.axis = normalized(Vec3{axis[0], axis[1], -axis[2].get<float>()});
                else {
                    const auto way = axis.is_string() ? kDirections.find(axis.get<std::string>()) : kDirections.end();
                    if (way == kDirections.end()) d.report("E002", "axis", "should be up, down, left, right, fwd or aft, or a direction such as [0.3, 0, 0.9]: right, up, fwd", axis); else one.axis = way->second;
                }
            }
            d.finish();
            t.doors.push_back(std::move(one));
        }
    }

    // Zones hold on to the ones they touch. Any that would hang in the air is tied to the nearest.
    void join() {
        const float slack = t.length_m * 0.006f;
        auto gap = [&](const ZoneBox& a, const ZoneBox& b) {
            const Vec3 d{std::max(a.low.x, b.low.x) - std::min(a.high.x, b.high.x), std::max(a.low.y, b.low.y) - std::min(a.high.y, b.high.y), std::max(a.low.z, b.low.z) - std::min(a.high.z, b.high.z)};
            const Vec3 far{std::max(0.f, d.x), std::max(0.f, d.y), std::max(0.f, d.z)};
            return std::pair{length(far), int(d.x < -slack) + int(d.y < -slack) + int(d.z < -slack)};  // how far apart, and along how many axes they lie side by side
        };
        const u32 n = u32(t.zones.size());
        std::vector<u32> group(n);
        for (u32 i = 0; i < n; ++i) group[i] = i;
        auto root = [&](u32 i) { while (group[i] != i) i = group[i]; return i; };
        for (u32 i = 0; i < n; ++i) for (u32 j = i + 1; j < n; ++j)
            if (auto split = [&](const ZoneBox& a, const ZoneBox& b) { return std::ranges::any_of(a.apart, [&](const std::string& s) { return b.id == s || base_name(b.id) == s; }); }; split(t.zones[i], t.zones[j]) || split(t.zones[j], t.zones[i])) continue;
            else if (const auto [far, along] = gap(t.zones[i], t.zones[j]); far <= slack && along >= 2) { t.joints.push_back({i, j}); group[std::max(root(i), root(j))] = std::min(root(i), root(j)); }
        for (;;) {
            Joint best;
            float nearest = 1e30f;
            for (u32 i = 0; i < n; ++i) for (u32 j = i + 1; j < n; ++j) if (root(i) != root(j)) if (const float far = gap(t.zones[i], t.zones[j]).first; far < nearest) { nearest = far; best = {i, j}; }
            if (nearest > 1e29f) break;
            t.joints.push_back(best);
            group[std::max(root(best.a), root(best.b))] = std::min(root(best.a), root(best.b));
        }
    }

    void box_skin() {
        static constexpr int f[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 7, 5}, {4, 6, 7}, {0, 5, 1}, {0, 4, 5}, {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 5, 7}, {1, 7, 3}};
        for (u32 z = 0; z < t.zones.size(); ++z) {
            const ZoneBox& b = t.zones[z];
            Vec3 c[8];
            for (int i = 0; i < 8; ++i) c[i] = {i & 1 ? b.high.x : b.low.x, i & 2 ? b.high.y : b.low.y, i & 4 ? b.high.z : b.low.z};
            for (const auto& k : f) t.shape.add(c[k[0]], c[k[1]], c[k[2]], z);
            t.bodies.push_back({z, {c, c + 8}});
        }
    }
    void measure() {
        std::vector<std::pair<Vec3, Vec3>> boxes;
        for (const ZoneBox& b : t.zones) boxes.emplace_back(b.low, b.high);
        for (const DoorType& d : t.doors) boxes[d.zone] = {{1e9f, 1e9f, 1e9f}, {1e9f, 1e9f, 1e9f}};  // nothing of the hull itself belongs to a door
        t.shape.build(std::move(boxes));
        t.radius_m = 0;
        t.low = {1e30f, 1e30f, 1e30f};
        t.high = t.low * -1.f;
        std::vector<const SolidBody*> outside;
        for (const auto& b : t.bodies) outside.push_back(&b);
        for (const auto& d : t.doors) for (const auto& b : d.bodies) outside.push_back(&b);
        for (const SolidBody* b : outside)
            for (const Vec3& p : b->points) {
                t.radius_m = std::max(t.radius_m, length(p));
                t.low = {std::min(t.low.x, p.x), std::min(t.low.y, p.y), std::min(t.low.z, p.z)};
                t.high = {std::max(t.high.x, p.x), std::max(t.high.y, p.y), std::max(t.high.z, p.z)};
            }
        for (const auto& u : t.turrets) t.radius_m = std::max(t.radius_m, length(u.pos_m) + t.turret_kinds[u.kind].reach_m);
        t.outermost.clear();
        constexpr int kWays = 400;
        for (int i = 0; i < kWays; ++i) {
            const float y = 1 - 2 * (float(i) + 0.5f) / kWays, r = std::sqrt(1 - y * y), a = float(i) * 2.399963f;
            const Vec3 way{r * std::cos(a), y, r * std::sin(a)};
            Vec3 best;
            float far = -1e30f;
            for (const SolidBody* b : outside) for (const Vec3& p : b->points) if (const float d = dot(p, way); d > far) { far = d; best = p; }
            if (std::ranges::none_of(t.outermost, [&](const Vec3& p) { return length(p - best) < 1e-4f * t.length_m; })) t.outermost.push_back(best);
        }
    }

    // The solid shape and the places of the turrets, made together with the detailed model. In engine axes.
    void shape(const Json& j, const std::string& file) {
        Reader r(j, file, "", errors);
        r.get("made_by");
        if (const Json* f = r.get("fit")) t.fit = *f;
        const Json *pieces = r.get("pieces", true), *kinds = r.get("turret_shapes"), *barrels = r.get("turret_guns"), *turrets = r.get("turrets"), *leaves = r.get("doors");
        r.finish();
        if (!pieces) return;
        auto body = [](const Json& b, u32 zone, HitShape& to) {
            SolidBody out{zone, {}};
            for (const auto& p : b.at("points")) out.points.push_back({p.at(0).get<float>(), p.at(1).get<float>(), p.at(2).get<float>()});
            for (const auto& i : b.at("faces")) to.add(out.points.at(i.at(0).get<size_t>()), out.points.at(i.at(1).get<size_t>()), out.points.at(i.at(2).get<size_t>()), zone);
            return out;
        };
        try {
            t.shape = {};
            t.bodies.clear();
            for (const auto& p : *pieces) {
                const std::string name = p.at("zone");
                const auto z = std::ranges::find(t.zones, name, &ZoneBox::id);
                if (z == t.zones.end()) { r.report("E102", "pieces", std::format("names the zone {}, which is not in layout.json. Build the model again with tools/models.ps1 {}", name, t.id)); return; }
                t.bodies.push_back(body(p, u32(z - t.zones.begin()), t.shape));
            }
            for (auto& d : t.doors) {
                if (!leaves || !leaves->contains(d.id)) { r.report("E102", "doors", std::format("has no {}, which layout.json names. Build the model again with tools/models.ps1 {}", d.id, t.id)); return; }
                for (const auto& p : (*leaves)[d.id]) d.bodies.push_back(body(p, d.zone, d.shape));
                d.shape.build();
            }
            if (!turrets) return;
            for (auto& k : t.turret_kinds) {
                if (!kinds || !kinds->contains(k.id)) { r.report("E102", "turret_shapes", std::format("has no {}, which layout.json names", k.id)); return; }
                for (const auto& p : (*kinds)[k.id]) {
                    k.house.push_back(body(p, 0, k.shape));
                    for (const Vec3& q : k.house.back().points) k.reach_m = std::max(k.reach_m, length(q));
                }
                k.shape.build();
                if (barrels && barrels->contains(k.id)) {
                    const Json& g = (*barrels)[k.id];
                    auto vec = [](const Json& v) { return Vec3{v.at(0).get<float>(), v.at(1).get<float>(), v.at(2).get<float>()}; };
                    k.pivot = vec(g.at("pivot"));
                    for (const auto& m : g.at("muzzles")) { k.muzzles.push_back(vec(m)); k.reach_m = std::max(k.reach_m, length(k.muzzles.back())); }
                    for (const auto& p : g.at("bodies")) body(p, 0, k.guns);
                    k.guns.build();
                }
                if (!k.weapon.empty() && k.muzzles.empty()) { r.report("E102", "turret_guns", std::format("has no barrels for {}, which has a weapon. Build the model again with tools/models.ps1 {}", k.id, t.id)); return; }
            }
            for (const auto& u : *turrets) {
                const std::string kind = u.at("kind");
                const auto k = std::ranges::find(t.turret_kinds, kind, &TurretKind::id);
                if (k == t.turret_kinds.end()) { r.report("E102", "turrets", std::format("uses the kind {}, which layout.json does not name", kind)); return; }
                auto vec = [&](const char* key) { const Json& v = u.at(key); return Vec3{v.at(0).get<float>(), v.at(1).get<float>(), v.at(2).get<float>()}; };
                TurretType one{u.at("id"), u32(k - t.turret_kinds.begin()), 0, vec("at"), normalized(vec("up")), u.value("heading_deg", 0.f), {}, {}};
                for (const auto& [name, to] : {std::pair{"shot_free", &one.shot_free}, std::pair{"barrel_free", &one.barrel_free}}) {
                    to->fill(-90);
                    if (u.contains(name)) for (size_t i = 0; i < kArcSteps; ++i) (*to)[i] = u[name].at(i).get<i8>();
                }
                // It stands on the zone just below its foot.
                const Vec3 foot = one.pos_m - one.up * (t.length_m * 0.002f);
                float nearest = 1e30f;
                for (u32 i = 0; i < t.zones.size(); ++i) {
                    if (t.door_in(i)) continue;
                    const Vec3 a = t.zones[i].low - foot, b = foot - t.zones[i].high;
                    const float d = length(Vec3{std::max({a.x, b.x, 0.f}), std::max({a.y, b.y, 0.f}), std::max({a.z, b.z, 0.f})});
                    if (d < nearest) { nearest = d; one.zone = i; }
                }
                t.turrets.push_back(one);
            }
        } catch (const std::exception& e) { r.report("E002", "", std::format("is not a shape this version can read: {}", e.what())); }
    }

    void ship(const Json& j, const std::string& file) {
        Reader r(j, file, "", errors);
        if (r.number("format_version", {}) != 1) r.report("E002", "format_version", "should be 1");
        if (r.text("id") != t.id) r.report("E002", "id", "should be the same as its folder name");
        t.name = r.text("name");
        t.ship_class = r.text("class", false);
        for (const char* later : {"setting", "layout", "sources", "provenance"}) r.get(later);  // checked from M4
        Vec3 low{-1e9f, -1e9f, -1e9f}, high{1e9f, 1e9f, 1e9f};
        if (r.get("dimensions")) {
            Reader d = r.inside("dimensions");
            const Vec3 size{float(d.number("width_m")), float(d.number("height_m")), float(d.number("length_m"))};
            d.finish();
            if (r.get("bounds")) {
                Reader b = r.inside("bounds");
                auto side = [&](const char* key, float& from, float& to, float whole, bool flip) {
                    const Json* v = b.get(key, true);
                    if (!v || !v->is_array() || v->size() != 2 || !(*v)[0].is_number() || !(*v)[1].is_number()) { b.report("E002", key, "should be [from, to]"); return; }
                    from = (*v)[0].get<float>();
                    to = (*v)[1].get<float>();
                    if (std::abs(to - from - whole) > whole * 0.02f) b.report("E104", key, std::format("disagrees with dimensions, which say {} m", whole), *v);
                    if (flip) { std::swap(from, to); from = -from; to = -to; }
                };
                side("right_m", low.x, high.x, size.x, false);
                side("up_m", low.y, high.y, size.y, false);
                side("fwd_m", low.z, high.z, size.z, true);
                b.finish();
            }
        }
        static const Json none = Json::object();
        const Json* templates = r.get("templates");
        if (!templates) templates = &none;

        // The dry ship is hull boxes plus engines; fuel is added when it is weighed.
        double engine_kg = 0;
        auto add_box = [&](double kg, Vec3 centre, Vec3 size) {
            t.dry_moment = t.dry_moment + to_double(centre) * kg;
            t.dry_inertia = t.dry_inertia + SymMat3::box(kg, to_double(size)) + SymMat3::point(kg, to_double(centre));
        };
        auto check_place = [&](Reader& part, Vec3 at) {
            const float p[3] = {at.x, at.y, -at.z}, a[3] = {low.x, low.y, -high.z}, b[3] = {high.x, high.y, -low.z};
            const char* names[3] = {"at.right_m", "at.up_m", "at.fwd_m"};
            for (int i = 0; i < 3; ++i) if (p[i] < a[i] - 1e-4f || p[i] > b[i] + 1e-4f) part.report("E104", names[i], std::format("is outside bounds [{}, {}]", a[i], b[i]), p[i]);
        };
        std::set<std::string> ids;
        std::vector<size_t> automatic;
        for (const bool thruster : {false, true}) {
            const char* list = thruster ? "thrusters" : "engines";
            const Json* parts = r.get(list);
            if (!parts) continue;
            if (!parts->is_array()) { r.report("E002", list, "should be a list"); continue; }
            for (const auto& own : *parts) {
                Json whole = own;
                if (own.is_object() && own.contains("use") && own["use"].is_string()) {
                    const std::string use = own["use"];
                    if (!templates->contains(use)) { r.report("E102", list, std::format("uses the template {}, which does not exist", use)); continue; }
                    whole = (*templates)[use];
                    whole.update(own);
                }
                Reader p(whole, file, list, errors);
                const std::string id = p.text("id");
                p.path = std::string(list) + "." + id;
                if (id.empty() || !std::ranges::all_of(id, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; })) p.report("E101", "id", "may only have lowercase letters, digits and _");
                p.get("use"); p.get("class");
                const double nozzle_m = p.number("nozzle_radius_m", 0, 0);
                const Vec3 at = p.point("at");
                check_place(p, at);
                const Json* thrust = p.get("max_thrust_kn", true);
                const bool automatic_size = thrust && thrust->is_string() && *thrust == "auto";
                const float force = automatic_size ? 0 : float(p.number("max_thrust_kn", {}, 0) * 1000);
                std::vector<std::pair<std::string, Vec3>> axes;
                EngineType e;
                e.thruster = thruster;
                e.radius_m = float(nozzle_m);
                double kg = 0, body_length = 0;
                if (thruster) {
                    for (const auto& n : p.texts("nozzles")) {
                        const auto d = kDirections.find(n);
                        if (d == kDirections.end()) p.report("E002", "nozzles", "may hold up, down, right, left, fwd and aft", n);
                        else axes.push_back(*d);
                    }
                    if (axes.empty()) p.report("E002", "nozzles", "needs at least one direction");
                } else {
                    float az = 0, el = 0;
                    if (p.get("thrust")) { Reader d = p.inside("thrust"); az = float(d.number("az_deg")); el = float(d.number("el_deg")); d.finish(); }
                    axes.emplace_back("", rotate(from_yaw_pitch_roll(az, el, 0), {0, 0, -1}));
                    e.gimbal_deg = float(p.number("gimbal_deg", 0, 0, 30));
                    e.gimbal_dps = float(p.number("gimbal_dps", 20, 0.1, 360));
                    e.reverse_frac = float(p.number("reverse_frac", 0, 0, 1));
                    kg = p.number("mass_kg", 0, 0);
                    body_length = p.number("length_m", 0, 0);
                    e.length_m = float(body_length);
                    if (const std::string glow = p.text("glow", false); !glow.empty()) {
                        if (glow.size() != 7 || glow[0] != '#') p.report("E002", "glow", "should look like #ff8800", glow);
                        else e.glow = u32(std::strtoul(glow.c_str() + 1, nullptr, 16));
                    }
                }
                for (const auto& c : copies(p, at))
                    for (const auto& [name, axis] : axes) {
                        EngineType one = e;
                        one.pos_m = flipped(at, c.flip);
                        one.axis = flipped(axis, c.flip);
                        one.force_max_n = force;
                        std::string shown = name;  // a mirrored nozzle pushes the other way, so it takes that name
                        for (const auto& [n, d] : kDirections) if (!name.empty() && d == one.axis) shown = n;
                        one.id = id + c.suffix + (shown.empty() ? "" : "_" + shown);
                        if (!ids.insert(one.id).second) p.report("E101", "id", std::format("gives the name {} twice", one.id));
                        if (automatic_size) automatic.push_back(t.engines.size());
                        t.engines.push_back(one);
                        if (kg > 0) { add_box(kg, one.pos_m + one.axis * float(body_length / 2), {0.9f, 0.9f, float(body_length)}); engine_kg += kg; }
                    }
                p.finish();
            }
        }
        if (const Json* guns = r.get("guns")) {
            if (!guns->is_array()) r.report("E002", "guns", "should be a list");
            else for (const auto& own : *guns) {
                Reader g(own, file, "guns", errors);
                GunType one;
                const std::string id = g.text("id");
                g.path = "guns." + id;
                one.weapon = g.text("weapon");
                one.can_fit = g.texts("can_fit");
                const Vec3 at = g.point("at");
                check_place(g, at);
                for (const std::string& name : [&] { auto all = one.can_fit; all.push_back(one.weapon); return all; }()) if (!weapons->contains(name)) g.report("E102", "weapon", std::format("names {}, which is not in data/weapons.json", name));
                for (const auto& c : copies(g, at)) {
                    one.id = id + c.suffix;
                    one.pos_m = flipped(at, c.flip);
                    if (!ids.insert(one.id).second) g.report("E101", "id", std::format("gives the name {} twice", one.id));
                    t.guns.push_back(one);
                }
                g.finish();
            }
        }
        t.gun_rounds = u32(r.number("gun_rounds", 0, 0, 1e6));
        if (const Json* list = r.get("tube_hatches")) {
            if (!list->is_array()) r.report("E002", "tube_hatches", "should be a list");
            else for (const auto& own : *list) {
                Reader g(own, file, "tube_hatches", errors);
                HatchType one;
                one.id = g.text("id");
                g.path = "tube_hatches." + one.id;
                one.name = g.text("name");
                one.open_s = float(g.number("open_s", {}, 0.1, 1000));
                if (!ids.insert(one.id).second) g.report("E101", "id", std::format("gives the name {} twice", one.id));
                t.tube_hatches.push_back(std::move(one));
                g.finish();
            }
        }
        for (auto& d : t.doors) if (!d.tubes_id.empty()) {
            const auto h = std::ranges::find(t.tube_hatches, d.tubes_id, &HatchType::id);
            if (h == t.tube_hatches.end()) r.report("E102", "tube_hatches", std::format("has no {}, to which the layout gives the door {}", d.tubes_id, d.id)); else d.tubes = i32(h - t.tube_hatches.begin());
        }
        if (const Json* list = r.get("launchers")) {
            if (!list->is_array()) r.report("E002", "launchers", "should be a list");
            else for (const auto& own : *list) {
                Reader g(own, file, "launchers", errors);
                LauncherType one;
                const std::string id = g.text("id");
                g.path = "launchers." + id;
                one.weapon = g.text("weapon");
                const auto w = weapons->find(one.weapon);
                if (w == weapons->end() || !w->second.flight) g.report("E102", "weapon", std::format("names {}, which is not a weapon with a \"flight\" in data/weapons.json", one.weapon));
                const Vec3 at = g.point("at");
                check_place(g, at);
                if (g.get("way")) {
                    const auto way = kDirections.find(g.text("way"));
                    if (way == kDirections.end()) g.report("E002", "way", "should be up, down, left, right, fwd or aft"); else one.axis = way->second;
                }
                if (g.get("heading_deg")) {  // to the right of the bow
                    const float turn = float(g.number("heading_deg", 0, -180, 180) * 3.14159265358979 / 180);
                    one.axis = {std::sin(turn), 0, -std::cos(turn)};
                }
                const std::string hatch = g.text("hatch", false);
                one.rounds = u32(g.number("rounds", {}, 1, 1000));
                one.restock_s = float(g.number("restock_s", 0, 0, 1e5));
                one.hp = float(g.number("hp", t.gun_hp > 0 ? t.gun_hp : 1, 0.1, 1e6));
                for (const auto& c : copies(g, at)) {
                    LauncherType made = one;
                    made.id = id + c.suffix;
                    made.pos_m = flipped(at, c.flip);
                    made.axis = flipped(one.axis, c.flip);
                    if (!hatch.empty()) {  // mirrored tubes have hatches of their own on each side, named the same way
                        const auto h = std::ranges::find(t.tube_hatches, hatch + c.suffix, &HatchType::id);
                        if (h == t.tube_hatches.end()) g.report("E102", "hatch", std::format("needs {} in tube_hatches", hatch + c.suffix)); else made.hatch = i32(h - t.tube_hatches.begin());
                    }
                    if (!ids.insert(made.id).second) g.report("E101", "id", std::format("gives the name {} twice", made.id));
                    t.launchers.push_back(std::move(made));
                }
                g.finish();
            }
        }
        if (const Json* list = r.get("hangars")) {
            if (!list->is_array()) r.report("E002", "hangars", "should be a list");
            else for (const auto& own : *list) {
                Reader g(own, file, "hangars", errors);
                HangarType one;
                one.id = g.text("id");
                g.path = "hangars." + one.id;
                one.name = g.text("name");
                one.craft = g.text("craft");
                const std::string zone = g.text("zone");
                const auto z = std::ranges::find(t.zones, zone, &ZoneBox::id);
                if (z == t.zones.end()) g.report("E102", "zone", std::format("is {}, which is not one of the zones", zone)); else one.zone = u32(z - t.zones.begin());
                one.pos_m = g.point("at");
                check_place(g, one.pos_m);
                const auto way = kDirections.find(g.text("way"));
                if (way == kDirections.end()) g.report("E002", "way", "should be up, down, left, right, fwd or aft"); else one.out = way->second;
                one.count = u32(g.number("count", {}, 0, 10000));
                one.most_out = u32(g.number("most_out", one.count, 1, 10000));
                one.launch_s = float(g.number("launch_s", {}, 0.1, 1000));
                one.launch_mps = float(g.number("launch_mps", 60, 5, 500));
                one.service_s = float(g.number("service_s", {}, 1, 10000));
                one.catch_m = float(g.number("catch_m", 200, 10, 10000));
                one.most_m = float(g.number("most_m", 40, 1, 1000));
                one.doors_s = float(g.number("doors_s", 0, 0, 1000));
                one.hatch_s = float(g.number("hatch_s", 0, 0, 1000));
                one.hatch_for = u32(g.number("hatch_for", one.hatch_s > 0 ? 4 : 0, 0, 1000));
                for (auto& d : t.doors) if (d.hangar_id == one.id) { d.hangar = u32(t.hangars.size()); if ((d.hatch ? one.hatch_s : one.doors_s) <= 0) g.report("E002", d.hatch ? "hatch_s" : "doors_s", "is needed: the layout gives this hangar a door"); }
                if (!ids.insert(one.id).second) g.report("E101", "id", std::format("gives the name {} twice", one.id));
                t.hangars.push_back(std::move(one));
                g.finish();
            }
        }
        if (const Json* list = r.get("lamps")) {
            if (!list->is_array()) r.report("E002", "lamps", "should be a list");
            else for (size_t i = 0; i < list->size(); ++i) {
                Reader l((*list)[i], file, std::format("lamps[{}]", i), errors);
                LampType one;
                one.pos_m = l.point("at");
                const std::string colour = l.text("colour");
                if (colour.size() != 7 || colour[0] != '#') l.report("E002", "colour", "should look like #ff8800", colour);
                else one.colour = u32(std::strtoul(colour.c_str() + 1, nullptr, 16));
                one.reach_m = float(l.number("reach_m", {}, 0.1, 5000));
                one.size_m = float(l.number("size_m", 1, 0.01, 1000));
                one.strength = float(l.number("strength", 1, 0, 100));
                if (const std::string zone = l.text("zone", false); !zone.empty()) {
                    const auto z = std::ranges::find(t.zones, zone, &ZoneBox::id);
                    if (z == t.zones.end()) l.report("E102", "zone", std::format("is {}, which is not one of the zones", zone)); else one.zone = i32(z - t.zones.begin());
                }
                if (const std::string hangar = l.text("hangar", false); !hangar.empty()) {
                    const auto h = std::ranges::find(t.hangars, hangar, &HangarType::id);
                    if (h == t.hangars.end()) l.report("E102", "hangar", std::format("is {}, which is not one of the hangars", hangar)); else one.hangar = i32(h - t.hangars.begin());
                }
                for (const Copy& c : copies(l, one.pos_m)) { LampType made = one; made.pos_m = flipped(one.pos_m, c.flip); t.lamps.push_back(made); }
                l.finish();
            }
        }
        if (r.get("fuel")) {
            Reader f = r.inside("fuel");
            t.fuel_kg = f.number("capacity_kg", {}, 0);
            t.endurance_s = f.number("endurance_s", {}, 1);
            t.fuel_at = f.point("at");
            t.fuel_size = f.point("size", true);
            check_place(f, t.fuel_at);
            f.finish();
        }
        {
            Reader m = r.inside("mass");
            t.mass_kg = m.number("total_kg", {}, 1);
            if (const std::string how = m.text("inertia"); how != "from_zones") m.report("E002", "inertia", "should be from_zones", how);
            const double hull = t.mass_kg - engine_kg - t.fuel_kg;
            if (hull <= 0) m.report("E103", "total_kg", "is less than the engines and fuel weigh", t.mass_kg);
            std::map<std::string, double> own;
            if (m.get("zone_frac")) {
                Reader z = m.inside("zone_frac");
                for (const auto& [name, v] : z.j->items()) {
                    own[name] = z.number(name, {}, 0, 1);
                    if (std::ranges::none_of(t.zones, [&](const ZoneBox& b) { return base_name(b.id) == name; })) z.report("E102", name, "is not a zone in the layout");
                }
            }
            double given = 0, rest = 0;
            auto volume = [](const ZoneBox& b) { const Vec3 s = b.high - b.low; return double(s.x) * s.y * s.z; };
            for (const auto& b : t.zones) if (const auto it = own.find(base_name(b.id)); it != own.end()) given += it->second; else rest += volume(b);
            if (given > 1 + 1e-9) m.report("E103", "zone_frac", std::format("adds up to {}, which is more than 1", given));
            if (rest == 0 && given < 1 - 1e-9) m.report("E103", "zone_frac", std::format("adds up to {}, and no zone is left for the rest", given));
            for (auto& b : t.zones) {
                const auto it = own.find(base_name(b.id));
                b.mass_kg = hull * (it != own.end() ? it->second : (1 - given) * volume(b) / rest);
                add_box(b.mass_kg, (b.low + b.high) * 0.5f, b.high - b.low);
            }
            m.finish();
        }
        double torquer_share = 0.15;
        if (r.get("torquers")) { Reader q = r.inside("torquers"); torquer_share = q.number("share_frac", {}, 0, 10); q.finish(); }
        if (r.get("handling")) {
            Reader h = r.inside("handling");
            Handling v;
            v.speed_limit_mps = float(h.number("speed_limit_mps", {}, 1));
            v.pitch_dps = float(h.number("pitch_dps", {}, 0.01, 720));
            v.yaw_dps = float(h.number("yaw_dps", {}, 0.01, 720));
            v.roll_dps = float(h.number("roll_dps", {}, 0.01, 720));
            v.time_to_turn_s = float(h.number("time_to_turn_s", {}, 0.05, 120));
            v.spool_s = float(h.number("spool_s", {}, 0.01, 60));
            v.velocity_gain = float(h.number("velocity_gain", {}, 0.01, 20));
            Reader a = h.inside("accel_mps2");
            v.fwd_mps2 = float(a.number("fwd", {}, 0));
            v.rev_mps2 = float(a.number("rev", {}, 0));
            v.side_mps2 = float(a.number("side", {}, 0));
            v.up_mps2 = float(a.number("up", {}, 0));
            v.down_mps2 = float(a.number("down", {}, 0));
            a.finish();
            const std::string bank = h.text("bank");
            if (bank != "flat" && bank != "aircraft" && bank != "level") h.report("E002", "bank", "should be flat, aircraft or level", bank);
            v.bank = bank == "aircraft" ? BankMode::Aircraft : bank == "level" ? BankMode::Level : BankMode::Flat;
            v.bank_strength = float(h.number("bank_strength", 1, 0, 1));
            v.turn_build_s = float(h.number("turn_build_s", {}, 0, 120));
            v.thruster_turn_share = float(h.number("thruster_turn_share", {}, 0, 1));
            h.finish();
            t.handling = v;
            // Speeding up and stopping are the engines' push over the ship's mass. The file can only ask for less.
            double ahead = 0, back = 0;
            for (const auto& e : t.engines) if (!e.thruster) { ahead -= double(e.force_max_n) * e.axis.z; back -= double(e.force_max_n) * e.reverse_frac * e.axis.z; }
            if (ahead > 0) t.handling->fwd_mps2 = float(std::min(double(v.fwd_mps2), ahead / t.mass_kg));
            if (back > 0) t.handling->rev_mps2 = float(std::min(double(v.rev_mps2), back / t.mass_kg));
            if (errors.empty()) size_thrusters(r, automatic, torquer_share);
        }
        if (const Json* v = r.get("visual")) t.visual = *v;
        if (const Json* v = r.get("cameras")) t.cameras = *v;
        r.finish();
    }

    static std::string base_name(const std::string& id) {
        for (const char* s : {"_s", "_p"}) if (id.ends_with(s)) return id.substr(0, id.size() - 2);
        return id;
    }

    // Thrusters marked "auto" get what is asked of them: the hardest push, plus their share of the hardest turn, at the same time.
    // The rest of a turn comes from the main engines, so it depends on where those sit.
    void size_thrusters(Reader& r, const std::vector<size_t>& automatic, double torquer_share) {
        const Handling& h = *t.handling;
        const Mass m = t.mass_with(t.fuel_kg);
        const double spin = 3.14159265358979 / 180 / h.time_to_turn_s;
        const DVec3 torque{m.i_pitch_kgm2 * h.pitch_dps * spin, m.i_yaw_kgm2 * h.yaw_dps * spin, m.i_roll_kgm2 * h.roll_dps * spin};
        t.torquers = {float(torque.x * torquer_share), float(torque.y * torquer_share), float(torque.z * torquer_share), {}};
        const double f0 = m.mass_kg * h.fwd_mps2, t0 = std::max({torque.x, torque.y, torque.z});
        std::vector<Actuator> everything;
        for (const auto& e : t.engines) {
            const bool open = std::ranges::find(automatic, everything.size()) != automatic.end();
            const double f = open ? f0 : e.force_max_n;
            const DVec3 axis = to_double(e.axis), twist = cross(to_double(e.pos_m) - to_double(m.com_m), axis);
            everything.push_back({{axis.x * f / f0, axis.y * f / f0, axis.z * f / f0, twist.x * f / t0, twist.y * f / t0, twist.z * f / t0}, open ? 0.0 : -double(e.reverse_frac), open ? 100.0 : 1.0, open ? 1 : 0.1});  // engines cost little, so small ones are used fully too
        }
        // Swinging nozzles keep a push that is off centre straight. Counted at their weakest, in reverse.
        for (const auto& e : t.engines) {
            if (e.gimbal_deg <= 0) continue;
            const double f = e.force_max_n * (e.reverse_frac > 0 ? e.reverse_frac : 1) * std::sin(e.gimbal_deg * 3.14159265358979 / 180);
            const auto [right, up] = sideways(to_double(e.axis));
            for (const DVec3& d : {right, up}) {
                const DVec3 twist = cross(to_double(e.pos_m) - to_double(m.com_m), d);
                everything.push_back({{d.x * f / f0, d.y * f / f0, d.z * f / f0, twist.x * f / t0, twist.y * f / t0, twist.z * f / t0}, -1, 1, 1});
            }
        }
        struct Need { const char* name; int row; double amount; };
        const double kg = m.mass_kg;
        std::vector<double> push(everything.size()), turn(everything.size());
        for (const Need& n : {Need{"side", 0, kg * h.side_mps2}, {"side", 0, -kg * h.side_mps2}, {"up", 1, kg * h.up_mps2}, {"down", 1, -kg * h.down_mps2},
                              {"pitch", 3, torque.x * h.thruster_turn_share}, {"pitch", 3, -torque.x * h.thruster_turn_share}, {"yaw", 4, torque.y * h.thruster_turn_share}, {"yaw", 4, -torque.y * h.thruster_turn_share},
                              {"roll", 5, torque.z}, {"roll", 5, -torque.z}}) {
            if (n.amount == 0) continue;
            std::vector<Actuator> list = everything;
            if (n.row >= 3) for (size_t i = 0; i < list.size(); ++i) if (std::ranges::find(automatic, i) == automatic.end()) list[i].low = list[i].high = 0;  // engines rest
            std::array<double, 6> want{};
            want[size_t(n.row)] = n.amount / (n.row < 3 ? f0 : t0);
            ActiveSet set;
            std::vector<double> u(list.size());
            allocate(list, want, set, u, 200);
            double short_by = 0;
            for (int row = 0; row < 6; ++row) {
                double got = 0;
                for (size_t i = 0; i < list.size(); ++i) got += list[i].effect[size_t(row)] * u[i];
                short_by = std::max(short_by, std::abs(got - want[size_t(row)]));
            }
            if (short_by > 0.02 * std::abs(want[size_t(n.row)])) r.report("E108", "handling", std::format("asks for more {} than the engines and thrusters can give where they are ({:.0f}% short)", n.name, 100 * short_by / std::abs(want[size_t(n.row)])));
            for (size_t i = 0; i < u.size(); ++i) { auto& most = n.row < 3 ? push[i] : turn[i]; most = std::max(most, u[i]); }
        }
        for (const size_t i : automatic) t.engines[i].force_max_n = float((push[i] + turn[i]) * 1.05 * f0);
    }
};

}  // namespace

const std::array<const char*, 5>& damage_type_names() {
    static const std::array<const char*, 5> names{"plasma", "piercing", "piercing_explosive", "explosive", "flak"};
    return names;
}

static void read_weapons(const Json& j, Catalog& to, std::vector<Error>& errors) {
    const std::string file = "data/weapons.json";
    Reader r(j, file, "", errors);
    {
        Reader t = r.inside("damage_types");
        for (size_t i = 0; i < 5; ++i) {
            Reader one = t.inside(damage_type_names()[i]);
            to.rules.types[i].shield = float(one.number("shield", {}, 0, 100));
            const Json* b = one.get("ricochets");
            to.rules.types[i].rip = float(one.number("rip", {}, 0, 100));
            to.rules.types[i].mark = float(one.number("mark", {}, 0, 100));
            to.rules.types[i].ricochets = b && b->is_boolean() && b->get<bool>();
            one.finish();
        }
        t.finish();
    }
    auto numbers = [&](const char* section, std::initializer_list<std::pair<const char*, float*>> fields) {
        Reader s = r.inside(section);
        for (const auto& [name, v] : fields) *v = float(s.number(name, {}, 1e-6, 1e9));
        s.finish();
    };
    auto& h = to.rules.heat;
    numbers("heat", {{"kelvin_per_heat", &h.kelvin_per_heat}, {"soften_k", &h.soften_k}, {"melt_k", &h.melt_k}, {"melt_whole_plate_k", &h.melt_whole_plate_k}, {"soft_share", &h.soft_share}, {"patch_m", &h.patch_m}, {"cool_s", &h.cool_s},
                     {"shield_heat", &h.shield_heat}, {"shield_cool_s", &h.shield_cool_s}});
    if (h.melt_k <= h.soften_k) r.report("E002", "heat.melt_k", "should be above soften_k");
    auto& a = to.rules.aim;
    numbers("fire_control", {{"find_deg", &a.find_deg}, {"keep_deg", &a.keep_deg}, {"range_factor", &a.range_factor}, {"manoeuvre_memory_s", &a.manoeuvre_memory_s}, {"evasion_calm", &a.evasion_calm}, {"evasion_jinking", &a.evasion_jinking},
                             {"track_error_mrad", &a.track_error_mrad}, {"track_floor", &a.track_floor}, {"track_settle_s", &a.track_settle_s}, {"speed_error", &a.speed_error}, {"own_turn_error", &a.own_turn_error},
                             {"accel_smooth_s", &a.accel_smooth_s}, {"silhouette_fill", &a.silhouette_fill}, {"fixed_area", &a.fixed_area}, {"fixed_area_large", &a.fixed_area_large}});
    auto& n = to.rules.net;
    numbers("shield_net", {{"cell_m", &n.cell_m}, {"cell_power", &n.cell_power}, {"weak_hold", &n.weak_hold}, {"share", &n.share}, {"edge_rip", &n.edge_rip}, {"edge_reach", &n.edge_reach},
                           {"form_at", &n.form_at}, {"heal_per_s", &n.heal_per_s}, {"heal_join", &n.heal_join}, {"heal_cost", &n.heal_cost}});
    if (n.cell_m <= 0) r.report("E002", "shield_net.cell_m", "should be above 0");
    if (n.share > 1 || n.form_at > 1 || n.weak_hold > 1) r.report("E002", "shield_net", "share, form_at and weak_hold should be from 0 to 1");
    auto& u = to.rules.hull;
    numbers("hull", {{"joint_share", &u.joint_share}, {"loose_below", &u.loose_below}, {"separate_mps", &u.separate_mps}, {"separate_small_mps", &u.separate_small_mps}, {"fuse_s", &u.fuse_s}, {"power_floor", &u.power_floor},
                     {"module_share", &u.module_share}, {"most_wrecks", &u.most_wrecks}, {"mark_m", &u.mark_m}, {"mark_power", &u.mark_power}, {"most_marks", &u.most_marks}});
    numbers("turrets", {{"on_target_deg", &to.rules.turrets.on_target_deg}, {"choose_s", &to.rules.turrets.choose_s}, {"lock_range_factor", &to.rules.turrets.lock_range_factor}, {"aim_error_mrad", &to.rules.turrets.aim_error_mrad},
                        {"range_forget_s", &to.rules.turrets.range_forget_s}, {"range_shift_keep", &to.rules.turrets.range_shift_keep},
                        {"range_dodge", &to.rules.turrets.range_dodge}, {"range_turn", &to.rules.turrets.range_turn}, {"battery_size", &to.rules.turrets.battery_size}, {"section_s", &to.rules.turrets.section_s},
                        {"section_keep", &to.rules.turrets.section_keep}, {"section_share", &to.rules.turrets.section_share}, {"section_join", &to.rules.turrets.section_join}, {"section_worn", &to.rules.turrets.section_worn},
                        {"section_hurt", &to.rules.turrets.section_hurt}, {"section_gutted", &to.rules.turrets.section_gutted}, {"section_size", &to.rules.turrets.section_size}, {"section_large", &to.rules.turrets.section_large}});
    if (to.rules.turrets.range_shift_keep > 1) r.report("E002", "turrets.range_shift_keep", "should be from 0 to 1");
    auto& p = to.rules.pilots;
    numbers("sight", {{"base_m", &to.rules.sight.base_m}, {"own_power", &to.rules.sight.own_power}, {"their_power", &to.rules.sight.their_power}, {"know_share", &to.rules.sight.know_share}, {"signal_factor", &to.rules.sight.signal_factor}, {"quiet", &to.rules.sight.quiet},
                      {"remember_s", &to.rules.sight.remember_s}, {"signal_error", &to.rules.sight.signal_error}, {"signal_s", &to.rules.sight.signal_s}});
    numbers("pilots", {{"guard_m", &p.guard_m}, {"arrive_share", &p.arrive_share}, {"sight_m", &p.sight_m}, {"flee_m", &p.flee_m}, {"calm_s", &p.calm_s}, {"fight_share", &p.fight_share}, {"pass_m", &p.pass_m}, {"turn_back_m", &p.turn_back_m}, {"look_back_s", &p.look_back_s}, {"run_s", &p.run_s},
                       {"angle", &p.angle}, {"angle_every_s", &p.angle_every_s}, {"angle_keep", &p.angle_keep}, {"angle_stern", &p.angle_stern}, {"angle_small", &p.angle_small}, {"angle_range", &p.angle_range}, {"angle_turn", &p.angle_turn}, {"angle_tubes", &p.angle_tubes},
                       {"seek_worn", &p.seek_worn}, {"seek_s", &p.seek_s}, {"spot_dice", &p.spot_dice}, {"torpedo_worn", &p.torpedo_worn}, {"torpedo_anyway", &p.torpedo_anyway}, {"home_hull", &p.home_hull}, {"home_m", &p.home_m}});
    numbers("missiles", {{"dodge_s", &to.rules.missiles.dodge_s}, {"crowd", &to.rules.missiles.crowd}, {"give_up_s", &to.rules.missiles.give_up_s}, {"trail_s", &to.rules.missiles.trail_s}, {"trail_light", &to.rules.missiles.trail_light}});
    {
        Reader c = r.inside("classes");
        for (const auto& [id, v] : c.j->items()) {
            if (id == "note") continue;
            Reader one = c.inside(id);
            ShipClass made{id, one.text("name"), {}, {}};
            for (const auto& [name, to_map] : {std::pair{"harm", &made.harm}, std::pair{"through", &made.through}}) {
                if (!one.get(name)) continue;
                Reader m = one.inside(name);
                for (const auto& [other, x] : m.j->items()) {
                    if (!c.j->contains(other)) m.report("E102", other, "is not one of the classes");
                    (*to_map)[other] = float(m.number(other, {}, 0, 1000));
                }
                m.finish();
            }
            one.finish();
            to.rules.classes.push_back(std::move(made));
        }
        c.finish();
    }
    {
        Reader c = r.inside("roles");
        for (const auto& [id, v] : c.j->items()) {
            if (id == "note") continue;
            Reader one = c.inside(id);
            for (const auto& [other, x] : one.j->items()) {
                if (other != "missile" && !to.rules.ship_class(other)) one.report("E102", other, "is neither one of the classes nor missile");
                to.rules.roles[id][other] = float(one.number(other, {}, 0, 1000));
            }
            one.finish();
        }
        c.finish();
    }
    Reader list = r.inside("weapons");
    for (const auto& [id, v] : list.j->items()) {
        if (id == "note") continue;
        Reader w = list.inside(id);
        WeaponType t;
        t.id = id;
        t.code = u32(hash_bytes(id.data(), id.size()));
        t.name = w.text("name");
        const std::string type = w.text("type");
        const auto at = std::ranges::find_if(damage_type_names(), [&](const char* n) { return type == n; });
        if (at == damage_type_names().end()) w.report("E002", "type", "should be plasma, piercing, piercing_explosive, explosive or flak", type);
        else t.type = DamageType(at - damage_type_names().begin());
        t.role = w.text("role");
        if (!to.rules.roles.contains(t.role)) w.report("E102", "role", std::format("is {}, which is not one of the roles", t.role));
        if (w.get("flight")) {
            Reader f = w.inside("flight");
            MissileFlight one;
            for (const auto& [name, v2, need] : std::initializer_list<std::tuple<const char*, float*, bool>>{{"hp", &one.hp, true}, {"size_m", &one.size_m, true}, {"eject_mps", &one.eject_mps, false}, {"eject_s", &one.eject_s, false},
                     {"thrust_mps2", &one.thrust_mps2, true}, {"burn_s", &one.burn_s, true}, {"life_s", &one.life_s, true}, {"vector_dps", &one.vector_dps, false}, {"jet_dps", &one.jet_dps, false}, {"jet_mps2", &one.jet_mps2, false},
                     {"fin_dps", &one.fin_dps, false}, {"drag", &one.drag, false}, {"turn_s", &one.turn_s, true}, {"see_deg", &one.see_deg, true}, {"see_m", &one.see_m, true}, {"lock_s", &one.lock_s, true}, {"lock_deg", &one.lock_deg, true},
                     {"remember_s", &one.remember_s, true}, {"lead", &one.lead, false}, {"body_m", &one.body_m, true}})
                *v2 = float(f.number(name, need ? std::optional<double>{} : std::optional<double>(*v2), 0, 1e7));
            if (one.thrust_mps2 <= 0 || one.life_s <= 0) f.report("E002", "thrust_mps2", "should be above 0, as should life_s");
            f.finish();
            t.flight = one;
        }
        t.speed_mps = float(w.number("speed_mps", {}, 1, 1e6));
        t.range_m = float(w.number("range_m", {}, 1, 1e7));
        t.interval_s = float(w.number("interval_s", {}, 0.01, 1000));
        for (const auto& [name, f] : std::initializer_list<std::pair<const char*, float*>>{{"spread_deg", &t.spread_deg}, {"swing_deg", &t.swing_deg}, {"cone_deg", &t.cone_deg}}) *f = float(w.number(name, 0, 0, 80));
        for (const auto& [name, f] : std::initializer_list<std::pair<const char*, float*>>{{"shell_kg", &t.shell_kg}, {"pierce", &t.pierce}, {"blast", &t.blast}, {"heat", &t.heat}, {"penetration_mm", &t.penetration_mm}, {"depth_m", &t.depth_m},
                 {"blast_radius_m", &t.blast_radius_m}, {"fuse_depth_m", &t.fuse_depth_m}, {"proximity_m", &t.proximity_m}, {"fragment_damage", &t.fragment_damage}, {"fragment_mm", &t.fragment_mm}}) *f = float(w.number(name, 0, 0, 1e7));
        t.tighten_s = float(w.number("tighten_s", 10, 0.1, 1000));
        t.tighten_to = float(w.number("tighten_to", 0.3, 0, 1));
        t.shield = float(w.number("shield", 1, 0, 100));
        t.rip = float(w.number("rip", 1, 0, 100));
        t.layers = u32(w.number("layers", 1, 1, kMostLayers));
        t.fragments = u32(w.number("fragments", 0, 0, 1000));
        t.length_m = float(w.number("length_m", 5, 0.1, 1000));
        t.width_m = float(w.number("width_m", 0.2, 0.01, 100));
        const std::string colour = w.text("colour");
        if (colour.size() != 7 || colour[0] != '#') w.report("E002", "colour", "should look like #ff8800", colour);
        else t.colour = u32(std::strtoul(colour.c_str() + 1, nullptr, 16));
        if (t.pierce > 0 && t.depth_m <= 0) w.report("E103", "depth_m", "is needed with pierce");
        if (t.blast > 0 && t.blast_radius_m <= 0) w.report("E103", "blast_radius_m", "is needed with blast");
        if (t.fragments > 0 && (t.cone_deg <= 0 || t.fragment_damage <= 0)) w.report("E103", "fragments", "needs cone_deg and fragment_damage");
        w.finish();
        to.weapons.emplace(id, std::move(t));
    }
    r.finish();
}

Placed ShipType::door_place(u32 door, const HullState& now) const {
    const DoorType& d = doors[door];
    const float share = door < kMostDoors ? std::clamp(now.open[door], 0.f, 1.f) : 0.f;
    Placed p;
    p.turn = to_float(rotation(to_double(d.axis) * (double(d.swing_deg) * share * 3.14159265358979 / 180)));
    p.at = d.pivot - rotate(p.turn, d.pivot) + d.slide * share;
    if (d.on < 0) return p;
    const Placed under = door_place(u32(d.on), now);
    return {normalized(under.turn * p.turn), under(p.at)};
}

const DoorType* ShipType::door_in(u32 zone, u32* index) const {
    for (u32 i = 0; i < doors.size(); ++i) if (doors[i].zone == zone) { if (index) *index = i; return &doors[i]; }
    return nullptr;
}

Vec3 ShipType::when_shut(u32 zone, Vec3 at, const HullState& now) const {
    u32 i = 0;
    return !doors.empty() && door_in(zone, &i) ? door_place(i, now).back(at) : at;
}

std::optional<ShapeHit> ShipType::first(DVec3 from, DVec3 to, const HullState& now) const {
    auto best = shape.first(from, to, now.gone);
    for (u32 i = 0; i < doors.size(); ++i) {
        if (now.gone.has(doors[i].zone)) continue;
        const Placed p = door_place(i, now);
        const DQuat turn = to_double(p.turn), back = conjugate(turn);
        const DVec3 at = to_double(p.at);
        if (auto hit = doors[i].shape.first(rotate(back, from - at), rotate(back, to - at)); hit && (!best || hit->when < best->when)) { hit->normal = rotate(p.turn, hit->normal); best = hit; }
    }
    return best;
}

float arc_at(const std::array<i8, kArcSteps>& arc, float turn_deg) {
    const float step = 360.f / kArcSteps, at = std::fmod(std::fmod(turn_deg + 180, 360.f) + 360, 360.f) / step;
    const int low = int(at) % kArcSteps;
    return float(std::max(arc[size_t(low)], arc[size_t((low + 1) % kArcSteps)]));
}

float turn_gain(const Handling& h) { return std::min(8.0f, 1 / h.spool_s); }  // 1/(4 x thruster time), which is a quarter of the main engines'

Mass ShipType::mass_with(double fuel, ZoneSet gone) const {
    Mass m;
    m.mass_kg = mass_kg - fuel_kg + fuel;
    const DVec3 moment = dry_moment + to_double(fuel_at) * fuel, com = moment * (1 / m.mass_kg);
    const SymMat3 about_origin = dry_inertia + SymMat3::box(fuel, to_double(fuel_size)) + SymMat3::point(fuel, to_double(fuel_at));
    m.com_m = to_float(com);
    m.set_inertia(about_origin - SymMat3::point(m.mass_kg, com));
    return without(m, gone);
}

// The boxes say which share of the weight and of the inertia is left, and how far its middle moves. Scaling keeps the result a possible body.
Mass ShipType::without(Mass m, ZoneSet gone) const {
    if (!gone) return m;
    struct Sum { double kg = 0; DVec3 com; SymMat3 inertia{0, 0, 0, 0, 0, 0}; };
    auto sum = [&](ZoneSet left_out) {
        Sum s;
        DVec3 moment;
        SymMat3 origin{0, 0, 0, 0, 0, 0};
        for (u32 i = 0; i < zones.size(); ++i) {
            if (left_out.has(i)) continue;
            const ZoneBox& b = zones[i];
            const Vec3 size = b.high - b.low, mid = (b.high + b.low) * 0.5f;
            const double kg = b.mass_kg > 0 ? b.mass_kg : double(size.x) * size.y * size.z;
            s.kg += kg;
            moment = moment + to_double(mid) * kg;
            origin = origin + SymMat3::box(kg, to_double(size)) + SymMat3::point(kg, to_double(mid));
        }
        s.com = moment * (1 / std::max(1e-9, s.kg));
        s.inertia = origin - SymMat3::point(s.kg, s.com);
        return s;
    };
    const Sum all = sum({}), left = sum(gone);
    if (left.kg <= 0 || all.kg <= 0) return m;
    const SymMat3 was = m.inertia();
    const double x = left.inertia.xx / all.inertia.xx, y = left.inertia.yy / all.inertia.yy, z = left.inertia.zz / all.inertia.zz;
    m.mass_kg = m.mass_kg * left.kg / all.kg;
    m.com_m = m.com_m + to_float(left.com - all.com);
    m.set_inertia({was.xx * x, was.yy * y, was.zz * z, was.xy * std::sqrt(x * y), was.xz * std::sqrt(x * z), was.yz * std::sqrt(y * z)});
    return m;
}

const std::array<std::pair<const char*, Vec3>, 6> kFaces{{{"fwd", {0, 0, -1}}, {"aft", {0, 0, 1}}, {"left", {-1, 0, 0}}, {"right", {1, 0, 0}}, {"up", {0, 1, 0}}, {"down", {0, -1, 0}}}};

const Material& Catalog::material(const std::string& id) const {
    static const Material plain{};
    const auto it = materials.find(id);
    return it == materials.end() ? plain : it->second;
}

static void read_materials(const Json& j, std::map<std::string, Material>& to, std::vector<Error>& errors) {
    Reader r(j, "data/materials.json", "", errors);
    for (const auto& [id, v] : j.items()) {
        if (id == "note") continue;
        Reader m = r.inside(id);
        Material one;
        one.id = id;
        one.name = m.text("name");
        Reader takes = m.inside("takes");
        for (size_t i = 0; i < 5; ++i) one.takes[i] = float(takes.number(damage_type_names()[i], {}, 0, 100));
        takes.finish();
        one.warms = float(m.number("warms", {}, 0, 100));
        one.melts = float(m.number("melts", {}, 0.2, 100));
        one.chars = float(m.number("chars", {}, 0, 1));
        const std::string bare = m.text("bare");
        if (bare.size() != 7 || bare[0] != '#') m.report("E002", "bare", "should look like #8b9096", bare); else one.bare = u32(std::strtoul(bare.c_str() + 1, nullptr, 16));
        m.finish();
        to.emplace(id, std::move(one));
    }
}

Json ShipType::json() const {
    Json j = {{"id", id}, {"name", name}, {"length_m", length_m}, {"width_m", width_m}, {"height_m", height_m},
              {"hull_structure", hull_structure}, {"zones", zones.size()}, {"turrets", turrets.size()}, {"solid_bodies", bodies.size()}, {"fit", fit}, {"mass_kg", mass_kg}, {"can_fly", handling.has_value()}, {"file", file}};
    Json list = Json::object();
    for (const auto& e : engines) list[e.id] = {{"force_max_n", std::round(e.force_max_n)}, {"thruster", e.thruster}};
    if (!engines.empty()) j["engines"] = list;
    return j;
}

std::map<std::string, std::string> read_catalog_texts(const fs::path& data_folder) {
    std::map<std::string, std::string> texts;
    std::error_code ec;
    for (const auto& dir : fs::directory_iterator(data_folder / "ships", ec))
        for (const char* name : {"layout.json", "ship.json", "shape.json"})
            if (auto text = read_text(dir.path() / name)) texts[std::format("ships/{}/{}", dir.path().filename().string(), name)] = std::move(*text);
    for (const char* name : {"weapons.json", "materials.json"}) if (auto text = read_text(data_folder / name)) texts[name] = std::move(*text);
    return texts;
}

// Sorts the turrets of a ship into batteries: one weapon, the same side of the hull and the same deck, next to each other from bow to stern.
static void form_batteries(ShipType& t, float most) {
    std::map<std::tuple<std::string, int, int, int>, std::vector<u32>> rows;
    auto sign = [](float x, float edge) { return x > edge ? 1 : x < -edge ? -1 : 0; };
    for (u32 i = 0; i < t.turrets.size(); ++i) {
        const TurretType& u = t.turrets[i];
        rows[{t.turret_kinds[u.kind].weapon, sign(u.pos_m.x, 0.02f * t.width_m), sign(u.up.x, 0.7f), sign(u.up.y, 0.3f)}].push_back(i);
    }
    t.batteries = 0;
    for (auto& [key, row] : rows) {
        std::ranges::stable_sort(row, [&](u32 a, u32 b) { return t.turrets[a].pos_m.z < t.turrets[b].pos_m.z; });
        const size_t parts = std::max<size_t>(1, size_t(std::ceil(double(row.size()) / std::max(1.f, most))));
        for (size_t i = 0; i < row.size(); ++i) t.turrets[row[i]].battery = t.batteries + u32(i * parts / row.size());
        t.batteries += u32(parts);
    }
}

// Which way a ship should lie to bring most of its turrets to bear, and how far those reach. Pilots use it.
static void plan_fight(ShipType& t, const std::map<std::string, WeaponType>& weapons) {
    t.best_bearing_deg = t.gun_range_m = 0;
    float best = 0, all = 0;
    for (int b = 0; b <= 180; b += 15) {
        float power = 0;
        for (const TurretType& u : t.turrets) {
            const auto w = weapons.find(t.turret_kinds[u.kind].weapon);
            if (w == weapons.end()) continue;
            const float strength = (w->second.pierce + w->second.blast + w->second.heat) / w->second.interval_s * float(t.turret_kinds[u.kind].muzzles.size());
            if (b == 0) { all += strength; t.gun_range_m += strength * w->second.range_m; }
            const auto axes = turret_axes(u.up);
            for (const float side : {-1.f, 1.f}) {
                const float a = float(b) * kRadPerDeg;
                const Vec3 way{side * std::sin(a), 0, -std::cos(a)};
                const float turn = std::atan2(dot(way, axes.side), dot(way, axes.ahead)) / kRadPerDeg, raise = std::asin(std::clamp(dot(way, axes.up), -1.f, 1.f)) / kRadPerDeg;
                if (arc_at(u.shot_free, turn) <= raise + 3 && raise <= t.turret_kinds[u.kind].highest_deg) power += strength;
            }
        }
        if (power > best * 1.05f) { best = power; t.best_bearing_deg = float(b); }  // turns away from the bow only if that is worth it
    }
    t.fire_power = all;
    if (all > 0) t.gun_range_m /= all;
}

CatalogLoad build_catalog(std::map<std::string, std::string> texts, const Catalog& previous) {
    auto next = std::make_shared<Catalog>();
    CatalogLoad out;
    if (const auto w = texts.find("weapons.json"); w != texts.end()) {
        Build b;
        if (const auto j = b.parse("data/weapons.json", w->second)) read_weapons(*j, *next, b.errors);
        if (!b.errors.empty()) {
            out.errors = b.errors;
            next->weapons = previous.weapons;
            next->rules = previous.rules;
        }
    }
    if (const auto w = texts.find("materials.json"); w != texts.end()) {
        Build b;
        if (const auto j = b.parse("data/materials.json", w->second)) read_materials(*j, next->materials, b.errors);
        if (!b.errors.empty()) {
            out.errors.insert(out.errors.end(), b.errors.begin(), b.errors.end());
            next->materials = previous.materials;
        }
    }
    for (const auto& [path, text] : texts) {
        if (!path.ends_with("/layout.json")) continue;
        Build b;
        b.weapons = &next->weapons;
        b.materials = &next->materials;
        b.t.id = path.substr(6, path.size() - 6 - 12);
        const std::string& id = b.t.id;
        const auto extra = texts.find("ships/" + id + "/ship.json");
        const auto shape = texts.find("ships/" + id + "/shape.json");
        b.t.file = "data/" + (extra == texts.end() ? path : extra->first);
        const std::string whole = text + (extra == texts.end() ? "" : "\n" + extra->second) + (shape == texts.end() ? "" : "\n" + shape->second);
        b.t.content_hash = hash_bytes(whole.data(), whole.size());
        const auto old = previous.ships.find(id);
        if (old != previous.ships.end() && old->second.content_hash == b.t.content_hash) { next->ships.insert(*old); continue; }
        if (const auto j = b.parse("data/" + path, text)) b.layout(*j, "data/" + path);
        if (b.errors.empty() && shape != texts.end())
            if (const auto j = b.parse("data/" + shape->first, shape->second)) b.shape(*j, "data/" + shape->first);
        if (b.errors.empty()) b.measure();
        if (b.errors.empty() && extra != texts.end())
            if (const auto j = b.parse("data/" + extra->first, extra->second)) b.ship(*j, "data/" + extra->first);
        if (!b.errors.empty()) {
            out.errors.insert(out.errors.end(), b.errors.begin(), b.errors.end());
            if (old != previous.ships.end()) next->ships.insert(*old);
            continue;
        }
        out.changed.push_back(id);
        const std::string key = id;
        next->ships.emplace(key, std::move(b.t));
    }
    for (auto& [id, t] : next->ships) {
        plan_fight(t, next->weapons);
        for (TurretKind& k : t.turret_kinds)
            if (const auto w = next->weapons.find(k.weapon); w != next->weapons.end()) {
                k.tighten_s = k.own_tighten_s < 0 ? w->second.tighten_s : k.own_tighten_s;
                k.tighten_to = k.own_tighten_to < 0 ? w->second.tighten_to : k.own_tighten_to;
                k.role = k.own_role.empty() ? w->second.role : k.own_role;
                if (!next->rules.roles.contains(k.role)) out.errors.push_back({"E102", std::format("{}: turrets.{}.role: {} is not one of the roles in data/weapons.json", t.file, k.id, k.role)});
                for (size_t c = 0; c < std::min(next->rules.classes.size(), k.likes.size()); ++c) k.likes[c] = next->rules.liking(k.role, next->rules.classes[c].id);
                k.likes_missiles = next->rules.liking(k.role, "missile");
            }
        for (size_t c = 0; c < next->rules.classes.size(); ++c) if (next->rules.classes[c].id == t.ship_class) t.class_index = u32(c);
        for (const HangarType& h : t.hangars) if (!next->ships.contains(h.craft) && !texts.contains("ships/" + h.craft + "/layout.json")) out.errors.push_back({"E102", std::format("{}: hangars.{}.craft: there is no ship called {}", t.file, h.id, h.craft)});
        form_batteries(t, next->rules.turrets.battery_size);
        if (!t.ship_class.empty() && !next->rules.classes.empty() && !next->rules.ship_class(t.ship_class)) out.errors.push_back({"E102", std::format("{}: class: {} is not one of the classes in data/weapons.json", t.file, t.ship_class)});
    }
    next->texts = std::move(texts);
    out.catalog = std::move(next);
    return out;
}

}  // namespace ssg
