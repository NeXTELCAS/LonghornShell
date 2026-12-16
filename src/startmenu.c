/*
 * startmenu.c - the Start menu of build 4074 (Jade): a black program column (pinned Internet and E-mail, the most
 * used programs, All Programs), the white rounded places panel, and Log Off / Stand by with the turn-off menu.
 * Layout from shell.css (#startmenu, .sm-*): 380 x 565 logical px above the taskbar.
 * Part of LonghornShell.exe; included by main.c.
 */

#define SM_W 380
#define SM_H 565
#define SM_SH_R 10  /* canvas room for the shadow (box-shadow: 2px -1px 8px) */
#define SM_SH_T 10

enum { SK_PROG, SK_ALLPROG, SK_PLACE, SK_LOGOFF, SK_STANDBY, SK_TURNOFF };
#define SF_BOLD  1
#define SF_TWO   2
#define SF_ARROW 4
#define SF_PIN   8

enum {
    A_NONE, A_WEB, A_MAIL, A_MEDIA, A_EXPLORER, A_SETTINGS, A_NOTEPAD, A_PAINT, A_CONTROL, A_ALLPROG,
    A_DOCS, A_RECENT, A_PHOTOS, A_CONTACTS, A_GAMES, A_MUSIC, A_COMPUTER, A_CPANEL, A_DEFAULTS, A_PRINTERS, A_HARDWARE,
    A_HELP, A_SEARCH, A_RUN, A_LOGOFF, A_STANDBY, A_TURNOFF
};

typedef struct {
    int kind, action, flags;
    const wchar_t *icon;
    wchar_t label[64], sub[80];
    double x, y, w, h;      /* logical px, relative to the menu box */
    Img img;
} SmItem;

static SmItem g_smi[40];
static int g_nsmi, g_sm_hot = -1, g_sm_key = -1, g_sm_menu_from = -1;
static BOOL g_sm_open, g_sm_kbd;
static Canvas g_sm_cv, g_sm_base;
static DWORD g_sm_t_open, g_sm_t_close;
static int g_sm_x, g_sm_y;                 /* window position (device px) */
static MenuDef *g_allprog, *g_recent, *g_turnoff;
static DWORD g_allprog_t;
static int g_sm_anim;                      /* 0..256 fade-in */

static void sm_close(void);
static void fly_close(void);
static void taskbar_paint(void);
static void session_logoff_prompt(void);
static void session_power(int what);
#define PW_STANDBY   1
#define PW_HIBERNATE 2
#define PW_NOWAKE    3
#define PW_SHUTDOWN  4
#define PW_RESTART   5
#define PW_LOGOFF    6
#define PW_LOCK      7

static SmItem *sm_add(int kind, int action, int flags, const wchar_t *icon, const wchar_t *label, const wchar_t *sub,
                      double x, double y, double w, double h)
{
    if (g_nsmi >= 40) return NULL;
    SmItem *it = &g_smi[g_nsmi++];
    memset(it, 0, sizeof(*it));
    it->kind = kind;
    it->action = action;
    it->flags = flags;
    it->icon = icon;
    str_copy(it->label, tr(label), 64);
    str_copy(it->sub, sub ? sub : L"", 80);
    it->x = x; it->y = y; it->w = w; it->h = h;
    return it;
}

/* the browser and mail program the user has chosen, by the names Windows gives them */
static void assoc_name(const wchar_t *proto, wchar_t *out, DWORD n, const wchar_t *def)
{
    DWORD cch = n;
    if (g_demo || AssocQueryStringW(ASSOCF_NOTRUNCATE, ASSOCSTR_FRIENDLYAPPNAME, proto, L"open", out, &cch) != S_OK || !out[0]) str_copy(out, def, n);
}

