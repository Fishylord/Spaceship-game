// Unit tests for the foundation: reflection, commands, undo, repeatability, jobs, scripts and the pipe.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "tests/shared.h"

#include <doctest/doctest.h>

#include "access/pipe.h"
#include "access/replay.h"
#include "base/bytes.h"
#include "access/script.h"
#include "base/files.h"
#include "base/watch.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

using namespace ssg;

namespace {

double roll(u32& n) { return random_unit(99, 1, Stream::Test, 0, n++); }

void randomise(const FieldDef& f, void* object, u32& n) {
    void* p = f.at(object);
    auto real = [&] { return (roll(n) - 0.5) * std::pow(10.0, std::floor(roll(n) * 12) - 3); };
    switch (f.type) {
        case FieldType::Bool: *static_cast<bool*>(p) = roll(n) < 0.5; break;
        case FieldType::I32: *static_cast<i32*>(p) = i32(real()); break;
        case FieldType::U32: *static_cast<u32*>(p) = u32(roll(n) * 4e9); break;
        case FieldType::I64: *static_cast<i64*>(p) = i64(real()); break;
        case FieldType::U64: *static_cast<u64*>(p) = random_bits(1, 2, Stream::Test, 3, n++); break;
        case FieldType::F32: *static_cast<float*>(p) = float(real()); break;
        case FieldType::F64: *static_cast<double*>(p) = real(); break;
        case FieldType::Vec3: *static_cast<Vec3*>(p) = {float(real()), float(real()), roll(n) < 0.2 ? -0.0f : float(real())}; break;
        case FieldType::DVec3: *static_cast<DVec3*>(p) = {real(), real(), roll(n) < 0.2 ? -0.0 : real()}; break;
        case FieldType::Quat: *static_cast<Quat*>(p) = normalized(Quat{float(roll(n)), float(roll(n)), float(roll(n)), float(roll(n)) + 0.1f}); break;
        case FieldType::String: *static_cast<std::string*>(p) = hex(random_bits(1, 2, Stream::Test, 4, n++)).substr(0, size_t(roll(n) * 16)); break;
        case FieldType::Enum: *static_cast<u8*>(p) = u8(roll(n) * double(f.names.size())); break;
        case FieldType::Ref: static_cast<EntityRef*>(p)->id = u64(roll(n) * 1000); break;
        default: FAIL("unexpected field type in a component"); break;
    }
}

struct Game {
    Jobs& jobs;
    World world;
    Access access{world, jobs};
    Loop loop{access};
    explicit Game(Jobs& j, u64 seed = 1) : jobs(j), world(seed) { world.catalog = ready_data(); access.reload_data(); access.after_tick(); }
    Json run(std::string cmd, Json args = Json::object(), Json extra = Json::object(), Caller who = Caller::Test) {
        Json e = {{"cmd", std::move(cmd)}, {"args", std::move(args)}};
        for (const auto& [k, v] : extra.items()) e[k] = v;
        return access.run(e, who);
    }
    std::string hash() const { return hex(world.hash().total); }
};

Jobs& pool() {
    static Jobs j(12);
    return j;
}

void fill(Game& g, int ships) {
    for (int i = 0; i < ships; ++i) {
        const double a = i * 0.37;
        const Json r = g.run("ship.spawn", {{"type", i % 2 ? "tie_ln" : "x_wing_t65b"}, {"id", std::format("s_{}", i)}, {"at", {{"right_m", a * 100}, {"up_m", -a}, {"fwd_m", 1e9 + a}}}, {"velocity", {{"right_mps", 3.3 * a}, {"fwd_mps", -a}}}});
        REQUIRE(r["ok"] == true);
        REQUIRE(g.run("ship.set_kinematics", {{"ship", std::format("/ships/s_{}", i)}, {"pitch_dps", a}, {"yaw_dps", 7 - a}, {"roll_dps", 1}})["ok"] == true);
    }
}

}  // namespace

TEST_CASE("every component survives JSON and copying without losing a bit") {
    u32 n = 0;
    for (const auto& c : components())
        for (int round = 0; round < 1000; ++round) {
            const Instance a = make_instance(c.type), b = make_instance(c.type);
            for (const auto& f : c.type.fields) randomise(f, a.get(), n);
            const std::string text = to_json(c.type, a.get(), nullptr, JsonMode::Exact).dump();
            REQUIRE(!from_json(c.type, Json::parse(text), b.get(), nullptr, JsonMode::Exact));
            Hasher x, y, z;
            hash_fields(c.type, a.get(), x);
            hash_fields(c.type, b.get(), y);
            hash_fields(c.type, clone(c.type, a.get()).get(), z);
            REQUIRE_MESSAGE(x.digest() == y.digest(), c.type.name, " ", text);
            REQUIRE(x.digest() == z.digest());
        }
}

