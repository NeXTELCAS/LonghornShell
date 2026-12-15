/*
 * menu.c - 4074 Jade menus: light grey, a dark hairline border, navy text, pale blue hot item, etched separators and
 * a 22 px icon gutter (longhorn.css .menu). Used for All Programs (built from the Start Menu folders and the packaged
 * apps of shell:AppsFolder), Recent Items, the turn-off menu and every context menu of the shell.
 * Part of LonghornShell.exe; included by main.c.
 */

#define MI_SEP      1
#define MI_DISABLED 2
#define MI_BOLD     4
#define MI_CHECK    8

#define MK_STATIC   0
#define MK_FOLDER   1   /* filled from Start Menu folders when first opened */
#define MK_ROOT     2   /* All Programs: folders + packaged apps */
#define MK_RECENT   3   /* Recent Items */

typedef struct MenuDef MenuDef;
typedef struct {
    wchar_t text[96];
    int id, flags;
    Img icon;
    BOOL icon_tried;
    wchar_t *path;          /* file to open; "app:<AUMID>" for a packaged app */
    MenuDef *sub;
} MenuItem;

struct MenuDef {
    MenuItem *items;
    int n, cap;
    BOOL icons;
    int kind;
    wchar_t dirs[2][MAX_PATH];
    int ndirs;
    BOOL built;
    int minw;               /* logical px */
    BOOL prefix;            /* "&File": draw the access key underlined */
    int menubar_x0, menubar_x1; /* menubar menus: the opening item's span on screen, for the gap in the border */
};

static Img g_ico_folder, g_ico_app;

static MenuDef *menu_new(int kind, BOOL icons)
{
    MenuDef *m = (MenuDef *)calloc(1, sizeof(MenuDef));
    if (m) { m->kind = kind; m->icons = icons; m->built = kind == MK_STATIC; }
    return m;
}

static MenuItem *menu_add(MenuDef *m, const wchar_t *text, int id, int flags)
{
    if (!m) return NULL;
    if (m->n == m->cap) {
        int cap = m->cap ? m->cap * 2 : 16;
        MenuItem *p = (MenuItem *)realloc(m->items, (size_t)cap * sizeof(MenuItem));
        if (!p) return NULL;
        m->items = p;
        m->cap = cap;
    }
    MenuItem *it = &m->items[m->n++];
    memset(it, 0, sizeof(*it));
    str_copy(it->text, text ? text : L"", 96);
    it->id = id;
    it->flags = flags;
    return it;
}

static void menu_sep(MenuDef *m) { menu_add(m, L"", 0, MI_SEP); }

static void menu_free(MenuDef *m)
{
    if (!m) return;
    for (int i = 0; i < m->n; i++) {
        img_free(&m->items[i].icon);
        free(m->items[i].path);
        menu_free(m->items[i].sub);
    }
    free(m->items);
    free(m);
}

static void menu_clear(MenuDef *m)
{
    for (int i = 0; i < m->n; i++) {
        img_free(&m->items[i].icon);
        free(m->items[i].path);
        menu_free(m->items[i].sub);
    }
    m->n = 0;
    m->built = FALSE;
}

/* ---------------------------------------------------------------------------------------------------- All Programs */
static int item_cmp(const void *a, const void *b) { return _wcsicmp(((const MenuItem *)a)->text, ((const MenuItem *)b)->text); }

static BOOL menu_has_text(MenuDef *m, const wchar_t *t, BOOL folders)
{
    for (int i = 0; i < m->n; i++)
        if (!(m->items[i].flags & MI_SEP) && (m->items[i].sub != NULL) == folders && !_wcsicmp(m->items[i].text, t)) return TRUE;
    return FALSE;
}

