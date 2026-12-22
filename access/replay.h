// A replay is the starting state plus every command that came from outside. Running it again must give the same hashes.
#pragma once
#include "access/loop.h"

namespace ssg {

struct ReplayResult {
    bool same{};
    u64 checked{};
    std::string difference;  // the first tick and section that differ
};
ReplayResult replay(const Json& recording, Jobs& jobs);  // what Access::recording gives
std::optional<Json> read_replay(const fs::path& file);
std::string compare(const std::vector<StateHash>& a, const std::vector<StateHash>& b);  // empty if equal

}  // namespace ssg
