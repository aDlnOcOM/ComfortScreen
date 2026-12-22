// Opt-in integration check. Only send input to the instance launched here.
#include "popup.h"
#include <psapi.h>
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
    return SendMessageTimeout(window, message, wp, lp, SMTO_ABORTIFHUNG | SMTO_BLOCK,
                              1500, nullptr) != 0;
}

bool verify(const MAGCOLOREFFECT& original, Modes modes) {
    MAGCOLOREFFECT current{};
    for (int i = 0; i < 15; ++i) {
        if (MagGetFullscreenColorEffect(&current) && matches(current, transform(original, modes)))
            return true;
        Sleep(15);
    }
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
    if (bounds.right != MulDiv(panelWidth, dpi, 96) || bounds.bottom != MulDiv(panelHeight, dpi, 96))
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
    const LPARAM top = MAKELPARAM(bounds.right / 2, bounds.bottom / 4);
    const LPARAM bottom = MAKELPARAM(bounds.right / 2, 3 * bounds.bottom / 4);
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
    return send(window, WM_KEYDOWN, VK_ESCAPE) && visible(window, false) &&
           verify(original, {false, true});
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 2 || FindWindow(cls, title)) return 2;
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