static void folder_scan(MenuDef *m, MenuDef *files, MenuDef *folders)
{
    for (int d = 0; d < m->ndirs; d++) {
        wchar_t pat[MAX_PATH];
        _snwprintf(pat, MAX_PATH, L"%s\\*", m->dirs[d]);
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (fd.cFileName[0] == L'.') continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) continue;
            wchar_t full[MAX_PATH];
            _snwprintf(full, MAX_PATH, L"%s\\%s", m->dirs[d], fd.cFileName);
            full[MAX_PATH - 1] = 0;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                /* merge folders of the same name from the machine and the user Start Menu */
                MenuItem *ex = NULL;
                for (int i = 0; i < folders->n; i++) if (!_wcsicmp(folders->items[i].text, fd.cFileName)) ex = &folders->items[i];
                if (ex) {
                    if (ex->sub->ndirs < 2) str_copy(ex->sub->dirs[ex->sub->ndirs++], full, MAX_PATH);
                } else {
                    MenuItem *it = menu_add(folders, fd.cFileName, 0, 0);
                    if (!it) continue;
                    it->sub = menu_new(MK_FOLDER, TRUE);
                    if (it->sub) { str_copy(it->sub->dirs[0], full, MAX_PATH); it->sub->ndirs = 1; it->sub->minw = 160; }
                }
            } else {
                const wchar_t *ext = wcsrchr(fd.cFileName, L'.');
                if (!ext || !(!_wcsicmp(ext, L".lnk") || !_wcsicmp(ext, L".url") || !_wcsicmp(ext, L".exe") || !_wcsicmp(ext, L".appref-ms") ||
                              !_wcsicmp(ext, L".website") || !_wcsicmp(ext, L".msc"))) continue;
                if (!_wcsicmp(fd.cFileName, L"desktop.ini")) continue;
                wchar_t name[96];
                str_copy(name, fd.cFileName, 96);
                wchar_t *dot = wcsrchr(name, L'.');
                if (dot) *dot = 0;
                if (menu_has_text(files, name, FALSE)) continue;
                MenuItem *it = menu_add(files, name, 0, 0);
                if (it) it->path = _wcsdup(full);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
}

/* the packaged apps (Settings, Calculator, Photos, Store, Terminal...) live in shell:AppsFolder, not in the folders */
static void apps_scan(MenuDef *files)
{
    IShellItem *folder = NULL;
    if (FAILED(SHCreateItemFromParsingName(L"shell:AppsFolder", NULL, &IID_IShellItem, (void **)&folder)) || !folder) return;
    IEnumShellItems *en = NULL;
    if (SUCCEEDED(IShellItem_BindToHandler(folder, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&en)) && en) {
        IShellItem *it = NULL;
        ULONG got = 0;
        int count = 0;
        while (count < 400 && IEnumShellItems_Next(en, 1, &it, &got) == S_OK && it) {
            LPWSTR name = NULL, parse = NULL;
            IShellItem_GetDisplayName(it, SIGDN_NORMALDISPLAY, &name);
            IShellItem_GetDisplayName(it, SIGDN_PARENTRELATIVEPARSING, &parse);
            if (name && parse && wcschr(parse, L'!') && !menu_has_text(files, name, FALSE)) {
                MenuItem *mi = menu_add(files, name, 0, 0);
                if (mi) {
                    size_t n = wcslen(parse) + 8;
                    mi->path = (wchar_t *)malloc(n * sizeof(wchar_t));
                    if (mi->path) _snwprintf(mi->path, n, L"app:%s", parse);
                }
            }
            if (name) CoTaskMemFree(name);
            if (parse) CoTaskMemFree(parse);
            IShellItem_Release(it);
            it = NULL;
            count++;
        }
        IEnumShellItems_Release(en);
    }
    IShellItem_Release(folder);
}

static void recent_scan(MenuDef *m)
{
    wchar_t dir[MAX_PATH];
    if (!GetEnvironmentVariableW(L"APPDATA", dir, MAX_PATH)) return;
    wcscat(dir, L"\\Microsoft\\Windows\\Recent");
    typedef struct { FILETIME t; wchar_t name[MAX_PATH]; } Rec;
    Rec *list = (Rec *)calloc(200, sizeof(Rec));
    if (!list) return;
    int n = 0;
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s\\*.lnk", dir);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (n < 200 && !(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { list[n].t = fd.ftLastWriteTime; str_copy(list[n].name, fd.cFileName, MAX_PATH); n++; }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && CompareFileTime(&list[j].t, &list[j - 1].t) > 0; j--) { Rec t = list[j]; list[j] = list[j - 1]; list[j - 1] = t; }
    int shown = 0;
    for (int i = 0; i < n && shown < 15; i++) {
        wchar_t text[96], full[MAX_PATH];
        str_copy(text, list[i].name, 96);
        wchar_t *dot = wcsrchr(text, L'.');
        if (dot) *dot = 0;
        _snwprintf(full, MAX_PATH, L"%s\\%s", dir, list[i].name);
        MenuItem *it = menu_add(m, text, 0, 0);
        if (it) it->path = _wcsdup(full);
        shown++;
    }
    if (!shown) menu_add(m, tr(L"(Empty)"), 0, MI_DISABLED);
    free(list);
}

