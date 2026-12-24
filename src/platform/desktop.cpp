#include "desktop.h"

#include <ole2.h>  // left out by WIN32_LEAN_AND_MEAN, needed by the shell headers
#include <dwmapi.h>
#include <exdisp.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <shlobj.h>
#include <shlguid.h>
#include <wrl/client.h>

#include <algorithm>
#include <cwchar>
#include <iterator>

#pragma comment(lib, "shcore.lib")

namespace dc {
namespace {

using Microsoft::WRL::ComPtr;

bool hasClass(HWND w, std::initializer_list<const wchar_t*> names) {
    wchar_t cls[64] = {};
    GetClassNameW(w, cls, static_cast<int>(std::size(cls)));
    return std::any_of(names.begin(), names.end(), [&](const wchar_t* n) { return wcscmp(cls, n) == 0; });
}

bool ownWindow(HWND w) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

bool cloaked(HWND w) {
    DWORD value = 0;
    return SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &value, sizeof value)) && value != 0;
}

// The visible frame, without the invisible resize borders and the shadow.
RECT frameOf(HWND w) {
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(w, &r);
    return r;
}

bool contains(const RECT& outer, const RECT& inner) {
    return outer.left <= inner.left && outer.top <= inner.top && outer.right >= inner.right &&
           outer.bottom >= inner.bottom;
}

MONITORINFO monitorInfo(HMONITOR m) {
    MONITORINFO mi{sizeof mi, {}, {}, 0};
    GetMonitorInfoW(m, &mi);
    return mi;
}

// The window that holds the desktop icons: Progman, or one of the WorkerW windows.
bool isIconHost(HWND w) {
    return hasClass(w, {L"Progman", L"WorkerW"}) && FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr);
}

bool hidesDesktop(HWND w, RECT& frame) {
    if (!IsWindowVisible(w) || IsIconic(w)) return false;
    const LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
    if (ex & WS_EX_TRANSPARENT) return false;
    const bool passive = (ex & WS_EX_NOACTIVATE) != 0, tool = (ex & WS_EX_TOOLWINDOW) != 0;
    if (passive && tool) return false;
    if (ownWindow(w)) return false;
    if (hasClass(w, {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd",
                     L"Internet Explorer_Hidden", L"EdgeUiInputTopWndClass"}))
        return false;
    if (cloaked(w)) return false;
    frame = frameOf(w);
    if (IsRectEmpty(&frame)) return false;
    if (ex & WS_EX_LAYERED) {
        BYTE alpha = 255;
        DWORD flags = 0;
        if (GetLayeredWindowAttributes(w, nullptr, &alpha, &flags)) {
            if ((flags & LWA_ALPHA) && alpha < 32) return false;
        }
        // A whole-monitor layered helper window is an overlay (GPU, game, screen tools).
        if ((passive || tool) && contains(frame, monitorInfo(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST)).rcMonitor))
            return false;
    }
    return true;
}

