#include "panel.h"
#include <cwchar>

namespace comfort {
using namespace Gdiplus;

namespace {
Color mono(int value) {
    const auto c = static_cast<BYTE>(value);
    return Color(c, c, c);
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

void contrast(Graphics& g) {
    SolidBrush ink(mono(255));
    Pen rim(mono(255), 1.55f);
    g.DrawEllipse(&rim, 10.75f, 13.75f, 14.5f, 14.5f);
    g.FillPie(&ink, 10.75f, 13.75f, 14.5f, 14.5f, 90.0f, 180.0f);
}

void sun(Graphics& g) {
    Pen ray(mono(255), 1.55f);
    ray.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    const auto state = g.Save();
    g.TranslateTransform(18, 59);
    for (int i = 0; i < 8; ++i) {
        g.DrawLine(&ray, 0.0f, -6.6f, 0.0f, -8.35f);
        g.RotateTransform(45);
    }
    SolidBrush disc(mono(255));
    g.FillEllipse(&disc, -4.35f, -4.35f, 8.7f, 8.7f);
    g.Restore(state);
}

void toggle(Graphics& g, float x, float center, float level, bool pressed) {
    SolidBrush edge(mono(255));
    roundRect(g, edge, x, center - 9, 32, 18, 9);
    SolidBrush track(mono(int(255 * level)));
    roundRect(g, track, x + 1.4f, center - 7.6f, 29.2f, 15.2f, 7.6f);
    SolidBrush thumb(mono(level < .5f ? 255 : 0));
    const float stretch = pressed ? 2.0f : 0.0f;
    roundRect(g, thumb, x + 3 + (14 - stretch) * level, center - 6, 12 + stretch, 12, 6);
}

void arrow(Graphics& g, float x, float y, float direction) {
    Pen pen(mono(255), 1.6f);
    pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    pen.SetLineJoin(LineJoinRound);
    const PointF points[] = {{x - direction * 2, y - 4}, {x + direction * 2, y},
                             {x - direction * 2, y + 4}};
    g.DrawLines(&pen, points, 3);
}

void highlight(Graphics& g, const View& view, int control) {
    if (control == None) return;
    const auto box = area(view.profile, control);
    if (IsRectEmpty(&box)) return;
    const float x = float(box.left + 2), y = float(box.top + 4);
    const float w = float(box.right - box.left - 4);
    SolidBrush fill(mono(view.pressed == control ? 66 : 36));
    roundRect(g, fill, x, y, w, 32, 3);
    if (view.focus == control) {
        SolidBrush white(mono(255));
        g.FillRectangle(&white, x + 2, y + 30, w - 4, 1.5f);
    }
}

void adjust(Graphics& g, const View& view, Font& font, StringFormat& style) {
    const int value = view.levels.forRow(view.profile);
    const float x = trackStart + (value - 1) * (trackEnd - trackStart) / 99.0f;
    SolidBrush white(mono(255)), rest(mono(100)), black(mono(0));
    Pen sign(mono(255), 1.6f);
    g.DrawLine(&sign, 11, 59, 21, 59);
    g.DrawLine(&sign, 118, 59, 128, 59);
    g.DrawLine(&sign, 123, 54, 123, 64);
    roundRect(g, rest, trackStart, 57.5f, trackEnd - trackStart, 3, 1.5f);
    g.FillRectangle(&white, float(trackStart), 57.5f, x - trackStart, 3.0f);
    const float r = view.pressed == Slider ? 7.0f : 6.0f;
    g.FillEllipse(&black, x - r - 1, 58 - r, r * 2 + 2, r * 2 + 2);
    g.FillEllipse(&white, x - r, 59 - r, r * 2, r * 2);

    wchar_t text[8]{};
    swprintf_s(text, L"%d%%", value);
    style.SetAlignment(StringAlignmentFar);
    g.DrawString(text, -1, &font, RectF(133, 46, 37, 26), &style, &white);
}
} // namespace

void drawPanel(Graphics& g, float scale, const View& view) {
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.ScaleTransform(scale, scale);
    SolidBrush rim(mono(154)), black(mono(0)), white(mono(255)), line(mono(78));
    roundRect(g, rim, 0, 0, panelWidth, panelHeight, 4);
    roundRect(g, black, 1, 1, panelWidth - 2, panelHeight - 2, 3);
    g.FillRectangle(&line, 10.0f, 40.0f, 160.0f, 1.0f / scale);

    highlight(g, view, view.focus);
    if (view.hover != view.focus) highlight(g, view, view.hover);
    Font font(L"Segoe UI Semibold", 12, FontStyleRegular, UnitPixel);
    StringFormat style(StringFormat::GenericTypographic());
    style.SetLineAlignment(StringAlignmentCenter);
    style.SetFormatFlags(StringFormatFlagsNoWrap);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    if (view.profile < 0) {
        contrast(g);
        sun(g);
        for (int row = 0; row < 2; ++row) {
            const float y = row ? 59.0f : 21.0f;
            g.DrawString(labels[row], -1, &font, RectF(33, y - 13, 80, 26), &style, &white);
            toggle(g, 114, y, row ? view.warm : view.gray, view.pressed == row);
            arrow(g, 164, y, 1);
        }
    } else {
        arrow(g, 16, 21, -1);
        g.DrawString(labels[view.profile], -1, &font, RectF(34, 8, 98, 26), &style, &white);
        toggle(g, 138, 21, view.profile ? view.warm : view.gray, view.pressed == view.profile);
        adjust(g, view, font, style);
    }
}

void drawIcon(Graphics& g, int size, Modes modes) {
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    const float scale = size / 16.0f;
    g.ScaleTransform(scale, scale);
    SolidBrush black(mono(0)), white(mono(255));
    roundRect(g, black, 0, 1, 16, 12, 2);
    roundRect(g, black, 4, 12, 8, 3, 1);
    roundRect(g, white, 5, 13, 6, 1.3f, .65f);
    roundRect(g, white, 1, 2, 14, 10, 1.5f);
    roundRect(g, black, 2.4f, 3.4f, 11.2f, 7.2f, .7f);
    if (modes.warm) g.FillEllipse(&white, 5, 4, 6, 6);
    if (modes.gray) {
        g.FillPie(modes.warm ? &black : &white, 5, 4, 6, 6, 90, 180);
        Pen rim(mono(255), 1.1f);
        g.DrawEllipse(&rim, 5, 4, 6, 6);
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
