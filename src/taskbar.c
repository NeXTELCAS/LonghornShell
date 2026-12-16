/*
 * taskbar.c - the 4074 taskbar: a 30 px band of lavender glass (black while a window is maximized), the dark Start
 * pill with the four-colour flag, glassy task buttons, the round Sidebar button and, while the Sidebar is closed,
 * the strip of tile cells. Also the window list (shell hook) and the Jade tooltips.
 * Part of LonghornShell.exe; included by main.c.
 */

/* ---------------------------------------------------------------------------------------------------- tooltips */
static Canvas g_tip_cv;
static wchar_t g_tip_text[512];

static void tip_hide(void)
{
    if (g_tip && IsWindowVisible(g_tip)) ShowWindow(g_tip, SW_HIDE);
    g_tip_text[0] = 0;
}

/* shows a tooltip near (x, y): below the point, or above it when above is set (the taskbar) */
static void tip_show(const wchar_t *text, int x, int y, BOOL above)
{
    if (!g_tip || !text || !*text) return;
    if (!wcscmp(text, g_tip_text) && IsWindowVisible(g_tip)) return;
    str_copy(g_tip_text, text, 512);
    HFONT f = font(12, FW_NORMAL);
    SIZE sz = text_measure(f, text, S(300), DT_WORDBREAK);
    int w = sz.cx + S(10) + S(2), h = sz.cy + S(6) + S(2);
    if (!canvas_make(&g_tip_cv, w + S(3), h + S(3))) return;
    Canvas *c = &g_tip_cv;
    canvas_clear(c);
    fill_rect(c, S(3), S(3), w, h, 0x30000000);
    fill_rect(c, S(2), S(2), w, h, 0x20000000);
    set_rect(c, 0, 0, w, h, 0xFFFFFFE1);
    frame_rect(c, 0, 0, w, h, 0xFF767676);
    text_at(c, f, text, S(6), S(4), sz.cx + S(2), sz.cy, DT_WORDBREAK, 0xFF000000);
    RECT mon = { 0, 0, g_scr_w, g_scr_h };
    POINT mpt = { x, y };
    HMONITOR hm = MonitorFromPoint(mpt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(mi) };
    if (hm && GetMonitorInfoW(hm, &mi)) mon = mi.rcMonitor;
    int tx = x - w / 2, ty = above ? y - h - S(6) : y + S(20);
    if (tx + w > mon.right) tx = mon.right - w - 2;
    if (tx < mon.left) tx = mon.left;
    if (ty < mon.top) ty = mon.top;
    if (ty + h > mon.bottom) ty = mon.bottom - h;
    g_tip_x = tx;
    g_tip_y = ty;
    SetWindowPos(g_tip, HWND_TOPMOST, tx, ty, c->w, c->h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    layered_update(g_tip, c, tx, ty, 255);
}

/* ---------------------------------------------------------------------------------------------------- the window list */
typedef struct {
    HWND h;
    wchar_t title[256];
    wchar_t app[MAX_PATH],appid[MAX_PATH],shortcut[MAX_PATH];
    ULONGLONG born;
    int rank;
    Img icon;
    BOOL icon_done, flash, seen;
    int x, w;                       /* device px, set by taskbar_layout() */
} Task;

static Task g_tasks[128];
static int g_ntasks;
#include "task_order.h"
static HWND g_active;
static int g_tb_w, g_tb_hot = -1, g_tb_press = -1;
static Canvas g_tb_cv;
static Img g_img_flag, g_img_flag_glow;
static RECT g_ball, g_strip;
static int g_ncells;

#define HIT_START 0
#define HIT_BALL  1
#define HIT_SEARCHBTN 2
#define HIT_DESKBTN   3

/* the Search and Desktops buttons after Start (new; Longhorn Settings can hide them, as 4074 had neither) */
static RECT g_btn_search, g_btn_desk;
#define HIT_TRAY  20
static RECT bar_tray[TR_SLOTS + 3];
static int bar_ids[TR_SLOTS + 3], bar_count;

static void bar_add(int *right, int item, int width)
{
    int left = *right - S(width);
    if (left < S(240) || bar_count >= (int)ARRAYSIZE(bar_ids)) return;
    SetRect(&bar_tray[bar_count], left, S(2), *right, TB_H - S(2));
    bar_ids[bar_count++] = item;
    *right = left;
}

#define HIT_TASK  100
#define HIT_CELL  1000

static BOOL is_cloaked(HWND h)
{
    DWORD c = 0;
    return SUCCEEDED(DwmGetWindowAttribute(h, 14 /* DWMWA_CLOAKED */, &c, sizeof(c))) && c;
}

static BOOL is_task_window(HWND h)
{
    if (!IsWindowVisible(h)) return FALSE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId()) return FALSE;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if (ex & WS_EX_APPWINDOW) { /* always */ }
    else {
        if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return FALSE;
        if (GetWindow(h, GW_OWNER)) return FALSE;
    }
    if (is_cloaked(h)) return FALSE;
    wchar_t cls[80];
    GetClassNameW(h, cls, 80);
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd") ||
        !wcscmp(cls, L"Windows.UI.Core.CoreWindow") || !wcscmp(cls, L"XamlExplorerHostIslandWindow"))
        return FALSE;
    if (GetWindowTextLengthW(h) == 0) return FALSE;
    return TRUE;
}

static int task_find(HWND h)
{
    for (int i = 0; i < g_ntasks; i++) if (g_tasks[i].h == h) return i;
    return -1;
}

static void task_remove(int i)
{
    img_free(&g_tasks[i].icon);
    memmove(&g_tasks[i], &g_tasks[i + 1], (size_t)(g_ntasks - i - 1) * sizeof(Task));
    g_ntasks--;
}

static BOOL CALLBACK task_enum(HWND h, LPARAM lp)
{
    (void)lp;
    if (!is_task_window(h)) return TRUE;
    int i = task_find(h);
    if (i < 0 && g_ntasks < 128) {
        i = g_ntasks++;
        memset(&g_tasks[i], 0, sizeof(Task));
        g_tasks[i].h = h;
        task_identity(&g_tasks[i]);
    }
    if (i >= 0) {
        g_tasks[i].seen = TRUE;
        wchar_t t[256];
        GetWindowTextW(h, t, 256);
        str_copy(g_tasks[i].title, t, 256);
    }
    return TRUE;
}

static void tasks_refresh(void)
{
    for (int i = 0; i < g_ntasks; i++) g_tasks[i].seen = FALSE;
    if (!g_demo) {
        for (int i=g_ntasks-1;i>=0;i--) if (!g_tasks[i].h) task_remove(i);
        EnumWindows(task_enum,0);
    }
    else for (int i = 0; i < g_ntasks; i++) g_tasks[i].seen = TRUE;
    for (int i = g_ntasks - 1; i >= 0; i--) if (!g_tasks[i].seen) task_remove(i);
    if (!g_demo) order_tasks();
}

