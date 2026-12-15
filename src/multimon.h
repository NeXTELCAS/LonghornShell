/*
 * multimon.h - Multi-monitor & per-monitor DPI support:
 * - Dynamic GetDpiForMonitor loader (per-monitor scaling)
 * - Sidebar monitor selector ("SidebarMonitor") & edge selector ("SidebarSide": 0=Right, 1=Left)
 * - Secondary-monitor Longhorn Jade taskbars ("MultiMonTaskbar", default 1)
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

typedef struct {
    HMONITOR hmon;
    RECT rc;
    RECT work;
    BOOL primary;
    UINT dpi;
    HWND sec_tb;
    Canvas cv;
    int hot;
} MonInfo;

static MonInfo g_mons[8];
static int g_nmons;

static UINT multimon_dpi(HMONITOR m)
{
    typedef HRESULT (WINAPI *GetDpiForMonitor_t)(HMONITOR, int, UINT *, UINT *);
    static GetDpiForMonitor_t fn;
    static BOOL looked;
    if (!looked) {
        looked = TRUE;
        HMODULE sh = LoadLibraryW(L"shcore.dll");
        fn = sh ? (GetDpiForMonitor_t)(void *)GetProcAddress(sh, "GetDpiForMonitor") : NULL;
    }
    UINT dx = 96, dy = 96;
    if (fn && m && SUCCEEDED(fn(m, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) && dy >= 96) return dy;
    return lh_dpi_system();
}

static BOOL CALLBACK multimon_enum_cb(HMONITOR hmon, HDC dc, LPRECT rc, LPARAM lp)
{
    (void)dc; (void)rc; (void)lp;
    if (g_nmons >= 8) return FALSE;
    MONITORINFO mi = { .cbSize = sizeof(mi) };
    if (!GetMonitorInfoW(hmon, &mi)) return TRUE;
    MonInfo *m = &g_mons[g_nmons++];
    memset(m, 0, sizeof(*m));
    m->hmon = hmon;
    m->rc = mi.rcMonitor;
    m->work = mi.rcWork;
    m->primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    m->dpi = multimon_dpi(hmon);
    m->hot = -1;
    return TRUE;
}

static void multimon_refresh(void)
{
    /* Preserve existing secondary taskbar handles across refresh */
    HWND old_tb[8] = {0};
    HMONITOR old_hm[8] = {0};
    Canvas old_cv[8] = {0};
    int old_n = g_nmons;
    for (int i = 0; i < old_n; i++) { old_tb[i] = g_mons[i].sec_tb; old_hm[i] = g_mons[i].hmon; old_cv[i] = g_mons[i].cv; }
    g_nmons = 0;
    EnumDisplayMonitors(NULL, NULL, multimon_enum_cb, 0);
    for (int i = 0; i < g_nmons; i++) {
        for (int j = 0; j < old_n; j++) {
            if (old_hm[j] == g_mons[i].hmon && old_tb[j]) {
                g_mons[i].sec_tb = old_tb[j];
                g_mons[i].cv = old_cv[j];
                old_tb[j] = NULL;
                break;
            }
        }
    }
    for (int j = 0; j < old_n; j++) {
        if (old_tb[j]) { DestroyWindow(old_tb[j]); canvas_free(&old_cv[j]); }
    }
}

static BOOL multimon_sidebar_rect(int sb_w, BOOL *on_left, RECT *out, BOOL *on_primary)
{
    multimon_refresh();
    BOOL left = reg_dword(L"SidebarSide", 0) != 0;
    int idx = (int)reg_dword(L"SidebarMonitor", 0);
    if (on_left) *on_left = left;
    const MonInfo *m = NULL;
    if (idx > 0 && idx <= g_nmons) m = &g_mons[idx - 1];
    if (!m) {
        for (int i = 0; i < g_nmons; i++) if (g_mons[i].primary) { m = &g_mons[i]; break; }
    }
    if (!m) {
        out->left = left ? 0 : g_scr_w - sb_w;
        out->top = 0;
        out->right = left ? sb_w : g_scr_w;
        out->bottom = g_scr_h;
        if (on_primary) *on_primary = TRUE;
        return TRUE;
    }
    out->top = m->rc.top;
    out->bottom = m->rc.bottom;
    if (left) { out->left = m->rc.left; out->right = m->rc.left + sb_w; }
    else { out->left = m->rc.right - sb_w; out->right = m->rc.right; }
    if (on_primary) *on_primary = m->primary;
    return TRUE;
}