static void sm_build(void)
{
    for (int i = 0; i < g_nsmi; i++) img_free(&g_smi[i].img);
    g_nsmi = 0;
    wchar_t web[80], mail[80];
    assoc_name(L"http", web, 80, L"Microsoft Edge");
    assoc_name(L"mailto", mail, 80, L"Outlook");
    /* left column: .sm-left padding-top 4, .sm-list padding 2 2 0 6, items 40 px */
    double x = 6, w = 185, y = 6;
    sm_add(SK_PROG, A_WEB, SF_PIN | SF_BOLD, L"sm-internet", L"Internet", web, x, y, w, 40); y += 40;
    sm_add(SK_PROG, A_MAIL, SF_PIN | SF_BOLD, L"sm-email", L"E-mail", mail, x, y, w, 40); y += 40;
    y += 9; /* .sm-sep: 4 + 1 + 4 */
    sm_add(SK_PROG, A_MEDIA, 0, L"sm-wmp", L"Windows Media Player", NULL, x, y, w, 40); y += 40;
    sm_add(SK_PROG, A_EXPLORER, 0, L"sm-explorer", L"File Explorer", NULL, x, y, w, 40); y += 40;
    sm_add(SK_PROG, A_SETTINGS, 0, L"sm-settings", L"Settings", NULL, x, y, w, 40); y += 40;
    sm_add(SK_PROG, A_NOTEPAD, 0, L"sm-notepad", L"Notepad", NULL, x, y, w, 40); y += 40;
    sm_add(SK_PROG, A_PAINT, 0, L"sm-paint", L"Paint", NULL, x, y, w, 40); y += 40;
    sm_add(SK_PROG, A_CONTROL, 0, L"set-longhorn", L"Longhorn Control", NULL, x, y, w, 40);
    sm_add(SK_ALLPROG, A_ALLPROG, SF_BOLD, L"allprograms", L"All &Programs", NULL, 6, 493, 183, 28);
    /* places panel: x 193..375, padding 1 6 6 */
    double px = 199, pw = 170, py = 5;
    struct { int a, f; const wchar_t *ic, *t; } pl[] = {
        { A_DOCS, SF_BOLD, L"pl-documents", L"Documents" }, { A_RECENT, SF_BOLD | SF_ARROW, L"pl-recent", L"Recent Items" },
        { A_PHOTOS, SF_BOLD, L"pl-photos", L"Photos and Videos" }, { A_CONTACTS, SF_BOLD, L"pl-contacts", L"Contacts" },
        { A_GAMES, SF_BOLD, L"pl-games", L"Games" }, { A_MUSIC, SF_BOLD, L"pl-music", L"Music" },
        { A_COMPUTER, SF_BOLD, L"pl-computer", L"Computer" }, { 0, 0, NULL, NULL },
        { A_CPANEL, 0, L"pl-controlpanel", L"&Control Panel" }, { A_DEFAULTS, SF_TWO, L"pl-defaults", L"Set Program Access and Defaults" },
        { A_PRINTERS, 0, L"pl-printers", L"Printers and Faxes" }, { A_HARDWARE, 0, L"pl-hardware", L"Hardware and Devices" },
        { 0, 0, NULL, NULL },
        { A_HELP, 0, L"pl-help", L"&Help and Support" }, { A_SEARCH, 0, L"pl-search", L"&Search" }, { A_RUN, 0, L"pl-run", L"&Run..." },
    };
    for (size_t i = 0; i < sizeof(pl) / sizeof(pl[0]); i++) {
        if (!pl[i].a) { py += 4; continue; } /* .sm-psep: margin 2 + 1 + 1 */
        sm_add(SK_PLACE, pl[i].a, pl[i].f, pl[i].ic, pl[i].t, NULL, px, py, pw, 36);
        py += 36;
    }
    /* power row: right-aligned in x 193..373, 31 px tall at y 529 */
    HFONT f = font(12, FW_NORMAL);
    SIZE lo = text_measure(f, tr(L"&Log Off"), 0, DT_SINGLELINE | TF_PREFIX), sb = text_measure(f, tr(L"Stand by"), 0, DT_SINGLELINE);
    double low = 1 + 4 + 19 + 6 + lo.cx / g_s + 6 + 1, sbw = 1 + 4 + 19 + 6 + sb.cx / g_s + 8, arw = 16;
    double right = 373;
    double split_x = right - (sbw + arw + 1);
    sm_add(SK_TURNOFF, A_TURNOFF, 0, NULL, L"", NULL, split_x + sbw, 529, arw + 1, 31);
    sm_add(SK_STANDBY, A_STANDBY, 0, L"standby", L"Stand by", NULL, split_x, 529, sbw, 31);
    sm_add(SK_LOGOFF, A_LOGOFF, 0, L"logoff", L"&Log Off", NULL, split_x - 2 - low, 529, low, 31);
    for (int i = 0; i < g_nsmi; i++) if (g_smi[i].icon) img_load(g_smi[i].icon, &g_smi[i].img);
}

enum { SMM_NORMAL, SMM_ALL, SMM_SEARCH };
static void tip_hide(void);
#define WM_APP_APPS (WM_APP + 60)
#define T_SMICONS 62
#define T_SMCARET 63
#include "smlist.c"

static RECT sm_dev(const SmItem *it)
{
    RECT r = { S(it->x), S(SM_SH_T + it->y), S(it->x + it->w), S(SM_SH_T + it->y + it->h) };
    return r;
}

/* the colour of the frame's horizontal gradient at logical x */
static uint32_t sm_frame_col(double x)
{
    static const double pos[] = { 0, 5, 12, 38, 380 };
    static const uint32_t col[] = { 0xFF5F6366, 0xFF3A3D40, 0xFF1D1E20, 0xFF050505, 0xFF000000 };
    for (int k = 0; k < 4; k++)
        if (x < pos[k + 1]) return lerp_argb(col[k], col[k + 1], (int)((x - pos[k]) / (pos[k + 1] - pos[k]) * 256));
    return col[4];
}

/* multiplies the pixels of the top-right corner square by the coverage of a circle of radius r (device px) */
static void clip_corner_tr(Canvas *c, int right, int top, double r)
{
    int n = (int)ceil(r);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int x = right - n + i, y = top + j;
            if (x < 0 || y < 0 || x >= c->w || y >= c->h) continue;
            double cx = right - r, cy = top + r;
            double px = x + 0.5, py = y + 0.5;
            if (px < cx || py > cy) continue;
            double d = hypot(px - cx, py - cy) - r;
            double cov = 0.5 - d;
            if (cov >= 1) continue;
            uint32_t *p = &c->px[(size_t)y * c->w + x];
            *p = cov <= 0 ? 0 : scale_px(*p, (uint32_t)(cov * 256));
        }
}

