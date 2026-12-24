// Connects the simulation to Windows and runs the main loop.
//
// Options: --log <file> writes state changes, --exit-after <seconds> for unattended checks.
#include "platform/win.h"

#include <objbase.h>
#include <shellapi.h>
#include <timeapi.h>
#include <wtsapi32.h>

#include <cstdlib>
#include <ctime>

#include "core/sim.h"
#include "platform/audio.h"
#include "platform/desktop.h"
#include "platform/shell.h"
#include "platform/stage.h"

namespace dc {
namespace {

constexpr wchar_t kClass[] = L"DesktopCatMain";
constexpr wchar_t kMutex[] = L"Local\\DesktopCat.Instance";
constexpr UINT kCallCat = WM_APP + 2;  // sent by a second copy of the app
enum HotkeyId { kKeyLaser = 1, kKeyClickThrough, kKeyHide };

double seconds() {
    static const double freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart / freq;
}

class App : public StageListener {
public:
    App() : sim_(static_cast<uint64_t>(time(nullptr))) {}

    bool init(HINSTANCE instance) {
        instance_ = instance;
        settings_ = loadSettings();

        WNDCLASSW wc{};
        wc.lpfnWndProc = &App::windowProc;
        wc.hInstance = instance;
        wc.lpszClassName = kClass;
        RegisterClassW(&wc);
        // A hidden top-level window, because message-only windows miss broadcast messages.
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"DesktopCat", WS_POPUP, 0, 0, 0, 0,
                                  nullptr, nullptr, instance, this);
        if (!window_) return false;

        if (!stage_.init(instance, *this)) {
            MessageBoxW(nullptr, L"DesktopCat could not load its pictures.", L"DesktopCat", MB_ICONERROR);
            return false;
        }
        audio_.init();
        applyAudio();
        applySize();
        sim_.setBigSeconds(settings_.bigSeconds);
        refreshFloor(true);
        sim_.setVisible(ObjectId::Ball, settings_.ballVisible);
        sim_.setVisible(ObjectId::Pot, settings_.potVisible);
        if (settings_.hasPositions) {
            sim_.placeObject(ObjectId::Cat, toLogical(settings_.cat, scale_));
            sim_.placeObject(ObjectId::Ball, toLogical(settings_.ball, scale_));
            sim_.placeObject(ObjectId::Pot, toLogical(settings_.pot, scale_));
        }
        tray_.add(window_, instance);
        registerKeys();
        WTSRegisterSessionNotification(window_, NOTIFY_FOR_THIS_SESSION);
        // Tells us when the display turns off, so that nothing runs for a dark screen.
        powerNotify_ = RegisterPowerSettingNotification(window_, &GUID_CONSOLE_DISPLAY_STATE,
                                                        DEVICE_NOTIFY_WINDOW_HANDLE);
        return true;
    }

    int run(double exitAfter) {
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                              TIMER_ALL_ACCESS);
        if (!timer) timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
        const double started = seconds();
        double last = started;
        while (!quit_) {
            LARGE_INTEGER due;
            due.QuadPart = -static_cast<LONGLONG>(std::max(0.0, next_ - seconds()) * 1e7);
            SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
            MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);

            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) quit_ = true;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }

            const double now = seconds();
            if (exitAfter > 0 && now - started > exitAfter) quit_ = true;
            if (now < next_ && !wake_) continue;
            wake_ = false;
            tick(now, now - last);
            last = now;
            // Keep a steady rhythm, but do not try to catch up after a delay.
            next_ = std::max(next_ + 1.0 / rate(), now + 0.001);
            if (next_ > now + 1.0 / rate()) next_ = now + 1.0 / rate();
        }
        CloseHandle(timer);
        return 0;
    }

    void shutdown() {
        savePositions();
        saveSettings(settings_);
        stage_.hideAll();
        audio_.stopAll();
        tray_.remove();
        for (int id : {kKeyLaser, kKeyClickThrough, kKeyHide}) UnregisterHotKey(window_, id);
        if (powerNotify_) UnregisterPowerSettingNotification(powerNotify_);
        WTSUnRegisterSessionNotification(window_);
        DestroyWindow(window_);
    }

    // --- StageListener ---
    void onPointerDown(ObjectId id, POINT p) override { sim_.pointerDown(id, toLogical(p, scale_), seconds()); wake_ = true; }
    void onPointerMove(POINT p) override { sim_.pointerMove(toLogical(p, scale_), seconds()); }
    void onPointerUp(POINT p) override { sim_.pointerUp(toLogical(p, scale_), seconds()); wake_ = true; }
    void onPointerCancel() override { sim_.pointerCancel(); wake_ = true; }
    void onPointerHover(ObjectId id, POINT p) override { sim_.pointerHover(id, toLogical(p, scale_), seconds()); }
    void onContextMenu(POINT p) override { openMenu(p); }

