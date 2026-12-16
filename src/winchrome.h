/*
 * winchrome.h - Build 4074 Jade/Aero title bar glass reflection & milky-jade recessed caption strip
 * for third-party Win32 windows (pure user-mode, zero DLL injection), matching frame.c's 4074 palette.
 * Controlled by registry DWORD "JadeChromeOverlay" (default 1).
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

static HWND g_chrome_wnd;
static HWND g_chrome_target;
static BOOL g_chrome_zoomed;
static Canvas g_chrome_cv;
static RECT g_chrome_rc;
static int g_chrome_hot, g_chrome_down; /* 1=min, 2=max, 3=close */

static BOOL chrome_eligible(HWND h)
{
    if (!h || !IsWindow(h) || !IsWindowVisible(h) || IsIconic(h)) return FALSE;
    if (h == g_tb || h == g_sm || h == g_sb || h == g_wm || h == g_chrome_wnd) return FALSE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid || pid == GetCurrentProcessId()) return FALSE;
    wchar_t cls[64] = {0};
    GetClassNameW(h, cls, 64);
    /* Skip UWP/WinUI, shell/system windows, & custom-tab titlebars */
    if (!_wcsicmp(cls, L"CASCADIA_HOSTING_WINDOW_CLASS") || !_wcsicmp(cls, L"ApplicationFrameWindow") ||
        !_wcsicmp(cls, L"Notepad") || !_wcsicmp(cls, L"CabinetWClass") ||
        !_wcsicmp(cls, L"Chrome_WidgetWin_1") || !_wcsicmp(cls, L"MozillaWindowClass") ||
        !_wcsicmp(cls, L"Progman") || !_wcsicmp(cls, L"WorkerW") ||
        !_wcsicmp(cls, L"Shell_TrayWnd") || !_wcsicmp(cls, L"Shell_SecondaryTrayWnd") ||
        !_wcsicmp(cls, L"TaskManagerWindow")) return FALSE;
    LONG style = GetWindowLongW(h, GWL_STYLE);
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if ((style & WS_CAPTION) != WS_CAPTION || (style & WS_CHILD)) return FALSE;
    if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return FALSE;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(h, 14 /* DWMWA_CLOAKED */, &cloaked, sizeof(cloaked))) && cloaked) return FALSE;
    RECT r = {0};
    if (FAILED(DwmGetWindowAttribute(h, 9 /* DWMWA_EXTENDED_FRAME_BOUNDS */, &r, sizeof(r))))
        GetWindowRect(h, &r);
    int w = r.right - r.left, hh = r.bottom - r.top;
    if (w < S(220) || hh < S(100)) return FALSE;
    MONITORINFO mi = { .cbSize = sizeof(mi) };
    if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) {
        if (r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top &&
            r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom) return FALSE;
    }
    return TRUE;
}

static RECT chrome_btn_rect(int w, int which)
{
    int right = w - S(6);
    int y = S(1);
    int wclose = S(44), wmax = S(36), wmin = S(36), sep = max(1, S(1));
    int xclose = right - wclose;
    int xmax = xclose - sep - wmax;
    int xmin = xmax - sep - wmin;
    RECT r = { 0, y, 0, y + S(19) };
    if (which == 1) { r.left = xmin; r.right = xmin + wmin; }
    else if (which == 2) { r.left = xmax; r.right = xmax + wmax; }
    else if (which == 3) { r.left = xclose; r.right = xclose + wclose; }
    else { r.left = xmin - S(1); r.right = right + S(1); r.bottom += S(1); }
    return r;
}

static int chrome_hit(int x, int y)
{
    int w = g_chrome_rc.right - g_chrome_rc.left;
    for (int k = 1; k <= 3; k++) {
        RECT r = chrome_btn_rect(w, k);
        r.bottom += S(3);
        if (pt_in(&r, x, y)) return k;
    }
    return 0;
}