static void menu_build(MenuDef *m)
{
    if (m->built) return;
    m->built = TRUE;
    if (m->kind == MK_RECENT) { recent_scan(m); return; }
    MenuDef *files = menu_new(MK_STATIC, TRUE), *folders = menu_new(MK_STATIC, TRUE);
    if (!files || !folders) { menu_free(files); menu_free(folders); return; }
    if (m->kind == MK_ROOT) {
        wchar_t p[MAX_PATH];
        m->ndirs = 0;
        if (SHGetFolderPathW(NULL, CSIDL_COMMON_PROGRAMS, NULL, 0, p) == S_OK) str_copy(m->dirs[m->ndirs++], p, MAX_PATH);
        if (SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, 0, p) == S_OK) str_copy(m->dirs[m->ndirs++], p, MAX_PATH);
    }
    folder_scan(m, files, folders);
    if (m->kind == MK_ROOT && !g_demo) apps_scan(files);
    qsort(files->items, (size_t)files->n, sizeof(MenuItem), item_cmp);
    qsort(folders->items, (size_t)folders->n, sizeof(MenuItem), item_cmp);
    /* 4074: programs first, then the folders (Accessories, Games, Startup...); inside a folder, folders first */
    MenuDef *first = m->kind == MK_ROOT ? files : folders, *second = m->kind == MK_ROOT ? folders : files;
    for (int pass = 0; pass < 2; pass++) {
        MenuDef *src = pass ? second : first;
        if (pass && src->n && m->n) menu_sep(m);
        for (int i = 0; i < src->n; i++) {
            MenuItem *it = menu_add(m, src->items[i].text, 0, 0);
            if (!it) continue;
            it->path = src->items[i].path;
            it->sub = src->items[i].sub;
            src->items[i].path = NULL;
            src->items[i].sub = NULL;
        }
    }
    if (!m->n) menu_add(m, tr(L"(Empty)"), 0, MI_DISABLED);
    free(files->items);
    free(files);
    free(folders->items);
    free(folders);
}

static void item_icon(MenuItem *it)
{
    if (it->icon_tried) return;
    it->icon_tried = TRUE;
    int sz = S(16);
    if (it->sub) return; /* folders use g_ico_folder */
    if (!it->path) return;
    SHFILEINFOW sfi;
    memset(&sfi, 0, sizeof(sfi));
    if (!wcsncmp(it->path, L"app:", 4)) {
        wchar_t parse[600];
        _snwprintf(parse, 600, L"shell:AppsFolder\\%s", it->path + 4);
        PIDLIST_ABSOLUTE pidl = NULL;
        if (SUCCEEDED(SHParseDisplayName(parse, NULL, &pidl, 0, NULL)) && pidl) {
            if (SHGetFileInfoW((LPCWSTR)pidl, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_ICON | (sz > 20 ? 0 : SHGFI_SMALLICON)) && sfi.hIcon) {
                icon_to_img(sfi.hIcon, sz, &it->icon);
                DestroyIcon(sfi.hIcon);
            }
            CoTaskMemFree(pidl);
        }
        return;
    }
    if (SHGetFileInfoW(it->path, 0, &sfi, sizeof(sfi), SHGFI_ICON | (sz > 20 ? 0 : SHGFI_SMALLICON)) && sfi.hIcon) {
        icon_to_img(sfi.hIcon, sz, &it->icon);
        DestroyIcon(sfi.hIcon);
    }
}

static void item_open(MenuItem *it)
{
    if (!it || !it->path) return;
    if (!wcsncmp(it->path, L"app:", 4)) {
        wchar_t arg[600];
        _snwprintf(arg, 600, L"shell:AppsFolder\\%s", it->path + 4);
        launch(L"explorer.exe", arg);
    } else launch(it->path, NULL);
}

/* ---------------------------------------------------------------------------------------------------- menu windows */
typedef struct {
    HWND h;
    MenuDef *def;
    int x, y, w, hgt;          /* window rect (device px), including the shadow margin */
    int hot, sub_from;         /* hot item; item whose submenu is open (-1) */
    RECT *rc;                  /* item rects (device px, window coordinates) */
    Canvas cv;
} MenuWin;

