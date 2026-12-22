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
        const int h = panelHeight * scale;
        Bitmap sheet(2 * w + 12 * scale, 2 * h + 12 * scale, PixelFormat32bppPARGB);
        {
            Graphics canvas(&sheet);
            for (int i = 0; i < 4; ++i) {
                Bitmap panel(w, h, PixelFormat32bppPARGB);
                {
                    Graphics g(&panel);
                    View view{float(i % 2), float(i / 2)};
                    if (i >= 2) {
                        view.profile = i - 2;
                        view.gray = 1;
                        view.levels = {85, 50};
                    }
                    drawPanel(g, float(scale), view);
                }
                canvas.DrawImage(&panel, (i % 2) * (w + 12 * scale), (i / 2) * (h + 12 * scale), w, h);
            }
        }
        if (sheet.Save(scale == 1 ? L"preview.png" : L"preview@2x.png", &png) != Ok)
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
