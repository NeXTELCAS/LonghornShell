/*
 * smlist.c - the program column of the Start menu as a list: All Programs from A to Z, and search.
 *
 * Windows 11 has far too many programs for the cascading All Programs menus of 4074, so All Programs can also open in
 * the black column itself, as one list from A to Z (all the apps Windows lists, desktop and Store alike, read from the
 * Applications folder): every letter has a header, a click on a header shows the letters, a click on a letter jumps to
 * it. Typing in the Start menu searches - programs, the pages and tasks of Longhorn Settings and Control Panel, then
 * the files of the computer and the Web. Both can be switched off in Longhorn Control (the menu of build 4074 as it
 * was: AllProgramsList = 0, StartSearch = 0).
 * Part of LonghornShell.exe; included by main.c after startmenu.c.
 */

#define SM_NGROUPS 28            /* "#", A to Z, and the other scripts */
#define SM_LIST_X 6              /* the list: logical px in the menu box */
#define SM_LIST_Y 6
#define SM_LIST_W 185
#define SM_LIST_H 476

typedef struct { wchar_t name[128], parse[520]; int group; Img icon; BOOL icon_tried; } AppEnt;
typedef struct { int kind, arg, y, h; } SmRow;   /* y, h: logical px from the top of the list */
enum { RK_HEAD, RK_APP, RK_SECTION, RK_RESULT };
enum { RS_APP, RS_PAGE, RS_TASK, RS_CPL, RS_CMD, RS_FILES, RS_WEB };
typedef struct { int kind, arg; wchar_t label[160]; const wchar_t *target; } SmResult;

static AppEnt *g_apps;
static int g_napps;
static DWORD g_apps_t;
static LONG g_apps_busy;
static int g_group_row[SM_NGROUPS];        /* the row of each letter's header, -1 when no program starts with it */
static SmRow *g_rows;
static int g_nrows, g_rows_cap, g_list_h, g_list_scroll, g_list_hot = -1, g_list_key = -1;
static int g_sm_mode, g_sm_mode_back;
static BOOL g_letters, g_sm_force_search, g_list_drag;
static int g_letter_hot = -1, g_list_drag_off;
static TextField g_sm_q;
static SmResult g_res[32];
static int g_nres;
static Img g_res_search, g_res_web, g_res_cmd, g_back_arrow;
static Canvas g_list_cv;

static const GUID LH_FOLDERID_AppsFolder = { 0x1e87508d, 0x89c2, 0x42f0, { 0x8a, 0x7e, 0x64, 0x5a, 0x0f, 0x50, 0xca, 0x58 } };
static const GUID LH_BHID_EnumItems = { 0x94f60519, 0x2850, 0x4924, { 0xaa, 0x5a, 0xd1, 0x5e, 0x84, 0x86, 0x80, 0x39 } };

static BOOL sm_list_style(void) { return reg_dword(L"AllProgramsList", 1) != 0; }
static BOOL sm_search_on(void) { return g_sm_force_search || g_sm_mode == SMM_SEARCH || reg_dword(L"StartSearch", 1) != 0; }

/* ---------------------------------------------------------------------------------------------------- the programs */
static int app_group(const wchar_t *name)
{
    wchar_t c = name[0], d[8];
    if (!c) return 0;
    if (FoldStringW(MAP_COMPOSITE, &c, 1, d, 8) > 0) c = d[0];   /* "É" -> "E" + the accent */
    if (c >= 0xFF21 && c <= 0xFF3A) c = (wchar_t)(L'A' + (c - 0xFF21));   /* full-width letters */
    if (c >= 0xFF41 && c <= 0xFF5A) c = (wchar_t)(L'a' + (c - 0xFF41));
    c = (wchar_t)towupper(c);
    if (c >= L'A' && c <= L'Z') return 1 + (c - L'A');
    if (c < 0x250 || iswdigit(c) || iswpunct(c)) return 0;
    return SM_NGROUPS - 1;
}

static const wchar_t *group_label(int g, wchar_t *buf)
{
    if (g <= 0) return L"#";
    if (g >= SM_NGROUPS - 1) return L"\x2026";
    buf[0] = (wchar_t)(L'A' + g - 1);
    buf[1] = 0;
    return buf;
}

static int app_cmp(const void *a, const void *b)
{
    const AppEnt *x = (const AppEnt *)a, *y = (const AppEnt *)b;
    if (x->group != y->group) return x->group - y->group;
    return StrCmpLogicalW(x->name, y->name);
}

