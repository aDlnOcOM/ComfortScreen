#pragma once

#include "panel.h"
#include <algorithm>

namespace comfort {

class Tween {
public:
    float value(ULONGLONG now) const {
        if (done(now)) return target_;
        const float t = float(now - start_) / duration_;
        return from_ + (target_ - from_) * t * t * (3 - 2 * t);
    }

    bool done(ULONGLONG now) const { return now - start_ >= duration_; }
    bool on() const { return target_ > 0; }

    void move(bool enabled, ULONGLONG now, UINT duration) {
        if (enabled == on() && duration) return;
        from_ = value(now);
        start_ = now;
        target_ = enabled ? 1.0f : 0.0f;
        duration_ = from_ == target_ ? 0 : duration;
    }

private:
    float from_ = 0;
    float target_ = 0;
    ULONGLONG start_ = 0;
    UINT duration_ = 0;
};

inline RECT scaledArea(int profile, int control, SIZE size, int rows = 0) {
    const auto rect = area(profile, control);
    const int height = panelExtent(rows);
    return {MulDiv(rect.left, size.cx, panelWidth), MulDiv(rect.top, size.cy, height),
            MulDiv(rect.right, size.cx, panelWidth), MulDiv(rect.bottom, size.cy, height)};
}

inline int controlAt(int profile, POINT point, SIZE size, int rows = 0) {
    for (int id = 0; id < ControlCount + rows; ++id) {
        const auto rect = scaledArea(profile, id, size, rows);
        if (PtInRect(&rect, point)) return id;
    }
    return None;
}

inline int sliderLevel(int x, int width, bool brightness = false, int page = Intensity) {
    const int left = MulDiv(brightness ? lightStart : trackStart, width, panelWidth);
    const int right = MulDiv(brightness ? lightEnd : trackEnd, width, panelWidth);
    const auto range = brightness ? Setting{0, 100, 0} : setting({}, page);
    return range.minimum + MulDiv(std::clamp(x, left, right) - left,
                                  range.maximum - range.minimum, right - left);
}

inline POINT placePanel(POINT anchor, RECT work, SIZE size, int margin) {
    const LONG left = work.left + margin;
    const LONG top = work.top + margin;
    const LONG right = std::max(left, work.right - size.cx - margin);
    const LONG bottom = std::max(top, work.bottom - size.cy - margin);
    LONG y = anchor.y - size.cy - margin;
    if (y < top) y = anchor.y + margin;
    return {std::clamp(anchor.x - size.cx / 2, left, right), std::clamp(y, top, bottom)};
}

class Popup {
public:
    static constexpr UINT_PTR timer = 1;
    void attach(HWND window);
    void show(POINT anchor, Modes modes, bool keyboard, int profile, const std::vector<Light>& lights);
    void lights(const std::vector<Light>& values);
    void navigate(int profile, bool keyboard);
    void hide();
    void sync(Modes modes);
    void draw();
    void position(POINT anchor);
    bool open() const { return opacity_.on(); }
    int hit(POINT pt) const {
        return open() ? controlAt(view_.profile, pt, size_, int(view_.lights.size())) : None;
    }
    int profile() const { return view_.profile; }
    bool dragging() const { return view_.pressed == Slider || view_.pressed >= ControlCount; }
    int pressed() const { return view_.pressed; }
    int levelAt(int x) const { return sliderLevel(x, size_.cx, view_.pressed >= ControlCount, view_.profile); }
    bool onTrack(int x) const {
        return x >= MulDiv(lightStart - 7, size_.cx, panelWidth) &&
               x <= MulDiv(lightEnd + 7, size_.cx, panelWidth);
    }
    void hover(int control);
    void press(int control);
    int release();
    void select(int control);
    int selection() const { return view_.focus; }
    bool animations = true;
    bool canAnimate() const;

private:
    bool present(BYTE alpha);
    void updateTips(bool create);
    HWND window_ = nullptr;
    HWND tips_ = nullptr;
    int tipCount_ = 0;
    SIZE size_{};
    float scale_ = 1;
    View view_{};
    Tween opacity_, gray_, warm_;
};

} // namespace comfort
