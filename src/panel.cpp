#include "panel.h"

namespace comfort {
using namespace Gdiplus;

namespace {
Color rgb(unsigned hex) { return Color(0xff000000 | hex); }

Color mix(unsigned from, unsigned to, float amount) {
    auto channel = [&](int shift) {
        const auto a = static_cast<float>((from >> shift) & 255);
        const auto b = static_cast<float>((to >> shift) & 255);
        return static_cast<BYTE>(a + (b - a) * amount + .5f);
    };
    return Color(channel(16), channel(8), channel(0));
}

void roundRect(Graphics& g, Brush& brush, float x, float y, float w, float h, float radius) {
    GraphicsPath path;
    const float d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    g.FillPath(&brush, &path);
}

void drawContrast(Graphics& g, float level) {
    const Color color = mix(0xb4becb, 0xc1dcff, level);
    SolidBrush fill(color);
    Pen rim(color, 1.5f);
    g.DrawEllipse(&rim, 12.75f, 13.75f, 14.5f, 14.5f);
    g.FillPie(&fill, 12.75f, 13.75f, 14.5f, 14.5f, 90.0f, 180.0f);
}

void drawSun(Graphics& g, float level) {
    const Color gold = mix(0xd9ba92, 0xffbb5d, level);
    Pen ray(gold, 1.55f);
    ray.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    const auto state = g.Save();
    g.TranslateTransform(20, 59);
    for (int i = 0; i < 8; ++i) {
        g.DrawLine(&ray, 0.0f, -6.6f, 0.0f, -8.35f);
        g.RotateTransform(45);
    }
    LinearGradientBrush sun(PointF(0, -5), PointF(0, 5),
                            mix(0xf2d6ab, 0xffdc84, level), mix(0xdca774, 0xff973d, level));
    g.FillEllipse(&sun, -4.55f, -4.55f, 9.1f, 9.1f);
    g.Restore(state);
}

void drawSwitch(Graphics& g, float center, float level, bool warm, bool pressed) {
    const Color top = mix(0x555962, warm ? 0xffbc69 : 0x99bfe8, level);
    const Color bottom = mix(0x484b54, warm ? 0xf39743 : 0x789eca, level);
    LinearGradientBrush track(PointF(0, center - 10), PointF(0, center + 10), top, bottom);
    roundRect(g, track, 134, center - 9.5f, 34, 19, 9.5f);

    const float left = 136.5f + 15.0f * level;
    const float extra = pressed ? 2.0f : 0.0f;
    const float x = left - extra * level;
    SolidBrush shadow(Color(55, 0, 0, 0));
    roundRect(g, shadow, x - .35f, center - 6.4f, 14.7f + extra, 14.7f, 7.35f);
    SolidBrush thumb(mix(0xe2e4e9, 0xffffff, level));
    roundRect(g, thumb, x, center - 7, 14 + extra, 14, 7);
}
} // namespace

void drawPanel(Graphics& g, float scale, const View& view) {
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.ScaleTransform(scale, scale);

    LinearGradientBrush rim(PointF(0, 0), PointF(0, 81),
                            mix(0x52555d, 0x625446, view.warm), mix(0x404249, 0x49413c, view.warm));
    roundRect(g, rim, 0, 0, panelWidth, panelHeight, 10);
    LinearGradientBrush body(PointF(0, 0), PointF(0, 81),
                             mix(0x2c2e34, 0x342f2c, view.warm), mix(0x24262b, 0x2c2725, view.warm));
    roundRect(g, body, 1, 1, panelWidth - 2, panelHeight - 2, 9);

    SolidBrush line(Color(29, 255, 255, 255));
    g.FillRectangle(&line, 12.0f, 40.0f, 156.0f, 1.0f / scale);

    Font font(L"Segoe UI Semibold", 12, FontStyleRegular, UnitPixel);
    StringFormat style(StringFormat::GenericTypographic());
    style.SetLineAlignment(StringAlignmentCenter);
    style.SetFormatFlags(StringFormatFlagsNoWrap);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush text(mix(0xf5f6fa, 0xe2e4e8, view.gray));

    for (int row = 0; row < 2; ++row) {
        const float y = row == 0 ? 21.0f : 59.0f;
        if (view.hover == row || view.focus == row) {
            SolidBrush highlight(Color(view.pressed == row ? 24 : 13, 255, 255, 255));
            roundRect(g, highlight, 4, y - 16.5f, 172, 33, 6.5f);
        }
        if (view.focus == row) {
            SolidBrush focus(row ? rgb(0xffbd73) : rgb(0xb2d4fa));
            roundRect(g, focus, 4, y - 7, 2, 14, 1);
        }
        g.DrawString(labels[row], -1, &font, RectF(38, y - 13, 94, 26), &style, &text);
        drawSwitch(g, y, row ? view.warm : view.gray, row == 1, view.pressed == row);
    }
    drawContrast(g, view.gray);
    drawSun(g, view.warm);
}

void drawIcon(Graphics& g, int size, Modes modes) {
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    const float scale = size / 16.0f;
    g.ScaleTransform(scale, scale);
    SolidBrush frame(rgb(0x171d27));
    SolidBrush light(rgb(0xe9edf3));
    roundRect(g, frame, 0, 1, 16, 12, 2.8f);
    roundRect(g, frame, 4, 12, 8, 3, 1);
    roundRect(g, light, 5, 13, 6, 1.3f, .65f);
    roundRect(g, light, 1, 2, 14, 10, 2);
    SolidBrush screen(rgb(modes.warm ? 0x7b421e : 0x2f3b4d));
    roundRect(g, screen, 2.4f, 3.4f, 11.2f, 7.2f, 1);
    if (modes.active()) {
        SolidBrush disc(rgb(modes.warm ? 0xffbf59 : 0xeeeeee));
        if (modes.gray) {
            g.FillPie(&disc, 5, 4, 6, 6, 90, 180);
            Pen outline(rgb(modes.warm ? 0xffbf59 : 0xeeeeee), 1.1f);
            g.DrawEllipse(&outline, 5, 4, 6, 6);
        } else {
            g.FillEllipse(&disc, 5, 4, 6, 6);
        }
    }
}

HICON trayIcon(int size, Modes modes) {
    Bitmap image(size, size, PixelFormat32bppPARGB);
    {
        Graphics graphics(&image);
        drawIcon(graphics, size, modes);
    }
    HICON icon = nullptr;
    image.GetHICON(&icon);
    return icon;
}

} // namespace comfort