/* reads the Applications folder (shell:AppsFolder) on a thread of its own; the list comes back in WM_APP_APPS */
static DWORD WINAPI apps_thread(void *arg)
{
    HWND reply = (HWND)arg;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    AppEnt *list = NULL;
    int n = 0, cap = 0;
    IShellItem *folder = NULL;
    if (SUCCEEDED(SHGetKnownFolderItem(&LH_FOLDERID_AppsFolder, 0, NULL, &IID_IShellItem, (void **)&folder)) && folder) {
        IEnumShellItems *en = NULL;
        if (SUCCEEDED(IShellItem_BindToHandler(folder, NULL, &LH_BHID_EnumItems, &IID_IEnumShellItems, (void **)&en)) && en) {
            IShellItem *it = NULL;
            ULONG got = 0;
            while (n < 3000 && IEnumShellItems_Next(en, 1, &it, &got) == S_OK && it) {
                wchar_t *name = NULL, *parse = NULL;
                IShellItem_GetDisplayName(it, SIGDN_NORMALDISPLAY, &name);
                IShellItem_GetDisplayName(it, SIGDN_PARENTRELATIVEPARSING, &parse);
                if (name && parse && name[0]) {
                    if (n == cap) {
                        int nc = cap ? cap * 2 : 256;
                        AppEnt *nl = (AppEnt *)realloc(list, (size_t)nc * sizeof(AppEnt));
                        if (!nl) { CoTaskMemFree(name); CoTaskMemFree(parse); IShellItem_Release(it); break; }
                        list = nl;
                        cap = nc;
                    }
                    AppEnt *a = &list[n++];
                    memset(a, 0, sizeof(*a));
                    str_copy(a->name, name, 128);
                    str_copy(a->parse, parse, 520);
                    a->group = app_group(a->name);
                }
                CoTaskMemFree(name);
                CoTaskMemFree(parse);
                IShellItem_Release(it);
                it = NULL;
            }
            IEnumShellItems_Release(en);
        }
        IShellItem_Release(folder);
    }
    if (n) qsort(list, (size_t)n, sizeof(AppEnt), app_cmp);
    CoUninitialize();
    if (!PostMessageW(reply, WM_APP_APPS, (WPARAM)n, (LPARAM)list)) free(list);
    InterlockedExchange(&g_apps_busy, 0);
    return 0;
}

/* /demo: a made-up list of programs */
static void apps_demo(void)
{
    static const wchar_t *const N[] = {
        L"7-Zip File Manager", L"Accessibility", L"Alarms & Clock", L"Calculator", L"Calendar", L"Camera", L"Character Map", L"Clipchamp",
        L"Command Prompt", L"Copilot", L"Disk Cleanup", L"Excel", L"Feedback Hub", L"File Explorer", L"Firefox", L"Get Help", L"Google Chrome",
        L"Mail", L"Maps", L"Media Player", L"Microsoft Edge", L"Microsoft Store", L"Notepad", L"Notepad++", L"OneDrive", L"OneNote",
        L"Outlook", L"Paint", L"Phone Link", L"Photos", L"PowerPoint", L"Remote Desktop Connection", L"Snipping Tool", L"Sound Recorder",
        L"Steam", L"Sticky Notes", L"Task Manager", L"Terminal", L"Visual Studio Code", L"Weather", L"Windows Security", L"Word", L"Xbox",
    };
    int n = (int)(sizeof(N) / sizeof(N[0]));
    AppEnt *list = (AppEnt *)calloc((size_t)n, sizeof(AppEnt));
    if (!list) return;
    for (int i = 0; i < n; i++) {
        str_copy(list[i].name, N[i], 128);
        str_copy(list[i].parse, L"demo", 520);
        list[i].group = app_group(N[i]);
        img_load(i % 3 == 0 ? L"sm-app" : (i % 3 == 1 ? L"sm-explorer" : L"sm-notepad"), &list[i].icon);
        list[i].icon_tried = TRUE;
    }
    qsort(list, (size_t)n, sizeof(AppEnt), app_cmp);
    g_apps = list;
    g_napps = n;
    g_apps_t = GetTickCount();
}

static void apps_refresh(BOOL force)
{
    if (g_demo) { if (!g_apps) apps_demo(); return; }
    if (!g_sm) return;
    if (!force && g_apps && GetTickCount() - g_apps_t < 60000) return;
    if (InterlockedCompareExchange(&g_apps_busy, 1, 0)) return;
    HANDLE th = CreateThread(NULL, 0, apps_thread, g_sm, 0, NULL);
    if (th) CloseHandle(th);
    else InterlockedExchange(&g_apps_busy, 0);
}

/* Use AppsFolder identities, so this also works on a localized Windows desktop. */
static int sm_shell_app(const AppEnt *a)
{
    if (!_wcsicmp(a->parse, L"Microsoft.Windows.Explorer")) return A_EXPLORER;
    if (!_wcsicmp(a->parse, L"windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel")) return A_SETTINGS;
    if (!_wcsicmp(a->parse, L"Microsoft.Windows.ControlPanel")) return A_CPANEL;
    return A_NONE;
}

static Img *app_icon(AppEnt *a)
{
    int action = sm_shell_app(a);
    if (action != A_NONE)
        for (int k = 0; k < g_nsmi; ++k)
            if (g_smi[k].action == action && g_smi[k].img.px) return &g_smi[k].img;
    if (!a->icon_tried) {
        a->icon_tried = TRUE;
        wchar_t p[600];
        _snwprintf(p, 600, L"shell:AppsFolder\\%s", a->parse);
        IShellItemImageFactory *f = NULL;
        if (SUCCEEDED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItemImageFactory, (void **)&f)) && f) {
            SIZE sz = { S(32), S(32) };
            HBITMAP hb = NULL;
            if (SUCCEEDED(IShellItemImageFactory_GetImage(f, sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &hb)) && hb) {
                hbitmap_to_img(hb, &a->icon, TRUE);
                DeleteObject(hb);
            }
            IShellItemImageFactory_Release(f);
        }
    }
    return a->icon.px ? &a->icon : NULL;
}

