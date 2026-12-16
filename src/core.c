/*
 * core.c - globals, settings, launching programs, the Windows 11 taskbar (hidden while the Longhorn shell runs),
 * app bars, Jade window frames (DWM attributes) and the Windows key.
 * Part of LonghornShell.exe; included by main.c.
 */

/* ---------------------------------------------------------------------------------------------------- globals */
static HINSTANCE g_inst;
static HWND g_tb, g_sm, g_sb, g_wm, g_tip, g_lo, g_search, g_toast, g_fly;
static int g_scr_w = 1024, g_scr_h = 768;      /* primary monitor, device px */
static int TB_H = 30, SB_W = 150;               /* device px, set by layout_metrics() */
static int g_tb_x, g_tb_y, g_fly_x, g_fly_y, g_tip_x, g_tip_y; /* window positions (device px) */
static BOOL g_sidebar_on = TRUE, g_maxmode, g_fullscreen, g_exiting;
static UINT WM_SHELLHOOK, WM_TASKBARCREATED;
static BOOL g_demo;
static wchar_t g_shotdir[MAX_PATH];
static wchar_t g_dir[MAX_PATH];                 /* folder of LonghornShell.exe, with a trailing backslash */
static DWORD g_t0;
static HWINEVENTHOOK g_hook_show, g_hook_fg, g_hook_loc, g_hook_name, g_hook_objshow;
static HANDLE g_keyboard;
static DWORD g_keyboard_tid;
enum { KB_START=1, KB_SEARCH=2, KB_EXPLORER=4, KB_SETTINGS=8, KB_RUN=16, KB_SWITCHER=32 };
static volatile LONG g_shortcuts;

#define WM_APPBAR       (WM_APP + 10)
#define WM_APP_START    (WM_APP + 11)   /* toggle the Start menu (from the keyboard hook) */
#define WM_APP_REFRESH  (WM_APP + 12)
#define WM_APP_EXIT     (WM_APP + 14)
#define WM_APP_TRAYCMD  (WM_APP + 15)
#define WM_APP_EXPLORER (WM_APP + 16)   /* Win+E: open the Longhorn Explorer (from the keyboard hook) */
#define WM_APP_RELOAD   (WM_APP + 17)   /* Longhorn Settings changed a setting: read them again */
#define WM_APP_SETTINGS (WM_APP + 20)
#define WM_APP_SEARCH   (WM_APP + 18)   /* Win+S: the Start menu, ready to search */
#define WM_APP_RUN      (WM_APP + 21)   /* Win+R: Build 4074 Run dialog */
#define WM_APP_SWITCHER (WM_APP + 22)   /* Alt+Tab: Longhorn Glass 3D Switcher */
#define WM_APP_TASKMGR  (WM_APP + 23)   /* Ctrl+Shift+Esc: Build 4074 Task Manager */

#define T_TASKS     1
#define T_CLOCK     2
#define T_MAXMODE   3
#define T_HIDEWIN   4
#define T_HOVER     5
#define T_SLIDE     6
#define T_FEEDS     7
#define T_ANIM      8
#define T_TIP       9
#define T_SHOTS     10
#define T_PEEK      12
#define T_MENUSUB   13
#define T_TOAST     14
#define T_APPS      15   /* the list of programs for the Start menu, read once soon after logon */

static DWORD now_ms(void) { return GetTickCount() - g_t0; }

static void logf_(const wchar_t *fmt, ...)
{
    static wchar_t path[MAX_PATH];
    wchar_t buf[1024], line[1200];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 1000, fmt, ap);
    va_end(ap);
    buf[1000] = 0;
    SYSTEMTIME st;
    GetLocalTime(&st);
    _snwprintf(line, 1190, L"%02d:%02d:%02d.%03d %s\r\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, buf);
    line[1190] = 0;
    OutputDebugStringW(line);
    if (!path[0]) {
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
        if (!n || n >= MAX_PATH - 52) { GetTempPathW(MAX_PATH, path); wcscat(path, L"LonghornShell.log"); }
        else { wcscat(path, L"\\LonghornShellPortable"); CreateDirectoryW(path, NULL); wcscat(path, L"\\LonghornShell.log"); }
        DeleteFileW(path); /* one log per session */
    }
    HANDLE f = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    char u8[2400];
    int n = WideCharToMultiByte(CP_UTF8, 0, line, -1, u8, sizeof(u8), NULL, NULL);
    DWORD wr;
    if (n > 1) WriteFile(f, u8, (DWORD)(n - 1), &wr, NULL);
    CloseHandle(f);
}
#define LOG(...) logf_(__VA_ARGS__)

