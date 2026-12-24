#include "stage.h"

#include <dwmapi.h>
#include <objbase.h>
#include <wincodec.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>

#pragma comment(lib, "dwmapi.lib")

namespace dc {
namespace {

constexpr wchar_t kClass[] = L"DesktopCatStage";
constexpr int kSlots = static_cast<int>(Slot::Count);
constexpr int kAnimCount = static_cast<int>(AnimId::Count);

// Premultiplied BGRA pixels.
struct Image {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
};

template <class T>
struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
};

Image placeholder(const AnimDef& def) {
    Image img{def.cell * def.frames, def.cell, {}};
    img.px.assign(static_cast<size_t>(img.w) * img.h, 0);
    const int in = def.cell / 8;
    for (int f = 0; f < def.frames; ++f)
        for (int y = in; y < def.cell - in; ++y)
            for (int x = in; x < def.cell - in; ++x) {
                const bool edge = x < in + 1 || y < in + 1 || x >= def.cell - in - 1 || y >= def.cell - in - 1;
                img.px[static_cast<size_t>(y) * img.w + f * def.cell + x] = edge ? 0xFFFF00FFu : 0x60600060u;
            }
    return img;
}

bool decode(IWICImagingFactory* wic, std::vector<unsigned char>& data, const AnimDef& def, Image& out) {
    Com<IWICStream> stream;
    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;
    Com<IWICFormatConverter> converter;
    UINT w = 0, h = 0;
    if (FAILED(wic->CreateStream(&stream.p)) ||
        FAILED(stream->InitializeFromMemory(data.data(), static_cast<DWORD>(data.size()))) ||
        FAILED(wic->CreateDecoderFromStream(stream.p, nullptr, WICDecodeMetadataCacheOnDemand, &decoder.p)) ||
        FAILED(decoder->GetFrame(0, &frame.p)) || FAILED(frame->GetSize(&w, &h))) {
        logLine(L"sprite %hs: not a readable image", def.file);
        return false;
    }
    const UINT wantW = static_cast<UINT>(def.cell * def.frames), wantH = static_cast<UINT>(def.cell);
    if (w != wantW || h != wantH) {
        logLine(L"sprite %hs: size is %ux%u, expected %ux%u (%d frames of %dx%d)", def.file, w, h, wantW,
                wantH, def.frames, def.cell, def.cell);
        return false;
    }
    out.w = static_cast<int>(w);
    out.h = static_cast<int>(h);
    out.px.resize(static_cast<size_t>(w) * h);
    if (FAILED(wic->CreateFormatConverter(&converter.p)) ||
        FAILED(converter->Initialize(frame.p, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(converter->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE*>(out.px.data())))) {
        logLine(L"sprite %hs: cannot decode pixels", def.file);
        return false;
    }
    return true;
}

// Soft black ellipse.
Image makeShadow(int w, int h) {
    Image img{w, h, {}};
    img.px.resize(static_cast<size_t>(w) * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float nx = (x + 0.5f) / w * 2 - 1, ny = (y + 0.5f) / h * 2 - 1;
            const float t = std::clamp((1 - std::sqrt(nx * nx + ny * ny)) / 0.45f, 0.0f, 1.0f);
            img.px[static_cast<size_t>(y) * w + x] = static_cast<uint32_t>(95 * t * t * (3 - 2 * t) + 0.5f) << 24;
        }
    return img;
}

// The mean of four source pixels, for sizes at which source pixels cannot all be equally large.
uint32_t mean(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t out = 0;
    for (int i = 0; i < 32; i += 8)
        out |= (((a >> i & 255) + (b >> i & 255) + (c >> i & 255) + (d >> i & 255) + 2) / 4) << i;
    return out;
}

// Draws a square or whole image, scaled to w x h, over dst. Whole-number scales stay crisp.
void blit(uint32_t* dst, int dstW, int dstH, int atX, int atY, int w, int h, const uint32_t* src,
          int srcStride, int srcW, int srcH, bool flip, unsigned alpha) {
    const int x0 = std::max(0, -atX), x1 = std::min(w, dstW - atX);
    const int y0 = std::max(0, -atY), y1 = std::min(h, dstH - atY);
    const bool smooth = w % srcW != 0 || h % srcH != 0;
    for (int y = y0; y < y1; ++y) {
        const uint32_t* in = src + static_cast<size_t>((2 * y + 1) * srcH / (2 * h)) * srcStride;
        const uint32_t* above = src + static_cast<size_t>((4 * y + 1) * srcH / (4 * h)) * srcStride;
        const uint32_t* below = src + static_cast<size_t>((4 * y + 3) * srcH / (4 * h)) * srcStride;
        uint32_t* out = dst + static_cast<size_t>(atY + y) * dstW + atX;
        for (int x = x0; x < x1; ++x) {
            int sx = (2 * x + 1) * srcW / (2 * w);
            if (flip) sx = srcW - 1 - sx;
            uint32_t s = in[sx];
            if (smooth) {
                int l = (4 * x + 1) * srcW / (4 * w), r = (4 * x + 3) * srcW / (4 * w);
                if (flip) l = srcW - 1 - l, r = srcW - 1 - r;
                s = mean(above[l], above[r], below[l], below[r]);
            }
            if (alpha < 255) {
                const uint32_t rb = ((s & 0x00FF00FF) * alpha >> 8) & 0x00FF00FF;
                s = rb | (((s >> 8) & 0x00FF00FF) * alpha & 0xFF00FF00);
            }
            const uint32_t a = s >> 24;
            if (a == 255) {
                out[x] = s;
            } else if (a) {
                const uint32_t d = out[x], k = 256 - a;
                const uint32_t rb = ((d & 0x00FF00FF) * k >> 8) & 0x00FF00FF;
                const uint32_t ag = ((d >> 8) & 0x00FF00FF) * k & 0xFF00FF00;
                out[x] = s + (rb | ag);
            }
        }
    }
}

// Where an item goes on screen and which pixels it shows.
struct Picture {
    int x = 0, y = 0, w = 0, h = 0;
    const uint32_t* src = nullptr;
    int stride = 0, srcW = 0, srcH = 0;
    bool flip = false;
    BYTE alpha = 255;
};

bool isClass(HWND h, const wchar_t* name) {
    wchar_t cls[64] = L"";
    GetClassNameW(h, cls, 64);
    return wcscmp(cls, name) == 0;
}

// The top-level window that holds the desktop icons.
HWND iconHost() {
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (progman && FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr)) return progman;
    for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"WorkerW", nullptr)) != nullptr;)
        if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr)) return w;
    return progman;
}

