#include "popup.h"
#include "tray.h"
#include "settings.h"

#include <commctrl.h>
#include <windowsx.h>

namespace comfort {
namespace {

constexpr wchar_t name[] = L"ComfortScreen";
constexpr wchar_t windowClass[] = L"ComfortScreen.TrayPanel";
constexpr UINT reopen = WM_APP + 2;
constexpr UINT_PTR colorTimer = 2;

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
        const auto settings = Settings::load();
        filters_.set({false, false, settings.levels});
        popup_.animations = settings.animations;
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
    Brightness brightness_;
    UINT taskbarCreated_ = 0;
    ULONGLONG ignoreSelectUntil_ = 0;
    bool inMenu_ = false;
    bool settingsDirty_ = false;
    int wheelDelta_ = 0;
    int wheelControl_ = None;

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

    void show(bool keyboard, int profile = None) {
        refresh();
        wheelDelta_ = 0;
        brightness_.refresh(window_, enumerateDisplays());
        popup_.show(tray_.anchor(), filters_.modes(), keyboard, profile, brightness_.rows());
    }

    void saveSettings() {
        if (!settingsDirty_) return;
        settingsDirty_ = false;
        if (!Settings{filters_.modes().levels, popup_.animations}.save())
            error(L"Could not save settings. Changes will only apply to this session.");
    }

    void colorFrame(bool finish = false) {
        const bool success = filters_.advance(GetTickCount64(), finish);
        if (!success) filters_.restore();
        if (!filters_.transitioning()) {
            KillTimer(window_, colorTimer);
            popup_.sync(filters_.modes());
            tray_.update(filters_.modes());
        }
        if (!success) error(L"Windows could not complete the color transition. Please retry.");
    }