/* ---------------------------------------------------------------------------------------------------- settings */
/* Portable preferences are independent of the installed shell. */
#define REG_KEY L"Software\\NeXTELCAS\\LonghornShell"

static DWORD reg_dword(const wchar_t *name, DWORD def)
{
    DWORD v, cb = sizeof(v);
    if (g_demo || RegGetValueW(HKEY_CURRENT_USER, REG_KEY, name, RRF_RT_REG_DWORD, NULL, &v, &cb) != ERROR_SUCCESS)
        return def;
    return v;
}

static void reg_set_dword(const wchar_t *name, DWORD v)
{
    if (g_demo) return;
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) return;
    RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
}

static BOOL reg_str(const wchar_t *name, wchar_t *out, DWORD n, const wchar_t *def)
{
    DWORD cb = n * sizeof(wchar_t);
    if (!g_demo && RegGetValueW(HKEY_CURRENT_USER, REG_KEY, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, NULL, out, &cb) == ERROR_SUCCESS)
        return TRUE;
    wcsncpy(out, def ? def : L"", n - 1);
    out[n - 1] = 0;
    return FALSE;
}

static void reg_set_str(const wchar_t *name, const wchar_t *v)
{
    if (g_demo) return;
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) return;
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
}

static struct {
    BOOL sidebar, sidebar_top, frames, winkey, watermark, sounds, hide_win_taskbar, clock_seconds;
    BOOL tray_bar, time_bar, notifications, control_icon;
    wchar_t feed_url[512];
} cfg;

static void ui_language_load(void)
{
    DWORD zh=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_CHINESE, size=sizeof(zh);
    DWORD saved;
    if (RegGetValueW(HKEY_CURRENT_USER,REG_KEY,L"LanguageZH",RRF_RT_REG_DWORD,NULL,&saved,&size)==ERROR_SUCCESS)
        zh=saved;
    ui_zh=!!zh;
    wcscpy(g_ui_font,ui_zh?L"Microsoft YaHei UI":L"Segoe UI");
}

static void cfg_load(void)
{
    cfg.sidebar = reg_dword(L"Sidebar", 1);
    cfg.sidebar_top = reg_dword(L"SidebarOnTop", 1);
    cfg.frames = reg_dword(L"JadeFrames", 1);
    cfg.winkey = reg_dword(L"WindowsKeyOpensLonghornStart", 1);
    LONG keys = cfg.winkey ? KB_START : 0;
    if (cfg.winkey && (reg_dword(L"StartSearch", 1) || reg_dword(L"TaskbarSearch", 1))) keys |= KB_SEARCH;
    if (reg_dword(L"LonghornExplorer", 1)) keys |= KB_EXPLORER;
    if (reg_dword(L"LonghornSettings", 1)) keys |= KB_SETTINGS;
    if (reg_dword(L"LonghornRunDialog", 1)) keys |= KB_RUN;
    if (reg_dword(L"LonghornSwitcher", 1)) keys |= KB_SWITCHER;
    InterlockedExchange(&g_shortcuts, keys);
    cfg.watermark = reg_dword(L"Watermark", 1);
    cfg.sounds = reg_dword(L"Sounds", 1);
    cfg.hide_win_taskbar = reg_dword(L"HideWindowsTaskbar", 1);
    cfg.tray_bar = reg_dword(L"TrayOnTaskbar", 0);
    cfg.time_bar = reg_dword(L"ClockOnTaskbar", 0);
    cfg.notifications = reg_dword(L"NotificationCenter", 0);
    cfg.control_icon = reg_dword(L"ControlTrayIcon", 1);
    cfg.clock_seconds = reg_dword(L"ClockSeconds", 1);
    reg_str(L"FeedUrl", cfg.feed_url, 512, L"");
    g_sidebar_on = cfg.sidebar;
}

/* ---------------------------------------------------------------------------------------------------- helpers */
static BOOL file_exists(const wchar_t *p)
{
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static void str_copy(wchar_t *dst, const wchar_t *src, size_t n)
{
    if (!n) return;
    wcsncpy(dst, src ? src : L"", n - 1);
    dst[n - 1] = 0;
}

static BOOL pt_in(const RECT *r, int x, int y) { return x >= r->left && x < r->right && y >= r->top && y < r->bottom; }

static DWORD win_build_number(void)
{
    static DWORD cached;
    if (!cached) {
        wchar_t b[32] = {0};
        DWORD cb = sizeof(b);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                         L"CurrentBuild", RRF_RT_REG_SZ, NULL, b, &cb) == ERROR_SUCCESS)
            cached = (DWORD)_wtoi(b);
        if (!cached) cached = 19041;
    }
    return cached;
}