/* ---------------------------------------------------------------------------------------------------- rows */
static void rows_reset(void) { g_nrows = 0; g_list_h = 0; }

static void rows_add(int kind, int arg, int h)
{
    if (g_nrows == g_rows_cap) {
        int nc = g_rows_cap ? g_rows_cap * 2 : 512;
        SmRow *nr = (SmRow *)realloc(g_rows, (size_t)nc * sizeof(SmRow));
        if (!nr) return;
        g_rows = nr;
        g_rows_cap = nc;
    }
    SmRow *r = &g_rows[g_nrows++];
    r->kind = kind;
    r->arg = arg;
    r->y = g_list_h;
    r->h = h;
    g_list_h += h;
}

static void sm_rows_all(void)
{
    rows_reset();
    for (int g = 0; g < SM_NGROUPS; g++) g_group_row[g] = -1;
    int last = -1;
    for (int i = 0; i < g_napps; i++) {
        if (g_apps[i].group != last) {
            last = g_apps[i].group;
            g_group_row[last] = g_nrows;
            rows_add(RK_HEAD, last, 26);
        }
        rows_add(RK_APP, i, 28);
    }
}

/* ---------------------------------------------------------------------------------------------------- search */
static int match_score(const wchar_t *name, const wchar_t *q)
{
    size_t n = wcslen(q);
    if (!n || !name) return 0;
    if (!_wcsnicmp(name, q, n)) return 3;
    for (const wchar_t *p = name + 1; *p; p++)
        if (!iswalnum(p[-1]) && !_wcsnicmp(p, q, n)) return 2;
    return StrStrIW(name, q) ? 1 : 0;
}

static void res_add(int kind, int arg, const wchar_t *label, const wchar_t *target)
{
    if (g_nres >= 32) return;
    SmResult *r = &g_res[g_nres++];
    r->kind = kind;
    r->arg = arg;
    r->target = target;
    str_copy(r->label, label, 160);
}

/* the programs Windows does not list in the Applications folder, but people look for */
static const struct { const wchar_t *name, *target, *also; } SM_CMDS[] = {
    { L"Command Prompt", L"cmd.exe", L"cmd" }, { L"Run...", L"*run", NULL }, { L"Task Manager", L"taskmgr.exe", NULL },
    { L"Registry Editor", L"regedit.exe", L"regedit" }, { L"Control Panel", L"/cpl", NULL }, { L"Longhorn Settings", L"/settings", L"settings" },
    { L"File Explorer", L"*explorer", L"资源管理器" },
    { L"Computer", L"*computer", L"此电脑" }, { L"Documents", L"*documents", NULL },
    { L"About Windows", L"/about", L"winver" }, { L"Device Manager", L"devmgmt.msc", NULL },
};

static void sm_search_run(void)
{
    wchar_t q[260];
    const wchar_t *s = g_sm_q.s;
    while (*s == L' ') s++;
    str_copy(q, s, 260);
    size_t n = wcslen(q);
    while (n && q[n - 1] == L' ') q[--n] = 0;
    g_nres = 0;
    rows_reset();
    if (!n) return;
    /* programs: the best 8 (start of the name, then the start of a word, then anywhere) */
    int best[8], bsc[8], nb = 0;
    for (int i = 0; i < g_napps; i++) {
        int sc = match_score(g_apps[i].name, q);
        if (!sc) continue;
        int at = nb;
        while (at > 0 && bsc[at - 1] < sc) at--;
        if (at >= 8) continue;
        if (nb < 8) nb++;
        for (int k = nb - 1; k > at; k--) { best[k] = best[k - 1]; bsc[k] = bsc[k - 1]; }
        best[at] = i;
        bsc[at] = sc;
    }
    int first_prog = g_nres;
    for (int k = 0; k < nb; k++) res_add(RS_APP, best[k], g_apps[best[k]].name, NULL);
    for (size_t k = 0; k < sizeof(SM_CMDS) / sizeof(SM_CMDS[0]) && g_nres < 10; k++) {
        if (!matches_ui(SM_CMDS[k].name, q) && !(SM_CMDS[k].also && match_score(SM_CMDS[k].also, q))) continue;
        BOOL dup = FALSE;
        for (int r = first_prog; r < g_nres; r++) if (!_wcsicmp(g_res[r].label, tr(SM_CMDS[k].name))) dup = TRUE;
        if (!dup) res_add(RS_CMD, (int)k, tr(SM_CMDS[k].name), SM_CMDS[k].target);
    }
    int nprog = g_nres - first_prog;
    /* settings: the pages, the tasks and options of Longhorn Settings, the Control Panel categories */
    int first_set = g_nres;
    for (int p = 0; p < SP_COUNT && g_nres - first_set < 6; p++)
        if (matches_ui(SET_PAGES[p].name,q) || (n >= 2 && matches_ui(SET_PAGES[p].sub,q))) res_add(RS_PAGE, p, set_page_name(p), NULL);
    for (int i = 0; i < SET_NDEFS && g_nres - first_set < 6; i++) {
        const SetDef *d = &SET_DEFS[i];
        if (d->type != SD_TASK || !d->label) continue;
        if (!matches_ui(d->label,q)) continue;
        BOOL dup = FALSE;
        for (int r = first_set; r < g_nres; r++) if (!_wcsicmp(g_res[r].label, tr(d->label))) dup = TRUE;
        if (!dup) res_add(RS_TASK, i, tr(d->label), d->target);
    }
    for (int c = 0; c < CP_NCATS && g_nres - first_set < 6; c++)
        if (match_score(CP_CATS[c].name, q) >= 2) res_add(RS_CPL, c, CP_CATS[c].name, NULL);
    int nset = g_nres - first_set;
    /* and further */
    wchar_t lab[200];
    (void)lab;
    res_add(RS_FILES, 0, tr(L"Search the computer"), NULL);
    res_add(RS_WEB, 0, tr(L"Search the Internet"), NULL);
    /* rows: a section header over each part */
    if (nprog) { rows_add(RK_SECTION, 0, 22); for (int r = first_prog; r < first_prog + nprog; r++) rows_add(RK_RESULT, r, 28); }
    if (nset) { rows_add(RK_SECTION, 1, 22); for (int r = first_set; r < first_set + nset; r++) rows_add(RK_RESULT, r, 28); }
    rows_add(RK_SECTION, 2, 22);
    rows_add(RK_RESULT, g_nres - 2, 28);
    rows_add(RK_RESULT, g_nres - 1, 28);
}