TEST_CASE("a forgotten field is caught") {
    struct Three { float a; bool b; double c; };
    TypeDef t = describe<Three>("Three", "");
    t.field("a", &Three::a);
    t.field("c", &Three::c);
    CHECK_THROWS(t.check_complete<Three>());
    t.field("b", &Three::b);
    CHECK_NOTHROW(t.check_complete<Three>());
}

TEST_CASE("directions follow the conventions") {
    auto fwd = [](Quat q) { return rotate(q, {0, 0, -1}); };
    CHECK(fwd(from_yaw_pitch_roll(90, 0, 0)).x == doctest::Approx(1));    // right is +X
    CHECK(fwd(from_yaw_pitch_roll(0, 90, 0)).y == doctest::Approx(1));    // up is +Y
    CHECK(rotate(from_yaw_pitch_roll(0, 0, 90), {1, 0, 0}).y == doctest::Approx(-1));  // rolling right lowers the right wing
    for (const auto& [y, p, r] : {std::array{30.f, 20.f, 10.f}, std::array{-170.f, -60.f, 135.f}}) {
        FieldDef f;
        f.type = FieldType::Quat;
        const Quat q = from_yaw_pitch_roll(y, p, r);
        const Json j = field_json(f, &q, nullptr, JsonMode::People);
        CHECK(j["yaw_deg"].get<double>() == doctest::Approx(y).epsilon(1e-4));
        CHECK(j["pitch_deg"].get<double>() == doctest::Approx(p).epsilon(1e-4));
        CHECK(j["roll_deg"].get<double>() == doctest::Approx(r).epsilon(1e-4));
    }
}

TEST_CASE("every command is described and its example passes a dry run without changing anything") {
    Game g(pool());
    REQUIRE(g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "tie_1"}, {"at", {{"fwd_m", 900}}}})["ok"] == true);  // some examples need a second ship
    REQUIRE(g.run("ship.spawn", {{"type", "x_wing_t65b"}, {"id", "red_1"}})["ok"] == true);
    REQUIRE(g.run("ship.despawn", {{"ship", "/ships/red_1"}})["ok"] == true);
    const std::string empty = g.hash();
    REQUIRE(g.run("cmd.undo")["ok"] == true);
    g.run("sim.pause");
    g.access.start_recording();
    for (const auto& [name, d] : g.access.commands.all()) {
        CAPTURE(name);
        CHECK(!d.help.empty());
        CHECK(!d.examples.empty());
        for (const auto& example : d.examples) {
            const bool spawns = name == "ship.spawn";  // its example uses the name of the ship the others need
            if (spawns) REQUIRE(g.run("ship.despawn", {{"ship", "/ships/red_1"}})["ok"] == true);
            const std::string before = g.hash();
            const Json r = g.run(name, example, {{"dry_run", true}});
            CHECK_MESSAGE(r["ok"] == true, r.dump());
            CHECK(g.hash() == before);
            if (spawns) REQUIRE(g.run("cmd.undo")["ok"] == true);
        }
    }
    CHECK(g.hash() != empty);
}

TEST_CASE("mistakes come back with a correction") {
    Game g(pool());
    REQUIRE(g.run("ship.spawn", {{"type", "cr90_corvette"}, {"id", "cr90_02"}})["ok"] == true);
    Json r = g.run("ship.set_kinematics", {{"ship", "/ships/cr90_2"}, {"yaw_dps", 5}});
    CHECK(r["error"]["code"] == "unknown_target");
    CHECK(r["error"]["did_you_mean"][0] == "/ships/cr90_02");
    CHECK(g.run(r["error"]["fix"]["cmd"], r["error"]["fix"]["args"])["ok"] == true);
    CHECK(g.run("cmd.search", {{"text", "spawn ship"}})["result"]["commands"][0]["name"] == "ship.spawn");  // before ship.despawn
    CHECK(has_text(g.run("render.screenshot")["error"]["message"].get<std::string>(), "graphics"));
    r = g.run("ship.spwan");
    CHECK(r["error"]["code"] == "unknown_command");
    CHECK(r["error"]["did_you_mean"][0] == "ship.spawn");
    r = g.run("ship.set_kinematics", {{"ship", "/ships/cr90_02"}, {"yaw_dps", 5000}});
    CHECK(r["error"]["code"] == "bad_argument");
    CHECK(r["error"]["received"] == 5000);
}

