#include "shell.h"

#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <iterator>

#pragma comment(lib, "uuid.lib")

namespace dc {
namespace {

constexpr wchar_t kSection[] = L"DesktopCat";
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"DesktopCat";
constexpr wchar_t kMissing[] = L"\x01";
constexpr long kMaxCoordinate = 100000;

std::wstring settingsPath() {
    PWSTR folder = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &folder)))
        path = std::wstring(folder) + L"\\DesktopCat\\settings.ini";
    CoTaskMemFree(folder);
    return path;
}

std::optional<std::wstring> readText(const std::wstring& path, const wchar_t* key) {
    wchar_t buffer[256];
    GetPrivateProfileStringW(kSection, key, kMissing, buffer, static_cast<DWORD>(std::size(buffer)), path.c_str());
    if (!wcscmp(buffer, kMissing)) return std::nullopt;
    return std::wstring(buffer);
}

std::optional<float> readNumber(const std::wstring& path, const wchar_t* key) {
    const auto text = readText(path, key);
    if (!text || text->empty()) return std::nullopt;
    wchar_t* end = nullptr;
    const float value = std::wcstof(text->c_str(), &end);
    if (*end || !std::isfinite(value)) return std::nullopt;
    return value;
}

// A whole number inside [low, high], else nothing.
std::optional<int> readInt(const std::wstring& path, const wchar_t* key, int low, int high) {
    const auto v = readNumber(path, key);
    if (!v || *v < low || *v > high || *v != std::floor(*v)) return std::nullopt;
    return static_cast<int>(*v);
}

using Entry = std::pair<const wchar_t*, std::wstring>;

std::vector<Entry> entries(const Settings& s) {
    wchar_t big[32];
    swprintf_s(big, L"%g", s.bigSeconds);
    std::vector<Entry> list = {
        {L"volume", std::to_wstring(s.volume)},
        {L"muted", s.muted ? L"1" : L"0"},
        {L"size", std::to_wstring(s.size)},
        {L"ball", s.ballVisible ? L"1" : L"0"},
        {L"pot", s.potVisible ? L"1" : L"0"},
        {L"bigSeconds", big},
        {L"laserKey", s.laserKey},
        {L"clickThroughKey", s.clickThroughKey},
        {L"hideKey", s.hideKey},
    };
    if (s.hasPositions) {
        const std::pair<const wchar_t*, LONG> positions[] = {{L"catX", s.cat.x},   {L"catY", s.cat.y},
                                                             {L"ballX", s.ball.x}, {L"ballY", s.ball.y},
                                                             {L"potX", s.pot.x},   {L"potY", s.pot.y}};
        for (const auto& [key, value] : positions) list.emplace_back(key, std::to_wstring(value));
    }
    return list;
}

bool writeNewFile(const std::wstring& path) {
    // The BOM makes the profile functions keep the file in UTF-16. The comment line comes first so
    // that the section is still found if an editor saves the file as UTF-8 with its own BOM.
    static constexpr wchar_t kHeader[] = L"\xFEFF; DesktopCat settings\r\n[DesktopCat]\r\n";
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    constexpr DWORD size = sizeof kHeader - sizeof(wchar_t);
    DWORD written = 0;
    const bool ok = WriteFile(file, kHeader, size, &written, nullptr) && written == size;
    CloseHandle(file);
    return ok;
}

std::wstring lower(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

UINT keyCode(const std::wstring& name) {
    if (name.size() == 1) {
        const wchar_t c = name[0];
        if (c >= L'a' && c <= L'z') return c - L'a' + 'A';
        if (c >= L'0' && c <= L'9') return c;
    }
    if (name.size() >= 2 && name.size() <= 3 && name[0] == L'f' && name[1] != L'0' &&
        std::all_of(name.begin() + 1, name.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; })) {
        const int n = std::stoi(name.substr(1));
        return n <= 24 ? VK_F1 + n - 1 : 0;
    }
    static constexpr std::pair<const wchar_t*, UINT> kNamed[] = {
        {L"space", VK_SPACE}, {L"insert", VK_INSERT}, {L"home", VK_HOME},
        {L"end", VK_END},     {L"pageup", VK_PRIOR},  {L"pagedown", VK_NEXT}};
    for (const auto& [text, code] : kNamed)
        if (name == text) return code;
    return 0;
}

