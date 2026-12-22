// Random numbers without stored state: the same inputs always give the same number.
// A draw added in one system never changes the numbers another system gets.
#pragma once
#include "base/base.h"

namespace ssg {

enum class Stream : u32 { Test = 0, Spread = 1, AiChoice = 2, Damage = 3 };  // never renumber: replays depend on it

u64 random_bits(u64 world_seed, u64 entity_id, Stream stream, u64 tick, u32 draw);

inline double random_unit(u64 seed, u64 id, Stream s, u64 tick, u32 draw) {  // 0 <= x < 1
    return static_cast<double>(random_bits(seed, id, s, tick, draw) >> 11) * 0x1.0p-53;
}

struct Hasher {  // XXH3-64 over plain bytes
    Hasher();
    ~Hasher();
    Hasher(const Hasher&) = delete;
    void bytes(const void* data, size_t size);
    template <class T> requires std::is_arithmetic_v<T>
    void value(T v) { bytes(&v, sizeof v); }
    void text(std::string_view s) { value<u64>(s.size()); bytes(s.data(), s.size()); }
    u64 digest() const;
private:
    void* state_;
};

u64 hash_bytes(const void* data, size_t size);
inline std::string hex(u64 v) { return std::format("{:016x}", v); }

}  // namespace ssg
