#include "access/replay.h"
#include "base/bytes.h"
#include "base/files.h"

namespace ssg {

std::optional<Json> read_replay(const fs::path& file) {
    const auto text = read_text(file);
    const auto bytes = text ? unpack(*text) : std::nullopt;
    if (!bytes) return std::nullopt;
    Json j = Json::parse(*bytes, nullptr, false);
    return j.is_discarded() ? std::nullopt : std::optional(std::move(j));
}

std::string compare(const std::vector<StateHash>& a, const std::vector<StateHash>& b) {
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
        if (a[i].tick != b[i].tick) return std::format("tick {} against tick {}", a[i].tick, b[i].tick);
        if (a[i].total == b[i].total) continue;
        for (size_t k = 0; k < std::min(a[i].sections.size(), b[i].sections.size()); ++k)
            if (a[i].sections[k] != b[i].sections[k]) return std::format("tick {}, {}", a[i].tick, a[i].sections[k].first);
        return std::format("tick {}", a[i].tick);
    }
    return a.size() == b.size() ? "" : std::format("{} hashes against {}", a.size(), b.size());
}

ReplayResult replay(const Json& r, Jobs& jobs) {
    World world;
    if (auto e = world.load(r.at("start"))) return {false, 0, e->message};
    Access access(world, jobs);
    access.use_data(r.at("start").at("data").get<std::map<std::string, std::string>>());
    access.after_tick();
    Loop loop(access);
    std::vector<StateHash> mine, theirs;
    auto read_hash = [](const Json& h) {
        StateHash s{h.at("tick"), std::stoull(h.at("total").get<std::string>(), nullptr, 16), {}};
        for (const auto& [name, value] : h.at("sections").items()) s.sections.emplace_back(name, std::stoull(value.get<std::string>(), nullptr, 16));
        return s;
    };
    for (const auto& h : r.at("hashes")) theirs.push_back(read_hash(h));
    theirs.push_back(read_hash(r.at("end_hash")));
    const auto& commands = r.at("commands");
    size_t next = 0;
    const u64 end = r.at("end_tick");
    for (;;) {
        for (; next < commands.size() && commands[next].at("tick").get<u64>() == world.tick; ++next) {
            const auto& c = commands[next];
            const std::string who = c.at("caller");
            const Caller caller = who == "player" ? Caller::Player : who == "agent" ? Caller::Agent : Caller::Test;
            const Json reply = access.run({{"cmd", c.at("cmd")}, {"args", c.at("args")}}, caller);
            if (!reply.value("ok", false)) return {false, mine.size(), std::format("tick {}: {} failed this time: {}", world.tick, c.at("cmd").get<std::string>(), reply["error"]["message"].get<std::string>())};
        }
        if (world.tick >= end) break;
        loop.tick_once();
        if (world.tick % 60 == 0) mine.push_back(world.hash());
    }
    mine.push_back(world.hash());
    std::string difference = compare(theirs, mine);
    return {difference.empty(), mine.size(), std::move(difference)};
}

}  // namespace ssg
