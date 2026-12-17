/*
 * session.c - Log Off and the power options: the 4074 "Log Off Windows" box on a black screen (Switch User / Log Off /
 * Cancel, .lo-* in shell.css), Stand by, Hibernate, Shut down and Restart.
 * Part of LonghornShell.exe; included by main.c.
 */

static Canvas g_lo_cv;
static Img g_lo_dlg, g_lo_key, g_lo_switch;
static int g_lo_hot = -1, g_lo_press = -1, g_lo_alpha;

#define LO_SWITCH 0
#define LO_LOGOFF 1
#define LO_CANCEL 2

static RECT lo_dlg_rect(void)
{
    RECT r;
    r.left = g_scr_w / 2 - S(156);
    r.top = g_scr_h / 2 - S(120);
    if (r.top < S(10)) r.top = S(10);
    r.right = r.left + S(315);
    r.bottom = r.top + S(201);
    return r;
}

static RECT lo_part(int part)
{
    RECT d = lo_dlg_rect(), r;
    if (part == LO_CANCEL) { r.left = d.left + S(245); r.top = d.top + S(169); r.right = r.left + S(59); r.bottom = r.top + S(19); }
    else { r.left = d.left + S(part == LO_SWITCH ? 56 : 171); r.top = d.top + S(80); r.right = r.left + S(90); r.bottom = r.top + S(56); }
    return r;
}

static void lo_paint(void)
{
    if (!g_lo) return;
    if (!canvas_make(&g_lo_cv, g_scr_w, g_scr_h)) return;
    Canvas *c = &g_lo_cv;
    set_rect(c, 0, 0, c->w, c->h, 0xCC000000);
    RECT d = lo_dlg_rect();
    draw_img_at(c, &g_lo_dlg, d.left, d.top, S(315), S(201), 255);
    text_at(c, font_px(ui_zh ? g_ui_font : L"Segoe UI", S(19.5), FW_NORMAL, FALSE),
            ui_zh ? L"\u6ce8\u9500 Windows" : L"Log Off Windows", d.left + S(13), d.top + S(9), S(280), S(26),
            DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF);
    HFONT tb = font_px(ui_zh ? g_ui_font : L"Tahoma", S(11), FW_BOLD, FALSE);
    for (int p = 0; p < 2; p++) {
        RECT r = lo_part(p);
        if (g_lo_hot == p) {
            fill_rrect(c, r.left - S(4), r.top - S(4), r.right - r.left + S(8), r.bottom - r.top + S(2), SF(5), 0x18346090);
            stroke_rrect(c, r.left - S(4), r.top - S(4), r.right - r.left + S(8), r.bottom - r.top + S(2), SF(5), 0x555A82B0);
        }
        Img *im = p == LO_SWITCH ? &g_lo_switch : &g_lo_key;
        int ix = r.left + (r.right - r.left - S(34)) / 2;
        draw_img_at(c, im, ix, r.top, S(34), S(34), 255);
        if (g_lo_hot == p) draw_img_tint(c, im, ix, r.top, S(34), S(34), g_lo_press == p ? 0x4D000000 : 0x2E000000);
        text_at(c, tb, p == LO_SWITCH ? (ui_zh ? L"\u5207\u6362\u7528\u6237" : L"Switch User") : (ui_zh ? L"\u6ce8\u9500" : L"Log Off"),
                r.left - S(10), r.top + S(39), r.right - r.left + S(20), S(15),
                DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF000000);
    }
    RECT r = lo_part(LO_CANCEL);
    int w = r.right - r.left, h = r.bottom - r.top;
    BOOL hot = g_lo_hot == LO_CANCEL, down = hot && g_lo_press == LO_CANCEL;
    static const Stop n[] = { { 0, 0xFFFFFFFF }, { 450, 0xFFFBFBFD }, { 500, 0xFFE9E8EE }, { 1000, 0xFFDCDCE0 } };
    static const Stop hv[] = { { 0, 0xFFFFFFFF }, { 450, 0xFFF4F8FD }, { 500, 0xFFE2E9F4 }, { 1000, 0xFFD5DEEC } };
    static const Stop dn[] = { { 0, 0xFFD9D9DE }, { 1000, 0xFFECECF0 } };
    fill_rrect(c, r.left, r.top, w, h, SF(3), hot ? 0xFF7D8AA8 : 0xFF9FA2A8);
    fill_rrect_vgrad(c, r.left + 1, r.top + 1, w - 2, h - 2, SF(2), down ? dn : (hot ? hv : n), down ? 2 : 4);
    stroke_rrect(c, r.left + 1, r.top + 1, w - 2, h - 2, SF(2), 0xB3FFFFFF);
    text_at(c, font_px(ui_zh ? g_ui_font : L"Tahoma", S(11), FW_NORMAL, FALSE),
            ui_zh ? L"\u53d6\u6d88" : L"Cancel", r.left, r.top, w - S(3), h - S(1), DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF25205F);
    layered_update(g_lo, c, 0, 0, (BYTE)(g_lo_alpha > 255 ? 255 : g_lo_alpha));
}

