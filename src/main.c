/*
 * LonghornShell.exe - the desktop of Windows "Longhorn" build 4074 (Jade) on Windows 11.
 *
 * It runs next to Explorer, not instead of it: Explorer keeps the desktop icons, File Explorer, notifications and
 * every system service, while this program draws the 4074 taskbar, Start menu, Sidebar and watermark and hides the
 * Windows 11 taskbar for as long as it runs. Nothing in Windows is patched, so Windows Update keeps working, and
 * "Exit Longhorn Shell" gives the Windows 11 taskbar back.
 *
 *   LonghornShell.exe            open the control panel
 *   LonghornShell.exe /start     start the shell explicitly
 *   LonghornShell.exe /exit      close the running shell and give the Windows taskbar back
 *   LonghornShell.exe /restore   give the Windows taskbar back
 *   LonghornShell.exe /demo /shots=DIR [/size=WxH] [/scale=S]   render every part into BMP files (testing)
 *
 * One translation unit: main.c includes the other sources.
 */
#define COBJMACROS
#define CINTERFACE
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#define NTDDI_VERSION 0x0A000006
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <propkey.h>
#include <propvarutil.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <commctrl.h>
#include <powerbase.h>
#include <imm.h>
#include <winnetwk.h>
#include <winhttp.h>
#include <limits.h>
#include <wincodec.h>
#include <exdisp.h>
#include <stdarg.h>
#include <wctype.h>
#include "language.h"
#include "gfx.h"
static double g_force_scale;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef EWX_HYBRID_SHUTDOWN
#define EWX_HYBRID_SHUTDOWN 0x00400000
#endif
#ifndef EVENT_OBJECT_CLOAKED
#define EVENT_OBJECT_CLOAKED 0x8017
#define EVENT_OBJECT_UNCLOAKED 0x8018
#endif

#include "core.c"
#include "menu.c"
#include "frame.c"
#include "ui.c"
#include "resources.h"
#include "cursors.h"
#include "exdata.c"
#include "explorer.c"
#include "settings.c"
#include "properties.c"
static void run4074_open(void);
static void session_shutdown_prompt(BOOL preview_only);

#include "startmenu.c"
#include "tray.c"
static void status_hide(void);
static void session_ending(LPARAM flags);
static void thumb_show(HWND target, const wchar_t *title, const Img *icon, int anchor_x, int anchor_y);
static void thumb_close(void);
static void thumb_destroy(void);
static void switcher_step(int dir);
static void switcher_close(BOOL activate);
static void switcher_destroy(void);
static void aurora_start(BOOL preview);
static void aurora_stop(void);
static void aurora_resize(void);
static void aurora_destroy(void);
static void chrome_sync(void);
static void chrome_hide(void);
static void chrome_destroy(void);
static void sidebar_destroy(void);
static void multimon_sync_taskbars(void);
static void multimon_repaint_all(void);
static void multimon_destroy(void);
static BOOL multimon_pt_on_any_taskbar(int x, int y);
static void multimon_clamp_sidebar(HMONITOR hm, RECT *wa);
static BOOL g_sb_on_primary = TRUE;
static void rss_start_fetch(void);
#include "taskbar.c"
#include "tbpreview.h"
#include "switcher.h"
#include "multimon.h"
#include "sidebar.c"
#include "winchrome.h"
#include "desktop.c"
#include "aurora_live.h"
#include "session.c"
#include "run_power.h"

#include "toast.c"
#include "pack_builder.h"
#include "control.c"

static BOOL g_sb_registered, g_tb_registered;
static int g_force_w, g_force_h;

/* ---------------------------------------------------------------------------------------------------- layout */
static void layout_metrics(void)
{
    if (g_force_w) { g_scr_w = g_force_w; g_scr_h = g_force_h; }
    else { g_scr_w = GetSystemMetrics(SM_CXSCREEN); g_scr_h = GetSystemMetrics(SM_CYSCREEN); }
    double s = g_force_scale;
    if (s <= 0) s = lh_dpi_system() / 96.0;
    if (s != g_s || !g_img_flag.px) {
        /* fonts and images are made for one scale */
        for (int i = 0; i < g_nfonts; i++) DeleteObject(g_fonts[i].f);
        g_nfonts = 0;
        g_s = s;
        img_free(&g_img_flag);
        img_load(L"startflag", &g_img_flag);
        make_flag_glow();
    }
    TB_H = S(30);
    SB_W = S(150);
}

