#include "tray.h"
#include "panel.h"
#include <cstdio>

namespace comfort {

bool Tray::attach(HWND window, Modes modes) {
    data_.cbSize = sizeof(data_);
    data_.hWnd = window;
    data_.uID = 1;
    data_.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    data_.uCallbackMessage = callback;
    installed_ = false;
    return update(modes);
}

bool Tray::update(Modes modes) {
    const wchar_t* status = modes.gray ? (modes.warm ? L"Grayscale + Warm Screen" : labels[0])
                                      : (modes.warm ? labels[1] : L"All off");
    swprintf_s(data_.szTip, L"ComfortScreen · %s", status);
    data_.hIcon = trayIcon(GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(data_.hWnd)), modes);
    if (!data_.hIcon) return false;
    const BOOL success = Shell_NotifyIcon(installed_ ? NIM_MODIFY : NIM_ADD, &data_);
    DestroyIcon(data_.hIcon);
    data_.hIcon = nullptr;
    if (!success) return false;
    if (!installed_) {
        installed_ = true;
        data_.uVersion = NOTIFYICON_VERSION_4;
        if (!Shell_NotifyIcon(NIM_SETVERSION, &data_)) {
            remove();
            return false;
        }
    }
    return true;
}

void Tray::remove() {
    if (installed_) Shell_NotifyIcon(NIM_DELETE, &data_);
    installed_ = false;
}

bool Tray::bounds(RECT& result) const {
    NOTIFYICONIDENTIFIER icon{};
    icon.cbSize = sizeof(icon);
    icon.hWnd = data_.hWnd;
    icon.uID = data_.uID;
    return SUCCEEDED(Shell_NotifyIconGetRect(&icon, &result)) && !IsRectEmpty(&result);
}

POINT Tray::anchor() const {
    RECT rect{};
    if (bounds(rect)) return {(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2};
    SystemParametersInfo(SPI_GETWORKAREA, 0, &rect, 0);
    return {rect.right - 1, rect.bottom - 1};
}

bool Tray::underCursor() const {
    RECT rect{};
    POINT mouse{};
    return bounds(rect) && GetCursorPos(&mouse) && PtInRect(&rect, mouse);
}

UINT Tray::menu(POINT at, Modes modes, bool animations) {
    HMENU main = CreatePopupMenu();
    HMENU settings = CreatePopupMenu();
    wchar_t label[64]{};
    swprintf_s(label, L"&Grayscale\t%d%%", modes.levels.gray);
    AppendMenu(settings, MF_STRING, EditGray, label);
    swprintf_s(label, L"White &Protection\t%d%%", modes.levels.protection);
    AppendMenu(settings, MF_STRING, EditWhite, label);
    swprintf_s(label, L"A&lgorithm\t%s", algorithmNames[int(modes.levels.algorithm)]);
    AppendMenu(settings, MF_STRING, EditAlgorithm, label);
    swprintf_s(label, L"&Warm Screen\t%d%%", modes.levels.warm);
    AppendMenu(settings, MF_STRING, EditWarm, label);
    AppendMenu(settings, MF_SEPARATOR, 0, nullptr);
    AppendMenu(settings, animations ? MF_CHECKED : MF_STRING, Animations, L"&Animations");

    AppendMenu(main, MF_STRING, Show, L"&Open controls");
    SetMenuDefaultItem(main, Show, FALSE);
    AppendMenu(main, MF_SEPARATOR, 0, nullptr);
    AppendMenu(main, modes.gray ? MF_CHECKED : MF_STRING, Grayscale, labels[0]);
    AppendMenu(main, modes.warm ? MF_CHECKED : MF_STRING, WarmScreen, labels[1]);
    AppendMenu(main, MF_POPUP, UINT_PTR(settings), L"&Settings");
    AppendMenu(main, MF_SEPARATOR, 0, nullptr);
    AppendMenu(main, MF_STRING, About, L"&About");
    AppendMenu(main, MF_STRING, Quit, L"&Quit");

    SetForegroundWindow(data_.hWnd);
    const UINT command = TrackPopupMenu(main, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                        at.x, at.y, 0, data_.hWnd, nullptr);
    PostMessage(data_.hWnd, WM_NULL, 0, 0);
    DestroyMenu(main);
    if (!command && !IsWindowVisible(data_.hWnd)) Shell_NotifyIcon(NIM_SETFOCUS, &data_);
    return command;
}

} // namespace comfort