static void lo_close(void)
{
    if (g_lo) { KillTimer(g_lo, T_ANIM); ShowWindow(g_lo, SW_HIDE); }
    canvas_free(&g_lo_cv);
}

static void session_power(int what);

static void session_logoff_prompt(void)
{
    if (!g_lo) return;
    if (!g_lo_dlg.px) { img_load(L"logoff-dlg", &g_lo_dlg); img_load(L"logoff-key", &g_lo_key); img_load(L"logoff-switch", &g_lo_switch); }
    g_lo_hot = LO_LOGOFF;
    g_lo_press = -1;
    g_lo_alpha = 0;
    lo_paint();
    SetWindowPos(g_lo, HWND_TOPMOST, 0, 0, g_scr_w, g_scr_h, SWP_SHOWWINDOW);
    force_foreground(g_lo);
    SetFocus(g_lo);
    SetTimer(g_lo, T_ANIM, 15, NULL);
}

static int lo_hit(int x, int y)
{
    for (int p = 0; p < 3; p++) { RECT r = lo_part(p); if (pt_in(&r, x, y)) return p; }
    return -1;
}

static void lo_exec_btn(int hit)
{
    lo_close();
    if (hit == LO_SWITCH) session_power(PW_LOCK);
    else if (hit == LO_LOGOFF) session_power(PW_LOGOFF);
}

static LRESULT CALLBACK lo_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER:
        if (wp == T_ANIM) {
            g_lo_alpha += 40;
            if (g_lo_alpha >= 255) { g_lo_alpha = 255; KillTimer(h, T_ANIM); }
            lo_paint();
        }
        return 0;
    case WM_MOUSEMOVE: {
        int hit = lo_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != g_lo_hot) { g_lo_hot = hit; lo_paint(); }
        return 0;
    }
    case WM_LBUTTONDOWN:
        g_lo_press = lo_hit((short)LOWORD(lp), (short)HIWORD(lp));
        SetCapture(h);
        lo_paint();
        return 0;
    case WM_LBUTTONUP: {
        int was = g_lo_press;
        g_lo_press = -1;
        if (GetCapture() == h) ReleaseCapture();
        int hit = lo_hit((short)LOWORD(lp), (short)HIWORD(lp));
        lo_paint();
        if (hit != was || hit < 0) return 0;
        lo_exec_btn(hit);
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (g_lo_press >= 0) { g_lo_press = -1; lo_paint(); }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { lo_close(); return 0; }
        if (wp == VK_LEFT) { g_lo_hot = (g_lo_hot <= 0) ? 2 : g_lo_hot - 1; lo_paint(); return 0; }
        if (wp == VK_RIGHT || wp == VK_TAB) {
            BOOL rev = (wp == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000));
            g_lo_hot = rev ? ((g_lo_hot <= 0) ? 2 : g_lo_hot - 1) : ((g_lo_hot < 0 || g_lo_hot >= 2) ? 0 : g_lo_hot + 1);
            lo_paint(); return 0;
        }
        if (wp == VK_RETURN || wp == VK_SPACE) { lo_exec_btn(g_lo_hot >= 0 ? g_lo_hot : LO_LOGOFF); return 0; }
        if (wp == 'S') { lo_exec_btn(LO_SWITCH); return 0; }
        if (wp == 'L') { lo_exec_btn(LO_LOGOFF); return 0; }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && IsWindowVisible(h)) lo_close();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static BOOL g_st_ending;
static BOOL status_load_boot(Img *image) { return img_load(L"boot4074", image); }
static void status_load_background(Img *background, Img *flag)
{
    img_free(background);
    img_load(L"aurora", background);
    if (!flag->px) img_load(L"lhflag",flag);
}