static void sm_paint_base(void)
{
    int W = S(SM_W + SM_SH_R), H = S(SM_H + SM_SH_T);
    if (!canvas_make(&g_sm_base, W, H)) return;
    Canvas *c = &g_sm_base;
    canvas_clear(c);
    int bx = 0, by = S(SM_SH_T), bw = S(SM_W), bh = S(SM_H);
    /* shadow */
    uint8_t *a = (uint8_t *)calloc((size_t)W * H, 1);
    if (a) {
        int sx = S(2), sy = by - S(1);
        for (int j = sy; j < by + bh && j < H; j++) if (j >= 0) memset(a + (size_t)j * W + sx, 255, (size_t)(bw < W - sx ? bw : W - sx));
        box_blur(a, W, H, S(4));
        for (int j = by + bh - S(2); j < H; j++) memset(a + (size_t)j * W, 0, (size_t)W); /* nothing under the taskbar */
        coverage_paint(c, a, W, H, 0, 0, 0x80000000, 16);
        free(a);
    }
    /* the box: the 1 px black border on top and right, the gradient inside, the round top-right corner */
    Canvas box;
    memset(&box, 0, sizeof(box));
    if (canvas_make(&box, bw, bh)) {
        canvas_clear(&box);
        for (int i = 0; i < bw; i++) {
            uint32_t col = premul(sm_frame_col((i + 0.5) / g_s));
            for (int j = 1; j < bh; j++) box.px[(size_t)j * bw + i] = col;
        }
        set_rect(&box, 0, 0, bw, 1, 0xFF000000);
        set_rect(&box, bw - 1, 0, 1, bh, 0xFF000000);
        fill_rect(&box, 0, 1, bw - 1, 1, 0x33FFFFFF); /* inset 0 1px 0 rgb(255 255 255 / .2) */
        clip_corner_tr(&box, bw, 0, SF(6));
        /* the inner corner: re-draw the black border arc */
        for (int j = 0; j < (int)ceil(SF(6)); j++)
            for (int i = bw - (int)ceil(SF(6)); i < bw; i++) {
                double cx = bw - SF(6), cy = SF(6), px = i + 0.5, py = j + 0.5;
                if (px < cx || py > cy) continue;
                double d = hypot(px - cx, py - cy);
                double cov = fmin(1, fmax(0, SF(6) - d + 0.5)) - fmin(1, fmax(0, SF(6) - 1 - d + 0.5));
                if (cov > 0) { uint32_t *p = &box.px[(size_t)j * bw + i]; uint32_t k = (uint32_t)(cov * 256); *p = scale_px(*p, 256 - k) + scale_px(0xFF000000, k); }
            }
        draw_img(c, (Img *)&box, bx, by, bw, bh, 0, 0, bw, bh, 255);
        canvas_free(&box);
    }
    /* places panel: x 193..375, y 4..525, radius 6, outer ring rgb(0 0 0 / .4), inner ring #e8e8e8 */
    int px = S(193), py = by + S(4), pw = S(375) - S(193), ph = S(525) - S(4);
    fill_rrect(c, px - 1, py - 1, pw + 2, ph + 2, SF(6) + 1, 0x66000000);
    set_rect(c, px + S(3), py + S(3), pw - S(6), ph - S(6), 0xFFFFFFFF); /* punch through the ring's alpha inside */
    fill_rrect(c, px, py, pw, ph, SF(6), 0xFFFFFFFF);
    stroke_rrect(c, px, py, pw, ph, SF(6), 0xFFE8E8E8);
    /* bottom separator of the left column (above All Programs / Back): 1 px, white .35 fading out at both ends */
    {
        int y = by + S(489);
        int x0 = S(6 + 40), x1 = S(191 - 10);
        for (int i = x0; i < x1; i++) {
            double t = (double)(i - x0) / (x1 - x0);
            double al = t < .2 ? t / .2 : (t > .8 ? (1 - t) / .2 : 1);
            fill_rect(c, i, y, 1, 1, with_alpha(0xFFFFFF, .35 * al));
        }
    }
    /* separators of the places panel: margin 2 6 1 34, black .14 fading at both ends */
    double psep_y[2] = { 5 + 7 * 36 + 2, 5 + 11 * 36 + 4 + 2 };
    for (int k = 0; k < 2; k++) {
        int y = by + S(psep_y[k]);
        int x0 = S(199 + 34), x1 = S(369 - 6);
        for (int i = x0; i < x1; i++) {
            double t = (double)(i - x0) / (x1 - x0);
            double al = t < .15 ? t / .15 : (t > .85 ? (1 - t) / .15 : 1);
            fill_rect(c, i, y, 1, 1, with_alpha(0x000000, .14 * al));
        }
    }
}

