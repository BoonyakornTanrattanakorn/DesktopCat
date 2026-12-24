// Reads the state of the user's desktop: monitors, windows, icons, fullscreen apps.
// Only positions are read, never titles, file names or contents.
#pragma once
#include "win.h"

namespace dc {

class Desktop {
public:
    Desktop();
    ~Desktop();
    std::vector<RECT> workAreas() const;
    // Cheap enough to call twice per second. Skips this process, minimised, cloaked,
    // fully transparent and click-through overlay windows, the shell's own windows and the taskbar.
    std::vector<RECT> coveredAreas() const;
    std::vector<RECT> iconAreas();   // slow, call every 30 s at most
    bool fullscreenApp() const;
    static float primaryScale();     // 1.0 at 96 DPI
    static float secondsSinceInput();
};

}  // namespace dc
