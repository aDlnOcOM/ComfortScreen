#pragma once

#include "filters.h"
#include <cwchar>

namespace comfort {

// Store preferences only. Never persist ownership of the desktop effect.
struct Settings {
    Levels levels{};
    bool animations = true;

    static Settings load() {
        Settings result;
        wchar_t file[MAX_PATH]{};
        if (!path(file, false)) return result;
        const auto readLevel = [&](const wchar_t* key, int fallback) {
            const UINT value = GetPrivateProfileInt(L"Profiles", key, fallback, file);
            return value >= 1 && value <= 100 ? int(value) : fallback;
        };
        result.levels.gray = readLevel(L"Grayscale", result.levels.gray);
        result.levels.warm = readLevel(L"WarmScreen", result.levels.warm);
        result.animations = GetPrivateProfileInt(L"Profiles", L"Animations", 1, file) != 0;
        return result;
    }

    bool save() const {
        wchar_t file[MAX_PATH]{};
        if (!path(file, true)) return false;
        wchar_t entries[96]{};
        // WritePrivateProfileSection expects a double-NUL terminated list.
        swprintf_s(entries, L"Grayscale=%d%cWarmScreen=%d%cAnimations=%d%c",
                   levels.gray, 0, levels.warm, 0, int(animations), 0);
        return WritePrivateProfileSection(L"Profiles", entries, file) != FALSE;
    }

private:
    static bool path(wchar_t (&file)[MAX_PATH], bool create) {
        DWORD size = GetEnvironmentVariable(L"LOCALAPPDATA", file, MAX_PATH);
        if (!size || size + 32 >= MAX_PATH) return false;
        wcscat_s(file, L"\\ComfortScreen");
        if (create && !CreateDirectory(file, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
        wcscat_s(file, L"\\settings.ini");
        return true;
    }
};

} // namespace comfort
