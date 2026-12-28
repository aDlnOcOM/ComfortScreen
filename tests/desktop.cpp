// Opt-in integration check. Only send input to the instance launched here.
#include "popup.h"
#include "settings.h"
#include <psapi.h>
#include <windowsx.h>
#include <cstdio>

using namespace comfort;

namespace {
constexpr wchar_t cls[] = L"ComfortScreen.TrayPanel";
constexpr wchar_t title[] = L"ComfortScreen";

bool launch(const wchar_t* file, PROCESS_INFORMATION& process) {
    STARTUPINFO info{};
    info.cb = sizeof(info);
    if (!CreateProcess(file, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &info, &process))
        return false;
    CloseHandle(process.hThread);
    WaitForInputIdle(process.hProcess, 3000);
    return true;
}

bool visible(HWND window, bool state) {
    for (int i = 0; i < 80; ++i) {
        if (bool(IsWindowVisible(window)) == state) return true;
        Sleep(25);
    }
    return false;
}

bool send(HWND window, UINT message, WPARAM wp, LPARAM lp = 0) {
    if (!IsWindowVisible(window)) {
        std::fprintf(stderr, "Panel was hidden before message %u (key/button %llu)\n",
                     message, static_cast<unsigned long long>(wp));
        return false;
    }
    return SendMessageTimeout(window, message, wp, lp, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                              1500, nullptr) != 0;
}

bool verify(const MAGCOLOREFFECT& original, Modes modes) {
    MAGCOLOREFFECT current{};
    for (int i = 0; i < 70; ++i) {
        if (MagGetFullscreenColorEffect(&current) && matches(current, transform(original, modes)))
            return true;
        Sleep(15);
    }
    std::fprintf(stderr, "Expected gray=%d warm=%d gray level=%d white=%d algorithm=%d\n",
                 modes.gray, modes.warm, modes.levels.gray, modes.levels.protection,
                 int(modes.levels.algorithm));
    std::fprintf(stderr, "Unexpected desktop matrix, row 1 = %.4f %.4f %.4f\n",
                 current.transform[0][0], current.transform[0][1], current.transform[0][2]);
    return false;
}

void measureIdle(HANDLE process) {
    PROCESS_MEMORY_COUNTERS_EX usage{};
    FILETIME created{}, finished{}, kernel{}, user{};
    const auto ticks = [](FILETIME time) {
        return (ULONGLONG(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    };
    if (!GetProcessTimes(process, &created, &finished, &kernel, &user)) return;
    const auto cpu = ticks(kernel) + ticks(user);
    Sleep(2000);
    if (!GetProcessTimes(process, &created, &finished, &kernel, &user)) return;
    if (!GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&usage),
                              sizeof(usage))) return;
    std::printf("Tray idle (off): %.2f MiB private, %.2f MiB working set, %.1f ms CPU in 2 s\n",
                 usage.PrivateUsage / 1048576.0, usage.WorkingSetSize / 1048576.0,
                 (ticks(kernel) + ticks(user) - cpu) / 10000.0);
}

bool exercise(HWND window, HANDLE process, const wchar_t* file, const MAGCOLOREFFECT& original) {
    if (!visible(window, true)) return false;
    Sleep(250);
    RECT bounds{};
    GetClientRect(window, &bounds);
    const int dpi = GetDpiForWindow(window);
    std::printf("Popup %ld x %ld at %d dpi\n", bounds.right, bounds.bottom, dpi);
    const int screenCount = int(enumerateDisplays().size());
    if (!screenCount || bounds.right != MulDiv(panelWidth, dpi, 96) ||
        bounds.bottom != MulDiv(panelExtent(screenCount), dpi, 96))
        return false;
    if (!send(window, WM_KEYDOWN, VK_ESCAPE) || !visible(window, false)) return false;
    measureIdle(process);
    PROCESS_INFORMATION second{};
    if (!launch(file, second)) return false;
    const bool exited = WaitForSingleObject(second.hProcess, 3000) == WAIT_OBJECT_0;
    CloseHandle(second.hProcess);
    if (!exited || !visible(window, true)) return false;
    std::puts("Hide and second launch OK");
    Sleep(250);
    const LPARAM top = MAKELPARAM(bounds.right / 2, MulDiv(21, dpi, 96));
    const LPARAM bottom = MAKELPARAM(bounds.right / 2, MulDiv(59, dpi, 96));
    if (!send(window, WM_LBUTTONDOWN, MK_LBUTTON, top) ||
        !send(window, WM_LBUTTONUP, 0, bottom) || !verify(original, {}))
        return false;
    if (!send(window, WM_LBUTTONDOWN, MK_LBUTTON, top) ||
        !send(window, WM_LBUTTONUP, 0, top) || !verify(original, {true, false}))
        return false;
    std::puts("Grayscale OK");
    if (!send(window, WM_KEYDOWN, VK_TAB) || !send(window, WM_KEYDOWN, VK_DOWN) ||
        !send(window, WM_KEYDOWN, VK_SPACE) || !verify(original, {true, true}))
        return false;
    std::puts("Grayscale + warmth OK");
    if (!send(window, WM_KEYDOWN, VK_UP) || !send(window, WM_KEYDOWN, VK_RETURN) ||
        !verify(original, {false, true}))
        return false;
    std::puts("Warmth OK");
    const auto point = [&](int x, int y) {
        return MAKELPARAM(MulDiv(x, dpi, 96), MulDiv(y, dpi, 96));
    };
    const auto click = [&](int x, int y) {
        return send(window, WM_LBUTTONDOWN, MK_LBUTTON, point(x, y)) &&
               send(window, WM_LBUTTONUP, 0, point(x, y));
    };
    if (!click(164, 21) || !click(16, 59) || Settings::load().levels.gray != 95 ||
        !verify(original, {false, true}) || !click(154, 21) ||
        !verify(original, {true, true, {95, 50}}))
        return false;
    const int middle = sliderLevel(GET_X_LPARAM(point(70, 59)), bounds.right);
    if (!send(window, WM_LBUTTONDOWN, MK_LBUTTON, point(102, 59)) ||
        !send(window, WM_MOUSEMOVE, MK_LBUTTON, point(70, 59)) ||
        !verify(original, {true, true, {middle, 50}}) || Settings::load().levels.gray != 95 ||
        !send(window, WM_LBUTTONUP, 0, point(70, 59)) || Settings::load().levels.gray != middle)
        return false;
    std::puts("Adjusting grayscale while inactive, live dragging and saving on release OK");
    POINT wheel{MulDiv(65, dpi, 96), MulDiv(59, dpi, 96)};
    ClientToScreen(window, &wheel);
    if (!click(155, 59) || !verify(original, {true, true}) || !click(127, 21) ||
        !send(window, WM_KEYDOWN, VK_HOME) || !verify(original, {true, true, {100, 50, 0}}) ||
        Settings::load().levels.protection != 0 || !send(window, WM_KEYDOWN, VK_END) ||
        !verify(original, {true, true, {100, 50, 30}}) || !click(155, 59) ||
        !verify(original, {true, true}) || !click(127, 21))
        return false;
    if (!click(162, 59) || !verify(original, {true, true, {100, 50, 15, Algorithm::Standard}}) ||
        !click(162, 59) || !verify(original, {true, true, {100, 50, 15, Algorithm::Average}}) ||
        Settings::load().levels.algorithm != Algorithm::Average ||
        !click(90, 59) || !verify(original, {true, true}) || !click(16, 21))
        return false;
    std::puts("White protection, all three algorithms and settings persistence OK");
    if (!click(164, 59) || !click(123, 59) || !send(window, WM_KEYDOWN, VK_RIGHT) ||
        !send(window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(wheel.x, wheel.y)) ||
        !verify(original, {true, true, {100, 61}}))
        return false;
    const auto levels = Settings::load().levels;
    if (levels.gray != 100 || levels.warm != 61 || !send(window, WM_KEYDOWN, 'R') ||
        !verify(original, {true, true}) || !send(window, WM_KEYDOWN, VK_ESCAPE) ||
        !click(130, 21) || !verify(original, {false, true}))
        return false;
    std::puts("Warmth levels, mouse wheel, keys and independent resets OK");
    if (!click(130, 21) || !send(window, WM_KEYDOWN, VK_ESCAPE) ||
        !visible(window, false) || !verify(original, {true, true})) return false;
    std::puts("Grayscale transition completes with panel hidden");
    return true;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 3 || FindWindow(cls, title) || !SetEnvironmentVariable(L"LOCALAPPDATA", argv[2]))
        return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!MagInitialize()) return 3;
    MAGCOLOREFFECT original{};
    if (!MagGetFullscreenColorEffect(&original)) return 4;
    PROCESS_INFORMATION process{};
    if (!launch(argv[1], process)) return 5;

    // A graphics worker can enter its message loop before the panel exists.
    HWND window = nullptr;
    for (int i = 0; i < 100 && !window; ++i) {
        window = FindWindow(cls, title);
        if (!window && WaitForSingleObject(process.hProcess, 30) == WAIT_OBJECT_0) break;
    }
    DWORD pid{};
    if (!window || !GetWindowThreadProcessId(window, &pid) || pid != process.dwProcessId) {
        std::fputs("No test panel found\n", stderr);
        return 6;
    }
    const bool ok = exercise(window, process.hProcess, argv[1], original);
    PostMessage(window, WM_CLOSE, 0, 0);
    const bool exited = WaitForSingleObject(process.hProcess, 4000) == WAIT_OBJECT_0;
    CloseHandle(process.hProcess);
    const bool restored = verify(original, {});
    std::printf("Clean exit %d, colors restored %d\n", exited, restored);
    MagUninitialize();
    return ok && exited && restored ? 0 : 1;
}
