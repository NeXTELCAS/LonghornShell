/*
 * frame.c - the Jade glass frame of the Longhorn programs (Explorer, Control Panel, Settings, About).
 *
 * Clear Jade uses a layered window and per-pixel alpha. The desktop remains
 * sharp through the glass. Only the pane backgrounds share the tint. Optional blur and
 * acrylic use Windows composition on a non-layered window.
 *
 * Measured on the 4074 LHTools screenshots (an Explorer window at 1:1 over the green wallpaper):
 *   outer edge   1 px black at ~30 %, all round, rounded 7 px at the top
 *   highlight    1 px inside it: white on the top and right, aqua on the left (#C4FAE4) and bottom (#8CFFED) -
 *                the "jewel" refraction of the Jade glass
 *   glass        5 px veil on the sides and bottom (about 55 % grey-white over the desktop, a light sheen across
 *                the top and bottom), the header 73 px from the top edge in Explorer windows, 27 px otherwise
 *   client edge  1 px white glow at 45 % around the client and a 1 px black border; Explorer windows end the header
 *                in black, white, 1 px of glass and a teal line (#92F6E1) on top of the client
 *   caption      a glass strip hanging from the top edge, 8 px from the right: 24 / 25 / 40 x 13 px buttons
 *   maximized    the frame turns into dark glass, the strip into grey glass
 * Part of LonghornShell.exe; included by main.c.
 */

/* Start without WS_CAPTION. Removing just the client inset can leave Windows
   caption buttons visible through the glass. Keep native window commands and
   resizing, and let the shell alone handle the title strip. */
#define JADE_WINDOW_STYLE (WS_POPUP | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)
#define JADE_DIALOG_STYLE (WS_POPUP | WS_SYSMENU)
#define FR_SIDE 8       /* logical px from the outer edge to the client border */

typedef struct {
    HWND h;
    int w, hgt;         /* client (= window, or the work area when maximized) size, device px */
    int top;            /* logical px from the outer top edge to the client border */
    BOOL max, active, explorer, dialog;
    int cap_hot, cap_down;  /* caption buttons: 1 minimize, 2 maximize, 3 close */
    BOOL no_min, no_max;
    DWORD glass;
    BOOL glass_panes, glass_max;
} Frame;

enum { CAP_NONE, CAP_MIN, CAP_MAX, CAP_CLOSE };

#ifndef JADE_PAINT_ONLY
/* ---------------------------------------------------------------------------------------------------- DWM */
typedef struct { int AccentState, AccentFlags, GradientColor, AnimationId; } AccentPolicy;
typedef struct { int Attrib; void *pv; SIZE_T cb; } WinCompAttrData;
typedef BOOL (WINAPI *SetWindowCompositionAttribute_t)(HWND, WinCompAttrData *);

static void frame_blur(HWND h, DWORD mode, BOOL on)
{
    static SetWindowCompositionAttribute_t swca;
    static BOOL looked;
    if (!looked) {
        looked = TRUE;
        HMODULE u = GetModuleHandleW(L"user32.dll");
        swca = u ? (SetWindowCompositionAttribute_t)(void *)GetProcAddress(u, "SetWindowCompositionAttribute") : NULL;
    }
    if (mode == 2) {
        if (is_win11()) {
            DWORD bd = on ? 3 /* DWMSBT_TRANSIENTWINDOW */ : 1 /* DWMSBT_NONE */;
            if (SUCCEEDED(DwmSetWindowAttribute(h, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &bd, sizeof(bd)))) return;
        }
        if (!swca) return;
        AccentPolicy ap = { 0, 0, 0, 0 };
        if (on) {
            if (win_build_number() >= 17134) {
                ap.AccentState = 4; /* ACCENT_ENABLE_ACRYLICBLURBEHIND (Win10 1803+) */
                ap.AccentFlags = 2;
                ap.GradientColor = (int)0x99EEF4F6u;
            } else {
                ap.AccentState = 3; /* ACCENT_ENABLE_BLURBEHIND (Win10 1507-1709) */
            }
        }
        WinCompAttrData d = { 19 /* WCA_ACCENT_POLICY */, &ap, sizeof(ap) };
        swca(h, &d);
        return;
    }
    if (!swca) return;
    AccentPolicy ap = { (on && mode == 1) ? 3 /* ACCENT_ENABLE_BLURBEHIND */ : 0, 0, 0, 0 };
    WinCompAttrData d = { 19 /* WCA_ACCENT_POLICY */, &ap, sizeof(ap) };
    swca(h, &d);
}

