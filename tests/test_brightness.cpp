#include "brightness.h"

#include <atomic>
#include <cassert>

using namespace comfort;

namespace {
std::atomic<int> monitors[]{60, 80, unavailable};
std::atomic<int> writes{0};

int simulated(const Display& display, int request) {
    auto& actual = monitors[display.number - 1];
    if (request >= 0) {
        Sleep(5);
        actual = request;
        ++writes;
    }
    return actual;
}

void waitFor(Brightness& lights, int wanted) {
    const auto deadline = GetTickCount64() + 3000;
    while (wanted && GetTickCount64() < deadline) {
        MSG event{};
        if (PeekMessage(&event, nullptr, Brightness::updated, Brightness::updated, PM_REMOVE)) {
            if (lights.receive(event.wParam, int(event.lParam))) --wanted;
        } else {
            Sleep(5);
        }
    }
    assert(!wanted);
}
} // namespace

int main() {
    assert(brightnessPercent(10, 100, 190) == 50);
    assert(brightnessPercent(10, 10, 190) == 0);
    assert(brightnessPercent(10, 190, 190) == 100);
    assert(brightnessPercent(10, 200, 190) == unavailable);
    assert(brightnessPercent(0, 0, 0) == unavailable);
    assert(brightnessRaw(10, 50, 190) == 100);
    assert(brightnessRaw(10, -1, 190) == 10);
    assert(brightnessRaw(10, 101, 190) == 190);

    HWND target = CreateWindowEx(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                                 nullptr, GetModuleHandle(nullptr), nullptr);
    assert(target);
    const Display first{nullptr, 0, 1, L"A"}, second{nullptr, 0, 2, L"B"};
    const Display disabled{nullptr, 0, 3, L"C"};
    {
        Brightness lights(simulated);
        lights.refresh(target, {first, second, disabled});
        waitFor(lights, 3);
        assert(lights.count() == 3 && lights.rows()[0].value == 60 && lights.rows()[1].value == 80);
        assert(!lights.set(2, 90) && !lights.set(3, 10) && !lights.set(-1, 0));
        for (int i = 0; i <= 100; ++i) lights.set(0, i);
        assert(lights.set(1, 42));
        waitFor(lights, 2);
        assert(monitors[0] == 100 && monitors[1] == 42 && monitors[2] == unavailable);
        assert(writes < 102);
        assert(lights.set(1, 0));
        waitFor(lights, 1);
        assert(lights.rows()[1].value == 0 && monitors[0] == 100);
        lights.refresh(target, {first, second});
        lights.refresh(target, {second});
        waitFor(lights, 1);
        assert(lights.count() == 1 && lights.rows()[0].number == 2 && lights.rows()[0].value == 0);
        assert(lights.set(0, 35));
        waitFor(lights, 1);
        assert(monitors[0] == 100 && monitors[1] == 35);
    }
    DestroyWindow(target);
}
