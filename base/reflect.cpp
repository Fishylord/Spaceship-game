#include "base/reflect.h"

#include <charconv>

namespace ssg {
namespace {

const char* json_kind(const Json& j) {
    if (j.is_number_integer()) return "whole number";
    if (j.is_number()) return "number";
    return j.type_name();
}

// Prints a 32-bit number the short way (0.1, not 0.10000000149); reading it back gives the same bits.
double shortest(float f) {
    if (!std::isfinite(f)) return f;
    char text[32];
    const auto end = std::to_chars(text, text + sizeof text, f).ptr;
    double d = f;
    std::from_chars(text, end, d);
    return d;
}

std::string part(const char* direction, const std::string& unit) { return unit.empty() ? direction : std::string(direction) + "_" + unit; }

Json rotation_json(Quat q) {
    const Vec3 f = rotate(q, {0, 0, -1}), r = rotate(q, {1, 0, 0}), u = rotate(q, {0, 1, 0});
    auto deg = [](float rad) { return std::round(double(rad) / kRadPerDeg * 1e4) / 1e4 + 0.0; };
    return {{"yaw_deg", deg(std::atan2(f.x, -f.z))}, {"pitch_deg", deg(std::asin(std::clamp(f.y, -1.0f, 1.0f)))}, {"roll_deg", deg(-std::atan2(r.y, u.y))}};
}

Error bad(const FieldDef& f, std::string expected, const Json& got) {
    Error e{"bad_argument", std::format("'{}' should be {}.", f.name, expected), f.name, {}, {}, {}};
    e.detail = {{"expected", expected}, {"received", got}};
    return e;
}

template <class T>
std::optional<Error> read_int(const FieldDef& f, const Json& v, void* p) {
    const bool whole = v.is_number_integer() || (v.is_number_float() && v.get<double>() == std::floor(v.get<double>()) && std::abs(v.get<double>()) < 9e15);
    if (!whole) return bad(f, "a whole number", v);
    if constexpr (std::is_unsigned_v<T>)
        if (!v.is_number_unsigned() && v.get<double>() < 0) return bad(f, "a whole number of 0 or more", v);
    if constexpr (sizeof(T) == 4)
        if ((v.get<double>() > double(std::numeric_limits<T>::max()) || v.get<double>() < double(std::numeric_limits<T>::lowest())))
        return bad(f, "a whole number that fits in 32 bits", v);
    *static_cast<T*>(p) = v.is_number_float() ? T(v.get<double>()) : v.get<T>();
    return std::nullopt;
}

template <class T>
std::optional<Error> read_vector(const FieldDef& f, const Json& v, Vec3T<T>& out, JsonMode mode) {
    if (mode == JsonMode::Exact) {
        if (!v.is_array() || v.size() != 3 || !v[0].is_number() || !v[1].is_number() || !v[2].is_number()) return bad(f, "three numbers", v);
        out = {v[0].get<T>(), v[1].get<T>(), v[2].get<T>()};
        return std::nullopt;
    }
    const std::string r = part("right", f.unit), u = part("up", f.unit), w = part("fwd", f.unit);
    const std::string expected = std::format("an object with {}, {} and {}", r, u, w);
    if (!v.is_object()) return bad(f, expected, v);
    double x = 0, y = 0, z = 0;
    for (const auto& [key, n] : v.items()) {
        double* to = key == r ? &x : key == u ? &y : key == w ? &z : nullptr;
        if (!to || !n.is_number()) return bad(f, expected, v);
        *to = n.get<double>();
    }
    out = {T(x), T(y), T(0.0 - z)};
    return std::nullopt;
}

}  // namespace

Json Error::json() const {
    Json j = {{"code", code}, {"message", message}};
    if (!arg.empty()) j["arg"] = arg;
    if (!detail.is_null()) for (const auto& [k, v] : detail.items()) j[k] = v;
    if (!did_you_mean.empty()) j["did_you_mean"] = did_you_mean;
    if (!fix.is_null()) j["fix"] = fix;
    return j;
}

void TypeDef::check_count(size_t expected) const {
    if (fields.size() != expected)
        throw std::logic_error(std::format("{} has {} fields but {} are described", name, expected, fields.size()));
}

const FieldDef* TypeDef::find(std::string_view field_name) const {
    for (const auto& f : fields) if (f.name == field_name) return &f;
    return nullptr;
}

Json field_json(const FieldDef& f, const void* object, const RefResolver* refs, JsonMode mode) {
    const void* p = f.at(object);
    if (!p) return nullptr;
    const bool exact = mode == JsonMode::Exact;
    auto vec = [&](auto v) -> Json {
        auto n = [](auto c) { return std::is_same_v<decltype(c), float> ? shortest(float(c)) : double(c); };
        if (exact) return Json::array({n(v.x), n(v.y), n(v.z)});
        return {{part("right", f.unit), n(v.x) + 0.0}, {part("up", f.unit), n(v.y) + 0.0}, {part("fwd", f.unit), 0.0 - n(v.z)}};
    };
    switch (f.type) {
        case FieldType::Bool: return *static_cast<const bool*>(p);
        case FieldType::I32: return *static_cast<const i32*>(p);
        case FieldType::U32: return *static_cast<const u32*>(p);
        case FieldType::I64: return *static_cast<const i64*>(p);
        case FieldType::U64: return *static_cast<const u64*>(p);
        case FieldType::F32: return shortest(*static_cast<const float*>(p));
        case FieldType::F64: return *static_cast<const double*>(p);
        case FieldType::Vec3: return vec(*static_cast<const Vec3*>(p));
        case FieldType::DVec3: return vec(*static_cast<const DVec3*>(p));
        case FieldType::Quat: {
            const Quat q = *static_cast<const Quat*>(p);
            return exact ? Json::array({shortest(q.x), shortest(q.y), shortest(q.z), shortest(q.w)}) : rotation_json(q);
        }
        case FieldType::String: return *static_cast<const std::string*>(p);
        case FieldType::Enum: {
            const u8 v = *static_cast<const u8*>(p);
            return v < f.names.size() ? Json(f.names[v]) : Json(v);
        }
        case FieldType::Ref: {
            const u64 id = static_cast<const EntityRef*>(p)->id;
            if (exact || !refs) return id;
            return id ? Json(refs->path_of(id)) : Json(nullptr);
        }
        case FieldType::StringList: return *static_cast<const std::vector<std::string>*>(p);
        case FieldType::Any: return *static_cast<const Json*>(p);
    }
    return nullptr;
}

std::optional<Error> read_field(const FieldDef& f, const Json& v, void* object, const RefResolver* refs, JsonMode mode) {
    void* slot = static_cast<std::byte*>(object) + f.offset;
    if (f.is_optional && v.is_null()) return std::nullopt;
    void* p = f.is_optional ? f.opt_make(slot) : slot;
    std::optional<Error> e;
    switch (f.type) {
        case FieldType::Bool:
            if (!v.is_boolean()) return bad(f, "true or false", v);
            *static_cast<bool*>(p) = v.get<bool>();
            break;
        case FieldType::I32: e = read_int<i32>(f, v, p); break;
        case FieldType::U32: e = read_int<u32>(f, v, p); break;
        case FieldType::I64: e = read_int<i64>(f, v, p); break;
        case FieldType::U64: e = read_int<u64>(f, v, p); break;
        case FieldType::F32:
        case FieldType::F64:
            if (!v.is_number()) return bad(f, "a number", v);
            if (f.type == FieldType::F32) *static_cast<float*>(p) = v.get<float>();
            else *static_cast<double*>(p) = v.get<double>();
            break;
        case FieldType::Vec3: e = read_vector(f, v, *static_cast<Vec3*>(p), mode); break;
        case FieldType::DVec3: e = read_vector(f, v, *static_cast<DVec3*>(p), mode); break;
        case FieldType::Quat: {
            Quat& q = *static_cast<Quat*>(p);
            if (mode == JsonMode::Exact) {
                if (!v.is_array() || v.size() != 4) return bad(f, "four numbers", v);
                q = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
            } else {
                float a[3]{};
                if (!v.is_object()) return bad(f, "an object with yaw_deg, pitch_deg and roll_deg", v);
                for (const auto& [key, n] : v.items()) {
                    const int i = key == "yaw_deg" ? 0 : key == "pitch_deg" ? 1 : key == "roll_deg" ? 2 : -1;
                    if (i < 0 || !n.is_number()) return bad(f, "an object with yaw_deg, pitch_deg and roll_deg", v);
                    a[i] = n.get<float>();
                }
                q = from_yaw_pitch_roll(a[0], a[1], a[2]);
            }
            break;
        }
        case FieldType::String:
            if (!v.is_string()) return bad(f, "text", v);
            *static_cast<std::string*>(p) = v.get<std::string>();
            break;
        case FieldType::Enum: {
            const auto it = v.is_string() ? std::ranges::find(f.names, v.get<std::string>()) : f.names.end();
            if (it == f.names.end()) {
                std::string all;
                for (const auto& n : f.names) all += (all.empty() ? "" : ", ") + n;
                Error b = bad(f, "one of " + all, v);
                if (v.is_string()) b.did_you_mean = closest(v.get<std::string>(), f.names);
                return b;
            }
            *static_cast<u8*>(p) = u8(it - f.names.begin());
            break;
        }
        case FieldType::Ref: {
            auto& r = *static_cast<EntityRef*>(p);
            if (mode == JsonMode::Exact || !refs) { e = read_int<u64>(f, v, &r.id); break; }
            if (!v.is_string()) return bad(f, "a path such as /ships/red_1", v);
            const auto path = v.get<std::string>();
            r.id = refs->id_of(path);
            if (!r.id) {
                Error u{"unknown_target", std::format("Nothing is at '{}'.", path), f.name, refs->similar_paths(path), {}, {}};
                return u;
            }
            break;
        }
        case FieldType::StringList: {
            auto& list = *static_cast<std::vector<std::string>*>(p);
            list.clear();
            if (v.is_string()) { list.push_back(v.get<std::string>()); break; }
            if (!v.is_array()) return bad(f, "a list of texts", v);
            for (const auto& i : v) {
                if (!i.is_string()) return bad(f, "a list of texts", v);
                list.push_back(i.get<std::string>());
            }
            break;
        }
        case FieldType::Any: *static_cast<Json*>(p) = v; break;
    }
    if (e) return e;
    if (f.ranged && v.is_number() && !(v.get<double>() >= f.low && v.get<double>() <= f.high))
        return bad(f, std::format("from {} to {}", f.low, f.high), v);
    return std::nullopt;
}

template <class Fn>
static auto visit_plain(const FieldDef& f, Fn&& fn) {  // fn(type tag) for every type that can live in the simulation
    switch (f.type) {
        case FieldType::Bool: return fn(std::type_identity<bool>{});
        case FieldType::I32: return fn(std::type_identity<i32>{});
        case FieldType::U32: return fn(std::type_identity<u32>{});
        case FieldType::I64: return fn(std::type_identity<i64>{});
        case FieldType::U64: return fn(std::type_identity<u64>{});
        case FieldType::F32: return fn(std::type_identity<float>{});
        case FieldType::F64: return fn(std::type_identity<double>{});
        case FieldType::Vec3: return fn(std::type_identity<Vec3>{});
        case FieldType::DVec3: return fn(std::type_identity<DVec3>{});
        case FieldType::Quat: return fn(std::type_identity<Quat>{});
        case FieldType::String: return fn(std::type_identity<std::string>{});
        case FieldType::Enum: return fn(std::type_identity<u8>{});
        case FieldType::Ref: return fn(std::type_identity<EntityRef>{});
        case FieldType::StringList: return fn(std::type_identity<std::vector<std::string>>{});
        default: return fn(std::type_identity<Json>{});
    }
}

bool field_equal(const FieldDef& f, const void* a, const void* b) {
    const void *x = f.at(a), *y = f.at(b);
    if (!x || !y) return x == y;
    return visit_plain(f, [&]<class T>(std::type_identity<T>) { return *static_cast<const T*>(x) == *static_cast<const T*>(y); });
}

void copy_field(const FieldDef& f, void* to, const void* from) {
    const void* x = f.at(from);
    void* y = f.at(to);
    if (x && y) visit_plain(f, [&]<class T>(std::type_identity<T>) { *static_cast<T*>(y) = *static_cast<const T*>(x); });
}

Json to_json(const TypeDef& t, const void* object, const RefResolver* refs, JsonMode mode) {
    Json j = Json::object();
    for (const auto& f : t.fields) {
        Json v = field_json(f, object, refs, mode);
        if (!(f.is_optional && v.is_null())) j[f.name] = std::move(v);
    }
    return j;
}

std::optional<Error> from_json(const TypeDef& t, const Json& value, void* object, const RefResolver* refs, JsonMode mode) {
    if (!value.is_object()) return Error{"bad_argument", std::format("{} needs an object.", t.name), {}, {}, {}, {}};
    for (const auto& [key, v] : value.items()) {
        const FieldDef* f = t.find(key);
        if (!f)
            for (const auto& g : t.fields) if (!g.old_name.empty() && g.old_name == key) f = &g;
        if (!f) {
            if (mode == JsonMode::Exact) continue;  // an old snapshot may hold a field that no longer exists
            std::vector<std::string> names;
            for (const auto& g : t.fields) names.push_back(g.name);
            Error e{"bad_argument", std::format("{} has no argument '{}'.", t.name, key), key, closest(key, names), {}, {}};
            e.detail = {{"arguments", names}};
            return e;
        }
        if (auto e = read_field(*f, v, object, refs, mode)) return e;
    }
    for (const auto& f : t.fields)
        if (f.required && mode == JsonMode::People && !value.contains(f.name))
            return Error{"bad_argument", std::format("{} needs '{}'{}.", t.name, f.name, f.help.empty() ? "" : ": " + f.help), f.name, {}, {}, {}};
    return std::nullopt;
}

void hash_fields(const TypeDef& t, const void* object, Hasher& h) {
    for (const auto& f : t.fields) {
        const void* p = f.at(object);
        if (f.is_optional) h.value(u8(p != nullptr));
        if (!p) continue;
        switch (f.type) {
            case FieldType::String: h.text(*static_cast<const std::string*>(p)); break;
            case FieldType::StringList: for (const auto& s : *static_cast<const std::vector<std::string>*>(p)) h.text(s); break;
            case FieldType::Any: h.text(static_cast<const Json*>(p)->dump()); break;
            default: h.bytes(p, visit_plain(f, []<class T>(std::type_identity<T>) { return sizeof(T); }));
        }
    }
}

Json type_schema(const TypeDef& t) {
    Json props = Json::object(), required = Json::array();
    const Instance sample = make_instance(t);
    for (const auto& f : t.fields) {
        Json s = Json::object();
        auto number = [] { return Json{{"type", "number"}}; };
        switch (f.type) {
            case FieldType::Bool: s["type"] = "boolean"; break;
            case FieldType::I32: case FieldType::I64: s["type"] = "integer"; break;
            case FieldType::U32: case FieldType::U64: s["type"] = "integer"; if (!f.ranged) s["minimum"] = 0; break;
            case FieldType::F32: case FieldType::F64: s["type"] = "number"; break;
            case FieldType::Vec3: case FieldType::DVec3:
                s["type"] = "object";
                s["properties"] = {{part("right", f.unit), number()}, {part("up", f.unit), number()}, {part("fwd", f.unit), number()}};
                s["additionalProperties"] = false;
                break;
            case FieldType::Quat:
                s["type"] = "object";
                s["properties"] = {{"yaw_deg", number()}, {"pitch_deg", number()}, {"roll_deg", number()}};
                s["additionalProperties"] = false;
                break;
            case FieldType::String: s["type"] = "string"; break;
            case FieldType::Enum: s["enum"] = f.names; break;
            case FieldType::Ref: s["type"] = "string"; s["pattern"] = "^/"; break;
            case FieldType::StringList: s["type"] = Json::array({"array", "string"}); s["items"] = {{"type", "string"}}; break;
            case FieldType::Any: break;
        }
        if (f.ranged) { s["minimum"] = f.low; s["maximum"] = f.high; }
        std::string text = f.help;
        if (!f.needs.empty()) text += (text.empty() ? "" : ". ") + std::string("Must have ") + f.needs;
        if (!text.empty()) s["description"] = text;
        if (f.required) required.push_back(f.name);
        else if (!f.is_optional && f.type != FieldType::Any && f.type != FieldType::Ref) s["default"] = field_json(f, sample.get(), nullptr, JsonMode::People);
        props[f.name] = std::move(s);
    }
    Json j = {{"$schema", "https://json-schema.org/draft/2020-12/schema"}, {"type", "object"}, {"properties", props}, {"additionalProperties", false}};
    if (!required.empty()) j["required"] = required;
    return j;
}

std::vector<std::string> closest(std::string_view word, const std::vector<std::string>& options, size_t limit) {
    std::vector<std::pair<size_t, std::string>> scored;
    for (const auto& o : options) {
        std::vector<size_t> row(o.size() + 1);
        for (size_t i = 0; i <= o.size(); ++i) row[i] = i;
        for (size_t i = 1; i <= word.size(); ++i) {
            size_t diagonal = row[0];
            row[0] = i;
            for (size_t k = 1; k <= o.size(); ++k) {
                const size_t up = row[k];
                row[k] = std::min({row[k] + 1, row[k - 1] + 1, diagonal + (word[i - 1] != o[k - 1])});
                diagonal = up;
            }
        }
        const bool contains = word.size() >= 3 && o.find(word) != std::string::npos;
        if (row[o.size()] <= std::max<size_t>(2, word.size() / 3) || contains) scored.emplace_back(contains ? 1 : row[o.size()], o);
    }
    std::ranges::stable_sort(scored, {}, &std::pair<size_t, std::string>::first);
    std::vector<std::string> out;
    for (size_t i = 0; i < std::min(limit, scored.size()); ++i) out.push_back(scored[i].second);
    return out;
}

}  // namespace ssg