static BOOL is_win11(void) { return win_build_number() >= 22000; }

static UINT lh_dpi_system(void)
{
    typedef UINT (WINAPI *GetDpiForSystem_t)(void);
    static GetDpiForSystem_t fn;
    static BOOL looked;
    if (!looked) {
        looked = TRUE;
        HMODULE u = GetModuleHandleW(L"user32.dll");
        fn = u ? (GetDpiForSystem_t)(void *)GetProcAddress(u, "GetDpiForSystem") : NULL;
    }
    if (fn) return fn();
    HDC dc = GetDC(NULL);
    UINT dpi = dc ? (UINT)GetDeviceCaps(dc, LOGPIXELSY) : 96;
    if (dc) ReleaseDC(NULL, dc);
    return dpi ? dpi : 96;
}

static UINT lh_dpi_window(HWND h)
{
    typedef UINT (WINAPI *GetDpiForWindow_t)(HWND);
    static GetDpiForWindow_t fn;
    static BOOL looked;
    if (!looked) {
        looked = TRUE;
        HMODULE u = GetModuleHandleW(L"user32.dll");
        fn = u ? (GetDpiForWindow_t)(void *)GetProcAddress(u, "GetDpiForWindow") : NULL;
    }
    if (fn && h) {
        UINT dpi = fn(h);
        if (dpi) return dpi;
    }
    return lh_dpi_system();
}

static const wchar_t *pack_audio(const wchar_t *name);
static void play_sound(const wchar_t *name, BOOL wait)
{
    if (!cfg.sounds || g_demo || g_shotdir[0]) return;
    const wchar_t *custom=pack_audio(name);
    if (custom && PlaySoundW(custom,NULL,SND_FILENAME|SND_NODEFAULT|(wait?SND_SYNC:SND_ASYNC))) return;
    const wchar_t *event = !wcscmp(name, L"nav") ? L"Navigating" :
                           !wcscmp(name, L"menu") ? L"MenuPopup" :
                           !wcscmp(name, L"balloon") ? L"SystemNotification" : L"SystemAsterisk";
    PlaySoundW(event, NULL, SND_ALIAS | SND_NODEFAULT | (wait ? SND_SYNC : SND_ASYNC));
}

/* gives this process the right to bring a window to the front even when the input that led here went elsewhere */
static void force_foreground(HWND h)
{
    HWND fg = GetForegroundWindow();
    if (fg == h) return;
    DWORD fgt = fg ? GetWindowThreadProcessId(fg, NULL) : 0, me = GetCurrentThreadId();
    BOOL attached = fgt && fgt != me && AttachThreadInput(me, fgt, TRUE);
    INPUT in[2];
    memset(in, 0, sizeof(in));
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_MENU;
    in[1] = in[0];
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    if (!SetForegroundWindow(h)) { SendInput(2, in, sizeof(INPUT)); SetForegroundWindow(h); }
    BringWindowToTop(h);
    if (attached) AttachThreadInput(me, fgt, FALSE);
}