std::wstring runCommand() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return L"\"" + path + L"\"";
}

NOTIFYICONDATAW iconData(HWND owner) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof data;
    data.hWnd = owner;
    data.uID = 1;
    return data;
}

UINT id(Command c) { return static_cast<UINT>(c); }

void item(HMENU menu, Command c, const std::wstring& text, bool checked = false) {
    AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : 0u), id(c), text.c_str());
}

void separator(HMENU menu) { AppendMenuW(menu, MF_SEPARATOR, 0, nullptr); }

std::wstring withShortcut(const wchar_t* text, const std::wstring& shortcut, bool registered) {
    if (registered) return std::wstring(text) + L"\t" + shortcut;
    if (!shortcut.empty()) return std::wstring(text) + L"\t(shortcut taken)";
    return text;
}

}  // namespace

Settings loadSettingsFrom(const std::wstring& path) {
    Settings s;
    if (path.empty()) return s;
    if (auto v = readInt(path, L"volume", 0, 100)) s.volume = *v;
    if (auto v = readInt(path, L"muted", 0, 1)) s.muted = *v != 0;
    if (auto v = readInt(path, L"size", 0, 2)) s.size = *v;
    if (auto v = readInt(path, L"ball", 0, 1)) s.ballVisible = *v != 0;
    if (auto v = readInt(path, L"pot", 0, 1)) s.potVisible = *v != 0;
    if (auto v = readNumber(path, L"bigSeconds"); v && *v >= 3 && *v <= 600) s.bigSeconds = *v;

    auto shortcut = [&](const wchar_t* key, std::wstring& out) {
        const auto text = readText(path, key);
        if (text && (text->empty() || parseShortcut(*text))) out = *text;  // empty: disabled
    };
    shortcut(L"laserKey", s.laserKey);
    shortcut(L"clickThroughKey", s.clickThroughKey);
    shortcut(L"hideKey", s.hideKey);

    const wchar_t* keys[] = {L"catX", L"catY", L"ballX", L"ballY", L"potX", L"potY"};
    int values[6]{};
    for (int i = 0; i < 6; ++i) {
        const auto v = readInt(path, keys[i], -kMaxCoordinate, kMaxCoordinate);
        if (!v) return s;
        values[i] = *v;
    }
    s.hasPositions = true;
    s.cat = {values[0], values[1]};
    s.ball = {values[2], values[3]};
    s.pot = {values[4], values[5]};
    return s;
}

void saveSettingsTo(const Settings& s, const std::wstring& path) {
    if (path.empty()) return;
    const auto list = entries(s);
    if (std::all_of(list.begin(), list.end(), [&](const Entry& e) { return readText(path, e.first) == e.second; }))
        return;

    std::error_code error;
    const auto folder = std::filesystem::path(path).parent_path();
    if (!folder.empty()) std::filesystem::create_directories(folder, error);

    // Change a copy and swap it in, so that the real file is never half written.
    const std::wstring temp = path + L".tmp";
    bool ok = false;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        WORD bom = 0;
        DWORD read = 0;
        const bool utf16 = ReadFile(file, &bom, sizeof bom, &read, nullptr) && read == sizeof bom && bom == 0xFEFF;
        CloseHandle(file);
        ok = utf16 && CopyFileW(path.c_str(), temp.c_str(), FALSE);  // keeps the user's comments
    }
    if (!ok) ok = writeNewFile(temp);
    for (const auto& [key, value] : list)
        ok = ok && WritePrivateProfileStringW(kSection, key, value.c_str(), temp.c_str());
    if (ok) ok = MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    if (!ok) {
        DeleteFileW(temp.c_str());
        logLine(L"settings not saved, error %lu", GetLastError());
    }
}

Settings loadSettings() { return loadSettingsFrom(settingsPath()); }
void saveSettings(const Settings& s) { saveSettingsTo(s, settingsPath()); }