static void frame_margins(Frame *f)
{
    MARGINS m;
    if (f->max) { m.cxLeftWidth = m.cxRightWidth = m.cyBottomHeight = 0; m.cyTopHeight = S(f->top) + 1; }
    else { m.cxLeftWidth = m.cxRightWidth = m.cyBottomHeight = S(FR_SIDE) + 1; m.cyTopHeight = S(f->top) + 1; }
    DwmExtendFrameIntoClientArea(f->h, &m);
}

static void frame_glass(Frame *f, DWORD mode)
{
    if (!f->h) return;
    if (mode > 2) mode = 0;
    LONG_PTR ex = GetWindowLongPtrW(f->h, GWL_EXSTYLE);
    if (f->glass && mode != f->glass) {
        frame_blur(f->h, f->glass, FALSE);
        MARGINS none = {0};
        DwmExtendFrameIntoClientArea(f->h, &none);
    }
    f->glass = mode;
    f->glass_panes = reg_dword(L"GlassPanes", 0) != 0;
    f->glass_max = reg_dword(L"GlassMaximized", 0) != 0;
    LONG_PTR next = mode ? ex & ~(LONG_PTR)WS_EX_LAYERED : ex | WS_EX_LAYERED;
    if (next != ex) SetWindowLongPtrW(f->h, GWL_EXSTYLE, next);
    if (mode) {
        frame_margins(f);
        frame_blur(f->h, mode, !f->max);
    }
    SetWindowPos(f->h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    InvalidateRect(f->h, NULL, FALSE);
}

static void frame_present(Frame *f, HDC dc, Canvas *c)
{
    if (!f->h || !c->dc || IsIconic(f->h) || c->w != f->w || c->h != f->hgt) return;
    if (GetWindowLongPtrW(f->h, GWL_EXSTYLE) & WS_EX_LAYERED) {
        POINT src = {0, 0};
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        SIZE sz = {c->w, c->h};
        GdiFlush();
        if (UpdateLayeredWindow(f->h, NULL, NULL, &sz, c->dc, &src, 0, &bf, ULW_ALPHA)) return;
        /* Reset a stale layered surface once (e.g. after a compositor change).
           An off-screen or minimized zero-size paint must not disable glass. */
        LONG_PTR style = GetWindowLongPtrW(f->h, GWL_EXSTYLE);
        SetWindowLongPtrW(f->h, GWL_EXSTYLE, style & ~(LONG_PTR)WS_EX_LAYERED);
        SetWindowLongPtrW(f->h, GWL_EXSTYLE, style);
        if (UpdateLayeredWindow(f->h, NULL, NULL, &sz, c->dc, &src, 0, &bf, ULW_ALPHA)) return;
        LOG(L"Jade alpha unavailable (%lu), falling back to GDI", GetLastError());
        SetWindowLongPtrW(f->h, GWL_EXSTYLE, style & ~(LONG_PTR)WS_EX_LAYERED);
        InvalidateRect(f->h, NULL, FALSE);
    }
    if (!f->glass) {
        /* GDI cannot display premultiplied pixels directly. Flatten against a
           light matte until the next glass refresh retries layered rendering. */
        for (size_t i = 0; i < (size_t)c->w * c->h; ++i)
            c->px[i] = blend_px(0xFFE4EBEF, c->px[i]);
    }
    BitBlt(dc, 0, 0, f->w, f->hgt, c->dc, 0, 0, SRCCOPY);
}

/* Seed the layered surface even before Windows requests its first repaint. */
static void frame_show(HWND h, int cmd)
{
    ShowWindow(h, cmd);
    RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_INTERNALPAINT);
}

/* once, after CreateWindow */
static void frame_attach(Frame *f)
{
    LONG_PTR style = GetWindowLongPtrW(f->h, GWL_STYLE);
    if (style & WS_CAPTION) SetWindowLongPtrW(f->h, GWL_STYLE, style & ~((LONG_PTR)WS_CAPTION));
    if (is_win11()) {
        DWORD corner = 2;             /* DWMWCP_ROUND: DWM clips the glass to rounded corners */
        DwmSetWindowAttribute(f->h, 33, &corner, sizeof(corner));
        DWORD none = 0xFFFFFFFE;      /* DWMWA_COLOR_NONE: no Windows 11 border line, the frame draws its own */
        DwmSetWindowAttribute(f->h, 34, &none, sizeof(none));
    }
    BOOL dark = FALSE;
    if (FAILED(DwmSetWindowAttribute(f->h, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark))))
        DwmSetWindowAttribute(f->h, 19 /* Win10 1809-1909 dark mode */, &dark, sizeof(dark));
    frame_glass(f, reg_dword(L"GlassBlur", 0));
}

