#include "base/bytes.h"

#include <zstd.h>

namespace ssg {
namespace {
template <class T> constexpr bool is_plain = !std::is_same_v<T, std::string> && !std::is_same_v<T, std::vector<std::string>> && !std::is_same_v<T, Json>;
}

void write_field(const FieldDef& f, const void* object, ByteWriter& out) {
    const void* p = f.at(object);
    visit_field(f, [&]<class T>(std::type_identity<T>) {
        const T& v = *static_cast<const T*>(p);
        if constexpr (is_plain<T>) out.raw(&v, sizeof v);
        else if constexpr (std::is_same_v<T, std::string>) out.text(v);
        else out.text(Json(v).dump());
    });
}

void read_field_bytes(const FieldDef& f, void* object, ByteReader& in) {
    void* p = object ? f.at(object) : nullptr;
    visit_field(f, [&]<class T>(std::type_identity<T>) {
        if constexpr (is_plain<T>) { const auto b = in.raw(sizeof(T)); if (p) std::memcpy(p, b.data(), sizeof(T)); }
        else if constexpr (std::is_same_v<T, std::string>) { auto s = in.text(); if (p) *static_cast<T*>(p) = std::move(s); }
        else { auto s = in.text(); if (p) *static_cast<T*>(p) = Json::parse(s).template get<T>(); }
    });
}

std::string pack(std::string_view bytes) {
    std::string out(ZSTD_compressBound(bytes.size()), '\0');
    const size_t n = ZSTD_compress(out.data(), out.size(), bytes.data(), bytes.size(), 3);
    if (ZSTD_isError(n)) throw std::runtime_error(ZSTD_getErrorName(n));
    out.resize(n);
    return out;
}

std::optional<std::string> unpack(std::string_view packed) {
    const auto size = ZSTD_getFrameContentSize(packed.data(), packed.size());
    if (size == ZSTD_CONTENTSIZE_ERROR || size == ZSTD_CONTENTSIZE_UNKNOWN || size > (u64(1) << 32)) return std::nullopt;
    std::string out(size_t(size), '\0');
    const size_t n = ZSTD_decompress(out.data(), out.size(), packed.data(), packed.size());
    if (ZSTD_isError(n) || n != size) return std::nullopt;
    return out;
}

}  // namespace ssg
