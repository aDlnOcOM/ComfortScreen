#pragma once

#include <windows.h>
#include <magnification.h>
#include <cmath>

namespace comfort {

struct Levels {
    int gray = 100;
    int warm = 50;

    int forRow(int row) const { return row ? warm : gray; }
};

struct Modes {
    bool gray = false;
    bool warm = false;
    Levels levels{};

    bool active() const { return gray || warm; }
    Modes off() const { return {false, false, levels}; }
};

inline MAGCOLOREFFECT transform(MAGCOLOREFFECT base, Modes modes) {
    // Windows multiplies a row vector [R G B A 1] by this matrix.
    // Apply our operation to the existing output, including its translation.
    const float gray = modes.levels.gray / 100.0f;
    const float warmth = modes.levels.warm / 100.0f * .6f;
    for (auto& row : base.transform) {
        if (modes.gray) {
            const float luma = row[0] * .2126f + row[1] * .7152f + row[2] * .0722f;
            for (int channel = 0; channel < 3; ++channel)
                row[channel] = (1 - gray) * row[channel] + gray * luma;
        }
        if (modes.warm) {
            row[1] *= 1.0f - warmth * .30f;
            row[2] *= 1.0f - warmth;
        }
    }
    return base;
}

inline bool matches(const MAGCOLOREFFECT& a, const MAGCOLOREFFECT& b) {
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 5; ++j)
            if (std::abs(a.transform[i][j] - b.transform[i][j]) > 1e-6f)
                return false;
    return true;
}

class Filters {
public:
    using Read = decltype(&MagGetFullscreenColorEffect);
    using Write = decltype(&MagSetFullscreenColorEffect);

    explicit Filters(Read read = MagGetFullscreenColorEffect,
                     Write write = MagSetFullscreenColorEffect) : read_(read), write_(write) {}

    Modes modes() const { return modes_; }

    // Only the most recent writer owns the shared desktop effect.
    void refresh() {
        MAGCOLOREFFECT current{};
        if (modes_.active() && read_(&current) && !matches(current, applied_))
            modes_ = modes_.off();
    }

    bool set(Modes next) {
        // Edits to an inactive profile never touch the shared desktop matrix.
        if (modes_.gray == next.gray && modes_.warm == next.warm &&
            (!next.gray || modes_.levels.gray == next.levels.gray) &&
            (!next.warm || modes_.levels.warm == next.levels.warm)) {
            modes_ = next;
            return true;
        }
        MAGCOLOREFFECT current{};
        if (!read_(&current)) return false;

        if (modes_.active() && !matches(current, applied_)) {
            modes_ = modes_.off();
            return !next.active();
        }
        if (!modes_.active()) original_ = current;
        auto effect = transform(original_, next);
        if (!write_(&effect)) return false;
        applied_ = effect;
        modes_ = next;
        return true;
    }

    bool restore() { return set(modes_.off()); }

private:
    Read read_;
    Write write_;
    Modes modes_{};
    MAGCOLOREFFECT original_{};
    MAGCOLOREFFECT applied_{};
};

} // namespace comfort
