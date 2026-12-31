// TPM Visual Assist: red outlines over moving things in Roblox. Display only: sends no input (GPL v3).
#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <string>
#include <cstdint>
#include "detect.h"
#include "capture.h"

#include <cstdio>
// A shade no game surface is likely to match exactly, so the detector can skip our own drawing.
#define OUTLINE RGB(254, 1, 1)
static std::vector<RECT> g_boxes;
static std::vector<int> g_scores;
static bool g_percent = true;
static int g_thick = 4;
static POINT g_warp{};                      // how far the outlines are shifted right now
static std::atomic<long> g_mouseX{0}, g_mouseY{0}; // raw mouse counts so far

#pragma pack(push, 1)
struct VisualTargetData {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t visible;
    std::uint32_t count;
    LONG screenX;
    LONG screenY;
    LONG width;
    LONG height;
    RECT boxes[16];
};
#pragma pack(pop)
static HANDLE g_targetMap = nullptr;
static VisualTargetData* g_targetView = nullptr;
static std::uint32_t g_targetVersion = 0;

static void InitTargetChannel() {
    g_targetMap = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
        0, sizeof(VisualTargetData), L"Local\\TPMVisualAssistTargets");
    if (!g_targetMap) return;
    g_targetView = static_cast<VisualTargetData*>(MapViewOfFile(
        g_targetMap, FILE_MAP_WRITE, 0, 0, sizeof(VisualTargetData)));
    if (g_targetView) {
        ZeroMemory(g_targetView, sizeof(*g_targetView));
        g_targetView->magic = 0x5441504D;
    }
}

static void PublishTargets(POINT at, SIZE size, const std::vector<RECT>& boxes, bool visible) {
    if (!g_targetView) return;
    g_targetView->version = 0;
    g_targetView->visible = visible ? 1 : 0;
    g_targetView->count = visible ? static_cast<std::uint32_t>(std::min(boxes.size(), size_t(16))) : 0;
    g_targetView->screenX = at.x;
    g_targetView->screenY = at.y;
    g_targetView->width = size.cx;
    g_targetView->height = size.cy;
    for (std::uint32_t i = 0; i < g_targetView->count; ++i) {
        g_targetView->boxes[i].left = at.x + boxes[i].left;
        g_targetView->boxes[i].top = at.y + boxes[i].top;
        g_targetView->boxes[i].right = at.x + boxes[i].right;
        g_targetView->boxes[i].bottom = at.y + boxes[i].bottom;
    }
    g_targetView->magic = 0x5441504D;
    g_targetView->version = ++g_targetVersion;
}

// What the checking thread hands to the drawing thread.
struct Shared {
    std::mutex lock;
    std::vector<RECT> boxes; std::vector<int> scores;
    POINT at{}; SIZE size{}; long mouseX = 0, mouseY = 0;
    float gain = 0;                          // screen pixels per mouse count, learned while playing
    unsigned version = 0; bool visible = false;
};
static Shared g_shared;

// The mouse only turns the camera with right button held, or locked to the middle (shift lock, first person).
static bool Turning(POINT at, SIZE size) {
    POINT p{};
    GetCursorPos(&p);
    return (GetAsyncKeyState(VK_RBUTTON) & 0x8000) || (std::abs(p.x - at.x - size.cx / 2) <= 3 && std::abs(p.y - at.y - size.cy / 2) <= 3);
}

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_INPUT) {
        RAWINPUT in{}; UINT n = sizeof(in);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &in, &n, sizeof(RAWINPUTHEADER)) != static_cast<UINT>(-1)
            && in.header.dwType == RIM_TYPEMOUSE && !(in.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            g_mouseX += in.data.mouse.lLastX; g_mouseY += in.data.mouse.lLastY;
        }
        return DefWindowProcW(h, m, wp, lp);
    }
    if (m != WM_PAINT) return DefWindowProcW(h, m, wp, lp);
    PAINTSTRUCT ps;
    HDC front = BeginPaint(h, &ps);
    RECT all = ps.rcPaint;
    // Draw off screen first, so a half-drawn frame is never shown.
    HDC dc = CreateCompatibleDC(front);
    HBITMAP back = CreateCompatibleBitmap(front, std::max(1L, all.right - all.left), std::max(1L, all.bottom - all.top));
    HGDIOBJ oldBack = SelectObject(dc, back);
    SetViewportOrgEx(dc, -all.left, -all.top, nullptr);
    FillRect(dc, &all, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH))); // black is see-through
    HBRUSH red = CreateSolidBrush(OUTLINE);
    HFONT font = CreateFontW(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, L"Arial");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetTextColor(dc, OUTLINE); SetBkMode(dc, TRANSPARENT);
    if (g_percent)
        for (size_t i = 0; i < g_boxes.size(); ++i) {
            wchar_t t[8]; const int n = swprintf(t, 8, L"%d%%", g_scores[i]);
            TextOutW(dc, g_boxes[i].left, g_boxes[i].top - 18, t, n);
        }
    SelectObject(dc, oldFont); DeleteObject(font);
    for (RECT r : g_boxes)
        for (int i = 0; i < g_thick; ++i) { FrameRect(dc, &r, red); InflateRect(&r, -1, -1); }
    DeleteObject(red);
    BitBlt(front, all.left, all.top, all.right - all.left, all.bottom - all.top, dc, all.left, all.top, SRCCOPY);
    SelectObject(dc, oldBack); DeleteObject(back); DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
}