/* ShellExecute on a file, folder, URI or shell: path */
static BOOL launch(const wchar_t *file, const wchar_t *params)
{
    LOG(L"launch %s %s", file, params ? params : L"");
    if (g_demo) return TRUE;
    AllowSetForegroundWindow(ASFW_ANY);
    SHELLEXECUTEINFOW sei;
    memset(&sei, 0, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_FLAG_NO_UI;
    sei.lpFile = file;
    sei.lpParameters = params;
    sei.nShow = SW_SHOWNORMAL;
    BOOL ok = ShellExecuteExW(&sei);
    if (!ok) LOG(L"  failed: %lu", GetLastError());
    return ok;
}

/* tries each target until one starts ("msedge.exe", then "microsoft-edge:", ...) */
static BOOL launch_any(const wchar_t *const *targets, int n)
{
    for (int i = 0; i < n; i++) {
        if (!targets[i]) continue;
        if (g_demo) { LOG(L"launch %s", targets[i]); return TRUE; }
        SHELLEXECUTEINFOW sei;
        memset(&sei, 0, sizeof(sei));
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_FLAG_NO_UI;
        sei.lpFile = targets[i];
        sei.nShow = SW_SHOWNORMAL;
        AllowSetForegroundWindow(ASFW_ANY);
        if (ShellExecuteExW(&sei)) { LOG(L"launch %s", targets[i]); return TRUE; }
    }
    return FALSE;
}

/* runs this program again with a command line (/explorer, /cpl, /settings, /about) */
static BOOL lh_run(const wchar_t *args)
{
    wchar_t exe[MAX_PATH];
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if (!n || n>=MAX_PATH) return FALSE;
    return launch(exe,args);
}

static void open_control(void)
{
    lh_run(NULL);
}

/* folders open in the Longhorn Explorer (its own process), unless it was switched off (LonghornExplorer = 0) */
static void launch_explorer(const wchar_t *where)
{
    if (reg_dword(L"LonghornExplorer", 1)) {
        wchar_t a[1200], q[1100];
        str_copy(q, where && *where ? where : L"computer", 1050);
        size_t n = wcslen(q);
        if (n && q[n - 1] == L'\\') { q[n] = L'\\'; q[n + 1] = 0; }   /* "C:\\" so that the quote is not escaped */
        _snwprintf(a, 1200, L"/explorer \"%s\"", q);
        if (lh_run(a)) return;
    }
    launch(L"explorer.exe", where);
}

static BOOL enable_privilege(const wchar_t *name)
{
    HANDLE tok;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) return FALSE;
    TOKEN_PRIVILEGES tp;
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    BOOL ok = LookupPrivilegeValueW(NULL, name, &tp.Privileges[0].Luid) && AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL);
    CloseHandle(tok);
    return ok;
}

/* ---------------------------------------------------------------------------------------------------- the Windows 11 taskbar */
/* While the Longhorn shell runs, Explorer's taskbar is set to auto-hide (so it reserves no space) and hidden; the
   Windows Start menu, notifications and everything else keep working. Exiting the shell gives it back. */
static BOOL g_win_taskbar_hidden, g_peek;
static DWORD g_peek_until;

static HWND win_taskbar(void) { return FindWindowW(L"Shell_TrayWnd", NULL); }

