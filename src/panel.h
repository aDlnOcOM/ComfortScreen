#pragma once

#include "filters.h"
#include "brightness.h"
#include <gdiplus.h>

namespace comfort {

constexpr int panelWidth = 180;
constexpr int panelHeight = 80;
constexpr const wchar_t* labels[] = {L"Grayscale", L"Warm Screen"};

enum Control : int {
    None = -1, GraySwitch, WarmSwitch, GraySettings, WarmSettings,
    Back, Decrease, Slider, Increase, Reset, ControlCount
};

constexpr int trackStart = 33;
constexpr int trackEnd = 106;
constexpr int lightStart = 37, lightEnd = 127;
constexpr int lightGap = 4, lightHeight = 32;
constexpr int panelExtent(int rows) { return panelHeight + rows * (lightGap + lightHeight); }
constexpr int lightTop(int row) { return panelExtent(row) + lightGap; }

// Logical hit boxes also define tooltip boundaries and keyboard highlights.
inline RECT area(int profile, int control) {
    if (control >= ControlCount) {
        const int y = lightTop(control - ControlCount);
        return {0, y, panelWidth, y + lightHeight};
    }
    if (profile < 0) {
        switch (control) {
        case GraySwitch:   return {0, 0, 151, 40};
        case WarmSwitch:   return {0, 40, 151, 80};
        case GraySettings: return {151, 0, 180, 40};
        case WarmSettings: return {151, 40, 180, 80};
        }
    } else {
        if (control == profile) return {32, 0, 180, 40};
        switch (control) {
        case Back:     return {0, 0, 32, 40};
        case Decrease: return {0, 40, 27, 80};
        case Slider:   return {27, 40, 113, 80};
        case Increase: return {113, 40, 135, 80};
        case Reset:    return {135, 40, 180, 80};
        }
    }
    return {};
}

struct View {
    float gray = 0;
    float warm = 0;
    int hover = -1;
    int focus = -1;
    int pressed = -1;
    int profile = -1;
    Levels levels{};
    std::vector<Light> lights{};
};

void drawPanel(Gdiplus::Graphics& g, float scale, const View& view);
void drawIcon(Gdiplus::Graphics& g, int size, Modes modes);
HICON trayIcon(int size, Modes modes);

} // namespace comfort
