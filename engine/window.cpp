#include "engine/window.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

namespace ssg {
namespace {

constexpr UINT kHoldChanged = WM_APP + 1, kFinish = WM_APP + 2;

LRESULT CALLBACK on_message(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (!self) return DefWindowProcW(h, m, w, l);
    auto send = [&](InputEvent::Kind kind, int code, float x, float y, bool down) { self->on_event({kind, seconds_since_start(), code, x, y, down}); };
    auto button = [&](int code, bool down) {
        if (down) SetCapture(h); else ReleaseCapture();
        send(InputEvent::Button, code, float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l)), down);
        return 0;
    };
    switch (m) {
        case WM_INPUT: {
            RAWINPUT raw{};
            UINT size = sizeof raw;
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) && raw.header.dwType == RIM_TYPEMOUSE &&
                !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) && (raw.data.mouse.lLastX || raw.data.mouse.lLastY))
                send(InputEvent::MouseMove, 0, float(raw.data.mouse.lLastX), float(raw.data.mouse.lLastY), false);
            break;
        }
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
            const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN;
            if (down && (l & (1 << 30))) return 0;                       // Windows repeating a held key
            if (m == WM_SYSKEYDOWN && w == VK_F4) break;                 // Alt+F4
            UINT code = UINT(w);                                         // tell left and right Shift, Ctrl and Alt apart
            if (w == VK_SHIFT) code = MapVirtualKeyW((l >> 16) & 0xff, MAPVK_VSC_TO_VK_EX);
            else if (w == VK_CONTROL) code = l & (1 << 24) ? VK_RCONTROL : VK_LCONTROL;
            else if (w == VK_MENU) code = l & (1 << 24) ? VK_RMENU : VK_LMENU;
            send(InputEvent::Key, int(code), 0, 0, down);
            return 0;
        }
        case WM_CHAR: if (w >= 32 && w < 0xD800) send(InputEvent::Text, int(w), 0, 0, true); return 0;
        case WM_MOUSEMOVE: send(InputEvent::MousePlace, 0, float(GET_X_LPARAM(l)), float(GET_Y_LPARAM(l)), false); return 0;
        case WM_LBUTTONDOWN: return button(0, true);
        case WM_LBUTTONUP: return button(0, false);
        case WM_RBUTTONDOWN: return button(1, true);
        case WM_RBUTTONUP: return button(1, false);
        case WM_MBUTTONDOWN: return button(2, true);
        case WM_MBUTTONUP: return button(2, false);
        case WM_XBUTTONDOWN: button(GET_XBUTTON_WPARAM(w) == XBUTTON1 ? 3 : 4, true); return TRUE;
        case WM_XBUTTONUP: button(GET_XBUTTON_WPARAM(w) == XBUTTON1 ? 3 : 4, false); return TRUE;
        case WM_MOUSEWHEEL: send(InputEvent::Wheel, 0, 0, float(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA, false); return 0;
        case WM_SETFOCUS: self->focused_ = true; send(InputEvent::Focus, 0, 0, 0, true); self->apply_hold(); return 0;
        case WM_KILLFOCUS: self->focused_ = false; send(InputEvent::Focus, 0, 0, 0, false); self->apply_hold(); return 0;
        case kHoldChanged: case WM_SIZE: case WM_MOVE: self->apply_hold(); return 0;
        case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && self->hold_ && self->focused_) { SetCursor(nullptr); return TRUE; } break;
        case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_KEYMENU) return 0; break;  // Alt must not freeze the game
        case WM_DPICHANGED: {
            const auto* r = reinterpret_cast<const RECT*>(l);
            SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_CLOSE: self->closed_ = true; return 0;  // the drawing thread cleans up, then calls finish
        case kFinish: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

}  // namespace

Window::Window(const wchar_t* title, u32 width, u32 height, bool main_screen) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc = on_message;
    c.hInstance = GetModuleHandleW(nullptr);
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpszClassName = L"ssg_window";
    RegisterClassExW(&c);
    // The second monitor if there is one, so that the main screen stays free; else the only one.
    struct Search { bool main; RECT area; bool found; } search{main_screen, {}, false};
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM to) -> BOOL {
        auto& s = *reinterpret_cast<Search*>(to);
        MONITORINFO info{};
        info.cbSize = sizeof info;
        if (!GetMonitorInfoW(m, &info) || bool(info.dwFlags & MONITORINFOF_PRIMARY) != s.main) return TRUE;
        s.area = info.rcWork;
        s.found = true;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&search));
    if (!search.found) SystemParametersInfoW(SPI_GETWORKAREA, 0, &search.area, 0);
    const RECT screen = search.area;
    handle_ = CreateWindowExW(0, c.lpszClassName, title, WS_OVERLAPPEDWINDOW, screen.left, screen.top, 640, 360, nullptr, nullptr, c.hInstance, nullptr);
    if (!handle_) throw std::runtime_error("the window could not be made");
    RECT r{0, 0, LONG(width), LONG(height)};  // sized once it exists, since monitors can have different scaling
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(handle_));
    const int w = std::min(int(r.right - r.left), int(screen.right - screen.left)), h = std::min(int(r.bottom - r.top), int(screen.bottom - screen.top));
    SetWindowPos(handle_, nullptr, screen.left + (screen.right - screen.left - w) / 2, screen.top + (screen.bottom - screen.top - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowLongPtrW(handle_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(handle_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    const RAWINPUTDEVICE mouse{1, 2, 0, handle_};  // movement in the mouse's own steps, not slowed or sped up by Windows
    RegisterRawInputDevices(&mouse, 1, sizeof mouse);
    ShowWindow(handle_, SW_SHOW);
}

Window::~Window() {
    ClipCursor(nullptr);
    SetWindowLongPtrW(handle_, GWLP_USERDATA, 0);
    if (IsWindow(handle_)) DestroyWindow(handle_);
}

void Window::run() {
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

void Window::finish() { PostMessageW(handle_, kFinish, 0, 0); }

void Window::on_event(InputEvent e) {
    std::scoped_lock lock(mutex_);
    if (events_.size() < 100'000) events_.push_back(e);
}

std::vector<InputEvent> Window::take_events() {
    std::scoped_lock lock(mutex_);
    return std::exchange(events_, {});
}

void Window::hold_mouse(bool hold) {
    if (hold_.exchange(hold) != hold) PostMessageW(handle_, kHoldChanged, 0, 0);
}

void Window::apply_hold() {
    if (hold_ && focused_) {
        RECT r{};
        GetClientRect(handle_, &r);
        MapWindowPoints(handle_, nullptr, reinterpret_cast<POINT*>(&r), 2);
        ClipCursor(&r);
        SetCursor(nullptr);
    } else {
        ClipCursor(nullptr);
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
}

void Window::size(u32& width, u32& height) const {
    RECT r{};
    GetClientRect(handle_, &r);
    width = u32(r.right);
    height = u32(r.bottom);
}

bool Window::minimised() const { return IsIconic(handle_); }

}  // namespace ssg