/* WM_NCCALCSIZE: no standard frame; a maximized window keeps to the work area (Windows puts its frame off-screen) */
static LRESULT frame_nccalcsize(HWND h, WPARAM wp, LPARAM lp)
{
    if (!wp) return 0;
    NCCALCSIZE_PARAMS *p = (NCCALCSIZE_PARAMS *)lp;
    if (IsZoomed(h) && !(GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_LAYERED)) {
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromRect(&p->rgrc[0], MONITOR_DEFAULTTONEAREST), &mi)) p->rgrc[0] = mi.rcWork;
    }
    return 0;
}

/* the size or the maximized state changed */
static void frame_resized(Frame *f)
{
    RECT r;
    GetClientRect(f->h, &r);
    f->w = r.right;
    f->hgt = r.bottom;
    BOOL max = IsZoomed(f->h);
    if (max != f->max) {
        f->max = max;
        if (f->glass) {
            frame_margins(f);
            frame_blur(f->h, f->glass, !max);
        }
    }
}

#endif
/* ---------------------------------------------------------------------------------------------------- geometry */
static int frame_side(const Frame *f) { return f->max ? 0 : S(FR_SIDE); }

/* the client box: inside the 1 px client border */
static RECT frame_client(const Frame *f)
{
    int s = frame_side(f);
    RECT r = { s + (f->max ? 0 : 1), S(f->top) + 1, f->w - s - (f->max ? 0 : 1), f->hgt - s - (f->max ? 0 : 1) };
    return r;
}

static RECT frame_cap_rect(const Frame *f, int which)
{
    /* the strip: [border][min 24][sep][max 25][sep][close 40][border], 13 px high plus its bottom border */
    int right = f->w - S(f->max ? 5 : 8);
    int y = f->max ? S(1) : S(2);
    int wclose = S(40), wmax = S(25), wmin = S(24), sep = S(1) > 0 ? S(1) : 1;
    int xclose = right - S(1) - wclose;
    int xmax = xclose - sep - wmax, xmin = xmax - sep - wmin;
    RECT r = { 0, y, 0, y + S(13) };
    if (f->no_max) { xmax = xclose; xmin = f->no_min ? xclose : xclose - sep - wmin; }
    switch (which) {
    case CAP_MIN: r.left = xmin; r.right = xmin + wmin; break;
    case CAP_MAX: r.left = xmax; r.right = xmax + wmax; break;
    case CAP_CLOSE: r.left = xclose; r.right = xclose + wclose; break;
    default: r.left = (f->no_min && f->no_max ? xclose : xmin) - S(1); r.right = right; r.bottom += S(1); break;
    }
    return r;
}

static int frame_cap_hit(const Frame *f, int x, int y)
{
    for (int k = CAP_MIN; k <= CAP_CLOSE; k++) {
        if ((f->no_min || f->no_max) && k != CAP_CLOSE && (f->no_min && f->no_max)) continue;
        if (k == CAP_MIN && f->no_min) continue;
        if (k == CAP_MAX && f->no_max) continue;
        RECT r = frame_cap_rect(f, k);
        r.bottom += S(2);
        if (pt_in(&r, x, y)) return k;
    }
    return CAP_NONE;
}

/* WM_NCHITTEST in client coordinates; on_control: the app has a button or field under the point */
static LRESULT frame_hit(const Frame *f, int x, int y, BOOL on_control)
{
    if (frame_cap_hit(f, x, y)) return HTCLIENT;
    if (!f->max && !f->dialog) {
        int b = S(6), c = S(14);
        BOOL l = x < b, r = x >= f->w - b, t = y < b, bo = y >= f->hgt - b;
        BOOL lc = x < c, rc = x >= f->w - c, tc = y < c, bc = y >= f->hgt - c;
        if ((t && lc) || (l && tc)) return HTTOPLEFT;
        if ((t && rc) || (r && tc)) return HTTOPRIGHT;
        if ((bo && lc) || (l && bc)) return HTBOTTOMLEFT;
        if ((bo && rc) || (r && bc)) return HTBOTTOMRIGHT;
        if (l) return HTLEFT;
        if (r) return HTRIGHT;
        if (t) return HTTOP;
        if (bo) return HTBOTTOM;
    }
    if (on_control) return HTCLIENT;
    if (y < S(f->top)) return HTCAPTION;
    if (!f->max && (x < S(FR_SIDE) || x >= f->w - S(FR_SIDE) || y >= f->hgt - S(FR_SIDE))) return HTCAPTION;
    return HTCLIENT;
}

