#include "popup.h"
#include "tray.h"

#include <commctrl.h>
#include <windowsx.h>

namespace comfort {
namespace {

constexpr wchar_t name[] = L"ComfortScreen";
constexpr wchar_t windowClass[] = L"ComfortScreen.TrayPanel";
constexpr UINT reopen = WM_APP + 2;

void error(const wchar_t* message) {
    MessageBox(nullptr, message, name, MB_OK | MB_ICONERROR | MB_TOPMOST);
}

POINT coordinates(LPARAM value) {
    return {GET_X_LPARAM(value), GET_Y_LPARAM(value)};
}

class Application {
public:
    int run(HINSTANCE instance) {
        WNDCLASS cls{};
        cls.lpfnWndProc = procedure;
        cls.hInstance = instance;
        cls.hCursor = LoadCursor(nullptr, IDC_HAND);
        cls.hIcon = LoadIcon(instance, MAKEINTRESOURCE(1));
        cls.lpszClassName = windowClass;
        if (!RegisterClass(&cls)) return 1;
        taskbarCreated_ = RegisterWindowMessage(L"TaskbarCreated");
        const DWORD style = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED;
        if (!CreateWindowEx(style, windowClass, name, WS_POPUP, 0, 0, 1, 1, nullptr,
                            nullptr, instance, this)) {
            error(L"Could not create the control panel.");
            return 1;
        }
        popup_.attach(window_);
        if (!tray_.attach(window_, filters_.modes())) {
            DestroyWindow(window_);
            error(L"Could not add ComfortScreen to the notification area.");
            return 1;
        }
        show(false);
        MSG message{};
        BOOL status;
        while ((status = GetMessage(&message, nullptr, 0, 0)) > 0) {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }
        if (status == -1) {
            filters_.restore();
            DestroyWindow(window_);
            return 1;
        }
        return 0;
    }

private:
    HWND window_ = nullptr;
    Popup popup_;
    Tray tray_;
    Filters filters_;
    UINT taskbarCreated_ = 0;
    ULONGLONG ignoreSelectUntil_ = 0;
    bool inMenu_ = false;