static void apply_layout(void)
{
    layout_metrics();
    BOOL own = (cfg.hide_win_taskbar && !g_peek) || g_demo;
    if (!own && g_tb_registered) { appbar_remove(g_tb); g_tb_registered = FALSE; }
    BOOL sb_left = FALSE, sb_primary = TRUE;
    if (g_sidebar_on) {
        if (!g_sb_registered && !g_demo) { appbar_new(g_sb); g_sb_registered = TRUE; }
        RECT want = { g_scr_w - SB_W, 0, g_scr_w, g_scr_h };
        if (!g_demo) {
            if (multimon_sidebar_rect(SB_W, &sb_left, &want, &sb_primary)) {
                RECT placed = appbar_place(g_sb, sb_left ? ABE_LEFT : ABE_RIGHT, want);
                if (!own && placed.bottom > placed.top) want = placed;
            } else {
                RECT placed = appbar_place(g_sb, ABE_RIGHT, want);
                if (!own && placed.bottom > placed.top) want = placed;
            }
        }
        g_sbv.x = want.left;
        g_sbv.y = want.top;
        g_sbv.w = want.right - want.left;
        g_sbv.hgt = want.bottom - want.top;
        SetWindowPos(g_sb, cfg.sidebar_top ? HWND_TOPMOST : HWND_NOTOPMOST, g_sbv.x, g_sbv.y, g_sbv.w, g_sbv.hgt, SWP_NOACTIVATE | (g_fullscreen ? 0 : SWP_SHOWWINDOW));
        if (!cfg.sidebar_top) SetWindowPos(g_sb, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        view_relayout();
        SetTimer(g_sb, T_CLOCK, 250, NULL);
        SetTimer(g_sb, T_SLIDE, 10000, NULL);
        SetTimer(g_sb, T_FEEDS + 200, 15000, NULL);
    } else {
        if (g_sb_registered) { appbar_remove(g_sb); g_sb_registered = FALSE; }
        ShowWindow(g_sb, SW_HIDE);
        KillTimer(g_sb, T_CLOCK);
        KillTimer(g_sb, T_SLIDE);
        KillTimer(g_sb, T_FEEDS + 200);
    }
    g_sb_on_primary = sb_primary;
    int tb_left = (g_sidebar_on && sb_primary && sb_left) ? SB_W : 0;
    g_tb_w = (g_sidebar_on && sb_primary) ? g_scr_w - SB_W : g_scr_w;
    if (!own) {
        RECT work;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        g_tb_y = work.bottom;
        ShowWindow(g_tb, SW_HIDE);
        multimon_destroy();
        watermark_update();
        return;
    }
    if (!g_tb_registered && !g_demo) { appbar_new(g_tb); g_tb_registered = TRUE; }
    RECT want = { tb_left, g_scr_h - TB_H, tb_left + g_tb_w, g_scr_h };
    if (!g_demo) appbar_place(g_tb, ABE_BOTTOM, want);
    g_tb_x = tb_left;
    g_tb_y = g_scr_h - TB_H;
    SetWindowPos(g_tb, HWND_TOPMOST, g_tb_x, g_tb_y, g_tb_w, TB_H, SWP_NOACTIVATE | (g_fullscreen ? 0 : SWP_SHOWWINDOW));
    taskbar_layout();
    taskbar_paint();
    if (!g_demo) {
        multimon_sync_taskbars();
        aurora_resize();
    }
    watermark_update();
    LOG(L"layout: screen %dx%d scale %.2f, taskbar %d, sidebar %s", g_scr_w, g_scr_h, g_s, TB_H, g_sidebar_on ? L"open" : L"closed");
}

/* ---------------------------------------------------------------------------------------------------- events */
static void CALLBACK win_event(HWINEVENTHOOK hk, DWORD ev, HWND h, LONG obj, LONG child, DWORD tid, DWORD ms)
{
    (void)hk; (void)tid; (void)ms;
    if (obj != OBJID_WINDOW || child != CHILDID_SELF || !h) return;
    if (GetAncestor(h, GA_ROOT) != h) return;
    switch (ev) {
    case EVENT_OBJECT_SHOW:
        frame_tint(h);
        chrome_sync();
        SetTimer(g_tb, T_MAXMODE, 150, NULL);
        break;
    case EVENT_SYSTEM_FOREGROUND:
        winstart_check(h);
        if (g_last_active && g_last_active != h) frame_tint(g_last_active);
        g_last_active = h;
        frame_tint(h);
        chrome_sync();
        SetTimer(g_tb, T_MAXMODE, 100, NULL);
        if (g_win_taskbar_hidden && !g_peek && h == win_taskbar()) { /* the Windows taskbar took the focus */ }
        break;
    case EVENT_OBJECT_LOCATIONCHANGE:
        frame_tint(h);
        if (h == g_chrome_target || h == GetForegroundWindow()) chrome_sync();
        SetTimer(g_tb, T_MAXMODE, 200, NULL);
        break;
    case EVENT_SYSTEM_MINIMIZESTART: case EVENT_SYSTEM_MINIMIZEEND:
        chrome_sync();
        SetTimer(g_tb, T_MAXMODE, 100, NULL);
        taskbar_paint();
        break;
    case EVENT_OBJECT_NAMECHANGE: {
        int i = task_find(h);
        if (i >= 0) { GetWindowTextW(h, g_tasks[i].title, 256); taskbar_paint(); multimon_repaint_all(); }
        break;
    }
    case EVENT_OBJECT_CLOAKED: case EVENT_OBJECT_UNCLOAKED:
        SetTimer(g_tb, T_TASKS, 300, NULL);
        break;
    }
}

static void hooks_install(void)
{
    if (g_demo) return;
    DWORD fl = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    g_hook_fg = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, win_event, 0, 0, fl);
    g_hook_show = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, NULL, win_event, 0, 0, fl);
    g_hook_objshow = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, NULL, win_event, 0, 0, fl);
    g_hook_loc = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_NAMECHANGE, NULL, win_event, 0, 0, fl);
    g_hook_name = SetWinEventHook(EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED, NULL, win_event, 0, 0, fl);
    g_self_elevated = self_is_elevated();
    g_keyboard = CreateThread(NULL, 0, keyboard_loop, NULL, 0, &g_keyboard_tid);
    if (!g_keyboard) LOG(L"keyboard thread failed: %lu", GetLastError());
}

