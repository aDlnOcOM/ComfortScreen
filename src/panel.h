#pragma once

#include "filters.h"
#include <gdiplus.h>

namespace comfort {

constexpr int panelWidth = 180;
constexpr int panelHeight = 80;
constexpr const wchar_t* labels[] = {L"Grayscale", L"Warm Screen"};

struct View {
    float gray = 0;
    float warm = 0;
    int hover = -1;
    int focus = -1;
    int pressed = -1;
};

void drawPanel(Gdiplus::Graphics& g, float scale, const View& view);
void drawIcon(Gdiplus::Graphics& g, int size, Modes modes);
HICON trayIcon(int size, Modes modes);

} // namespace comfort
