/*
 * switcher.h - Build 4074 Avalon-style Glass Carousel Alt+Tab Window Switcher.
 * Uses live DwmRegisterThumbnail cards with a highlighted center preview, left/right
 * stepped cards, keyboard (Tab/Shift+Tab/Arrows/Enter/Esc), mouse wheel, and click support.
 * Controlled by registry DWORD "LonghornSwitcher" (default 1).
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

#define SW_MAX_ITEMS 12
typedef struct {
    HWND h;
    wchar_t title[256];
    HTHUMBNAIL thumb;
    RECT card;
} SwItem;

static HWND g_sw_wnd;
static Canvas g_sw_cv;
static SwItem g_sw_items[SW_MAX_ITEMS];
static int g_sw_n, g_sw_sel;
static int g_sw_x, g_sw_y, g_sw_w, g_sw_h;
static BOOL g_sw_open;

static void switcher_clear_thumbs(void)
{
    for (int i = 0; i < g_sw_n; i++) {
        if (g_sw_items[i].thumb) {
            DwmUnregisterThumbnail(g_sw_items[i].thumb);
            g_sw_items[i].thumb = NULL;
        }
    }
}

static void switcher_close(BOOL activate)
{
    if (!g_sw_open) return;
    HWND chosen = (activate && g_sw_sel >= 0 && g_sw_sel < g_sw_n) ? g_sw_items[g_sw_sel].h : NULL;
    g_sw_open = FALSE;
    switcher_clear_thumbs();
    g_sw_n = 0;
    if (g_sw_wnd) {
        KillTimer(g_sw_wnd, T_HOVER);
        ShowWindow(g_sw_wnd, SW_HIDE);
    }
    if (chosen && IsWindow(chosen)) {
        if (IsIconic(chosen)) ShowWindow(chosen, SW_RESTORE);
        force_foreground(chosen);
    }
}

static BOOL CALLBACK switcher_enum(HWND h, LPARAM lp)
{
    (void)lp;
    if (g_sw_n >= SW_MAX_ITEMS) return FALSE;
    if (!IsWindowVisible(h) || h == g_tb || h == g_sm || h == g_sb || h == g_wm || h == g_sw_wnd) return TRUE;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindow(h, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return TRUE;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(h, 14, &cloaked, sizeof(cloaked))) && cloaked) return TRUE;
    wchar_t title[256] = {0};
    GetWindowTextW(h, title, 256);
    if (!title[0]) return TRUE;
    SwItem *it = &g_sw_items[g_sw_n++];
    memset(it, 0, sizeof(*it));
    it->h = h;
    str_copy(it->title, title, 256);
    return TRUE;
}

static void switcher_layout_and_paint(void)
{
    if (!g_sw_wnd || !g_sw_open || g_sw_n <= 0) return;
    int vis = min(g_sw_n, 5);
    int cw_main = S(210), ch_main = S(148);
    int cw_side = S(144), ch_side = S(104);
    int gap = S(14);
    int total_w = cw_main + (vis - 1) * (cw_side + gap) + S(56);
    if (total_w > g_scr_w - S(32)) total_w = g_scr_w - S(32);
    g_sw_w = max(S(320), total_w);
    g_sw_h = ch_main + S(88);
    g_sw_x = (g_scr_w - g_sw_w) / 2;
    g_sw_y = (g_scr_h - g_sw_h) / 2;

    if (!canvas_make(&g_sw_cv, g_sw_w, g_sw_h)) return;
    Canvas *c = &g_sw_cv;
    canvas_clear(c);

    /* Deep Build 4074 Aurora-tinted dark glass panel */
    static const Stop bg[] = { { 0, 0xEA162838 }, { 500, 0xF00B1622 }, { 1000, 0xF5070D14 } };
    fill_rrect_vgrad(c, 0, 0, g_sw_w, g_sw_h, SF(10), bg, 3);
    stroke_rrect(c, 0, 0, g_sw_w, g_sw_h, SF(10), 0xAA8FE4FA);
    stroke_rrect(c, 1, 1, g_sw_w - 2, g_sw_h - 2, SF(9), 0x48FFFFFF);
    static const Stop topgl[] = { { 0, 0x38FFFFFF }, { 1000, 0x00FFFFFF } };
    fill_rrect_vgrad(c, S(4), S(3), g_sw_w - S(8), S(32), SF(7), topgl, 2);

    /* Compute visible slot indices centered around g_sw_sel */
    int slots[5];
    int half = vis / 2;
    for (int s = 0; s < vis; s++) {
        int idx = (g_sw_sel + (s - half) + g_sw_n * 4) % g_sw_n;
        slots[s] = idx;
    }

    /* Hide all thumbnails first, then place visible ones */
    for (int i = 0; i < g_sw_n; i++) {
        memset(&g_sw_items[i].card, 0, sizeof(RECT));
        if (g_sw_items[i].thumb) {
            DWM_THUMBNAIL_PROPERTIES p = {0};
            p.dwFlags = DWM_TNP_VISIBLE;
            p.fVisible = FALSE;
            DwmUpdateThumbnailProperties(g_sw_items[i].thumb, &p);
        }
    }

    int row_w = 0;
    for (int s = 0; s < vis; s++) row_w += (s == half ? cw_main : cw_side) + (s ? gap : 0);
    int cur_x = (g_sw_w - row_w) / 2;
    int cy_mid = S(26) + ch_main / 2;

    for (int s = 0; s < vis; s++) {
        int idx = slots[s];
        BOOL main = (s == half);
        int cw = main ? cw_main : cw_side;
        int ch = main ? ch_main : ch_side;
        int cx = cur_x;
        int cy = cy_mid - ch / 2;
        cur_x += cw + gap;

        RECT card = { cx, cy, cx + cw, cy + ch };
        g_sw_items[idx].card = card;

        if (main) {
            fill_rrect(c, cx - S(3), cy - S(3), cw + S(6), ch + S(6), SF(7), 0x557CE2FF);
            fill_rrect(c, cx, cy, cw, ch, SF(5), 0xFF101820);
            stroke_rrect(c, cx, cy, cw, ch, SF(5), 0xFF9DF0FF);
        } else {
            fill_rrect(c, cx, cy, cw, ch, SF(4), 0xFF0C1218);
            stroke_rrect(c, cx, cy, cw, ch, SF(4), 0x60A0C4D8);
        }

        /* Register & update DWM thumbnail */
        if (!g_sw_items[idx].thumb)
            DwmRegisterThumbnail(g_sw_wnd, g_sw_items[idx].h, &g_sw_items[idx].thumb);
        if (g_sw_items[idx].thumb) {
            SIZE src = {0};
            DwmQueryThumbnailSourceSize(g_sw_items[idx].thumb, &src);
            int pad = S(6);
            int bw = cw - pad * 2, bh = ch - pad * 2;
            int dw = bw, dh = bh;
            if (src.cx > 0 && src.cy > 0) {
                double sc = min((double)bw / src.cx, (double)bh / src.cy);
                dw = max(16, (int)(src.cx * sc));
                dh = max(16, (int)(src.cy * sc));
            }
            int dx = cx + pad + (bw - dw) / 2, dy = cy + pad + (bh - dh) / 2;
            DWM_THUMBNAIL_PROPERTIES props;
            memset(&props, 0, sizeof(props));
            props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
            props.rcDestination.left = dx;
            props.rcDestination.top = dy;
            props.rcDestination.right = dx + dw;
            props.rcDestination.bottom = dy + dh;
            props.fVisible = TRUE;
            props.opacity = main ? 255 : 210;
            props.fSourceClientAreaOnly = FALSE;
            DwmUpdateThumbnailProperties(g_sw_items[idx].thumb, &props);
        }
    }

    /* Selected window title + index badge at bottom */
    wchar_t sub[320];
    _snwprintf(sub, 320, L"%s   (%d / %d)", g_sw_items[g_sw_sel].title, g_sw_sel + 1, g_sw_n);
    TextFx fx = { 0, 0, 0, 0xCC000000, 0, S(1), S(1) };
    RECT tr = { S(18), g_sw_h - S(46), g_sw_w - S(18), g_sw_h - S(16) };
    text_fx(c, font(13.5, FW_SEMIBOLD), sub, tr, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF, &fx);

    if (is_win11()) {
        DWORD corner = 2;
        DwmSetWindowAttribute(g_sw_wnd, 33, &corner, sizeof(corner));
    }
    SetWindowPos(g_sw_wnd, HWND_TOPMOST, g_sw_x, g_sw_y, g_sw_w, g_sw_h, SWP_SHOWWINDOW);
    InvalidateRect(g_sw_wnd, NULL, FALSE);
}

