/* ---------------------------------------------------------------------------------------------------- status screen */
/* 4074's logon surface with one line under the flag, as the build shows it while a session starts and ends: "Waiting for
   DIMS..." while the desktop loads, then "Logging Off...", "Shutting down Windows services...", "Windows is shutting
   down...". Measured on a 1920x1080 guest: the Aurora picture, the 71x61 glass flag 46px above the centre, the 19px
   line 30px below it. Windows' own screens still follow at the very end of a shut-down (they run on another desktop). */
static HWND g_st;
static Canvas g_st_cv;
static Img g_st_bg, g_st_flag;
static wchar_t g_st_text[96];
static int g_st_alpha, g_st_phase;   /* phase 0 shown, 1 black (the desktop is about to cut in), 2 fading */
static BOOL g_st_bg_tried;
#define ST_T_END  1
#define ST_T_SAFE 2
#define ST_T_FADE 3
#define ST_T_STEP 4
static Img g_boot_image;
static BOOL g_st_boot, g_st_welcome, g_st_preview;
static DWORD g_boot_start;
static const wchar_t *const power_lines[] = {
    L"Windows is restarting...", L"Windows is shutting down...", L"Logging Off..."
};

/* 4074 VGA artwork. Keep the track in image coordinates on widescreen displays. */
static void boot_paint(BOOL first)
{
    Canvas *c = &g_st_cv;
    if (!c->px) return;
    double scale = min(c->w / 640., c->h / 480.);
    int w = (int)(640*scale+.5), h = (int)(480*scale+.5);
    int x = (c->w-w)/2, y = (c->h-h)/2;
    if (first) {
        set_rect(c, 0, 0, c->w, c->h, 0xFF000000);
        draw_img_at(c, &g_boot_image, x, y, w, h, 255);
    }
    int top = y + MulDiv(354,h,480), height = y + MulDiv(363,h,480) - top;
    int step = ((GetTickCount()-g_boot_start)/100)%18;
    static const Stop orange[] = {
        {0,0xFF96300A},{109,0xFF96300A},{110,0xFFDC5C1C},{219,0xFFDC5C1C},
        {220,0xFFE8B020},{439,0xFFE8B020},{440,0xFFE66A1A},{549,0xFFE66A1A},
        {550,0xFFA82E04},{1000,0xFFA82E04}
    };
    set_rect(c,x+MulDiv(260,w,640),top,MulDiv(378,w,640)-MulDiv(260,w,640),height,0xFF000000);
    for (int i=0; i<15; ++i) {
        int left = x + MulDiv(260+8*i,w,640);
        int bw = x + MulDiv(266+8*i,w,640) - left;
        if (i<=step && i>step-3) fill_vgrad(c,left,top,bw,height,orange,10);
    }
    layered_update(g_st,c,0,0,255);
}

static void status_paint_aurora_fallback(Canvas *c)
{
    int w = c->w, h = c->h;
    if (w <= 0 || h <= 0) return;
    /* Authentic Build 4074 purple-indigo Aurora backdrop with soft vertical cyan-violet curtains */
    static const Stop bg[] = {
        { 0, 0xFF0A0D32 }, { 320, 0xFF1A1458 }, { 640, 0xFF2B126E }, { 1000, 0xFF14083C }
    };
    fill_vgrad(c, 0, 0, w, h, bg, 4);
    for (int y = 0; y < h; y++) {
        double fy = (double)y / h;
        double v_env = sin(fy * 3.14159265);
        v_env *= v_env;
        uint32_t *row = c->px + (size_t)y * w;
        for (int x = 0; x < w; x++) {
            double fx = (double)x / w;
            double wave1 = sin(fx * 9.0 + fy * 1.4) * 0.5 + 0.5;
            double wave2 = sin(fx * 15.5 - fy * 0.9 + 1.2) * 0.5 + 0.5;
            double band = exp(-((fx - 0.5) * (fx - 0.5)) / 0.14);
            double glow = (wave1 * 0.6 + wave2 * 0.4) * v_env * (0.28 + 0.72 * band);
            if (glow > 0.04) {
                uint32_t a = (uint32_t)(glow * 110.0);
                if (a > 120) a = 120;
                uint32_t col = (a << 24) | ((uint32_t)(60 + 80 * wave2) << 16) | ((uint32_t)(165 + 75 * wave1) << 8) | 255u;
                row[x] = blend_px(row[x], premul(col));
            }
        }
    }
}

