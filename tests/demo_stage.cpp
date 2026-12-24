// Unattended check of Stage on the real desktop. Shows a few small sprites near the bottom left
// corner for a few seconds, presses Win+D twice, writes stage.png next to the exe and exits.
#include "../src/platform/stage.h"

#include <dwmapi.h>
#include <objbase.h>
#include <wincodec.h>

#include <cstdio>
#include <functional>

#pragma comment(lib, "dwmapi.lib")

namespace dc {
struct StageProbe {
    static void compose(Stage& stage, const std::vector<DrawItem>& items, uint32_t* canvas, int w, int h);
    static HWND window(Stage& stage, Slot slot);
    static bool lifted(Stage& stage);
    static int orderCount(Stage& stage);
    static void lift(Stage& stage, bool on);
};
}  // namespace dc

using namespace dc;

namespace {

int g_failed = 0, g_skipped = 0;

void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_failed;
}
void skip(const char* what) {
    std::printf("SKIPPED  %s\n", what);
    ++g_skipped;
}

struct Events : StageListener {
    std::string log;
    ObjectId downOn = ObjectId::None;
    void onPointerDown(ObjectId id, POINT) override { downOn = id; log += "down "; }
    void onPointerMove(POINT) override { log += "move "; }
    void onPointerUp(POINT) override { log += "up "; }
    void onPointerCancel() override { log += "cancel "; }
    void onPointerHover(ObjectId, POINT) override { log += "hover "; }
    void onContextMenu(POINT) override { log += "menu "; }
};

void pump(DWORD ms) {
    const ULONGLONG end = GetTickCount64() + ms;
    do {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        if (ms) Sleep(5);
    } while (GetTickCount64() < end);
}

std::wstring exeDir() {
    wchar_t exe[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring path = exe;
    return path.substr(0, path.find_last_of(L'\\') + 1);
}

bool savePng(const std::wstring& path, const uint32_t* px, UINT w, UINT h) {
    IWICImagingFactory* wic = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    const bool ok =
        SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
        SUCCEEDED(wic->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
        SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
        SUCCEEDED(frame->SetSize(w, h)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
        SUCCEEDED(frame->WritePixels(h, w * 4, w * h * 4, reinterpret_cast<BYTE*>(const_cast<uint32_t*>(px)))) &&
        SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    if (frame) frame->Release();
    if (encoder) encoder->Release();
    if (stream) stream->Release();
    if (wic) wic->Release();
    return ok;
}

// Test strips for pictures that are neither on disk nor embedded; removed again on exit, so
// that they never hide the real ones.
struct TempSprites {
    std::vector<std::wstring> files;

    std::wstring pathOf(AnimId id) const {
        const std::string name = animDef(id).file;
        return exeDir() + L"assets\\sprites\\" + std::wstring(name.begin(), name.end()) + L".png";
    }
    bool write(AnimId id, UINT w, UINT h, const uint32_t* px) {
        CreateDirectoryW((exeDir() + L"assets").c_str(), nullptr);
        CreateDirectoryW((exeDir() + L"assets\\sprites").c_str(), nullptr);
        files.push_back(pathOf(id));
        return savePng(files.back(), px, w, h);
    }
    // An off-centre blob, so that mirroring is visible.
    void provide(AnimId id, uint32_t colour) {
        const AnimDef& def = animDef(id);
        if (!loadAsset(AssetKind::Sprite, def.file).empty()) return;
        const int c = def.cell, w = c * def.frames;
        std::vector<uint32_t> px(static_cast<size_t>(w) * c, 0);
        for (int f = 0; f < def.frames; ++f)
            for (int y = c / 4; y < def.anchorY; ++y)
                for (int x = c / 4; x < c * 3 / 4; ++x) px[static_cast<size_t>(y) * w + f * c + x] = colour;
        for (int f = 0; f < def.frames; ++f)
            for (int y = c / 8; y < c / 4; ++y)
                for (int x = c / 2; x < c * 3 / 4 + f % 2; ++x)
                    px[static_cast<size_t>(y) * w + f * c + x] = 0xFF202020;
        write(id, static_cast<UINT>(w), static_cast<UINT>(c), px.data());
        std::printf("note  test strip for %s\n", def.file);
    }
    ~TempSprites() {
        for (const auto& f : files) DeleteFileW(f.c_str());
        RemoveDirectoryW((exeDir() + L"assets\\sprites").c_str());
        RemoveDirectoryW((exeDir() + L"assets").c_str());
    }
};

std::wstring className(HWND h) {
    wchar_t cls[64] = L"";
    if (h) GetClassNameW(h, cls, 64);
    return cls;
}
bool isDesktop(HWND h) { return className(h) == L"Progman" || className(h) == L"WorkerW"; }

HWND iconHost() {
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (progman && FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr)) return progman;
    for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"WorkerW", nullptr)) != nullptr;)
        if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr)) return w;
    return progman;
}

