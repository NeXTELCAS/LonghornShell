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
        for (int x = 0; x < AURORA_W; x++) {
            double nx = (double)x / (double)(AURORA_W - 1);
            double w1 = sin(nx * 4.2 + ny * 1.9 + ph) * 0.5 + 0.5;
            double w2 = sin(nx * 7.6 - ny * 2.8 - ph * 0.72 + 1.4) * 0.5 + 0.5;
            double ribbon = exp(-pow((ny - 0.44 - 0.12 * sin(nx * 3.1 + ph * 0.6)) * 4.5, 2.0));
            double ribbon2 = exp(-pow((ny - 0.58 - 0.09 * cos(nx * 4.4 - ph * 0.5)) * 5.2, 2.0));
            double glow = ribbon * (0.55 + 0.45 * w1) + ribbon2 * (0.45 + 0.35 * w2);
            int r = (int)(8 + 26 * glow + 18 * ribbon2 * w2);
            int g = (int)(28 + 132 * glow + 42 * (1.0 - ny) * w1);
            int b = (int)(58 + 158 * glow + 54 * (1.0 - ny));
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
            SetTimer(h, T_AURORA, slow ? 250 : 50, NULL);
        }
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_KEYDOWN:
        if (g_aurora_preview) aurora_stop();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void aurora_start(BOOL preview)
{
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
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (preview) {
        g_aurora_wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"LonghornAuroraLive", L"Longhorn Aurora",
            WS_POPUP | WS_VISIBLE, 0, 0, sw, sh, NULL, NULL, g_inst, NULL);
        if (g_aurora_wnd) { force_foreground(g_aurora_wnd); SetFocus(g_aurora_wnd); }
    } else {
        /* Attach behind desktop icons via Progman -> WorkerW */
        HWND progman = FindWindowW(L"Progman", NULL);
        DWORD_PTR res = 0;
        if (progman) SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &res);
        HWND workerw = NULL;
        EnumWindows(aurora_find_workerw, (LPARAM)&workerw);
        if (!workerw) return;
        g_aurora_wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"LonghornAuroraLive", L"",
            WS_CHILD | WS_VISIBLE, 0, 0, sw, sh, workerw, NULL, g_inst, NULL);
    }
    if (g_aurora_wnd) {
        aurora_render_frame(g_aurora_phase);
        InvalidateRect(g_aurora_wnd, NULL, FALSE);
        SetTimer(g_aurora_wnd, T_AURORA, 50, NULL);
    }
}
