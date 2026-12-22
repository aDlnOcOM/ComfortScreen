#pragma once

#include <windows.h>
#include <magnification.h>
#include <cmath>

namespace comfort {

enum class Warmth { Light, Medium, Strong };

struct Modes {
    bool gray = false;
    bool warm = false;
    Warmth warmth = Warmth::Medium;

    bool active() const { return gray || warm; }
};

inline MAGCOLOREFFECT transform(MAGCOLOREFFECT base, Modes modes) {
    // Windows multiplies a row vector [R G B A 1] by this matrix.
    // Apply our operation to the existing output, including its translation.
    for (auto& row : base.transform) {
        if (modes.gray) {
            const float luma = row[0] * .2126f + row[1] * .7152f + row[2] * .0722f;
            row[0] = row[1] = row[2] = luma;
        }
        if (modes.warm) {
            const float amount = modes.warmth == Warmth::Light ? .15f :
                                 modes.warmth == Warmth::Medium ? .30f : .45f;
            row[1] *= 1.0f - amount * .30f;
            row[2] *= 1.0f - amount;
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
            modes_ = {false, false, modes_.warmth};
    }

    bool set(Modes next) {
        // Changing only the saved intensity has no visible effect until warmth is on.
        if (!modes_.warm && !next.warm && modes_.gray == next.gray) {
            modes_ = next;
            return true;
        }
        MAGCOLOREFFECT current{};
        if (!read_(&current)) return false;

        if (modes_.active() && !matches(current, applied_)) {
            modes_ = {false, false, next.warmth};
            return !next.active();
        }
        if (!modes_.active()) original_ = current;
        auto effect = transform(original_, next);
        if (!write_(&effect)) return false;
        applied_ = effect;
        modes_ = next;
        return true;
    }

    bool restore() { return set({false, false, modes_.warmth}); }

private:
    Read read_;
    Write write_;
    Modes modes_{};
    MAGCOLOREFFECT original_{};
    MAGCOLOREFFECT applied_{};
};

} // namespace comfort
