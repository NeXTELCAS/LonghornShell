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

static void sec_tb_bounds(int idx, int *out_x, int *out_w, int *out_h)
{
    const MonInfo *m = &g_mons[idx];
    int x = m->rc.left;
    int w = m->rc.right - m->rc.left;
    int h = max(24, ms_px(m, 30));
    if (g_sidebar_on) {
        int sb_idx = (int)reg_dword(L"SidebarMonitor", 0);
        if (sb_idx > 0 && sb_idx - 1 == idx) {
            int sbw = ms_px(m, 150);
            if (w > sbw + ms_px(m, 200)) {
                if (reg_dword(L"SidebarSide", 0) != 0) x += sbw;
                w -= sbw;
            }
        }
    }
    if (out_x) *out_x = x;
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
}

static int sec_tb_button_w(int idx, int W)
{
    const MonInfo *m = &g_mons[idx];
    int x0 = ms_px(m, 10), max_x = W - ms_px(m, 82), gap = ms_px(m, 4);
    int avail = max(0, max_x - x0);
    int cnt = 0;
    for (int i = 0; i < g_ntasks; i++)
        if (g_tasks[i].h && MonitorFromWindow(g_tasks[i].h, MONITOR_DEFAULTTONEAREST) == m->hmon) cnt++;
    int bw = ms_px(m, 150);
    if (cnt > 0 && cnt * bw + (cnt - 1) * gap > avail) {
        bw = (avail - (cnt - 1) * gap) / cnt;
        int min_w = ms_px(m, 44);
        if (bw < min_w) bw = min_w;
    }
    return bw;
}

static int sec_tb_hit_task(int idx, int mx, int *out_slot, int *out_cx)
{
    const MonInfo *m = &g_mons[idx];
    int W = 0;
    sec_tb_bounds(idx, NULL, &W, NULL);
    int x = ms_px(m, 10), bw = sec_tb_button_w(idx, W), gap = ms_px(m, 4), max_x = W - ms_px(m, 82);
    int shown = 0;
    for (int i = 0; i < g_ntasks && x + ms_px(m, 36) <= max_x; i++) {
        if (!g_tasks[i].h || MonitorFromWindow(g_tasks[i].h, MONITOR_DEFAULTTONEAREST) != m->hmon) continue;
        int w = min(bw, max_x - x);
        if (mx >= x && mx < x + w) { if (out_slot) *out_slot = shown; if (out_cx) *out_cx = x + w / 2; return i; }
        x += w + gap;
        shown++;
    }
    if (out_slot) *out_slot = -1;
    if (out_cx) *out_cx = 0;
    return -1;
}

