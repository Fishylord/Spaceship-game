// The game with graphics: a window, or --offscreen for Claude and for tests.
#include "access/loop.h"
#include "access/pipe.h"
#include "base/crash.h"
#include "base/files.h"
#include "base/watch.h"
#include "engine/renderer.h"
#include "engine/window.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

// Tells Windows to use the Direct3D 12 runtime that ships beside this program.
extern "C" {
__declspec(dllexport) extern const UINT D3D12SDKVersion = 621;
__declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\";
}

using namespace ssg;

namespace {

struct Options {
    bool offscreen{}, paused{}, checks{}, vsync = true, quiet{}, free_mouse{}, main_screen{};
    u32 width = 1600, height = 900, workers = 12;
    std::string restore, scene;
    double fail_gpu_after_s = 0;  // tests the crash report
};

void run_scene(Access& access, const std::string& name) {
    const fs::path file = project_root() / "data" / "scenes" / (name + ".json");
    const Json scene = Json::parse(read_text(file).value_or(""), nullptr, false);
    if (!scene.is_object()) throw std::runtime_error(std::format("{} is missing or not valid JSON", shown_path(file)));
    // Building the scene is one step; what the ships are told to do comes after it.
    Json edits = Json::array(), orders = Json::array();
    for (const Json& c : scene.value("commands", Json::array())) {
        const CommandDef* d = access.commands.find(c.value("cmd", ""));
        (d && d->kind != CommandKind::Edit ? orders : edits).push_back(c);
    }
    auto run = [&](const Json& command) {
        const Json r = access.run(command, Caller::Player);
        if (!r.value("ok", false)) throw std::runtime_error(std::format("{}: {}", shown_path(file), r["error"].value("message", "")));
    };
    run({{"cmd", "cmd.batch"}, {"args", {{"items", edits}}}});
    for (const Json& c : orders) run(c);
}

// Everything except the window's messages: the simulation on its own thread, and drawing on this one.
void play(const Options& o, Window* window) {
    Jobs jobs(o.workers);
    World world;
    Access access(world, jobs);
    access.reload_data();
    Loop loop(access);

    GpuOptions g;
    g.width = o.width;
    g.height = o.height;
    g.checks = o.checks;
    g.vsync = o.vsync;
    if (window) { g.window = window->handle(); window->size(g.width, g.height); }
    Gpu gpu(access, g);
    SceneFeed feed(access);
    Renderer renderer(gpu, access, feed, window);
    renderer.input().mouse_free = o.free_mouse;

    access.start_recording();
    if (!o.restore.empty()) { if (auto e = access.load_snapshot(o.restore)) throw std::runtime_error(e->message); }
    else if (!o.scene.empty() && o.scene != "none") run_scene(access, o.scene);
    access.after_tick();

    FileWatcher data(project_root() / "data", [&](const std::vector<fs::path>& files) {
        auto below = [&](const char* part) { return std::ranges::any_of(files, [&](const fs::path& f) { return shown_path(f).starts_with(std::string("data/") + part); }); };
        if (below("ships") || below("weapons")) access.submit({{"cmd", "data.reload"}}, Caller::Player, [](Json) {});
        if (below("input")) renderer.input().files_changed();
        if (below("ui")) renderer.ui().files_changed();
    });
    FileWatcher shaders(project_root() / "shaders", [&](const auto&) { renderer.shaders().files_changed(); });

    std::atomic<bool> quit{false};
    {
        PipeServer pipe(access, {o.offscreen ? "offscreen" : "window", build_id(), SSG_PRESET}, [&] { quit = true; });
        struct Closing { Access& a; ~Closing() { a.close(); } } closing{access};  // even after an error, so nobody waits for an answer that never comes
        access.open_host();
        if (window) access.submit({{"cmd", "ui.open"}, {"args", {{"screen", "hud"}}}}, Caller::Player, [](Json) {});
        loop.start(o.paused);
        log_info("game ready on {}", pipe.name());
        bool failed = false;
        while (!quit && !(window && window->closed())) {
            const double start = seconds_since_start();
            if (o.fail_gpu_after_s > 0 && start > o.fail_gpu_after_s && !failed) { failed = true; gpu.pretend_to_fail(); }
            access.pump_host();
            if (gpu.lost() || (window && window->minimised())) { Sleep(10); continue; }
            if (window) {
                u32 w = 0, h = 0;
                window->size(w, h);
                gpu.resize(w, h);
            }
            renderer.frame();
            if (!window)  // nothing to wait for without a screen, so keep to 60 a second
                if (const double left = start + 1.0 / 60 - seconds_since_start(); left > 0) Sleep(DWORD(left * 1000));
        }
        Sleep(50);  // lets the last reply go out
    }
    loop.stop();
    if (window) access.save_replay("last_flight");  // so that a flight that felt wrong can be looked at afterwards
    if (gpu.lost()) std::_Exit(0);  // taking apart a dead device is not safe, and everything worth keeping is written
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            auto next = [&] { if (i + 1 >= argc) throw std::runtime_error(a + " needs a value"); return std::string(argv[++i]); };
            if (a == "--offscreen") o.offscreen = o.quiet = true;
            else if (a == "--paused") o.paused = true;
            else if (a == "--checks") o.checks = true;
            else if (a == "--no-vsync") o.vsync = false;
            else if (a == "--quiet") o.quiet = true;
            else if (a == "--restore") o.restore = next();
            else if (a == "--free-mouse") o.free_mouse = true;  // for tests: never catches the mouse
            else if (a == "--main-screen") o.main_screen = true;  // else the second monitor, if there is one
            else if (a == "--scene") o.scene = next();
            else if (a == "--workers") o.workers = u32(std::stoul(next()));
            else if (a == "--width") o.width = u32(std::stoul(next()));
            else if (a == "--height") o.height = u32(std::stoul(next()));
            else if (a == "--root") set_project_root(next());
            else if (a == "--fail-gpu-after") o.fail_gpu_after_s = std::stod(next());
            else throw std::runtime_error("unknown option " + a);
        }
        log_open("game");
        install_crash_handler();
        if (o.offscreen) { play(o, nullptr); return 0; }
        if (o.scene.empty()) o.scene = "first_flight";
        Window window(L"Spaceship Game", o.width, o.height, o.main_screen);
        std::exception_ptr problem;
        std::thread drawing([&] {
            SetThreadDescription(GetCurrentThread(), L"render");
            try { play(o, &window); } catch (...) { problem = std::current_exception(); }
            window.finish();
        });
        window.run();
        drawing.join();
        if (problem) std::rethrow_exception(problem);
        return 0;
    } catch (const std::exception& e) {
        log_error("{}", e.what());
        if (!o.quiet) MessageBoxA(nullptr, e.what(), "Spaceship Game could not start", MB_ICONERROR);
        return 1;
    }
}
