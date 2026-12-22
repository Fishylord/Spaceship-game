// Plain bytes for snapshots and replays, and packing them small.
#pragma once
#include "base/reflect.h"

namespace ssg {

struct ByteWriter {
    std::string data;
    void raw(const void* p, size_t n) { data.append(static_cast<const char*>(p), n); }
    template <class T> requires std::is_arithmetic_v<T>
    void value(T v) { raw(&v, sizeof v); }
    void text(std::string_view s) { value(u32(s.size())); raw(s.data(), s.size()); }
};

struct ByteReader {  // throws std::runtime_error when the data ends early
    std::string_view data;
    size_t at = 0;
    std::string_view raw(size_t n) {
        if (n > data.size() - at) throw std::runtime_error("the file ends too early");
        at += n;
        return data.substr(at - n, n);
    }
    template <class T> requires std::is_arithmetic_v<T>
    T value() { T v; std::memcpy(&v, raw(sizeof v).data(), sizeof v); return v; }
    std::string text() { const u32 n = value<u32>(); return std::string(raw(n)); }
};

void write_field(const FieldDef&, const void* object, ByteWriter&);
void read_field_bytes(const FieldDef&, void* object, ByteReader&);  // null object: skips the value

std::string pack(std::string_view bytes);
std::optional<std::string> unpack(std::string_view packed);  // nothing if it is damaged

}  // namespace ssg