/* ---------------------------------------------------------------------------------------------------- painting */
/* the veil of the Jade glass, a function of the distance from the top edge (logical px) - web CSS --frame-bg */
typedef struct { double at; int r, g, b; double a; } VeilStop;

static uint32_t veil_at(double y, double h)
{
    VeilStop st[] = {
        { 0, 205, 207, 210, .43 }, { 24, 207, 210, 212, .46 }, { 30, 208, 212, 215, .55 }, { 48, 225, 229, 232, .55 },
        { 66, 240, 242, 244, .60 }, { 80, 240, 242, 244, .62 }, { 96, 240, 243, 242, .92 }, { 160, 232, 236, 236, .90 },
        { 210, 170, 177, 186, .44 }, { 240, 165, 172, 182, .40 }, { h - 150, 165, 172, 182, .40 }, { h - 14, 205, 212, 220, .55 },
        { h - 8, 168, 182, 202, .32 }, { h, 168, 182, 202, .32 },
    };
    int n = (int)(sizeof(st) / sizeof(st[0]));
    /* short windows: the stops near the bottom win */
    for (int i = 1; i < n; i++) if (st[i].at < st[i - 1].at) st[i].at = st[i - 1].at;
    int k = 0;
    while (k + 1 < n && y >= st[k + 1].at) k++;
    if (k + 1 >= n) k = n - 2;
    double span = st[k + 1].at - st[k].at, t = span > 0 ? (y - st[k].at) / span : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    double a = st[k].a + (st[k + 1].a - st[k].a) * t;
    int r = (int)(st[k].r + (st[k + 1].r - st[k].r) * t), g = (int)(st[k].g + (st[k + 1].g - st[k].g) * t), b = (int)(st[k].b + (st[k + 1].b - st[k].b) * t);
    return with_alpha((uint32_t)(r << 16 | g << 8 | b), a);
}

/* the light across the glass: bright over the left fifth, clear in the middle, brighter again at the right */
static double sheen_at(double fx)
{
    static const double P[][2] = { { 0, .45 }, { .12, .43 }, { .21, .18 }, { .25, .15 }, { .36, 0 }, { .71, 0 }, { .76, .12 }, { .86, .18 }, { 1, .32 } };
    int n = 9, k = 0;
    while (k + 1 < n && fx >= P[k + 1][0]) k++;
    if (k + 1 >= n) return P[n - 1][1];
    double t = (fx - P[k][0]) / (P[k + 1][0] - P[k][0]);
    return P[k][1] + (P[k + 1][1] - P[k][1]) * t;
}

static double sheen_mask(double y, double h)   /* web CSS mask: full to 80 px, gone by 125 px, back in the last 14..8 px */
{
    if (y <= 80) return 1;
    if (y < 125) return 1 - (y - 80) / 45;
    if (y < h - 14) return 0;
    if (y < h - 8) return (y - (h - 14)) / 6;
    return 1;
}