TEST_CASE("10,000 random calls never crash and always answer") {
    Game g(pool());
    fill(g, 3);
    u32 n = 0;
    std::vector<std::string> names;
    for (const auto& [name, d] : g.access.commands.all()) if (name != "sim.snapshot" && name != "query.sample") names.push_back(name);
    std::function<Json(int)> junk = [&](int depth) -> Json {
        switch (int(roll(n) * (depth > 2 ? 6 : 8))) {
            case 0: return nullptr;
            case 1: return roll(n) < 0.5;
            case 2: return i64((roll(n) - 0.5) * 1e6);
            case 3: return (roll(n) - 0.5) * 1e300;
            case 4: return "/ships/s_" + std::to_string(int(roll(n) * 5));
            case 5: return std::string("red'\"\n\\ \xC3\xA9");
            case 6: { Json a = Json::array(); for (int i = 0; i < int(roll(n) * 4); ++i) a.push_back(junk(depth + 1)); return a; }
            default: { Json o = Json::object(); for (const char* k : {"right_m", "yaw_deg", "cmd", "x"}) if (roll(n) < 0.4) o[k] = junk(depth + 1); return o; }
        }
    };
    int good = 0;
    for (int i = 0; i < 10'000; ++i) {
        const auto& name = names[size_t(roll(n) * double(names.size()))];
        Json args = Json::object();
        for (const auto& f : g.access.commands.find(name)->args.fields) if (roll(n) < 0.7) args[f.name] = junk(0);
        if (roll(n) < 0.05) args = junk(0);
        const Json r = g.run(name, args);
        REQUIRE(r.contains("ok"));
        if (r["ok"] == true) ++good; else REQUIRE(r["error"]["code"].is_string());
        if (i % 50 == 0) g.loop.tick_once();
    }
    CHECK(good > 100);
}

TEST_CASE("undoing everything gives back the starting state") {
    Game g(pool());
    fill(g, 20);
    const std::string start = g.hash();
    u32 n = 0;
    int edits = 0;
    while (edits < 100) {
        const std::string ship = std::format("/ships/s_{}", int(roll(n) * 30));
        const double pick = roll(n);
        const Json r = pick < 0.3   ? g.run("ship.spawn", {{"type", "tie_ln"}, {"id", ship.substr(7)}})
                       : pick < 0.5 ? g.run("ship.despawn", {{"ship", ship}})
                                    : g.run("ship.set_kinematics", {{"ship", ship}, {"yaw_dps", roll(n) * 100}, {"at", {{"up_m", roll(n)}}}});
        edits += r["ok"] == true;
    }
    CHECK(g.hash() != start);
    CHECK(g.run("cmd.undo", {{"count", 100}})["result"]["undone"].size() == 100);
    CHECK(g.hash() == start);
}

TEST_CASE("undo refuses when the simulation has moved on, but still removes a spawned ship") {
    Game g(pool());
    const std::string empty = g.hash();
    g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "a"}, {"velocity", {{"fwd_mps", 10}}}});
    g.run("ship.set_kinematics", {{"ship", "/ships/a"}, {"at", {{"up_m", 5}, {"fwd_m", 5}}}});
    g.loop.tick_once();
    CHECK(g.run("cmd.undo")["error"]["code"] == "conflict");
    Game h(pool());
    h.run("ship.spawn", {{"type", "tie_ln"}, {"id", "a"}, {"velocity", {{"fwd_mps", 10}}}});
    h.loop.tick_once();
    CHECK(h.run("cmd.undo")["ok"] == true);
    CHECK(h.world.ordered().empty());
}

TEST_CASE("a failed batch changes nothing and says which item failed") {
    Game g(pool());
    const std::string before = g.hash();
    Json items = Json::array();
    for (int i = 0; i < 9; ++i) items.push_back({{"cmd", "ship.spawn"}, {"args", {{"type", "tie_ln"}, {"id", std::format("t_{}", i)}}}});
    items.push_back({{"cmd", "ship.spawn"}, {"args", {{"type", "tie_ln"}, {"id", "t_3"}}}});
    const Json r = g.run("cmd.batch", {{"items", items}});
    CHECK(r["error"]["index"] == 9);
    CHECK(g.hash() == before);
    CHECK(g.world.paths().empty());
}

