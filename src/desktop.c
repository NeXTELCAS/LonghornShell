/*
 * desktop.c - the build watermark in the corner of the desktop ("Windows(R) Longhorn 2008 Beta / Evaluation copy.
 * Build 4074.idx02.040425-1535", desktop.js and .lh-watermark), drawn in a layered child of the desktop's icon view
 * (see wm_host) so it sits on the wallpaper and under every window.
 * Part of LonghornShell.exe; included by main.c.
 */

static Canvas g_wm_cv;
static int g_wm_x, g_wm_y;
static HWND g_wm_parent;

/* /diag: how Explorer's desktop windows are put together on this Windows build (they changed in 24H2), to the log */
static void diag_window(HWND h, int depth)
{
    wchar_t cls[96] = L"", title[64] = L"";
    GetClassNameW(h, cls, 96);
    GetWindowTextW(h, title, 64);
    RECT r;
    GetWindowRect(h, &r);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    LOG(L"%*s%p %s \"%s\" pid %lu style %08lX ex %08lX %s (%ld,%ld)-(%ld,%ld)", depth * 2, L"", (void *)h, cls, title, pid,
        (unsigned long)GetWindowLongW(h, GWL_STYLE), (unsigned long)GetWindowLongW(h, GWL_EXSTYLE),
        IsWindowVisible(h) ? L"visible" : L"hidden", r.left, r.top, r.right, r.bottom);
    if (depth >= 3) return;
    for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) diag_window(c, depth + 1);
}

static void diag_foreground(void)
{
    HWND fg = GetForegroundWindow();
    GUITHREADINFO gi = { sizeof(gi) };
    GetGUIThreadInfo(0, &gi);
    wchar_t cls[96] = L"", title[96] = L"", path[MAX_PATH] = L"?";
    DWORD pid = 0, err = 0;
    if (fg) { GetClassNameW(fg, cls, 96); GetWindowTextW(fg, title, 96); GetWindowThreadProcessId(fg, &pid); }
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    if (p) {
        DWORD n = MAX_PATH;
        if (!QueryFullProcessImageNameW(p, 0, path, &n)) err = GetLastError();
        CloseHandle(p);
    } else err = GetLastError();
    LOG(L"diag: foreground %p %s \"%s\" pid %lu %s (error %lu); active %p focus %p; Windows Start: %s; elevated: %s",
        (void *)fg, cls, title, pid, path, err, (void *)gi.hwndActive, (void *)gi.hwndFocus,
        windows_start_open(fg) ? L"open" : L"no", fg_is_elevated() ? L"yes" : L"no");
}

static BOOL diag_shell_window(HWND h, LPARAM lp)
{
    (void)lp;
    BOOL start = window_of(h, L"StartMenuExperienceHost.exe"), search = !start && window_of(h, L"SearchHost.exe");
    if (!start && !search) return TRUE;
    wchar_t cls[96] = L"", title[64] = L"";
    GetClassNameW(h, cls, 96);
    GetWindowTextW(h, title, 64);
    DWORD cloaked = 0;
    DwmGetWindowAttribute(h, 14 /* DWMWA_CLOAKED */, &cloaked, sizeof(cloaked));
    RECT r;
    GetWindowRect(h, &r);
    LOG(L"diag: %s %p %s \"%s\" %s cloaked %lu ex %08lX (%ld,%ld)-(%ld,%ld)", start ? L"StartMenuExperienceHost" : L"SearchHost", (void *)h,
        cls, title, IsWindowVisible(h) ? L"visible" : L"hidden", cloaked, (unsigned long)GetWindowLongW(h, GWL_EXSTYLE),
        r.left, r.top, r.right, r.bottom);
    return TRUE;
}

static void diag_dump(void)
{
    diag_foreground();
    for (HWND h = FindWindowExW(NULL, NULL, NULL, NULL); h; h = FindWindowExW(NULL, h, NULL, NULL)) diag_shell_window(h, 0);
    HWND prog = FindWindowW(L"Progman", NULL), shell = GetShellWindow();
    LOG(L"diag: Progman %p, shell window %p, foreground %p", (void *)prog, (void *)shell, (void *)GetForegroundWindow());
    if (prog) diag_window(prog, 0);
    for (HWND w = FindWindowExW(NULL, NULL, L"WorkerW", NULL); w; w = FindWindowExW(NULL, w, L"WorkerW", NULL)) diag_window(w, 0);
    HWND above = prog ? GetWindow(prog, GW_HWNDPREV) : NULL;
    LOG(L"diag: top-level windows just above Progman:");
    for (int i = 0; above && i < 6; i++, above = GetWindow(above, GW_HWNDPREV)) diag_window(above, 1);
}