static MenuWin g_mw[8];
static int g_nmw;
static void (*g_menu_cb)(int id, MenuItem *it);
static HHOOK g_mhook;
static HWND g_menu_owner;
static int g_sub_pending = -1, g_sub_level = -1;

#define MENU_PAD 2
#define MENU_SHADOW_R 4
#define MENU_SHADOW_B 5

static int menu_item_h(const MenuDef *m, const MenuItem *it)
{
    if (it->flags & MI_SEP) return S(8);
    return S(m->icons ? 25 : 22);
}

static void menu_paint(int level);
static void menu_close_from(int level);

static LRESULT CALLBACK menu_mouse_hook(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && (wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN || wp == WM_MBUTTONDOWN || wp == WM_NCLBUTTONDOWN)) {
        MSLLHOOKSTRUCT *m = (MSLLHOOKSTRUCT *)lp;
        BOOL inside = FALSE;
        for (int i = 0; i < g_nmw; i++) {
            RECT r = { g_mw[i].x, g_mw[i].y, g_mw[i].x + g_mw[i].w - S(MENU_SHADOW_R), g_mw[i].y + g_mw[i].hgt - S(MENU_SHADOW_B) };
            if (pt_in(&r, m->pt.x, m->pt.y)) inside = TRUE;
        }
        if (!inside) PostMessageW(g_tb, WM_APP + 30, 0, 0); /* close all menus */
    }
    return CallNextHookEx(g_mhook, code, wp, lp);
}

static void menu_layout(MenuWin *mw, int ax, int ay, BOOL up, BOOL left_of)
{
    MenuDef *m = mw->def;
    HFONT f = font(12, FW_NORMAL), fb = font(12, FW_BOLD);
    int gutter = S(m->icons ? 26 : 19), right = S(12 + 12);
    int tw = 0, kw = 0;
    for (int i = 0; i < m->n; i++) {
        if (m->items[i].flags & MI_SEP) continue;
        wchar_t label[96];
        str_copy(label, m->items[i].text, 96);
        wchar_t *tab = wcschr(label, L'\t');
        if (tab) {
            *tab = 0;
            SIZE ks = text_measure(f, tab + 1, 0, DT_SINGLELINE);
            if (ks.cx > kw) kw = ks.cx;
        }
        SIZE sz = text_measure(m->items[i].flags & MI_BOLD ? fb : f, label, 0, DT_SINGLELINE | (m->prefix ? TF_PREFIX : 0));
        if (sz.cx > tw) tw = sz.cx;
    }
    if (kw) tw += kw + S(24);
    int colw = S(2) + gutter + tw + right;
    if (colw < S(m->minw ? m->minw : 140)) colw = S(m->minw ? m->minw : 140);
    if (colw > S(420)) colw = S(420);
    RECT mon = { 0, 0, g_scr_w, g_scr_h };
    POINT apt = { ax, ay };
    HMONITOR hm = MonitorFromPoint(apt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(mi) };
    if (hm && GetMonitorInfoW(hm, &mi)) mon = mi.rcMonitor;
    int maxh = (mon.bottom - mon.top) - S(4) - 2 * S(MENU_PAD) - 2;
    free(mw->rc);
    mw->rc = (RECT *)calloc((size_t)(m->n ? m->n : 1), sizeof(RECT));
    int x = S(MENU_PAD) + 1, y = S(MENU_PAD) + 1, cols = 1, colh = 0, maxy = 0;
    for (int i = 0; i < m->n; i++) {
        int h = menu_item_h(m, &m->items[i]);
        if (y + h > maxh && y > S(MENU_PAD) + 1) { x += colw; y = S(MENU_PAD) + 1; cols++; }
        if ((m->items[i].flags & MI_SEP) && y == S(MENU_PAD) + 1 && cols > 1) h = 0; /* no separator at the top of a column */
        mw->rc[i].left = x;
        mw->rc[i].top = y;
        mw->rc[i].right = x + colw;
        mw->rc[i].bottom = y + h;
        y += h;
        if (y > maxy) maxy = y;
        if (y > colh) colh = y;
    }
    int w = cols * colw + 2 * (S(MENU_PAD) + 1), h = maxy + S(MENU_PAD) + 1;
    mw->w = w + S(MENU_SHADOW_R);
    mw->hgt = h + S(MENU_SHADOW_B);
    int x0 = left_of ? ax - w : ax, y0 = up ? ay - h : ay;
    if (x0 + w > mon.right) x0 = left_of ? mon.right - w : ax - w;
    if (x0 < mon.left) x0 = mon.left;
    if (y0 + h > mon.bottom) y0 = mon.bottom - h;
    if (y0 < mon.top) y0 = mon.top;
    mw->x = x0;
    mw->y = y0;
}