std::vector<HWND> zOrder() {  // top first
    std::vector<HWND> all;
    for (HWND w = GetTopWindow(nullptr); w && all.size() < 5000; w = GetWindow(w, GW_HWNDNEXT)) all.push_back(w);
    return all;
}

bool showsSomething(HWND h) {
    if (!IsWindowVisible(h) || IsIconic(h) || isDesktop(h)) return false;
    RECT r{};
    DWORD cloaked = 0;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
    return GetWindowRect(h, &r) && r.right > r.left && r.bottom > r.top && !cloaked;
}

// Our visible windows sit in the given order (back to front), directly above the icon host,
// with every other visible window above them.
bool layered(Stage& stage, const std::vector<DrawItem>& items) {
    const auto all = zOrder();
    const HWND host = iconHost();
    size_t next = items.size();
    bool started = false;
    for (HWND w : all) {
        if (w == host) return next == 0;
        if (next && w == StageProbe::window(stage, items[next - 1].slot)) {
            --next;
            started = true;
        } else if (stage.ownsWindow(w) ? IsWindowVisible(w) != FALSE : started && showsSomething(w)) {
            return false;
        }
    }
    return false;
}

// A screen point of the item with the wanted coverage (opaque or fully transparent).
bool findPixel(Stage& stage, const DrawItem& item, bool opaque, POINT& out) {
    RECT r{};
    GetWindowRect(StageProbe::window(stage, item.slot), &r);
    const int w = r.right - r.left, h = r.bottom - r.top;
    std::vector<uint32_t> canvas(static_cast<size_t>(w) * h, 0);
    DrawItem local = item;
    const float ms = GetDpiForSystem() / 96.0f;
    local.at = {item.at.x - r.left / ms, item.at.y - r.top / ms};
    StageProbe::compose(stage, {local}, canvas.data(), w, h);
    // From the middle outwards for opaque, from the corner for transparent.
    for (int i = 0; i < w * h; ++i) {
        const int k = opaque ? (w * h / 2 + w / 2 + (i % 2 ? -(i / 2) : i / 2) + w * h) % (w * h) : i;
        const uint32_t a = canvas[k] >> 24;
        if (opaque ? a == 255 : a == 0) {
            out = {r.left + k % w, r.top + k / w};
            return true;
        }
    }
    return false;
}

double cpuSeconds() {
    FILETIME a, b, kernel, user;
    GetProcessTimes(GetCurrentProcess(), &a, &b, &kernel, &user);
    auto s = [](FILETIME t) { return ((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime) * 1e-7; };
    return s(kernel) + s(user);
}
double now() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) / static_cast<double>(f.QuadPart);
}

bool winD() {
    INPUT in[4]{};
    const WORD keys[4] = {VK_LWIN, 'D', 'D', VK_LWIN};
    for (int i = 0; i < 4; ++i) {
        in[i].type = INPUT_KEYBOARD;
        in[i].ki.wVk = keys[i];
        in[i].ki.dwFlags = (i >= 2 ? KEYEVENTF_KEYUP : 0) | (keys[i] == VK_LWIN ? KEYEVENTF_EXTENDEDKEY : 0);
    }
    return SendInput(4, in, sizeof(INPUT)) == 4;
}

std::vector<DrawItem> scene(float x, float y) {
    auto shadow = [](Slot s, float px, float py, float w) {
        DrawItem d{s};
        d.at = {px, py};
        d.shadowWidth = w;
        return d;
    };
    auto sprite = [](Slot s, AnimId a, float px, float py, ObjectId id) {
        DrawItem d{s};
        d.anim = a;
        d.at = {px, py};
        d.clickTarget = id;
        return d;
    };
    return {shadow(Slot::ShadowPot, x + 190, y, 90), shadow(Slot::ShadowBall, x + 290, y, 28),
            shadow(Slot::ShadowCat, x + 70, y, 70),
            sprite(Slot::Pot, AnimId::PotIdle, x + 190, y, ObjectId::Pot),
            sprite(Slot::Ball, AnimId::BallRoll, x + 290, y, ObjectId::Ball),
            sprite(Slot::Cat, AnimId::CatSit, x + 70, y, ObjectId::Cat)};
}

