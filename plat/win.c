/* Windows: Win32 window, GDI scaling, waveOut audio. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <windowsx.h>
#include "common.h"
static HWND wnd; static BITMAPINFO bi; static HWAVEOUT wo; static LARGE_INTEGER freq, next_t;
#define NB 6
#define BL 400
static WAVEHDR hdr[NB]; static int16_t abuf[NB][BL]; static int g_cur, g_active = 1; static WINDOWPLACEMENT old = { sizeof old };
static uint32_t last_px[FBW * FBH];

static int map_key(WPARAM v) {
    switch (v) {
        case VK_UP: return K_UP; case VK_DOWN: return K_DOWN; case VK_LEFT: return K_LEFT; case VK_RIGHT: return K_RIGHT;
        case VK_SPACE: return K_SPACE; case VK_RETURN: return K_ENTER; case VK_ESCAPE: return K_ESC; case VK_TAB: return K_TAB;
        case VK_SHIFT: return K_SHIFT; case VK_CONTROL: return K_CTRL; case VK_F11: return K_F11;
    }
    if (v >= '0' && v <= '9') return K_0 + (int)(v - '0');
    if (v >= 'A' && v <= 'Z') return K_A + (int)(v - 'A');
    return -1;
}
static void paint(HDC dc) {
    RECT r; GetClientRect(wnd, &r); int x, y, w, h; fit(r.right, r.bottom, &x, &y, &w, &h);
    HBRUSH b = GetStockObject(BLACK_BRUSH);
    RECT a = { 0, 0, r.right, y }, c = { 0, y + h, r.right, r.bottom }, d = { 0, y, x, y + h }, e = { x + w, y, r.right, y + h };
    FillRect(dc, &a, b); FillRect(dc, &c, b); FillRect(dc, &d, b); FillRect(dc, &e, b);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, x, y, w, h, 0, 0, FBW, FBH, last_px, &bi, DIB_RGB_COLORS, SRCCOPY);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_CLOSE: g_quit = 1; return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if (m == WM_SYSKEYDOWN && w == VK_F4) break;
            if (!(l & (1 << 30))) key_ev(map_key(w), 1);
            return 0;
        case WM_KEYUP: case WM_SYSKEYUP: key_ev(map_key(w), 0); return 0;
        case WM_LBUTTONDOWN: SetCapture(h); key_ev(K_MB1, 1); return 0;
        case WM_LBUTTONUP: ReleaseCapture(); key_ev(K_MB1, 0); return 0;
        case WM_RBUTTONDOWN: key_ev(K_MB2, 1); return 0;
        case WM_RBUTTONUP: key_ev(K_MB2, 0); return 0;
        case WM_MOUSEWHEEL: g_wheel = GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1; return 0;
        case WM_ACTIVATE: g_active = LOWORD(w) != WA_INACTIVE; if (!g_active) keys_clear(); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); paint(dc); EndPaint(h, &p); return 0; }
        case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){ 660, 400 }; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
int plat_open(int w, int h) {
    HMODULE u = GetModuleHandleW(L"user32.dll");
    BOOL (WINAPI *aware)(void) = (BOOL (WINAPI *)(void))(void *)GetProcAddress(u, "SetProcessDPIAware");
    if (aware) aware();
    /* Saves live in %APPDATA%\IronMeridian; working from there avoids narrow-path trouble. */
    wchar_t p[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"APPDATA", p, MAX_PATH - 20);
    if (n && n < MAX_PATH - 20) { wcscat(p, L"\\IronMeridian"); CreateDirectoryW(p, NULL); SetCurrentDirectoryW(p); }
    HINSTANCE in = GetModuleHandleW(NULL);
    WNDCLASSW c = { 0 };
    c.lpfnWndProc = proc; c.hInstance = in; c.lpszClassName = L"IronMeridian"; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hIcon = LoadIconW(in, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&c)) exit(1);
    RECT s; SystemParametersInfoW(SPI_GETWORKAREA, 0, &s, 0);
    int k = 1; while ((k + 1) * w + 20 <= s.right - s.left && (k + 1) * h + 50 <= s.bottom - s.top) k++;
    RECT r = { 0, 0, w * k, h * k }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    wnd = CreateWindowExW(0, L"IronMeridian", L"Iron Meridian", WS_OVERLAPPEDWINDOW, s.left + (s.right - s.left - ww) / 2, s.top + (s.bottom - s.top - wh) / 2, ww, wh, NULL, NULL, in, NULL);
    if (!wnd) exit(1);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = FBW; bi.bmiHeader.biHeight = -FBH; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    ShowWindow(wnd, SW_SHOW); SetForegroundWindow(wnd);
    WAVEFORMATEX f = { WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0 };
    if (waveOutOpen(&wo, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) wo = NULL;
    for (int i = 0; wo && i < NB; i++) { hdr[i].lpData = (LPSTR)abuf[i]; hdr[i].dwBufferLength = BL * 2; waveOutPrepareHeader(wo, &hdr[i], sizeof hdr[i]); hdr[i].dwFlags |= WHDR_DONE; }
    timeBeginPeriod(1); QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&next_t);
    return 0;
}
void plat_toggle_full(void) {
    DWORD st = GetWindowLongW(wnd, GWL_STYLE);
    if (st & WS_OVERLAPPEDWINDOW) {
        MONITORINFO mi = { sizeof mi };
        if (GetWindowPlacement(wnd, &old) && GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongW(wnd, GWL_STYLE, st & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(wnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    } else {
        SetWindowLongW(wnd, GWL_STYLE, st | WS_OVERLAPPEDWINDOW); SetWindowPlacement(wnd, &old);
        SetWindowPos(wnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}
int plat_poll(int32_t *k, size_t n) {
    MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    POINT p; RECT r; GetClientRect(wnd, &r);
    if (GetCursorPos(&p) && ScreenToClient(wnd, &p) && r.right > 0 && r.bottom > 0) {
        set_mouse(p.x, p.y, r.right, r.bottom);
        if (!g_active || !PtInRect(&r, p)) mouse_out();
    }
    fill_input(k, n);
    LARGE_INTEGER now; next_t.QuadPart += freq.QuadPart / 60; QueryPerformanceCounter(&now);
    if (next_t.QuadPart < now.QuadPart - freq.QuadPart / 10) next_t = now;
    while (now.QuadPart < next_t.QuadPart) {
        LONGLONG ms = (next_t.QuadPart - now.QuadPart) * 1000 / freq.QuadPart;
        Sleep(ms > 1 ? (DWORD)(ms - 1) : 0); QueryPerformanceCounter(&now);
    }
    return g_quit || frame_cap();
}
void plat_present(const uint32_t *p) { memcpy(last_px, p, sizeof last_px); HDC dc = GetDC(wnd); paint(dc); ReleaseDC(wnd, dc); }
int plat_audio_need(void) {
    if (!wo) return 0;
    int busy = 0; for (int i = 0; i < NB; i++) if (!(hdr[i].dwFlags & WHDR_DONE)) busy++;
    return busy < NB - 1 ? BL : 0;
}
void plat_audio_push(const int16_t *p, size_t n) {
    if (!wo || n != BL || !(hdr[g_cur].dwFlags & WHDR_DONE)) return;
    memcpy(abuf[g_cur], p, BL * 2); hdr[g_cur].dwFlags &= ~WHDR_DONE;
    if (waveOutWrite(wo, &hdr[g_cur], sizeof hdr[g_cur]) != MMSYSERR_NOERROR) hdr[g_cur].dwFlags |= WHDR_DONE;
    g_cur = (g_cur + 1) % NB;
}
uint32_t plat_seed(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (uint32_t)t.QuadPart ^ GetTickCount(); }
int plat_save(const int32_t *d, size_t n) { return getenv("IRON_BOT") ? 1 : save_file("save.dat", d, n); }
int plat_load(int32_t *d, size_t n) { return load_file("save.dat", d, n); }
int plat_bot(void) { const char *s = getenv("IRON_BOT"); return s ? atoi(s) : 0; }
void plat_note(int t, int a, int b) { (void)t; (void)a; (void)b; }
