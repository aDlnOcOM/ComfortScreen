#include "popup.h"
#include <commctrl.h>

namespace comfort {

void Popup::attach(HWND window) {
    window_ = window;
    tips_ = CreateWindowEx(WS_EX_TOPMOST, TOOLTIPS_CLASS, nullptr,
                           WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0,
                           window, nullptr, GetModuleHandle(nullptr), nullptr);
    if (tips_) updateTips(true);
}

void Popup::updateTips(bool create) {
    static wchar_t grayTip[] = L"Remove color from the entire desktop";
    static wchar_t warmTip[] = L"Reduce blue light. Right-click to adjust warmth";
    for (UINT row = 0; row < 2; ++row) {
        TOOLINFO info{};
        info.cbSize = sizeof(info);
        info.hwnd = window_;
        info.uFlags = TTF_SUBCLASS;
        info.uId = row + 1;
        info.lpszText = row ? warmTip : grayTip;
        info.rect = {0, row ? size_.cy / 2 : 0L, size_.cx, row ? size_.cy : size_.cy / 2};
        SendMessage(tips_, create ? TTM_ADDTOOL : TTM_NEWTOOLRECT, 0, LPARAM(&info));
    }
}

bool Popup::canAnimate() const {
    BOOL enabled = TRUE;
    SystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
    return animations && enabled;
}

void Popup::position(POINT anchor) {
    HMONITOR monitor = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfo(monitor, &info)) return;
    // Let Windows assign the target monitor's DPI before calculating the final bounds.
    if (MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST) != monitor) {
        SetWindowPos(window_, nullptr, info.rcWork.left, info.rcWork.top, 1, 1,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
    const int dpi = GetDpiForWindow(window_);
    scale_ = dpi / 96.0f;
    size_ = {MulDiv(panelWidth, dpi, 96), MulDiv(panelHeight, dpi, 96)};
    const auto pos = placePanel(anchor, info.rcWork, size_, MulDiv(10, dpi, 96));
    SetWindowPos(window_, HWND_TOPMOST, pos.x, pos.y, size_.cx, size_.cy, SWP_NOACTIVATE);
    if (tips_) updateTips(false);
}

void Popup::show(POINT anchor, Modes modes, bool keyboard) {
    position(anchor);
    view_ = {};
    view_.focus = keyboard ? 0 : -1;
    const auto now = GetTickCount64();
    gray_.move(modes.gray, now, 0);
    warm_.move(modes.warm, now, 0);
    opacity_.move(true, now, canAnimate() ? 170 : 0);
    draw();
    ShowWindow(window_, SW_SHOW);
    SetForegroundWindow(window_);
    SetFocus(window_);
}

void Popup::hide() {
    if (!open()) return;
    if (tips_) SendMessage(tips_, TTM_POP, 0, 0);
    if (GetCapture() == window_) ReleaseCapture();
    opacity_.move(false, GetTickCount64(), canAnimate() ? 155 : 0);
    draw();
}

void Popup::sync(Modes modes) {
    const auto now = GetTickCount64();
    const UINT duration = open() && canAnimate() ? 145 : 0;
    gray_.move(modes.gray, now, duration);
    warm_.move(modes.warm, now, duration);
    if (open()) draw();
}

void Popup::hover(int row) {
    if (view_.hover == row) return;
    view_.hover = row;
    if (row >= 0) {
        TRACKMOUSEEVENT watch{sizeof(watch), TME_LEAVE, window_, 0};
        TrackMouseEvent(&watch);
    }
    draw();
}

void Popup::press(int row) {
    if (row < 0) return;
    SetCapture(window_);
    view_.focus = -1;
    view_.pressed = row;
    draw();
}

int Popup::release() {
    const int row = view_.pressed;
    if (row >= 0) {
        view_.pressed = -1;
        if (GetCapture() == window_) ReleaseCapture();
        draw();
    }
    return row;
}

void Popup::select(int row) {
    view_.focus = row;
    view_.hover = -1;
    draw();
}

void Popup::draw() {
    const auto now = GetTickCount64();
    const bool hidden = !open() && opacity_.done(now);
    if (hidden || (opacity_.done(now) && gray_.done(now) && warm_.done(now)))
        KillTimer(window_, timer);
    else
        SetTimer(window_, timer, 15, nullptr);

    if (hidden) {
        ShowWindow(window_, SW_HIDE);
        return;
    }
    view_.gray = gray_.value(now);
    view_.warm = warm_.value(now);
    present(static_cast<BYTE>(255 * opacity_.value(now) + .5f));
}

bool Popup::present(BYTE alpha) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size_.cx;
    info.bmiHeader.biHeight = -size_.cy;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* pixels = nullptr;
    HBITMAP dib = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!dib) return false;
    {
        Gdiplus::Bitmap image(size_.cx, size_.cy, size_.cx * 4, PixelFormat32bppPARGB,
                              static_cast<BYTE*>(pixels));
        Gdiplus::Graphics g(&image);
        drawPanel(g, scale_, view_);
    }
    HDC dc = CreateCompatibleDC(nullptr);
    HGDIOBJ previous = SelectObject(dc, dib);
    POINT source{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA};
    const BOOL shown = UpdateLayeredWindow(window_, nullptr, nullptr, &size_, dc,
                                            &source, 0, &blend, ULW_ALPHA);
    SelectObject(dc, previous);
    DeleteDC(dc);
    DeleteObject(dib);
    return shown != FALSE;
}

} // namespace comfort