// Is the desktop (or nothing in particular) what the user is looking at?
bool desktopActive() {
    HWND fg = GetForegroundWindow();
    if (!fg) return true;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId() || isClass(fg, L"Progman") || isClass(fg, L"WorkerW") ||
           isClass(fg, L"Shell_TrayWnd") || isClass(fg, L"Shell_SecondaryTrayWnd");
}

// A window of another program that can be seen.
bool showsSomething(HWND h) {
    if (!IsWindowVisible(h) || IsIconic(h)) return false;
    RECT r{};
    if (!GetWindowRect(h, &r) || r.right <= r.left || r.bottom <= r.top) return false;
    DWORD cloaked = 0;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
    return !cloaked && !isClass(h, L"Progman") && !isClass(h, L"WorkerW");
}

}  // namespace

struct Stage::Impl {
    struct Window {
        HWND h = nullptr;
        HDC dc = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ oldBitmap = nullptr;
        uint32_t* bits = nullptr;
        int capW = 0, capH = 0;
        ObjectId target = ObjectId::None;
        bool transparent = true;
        bool shown = false;
        // Last presented picture; drawn.w == 0 means nothing valid.
        Picture drawn;
    };

    StageListener* listener = nullptr;
    HINSTANCE instance = nullptr;
    std::array<Window, kSlots> windows;
    std::array<Image, kAnimCount> sprites;
    std::map<std::pair<int, int>, Image> shadows;
    std::vector<int> order;  // visible slots, back to front
    float monitorScale = 1;
    float baseScale = 1;  // the art is drawn for 100% scaling
    bool clickThrough = false;
    bool lifted = false;
    bool ordering = false;  // z-order changes are only accepted from ourselves
    int orderCount = 0;     // how often the windows were restacked
    int pressed = -1;

    ~Impl() {
        pressed = -1;
        for (Window& w : windows) {
            if (w.h) DestroyWindow(w.h);
            if (w.dc) {
                if (w.oldBitmap) SelectObject(w.dc, w.oldBitmap);
                DeleteDC(w.dc);
            }
            if (w.bitmap) DeleteObject(w.bitmap);
        }
    }

