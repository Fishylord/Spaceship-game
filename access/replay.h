// A replay is the starting state plus every command that came from outside. Running it again must give the same hashes.
#pragma once
#include "access/loop.h"

namespace ssg {

struct Recording {
    Json start;                      // a snapshot
    std::vector<LoggedCommand> log;
    std::vector<StateHash> hashes;   // every 60 ticks
    u64 end_tick{};
    Json json() const;
};

struct ReplayResult {
    bool same{};
    u64 checked{};
    std::string difference;  // the first tick and section that differ
};
ReplayResult replay(const Json& recording, Jobs& jobs);
std::string compare(const std::vector<StateHash>& a, const std::vector<StateHash>& b);  // empty if equal

}  // namespace ssg