/* the window's icon: what it gives, its class icon, its app's icon (packaged apps), its program's icon */
static void task_icon(Task *t)
{
    if (t->icon_done) return;
    t->icon_done = TRUE;
    int sz = S(16);
    if (!t->h) {
        SHFILEINFOW info={0};
        if (SHGetFileInfoW(t->shortcut,0,&info,sizeof(info),SHGFI_ICON|SHGFI_SMALLICON) && info.hIcon) {
            icon_to_img(info.hIcon,sz,&t->icon);
            DestroyIcon(info.hIcon);
        }
        return;
    }
    HICON hi = NULL;
    DWORD_PTR res = 0;
    if (SendMessageTimeoutW(t->h, WM_GETICON, sz > 20 ? ICON_BIG : ICON_SMALL2, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 150, &res) && res) hi = (HICON)res;
    if (!hi && SendMessageTimeoutW(t->h, WM_GETICON, ICON_SMALL, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 150, &res) && res) hi = (HICON)res;
    if (!hi && SendMessageTimeoutW(t->h, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 150, &res) && res) hi = (HICON)res;
    if (!hi) hi = (HICON)GetClassLongPtrW(t->h, sz > 20 ? GCLP_HICON : GCLP_HICONSM);
    if (!hi) hi = (HICON)GetClassLongPtrW(t->h, GCLP_HICON);
    if (hi && icon_to_img(hi, sz, &t->icon)) return;
    /* packaged apps: the icon of their entry in the Apps folder */
    IPropertyStore *ps = NULL;
    if (SUCCEEDED(SHGetPropertyStoreForWindow(t->h, &IID_IPropertyStore, (void **)&ps)) && ps) {
        PROPVARIANT pv;
        PropVariantInit(&pv);
        if (SUCCEEDED(IPropertyStore_GetValue(ps, &PKEY_AppUserModel_ID, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal && *pv.pwszVal) {
            wchar_t parse[600];
            _snwprintf(parse, 600, L"shell:AppsFolder\\%s", pv.pwszVal);
            PIDLIST_ABSOLUTE pidl = NULL;
            if (SUCCEEDED(SHParseDisplayName(parse, NULL, &pidl, 0, NULL)) && pidl) {
                SHFILEINFOW sfi;
                memset(&sfi, 0, sizeof(sfi));
                if (SHGetFileInfoW((LPCWSTR)pidl, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_ICON | (sz > 20 ? 0 : SHGFI_SMALLICON)) && sfi.hIcon) {
                    icon_to_img(sfi.hIcon, sz, &t->icon);
                    DestroyIcon(sfi.hIcon);
                }
                CoTaskMemFree(pidl);
            }
        }
        PropVariantClear(&pv);
        IPropertyStore_Release(ps);
        if (t->icon.px) return;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(t->h, &pid);
    HANDLE pr = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (pr) {
        wchar_t exe[MAX_PATH];
        DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(pr, 0, exe, &n)) {
            SHFILEINFOW sfi;
            memset(&sfi, 0, sizeof(sfi));
            if (SHGetFileInfoW(exe, 0, &sfi, sizeof(sfi), SHGFI_ICON | (sz > 20 ? 0 : SHGFI_SMALLICON)) && sfi.hIcon) {
                icon_to_img(sfi.hIcon, sz, &t->icon);
                DestroyIcon(sfi.hIcon);
            }
        }
        CloseHandle(pr);
    }
    if (!t->icon.px) img_load(L"m-app", &t->icon);
}

/* ---------------------------------------------------------------------------------------------------- layout */
static const wchar_t *const CELL_TIP[] = { L"RSS Feeds", L"Contacts", L"Clock", L"Slide Show", L"Search", L"Notifications",
                                          L"Network", L"Volume", L"Windows Security" };
static const wchar_t *const CELL_ICON[] = { L"t-ie", L"t-contacts", L"t-clock", L"t-photos", L"t-search", L"t-msg",
                                           L"t-net", L"t-vol", L"t-security" };
static Img g_cell_img[9];

static void taskbar_layout(void)
{
    int W = g_tb_w;
    int right = W;
    bar_count = 0;
    if (!g_sidebar_on) {
        if (cfg.notifications) bar_add(&right, TR_NOTIFY, 26);
        if (cfg.time_bar) bar_add(&right, TR_CLOCK, 70);
        if (cfg.tray_bar) {
            bar_add(&right, TR_MORE, 23);
            for (int i = tray_count - 1; i >= 0; i--) bar_add(&right, tray_pins[i], 23);
        }
    }
    g_ncells = g_sidebar_on ? 0 : max(0, min(5, (right - S(230)) / S(32)));
    int strip_w = g_ncells * S(32);
    g_strip.left = right - strip_w;
    g_strip.right = right;
    g_strip.top = S(1);
    g_strip.bottom = S(17);
    int bsz = S(16);
    int bx = g_sidebar_on ? W - S(8) - bsz : g_strip.left - S(6) - bsz;
    g_ball.left = bx;
    g_ball.top = (TB_H - bsz) / 2;
    g_ball.right = bx + bsz;
    g_ball.bottom = g_ball.top + bsz;
    /* the Search and Desktops buttons, then the task buttons: from x 85 up to the ball, gap 4, at most 160 wide */
    int x0 = S(85);
    SetRectEmpty(&g_btn_search);
    SetRectEmpty(&g_btn_desk);
    if (reg_dword(L"TaskbarSearch", 1)) { SetRect(&g_btn_search, x0, S(3), x0 + S(28), S(27)); x0 += S(32); }
    if (reg_dword(L"TaskbarDesktops", 1)) { SetRect(&g_btn_desk, x0, S(3), x0 + S(28), S(27)); x0 += S(32); }
    if (x0 != S(85)) x0 += S(2);
    int x1 = g_ball.left - S(g_sidebar_on ? 5 : 4) - S(4), gap = S(4);
    DWORD mode=group_mode();
    compact_tasks=!g_demo && (!mode || (mode==1 && g_ntasks*(S(128)+gap)>x1-x0));
    int n=0;
    for (int i=0;i<g_ntasks;i++) {
        Task *t=&g_tasks[i];
        t->w=-1;
        if (compact_tasks) for (int j=0;j<i;j++)
            if (same_app(t,&g_tasks[j])) { t->w=0; break; }
        if (t->w) n++;
    }
    if (!n) return;
    int width=min(S(compact_tasks?40:160),max(S(24),(x1-x0+gap)/n-gap));
    for (int i=0;i<g_ntasks;i++) {
        Task *t=&g_tasks[i];
        if (!t->w) continue;
        t->x=x0;
        t->w=x0+width<=x1?width:0;
        x0+=width+gap;
    }
}

static int taskbar_hit(int x, int y)
{
    if (x < S(80) && y < S(29)) return HIT_START;
    int cx = (g_ball.left + g_ball.right) / 2, cy = (g_ball.top + g_ball.bottom) / 2;
    if (abs(x - cx) <= S(10) && abs(y - cy) <= S(12)) return HIT_BALL;
    if (pt_in(&g_btn_search, x, y)) return HIT_SEARCHBTN;
    if (pt_in(&g_btn_desk, x, y)) return HIT_DESKBTN;
    for (int i = 0; i < bar_count; i++) if (pt_in(&bar_tray[i], x, y)) return HIT_TRAY + i;
    for (int i = 0; i < g_ntasks; i++)
        if (g_tasks[i].w > 0 && x >= g_tasks[i].x && x < g_tasks[i].x + g_tasks[i].w && y >= S(3) && y < S(27)) return HIT_TASK + i;
    if (g_ncells && x >= g_strip.left && x < g_strip.right && y < S(18)) return HIT_CELL + (x - g_strip.left) / S(32);
    return -1;
}

/* ---------------------------------------------------------------------------------------------------- painting */
static const Band TB_BANDS[] = {
    { 0, 0x6B000000, FALSE },  /* border-top: rgb(0 0 0 / .42) */
    { 1, 0x80F0F0FF, FALSE },  /* rgb(240 240 255 / .5) */
    { 2, 0x75A1A1B6, FALSE },  /* rgb(161 161 182 / .46) */
    { 10, 0x69A1A1B6, FALSE }, /* rgb(161 161 182 / .41) */
    { 16, 0x260F0939, FALSE }, /* rgb(15 9 57 / .15) */
    { 29, 0x338C96FF, FALSE }, /* rgb(140 150 255 / .2) */
};
static const Stop TB_MAX[] = { { 0, 0xFF6A6A6A }, { 180, 0xFF575757 }, { 480, 0xFF4F4F4F }, { 520, 0xFF0A0A0A }, { 940, 0xFF080808 }, { 1000, 0xFF343434 } };

static const Band PILL[] = {
    { 0, 0xF2242424, FALSE }, { 1, 0xEB5D5D5D, FALSE }, { 2, 0xEB3F3F3F, FALSE }, { 9, 0xEB343434, FALSE }, { 10, 0xDE1B1B1B, FALSE },
    { 16, 0xDB161616, TRUE }, { 25, 0xDB131313, FALSE }, { 25, 0xD91E1E1E, FALSE }, { 27, 0xDB545454, FALSE }, { 28, 0xDB303030, FALSE },
};
static const Band PILL_HOT[] = {
    { 0, 0xF2303030, FALSE }, { 1, 0xED767676, FALSE }, { 2, 0xED545454, FALSE }, { 9, 0xED464646, FALSE }, { 10, 0xE62C2C2C, FALSE },
    { 16, 0xE6222222, TRUE }, { 25, 0xE61E1E1E, FALSE }, { 25, 0xE6282828, FALSE }, { 27, 0xE6646464, FALSE }, { 28, 0xE63C3C3C, FALSE },
};

typedef struct { const Band *b; int n; } BandCtx;
static uint32_t rowc_band(void *ctx, int row)
{
    BandCtx *b = (BandCtx *)ctx;
    return band_at(b->b, b->n, (row + 0.5) / g_s);
}

static void draw_pill(Canvas *c, int state /* 0 normal, 1 hover, 2 pressed */)
{
    int w = S(80), h = S(29);
    double r = SF(15);
    if (state == 2) {
        static const Stop st[] = { { 0, 0xF5121314 }, { 500, 0xF5232527 }, { 1000, 0xF52C2F32 } };
        VGradCtx g = { st, 3, h };
        fill_rrect_fn(c, 0, 0, w, h, 0, r, r, 0, rowc_vgrad, &g);
        /* inset 0 1px 3px rgb(0 0 0 / .8) */
        for (int k = 0; k < S(4); k++) {
            double a = .55 * (1 - k / (double)S(4));
            uint32_t col = with_alpha(0, a);
            fill_rrect_fn(c, 0, k, w - S(15), 1, 0, 0, 0, 0, rowc_solid, &col);
        }
    } else {
        BandCtx b = { state ? PILL_HOT : PILL, 10 };
        fill_rrect_fn(c, 0, 0, w, h, 0, r, r, 0, rowc_band, &b);
    }
    /* inset -1px 0 0 rgb(255 255 255 / .2|.15): a hairline along the round right edge */
    uint32_t hl = state == 2 ? 0x26FFFFFF : 0x33FFFFFF;
    for (int y = 0; y < h; y++)
        for (int x = w - (int)ceil(r) - 2; x < w; x++) {
            if (x < 0) continue;
            double ca = fmin(1, fmax(0, 0.5 - rrect_sd(x + 0.5, y + 0.5, 0, 0, w, h, 0, r, r, 0)));
            double cb = fmin(1, fmax(0, 0.5 - rrect_sd(x + 1.5, y + 0.5, 0, 0, w, h, 0, r, r, 0)));
            if (ca - cb > 0) plot_cov(c, x, y, hl, ca - cb);
        }
    int fw = S(23), fh = S(24);
    if (state == 1 && g_img_flag_glow.px) draw_img_at(c, &g_img_flag_glow, S(24) - S(3), S(0) - S(3), fw + S(6), fh + S(6), 255);
    draw_img_at(c, &g_img_flag, S(24), S(0), fw, fh, 255);
}

/* drop-shadow(0 0 3px rgb(255 255 255 / .6)) around the flag, made once */
static void make_flag_glow(void)
{
    img_free(&g_img_flag_glow);
    if (!g_img_flag.px) return;
    int pad = S(3), fw = S(23), fh = S(24), w = fw + 2 * pad, h = fh + 2 * pad;
    Canvas t;
    memset(&t, 0, sizeof(t));
    if (!canvas_make(&t, w, h)) return;
    canvas_clear(&t);
    draw_img_at(&t, &g_img_flag, pad, pad, fw, fh, 255);
    uint8_t *a = (uint8_t *)malloc((size_t)w * h);
    if (a) {
        for (int i = 0; i < w * h; i++) a[i] = (uint8_t)(t.px[i] >> 24);
        box_blur(a, w, h, S(2));
        g_img_flag_glow.px = (uint32_t *)malloc((size_t)w * h * 4);
        if (g_img_flag_glow.px) {
            g_img_flag_glow.w = w;
            g_img_flag_glow.h = h;
            for (int i = 0; i < w * h; i++) {
                int v = a[i] * 2 * 153 / 255; /* .6, boosted: a blur spreads the flag's alpha thin */
                if (v > 255) v = 255;
                g_img_flag_glow.px[i] = premul(((uint32_t)v << 24) | 0xFFFFFF);
            }
        }
        free(a);
    }
    canvas_free(&t);
}

static void draw_task(Canvas *c, Task *t, int state /* 0, 1 hover, 2 active, 3 flashing */)
{
    int x = t->x, y = S(3), w = t->w, h = S(24);
    double r = SF(3);
    BOOL minimized = !g_demo && IsIconic(t->h);
    stroke_rrect(c, x - 1, y - 1, w + 2, h + 2, r + 1, state == 2 ? 0x59000000 : 0x40000000);
    if (g_maxmode) {
        static const Stop mx[] = { { 0, 0xFF5A5F65 }, { 480, 0xFF3B3F44 }, { 520, 0xFF2B2E32 }, { 1000, 0xFF34373B } };
        static const Stop mxh[] = { { 0, 0xFF6A7076 }, { 480, 0xFF4A4F55 }, { 520, 0xFF383C41 }, { 1000, 0xFF42464B } };
        static const Stop ma[] = { { 0, 0xFF1A1B1D }, { 1000, 0xFF2C2F33 } };
        if (state == 2) fill_rrect_vgrad(c, x, y, w, h, r, ma, 2);
        else if (state == 3) { static const Stop fl[] = { { 0, 0xFFFFD48A }, { 1000, 0xFFF0A830 } }; fill_rrect_vgrad(c, x, y, w, h, r, fl, 2); }
        else fill_rrect_vgrad(c, x, y, w, h, r, state == 1 ? mxh : mx, 4);
        stroke_rrect(c, x, y, w, h, r, 0x59FFFFFF);
    } else {
        if (state == 3) {
            static const Stop fl[] = { { 0, 0xFFFFD48A }, { 1000, 0xFFF0A830 } };
            fill_rrect_vgrad(c, x, y, w, h, r, fl, 2);
        } else if (state == 2) {
            static const Stop ac[] = { { 0, 0x40000000 }, { 1000, 0x14000000 } };
            fill_rrect(c, x, y, w, h, r, 0x4D78966E);
            fill_rrect_vgrad(c, x, y, w, h, r, ac, 2);
        } else {
            static const Stop nb[] = { { 0, 0x6BFFFFFF }, { 480, 0x33FFFFFF }, { 520, 0x1AFFFFFF }, { 1000, 0x38FFFFFF } };
            static const Stop hb[] = { { 0, 0x94FFFFFF }, { 480, 0x52FFFFFF }, { 520, 0x33FFFFFF }, { 1000, 0x52FFFFFF } };
            fill_rrect(c, x, y, w, h, r, state == 1 ? 0x4D96BE8C : 0x4096AA8C);
            fill_rrect_vgrad(c, x, y, w, h, r, state == 1 ? hb : nb, 4);
        }
        stroke_rrect(c, x, y, w, h, r, 0xB3FFFFFF);
        if (state == 2) {
            fill_rect(c, x + 2, y + 1, w - 4, 1, 0x59000000);
            fill_rect(c, x + 1, y + 2, w - 2, 1, 0x26000000);
        } else fill_rect(c, x + 2, y + 1, w - 4, 1, 0x66FFFFFF);
    }
    task_icon(t);
    int isz = S(16);
    int op = minimized ? 217 : 255;
    if (t->icon.px) draw_img_at(c, &t->icon, x + (compact_tasks || !t->h ? (w-isz)/2 : S(5)), y + (h - isz) / 2, isz, isz, op);
    if (!t->h) return;
    if (compact_tasks) {
        for (int j=0;j<g_ntasks;j++) if (t!=&g_tasks[j] && same_app(t,&g_tasks[j])) {
            fill_rect(c,x+S(5),y+h-S(3),w-S(10),S(2),0xFF9CEEFF);
            break;
        }
        return;
    }
    TextFx fx = { 0xE6000000, S(1.5) > 0 ? S(1.5) : 1, 22, 0xFF000000, 0, S(1), 0 };
    RECT tr = { x + S(24), y, x + w - S(8), y + h };
    if (tr.right > tr.left + S(4))
        text_fx(c, font(12, FW_NORMAL), t->title, tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, minimized ? 0xD9FFFFFF : 0xFFFFFFFF, &fx);
}

static void draw_ball(Canvas *c, BOOL hot)
{
    double cx = (g_ball.left + g_ball.right) / 2.0, cy = (g_ball.top + g_ball.bottom) / 2.0, r = SF(8);
    /* 0 0 2px rgb(0 0 0 / .5) */
    fill_disc(c, cx, cy, r + SF(1.5), 0x30000000);
    fill_disc(c, cx, cy, r, g_sidebar_on ? 0xCC000000 : 0xB3000000);
    if (g_sidebar_on) {
        static const Stop st[] = { { 0, 0xFFF4F5F5 }, { 380, 0xFFD3D7D6 }, { 500, 0xFF8E9693 }, { 620, 0xFF6C7571 }, { 850, 0xFF9EA6A2 }, { 1000, 0xFFD4D9D6 } };
        int y0 = g_ball.top + 1, hh = g_ball.bottom - g_ball.top - 2;
        for (int j = 0; j < hh; j++) {
            uint32_t col = grad_at(st, 6, (int)((j + 0.5) * 1000 / hh));
            for (int i = g_ball.left; i < g_ball.right; i++) {
                double d = hypot(i + 0.5 - cx, y0 + j + 0.5 - cy) - (r - 1);
                if (d < 0.5) plot_cov(c, i, y0 + j, col, fmin(1, 0.5 - d));
            }
        }
        stroke_circle(c, cx, cy, r - 1.5, 1, 0x73FFFFFF);
        /* the glyph: a bar over a triangle pointing down, #4b52ad, 7 x 6 */
        double gx = cx - SF(3.5), gy = cy - SF(3);
        fill_rect(c, (int)floor(gx + 0.5), (int)floor(gy + 0.5), S(7), S(1.3) > 0 ? S(1.3) : 1, 0xFF4B52AD);
        fill_tri(c, gx, gy + SF(2), gx + SF(7), gy + SF(2), gx + SF(3.5), gy + SF(6), 0xFF4B52AD);
    } else {
        for (int j = g_ball.top + 1; j < g_ball.bottom - 1; j++)
            for (int i = g_ball.left + 1; i < g_ball.right - 1; i++) {
                double d = hypot(i + 0.5 - cx, j + 0.5 - cy) - (r - 1);
                if (d >= 0.5) continue;
                double t = hypot(i + 0.5 - cx, j + 0.5 - (g_ball.top + SF(16) * .35)) / (r * 1.25);
                static const Stop st[] = { { 0, 0xFFF4F6F7 }, { 450, 0xFFDFE3E6 }, { 800, 0xFFBCC3C8 }, { 1000, 0xFFE9ECEE } };
                plot_cov(c, i, j, grad_at(st, 4, (int)(fmin(1, t) * 1000)), fmin(1, 0.5 - d));
            }
        stroke_circle(c, cx, cy, r - 1.5, 1, 0xCCFFFFFF);
        /* rotated 180 degrees: a triangle pointing up over a bar, #3644a6, 8 x 4 */
        double gx = cx - SF(4), gy = cy - SF(3);
        fill_tri(c, gx, gy + SF(3), gx + SF(8), gy + SF(3), gx + SF(4), gy, 0xFF3644A6);
        fill_rect(c, (int)floor(gx + 0.5), (int)floor(gy + SF(4) + 0.5), S(8), 1, 0xFF3644A6);
    }
    if (hot) stroke_circle(c, cx, cy, r + SF(1), SF(2), 0x66FFFFFF);
}

/* a small glass button with a white glyph (0 magnifier, 1 desktops) */
static void draw_tool_btn(Canvas *c, RECT r, int glyph, int state /* 0, 1 hover, 2 pressed or open */)
{
    int x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0) return;
    double rr = SF(3);
    if (state) {
        if (g_maxmode) {
            static const Stop mxh[] = { { 0, 0xFF6A7076 }, { 480, 0xFF4A4F55 }, { 520, 0xFF383C41 }, { 1000, 0xFF42464B } };
            static const Stop ma[] = { { 0, 0xFF1A1B1D }, { 1000, 0xFF2C2F33 } };
            fill_rrect_vgrad(c, x, y, w, h, rr, state == 2 ? ma : mxh, state == 2 ? 2 : 4);
            stroke_rrect(c, x, y, w, h, rr, 0x59FFFFFF);
        } else if (state == 2) {
            static const Stop ac[] = { { 0, 0x40000000 }, { 1000, 0x14000000 } };
            fill_rrect(c, x, y, w, h, rr, 0x4D78966E);
            fill_rrect_vgrad(c, x, y, w, h, rr, ac, 2);
            stroke_rrect(c, x, y, w, h, rr, 0xB3FFFFFF);
        } else {
            static const Stop hb[] = { { 0, 0x94FFFFFF }, { 480, 0x52FFFFFF }, { 520, 0x33FFFFFF }, { 1000, 0x52FFFFFF } };
            fill_rrect(c, x, y, w, h, rr, 0x4D96BE8C);
            fill_rrect_vgrad(c, x, y, w, h, rr, hb, 4);
            stroke_rrect(c, x, y, w, h, rr, 0xB3FFFFFF);
        }
    }
    double cx = x + w / 2.0, cy = y + h / 2.0;
    uint32_t ink = 0xFFFFFFFF, sh = 0x8C000000;
    for (int pass = 0; pass < 2; pass++) {
        double o = pass ? 0 : SF(1);
        uint32_t col = pass ? ink : sh;
        if (glyph == 0) {
            stroke_circle(c, cx - SF(1.5) + o, cy - SF(1.5) + o, SF(4.6), SF(1.7), col);
            draw_line(c, cx + SF(1.9) + o, cy + SF(1.9) + o, cx + SF(5.8) + o, cy + SF(5.8) + o, SF(2.4), col, TRUE);
        } else {
            /* two desktops, one behind the other */
            double bx = cx - SF(7) + o, by = cy - SF(5.5) + o;
            frame_rect(c, (int)(bx + SF(4)), (int)by, S(10), S(8), col);
            fill_rect(c, (int)bx, (int)(by + SF(3)), S(10), S(8), pass ? 0x40FFFFFF : 0);
            frame_rect(c, (int)bx, (int)(by + SF(3)), S(10), S(8), col);
            fill_rect(c, (int)bx, (int)(by + SF(3)), S(10), S(2), col);
        }
    }
}

static BOOL g_desk_menu_open;

static void taskbar_paint(void)
{
    if (!g_tb || (!cfg.hide_win_taskbar && !g_demo)) return;
    int W = g_tb_w, H = TB_H;
    if (!canvas_make(&g_tb_cv, W, H)) return;
    Canvas *c = &g_tb_cv;
    canvas_clear(c);
    for (int j = 0; j < H; j++) {
        double yl = (j + 0.5) / g_s;
        uint32_t col;
        if (g_maxmode) {
            col = j == 0 ? 0xFF000000 : grad_at(TB_MAX, 6, (int)((j - 0.5) * 1000 / (H - 1)));
            set_rect(c, 0, j, W, 1, col);
            if (j == 1) fill_rect(c, 0, j, W, 1, 0x2EFFFFFF);
        } else {
            col = band_at(TB_BANDS, 6, yl);
            set_rect(c, 0, j, W, 1, col);
        }
    }
    draw_pill(c, g_sm_open ? 2 : (g_tb_hot == HIT_START ? 1 : 0));
    for (int i = 0; i < g_ntasks; i++) {
        Task *t = &g_tasks[i];
        if (t->w <= 0) continue;
        int st = t->flash ? 3 : (t->h == g_active ? 2 : (g_tb_hot == HIT_TASK + i ? 1 : 0));
        if (!t->h) st=g_tb_hot==HIT_TASK+i;
        else if (compact_tasks) for (int j=i+1;j<g_ntasks;j++) {
            if (!same_app(t,&g_tasks[j])) continue;
            if (g_tasks[j].h==g_active) st=2;
            if (g_tasks[j].flash) st=3;
        }
        draw_task(c, t, st);
    }
    draw_ball(c, g_tb_hot == HIT_BALL);
    draw_tool_btn(c, g_btn_search, 0, g_tb_press == HIT_SEARCHBTN ? 2 : (g_tb_hot == HIT_SEARCHBTN ? 1 : 0));
    draw_tool_btn(c, g_btn_desk, 1, (g_desk_menu_open && menus_open()) || g_tb_press == HIT_DESKBTN ? 2 : (g_tb_hot == HIT_DESKBTN ? 1 : 0));
    if (g_ncells) {
        fill_rect(c, g_strip.left, g_strip.top, g_strip.right - g_strip.left, g_strip.bottom - g_strip.top, 0x0FFFFFFF);
        for (int k = 0; k < g_ncells; k++) {
            int x = g_strip.left + k * S(32);
            if (g_tb_hot == HIT_CELL + k) fill_rect(c, x, g_strip.top, S(32), g_strip.bottom - g_strip.top, 0x38FFFFFF);
            int isz = S(16);
            draw_img_at(c, &g_cell_img[k], x + S(8), g_strip.top, isz, isz, 255);
            double tx = x + S(32) - SF(1), ty = g_strip.top + SF(1);
            fill_tri(c, tx - SF(6), ty, tx, ty, tx, ty + SF(6), 0xFFCFD2D6);
        }
    }
    if (bar_count) {
        fill_rect(c, g_strip.right, 1, W - g_strip.right, H - 1, 0x60051025);
        fill_rect(c, g_strip.right, S(3), 1, H - S(6), 0x66FFFFFF);
        for (int i = 0; i < bar_count; i++) tray_draw(c, bar_tray[i], bar_ids[i], g_tb_hot == HIT_TRAY + i);
    }
    layered_update(g_tb, c, g_tb_x, g_tb_y, 255);
}

/* ---------------------------------------------------------------------------------------------------- behaviour */
static BOOL window_is_maximized_here(HWND h)
{
    if (!IsWindowVisible(h) || IsIconic(h) || !IsZoomed(h) || is_cloaked(h)) return FALSE;
    HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTONULL);
    return m == MonitorFromWindow(g_tb, MONITOR_DEFAULTTOPRIMARY);
}