static LRESULT CALLBACK menu_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp);

static void menu_open_level(int level, MenuDef *m, int ax, int ay, BOOL up, BOOL left_of)
{
    if (level >= 8 || !m) return;
    menu_close_from(level);
    menu_build(m);
    MenuWin *mw = &g_mw[level];
    memset(mw, 0, sizeof(*mw));
    mw->def = m;
    mw->hot = -1;
    mw->sub_from = -1;
    menu_layout(mw, ax, ay, up, left_of);
    mw->h = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE, L"LonghornMenu", L"", WS_POPUP,
                            mw->x, mw->y, mw->w, mw->hgt, NULL, NULL, g_inst, NULL);
    SetWindowLongPtrW(mw->h, GWLP_USERDATA, level);
    g_nmw = level + 1;
    menu_paint(level);
    ShowWindow(mw->h, SW_SHOWNOACTIVATE);
    if (!g_mhook) g_mhook = SetWindowsHookExW(WH_MOUSE_LL, menu_mouse_hook, g_inst, 0);
    if (level == 0) play_sound(L"menu", FALSE);
}

/* opens a menu: (x,y) is its top-left, or its bottom-left with up */
static void menu_show(MenuDef *m, int x, int y, BOOL up, void (*cb)(int, MenuItem *), HWND owner)
{
    g_menu_cb = cb;
    g_menu_owner = owner;
    menu_open_level(0, m, x, y, up, FALSE);
}

static void menu_close_from(int level)
{
    for (int i = g_nmw - 1; i >= level; i--) {
        if (g_mw[i].h) DestroyWindow(g_mw[i].h);
        canvas_free(&g_mw[i].cv);
        free(g_mw[i].rc);
        memset(&g_mw[i], 0, sizeof(g_mw[i]));
    }
    if (level < g_nmw) g_nmw = level;
    if (level > 0 && level - 1 < g_nmw) { g_mw[level - 1].sub_from = -1; }
    if (g_nmw == 0 && g_mhook) { UnhookWindowsHookEx(g_mhook); g_mhook = NULL; }
}

static void menu_close_all(void)
{
    menu_close_from(0);
    if (g_tb) KillTimer(g_tb, T_MENUSUB);
}

static BOOL menus_open(void) { return g_nmw > 0; }

