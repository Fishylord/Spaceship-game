#include "engine/window.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace ssg {
namespace {

LRESULT CALLBACK on_message(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (m) {
        case WM_ENTERSIZEMOVE: SetTimer(h, 1, 8, nullptr); return 0;
        case WM_EXITSIZEMOVE: KillTimer(h, 1); return 0;
        case WM_TIMER: if (self && self->redraw) self->redraw(); return 0;
        case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_KEYMENU) return 0; break;  // Alt must not freeze the game
        case WM_DPICHANGED: {
            const auto* r = reinterpret_cast<const RECT*>(l);
            SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

}  // namespace

Window::Window(const wchar_t* title, u32 width, u32 height) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc = on_message;
    c.hInstance = GetModuleHandleW(nullptr);
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpszClassName = L"ssg_window";
    RegisterClassExW(&c);
    RECT screen{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &screen, 0);
    RECT r{0, 0, LONG(width), LONG(height)};
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());
    const int w = std::min(int(r.right - r.left), int(screen.right - screen.left)), h = std::min(int(r.bottom - r.top), int(screen.bottom - screen.top));
    handle_ = CreateWindowExW(0, c.lpszClassName, title, WS_OVERLAPPEDWINDOW, screen.left + (screen.right - screen.left - w) / 2, screen.top + (screen.bottom - screen.top - h) / 2, w, h,
                              nullptr, nullptr, c.hInstance, nullptr);
    if (!handle_) throw std::runtime_error("the window could not be made");
    SetWindowLongPtrW(handle_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    const BOOL dark = TRUE;
    DwmSetWindowAttribute(handle_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    ShowWindow(handle_, SW_SHOW);
}

Window::~Window() {
    if (IsWindow(handle_)) DestroyWindow(handle_);
}

bool Window::pump() {
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT) return false;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return true;
}

void Window::size(u32& width, u32& height) const {
    RECT r{};
    GetClientRect(handle_, &r);
    width = u32(r.right);
    height = u32(r.bottom);
}

bool Window::minimised() const { return IsIconic(handle_); }

}  // namespace ssg
