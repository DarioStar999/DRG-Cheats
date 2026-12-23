// Finestra: vetro di Windows (acrilico su 11, sfocato su 10), senza bordi, hotkey globali.
#include "app.h"

#include <dwmapi.h>
#include <windowsx.h>

static App* g_app = nullptr;
static Engine* g_engine = nullptr;
static Settings g_set;
static Canvas g_canvas;
static Input g_in;
static bool g_backdrop = false, g_keysOn = false;
static float g_scale = 1;
static constexpr int kHotkeyBase = 100, kMenuHotkey = 1;

// --- vetro ---------------------------------------------------------------------------------
static bool enableGlass(HWND w) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(w, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    int corner = 2;  // DWMWCP_ROUND
    DwmSetWindowAttribute(w, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof corner);
    BOOL comp = FALSE;
    if (FAILED(DwmIsCompositionEnabled(&comp)) || !comp) return false;

    HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    auto ver = reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(reinterpret_cast<void*>(GetProcAddress(nt, "RtlGetVersion")));
    OSVERSIONINFOW vi{};
    vi.dwOSVersionInfoSize = sizeof vi;
    if (ver) ver(&vi);
    if (GetProcAddress(nt, "wine_get_version")) return false;  // Wine non sfoca: sfondo dipinto

    MARGINS all{-1, -1, -1, -1};
    if (vi.dwBuildNumber >= 22621) {
        int acrylic = 3;  // DWMSBT_TRANSIENTWINDOW
        if (SUCCEEDED(DwmExtendFrameIntoClientArea(w, &all)) &&
            SUCCEEDED(DwmSetWindowAttribute(w, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &acrylic, sizeof acrylic)))
            return true;
    }
    // Windows 10 e prime build di 11: API non documentata usata dalla shell
    struct Accent { int state, flags; DWORD color; int anim; } ac{3 /* BLURBEHIND */, 2, 0, 0};
    struct Data { int attr; void* data; SIZE_T size; } d{19 /* WCA_ACCENT_POLICY */, &ac, sizeof ac};
    auto set = reinterpret_cast<BOOL(WINAPI*)(HWND, Data*)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute")));
    return set && set(w, &d);
}

// --- hotkey: attive solo con il gioco o il menu in primo piano, per non rubare F5 al browser --------
static void unregisterKeys(HWND w) {
    if (!g_keysOn) return;
    for (size_t i = 0; i < g_engine->features().size(); i++) UnregisterHotKey(w, kHotkeyBase + int(i));
    g_keysOn = false;
}

static void updateKeys(HWND w) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    u32 game = g_engine->snapshot().pid;
    bool want = pid && (pid == GetCurrentProcessId() || pid == game) && !(g_app && g_app->wantsKeys());
    if (want == g_keysOn) return;
    if (!want) return unregisterKeys(w);
    g_keysOn = true;
    for (auto& [id, vk] : g_set.keys) {
        int i = g_engine->find(id);
        if (i >= 0) RegisterHotKey(w, kHotkeyBase + i, MOD_NOREPEAT, vk);
    }
}