static void menu_paint(int level)
{
    MenuWin *mw = &g_mw[level];
    MenuDef *m = mw->def;
    if (!mw->h || !canvas_make(&mw->cv, mw->w, mw->hgt)) return;
    Canvas *c = &mw->cv;
    canvas_clear(c);
    int w = mw->w - S(MENU_SHADOW_R), h = mw->hgt - S(MENU_SHADOW_B);
    /* box-shadow: 1px 2px 4px rgb(0 0 0 / .28) */
    {
        int sw = mw->w, sh = mw->hgt;
        uint8_t *a = (uint8_t *)calloc((size_t)sw * sh, 1);
        if (a) {
            for (int j = S(2); j < h + S(2) && j < sh; j++) memset(a + (size_t)j * sw + S(1), 255, (size_t)(w < sw - S(1) ? w : sw - S(1)));
            box_blur(a, sw, sh, S(2));
            coverage_paint(c, a, sw, sh, 0, 0, 0x47000000, 16);
            free(a);
        }
    }
    set_rect(c, 0, 0, w, h, 0xFFF3F3F3);
    frame_rect(c, 0, 0, w, h, 0xFF66696C);
    frame_rect(c, 1, 1, w - 2, h - 2, 0xFFFFFFFF);
    HFONT f = font(12, FW_NORMAL), fb = font(12, FW_BOLD);
    for (int i = 0; i < m->n; i++) {
        MenuItem *it = &m->items[i];
        RECT r = mw->rc[i];
        if (r.bottom <= r.top) continue;
        if (it->flags & MI_SEP) {
            int y = r.top + S(3);
            fill_rect(c, r.left + S(1), y, r.right - r.left - S(2), 1, 0xFFE2E2E2);
            fill_rect(c, r.left + S(1), y + 1, r.right - r.left - S(2), 1, 0xFFFDFDFD);
            continue;
        }
        BOOL hot = (i == mw->hot || i == mw->sub_from);
        BOOL dis = (it->flags & MI_DISABLED) != 0;
        if (hot) {
            if (dis) { fill_rrect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, S(2), 0xFFDEDEDE); fill_rrect(c, r.left + 1, r.top + 1, r.right - r.left - 2, r.bottom - r.top - 2, S(2), 0xFFECECEC); }
            else {
                static const Stop hs[] = { { 0, 0xFFEEF7FA }, { 1000, 0xFFE2EFF5 } };
                fill_rrect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, S(2), 0xFFB9DBE9);
                fill_rrect_vgrad(c, r.left + 1, r.top + 1, r.right - r.left - 2, r.bottom - r.top - 2, S(1.5), hs, 2);
            }
        }
        uint32_t ink = dis ? 0xFFA3A3A6 : 0xFF00025C;
        int gutter = S(m->icons ? 26 : 19);
        if (m->icons) {
            Img *ic = NULL;
            if (it->sub && (m->kind == MK_FOLDER || m->kind == MK_ROOT)) ic = &g_ico_folder;
            else if (it->sub) ic = it->icon.px ? &it->icon : NULL;
            else { item_icon(it); ic = it->icon.px ? &it->icon : (it->path ? &g_ico_app : NULL); }
            if (ic && ic->px) {
                int isz = S(16);
                draw_img_at(c, ic, r.left + S(3), r.top + (r.bottom - r.top - isz) / 2, isz, isz, dis ? 120 : 255);
            }
        }
        if (it->flags & MI_CHECK) {
            int cx = r.left + S(m->icons ? 11 : 9), cy = (r.top + r.bottom) / 2;
            draw_line(c, cx - S(3.5), cy - S(0.5), cx - S(1), cy + S(2.5), S(2), ink, FALSE);
            draw_line(c, cx - S(1.6), cy + S(2.5), cx + S(4), cy - S(3), S(2), ink, FALSE);
        }
        {
            wchar_t label[96];
            str_copy(label, it->text, 96);
            wchar_t *tab = wcschr(label, L'\t');
            if (tab) {
                *tab = 0;
                text_at(c, f, tab + 1, r.left + gutter, r.top, r.right - r.left - gutter - S(20), r.bottom - r.top,
                        DT_SINGLELINE | DT_VCENTER | DT_RIGHT, ink);
            }
            text_at(c, (it->flags & MI_BOLD) ? fb : f, label, r.left + gutter, r.top, r.right - r.left - gutter - S(24), r.bottom - r.top,
                    DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | (m->prefix ? TF_PREFIX : 0), ink);
        }
        if (it->sub) {
            int ax = r.right - S(12) + S(2), ay = (r.top + r.bottom) / 2;
            fill_tri(c, ax, ay - S(4), ax + S(4), ay, ax, ay + S(4), ink);
        }
    }
    layered_update(mw->h, c, mw->x, mw->y, 255);
}

static int menu_hit(MenuWin *mw, int x, int y)
{
    for (int i = 0; i < mw->def->n; i++) if (pt_in(&mw->rc[i], x, y) && !(mw->def->items[i].flags & MI_SEP)) return i;
    return -1;
}

