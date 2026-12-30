// ROB RUN Companion (unofficial). Never opens, reads, injects into or sends input to the game.
#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "core.hpp"
using namespace rr;

static Settings cfg;
static std::filesystem::path iniPath;
static HWND menu, overlay, practice;
static bool running = false, captured = false;
static Angles cam, move;
static double phase = 0, total = 0, onTarget = 0, errSum = 0;
static ULONGLONG last = 0;
static const int RowH = 24, Top = 30;
static const COLORREF colours[] = {RGB(0,255,0), RGB(0,255,255), RGB(255,255,0), RGB(255,0,255), RGB(255,60,60), RGB(255,255,255)};

static std::wstring wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    w.resize(n ? n - 1 : 0);
    return w;
}
static void save() { std::ofstream f(iniPath); cfg.save(f); }
static void text(HDC dc, int x, int y, const std::wstring& s) { TextOutW(dc, x, y, s.c_str(), (int)s.size()); }
static void fill(HDC dc, int l, int t, int r, int b, COLORREF c) {
    RECT rc{l, t, r, b};
    SetDCBrushColor(dc, c);
    FillRect(dc, &rc, (HBRUSH)GetStockObject(DC_BRUSH));
}
static void crosshair(HDC dc, int x, int y) {
    const int len = cfg[Size], g = cfg[Gap], t = cfg[Thick], h = t / 2;
    const COLORREF c = colours[cfg[Color]];
    fill(dc, x - g - len, y - h, x - g, y - h + t, c);
    fill(dc, x + g, y - h, x + g + len, y - h + t, c);
    fill(dc, x - h, y - g - len, x - h + t, y - g, c);
    fill(dc, x - h, y + g, x - h + t, y + g + len, c);
    if (cfg[Dot]) fill(dc, x - h, y - h, x - h + t, y - h + t, c);
}

// Steam's own per-user "Running" flag for app 4262460. No process access needed.
static bool gameRunning() {
    DWORD v = 0, n = sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\Apps\\4262460", L"Running",
                        RRF_RT_REG_DWORD, nullptr, &v, &n) == ERROR_SUCCESS && v;
}