static void sm_hover_box(Canvas *c, RECT r)
{
    static const Stop st[] = { { 0, 0x33FFFFFF }, { 1000, 0x14FFFFFF } };
    int w = r.right - r.left, h = r.bottom - r.top;
    stroke_rrect(c, r.left, r.top, w, h, SF(3), 0x59FFFFFF);
    fill_rrect_vgrad(c, r.left + 1, r.top + 1, w - 2, h - 2, SF(2), st, 2);
}

static void sm_paint(void)
{
    if (!g_sm || !g_sm_base.px) return;
    int W = g_sm_base.w, H = g_sm_base.h;
    if (!canvas_make(&g_sm_cv, W, H)) return;
    Canvas *c = &g_sm_cv;
    memcpy(c->px, g_sm_base.px, (size_t)W * H * 4);
    HFONT f = font(12, FW_NORMAL), fb = font(12, FW_BOLD);
    for (int i = 0; i < g_nsmi; i++) {
        SmItem *it = &g_smi[i];
        RECT r = sm_dev(it);
        BOOL hot = (i == g_sm_hot) || (i == g_sm_menu_from && menus_open());
        int isz;
        switch (it->kind) {
        case SK_PROG: {
            if (g_sm_mode != SMM_NORMAL) break;   /* the list is there instead */
            if (hot) sm_hover_box(c, r);
            isz = S(32);
            draw_img_at(c, &it->img, r.left + S(5), r.top + (r.bottom - r.top - isz) / 2, isz, isz, 255);
            int tx = r.left + S(43), tw = r.right - tx - S(4);
            if (it->flags & SF_PIN) {
                text_at(c, fb, it->label, tx, r.top + S(5), tw, S(15), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF);
                text_at(c, f, it->sub, tx, r.top + S(20), tw, S(15), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFC9CDD2);
            } else text_at(c, f, it->label, tx, r.top, tw, r.bottom - r.top, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF);
            break;
        }
        case SK_ALLPROG: {
            if (hot) sm_hover_box(c, r);
            if (g_sm_mode != SMM_NORMAL) {
                /* Back: the arrow turned round, then the word */
                isz = S(22);
                Img *ba = sm_back_arrow(&it->img);
                if (ba) draw_img_at(c, ba, r.left + S(12), r.top + (r.bottom - r.top - isz) / 2, isz, isz, 255);
                text_at(c, fb, tr(L"Back"), r.left + S(42), r.top, r.right - r.left - S(46), r.bottom - r.top, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF);
                break;
            }
            SIZE sz = text_measure(fb, it->label, 0, DT_SINGLELINE | TF_PREFIX);
            int tx = r.left + S(42);
            text_at(c, fb, it->label, tx, r.top, sz.cx + S(4), r.bottom - r.top, DT_SINGLELINE | DT_VCENTER | TF_PREFIX, 0xFFFFFFFF);
            isz = S(22);
            draw_img_at(c, &it->img, tx + sz.cx + S(8), r.top + (r.bottom - r.top - isz) / 2, isz, isz, 255);
            break;
        }
        case SK_PLACE: {
            if (hot) {
                static const Stop st[] = { { 0, 0xFFDCF4FC }, { 1000, 0xFFBDEDFC } };
                fill_rrect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, SF(3), 0xFF9FD0E6);
                fill_rrect_vgrad(c, r.left + 1, r.top + 1, r.right - r.left - 2, r.bottom - r.top - 2, SF(2), st, 2);
            }
            isz = S(24);
            draw_img_at(c, &it->img, r.left + S(5), r.top + (r.bottom - r.top - isz) / 2, isz, isz, 255);
            uint32_t ink = hot ? 0xFF000000 : ((it->flags & SF_BOLD) ? 0xFF555555 : 0xFF6B6B6B);
            int tx = r.left + S(35), tw = r.right - tx - S(5) - ((it->flags & SF_ARROW) ? S(10) : 0);
            if (it->flags & SF_TWO) {
                SIZE sz = text_measure(f, it->label, tw, DT_WORDBREAK);
                int ty = r.top + (r.bottom - r.top - sz.cy) / 2;
                text_at(c, f, it->label, tx, ty, tw, sz.cy, DT_WORDBREAK, ink);
            } else
                text_at(c, (it->flags & SF_BOLD) ? fb : f, it->label, tx, r.top, tw, r.bottom - r.top,
                        DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | TF_PREFIX, ink);
            if (it->flags & SF_ARROW) {
                double ax = r.right - S(5) - SF(8), ay = (r.top + r.bottom) / 2.0;
                fill_tri(c, ax, ay - SF(4), ax + SF(4), ay, ax, ay + SF(4), hot ? 0xFF000000 : 0xFF555555);
            }
            break;
        }
        case SK_LOGOFF: case SK_STANDBY: case SK_TURNOFF: break;
        }
    }
    /* power row: Log Off, and the Stand by split button */
    SmItem *lo = NULL, *sb = NULL, *ar = NULL;
    for (int i = 0; i < g_nsmi; i++) {
        if (g_smi[i].kind == SK_LOGOFF) lo = &g_smi[i];
        else if (g_smi[i].kind == SK_STANDBY) sb = &g_smi[i];
        else if (g_smi[i].kind == SK_TURNOFF) ar = &g_smi[i];
    }
    if (lo && sb && ar) {
        RECT rl = sm_dev(lo), rs = sm_dev(sb), ra = sm_dev(ar);
        BOOL hl = g_sm_hot == (int)(lo - g_smi);
        BOOL hs = g_sm_hot == (int)(sb - g_smi), ha = g_sm_hot == (int)(ar - g_smi) || (menus_open() && g_sm_menu_from == (int)(ar - g_smi));
        if (hl) { fill_rect(c, rl.left, rl.top, rl.right - rl.left, rl.bottom - rl.top, 0xFF6F8EA4); fill_rect(c, rl.left + 1, rl.top + 1, rl.right - rl.left - 2, rl.bottom - rl.top - 2, 0xFFC4E4F4); }
        if (hs || ha) {
            fill_rect(c, rs.left, rs.top, ra.right - rs.left, rs.bottom - rs.top, 0xFF6F8EA4);
            fill_rect(c, rs.left + 1, rs.top + 1, ra.right - rs.left - 2, rs.bottom - rs.top - 2, 0xFFC4E4F4);
            fill_rect(c, ra.left, ra.top + 1, 1, ra.bottom - ra.top - 2, 0x1A000000);
            if (ha) fill_rect(c, ra.left + 1, ra.top + 1, ra.right - ra.left - 2, ra.bottom - ra.top - 2, 0x59FFFFFF);
        }
        int isz = S(19);
        draw_img_at(c, &lo->img, rl.left + S(5), rl.top + (rl.bottom - rl.top - isz) / 2, isz, isz, 255);
        text_at(c, f, lo->label, rl.left + S(30), rl.top, rl.right - rl.left - S(30), rl.bottom - rl.top, DT_SINGLELINE | DT_VCENTER | TF_PREFIX,
                hl ? 0xFF17212B : 0xFFFFFFFF);
        draw_img_at(c, &sb->img, rs.left + S(5), rs.top + (rs.bottom - rs.top - isz) / 2, isz, isz, 255);
        text_at(c, f, sb->label, rs.left + S(30), rs.top, rs.right - rs.left - S(30), rs.bottom - rs.top, DT_SINGLELINE | DT_VCENTER,
                (hs || ha) ? 0xFF17212B : 0xFFFFFFFF);
        double ax = ra.left + SF(4), ay = ra.top + SF(13);
        fill_tri(c, ax, ay, ax + SF(8), ay, ax + SF(4), ay + SF(4), 0xFF101A5C);
    }
    /* pinned-programs separator only in normal mode, and the A to Z list or search results otherwise */
    if (g_sm_mode == SMM_NORMAL) {
        int y = S(SM_SH_T + 90), x0 = S(6 + 40), x1 = S(191 - 10);
        for (int i = x0; i < x1; i++) {
            double t = (double)(i - x0) / (x1 - x0);
            double al = t < .2 ? t / .2 : (t > .8 ? (1 - t) / .2 : 1);
            fill_rect(c, i, y, 1, 1, with_alpha(0xFFFFFF, .35 * al));
        }
    } else sm_paint_list(c);
    sm_paint_search_box(c);
    /* keyboard focus */
    if (g_sm_kbd && g_sm_key >= 0 && g_sm_key != g_sm_hot && !(g_sm_mode != SMM_NORMAL && g_smi[g_sm_key].kind == SK_PROG)) {
        RECT r = sm_dev(&g_smi[g_sm_key]);
        frame_rect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, g_smi[g_sm_key].kind == SK_PLACE ? 0xFF9FD0E6 : 0x80FFFFFF);
    }
    layered_update(g_sm, c, g_sm_x, g_sm_y, (BYTE)(g_sm_anim >= 256 ? 255 : g_sm_anim));
}

