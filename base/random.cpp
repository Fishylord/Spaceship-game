#include "base/random.h"

#include <xxhash.h>

namespace ssg {

u64 random_bits(u64 world_seed, u64 entity_id, Stream stream, u64 tick, u32 draw) {
    const u64 key[4] = {world_seed, entity_id, tick, (u64(stream) << 32) | draw};
    return XXH3_64bits(key, sizeof key);
}

static XXH3_state_t* st(void* p) { return static_cast<XXH3_state_t*>(p); }

Hasher::Hasher() : state_(XXH3_createState()) { XXH3_64bits_reset(st(state_)); }
Hasher::~Hasher() { XXH3_freeState(st(state_)); }
void Hasher::bytes(const void* data, size_t size) { XXH3_64bits_update(st(state_), data, size); }
u64 Hasher::digest() const { return XXH3_64bits_digest(st(state_)); }
u64 hash_bytes(const void* data, size_t size) { return XXH3_64bits(data, size); }

}  // namespace ssg