static void status_paint(void)
{
    if (!g_st) return;
    if (!canvas_make(&g_st_cv, g_scr_w, g_scr_h)) return;
    Canvas *c = &g_st_cv;
    if (g_st_phase == 1) { set_rect(c, 0, 0, c->w, c->h, 0xFF000000); layered_update(g_st, c, 0, 0, 255); return; }
    if (g_st_boot) { boot_paint(TRUE); return; }
    if (!g_st_bg_tried) {
        g_st_bg_tried = TRUE;
        status_load_background(&g_st_bg,&g_st_flag);
    }
    if (g_st_bg.px) draw_img(c, &g_st_bg, 0, 0, c->w, c->h, 0, 0, g_st_bg.w, g_st_bg.h, 255);
    else status_paint_aurora_fallback(c);
    int cx = c->w / 2, cy = c->h / 2;
    if (g_st_flag.px) draw_img_at(c, &g_st_flag, cx - S(35), cy - S(46), S(71), S(61), 255);
    if (g_st_text[0]) {
        HFONT f = font_px(L"Segoe UI", S(19), FW_NORMAL, FALSE);
        TextFx fx = { 0, 0, 0, 0xC0000000, S(1), S(1), S(2) };
        RECT trc = { 0, cy + S(30), c->w, cy + S(58) };
        text_fx(c, f, g_st_text, trc, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF, &fx);
    }
    layered_update(g_st, c, 0, 0, (BYTE)(g_st_alpha < 0 ? 0 : g_st_alpha > 255 ? 255 : g_st_alpha));
}

static void status_display(const wchar_t *text, BOOL boot, BOOL welcome, BOOL preview)
{
    if (!g_st) g_st = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE, L"LonghornStatus", L"",
                                      WS_POPUP, 0, 0, 1, 1, NULL, NULL, g_inst, NULL);
    if (!g_st) return;
    KillTimer(g_st, ST_T_END);
    KillTimer(g_st, ST_T_STEP);
    g_st_boot = boot;
    g_st_welcome = welcome;
    g_st_preview = preview;
    if (boot) {
        g_boot_start = GetTickCount();
        SetTimer(g_st, ST_T_STEP, 100, NULL);
    }
    lstrcpynW(g_st_text, text ? text : L"", 96);
    g_st_alpha = 255;
    g_st_phase = 0;
    KillTimer(g_st, ST_T_FADE);
    status_paint();
    SetWindowPos(g_st, HWND_TOPMOST, 0, 0, g_scr_w, g_scr_h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    SetTimer(g_st, ST_T_SAFE, 15000, NULL);   /* never left over the desktop */
    POINT cursor;
    if (GetCursorPos(&cursor) && WindowFromPoint(cursor)==g_st) SetCursor(NULL);
}

static void status_intro(BOOL boot, BOOL welcome, BOOL preview)
{
    if (boot && !g_boot_image.px && !status_load_boot(&g_boot_image)) boot = FALSE;
    if (boot || welcome)
        status_display(boot ? L"4074 startup" : L"Waiting for DIMS...", boot, welcome, preview);
}

/* the desktop cuts in after ms: a moment of black, then the screen goes */
static void status_end_after(DWORD ms)
{
    if (!g_st || !IsWindowVisible(g_st)) return;
    SetWindowPos(g_st, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetTimer(g_st, ST_T_END, ms, NULL);
}

static void status_hide(void)
{
    if (!g_st) return;
    KillTimer(g_st, ST_T_END);
    KillTimer(g_st, ST_T_SAFE);
    KillTimer(g_st, ST_T_FADE);
    KillTimer(g_st, ST_T_STEP);
    g_st_boot = g_st_welcome = g_st_preview = FALSE;
    if (IsWindowVisible(g_st)) SetCursor(LoadCursorW(NULL,IDC_ARROW));
    ShowWindow(g_st, SW_HIDE);
    img_free(&g_st_bg);
    img_free(&g_boot_image);
    g_st_bg_tried = FALSE;
    canvas_free(&g_st_cv);
}

static LRESULT CALLBACK st_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_TIMER:
        if (!IsWindowVisible(h)) return 0;
        if (wp == ST_T_STEP && g_st_boot) { boot_paint(FALSE); return 0; }
        if (wp == ST_T_END) {
            KillTimer(h, ST_T_END);
            KillTimer(h, ST_T_STEP);
            if (g_st_boot && g_st_welcome) {
                status_display(L"Waiting for DIMS...", FALSE, TRUE, g_st_preview);
                status_end_after(1300);
                return 0;
            }
            g_st_boot = FALSE;
            if (g_st_phase == 0) { g_st_phase = 1; status_paint(); SetTimer(h, ST_T_END, 260, NULL); }
            else { g_st_phase = 2; g_st_alpha = 255; SetTimer(h, ST_T_FADE, 15, NULL); }
        } else if (wp == ST_T_FADE) {
            g_st_alpha -= 51;
            if (g_st_alpha <= 0) status_hide();
            else layered_update(g_st, &g_st_cv, 0, 0, (BYTE)g_st_alpha);
        } else if (wp == ST_T_SAFE) status_hide();
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        if (g_st_preview || g_st_boot || g_st_welcome || g_st_phase != 0) status_hide();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
