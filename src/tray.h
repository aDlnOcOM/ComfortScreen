#pragma once

#include "filters.h"
#include <shellapi.h>

namespace comfort {

enum Command : UINT {
    Show = 1, Grayscale, WarmScreen, EditGray, EditWarm, EditWhite, EditAlgorithm, Animations, About, Quit
};

class Tray {
public:
    static constexpr UINT callback = WM_APP + 1;
    bool attach(HWND window, Modes modes);
    bool update(Modes modes);
    void remove();
    POINT anchor() const;
    bool underCursor() const;
    UINT menu(POINT at, Modes modes, bool animations);

private:
    bool bounds(RECT& result) const;
    NOTIFYICONDATA data_{};
    bool installed_ = false;
};

} // namespace comfort