private:
    bool paused() const { return hidden_ || fullscreen_ || locked_ || displayOff_; }
    double rate() const { return paused() ? 1.0 : std::max(1.0f, sim_.wantedRate()); }

    void tick(double now, double elapsed) {
        if (now >= nextLook_) {
            // Look around less often while the cat sleeps.
            nextLook_ = now + (sim_.wantedRate() <= 2 ? 1.0 : 0.5);
            const bool full = !hidden_ && !locked_ && desktop_.fullscreenApp();
            if (full) {
                fullscreen_ = true;
                fullscreenEnded_ = now;
            } else if (fullscreen_ && now - fullscreenEnded_ > 2.0) {
                fullscreen_ = false;
            }
            if (!paused()) {
                refreshFloor(now >= nextIcons_);
                stage_.maintainLayer();
            }
        }
        if (paused()) {
            if (!stageHidden_) {
                stage_.hideAll();
                audio_.stopAll();
                stageHidden_ = true;
                logLine(L"paused");
            }
            audio_.update(static_cast<float>(elapsed));
            return;
        }
        if (stageHidden_) {
            stageHidden_ = false;
            elapsed = 0;  // time spent paused is not simulated
            logLine(L"resumed");
        }

        POINT cursor{};
        GetCursorPos(&cursor);
        SYSTEMTIME local;
        GetLocalTime(&local);
        FrameInput in;
        in.cursor = toLogical(cursor, scale_);
        in.userIdle = Desktop::secondsSinceInput();
        in.hour = local.wHour;
        sim_.update(elapsed, in);

        stage_.present(sim_.draw());
        audio_.play(sim_.takeSounds());
        audio_.update(static_cast<float>(elapsed));

        if (sim_.brain().state() != loggedState_) {
            loggedState_ = sim_.brain().state();
            const Vec2 p = sim_.world().cat().pos;
            logLine(L"%hs at %.0f,%.0f energy %.0f play %.0f size %.1f", stateName(loggedState_), p.x, p.y,
                    sim_.brain().energy(), sim_.brain().playfulness(), sim_.brain().size());
        }
    }

    void refreshFloor(bool withIcons) {
        if (withIcons) {
            icons_ = desktop_.iconAreas();
            nextIcons_ = seconds() + 30;
        }
        FloorInfo f;
        for (const RECT& r : desktop_.workAreas()) f.areas.push_back(toLogical(r, scale_));
        for (const RECT& r : desktop_.coveredAreas()) f.covered.push_back(toLogical(r, scale_));
        for (const RECT& r : icons_) f.icons.push_back(toLogical(r, scale_));
        if (!f.areas.empty()) sim_.setFloor(std::move(f));
    }

    void applySize() {
        static constexpr float kSizes[] = {0.5f, 1.0f, 1.5f};
        const float body = kSizes[std::clamp(settings_.size, 0, 2)];
        scale_ = Desktop::primaryScale();
        stage_.setScale(scale_, body);
        sim_.setBodyScale(body);
    }

    void applyAudio() {
        audio_.setVolume(settings_.volume / 100.0f);
        audio_.setMuted(settings_.muted);
    }

    void registerKeys() {
        auto reg = [&](int id, const std::wstring& text) {
            auto k = parseShortcut(text);
            return k && RegisterHotKey(window_, id, k->modifiers | MOD_NOREPEAT, k->key) != FALSE;
        };
        laserKeyOk_ = reg(kKeyLaser, settings_.laserKey);
        clickThroughKeyOk_ = reg(kKeyClickThrough, settings_.clickThroughKey);
        hideKeyOk_ = reg(kKeyHide, settings_.hideKey);
    }

    void savePositions() {
        auto phys = [&](Vec2 v) { return POINT{lround(v.x * scale_), lround(v.y * scale_)}; };
        settings_.cat = phys(sim_.world().cat().pos);
        settings_.ball = phys(sim_.world().ball().pos);
        settings_.pot = phys(sim_.world().pot().pos);
        settings_.hasPositions = true;
    }

    void openMenu(POINT at) {
        MenuState m;
        m.settings = settings_;
        m.laser = sim_.laser();
        m.clickThrough = clickThrough_;
        m.hidden = hidden_;
        m.autostart = startsWithWindows();
        m.laserKeyOk = laserKeyOk_;
        m.clickThroughKeyOk = clickThroughKeyOk_;
        m.hideKeyOk = hideKeyOk_;
        run(tray_.showMenu(at, m), at);
    }

    void run(Command c, POINT at) {
        switch (c) {
            case Command::None: return;
            case Command::ToggleBall:
                settings_.ballVisible = !settings_.ballVisible;
                sim_.setVisible(ObjectId::Ball, settings_.ballVisible);
                break;
            case Command::TogglePot:
                settings_.potVisible = !settings_.potVisible;
                sim_.setVisible(ObjectId::Pot, settings_.potVisible);
                break;
            case Command::ToggleLaser: sim_.setLaser(!sim_.laser()); break;
            case Command::CallCat: sim_.callCat(toLogical(at, scale_)); break;
            case Command::ToggleMute: settings_.muted = !settings_.muted; applyAudio(); break;
            case Command::Volume20: settings_.volume = 20; applyAudio(); break;
            case Command::Volume40: settings_.volume = 40; applyAudio(); break;
            case Command::Volume60: settings_.volume = 60; applyAudio(); break;
            case Command::Volume80: settings_.volume = 80; applyAudio(); break;
            case Command::Volume100: settings_.volume = 100; applyAudio(); break;
            case Command::SizeSmall: settings_.size = 0; applySize(); break;
            case Command::SizeMedium: settings_.size = 1; applySize(); break;
            case Command::SizeLarge: settings_.size = 2; applySize(); break;
            case Command::ToggleClickThrough:
                clickThrough_ = !clickThrough_;
                stage_.setClickThrough(clickThrough_);
                break;
            case Command::ToggleHide: hidden_ = !hidden_; break;
            case Command::ToggleAutostart: setStartsWithWindows(!startsWithWindows()); break;
            case Command::Exit: quit_ = true; break;
        }
        savePositions();
        saveSettings(settings_);
        wake_ = true;
    }

    LRESULT handle(UINT msg, WPARAM w, LPARAM l) {
        if (msg == Tray::taskbarCreated()) {
            tray_.add(window_, instance_);
            return 0;
        }
        POINT cursor{};
        GetCursorPos(&cursor);
        switch (msg) {
            case Tray::kMessage:
                if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_CONTEXTMENU || LOWORD(l) == WM_LBUTTONUP)
                    openMenu(cursor);
                return 0;
            case kCallCat:
                hidden_ = false;
                sim_.callCat(toLogical(cursor, scale_));
                wake_ = true;
                return 0;
            case WM_HOTKEY:
                if (w == kKeyLaser) run(Command::ToggleLaser, cursor);
                if (w == kKeyClickThrough) run(Command::ToggleClickThrough, cursor);
                if (w == kKeyHide) run(Command::ToggleHide, cursor);
                return 0;
            case WM_DISPLAYCHANGE:
            case WM_DPICHANGED:
            case WM_SETTINGCHANGE:
                applySize();
                nextLook_ = nextIcons_ = 0;
                wake_ = true;
                break;
            case WM_WTSSESSION_CHANGE:
                if (w == WTS_SESSION_LOCK) locked_ = true;
                if (w == WTS_SESSION_UNLOCK) locked_ = false;
                wake_ = true;
                return 0;
            case WM_POWERBROADCAST:
                if (w == PBT_POWERSETTINGCHANGE) {
                    auto* s = reinterpret_cast<POWERBROADCAST_SETTING*>(l);
                    if (IsEqualGUID(s->PowerSetting, GUID_CONSOLE_DISPLAY_STATE)) displayOff_ = s->Data[0] == 0;
                }
                return TRUE;
            case WM_ENDSESSION:
                if (w) {
                    savePositions();
                    saveSettings(settings_);
                }
                return 0;
        }
        return DefWindowProcW(window_, msg, w, l);
    }

    static LRESULT CALLBACK windowProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_NCCREATE)
            SetWindowLongPtrW(h, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
        auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (!app || !app->window_) return DefWindowProcW(h, msg, w, l);
        return app->handle(msg, w, l);
    }

    HINSTANCE instance_ = nullptr;
    HWND window_ = nullptr;
    HPOWERNOTIFY powerNotify_ = nullptr;
    Settings settings_;
    Sim sim_;
    Stage stage_;
    Desktop desktop_;
    Audio audio_;
    Tray tray_;
    std::vector<RECT> icons_;
    float scale_ = 1;
    bool quit_ = false, wake_ = true;
    bool hidden_ = false, fullscreen_ = false, locked_ = false, displayOff_ = false;
    bool stageHidden_ = false, clickThrough_ = false;
    bool laserKeyOk_ = false, clickThroughKeyOk_ = false, hideKeyOk_ = false;
    double next_ = 0, nextLook_ = 0, nextIcons_ = 0, fullscreenEnded_ = 0;
    CatState loggedState_ = CatState::Count;
};

}  // namespace
}  // namespace dc

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    double exitAfter = 0;
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        for (int i = 1; i + 1 < argc; ++i) {
            if (!wcscmp(argv[i], L"--log")) dc::enableLog(argv[i + 1]);
            if (!wcscmp(argv[i], L"--exit-after")) exitAfter = _wtof(argv[i + 1]);
        }
        LocalFree(argv);
    }

    HANDLE mutex = CreateMutexW(nullptr, TRUE, dc::kMutex);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(dc::kClass, nullptr)) PostMessageW(other, dc::kCallCat, 0, 0);
        return 0;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;

    int code = 1;
    {
        dc::App app;
        if (app.init(instance)) {
            code = app.run(exitAfter);
            app.shutdown();
        }
    }
    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return code;
}