/* ---------------------------------------------------------------------------------------------------- actions */
static BOOL run_dialog(void)
{
    typedef void (WINAPI *RunFileDlg_t)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT);
    HMODULE sh = GetModuleHandleW(L"shell32.dll");
    RunFileDlg_t fn = sh ? (RunFileDlg_t)(void *)GetProcAddress(sh, (LPCSTR)61) : NULL;
    if (g_demo) { LOG(L"run dialog"); return TRUE; }
    if (!fn) return FALSE;
    fn(NULL, NULL, NULL, NULL, NULL, 0);
    return TRUE;
}

static void sm_allprog_cb(int id, MenuItem *it)
{
    (void)id;
    sm_close();
    item_open(it);
}

static void sm_open_allprog(int idx)
{
    if (!g_allprog || GetTickCount() - g_allprog_t > 30000) {
        menu_free(g_allprog);
        g_allprog = menu_new(MK_ROOT, TRUE);
        if (g_allprog) g_allprog->minw = 180;
        g_allprog_t = GetTickCount();
    }
    RECT r = sm_dev(&g_smi[idx]);
    g_sm_menu_from = idx;
    menu_show(g_allprog, g_sm_x + r.right + S(1), g_sm_y + r.bottom, TRUE, sm_allprog_cb, g_sm);
    sm_paint();
}

