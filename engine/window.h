// The one window of the game.
#pragma once
#include "base/base.h"

struct HWND__;

namespace ssg {

class Window {
public:
    Window(const wchar_t* title, u32 width, u32 height);
    ~Window();
    Window(const Window&) = delete;

    HWND__* handle() const { return handle_; }
    bool pump();                       // handles waiting messages; false once the window is closed
    void size(u32& width, u32& height) const;
    bool minimised() const;
    std::function<void()> redraw;      // Windows holds the main loop while a window is dragged; this keeps the picture alive

private:
    HWND__* handle_{};
};

}  // namespace ssg