std::optional<Shortcut> parseShortcut(const std::wstring& text) {
    Shortcut result;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t plus = std::min(text.find(L'+', start), text.size());
        std::wstring part = text.substr(start, plus - start);
        start = plus + 1;
        const size_t first = part.find_first_not_of(L" \t");
        if (first == std::wstring::npos) return std::nullopt;
        part = lower(part.substr(first, part.find_last_not_of(L" \t") - first + 1));

        if (part == L"ctrl") result.modifiers |= MOD_CONTROL;
        else if (part == L"alt") result.modifiers |= MOD_ALT;
        else if (part == L"shift") result.modifiers |= MOD_SHIFT;
        else if (part == L"win") result.modifiers |= MOD_WIN;
        else {
            const UINT key = keyCode(part);
            if (!key || result.key) return std::nullopt;
            result.key = key;
        }
    }
    if (!result.modifiers || !result.key) return std::nullopt;
    return result;
}

bool startsWithWindows() {
    return RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_ANY, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

void setStartsWithWindows(bool on) {
    if (on) {
        const std::wstring command = runCommand();
        RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, REG_SZ, command.c_str(),
                        static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue);
    }
}

bool Tray::add(HWND owner, HINSTANCE instance) {
    owner_ = owner;
    if (icon_) DestroyIcon(icon_);
    const UINT dpi = GetDpiForSystem();
    icon_ = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                          GetSystemMetricsForDpi(SM_CXSMICON, dpi),
                                          GetSystemMetricsForDpi(SM_CYSMICON, dpi), LR_DEFAULTCOLOR));
    NOTIFYICONDATAW data = iconData(owner);
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    data.uCallbackMessage = kMessage;
    data.hIcon = icon_ ? icon_ : LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(data.szTip, L"DesktopCat");
    return Shell_NotifyIconW(NIM_ADD, &data) || Shell_NotifyIconW(NIM_MODIFY, &data);
}

void Tray::remove() {
    if (owner_) {
        NOTIFYICONDATAW data = iconData(owner_);
        Shell_NotifyIconW(NIM_DELETE, &data);
        owner_ = nullptr;
    }
    if (icon_) {
        DestroyIcon(icon_);
        icon_ = nullptr;
    }
}

UINT Tray::taskbarCreated() {
    static const UINT message = RegisterWindowMessageW(L"TaskbarCreated");
    return message;
}

Command Tray::showMenu(POINT at, const MenuState& state) {
    const Settings& s = state.settings;
    const HMENU menu = CreatePopupMenu(), volume = CreatePopupMenu(), size = CreatePopupMenu();

    item(menu, Command::ToggleBall, L"Ball", s.ballVisible);
    item(menu, Command::ToggleLaser, withShortcut(L"Laser", s.laserKey, state.laserKeyOk), state.laser);
    item(menu, Command::TogglePot, L"Pot", s.potVisible);
    separator(menu);
    item(menu, Command::CallCat, L"Call the cat");
    separator(menu);

    for (int i = 0; i < 5; ++i) {
        const int percent = 20 * (i + 1);
        const auto c = static_cast<Command>(id(Command::Volume20) + i);
        item(volume, c, std::to_wstring(percent) + L"%");
        if (s.volume == percent)
            CheckMenuRadioItem(volume, id(Command::Volume20), id(Command::Volume100), id(c), MF_BYCOMMAND);
    }
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(volume), L"Volume");
    item(menu, Command::ToggleMute, L"Mute", s.muted);

    item(size, Command::SizeSmall, L"Small");
    item(size, Command::SizeMedium, L"Medium");
    item(size, Command::SizeLarge, L"Large");
    CheckMenuRadioItem(size, id(Command::SizeSmall), id(Command::SizeLarge),
                       id(Command::SizeSmall) + std::clamp(s.size, 0, 2), MF_BYCOMMAND);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(size), L"Size");

    item(menu, Command::ToggleClickThrough,
         withShortcut(L"Click-through", s.clickThroughKey, state.clickThroughKeyOk), state.clickThrough);
    item(menu, Command::ToggleHide,
         withShortcut(state.hidden ? L"Show" : L"Hide", s.hideKey, state.hideKeyOk), state.hidden);
    item(menu, Command::ToggleAutostart, L"Start with Windows", state.autostart);
    separator(menu);
    item(menu, Command::Exit, L"Exit");

    // Without the foreground the menu would not close on a click elsewhere.
    SetForegroundWindow(owner_);
    const int choice = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, at.x, at.y, owner_, nullptr);
    PostMessageW(owner_, WM_NULL, 0, 0);
    DestroyMenu(menu);  // also destroys the submenus
    return static_cast<Command>(choice);
}

}  // namespace dc