/* ---------------------------------------------------------------------------------------------------- exit */
static void shell_exit(BOOL restore_windows_taskbar)
{
    if (g_exiting) return;
    g_exiting = TRUE;
    LOG(L"exit");
    menu_close_all();
    sm_close();
    thumb_destroy();
    switcher_destroy();
    chrome_destroy();
    aurora_destroy();
    run4074_close();
    if (g_run_wnd) { DestroyWindow(g_run_wnd); g_run_wnd = NULL; }
    pw_close();
    if (g_pw_wnd) { DestroyWindow(g_pw_wnd); g_pw_wnd = NULL; }
    note_hide(TRUE);
    sidebar_destroy();
    multimon_destroy();
    if (g_hook_fg) { UnhookWinEvent(g_hook_fg); g_hook_fg = NULL; }
    if (g_hook_show) { UnhookWinEvent(g_hook_show); g_hook_show = NULL; }
    if (g_hook_objshow) { UnhookWinEvent(g_hook_objshow); g_hook_objshow = NULL; }
    if (g_hook_loc) { UnhookWinEvent(g_hook_loc); g_hook_loc = NULL; }
    if (g_hook_name) { UnhookWinEvent(g_hook_name); g_hook_name = NULL; }
    keyboard_stop();
    deskmenu_stop();
    if (!g_demo) {
        tray_sync_windows(FALSE);
        DeregisterShellHookWindow(g_tb);
        if (g_sb_registered) appbar_remove(g_sb);
        if (g_tb_registered) appbar_remove(g_tb);
        frames_untint_all();
        if (restore_windows_taskbar) {
            win_taskbar_hide(FALSE);
            cursors_restore();
        }
    }
    if (g_wm && IsWindow(g_wm)) DestroyWindow(g_wm);
    PostQuitMessage(0);
}

/* ---------------------------------------------------------------------------------------------------- windows */
static HWND make_popup(const wchar_t *cls, DWORD ex)
{
    return CreateWindowExW(ex, cls, L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, g_inst, NULL);
}

static BOOL register_classes(void)
{
    struct { const wchar_t *name; WNDPROC proc; UINT style; } cl[] = {
        { L"LonghornPortableTaskbar", tb_proc, 0 }, { L"LonghornStart", sm_proc, 0 }, { L"LonghornSidebar", sb_proc, CS_DBLCLKS },
        { L"LonghornTilePop", pop_proc, CS_DBLCLKS }, { L"LonghornFlyout", fly_proc, CS_DBLCLKS }, { L"LonghornMenu", menu_proc, 0 },
        { L"LonghornTip", DefWindowProcW, 0 }, { L"LonghornVolume", vol_proc, 0 }, { L"LonghornSearch", search_proc, 0 },
        { L"LonghornWatermark", wm_proc, 0 }, { L"LonghornLogoff", lo_proc, 0 },
        { L"LonghornToast", toast_proc, 0 }, { L"LonghornStatus", st_proc, 0 },
        { L"LonghornWinChrome", chrome_proc, 0 }, { L"LonghornThumb", thumb_proc, 0 },
        { L"LonghornSwitcher", switcher_proc, 0 }, { L"LonghornRunDlg", run4074_proc, 0 },
        { L"LonghornPowerDlg", pw_proc, 0 }, { L"LonghornSecTaskbar", sec_tb_proc, 0 },
    };
    HCURSOR arrow = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    for (size_t i = 0; i < sizeof(cl) / sizeof(cl[0]); i++) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.style = cl[i].style;
        wc.lpfnWndProc = cl[i].proc;
        wc.hInstance = g_inst;
        wc.hCursor = arrow;
        wc.lpszClassName = cl[i].name;
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
        wc.hIconSm = wc.hIcon;
        if (!RegisterClassExW(&wc)) return FALSE;
    }
    return TRUE;
}

static void create_windows(void)
{
    DWORD bar = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE;
    g_tb = make_popup(L"LonghornPortableTaskbar", bar);
    g_sb = make_popup(L"LonghornSidebar", bar);
    g_sm = make_popup(L"LonghornStart", WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED);
    g_tip = make_popup(L"LonghornTip", bar | WS_EX_TRANSPARENT);
    g_fly = make_popup(L"LonghornFlyout", bar);
    g_popv.h = make_popup(L"LonghornTilePop", bar);
    g_vol = make_popup(L"LonghornVolume", WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED);
    g_toast = make_popup(L"LonghornToast", bar);
    g_lo = make_popup(L"LonghornLogoff", WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED);
    g_chrome_wnd = make_popup(L"LonghornWinChrome", WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE);
    g_thumb_wnd = make_popup(L"LonghornThumb", WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE);
    g_sw_wnd = make_popup(L"LonghornSwitcher", WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
    g_pw_wnd = make_popup(L"LonghornPowerDlg", WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED);
    g_run_wnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"LonghornRunDlg", L"Run",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, 0, 0, S(410), S(215), NULL, NULL, g_inst, NULL);
    g_search = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"LonghornSearch", L"", WS_POPUP | WS_CLIPCHILDREN, 0, 0, 1, 1, NULL, NULL, g_inst, NULL);
    if (g_search) {
        g_search_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, g_search, NULL, g_inst, NULL);
        if (g_search_edit) g_edit_old = (WNDPROC)SetWindowLongPtrW(g_search_edit, GWLP_WNDPROC, (LONG_PTR)edit_proc);
    }
    g_sbv.h = g_sb;
    g_sbv.hot = g_sbv.hot_tile = g_popv.hot = g_popv.hot_tile = -1;
    img_load(L"m-folder", &g_ico_folder);
    img_load(L"m-app", &g_ico_app);
}

/* ---------------------------------------------------------------------------------------------------- /shots */
static FILE *g_shot_layout;
static int g_shot_n;

static void shot_layer(const wchar_t *scene, const wchar_t *name, Canvas *c, int x, int y)
{
    if (!c || !c->px) return;
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s\\%s-%s.bmp", g_shotdir, scene, name);
    GdiFlush();
    save_canvas_bmp(c, path);
    if (g_shot_layout) fwprintf(g_shot_layout, L"%s %s-%s.bmp %d %d\n", scene, scene, name, x, y);
}