static void switcher_step(int dir)
{
    if (g_demo || !g_sw_wnd) return;
    if (!g_sw_open) {
        switcher_clear_thumbs();
        g_sw_n = 0;
        EnumWindows(switcher_enum, 0);
        if (g_sw_n <= 0) return;
        g_sw_sel = g_sw_n > 1 ? (dir >= 0 ? 1 : g_sw_n - 1) : 0;
        g_sw_open = TRUE;
        switcher_layout_and_paint();
        force_foreground(g_sw_wnd);
        SetTimer(g_sw_wnd, T_HOVER, 40, NULL);
    } else {
        g_sw_sel = (g_sw_sel + dir + g_sw_n) % g_sw_n;
        switcher_layout_and_paint();
    }
}

static LRESULT CALLBACK switcher_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (g_sw_cv.dc) BitBlt(dc, 0, 0, g_sw_w, g_sw_h, g_sw_cv.dc, 0, 0, SRCCOPY);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wp == T_HOVER && g_sw_open) {
            /* Release Alt -> immediately activate selected window */
            if (!(GetAsyncKeyState(VK_MENU) & 0x8000)) switcher_close(TRUE);
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { switcher_close(FALSE); return 0; }
        if (wp == VK_RETURN) { switcher_close(TRUE); return 0; }
        if (wp == VK_RIGHT || wp == VK_DOWN) { switcher_step(1); return 0; }
        if (wp == VK_LEFT || wp == VK_UP) { switcher_step(-1); return 0; }
        return 0;
    case WM_MOUSEWHEEL:
        switcher_step(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1);
        return 0;
    case WM_LBUTTONUP: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        for (int i = 0; i < g_sw_n; i++) {
            if (pt_in(&g_sw_items[i].card, x, y)) {
                g_sw_sel = i;
                switcher_close(TRUE);
                return 0;
            }
        }
        switcher_close(FALSE);
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && g_sw_open) switcher_close(FALSE);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
