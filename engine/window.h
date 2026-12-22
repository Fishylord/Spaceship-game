// The one window of the game. Its messages are handled on the main thread; drawing happens on another, so dragging the
// window never stops the picture and every key press gets an exact time.
#pragma once
#include "base/base.h"

struct HWND__;

namespace ssg {

struct InputEvent {
    enum Kind : u8 { Key, Text, MouseMove, MousePlace, Button, Wheel, Focus } kind{};
    double time_s{};
    int code{};       // Windows key code, character, or button 0 to 4
    float x{}, y{};   // mouse counts, pixels, or wheel notches
    bool down{};
};

class Window {
public:
    Window(const wchar_t* title, u32 width, u32 height, bool main_screen = false);  // on the second monitor if there is one
    ~Window();
    Window(const Window&) = delete;

    void run();                          // main thread: handles messages until finish() is called

    // Any thread.
    HWND__* handle() const { return handle_; }
    void finish();
    bool closed() const { return closed_; }  // the player closed it
    void size(u32& width, u32& height) const;
    bool minimised() const;
    bool focused() const { return focused_; }
    std::vector<InputEvent> take_events();
    void hold_mouse(bool hold);          // hides the pointer and keeps it inside, for flying
    bool holding_mouse() const { return hold_; }

    void on_event(InputEvent e);         // for the message handler
    std::atomic<bool> closed_{false}, hold_{false}, focused_{false};
    void apply_hold();

private:
    HWND__* handle_{};
    std::mutex mutex_;
    std::vector<InputEvent> events_;
};

}  // namespace ssg