static void applySettings(HWND w) {
    SetWindowPos(w, g_set.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    unregisterKeys(w);
    updateKeys(w);
}

static void toggleMenu(HWND w) {
    if (IsWindowVisible(w) && !IsIconic(w)) {
        ShowWindow(w, SW_HIDE);
        if (HWND game = FindWindowW(L"UnrealWindow", nullptr)) SetForegroundWindow(game);
    } else {
        ShowWindow(w, IsIconic(w) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(w);
    }
}

static void paint(HWND w) {
    RECT rc;
    GetClientRect(w, &rc);
    if (rc.right <= 0 || rc.bottom <= 0 || !g_app) return;
    if (!g_canvas.begin()) return;
    g_app->frame(rc.right / g_scale, rc.bottom / g_scale, g_in, g_backdrop);
    g_canvas.end();
    g_in.clicked = g_in.rclicked = false;
    g_in.wheel = 0;
    g_in.key = 0;
    g_in.chars.clear();
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    switch (m) {
        case WM_NCCALCSIZE:
            if (a) return 0;  // niente cornice: l'area client e' tutta la finestra
            break;
        case WM_NCACTIVATE:
            // l'acrilico si spegne quando la finestra perde il fuoco: la teniamo "attiva"
            return DefWindowProcW(w, m, TRUE, -1);
        case WM_NCHITTEST: {
            RECT r;
            GetWindowRect(w, &r);
            int x = GET_X_LPARAM(b), y = GET_Y_LPARAM(b), e = int(6 * g_scale);
            bool l = x < r.left + e, rr = x >= r.right - e, t = y < r.top + e, bt = y >= r.bottom - e;
            if (t) return l ? HTTOPLEFT : rr ? HTTOPRIGHT : HTTOP;
            if (bt) return l ? HTBOTTOMLEFT : rr ? HTBOTTOMRIGHT : HTBOTTOM;
            if (l) return HTLEFT;
            if (rr) return HTRIGHT;
            return g_app && g_app->isDrag((x - r.left) / g_scale, (y - r.top) / g_scale) ? HTCAPTION : HTCLIENT;
        }
        case WM_NCLBUTTONDBLCLK: return 0;
        case WM_GETMINMAXINFO: {
            auto* mm = reinterpret_cast<MINMAXINFO*>(b);
            mm->ptMinTrackSize = {LONG(1000 * g_scale), LONG(640 * g_scale)};
            return 0;
        }
        case WM_SIZE: g_canvas.resize(LOWORD(b), HIWORD(b)); return 0;
        case WM_DPICHANGED: {
            g_scale = HIWORD(a) / 96.f;
            g_canvas.setDpi(HIWORD(a));
            auto* r = reinterpret_cast<RECT*>(b);
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            g_in.x = GET_X_LPARAM(b) / g_scale;
            g_in.y = GET_Y_LPARAM(b) / g_scale;
            TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
            return 0;
        }
        case WM_MOUSELEAVE: if (!g_in.down) g_in.x = g_in.y = -1; return 0;
        case WM_LBUTTONDOWN:
            SetCapture(w);
            g_in.x = GET_X_LPARAM(b) / g_scale;
            g_in.y = GET_Y_LPARAM(b) / g_scale;
            g_in.down = g_in.clicked = true;
            return 0;
        case WM_LBUTTONUP: ReleaseCapture(); g_in.down = false; return 0;
        case WM_MOUSEWHEEL: g_in.wheel += GET_WHEEL_DELTA_WPARAM(a) / float(WHEEL_DELTA); return 0;
        case WM_CHAR: g_in.chars += wchar_t(a); return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if (a != VK_SHIFT && a != VK_CONTROL && a != VK_MENU && a != VK_LWIN && a != VK_RWIN) g_in.key = int(a);
            if (m == WM_KEYDOWN) return 0;
            break;
        case WM_HOTKEY:
            if (a == kMenuHotkey) toggleMenu(w);
            else if (g_app) g_app->fire(int(a) - kHotkeyBase);
            return 0;
        case WM_TIMER:
            if (a == 1 && IsWindowVisible(w) && !IsIconic(w)) InvalidateRect(w, nullptr, FALSE);
            if (a == 2) updateKeys(w);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: paint(w); ValidateRect(w, nullptr); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, a, b);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    HANDLE once = CreateMutexW(nullptr, FALSE, L"DGR-Cheats-single-instance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND w = FindWindowW(L"DGRCheats", nullptr)) { ShowWindow(w, SW_SHOW); SetForegroundWindow(w); }
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    g_set.load();
    Engine engine;
    engine.italian = g_set.italian;
    g_engine = &engine;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"DGRCheats";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"DGR Cheats", WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU,
                             CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, nullptr, nullptr, inst, nullptr);
    if (!w) return 1;
    g_scale = GetDpiForWindow(w) / 96.f;
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTOPRIMARY), &mi);
    int sw = mi.rcWork.right - mi.rcWork.left, sh = mi.rcWork.bottom - mi.rcWork.top;
    int ww = std::min(int(1120 * g_scale), sw), wh = std::min(int(740 * g_scale), sh);
    if (!g_canvas.init(w)) { MessageBoxW(w, L"Direct2D is not available.", L"DGR Cheats", MB_ICONERROR); return 1; }
    g_canvas.setDpi(96 * g_scale);

    App app(engine, g_canvas, g_set);
    g_app = &app;
    app.onClose = [w] { PostMessageW(w, WM_CLOSE, 0, 0); };
    app.onMinimize = [w] { ShowWindow(w, SW_MINIMIZE); };
    app.onSettings = [w] { applySettings(w); };
    g_backdrop = enableGlass(w);
    SetWindowPos(w, nullptr, mi.rcWork.left + (sw - ww) / 2, mi.rcWork.top + (sh - wh) / 2, ww, wh, SWP_NOZORDER | SWP_FRAMECHANGED);
    RegisterHotKey(w, kMenuHotkey, MOD_NOREPEAT, g_set.menuKey);
    applySettings(w);
    engine.start();
    ShowWindow(w, SW_SHOW);
    SetTimer(w, 1, 16, nullptr);
    SetTimer(w, 2, 200, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_app = nullptr;
    engine.shutdown();  // spegne gli interruttori e ripristina i valori originali
    CloseHandle(once);
    return 0;
}
