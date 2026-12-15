/*
 * aurora_live.h - Animated Build 4074 Aurora wallpaper layer (WorkerW) & full-screen screensaver preview.
 * Renders smooth cyan-emerald-blue flowing Aurora light bands at 240x135 and upscales with HALFTONE,
 * throttling frame rate automatically when idle or covered so CPU stays minimal.
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

static HWND g_aurora_wnd;
static BOOL g_aurora_preview;
static HBITMAP g_aurora_bmp;
static DWORD *g_aurora_px;
static double g_aurora_phase;
#define AURORA_W 240
#define AURORA_H 135
#define T_AURORA 71

static BOOL CALLBACK aurora_find_workerw(HWND top, LPARAM lp)
{
    HWND defv = FindWindowExW(top, NULL, L"SHELLDLL_DefView", NULL);
    if (defv) {
        *(HWND *)lp = FindWindowExW(NULL, top, L"WorkerW", NULL);
        return FALSE;
    }
    return TRUE;
}

static void aurora_render_frame(double ph)
{
    if (!g_aurora_px) return;
    for (int y = 0; y < AURORA_H; y++) {
        double ny = (double)y / (double)(AURORA_H - 1);
        /* Authentic Build 4074 purple-violet sky + blazing lavender-white horizon at ny=0.84 */
        double horiz = exp(-pow((ny - 0.84) * 14.0, 2.0));
        double lower = ny > 0.84 ? exp(-pow((ny - 0.84) * 4.5, 2.0)) : 0.0;
        double baseR = 26.0 + 78.0 * pow(ny, 1.8) + 195.0 * horiz + 75.0 * lower;
        double baseG = 12.0 + 36.0 * pow(ny, 2.1) + 185.0 * horiz + 58.0 * lower;
        double baseB = 96.0 + 96.0 * pow(ny, 1.3) + 170.0 * horiz + 80.0 * lower;
        for (int x = 0; x < AURORA_W; x++) {
            double nx = (double)x / (double)(AURORA_W - 1);
            /* Sweeping vertical cyan-white light curtains along left and right edges (Build 4074 Aurora) */
            double l1 = exp(-pow((nx - (0.095 + 0.025 * ny + 0.015 * sin(ph + ny * 2.2))) * 34.0, 2.0));
            double l2 = exp(-pow((nx - (0.135 - 0.018 * ny + 0.012 * cos(ph * 0.8 + ny * 1.8))) * 44.0, 2.0));
            double r1 = exp(-pow((nx - (0.835 + 0.045 * ny + 0.014 * sin(ph * 0.9 - ny * 2.0))) * 36.0, 2.0));
            double r2 = exp(-pow((nx - (0.945 - 0.035 * ny + 0.016 * cos(ph * 0.7 + ny * 2.4))) * 28.0, 2.0));
            double beamL = (l1 * 0.85 + l2 * 0.65) * (0.45 + 0.55 * (1.0 - fabs(ny - 0.55)));
            double beamR = (r1 * 0.80 + r2 * 0.95) * (0.45 + 0.55 * (1.0 - fabs(ny - 0.50)));
            double beam = beamL + beamR;
            int r = (int)(baseR + 125.0 * beam + 70.0 * beam * beam);
            int g = (int)(baseG + 195.0 * beam + 60.0 * beam * beam);
            int b = (int)(baseB + 235.0 * beam + 40.0 * beam * beam);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            g_aurora_px[y * AURORA_W + x] = (0xFFu << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
        }
    }
}

static void aurora_ensure_bitmap(void)
{
    if (g_aurora_bmp) return;
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = AURORA_W;
    bi.bmiHeader.biHeight = -AURORA_H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    g_aurora_bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void **)&g_aurora_px, NULL, 0);
}

static void aurora_stop(void)
{
    if (g_aurora_wnd) {
        KillTimer(g_aurora_wnd, T_AURORA);
        DestroyWindow(g_aurora_wnd);
        g_aurora_wnd = NULL;
    }
    g_aurora_preview = FALSE;
}

static void aurora_destroy(void)
{
    aurora_stop();
    if (g_aurora_bmp) {
        DeleteObject(g_aurora_bmp);
        g_aurora_bmp = NULL;
        g_aurora_px = NULL;
    }
}