static BOOL CALLBACK maxmode_enum(HWND h, LPARAM lp)
{
    if (is_task_window(h) && window_is_maximized_here(h)) { *(BOOL *)lp = TRUE; return FALSE; }
    return TRUE;
}

static void sidebar_paint(void);
static void reload_slides(void);
static void sidebar_set_open(BOOL on);
static void tiles_pop(int cell);
static void volume_popup(int x, int y);
static void vol_step(int delta);
static void net_open(void);

static void maxmode_check(void)
{
    BOOL m = FALSE;
    if (!g_demo) EnumWindows(maxmode_enum, (LPARAM)&m);
    if (m != g_maxmode) {
        g_maxmode = m;
        taskbar_paint();
        sidebar_paint();
    }
}

static void tasks_changed(void)
{
    tasks_refresh();
    taskbar_layout();
    taskbar_paint();
    multimon_repaint_all();
}

static void task_click(int i)
{
    if (i < 0 || i >= g_ntasks) return;
    HWND h = g_tasks[i].h;
    if (!h) { launch(g_tasks[i].shortcut,NULL); return; }
    if (compact_tasks) {
        int current=task_find(g_active);
        if (current>=0 && same_app(&g_tasks[i],&g_tasks[current])) {
            for (int k=1;k<g_ntasks;k++) {
                int j=(current+k)%g_ntasks;
                if (same_app(&g_tasks[i],&g_tasks[j])) { i=j; h=g_tasks[j].h; break; }
            }
        }
    }
    g_tasks[i].flash = FALSE;
    if (g_demo) { g_active = h; taskbar_paint(); return; }
    if (IsIconic(h)) {
        ShowWindowAsync(h, SW_RESTORE);
        SwitchToThisWindow(h, TRUE);
    } else if (h == GetForegroundWindow() || h == g_active) {
        PostMessageW(h, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        g_active = NULL;
    } else {
        SwitchToThisWindow(h, TRUE);
        force_foreground(h);
    }
    taskbar_paint();
}

static HWND g_ctx_task;
static void task_menu_cb(int id, MenuItem *it)
{
    (void)it;
    HWND h = g_ctx_task;
    if (!IsWindow(h)) return;
    switch (id) {
    case 1: ShowWindowAsync(h, SW_RESTORE); SwitchToThisWindow(h, TRUE); break;
    case 2: PostMessageW(h, WM_SYSCOMMAND, SC_MINIMIZE, 0); break;
    case 3: ShowWindowAsync(h, SW_MAXIMIZE); SwitchToThisWindow(h, TRUE); break;
    case 4: PostMessageW(h, WM_SYSCOMMAND, SC_CLOSE, 0); break;
    }
}

static void task_menu(int i, int x, int y)
{
    static MenuDef *m;
    menu_free(m);
    m = menu_new(MK_STATIC, FALSE);
    if (!m || i < 0 || i >= g_ntasks) return;
    HWND h = g_tasks[i].h;
    if (!h) return;
    g_ctx_task = h;
    LONG st = g_demo ? (WS_MINIMIZEBOX | WS_MAXIMIZEBOX) : GetWindowLongW(h, GWL_STYLE);
    BOOL ic = !g_demo && IsIconic(h), zm = !g_demo && IsZoomed(h);
    menu_add(m, tr(L"Restore"), 1, (ic || zm) ? 0 : MI_DISABLED);
    menu_add(m, tr(L"Minimize"), 2, (!ic && (st & WS_MINIMIZEBOX)) ? 0 : MI_DISABLED);
    menu_add(m, tr(L"Maximize"), 3, (!zm && (st & WS_MAXIMIZEBOX)) ? 0 : MI_DISABLED);
    menu_sep(m);
    menu_add(m, tr(L"Close"), 4, MI_BOLD);
    menu_show(m, x, y, TRUE, task_menu_cb, g_tb);
}

/* the taskbar's own menu */
#define TBM_CASCADE   1
#define TBM_TILEH     2
#define TBM_TILEV     3
#define TBM_DESKTOP   4
#define TBM_TASKMGR   5
#define TBM_LHTASKMGR 21
#define TBM_SIDEBAR   6
#define TBM_WINTRAY   7
#define TBM_UPDATE    8
#define TBM_FRAMES    9
#define TBM_WINKEY    10
#define TBM_SOUNDS    11
#define TBM_WATERMARK 12
#define TBM_EXIT      13
#define TBM_SBTOP     14
#define TBM_WINSTART  15
#define TBM_PROPERTIES 16
#define TBM_CONTROL 17

static void watermark_update(void);
static void wm_keep_low(void);
static void shell_exit(BOOL restore_windows_taskbar);
static void apply_layout(void);

static void show_desktop(void)
{
    if (g_demo) { LOG(L"show desktop"); return; }
    INPUT in[4];
    memset(in, 0, sizeof(in));
    for (int i = 0; i < 4; i++) in[i].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_LWIN;
    in[1].ki.wVk = 'D';
    in[2].ki.wVk = 'D'; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].ki.wVk = VK_LWIN; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

static void tb_menu_cb(int id, MenuItem *it)
{
    (void)it;
    switch (id) {
    case TBM_CASCADE: CascadeWindows(NULL, MDITILE_ZORDER, NULL, 0, NULL); break;
    case TBM_TILEH: TileWindows(NULL, MDITILE_HORIZONTAL, NULL, 0, NULL); break;
    case TBM_TILEV: TileWindows(NULL, MDITILE_VERTICAL, NULL, 0, NULL); break;
    case TBM_DESKTOP: show_desktop(); break;
    case TBM_TASKMGR: launch(L"taskmgr.exe", NULL); break;
    case TBM_LHTASKMGR: taskmgr4074_open(); break;
    case TBM_SIDEBAR: sidebar_set_open(!g_sidebar_on); break;
    case TBM_SBTOP: cfg.sidebar_top = !cfg.sidebar_top; reg_set_dword(L"SidebarOnTop", cfg.sidebar_top); apply_layout(); break;
    case TBM_WINTRAY: win_taskbar_peek(); break;
    case TBM_CONTROL: open_control(); break;
    case TBM_UPDATE: launch(L"ms-settings:windowsupdate", NULL); break;
    case TBM_FRAMES:
        cfg.frames = !cfg.frames;
        reg_set_dword(L"JadeFrames", cfg.frames);
        if (cfg.frames) EnumWindows(tint_enum, 0); else frames_untint_all();
        break;
    case TBM_WINKEY: cfg.winkey = !cfg.winkey; reg_set_dword(L"WindowsKeyOpensLonghornStart", cfg.winkey); cfg_load(); break;
    case TBM_SOUNDS: cfg.sounds = !cfg.sounds; reg_set_dword(L"Sounds", cfg.sounds); break;
    case TBM_WATERMARK: cfg.watermark = !cfg.watermark; reg_set_dword(L"Watermark", cfg.watermark); watermark_update(); break;
    case TBM_WINSTART: {
        /* the Windows 11 Start menu, for whatever the Longhorn one does not offer */
        INPUT in[2];
        memset(in, 0, sizeof(in));
        in[0].type = in[1].type = INPUT_KEYBOARD;
        in[0].ki.wVk = VK_LWIN;
        in[1].ki.wVk = VK_LWIN;
        in[1].ki.dwFlags = KEYEVENTF_KEYUP;
        g_winstart_asked = TRUE;
        g_winstart_asked_at = GetTickCount();
        if (!g_demo) SendInput(2, in, sizeof(INPUT));
        break;
    }
    case TBM_PROPERTIES: lh_run(L"/properties taskbar"); break;
    case TBM_EXIT: shell_exit(TRUE); break;
    }
}

static void taskbar_menu(int x, int y)
{
    static MenuDef *m, *sub;
    menu_free(m);
    m = menu_new(MK_STATIC, FALSE);
    if (!m) return;
    m->prefix = TRUE;
    sub = menu_new(MK_STATIC, FALSE);
    menu_add(m, tr(L"Cascade Windows"), TBM_CASCADE, 0);
    menu_add(m, tr(L"Tile Windows Horizontally"), TBM_TILEH, 0);
    menu_add(m, tr(L"Tile Windows Vertically"), TBM_TILEV, 0);
    menu_add(m, tr(L"Show the Desktop"), TBM_DESKTOP, 0);
    menu_sep(m);
    menu_add(m, tr(L"Longhorn Task Manager"), TBM_LHTASKMGR, 0);
    menu_add(m, tr(L"Task Manager"), TBM_TASKMGR, 0);
    menu_sep(m);
    menu_add(m, tr(L"Sidebar"), TBM_SIDEBAR, g_sidebar_on ? MI_CHECK : 0);
    menu_add(m, tr(L"Longhorn Control..."), TBM_CONTROL, 0);
    menu_add(m, tr(L"Show Windows Notification Area"), TBM_WINTRAY, 0);
    menu_add(m, tr(is_win11() ? L"Open Windows 11 Start" : L"Open Windows 10 Start"), TBM_WINSTART, 0);
    menu_sep(m);
    MenuItem *lh = menu_add(m, tr(L"Longhorn"), 0, 0);
    if (lh && sub) {
        lh->sub = sub;
        menu_add(sub, tr(L"Windows Update..."), TBM_UPDATE, MI_BOLD);
        menu_sep(sub);
        menu_add(sub, tr(L"Keep Sidebar on Top"), TBM_SBTOP, cfg.sidebar_top ? MI_CHECK : 0);
        menu_add(sub, tr(L"Jade Window Frames"), TBM_FRAMES, cfg.frames ? MI_CHECK : 0);
        menu_add(sub, tr(L"Windows Key Opens This Start Menu"), TBM_WINKEY, cfg.winkey ? MI_CHECK : 0);
        menu_add(sub, tr(L"Sounds"), TBM_SOUNDS, cfg.sounds ? MI_CHECK : 0);
        menu_add(sub, tr(L"Build Watermark"), TBM_WATERMARK, cfg.watermark ? MI_CHECK : 0);

        sub->minw = 200;
    }
    menu_sep(m);
    menu_add(m, tr(L"P&roperties"), TBM_PROPERTIES, 0);
    menu_add(m, tr(L"Exit Longhorn Shell"), TBM_EXIT, 0);
    m->minw = 190;
    menu_show(m, x, y, TRUE, tb_menu_cb, g_tb);
}

static void start_ctx_cb(int id, MenuItem *it)
{
    (void)it;
    wchar_t p[MAX_PATH];
    switch (id) {
    case 1: if (SHGetFolderPathW(NULL, CSIDL_STARTMENU, NULL, 0, p) == S_OK) launch_explorer(p); break;
    case 2: if (SHGetFolderPathW(NULL, CSIDL_COMMON_STARTMENU, NULL, 0, p) == S_OK) launch_explorer(p); break;
    case 3: launch(L"search-ms:", NULL); break;
    case 4: launch(L"ms-settings:windowsupdate", NULL); break;
    case 5: lh_run(L"/properties start"); break;
    }
}

static void start_context(int x, int y)
{
    static MenuDef *m;
    menu_free(m);
    m = menu_new(MK_STATIC, FALSE);
    if (!m) return;
    m->prefix = TRUE;
    menu_add(m, tr(L"Open"), 1, MI_BOLD);
    menu_add(m, tr(L"Open All Users"), 2, 0);
    menu_add(m, tr(L"Search..."), 3, 0);
    menu_sep(m);
    menu_add(m, tr(L"Windows Update..."), 4, 0);
    menu_add(m, tr(L"P&roperties"), 5, 0);
    menu_show(m, x, y, TRUE, start_ctx_cb, g_tb);
}

static void cell_click(int k)
{
    int x = g_tb_x + g_strip.left + k * S(32);
    switch (k) {
    case 6: net_open(); break;
    case 7: volume_popup(x + S(16), g_tb_y); break;
    case 8: launch(L"windowsdefender:", NULL); break;
    default: tiles_pop(k); break;
    }
}

/* ---------------------------------------------------------------------------------------------------- desktops */
/* The virtual desktops of Windows, as Explorer keeps them in the registry; switching goes through Windows' own keys
   (Ctrl+Windows+Left/Right, +D for a new one, +F4 to close one), which are documented and stay the same across builds. */
#define VD_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops"
static int vd_list(GUID *ids, int max, int *cur)
{
    BYTE buf[16 * 64];
    DWORD cb = sizeof(buf);
    int n = 0;
    *cur = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, VD_KEY, L"VirtualDesktopIDs", RRF_RT_REG_BINARY, NULL, buf, &cb) == ERROR_SUCCESS) n = (int)(cb / 16);
    if (n > max) n = max;
    memcpy(ids, buf, (size_t)n * 16);
    GUID now;
    cb = sizeof(now);
    if (n && RegGetValueW(HKEY_CURRENT_USER, VD_KEY, L"CurrentVirtualDesktop", RRF_RT_REG_BINARY, NULL, &now, &cb) == ERROR_SUCCESS)
        for (int i = 0; i < n; i++) if (!memcmp(&ids[i], &now, 16)) *cur = i;
    if (!n) n = 1;   /* Windows writes the list once there is a second desktop */
    return n;
}