static void sec_tb_paint(int idx)
{
    if (idx < 0 || idx >= g_nmons) return;
    MonInfo *m = &g_mons[idx];
    if (!m->sec_tb || !IsWindowVisible(m->sec_tb)) return;
    int X = 0, W = 0, H = 0;
    sec_tb_bounds(idx, &X, &W, &H);
    if (W <= 0 || H <= 0) return;
    if (!canvas_make(&m->cv, W, H)) return;
    Canvas *c = &m->cv;
    canvas_clear(c);

    BOOL mon_max = FALSE;
    for (int i = 0; i < g_ntasks; i++) {
        HWND th = g_tasks[i].h;
        if (th && IsWindowVisible(th) && !IsIconic(th) && IsZoomed(th) &&
            MonitorFromWindow(th, MONITOR_DEFAULTTONULL) == m->hmon) { mon_max = TRUE; break; }
    }
    for (int j = 0; j < H; j++) {
        if (mon_max) {
            uint32_t col = j == 0 ? 0xFF000000 : grad_at(TB_MAX, 6, (int)((j - 0.5) * 1000 / max(1, H - 1)));
            set_rect(c, 0, j, W, 1, col);
            if (j == 1) fill_rect(c, 0, j, W, 1, 0x2EFFFFFF);
        } else {
            double yl = (j + 0.5) * 96.0 / (double)m->dpi;
            set_rect(c, 0, j, W, 1, band_at(TB_BANDS, 6, yl));
        }
    }

    /* List tasks whose monitor matches this secondary display */
    int x = ms_px(m, 10), bw = sec_tb_button_w(idx, W), gap = ms_px(m, 4), max_x = W - ms_px(m, 82);
    int pad3 = ms_px(m, 3), pad5 = ms_px(m, 5), pad6 = ms_px(m, 6), pad24 = ms_px(m, 24), isz = ms_px(m, 16);
    double r = 3.0 * m->dpi / 96.0;
    int shown = 0;
    HFONT mf = font_px(g_ui_font, ms_px(m, 11), FW_NORMAL, FALSE);
    for (int i = 0; i < g_ntasks && x + ms_px(m, 36) <= max_x; i++) {
        if (!g_tasks[i].h || MonitorFromWindow(g_tasks[i].h, MONITOR_DEFAULTTONEAREST) != m->hmon) continue;
        int w = min(bw, max_x - x);
        BOOL act = (g_tasks[i].h == g_active);
        BOOL hot = (m->hot == shown);
        if (g_tasks[i].flash) {
            static const Stop fl[] = { { 0, 0xFFF2AA4C }, { 480, 0xFFE38324 }, { 520, 0xFFC76810 }, { 1000, 0xFFDC7E1F } };
            fill_rrect_vgrad(c, x, pad3, w, H - pad3 * 2, r, fl, 4);
            stroke_rrect(c, x, pad3, w, H - pad3 * 2, r, 0xCCFFFFFF);
        } else if (mon_max) {
            static const Stop mx[] = { { 0, 0xFF5A5F65 }, { 480, 0xFF3B3F44 }, { 520, 0xFF2B2E32 }, { 1000, 0xFF34373B } };
            static const Stop mxh[] = { { 0, 0xFF6A7076 }, { 480, 0xFF4A4F55 }, { 520, 0xFF383C41 }, { 1000, 0xFF42464B } };
            static const Stop ma[] = { { 0, 0xFF1A1B1D }, { 1000, 0xFF2C2F33 } };
            fill_rrect_vgrad(c, x, pad3, w, H - pad3 * 2, r, act ? ma : (hot ? mxh : mx), act ? 2 : 4);
            stroke_rrect(c, x, pad3, w, H - pad3 * 2, r, 0x59FFFFFF);
        } else {
            static const Stop nb[] = { { 0, 0x6BFFFFFF }, { 480, 0x33FFFFFF }, { 520, 0x1AFFFFFF }, { 1000, 0x38FFFFFF } };
            static const Stop hb[] = { { 0, 0x94FFFFFF }, { 480, 0x52FFFFFF }, { 520, 0x33FFFFFF }, { 1000, 0x52FFFFFF } };
            fill_rrect(c, x, pad3, w, H - pad3 * 2, r, act ? 0x4D78966E : (hot ? 0x4D96BE8C : 0x4096AA8C));
            fill_rrect_vgrad(c, x, pad3, w, H - pad3 * 2, r, hot ? hb : nb, 4);
            stroke_rrect(c, x, pad3, w, H - pad3 * 2, r, 0xB3FFFFFF);
        }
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

    layered_update(m->sec_tb, c, X, m->rc.bottom - H, 255);
}

static BOOL multimon_pt_on_any_taskbar(int x, int y)
{
    RECT tb;
    if (g_tb && IsWindowVisible(g_tb) && GetWindowRect(g_tb, &tb) && pt_in(&tb, x, y)) return TRUE;
    for (int i = 0; i < g_nmons; i++) {
        if (g_mons[i].sec_tb && IsWindowVisible(g_mons[i].sec_tb) &&
            GetWindowRect(g_mons[i].sec_tb, &tb) && pt_in(&tb, x, y)) return TRUE;
    }
    return FALSE;
}

static void multimon_clamp_sidebar(HMONITOR hm, RECT *wa)
{
    if (!wa || !g_sidebar_on) return;
    int sb_idx = (int)reg_dword(L"SidebarMonitor", 0);
    BOOL left = reg_dword(L"SidebarSide", 0) != 0;
    const MonInfo *sbm = NULL;
    if (sb_idx > 0 && sb_idx <= g_nmons) sbm = &g_mons[sb_idx - 1];
    else {
        for (int i = 0; i < g_nmons; i++) if (g_mons[i].primary) { sbm = &g_mons[i]; break; }
    }
    if (!sbm) {
        if (wa->right - wa->left > SB_W + S(120)) {
            if (left) wa->left += SB_W;
            else wa->right -= SB_W;
        }
        return;
    }
    if (hm && sbm->hmon != hm) return;
    int sbw = sbm->primary ? SB_W : ms_px(sbm, 150);
    if (wa->right - wa->left > sbw + S(120)) {
        if (left) wa->left += sbw;
        else wa->right -= sbw;
    }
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
        int X = 0, W = 0, H = 0;
        sec_tb_bounds(i, &X, &W, &H);
        if (!m->sec_tb) {
            DWORD ex = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE;
            m->sec_tb = CreateWindowExW(ex, L"LonghornSecTaskbar", L"", WS_POPUP,
                                        X, m->rc.bottom - H, W, H, NULL, NULL, g_inst, NULL);
        }
        if (m->sec_tb) {
            SetWindowPos(m->sec_tb, HWND_TOPMOST, X, m->rc.bottom - H, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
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
        sec_tb_hit_task(idx, (short)LOWORD(lp), &slot, NULL);
        if (slot != m->hot) {
            m->hot = slot;
            if (slot < 0) thumb_close();
            sec_tb_paint(idx);
            KillTimer(h, T_TIP);
            if (slot >= 0) SetTimer(h, T_TIP, 350, NULL);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        KillTimer(h, T_TIP);
        if (m->hot != -1) { m->hot = -1; sec_tb_paint(idx); }
        return 0;
    case WM_TIMER:
        if (wp == T_TIP) {
            KillTimer(h, T_TIP);
            if (m->hot >= 0 && !g_sm_open && !menus_open()) {
                POINT pt;
                RECT wr;
                if (GetCursorPos(&pt) && GetWindowRect(h, &wr) && pt_in(&wr, pt.x, pt.y)) {
                    int cx = 0;
                    int ti = sec_tb_hit_task(idx, pt.x - wr.left, NULL, &cx);
                    if (ti >= 0 && g_tasks[ti].h && IsWindow(g_tasks[ti].h))
                        thumb_show(g_tasks[ti].h, g_tasks[ti].title, &g_tasks[ti].icon, wr.left + cx, wr.top);
                }
            }
        }
        return 0;
    case WM_LBUTTONUP: {
        KillTimer(h, T_TIP);
        thumb_close();
        int ti = sec_tb_hit_task(idx, (short)LOWORD(lp), NULL, NULL);
        if (ti >= 0) { task_click(ti); sec_tb_paint(idx); }
        return 0;
    }
    case WM_MBUTTONUP: {
        KillTimer(h, T_TIP);
        thumb_close();
        int ti = sec_tb_hit_task(idx, (short)LOWORD(lp), NULL, NULL);
        if (ti >= 0 && g_tasks[ti].h && IsWindow(g_tasks[ti].h))
            PostMessageW(g_tasks[ti].h, WM_SYSCOMMAND, SC_CLOSE, 0);
        return 0;
    }
    case WM_RBUTTONUP: {
        KillTimer(h, T_TIP);
        thumb_close();
        int ti = sec_tb_hit_task(idx, (short)LOWORD(lp), NULL, NULL);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ClientToScreen(h, &pt);
        menu_close_all();
        if (ti >= 0) task_menu(ti, pt.x, pt.y);
        else taskbar_menu(pt.x, pt.y);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}
