// One description per type. JSON, schemas, queries, hashing, snapshots and undo all read it.
//
//   auto& t = types().add<Ship>("Ship", "A ship in the world.");
//   t.field("side", &Ship::side).doc("Who it belongs to");
//   t.check_complete<Ship>();        // stops the program if a field was forgotten
#pragma once
#include "base/base.h"
#include "base/random.h"

namespace ssg {

struct EntityRef {  // a stable id; 0 means nothing. Written as a path such as /ships/red_1
    u64 id{};
    friend bool operator==(EntityRef, EntityRef) = default;
};

struct Error {
    std::string code, message, arg;
    std::vector<std::string> did_you_mean;
    Json fix, detail;
    Json json() const;
};

struct Result {
    std::optional<Error> error;
    Json value;
    explicit operator bool() const { return !error; }
};
inline Result ok(Json value = nullptr) { return {std::nullopt, std::move(value)}; }
inline Result fail(std::string code, std::string message, std::string arg = {}) {
    return {Error{std::move(code), std::move(message), std::move(arg), {}, {}, {}}, {}};
}

// Turns paths into ids and back. The world implements it.
struct RefResolver {
    virtual ~RefResolver() = default;
    virtual std::string path_of(u64 id) const = 0;
    virtual u64 id_of(std::string_view path) const = 0;  // 0 if there is none
    virtual std::vector<std::string> similar_paths(std::string_view path) const = 0;
};

enum class FieldType : u8 { Bool, I32, U32, I64, U64, F32, F64, Vec3, DVec3, Quat, String, Enum, Ref, StringList, Any };

// People: named directions, degrees and paths. Exact: raw numbers that restore the same bits.
enum class JsonMode : u8 { People, Exact };

struct FieldDef {
    std::string name, help, unit, old_name;
    FieldType type{};
    u32 offset{}, size{}, align{};
    bool derived{}, required{}, ranged{}, is_optional{};
    double low{}, high{};
    std::vector<std::string> names;                              // for enums
    std::string needs;                                           // for references: the component the target must have
    void* (*opt_get)(void*){};                                   // null if the optional is empty
    void* (*opt_make)(void*){};

    FieldDef& doc(std::string s) { help = std::move(s); return *this; }
    FieldDef& in(std::string u) { unit = std::move(u); return *this; }  // unit suffix for vector parts
    FieldDef& range(double a, double b) { ranged = true; low = a; high = b; return *this; }
    FieldDef& need() { required = true; return *this; }
    FieldDef& is_derived() { derived = true; return *this; }
    FieldDef& one_of(std::vector<std::string> n) { names = std::move(n); return *this; }
    FieldDef& has(std::string component) { needs = std::move(component); return *this; }
    FieldDef& was(std::string n) { old_name = std::move(n); return *this; }

    void* at(void* object) const {
        void* p = static_cast<std::byte*>(object) + offset;
        return is_optional ? opt_get(p) : p;
    }
    const void* at(const void* object) const { return at(const_cast<void*>(object)); }
};

template <class M> struct FieldTypeOf;
#define SSG_FIELD(Cpp, Kind) template <> struct FieldTypeOf<Cpp> { static constexpr FieldType value = FieldType::Kind; };
SSG_FIELD(bool, Bool) SSG_FIELD(i32, I32) SSG_FIELD(u32, U32) SSG_FIELD(i64, I64) SSG_FIELD(u64, U64)
SSG_FIELD(float, F32) SSG_FIELD(double, F64) SSG_FIELD(Vec3, Vec3) SSG_FIELD(DVec3, DVec3) SSG_FIELD(Quat, Quat)
SSG_FIELD(std::string, String) SSG_FIELD(EntityRef, Ref) SSG_FIELD(std::vector<std::string>, StringList) SSG_FIELD(Json, Any)
#undef SSG_FIELD
template <class M> requires std::is_enum_v<M>
struct FieldTypeOf<M> {
    static_assert(sizeof(M) == 1, "enums in described types use one byte");
    static constexpr FieldType value = FieldType::Enum;
};

namespace detail {
struct AnyField { template <class T> constexpr operator T() const; };
template <class T, class... A> consteval size_t count_fields() {
    if constexpr (requires { T{A{}..., AnyField{}}; }) return count_fields<T, A..., AnyField>();
    else return sizeof...(A);
}
template <class M> struct Unwrap { using type = M; static constexpr bool optional = false; };
template <class M> struct Unwrap<std::optional<M>> { using type = M; static constexpr bool optional = true; };
}  // namespace detail

struct TypeDef {
    std::string name, help;
    u32 size{};
    std::deque<FieldDef> fields;  // deque: field() hands out references that must stay valid
    void* (*make)(){};
    void (*free)(void*){};
    void (*copy)(void* to, const void* from){};

    template <class T, class M>
    FieldDef& field(std::string field_name, M T::*member) {
        using U = detail::Unwrap<M>;
        static const T sample{};
        FieldDef f;
        f.name = std::move(field_name);
        f.type = FieldTypeOf<typename U::type>::value;
        f.offset = u32(reinterpret_cast<const char*>(&(sample.*member)) - reinterpret_cast<const char*>(&sample));
        f.size = sizeof(M);
        f.align = alignof(M);
        if constexpr (U::optional) {
            f.is_optional = true;
            f.opt_get = [](void* p) -> void* { auto& o = *static_cast<M*>(p); return o ? &*o : nullptr; };
            f.opt_make = [](void* p) -> void* { return &static_cast<M*>(p)->emplace(); };
        }
        return fields.emplace_back(std::move(f));
    }

    template <class T> void check_complete() const { check_count(detail::count_fields<T>()); }
    void check_count(size_t expected) const;
    const FieldDef* find(std::string_view field_name) const;
};

using Instance = std::shared_ptr<void>;
inline Instance make_instance(const TypeDef& t) { return Instance(t.make(), t.free); }
inline Instance clone(const TypeDef& t, const void* from) { auto i = make_instance(t); t.copy(i.get(), from); return i; }

template <class T>
TypeDef describe(std::string name, std::string help) {
    TypeDef t;
    t.name = std::move(name);
    t.help = std::move(help);
    t.size = sizeof(T);
    t.make = []() -> void* { return new T{}; };
    t.free = [](void* p) { delete static_cast<T*>(p); };
    t.copy = [](void* to, const void* from) { *static_cast<T*>(to) = *static_cast<const T*>(from); };
    return t;
}

Json field_json(const FieldDef&, const void* object, const RefResolver*, JsonMode);
std::optional<Error> read_field(const FieldDef&, const Json& value, void* object, const RefResolver*, JsonMode);
bool field_equal(const FieldDef&, const void* a, const void* b);
void copy_field(const FieldDef&, void* to, const void* from);

Json to_json(const TypeDef&, const void* object, const RefResolver*, JsonMode);
// Sets the fields named in `value`. Unknown names, wrong types, values out of range and missing required fields are errors.
std::optional<Error> from_json(const TypeDef&, const Json& value, void* object, const RefResolver*, JsonMode);
void hash_fields(const TypeDef&, const void* object, Hasher&);
Json type_schema(const TypeDef&);  // JSON Schema 2020-12

template <class Fn>
auto visit_field(const FieldDef& f, Fn&& fn) {  // fn(type tag) for every type that can live in the simulation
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

std::vector<std::string> closest(std::string_view word, const std::vector<std::string>& options, size_t limit = 3);

}  // namespace ssg