static void shot_desktop(const wchar_t *scene, BOOL sidebar)
{
    if (cfg.watermark) shot_layer(scene, L"0wm", &g_wm_cv, g_wm_x, g_wm_y);
    if (sidebar && g_sidebar_on) shot_layer(scene, L"1sb", &g_sbv.cv, g_sbv.x, g_sbv.y);
    shot_layer(scene, L"2tb", &g_tb_cv, g_tb_x, g_tb_y);
}

static void shot_menus(const wchar_t *scene)
{
    for (int i = 0; i < g_nmw; i++) {
        wchar_t n[16];
        _snwprintf(n, 16, L"5menu%d", i);
        shot_layer(scene, n, &g_mw[i].cv, g_mw[i].x, g_mw[i].y);
    }
}

static void fake_tasks(void)
{
    static const wchar_t *const T[][2] = { { L"Inbox - Outlook", L"sm-mail" }, { L"Documents", L"m-folder" }, { L"Untitled - Notepad", L"m-notepad" } };
    g_ntasks = 0;
    for (int i = 0; i < 3; i++) {
        Task *t = &g_tasks[g_ntasks++];
        memset(t, 0, sizeof(*t));
        t->h = (HWND)(INT_PTR)(0x1000 + i);
        str_copy(t->title, T[i][0], 256);
        img_load(T[i][1], &t->icon);
        t->icon_done = TRUE;
    }
    g_active = g_tasks[1].h;
}

#include "preview.h"

static void run_shots(void)
{
    wchar_t lp[MAX_PATH];
    _snwprintf(lp, MAX_PATH, L"%s\\layout.txt", g_shotdir);
    g_shot_layout = _wfopen(lp, L"w");
    fake_tasks();
    SYSTEMTIME st;
    GetLocalTime(&st);
    apply_layout();
    /* 1: the desktop with the Sidebar */
    shot_desktop(L"01-desktop", TRUE);
    /* 2: hover on a task and the Start pill */
    g_tb_hot = HIT_TASK + 2;
    taskbar_paint();
    shot_desktop(L"02-hover", TRUE);
    g_tb_hot = -1;
    /* 3: the Start menu, the pointer on Documents */
    g_t0 = 0;
    sm_open();
    for (int i = 0; i < g_nsmi; i++) if (g_smi[i].action == A_DOCS) g_sm_hot = i;
    g_sm_anim = 256;
    sm_paint();
    shot_desktop(L"03-start", TRUE);
    shot_layer(L"03-start", L"3sm", &g_sm_cv, g_sm_x, g_sm_y);
    /* 4: All Programs */
    for (int i = 0; i < g_nsmi; i++) if (g_smi[i].action == A_ALLPROG) { g_sm_hot = i; sm_open_allprog(i); }
    if (g_nmw) {
        g_mw[0].hot = 0;
        menu_paint(0);
        for (int i = 0; i < g_mw[0].def->n; i++) if (g_mw[0].def->items[i].sub) { g_mw[0].hot = i; menu_open_sub(0, i); break; }
    }
    sm_paint();
    shot_desktop(L"04-allprograms", TRUE);
    shot_layer(L"04-allprograms", L"3sm", &g_sm_cv, g_sm_x, g_sm_y);
    shot_menus(L"04-allprograms");
    menu_close_all();
    /* 5: the turn-off menu */
    for (int i = 0; i < g_nsmi; i++) if (g_smi[i].action == A_TURNOFF) { g_sm_hot = i; sm_open_turnoff(i); }
    if (g_nmw) { g_mw[0].hot = 6; menu_paint(0); }
    sm_paint();
    shot_desktop(L"05-turnoff", TRUE);
    shot_layer(L"05-turnoff", L"3sm", &g_sm_cv, g_sm_x, g_sm_y);
    shot_menus(L"05-turnoff");
    menu_close_all();
    /* 5b-5d: All Programs from A to Z, the letters, a search */
    g_sm_hot = -1;
    sm_set_mode(SMM_ALL);
    g_list_hot = 4;
    sm_paint();
    shot_desktop(L"05b-az", TRUE);
    shot_layer(L"05b-az", L"3sm", &g_sm_cv, g_sm_x, g_sm_y);
    g_letters = TRUE;
    g_letter_hot = 4;
    sm_paint();
    shot_desktop(L"05c-letters", TRUE);
    shot_layer(L"05c-letters", L"3sm", &g_sm_cv, g_sm_x, g_sm_y);
    g_letters = FALSE;
    tf_set(&g_sm_q, L"no");
    sm_search_changed();
    sm_paint();
    shot_desktop(L"05d-search", TRUE);
    shot_layer(L"05d-search", L"3sm", &g_sm_cv, g_sm_x, g_sm_y);
    sm_set_mode(SMM_NORMAL);
    sm_close();
    /* 5e: the 4074 status screen (logon and shut-down) */
    status_show(power_lines[1]);
    shot_layer(L"05e-status", L"9st", &g_st_cv, 0, 0);
    status_hide();
    /* 6: a maximized window: the black taskbar */
    g_maxmode = TRUE;
    taskbar_paint();
    sidebar_paint();
    shot_desktop(L"06-maxmode", TRUE);
    g_maxmode = FALSE;
    /* 7: the clock flyout */
    taskbar_paint();
    sidebar_paint();
    fly_open();
    shot_desktop(L"07-flyout", TRUE);
    shot_layer(L"07-flyout", L"4fly", &g_fly_cv, g_fly_x, g_fly_y);
    fly_close();
    /* 8: the taskbar's menu with the Longhorn submenu */
    taskbar_menu(S(600), g_tb_y + S(10));
    if (g_nmw) {
        for (int i = 0; i < g_mw[0].def->n; i++) if (g_mw[0].def->items[i].sub) { g_mw[0].hot = i; menu_open_sub(0, i); }
        if (g_nmw > 1) { g_mw[1].hot = 0; menu_paint(1); }
    }
    shot_desktop(L"08-tbmenu", TRUE);
    shot_menus(L"08-tbmenu");
    menu_close_all();
    /* 9: the Sidebar's menu */
    {
        RECT r = view_box(&g_sbv, SBH_MENU);
        sb_menu(g_sbv.x + r.right - S(150), g_sbv.y + r.bottom, -1);
        g_sbv.hot = SBH_MENU;
        sidebar_paint();
        shot_desktop(L"09-sbmenu", TRUE);
        shot_menus(L"09-sbmenu");
        menu_close_all();
        g_sbv.hot = -1;
    }
    /* 10: the Sidebar closed, the tile strip and the clock tile above it */
    sidebar_set_open(FALSE);
    taskbar_paint();
    tiles_pop(2);
    shot_desktop(L"10-closed", FALSE);
    shot_layer(L"10-closed", L"4pop", &g_popv.cv, g_popv.x, g_popv.y);
    pop_close();
    sidebar_set_open(TRUE);
    /* 11: the volume pop-up */
    {
        RECT r = view_box(&g_sbv, SBH_TRAY + 3);
        g_vol_level = .62f;
        volume_popup(g_sbv.x + r.left - S(VOL_W) / 2 - S(10), g_sbv.y + r.top + S(VOL_H) / 2);
        shot_desktop(L"11-volume", TRUE);
        shot_layer(L"11-volume", L"4vol", &g_vol_cv, g_vol_x, g_vol_y);
        ShowWindow(g_vol, SW_HIDE);
    }
    /* 12: a tooltip and the balloon */
    tip_show(L"Untitled - Notepad", g_tasks[2].x + g_tasks[2].w / 2, g_tb_y, TRUE);
    toast_show(L"Welcome to Longhorn", L"This is the build 4074 desktop on Windows 10/11. Right-click the taskbar to open Longhorn Control.", L"t-winbar", 0);
    shot_desktop(L"12-balloon", TRUE);
    shot_layer(L"12-balloon", L"6tip", &g_tip_cv, g_tip_x, g_tip_y);
    shot_layer(L"12-balloon", L"7toast", &g_toast_cv, g_toast_x, g_toast_y);
    tip_hide();
    toast_hide();
    /* 13: Log Off Windows */
    session_logoff_prompt();
    g_lo_alpha = 255;
    g_lo_hot = LO_LOGOFF;
    lo_paint();
    shot_layer(L"13-logoff", L"9lo", &g_lo_cv, 0, 0);
    lo_close();
    if (g_shot_layout) fclose(g_shot_layout);
    (void)st;
}

