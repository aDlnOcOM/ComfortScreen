#pragma once

#include <windows.h>
#include <magnification.h>
#include <cmath>

namespace comfort {

enum class Algorithm { Standard, Average, Balanced };
constexpr const wchar_t* algorithmNames[] = {L"Standard", L"Average", L"Balanced"};
constexpr int maxProtection = 30;
constexpr UINT transitionMs = 400;

struct Levels {
    int gray = 100;
    int warm = 50;
    int protection = 15;
    Algorithm algorithm = Algorithm::Balanced;

    bool sameGray(const Levels& other) const {
        return gray == other.gray && protection == other.protection && algorithm == other.algorithm;
    }

    int forRow(int row) const { return row ? warm : gray; }
};

struct Modes {
    bool gray = false;
    bool warm = false;
    Levels levels{};

    bool active() const { return gray || warm; }
    Modes off() const { return {false, false, levels}; }
};

inline float luma(const float* row, Algorithm algorithm) {
    switch (algorithm) {
    case Algorithm::Standard: return row[0] * .2126f + row[1] * .7152f + row[2] * .0722f;
    case Algorithm::Average: return (row[0] + row[1] + row[2]) / 3;
    case Algorithm::Balanced: return row[0] * .299f + row[1] * .587f + row[2] * .114f;
    }
    return 0;
}

inline MAGCOLOREFFECT transform(MAGCOLOREFFECT base, Modes modes) {
    // Windows multiplies a row vector [R G B A 1] by this matrix.
    // Apply our operation to the existing output, including its translation.
    const float gray = modes.levels.gray / 100.0f;
    const float gain = 1.0f - modes.levels.protection / 100.0f;
    const float warmth = modes.levels.warm / 100.0f * .6f;
    for (auto& row : base.transform) {
        if (modes.gray) {
            const float neutral = luma(row, modes.levels.algorithm);
            for (int channel = 0; channel < 3; ++channel)
                row[channel] = gain * ((1 - gray) * row[channel] + gray * neutral);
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

    bool transitioning() const { return duration_ != 0; }

    void refresh() {
        MAGCOLOREFFECT current{};
        if (owned_ && read_(&current) && !matches(current, applied_)) release();
    }

    bool set(Modes next, UINT duration = 0, ULONGLONG now = GetTickCount64()) {
        // Edits to an inactive profile never touch the shared desktop matrix.
        if (modes_.gray == next.gray && modes_.warm == next.warm &&
            (!next.gray || modes_.levels.sameGray(next.levels)) &&
            (!next.warm || modes_.levels.warm == next.levels.warm)) {
            modes_ = next;
            return true;
        }
        MAGCOLOREFFECT current{};
        if (!read_(&current)) return false;
        if (owned_ && !matches(current, applied_)) {
            release();
            return !next.active();
        }
        if (!owned_) original_ = current;
        auto target = transform(original_, next);
        // Slider changes during a fade keep its deadline, even if Warm Screen
        // is toggled on the same frame.
        if (!duration && transitioning() && now - started_ < duration_)
            duration = duration_ - UINT(now - started_);
        if (duration && !matches(current, target)) {
            // Reversing a fade starts at the last displayed frame. Its destination
            // is always calculated from the exact pre-filter desktop matrix.
            from_ = applied_ = current;
            target_ = target;
            started_ = now;
            duration_ = duration;
            owned_ = true;
        } else {
            if (!write_(&target)) return false;
            applied_ = target;
            duration_ = 0;
            owned_ = next.active();
        }
        modes_ = next;
        return true;
    }

    bool advance(ULONGLONG now, bool finish = false) {
        if (!transitioning()) return true;
        MAGCOLOREFFECT current{};
        if (!read_(&current)) return false;
        if (!matches(current, applied_)) {
            release();
            return true;
        }
        const auto elapsed = now - started_;
        const bool last = finish || elapsed >= duration_;
        auto frame = target_;
        if (!last) {
            const float t = float(elapsed) / duration_;
            const float amount = t * t * (3 - 2 * t);
            for (int i = 0; i < 5; ++i) {
                for (int j = 0; j < 5; ++j) {
                    const float start = from_.transform[i][j];
                    frame.transform[i][j] = start + amount * (target_.transform[i][j] - start);
                }
            }
        }
        if (!write_(&frame)) return false;
        applied_ = frame;
        if (last) {
            duration_ = 0;
            owned_ = modes_.active();
        }
        return true;
    }

    bool restore() {
        duration_ = 0;
        if (!owned_) return true;
        MAGCOLOREFFECT current{};
        if (!read_(&current)) return false;
        if (matches(current, applied_) && !write_(&original_)) return false;
        release();
        return true;
    }

private:
    void release() {
        owned_ = false;
        duration_ = 0;
        modes_ = modes_.off();
    }

    Read read_;
    Write write_;
    Modes modes_{};
    bool owned_ = false;
    MAGCOLOREFFECT original_{};
    MAGCOLOREFFECT applied_{};
    MAGCOLOREFFECT from_{};
    MAGCOLOREFFECT target_{};
    ULONGLONG started_ = 0;
    UINT duration_ = 0;
};

} // namespace comfort
