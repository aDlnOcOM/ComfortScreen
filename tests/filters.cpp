#include "filters.h"

#include <cassert>
#include <initializer_list>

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
    assert(std::abs(gray.transform[1][2] - .587f * .85f) < 1e-6f);
    const auto legacy = transform(identity(), {true, false, {100, 50, 0, Algorithm::Standard}});
    assert(nearbyintf(legacy.transform[1][2] * 10000) == 7152);
    const auto average = transform(identity(), {true, false, {100, 50, 0, Algorithm::Average}});
    assert(std::abs(average.transform[0][1] - 1.0f / 3) < 1e-6f);
    for (auto algo : {Algorithm::Standard, Algorithm::Balanced, Algorithm::Average}) {
        for (int protection : {0, 15, 30}) {
            for (int intensity : {1, 50, 100}) {
                const Levels levels{intensity, 50, protection, algo};
                const auto effect = transform(identity(), {true, false, levels});
                for (int c = 0; c < 3; ++c) {
                    const float white = effect.transform[0][c] + effect.transform[1][c] +
                                        effect.transform[2][c];
                    assert(std::abs(white - (1 - protection / 100.0f)) < 1e-6f);
                    assert(effect.transform[4][c] == 0);
                    assert(effect.transform[0][c] >= 0 && effect.transform[1][c] >= 0 &&
                           effect.transform[2][c] >= 0);
                }
                assert(matches(transform(identity(), {false, true, levels}), warm));
            }
        }
    }
    assert(gray.transform[2][0] == gray.transform[2][2]);
    assert(warm.transform[0][0] == 1 && warm.transform[1][1] > warm.transform[2][2]);
    assert(warm.transform[2][2] == .7f && warm.transform[3][3] == 1);
    assert(matches(both, transform(gray, {false, true})));
    assert(!matches(both, transform(warm, {true, false})));
    assert(transform(identity(), {false, true, {100, 75}}).transform[2][2] < .7f);
    assert(transform(identity(), {false, true, {100, 25}}).transform[2][2] > .7f);
    const auto half = transform(identity(), {true, false, {50, 50}});
    assert(std::abs(half.transform[0][0] - .6495f * .85f) < 1e-6f);
    assert(std::abs(half.transform[0][1] - .1495f * .85f) < 1e-6f);
    assert(matches(transform(half, {false, true, {50, 75}}),
                   transform(identity(), {true, true, {50, 75}})));

    Filters filters(readEffect, writeEffect);
    desktop.transform[4][0] = .125f;
    desktop.transform[1][1] = .9f;
    const auto original = desktop;
    assert(filters.restore() && writes == 0);
    assert(filters.set({true, false}));
    assert(std::abs(desktop.transform[4][2] - .125f * .299f * .85f) < 1e-6f);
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

    assert(filters.set({true, false}, transitionMs, 1000));
    assert(filters.transitioning() && matches(desktop, identity()));
    assert(filters.advance(1200));
    assert(std::abs(desktop.transform[0][0] - (.5f + .5f * .299f * .85f)) < 1e-6f);
    const auto middle = desktop;
    assert(filters.set({}, transitionMs, 1200));
    assert(filters.advance(1200) && matches(desktop, middle));
    assert(filters.advance(1600) && !filters.transitioning() && matches(desktop, identity()));
    const int idle = writes;
    assert(filters.advance(1700) && writes == idle);

    desktop = original;
    assert(filters.set({true, false}, transitionMs, 2000));
    assert(filters.advance(2150));
    assert(filters.set({true, true, {80, 60, 20, Algorithm::Average}}, 0, 2200));
    assert(filters.advance(2399) && filters.transitioning());
    assert(filters.advance(2400) && !filters.transitioning());
    assert(matches(desktop, transform(original, filters.modes())));
    assert(filters.set({}, transitionMs, 2500));
    assert(filters.advance(2550));
    assert(filters.restore() && matches(desktop, original));
    assert(!filters.transitioning());

    assert(filters.set({true, false}, transitionMs, 3000));
    assert(filters.advance(3100));
    desktop = warm;
    assert(filters.advance(3200) && !filters.transitioning() && !filters.modes().active());
    assert(filters.restore() && matches(desktop, warm));
    assert(filters.set({true, false}, transitionMs, 4000));
    failWrite = true;
    assert(!filters.advance(4100));
    failWrite = false;
    assert(filters.restore() && matches(desktop, warm));
}
