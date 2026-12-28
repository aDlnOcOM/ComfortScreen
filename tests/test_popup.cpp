#include "popup.h"
#include <cassert>
#include <initializer_list>

using namespace comfort;

void verifyPixels(float scale, View view) {
    const int width = int(panelWidth * scale);
    const int rows = int(view.lights.size());
    const int height = int(panelExtent(rows) * scale);
    Gdiplus::Bitmap bitmap(width, height, PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics graphics(&bitmap);
        drawPanel(graphics, scale, view);
    }
    auto pixel = [&](int x, int y) {
        Gdiplus::Color color;
        assert(bitmap.GetPixel(int(x * scale), int(y * scale), &color) == Gdiplus::Ok);
        return color;
    };
    assert(pixel(0, 0).GetA() < 32);
    assert(pixel(5, 1).GetA() == 255);
    assert(pixel(50, 32).GetR() == 0);
    for (int row = 0; row < rows; ++row) {
        const int y = lightTop(row) + lightHeight / 2;
        assert(pixel(25, lightTop(row) - 2).GetA() == 0);
        assert(pixel(35, y).GetA() == 255);
        const int value = view.lights[row].value;
        if (value >= 0) {
            const int x = lightStart + MulDiv(value, lightEnd - lightStart, 100);
            assert(pixel(x, y - 3).GetR() == 255);
        }
    }
    auto checkSwitch = [&](int left, int y, bool on) {
        assert(pixel(left + 9, y).GetR() == 255);
        assert(pixel(left + 23, y).GetR() == 0);
        assert(pixel(left + 16, y).GetR() == (on ? 255 : 0));
    };
    if (view.profile == None) {
        checkSwitch(114, 21, view.gray != 0);
        checkSwitch(114, 59, view.warm != 0);
        assert(pixel(18, 59).GetR() == 255);
    } else {
        checkSwitch(138, 21, (view.profile == Warmth ? view.warm : view.gray) != 0);
        if (view.profile != GrayAlgorithm) {
            const auto range = setting(view.levels, view.profile);
            const int x = trackStart + MulDiv(range.value - range.minimum,
                                              trackEnd - trackStart, range.maximum - range.minimum);
            assert(pixel(x, 59).GetR() == 255);
            assert(pixel(x, 55).GetR() == 255);
        }
    }
    for (int y = 0; y < height; y += 2) {
        for (int x = 0; x < width; x += 2) {
            Gdiplus::Color c;
            assert(bitmap.GetPixel(x, y, &c) == Gdiplus::Ok);
            assert(c.GetR() == c.GetG() && c.GetG() == c.GetB());
        }
    }
}

int main() {
    const SIZE size{225, 100};
    assert(controlAt(None, {0, 0}, size) == GraySwitch);
    assert(controlAt(None, {188, 49}, size) == GraySwitch);
    assert(controlAt(None, {189, 49}, size) == GraySettings);
    assert(controlAt(None, {0, 50}, size) == WarmSwitch);
    assert(controlAt(None, {224, 99}, size) == WarmSettings);
    assert(controlAt(None, {225, 99}, size) == None);
    assert(controlAt(None, {0, 100}, size) == None);
    assert(controlAt(None, {-1, 0}, size) == None);
    assert(controlAt(1, {20, 10}, size) == Back);
    assert(controlAt(1, {175, 10}, size) == WarmSwitch);
    assert(controlAt(0, {20, 75}, size) == Decrease);
    assert(controlAt(0, {87, 75}, size) == Slider);
    assert(controlAt(0, {153, 75}, size) == Increase);
    assert(controlAt(1, {190, 75}, size) == Reset);
    assert(controlAt(Intensity, {155, 20}, size) == NextPage);
    assert(controlAt(WhiteProtection, {155, 20}, size) == NextPage);
    assert(controlAt(WhiteProtection, {185, 20}, size) == GraySwitch);
    assert(controlAt(GrayAlgorithm, {20, 75}, size) == PreviousAlgorithm);
    assert(controlAt(GrayAlgorithm, {110, 75}, size) == ResetAlgorithm);
    assert(controlAt(GrayAlgorithm, {195, 75}, size) == NextAlgorithm);
    assert(nextPage(GrayAlgorithm) == Intensity && nextPage(Intensity, -1) == GrayAlgorithm);
    assert(sliderLevel(0, size.cx, false, WhiteProtection) == 0);
    assert(sliderLevel(size.cx, size.cx, false, WhiteProtection) == 30);
    assert(sliderLevel(-100, size.cx) == 1);
    assert(sliderLevel(87, size.cx) == 51);
    assert(sliderLevel(300, size.cx) == 100);
    const SIZE dual{225, 190};
    assert(controlAt(None, {140, 99}, dual, 2) == WarmSwitch);
    assert(controlAt(None, {140, 102}, dual, 2) == None);
    assert(controlAt(None, {140, 105}, dual, 2) == ControlCount);
    assert(controlAt(1, {140, 149}, dual, 2) == None);
    assert(controlAt(1, {140, 150}, dual, 2) == ControlCount + 1);
    assert(sliderLevel(0, dual.cx, true) == 0);
    assert(sliderLevel(225, dual.cx, true) == 100);

    const RECT work{-1920, -100, 0, 940};
    const POINT lower = placePanel({-3, 965}, work, size, 12);
    assert(lower.x == -237 && lower.y == 828);
    const POINT upper = placePanel({-1900, -103}, work, size, 12);
    assert(upper.x == -1908 && upper.y == -88);

    Tween tween;
    assert(tween.done(0) && tween.value(0) == 0);
    tween.move(true, 10, 160);
    assert(tween.on() && !tween.done(169) && tween.value(90) == .5f);
    tween.move(false, 90, 160);
    assert(tween.value(90) == .5f);
    assert(tween.done(250) && tween.value(250) == 0);
    tween.move(true, 260, 0);
    assert(tween.done(260) && tween.value(260) == 1);

    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput input;
    assert(Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);
    for (float scale : {1.0f, 1.25f, 1.5f, 2.0f}) {
        View home;
        home.lights = {{1, 100}};
        verifyPixels(scale, home);
        home.lights = {{1, 72}, {2, 0}};
        verifyPixels(scale, home);
        home.profile = 1;
        home.lights = {{1, unavailable}, {2, reading}, {3, 50}};
        verifyPixels(scale, home);
        for (int i = 0; i < 4; ++i) {
            View view{float(i % 2), float(i / 2)};
            verifyPixels(scale, view);
            for (int profile : {Intensity, Warmth, WhiteProtection, GrayAlgorithm}) {
                view.profile = profile;
                view.levels = {i == 0 ? 1 : 100, 50, i * 10, Algorithm(i % 3)};
                verifyPixels(scale, view);
            }
            HICON icon = trayIcon(int(16 * scale), {bool(i & 1), bool(i & 2)});
            assert(icon && DestroyIcon(icon));
        }
    }
    Gdiplus::GdiplusShutdown(token);
}