    void change(Modes modes) {
        const auto old = filters_.modes();
        const bool fade = old.gray != modes.gray ||
                          (modes.gray && old.levels.algorithm != modes.levels.algorithm);
        const bool success = filters_.set(modes, fade && popup_.canAnimate() ? transitionMs : 0);
        if (filters_.transitioning()) {
            if (!SetTimer(window_, colorTimer, 16, nullptr)) colorFrame(true);
        } else {
            KillTimer(window_, colorTimer);
        }
        const auto current = filters_.modes();
        popup_.sync(current);
        if (old.gray != current.gray || old.warm != current.warm) tray_.update(current);
        if (!old.levels.sameGray(current.levels) || old.levels.warm != current.levels.warm) {
            settingsDirty_ = true;
            if (!popup_.dragging()) saveSettings();
        }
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

    void setLevel(int value) {
        const int page = popup_.profile();
        if (page == None) return;
        auto modes = filters_.modes();
        const auto range = setting(modes.levels, page);
        value = std::clamp(value, range.minimum, range.maximum);
        if (value == range.value) return;
        switch (page) {
        case Intensity: modes.levels.gray = value; break;
        case Warmth: modes.levels.warm = value; break;
        case WhiteProtection: modes.levels.protection = value; break;
        case GrayAlgorithm: modes.levels.algorithm = Algorithm(value); break;
        }
        change(modes);
    }

    void adjust(int step) {
        const auto range = setting(filters_.modes().levels, popup_.profile());
        if (popup_.profile() == GrayAlgorithm) {
            const int direction = (step > 0) - (step < 0);
            setLevel((range.value + direction + 3) % 3);
        } else {
            setLevel(range.value + step);
        }
    }

    void setBrightness(int control, int value) {
        if (brightness_.set(control - ControlCount, value)) popup_.lights(brightness_.rows());
    }

    void adjustBrightness(int control, int delta) {
        const int row = control - ControlCount;
        if (row < 0 || row >= brightness_.count()) return;
        setBrightness(control, brightness_.rows()[row].value + delta);
    }

    void drag(int x) {
        if (popup_.pressed() >= ControlCount) setBrightness(popup_.pressed(), popup_.levelAt(x));
        else if (popup_.pressed() == Slider) setLevel(popup_.levelAt(x));
    }

    void scroll(POINT cursor, int delta) {
        ScreenToClient(window_, &cursor);
        const int target = popup_.hit(cursor);
        if (target == None || (target < ControlCount && popup_.profile() == None)) return;
        if (target != wheelControl_) wheelDelta_ = 0;
        wheelControl_ = target;
        wheelDelta_ += delta;
        const int step = 5 * (wheelDelta_ / WHEEL_DELTA);
        wheelDelta_ %= WHEEL_DELTA;
        if (target >= ControlCount) adjustBrightness(target, step);
        else adjust(step);
    }

    void activate(int control, bool keyboard) {
        switch (control) {
        case GraySwitch: case WarmSwitch: toggle(control); break;
        case GraySettings: case WarmSettings:
            wheelDelta_ = 0;
            popup_.navigate(control - GraySettings, keyboard);
            break;
        case Back: popup_.navigate(None, keyboard); break;
        case NextPage: popup_.navigate(nextPage(popup_.profile()), keyboard); break;
        case PreviousAlgorithm: adjust(-1); break;
        case NextAlgorithm: adjust(1); break;
        case Decrease: adjust(-5); break;
        case Increase: adjust(5); break;
        case Reset: case ResetAlgorithm: setLevel(setting({}, popup_.profile()).value); break;
        case Slider: toggle(popup_.profile() == Warmth ? WarmSwitch : GraySwitch); break;
        }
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
        case EditGray: show(true, 0); break;
        case EditWarm: show(true, 1); break;
        case EditWhite: show(true, WhiteProtection); break;
        case EditAlgorithm: show(true, GrayAlgorithm); break;
        case Animations:
            popup_.animations = !popup_.animations;
            if (!popup_.animations && filters_.transitioning()) colorFrame(true);
            popup_.sync(modes);
            settingsDirty_ = true;
            saveSettings();
            break;
        case About:
            MessageBox(window_, L"ComfortScreen 0.4.0\n\n"
                       L"Select a row to toggle it or use its arrow to adjust the intensity.\n"
                       L"Quit to restore the original colors.",
                       name, MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
            break;
        case Quit: PostMessage(window_, WM_CLOSE, 0, 0); break;
        }
    }

    void key(WPARAM key) {
        const int selected = popup_.selection();
        const int profile = popup_.profile();
        if (key == VK_TAB) {
            const int home[] = {GraySwitch, GraySettings, WarmSwitch, WarmSettings};
            const int warm[] = {Back, WarmSwitch, Decrease, Slider, Increase, Reset};
            const int gray[] = {Back, NextPage, GraySwitch, Decrease, Slider, Increase, Reset};
            const int algorithms[] = {Back, NextPage, GraySwitch, PreviousAlgorithm,
                                      ResetAlgorithm, NextAlgorithm};
            const int* order = profile == None ? home : profile == Warmth ? warm :
                               profile == GrayAlgorithm ? algorithms : gray;
            const int base = profile == None ? 4 : order == gray ? 7 : 6;
            const int count = base + brightness_.count();
            const bool reverse = GetKeyState(VK_SHIFT) < 0;
            int index = selected >= ControlCount ? base + selected - ControlCount : 0;
            while (index < base && order[index] != selected) ++index;
            if (selected == None) index = count;
            if (index == count) index = reverse ? 0 : count - 1;
            index = (index + (reverse ? count - 1 : 1)) % count;
            popup_.select(index < base ? order[index] : ControlCount + index - base);
            return;
        }
        if (key == VK_ESCAPE || key == VK_BACK) {
            if (profile == None) popup_.hide();
            else activate(Back, true);
        } else if (selected >= ControlCount) {
            switch (key) {
            case VK_LEFT: case VK_DOWN: adjustBrightness(selected, -1); break;
            case VK_RIGHT: case VK_UP: adjustBrightness(selected, 1); break;
            case VK_PRIOR: adjustBrightness(selected, 10); break;
            case VK_NEXT: adjustBrightness(selected, -10); break;
            case VK_HOME: setBrightness(selected, 0); break;
            case VK_END: setBrightness(selected, 100); break;
            }
        } else if (key == VK_RETURN || key == VK_SPACE) {
            if (selected == None) popup_.select(profile == None ? GraySwitch :
                                              profile == GrayAlgorithm ? NextAlgorithm : Slider);
            activate(popup_.selection(), true);
        } else if (profile == None) {
            const int row = selected == None ? 0 : selected % 2;
            if (key == VK_RIGHT) activate(GraySettings + row, true);
            if (key == VK_LEFT) popup_.select(row);
            if (key == VK_UP || key == VK_DOWN)
                popup_.select(selected == None ? int(key == VK_UP) : 1 - row);
        } else if (grayPage(profile) && GetKeyState(VK_CONTROL) < 0 &&
                   (key == VK_LEFT || key == VK_RIGHT)) {
            popup_.navigate(nextPage(profile, key == VK_RIGHT ? 1 : -1), true);
        } else {
            switch (key) {
            case VK_LEFT: case VK_DOWN: adjust(-1); break;
            case VK_RIGHT: case VK_UP: adjust(1); break;
            case VK_PRIOR: adjust(10); break;
            case VK_NEXT: adjust(-10); break;
            case VK_HOME: setLevel(setting({}, profile).minimum); break;
            case VK_END: setLevel(setting({}, profile).maximum); break;
            case 'R': activate(Reset, true); break;
            }
        }
    }

    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) {
        if (taskbarCreated_ && msg == taskbarCreated_) {
            if (!tray_.attach(window_, filters_.modes())) show(true);
            return 0;
        }
        switch (msg) {
        case Brightness::updated:
            if (brightness_.receive(wp, int(lp))) popup_.lights(brightness_.rows());
            return 0;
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
            if (wp == colorTimer) {
                if (filters_.transitioning()) colorFrame();
                else KillTimer(window_, colorTimer);
            }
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
            if (popup_.dragging()) drag(GET_X_LPARAM(lp));
            else popup_.hover(popup_.hit(coordinates(lp)));
            return 0;
        case WM_MOUSELEAVE:
            popup_.hover(-1);
            return 0;
        case WM_MOUSEWHEEL:
            if (popup_.open() && !popup_.dragging()) scroll(coordinates(lp), GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        case WM_LBUTTONDOWN: {
            const auto pt = coordinates(lp);
            const int control = popup_.hit(pt);
            if (control >= ControlCount && !popup_.onTrack(pt.x)) {
                popup_.select(control);
                return 0;
            }
            popup_.press(control);
            drag(pt.x);
            return 0;
        }
        case WM_LBUTTONUP: {
            drag(GET_X_LPARAM(lp));
            const int control = popup_.release();
            if (control == Slider) saveSettings();
            else if (control >= ControlCount) popup_.select(control);
            else if (control != None && control == popup_.hit(coordinates(lp)))
                activate(control, false);
            return 0;
        }
        case WM_CAPTURECHANGED:
            if (popup_.release() == Slider) saveSettings();
            return 0;
        case WM_KEYDOWN:
            if (popup_.open() && !popup_.dragging() &&
                (!(lp & (1L << 30)) || (wp >= VK_LEFT && wp <= VK_DOWN))) {
                if (wp == VK_F10 && GetKeyState(VK_SHIFT) < 0) menu({-1, -1});
                else key(wp);
            }
            return 0;
        case WM_CLOSE:
            saveSettings();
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
