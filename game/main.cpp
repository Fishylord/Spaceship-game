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
    bool offscreen{}, paused{}, checks{}, vsync = true, quiet{};
    u32 width = 1600, height = 900;
    std::string restore;
    double fail_gpu_after_s = 0;  // tests the crash report
};

void play(const Options& o) {
    Jobs jobs(12);
    World world;
    Access access(world, jobs);
    access.reload_data();
    Loop loop(access);

    std::unique_ptr<Window> window;
    if (!o.offscreen) window = std::make_unique<Window>(L"Spaceship Game", o.width, o.height);
    GpuOptions g;
    g.width = o.width;
    g.height = o.height;
    g.checks = o.checks;
    g.vsync = o.vsync;
    if (window) { g.window = window->handle(); window->size(g.width, g.height); }
    Gpu gpu(access, g);
    Renderer renderer(gpu, access, g.window);

    if (!o.restore.empty())
        if (auto e = access.load_snapshot(o.restore)) throw std::runtime_error(e->message);

    FileWatcher data(project_root() / "data", [&](const auto&) { access.submit({{"cmd", "data.reload"}}, Caller::Player, [](Json) {}); });
    FileWatcher shaders(project_root() / "shaders", [&](const auto&) { renderer.shaders().files_changed(); });

    std::atomic<bool> quit{false};
    auto draw = [&] {
        access.pump_host();
        if (window) {
            u32 w = 0, h = 0;
            window->size(w, h);
            gpu.resize(w, h);
        }
        renderer.frame();
    };
    if (window) window->redraw = draw;
    {
        PipeServer pipe(access, {o.offscreen ? "offscreen" : "window", build_id(), SSG_PRESET}, [&] { quit = true; });
        access.open_host();
        loop.start(o.paused);
        log_info("game ready on {}", pipe.name());
        bool failed = false;
        while (!quit) {
            const double start = seconds_since_start();
            if (window && !window->pump()) break;
            if (o.fail_gpu_after_s > 0 && start > o.fail_gpu_after_s && !failed) { failed = true; gpu.pretend_to_fail(); }
            if (gpu.lost() || (window && window->minimised())) { access.pump_host(); Sleep(10); continue; }
            draw();
            if (!window)  // nothing to wait for without a screen, so keep to 60 a second
                if (const double left = start + 1.0 / 60 - seconds_since_start(); left > 0) Sleep(DWORD(left * 1000));
        }
        Sleep(50);  // lets the last reply go out
        access.close();
    }
    loop.stop();
    if (window) window->redraw = {};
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
            else if (a == "--width") o.width = u32(std::stoul(next()));
            else if (a == "--height") o.height = u32(std::stoul(next()));
            else if (a == "--root") set_project_root(next());
            else if (a == "--fail-gpu-after") o.fail_gpu_after_s = std::stod(next());
            else throw std::runtime_error("unknown option " + a);
        }
        log_open("game");
        install_crash_handler();
        play(o);
        return 0;
    } catch (const std::exception& e) {
        log_error("{}", e.what());
        if (!o.quiet) MessageBoxA(nullptr, e.what(), "Spaceship Game could not start", MB_ICONERROR);
        return 1;
    }
}
