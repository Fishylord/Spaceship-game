// The simulation without a window: scenario tests, replays, and a server that Claude can drive.
#include "access/pipe.h"
#include "access/replay.h"
#include "access/script.h"
#include "base/crash.h"
#include "base/files.h"
#include "base/watch.h"

#include <cstdio>

using namespace ssg;

namespace {

std::vector<fs::path> find_scenarios(const std::string& wanted) {
    if (fs::exists(wanted) && fs::is_regular_file(wanted)) return {wanted};
    std::vector<fs::path> out;
    for (const auto& f : fs::recursive_directory_iterator(project_root() / "data" / "scenarios"))
        if (f.path().extension() == ".luau" && (wanted == "all" || has_text(f.path().stem().string(), wanted))) out.push_back(f.path());
    std::ranges::sort(out);
    return out;
}

int run_scenarios(const std::string& wanted, Jobs& jobs) {
    const auto files = find_scenarios(wanted);
    Json list = Json::array();
    int failed = 0;
    for (const auto& f : files) {
        const double start = seconds_since_start();
        const ScenarioResult r = run_scenario(f, jobs);
        failed += !r.passed;
        Json j = {{"name", r.name}, {"passed", r.passed}, {"checks", r.checks}, {"ticks", r.ticks}, {"hash", hex(r.hash.total)}, {"ms", std::round((seconds_since_start() - start) * 1000)}};
        if (!r.passed) { j["message"] = r.message; j["replay"] = r.replay; }
        list.push_back(std::move(j));
    }
    if (files.empty()) { failed = 1; log_error("no scenario matches '{}'", wanted); }
    std::printf("%s\n", Json{{"scenarios", list}, {"passed", files.size() - size_t(files.empty() ? 0 : failed)}, {"failed", failed}}.dump(2).c_str());
    return failed ? 1 : 0;
}

int dump_schema(Jobs& jobs) {
    World world;
    Access access(world, jobs);
    Loop loop(access);
    Json c = Json::array();
    for (const auto& [name, def] : access.commands.all()) c.push_back(def.json());
    std::printf("%s\n", Json{{"commands", c}}.dump(2).c_str());
    return 0;
}

int serve(Jobs& jobs, bool paused, const std::string& restore) {
    World world;
    Access access(world, jobs);
    std::promise<void> ending;
    std::once_flag once;
    access.reload_data();
    Loop loop(access);
    if (!restore.empty())
        if (auto e = access.load_snapshot(restore)) { log_error("{}", e->message); return 1; }
    access.start_recording();
    FileWatcher watcher(project_root() / "data", [&](const auto&) { access.submit({{"cmd", "data.reload"}}, Caller::Player, [](Json) {}); });
    {
        PipeServer pipe(access, {"headless", build_id(), SSG_PRESET}, [&] { std::call_once(once, [&] { ending.set_value(); }); });
        loop.start(paused);
        log_info("headless ready on {}", pipe.name());
        ending.get_future().wait();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));  // lets the last reply go out
        access.close();
    }
    loop.stop();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    install_crash_handler();
    try {
        std::string run, replay_file, restore;
        bool dump = false, server = false, paused = false;
        u32 workers = 12;
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            auto next = [&] { if (i + 1 >= argc) throw std::runtime_error(a + " needs a value"); return std::string(argv[++i]); };
            if (a == "--run") run = next();
            else if (a == "--replay") replay_file = next();
            else if (a == "--serve") server = true;
            else if (a == "--paused") paused = true;
            else if (a == "--restore") restore = next();
            else if (a == "--workers") workers = u32(std::stoul(next()));
            else if (a == "--root") set_project_root(next());
            else if (a == "--dump-schema") dump = true;
            else throw std::runtime_error("unknown option " + a);
        }
        if (server) log_open("headless");
        Jobs jobs(workers);
        if (!run.empty()) return run_scenarios(run, jobs);
        if (dump) return dump_schema(jobs);
        if (server) return serve(jobs, paused, restore);
        if (!replay_file.empty()) {
            const auto recording = read_replay(replay_file);
            if (!recording) throw std::runtime_error(replay_file + " is missing, damaged or not a replay");
            if (recording->value("build", "") != build_id()) log_warn("this replay was made by another program or build; it only matches if the simulation code is the same");
            const ReplayResult r = replay(*recording, jobs);
            std::printf("%s\n", Json{{"same", r.same}, {"hashes_checked", r.checked}, {"difference", r.difference}}.dump(2).c_str());
            return r.same ? 0 : 1;
        }
        std::puts("headless --run <scenario or all> | --serve [--paused] [--restore file] | --replay file | --dump-schema   [--workers n] [--root folder]");
        return 2;
    } catch (const std::exception& e) {
        log_error("{}", e.what());
        return 1;
    }
}
