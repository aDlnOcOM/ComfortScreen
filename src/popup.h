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

inline int rowAt(POINT point, SIZE size) {
    if (point.x < 0 || point.y < 0 || point.x >= size.cx || point.y >= size.cy) return -1;
    return point.y < size.cy / 2 ? 0 : 1;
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
    void show(POINT anchor, Modes modes, bool keyboard);
    void hide();
    void sync(Modes modes);
    void draw();
    void position(POINT anchor);
    bool open() const { return opacity_.on(); }
    int hit(POINT pt) const { return open() ? rowAt(pt, size_) : -1; }
    void hover(int row);
    void press(int row);
    int release();
    void select(int row);
    int selection() const { return view_.focus; }
    bool animations = true;

private:
    bool present(BYTE alpha);
    bool canAnimate() const;
    void updateTips(bool create);
    HWND window_ = nullptr;
    HWND tips_ = nullptr;
    SIZE size_{};
    float scale_ = 1;
    View view_{};
    Tween opacity_, gray_, warm_;
};

} // namespace comfort