static void chrome_paint(void)
{
    if (!g_chrome_wnd || !g_chrome_target) return;
    int w = g_chrome_rc.right - g_chrome_rc.left;
    int h = g_chrome_rc.bottom - g_chrome_rc.top;
    if (w < S(160) || h < S(20)) return;
    if (!canvas_make(&g_chrome_cv, w, h)) return;
    Canvas *c = &g_chrome_cv;
    canvas_clear(c);

    BOOL zoomed = IsZoomed(g_chrome_target);
    LONG tstyle = GetWindowLongW(g_chrome_target, GWL_STYLE);
    BOOL has_min = (tstyle & WS_MINIMIZEBOX) != 0;
    BOOL has_max = (tstyle & WS_MAXIMIZEBOX) != 0;

    /* Subtle Build 4074 diagonal glass reflection streaks along the top strip */
    double inv_w = 1.0 / (double)max(1, w);
    double streak_mul = zoomed ? 0.45 : 1.0;
    for (int y = 0; y < h; y++) {
        double fy = (double)y / (double)h;
        double fade = (1.0 - fy) * 0.85 * streak_mul;
        for (int x = 0; x < w - S(130); x++) {
            double diag = (double)(x + y * 2) * inv_w;
            double d1 = (diag - 0.18) * 14.0;
            double d2 = (diag - 0.31) * 20.0;
            double d3 = (diag - 0.62) * 16.0;
            double al = (exp(-d1 * d1) * 0.22 + exp(-d2 * d2) * 0.14 + exp(-d3 * d3) * 0.11) * fade;
            if (al > 0.008) {
                plot_cov(c, x, y, 0xE0F4FFu | ((uint32_t)(min(1.0, al) * 255) << 24), 1.0);
            }
        }
    }
    /* Crisp top aqua-white jewel highlight line (matches frame.c) */
    fill_rect(c, S(4), 0, w - S(8), 1, zoomed ? 0x66FFFFFF : 0xCCFFFFFF);
    if (!zoomed) fill_rect(c, S(4), 1, w - S(8), 1, 0x48C4FAE4);

    /* Authentic Build 4074 milky-jade (or maximized dark glass) recessed caption strip */
    RECT all = chrome_btn_rect(w, 0);
    int bx = all.left, by = all.top, bw = all.right - all.left, bh = all.bottom - all.top;
    if (zoomed) {
        static const Stop dm[] = {
            { 0, 0xFFD0D2D4 }, { 100, 0xFFA4A6A9 }, { 460, 0xFF727478 },
            { 461, 0xFF36383D }, { 845, 0xFF3E4046 }, { 1000, 0xFF74767C }
        };
        fill_rrect_fn(c, bx, by, bw, bh, 0, 0, S(3), S(3), rowc_vgrad, &(VGradCtx){ dm, 6, bh });
        fill_rect(c, bx, by, 1, bh - S(2), 0xFF282A2E);
        fill_rect(c, bx + bw - 1, by, 1, bh - S(2), 0xFF282A2E);
        fill_rect(c, bx + S(2), by + bh - 1, bw - S(4), 1, 0xFF282A2E);
    } else {
        fill_rrect_fn(c, bx, by, bw, bh, 0, 0, S(3), S(3), rowc_solid, &(uint32_t){ 0xA89AB6B8 });
        static const Stop gl[] = {
            { 0, 0xDCFFFFFF }, { 120, 0xB0FFFFFF }, { 460, 0x58FFFFFF },
            { 461, 0x08FFFFFF }, { 845, 0x20FFFFFF }, { 1000, 0x72FFFFFF }
        };
        fill_rrect_fn(c, bx, by, bw, bh, 0, 0, S(3), S(3), rowc_vgrad, &(VGradCtx){ gl, 6, bh });
        fill_rect(c, bx, by, 1, bh - S(2), 0x52000000);
        fill_rect(c, bx + bw - 1, by, 1, bh - S(2), 0x52000000);
        fill_rect(c, bx + S(2), by + bh - 1, bw - S(4), 1, 0x52000000);
        fill_rect(c, bx - 1, by, 1, bh - S(2), 0xCCFFFFFF);
        fill_rect(c, bx + bw, by, 1, bh - S(2), 0xCCFFFFFF);
        fill_rect(c, bx + S(2), by + bh, bw - S(4), 1, 0xCCFFFFFF);
    }

    for (int k = 1; k <= 3; k++) {
        RECT r = chrome_btn_rect(w, k);
        int kw = r.right - r.left, kh = r.bottom - r.top;
        BOOL en = (k == 3) || (k == 1 ? has_min : has_max);
        BOOL hot = en && (g_chrome_hot == k), dn = en && (g_chrome_down == k && hot);
        if (dn) {
            fill_rect(c, r.left, r.top, kw, kh, 0x38000000);
        } else if (hot && k == 3) {
            static const Stop cs[] = { { 0, 0xFFEF9A84 }, { 550, 0xFFD0472F }, { 1000, 0xFFB8321D } };
            fill_rrect_fn(c, r.left, r.top, kw, kh, 0, 0, S(2), 0, rowc_vgrad, &(VGradCtx){ cs, 3, kh });
        } else if (hot) {
            static const Stop hs[] = { { 0, 0x9AD8F6FF }, { 1000, 0x4888D4F5 } };
            static const Stop hsm[] = { { 0, 0x80FFFFFF }, { 1000, 0x33FFFFFF } };
            fill_vgrad(c, r.left, r.top, kw, kh, zoomed ? hsm : hs, 2);
        }
        static const Stop hi[] = { { 0, 0x8CFFFFFF }, { 1000, 0x2EFFFFFF } };
        fill_vgrad(c, r.left, r.top + S(1), 1, kh - S(2), hi, 2);
        fill_vgrad(c, r.right - 1, r.top + S(1), 1, kh - S(2), hi, 2);
        if (k > 1) fill_rect(c, r.left - 1, r.top, 1, kh, zoomed ? 0xFF282A2E : 0x4D000000);
        int gx = r.left + (kw - S(9)) / 2;
        int gy = r.top + (kh - (k == 3 ? S(8) : S(5))) / 2;
        cap_glyph(c, k, gx, gy, en ? 0xFFFFFFFF : 0x70FFFFFF, en ? (zoomed ? 0x60000000 : 0x40000000) : 0);
    }
    layered_update(g_chrome_wnd, c, g_chrome_rc.left, g_chrome_rc.top, 255);
}