static LRESULT CALLBACK wm_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(h, msg, wp, lp);
}

static void watermark_render(void)
{
    static const wchar_t *const L1 = L"Longhorn Shell v0.1.8", *const L2 = L"Evaluation copy. Build 4074.idx02.040425-1535";
    HFONT f = font(12, FW_NORMAL);
    SIZE a = text_measure(f, L1, 0, DT_SINGLELINE), b = text_measure(f, L2, 0, DT_SINGLELINE);
    int w = (a.cx > b.cx ? a.cx : b.cx) + S(4), lh = S(15), h = 2 * lh + S(3);
    if (!canvas_make(&g_wm_cv, w, h)) return;
    canvas_clear(&g_wm_cv);
    TextFx fx = { 0, 0, 0, 0xD9000000, S(1), S(1), S(1) > 1 ? 1 : 0 };
    RECT r1 = { 0, 0, w - S(2), lh }, r2 = { 0, lh, w - S(2), 2 * lh };
    text_fx(&g_wm_cv, f, L1, r1, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, 0xFFFFFFFF, &fx);
    text_fx(&g_wm_cv, f, L2, r2, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, 0xFFFFFFFF, &fx);
    /* right edge 6 px left of the Sidebar (only when docked on the right), bottom 4 px above the taskbar */
    /* Keep both lines clear of the tray and clock, including during a Windows taskbar preview. */
    BOOL sb_right = g_sidebar_on && g_sb_on_primary && reg_dword(L"SidebarSide", 0) == 0;
    int right = (sb_right ? g_scr_w - SB_W : g_scr_w) - S(6) + S(2);
    int bottom = (g_tb_y > 0 ? g_tb_y : g_scr_h - TB_H) - S(10);
    g_wm_x = right - w;
    g_wm_y = bottom - 2 * lh;
}

/* Where the watermark window lives (HKCU\Software\NeXTELCAS\LonghornShell\WatermarkHost):
     1  a child of the desktop window (Progman): right until Windows 11 24H2, where Progman lost its GDI surface
        (WS_EX_NOREDIRECTIONBITMAP) and GDI-drawn children of it stay invisible
     2  a child of SHELLDLL_DefView, the layered window that holds the desktop icons
     3  a child of the icon list (SysListView32) inside it
     4  a top-level click-through window kept just above the desktop window
     0  automatic: 2 when DefView is there, else 1 */
static int g_wm_mode;

static HWND wm_defview(void)
{
    HWND prog = FindWindowW(L"Progman", NULL), dv = prog ? FindWindowExW(prog, NULL, L"SHELLDLL_DefView", NULL) : NULL;
    for (HWND w = FindWindowExW(NULL, NULL, L"WorkerW", NULL); w && !dv; w = FindWindowExW(NULL, w, L"WorkerW", NULL))
        dv = FindWindowExW(w, NULL, L"SHELLDLL_DefView", NULL);   /* Windows 10 and early 11: under a WorkerW */
    return dv;
}

static HWND wm_host(int mode)
{
    if (g_demo) return NULL;
    HWND prog = FindWindowW(L"Progman", NULL), dv = wm_defview();
    switch (mode) {
    case 1: return prog;
    case 2: return dv;
    case 3: return dv ? FindWindowExW(dv, NULL, L"SysListView32", NULL) : NULL;
    case 4: return NULL;
    default: return dv ? dv : prog;
    }
}