static void vd_keys(WORD vk, int times)
{
    for (int t = 0; t < times; t++) {
        INPUT in[6];
        memset(in, 0, sizeof(in));
        for (int i = 0; i < 6; i++) in[i].type = INPUT_KEYBOARD;
        in[0].ki.wVk = VK_LWIN;
        in[1].ki.wVk = VK_CONTROL;
        in[2].ki.wVk = vk;
        in[3].ki.wVk = vk; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
        in[4].ki.wVk = VK_CONTROL; in[4].ki.dwFlags = KEYEVENTF_KEYUP;
        in[5].ki.wVk = VK_LWIN; in[5].ki.dwFlags = KEYEVENTF_KEYUP;
        if (vk == VK_LEFT || vk == VK_RIGHT) { in[2].ki.dwFlags |= KEYEVENTF_EXTENDEDKEY; in[3].ki.dwFlags |= KEYEVENTF_EXTENDEDKEY; }
        SendInput(6, in, sizeof(INPUT));
        if (t + 1 < times) Sleep(120);
    }
}

#define VDM_NEW   900
#define VDM_CLOSE 901
#define VDM_VIEW  902
static int g_vd_cur, g_vd_n;

static void desk_menu_cb(int id, MenuItem *it)
{
    (void)it;
    g_desk_menu_open = FALSE;
    if (id >= 1 && id <= 64) {
        int to = id - 1;
        if (to != g_vd_cur) vd_keys(to > g_vd_cur ? VK_RIGHT : VK_LEFT, abs(to - g_vd_cur));
    } else if (id == VDM_NEW) vd_keys('D', 1);
    else if (id == VDM_CLOSE) vd_keys(VK_F4, 1);
    else if (id == VDM_VIEW) {
        INPUT in[4];
        memset(in, 0, sizeof(in));
        for (int i = 0; i < 4; i++) in[i].type = INPUT_KEYBOARD;
        in[0].ki.wVk = VK_LWIN; in[1].ki.wVk = VK_TAB;
        in[2].ki.wVk = VK_TAB; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
        in[3].ki.wVk = VK_LWIN; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(4, in, sizeof(INPUT));
    }
    taskbar_paint();
}

