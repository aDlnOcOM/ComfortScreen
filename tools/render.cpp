#include "panel.h"

#include <cstdio>
#include <initializer_list>

using namespace comfort;
using namespace Gdiplus;

namespace {
constexpr CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};

bool render() {
    for (const int size : {16, 24, 32, 48, 64, 128}) {
        Bitmap icon(size, size, PixelFormat32bppPARGB);
        {
            Graphics g(&icon);
            drawIcon(g, size, {false, true});
        }
        wchar_t name[32]{};
        swprintf_s(name, L"icon-%d.png", size);
        if (icon.Save(name, &png) != Ok) return false;
    }

    for (const int scale : {1, 2}) {
        const int w = panelWidth * scale;
        const int h = panelExtent(2) * scale;
        Bitmap sheet(2 * w + 12 * scale, h + 12 * scale, PixelFormat32bppPARGB);
        {
            Graphics canvas(&sheet);
            for (int i = 0; i < 2; ++i) {
                const int height = panelExtent(i + 1) * scale;
                Bitmap panel(w, height, PixelFormat32bppPARGB);
                {
                    Graphics g(&panel);
                    View view{float(1 - i), float(i)};
                    view.lights.push_back({1, 72});
                    if (i) view.lights.push_back({2, 40});
                    drawPanel(g, float(scale), view);
                }
                canvas.DrawImage(&panel, i * (w + 12 * scale), 6 * scale, w, height);
            }
        }
        if (sheet.Save(scale == 1 ? L"preview.png" : L"preview@2x.png", &png) != Ok)
            return false;

        const int frameHeight = panelExtent(1) * scale;
        Bitmap pages(3 * w + 20 * scale, frameHeight, PixelFormat32bppPARGB);
        {
            Graphics canvas(&pages);
            for (int i = 0; i < 3; ++i) {
                Bitmap frame(w, frameHeight, PixelFormat32bppPARGB);
                {
                    Graphics g(&frame);
                    View view{};
                    view.gray = 1;
                    view.profile = grayPages[i];
                    view.lights.push_back({1, 72});
                    drawPanel(g, float(scale), view);
                }
                canvas.DrawImage(&frame, i * (w + 10 * scale), 0, w, frameHeight);
            }
        }
        if (pages.Save(scale == 1 ? L"grayscale.png" : L"grayscale@2x.png", &png) != Ok)
            return false;
    }
    return true;
}
} // namespace

int main() {
    ULONG_PTR token = 0;
    GdiplusStartupInput input;
    if (GdiplusStartup(&token, &input, nullptr) != Ok) return 1;
    const bool success = render();
    GdiplusShutdown(token);
    return success ? 0 : 1;
}