/* mode 4: just above the desktop window in the z-order, under every other window */
static void wm_keep_low(void)
{
    if (!g_wm || g_wm_parent || !IsWindow(g_wm)) return;
    HWND prog = FindWindowW(L"Progman", NULL);
    if (!prog) return;
    HWND above = GetWindow(prog, GW_HWNDPREV);
    if (above == g_wm) return;
    SetWindowPos(g_wm, above ? above : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

static void watermark_update(void)
{
    if (!cfg.watermark) {
        if (g_wm) ShowWindow(g_wm, SW_HIDE);
        return;
    }
    watermark_render();
    int mode = (int)reg_dword(L"WatermarkHost", 0);
    HWND host = wm_host(mode);
    if (g_wm && (!IsWindow(g_wm) || mode != g_wm_mode || GetParent(g_wm) != host)) {
        if (IsWindow(g_wm)) DestroyWindow(g_wm);
        g_wm = NULL;
    }
    if (!g_wm) {
        g_wm_mode = mode;
        g_wm_parent = host;
        if (host)
            g_wm = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, L"LonghornWatermark", L"", WS_CHILD | WS_DISABLED,
                                   0, 0, 1, 1, host, NULL, g_inst, NULL);
        if (!g_wm) {
            /* a click-through window just above the wallpaper */
            g_wm_parent = NULL;
            g_wm = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"LonghornWatermark", L"",
                                   WS_POPUP | WS_DISABLED, 0, 0, 1, 1, NULL, NULL, g_inst, NULL);
        }
        wchar_t cls[64] = L"none";
        if (g_wm_parent) GetClassNameW(g_wm_parent, cls, 64);
        LOG(L"watermark window %p (mode %d, in %p %s)", (void *)g_wm, mode, (void *)g_wm_parent, cls);
    }
    if (!g_wm) return;
    POINT pt = { g_wm_x, g_wm_y };
    if (g_wm_parent) ScreenToClient(g_wm_parent, &pt);
    SetWindowPos(g_wm, g_wm_parent ? HWND_TOP : HWND_BOTTOM, pt.x, pt.y, g_wm_cv.w, g_wm_cv.h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SIZE sz = { g_wm_cv.w, g_wm_cv.h };
    POINT src = { 0, 0 }, scr = { g_wm_x, g_wm_y };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    HDC screen = GetDC(NULL);
    BOOL ok = UpdateLayeredWindow(g_wm, screen, g_wm_parent ? NULL : &scr, &sz, g_wm_cv.dc, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(NULL, screen);
    if (!ok) LOG(L"watermark: UpdateLayeredWindow failed: %lu", GetLastError());
    wm_keep_low();
}

/* ---------------------------------------------------------------------------------------------------- desktop menu */
/* A right click on the desktop opens the 4074 menu instead of Windows 11's (HKCU\Software\NeXTELCAS\LonghornShell\DesktopMenu,
   default on). A low-level mouse hook on a thread of its own (so the pointer never waits for this program) takes the
   right button over the desktop's icon view; the menu is then built here: on an icon, the icon's own context menu (the
   desktop folder's IContextMenu, as the Longhorn Explorer shows it); on the background, 4074's menu: Arrange Icons By,
   Refresh, Paste, Paste Shortcut, Undo, New, Properties. Explorer's desktop view (found through IShellWindows, as in
   Raymond Chen's desktop icon samples) says which icon is under the pointer, selects it and arranges the icons. */
#define WM_APP_DESKMENU (WM_APP + 19)
#define DM_SORT0    (CM_OWN + 200)
#define DM_AUTO     (CM_OWN + 210)
#define DM_GRID     (CM_OWN + 211)
#define DM_ICONS    (CM_OWN + 212)
#define DM_REFRESH  (CM_OWN + 213)
#define DM_PROPS    (CM_OWN + 214)

static const GUID LH_CLSID_ShellWindows = { 0x9BA05972, 0xF6A8, 0x11CF, { 0xA4, 0x42, 0x00, 0xA0, 0xC9, 0x0A, 0x8F, 0x39 } };
static const GUID LH_IID_IShellWindows = { 0x85CB6900, 0x4D95, 0x11CF, { 0x96, 0x0C, 0x00, 0x80, 0xC7, 0xF4, 0xEE, 0x85 } };
static const GUID LH_SID_STopLevelBrowser = { 0x4C96BE40, 0x915C, 0x11CF, { 0x99, 0xD3, 0x00, 0xAA, 0x00, 0x4A, 0xE8, 0x37 } };
static const GUID LH_IID_IServiceProvider = { 0x6D5140C1, 0x7436, 0x11CE, { 0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA } };
static const GUID LH_IID_IShellBrowser = { 0x000214E2, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID LH_IID_IFolderView = { 0xCDE725B0, 0xCCC9, 0x4519, { 0x91, 0x7E, 0x32, 0x5D, 0x72, 0xFA, 0xB4, 0xCE } };
static const GUID LH_IID_IFolderView2 = { 0x1AF3A467, 0x214F, 0x4298, { 0x90, 0x8E, 0x06, 0xB0, 0x3E, 0x0B, 0x39, 0xF9 } };
static const GUID LH_IID_IObjectWithSite = { 0xFC4801A3, 0x2BA9, 0x11CF, { 0xA2, 0x29, 0x00, 0xAA, 0x00, 0x3D, 0x73, 0x52 } };
static const PROPERTYKEY LH_PKEY_SORT[4] = {
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 10 },   /* ItemNameDisplay */
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 12 },   /* Size */
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 4 },    /* ItemTypeText */
    { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 14 },   /* DateModified */
};

