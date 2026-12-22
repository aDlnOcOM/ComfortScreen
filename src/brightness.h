#pragma once

#include <windows.h>
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace comfort {

constexpr int reading = -2;
constexpr int unavailable = -1;

struct Light {
    int number;
    int value = reading;
};

struct Display {
    HMONITOR handle{};
    DWORD index{};
    int number{};
    std::wstring instance;
};

inline int brightnessPercent(DWORD low, DWORD value, DWORD high) {
    if (high <= low || value < low || value > high) return unavailable;
    return int(((value - low) * 100ULL + (high - low) / 2) / (high - low));
}

inline DWORD brightnessRaw(DWORD low, int percent, DWORD high) {
    return low + DWORD(((high - low) * static_cast<ULONGLONG>(std::clamp(percent, 0, 100)) + 50) / 100);
}

std::vector<Display> enumerateDisplays();
// A negative request only reads the current level.
int monitorBrightness(const Display& display, int request = -1);

class Brightness {
public:
    static constexpr UINT updated = WM_APP + 3;
    using Access = decltype(&monitorBrightness);

    explicit Brightness(Access access = monitorBrightness) : access_(access) {}
    ~Brightness();
    void refresh(HWND window, std::vector<Display> displays);
    bool set(int row, int value);
    bool receive(UINT_PTR ticket, int result);
    const std::vector<Light>& rows() const { return rows_; }
    int count() const { return int(rows_.size()); }

private:
    struct Job {
        HWND window;
        Display display;
        UINT_PTR ticket;
        int request;
    };
    void queue(int row, int value);
    void process();

    Access access_;
    HWND window_{};
    std::vector<Display> displays_;
    std::vector<Light> rows_;
    std::vector<UINT_PTR> tickets_;
    UINT_PTR sequence_ = 0;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::vector<Job> jobs_;
    bool stopping_ = false;
    std::thread thread_;
};

} // namespace comfort
