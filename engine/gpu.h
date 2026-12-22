// The graphics device, the window's images, and what to write down when the graphics card fails.
#pragma once
#include "access/access.h"

#include <nvrhi/nvrhi.h>

struct HWND__;

namespace ssg {

struct GpuOptions {
    HWND__* window{};      // null draws without a window
    u32 width = 1280, height = 720;
    bool checks = false;   // Direct3D and NVRHI validation: slow, finds mistakes
    bool vsync = true;
};

class Gpu {
public:
    Gpu(Access& access, GpuOptions options);
    ~Gpu();
    Gpu(const Gpu&) = delete;

    nvrhi::IDevice* device() const { return device_; }
    nvrhi::ITexture* begin_frame();   // waits until the card is ready; null without a window
    void end_frame();                 // shows the image and frees what the card has finished with
    void resize(u32 width, u32 height);
    u32 width() const { return options_.width; }
    u32 height() const { return options_.height; }

    bool lost() const { return lost_; }
    void check_alive(std::string_view doing);       // writes runs/crash/gpu_<tick>.json if the device is gone
    // Runs drawing code. If it faults because the device has just gone, which the library does not survive, that counts as
    // a lost device; any other fault still ends the program with a crash report. False if the device is lost.
    template <class Fn> bool guard(std::string_view doing, Fn&& fn) {
        using F = std::remove_reference_t<Fn>;
        return guarded(doing, [](void* f) { (*static_cast<F*>(f))(); }, &fn);
    }
    void pretend_to_fail();                         // removes the device, to test the report
    std::function<void()> let_go_of_screen = [] {};  // drops every use of the window's images, which a resize needs
    std::function<Json()> crash_details = [] { return Json(); };

    Json adapter() const { return adapter_; }
    Json memory() const;
    std::shared_ptr<std::atomic<u32>> errors = std::make_shared<std::atomic<u32>>(0);  // validation errors so far

private:
    struct Impl;
    bool guarded(std::string_view doing, void (*fn)(void*), void* context);
    void make_backbuffers();
    Access& access_;
    GpuOptions options_;
    std::unique_ptr<Impl> impl_;
    nvrhi::DeviceHandle device_;
    Json adapter_;
    bool lost_ = false;
};

}  // namespace ssg