static void url_encode(const wchar_t *s, wchar_t *out, int n)
{
    int k = 0;
    char u8[1024];
    int len = WideCharToMultiByte(CP_UTF8, 0, s, -1, u8, sizeof(u8), NULL, NULL);
    for (int i = 0; i < len - 1 && k < n - 4; i++) {
        unsigned char c = (unsigned char)u8[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') out[k++] = c;
        else { static const char hx[] = "0123456789ABCDEF"; out[k++] = L'%'; out[k++] = hx[c >> 4]; out[k++] = hx[c & 15]; }
    }
    out[k] = 0;
}

static void sm_close(void);
static BOOL run_dialog(void);

static void sm_launch_app(int i)
{
    if (i < 0 || i >= g_napps) return;
    wchar_t p[600];
    _snwprintf(p, 600, L"shell:AppsFolder\\%s", g_apps[i].parse);
    sm_close();
    play_sound(L"menu", FALSE);
    switch (sm_shell_app(&g_apps[i])) {
    case A_EXPLORER: launch_explorer(NULL); return;
    case A_SETTINGS: if (reg_dword(L"LonghornSettings",1) && lh_run(L"/settings")) return; break;
    case A_CPANEL: if (reg_dword(L"LonghornControlPanel",1) && lh_run(L"/cpl")) return; break;
    }
    launch(p, NULL);
}

static void sm_launch_result(int r)
{
    if (r < 0 || r >= g_nres) return;
    SmResult *x = &g_res[r];
    wchar_t q[260], enc[800], a[1200];
    str_copy(q, g_sm_q.s, 260);
    switch (x->kind) {
    case RS_APP: sm_launch_app(x->arg); return;
    default: break;
    }
    sm_close();
    play_sound(L"menu", FALSE);
    switch (x->kind) {
    case RS_PAGE: _snwprintf(a, 1200, L"/settings %s", SET_PAGES[x->arg].key); lh_run(a); break;
    case RS_TASK: {
        const SetDef *d = &SET_DEFS[x->arg];
        if (d->type == SD_TASK && d->target) set_run_target(d->target);
        else { _snwprintf(a, 1200, L"/settings %s", SET_PAGES[d->page].key); lh_run(a); }
        break;
    }
    case RS_CPL: _snwprintf(a, 1200, L"/cpl %s", CP_CATS[x->arg].id); lh_run(a); break;
    case RS_CMD:
        if (!wcscmp(x->target, L"*run")) { if (reg_dword(L"LonghornRunDialog", 1)) run4074_open(); else if (!run_dialog()) launch(L"explorer.exe", L"shell:::{2559a1f3-21d7-11d4-bdaf-00c04f60b9f0}"); }
        else if (!wcscmp(x->target, L"*explorer")) launch_explorer(NULL);
        else if (!wcscmp(x->target, L"*computer")) launch_explorer(L"shell:MyComputerFolder");
        else if (!wcscmp(x->target, L"*documents")) launch_explorer(L"shell:Personal");
        else if (x->target[0] == L'/') lh_run(x->target);
        else set_run_target(x->target);
        break;
    case RS_FILES:
        url_encode(q, enc, 800);
        _snwprintf(a, 1200, L"search-ms:query=%s&", enc);
        launch_explorer(a);
        break;
    case RS_WEB:
        url_encode(q, enc, 800);
        _snwprintf(a, 1200, L"https://www.bing.com/search?q=%s", enc);
        launch(a, NULL);
        break;
    }
}

/* ---------------------------------------------------------------------------------------------------- modes */
static void sm_paint(void);

static int sm_list_max_scroll(void)
{
    int m = S(g_list_h) - S(SM_LIST_H);
    return m > 0 ? m : 0;
}

static void sm_list_clamp(void)
{
    int m = sm_list_max_scroll();
    if (g_list_scroll > m) g_list_scroll = m;
    if (g_list_scroll < 0) g_list_scroll = 0;
}

static void sm_set_mode(int m)
{
    g_letters = FALSE;
    g_list_hot = g_list_key = g_letter_hot = -1;
    if (m != SMM_SEARCH) tf_set(&g_sm_q, L"");
    if (m == SMM_ALL) {
        if (g_sm_mode != SMM_ALL) g_list_scroll = 0;
        sm_rows_all();
        apps_refresh(FALSE);
    } else if (m == SMM_SEARCH) {
        sm_search_run();
        g_list_scroll = 0;
        for (int i = 0; i < g_nrows; i++) if (g_rows[i].kind == RK_RESULT) { g_list_key = i; break; }
    } else rows_reset();
    g_sm_mode = m;
    sm_list_clamp();
    sm_paint();
}

/* text typed into the search box */
static void sm_search_changed(void)
{
    if (!g_sm_q.n) { int back = g_sm_mode_back; sm_set_mode(back == SMM_ALL ? SMM_ALL : SMM_NORMAL); return; }
    if (g_sm_mode != SMM_SEARCH) g_sm_mode_back = g_sm_mode;
    g_sm_mode = SMM_SEARCH;
    sm_set_mode(SMM_SEARCH);
}

static void sm_list_ensure_visible(int row)
{
    if (row < 0 || row >= g_nrows) return;
    int y = S(g_rows[row].y), h = S(g_rows[row].h);
    if (y < g_list_scroll) g_list_scroll = y - (row > 0 && g_rows[row - 1].kind != RK_APP && g_rows[row - 1].kind != RK_RESULT ? S(g_rows[row - 1].h) : 0);
    else if (y + h > g_list_scroll + S(SM_LIST_H)) g_list_scroll = y + h - S(SM_LIST_H);
    sm_list_clamp();
}

static void sm_list_key_move(int dir)
{
    int i = g_list_key;
    for (int k = 0; k < g_nrows; k++) {
        i += dir;
        if (i < 0 || i >= g_nrows) return;
        if (g_rows[i].kind == RK_APP || g_rows[i].kind == RK_RESULT) break;
    }
    if (i < 0 || i >= g_nrows) return;
    g_list_key = i;
    g_list_hot = -1;
    sm_list_ensure_visible(i);
    sm_paint();
}

static void sm_list_activate(int row)
{
    if (row < 0 || row >= g_nrows) return;
    SmRow *r = &g_rows[row];
    if (r->kind == RK_HEAD) { g_letters = TRUE; g_letter_hot = -1; sm_paint(); }
    else if (r->kind == RK_APP) sm_launch_app(r->arg);
    else if (r->kind == RK_RESULT) sm_launch_result(r->arg);
}

static void sm_jump_group(int g)
{
    if (g < 0 || g >= SM_NGROUPS || g_group_row[g] < 0) return;
    g_list_scroll = S(g_rows[g_group_row[g]].y);
    sm_list_clamp();
    g_letters = FALSE;
    g_list_key = g_group_row[g] + 1 < g_nrows ? g_group_row[g] + 1 : -1;
    sm_paint();
}

/* ---------------------------------------------------------------------------------------------------- geometry */
static RECT sm_list_rect(void)
{
    RECT r = { S(SM_LIST_X), S(SM_SH_T + SM_LIST_Y), S(SM_LIST_X + SM_LIST_W), S(SM_SH_T + SM_LIST_Y + SM_LIST_H) };
    return r;
}

static RECT sm_qbox(void)
{
    RECT r = { S(9), S(SM_SH_T + 532), S(187), S(SM_SH_T + 555) };
    return r;
}

static RECT sm_letter_cell(int g)
{
    int cols = 4, cw = 44, ch = 42;
    int gx = SM_LIST_X + (SM_LIST_W - cols * cw) / 2, gy = SM_LIST_Y + (SM_LIST_H - 7 * ch) / 2;
    RECT r = { S(gx + (g % cols) * cw + 2), S(SM_SH_T + gy + (g / cols) * ch + 2), S(gx + (g % cols) * cw + cw - 2), S(SM_SH_T + gy + (g / cols) * ch + ch - 2) };
    return r;
}

static int sm_letter_at(int x, int y)
{
    for (int g = 0; g < SM_NGROUPS; g++) { RECT r = sm_letter_cell(g); if (pt_in(&r, x, y)) return g; }
    return -1;
}

static int sm_list_row_at(int x, int y)
{
    RECT lr = sm_list_rect();
    if (!pt_in(&lr, x, y) || x >= lr.right - S(8)) return -1;
    int ly = y - lr.top + g_list_scroll;
    for (int i = 0; i < g_nrows; i++) {
        int ry = S(g_rows[i].y);
        if (ly >= ry && ly < ry + S(g_rows[i].h)) return (g_rows[i].kind == RK_SECTION) ? -1 : i;
    }
    return -1;
}

static BOOL sm_thumb(RECT *out)
{
    RECT lr = sm_list_rect();
    int H = lr.bottom - lr.top, total = S(g_list_h);
    if (total <= H) return FALSE;
    int th = H * H / total;
    if (th < S(28)) th = S(28);
    int ty = (H - th) * g_list_scroll / (total - H);
    SetRect(out, lr.right - S(7), lr.top + ty, lr.right - S(1), lr.top + ty + th);
    return TRUE;
}

/* ---------------------------------------------------------------------------------------------------- painting */
static void sm_hover_box(Canvas *c, RECT r);

static Img *res_icon(SmResult *x)
{
    switch (x->kind) {
    case RS_APP: return app_icon(&g_apps[x->arg]);
    case RS_PAGE: return set_page_icon(x->arg);
    case RS_TASK: return set_page_icon(SET_DEFS[x->arg].page);
    case RS_CPL: return g_cpicon[x->arg].px ? &g_cpicon[x->arg] : NULL;
    case RS_FILES: if (!g_res_search.px) img_load(L"pl-search", &g_res_search); return g_res_search.px ? &g_res_search : NULL;
    case RS_WEB: if (!g_res_web.px) img_load(L"sm-internet", &g_res_web); return g_res_web.px ? &g_res_web : NULL;
    case RS_CMD: if (!g_res_cmd.px) img_load(L"sm-app", &g_res_cmd); return g_res_cmd.px ? &g_res_cmd : NULL;
    }
    return NULL;
}

static void sm_paint_list(Canvas *c)
{
    RECT lr = sm_list_rect();
    int W = lr.right - lr.left, H = lr.bottom - lr.top;
    if (!canvas_make(&g_list_cv, W, H)) return;
    Canvas *lc = &g_list_cv;
    canvas_clear(lc);
    HFONT f = font(12, FW_NORMAL), fb = font(13.33, FW_BOLD), fs = font(11, FW_NORMAL);
    DWORD t0 = GetTickCount();
    BOOL more = FALSE;
    if (g_sm_mode == SMM_ALL && !g_napps)
        text_at(lc, f, g_apps_busy ? tr(L"Reading the programs\u2026") : tr(L"No programs"), S(10), S(6), W - S(20), S(20), DT_SINGLELINE | DT_VCENTER, 0xFFC9CDD2);
    for (int i = 0; i < g_nrows; i++) {
        SmRow *r = &g_rows[i];
        int y = S(r->y) - g_list_scroll, h = S(r->h);
        if (y + h < 0 || y >= H) continue;
        RECT rr = { 0, y, W - S(8), y + h };
        BOOL hot = i == g_list_hot || (g_list_key == i && g_list_hot < 0);
        switch (r->kind) {
        case RK_HEAD: {
            wchar_t b[4];
            if (hot && !g_letters) sm_hover_box(lc, rr);
            text_at(lc, fb, group_label(r->arg, b), S(9), y, S(28), h, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF);
            int x0 = S(32), x1 = W - S(16), ly = y + h / 2;
            for (int k = x0; k < x1; k++) {
                double t = (double)(k - x0) / (x1 - x0);
                fill_rect(lc, k, ly, 1, 1, with_alpha(0xFFFFFF, .32 * (t < .1 ? t / .1 : 1 - (t - .1) / .9)));
            }
            break;
        }
        case RK_APP: case RK_RESULT: {
            if (hot && !g_letters) sm_hover_box(lc, rr);
            Img *im = NULL;
            const wchar_t *label = L"";
            BOOL can_load = GetTickCount() - t0 < 60;   /* icons are read a few at a time; the rest on the next paint */
            if (r->kind == RK_APP) {
                AppEnt *a = &g_apps[r->arg];
                if (a->icon_tried || can_load) im = app_icon(a); else more = TRUE;
                label = a->name;
            } else {
                SmResult *x = &g_res[r->arg];
                if (x->kind != RS_APP || g_apps[x->arg].icon_tried || can_load) im = res_icon(x); else more = TRUE;
                label = x->label;
            }
            if (im) draw_img_at(lc, im, S(5), y + (h - S(24)) / 2, S(24), S(24), 255);
            text_at(lc, f, label, S(35), y, W - S(35) - S(12), h, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF);
            break;
        }
        case RK_SECTION: {
            const wchar_t *const SEC[] = { tr(L"Programs"), tr(L"Settings"), tr(L"Search further") };
            text_at(lc, fs, SEC[r->arg < 3 ? r->arg : 2], S(8), y + S(4), W - S(16), h - S(4), DT_SINGLELINE | DT_VCENTER, 0xFFAEB7C1);
            int x0 = S(8), x1 = W - S(16);
            for (int k = x0; k < x1; k++) {
                double t = (double)(k - x0) / (x1 - x0);
                fill_rect(lc, k, y + h - 1, 1, 1, with_alpha(0xFFFFFF, .22 * (1 - t)));
            }
            break;
        }
        }
    }
    int max_sc = sm_list_max_scroll();
    int fade_t = g_list_scroll > 0 ? S(8) : 0;
    int fade_b = g_list_scroll < max_sc ? S(12) : 0;
    for (int fy = 0; fy < fade_t && fy < H; fy++) {
        uint32_t k = (uint32_t)((fy + 1) * 256 / (fade_t + 1));
        uint32_t *row = &lc->px[(size_t)fy * lc->w];
        for (int fx = 0; fx < W; fx++) row[fx] = scale_px(row[fx], k);
    }
    for (int fy = 0; fy < fade_b && fy < H; fy++) {
        uint32_t k = (uint32_t)((fy + 1) * 256 / (fade_b + 1));
        uint32_t *row = &lc->px[(size_t)(H - 1 - fy) * lc->w];
        for (int fx = 0; fx < W; fx++) row[fx] = scale_px(row[fx], k);
    }
    canvas_blend(c, lc, lr.left, lr.top);
    RECT th;
    if (sm_thumb(&th)) fill_rrect(c, th.left + S(2), th.top, th.right - th.left - S(2), th.bottom - th.top, SF(2), g_list_drag ? 0x99FFFFFF : 0x59FFFFFF);
    if (more) SetTimer(g_sm, T_SMICONS, 15, NULL);
    /* the letters, over the list */
    if (g_letters) {
        fill_rect(c, lr.left, lr.top, W, H, 0xF0000000);
        HFONT fl = font(18, FW_BOLD);
        for (int g = 0; g < SM_NGROUPS; g++) {
            RECT r = sm_letter_cell(g);
            BOOL on = g_group_row[g] >= 0;
            if (on && g == g_letter_hot) sm_hover_box(c, r);
            wchar_t b[4];
            text_at(c, fl, group_label(g, b), r.left, r.top, r.right - r.left, r.bottom - r.top, DT_SINGLELINE | DT_CENTER | DT_VCENTER,
                    on ? 0xFFFFFFFF : 0x38FFFFFF);
        }
    }
}

static void sm_paint_search_box(Canvas *c)
{
    if (!sm_search_on()) return;
    RECT b = sm_qbox();
    int w = b.right - b.left, h = b.bottom - b.top;
    static const Stop in[] = { { 0, 0xFFE9ECEF }, { 250, 0xFFFFFFFF }, { 1000, 0xFFFFFFFF } };
    fill_rrect(c, b.left, b.top, w, h, SF(3), 0xFF2C3238);
    fill_rrect(c, b.left + 1, b.top + 1, w - 2, h - 2, SF(2.5), 0xFF8E9BA8);
    fill_rrect_vgrad(c, b.left + 2, b.top + 2, w - 4, h - 4, SF(2), in, 3);
    /* the magnifier */
    double mx = b.right - SF(13), my = b.top + h / 2.0 - SF(1.5);
    stroke_circle(c, mx, my, SF(4.2), SF(1.6), 0xFF4A5866);
    draw_line(c, mx + SF(3), my + SF(3), mx + SF(6.5), my + SF(6.5), SF(2.2), 0xFF4A5866, TRUE);
    g_sm_q.r.left = b.left + S(6);
    g_sm_q.r.right = b.right - S(24);
    g_sm_q.r.top = b.top + S(2);
    g_sm_q.r.bottom = b.bottom - S(2);
    g_sm_q.size = 12;
    g_sm_q.ink = 0xFF000000;
    g_sm_q.focus = TRUE;
    if (!g_sm_q.n)
        text_at(c, font(12, FW_NORMAL), (ui_zh?L"搜索…":L"Search for\x2026"), g_sm_q.r.left + S(3), g_sm_q.r.top, g_sm_q.r.right - g_sm_q.r.left - S(4),
                g_sm_q.r.bottom - g_sm_q.r.top, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF8A949E);
    tf_paint(&g_sm_q, c);
}

/* the All Programs arrow, mirrored, for Back */
static Img *sm_back_arrow(const Img *src)
{
    if (!g_back_arrow.px && src && src->px) {
        g_back_arrow.px = (uint32_t *)malloc((size_t)src->w * src->h * 4);
        if (g_back_arrow.px) {
            g_back_arrow.w = src->w;
            g_back_arrow.h = src->h;
            for (int j = 0; j < src->h; j++)
                for (int i = 0; i < src->w; i++) g_back_arrow.px[(size_t)j * src->w + i] = src->px[(size_t)j * src->w + (src->w - 1 - i)];
        }
    }
    return g_back_arrow.px ? &g_back_arrow : NULL;
}

/* ---------------------------------------------------------------------------------------------------- input */
/* WM_MOUSEMOVE over the list; TRUE when it is the list's */
static BOOL sm_list_mouse_move(int x, int y)
{
    if (g_sm_mode == SMM_NORMAL) return FALSE;
    if (g_list_drag) {
        RECT lr = sm_list_rect();
        int H = lr.bottom - lr.top, total = S(g_list_h);
        RECT th;
        sm_thumb(&th);
        int thh = th.bottom - th.top;
        if (H - thh > 0) g_list_scroll = (y - lr.top - g_list_drag_off) * (total - H) / (H - thh);
        sm_list_clamp();
        sm_paint();
        return TRUE;
    }
    RECT lr = sm_list_rect();
    if (!pt_in(&lr, x, y)) {
        if (g_list_hot >= 0 || g_letter_hot >= 0) { g_list_hot = g_letter_hot = -1; sm_paint(); }
        return FALSE;
    }
    if (g_letters) {
        int g = sm_letter_at(x, y);
        if (g != g_letter_hot) { g_letter_hot = g; sm_paint(); }
        return TRUE;
    }
    int row = sm_list_row_at(x, y);
    if (row != g_list_hot) { g_list_hot = row; if (row >= 0) g_list_key = row; sm_paint(); }
    return TRUE;
}

static BOOL sm_list_button_down(int x, int y)
{
    if (g_sm_mode == SMM_NORMAL || g_letters) return FALSE;
    RECT th;
    if (sm_thumb(&th)) {
        RECT lr = sm_list_rect();
        RECT track = { lr.right - S(8), lr.top, lr.right, lr.bottom };
        if (pt_in(&track, x, y)) {
            if (y >= th.top && y < th.bottom) g_list_drag_off = y - th.top;
            else { g_list_scroll += (y < th.top ? -1 : 1) * S(SM_LIST_H - 40); sm_list_clamp(); g_list_drag_off = (th.bottom - th.top) / 2; }
            g_list_drag = TRUE;
            SetCapture(g_sm);
            sm_paint();
            return TRUE;
        }
    }
    return FALSE;
}

/* WM_LBUTTONUP; TRUE when it was the list's */
static BOOL sm_list_click(int x, int y)
{
    if (g_list_drag) { g_list_drag = FALSE; ReleaseCapture(); sm_paint(); return TRUE; }
    if (g_sm_mode == SMM_NORMAL) return FALSE;
    RECT lr = sm_list_rect();
    if (!pt_in(&lr, x, y)) return FALSE;
    if (g_letters) {
        int g = sm_letter_at(x, y);
        if (g >= 0 && g_group_row[g] >= 0) sm_jump_group(g);
        else { g_letters = FALSE; sm_paint(); }
        return TRUE;
    }
    int row = sm_list_row_at(x, y);
    if (row >= 0) sm_list_activate(row);
    return TRUE;
}

static BOOL sm_list_wheel(int delta)
{
    if (g_sm_mode == SMM_NORMAL || g_letters) return FALSE;
    g_list_scroll -= delta * S(28 * 3) / WHEEL_DELTA;
    sm_list_clamp();
    g_list_hot = -1;
    sm_paint();
    return TRUE;
}

/* WM_CHAR: TRUE when the character went to the search box or the list */
static BOOL sm_list_char(wchar_t ch)
{
    if (ch < 32 || ch == 127) return FALSE;
    if (sm_search_on()) {
        if (g_sm_mode != SMM_SEARCH) g_sm_mode_back = g_sm_mode;
        if (tf_char(&g_sm_q, ch)) sm_search_changed();
        tf_ime_pos(&g_sm_q, g_sm);
        return TRUE;
    }
    if (g_sm_mode == SMM_ALL) {
        wchar_t s[2] = { ch, 0 };
        sm_jump_group(app_group(s));
        return TRUE;
    }
    return FALSE;
}

/* WM_KEYDOWN: TRUE when it was handled */
static BOOL sm_list_key(WPARAM vk)
{
    if (g_letters) {
        if (vk == VK_ESCAPE) { g_letters = FALSE; sm_paint(); return TRUE; }
        return TRUE;
    }
    if (g_sm_mode == SMM_SEARCH) {
        switch (vk) {
        case VK_ESCAPE: { int back = g_sm_mode_back; sm_set_mode(back == SMM_ALL ? SMM_ALL : SMM_NORMAL); return TRUE; }
        case VK_UP: sm_list_key_move(-1); return TRUE;
        case VK_DOWN: sm_list_key_move(1); return TRUE;
        case VK_RETURN: {
            int row = g_list_key;
            if (row < 0) for (int i = 0; i < g_nrows; i++) if (g_rows[i].kind == RK_RESULT) { row = i; break; }
            sm_list_activate(row);
            return TRUE;
        }
        default:
            if (tf_key(&g_sm_q, g_sm, vk)) sm_search_changed();
            else sm_paint();
            return TRUE;
        }
    }
    if (g_sm_mode == SMM_ALL) {
        switch (vk) {
        case VK_ESCAPE: case VK_BACK: sm_set_mode(SMM_NORMAL); return TRUE;
        case VK_UP: sm_list_key_move(-1); return TRUE;
        case VK_DOWN: sm_list_key_move(1); return TRUE;
        case VK_PRIOR: g_list_scroll -= S(SM_LIST_H - 30); sm_list_clamp(); sm_paint(); return TRUE;
        case VK_NEXT: g_list_scroll += S(SM_LIST_H - 30); sm_list_clamp(); sm_paint(); return TRUE;
        case VK_HOME: g_list_scroll = 0; sm_paint(); return TRUE;
        case VK_END: g_list_scroll = sm_list_max_scroll(); sm_paint(); return TRUE;
        case VK_RETURN: if (g_list_key >= 0) sm_list_activate(g_list_key); return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* WM_APP_APPS: the list read by apps_thread */
static void apps_take(int n, AppEnt *list)
{
    /* the icons already read stay */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < g_napps; j++)
            if (g_apps[j].icon_tried && !wcscmp(g_apps[j].parse, list[i].parse)) {
                list[i].icon = g_apps[j].icon;
                list[i].icon_tried = TRUE;
                memset(&g_apps[j].icon, 0, sizeof(Img));
                g_apps[j].icon_tried = FALSE;
                break;
            }
    for (int j = 0; j < g_napps; j++) img_free(&g_apps[j].icon);
    free(g_apps);
    g_apps = list;
    g_napps = n;
    g_apps_t = GetTickCount();
    LOG(L"start menu: %d programs", n);
    if (g_sm_mode == SMM_ALL) { sm_rows_all(); sm_list_clamp(); }
    else if (g_sm_mode == SMM_SEARCH) sm_search_run();
    if (g_sm_open) sm_paint();
}

/* the Search button of the taskbar, and Windows+S: the Start menu with the search box ready */
static void sm_open(void);
static void sm_search_open(void)
{
    if (!g_sm_open) { g_sm_t_close = 0; sm_open(); }
    g_sm_force_search = TRUE;
    sm_paint();
}