TEST_CASE("scheduled commands run on their tick, and a repeated request only counts once") {
    Game g(pool());
    CHECK(g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "later"}}, {{"at_tick", 3}})["pending"] == true);
    for (int i = 0; i < 3; ++i) { CHECK(!g.world.id_of("/ships/later")); g.loop.tick_once(); }
    g.loop.tick_once();
    CHECK(g.world.id_of("/ships/later"));
    const Json once = g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "one"}}, {{"request_id", "abc"}});
    CHECK(g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "one"}}, {{"request_id", "abc"}}) == once);
}

TEST_CASE("the same run gives the same hashes, with any number of workers") {
    auto run = [](Jobs& jobs) {
        Game g(jobs, 7);
        fill(g, 1200);
        std::vector<StateHash> h;
        for (int i = 0; i < 600; ++i) {
            if (i == 200) g.run("ship.despawn", {{"ship", "/ships/s_17"}});
            g.loop.tick_once();
            if (g.world.tick % 60 == 0) h.push_back(g.world.hash());
        }
        return h;
    };
    Jobs one(1);
    const auto a = run(one), b = run(pool()), c = run(pool());
    CHECK(compare(a, b) == "");
    CHECK(compare(b, c) == "");
    auto broken = b;
    broken[4].sections[2].second ^= 1;
    broken[4].total ^= 1;
    CHECK(compare(a, broken) == "tick 300, Transform");
}

TEST_CASE("a snapshot continues exactly where the original went") {
    Game a(pool(), 5), b(pool(), 1);
    fill(a, 50);
    for (int i = 0; i < 600; ++i) a.loop.tick_once();
    const Json saved = Json::parse(a.world.save().dump());
    REQUIRE(!b.world.load(saved));
    Game quick(pool(), 1);
    const std::string bytes = *unpack(pack(a.world.save_bytes()));
    REQUIRE(!quick.world.load_bytes(bytes));
    CHECK(a.hash() == quick.hash());
    for (const size_t cut : {size_t(3), size_t(40), bytes.size() / 2, bytes.size() - 1}) CHECK(quick.world.load_bytes(std::string_view(bytes).substr(0, cut)));
    CHECK(a.hash() == quick.hash());  // a damaged one changes nothing
    CHECK(a.hash() == b.hash());
    for (int i = 0; i < 600; ++i) { a.loop.tick_once(); b.loop.tick_once(); quick.loop.tick_once(); }
    CHECK(a.hash() == b.hash());
    CHECK(a.hash() == quick.hash());
    a.run("ship.spawn", {{"type", "tie_ln"}, {"id", "new"}});
    b.run("ship.spawn", {{"type", "tie_ln"}, {"id", "new"}});
    CHECK(a.hash() == b.hash());  // ids go on from the same number

    Json old = saved;  // as if written before a field existed
    old["entities"][0]["components"]["Ship"].erase("side");
    old["entities"][0]["components"]["Ship"]["gone_field"] = 1;
    CHECK(!b.world.load(old));
    Json damaged = saved;
    damaged["entities"][3]["components"]["Transform"]["pos_m"] = "here";
    const std::string before = b.hash();
    CHECK(b.world.load(damaged));
    CHECK(b.hash() == before);
}

TEST_CASE("a replay of the command log matches every hash, and a changed one is caught") {
    Game g(pool(), 3);
    g.access.start_recording();
    for (int i = 0; i < 300; ++i) {
        if (i == 0) fill(g, 10);
        if (i == 70) g.run("ship.set_kinematics", {{"ship", "/ships/s_4"}, {"velocity", {{"up_mps", 12.5}}}}, Json::object(), Caller::Agent);
        if (i == 71) g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "s_4"}});  // refused: must not be recorded
        if (i == 90) for (const char* cmd : {"helm.set_throttle", "helm.set_turn"}) CHECK(g.run(cmd, cmd[9] == 't' && cmd[10] == 'h' ? Json{{"ship", "/ships/s_0"}, {"value", 1}} : Json{{"ship", "/ships/s_0"}, {"pitch", 0.4}})["ok"] == true);
        if (i == 120) {  // a ship file saved in mid flight
            std::string text = g.world.catalog->texts.at("ships/x_wing_t65b/ship.json");
            text.replace(text.find("\"pitch_dps\": 90"), 15, "\"pitch_dps\": 45");
            CHECK(g.run("data.reload", {{"files", {{"ships/x_wing_t65b/ship.json", text}}}})["result"]["changed"][0] == "x_wing_t65b");
            CHECK(g.world.get<Handling>(g.world.id_of("/ships/s_0"))->pitch_dps == 45);
        }
        if (i == 150) { g.run("ship.despawn", {{"ship", "/ships/s_2"}}); g.run("cmd.undo"); }
        if (i == 160) g.run("ship.spawn", {{"type", "tie_ln"}, {"id", "stamped"}}, {{"at_tick", 200}});
        g.loop.tick_once();
    }
    const Json file = *read_replay(project_root() / g.access.save_replay("unit_test"));
    const ReplayResult good = replay(file, pool());
    CHECK_MESSAGE(good.same, good.difference);
    CHECK(good.checked == 6);
    Json changed = file;
    for (auto& c : changed["commands"]) if (c["tick"] == 70) c["args"]["velocity"]["up_mps"] = 12.500001;
    CHECK(replay(changed, pool()).difference == "tick 120, Transform");
}