/* --------------------------------------------------------------------------------------------
 * Secondary-monitor Longhorn Jade taskbar
 * -------------------------------------------------------------------------------------------- */
static int sec_tb_index(HWND h)
{
    for (int i = 0; i < g_nmons; i++) if (g_mons[i].sec_tb == h) return i;
    return -1;
}

static int ms_px(const MonInfo *m, double v) { return max(1, (int)(v * (m->dpi ? m->dpi : 96u) / 96.0 + 0.5)); }

static int sec_tb_hit_task(const MonInfo *m, int mx, int *out_slot)
{
    int W = m->rc.right - m->rc.left;
    int x = ms_px(m, 10), bw = ms_px(m, 150), gap = ms_px(m, 4), max_x = W - ms_px(m, 82);
    int shown = 0;
    for (int i = 0; i < g_ntasks && x + ms_px(m, 60) < max_x; i++) {
        if (!g_tasks[i].h || MonitorFromWindow(g_tasks[i].h, MONITOR_DEFAULTTONEAREST) != m->hmon) continue;
        int w = min(bw, max_x - x);
        if (mx >= x && mx < x + w) { if (out_slot) *out_slot = shown; return i; }
        x += w + gap;
        shown++;
    }
    if (out_slot) *out_slot = -1;
    return -1;
}

static void sec_tb_paint(int idx)
{
    if (idx < 0 || idx >= g_nmons) return;
    MonInfo *m = &g_mons[idx];
    if (!m->sec_tb || !IsWindowVisible(m->sec_tb)) return;
    int W = m->rc.right - m->rc.left;
    int H = max(24, ms_px(m, 30));
    if (W <= 0 || H <= 0) return;
    if (!canvas_make(&m->cv, W, H)) return;
    Canvas *c = &m->cv;
    canvas_clear(c);

    for (int j = 0; j < H; j++) {
        double yl = (j + 0.5) * 96.0 / (double)m->dpi;
        set_rect(c, 0, j, W, 1, band_at(TB_BANDS, 6, yl));
    }

    /* List tasks whose monitor matches this secondary display */
    int x = ms_px(m, 10), bw = ms_px(m, 150), gap = ms_px(m, 4), max_x = W - ms_px(m, 82);
    int pad3 = ms_px(m, 3), pad5 = ms_px(m, 5), pad6 = ms_px(m, 6), pad24 = ms_px(m, 24), isz = ms_px(m, 16);
    double r = 3.0 * m->dpi / 96.0;
    int shown = 0;
    HFONT mf = font_px(g_ui_font, ms_px(m, 11), FW_NORMAL, FALSE);
    for (int i = 0; i < g_ntasks && x + ms_px(m, 60) < max_x; i++) {
        if (!g_tasks[i].h || MonitorFromWindow(g_tasks[i].h, MONITOR_DEFAULTTONEAREST) != m->hmon) continue;
        int w = min(bw, max_x - x);
        BOOL act = (g_tasks[i].h == g_active);
        BOOL hot = (m->hot == shown);
        static const Stop nb[] = { { 0, 0x6BFFFFFF }, { 480, 0x33FFFFFF }, { 520, 0x1AFFFFFF }, { 1000, 0x38FFFFFF } };
        static const Stop hb[] = { { 0, 0x94FFFFFF }, { 480, 0x52FFFFFF }, { 520, 0x33FFFFFF }, { 1000, 0x52FFFFFF } };
        fill_rrect(c, x, pad3, w, H - pad3 * 2, r, act ? 0x4D78966E : (hot ? 0x4D96BE8C : 0x4096AA8C));
        fill_rrect_vgrad(c, x, pad3, w, H - pad3 * 2, r, hot ? hb : nb, 4);
        stroke_rrect(c, x, pad3, w, H - pad3 * 2, r, 0xB3FFFFFF);
        task_icon(&g_tasks[i]);
        if (g_tasks[i].icon.px) draw_img_at(c, &g_tasks[i].icon, x + pad5, (H - isz) / 2, isz, isz, 255);
        TextFx fx = { 0xE6000000, 1, 20, 0xFF000000, 0, 1, 0 };
        RECT tr = { x + pad24, pad3, x + w - pad6, H - pad3 };
        text_fx(c, mf, g_tasks[i].title, tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF, &fx);
        x += w + gap;
        shown++;
    }

    /* Right-side clock capsule */
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t tm[32];
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, tm, 32);
    int cw = ms_px(m, 74);
    fill_rect(c, W - cw, 1, cw, H - 1, 0x60051025);
    fill_rect(c, W - cw, pad3, 1, H - pad3 * 2, 0x66FFFFFF);
    text_at(c, mf, tm, W - cw + ms_px(m, 2), 0, cw - ms_px(m, 4), H, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF);

    layered_update(m->sec_tb, c, m->rc.left, m->rc.bottom - H, 255);
}