static MenuDef *g_desk_menu;
static void desk_menu(void)
{
    if (g_desk_menu) { menu_free(g_desk_menu); g_desk_menu = NULL; }
    MenuDef *m = menu_new(MK_STATIC, FALSE);
    if (!m) return;
    GUID ids[64];
    g_vd_n = vd_list(ids, 64, &g_vd_cur);
    for (int i = 0; i < g_vd_n; i++) {
        wchar_t name[128], key[200], gs[64];
        name[0] = 0;
        if (g_vd_n > 1 || ids[0].Data1) {
            StringFromGUID2(&ids[i], gs, 64);
            _snwprintf(key, 200, VD_KEY L"\\Desktops\\%s", gs);
            DWORD cb = sizeof(name);
            if (RegGetValueW(HKEY_CURRENT_USER, key, L"Name", RRF_RT_REG_SZ, NULL, name, &cb) != ERROR_SUCCESS) name[0] = 0;
        }
        if (!name[0]) _snwprintf(name, 128, tr(L"Desktop %d"), i + 1);
        menu_add(m, name, i + 1, i == g_vd_cur ? MI_CHECK : 0);
    }
    menu_sep(m);
    menu_add(m, tr(L"New Desktop"), VDM_NEW, 0);
    menu_add(m, tr(L"Close This Desktop"), VDM_CLOSE, g_vd_n > 1 ? 0 : MI_DISABLED);
    menu_sep(m);
    menu_add(m, tr(L"Show All Windows"), VDM_VIEW, 0);
    m->minw = 170;
    g_desk_menu = m;
    g_desk_menu_open = TRUE;
    menu_show(m, g_tb_x + g_btn_desk.left, g_tb_y, TRUE, desk_menu_cb, g_tb);
    taskbar_paint();
}

