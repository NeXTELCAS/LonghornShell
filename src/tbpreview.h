/*
 * tbpreview.h - Build 4074 DCE-style live taskbar thumbnail preview using DwmRegisterThumbnail.
 * Hovering a running window's taskbar button shows a dark-glass 4074 card with title, icon,
 * close button, and live DWM thumbnail of that window.
 * Controlled by registry DWORD "TaskbarThumbnails" (default 1).
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

static HWND g_thumb_wnd;
static HWND g_thumb_target;
static HTHUMBNAIL g_thumb_id;
static Canvas g_thumb_cv;
static wchar_t g_thumb_title[256];
static Img g_thumb_icon;
static int g_thumb_x, g_thumb_y, g_thumb_w, g_thumb_h;
static BOOL g_thumb_close_hot;

static void thumb_close(void)
{
    if (g_thumb_id) { DwmUnregisterThumbnail(g_thumb_id); g_thumb_id = NULL; }
    g_thumb_target = NULL;
    g_thumb_close_hot = FALSE;
    img_free(&g_thumb_icon);
    if (g_thumb_wnd) {
        KillTimer(g_thumb_wnd, T_HOVER);
        if (IsWindowVisible(g_thumb_wnd)) ShowWindow(g_thumb_wnd, SW_HIDE);
    }
}

static void thumb_destroy(void)
{
    thumb_close();
    if (g_thumb_wnd) { DestroyWindow(g_thumb_wnd); g_thumb_wnd = NULL; }
    canvas_free(&g_thumb_cv);
}

static RECT thumb_close_rect(void)
{
    RECT r = { g_thumb_w - S(24), S(6), g_thumb_w - S(6), S(22) };
    return r;
}

static void thumb_paint(void)
{
    if (!g_thumb_wnd || g_thumb_w <= 0 || g_thumb_h <= 0) return;
    if (!canvas_make(&g_thumb_cv, g_thumb_w, g_thumb_h)) return;
    Canvas *c = &g_thumb_cv;
    canvas_clear(c);

    /* 4074 dark translucent glass card with crisp luminous rim */
    static const Stop bg[] = { { 0, 0xDE222C34 }, { 1000, 0xEB0C1218 } };
    fill_rrect_vgrad(c, 0, 0, g_thumb_w, g_thumb_h, SF(6), bg, 2);
    stroke_rrect(c, 0, 0, g_thumb_w, g_thumb_h, SF(6), 0x889CE4F8);
    stroke_rrect(c, 1, 1, g_thumb_w - 2, g_thumb_h - 2, SF(5), 0x50FFFFFF);

    /* Top glass sheen */
    static const Stop sh[] = { { 0, 0x36FFFFFF }, { 1000, 0x00FFFFFF } };
    fill_rrect_vgrad(c, S(2), S(2), g_thumb_w - S(4), S(24), SF(4), sh, 2);

    /* Window icon & title */
    int tx = S(10);
    if (g_thumb_icon.px) {
        draw_img_at(c, &g_thumb_icon, S(8), S(7), S(16), S(16), 255);
        tx = S(28);
    }
    TextFx fx = { 0, 0, 0, 0xAA000000, 0, S(1), S(1) };
    RECT tr = { tx, S(4), g_thumb_w - S(28), S(24) };
    text_fx(c, font(11.5, FW_SEMIBOLD), g_thumb_title, tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF, &fx);

    /* Close button (x) */
    RECT cr = thumb_close_rect();
    if (g_thumb_close_hot) {
        static const Stop cs[] = { { 0, 0xFFEF8F78 }, { 1000, 0xFFC22F1C } };
        fill_rrect_vgrad(c, cr.left, cr.top, cr.right - cr.left, cr.bottom - cr.top, SF(3), cs, 2);
        stroke_rrect(c, cr.left, cr.top, cr.right - cr.left, cr.bottom - cr.top, SF(3), 0x80FFFFFF);
    } else {
        fill_rrect(c, cr.left, cr.top, cr.right - cr.left, cr.bottom - cr.top, SF(3), 0x30FFFFFF);
    }
    text_at(c, font(11, FW_BOLD), L"\x00D7", cr.left, cr.top - S(1), cr.right - cr.left, cr.bottom - cr.top,
            DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF);

    /* Inner dark frame where DWM renders the live thumbnail */
    RECT inner = { S(8), S(28), g_thumb_w - S(8), g_thumb_h - S(8) };
    fill_rect(c, inner.left, inner.top, inner.right - inner.left, inner.bottom - inner.top, 0xFF0A0F14);
    frame_rect(c, inner.left - 1, inner.top - 1, inner.right - inner.left + 2, inner.bottom - inner.top + 2, 0x55FFFFFF);

    /* Note: DwmRegisterThumbnail renders onto a non-layered top-level window OR HWND with alpha via DWM.
       For universal Win10/11 compatibility, we render onto a standard popup window painted in WM_PAINT! */
    InvalidateRect(g_thumb_wnd, NULL, FALSE);
}