#include "status.h"

static void status_show(const wchar_t *text)
{
    status_display(text, FALSE, FALSE, FALSE);
}

/* The session manager does not distinguish reboot from shutdown here.
   Never wait, veto shutdown or hide an application's save prompt for long. */
static void session_ending(LPARAM flags)
{
    if (g_demo || g_st_ending || (flags & (ENDSESSION_CLOSEAPP | ENDSESSION_CRITICAL))) return;
    if (g_st && IsWindowVisible(g_st)) return;
    if (!reg_dword(L"PowerScreen", reg_dword(L"LogonScreen", 1))) return;
    status_display((flags & ENDSESSION_LOGOFF) ? power_lines[2] : L"Windows is ending your session...", FALSE, FALSE, TRUE);
    if (g_st) SetTimer(g_st, ST_T_SAFE, 1200, NULL);
}

static void status_startup(void)
{
    BOOL welcome = reg_dword(L"LogonScreen", 1);
    status_intro(reg_dword(L"BootScreen", welcome), welcome, FALSE);
}

/* keeps the shell responsive (and the screen painted) for ms */
static void status_wait(DWORD ms)
{
    DWORD t0 = GetTickCount();
    for (;;) {
        DWORD gone = GetTickCount() - t0;
        if (gone >= ms) break;
        MsgWaitForMultipleObjects(0, NULL, FALSE, ms - gone, QS_ALLINPUT);
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); return; }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
}

static void session_power(int what)
{
    static const wchar_t *const NAMES[] = { L"", L"stand by", L"hibernate", L"sleep without wake timers", L"shut down", L"restart", L"log off", L"switch user" };
    LOG(L"power: %s", what > 0 && what <= 7 ? NAMES[what] : L"?");
    if (g_demo) return;
    typedef BOOLEAN (WINAPI *SetSuspendState_t)(BOOLEAN, BOOLEAN, BOOLEAN);
    HMODULE pp;
    SetSuspendState_t sss;
    switch (what) {
    case PW_STANDBY: case PW_HIBERNATE: case PW_NOWAKE:
        pp = LoadLibraryW(L"powrprof.dll");
        sss = pp ? (SetSuspendState_t)(void *)GetProcAddress(pp, "SetSuspendState") : NULL;
        if (sss) sss(what == PW_HIBERNATE, FALSE, what == PW_NOWAKE);
        break;
    case PW_SHUTDOWN: case PW_RESTART:
    case PW_LOGOFF: {
        if (g_st_ending) return;
        g_st_ending = TRUE;
        menu_close_all();
        sm_close();
        status_hide();
        BOOL logoff = what == PW_LOGOFF;
        BOOL visible = reg_dword(L"PowerScreen", reg_dword(L"LogonScreen", 1));
        if (visible) status_show(power_lines[logoff ? 2 : what == PW_RESTART ? 0 : 1]);
        play_sound(logoff ? L"logoff" : L"shutdown", !visible);
        if (visible) {
            status_wait(logoff ? 1900 : 2200);
            if (g_st) SetTimer(g_st, ST_T_SAFE, 1800, NULL);
        }
        if (!logoff) enable_privilege(SE_SHUTDOWN_NAME);
        UINT action = logoff ? EWX_LOGOFF : what == PW_RESTART ? EWX_REBOOT :
                      (EWX_SHUTDOWN | EWX_POWEROFF | EWX_HYBRID_SHUTDOWN);
        if (!ExitWindowsEx(action, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED)) {
            LOG(L"ExitWindowsEx failed: %lu", GetLastError());
            status_hide();
        }
        g_st_ending = FALSE;
        break;
    }
    case PW_LOCK: {
        /* Switch User: back to the sign-in screen, the session keeps running (tsdiscon) */
        typedef BOOL (WINAPI *Disc_t)(HANDLE, DWORD, BOOL);
        HMODULE wts = LoadLibraryW(L"wtsapi32.dll");
        Disc_t disc = wts ? (Disc_t)(void *)GetProcAddress(wts, "WTSDisconnectSession") : NULL;
        if (!disc || !disc(NULL /* WTS_CURRENT_SERVER_HANDLE */, (DWORD)-1 /* WTS_CURRENT_SESSION */, FALSE)) LockWorkStation();
        break;
    }
    }
}