static void chrome_hide(void)
{
    g_chrome_target = NULL;
    g_chrome_hot = g_chrome_down = 0;
    if (g_chrome_wnd && IsWindowVisible(g_chrome_wnd)) ShowWindow(g_chrome_wnd, SW_HIDE);
}

static void chrome_destroy(void)
{
    chrome_hide();
    if (g_chrome_wnd) { DestroyWindow(g_chrome_wnd); g_chrome_wnd = NULL; }
    canvas_free(&g_chrome_cv);
}

static void chrome_sync(void)
{
    if (g_demo || !g_chrome_wnd || !reg_dword(L"JadeChromeOverlay", 1) ||
        g_fullscreen || g_sm_open || g_sw_open || menus_open()) {
        chrome_hide();
        return;
    }
    HWND fg = GetForegroundWindow();
    if (!chrome_eligible(fg)) {
        chrome_hide();
        return;
    }
    RECT r = {0};
    if (FAILED(DwmGetWindowAttribute(fg, 9 /* DWMWA_EXTENDED_FRAME_BOUNDS */, &r, sizeof(r))))
        GetWindowRect(fg, &r);
    int bar_h = S(26);
    RECT bar = { r.left, r.top, r.right, r.top + bar_h };
    MONITORINFO mi = { .cbSize = sizeof(mi) };
    if (GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi)) {
        if (bar.left < mi.rcWork.left) bar.left = mi.rcWork.left;
        if (bar.right > mi.rcWork.right) bar.right = mi.rcWork.right;
        if (g_sidebar_on && g_sb_on_primary) {
            int sb_l = g_sbv.x, sb_r = g_sbv.x + g_sbv.w;
            if (sb_l > mi.rcWork.left && bar.right > sb_l && bar.left < sb_l) bar.right = sb_l;
            else if (sb_l <= mi.rcWork.left && bar.left < sb_r && bar.right > sb_r) bar.left = sb_r;
        }
    }
    if (bar.right - bar.left < S(200)) { chrome_hide(); return; }
    BOOL zoomed = IsZoomed(fg);
    BOOL changed = (fg != g_chrome_target) || (zoomed != g_chrome_zoomed) || memcmp(&bar, &g_chrome_rc, sizeof(RECT)) != 0;
    g_chrome_target = fg;
    g_chrome_zoomed = zoomed;
    g_chrome_rc = bar;
    if (changed || !IsWindowVisible(g_chrome_wnd)) {
        SetWindowPos(g_chrome_wnd, HWND_TOPMOST, bar.left, bar.top,
                     bar.right - bar.left, bar.bottom - bar.top,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        chrome_paint();
    }
}

static LRESULT CALLBACK chrome_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &pt);
        return chrome_hit(pt.x, pt.y) ? HTCLIENT : HTTRANSPARENT;
    }
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        int hit = chrome_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != g_chrome_hot) { g_chrome_hot = hit; chrome_paint(); }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_chrome_hot) { g_chrome_hot = 0; chrome_paint(); }
        return 0;
    case WM_LBUTTONDOWN: {
        int hit = chrome_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit) { g_chrome_down = hit; SetCapture(h); chrome_paint(); }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (g_chrome_down) { g_chrome_down = 0; chrome_paint(); }
        return 0;
    case WM_LBUTTONUP: {
        if (!g_chrome_down) return 0;
        int was = g_chrome_down;
        g_chrome_down = 0;
        ReleaseCapture();
        int hit = chrome_hit((short)LOWORD(lp), (short)HIWORD(lp));
        chrome_paint();
        if (hit == was && g_chrome_target && IsWindow(g_chrome_target)) {
            LONG ts = GetWindowLongW(g_chrome_target, GWL_STYLE);
            if (hit == 1 && (ts & WS_MINIMIZEBOX)) PostMessageW(g_chrome_target, WM_SYSCOMMAND, SC_MINIMIZE, 0);
            else if (hit == 2 && (ts & WS_MAXIMIZEBOX)) PostMessageW(g_chrome_target, WM_SYSCOMMAND, IsZoomed(g_chrome_target) ? SC_RESTORE : SC_MAXIMIZE, 0);
            else if (hit == 3) PostMessageW(g_chrome_target, WM_SYSCOMMAND, SC_CLOSE, 0);
        }
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}