void saveScene(Stage& stage) {
    const int w = 720, h = 360;
    const float ms = GetDpiForSystem() / 96.0f;
    std::vector<uint32_t> canvas(static_cast<size_t>(w) * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) canvas[static_cast<size_t>(y) * w + x] = (x / 16 + y / 16) % 2 ? 0xFFB0B0B0 : 0xFFD8D8D8;
    auto items = scene(20 / ms, 200 / ms);
    DrawItem flipped = items[5];  // the cat again, mirrored and large, held above its shadow
    flipped.flip = true;
    flipped.scale = 2;
    flipped.at = {470 / ms, 300 / ms};
    DrawItem shadow = items[2];
    shadow.at = {470 / ms, 320 / ms};
    shadow.shadowWidth = 150;
    shadow.alpha = 0.7f;
    DrawItem smoke{Slot::Smoke};
    smoke.anim = AnimId::Smoke;
    smoke.frame = 3;
    smoke.at = {620 / ms, 140 / ms};
    items.insert(items.end(), {shadow, flipped, smoke});
    StageProbe::compose(stage, items, canvas.data(), w, h);
    check(savePng(exeDir() + L"stage.png", canvas.data(), w, h), "composed scene written to stage.png");
}

}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 2;
    enableLog(exeDir() + L"demo_stage.log");
    TempSprites temp;
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    Events events;

    const AnimId probeBad = AnimId::EmoteQuestion;
    if (GetFileAttributesW(temp.pathOf(probeBad).c_str()) == INVALID_FILE_ATTRIBUTES) {
        const uint32_t pixel[4] = {};
        temp.write(probeBad, 2, 2, pixel);
        Stage bad;
        check(!bad.init(instance, events), "a sprite of the wrong size makes init fail");
        DeleteFileW(temp.pathOf(probeBad).c_str());
    }
    temp.provide(AnimId::CatSit, 0xFFE08020);
    temp.provide(AnimId::BallRoll, 0xFF2060E0);
    temp.provide(AnimId::PotIdle, 0xFF30A050);
    temp.provide(AnimId::Smoke, 0xFF6080C0);

    const HWND focusBefore = GetForegroundWindow();
    {
        Stage stage;
        check(stage.init(instance, events), "init");
        const float ms = GetDpiForSystem() / 96.0f;
        stage.setScale(ms, 1);
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const float x = work.left / ms + 20, y = work.bottom / ms - 12;
        auto items = scene(x, y);
        auto win = [&](Slot s) { return StageProbe::window(stage, s); };
        const size_t cat = 5;

        stage.present(items);
        pump(200);
        bool visible = true;
        for (const auto& d : items) visible &= IsWindowVisible(win(d.slot)) != FALSE;
        check(visible, "presented slots are visible");
        check(!IsWindowVisible(win(Slot::Smoke)) && !IsWindowVisible(win(Slot::Sparkle)) &&
                  !IsWindowVisible(win(Slot::Emote)) && !IsWindowVisible(win(Slot::Laser)),
              "slots without an item are hidden");
        check(layered(stage, items), "windows are above the icon host, below all app windows, in present order");

        std::swap(items[3], items[5]);
        stage.present(items);
        check(layered(stage, items), "a changed present order is applied");
        std::swap(items[3], items[5]);
        stage.present(items);

        const int orders = StageProbe::orderCount(stage);
        stage.present(items);
        stage.maintainLayer();
        stage.maintainLayer();
        check(StageProbe::orderCount(stage) == orders && !StageProbe::lifted(stage),
              "no restacking while everything is in order");

        SetWindowPos(win(Slot::Cat), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        check(layered(stage, items), "a window cannot be raised from outside");
        check(SendMessageW(win(Slot::Cat), WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE, "clicks do not activate");

        HWND other = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, work.left,
                                     work.bottom - 8, 8, 8, nullptr, nullptr, instance, nullptr);
        ShowWindow(other, SW_SHOWNOACTIVATE);
        SetWindowPos(other, win(items[0].slot), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);  // under our lowest
        const bool wasBroken = !layered(stage, items);
        stage.maintainLayer();
        check(wasBroken && layered(stage, items), "maintainLayer repairs a window that got underneath");
        DestroyWindow(other);

        auto through = [&](Slot s) { return (GetWindowLongPtrW(win(s), GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0; };
        check(through(Slot::ShadowCat) && !through(Slot::Cat) && !through(Slot::Ball), "shadows are click-through");
        stage.setClickThrough(true);
        stage.present(items);
        const bool all = through(Slot::Cat) && through(Slot::Ball) && through(Slot::Pot);
        stage.setClickThrough(false);
        check(all && !through(Slot::Cat), "click-through mode on and off");

        // Flip keeps the anchor.
        {
            const DrawItem& d = items[cat];
            const AnimDef& def = animDef(d.anim);
            const float s = std::max(1L, lround(2 * ms)) / 2.0f;
            const int anchorX = lround(def.anchorX * s), anchorY = lround(def.anchorY * s), size = lround(def.cell * s);
            const long ax = lround(d.at.x * ms), ay = lround(d.at.y * ms);
            RECT a{}, b{};
            GetWindowRect(win(Slot::Cat), &a);
            auto flipped = items;
            flipped[cat].flip = true;
            stage.present(flipped);
            GetWindowRect(win(Slot::Cat), &b);
            check(a.left + anchorX == ax && a.top + anchorY == ay &&
                      b.left + size - anchorX == ax && b.top == a.top,
                  "window position puts the anchor on the object, flipped or not");
            std::vector<uint32_t> one(static_cast<size_t>(size) * size, 0), two = one;
            DrawItem local = d;
            local.at = {anchorX / ms, anchorY / ms};
            StageProbe::compose(stage, {local}, one.data(), size, size);
            local.flip = true;
            StageProbe::compose(stage, {local}, two.data(), size, size);
            bool mirrored = one != two;
            for (int row = 0; row < size; ++row)
                for (int dx = -anchorX; dx < size - anchorX; ++dx) {
                    const int l = anchorX + dx, r = anchorX - 1 - dx;
                    if (r >= 0 && r < size) mirrored &= one[row * size + l] == two[row * size + r];
                }
            check(mirrored, "flipped picture is mirrored around the anchor");
            stage.present(items);
        }

        // Hit testing by per-pixel alpha, temporarily on top in case apps cover the desktop.
        {
            StageProbe::lift(stage, true);
            pump(150);
            POINT solid{}, clear{};
            const bool found = findPixel(stage, items[cat], true, solid) && findPixel(stage, items[cat], false, clear);
            check(found && WindowFromPoint(solid) == win(Slot::Cat), "an opaque pixel takes the mouse");
            check(found && WindowFromPoint(clear) != win(Slot::Cat), "a transparent pixel lets it through");
            StageProbe::lift(stage, false);
            check(layered(stage, items), "back to the desktop layer after lifting");
        }

        // Mouse logic with synthetic messages.
        {
            const HWND h = win(Slot::Cat);
            auto send = [&](UINT m) { SendMessageW(h, m, 0, 0); };
            events.log.clear();
            send(WM_LBUTTONDOWN);
            const bool captured = GetCapture() == h && events.downOn == ObjectId::Cat;
            send(WM_MOUSEMOVE);
            auto moved = items;
            moved[cat].frame = 1;
            moved[cat].at.x += 30;
            stage.present(moved);
            const bool kept = GetCapture() == h;
            send(WM_LBUTTONUP);
            check(captured && kept && GetCapture() != h && events.log == "down move up ",
                  "down, move, up with capture kept across picture updates");
            stage.present(items);
            events.log.clear();
            send(WM_LBUTTONDOWN);
            ReleaseCapture();
            send(WM_LBUTTONUP);
            check(events.log == "down cancel ", "lost capture cancels once");
            events.log.clear();
            send(WM_LBUTTONDOWN);
            stage.present({items[0]});
            send(WM_LBUTTONUP);
            check(events.log == "down cancel " && GetCapture() != h, "hiding the held window cancels");
            stage.present(items);
            events.log.clear();
            send(WM_MOUSEMOVE);
            send(WM_RBUTTONUP);
            check(events.log == "hover menu ", "hover and context menu");
            check(stage.ownsWindow(h) && !stage.ownsWindow(GetDesktopWindow()), "ownsWindow");
        }

        // GDI objects over many presents with changing sizes and visibility.
        {
            auto churn = [&](int n) {
                for (int i = 0; i < n; ++i) {
                    auto v = items;
                    v[cat].frame = i % 6;
                    v[cat].flip = (i / 7) % 2 != 0;
                    v[cat].scale = 1 + 0.5f * ((i / 50) % 3);
                    v[2].shadowWidth = 40.0f + i % 60;
                    v[2].alpha = 0.5f + (i % 5) * 0.1f;
                    v[4].at.x += i % 20;
                    if ((i / 100) % 2) v.erase(v.begin() + 4);
                    stage.present(v);
                    if (i % 50 == 0) pump(0);
                }
            };
            churn(300);
            const DWORD before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
            churn(2000);
            const DWORD after = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
            std::printf("note  GDI objects %lu -> %lu\n", before, after);
            check(after <= before, "GDI object count stable over 2000 presents");
        }

        // CPU: cat, ball, pot and their shadows at 60 fps.
        {
            stage.present(items);
            HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                                  TIMER_ALL_ACCESS);
            const double cpu0 = cpuSeconds(), t0 = now();
            double inPresent = 0;
            int frames = 0;
            for (; frames < 300; ++frames) {
                auto v = items;
                const float dx = static_cast<float>(frames % 60), hop = static_cast<float>(std::abs(frames % 40 - 20));
                for (size_t i : {2u, 5u}) v[i].at.x += dx;
                for (size_t i : {1u, 4u}) v[i].at.x += dx * 1.5f;
                v[4].at.y -= hop;
                v[1].shadowWidth -= hop / 2;
                v[cat].frame = (frames / 10) % 6;
                v[4].frame = (frames / 5) % 4;
                const double a = now();
                stage.present(v);
                inPresent += now() - a;
                LARGE_INTEGER due;
                due.QuadPart = -static_cast<LONGLONG>(std::max(0.0, t0 + (frames + 1) / 60.0 - now()) * 1e7);
                SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
                WaitForSingleObject(timer, 100);
                pump(0);
            }
            const double wall = now() - t0, cpu = cpuSeconds() - cpu0;
            CloseHandle(timer);
            std::printf("note  %d presents in %.2f s: CPU %.2f%% of one core, %.3f ms per present\n", frames, wall,
                        100 * cpu / wall, 1000 * inPresent / frames);
            check(100 * cpu / wall < 5, "CPU during play below 5% of one core");
        }

        stage.hideAll();
        bool hidden = true;
        for (const auto& d : items) hidden &= !IsWindowVisible(win(d.slot));
        check(hidden, "hideAll hides everything");
        stage.present(items);
        pump(100);
        check(IsWindowVisible(win(Slot::Cat)) && layered(stage, items), "present after hideAll shows again");
        check(GetForegroundWindow() == focusBefore, "focus did not change");

        // Show Desktop, pressed once and then undone.
        {
            const HWND fg = GetForegroundWindow();
            if (!winD()) {
                skip("Show Desktop: SendInput was blocked");
            } else {
                struct Restore {
                    bool armed = true;
                    void now() { if (armed) winD(); armed = false; }
                    ~Restore() { now(); }
                } restore;
                auto wait = [&](DWORD total) {
                    for (DWORD t = 0; t < total; t += 100) {
                        pump(100);
                        stage.maintainLayer();
                    }
                };
                pump(1200);
                const HWND shown = GetForegroundWindow();
                std::printf("note  after Win+D: foreground %ls, layer %s before maintainLayer\n",
                            className(shown).c_str(), layered(stage, items) ? "intact" : "changed");
                wait(1500);
                if (!isDesktop(GetForegroundWindow()) && GetForegroundWindow() == fg && !isDesktop(fg)) {
                    skip("Show Desktop: Win+D had no effect");
                } else {
                    std::printf("note  lifted: %s\n", StageProbe::lifted(stage) ? "yes" : "no");
                    bool seen = true;
                    for (size_t i : {3u, 4u, 5u}) {
                        POINT p{};
                        seen &= findPixel(stage, items[i], true, p) && WindowFromPoint(p) == win(items[i].slot);
                    }
                    check(seen, "Show Desktop: cat, ball and pot are visible over the desktop");
                    check(IsWindowVisible(win(Slot::Cat)) && !IsIconic(win(Slot::Cat)), "Show Desktop: not minimised");
                }
                restore.now();
                wait(2000);
                check(!StageProbe::lifted(stage) && layered(stage, items),
                      "after restoring, back below the app windows");
                std::printf("note  foreground %s\n", GetForegroundWindow() == fg ? "restored" : "differs from before");
            }
        }

        saveScene(stage);
        stage.hideAll();
    }
    CoUninitialize();
    std::printf("\n%s: %d failed, %d skipped\n", g_failed ? "FAIL" : "PASS", g_failed, g_skipped);
    return g_failed ? 1 : 0;
}
