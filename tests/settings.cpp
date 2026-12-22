#include "settings.h"

#include <cassert>

using namespace comfort;

int wmain(int argc, wchar_t** argv) {
    if (argc != 2 || !SetEnvironmentVariable(L"LOCALAPPDATA", argv[1])) return 2;
    const auto defaults = Settings::load();
    assert(defaults.levels.gray == 100 && defaults.levels.warm == 50 && defaults.animations);
    const Settings custom{{38, 81}, false};
    assert(custom.save());
    const auto stored = Settings::load();
    assert(stored.levels.gray == 38 && stored.levels.warm == 81 && !stored.animations);
    const Settings invalid{{0, 300}, true};
    assert(invalid.save());
    const auto repaired = Settings::load();
    assert(repaired.levels.gray == 100 && repaired.levels.warm == 50 && repaired.animations);
}