/* a pixel of the 1 px rings (edge and highlight) follows the rounded outline: coverage of the ring at distance d */
static void frame_ring(Canvas *c, int w, int h, double rt, double rb, double inset, uint32_t top, uint32_t right, uint32_t bottom, uint32_t left)
{
    double x0 = inset, y0 = inset, x1 = w - inset, y1 = h - inset;
    double rtt = rt - inset > 0 ? rt - inset : 0, rbb = rb - inset > 0 ? rb - inset : 0;
    int band = (int)ceil(fmax(rt, rb)) + 2;
    for (int y = 0; y < h; y++) {
        BOOL edge_row = y < band + (int)inset + 1 || y >= h - band - (int)inset - 1;
        for (int x = 0; x < w; x++) {
            if (!edge_row && x > (int)inset + 2 && x < w - (int)inset - 3) { x = w - (int)inset - 3; continue; }
            double d = rrect_sd(x + 0.5, y + 0.5, x0, y0, x1 - x0, y1 - y0, rtt, rtt, rbb, rbb);
            double cov = fmin(0.5 - d, 1.0) - fmax(0.0, fmin(0.5 - (d + 1.0), 1.0));
            if (cov <= 0) continue;
            /* colour by side: nearest edge */
            double dl = x + 0.5 - x0, dr = x1 - (x + 0.5), dt = y + 0.5 - y0, db = y1 - (y + 0.5);
            uint32_t col;
            double m = fmin(fmin(dl, dr), fmin(dt, db));
            if (m == dt) col = top;
            else if (m == db) col = bottom;
            else if (m == dl) col = left;
            else col = right;
            plot_cov(c, x, y, col, cov);
        }
    }
}

static void cap_glyph(Canvas *c, int which, int gx, int gy, uint32_t ink, uint32_t outline)
{
    static const char *MIN[] = { "111111111", "011111110", "001111100", "000111000", "000010000" };
    static const char *MAX[] = { "000010000", "000111000", "001111100", "011111110", "111111111" };
    static const char *CLOSE[] = { "111000111", "011101110", "001111100", "000111000", "000111000", "001111100", "011101110", "111000111" };
    const char **g = which == CAP_MIN ? MIN : which == CAP_MAX ? MAX : CLOSE;
    int rows = which == CAP_CLOSE ? 8 : 5;
    if (outline) {
        static const int O[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++)
            for (int r = 0; r < rows; r++)
                for (int i = 0; i < 9; i++)
                    if (g[r][i] == '1') fill_rect(c, gx + S(i) + O[k][0], gy + S(r) + O[k][1], S(i+1)-S(i), S(r+1)-S(r), outline);
    }
    for (int r = 0; r < rows; r++)
        for (int i = 0; i < 9; i++)
            if (g[r][i] == '1') set_rect(c, gx + S(i), gy + S(r), S(i+1)-S(i), S(r+1)-S(r), ink);
}