static void thumb_show(HWND target, const wchar_t *title, const Img *icon, int anchor_x, int anchor_y)
{
    if (g_demo || !g_thumb_wnd || !target || !IsWindow(target)) return;
    if (!reg_dword(L"TaskbarThumbnails", 1)) return;
    if (g_thumb_target == target && IsWindowVisible(g_thumb_wnd)) return;

    thumb_close();
    g_thumb_target = target;
    str_copy(g_thumb_title, title ? title : L"", 256);
    img_free(&g_thumb_icon);
    if (icon && icon->px && icon->w > 0 && icon->h > 0) {
        size_t bytes = (size_t)icon->w * icon->h * 4;
        g_thumb_icon.px = (uint32_t *)malloc(bytes);
        if (g_thumb_icon.px) {
            memcpy(g_thumb_icon.px, icon->px, bytes);
            g_thumb_icon.w = icon->w;
            g_thumb_icon.h = icon->h;
        }
    }

    g_thumb_w = S(224);
    g_thumb_h = S(162);
    POINT anchor_pt = { anchor_x, anchor_y };
    HMONITOR hm = MonitorFromPoint(anchor_pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { .cbSize = sizeof(mi) };
    RECT wa = { 0, 0, g_scr_w, g_scr_h };
    if (GetMonitorInfoW(hm, &mi)) wa = mi.rcMonitor;
    multimon_clamp_sidebar(hm, &wa);
    g_thumb_x = anchor_x - g_thumb_w / 2;
    if (g_thumb_x < wa.left + S(4)) g_thumb_x = wa.left + S(4);
    if (g_thumb_x + g_thumb_w > wa.right - S(4)) g_thumb_x = wa.right - S(4) - g_thumb_w;
    g_thumb_y = anchor_y - g_thumb_h - S(4);
    if (g_thumb_y < wa.top + S(4)) g_thumb_y = wa.top + S(4);

    if (is_win11()) {
        DWORD corner = 2; /* DWMWCP_ROUND */
        DwmSetWindowAttribute(g_thumb_wnd, 33, &corner, sizeof(corner));
    } else {
        HRGN rgn = CreateRoundRectRgn(0, 0, g_thumb_w + 1, g_thumb_h + 1, S(12), S(12));
        if (rgn) SetWindowRgn(g_thumb_wnd, rgn, TRUE);
    }
    SetWindowPos(g_thumb_wnd, HWND_TOPMOST, g_thumb_x, g_thumb_y, g_thumb_w, g_thumb_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    thumb_paint();

    /* Register live DWM thumbnail fitted inside the preview frame */
    if (SUCCEEDED(DwmRegisterThumbnail(g_thumb_wnd, target, &g_thumb_id)) && g_thumb_id) {
        SIZE src = {0};
        DwmQueryThumbnailSourceSize(g_thumb_id, &src);
        int bx = S(9), by = S(29), bw = g_thumb_w - S(18), bh = g_thumb_h - S(38);
        int dw = bw, dh = bh;
        if (src.cx > 0 && src.cy > 0) {
            double sc = min((double)bw / src.cx, (double)bh / src.cy);
            dw = max(16, (int)(src.cx * sc));
            dh = max(16, (int)(src.cy * sc));
        }
        int dx = bx + (bw - dw) / 2, dy = by + (bh - dh) / 2;
        DWM_THUMBNAIL_PROPERTIES props;
        memset(&props, 0, sizeof(props));
        props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
        props.rcDestination.left = dx;
        props.rcDestination.top = dy;
        props.rcDestination.right = dx + dw;
        props.rcDestination.bottom = dy + dh;
        props.fVisible = TRUE;
        props.opacity = 255;
        props.fSourceClientAreaOnly = FALSE;
        DwmUpdateThumbnailProperties(g_thumb_id, &props);
    }
    SetTimer(g_thumb_wnd, T_HOVER, 350, NULL);
}

static LRESULT CALLBACK thumb_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (g_thumb_cv.dc) BitBlt(dc, 0, 0, g_thumb_w, g_thumb_h, g_thumb_cv.dc, 0, 0, SRCCOPY);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        RECT cr = thumb_close_rect();
        BOOL hot = pt_in(&cr, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hot != g_thumb_close_hot) { g_thumb_close_hot = hot; thumb_paint(); }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_thumb_close_hot) { g_thumb_close_hot = FALSE; thumb_paint(); }
        return 0;
    case WM_LBUTTONUP: {
        RECT cr = thumb_close_rect();
        HWND target = g_thumb_target;
        BOOL is_close = pt_in(&cr, (short)LOWORD(lp), (short)HIWORD(lp));
        thumb_close();
        if (target && IsWindow(target)) {
            if (is_close) PostMessageW(target, WM_CLOSE, 0, 0);
            else {
                if (IsIconic(target)) ShowWindow(target, SW_RESTORE);
                force_foreground(target);
            }
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == T_HOVER) {
            if (g_thumb_target && !IsWindow(g_thumb_target)) { thumb_close(); return 0; }
            POINT pt;
            GetCursorPos(&pt);
            RECT r;
            GetWindowRect(h, &r);
            /* Expand vertical bridge slightly so moving cursor from taskbar to preview keeps it open */
            r.bottom += S(10);
            if (!pt_in(&r, pt.x, pt.y) && !multimon_pt_on_any_taskbar(pt.x, pt.y)) thumb_close();
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