    bool load() {
        Com<IWICImagingFactory> wic;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&wic.p)))) {
            logLine(L"stage: Windows Imaging Component is not available");
            return false;
        }
        for (int i = 0; i < kAnimCount; ++i) {
            const AnimDef& def = animDef(static_cast<AnimId>(i));
            std::vector<unsigned char> data = loadAsset(AssetKind::Sprite, def.file);
            if (data.empty()) {
                logLine(L"sprite %hs: missing, using a placeholder", def.file);
                sprites[i] = placeholder(def);
            } else if (!decode(wic.p, data, def, sprites[i])) {
                return false;
            }
        }
        return true;
    }

    bool create() {
        WNDCLASSW wc{};
        wc.lpfnWndProc = &Impl::windowProc;
        wc.hInstance = instance;
        wc.lpszClassName = kClass;
        if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        for (int i = 0; i < kSlots; ++i) {
            Window& w = windows[i];
            const std::wstring title = L"DesktopCat slot " + std::to_wstring(i);
            w.h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                  kClass, title.c_str(), WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, this);
            w.dc = CreateCompatibleDC(nullptr);
            if (!w.h || !w.dc) {
                logLine(L"stage: cannot create window %d (error %lu)", i, GetLastError());
                return false;
            }
        }
        return true;
    }

    int indexOf(HWND h) const {
        for (int i = 0; i < kSlots; ++i)
            if (windows[i].h == h) return i;
        return -1;
    }

    Picture picture(const DrawItem& item) {
        Picture p;
        p.alpha = static_cast<BYTE>(std::clamp(item.alpha, 0.0f, 1.0f) * 255 + 0.5f);
        const long x = lround(item.at.x * monitorScale), y = lround(item.at.y * monitorScale);
        if (item.anim == AnimId::None) {
            p.w = std::clamp(static_cast<int>(lround(item.shadowWidth * monitorScale)), 1, 2048);
            p.h = std::max(1, static_cast<int>(lround(p.w * 0.35f)));
            Image& img = shadows[{p.w, p.h}];
            if (img.px.empty()) img = makeShadow(p.w, p.h);
            p.src = img.px.data();
            p.stride = p.srcW = img.w;
            p.srcH = img.h;
            p.x = x - p.w / 2;
            p.y = y - p.h / 2;
            return p;
        }
        const AnimDef& def = animDef(item.anim);
        const Image& img = sprites[static_cast<int>(item.anim)];
        const float s = std::clamp(baseScale * item.scale, 0.1f, 32.0f);
        p.w = p.h = std::max(1, static_cast<int>(lround(def.cell * s)));
        p.src = img.px.data() + static_cast<size_t>(std::clamp(item.frame, 0, def.frames - 1)) * def.cell;
        p.stride = img.w;
        p.srcW = p.srcH = def.cell;
        p.flip = item.flip;
        p.x = x - lround((item.flip ? def.cell - def.anchorX : def.anchorX) * s);
        p.y = y - lround(def.anchorY * s);
        return p;
    }

    bool reserve(Window& win, int w, int h) {
        if (w <= win.capW && h <= win.capH) return true;
        const int cw = std::max(w, win.capW), ch = std::max(h, win.capH);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = cw;
        bi.bmiHeader.biHeight = -ch;  // top down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap) return false;
        HGDIOBJ old = SelectObject(win.dc, bitmap);
        if (win.bitmap) DeleteObject(win.bitmap);
        else win.oldBitmap = old;
        win.bitmap = bitmap;
        win.bits = static_cast<uint32_t*>(bits);
        win.capW = cw;
        win.capH = ch;
        return true;
    }

    // Brings the window's content and position up to date.
    void update(Window& win, const Picture& p) {
        Picture& last = win.drawn;
        const bool pixels = !last.w || p.src != last.src || p.w != last.w || p.h != last.h || p.flip != last.flip;
        const bool moved = !last.w || p.x != last.x || p.y != last.y;
        if (!pixels && p.alpha == last.alpha) {
            POINT to{p.x, p.y};
            if (moved && !UpdateLayeredWindow(win.h, nullptr, &to, nullptr, nullptr, nullptr, 0, nullptr, 0)) return;
            last = p;
            return;
        }
        if (!reserve(win, p.w, p.h)) return;
        if (pixels) {
            GdiFlush();
            for (int y = 0; y < p.h; ++y)
                std::memset(win.bits + static_cast<size_t>(y) * win.capW, 0, static_cast<size_t>(p.w) * 4);
            // The DIB may be wider than the picture, so its stride is passed as the width.
            blit(win.bits, win.capW, p.h, 0, 0, p.w, p.h, p.src, p.stride, p.srcW, p.srcH, p.flip, 255);
        }
        POINT pos{p.x, p.y}, origin{0, 0};
        SIZE size{p.w, p.h};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, p.alpha, AC_SRC_ALPHA};
        if (UpdateLayeredWindow(win.h, nullptr, &pos, &size, win.dc, &origin, 0, &blend, ULW_ALPHA))
            last = p;
        else
            last.w = 0;  // try again next time
    }

    void setTransparent(Window& win, bool on) {
        if (win.transparent == on) return;
        win.transparent = on;
        const LONG_PTR ex = GetWindowLongPtrW(win.h, GWL_EXSTYLE);
        SetWindowLongPtrW(win.h, GWL_EXSTYLE, on ? ex | WS_EX_TRANSPARENT : ex & ~LONG_PTR{WS_EX_TRANSPARENT});
    }

    void place(HWND h, HWND after) {
        SetWindowPos(h, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }

    // What to insert behind to land directly above the icon host. HWND_BOTTOM would put a
    // window underneath the desktop until the shell moves itself down again.
    HWND aboveDesktop() const {
        const HWND host = iconHost();
        if (!host) return HWND_BOTTOM;
        HWND w = host;
        do w = GetWindow(w, GW_HWNDPREV);
        while (w && indexOf(w) >= 0);
        // Inserting behind a topmost window would make ours topmost too.
        return !w || (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) ? HWND_TOP : w;
    }

    void applyOrder() {
        ordering = true;
        ++orderCount;
        if (lifted) {
            for (int i : order) place(windows[i].h, HWND_TOPMOST);
        } else {
            // Front to back, each one going underneath the previous one.
            HWND after = aboveDesktop();
            for (auto it = order.rbegin(); it != order.rend(); ++it) {
                HWND h = windows[*it].h;
                if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) place(h, HWND_NOTOPMOST);
                place(h, after);
                after = h;
            }
        }
        ordering = false;
    }

    void cancelPress() {
        if (pressed < 0) return;
        const HWND h = windows[pressed].h;
        pressed = -1;
        if (GetCapture() == h) ReleaseCapture();
        listener->onPointerCancel();
    }

    void hide(int i) {
        if (pressed == i) cancelPress();
        Window& w = windows[i];
        if (!w.shown) return;
        ShowWindow(w.h, SW_HIDE);
        w.shown = false;
        w.drawn.w = 0;
    }

    void present(const std::vector<DrawItem>& items) {
        std::vector<int> next;
        std::array<bool, kSlots> used{};
        for (const DrawItem& item : items) {
            const int i = static_cast<int>(item.slot);
            if (i < 0 || i >= kSlots || used[i]) continue;
            used[i] = true;
            next.push_back(i);
            Window& w = windows[i];
            w.target = item.clickTarget;
            setTransparent(w, clickThrough || item.clickTarget == ObjectId::None);
            update(w, picture(item));
        }
        for (int i = 0; i < kSlots; ++i)
            if (!used[i]) hide(i);
        if (next == order) return;
        order = std::move(next);
        // Order first, so that a new window never appears in the wrong layer.
        applyOrder();
        for (int i : order) {
            Window& w = windows[i];
            if (w.shown) continue;
            SetWindowPos(w.h, nullptr, 0, 0, 0, 0,
                         SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            w.shown = true;
        }
    }

    void maintain() {
        if (order.empty()) return;
        if (lifted) {
            if (desktopActive()) return;
            lifted = false;
            applyOrder();
            return;
        }
        // Walk down from our front window: all of ours must follow in order, before the
        // icon host and with no other visible window in between.
        const HWND host = iconHost();
        const size_t n = order.size();
        size_t seen = 1;
        bool broken = false, reachedHost = false;
        HWND w = windows[order.back()].h;
        for (int guard = 0; guard < 4096 && (w = GetWindow(w, GW_HWNDNEXT)) != nullptr; ++guard) {
            if (w == host) {
                reachedHost = true;
                break;
            }
            const int i = indexOf(w);
            if (i >= 0) {
                if (!windows[i].shown) continue;
                if (seen >= n || order[n - 1 - seen] != i) broken = true;
                ++seen;
            } else if (!broken && showsSomething(w)) {
                broken = true;
            }
        }
        const bool covered = host && IsWindowVisible(host) && (!reachedHost || seen < n);
        if (covered && desktopActive()) {
            lifted = true;
            logLine(L"stage: desktop is in front, lifting");
            applyOrder();
        } else if (covered || broken || seen < n) {
            applyOrder();
        }
    }

    LRESULT handle(int slot, HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        const DWORD at = GetMessagePos();
        const POINT p{GET_X_LPARAM(at), GET_Y_LPARAM(at)};
        switch (msg) {
            case WM_MOUSEACTIVATE:
                return MA_NOACTIVATE;
            case WM_WINDOWPOSCHANGING:
                if (!ordering) reinterpret_cast<WINDOWPOS*>(lp)->flags |= SWP_NOZORDER;
                break;
            case WM_LBUTTONDOWN:
            case WM_LBUTTONDBLCLK:
                cancelPress();  // in case an up got lost
                pressed = slot;
                SetCapture(h);
                listener->onPointerDown(windows[slot].target, p);
                return 0;
            case WM_MOUSEMOVE:
                if (pressed >= 0) listener->onPointerMove(p);
                else listener->onPointerHover(windows[slot].target, p);
                return 0;
            case WM_LBUTTONUP:
                if (pressed >= 0) {
                    pressed = -1;  // before releasing, so that it does not count as a cancel
                    ReleaseCapture();
                    listener->onPointerUp(p);
                }
                return 0;
            case WM_CAPTURECHANGED:
                if (pressed == slot && reinterpret_cast<HWND>(lp) != h) {
                    pressed = -1;
                    listener->onPointerCancel();
                }
                return 0;
            case WM_RBUTTONUP:
                listener->onContextMenu(p);
                return 0;
            case WM_SETCURSOR:
                if (windows[slot].target != ObjectId::None) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
                break;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    static LRESULT CALLBACK windowProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCCREATE)
            SetWindowLongPtrW(h, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        const int slot = self ? self->indexOf(h) : -1;
        return slot < 0 ? DefWindowProcW(h, msg, wp, lp) : self->handle(slot, h, msg, wp, lp);
    }
};

// Access for tests/demo_stage.cpp.
struct StageProbe {
    static void compose(Stage& stage, const std::vector<DrawItem>& items, uint32_t* canvas, int w, int h);
    static HWND window(Stage& stage, Slot slot);
    static bool lifted(Stage& stage);
    static int orderCount(Stage& stage);
    static void lift(Stage& stage, bool on);
};

// Paints the items onto an opaque canvas with the code that paints the windows.
void StageProbe::compose(Stage& stage, const std::vector<DrawItem>& items, uint32_t* canvas, int w, int h) {
    for (const DrawItem& item : items) {
        const Picture p = stage.impl_->picture(item);
        blit(canvas, w, h, p.x, p.y, p.w, p.h, p.src, p.stride, p.srcW, p.srcH, p.flip, p.alpha);
    }
}
HWND StageProbe::window(Stage& stage, Slot slot) { return stage.impl_->windows[static_cast<int>(slot)].h; }
bool StageProbe::lifted(Stage& stage) { return stage.impl_->lifted; }
int StageProbe::orderCount(Stage& stage) { return stage.impl_->orderCount; }
void StageProbe::lift(Stage& stage, bool on) {
    stage.impl_->lifted = on;
    stage.impl_->applyOrder();
}

Stage::Stage() : impl_(std::make_unique<Impl>()) {}
Stage::~Stage() = default;

bool Stage::init(HINSTANCE instance, StageListener& listener) {
    impl_->instance = instance;
    impl_->listener = &listener;
    return impl_->load() && impl_->create();
}

void Stage::setScale(float monitorScale, float bodyScale) {
    impl_->monitorScale = monitorScale > 0 ? monitorScale : 1;
    impl_->baseScale = std::max(1L, lround(2 * impl_->monitorScale * bodyScale)) / 2.0f;
}

void Stage::setClickThrough(bool on) {
    impl_->clickThrough = on;
    for (auto& w : impl_->windows)
        if (w.h) impl_->setTransparent(w, on || w.target == ObjectId::None);
}

void Stage::present(const std::vector<DrawItem>& items) { impl_->present(items); }

void Stage::hideAll() {
    for (int i = 0; i < kSlots; ++i) impl_->hide(i);
    impl_->order.clear();
    impl_->lifted = false;
}

void Stage::maintainLayer() { impl_->maintain(); }

bool Stage::ownsWindow(HWND h) const { return h && impl_->indexOf(h) >= 0; }

}  // namespace dc