static void sm_open_recent(int idx)
{
    menu_free(g_recent);
    g_recent = menu_new(MK_RECENT, TRUE);
    if (!g_recent) return;
    g_recent->minw = 180;
    RECT r = sm_dev(&g_smi[idx]);
    g_sm_menu_from = idx;
    menu_show(g_recent, g_sm_x + S(375) - S(4), g_sm_y + r.top - S(3), FALSE, sm_allprog_cb, g_sm);
    sm_paint();
}

static void turnoff_cb(int id, MenuItem *it)
{
    (void)it;
    sm_close();
    if (id == 99) session_shutdown_prompt(FALSE);
    else if (id) session_power(id);
}

static void sm_open_turnoff(int idx)
{
    menu_free(g_turnoff);
    g_turnoff = menu_new(MK_STATIC, FALSE);
    if (!g_turnoff) return;
    SYSTEM_POWER_CAPABILITIES pc;
    memset(&pc, 0, sizeof(pc));
    BOOL hib = !g_demo && GetPwrCapabilities(&pc) && pc.SystemS4 && pc.HiberFilePresent;
    menu_add(g_turnoff, tr(L"Recommend Best Turn Off Option"), 0, MI_CHECK);
    menu_sep(g_turnoff);
    menu_add(g_turnoff, tr(L"Stand by"), PW_STANDBY, 0);
    menu_add(g_turnoff, tr(L"Hibernate"), PW_HIBERNATE, hib ? 0 : MI_DISABLED);
    menu_add(g_turnoff, tr(L"Do not wake"), PW_NOWAKE, 0);
    menu_sep(g_turnoff);
    menu_add(g_turnoff, tr(L"Shut down"), PW_SHUTDOWN, 0);
    menu_add(g_turnoff, tr(L"Restart"), PW_RESTART, 0);
    menu_sep(g_turnoff);
    menu_add(g_turnoff, tr(L"Turn Off Computer..."), 99, 0);
    g_turnoff->minw = 170;
    SmItem *sb = NULL;
    for (int i = 0; i < g_nsmi; i++) if (g_smi[i].kind == SK_STANDBY) sb = &g_smi[i];
    RECT r = sm_dev(sb ? sb : &g_smi[idx]);
    g_sm_menu_from = idx;
    menu_show(g_turnoff, g_sm_x + r.left, g_sm_y + r.top - S(1), TRUE, turnoff_cb, g_sm);
    sm_paint();
}

static void sm_do(int idx)
{
    if (idx < 0 || idx >= g_nsmi) return;
    int a = g_smi[idx].action;
    if (a == A_ALLPROG && (g_sm_mode != SMM_NORMAL || sm_list_style())) { sm_set_mode(g_sm_mode == SMM_NORMAL ? SMM_ALL : SMM_NORMAL); return; }
    if (a == A_ALLPROG) { sm_open_allprog(idx); return; }
    if (a == A_RECENT) { sm_open_recent(idx); return; }
    if (a == A_TURNOFF) { sm_open_turnoff(idx); return; }
    sm_close();
    switch (a) {
    case A_WEB: {
        wchar_t exe[MAX_PATH];
        DWORD n = MAX_PATH;
        if (!g_demo && AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, L"http", L"open", exe, &n) == S_OK && file_exists(exe) && launch(exe, NULL)) break;
        const wchar_t *t[] = { L"msedge.exe", L"microsoft-edge:" };
        launch_any(t, 2);
        break;
    }
    case A_MAIL: { const wchar_t *t[] = { L"outlookmail:", L"ms-outlook:", L"mailto:" }; launch_any(t, 3); break; }
    case A_MEDIA: { const wchar_t *t[] = { L"mswindowsmusic:", L"wmplayer.exe" }; launch_any(t, 2); break; }
    case A_EXPLORER: launch_explorer(NULL); break;
    case A_SETTINGS: if (!lh_run(L"/settings")) launch(L"ms-settings:", NULL); break;
    case A_CONTROL: open_control(); break;
    case A_NOTEPAD: launch(L"notepad.exe", NULL); break;
    case A_PAINT: launch(L"mspaint.exe", NULL); break;
    case A_DOCS: launch_explorer(L"shell:Personal"); break;
    case A_PHOTOS: launch_explorer(L"shell:My Pictures"); break;
    case A_CONTACTS: launch_explorer(L"shell:Contacts"); break;
    case A_GAMES: { const wchar_t *t[] = { L"xbox:", L"ms-windows-store://navigatetopage/?Id=Gaming", L"shell:Games" }; launch_any(t, 3); break; }
    case A_MUSIC: launch_explorer(L"shell:My Music"); break;
    case A_COMPUTER: launch_explorer(L"shell:MyComputerFolder"); break;
    case A_CPANEL: if (!reg_dword(L"LonghornControlPanel", 1) || !lh_run(L"/cpl")) launch(L"control.exe", NULL); break;
    case A_DEFAULTS: launch(L"ms-settings:defaultapps", NULL); break;
    case A_PRINTERS: launch(L"ms-settings:printers", NULL); break;
    case A_HARDWARE: launch(L"control.exe", L"/name Microsoft.HardwareAndSound"); break;
    case A_HELP: { const wchar_t *t[] = { L"ms-contact-support:", L"https://support.microsoft.com/windows" }; launch_any(t, 2); break; }
    case A_SEARCH: launch(L"search-ms:", NULL); break;
    case A_RUN:
        if (reg_dword(L"LonghornRunDialog", 1)) run4074_open();
        else if (!run_dialog()) launch(L"explorer.exe", L"shell:::{2559a1f3-21d7-11d4-bdaf-00c04f60b9f0}");
        break;
    case A_LOGOFF: session_logoff_prompt(); break;
    case A_STANDBY: session_power(PW_STANDBY); break;
    }
}