    static LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        auto* app = reinterpret_cast<Application*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            app = static_cast<Application*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);
            app->window_ = hwnd;
            SetWindowLongPtr(hwnd, GWLP_USERDATA, LONG_PTR(app));
        }
        return app ? app->handle(msg, wp, lp) : DefWindowProc(hwnd, msg, wp, lp);
    }

    void refresh() {
        const bool wasActive = filters_.modes().active();
        filters_.refresh();
        if (wasActive && !filters_.modes().active()) {
            tray_.update(filters_.modes());
            popup_.sync(filters_.modes());
        }
    }

    void show(bool keyboard) {
        refresh();
        popup_.show(tray_.anchor(), filters_.modes(), keyboard);
    }

    void change(Modes modes) {
        const bool success = filters_.set(modes);
        popup_.sync(filters_.modes());
        tray_.update(filters_.modes());
        if (!success)
            error(L"Could not change the screen colors. Check whether another app is "
                  L"controlling Windows color effects and try again.");
    }

    void toggle(int row) {
        auto modes = filters_.modes();
        if (row == 0) modes.gray = !modes.gray;
        else modes.warm = !modes.warm;
        change(modes);
    }

    void menu(POINT at) {
        if (inMenu_) return;
        inMenu_ = true;
        refresh();
        if (at.x == -1 && at.y == -1) {
            at = {0, 0};
            ClientToScreen(window_, &at);
        }
        auto modes = filters_.modes();
        const UINT command = tray_.menu(at, modes, popup_.animations);
        inMenu_ = false;
        if (GetForegroundWindow() != window_) popup_.hide();
        switch (command) {
        case Show: show(true); break;
        case Grayscale: toggle(0); break;
        case WarmScreen: toggle(1); break;
        case Light: case Medium: case Strong:
            modes.warmth = Warmth(command - Light);
            change(modes);
            break;
        case Animations:
            popup_.animations = !popup_.animations;
            popup_.sync(modes);
            break;
        case About:
            MessageBox(window_, L"ComfortScreen 0.1.0\n\n"
                       L"Grayscale and adjustable warmth for your desktop.\n"
                       L"Quit to restore the original colors.",
                       name, MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
            break;
        case Quit: PostMessage(window_, WM_CLOSE, 0, 0); break;
        }
    }

    void key(WPARAM key) {
        const int selected = popup_.selection();
        switch (key) {
        case VK_ESCAPE: popup_.hide(); break;
        case VK_UP: case VK_DOWN: case VK_TAB:
            popup_.select(selected < 0 ? int(key == VK_UP || (GetKeyState(VK_SHIFT) < 0)) :
                                        1 - selected);
            break;
        case VK_RETURN: case VK_SPACE:
            popup_.select(std::max(0, selected));
            toggle(popup_.selection());
            break;
        }
    }

    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) {
        if (taskbarCreated_ && msg == taskbarCreated_) {
            if (!tray_.attach(window_, filters_.modes())) show(true);
            return 0;
        }
        switch (msg) {
        case reopen:
            show(true);
            return 0;
        case Tray::callback:
            switch (LOWORD(lp)) {
            case NIN_KEYSELECT:
                show(true);
                break;
            case NIN_SELECT:
                if (popup_.open()) popup_.hide();
                else if (GetTickCount64() >= ignoreSelectUntil_) show(false);
                break;
            case WM_CONTEXTMENU:
                menu(coordinates(wp));
                break;
            }
            return 0;
        case WM_CONTEXTMENU:
            menu(coordinates(lp));
            return 0;
        case WM_TIMER:
            if (wp == Popup::timer) popup_.draw();
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            if (popup_.open()) PostMessage(window_, reopen, 0, 0);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && popup_.open() && !inMenu_) {
                // A tray click deactivates the panel before Explorer sends NIN_SELECT.
                if (tray_.underCursor()) ignoreSelectUntil_ = GetTickCount64() + 350;
                popup_.hide();
            }
            break;
        case WM_MOUSEMOVE:
            popup_.hover(popup_.hit(coordinates(lp)));
            return 0;
        case WM_MOUSELEAVE:
            popup_.hover(-1);
            return 0;
        case WM_LBUTTONDOWN:
            popup_.press(popup_.hit(coordinates(lp)));
            return 0;
        case WM_LBUTTONUP: {
            const int row = popup_.release();
            if (row >= 0 && row == popup_.hit(coordinates(lp))) toggle(row);
            return 0;
        }
        case WM_CAPTURECHANGED:
            popup_.release();
            return 0;
        case WM_KEYDOWN:
            if (popup_.open() && !(lp & (1L << 30))) {
                if (wp == VK_F10 && GetKeyState(VK_SHIFT) < 0) menu({-1, -1});
                else key(wp);
            }
            return 0;
        case WM_CLOSE:
            if (!filters_.restore()) {
                error(L"Windows could not restore the original colors. "
                      L"ComfortScreen is still running. Please retry Quit.");
                return 0;
            }
            DestroyWindow(window_);
            return 0;
        case WM_ENDSESSION:
            if (wp) filters_.restore();
            return 0;
        case WM_DESTROY:
            tray_.remove();
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProc(window_, msg, wp, lp);
    }
};

} // namespace
} // namespace comfort

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    using namespace comfort;
    HANDLE mutex = CreateMutex(nullptr, FALSE, L"Local\\ComfortScreen.TrayPanel");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindow(windowClass, name)) PostMessage(existing, reopen, 0, 0);
        CloseHandle(mutex);
        return 0;
    }

    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput input;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_WIN95_CLASSES};
    int result = 1;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok) {
        if (InitCommonControlsEx(&controls) && MagInitialize()) {
            Application app;
            result = app.run(instance);
            MagUninitialize();
        } else {
            error(L"Windows could not initialize desktop color effects.");
        }
        Gdiplus::GdiplusShutdown(token);
    } else {
        error(L"Windows could not initialize graphics.");
    }
    CloseHandle(mutex);
    return result;
}