static HHOOK g_mshook;
static DWORD g_mshook_tid;
static BOOL g_ms_swallow_up;
static IShellView *g_dm_view;
static IFolderView *g_dm_fv;
static IFolderView2 *g_dm_fv2;
static PITEMID_CHILD g_dm_kids[64];
static int g_dm_nkids;
static POINT g_dm_pt;
static MenuDef *g_dm_menu;

/* is this window (under the pointer) the desktop's icon view? */
static BOOL desk_window(HWND w)
{
    wchar_t cls[64];
    for (int depth = 0; w && depth < 4; depth++, w = GetParent(w)) {
        if (!GetClassNameW(w, cls, 64)) return FALSE;
        if (!wcscmp(cls, L"LonghornWatermark")) return TRUE;
        if (!wcscmp(cls, L"SysListView32") || !wcscmp(cls, L"SHELLDLL_DefView")) continue;
        if (!wcscmp(cls, L"Progman")) return TRUE;
        if (!wcscmp(cls, L"WorkerW")) return GetParent(w) == NULL || GetParent(w) == FindWindowW(L"Progman", NULL);
        return FALSE;
    }
    return FALSE;
}

static LRESULT CALLBACK ms_hook(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION) {
        MSLLHOOKSTRUCT *m = (MSLLHOOKSTRUCT *)lp;
        if (!(m->flags & LLMHF_INJECTED)) {
            if (wp == WM_RBUTTONDOWN) {
                HWND w = WindowFromPoint(m->pt);
                if (w && desk_window(w)) {
                    g_ms_swallow_up = TRUE;
                    return 1;
                }
            } else if (wp == WM_RBUTTONUP && g_ms_swallow_up) {
                g_ms_swallow_up = FALSE;
                PostMessageW(g_tb, WM_APP_DESKMENU, (WPARAM)(GetAsyncKeyState(VK_SHIFT) < 0), MAKELPARAM((short)m->pt.x, (short)m->pt.y));
                return 1;
            }
        }
    }
    return CallNextHookEx(g_mshook, code, wp, lp);
}

static DWORD WINAPI ms_hook_thread(void *arg)
{
    (void)arg;
    g_mshook = SetWindowsHookExW(WH_MOUSE_LL, ms_hook, g_inst, 0);
    if (!g_mshook) { LOG(L"mouse hook failed: %lu", GetLastError()); return 0; }
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    UnhookWindowsHookEx(g_mshook);
    g_mshook = NULL;
    return 0;
}

static void deskmenu_start(void)
{
    if (g_demo || g_mshook_tid || !reg_dword(L"DesktopMenu", 1)) return;
    HANDLE th = CreateThread(NULL, 0, ms_hook_thread, NULL, 0, &g_mshook_tid);
    if (th) CloseHandle(th);
}

static void deskmenu_stop(void)
{
    if (g_mshook_tid) { PostThreadMessageW(g_mshook_tid, WM_QUIT, 0, 0); g_mshook_tid = 0; }
}

