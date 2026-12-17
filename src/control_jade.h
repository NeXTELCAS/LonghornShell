static HWND g_rim;
static Frame g_frame = {.top=70, .active=TRUE, .dialog=TRUE, .explorer=TRUE, .no_max=TRUE};
static Canvas g_rim_cv;
static Img ctrl_images[7];
static Img jade_art(int id) { return ctrl_images[id-301]; }
#define WM_APP_HOVER (WM_APP + 205)
static int g_hover_id;
static int g_ctrl_style; /* 0 = Modern Windows 11 Fluent, 1 = Longhorn 4074 Jade */
static void hover_info(int id, const wchar_t **title, const wchar_t **desc, BOOL *danger);

#define CTRL_W 760
#define CTRL_H 560

static void jade_rim(BOOL redraw)
{
    if (!g_rim || !g_hwnd) return;
    if (g_ctrl_style == 0 || IsIconic(g_hwnd) || !IsWindowVisible(g_hwnd)) {
        ShowWindow(g_rim, SW_HIDE);
        return;
    }
    RECT r;
    GetWindowRect(g_hwnd, &r);
    int side = S(FR_SIDE) + 1, top = S(g_frame.top) + 1;
    int w = r.right - r.left + 2 * side, h = r.bottom - r.top + top + side;
    if (redraw || w != g_frame.w || h != g_frame.hgt) {
        Canvas *c = &g_rim_cv;
        if (!canvas_make(c, w, h)) return;
        g_frame.w = w; g_frame.hgt = h;
        frame_paint(&g_frame, c);
        RECT hole = frame_client(&g_frame);
        set_rect(c, hole.left, hole.top, hole.right - hole.left, hole.bottom - hole.top, 0);
        Img flag = jade_art(305);
        int ix = S(22), iy = S(12), iw = S(54), ih = S(46);
        draw_img_tint(c, &flag, ix, iy + S(2), iw, ih, 0xCA092537);
        draw_img_tint(c, &flag, ix, iy, iw, ih, 0xFF0C2D43);
        draw_img_at(c, &flag, ix, iy, iw, ih, 255);
        TextFx fx = {.glow = 0xFFFFFFFF, .glow_r = S(4), .glow_boost = 115};
        RECT title = {S(88), S(9), w - S(100), S(38)}, sub = {S(89), S(37), w - S(28), S(59)};
        text_fx(c, g_font_title, tr(L"Longhorn Control"), title, DT_SINGLELINE | DT_VCENTER, 0xFF102D40, &fx);
        text_fx(c, g_font_sub, L"Windows Code Name Longhorn   \x00B7   Build 4074   /   v0.1.8",
                sub, DT_SINGLELINE | DT_VCENTER, 0xFF0B3346, &fx);
        layered_update(g_rim, c, r.left - side, r.top - top, 255);
    }
    SetWindowPos(g_rim, NULL, r.left - side, r.top - top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static LRESULT CALLBACK jade_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    int hit = frame_cap_hit(&g_frame, (short)LOWORD(lp), (short)HIWORD(lp));
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
        SetForegroundWindow(g_hwnd);
        if (!hit) {
            SendMessageW(g_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, GetMessagePos());
        } else {
            g_frame.cap_down = g_frame.cap_hot = hit;
            SetCapture(h); jade_rim(TRUE);
        }
        return 0;
    case WM_LBUTTONUP: {
        int down = g_frame.cap_down;
        g_frame.cap_down = 0;
        if (GetCapture() == h) ReleaseCapture();
        jade_rim(TRUE);
        if (hit && hit == down)
            PostMessageW(g_hwnd, WM_SYSCOMMAND, hit == CAP_CLOSE ? SC_CLOSE : SC_MINIMIZE, 0);
        return 0;
    }
    case WM_CAPTURECHANGED: g_frame.cap_down = 0; jade_rim(TRUE); return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        if (hit != g_frame.cap_hot) { g_frame.cap_hot = hit; jade_rim(TRUE); }
        return 0;
    }
    case WM_MOUSELEAVE: g_frame.cap_hot = 0; jade_rim(TRUE); return 0;
    case WM_CLOSE: PostMessageW(g_hwnd, WM_CLOSE, 0, 0); return 0;
    case WM_DESTROY: g_rim = NULL; canvas_free(&g_rim_cv); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

typedef struct { int tab, x, y, w, h; const wchar_t *text; } JadeGroup;
static JadeGroup g_groups[24];
static int g_ngroups;

static void jade_page(HDC dc)
{
    Canvas c = {0};
    if (!canvas_make(&c, S(CTRL_W), S(CTRL_H))) return;
    BOOL win11 = (g_ctrl_style == 0);

    if (win11) {
        /* Modern Windows 11 Mica-like light surface */
        set_rect(&c, 0, 0, c.w, c.h, 0xFFF3F3F3);
        /* Brand badge at top of left navigation rail */
        fill_rrect(&c, S(14), S(13), S(28), S(28), S(6), 0xFF0067C0);
        Img flag = jade_art(305);
        if (flag.px) draw_img_at(&c, &flag, S(18), S(18), S(20), S(17), 255);
        text_at(&c, g_font_bold, L"Longhorn", S(48), S(12), S(122), S(18),
                DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF1A1A1A);
        text_at(&c, g_font_sub, ui_zh ? L"\x63A7\x5236\x4E2D\x5FC3 \x00B7 v0.1.8" : L"Control \x00B7 v0.1.8",
                S(48), S(30), S(122), S(16),
                DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF5F5F5F);
        fill_rect(&c, S(14), S(54), S(148), 1, 0xFFE5E5E5);
        /* Subtle vertical divider between nav rail and content pane */
        fill_rect(&c, S(175), S(10), 1, c.h - S(20), 0xFFE5E5E5);
    } else {
        /* Longhorn 4074 Jade surface with horizontal top glossy tab strip */
        set_rect(&c, 0, 0, c.w, c.h, 0xFFF2F8FB);
        static const Stop topbar[] = {{0, 0xFFF1F9FC}, {500, 0xFFE3F1F7}, {1000, 0xFFD4E7F0}};
        fill_vgrad(&c, 0, 0, c.w, S(46), topbar, 3);
        fill_rect(&c, 0, S(46), c.w, 1, 0xFF9FBBC7);
        fill_rect(&c, 0, S(47), c.w, 1, 0xFFFFFFFF);
    }

    /* Group cards */
    for (int i = 0; i < g_ngroups; ++i) {
        JadeGroup b = g_groups[i];
        if (b.tab != g_cur_tab) continue;
        int x = S(b.x), y = S(b.y), w = S(b.w), h = S(b.h);
        BOOL warn = (b.tab == 4 && b.y > (win11 ? 200 : 240));
        if (win11) {
            fill_rrect(&c, x, y, w, h, S(8), 0xFFFFFFFF);
            stroke_rrect(&c, x, y, w, h, S(8), warn ? 0xFFE4B4B4 : 0xFFE5E5E5);
            text_at(&c, g_font_bold, b.text, x + S(14), y + S(6), w - S(28), S(19),
                    DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, warn ? 0xFFC42B1C : 0xFF1A1A1A);
            fill_rect(&c, x + S(14), y + S(26), w - S(28), 1, warn ? 0xFFF5E0E0 : 0xFFF0F0F0);
        } else {
            fill_rrect(&c, x, y, w, h, S(6), 0xFFFFFFFF);
            static const Stop hdr[] = {{0, 0xFFF4FAFD}, {1000, 0xFFE2F0F6}};
            static const Stop hdr_w[] = {{0, 0xFFFFF6F6}, {1000, 0xFFFFE5E5}};
            fill_rrect_fn(&c, x + 1, y + 1, w - 2, S(24), SF(5), SF(5), 0, 0,
                          rowc_vgrad, &(VGradCtx){warn ? hdr_w : hdr, 2, S(24)});
            fill_rect(&c, x + 1, y + S(25), w - 2, 1, warn ? 0xFFE4B4B4 : 0xFFC5DCE6);
            stroke_rrect(&c, x, y, w, h, S(6), warn ? 0xFFD48888 : 0xFF9EB9C7);
            text_at(&c, g_font_bold, b.text, x + S(12), y + S(3), w - S(24), S(19),
                    DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, warn ? 0xFFB41A1A : 0xFF144E6E);
        }
    }

    /* Tab 3 Aurora welcome preview thumbnail */
    if (g_cur_tab == 3) {
        int px = win11 ? S(184 + 562 - 188) : S(14 + 732 - 188);
        int py = win11 ? S(12 + 30) : S(54 + 30);
        int pw = S(176), ph = S(100);
        Img bg = jade_art(306), flag = jade_art(305);
        set_rect(&c, px, py, pw, ph, 0xFF1A3A64);
        if (bg.px) draw_img(&c, &bg, px, py, pw, ph, 0, 0, bg.w, bg.h, 255);
        if (flag.px) draw_img_at(&c, &flag, px + (pw - S(32)) / 2, py + S(18), S(32), S(27), 255);
        text_at(&c, g_font_sub, L"Waiting for DIMS...", px, py + S(52), pw, S(20),
                DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF);
        frame_rect(&c, px - 1, py - 1, pw + 2, ph + 2, win11 ? 0xFFD0D0D0 : 0xFF617988);
    }

    /* Tab 4 Experimental danger banner */
    if (g_cur_tab == 4) {
        int wx = win11 ? S(184) : S(14);
        int wy = win11 ? S(12) : S(54);
        int ww = win11 ? S(562) : S(732);
        int wh = S(58);
        if (win11) {
            fill_rrect(&c, wx, wy, ww, wh, S(8), 0xFFFDF3F2);
            stroke_rrect(&c, wx, wy, ww, wh, S(8), 0xFFE8B4B0);
            fill_rect(&c, wx + S(1), wy + S(6), S(4), wh - S(12), 0xFFC42B1C);
        } else {
            static const Stop wbg[] = {{0, 0xFFFFF5F5}, {1000, 0xFFFFE6E6}};
            fill_rrect_vgrad(&c, wx, wy, ww, wh, S(6), wbg, 2);
            stroke_rrect(&c, wx, wy, ww, wh, S(6), 0xFFD96B6B);
            fill_rect(&c, wx + S(1), wy + S(5), S(4), wh - S(10), 0xFFC41E1E);
        }
    }

    /* Bottom hover explanation card */
    {
        const wchar_t *htitle = NULL, *hdesc = NULL;
        BOOL hdanger = FALSE;
        hover_info(g_hover_id, &htitle, &hdesc, &hdanger);
        int hx = win11 ? S(184) : S(14);
        int hy = S(478);
        int hw = win11 ? S(562) : S(566);
        int hh = S(70);
        if (win11) {
            fill_rrect(&c, hx, hy, hw, hh, S(8), hdanger ? 0xFFFDF3F2 : 0xFFFFFFFF);
            stroke_rrect(&c, hx, hy, hw, hh, S(8), hdanger ? 0xFFE4B4B4 : 0xFFE5E5E5);
            fill_rect(&c, hx + S(1), hy + S(8), S(3), hh - S(16), hdanger ? 0xFFC42B1C : 0xFF0067C0);
            if (htitle && *htitle)
                text_at(&c, g_font_bold, htitle, hx + S(14), hy + S(6), hw - S(24), S(18),
                        DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, hdanger ? 0xFFC42B1C : 0xFF1A1A1A);
            if (hdesc && *hdesc)
                text_at(&c, g_font, hdesc, hx + S(14), hy + S(25), hw - S(24), hh - S(30),
                        DT_WORDBREAK | DT_END_ELLIPSIS, hdanger ? 0xFF7A1C16 : 0xFF525252);
        } else {
            static const Stop hbg[] = {{0, 0xFFF7FCFE}, {1000, 0xFFE6F3F9}};
            static const Stop hbg_d[] = {{0, 0xFFFFF7F7}, {1000, 0xFFFFECEC}};
            fill_rrect_vgrad(&c, hx, hy, hw, hh, S(6), hdanger ? hbg_d : hbg, 2);
            stroke_rrect(&c, hx, hy, hw, hh, S(6), hdanger ? 0xFFD98484 : 0xFF9DB8C5);
            fill_rect(&c, hx + S(1), hy + S(6), S(4), hh - S(12), hdanger ? 0xFFC41E1E : 0xFF1F7C93);
            if (htitle && *htitle)
                text_at(&c, g_font_bold, htitle, hx + S(14), hy + S(6), hw - S(24), S(18),
                        DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, hdanger ? 0xFFB41414 : 0xFF154E6E);
            if (hdesc && *hdesc)
                text_at(&c, g_font, hdesc, hx + S(14), hy + S(25), hw - S(24), hh - S(30),
                        DT_WORDBREAK | DT_END_ELLIPSIS, hdanger ? 0xFF7D1B1B : 0xFF1E3E50);
        }
    }

    BitBlt(dc, 0, 0, c.w, c.h, c.dc, 0, 0, SRCCOPY);
    canvas_free(&c);
}

enum { JADE_PUSH=1, JADE_CHECK, JADE_TAB, JADE_COMBO, JADE_DANGER };
static void jade_paint_control(HWND h, HDC dc, int kind)
{
    RECT r;
    GetClientRect(h, &r);
    int w = r.right, ht = r.bottom, id = GetDlgCtrlID(h);
    POINT pt;
    GetCursorPos(&pt); ScreenToClient(h, &pt);
    BOOL enabled = IsWindowEnabled(h), hot = enabled && PtInRect(&r, pt);
    BOOL focus = GetFocus() == h;
    BOOL down = kind == JADE_COMBO ? SendMessageW(h, CB_GETDROPPEDSTATE, 0, 0) != 0 :
                (SendMessageW(h, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
    wchar_t label[256] = {0};
    GetWindowTextW(h, label, 256);
    Canvas c = {0};
    if (!canvas_make(&c, w, ht)) return;

    BOOL win11 = (g_ctrl_style == 0);
    BOOL on_surface = (id == 903 || id == IDCANCEL || id == 957 || id == 956 || id == 953);
    uint32_t bg_fill = 0xFFFFFFFF;
    if (win11) {
        if (kind == JADE_TAB || on_surface) bg_fill = 0xFFF3F3F3;
    } else {
        if (kind == JADE_TAB) bg_fill = 0xFFE3F1F7;
        else if (on_surface) bg_fill = 0xFFF2F8FB;
    }
    set_rect(&c, 0, 0, w, ht, bg_fill);

    uint32_t ink = enabled ? (win11 ? 0xFF1A1A1A : 0xFF102F42) : 0xFF8C969E;
    HFONT face = g_font;
    int left = S(4), right = w - S(4);
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;

    if (win11) {
        /* ---- Modern Windows 11 Fluent UI controls ---- */
        if (kind == JADE_TAB) {
            int n = id - IDC_NAV;
            BOOL active = (n == g_cur_tab);
            BOOL exp = (n == 4);
            if (active) {
                fill_rrect(&c, 0, 0, w, ht, S(6), 0xFFFFFFFF);
                stroke_rrect(&c, 0, 0, w, ht, S(6), 0xFFE3E3E3);
                fill_rrect(&c, S(2), S(7), S(3), ht - S(14), S(1), exp ? 0xFFC42B1C : 0xFF0067C0);
            } else if (hot) {
                fill_rrect(&c, 0, 0, w, ht, S(6), 0xFFEAEAEA);
            }
            ink = exp ? (active ? 0xFFC42B1C : 0xFFA4262C) : (active ? 0xFF1A1A1A : 0xFF424242);
            face = active ? g_font_bold : g_font;
            Img im = jade_art(n == 4 ? 307 : 301 + n);
            draw_img_at(&c, &im, S(12), (ht - S(18)) / 2, S(18), S(18), 255);
            left = S(38);
        } else if (kind == JADE_CHECK) {
            int sz = S(15), y = (ht - sz) / 2;
            BOOL chk = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (chk) {
                fill_rrect(&c, 1, y, sz, sz, S(3), !enabled ? 0xFFBFBFBF : down ? 0xFF005A9E : hot ? 0xFF1975C5 : 0xFF0067C0);
                draw_line(&c, 1 + S(3), y + S(7), 1 + S(6), y + S(11), SF(2.0), 0xFFFFFFFF, TRUE);
                draw_line(&c, 1 + S(6), y + S(11), 1 + S(12), y + S(4), SF(2.0), 0xFFFFFFFF, TRUE);
            } else {
                fill_rrect(&c, 1, y, sz, sz, S(3), hot ? 0xFFF5F5F5 : 0xFFFFFFFF);
                stroke_rrect(&c, 1, y, sz, sz, S(3), !enabled ? 0xFFC8C8C8 : hot ? 0xFF454545 : 0xFF8A8A8A);
            }
            left = S(22);
        } else if (kind == JADE_DANGER) {
            uint32_t fill = down ? 0xFFA62216 : hot ? 0xFFC42B1C : 0xFFFDF3F2;
            uint32_t brd = down ? 0xFF8E1B11 : 0xFFC42B1C;
            fill_rrect(&c, 0, 0, w, ht, S(5), fill);
            stroke_rrect(&c, 0, 0, w, ht, S(5), brd);
            ink = (down || hot) ? 0xFFFFFFFF : 0xFFC42B1C;
            face = g_font_bold;
            fmt |= DT_CENTER;
        } else {
            BOOL primary = (id == 912 || id == 941);
            if (primary && enabled) {
                uint32_t fill = down ? 0xFF005A9E : hot ? 0xFF1975C5 : 0xFF0067C0;
                fill_rrect(&c, 0, 0, w, ht, S(5), fill);
                stroke_rrect(&c, 0, 0, w, ht, S(5), 0xFF005A9E);
                ink = 0xFFFFFFFF;
                face = g_font_bold;
            } else {
                uint32_t fill = !enabled ? 0xFFF5F5F5 : down ? 0xFFEDEDED : hot ? 0xFFF9F9F9 : 0xFFFFFFFF;
                uint32_t brd = !enabled ? 0xFFE2E2E2 : focus ? 0xFF0067C0 : hot ? 0xFFC5C5C5 : 0xFFD6D6D6;
                fill_rrect(&c, 0, 0, w, ht, S(5), fill);
                stroke_rrect(&c, 0, 0, w, ht, S(5), brd);
                if (enabled && !down) fill_rect(&c, S(4), ht - 1, w - S(8), 1, 0xFFCCCCCC);
            }
            if (kind == JADE_COMBO) {
                left = S(10); right -= S(22);
                int x = w - S(13), y = ht / 2;
                fill_tri(&c, x - S(4), y - S(2), x + S(4), y - S(2), x, y + S(3), ink);
            } else fmt |= DT_CENTER;
        }
    } else {
        /* ---- Authentic Longhorn 4074 Jade glass controls ---- */
        static const Stop blue[] = {{0, 0xFF7AA6BB}, {470, 0xFF45728D}, {480, 0xFF1B455E}, {1000, 0xFF3A6882}};
        static const Stop aqua[] = {{0, 0xFFF9FFFF}, {470, 0xFFC1F4F4}, {480, 0xFF8DD6DD}, {1000, 0xFFE0FCFA}};
        static const Stop silver[] = {{0, 0xFFFFFFFF}, {470, 0xFFF3F9FC}, {480, 0xFFDBE6EC}, {1000, 0xFFF5FCFF}};
        static const Stop tab_idle[] = {{0, 0xFFF8FCFE}, {480, 0xFFE8F4F9}, {500, 0xFFD8EBF3}, {1000, 0xFFEBF6FA}};
        static const Stop danger_idle[] = {{0, 0xFFFFFBFB}, {470, 0xFFFFEFEF}, {480, 0xFFFAD8D8}, {1000, 0xFFFFF2F2}};
        static const Stop danger_hot[] = {{0, 0xFFFFF4F4}, {470, 0xFFFFD6D6}, {480, 0xFFF5B4B4}, {1000, 0xFFFFE2E2}};
        static const Stop danger_down[] = {{0, 0xFFD94A4A}, {470, 0xFFB92B2B}, {480, 0xFF8F1818}, {1000, 0xFFA82323}};

        if (kind == JADE_TAB) {
            int n = id - IDC_NAV;
            BOOL active = (n == g_cur_tab);
            BOOL exp = (n == 4);
            if (exp) {
                fill_rrect_vgrad(&c, 0, 0, w, ht, S(5), active ? danger_hot : hot ? danger_idle : tab_idle, 4);
                stroke_rrect(&c, 0, 0, w, ht, S(5), active ? 0xFFC42B2B : hot ? 0xFFD97878 : 0xFFA3BDC9);
                if (active) fill_rect(&c, S(4), ht - S(3), w - S(8), S(2), 0xFFC41E1E);
                ink = 0xFFA41414;
            } else {
                fill_rrect_vgrad(&c, 0, 0, w, ht, S(5), active ? aqua : hot ? silver : tab_idle, 4);
                stroke_rrect(&c, 0, 0, w, ht, S(5), active ? 0xFF277A92 : hot ? 0xFF6B9AB0 : 0xFFA3BDC9);
                if (active) {
                    stroke_rrect(&c, 1, 1, w - 2, ht - 2, S(4), 0xCCFFFFFF);
                    fill_rect(&c, S(4), ht - S(3), w - S(8), S(2), 0xFF1A7C8E);
                }
                ink = active ? 0xFF0A3950 : 0xFF214A60;
            }
            face = active ? g_font_bold : g_font;
            Img im = jade_art(n == 4 ? 307 : 301 + n);
            draw_img_at(&c, &im, S(9), (ht - S(18)) / 2, S(18), S(18), 255);
            left = S(32);
        } else if (kind == JADE_CHECK) {
            int sz = S(14), y = (ht - sz) / 2;
            fill_rrect_vgrad(&c, 1, y, sz, sz, S(2), hot || down ? aqua : silver, 4);
            stroke_rrect(&c, 1, y, sz, sz, S(2), hot ? 0xFF1B9BA0 : 0xFF748E9E);
            if (SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                draw_line(&c, 1 + S(3), y + S(7), 1 + S(6), y + S(10), SF(2.2), 0xFF00765D, TRUE);
                draw_line(&c, 1 + S(6), y + S(10), 1 + S(11), y + S(4), SF(2.2), 0xFF00765D, TRUE);
            }
            left = S(21);
        } else if (kind == JADE_DANGER) {
            fill_rrect_vgrad(&c, 0, 0, w, ht, S(4), down ? danger_down : hot ? danger_hot : danger_idle, 4);
            stroke_rrect(&c, 0, 0, w, ht, S(4), down ? 0xFF8C1414 : 0xFFC83434);
            stroke_rrect(&c, 1, 1, w - 2, ht - 2, S(3), 0xADFFFFFF);
            ink = down ? 0xFFFFFFFF : 0xFFB41414;
            face = g_font_bold;
            fmt |= DT_CENTER;
        } else {
            BOOL primary = (id == 912 || id == 941);
            BOOL highlight = enabled && (hot || primary || focus);
            fill_rrect_vgrad(&c, 0, 0, w, ht, S(4), down ? blue : highlight ? aqua : silver, 4);
            stroke_rrect(&c, 0, 0, w, ht, S(4), highlight ? 0xFF277A92 : 0xFF93A7B6);
            stroke_rrect(&c, 1, 1, w - 2, ht - 2, S(3), 0xADFFFFFF);
            if (down) ink = 0xFFFFFFFF;
            if (primary) face = g_font_bold;
            if (kind == JADE_COMBO) {
                left = S(9); right -= S(22);
                int x = w - S(13), y = ht / 2;
                fill_tri(&c, x - S(4), y - S(2), x + S(4), y - S(2), x, y + S(3), ink);
            } else fmt |= DT_CENTER;
        }
    }

    text_at(&c, face, label, left, down ? 1 : 0, right - left, ht, fmt, ink);
    BitBlt(dc, 0, 0, w, ht, c.dc, 0, 0, SRCCOPY);
    canvas_free(&c);
    if (focus && !(SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
        InflateRect(&r, -2, -2); DrawFocusRect(dc, &r);
    }
}

/* Keep native button and combobox behavior, including BM_SETCHECK and tab stops. */
static LRESULT CALLBACK jade_control(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR kind)
{
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        jade_paint_control(h, dc, (int)kind);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        int cid = GetDlgCtrlID(h);
        if (cid && cid != g_hover_id) PostMessageW(g_hwnd, WM_APP_HOVER, (WPARAM)cid, 0);
        break;
    }
    case WM_SETFOCUS: {
        int cid = GetDlgCtrlID(h);
        if (cid && cid != g_hover_id) PostMessageW(g_hwnd, WM_APP_HOVER, (WPARAM)cid, 0);
        break;
    }
    case WM_NCDESTROY: RemoveWindowSubclass(h, jade_control, id); break;
    }
    LRESULT result = DefSubclassProc(h, msg, wp, lp);
    switch (msg) {
    case WM_MOUSEMOVE: case WM_MOUSELEAVE: case WM_SETFOCUS: case WM_KILLFOCUS:
    case WM_ENABLE: case BM_SETCHECK: case BM_SETSTATE: case WM_SETTEXT:
    case CB_SETCURSEL: case WM_LBUTTONUP: case WM_LBUTTONDOWN:
        InvalidateRect(h, NULL, FALSE); break;
    }
    return result;
}