static void frame_paint_caption(Frame *f, Canvas *c)
{
    RECT all = frame_cap_rect(f, CAP_NONE);
    int x = all.left, y = all.top, w = all.right - all.left, h = all.bottom - all.top;
    if (f->max) {
        static const Stop st[] = { { 0, 0xFFD8D8D9 }, { 77, 0xFFD8D8D9 }, { 78, 0xFFB1B1B3 }, { 460, 0xFF838385 }, { 461, 0xFF3C3C41 },
                                   { 845, 0xFF3F3F44 }, { 846, 0xFF838388 }, { 1000, 0xFF838388 } };
        fill_rrect_fn(c, x, y, w, h, 0, 0, S(3), S(3), rowc_vgrad, &(VGradCtx){ st, 8, h });
        stroke_rrect(c, x, y - S(3), w, h + S(3), S(3), 0xFF2D2D33);
    } else {
        /* the glass darkens what is behind it; a white gloss over the top half, the last row lighter */
        fill_rrect_fn(c, x, y, w, h, 0, 0, S(3), S(3), rowc_solid, &(uint32_t){ f->active ? 0x5A1E2A1E : 0x3C1E2A1E });
        static const Stop gl[] = { { 0, 0xC9FFFFFF }, { 77, 0xC9FFFFFF }, { 78, 0x99FFFFFF }, { 460, 0x52FFFFFF }, { 461, 0x00FFFFFF },
                                   { 845, 0x14FFFFFF }, { 846, 0x6BFFFFFF }, { 1000, 0x6BFFFFFF } };
        fill_rrect_fn(c, x, y, w, h, 0, 0, S(3), S(3), rowc_vgrad, &(VGradCtx){ gl, 8, h });
        /* dark rim (no top) and a white outer glow */
        fill_rect(c, x, y, 1, h - S(2), 0x42000000);
        fill_rect(c, x + w - 1, y, 1, h - S(2), 0x42000000);
        fill_rect(c, x + S(2), y + h - 1, w - S(4), 1, 0x42000000);
        fill_rect(c, x - 1, y, 1, h - S(2), 0xCCFFFFFF);
        fill_rect(c, x + w, y, 1, h - S(2), 0xCCFFFFFF);
        fill_rect(c, x + S(2), y + h, w - S(4), 1, 0xCCFFFFFF);
        plot_cov(c, x + S(1), y + h - 1, 0x42000000, 0.7);
        plot_cov(c, x + w - 1 - S(1), y + h - 1, 0x42000000, 0.7);
    }
    for (int k = CAP_MIN; k <= CAP_CLOSE; k++) {
        if (k == CAP_MIN && f->no_min) continue;
        if (k == CAP_MAX && f->no_max) continue;
        RECT r = frame_cap_rect(f, k);
        int bw = r.right - r.left, bh = r.bottom - r.top;
        BOOL hot = f->cap_hot == k, down = f->cap_down == k && hot;
        if (down) fill_rect(c, r.left, r.top, bw, bh, 0x2E000000);
        else if (hot && k == CAP_CLOSE) {
            static const Stop cs[] = { { 0, 0xFFEF9A84 }, { 550, 0xFFD0472F }, { 1000, 0xFFB8321D } };
            fill_rrect_fn(c, r.left, r.top, bw, bh, 0, 0, k == CAP_CLOSE ? S(2) : 0, 0, rowc_vgrad, &(VGradCtx){ cs, 3, bh });
        } else if (hot) {
            static const Stop hs[] = { { 0, 0x9AD8F6FF }, { 1000, 0x4888D4F5 } };
            static const Stop hsm[] = { { 0, 0x80FFFFFF }, { 1000, 0x33FFFFFF } };
            fill_vgrad(c, r.left, r.top, bw, bh, f->max ? hsm : hs, 2);
        }
        /* fading inner highlights on both sides of every button */
        static const Stop hi[] = { { 0, 0x8CFFFFFF }, { 1000, 0x2EFFFFFF } };
        if (!f->max || 1) {
            fill_vgrad(c, r.left, r.top + S(1), 1, bh - S(2), hi, 2);
            fill_vgrad(c, r.right - 1, r.top + S(1), 1, bh - S(2), hi, 2);
        }
        if (k != CAP_MIN && !(k == CAP_CLOSE && f->no_min && f->no_max))
            fill_rect(c, r.left - S(1), r.top, S(1) > 0 ? S(1) : 1, bh, f->max ? 0xFF2D2D33 : 0x4D000000);
        int gx, gy;
        if (k == CAP_CLOSE) { gx = r.left + S(15); gy = r.top + S(2); }
        else { gx = r.left + S(8); gy = r.top + (k == CAP_MAX ? S(3) : S(4)); }
        uint32_t ink = f->active || hot ? 0xFFFFFFFF : 0xFFE8ECEC;
        cap_glyph(c, k, gx, gy, ink, f->max ? 0x66000000 : 0x38000000);
    }
}

