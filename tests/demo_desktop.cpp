// Prints what the desktop reader sees, then checks it against two windows of its own that are
// shown by a second copy of this program. Ends by itself.
#include <objbase.h>

#include <cstdio>
#include <cwchar>

#include "../src/platform/desktop.h"

using namespace dc;

namespace {

constexpr wchar_t kPlain[] = L"DesktopCatDemoPlain";
constexpr wchar_t kFull[] = L"DesktopCatDemoFull";

void pump(DWORD ms) {
    const ULONGLONG end = GetTickCount64() + ms;
    for (ULONGLONG now = GetTickCount64(); now < end; now = GetTickCount64()) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, static_cast<DWORD>(end - now), QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
}

int showWindow(bool full) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = full ? kFull : kPlain;
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(DKGRAY_BRUSH));
    RegisterClassW(&wc);
    MONITORINFO mi{sizeof mi, {}, {}, 0};
    GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi);
    RECT r{mi.rcWork.left + 80, mi.rcWork.top + 80, mi.rcWork.left + 380, mi.rcWork.top + 280};
    if (full) r = mi.rcMonitor;
    HWND w = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"demo", WS_POPUP, r.left, r.top, r.right - r.left,
                             r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(w, full ? SW_SHOW : SW_SHOWNOACTIVATE);
    if (full) SetForegroundWindow(w);
    pump(full ? 1500 : 3000);
    DestroyWindow(w);
    return 0;
}

HANDLE startCopy(const wchar_t* argument) {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring command = L"\"" + std::wstring(exe) + L"\" " + argument;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return nullptr;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

HWND waitForWindow(const wchar_t* cls) {
    for (int i = 0; i < 100; ++i, Sleep(10))
        if (HWND w = FindWindowW(cls, nullptr); w && IsWindowVisible(w)) {
            Sleep(100);
            return w;
        }
    return nullptr;
}

bool includes(const std::vector<RECT>& list, const RECT& r) {
    for (const RECT& c : list)
        if (EqualRect(&c, &r)) return true;
    return false;
}

void print(const RECT& r) { std::printf("    %ld,%ld  %ldx%ld\n", r.left, r.top, r.right - r.left, r.bottom - r.top); }

template <class F>
double averageMs(int times, F f) {
    LARGE_INTEGER freq, a, b;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < times; ++i) f();
    QueryPerformanceCounter(&b);
    return 1000.0 * (b.QuadPart - a.QuadPart) / freq.QuadPart / times;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc > 1) return showWindow(!wcscmp(argv[1], L"--full"));
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    int failures = 0;
    {
        Desktop desktop;
        const auto areas = desktop.workAreas();
        std::printf("work areas: %zu\n", areas.size());
        for (const RECT& r : areas) print(r);
        const auto covered = desktop.coveredAreas();
        std::printf("covered areas: %zu\n", covered.size());
        for (const RECT& r : covered) print(r);
        const auto icons = desktop.iconAreas();
        std::printf("icons: %zu\n", icons.size());
        for (size_t i = 0; i < icons.size() && i < 8; ++i) print(icons[i]);
        std::printf("fullscreen: %d\nscale: %.2f\nidle: %.1f s\n", desktop.fullscreenApp(), Desktop::primaryScale(),
                    Desktop::secondsSinceInput());

        std::printf("average ms: workAreas %.3f, coveredAreas %.3f, iconAreas %.1f, fullscreenApp %.3f, "
                    "primaryScale %.4f, secondsSinceInput %.4f\n",
                    averageMs(100, [&] { desktop.workAreas(); }), averageMs(100, [&] { desktop.coveredAreas(); }),
                    averageMs(5, [&] { desktop.iconAreas(); }), averageMs(100, [&] { desktop.fullscreenApp(); }),
                    averageMs(100, [] { Desktop::primaryScale(); }),
                    averageMs(100, [] { Desktop::secondsSinceInput(); }));

        auto check = [&](const char* what, bool ok) {
            std::printf("%s: %s\n", what, ok ? "ok" : "FAILED");
            if (!ok) ++failures;
        };

        if (HANDLE child = startCopy(L"--window")) {
            const HWND w = waitForWindow(kPlain);
            RECT r{};
            if (w) GetWindowRect(w, &r);
            check("window of another process found", w && includes(desktop.coveredAreas(), r));
            WaitForSingleObject(child, 6000);
            CloseHandle(child);
            check("window gone after it closed", w && !includes(desktop.coveredAreas(), r));
        }

        if (HANDLE child = startCopy(L"--full")) {
            const HWND w = waitForWindow(kFull);
            if (w && GetForegroundWindow() == w)
                check("fullscreen window detected", desktop.fullscreenApp());
            else
                std::printf("fullscreen window detected: SKIPPED (could not take the foreground)\n");
            WaitForSingleObject(child, 5000);
            CloseHandle(child);
        }
    }
    CoUninitialize();
    return failures ? 1 : 0;
}