static void multimon_sync_taskbars(void)
{
    multimon_refresh();
    BOOL on = !g_demo && !g_fullscreen && cfg.hide_win_taskbar && reg_dword(L"MultiMonTaskbar", 1);
    for (int i = 0; i < g_nmons; i++) {
        MonInfo *m = &g_mons[i];
        if (m->primary || !on) {
            if (m->sec_tb && IsWindowVisible(m->sec_tb)) ShowWindow(m->sec_tb, SW_HIDE);
            continue;
        }
        int W = m->rc.right - m->rc.left;
        int H = max(24, (int)(30.0 * m->dpi / 96.0 + 0.5));
        if (!m->sec_tb) {
            DWORD ex = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE;
            m->sec_tb = CreateWindowExW(ex, L"LonghornSecTaskbar", L"", WS_POPUP,
                                        m->rc.left, m->rc.bottom - H, W, H, NULL, NULL, g_inst, NULL);
        }
        if (m->sec_tb) {
            SetWindowPos(m->sec_tb, HWND_TOPMOST, m->rc.left, m->rc.bottom - H, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            sec_tb_paint(i);
        }
    }
}

static void multimon_repaint_all(void)
{
    for (int i = 0; i < g_nmons; i++) if (!g_mons[i].primary && g_mons[i].sec_tb) sec_tb_paint(i);
}

static void multimon_destroy(void)
{
    for (int i = 0; i < g_nmons; i++) {
        if (g_mons[i].sec_tb) { DestroyWindow(g_mons[i].sec_tb); g_mons[i].sec_tb = NULL; }
        canvas_free(&g_mons[i].cv);
    }
    g_nmons = 0;
}

static LRESULT CALLBACK sec_tb_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    int idx = sec_tb_index(h);
    if (idx < 0) return DefWindowProcW(h, msg, wp, lp);
    MonInfo *m = &g_mons[idx];
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_DPICHANGED:
        if (HIWORD(wp) >= 96) { m->dpi = HIWORD(wp); sec_tb_paint(idx); }
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        int slot = -1;
        sec_tb_hit_task(m, (short)LOWORD(lp), &slot);
        if (slot != m->hot) { m->hot = slot; sec_tb_paint(idx); }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (m->hot != -1) { m->hot = -1; sec_tb_paint(idx); }
        return 0;
    case WM_LBUTTONUP: {
        int ti = sec_tb_hit_task(m, (short)LOWORD(lp), NULL);
        if (ti >= 0) { task_click(ti); sec_tb_paint(idx); }
        return 0;
    }
    case WM_MBUTTONUP: {
        int ti = sec_tb_hit_task(m, (short)LOWORD(lp), NULL);
        if (ti >= 0 && g_tasks[ti].h && IsWindow(g_tasks[ti].h))
            PostMessageW(g_tasks[ti].h, WM_CLOSE, 0, 0);
        return 0;
    }
    case WM_RBUTTONUP: {
        int ti = sec_tb_hit_task(m, (short)LOWORD(lp), NULL);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ClientToScreen(h, &pt);
        menu_close_all();
        if (ti >= 0) task_menu(ti, pt.x, pt.y);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}