/* the frame and the glass of the header; the app paints the client box (frame_client) afterwards */
static void frame_paint(Frame *f, Canvas *c)
{
    int w = c->w, h = c->h;
    double sw = w / g_s, sh = h / g_s;
    canvas_clear(c);
    if (f->max) {
        /* Dark Jade remains readable over a bright wallpaper. */
        uint32_t alpha = !f->glass && f->glass_max ? 0xAC000000u : 0xFF000000u;
        int top = S(f->top) + 1;
        for (int x = 0; x < w; x++) {
            double t = (double)x / (w > 1 ? w - 1 : 1);
            int v = t < .28 ? 0x3d : t < .46 ? 0x3d + (int)((t - .28) / .18 * 7) : t < .62 ? 0x44 - (int)((t - .46) / .16 * 2) : t < .80 ? 0x42 - (int)((t - .62) / .18 * 9) : 0x39 - (int)((t - .80) / .20 * 3);
            if (alpha != 0xFF000000u) v -= 29;
            set_rect(c, x, 0, 1, top, alpha | (uint32_t)(v << 16 | v << 8 | v));
        }
        fill_rect(c, 0, 0, w, 1, 0xFF5A5A5A);
    } else {
        /* the veil, row by row, with the sheen across the top and the bottom */
        for (int y = 0; y < h; y++) {
            double ly = (y + 0.5) / g_s;
            uint32_t v = veil_at(ly, sh);
            if (!f->active) v = lerp_argb(v, with_alpha(0xFFFFFF, ((v >> 24) / 255.0) * 0.84 + 0.16), 128);
            uint32_t pv = premul(v);
            uint32_t *row = c->px + (size_t)y * w;
            double sm = sheen_mask(ly, sh);
            if (sm <= 0) { for (int x = 0; x < w; x++) row[x] = pv; continue; }
            for (int x = 0; x < w; x++) {
                double fx = (x + 0.5) / w;
                double s = sheen_at(fx) * sm, dk = 0;
                if (fx > .46 && fx < .68) dk = (fx < .56 ? (fx - .46) / .10 : (.68 - fx) / .12) * .12 * sm;
                uint32_t p = pv;
                if (s > 0) p = blend_px(p, premul(with_alpha(0xFFFFFF, s)));
                if (dk > 0) p = blend_px(p, premul(with_alpha(0x000000, dk)));
                row[x] = p;
            }
        }
        (void)sw;
        /* the jewel edges: a dark outer line, then the highlight - white top and right, aqua left and bottom */
        double rt = SF(7), rb = SF(4);
        uint32_t edge = f->active ? 0x55000000 : 0x40000000;
        frame_ring(c, w, h, rt, rb, 0, edge, edge, edge, edge);
        if (f->active) frame_ring(c, w, h, rt, rb, 1, 0xDDFFFFFF, 0xD0FFFFFF, 0xE08CFFED, 0xD8C4FAE4);
        else frame_ring(c, w, h, rt, rb, 1, 0xB0FFFFFF, 0xA0FFFFFF, 0xA0B8F4EA, 0xA0D6F6EE);
        /* corners outside the rounded outline stay clear */
        for (int y = 0; y < (int)ceil(rt) + 1 && y < h; y++)
            for (int x = 0; x < w; x++) {
                if (x > (int)ceil(rt) + 1 && x < w - (int)ceil(rt) - 2) { x = w - (int)ceil(rt) - 2; continue; }
                double d = rrect_sd(x + 0.5, y + 0.5, 0, 0, w, h, rt, rt, rb, rb);
                if (d > 0.5) c->px[(size_t)y * w + x] = 0;
                else if (d > -0.5) c->px[(size_t)y * w + x] = scale_px(c->px[(size_t)y * w + x], (uint32_t)((0.5 - d) * 256));
            }
        for (int y = h - (int)ceil(rb) - 1; y < h; y++) {
            if (y < 0) continue;
            for (int x = 0; x < w; x++) {
                if (x > (int)ceil(rb) + 1 && x < w - (int)ceil(rb) - 2) { x = w - (int)ceil(rb) - 2; continue; }
                double d = rrect_sd(x + 0.5, y + 0.5, 0, 0, w, h, rt, rt, rb, rb);
                if (d > 0.5) c->px[(size_t)y * w + x] = 0;
                else if (d > -0.5) c->px[(size_t)y * w + x] = scale_px(c->px[(size_t)y * w + x], (uint32_t)((0.5 - d) * 256));
            }
        }
    }
    /* the client box: a white glow around it and a black border */
    RECT cl = frame_client(f);
    int bx = cl.left - 1, by = cl.top - 1, bw = cl.right - cl.left + 2, bh = cl.bottom - cl.top + 2;
    if (!f->max) {
        frame_rect(c, bx - 1, by - 1, bw + 2, bh + 2, f->active ? 0x73FFFFFF : 0x5AFFFFFF);
        frame_rect(c, bx, by, bw, bh, 0xFF000000);
    } else fill_rect(c, 0, by, w, 1, 0xFF040404);
    if (f->explorer) {
        /* under the glass of the header: black, white, a line of glass, then the teal edge of the client */
        int y = by;
        fill_rect(c, bx, y - 3, bw, 1, f->max ? 0xFF040404 : 0xFF0A0B0A);
        fill_rect(c, bx, y - 2, bw, 1, f->max ? 0xFFD0D0D0 : 0xE6FFFFFF);
        set_rect(c, cl.left, y, cl.right - cl.left, 1, 0xFF92F6E1);
    }
    frame_paint_caption(f, c);
}

