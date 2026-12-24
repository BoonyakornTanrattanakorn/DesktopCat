// Draws DrawItems, one small layered window per slot, and reports mouse input on them.
// The windows live between the desktop icons and the application windows.
#pragma once
#include <memory>
#include "../core/sim.h"
#include "win.h"

namespace dc {

class StageListener {
public:
    virtual ~StageListener() = default;
    virtual void onPointerDown(ObjectId id, POINT physical) = 0;
    virtual void onPointerMove(POINT physical) = 0;        // while captured
    virtual void onPointerUp(POINT physical) = 0;
    virtual void onPointerCancel() = 0;                    // capture lost
    virtual void onPointerHover(ObjectId id, POINT physical) = 0;
    virtual void onContextMenu(POINT physical) = 0;        // right click on any object
};

class Stage {
public:
    Stage();
    ~Stage();
    // Loads every sprite strip and creates the windows, hidden. False if a sprite is unusable.
    bool init(HINSTANCE instance, StageListener& listener);
    void setScale(float monitorScale, float bodyScale);  // base sprite scale, a multiple of 0.5
    void setClickThrough(bool on);
    // Shows items back to front and hides slots without an item. Only touches windows
    // whose picture, size, position or order changed.
    void present(const std::vector<DrawItem>& items);
    void hideAll();
    // Call about twice per second. Keeps the windows just above the desktop icons, and lifts
    // them while Show Desktop (Win+D) has put the desktop in front of them.
    void maintainLayer();
    bool ownsWindow(HWND h) const;

private:
    friend struct StageProbe;  // tests/demo_stage.cpp
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace dc