/* right-click on the places Computer item and the program items */
static int g_sm_ctx_idx = -1;
static void sm_ctx_cb(int id, MenuItem *it)
{
    (void)it;
    int idx = g_sm_ctx_idx;
    if (id == 1) { sm_do(idx); return; }
    sm_close();
    switch (id) {
    case 2: launch(L"compmgmt.msc", NULL); break;
    case 3: if (!lh_run(L"/properties system")) launch(L"ms-settings:about", NULL); break;
    case 4: lh_run(L"/properties start"); break;
    }
}

static void sm_context(int idx, int sx, int sy)
{
    static MenuDef *m;
    menu_free(m);
    m = menu_new(MK_STATIC, FALSE);
    if (!m) return;
    g_sm_ctx_idx = idx;
    menu_add(m, tr(L"Open"), 1, MI_BOLD);
    if (g_smi[idx].action == A_COMPUTER) {
        menu_add(m, tr(L"Manage"), 2, 0);
        menu_sep(m);
        menu_add(m, tr(L"Properties"), 3, 0);
    }
    g_sm_menu_from = idx;
    menu_show(m, sx, sy, FALSE, sm_ctx_cb, g_sm);
}

/* ---------------------------------------------------------------------------------------------------- window */
static int sm_hit(int x, int y)
{
    for (int i = 0; i < g_nsmi; i++) {
        if (g_sm_mode != SMM_NORMAL && g_smi[i].kind == SK_PROG) continue;
        RECT r = sm_dev(&g_smi[i]);
        if (pt_in(&r, x, y)) return i;
    }
    return -1;
}

static void sm_open(void)
{
    if (g_sm_open || !g_sm) return;
    if (GetTickCount() - g_sm_t_close < 250) return; /* the click that closed it by deactivating it */
    g_sm_x = g_tb_x;
    g_sm_y = g_tb_y - S(SM_H + SM_SH_T);
    if (g_sm_y < 0) g_sm_y = 0;
    g_sm_hot = g_sm_key = g_sm_menu_from = -1;
    g_sm_kbd = FALSE;
    g_sm_mode = SMM_NORMAL;
    g_letters = g_list_drag = FALSE;
    g_list_hot = g_list_key = -1;
    tf_set(&g_sm_q, L"");
    rows_reset();
    apps_refresh(FALSE);
    sm_build();
    sm_paint_base();
    g_sm_anim = 0;
    sm_paint();
    SetWindowPos(g_sm, HWND_TOPMOST, g_sm_x, g_sm_y, g_sm_base.w, g_sm_base.h, SWP_SHOWWINDOW);
    force_foreground(g_sm);
    SetFocus(g_sm);
    g_sm_open = TRUE;
    g_sm_t_open = GetTickCount();
    SetTimer(g_sm, T_ANIM, 15, NULL);
    SetTimer(g_sm, T_SMCARET, 530, NULL);
    tip_hide();
    fly_close();
    taskbar_paint();
    LOG(L"start menu opened");
}

static void sm_close(void)
{
    if (!g_sm_open) return;
    g_sm_open = FALSE;
    g_sm_t_close = GetTickCount();
    menu_close_all();
    KillTimer(g_sm, T_ANIM);
    KillTimer(g_sm, T_HOVER);
    KillTimer(g_sm, T_SMCARET);
    KillTimer(g_sm, T_SMICONS);
    if (g_list_drag) { g_list_drag = FALSE; ReleaseCapture(); }
    g_sm_force_search = FALSE;
    ShowWindow(g_sm, SW_HIDE);
    g_sm_hot = -1;
    taskbar_paint();
}

static void sm_toggle(void)
{
    if (g_sm_open) sm_close();
    else { g_sm_t_close = 0; sm_open(); }
}

static void sm_key_move(int dir)
{
    /* moves through the left column, then the places, then the power row */
    int n = g_nsmi, i = g_sm_key;
    for (int k = 0; k < n; k++) {
        i = (i + dir + n) % n;
        if (g_smi[i].kind == SK_TURNOFF) continue;
        if (g_sm_mode != SMM_NORMAL && g_smi[i].kind == SK_PROG) continue;
        break;
    }
    g_sm_key = i;
    g_sm_kbd = TRUE;
    g_sm_hot = i;
    sm_paint();
}