static bool RobloxWindow(HWND w) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return false;
    wchar_t path[MAX_PATH]{}; DWORD n = MAX_PATH;
    QueryFullProcessImageNameW(p, 0, path, &n);
    CloseHandle(p);
    const std::wstring s(path);
    return !_wcsicmp(s.substr(s.find_last_of(L'\\') + 1).c_str(), L"RobloxPlayerBeta.exe");
}

// Looks for players at most 20 times a second to limit background CPU use.
static void Check(Options o, bool pauseKeys) {
    const double scale = o.detail / 100.0;
    long lastX = 0;
    HWND checkedWindow = nullptr;
    DWORD checkedPid = 0;
    bool checkedIsRoblox = false;
    auto Hide = [] { std::lock_guard<std::mutex> hold(g_shared.lock); g_shared.visible = false; };
    HDC screen = GetDC(nullptr), mem = CreateCompatibleDC(screen);
    SetStretchBltMode(mem, COLORONCOLOR);
    HBITMAP bmp = nullptr; void* bits = nullptr; int w = 0, h = 0;
    Detector detector;
    cv::Mat gray, own;
    Duplicator fast;

    for (;;) {
        const DWORD start = GetTickCount();
        HWND game = GetForegroundWindow();
        DWORD pid = 0;
        if (game) GetWindowThreadProcessId(game, &pid);
        if (game != checkedWindow || pid != checkedPid) {
            checkedWindow = game;
            checkedPid = pid;
            checkedIsRoblox = game && RobloxWindow(game);
        }
        RECT c{}; POINT at{};
        if (!game || !checkedIsRoblox || !GetClientRect(game, &c) || c.right < 200 || c.bottom < 200) {
            Hide();
            detector = Detector();
            Sleep(200);
            continue;
        }
        if (pauseKeys && std::any_of("WASD", "WASD" + 4, [](char key) { return (GetAsyncKeyState(key) & 0x8000) != 0; })) {
            Hide();
            detector.pause();
            Sleep(50);
            continue;
        }
        ClientToScreen(game, &at);
        const int nw = static_cast<int>(c.right * scale), nh = static_cast<int>(c.bottom * scale);
        if (nw != w || nh != h) {
            w = nw; h = nh;
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            HBITMAP next = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!next) std::exit(1);
            SelectObject(mem, next);
            if (bmp) DeleteObject(bmp);
            bmp = next;
        }
        gray.create(h, w, CV_8U); own.create(h, w, CV_8U);
        const long mouseX = g_mouseX, mouseY = g_mouseY; // where the mouse was when this picture was taken
        int got = fast.grab(at, c.right, c.bottom, gray, own);
        if (got < 0 && StretchBlt(mem, 0, 0, w, h, screen, at.x, at.y, c.right, c.bottom, SRCCOPY)) {
            Shrink(static_cast<const uchar*>(bits), w * 4, w, h, gray, own);
            got = 1;
        }
        if (got > 0) {
            cv::dilate(own, own, cv::Mat());
            std::vector<RECT> boxes; std::vector<int> scores;
            for (const Found& d : detector.run(gray, o, own)) {
                const cv::Rect& r = d.box; // drawn 6 px outside, so the lines don't cover the player
                boxes.push_back({static_cast<LONG>(r.x / scale) - 6, static_cast<LONG>(r.y / scale) - 6,
                                 static_cast<LONG>((r.x + r.width) / scale) + 6, static_cast<LONG>((r.y + r.height) / scale) + 6});
                scores.push_back(d.score);
            }
            const SIZE size{c.right, c.bottom};
            std::lock_guard<std::mutex> hold(g_shared.lock);
            // Learn pixels per mouse count from turns that show up in both. The view moves against the mouse.
            const long dx = mouseX - lastX;
            if (detector.hasShift && std::abs(dx) > 15 && std::abs(detector.viewShift.x) > 1.5f && Turning(at, size)) {
                const float k = static_cast<float>(detector.viewShift.x / scale) / dx;
                if (k < 0 && k > -8) g_shared.gain = g_shared.gain == 0 ? k : g_shared.gain * 0.85f + k * 0.15f;
            }
            lastX = mouseX;
            g_shared.boxes = std::move(boxes); g_shared.scores = std::move(scores);
            g_shared.at = at; g_shared.size = size; g_shared.mouseX = mouseX; g_shared.mouseY = mouseY;
            g_shared.visible = true; ++g_shared.version;
        }
        const DWORD took = GetTickCount() - start;
        Sleep(took < 50 ? 50 - took : 5);
    }
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    cv::setNumThreads(1);
    InitTargetChannel();

    wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring ini(exe); ini = ini.substr(0, ini.find_last_of(L'.')) + L".ini";
    auto get = [&](const wchar_t* k, int d) { return static_cast<int>(GetPrivateProfileIntW(L"Settings", k, d, ini.c_str())); };
    Options o;
    o.sensitivity = get(L"Sensitivity", o.sensitivity); o.minSize = get(L"MinSize", o.minSize);
    o.persist = get(L"Persist", o.persist); o.top = get(L"Top", o.top); o.bottom = get(L"Bottom", o.bottom);
    o.sides = get(L"Sides", o.sides); o.ignoreSelf = get(L"IgnoreSelf", 0) != 0; o.turnLimit = get(L"TurnLimit", o.turnLimit);
    o.detail = get(L"Detail", o.detail); o.group = get(L"Group", o.group); o.confidence = get(L"Confidence", o.confidence);
    g_percent = get(L"Percent", 1) != 0; o.findMoving = get(L"FindMoving", 1) != 0;
    g_thick = get(L"Thickness", g_thick);
    const bool pauseKeys = get(L"PauseKeys", 1) != 0;
    const bool warp = get(L"FrameWarp", 1) != 0;

    WNDCLASSW wc{}; wc.lpfnWndProc = Proc; wc.hInstance = inst; wc.lpszClassName = L"TpmVisualAssist";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    // No capture protection: it makes ShadowPlay and other recorders refuse to record.

    RAWINPUTDEVICE mouse{1, 2, RIDEV_INPUTSINK, hwnd};
    RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    std::thread(Check, o, pauseKeys).detach();

    // Drawing: once per screen refresh, shift the last outlines by the newest mouse movement.
    unsigned drawn = 0; bool shown = false; POINT placed{}; SIZE sized{};
    for (;;) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);

        std::vector<RECT> boxes; std::vector<int> scores;
        POINT at, move{}; SIZE size; unsigned version; bool visible;
        {
            std::lock_guard<std::mutex> hold(g_shared.lock);
            visible = g_shared.visible; version = g_shared.version; at = g_shared.at; size = g_shared.size;
            boxes = g_shared.boxes; scores = g_shared.scores;
            if (warp && visible && Turning(at, size)) {
                move.x = std::lround(g_shared.gain * (g_mouseX - g_shared.mouseX));
                move.y = std::lround(g_shared.gain * (g_mouseY - g_shared.mouseY));
            }
        }
        if (!visible) {
            if (shown) { ShowWindow(hwnd, SW_HIDE); shown = false; }
            PublishTargets(placed, sized, {}, false);
        } else if (!shown || version != drawn || move.x != g_warp.x || move.y != g_warp.y) {
            // Repaint only where outlines were and where they are going.
            auto dirty = [&] {
                for (RECT r : g_boxes) { r.top -= 20; r.right += 40; InflateRect(&r, 2, 2); InvalidateRect(hwnd, &r, FALSE); }
            };
            const bool moved = !shown || at.x != placed.x || at.y != placed.y || size.cx != sized.cx || size.cy != sized.cy;
            dirty();
            for (RECT& r : boxes) OffsetRect(&r, move.x, move.y);
            g_boxes = std::move(boxes); g_scores = std::move(scores); g_warp = move; drawn = version;
            if (moved) {
                SetWindowPos(hwnd, HWND_TOPMOST, at.x, at.y, size.cx, size.cy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
                InvalidateRect(hwnd, nullptr, FALSE);
                shown = true; placed = at; sized = size;
            } else dirty();
            UpdateWindow(hwnd);
            PublishTargets(at, size, g_boxes, true);
        }
        if (FAILED(DwmFlush())) Sleep(4);
    }
}