static void dm_release(void)
{
    for (int i = 0; i < g_dm_nkids; i++) CoTaskMemFree(g_dm_kids[i]);
    g_dm_nkids = 0;
    if (g_dm_fv2) { IFolderView2_Release(g_dm_fv2); g_dm_fv2 = NULL; }
    if (g_dm_fv) { IFolderView_Release(g_dm_fv); g_dm_fv = NULL; }
    if (g_dm_view) { IShellView_Release(g_dm_view); g_dm_view = NULL; }
}

/* Explorer's view of the desktop */
static BOOL dm_find_view(void)
{
    dm_release();
    IShellWindows *sw = NULL;
    if (FAILED(CoCreateInstance(&LH_CLSID_ShellWindows, NULL, CLSCTX_LOCAL_SERVER, &LH_IID_IShellWindows, (void **)&sw)) || !sw) return FALSE;
    VARIANT loc, root;
    VariantInit(&loc);
    VariantInit(&root);
    loc.vt = VT_I4;
    loc.lVal = 0; /* CSIDL_DESKTOP */
    long hw = 0;
    IDispatch *disp = NULL;
    HRESULT hr = IShellWindows_FindWindowSW(sw, &loc, &root, SWC_DESKTOP, &hw, SWFO_NEEDDISPATCH, &disp);
    IShellWindows_Release(sw);
    if (hr != S_OK || !disp) return FALSE;
    IServiceProvider *sp = NULL;
    IShellBrowser *sb = NULL;
    if (SUCCEEDED(IDispatch_QueryInterface(disp, &LH_IID_IServiceProvider, (void **)&sp)) && sp) {
        IServiceProvider_QueryService(sp, &LH_SID_STopLevelBrowser, &LH_IID_IShellBrowser, (void **)&sb);
        IServiceProvider_Release(sp);
    }
    IDispatch_Release(disp);
    if (!sb) return FALSE;
    IShellBrowser_QueryActiveShellView(sb, &g_dm_view);
    IShellBrowser_Release(sb);
    if (!g_dm_view) return FALSE;
    IShellView_QueryInterface(g_dm_view, &LH_IID_IFolderView, (void **)&g_dm_fv);
    IShellView_QueryInterface(g_dm_view, &LH_IID_IFolderView2, (void **)&g_dm_fv2);
    return g_dm_fv != NULL;
}

/* the icon under a point of the screen, by the positions the view reports (-1: the background) */
static int dm_item_at(POINT spt, PITEMID_CHILD *out)
{
    *out = NULL;
    HWND dv = wm_defview(), lv = dv ? FindWindowExW(dv, NULL, L"SysListView32", NULL) : NULL;
    if (!lv || !IsWindowVisible(lv)) return -1;
    POINT pt = spt;
    ScreenToClient(lv, &pt);
    POINT sp = { 0, 0 };
    IFolderView_GetSpacing(g_dm_fv, &sp);
    if (sp.x <= 0 || sp.y <= 0) { sp.x = S(76); sp.y = S(100); }
    int n = 0;
    if (FAILED(IFolderView_ItemCount(g_dm_fv, SVGIO_ALLVIEW, &n))) return -1;
    for (int i = 0; i < n && i < 2000; i++) {
        PITEMID_CHILD p = NULL;
        if (FAILED(IFolderView_Item(g_dm_fv, i, &p)) || !p) continue;
        POINT ip;
        if (SUCCEEDED(IFolderView_GetItemPosition(g_dm_fv, p, &ip))) {
            int mx = sp.x / 10;
            if (pt.x >= ip.x + mx && pt.x < ip.x + sp.x - mx && pt.y >= ip.y && pt.y < ip.y + sp.y * 9 / 10) { *out = p; return i; }
        }
        CoTaskMemFree(p);
    }
    return -1;
}