/* ---------------------------------------------------------------------------------------------------- the Explorer process */
/* "LonghornShell.exe /explorer [what]", "/cpl [category]", "/settings [page]", "/about": the Longhorn Explorer, Control
   Panel, Settings and About windows live in one process of their own (one per user session), so that a folder can
   never take the taskbar down. A second start hands its command to the running one (WM_COPYDATA) and quits. */
#define EXCMD_MAGIC 0x4C483034

static void explorer_command(const wchar_t *mode, const wchar_t *arg)
{
    LOG(L"explorer command: %s %s", mode, arg ? arg : L"");
    if (!_wcsicmp(mode, L"/cpl")) {
        if (!reg_dword(L"LonghornControlPanel", 1)) { launch(L"control.exe", NULL); return; }
        if (arg && *arg) { wchar_t k[80]; _snwprintf(k, 80, L"cp:%s", arg); ex_open_arg(k); }
        else ex_open(NULL, LK_CPL, 0);
    } else if (!_wcsicmp(mode, L"/settings")) settings_open(arg && *arg ? arg : NULL);
    else if (!_wcsicmp(mode, L"/about")) about_open();
    else if (!_wcsicmp(mode, L"/properties")) prop_open(arg);
    else ex_open_arg(arg);
}

static LRESULT CALLBACK exhost_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COPYDATA: {
        COPYDATASTRUCT *cd = (COPYDATASTRUCT *)lp;
        if (!cd || cd->dwData != EXCMD_MAGIC || !cd->lpData || cd->cbData < 4 || cd->cbData > 8192) return FALSE;
        int n = (int)(cd->cbData / sizeof(wchar_t));
        wchar_t *buf = (wchar_t *)calloc((size_t)n + 1, sizeof(wchar_t));
        if (!buf) return FALSE;
        memcpy(buf, cd->lpData, (size_t)n * sizeof(wchar_t));
        buf[n] = 0;
        wchar_t *arg = wcschr(buf, L'\n');
        if (arg) *arg++ = 0;
        /* run it after SendMessage returns, so the sender is not kept waiting on a slow folder */
        PostMessageW(h, WM_APP + 50, 0, (LPARAM)buf);
        (void)arg;
        return TRUE;
    }
    case WM_APP + 50: {
        wchar_t *buf = (wchar_t *)lp;
        if (buf) {
            wchar_t *arg = buf + wcslen(buf) + 1;
            explorer_command(buf, arg);
            free(buf);
        }
        return 0;
    }
    case WM_APP + 30: menu_close_all(); return 0;
    case WM_APP_RELOAD:
        ui_language_load();
        if (wp==1) { pack_load(); reset_media_cache(); }
        for (int i=0; i<EXW_MAX; i++) {
            ExWin *e=g_exw[i];
            if (!e || e->loc.kind!=LK_SETTINGS) continue;
            e->search.hint=tr(L"Find a setting");
            SetWindowTextW(e->h,tr(L"Settings"));
            ex_title_crumbs(e);
            ex_relayout(e);
            ex_invalidate(e);
        }
        refresh_glass();
        return 0;
    case WM_APP + 51: {
        /* a Settings or About window closed: the process ends when no window is left */
        int left = 0;
        for (int i = 0; i < EXW_MAX; i++) if (g_exw[i]) left++;
        if (!left && !settings_windows()) PostQuitMessage(0);
        return 0;
    }
    case WM_TIMER:
        if (wp == T_MENUSUB) { menu_sub_timer(); return 0; }
        break;
    case WM_SETTINGCHANGE: case WM_THEMECHANGED:
        for (int i = 0; i < EXW_MAX; i++) if (g_exw[i]) ex_invalidate(g_exw[i]);
        break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static LONG WINAPI explorer_crash_filter(EXCEPTION_POINTERS *ep)
{
    LOG(L"EXPLORER CRASH: exception %08lX at %p",
        ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0, ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : NULL);
    return EXCEPTION_CONTINUE_SEARCH;
}

