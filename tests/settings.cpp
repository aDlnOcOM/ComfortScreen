#include "settings.h"

#include <cassert>

using namespace comfort;

int wmain(int argc, wchar_t** argv) {
    if (argc != 2 || !SetEnvironmentVariable(L"LOCALAPPDATA", argv[1])) return 2;
    const auto defaults = Settings::load();
    assert(defaults.levels.gray == 100 && defaults.levels.warm == 50 && defaults.animations);
    assert(defaults.levels.protection == 15 && defaults.levels.algorithm == Algorithm::Balanced);
    const Settings custom{{38, 81, 0, Algorithm::Average}, false};
    assert(custom.save());
    const auto stored = Settings::load();
    assert(stored.levels.gray == 38 && stored.levels.warm == 81 && !stored.animations);
    assert(stored.levels.protection == 0 && stored.levels.algorithm == Algorithm::Average);
    const Settings invalid{{0, 300, 31, Algorithm(8)}, true};
    assert(invalid.save());
    const auto repaired = Settings::load();
    assert(repaired.levels.gray == 100 && repaired.levels.warm == 50 && repaired.animations);
    assert(repaired.levels.protection == 15 && repaired.levels.algorithm == Algorithm::Balanced);
}