static void sm_search_open(void);
static void desk_context_menu(int x, int y, BOOL shift);
static void deskmenu_start(void);
static void deskmenu_stop(void);

static LRESULT CALLBACK tb_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_SHELLHOOK && WM_SHELLHOOK) {
        HWND w = (HWND)lp;
        switch (wp & 0x7FFF) {
        case HSHELL_WINDOWCREATED: case HSHELL_WINDOWDESTROYED:
            tasks_changed();
            maxmode_check();
            if ((wp & 0x7FFF) == HSHELL_WINDOWCREATED) frame_tint(w);
            break;
        case HSHELL_WINDOWACTIVATED: {
            int i = task_find(w);
            if (i < 0 && w && is_task_window(w)) { tasks_refresh(); i = task_find(w); taskbar_layout(); }
            g_active = i >= 0 ? w : NULL;
            if (i >= 0) g_tasks[i].flash = FALSE;
            taskbar_paint();
            break;
        }
        case HSHELL_REDRAW: {
            int i = task_find(w);
            if (i >= 0) {
                GetWindowTextW(w, g_tasks[i].title, 256);
                if (wp & 0x8000) g_tasks[i].flash = w != GetForegroundWindow();
                else { img_free(&g_tasks[i].icon); g_tasks[i].icon_done = FALSE; }
                taskbar_paint();
            } else tasks_changed();
            break;
        }
        }
        return 0;
    }
    if (msg == WM_TASKBARCREATED && WM_TASKBARCREATED) {
        /* Explorer restarted: its taskbar is back, hide it again */
        LOG(L"TaskbarCreated");
        tray_sync_windows(cfg.control_icon);
        win_taskbar_hide(TRUE);
        apply_layout();
        return 0;
    }
    switch (msg) {
    case WM_APP_TRAYCMD:
        if (wp != 4074) return 0;
        if (lp == WM_LBUTTONUP) open_control();
        else if (lp == WM_RBUTTONUP) { POINT pt; GetCursorPos(&pt); tray_menu(pt.x, pt.y, -1); }
        return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        int hit = taskbar_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != g_tb_hot) {
            g_tb_hot = hit;
            tip_hide();
            if (hit < HIT_TASK || hit >= HIT_CELL) thumb_close();
            taskbar_paint();
            KillTimer(h, T_TIP);
            if (hit >= 0) SetTimer(h, T_TIP, (hit >= HIT_TASK && hit < HIT_CELL) ? 350 : 600, NULL);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_tb_press = -1;
        if (g_tb_hot >= 0) { g_tb_hot = -1; taskbar_paint(); }
        KillTimer(h, T_TIP);
        tip_hide();
        return 0;
    case WM_LBUTTONDOWN: {
        tip_hide();
        thumb_close();
        int hit = taskbar_hit((short)LOWORD(lp), (short)HIWORD(lp));
        g_tb_press = hit;
        if (hit == HIT_START) {
            if (menus_open() && !g_sm_open) menu_close_all();
            sm_toggle();
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int hit = taskbar_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != g_tb_press) { g_tb_press = -1; return 0; }
        g_tb_press = -1;
        if (hit == HIT_BALL) sidebar_set_open(!g_sidebar_on);
        else if (hit == HIT_SEARCHBTN) { menu_close_all(); sm_search_open(); }
        else if (hit == HIT_DESKBTN) { if (menus_open() && g_desk_menu_open) { menu_close_all(); g_desk_menu_open = FALSE; taskbar_paint(); } else { menu_close_all(); sm_close(); desk_menu(); } }
        else if (hit >= HIT_TRAY && hit < HIT_TRAY + bar_count) {
            int j = hit - HIT_TRAY;
            menu_close_all(); sm_close();
            tray_activate(bar_ids[j], g_tb_x + bar_tray[j].left + S(11), g_tb_y);
        }
        else if (hit >= HIT_CELL) { menu_close_all(); cell_click(hit - HIT_CELL); }
        else if (hit >= HIT_TASK) { menu_close_all(); sm_close(); task_click(hit - HIT_TASK); }
        return 0;
    }
    case WM_MBUTTONUP: {
        tip_hide();
        thumb_close();
        int hit = taskbar_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit >= HIT_TASK && hit < HIT_CELL) {
            int idx = hit - HIT_TASK;
            if (!g_demo && idx >= 0 && idx < g_ntasks && g_tasks[idx].h && IsWindow(g_tasks[idx].h))
                PostMessageW(g_tasks[idx].h, WM_SYSCOMMAND, SC_CLOSE, 0);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(h, &pt);
        int hit = taskbar_hit(pt.x, pt.y);
        if ((hit >= HIT_TRAY && hit < HIT_TRAY + bar_count && bar_ids[hit - HIT_TRAY] == TR_VOL) || hit == HIT_CELL + 7) {
            vol_step(GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        }
        break;
    }
    case WM_RBUTTONUP: {
        tip_hide();
        thumb_close();
        int hit = taskbar_hit((short)LOWORD(lp), (short)HIWORD(lp));
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ClientToScreen(h, &pt);
        menu_close_all();
        sm_close();
        if (hit >= HIT_TASK && hit < HIT_CELL) task_menu(hit - HIT_TASK, pt.x, pt.y);
        else if (hit >= HIT_TRAY && hit < HIT_TRAY + bar_count) tray_menu(pt.x, pt.y, bar_ids[hit - HIT_TRAY]);
        else if (hit == HIT_START) start_context(pt.x, pt.y);
        else taskbar_menu(pt.x, pt.y);
        return 0;
    }
    case WM_TIMER:
        switch (wp) {
        case T_TASKS: tasks_changed(); break;
        case T_MAXMODE: KillTimer(h, T_MAXMODE); maxmode_check(); break;
        case T_HIDEWIN: {
            static int minute = -1;
            SYSTEMTIME now; GetLocalTime(&now);
            if (minute != now.wMinute) {
                minute = now.wMinute;
                if (!g_sidebar_on && cfg.time_bar) taskbar_paint();
                multimon_repaint_all();
            }
            HWND tray = win_taskbar();
            if (!g_peek && cfg.hide_win_taskbar && tray && IsWindowVisible(tray)) ShowWindow(tray, SW_HIDE);
            winstart_check(GetForegroundWindow());
            wm_keep_low();
            if (cfg.watermark && g_wm && !IsWindow(g_wm)) watermark_update();   /* Explorer started again */
            break;
        }
        case T_PEEK: win_taskbar_peek_tick(); break;
        case T_ANIM: KillTimer(h, T_ANIM); apply_layout(); break;
        case T_MENUSUB: menu_sub_timer(); break;
        case T_APPS:
            KillTimer(h, T_APPS);
            apps_refresh(TRUE);
            break;
        case T_TIP: {
            KillTimer(h, T_TIP);
            POINT pt;
            GetCursorPos(&pt);
            RECT r;
            GetWindowRect(h, &r);
            int hit = taskbar_hit(pt.x - r.left, pt.y - r.top);
            if (hit != g_tb_hot || menus_open() || g_sm_open) break;   /* not over the open Start menu's search box */
            if (hit == HIT_START) tip_show(tr(L"Click here to begin"), pt.x, r.top, TRUE);
            else if (hit == HIT_BALL) tip_show(g_sidebar_on ? tr(L"Hide Sidebar") : tr(L"Show Sidebar"), pt.x, r.top, TRUE);
            else if (hit == HIT_SEARCHBTN) tip_show(tr(L"Search programs, settings and files"), pt.x, r.top, TRUE);
            else if (hit == HIT_DESKBTN) tip_show(tr(L"Desktops"), pt.x, r.top, TRUE);
            else if (hit >= HIT_TRAY && hit < HIT_TRAY + bar_count) tip_show(tray_name(bar_ids[hit-HIT_TRAY]), pt.x, r.top, TRUE);
            else if (hit >= HIT_CELL) tip_show(tr(CELL_TIP[hit - HIT_CELL]), pt.x, r.top, TRUE);
            else if (hit >= HIT_TASK) {
                Task *t = &g_tasks[hit - HIT_TASK];
                if (!g_demo && t->h && reg_dword(L"TaskbarThumbnails", 1))
                    thumb_show(t->h, t->title, &t->icon, r.left + t->x + t->w / 2, r.top);
                else
                    tip_show(t->title, pt.x, r.top, TRUE);
            }
            break;
        }
        }
        return 0;
    case WM_APPBAR:
        /* placing one of the two app bars moves the other: wait for the burst of notices to end, then lay out once */
        if (wp == ABN_POSCHANGED) SetTimer(h, T_ANIM, 150, NULL);
        else if (wp == ABN_FULLSCREENAPP) {
            g_fullscreen = (BOOL)lp;
            LOG(L"full-screen app %s", g_fullscreen ? L"opened" : L"closed");
            thumb_close();
            ShowWindow(g_tb, g_fullscreen || g_peek || !cfg.hide_win_taskbar ? SW_HIDE : SW_SHOWNOACTIVATE);
            if (g_sb && g_sidebar_on) ShowWindow(g_sb, g_fullscreen ? SW_HIDE : SW_SHOWNOACTIVATE);
            if (g_fullscreen) chrome_hide(); else chrome_sync();
            multimon_sync_taskbars();
        }
        return 0;
    case WM_APP_RELOAD: {
        ui_language_load();
        if (wp==1 && !g_demo) {
            pack_load();
            img_free(&g_img_flag);
            img_load(L"startflag",&g_img_flag);
            make_flag_glow();
            img_free(&g_ico_folder);
            img_load(L"m-folder",&g_ico_folder);
            reload_slides();
            if (g_sidebar_on) sidebar_paint();
        }
        /* Longhorn Settings changed something */
        BOOL sidebar_was = cfg.sidebar, top_was = cfg.sidebar_top, wm_was = cfg.watermark;
        BOOL was_hidden = cfg.hide_win_taskbar, frames = cfg.frames;
        cfg_load();
        tasks_changed();
        if (!g_demo) {
            if (cfg.hide_win_taskbar != was_hidden) {
                KillTimer(g_tb, T_PEEK); g_peek = FALSE;
                ShowWindow(g_tb, SW_HIDE);
                win_taskbar_hide(cfg.hide_win_taskbar);
            }
            if (frames != cfg.frames) {
                if (cfg.frames) EnumWindows(tint_enum, 0); else frames_untint_all();
            }
            tray_sync_windows(cfg.control_icon);
            if (reg_dword(L"LiveAuroraWallpaper", 0)) aurora_start(FALSE);
            else aurora_stop();
            chrome_sync();
            cursors_sync(reg_dword(L"LonghornCursors", 0) != 0);
            multimon_sync_taskbars();
            rss_start_fetch();
        }
        g_tb_hot = g_tb_press = -1;
        HWND host = FindWindowExW(HWND_MESSAGE, NULL, L"LonghornPortableExplorerHost", NULL);
        if (host) PostMessageW(host, WM_APP_RELOAD, 0, 0);
        if (reg_dword(L"DesktopMenu", 1)) deskmenu_start(); else deskmenu_stop();
        if (cfg.sidebar != sidebar_was) { g_sidebar_on = !cfg.sidebar; sidebar_set_open(cfg.sidebar); }
        else if (cfg.sidebar_top != top_was) apply_layout();
        if (cfg.watermark != wm_was) watermark_update();
        if (g_sm_open) sm_close();
        sm_build();
        sm_paint_base();
        apply_layout();
        taskbar_paint();
        return 0;
    }
    case WM_APP + 19: /* WM_APP_DESKMENU: a right click on the desktop */
        desk_context_menu((short)LOWORD(lp), (short)HIWORD(lp), (BOOL)wp);
        return 0;
    case WM_APP_SEARCH:
        menu_close_all();
        sm_search_open();
        return 0;
    case WM_APP_SETTINGS:
        if (g_sm_open) sm_close();
        if (!lh_run(L"/settings")) launch(L"ms-settings:", NULL);
        return 0;
    case WM_APP_EXPLORER:
        if (g_sm_open) sm_close();
        launch_explorer(NULL);
        return 0;
    case WM_APP_RUN:
        if (g_sm_open) sm_close();
        run4074_open();
        return 0;
    case WM_APP_TASKMGR:
        if (g_sm_open) sm_close();
        taskmgr4074_open();
        return 0;
    case WM_APP_SWITCHER:
        if (g_sm_open) sm_close();
        thumb_close();
        switcher_step(wp ? -1 : 1);
        return 0;
    case WM_APP_START:
        if (menus_open() && !g_sm_open) menu_close_all();
        sm_toggle();
        return 0;
    case WM_APP + 30:
        menu_close_all();
        if (g_sm_open) { g_sm_menu_from = -1; sm_paint(); }
        return 0;
    case WM_APP_EXIT: shell_exit(TRUE); return 0;
    case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE: case WM_DPICHANGED:
        if (msg == WM_SETTINGCHANGE && wp == SPI_SETWORKAREA) return 0;
        SetTimer(h, T_ANIM, 500, NULL); /* re-layout once things settle */
        return 0;
    case WM_QUERYENDSESSION:
        session_ending(lp);
        return TRUE;
    case WM_ENDSESSION:
        if (wp) { LOG(L"end session"); win_taskbar_hide(FALSE); cursors_restore(); }
        else status_hide();
        return 0;
    case WM_CLOSE:
        return 0; /* only Exit closes the shell */
    }
    return DefWindowProcW(h, msg, wp, lp);
}