// Reads the positions of the desktop icons from the shell's folder view. Names are never asked for.
bool readIcons(std::vector<RECT>& out) {
    const HWND shell = GetShellWindow();
    if (!shell || IsHungAppWindow(shell)) return false;

    ComPtr<IShellWindows> windows;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&windows))))
        return false;
    VARIANT location{}, root{};
    location.vt = VT_I4;
    location.lVal = CSIDL_DESKTOP;
    long handle = 0;
    ComPtr<IDispatch> dispatch;
    if (windows->FindWindowSW(&location, &root, SWC_DESKTOP, &handle, SWFO_NEEDDISPATCH, &dispatch) != S_OK)
        return false;
    ComPtr<IServiceProvider> services;
    ComPtr<IShellBrowser> browser;
    ComPtr<IShellView> shellView;
    ComPtr<IFolderView2> view;
    if (FAILED(dispatch.As(&services)) ||
        FAILED(services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser))) ||
        FAILED(browser->QueryActiveShellView(&shellView)) || FAILED(shellView.As(&view)))
        return false;

    DWORD folderFlags = 0;
    if (FAILED(view->GetCurrentFolderFlags(&folderFlags)) || (folderFlags & FWF_NOICONS)) return false;
    HWND viewWindow = nullptr;
    if (FAILED(shellView->GetWindow(&viewWindow))) return false;
    const HWND list = FindWindowExW(viewWindow, nullptr, L"SysListView32", nullptr);
    POINT origin{};
    if (!list || !ClientToScreen(list, &origin)) return false;

    int count = 0, iconSize = 0;
    POINT spacing{};
    FOLDERVIEWMODE mode{};
    if (FAILED(view->ItemCount(SVGIO_ALLVIEW, &count)) || FAILED(view->GetSpacing(&spacing)) ||
        FAILED(view->GetViewModeAndIconSize(&mode, &iconSize)) || spacing.x <= 0 || spacing.y <= 0)
        return false;

    const ULONGLONG deadline = GetTickCount64() + 500;
    const int inset = std::max(0L, (spacing.x - iconSize) / 2);  // the position is that of the picture
    for (int i = 0; i < std::min(count, 2000); ++i) {
        PITEMID_CHILD item = nullptr;
        if (FAILED(view->Item(i, &item))) return false;
        POINT p{};
        const HRESULT hr = view->GetItemPosition(item, &p);
        CoTaskMemFree(item);
        if (FAILED(hr) || GetTickCount64() > deadline) return false;
        const LONG x = origin.x + p.x - inset, y = origin.y + p.y;
        out.push_back({x, y, x + spacing.x, y + spacing.y});
    }
    return true;
}

}  // namespace

Desktop::Desktop() = default;
Desktop::~Desktop() = default;

std::vector<RECT> Desktop::workAreas() const {
    std::vector<RECT> areas;
    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR m, HDC, LPRECT, LPARAM data) -> BOOL {
            auto& out = *reinterpret_cast<std::vector<RECT>*>(data);
            const MONITORINFO mi = monitorInfo(m);
            out.insert((mi.dwFlags & MONITORINFOF_PRIMARY) ? out.begin() : out.end(), mi.rcWork);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&areas));
    return areas;
}

std::vector<RECT> Desktop::coveredAreas() const {
    std::vector<RECT> covered;
    // Top to bottom. Whatever lies below the icons (all windows during Show Desktop) hides nothing.
    EnumWindows(
        [](HWND w, LPARAM data) -> BOOL {
            if (IsWindowVisible(w) && isIconHost(w)) return FALSE;
            RECT r{};
            if (hidesDesktop(w, r)) reinterpret_cast<std::vector<RECT>*>(data)->push_back(r);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&covered));
    return covered;
}

std::vector<RECT> Desktop::iconAreas() {
    std::vector<RECT> icons;
    if (!readIcons(icons)) icons.clear();
    return icons;
}

bool Desktop::fullscreenApp() const {
    QUERY_USER_NOTIFICATION_STATE state{};
    if (SUCCEEDED(SHQueryUserNotificationState(&state)) &&
        (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE))
        return true;

    const HWND w = GetForegroundWindow();
    if (!w || w == GetShellWindow() || w == GetDesktopWindow() || !IsWindowVisible(w) || IsIconic(w) ||
        ownWindow(w) || cloaked(w) ||
        hasClass(w, {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}))
        return false;
    // A maximised ordinary window also fills a monitor that has no visible taskbar.
    const LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
    if (IsZoomed(w) && ((style & WS_CAPTION) == WS_CAPTION || (style & WS_THICKFRAME))) return false;
    return contains(frameOf(w), monitorInfo(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST)).rcMonitor);
}

float Desktop::primaryScale() {
    UINT x = 0, y = 0;
    const HMONITOR primary = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (FAILED(GetDpiForMonitor(primary, MDT_EFFECTIVE_DPI, &x, &y)) || !x) x = GetDpiForSystem();
    return x / 96.0f;
}

float Desktop::secondsSinceInput() {
    LASTINPUTINFO info{sizeof info, 0};
    if (!GetLastInputInfo(&info)) return 0;
    // Unsigned subtraction stays right when the tick count wraps.
    return static_cast<DWORD>(GetTickCount() - info.dwTime) / 1000.0f;
}

}  // namespace dc