static void win_taskbar_set_autohide(BOOL on)
{
    HWND tray = win_taskbar();
    if (!tray) return;
    APPBARDATA abd;
    memset(&abd, 0, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = tray;
    UINT state = (UINT)SHAppBarMessage(ABM_GETSTATE, &abd);
    if (on && !(state & ABS_AUTOHIDE)) {
        /* Remember auto-hide only until Exit restores the taskbar. */
        if (reg_dword(L"OriginalTaskbarState", 0xFFFF) == 0xFFFF) reg_set_dword(L"OriginalTaskbarState", state);
        abd.lParam = ABS_AUTOHIDE | (state & ABS_ALWAYSONTOP);
        SHAppBarMessage(ABM_SETSTATE, &abd);
    } else if (!on) {
        DWORD orig = reg_dword(L"OriginalTaskbarState", 0xFFFF);
        if (orig != 0xFFFF && !(orig & ABS_AUTOHIDE)) {
            abd.lParam = orig;
            SHAppBarMessage(ABM_SETSTATE, &abd);
            if (!(SHAppBarMessage(ABM_GETSTATE, &abd) & ABS_AUTOHIDE))
                RegDeleteKeyValueW(HKEY_CURRENT_USER, REG_KEY, L"OriginalTaskbarState");
        }
    }
}

static void win_taskbar_hide(BOOL hide)
{
    if (!cfg.hide_win_taskbar) hide = FALSE;
    HWND tray = win_taskbar();
    BOOL hide_sec = hide && reg_dword(L"MultiMonTaskbar", 1);
    for (HWND sec = FindWindowExW(NULL, NULL, L"Shell_SecondaryTrayWnd", NULL); sec;
         sec = FindWindowExW(NULL, sec, L"Shell_SecondaryTrayWnd", NULL)) {
        if (hide_sec) {
            if (IsWindowVisible(sec)) ShowWindow(sec, SW_HIDE);
        } else {
            ShowWindow(sec, SW_SHOW);
        }
    }
    if (!tray) return;
    if (hide) {
        win_taskbar_set_autohide(TRUE);
        if (IsWindowVisible(tray)) ShowWindow(tray, SW_HIDE);
        g_win_taskbar_hidden = TRUE;
    } else {
        win_taskbar_set_autohide(FALSE);
        ShowWindow(tray, SW_SHOW);
        g_win_taskbar_hidden = FALSE;
    }
}

/* The Windows 11 Start menu. With "Windows Key Opens This Start Menu" on, it should only appear when it is asked for:
   "Open Windows 11 Start", the Windows taskbar shown for a while (g_peek), or a taskbar on another screen. Otherwise
   the Longhorn desktop takes it away: at sign-in, when Windows opens it by itself, it just closes it; later it puts
   the Longhorn Start menu in its place. That later case is mostly the Windows key pressed while an elevated window
   is in front: Windows then keeps the key from the keyboard hook of a normal process like this one (kb_hook). */
static BOOL g_logon_start, g_winstart_asked, g_self_elevated;
static DWORD g_winstart_asked_at;

/* the window belongs to a process with this file name */
static BOOL window_of(HWND h, const wchar_t *exe)
{
    if (!h) return FALSE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    if (!p) return FALSE;
    wchar_t path[MAX_PATH];
    DWORD n = MAX_PATH;
    BOOL ok = QueryFullProcessImageNameW(p, 0, path, &n);
    CloseHandle(p);
    const wchar_t *b = ok ? wcsrchr(path, L'\\') : NULL;
    return b && !_wcsicmp(b + 1, exe);
}

/* The Windows 11 Start menu, if it is open. Its window stays there, cloaked, while it is closed. With Start open the
   window in front is that of its search box, which belongs to SearchHost.exe; Windows Search alone (Win+S) is
   SearchHost.exe too, but then Start's own window stays cloaked. (EnumWindows leaves out the windows of Store apps,
   these among them; FindWindowEx does not.) */
static HWND windows_start_open(HWND fg)
{
    BOOL old_win10 = win_build_number() < 18362;
    BOOL match = window_of(fg, L"StartMenuExperienceHost.exe") || window_of(fg, L"SearchHost.exe") ||
                 (old_win10 && window_of(fg, L"ShellExperienceHost.exe")) ||
                 (!is_win11() && (window_of(fg, L"SearchApp.exe") || window_of(fg, L"SearchUI.exe")));
    if (!match) return NULL;
    for (HWND h = FindWindowExW(NULL, NULL, L"Windows.UI.Core.CoreWindow", NULL); h;
         h = FindWindowExW(NULL, h, L"Windows.UI.Core.CoreWindow", NULL)) {
        DWORD cloaked = 0;
        if (!IsWindowVisible(h)) continue;
        if (SUCCEEDED(DwmGetWindowAttribute(h, 14 /* DWMWA_CLOAKED */, &cloaked, sizeof(cloaked))) && cloaked) continue;
        if (window_of(h, L"StartMenuExperienceHost.exe") ||
            (old_win10 && window_of(h, L"ShellExperienceHost.exe"))) return h;
    }
    return NULL;
}

/* the window in front belongs to a process this one cannot send keys to (elevated, or another user's) */
static BOOL fg_is_elevated(void)
{
    if (g_self_elevated) return FALSE;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (!fg) return FALSE;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == GetCurrentProcessId()) return FALSE;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return TRUE;
    BOOL elevated = TRUE;   /* the token of an elevated process is closed to a normal one */
    HANDLE t = NULL;
    if (OpenProcessToken(p, TOKEN_QUERY, &t)) {
        TOKEN_ELEVATION e;
        DWORD n = 0;
        elevated = GetTokenInformation(t, TokenElevation, &e, sizeof(e), &n) && e.TokenIsElevated;
        CloseHandle(t);
    }
    CloseHandle(p);
    return elevated;
}

static BOOL self_is_elevated(void)
{
    HANDLE t = NULL;
    BOOL elevated = FALSE;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) {
        TOKEN_ELEVATION e;
        DWORD n = 0;
        elevated = GetTokenInformation(t, TokenElevation, &e, sizeof(e), &n) && e.TokenIsElevated;
        CloseHandle(t);
    }
    return elevated;
}

static void winstart_check(HWND fg)
{
    if (!cfg.winkey || !cfg.hide_win_taskbar || g_demo || g_peek || !fg) return;
    DWORD now = GetTickCount();
    if (g_winstart_asked && now - g_winstart_asked_at < 20000) return;
    HWND start = windows_start_open(fg);
    if (!start) return;
    POINT origin = { 0, 0 };
    if (MonitorFromWindow(start, MONITOR_DEFAULTTONEAREST) != MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY)) return;
    BOOL at_signin = g_logon_start && now - g_t0 < 180000;
    INPUT in[2];
    memset(in, 0, sizeof(in));
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = VK_ESCAPE;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
    LOG(L"closed the Windows Start menu%s", at_signin ? L" that opened by itself at sign-in" : L": the Longhorn one instead");
    if (!at_signin) PostMessageW(g_tb, WM_APP_START, 0, 0);
}