static LRESULT CALLBACK sm_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_ACTIVATE;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && g_sm_open) {
            /* a menu of ours does not take the focus, so this is a click somewhere else */
            sm_close();
        }
        return 0;
    case WM_APP_APPS:
        apps_take((int)wp, (AppEnt *)lp);
        return 0;
    case WM_MOUSEWHEEL:
        sm_list_wheel(GET_WHEEL_DELTA_WPARAM(wp));
        return 0;
    case WM_TIMER:
        if (wp == T_SMICONS) { KillTimer(h, T_SMICONS); if (g_sm_open) sm_paint(); return 0; }
        if (wp == T_SMCARET) { if (g_sm_open && sm_search_on() && !menus_open()) sm_paint(); return 0; }
        if (wp == T_ANIM) {
            g_sm_anim += 64;
            if (g_sm_anim >= 256) { g_sm_anim = 256; KillTimer(h, T_ANIM); }
            sm_paint();
        } else if (wp == T_HOVER) {
            KillTimer(h, T_HOVER);
            POINT pt;
            GetCursorPos(&pt);
            int hit = sm_hit(pt.x - g_sm_x, pt.y - g_sm_y);
            if (hit >= 0 && hit == g_sm_hot) {
                int a = g_smi[hit].action;
                if (((a == A_ALLPROG && !sm_list_style() && g_sm_mode == SMM_NORMAL) || a == A_RECENT) && g_sm_menu_from != hit) {
                    menu_close_all();
                    if (a == A_ALLPROG) sm_open_allprog(hit); else sm_open_recent(hit);
                } else if (a != A_ALLPROG && a != A_RECENT && menus_open() && g_sm_menu_from != hit) {
                    menu_close_all();
                    g_sm_menu_from = -1;
                    sm_paint();
                }
            }
        }
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        if (sm_list_mouse_move((short)LOWORD(lp), (short)HIWORD(lp))) {
            if (g_sm_hot >= 0) { g_sm_hot = -1; sm_paint(); }
            return 0;
        }
        int hit = sm_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != g_sm_hot) {
            g_sm_hot = hit;
            g_sm_kbd = FALSE;
            sm_paint();
            if (hit >= 0) SetTimer(h, T_HOVER, g_smi[hit].action == A_ALLPROG ? 600 : 450, NULL);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_sm_hot >= 0) { g_sm_hot = -1; sm_paint(); }
        return 0;
    case WM_LBUTTONDOWN:
        sm_list_button_down((short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    case WM_LBUTTONUP: {
        if (sm_list_click((short)LOWORD(lp), (short)HIWORD(lp))) return 0;
        int hit = sm_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit >= 0) {
            int a = g_smi[hit].action;
            if ((a == A_ALLPROG || a == A_RECENT || a == A_TURNOFF) && menus_open() && g_sm_menu_from == hit) return 0;
            menu_close_all();
            play_sound(L"menu", FALSE);
            sm_do(hit);
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (g_list_drag) { g_list_drag = FALSE; sm_paint(); }
        return 0;
    case WM_RBUTTONUP: {
        int hit = sm_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit >= 0 && (g_smi[hit].kind == SK_PROG || g_smi[hit].kind == SK_PLACE) && g_smi[hit].action != A_RECENT) {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            ClientToScreen(h, &pt);
            menu_close_all();
            sm_context(hit, pt.x, pt.y);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (menus_open()) { menu_key(wp); return 0; }
        if (sm_list_key(wp)) return 0;
        switch (wp) {
        case VK_ESCAPE: sm_close(); return 0;
        case VK_DOWN: sm_key_move(1); return 0;
        case VK_UP: sm_key_move(-1); return 0;
        case VK_RIGHT: case VK_LEFT: {
            /* jump between the columns */
            int i = g_sm_key;
            BOOL left = i < 0 || g_smi[i].kind == SK_PROG || g_smi[i].kind == SK_ALLPROG;
            int want = left ? SK_PLACE : (g_sm_mode != SMM_NORMAL ? SK_ALLPROG : SK_PROG);
            for (int k = 0; k < g_nsmi; k++) if (g_smi[k].kind == want) { g_sm_key = g_sm_hot = k; break; }
            if (wp == VK_RIGHT && i >= 0 && (g_smi[i].action == A_ALLPROG || g_smi[i].action == A_RECENT)) { sm_do(i); return 0; }
            g_sm_kbd = TRUE;
            sm_paint();
            return 0;
        }
        case VK_RETURN: if (g_sm_key >= 0) sm_do(g_sm_key); return 0;
        }
        return 0;
    case WM_CHAR: {
        if (menus_open()) return 0;
        if (sm_list_char((wchar_t)wp)) return 0;
        wchar_t ch = (wchar_t)towlower((wint_t)wp);
        for (int i = 0; i < g_nsmi; i++) {
            const wchar_t *amp = wcschr(g_smi[i].label, L'&');
            if (amp && towlower(amp[1]) == ch) { sm_do(i); return 0; }
        }
        return 0;
    }
    case WM_SYSKEYDOWN:
        if (wp == VK_F4) { sm_close(); return 0; }
        break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