static void updateOverlay() {
    HWND game = running ? FindWindowW(nullptr, wide(cfg.windowTitle).c_str()) : nullptr;
    // While the game runs, show only when its window is in front.
    if (!cfg[Overlay] || (running && (!game || GetForegroundWindow() != game))) { ShowWindow(overlay, SW_HIDE); return; }
    int x = GetSystemMetrics(SM_CXSCREEN) / 2, y = GetSystemMetrics(SM_CYSCREEN) / 2;
    if (game) {
        RECT r; GetClientRect(game, &r);
        POINT p{r.right / 2, r.bottom / 2}; ClientToScreen(game, &p);
        x = p.x; y = p.y;
    }
    SetWindowPos(overlay, HWND_TOPMOST, x - 100, y - 100, 200, 200, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static void capture(bool on) {
    captured = on;
    if (on) {
        RECT r; GetClientRect(practice, &r);
        MapWindowPoints(practice, nullptr, (POINT*)&r, 2);
        ClipCursor(&r);
        last = GetTickCount64();
        SetTimer(practice, 1, 15, nullptr);
    } else { ClipCursor(nullptr); KillTimer(practice, 1); }
    SetCursor(on ? nullptr : LoadCursor(nullptr, IDC_ARROW));
    InvalidateRect(practice, nullptr, FALSE);
}
static void resetStats() { total = onTarget = errSum = 0; }

static void tick() {
    ULONGLONG now = GetTickCount64();
    double dt = std::min((now - last) / 1000.0, 0.05);
    last = now;
    phase += dt * cfg[Speed] / 35.0; // about the chosen peak horizontal speed
    Angles target = path(phase);
    aim(cam, move, target, cfg[Assist], cfg[AssistRadius], dt);
    move = {};
    double e = errorDeg(cam, target);
    total += dt; errSum += e * dt;
    if (e < 2.0) onTarget += dt;
    InvalidateRect(practice, nullptr, FALSE);
}

static void paintPractice(HDC dc, int w, int h) {
    fill(dc, 0, 0, w, h, RGB(24, 26, 32));
    double x, y;
    for (int yaw = -180; yaw < 180; yaw += 10)          // reference dots make FOV visible
        for (int p = -30; p <= 30; p += 10)
            if (project(cam, {(double)yaw, (double)p}, cfg[Fov], w, h, x, y))
                fill(dc, (int)x - 1, (int)y - 1, (int)x + 2, (int)y + 2, RGB(80, 85, 100));
    if (project(cam, path(phase), cfg[Fov], w, h, x, y)) {
        int r = std::max(3, (int)((w / 2.0) / std::tan(cfg[Fov] * kPi / 360) * std::tan(2 * kPi / 180)));
        SelectObject(dc, GetStockObject(DC_BRUSH)); SetDCBrushColor(dc, RGB(230, 110, 40));
        Ellipse(dc, (int)x - r, (int)y - r, (int)x + r, (int)y + r);
    }
    crosshair(dc, w / 2, h / 2);
    std::wostringstream s;
    s.precision(1); s << std::fixed << L"SIMULATION ONLY | on target " << (total ? 100 * onTarget / total : 0)
      << L"% | mean error " << (total ? errSum / total : 0) << L" deg | assist " << cfg[Assist] << L"%";
    SetTextColor(dc, RGB(230, 230, 230));
    text(dc, 10, 10, s.str());
    text(dc, 10, 30, captured ? L"Esc: release mouse   R: reset stats" : L"Click to start");
}

static void paintMenu(HDC dc, int w, int h) {
    fill(dc, 0, 0, w, h, RGB(32, 34, 42));
    SetTextColor(dc, running ? RGB(100, 230, 120) : RGB(190, 190, 190));
    text(dc, 10, 7, running ? L"ROB RUN is running" : L"ROB RUN not detected");
    SetTextColor(dc, RGB(235, 235, 235));
    for (int i = 0; i < Count; ++i) {
        int y = Top + i * RowH + 4;
        text(dc, 10, y, wide(cfg.item[i].label));
        text(dc, 200, y, L"<");
        text(dc, 225, y, std::to_wstring(cfg.item[i].value));
        text(dc, 270, y, L">");
    }
    int y = Top + Count * RowH + 6;
    text(dc, 10, y, L"[ Open practice mode ]");
    for (auto& [k, v] : cfg.keys) text(dc, 10, y += 20, wide(k.substr(4) + ": " + v));
}

static void openPractice() {
    if (IsWindowVisible(practice)) { capture(false); ShowWindow(practice, SW_HIDE); }
    else { resetStats(); ShowWindow(practice, SW_SHOW); SetForegroundWindow(practice); }
}

static bool registerKey(int id, const std::string& spec) {
    UINT mods = MOD_NOREPEAT, vk = 0;
    std::stringstream ss(spec);
    for (std::string p; std::getline(ss, p, '+');) {
        if (p == "Ctrl") mods |= MOD_CONTROL;
        else if (p == "Alt") mods |= MOD_ALT;
        else if (p == "Shift") mods |= MOD_SHIFT;
        else if (p.size() == 1 && isalnum((unsigned char)p[0])) vk = toupper((unsigned char)p[0]);
        else if (p.size() > 1 && p[0] == 'F') { int n = atoi(p.c_str() + 1); if (n >= 1 && n <= 24) vk = VK_F1 + n - 1; }
    }
    return vk && RegisterHotKey(menu, id, mods, vk);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT r; GetClientRect(h, &r);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        SetBkMode(mem, TRANSPARENT);
        SelectObject(mem, GetStockObject(NULL_PEN));
        if (h == menu) paintMenu(mem, r.right, r.bottom);
        else if (h == practice) paintPractice(mem, r.right, r.bottom);
        else { fill(mem, 0, 0, r.right, r.bottom, RGB(1, 2, 3)); crosshair(mem, 100, 100); }
        BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        if (h == practice) { if (!captured) capture(true); return 0; }
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp) - Top, row = y / RowH;
        if (y >= 0 && row < Count && x >= 190 && x <= 295) {
            auto& it = cfg.item[row];
            cfg.set(row, it.value + (x < 225 ? -it.step : it.step));
            if (row >= Fov) resetStats();
            save(); updateOverlay();
            InvalidateRect(overlay, nullptr, FALSE);
        } else if (y >= Count * RowH && y < Count * RowH + 24) openPractice();
        InvalidateRect(menu, nullptr, FALSE);
        return 0;
    }
    case WM_INPUT: {
        RAWINPUT in; UINT n = sizeof in;
        if (captured && GetRawInputData((HRAWINPUT)lp, RID_INPUT, &in, &n, sizeof(RAWINPUTHEADER)) != (UINT)-1
            && in.header.dwType == RIM_TYPEMOUSE && !(in.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            move.yaw += in.data.mouse.lLastX * cfg[Sens] * 0.005;
            move.pitch -= in.data.mouse.lLastY * cfg[Sens] * 0.005;
        }
        break;
    }
    case WM_SETCURSOR: if (h == practice && captured) { SetCursor(nullptr); return TRUE; } break;
    case WM_KEYDOWN:
        if (h == practice && wp == VK_ESCAPE) capture(false);
        if (h == practice && wp == 'R') resetStats();
        return 0;
    case WM_ACTIVATE: if (h == practice && LOWORD(wp) == WA_INACTIVE && captured) capture(false); break;
    case WM_TIMER:
        if (h == practice) tick();
        else {
            bool now = gameRunning();
            if (now != running) { running = now; InvalidateRect(menu, nullptr, FALSE); }
            updateOverlay();
        }
        return 0;
    case WM_HOTKEY:
        if (wp == 1) ShowWindow(menu, IsWindowVisible(menu) ? SW_HIDE : SW_SHOW);
        if (wp == 2) { cfg.set(Overlay, !cfg[Overlay]); save(); updateOverlay(); InvalidateRect(menu, nullptr, FALSE); }
        if (wp == 3) openPractice();
        return 0;
    case WM_CLOSE:
        if (h == practice) { capture(false); ShowWindow(h, SW_HIDE); return 0; }
        DestroyWindow(menu);
        return 0;
    case WM_DESTROY: if (h == menu) PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    CreateMutexW(nullptr, TRUE, L"RobRunCompanionSingle");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    iniPath = std::filesystem::path(exe).replace_filename(L"companion.ini");
    { std::ifstream f(iniPath); cfg.load(f); }
    save();

    WNDCLASSW wc{};
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"RRC";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    // Menu is drawn at a fixed pixel size.
    RECT r{0, 0, 310, Top + Count * RowH + 96};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&r, style, FALSE, WS_EX_TOPMOST);
    menu = CreateWindowExW(WS_EX_TOPMOST, L"RRC", L"RR Companion (unofficial)", style, 40, 40,
                           r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                              L"RRC", L"", WS_POPUP, 0, 0, 200, 200, nullptr, nullptr, inst, nullptr);
    SetLayeredWindowAttributes(overlay, RGB(1, 2, 3), 0, LWA_COLORKEY);
    practice = CreateWindowExW(0, L"RRC", L"Practice mode (simulation)", WS_OVERLAPPEDWINDOW, 370, 40, 1000, 640,
                               nullptr, nullptr, inst, nullptr);
    RAWINPUTDEVICE mouse{0x01, 0x02, 0, practice}; // input only while our window has focus
    RegisterRawInputDevices(&mouse, 1, sizeof mouse);

    bool ok = registerKey(1, cfg.keys["key_menu"]);
    ok &= registerKey(2, cfg.keys["key_overlay"]);
    ok &= registerKey(3, cfg.keys["key_practice"]);
    ShowWindow(menu, SW_SHOW);
    if (!ok) MessageBoxW(menu, L"A hotkey is invalid or already in use. Edit companion.ini and restart.", L"Hotkeys", MB_OK);
    SetTimer(menu, 1, 500, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