/* "Show Windows notification area": lets the Windows taskbar come up for a while (its tray icons, quick settings) */
static void apply_layout(void);
static void win_taskbar_peek(void)
{
    HWND tray = win_taskbar();
    if (!tray) return;
    if (!cfg.hide_win_taskbar) { force_foreground(tray); return; }
    g_peek = TRUE;
    ShowWindow(g_tb, SW_HIDE);
    g_peek_until = GetTickCount() + 20000;
    APPBARDATA abd;
    memset(&abd, 0, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = tray;
    abd.lParam = ABS_ALWAYSONTOP;
    SHAppBarMessage(ABM_SETSTATE, &abd);
    ShowWindow(tray, SW_SHOW);
    SetWindowPos(tray, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    apply_layout();
    force_foreground(tray);
    SetTimer(g_tb, T_PEEK, 500, NULL);
}

static void win_taskbar_peek_tick(void)
{
    HWND tray = win_taskbar();
    POINT pt;
    GetCursorPos(&pt);
    RECT r = { 0, 0, 0, 0 };
    if (tray) GetWindowRect(tray, &r);
    BOOL inside = tray && pt_in(&r, pt.x, pt.y);
    HWND fg = GetForegroundWindow();
    BOOL tray_ui = tray && fg && fg != tray && GetAncestor(fg, GA_ROOTOWNER) == tray;
    if ((inside || tray_ui) && (LONG)(g_peek_until - GetTickCount()) < 2500) g_peek_until = GetTickCount() + 2500;
    if ((LONG)(GetTickCount() - g_peek_until) > 0) {
        KillTimer(g_tb, T_PEEK);
        g_peek = FALSE;
        win_taskbar_hide(TRUE);
        apply_layout();
    }
}

/* ---------------------------------------------------------------------------------------------------- app bars */
static void appbar_new(HWND h)
{
    APPBARDATA abd;
    memset(&abd, 0, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = h;
    abd.uCallbackMessage = WM_APPBAR;
    SHAppBarMessage(ABM_NEW, &abd);
}

static void appbar_remove(HWND h)
{
    APPBARDATA abd;
    memset(&abd, 0, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = h;
    SHAppBarMessage(ABM_REMOVE, &abd);
}

/* asks Windows for room at an edge; returns the rectangle the bar may use */
static RECT appbar_place(HWND h, UINT edge, RECT want)
{
    APPBARDATA abd;
    memset(&abd, 0, sizeof(abd));
    abd.cbSize = sizeof(abd);
    abd.hWnd = h;
    abd.uEdge = edge;
    abd.rc = want;
    int thick = edge == ABE_BOTTOM || edge == ABE_TOP ? want.bottom - want.top : want.right - want.left;
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    if (edge == ABE_BOTTOM) abd.rc.top = abd.rc.bottom - thick;
    else if (edge == ABE_TOP) abd.rc.bottom = abd.rc.top + thick;
    else if (edge == ABE_RIGHT) abd.rc.left = abd.rc.right - thick;
    else if (edge == ABE_LEFT) abd.rc.right = abd.rc.left + thick;
    SHAppBarMessage(ABM_SETPOS, &abd);
    if (edge == ABE_BOTTOM) abd.rc.top = abd.rc.bottom - thick;
    else if (edge == ABE_TOP) abd.rc.bottom = abd.rc.top + thick;
    else if (edge == ABE_RIGHT) abd.rc.left = abd.rc.right - thick;
    else if (edge == ABE_LEFT) abd.rc.right = abd.rc.left + thick;
    return abd.rc;
}

/* ---------------------------------------------------------------------------------------------------- Jade frames */
/* Build 4074 draws milky glass frames that turn black while the window is maximized. Windows 11 lets any program give
   a window its own caption, border and title colours, so every top-level window gets the Jade tones (apps that draw
   their own title bar keep theirs). Nothing is patched: the colours live as long as the window. */
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif
#define DWMWCP_ROUNDSMALL 3

typedef struct { HWND h; DWORD pid; int state; DWORD original[4]; } TintEntry;
static const DWORD tint_attrs[] = { DWMWA_WINDOW_CORNER_PREFERENCE, DWMWA_CAPTION_COLOR, DWMWA_TEXT_COLOR, DWMWA_BORDER_COLOR };
static HWND g_last_active;
static TintEntry g_tinted[256];
static int g_ntinted;

static void frame_tint(HWND h)
{
    if (!is_win11() || !cfg.frames || !h || !IsWindow(h)) return;
    LONG style = GetWindowLongW(h, GWL_STYLE);
    if ((style & WS_CAPTION) != WS_CAPTION || (style & WS_CHILD)) return;
    if (h == g_tb || h == g_sm || h == g_sb) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid || pid == GetCurrentProcessId()) return;
    int state = IsZoomed(h) ? 2 : h == GetForegroundWindow();
    TintEntry *entry = NULL;
    for (int i = 0; i < g_ntinted; ++i) {
        if (g_tinted[i].h == h && g_tinted[i].pid == pid) { entry = &g_tinted[i]; break; }
    }
    if (entry && entry->state == state) return;
    if (!entry) {
        if (g_ntinted < (int)ARRAYSIZE(g_tinted)) entry = &g_tinted[g_ntinted++];
        else for (int i = 0; i < g_ntinted; ++i) {
            DWORD owner = 0;
            GetWindowThreadProcessId(g_tinted[i].h, &owner);
            if (owner != g_tinted[i].pid) { entry = &g_tinted[i]; break; }
        }
        if (!entry) return;
        entry->h = h;
        entry->pid = pid;
        for (int i = 0; i < 4; ++i) {
            DWORD orig;
            entry->original[i] = SUCCEEDED(DwmGetWindowAttribute(h,tint_attrs[i],&orig,sizeof(orig))) ?
                                 orig : (i ? 0xFFFFFFFF : 0);
        }
    }
    entry->state = state;
    /* Inactive pearl, focused Jade and the dark maximized frame. */
    static const DWORD palette[][4] = {
        { DWMWCP_ROUNDSMALL, RGB(222,229,233), RGB(60,75,89), RGB(132,151,163) },
        { DWMWCP_ROUNDSMALL, RGB(188,220,228), RGB(4,5,62), RGB(53,102,117) },
        { DWMWCP_ROUNDSMALL, RGB(10,10,10), RGB(255,255,255), RGB(0,0,0) }
    };
    for (int i = 0; i < 4; ++i) DwmSetWindowAttribute(h,tint_attrs[i],&palette[state][i],sizeof(DWORD));
}

static void frames_untint_all(void)
{
    if (!is_win11()) { g_last_active = NULL; g_ntinted = 0; return; }
    for (int i = 0; i < g_ntinted; ++i) {
        TintEntry *entry = &g_tinted[i];
        DWORD pid = 0;
        GetWindowThreadProcessId(entry->h, &pid);
        if (pid != entry->pid) continue;
        for (int j = 0; j < 4; ++j) DwmSetWindowAttribute(entry->h,tint_attrs[j],&entry->original[j],sizeof(DWORD));
    }
    g_last_active = NULL;
    g_ntinted = 0;
}

static BOOL CALLBACK tint_enum(HWND h, LPARAM lp) { (void)lp; if (IsWindowVisible(h)) frame_tint(h); return TRUE; }

/* ---------------------------------------------------------------------------------------------------- the Windows key */
/* Pressing and releasing the Windows key alone opens the Longhorn Start menu. The key still reaches Windows, so
   Win+E, Win+R, Win+L and the rest work; a harmless unassigned key (0xE8) is slipped in before the key comes up,
   which is how Windows learns that the key was part of a combination and leaves its own Start menu closed. */
static BOOL kb_pressed(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

/* Only the keyboard thread touches the held-key state. Accept remapped E/I
   (including the on-screen keyboard). Leave other synthetic shortcuts alone. */
static LRESULT CALLBACK kb_hook(int code, WPARAM wp, LPARAM lp)
{
    static unsigned held, physical_win;
    static BOOL combo;
    if (code != HC_ACTION) return CallNextHookEx(NULL, code, wp, lp);
    const KBDLLHOOKSTRUCT *k = (const KBDLLHOOKSTRUCT *)lp;
    DWORD vk = k->vkCode;
    BOOL down = !(k->flags & LLKHF_UP), synthetic = (k->flags & LLKHF_INJECTED) != 0;
    unsigned win = vk == VK_LWIN ? 1 : vk == VK_RWIN ? 2 : 0;
    unsigned bit = vk == 'E' ? KB_EXPLORER : vk == 'I' ? KB_SETTINGS : vk == 'S' ? KB_SEARCH : vk == 'R' ? KB_RUN : 0;
    LONG keys = InterlockedCompareExchange(&g_shortcuts, 0, 0);
    if (win && !synthetic) {
        if (down) {
            if (!physical_win) combo = FALSE;
            physical_win |= win;
        } else {
            BOOL alone = (keys & KB_START) && physical_win == win && !combo;
            physical_win &= ~win;
            if (alone && !fg_is_elevated()) {
                INPUT in[3] = {0};
                in[0].type = in[1].type = in[2].type = INPUT_KEYBOARD;
                in[0].ki.wVk = in[1].ki.wVk = 0xE8;
                in[1].ki.dwFlags = KEYEVENTF_KEYUP;
                in[2].ki.wVk = (WORD)vk;
                in[2].ki.dwFlags = KEYEVENTF_KEYUP | KEYEVENTF_EXTENDEDKEY;
                if (SendInput(3, in, sizeof(INPUT)) == 3) {
                    PostMessageW(g_tb, WM_APP_START, 0, 0);
                    return 1;
                }
            }
        }
    } else if (!win) {
        if (down && physical_win) combo = TRUE;
        if (held & bit) {
            if (!down) { held &= ~bit; return 1; }
            if (kb_pressed(VK_LWIN) || kb_pressed(VK_RWIN)) return 1;
            /* A secure desktop transition can consume the key-up. Never
               swallow ordinary typing after focus returns. */
            held &= ~bit;
        }
        /* Alt+Tab: Longhorn 4074 Glass 3D Window Switcher */
        if (!synthetic && down && vk == VK_TAB && (k->flags & LLKHF_ALTDOWN) &&
            !kb_pressed(VK_CONTROL) && !kb_pressed(VK_LWIN) && !kb_pressed(VK_RWIN) && (keys & KB_SWITCHER)) {
            if (PostMessageW(g_tb, WM_APP_SWITCHER, kb_pressed(VK_SHIFT) ? 1 : 0, 0))
                return 1;
        }
        /* Ctrl+Shift+Esc: Build 4074 Jade Task Manager */
        if (!synthetic && down && vk == VK_ESCAPE && kb_pressed(VK_CONTROL) && kb_pressed(VK_SHIFT) &&
            !kb_pressed(VK_MENU) && !kb_pressed(VK_LWIN) && !kb_pressed(VK_RWIN)) {
            if (PostMessageW(g_tb, WM_APP_TASKMGR, 0, 0))
                return 1;
        }
        if (down && ((bit & keys) || vk == VK_ESCAPE) && !kb_pressed(VK_MENU) && !kb_pressed(VK_SHIFT)) {
            BOOL windows = kb_pressed(VK_LWIN) || kb_pressed(VK_RWIN);
            BOOL ctrl = kb_pressed(VK_CONTROL);
            if (windows && !ctrl && (bit & keys) && (!synthetic || bit != KB_SEARCH)) {
                UINT msg = bit == KB_EXPLORER ? WM_APP_EXPLORER : bit == KB_SETTINGS ? WM_APP_SETTINGS : bit == KB_RUN ? WM_APP_RUN : WM_APP_SEARCH;
                if (PostMessageW(g_tb, msg, 0, 0)) {
                    held |= bit;
                    INPUT in[2] = {0};
                    in[0].type = in[1].type = INPUT_KEYBOARD;
                    in[0].ki.wVk = in[1].ki.wVk = 0xE8;
                    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
                    SendInput(2, in, sizeof(INPUT));
                    return 1;
                }
            } else if (!synthetic && vk == VK_ESCAPE && ctrl && !windows && (keys & KB_START)) {
                PostMessageW(g_tb, WM_APP_START, 0, 0);
                return 1;
            }
        }
    }
    return CallNextHookEx(NULL, code, wp, lp);
}

/* Shell enumeration, thumbnail I/O and menus can block the UI longer than
   LowLevelHooksTimeout. Keep this queue independent of all desktop work. */
static DWORD WINAPI keyboard_loop(void *unused)
{
    (void)unused;
    MSG msg;
    PeekMessageW(&msg, NULL, 0, 0, PM_NOREMOVE);
    HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, kb_hook, g_inst, 0);
    if (!hook) { LOG(L"keyboard hook failed: %lu", GetLastError()); return 1; }
    while (GetMessageW(&msg, NULL, 0, 0) > 0) DispatchMessageW(&msg);
    UnhookWindowsHookEx(hook);
    return 0;
}

static void keyboard_stop(void)
{
    if (!g_keyboard) return;
    PostThreadMessageW(g_keyboard_tid, WM_QUIT, 0, 0);
    WaitForSingleObject(g_keyboard, 500);
    CloseHandle(g_keyboard);
    g_keyboard = NULL;
}
