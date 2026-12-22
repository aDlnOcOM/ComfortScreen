#include "filters.h"

#include <cassert>

using namespace comfort;

namespace {
MAGCOLOREFFECT identity() {
    MAGCOLOREFFECT result{};
    for (int i = 0; i < 5; ++i) result.transform[i][i] = 1;
    return result;
}

MAGCOLOREFFECT desktop = identity();
bool failRead = false;
bool failWrite = false;
int writes = 0;

BOOL WINAPI readEffect(MAGCOLOREFFECT* effect) {
    *effect = desktop;
    return !failRead;
}

BOOL WINAPI writeEffect(PMAGCOLOREFFECT effect) {
    if (failWrite) return FALSE;
    ++writes;
    desktop = *effect;
    return TRUE;
}
} // namespace

int main() {
    const auto gray = transform(identity(), {true, false});
    const auto warm = transform(identity(), {false, true});
    const auto both = transform(identity(), {true, true});
    assert(nearbyintf(gray.transform[1][2] * 10000) == 7152);
    assert(gray.transform[2][0] == gray.transform[2][2]);
    assert(warm.transform[0][0] == 1 && warm.transform[1][1] > warm.transform[2][2]);
    assert(warm.transform[2][2] == .7f && warm.transform[3][3] == 1);
    assert(matches(both, transform(gray, {false, true})));
    assert(!matches(both, transform(warm, {true, false})));
    assert(transform(identity(), {false, true, {100, 75}}).transform[2][2] < .7f);
    assert(transform(identity(), {false, true, {100, 25}}).transform[2][2] > .7f);
    const auto half = transform(identity(), {true, false, {50, 50}});
    assert(std::abs(half.transform[0][0] - .6063f) < 1e-6f);
    assert(std::abs(half.transform[0][1] - .1063f) < 1e-6f);
    assert(matches(transform(half, {false, true, {50, 75}}),
                   transform(identity(), {true, true, {50, 75}})));

    Filters filters(readEffect, writeEffect);
    desktop.transform[4][0] = .125f;
    desktop.transform[1][1] = .9f;
    const auto original = desktop;
    assert(filters.restore() && writes == 0);
    assert(filters.set({true, false}));
    assert(desktop.transform[4][2] == .125f * .2126f);
    assert(filters.set({true, false, {100, 75}}));
    assert(filters.modes().levels.warm == 75 && writes == 1);
    assert(filters.set({true, true}));
    assert(filters.set({false, true}));
    assert(matches(desktop, transform(original, {false, true})));

    failWrite = true;
    assert(!filters.restore() && filters.modes().warm);
    failWrite = false;
    failRead = true;
    assert(!filters.set({true, true}) && !filters.modes().gray);
    failRead = false;
    assert(filters.restore() && matches(desktop, original));
    assert(writes == 4);

    assert(filters.set({true, true}));
    desktop = identity();
    assert(filters.restore() && writes == 5 && matches(desktop, identity()));
    assert(filters.set({true, false}));
    desktop = warm;
    filters.refresh();
    assert(!filters.modes().active() && writes == 6);
    assert(filters.set({true, false}));
    desktop = gray;
    assert(!filters.set({true, true}));
    assert(!filters.modes().active() && matches(desktop, gray));

    desktop = identity();
    assert(filters.set({false, true, {60, 75}}));
    const auto before = writes;
    assert(filters.set({false, true, {80, 75}}) && writes == before);
    assert(filters.set({true, true, {80, 75}}));
    assert(filters.set({true, true, {50, 50}}));
    assert(matches(desktop, transform(half, {false, true})));
    assert(filters.restore() && matches(desktop, identity()));
    assert(filters.modes().levels.gray == 50);
}