static void menu_open_sub(int level, int idx)
{
    MenuWin *mw = &g_mw[level];
    if (idx < 0 || idx >= mw->def->n) return;
    MenuItem *it = &mw->def->items[idx];
    if (!it->sub || (it->flags & MI_DISABLED)) return;
    if (mw->sub_from == idx && g_nmw > level + 1) return;
    RECT r = mw->rc[idx];
    int ax = mw->x + r.right - S(4), ay = mw->y + r.top - S(3);
    menu_open_level(level + 1, it->sub, ax, ay, FALSE, FALSE);
    mw->sub_from = idx; /* after opening: closing the old submenu clears it */
    /* a submenu that does not fit on the right opens to the left */
    MenuWin *sw = &g_mw[level + 1];
    if (sw->h && sw->x < ax - S(2)) {
        POINT mpt = { ax, ay };
        HMONITOR hm = MonitorFromPoint(mpt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = { sizeof(mi) };
        int mleft = (hm && GetMonitorInfoW(hm, &mi)) ? mi.rcMonitor.left : 0;
        int nx = mw->x + r.left - (sw->w - S(MENU_SHADOW_R)) + S(4);
        if (nx < mleft) nx = mleft;
        sw->x = nx;
        SetWindowPos(sw->h, NULL, sw->x, sw->y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        menu_paint(level + 1);
    }
    menu_paint(level);
}

static void menu_invoke(int level, int idx)
{
    MenuWin *mw = &g_mw[level];
    if (idx < 0 || idx >= mw->def->n) return;
    MenuItem *it = &mw->def->items[idx];
    if (it->flags & (MI_DISABLED | MI_SEP)) return;
    if (it->sub) { menu_open_sub(level, idx); return; }
    MenuItem copy = *it;
    wchar_t *path = it->path ? _wcsdup(it->path) : NULL;
    copy.path = path;
    void (*cb)(int, MenuItem *) = g_menu_cb;
    menu_close_all();
    play_sound(L"menu", FALSE);
    if (cb) cb(copy.id, &copy);
    else item_open(&copy);
    free(path);
}

static LRESULT CALLBACK menu_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    int level = (int)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (level < 0 || level >= g_nmw || g_mw[level].h != h) return DefWindowProcW(h, msg, wp, lp);
    MenuWin *mw = &g_mw[level];
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        int hit = menu_hit(mw, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != mw->hot) {
            mw->hot = hit;
            menu_paint(level);
            g_sub_level = level;
            g_sub_pending = hit;
            SetTimer(g_tb, T_MENUSUB, 350, NULL);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (mw->hot >= 0) { mw->hot = -1; menu_paint(level); }
        return 0;
    case WM_LBUTTONUP: {
        int hit = menu_hit(mw, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hit >= 0) menu_invoke(level, hit);
        return 0;
    }
    case WM_RBUTTONUP: {
        int hit = menu_hit(mw, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hit >= 0 && !mw->def->items[hit].sub) menu_invoke(level, hit);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* T_MENUSUB: the pointer rested on an item - open its submenu, or close a submenu that belongs to another item */
static void menu_sub_timer(void)
{
    KillTimer(g_tb, T_MENUSUB);
    int level = g_sub_level, idx = g_sub_pending;
    if (level < 0 || level >= g_nmw) return;
    MenuWin *mw = &g_mw[level];
    if (mw->hot != idx) return;
    if (idx >= 0 && mw->def->items[idx].sub) menu_open_sub(level, idx);
    else if (g_nmw > level + 1) { menu_close_from(level + 1); mw->sub_from = -1; menu_paint(level); }
}

/* keyboard, forwarded by the window that has the focus (the Start menu) */
static BOOL menu_key(WPARAM vk)
{
    if (!g_nmw) return FALSE;
    int level = g_nmw - 1;
    MenuWin *mw = &g_mw[level];
    int n = mw->def->n;
    switch (vk) {
    case VK_ESCAPE: case VK_LEFT:
        if (level == 0 && vk == VK_LEFT) return TRUE;
        menu_close_from(level);
        if (level > 0) menu_paint(level - 1);
        return TRUE;
    case VK_UP: case VK_DOWN: {
        int d = vk == VK_DOWN ? 1 : -1, i = mw->hot;
        for (int k = 0; k < n; k++) {
            i = (i + d + n) % n;
            if (!(mw->def->items[i].flags & (MI_SEP | MI_DISABLED))) break;
        }
        mw->hot = i;
        menu_paint(level);
        return TRUE;
    }
    case VK_RIGHT:
        if (mw->hot >= 0 && mw->def->items[mw->hot].sub) {
            menu_open_sub(level, mw->hot);
            if (g_nmw > level + 1) {
                MenuWin *sw = &g_mw[level + 1];
                for (int i = 0; i < sw->def->n; i++) if (!(sw->def->items[i].flags & (MI_SEP | MI_DISABLED))) { sw->hot = i; break; }
                menu_paint(level + 1);
            }
        }
        return TRUE;
    case VK_RETURN:
        if (mw->hot >= 0) menu_invoke(level, mw->hot);
        return TRUE;
    }
    return TRUE;
}