static void aurora_resize(void)
{
    if (!g_aurora_wnd || g_aurora_preview) return;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    HWND par = GetParent(g_aurora_wnd);
    RECT wrc;
    if (par && GetClientRect(par, &wrc) && wrc.right > 0 && wrc.bottom > 0) {
        sw = wrc.right; sh = wrc.bottom;
    }
    SetWindowPos(g_aurora_wnd, NULL, 0, 0, sw, sh, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(g_aurora_wnd, NULL, FALSE);
}

static BOOL g_aurora_slow;

static LRESULT CALLBACK aurora_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        if (g_aurora_bmp) {
            HDC sdc = CreateCompatibleDC(dc);
            HGDIOBJ ob = SelectObject(sdc, g_aurora_bmp);
            SetStretchBltMode(dc, HALFTONE);
            SetBrushOrgEx(dc, 0, 0, NULL);
            StretchBlt(dc, 0, 0, rc.right, rc.bottom, sdc, 0, 0, AURORA_W, AURORA_H, SRCCOPY);
            SelectObject(sdc, ob);
            DeleteDC(sdc);
        }
        if (g_aurora_preview) {
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(230, 248, 255));
            HFONT f = font(18, FW_NORMAL);
            HGDIOBJ of = SelectObject(dc, f);
            RECT tr = { 0, rc.bottom - S(58), rc.right, rc.bottom - S(22) };
            DrawTextW(dc, ui_zh ? L"Longhorn 4074 动态极光预览 · 单击或按 Esc 退出"
                                : L"Longhorn 4074 Live Aurora Preview \x00B7 Click or press Esc to exit",
                      -1, &tr, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
            SelectObject(dc, of);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wp == T_AURORA) {
            /* Throttle frame rate automatically when not in preview and a window is maximized */
            BOOL slow = !g_aurora_preview && g_maxmode;
            g_aurora_phase += slow ? 0.025 : 0.055;
            aurora_render_frame(g_aurora_phase);
            InvalidateRect(h, NULL, FALSE);
            if (slow != g_aurora_slow) {
                g_aurora_slow = slow;
                SetTimer(h, T_AURORA, slow ? 250 : 50, NULL);
            }
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && g_aurora_preview) aurora_stop();
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_KEYDOWN:
        if (g_aurora_preview) aurora_stop();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void aurora_start(BOOL preview)
{
    if (!preview && g_aurora_wnd && !g_aurora_preview && IsWindow(g_aurora_wnd)) {
        aurora_resize();
        return;
    }
    aurora_stop();
    aurora_ensure_bitmap();
    if (!g_aurora_bmp) return;
    static BOOL reg;
    if (!reg) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = aurora_proc;
        wc.hInstance = g_inst;
        wc.lpszClassName = L"LonghornAuroraLive";
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        RegisterClassW(&wc);
        reg = TRUE;
    }
    g_aurora_preview = preview;
    g_aurora_slow = FALSE;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (preview) {
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw < 320 || vh < 200) { vx = 0; vy = 0; vw = sw; vh = sh; }
        g_aurora_wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"LonghornAuroraLive", L"Longhorn Aurora",
            WS_POPUP | WS_VISIBLE, vx, vy, vw, vh, NULL, NULL, g_inst, NULL);
        if (g_aurora_wnd) { force_foreground(g_aurora_wnd); SetFocus(g_aurora_wnd); }
    } else {
        /* Attach behind desktop icons via Progman -> WorkerW (with Win11 24H2 fallback) */
        HWND progman = FindWindowW(L"Progman", NULL);
        DWORD_PTR res = 0;
        if (progman) SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &res);
        HWND workerw = NULL;
        EnumWindows(aurora_find_workerw, (LPARAM)&workerw);
        if (!workerw && progman) workerw = FindWindowExW(progman, NULL, L"WorkerW", NULL);
        if (!workerw) return;
        RECT wrc;
        if (GetClientRect(workerw, &wrc) && wrc.right > 0 && wrc.bottom > 0) {
            sw = wrc.right; sh = wrc.bottom;
        }
        g_aurora_wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"LonghornAuroraLive", L"",
            WS_CHILD | WS_VISIBLE, 0, 0, sw, sh, workerw, NULL, g_inst, NULL);
    }
    if (g_aurora_wnd) {
        aurora_render_frame(g_aurora_phase);
        InvalidateRect(g_aurora_wnd, NULL, FALSE);
        SetTimer(g_aurora_wnd, T_AURORA, 50, NULL);
    }
}
