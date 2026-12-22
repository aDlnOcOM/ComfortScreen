#include "popup.h"
#include <cassert>
#include <initializer_list>

using namespace comfort;

void verifyPixels(float scale, View view) {
    const int width = int(panelWidth * scale);
    const int height = int(panelHeight * scale);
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
    assert(pixel(0, 0).GetA() == 0);
    assert(pixel(120, 30).GetA() == 255);
    assert(pixel(view.gray ? 158 : 143, 21).GetR() > 215);
    assert(pixel(view.gray ? 143 : 158, 21).GetR() < 200);
    assert(pixel(view.warm ? 158 : 143, 59).GetB() > 215);
    assert(pixel(view.warm ? 143 : 158, 59).GetB() < 200);
    assert(pixel(20, 59).GetR() > pixel(20, 59).GetB());
}

int main() {
    const SIZE size{225, 100};
    assert(rowAt({0, 0}, size) == 0);
    assert(rowAt({224, 49}, size) == 0);
    assert(rowAt({0, 50}, size) == 1);
    assert(rowAt({224, 99}, size) == 1);
    assert(rowAt({225, 99}, size) == -1);
    assert(rowAt({0, 100}, size) == -1);
    assert(rowAt({-1, 0}, size) == -1);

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
        for (int i = 0; i < 4; ++i) {
            verifyPixels(scale, {float(i % 2), float(i / 2)});
            HICON icon = trayIcon(int(16 * scale), {bool(i & 1), bool(i & 2)});
            assert(icon && DestroyIcon(icon));
        }
    }
    Gdiplus::GdiplusShutdown(token);
}
