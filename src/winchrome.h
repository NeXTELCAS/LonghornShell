/*
 * winchrome.h - Build 4074 Jade/Aero title bar glass reflection & 3D caption button overlay
 * for third-party windows (pure user-mode, zero DLL injection).
 * Controlled by registry DWORD "JadeChromeOverlay" (default 0 or user-enabled in Tab 1).
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

static HWND g_chrome_wnd;
static HWND g_chrome_target;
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
    /* Skip fullscreen apps */
    MONITORINFO mi = { .cbSize = sizeof(mi) };
    if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) {
        if (r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top &&
            r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom) return FALSE;
    }
    return TRUE;
}

static RECT chrome_btn_rect(int w, int which)
{
    int right = w - S(4);
    int y = S(1);
    int wclose = S(46), wmax = S(42), wmin = S(42), sep = max(1, S(1));
    int xclose = right - wclose;
    int xmax = xclose - sep - wmax;
    int xmin = xmax - sep - wmin;
    RECT r = { 0, y, 0, y + S(22) };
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

    /* Subtle Build 4074 diagonal glass reflection streaks along the top strip */
    for (int y = 0; y < h; y++) {
        double fy = (double)y / (double)h;
        double fade = (1.0 - fy) * 0.85;
        for (int x = 0; x < w - S(110); x++) {
            double diag = (double)(x + y * 2) / (double)max(1, w);
            double s1 = exp(-pow((diag - 0.18) * 14.0, 2.0)) * 0.22;
            double s2 = exp(-pow((diag - 0.31) * 20.0, 2.0)) * 0.14;
            double s3 = exp(-pow((diag - 0.62) * 16.0, 2.0)) * 0.11;
            double al = (s1 + s2 + s3) * fade;
            if (al > 0.008) {
                plot_cov(c, x, y, 0xE0F4FFu | ((uint32_t)(min(1.0, al) * 255) << 24), 1.0);
            }
        }
    }
    /* Crisp top aqua-white jewel highlight line */
    fill_rect(c, S(4), 0, w - S(8), 1, 0x88FFFFFF);
    fill_rect(c, S(4), 1, w - S(8), 1, 0x40A8F4E8);

    /* Build 4074 3D recessed Jade caption button strip at top-right */
    RECT all = chrome_btn_rect(w, 0);
    int bx = all.left, by = all.top, bw = all.right - all.left, bh = all.bottom - all.top;
    fill_rrect_fn(c, bx, by, bw, bh, 0, 0, S(3), S(3), rowc_solid, &(uint32_t){ 0xCC1E2C34 });
    static const Stop gl[] = {
        { 0, 0xDDFFFFFF }, { 120, 0xA8FFFFFF }, { 480, 0x50FFFFFF },
        { 481, 0x08FFFFFF }, { 860, 0x22FFFFFF }, { 1000, 0x70FFFFFF }
    };
    fill_rrect_fn(c, bx, by, bw, bh, 0, 0, S(3), S(3), rowc_vgrad, &(VGradCtx){ gl, 6, bh });
    stroke_rrect(c, bx, by, bw, bh, S(3), 0x80000000);

    for (int k = 1; k <= 3; k++) {
        RECT r = chrome_btn_rect(w, k);
        int kw = r.right - r.left, kh = r.bottom - r.top;
        BOOL hot = (g_chrome_hot == k), dn = (g_chrome_down == k && hot);
        if (dn) {
            fill_rect(c, r.left, r.top, kw, kh, 0x50000000);
        } else if (hot && k == 3) {
            static const Stop cs[] = { { 0, 0xFFF29A82 }, { 520, 0xFFD6452E }, { 1000, 0xFFA82414 } };
            fill_vgrad(c, r.left, r.top, kw, kh, cs, 3);
        } else if (hot) {
            static const Stop hs[] = { { 0, 0xB8FFFFFF }, { 1000, 0x489CE8F8 } };
            fill_vgrad(c, r.left, r.top, kw, kh, hs, 2);
        }
        if (k > 1) fill_rect(c, r.left - 1, r.top, 1, kh, 0x60000000);
        int gx = r.left + (kw - S(9)) / 2;
        int gy = r.top + (kh - S(9)) / 2;
        cap_glyph(c, k, gx, gy, 0xFFFFFFFF, 0x55000000);
    }
    layered_update(g_chrome_wnd, c, g_chrome_rc.left, g_chrome_rc.top, 255);
}

static void chrome_hide(void)
{
    g_chrome_target = NULL;
    g_chrome_hot = g_chrome_down = 0;
    if (g_chrome_wnd && IsWindowVisible(g_chrome_wnd)) ShowWindow(g_chrome_wnd, SW_HIDE);
}

static void chrome_sync(void)
{
    if (g_demo || !g_chrome_wnd || !reg_dword(L"JadeChromeOverlay", 1) || g_fullscreen) {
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
    if (bar.right - bar.left < S(200)) { chrome_hide(); return; }
    BOOL changed = (fg != g_chrome_target) || memcmp(&bar, &g_chrome_rc, sizeof(RECT)) != 0;
    g_chrome_target = fg;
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
        /* Only the 3 caption buttons intercept mouse; the reflection strip is 100% click-through! */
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
    case WM_LBUTTONUP: {
        if (!g_chrome_down) return 0;
        int was = g_chrome_down;
        g_chrome_down = 0;
        ReleaseCapture();
        int hit = chrome_hit((short)LOWORD(lp), (short)HIWORD(lp));
        chrome_paint();
        if (hit == was && g_chrome_target && IsWindow(g_chrome_target)) {
            if (hit == 1) PostMessageW(g_chrome_target, WM_SYSCOMMAND, SC_MINIMIZE, 0);
            else if (hit == 2) PostMessageW(g_chrome_target, WM_SYSCOMMAND, IsZoomed(g_chrome_target) ? SC_RESTORE : SC_MAXIMIZE, 0);
            else if (hit == 3) PostMessageW(g_chrome_target, WM_SYSCOMMAND, SC_CLOSE, 0);
        }
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}