static int explorer_main(const wchar_t *mode, const wchar_t *arg)
{
    g_explorer_mode = TRUE;
    HANDLE mx = !_wcsicmp(mode, L"/exshots") ? NULL : CreateMutexW(NULL, TRUE, L"Local\\LonghornPortableExplorer-4074");
    if (mx && GetLastError() == ERROR_ALREADY_EXISTS) {
        for (int tries = 0; tries < 40; tries++) {
            HWND host = FindWindowExW(HWND_MESSAGE, NULL, L"LonghornPortableExplorerHost", NULL);
            if (host) {
                DWORD pid = 0;
                GetWindowThreadProcessId(host, &pid);
                AllowSetForegroundWindow(pid);
                size_t len = wcslen(mode) + 1 + (arg ? wcslen(arg) : 0) + 1;
                wchar_t *buf = (wchar_t *)calloc(len, sizeof(wchar_t));
                if (!buf) return 1;
                _snwprintf(buf, len, L"%s\n%s", mode, arg ? arg : L"");
                /* the arg follows the mode as a second string: the receiver splits at the newline */
                wchar_t *nl = wcschr(buf, L'\n');
                if (nl) *nl = L'\n';
                COPYDATASTRUCT cds = { EXCMD_MAGIC, (DWORD)(len * sizeof(wchar_t)), buf };
                DWORD_PTR res = 0;
                LRESULT ok = SendMessageTimeoutW(host, WM_COPYDATA, 0, (LPARAM)&cds, SMTO_ABORTIFHUNG, 8000, &res);
                free(buf);
                if (ok && res) return 0;
                break;
            }
            Sleep(100);
        }
        LOG(L"the running Longhorn Explorer did not answer: opening here");
    }
    SetUnhandledExceptionFilter(explorer_crash_filter);
    OleInitialize(NULL);
    pack_load();
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    g_scr_w = GetSystemMetrics(SM_CXSCREEN);
    g_scr_h = GetSystemMetrics(SM_CYSCREEN);
    {
        UINT dpi = lh_dpi_system();
        g_s = g_force_scale > 0 ? g_force_scale : dpi / 96.0;
    }
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = exhost_proc;
    wc.hInstance = g_inst;
    wc.lpszClassName = L"LonghornPortableExplorerHost";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = menu_proc;
    wc.lpszClassName = L"LonghornMenu";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassExW(&wc);
    g_exhost = CreateWindowExW(0, L"LonghornPortableExplorerHost", L"Longhorn Explorer", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, g_inst, NULL);
    g_tb = g_exhost;    /* the menus post to g_tb */
    ChangeWindowMessageFilterEx(g_exhost, WM_COPYDATA, MSGFLT_ALLOW, NULL);
    img_load(L"m-folder", &g_ico_folder);
    img_load(L"m-app", &g_ico_app);
    if (!_wcsicmp(mode, L"/exshots")) {
        BOOL ok = ex_run_shots(g_shotdir);
        if (ok) prop_shots(g_shotdir);
        OleUninitialize();
        return ok ? 0 : 1;
    }
    explorer_command(mode, arg);
    BOOL any = FALSE;
    for (int i = 0; i < EXW_MAX; i++) if (g_exw[i]) any = TRUE;
    if (!any && !settings_windows()) { LOG(L"explorer: nothing opened"); }
    else {
        MSG m;
        while (GetMessageW(&m, NULL, 0, 0) > 0) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (g_exhost) DestroyWindow(g_exhost);
    OleUninitialize();
    if (mx) CloseHandle(mx);
    return 0;
}

/* ---------------------------------------------------------------------------------------------------- main */
/* If the Longhorn desktop ever crashes, the Windows taskbar must not stay hidden: show it again, and start the desktop
   once more unless it crashed soon after starting (no crash loops). */
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep)
{
    static volatile LONG once;
    if (InterlockedExchange(&once, 1)) return EXCEPTION_CONTINUE_SEARCH;
    if (g_keyboard) PostThreadMessageW(g_keyboard_tid, WM_QUIT, 0, 0);
    HWND tray = FindWindowW(L"Shell_TrayWnd", NULL);
    if (tray) ShowWindow(tray, SW_SHOW);
    for (HWND sec = FindWindowExW(NULL, NULL, L"Shell_SecondaryTrayWnd", NULL); sec;
         sec = FindWindowExW(NULL, sec, L"Shell_SecondaryTrayWnd", NULL))
        ShowWindow(sec, SW_SHOW);
    LOG(L"CRASH: exception %08lX at %p after %lu s",
        ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0,
        ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : NULL, (GetTickCount() - g_t0) / 1000);
    if (GetTickCount() - g_t0 > 120000) {
        wchar_t exe[MAX_PATH], line[MAX_PATH + 40];
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        _snwprintf(line, MAX_PATH + 40, L"\"%s\" /start /after=%lu", exe, GetCurrentProcessId());
        line[MAX_PATH + 39] = 0;
        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        if (CreateProcessW(exe, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            LOG(L"started again");
        }
    } else {
        win_taskbar_set_autohide(FALSE);
        cursors_restore();
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)show; (void)cmd;
    g_inst = inst;
    g_t0 = GetTickCount();
    typedef BOOL (WINAPI *SetDpiCtx_t)(HANDLE);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    SetDpiCtx_t sdc = u32 ? (SetDpiCtx_t)(void *)GetProcAddress(u32, "SetProcessDpiAwarenessContext") : NULL;
    if (!sdc || !sdc((HANDLE)-4 /* PER_MONITOR_AWARE_V2 */)) SetProcessDPIAware();

    BOOL want_start = FALSE, want_exit = FALSE, want_restore = FALSE, logon = FALSE, want_diag = FALSE, want_restart_shell = FALSE;
    const wchar_t *ex_mode = NULL;
    wchar_t ex_arg[1024] = L"";
    int diag_delay = 0;
    const wchar_t *preview = NULL;
    wchar_t preview_pack[MAX_PATH]={0};
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc>1 && !_wcsicmp(argv[1],L"/apply-update")) {
        int result=apply_staged_update(argc,argv);
        LocalFree(argv);
        return result;
    }
    const wchar_t *cleanup_update=NULL;
    for (int i = 1; argv && i < argc; i++) {
        const wchar_t *a = argv[i];
        /* Inspect media without changing preferences or starting a desktop. */
        if (!_wcsnicmp(a,L"/checkresources=",16)) {
            HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
            PackStage tmp={0};
            if (!_wcsicmp(a+16,L"@jade")) pack_jade(&pack);
            else if (!_wcsicmp(PathFindExtensionW(a+16),L".zip")) {
                if (!pack_archive(&pack,a+16,&tmp)) memset(&pack,0,sizeof(pack));
                stage_drop(&tmp);
            } else pack_scan(&pack,a+16,TRUE);
            int kinds=(pack.nw?1:0)|(pack.ns?2:0)|(pack.ni?4:0)|(pack.na?8:0);
            if (SUCCEEDED(hr)) CoUninitialize();
            LocalFree(argv);
            return 16+kinds;
        }
        if (!_wcsicmp(a, L"/explorer") || !_wcsicmp(a, L"/cpl") || !_wcsicmp(a, L"/settings") || !_wcsicmp(a, L"/about") || !_wcsicmp(a, L"/properties")) {
            /* the rest of the line is the place to open; a folder handler may pass it in pieces */
            ex_mode = !_wcsicmp(a, L"/explorer") ? L"/explorer" : !_wcsicmp(a, L"/cpl") ? L"/cpl" : !_wcsicmp(a, L"/settings") ? L"/settings" : !_wcsicmp(a, L"/properties") ? L"/properties" : L"/about";
            for (int j = i + 1; j < argc; j++) {
                if (!_wcsnicmp(argv[j], L"/scale=", 7)) { g_force_scale = _wtof(argv[j] + 7); continue; }
                if (wcslen(ex_arg) + wcslen(argv[j]) + 2 >= 1024) break;
                if (ex_arg[0]) wcscat(ex_arg, L" ");
                wcscat(ex_arg, argv[j]);
            }
            break;
        }
        if (!_wcsnicmp(a, L"/exshots=", 9)) { str_copy(g_shotdir, a + 9, MAX_PATH); ex_mode = L"/exshots"; continue; }
        if (!_wcsnicmp(a,L"/pack=",6)) { str_copy(preview_pack,a+6,MAX_PATH); continue; }
        if (!_wcsnicmp(a, L"/preview=", 9)) {
            str_copy(g_shotdir, a+9, MAX_PATH);
            preview = g_shotdir;
            g_demo = TRUE;
            g_force_w = 1344; g_force_h = 768; g_force_scale = 1;
            break;
        }
        if (!_wcsicmp(a, L"/demo")) g_demo = TRUE;
        else if (!_wcsicmp(a, L"/start")) want_start = TRUE;
        else if (!_wcsicmp(a, L"/exit")) want_exit = TRUE;
        else if (!_wcsicmp(a, L"/restore")) want_restore = TRUE;
        else if (!_wcsicmp(a, L"/logon")) logon = TRUE;
        else if (!_wcsnicmp(a, L"/diag", 5)) { want_diag = TRUE; if (a[5] == L'=') diag_delay = _wtoi(a + 6); }   /* /diag=5: in 5 s */
        else if (!_wcsnicmp(a, L"/shots=", 7)) { str_copy(g_shotdir, a + 7, MAX_PATH); g_demo = TRUE; }
        else if (!_wcsnicmp(a, L"/size=", 6)) swscanf(a + 6, L"%dx%d", &g_force_w, &g_force_h);
        else if (!_wcsnicmp(a, L"/scale=", 7)) g_force_scale = _wtof(a + 7);
        else if (!_wcsnicmp(a, L"/after=", 7)) {
            /* started again after a crash: wait until the old process is gone and has let go of the mutex */
            HANDLE old = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)_wtoi(a + 7));
            if (old) { WaitForSingleObject(old, 20000); CloseHandle(old); }
        }
        else if (!_wcsnicmp(a, L"/oldexe=", 8)) { str_copy(g_old_exe, a + 8, MAX_PATH); }
        else if (!_wcsnicmp(a,L"/cleanup-update=",16)) cleanup_update=a+16;
        else if (!_wcsicmp(a, L"/restart-shell")) want_restart_shell = TRUE;
    }
    if (cleanup_update) update_cleanup_helper(cleanup_update);
    if (argv) LocalFree(argv);

    DWORD path_length = GetModuleFileNameW(NULL, g_dir, MAX_PATH);
    if (!path_length || path_length >= MAX_PATH) return 1;
    wchar_t *slash = wcsrchr(g_dir, L'\\');
    if (slash) slash[1] = 0;
    ui_language_load();

    cfg_load();
    if (!g_demo && FindWindowW(L"LonghornTaskbar", NULL)) {
        MessageBoxW(NULL, tr(L"Exit the installed Longhorn desktop before running the portable edition."), L"Longhorn Shell", MB_ICONINFORMATION);
        return 1;
    }
    if (ex_mode) return explorer_main(ex_mode, ex_arg);

    if (want_diag) {
        if (diag_delay > 0 && diag_delay <= 60) Sleep(diag_delay * 1000);
        g_self_elevated = self_is_elevated();
        diag_dump();
        return 0;
    }
    if (want_restore) {
        /* the Windows taskbar and cursors back as the user had them */
        HWND other = FindWindowW(L"LonghornPortableTaskbar", NULL);
        if (other) { PostMessageW(other, WM_APP_EXIT, 0, 0); Sleep(1500); }
        cfg.hide_win_taskbar = TRUE;
        win_taskbar_hide(FALSE);
        cursors_restore();
        return 0;
    }
    if (want_restart_shell && !g_demo) {
        wchar_t self_exe[MAX_PATH] = L"";
        if (GetModuleFileNameW(NULL, self_exe, MAX_PATH)) launch(self_exe, L"/start");
    }
    if (!g_demo && !want_start && !want_exit) return control_main();
    if (!g_demo) {
        HANDLE mx = CreateMutexW(NULL, TRUE, L"Local\\LonghornPortableShell-4074");
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND other = FindWindowW(L"LonghornPortableTaskbar", NULL);
            if (other) {
                DWORD pid = 0;
                GetWindowThreadProcessId(other, &pid);
                AllowSetForegroundWindow(pid);
                PostMessageW(other, want_exit ? WM_APP_EXIT : WM_APP_START, 0, 0);
            }
            (void)mx;
            return 0;
        }
        if (want_exit) return 0;
        SetUnhandledExceptionFilter(crash_filter);
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    PackStage stage={0};
    if (preview && preview_pack[0]) {
        if (!pack_archive(&pack,preview_pack,&stage)) { stage_drop(&stage); return 2; }
    } else if (preview) pack_jade(&pack);
    else pack_load();
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    LOG(L"Longhorn shell starting in %s%s", g_dir, g_demo ? L" (demo)" : L"");
    if (!register_classes()) { LOG(L"RegisterClass failed: %lu", GetLastError()); return 1; }
    WM_SHELLHOOK = RegisterWindowMessageW(L"SHELLHOOK");
    WM_TASKBARCREATED = RegisterWindowMessageW(L"TaskbarCreated");
    create_windows();
    if (!g_tb || !g_sb || !g_sm) { LOG(L"CreateWindow failed: %lu", GetLastError()); return 1; }
    layout_metrics();
    tiles_init();
    tray_load();
    /* signing in: 4074's "Waiting for DIMS..." over the desktop while it is put together */
    if (logon && !g_demo) status_startup();

    if (preview) { int result=preview_render(preview); stage_drop(&stage); return result; }
    if (g_shotdir[0]) {
        run_shots();
        LOG(L"shots written to %s", g_shotdir);
        return 0;
    }

    if (!g_demo) {
        ChangeWindowMessageFilterEx(g_tb, WM_SHELLHOOK, MSGFLT_ALLOW, NULL);
        ChangeWindowMessageFilterEx(g_tb, WM_TASKBARCREATED, MSGFLT_ALLOW, NULL);
        ChangeWindowMessageFilterEx(g_tb, WM_APP_EXIT, MSGFLT_ALLOW, NULL);
        ChangeWindowMessageFilterEx(g_tb, WM_APP_START, MSGFLT_ALLOW, NULL);
        if (!RegisterShellHookWindow(g_tb)) LOG(L"RegisterShellHookWindow failed: %lu", GetLastError());
        snapshot_order();
        win_taskbar_hide(TRUE);
        tray_sync_windows(cfg.control_icon);
        hooks_install();
        deskmenu_start();
        g_last_active = GetForegroundWindow();
        EnumWindows(tint_enum, 0);
        chrome_sync();
        cursors_sync(reg_dword(L"LonghornCursors", 0) != 0);
        if (reg_dword(L"LiveAuroraWallpaper", 0)) aurora_start(FALSE);
    } else fake_tasks();
    tasks_refresh();
    apply_layout();
    maxmode_check();
    SetTimer(g_tb, T_TASKS, 2000, NULL);
    SetTimer(g_tb, T_HIDEWIN, 1000, NULL);
    if (!g_demo) SetTimer(g_tb, T_APPS, 6000, NULL);
    g_logon_start = logon;
    if (logon && !g_demo) play_sound(GetTickCount64() < 10ULL * 60 * 1000 ? L"startup" : L"logon", FALSE);
    status_end_after(g_st_boot ? 2250 : 1300);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (!g_exiting) shell_exit(TRUE);
    CoUninitialize();
    return 0;
}
