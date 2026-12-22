#include "popup.h"
#include <cassert>

using namespace comfort;

int main() {
    const SIZE size{225, 100};
    assert(rowAt({0, 0}, size) == 0);
    assert(rowAt({224, 49}, size) == 0);
    assert(rowAt({0, 50}, size) == 1);
    assert(rowAt({224, 99}, size) == 1);
    assert(rowAt({225, 99}, size) == -1);
    assert(rowAt({0, 100}, size) == -1);
    assert(rowAt({-1, 0}, size) == -1);

    const RECT work{-1920, -100, 0, 940};
    const POINT lower = placePanel({-3, 965}, work, size, 12);
    assert(lower.x == -237 && lower.y == 828);
    const POINT upper = placePanel({-1900, -103}, work, size, 12);
    assert(upper.x == -1908 && upper.y == -88);

    Tween tween;
    assert(tween.done(0) && tween.value(0) == 0);
    tween.move(true, 10, 160);
    assert(tween.on() && !tween.done(169) && tween.value(90) == .5f);
    tween.move(false, 90, 160);
    assert(tween.value(90) == .5f);
    assert(tween.done(250) && tween.value(250) == 0);
    tween.move(true, 260, 0);
    assert(tween.done(260) && tween.value(260) == 1);
}