static void dm_menu_cb(int id, MenuItem *it)
{
    (void)it;
    if (id >= DM_SORT0 && id < DM_SORT0 + 4) {
        if (g_dm_fv2) {
            SORTCOLUMN sc = { LH_PKEY_SORT[id - DM_SORT0], id == DM_SORT0 + 3 ? SORT_DESCENDING : SORT_ASCENDING };
            IFolderView2_SetSortColumns(g_dm_fv2, &sc, 1);
        }
    } else if (id == DM_AUTO || id == DM_GRID || id == DM_ICONS) {
        DWORD fl = 0, bit = id == DM_AUTO ? FWF_AUTOARRANGE : id == DM_GRID ? FWF_SNAPTOGRID : FWF_NOICONS;
        if (g_dm_fv2 && SUCCEEDED(IFolderView2_GetCurrentFolderFlags(g_dm_fv2, &fl))) IFolderView2_SetCurrentFolderFlags(g_dm_fv2, bit, (fl & bit) ? 0 : bit);
        if (id == DM_ICONS) {
            /* Explorer keeps "Show desktop icons" here as well */
            HKEY k;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) == ERROR_SUCCESS) {
                DWORD v = (fl & FWF_NOICONS) ? 0 : 1;
                RegSetValueExW(k, L"HideIcons", 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
                RegCloseKey(k);
            }
        }
    } else if (id == DM_REFRESH) {
        if (g_dm_view) IShellView_Refresh(g_dm_view);
    } else if (id == DM_PROPS) {
        if (!lh_run(L"/properties desktop")) launch(L"ms-settings:personalization", NULL);
    } else if (id >= CM_FIRST && id <= CM_LAST) {
        wchar_t verb[64];
        cm_verb(id, verb, 64);
        if (!_wcsicmp(verb, L"properties") && g_dm_nkids == 1 && is_computer_pidl(g_dm_kids[0]) &&
            lh_run(L"/properties system")) return;
        if (!_wcsicmp(verb, L"rename") && g_dm_view && g_dm_nkids == 1)
            IShellView_SelectItem(g_dm_view, g_dm_kids[0], SVSI_EDIT | SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_ENSUREVISIBLE | SVSI_FOCUSED);
        else cm_invoke(g_tb, id, g_dm_pt);
    }
    /* (the menu itself is freed when the next one opens: the menu code may still use it after this call) */
}

/* drops Windows 11's own desktop items that 4074's menu replaces */
static void dm_strip(MenuDef *m, int from)
{
    static const wchar_t *const DROP[] = { L"personalize", L"display", L"view", L"arrange", L"sort by", L"refresh", L"show more options" };
    for (int i = from; i < m->n; i++) {
        MenuItem *it = &m->items[i];
        if (it->flags & MI_SEP) continue;
        wchar_t verb[64] = L"", t[96];
        if (it->id >= CM_FIRST && it->id <= CM_LAST) cm_verb(it->id, verb, 64);
        int k = 0;
        for (const wchar_t *s = it->text; *s && k < 95; s++) if (*s != L'&') t[k++] = (wchar_t)towlower(*s);
        t[k] = 0;
        BOOL drop = FALSE;
        for (size_t d = 0; d < sizeof(DROP) / sizeof(DROP[0]); d++)
            if (!_wcsicmp(verb, DROP[d]) || !wcsncmp(t, DROP[d], wcslen(DROP[d]))) drop = TRUE;
        if (!drop) continue;
        if (it->sub) menu_free(it->sub);
        memmove(&m->items[i], &m->items[i + 1], (size_t)(m->n - i - 1) * sizeof(MenuItem));
        m->n--;
        i--;
    }
    /* no separator first, last or twice */
    for (int i = 0; i < m->n; i++) {
        BOOL sep = (m->items[i].flags & MI_SEP) != 0;
        if (sep && (i == 0 || i == m->n - 1 || (m->items[i - 1].flags & MI_SEP))) {
            memmove(&m->items[i], &m->items[i + 1], (size_t)(m->n - i - 1) * sizeof(MenuItem));
            m->n--;
            i--;
        }
    }
}