TEST_CASE("random numbers depend only on their inputs and are spread evenly") {
    CHECK(random_bits(1, 2, Stream::Spread, 3, 4) == random_bits(1, 2, Stream::Spread, 3, 4));
    CHECK(random_bits(1, 2, Stream::Spread, 3, 4) != random_bits(1, 2, Stream::Damage, 3, 4));
    CHECK(random_bits(1, 2, Stream::Spread, 3, 4) != random_bits(1, 2, Stream::Spread, 3, 5));
    std::array<int, 10> bins{};
    for (u32 i = 0; i < 100'000; ++i) ++bins[size_t(random_unit(1, i, Stream::Test, 0, 0) * 10)];
    for (const int b : bins) CHECK(std::abs(b - 10'000) < 500);
}

TEST_CASE("job results are joined in order, and low priority jobs all finish") {
    const auto out = pool().collect<u32>(10'000, 64, Priority::High, [](u32 begin, u32 end, std::vector<u32>& list) {
        for (u32 i = begin; i < end; ++i) if (i % 3 == 0) list.push_back(i);
    });
    REQUIRE(out.size() == 3334);
    CHECK(std::ranges::is_sorted(out));
    std::atomic<int> done{0};
    for (int i = 0; i < 100; ++i) pool().run_low([&] { ++done; });
    pool().wait_low();
    CHECK(done == 100);
}

TEST_CASE("queries find, filter and page") {
    Game g(pool());
    fill(g, 30);
    auto get = [&](Json args) { return g.run("query.get", std::move(args)); };
    CHECK(get({{"paths", "/ships/*"}})["result"]["matches"] == 30);
    CHECK(get({{"paths", "/ships/*"}, {"where", "type == 'tie_ln' && turn_rate_radps.right_radps > 0.1"}})["result"]["matches"] == 7);
    CHECK(get({{"paths", "/ships/*"}, {"where", "type == 'cr90_corvette' || type == 'tie_ln'"}})["result"]["matches"] == 15);
    const Json page = get({{"paths", "/ships/*"}, {"limit", 12}, {"cursor", 24}, {"fields", {"side", "pos_m"}}})["result"];
    CHECK(page["rows"].size() == 6);
    CHECK(!page.contains("next_cursor"));
    CHECK(page["rows"][0]["value"].size() == 2);
    CHECK(get({{"paths", "/ships/s_4/side"}})["result"]["rows"][0]["value"] == "neutral");
    CHECK(get({{"paths", "/ships/s_444"}})["error"]["code"] == "unknown_target");
    CHECK(get({{"paths", "/ships/*"}, {"where", "type = 3"}})["error"]["code"] == "bad_argument");
    for (const char* p : {"/", "/commands", "/types", "/types/ship", "/ships", "/sim/time", "/engine/loop", "/engine/hash", "/engine/command_log", "/engine/log", "/data/ships", "/data/ships/tie_ln"}) CHECK_MESSAGE(get({{"paths", p}})["ok"] == true, p);
}

TEST_CASE("scripts cannot reach outside the game or hang it") {
    auto outcome = [](const std::string& body) {
        const fs::path file = fs::temp_directory_path() / "ssg_script_test.luau";
        write_text(file, "local function setup()\n" + body + "\nend\nsg.scenario{ setup = setup, limit_s = 0.1 }");
        const ScenarioResult r = run_scenario(file, pool());
        fs::remove(file);
        return r;
    };
    CHECK(outcome("sg.test.finish()").passed);
    for (const char* bad : {"os.time()", "io.open('x')", "math.random()", "setmetatable({}, { __mode = 'k' })", "string.len = nil", "sg.ship = nil", "sg.ship.spawn = nil", "coroutine.create(print)", "require('x')", "loadstring('x')()"}) {
        const ScenarioResult r = outcome(std::string(bad) + " sg.test.finish()");
        CHECK_MESSAGE(!r.passed, std::string(bad));
    }
    CHECK(has_text(outcome("while true do end").message, "too much work"));
    CHECK(has_text(outcome("local t = {} for i = 1, 1e6 do t[i] = string.rep('x', 1e5) .. i end").message, "memory"));
    CHECK(has_text(outcome("").message, "not finished"));
}

TEST_CASE("the file watcher reports a saved file") {
    const fs::path dir = fs::temp_directory_path() / "ssg_watch_test";
    fs::create_directories(dir);
    std::promise<std::vector<fs::path>> seen;
    std::once_flag once;
    {
        FileWatcher w(dir, [&](const auto& files) { std::call_once(once, [&] { seen.set_value(files); }); });
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        write_text(dir / "a.txt", "hello");
        auto f = seen.get_future();
        REQUIRE(f.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        const auto files = f.get();
        REQUIRE(files.size() == 1);
        CHECK(files[0].filename() == "a.txt");
    }
    fs::remove_all(dir);
}

TEST_CASE("a broken ship file keeps the old values and names the file and line") {
    const fs::path dir = fs::temp_directory_path() / "ssg_data_test";
    const fs::path file = dir / "ships" / "tie_ln" / "layout.json";
    write_text(file, *read_text(project_root() / "data" / "ships" / "tie_ln" / "layout.json"));
    write_text(dir / "materials.json", *read_text(project_root() / "data" / "materials.json"));
    const CatalogLoad first = load_catalog(dir, Catalog{});
    REQUIRE(first.errors.empty());
    REQUIRE(first.changed == std::vector<std::string>{"tie_ln"});
    write_text(file, "{\n \"id\": \"tie_ln\",\n \"name\": oops\n}");
    const CatalogLoad second = load_catalog(dir, *first.catalog);
    REQUIRE(second.errors.size() == 1);
    CHECK(second.errors[0].detail["line"] == 3);
    CHECK(second.catalog->ships.at("tie_ln").name == first.catalog->ships.at("tie_ln").name);
    fs::remove_all(dir);
}

TEST_CASE("a program can connect, run commands and read the answers over the pipe") {
    Game g(pool());
    bool asked_to_end = false;
    PipeServer server(g.access, {"test", "t", "dev"}, [&] { asked_to_end = true; });
    g.loop.start(true);
    const HANDLE pipe = CreateFileA(server.name().c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    REQUIRE(pipe != INVALID_HANDLE_VALUE);
    auto ask = [&](Json message) {
        const std::string line = message.dump() + "\n";
        DWORD n;
        WriteFile(pipe, line.data(), DWORD(line.size()), &n, nullptr);
        std::string got;
        char c;
        while (ReadFile(pipe, &c, 1, &n, nullptr) && n && c != '\n') got += c;
        return Json::parse(got);
    };
    CHECK(ask({{"id", 1}, {"method", "hello"}})["result"]["mode"] == "test");
    Json r = ask({{"id", 2}, {"method", "run"}, {"params", {{"commands", Json::array({{{"cmd", "ship.spawn"}, {"args", {{"type", "tie_ln"}, {"id", "p"}, {"velocity", {{"fwd_mps", 60}}}}}}})}}}});
    CHECK(r["id"] == 2);
    CHECK(r["result"]["ok"] == true);
    r = ask({{"id", 3}, {"method", "run"}, {"params", {{"commands", Json::array({{{"cmd", "sim.step"}, {"args", {{"ticks", 120}}}}, {{"cmd", "query.get"}, {"args", {{"paths", "/ships/p/pos_m"}}}}})}}}});
    CHECK(r["result"]["results"][1]["result"]["rows"][0]["value"]["fwd_m"].get<double>() == doctest::Approx(120));
    CHECK(ask({{"id", 4}, {"method", "nonsense"}}).contains("error"));
    DWORD n;
    WriteFile(pipe, "not json\n", 9, &n, nullptr);
    char c;
    std::string got;
    while (ReadFile(pipe, &c, 1, &n, nullptr) && n && c != '\n') got += c;
    CHECK(Json::parse(got).contains("error"));
    CHECK(ask({{"id", 5}, {"method", "shutdown"}})["result"]["ok"] == true);
    CHECK(asked_to_end);
    CloseHandle(pipe);
    g.access.close();
}
