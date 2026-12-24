#include <filesystem>
#include <string>

#include "../src/platform/shell.h"
#include "check.h"

using namespace dc;

namespace {

// A fresh folder with Thai characters in its name, removed again afterwards.
struct TempDir {
    std::filesystem::path path;
    TempDir() {
        path = std::filesystem::temp_directory_path() /
               (L"dc_test_\u0E41\u0E21\u0E27_" + std::to_wstring(GetCurrentProcessId()));
        std::filesystem::remove_all(path);
    }
    ~TempDir() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
    std::wstring file(const wchar_t* name) const { return (path / name).wstring(); }
};

void put(const std::wstring& file, const wchar_t* key, const wchar_t* value) {
    WritePrivateProfileStringW(L"DesktopCat", key, value, file.c_str());
}

bool isDefault(const Settings& s) {
    const Settings d;
    return s.volume == d.volume && s.muted == d.muted && s.size == d.size && s.ballVisible == d.ballVisible &&
           s.potVisible == d.potVisible && s.bigSeconds == d.bigSeconds && !s.hasPositions &&
           s.laserKey == d.laserKey && s.clickThroughKey == d.clickThroughKey && s.hideKey == d.hideKey;
}

bool parses(const wchar_t* text, UINT modifiers, UINT key) {
    const auto s = parseShortcut(text);
    return s && s->modifiers == modifiers && s->key == key;
}

}  // namespace

TEST(missing_file_gives_defaults) {
    TempDir dir;
    CHECK(isDefault(loadSettingsFrom(dir.file(L"none.ini"))));
}

TEST(settings_round_trip) {
    TempDir dir;
    const std::wstring file = (dir.path / L"sub" / L"settings.ini").wstring();
    Settings s;
    s.volume = 80;
    s.muted = true;
    s.size = 2;
    s.ballVisible = false;
    s.potVisible = false;
    s.bigSeconds = 42.5f;
    s.hasPositions = true;
    s.cat = {-1920, 5};
    s.ball = {100, 200};
    s.pot = {2559, 1399};
    s.laserKey = L"Shift+Win+F12";
    s.clickThroughKey = L"";
    s.hideKey = L"Ctrl+Home";
    saveSettingsTo(s, file);

    const Settings r = loadSettingsFrom(file);
    CHECK(r.volume == 80 && r.muted && r.size == 2 && !r.ballVisible && !r.potVisible && r.bigSeconds == 42.5f);
    CHECK(r.hasPositions && r.cat.x == -1920 && r.cat.y == 5 && r.ball.x == 100 && r.pot.y == 1399);
    CHECK(r.laserKey == s.laserKey && r.clickThroughKey.empty() && r.hideKey == s.hideKey);
    CHECK(!std::filesystem::exists(file + L".tmp"));

    // Saving the same again leaves the file alone; other text survives a change.
    put(file, L"note", L"\u0E2A\u0E27\u0E31\u0E2A\u0E14\u0E35");
    const auto stamp = std::filesystem::last_write_time(file);
    Sleep(30);
    saveSettingsTo(s, file);
    CHECK(std::filesystem::last_write_time(file) == stamp);
    s.volume = 20;
    saveSettingsTo(s, file);
    CHECK(loadSettingsFrom(file).volume == 20);
    wchar_t note[32] = {};
    GetPrivateProfileStringW(L"DesktopCat", L"note", L"", note, 32, file.c_str());
    CHECK(std::wstring(note) == L"\u0E2A\u0E27\u0E31\u0E2A\u0E14\u0E35");
}

TEST(broken_values_fall_back) {
    TempDir dir;
    const std::wstring file = dir.file(L"settings.ini");
    saveSettingsTo(Settings{}, file);
    put(file, L"volume", L"101");
    put(file, L"muted", L"yes");
    put(file, L"size", L"-1");
    put(file, L"ball", L"0.5");
    put(file, L"pot", L"");
    put(file, L"bigSeconds", L"2");
    put(file, L"laserKey", L"Banana");
    put(file, L"catX", L"10");
    put(file, L"catY", L"10");
    put(file, L"ballX", L"10");
    put(file, L"ballY", L"10");
    put(file, L"potX", L"10");  // potY is missing
    CHECK(isDefault(loadSettingsFrom(file)));
    put(file, L"potY", L"99999999");
    CHECK(!loadSettingsFrom(file).hasPositions);
    put(file, L"potY", L"12abc");
    CHECK(!loadSettingsFrom(file).hasPositions);
    put(file, L"potY", L"12");
    CHECK(loadSettingsFrom(file).hasPositions);
    for (const wchar_t* bad : {L"601", L"nan", L"inf", L"12s"}) {
        put(file, L"bigSeconds", bad);
        CHECK(loadSettingsFrom(file).bigSeconds == 20);
    }
}

TEST(shortcuts) {
    CHECK(parses(L"Ctrl+Alt+L", MOD_CONTROL | MOD_ALT, 'L'));
    CHECK(parses(L" ctrl + ALT + l ", MOD_CONTROL | MOD_ALT, 'L'));
    CHECK(parses(L"Shift+7", MOD_SHIFT, '7'));
    CHECK(parses(L"Win+F1", MOD_WIN, VK_F1));
    CHECK(parses(L"Alt+f24", MOD_ALT, VK_F24));
    CHECK(parses(L"Ctrl+Space", MOD_CONTROL, VK_SPACE));
    CHECK(parses(L"Ctrl+Insert", MOD_CONTROL, VK_INSERT));
    CHECK(parses(L"Ctrl+Home", MOD_CONTROL, VK_HOME));
    CHECK(parses(L"Ctrl+End", MOD_CONTROL, VK_END));
    CHECK(parses(L"Ctrl+PageUp", MOD_CONTROL, VK_PRIOR));
    CHECK(parses(L"Ctrl+pagedown", MOD_CONTROL, VK_NEXT));
    CHECK(parses(L"Ctrl+F", MOD_CONTROL, 'F'));
    for (const wchar_t* bad : {L"", L"  ", L"L", L"Ctrl", L"Ctrl+Alt", L"Ctrl+", L"+L", L"Ctrl++L", L"Ctrl+L+K",
                               L"Ctrl+F0", L"Ctrl+F25", L"Ctrl+F01", L"Ctrl+Fx", L"Meta+L", L"Ctrl+Escape"})
        CHECK(!parseShortcut(bad));
}

TEST(start_with_windows) {
    const wchar_t* key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    BYTE previous[4096];
    DWORD size = sizeof previous, type = 0;
    const bool existed = RegGetValueW(HKEY_CURRENT_USER, key, L"DesktopCat", RRF_RT_ANY | RRF_NOEXPAND, &type,
                                      previous, &size) == ERROR_SUCCESS;

    setStartsWithWindows(true);
    CHECK(startsWithWindows());
    wchar_t value[2048] = {};
    DWORD bytes = sizeof value;
    CHECK(RegGetValueW(HKEY_CURRENT_USER, key, L"DesktopCat", RRF_RT_REG_SZ, nullptr, value, &bytes) == ERROR_SUCCESS);
    const std::wstring text = value;
    CHECK(text.size() > 6 && text.front() == L'"' && text.back() == L'"' && text.find(L"test_shell") != text.npos);
    setStartsWithWindows(false);
    CHECK(!startsWithWindows());

    if (existed) CHECK(RegSetKeyValueW(HKEY_CURRENT_USER, key, L"DesktopCat", type, previous, size) == ERROR_SUCCESS);
    CHECK(startsWithWindows() == existed);
}

TEST_MAIN()
