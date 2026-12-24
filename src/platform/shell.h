// Tray icon, menu, shortcuts, settings file, start with Windows, single instance.
#pragma once
#include <optional>
#include "win.h"

namespace dc {

struct Settings {
    int volume = 40;          // 0..100
    bool muted = false;
    int size = 1;             // 0 small, 1 medium, 2 large
    bool ballVisible = true;
    bool potVisible = true;
    float bigSeconds = 20;    // 3..600
    // Last positions as physical px. hasPositions is false on first run.
    bool hasPositions = false;
    POINT cat{}, ball{}, pot{};
    // Text such as "Ctrl+Alt+L". Empty means disabled.
    std::wstring laserKey = L"Ctrl+Alt+L";
    std::wstring clickThroughKey = L"Ctrl+Alt+C";
    std::wstring hideKey = L"Ctrl+Alt+H";
};
// %APPDATA%\DesktopCat\settings.ini. Missing or invalid values keep their default.
Settings loadSettings();
void saveSettings(const Settings& s);
// Same, for a given file. Used by the two above and by tests.
Settings loadSettingsFrom(const std::wstring& path);
void saveSettingsTo(const Settings& s, const std::wstring& path);

struct Shortcut { UINT modifiers = 0; UINT key = 0; };
std::optional<Shortcut> parseShortcut(const std::wstring& text);

bool startsWithWindows();
void setStartsWithWindows(bool on);  // HKCU Run key, quoted path of this exe

enum class Command {
    None, ToggleBall, ToggleLaser, TogglePot, CallCat, ToggleMute,
    Volume20, Volume40, Volume60, Volume80, Volume100,
    SizeSmall, SizeMedium, SizeLarge, ToggleClickThrough, ToggleHide, ToggleAutostart, Exit
};

struct MenuState {
    Settings settings;
    bool laser = false, clickThrough = false, hidden = false, autostart = false;
    bool laserKeyOk = false, clickThroughKeyOk = false, hideKeyOk = false;  // registered
};

class Tray {
public:
    // The owner window receives kMessage, plus the "TaskbarCreated" message (see taskbarCreated()).
    static constexpr UINT kMessage = WM_APP + 1;
    bool add(HWND owner, HINSTANCE instance);
    void remove();
    static UINT taskbarCreated();  // re-add the icon when this message arrives
    // Shows the menu at a screen point and returns the choice. Closes when clicking elsewhere.
    Command showMenu(POINT at, const MenuState& state);

private:
    HWND owner_ = nullptr;
    HICON icon_ = nullptr;  // only set when loaded from our resources
};

}  // namespace dc