#ifndef JADE_PAINT_ONLY
/* the title of a plain (non-Explorer) window, left in the title bar, black with a white glow (white when maximized) */
static void frame_title(Frame *f, Canvas *c, const wchar_t *title, const Img *icon)
{
    int x = frame_side(f) + S(8), y = S(f->max ? 2 : 4), hh = S(20);
    if (icon && icon->px) { draw_img_at(c, icon, x, y + S(2), S(16), S(16), f->active ? 255 : 190); x += S(16) + S(9); }
    RECT cap = frame_cap_rect(f, CAP_NONE);
    RECT r = { x, y, cap.left - S(8), y + hh };
    TextFx fx;
    memset(&fx, 0, sizeof(fx));
    if (f->max) { fx.shadow = 0xFF000000; fx.sdy = S(1) > 0 ? S(1) : 1; }
    else { fx.glow = 0xFFFFFFFF; fx.glow_r = S(3); fx.glow_boost = 64; }
    text_fx(c, font(12, FW_NORMAL), title, r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, f->max ? 0xFFFFFFFF : (f->active ? 0xFF000000 : 0xB3000000), &fx);
}

/* WM_LBUTTONDOWN / MOUSEMOVE / LBUTTONUP for the caption buttons; returns TRUE when the event was theirs */
static BOOL frame_mouse(Frame *f, UINT msg, int x, int y)
{
    int k = frame_cap_hit(f, x, y);
    switch (msg) {
    case WM_MOUSEMOVE:
        if (f->cap_down && GetCapture() != f->h) {
            f->cap_down = 0;
            InvalidateRect(f->h, NULL, FALSE);
        }
        if (k != f->cap_hot) { f->cap_hot = k; InvalidateRect(f->h, NULL, FALSE); }
        return f->cap_down != 0;
    case WM_LBUTTONDOWN:
        if (!k) return FALSE;
        f->cap_down = k;
        f->cap_hot = k;
        SetCapture(f->h);
        InvalidateRect(f->h, NULL, FALSE);
        return TRUE;
    case WM_LBUTTONUP:
        if (!f->cap_down) return FALSE;
        {
            int was = f->cap_down;
            f->cap_down = 0;
            ReleaseCapture();
            InvalidateRect(f->h, NULL, FALSE);
            if (k == was) {
                if (k == CAP_MIN) ShowWindow(f->h, SW_MINIMIZE);
                else if (k == CAP_MAX) ShowWindow(f->h, IsZoomed(f->h) ? SW_RESTORE : SW_MAXIMIZE);
                else if (k == CAP_CLOSE) PostMessageW(f->h, WM_CLOSE, 0, 0);
            }
        }
        return TRUE;
    case WM_CAPTURECHANGED:
        if (f->cap_down) { f->cap_down = 0; InvalidateRect(f->h, NULL, FALSE); }
        return FALSE;
    case WM_MOUSELEAVE:
        if (f->cap_hot) { f->cap_hot = 0; InvalidateRect(f->h, NULL, FALSE); }
        return FALSE;
    }
    return FALSE;
}

/* the window menu (Alt+Space, right-click on the glass) as a 4074 menu */
static void frame_sysmenu_cb(int id, MenuItem *it);
static HWND g_sysmenu_target;

static void frame_sysmenu(HWND h, int x, int y)
{
    static MenuDef *def;
    BOOL max = IsZoomed(h), min = IsIconic(h);
    LONG style = GetWindowLongW(h, GWL_STYLE);
    menu_close_all();
    if (def) menu_free(def);
    def = menu_new(MK_STATIC, FALSE);
    if (!def) return;
    menu_add(def, tr(L"Restore"), SC_RESTORE, (!max && !min) ? MI_DISABLED : 0);
    menu_add(def, tr(L"Move"), SC_MOVE, max ? MI_DISABLED : 0);
    menu_add(def, tr(L"Size"), SC_SIZE, max || !(style & WS_THICKFRAME) ? MI_DISABLED : 0);
    menu_add(def, tr(L"Minimize"), SC_MINIMIZE, min || !(style & WS_MINIMIZEBOX) ? MI_DISABLED : 0);
    menu_add(def, tr(L"Maximize"), SC_MAXIMIZE, max || !(style & WS_MAXIMIZEBOX) ? MI_DISABLED : 0);
    menu_sep(def);
    menu_add(def, tr(L"Close\tAlt+F4"), SC_CLOSE, MI_BOLD);
    def->minw = 160;
    g_sysmenu_target = h;
    menu_show(def, x, y, FALSE, frame_sysmenu_cb, h);
}

static void frame_sysmenu_cb(int id, MenuItem *it)
{
    (void)it;
    if (g_sysmenu_target && IsWindow(g_sysmenu_target)) PostMessageW(g_sysmenu_target, WM_SYSCOMMAND, (WPARAM)id, 0);
}

#endif