static void desk_context_menu(int x, int y, BOOL shift)
{
    menu_close_all();
    if (g_sm_open) sm_close();
    if (g_dm_menu) { menu_free(g_dm_menu); g_dm_menu = NULL; }
    cm_release();
    g_dm_pt.x = x;
    g_dm_pt.y = y;
    DWORD t0 = GetTickCount();
    BOOL view = dm_find_view();
    DWORD t1 = GetTickCount();
    if (!view) LOG(L"desktop menu: no desktop view");
    PITEMID_CHILD hit = NULL;
    int idx = view ? dm_item_at(g_dm_pt, &hit) : -1;
    DWORD t2 = GetTickCount();
    IShellFolder *desk = NULL;
    SHGetDesktopFolder(&desk);
    MenuDef *m = menu_new(MK_STATIC, FALSE);
    if (!m || !desk) { if (desk) IShellFolder_Release(desk); if (hit) CoTaskMemFree(hit); return; }
    m->prefix = TRUE;
    if (idx >= 0 && hit) {
        /* an icon: it, or the whole selection when it is part of it */
        DWORD st = 0;
        if (g_dm_fv2) IFolderView2_GetSelectionState(g_dm_fv2, hit, &st);
        if (st & SVSI_SELECT) {
            int n = 0;
            IFolderView_ItemCount(g_dm_fv, SVGIO_ALLVIEW, &n);
            for (int i = 0; i < n && g_dm_nkids < 64; i++) {
                PITEMID_CHILD p = NULL;
                if (FAILED(IFolderView_Item(g_dm_fv, i, &p)) || !p) continue;
                DWORD s2 = 0;
                if (g_dm_fv2 && SUCCEEDED(IFolderView2_GetSelectionState(g_dm_fv2, p, &s2)) && (s2 & SVSI_SELECT)) g_dm_kids[g_dm_nkids++] = p;
                else CoTaskMemFree(p);
            }
        }
        if (!g_dm_nkids) {
            IFolderView_SelectItem(g_dm_fv, idx, SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_FOCUSED);
            g_dm_kids[g_dm_nkids++] = hit;
            hit = NULL;
        }
        IContextMenu *cm = cm_get(g_tb, desk, (PCUITEMID_CHILD *)g_dm_kids, g_dm_nkids);
        m->icons = TRUE;
        if (cm) cm_fill(cm, m, CMF_NORMAL | CMF_CANRENAME | (shift ? CMF_EXTENDEDVERBS : 0));
    } else {
        /* the background: 4074's desktop menu */
        if (g_dm_view) IShellView_SelectItem(g_dm_view, NULL, SVSI_DESELECTOTHERS);
        DWORD fl = 0;
        if (g_dm_fv2) IFolderView2_GetCurrentFolderFlags(g_dm_fv2, &fl);
        MenuItem *ar = menu_add(m, tr(L"Arrange &Icons By"), 0, view ? 0 : MI_DISABLED);
        if (ar && view) {
            ar->sub = menu_new(MK_STATIC, FALSE);
            ar->sub->prefix = TRUE;
            menu_add(ar->sub, tr(L"&Name"), DM_SORT0, 0);
            menu_add(ar->sub, tr(L"Si&ze"), DM_SORT0 + 1, 0);
            menu_add(ar->sub, tr(L"T&ype"), DM_SORT0 + 2, 0);
            menu_add(ar->sub, tr(L"Modi&fied"), DM_SORT0 + 3, 0);
            menu_sep(ar->sub);
            menu_add(ar->sub, tr(L"&Auto Arrange"), DM_AUTO, (fl & FWF_AUTOARRANGE) ? MI_CHECK : 0);
            menu_add(ar->sub, tr(L"A&lign to Grid"), DM_GRID, (fl & FWF_SNAPTOGRID) ? MI_CHECK : 0);
            menu_sep(ar->sub);
            menu_add(ar->sub, tr(L"Show &Desktop Icons"), DM_ICONS, (fl & FWF_NOICONS) ? 0 : MI_CHECK);
        }
        menu_add(m, tr(L"R&efresh"), DM_REFRESH, view ? 0 : MI_DISABLED);
        menu_sep(m);
        IContextMenu *cm = cm_get(g_tb, desk, NULL, 0);
        int n0 = m->n;
        if (cm) cm_fill(cm, m, CMF_NORMAL | (shift ? CMF_EXTENDEDVERBS : 0));
        dm_strip(m, n0);
        menu_sep(m);
        menu_add(m, tr(L"P&roperties"), DM_PROPS, 0);
    }
    if (hit) CoTaskMemFree(hit);
    IShellFolder_Release(desk);
    LOG(L"desktop menu: view %lu ms, hit test %lu ms, menu %lu ms (%s)", t1 - t0, t2 - t1, GetTickCount() - t2, idx >= 0 ? L"icon" : L"background");
    g_dm_menu = m;
    menu_show(m, x, y, FALSE, dm_menu_cb, g_tb);
}
