static Canvas g_toast_cv;
static int g_toast_x, g_toast_y, g_toast_action, g_toast_hot;
static wchar_t g_toast_title[128], g_toast_text[400];
static Img g_toast_icon;

#define TOAST_W 300
static void toast_paint(void)
{
    HFONT fb = font(12, FW_BOLD), f = font(12, FW_NORMAL);
    int W = S(TOAST_W);
    SIZE body = text_measure(f, g_toast_text, W - S(24), DT_WORDBREAK);
    int bh = S(10) + S(18) + body.cy + S(12), tail = S(14), pad = S(4);
    if (!canvas_make(&g_toast_cv, W + pad, bh + tail + pad)) return;
    Canvas *c = &g_toast_cv;
    canvas_clear(c);
    fill_rrect(c, S(2), S(3), W, bh, SF(7), 0x33000000);
    fill_rrect(c, 0, 0, W, bh, SF(7), 0xFF767676);
    static const Stop bg[] = { { 0, 0xFFFFFFF3 }, { 1000, 0xFFFFFFD8 } };
    fill_rrect_vgrad(c, 1, 1, W - 2, bh - 2, SF(6), bg, 2);
    stroke_rrect(c, 1, 1, W - 2, bh - 2, SF(6), 0xB0FFFFFF);
    /* the tail, pointing down to the right end of the taskbar */
    double tx = W - SF(40);
    fill_tri(c, tx - SF(1), bh - 2, tx + SF(21), bh - 2, tx + SF(20), bh + tail - SF(1), 0xFF767676);
    fill_tri(c, tx + SF(0.5), bh - 3, tx + SF(19.4), bh - 3, tx + SF(18.6), bh + tail - SF(3), 0xFFFFFFD8);
    draw_img_at(c, &g_toast_icon, S(10), S(10), S(16), S(16), 255);
    text_at(c, fb, g_toast_title, S(32), S(9), W - S(60), S(18), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
    text_at(c, f, g_toast_text, S(12), S(30), W - S(24), body.cy, DT_WORDBREAK, 0xFF000000);
    /* close box */
    int bx = W - S(24), by = S(8);
    if (g_toast_hot == 1) { fill_rrect(c, bx, by, S(16), S(16), SF(2), 0xFFE8C8B8); stroke_rrect(c, bx, by, S(16), S(16), SF(2), 0xFFB07050); }
    draw_line(c, bx + SF(4.5), by + SF(4.5), bx + SF(11.5), by + SF(11.5), SF(1.6), 0xFF555555, FALSE);
    draw_line(c, bx + SF(11.5), by + SF(4.5), bx + SF(4.5), by + SF(11.5), SF(1.6), 0xFF555555, FALSE);
    BOOL sb_right = g_sidebar_on && g_sb_on_primary && reg_dword(L"SidebarSide", 0) == 0;
    int right = (sb_right ? g_scr_w - SB_W : g_scr_w) - S(8);
    g_toast_x = right - W + S(20) - S(10);
    if (g_toast_x + c->w > g_scr_w) g_toast_x = g_scr_w - c->w;
    if (g_toast_x < 0) g_toast_x = 0;
    g_toast_y = (g_tb_y > 0 ? g_tb_y : g_scr_h - TB_H) - (bh + tail) + S(4);
    if (g_toast) {
        SetWindowPos(g_toast, HWND_TOPMOST, g_toast_x, g_toast_y, c->w, c->h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        layered_update(g_toast, c, g_toast_x, g_toast_y, 255);
    }
}

static void toast_show(const wchar_t *title, const wchar_t *text, const wchar_t *icon, int action)
{
    str_copy(g_toast_title, title, 128);
    str_copy(g_toast_text, text, 400);
    img_free(&g_toast_icon);
    img_load(icon, &g_toast_icon);
    g_toast_action = action;
    g_toast_hot = 0;
    toast_paint();
    play_sound(L"balloon", FALSE);
    if (g_toast) SetTimer(g_toast, T_TOAST, 25000, NULL);
}

static void toast_hide(void)
{
    if (g_toast) { KillTimer(g_toast, T_TOAST); ShowWindow(g_toast, SW_HIDE); }
}

static LRESULT CALLBACK toast_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_TIMER: if (wp == T_TOAST) toast_hide(); return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        int hot = (x >= S(TOAST_W) - S(26) && x < S(TOAST_W) - S(6) && y >= S(6) && y < S(26)) ? 1 : 2;
        if (hot != g_toast_hot) { g_toast_hot = hot; toast_paint(); }
        KillTimer(h, T_TOAST);
        SetTimer(h, T_TOAST, 25000, NULL);
        return 0;
    }
    case WM_MOUSELEAVE: if (g_toast_hot) { g_toast_hot = 0; toast_paint(); } return 0;
    case WM_LBUTTONUP:
        toast_hide();
        if (g_toast_hot != 1 && g_toast_action == 1) launch(L"ms-settings:windowsupdate", NULL);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
