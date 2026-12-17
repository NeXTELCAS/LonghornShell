/*
 * explorer.c - the Longhorn Explorer, as in build 4074 (LHTools screenshots, measured at 1:1):
 *
 *   glass header (73 px)   round blue Back orb in a socket, small Forward orb in a capsule, the folder name in 17 px
 *                          over a crumb line, a separator, then Search (magnifier) and Favorites (star orb)
 *   Folders pane (200 px)  grey "Folders" bar with a close box, the namespace tree
 *   slate menubar (26 px)  File Edit View Tools Help
 *   blue band (65 px)      "N items / in this folder"; with a selection: task buttons, More >>, the info button
 *   filter pane (150 px)   Filter by, Storage Favorites, the View control at the bottom
 *   items                  sortable column header, group boxes, tiles (default), thumbnails, icons, list, details
 *
 * Everything is a real folder of the Windows shell (IShellFolder), read on a worker thread; Windows context menus,
 * rename, delete, copy and paste, drag and drop and change notifications work as in File Explorer. Control Panel
 * opens on the 4074 category pages. Runs as "LonghornShell.exe /explorer [path]" in its own process (one process,
 * many windows), so a problem in a folder never takes the taskbar with it.
 * Part of LonghornShell.exe; included by main.c.
 */

#define EXW_MAX 24
#define WM_EX_ENUM   (WM_APP + 40)
#define WM_EX_NOTIFY (WM_APP + 41)
#define WM_EX_THUMB  (WM_APP + 42)
#define T_EX_CARET   30
#define T_EX_REFRESH 31
#define T_EX_HOVER   32

enum { VW_THUMBS, VW_TILES, VW_ICONS, VW_LIST, VW_DETAILS, VW_STACKS, VW_COUNT };
enum { LK_FOLDER, LK_CPL, LK_CPLCAT, LK_SETTINGS };
enum {
    HP_NONE, HP_BACK, HP_FWD, HP_CRUMBBAR, HP_SEARCHBTN, HP_FAV, HP_SEARCHBOX, HP_ADDR, HP_TREEX, HP_BANDMORE, HP_BANDINFO,
    HP_FILTERBOX, HP_FAVHEAD, HP_VIEWMAIN, HP_VIEWSPIN_UP, HP_VIEWSPIN_DN, HP_CPSWITCH, HP_RENAME,
    HP_NEWTAB, HP_TAB = 40, HP_CLOSETAB = 60,
    HP_CRUMB = 100, HP_CRUMBSEP = 140, HP_MENU = 200, HP_BANDTASK = 300, HP_FAVITEM = 400, HP_COL = 500, HP_GROUP = 600, HP_LINK = 700,
    HP_STACK_BACK = 890, HP_STACK = 900
};

static const wchar_t *const VIEW_NAMES[VW_COUNT] = { L"T&humbnails", L"Tile&s", L"Ico&ns", L"&List", L"&Details", L"Stac&ks" };
#define INK 0xFF00025C

typedef struct {
    int kind, cat;
    PIDLIST_ABSOLUTE pidl;
    int scroll;
} ExLoc;

typedef struct { wchar_t name[80]; int count; BOOL collapsed; int y, first; } ExGroup;
typedef struct { wchar_t name[80]; int count; int rep; int x, y, w, h; } ExStack;
typedef struct { RECT r; int kind, arg; } ExLink;

typedef struct {
    ExLoc hist[48];
    int nhist, ihist;
    wchar_t title[260], filter[520];
} ExTab;

typedef struct ExWin {
    HWND h;
    Frame f;
    Canvas cv, pane;
    ExLoc loc;
    ExTab tabs[6], *current;
    int ntabs;
    UINT gen;
    BOOL loading, failed;
    DWORD navigation_start;
    EnumJob *enumeration;
    ExList list;
    IShellFolder *sf;
    BOOL is_computer, is_cpl_classic, fs_folder;
    int view, sort_col, sort_desc;
    BOOL groups;
    wchar_t title[260];
    int ncrumbs;
    struct { wchar_t name[80]; PIDLIST_ABSOLUTE pidl; int x0, x1; } crumbs[12];
    ExGroup grp[64];
    int ngrp;
    ExStack stacks[64];
    int nstacks;
    wchar_t stack_filter[80];
    int *order;                 /* display order of the items (filtered, sorted, grouped) */
    int norder;
    /* layout, device px, window coordinates */
    RECT rc_client, rc_tree, rc_treehead, rc_main, rc_menubar, rc_band, rc_filter, rc_content, rc_items, rc_colhead, rc_preview;
    int menu_x[5][2];
    int col_w[COL_COUNT], ncols, cols[COL_COUNT];
    ScrollBar vs, tvs;
    int content_h, cell_w, cell_h, per_row;
    /* tree */
    TreeNode *tree;
    TreeNode *rows[2048];
    int nrows, tree_hot;
    TreeNode *tree_sel;
    TreeNode crumb_menu;
    int crumb_index;
    BOOL show_tree, show_filter, fav_open;
    /* interaction */
    int hot, focus, anchor, hot_part, drop_item, down_part;
    BOOL view_focus;
    TextField filter, search, addr, rename;
    TextField *tf;
    int rename_item;
    BOOL search_open, addr_open;
    int down_x, down_y, down_item;
    BOOL maybe_drag, rubber, tree_down;
    RECT rubber_r;
    ScrollBar *sb_cap;
    wchar_t ta[64];
    DWORD ta_t;
    ExLink links[192];
    int nlinks, link_focus; /* one-based keyboard selection in Settings */
    ULONG notify;
    BOOL printable;
    BOOL tracking;
} ExWin;

static ExWin *g_exw[EXW_MAX];
static Img g_band, g_taskarrow, g_viewglyph, g_cpclassic, g_bt_icon[3];
static Img g_cpicon[12], g_cpcicon[32];
static HWND g_exhost;
static BOOL g_explorer_mode;
static BOOL g_ex_shots;

static void ex_paint_now(ExWin *e);
static void ex_navigate(ExWin *e, const ExLoc *loc, BOOL push);
static void ex_relayout(ExWin *e);
static void ex_focus_field(ExWin *e, TextField *t);
static ExWin *ex_open(PCIDLIST_ABSOLUTE pidl, int kind, int cat);
static void ex_menubar_open(ExWin *e, int idx);
static void ex_context_menu(ExWin *e, int sx, int sy, BOOL background);
static void ex_rename_start(ExWin *e, int i);
static void cp_paint(ExWin *e, Canvas *c, int ox, int oy, int w);
static void cp_side_paint(ExWin *e, Canvas *c);
static void cp_link_do(ExWin *e, int kind, int arg);
static void settings_open(const wchar_t *page);
static void about_open(void);
static int settings_windows(void);
static int prop_count(void);
static void prop_open(const wchar_t *key);
/* settings.c: the pages of Longhorn Settings (LK_SETTINGS, loc.cat = the page) */
struct ExWin;
static void set_paint(struct ExWin *e, Canvas *c, int ox, int oy, int w);
static void set_nav_paint(struct ExWin *e, Canvas *c);
static int set_nav_row_at(struct ExWin *e, int x, int y);
static void set_link_do(struct ExWin *e, int kind, int arg);
static const wchar_t *set_page_name(int p);
static const wchar_t *set_page_sub(int p);
static int set_page_count(void);
static int set_nav_page(int page);
static int set_page_index(const wchar_t *key);

/* Settings has an independent layered surface, even with opaque Explorer panes. */
static void ex_refresh_glass(ExWin *e)
{
    Frame *f = &e->f;
    BOOL clear = e->loc.kind == LK_SETTINGS && reg_dword(L"SettingsGlass", 1);
    DWORD mode = clear ? 0 : reg_dword(L"GlassBlur", 0);
    if (f->glass != mode || (!mode && !(GetWindowLongPtrW(f->h, GWL_EXSTYLE) & WS_EX_LAYERED)))
        frame_glass(f, mode);
    f->glass_panes = e->loc.kind == LK_SETTINGS ? clear : reg_dword(L"GlassPanes", 0) != 0;
    f->glass_max = clear || reg_dword(L"GlassMaximized", 0) != 0;
}
static HWND g_about;
static Canvas g_about_cv;
static void about_paint(HDC dc);
static void ex_fav_cb(int id, MenuItem *it);

static ExWin *ex_from(HWND h)
{
    for (int i = 0; i < EXW_MAX; i++) if (g_exw[i] && g_exw[i]->h == h) return g_exw[i];
    return NULL;
}

static ExItem *ex_item(ExWin *e, int i) { return (i >= 0 && i < e->list.n) ? &e->list.items[i] : NULL; }

static void ex_invalidate(ExWin *e) { if (e && e->h) InvalidateRect(e->h, NULL, FALSE); }

/* ---------------------------------------------------------------------------------------------------- Control Panel data */
typedef struct { const wchar_t *name, *icon, *target, *iconfile; } CpApplet;
typedef struct {
    const wchar_t *id, *name, *icon, *open;     /* open: a category that is one applet opens it at once */
    const wchar_t *tasks[6][2];
    CpApplet applets[9];
} CpCat;

static const CpCat CP_CATS[] = {
    { L"appearance", L"Appearance and Themes", L"cp-appearance", NULL,
      { { L"Change the computer\x2019s theme", L"lh:props:display" }, { L"Change the desktop background", L"lh:props:desktop" },
        { L"Choose a screen saver", L"lh:props:saver" }, { L"Change the screen resolution", L"lh:props:resolution" } },
      { { L"Display", L"cpc-display", L"lh:props:display", NULL }, { L"Folder Options", L"cpc-folderoptions", L"lh:props:folders", NULL },
        { L"Taskbar and Start Menu", L"cpc-taskbar", L"lh:props:taskbar", NULL }, { L"Personalization", NULL, L"lh:props:appearance", L"%SystemRoot%\\System32\\themecpl.dll" } } },
    { L"hardware", L"Hardware and Devices", L"cp-hardware", NULL,
      { { L"View installed printers or fax printers", L"control.exe printers" }, { L"Add a printer", L"ms-settings:printers" },
        { L"Add a Bluetooth or other device", L"ms-settings:bluetooth" }, { L"Change the settings of your mouse", L"control.exe main.cpl" } },
      { { L"Devices and Printers", L"cpc-printers", L"control.exe printers", NULL }, { L"Device Manager", L"cpc-hwdevices", L"devmgmt.msc", NULL },
        { L"Mouse", L"cpc-mouse", L"control.exe main.cpl", NULL }, { L"Keyboard", L"cpc-keyboard", L"control.exe keyboard", NULL },
        { L"Phone and Modem", L"cpc-phone", L"control.exe telephon.cpl", NULL }, { L"AutoPlay", L"cpc-portable", L"ms-settings:autoplay", NULL } } },
    { L"network", L"Network and Internet Connections", L"cp-network", NULL,
      { { L"Set up or change your Internet connection", L"control.exe inetcpl.cpl,,4" }, { L"Create a connection to the network at your workplace", L"ms-settings:network-vpn" },
        { L"Set up or change your home or small office network", L"ms-settings:network-status" } },
      { { L"Internet Options", NULL, L"control.exe inetcpl.cpl", L"%SystemRoot%\\System32\\inetcpl.cpl" }, { L"Network Connections", L"cpc-netconn", L"control.exe ncpa.cpl", NULL },
        { L"Network and Sharing Center", NULL, L"control.exe /name Microsoft.NetworkAndSharingCenter", L"%SystemRoot%\\System32\\netcenter.dll" },
        { L"Windows Firewall", NULL, L"control.exe firewall.cpl", L"%SystemRoot%\\System32\\FirewallControlPanel.dll" } } },
    { L"users", L"User Accounts", L"cp-users", L"control.exe userpasswords", { { NULL } }, { { NULL } } },
    { L"addremove", L"Add or Remove Programs", L"cp-addremove", L"control.exe appwiz.cpl", { { NULL } }, { { NULL } } },
    { L"datetime", L"Date, Time, Language, and Regional Options", L"cp-datetime", NULL,
      { { L"Change the date and time", L"control.exe timedate.cpl" }, { L"Change the format of numbers, dates, and times", L"control.exe intl.cpl" },
        { L"Add other languages", L"ms-settings:regionlanguage" } },
      { { L"Date and Time", L"cpc-datetime", L"control.exe timedate.cpl", NULL }, { L"Regional and Language Options", L"cpc-region", L"control.exe intl.cpl", NULL } } },
    { L"sounds", L"Sounds, Speech, and Audio Devices", L"cp-sounds", NULL,
      { { L"Adjust the system volume", L"sndvol.exe" }, { L"Change the sound scheme", L"control.exe mmsys.cpl,,2" }, { L"Change the speaker settings", L"control.exe mmsys.cpl" } },
      { { L"Sounds and Audio Devices", L"cpc-sounds", L"control.exe mmsys.cpl", NULL }, { L"Speech", L"cpc-speech", L"control.exe /name Microsoft.SpeechRecognition", NULL } } },
    { L"access", L"Accessibility Options", L"cp-access", NULL,
      { { L"Adjust the contrast for text and colors on your screen", L"ms-settings:easeofaccess-highcontrast" },
        { L"Configure Windows to work for your vision, hearing, and mobility needs", L"control.exe /name Microsoft.EaseOfAccessCenter" } },
      { { L"Accessibility Options", L"cpc-access", L"control.exe /name Microsoft.EaseOfAccessCenter", NULL } } },
    { L"performance", L"Performance and Maintenance", L"cp-performance", NULL,
      { { L"See basic information about your computer", L"lh:props:system" }, { L"Adjust visual effects", L"SystemPropertiesPerformance.exe" },
        { L"Free up space on your hard disk", L"cleanmgr.exe" }, { L"Back up your data", L"ms-settings:backup" },
        { L"Rearrange items on your hard disk to make programs run faster", L"dfrgui.exe" } },
      { { L"Administrative Tools", L"cpc-admintools", L"control.exe admintools", NULL }, { L"Scheduled Tasks", L"cpc-taskschd", L"taskschd.msc", NULL },
        { L"Power Options", L"cpc-power", L"control.exe powercfg.cpl", NULL }, { L"System", L"cpc-sysprops", L"lh:props:system", NULL } } },
    { L"parental", L"Parental Controls", L"cp-parental", L"ms-settings:family-group", { { NULL } }, { { NULL } } },
    { L"other", L"Other Control Panel Options", L"cp-other", NULL,
      { { L"Check for updates", L"ms-settings:windowsupdate" }, { L"Longhorn Control...", L"lh:settings:longhorn" } },
      { { L"Sync Center", L"cpc-sync", L"mobsync.exe", NULL }, { L"Fonts", L"cpc-fonts", L"control.exe fonts", NULL },
        { L"Task Scheduler", L"cpc-newtask", L"taskschd.msc", NULL },
        { L"Windows Update", NULL, L"ms-settings:windowsupdate", L"%SystemRoot%\\System32\\wuaueng.dll" },
        { L"Indexing Options", NULL, L"control.exe srchadmin.dll", L"%SystemRoot%\\System32\\srchadmin.dll" },
        { L"Credential Manager", NULL, L"control.exe /name Microsoft.CredentialManager", L"%SystemRoot%\\System32\\credui.dll" },
        { L"Longhorn Settings", L"cpc-taskbar", L"lh:settings", NULL } } },
};
#define CP_NCATS ((int)(sizeof(CP_CATS) / sizeof(CP_CATS[0])))

static Img *cp_applet_icon(const CpApplet *a, int slot)
{
    static Img sys[128];
    static BOOL tried[128];
    if (slot < 0 || slot >= 128) return NULL;
    if (!tried[slot]) {
        tried[slot] = TRUE;
        if (a->icon) img_load(a->icon, &sys[slot]);
        if (!sys[slot].px && a->iconfile) {
            wchar_t p[MAX_PATH];
            ExpandEnvironmentStringsW(a->iconfile, p, MAX_PATH);
            HICON hi = NULL;
            if (ExtractIconExW(p, 0, &hi, NULL, 1) && hi) { icon_to_img(hi, S(32), &sys[slot]); DestroyIcon(hi); }
        }
        if (!sys[slot].px) img_load(L"cpc-sysprops", &sys[slot]);
    }
    return sys[slot].px ? &sys[slot] : NULL;
}

/* runs a target of the Control Panel pages: "lh:..." are the Longhorn programs, the rest goes to ShellExecute */
static void cp_run(const wchar_t *target)
{
    if (!target) return;
    LOG(L"control panel: %s", target);
    if (!wcsncmp(target, L"lh:settings", 11)) { settings_open(target[11] == L':' ? target + 12 : NULL); return; }
    if (!wcsncmp(target, L"lh:props:", 9)) {
        if (g_explorer_mode) prop_open(target + 9);
        else {
            wchar_t args[128];
            _snwprintf(args, 128, L"/properties %s", target + 9);
            lh_run(args);
        }
        return;
    }
    if (!wcscmp(target, L"lh:about")) { about_open(); return; }
    wchar_t file[MAX_PATH], args[400];
    const wchar_t *sp = wcschr(target, L' ');
    if (sp && !wcsncmp(target, L"control.exe", 11)) { str_copy(file, L"control.exe", MAX_PATH); str_copy(args, sp + 1, 400); }
    else if (sp && !wcschr(target, L':')) { size_t n = (size_t)(sp - target); if (n >= MAX_PATH) n = MAX_PATH - 1; wcsncpy(file, target, n); file[n] = 0; str_copy(args, sp + 1, 400); }
    else { str_copy(file, target, MAX_PATH); args[0] = 0; }
    launch(file, args[0] ? args : NULL);
}

/* ---------------------------------------------------------------------------------------------------- assets */
static void ex_assets(void)
{
    static BOOL done;
    if (done) return;
    done = TRUE;
    places_init();
    img_load(L"ex-band", &g_band);
    img_load(L"ex-taskarrow", &g_taskarrow);
    img_load(L"ex-viewglyph", &g_viewglyph);
    img_load(L"cp-classic", &g_cpclassic);
    img_load(L"ex-newfolder", &g_bt_icon[0]);
    img_load(L"ex-print", &g_bt_icon[1]);
    img_load(L"ex-email", &g_bt_icon[2]);
    for (int i = 0; i < CP_NCATS && i < 12; i++) img_load(CP_CATS[i].icon, &g_cpicon[i]);
}

/* ---------------------------------------------------------------------------------------------------- navigation */
static BOOL pidl_is_cpl(PCIDLIST_ABSOLUTE p, BOOL *classic)
{
    wchar_t s[300];
    pidl_name(p, SIGDN_DESKTOPABSOLUTEPARSING, s, 300);
    *classic = FALSE;
    if (!_wcsicmp(s, L"::{26EE0668-A00A-44D7-9371-BEB064C98683}") || !_wcsicmp(s, L"::{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}")) return TRUE;
    if (!_wcsicmp(s, L"::{26EE0668-A00A-44D7-9371-BEB064C98683}\\0") || !_wcsicmp(s, L"::{21EC2020-3AEA-1069-A2DD-08002B30309D}")) { *classic = TRUE; return TRUE; }
    return FALSE;
}

static void loc_free(ExLoc *l) { if (l->pidl) { CoTaskMemFree(l->pidl); l->pidl = NULL; } }
static void loc_copy(ExLoc *dst, const ExLoc *src) { *dst = *src; dst->pidl = src->pidl ? ILClone(src->pidl) : NULL; }

static void ex_title_crumbs(ExWin *e)
{
    for (int i = 0; i < e->ncrumbs; i++) CoTaskMemFree(e->crumbs[i].pidl);
    e->ncrumbs = 0;
    if (e->loc.kind == LK_SETTINGS) {
        /* Keep System visible in the path to Sound and About. */
        str_copy(e->title, set_page_name(e->loc.cat), 260);
        str_copy(e->crumbs[0].name, tr(L"Settings"), 80);
        e->crumbs[0].pidl = NULL;
        int parent = set_nav_page(e->loc.cat);
        if (parent != e->loc.cat) {
            str_copy(e->crumbs[1].name, set_page_name(parent), 80);
            e->crumbs[1].pidl = NULL;
        }
        int last = parent != e->loc.cat ? 2 : 1;
        str_copy(e->crumbs[last].name, e->title, 80);
        e->crumbs[last].pidl = NULL;
        e->ncrumbs = last + 1;
        return;
    }
    if (e->loc.kind == LK_CPL || e->loc.kind == LK_CPLCAT) {
        /* 4074: "Computer > Control Panel", and "Computer > Appearance and Themes" on a category */
        str_copy(e->title, e->loc.kind == LK_CPL ? tr(L"Control Panel") : tr(CP_CATS[e->loc.cat].name), 260);
        e->crumbs[0].pidl = pidl_known(&FID_Computer);
        pidl_name(e->crumbs[0].pidl, SIGDN_NORMALDISPLAY, e->crumbs[0].name, 80);
        if (!e->crumbs[0].name[0]) str_copy(e->crumbs[0].name, tr(L"Computer"), 80);
        str_copy(e->crumbs[1].name, e->title, 80);
        e->crumbs[1].pidl = NULL;
        e->ncrumbs = 2;
        return;
    }
    pidl_name(e->loc.pidl, SIGDN_NORMALDISPLAY, e->title, 260);
    /* crumbs: the chain of parents below the desktop, the last few */
    PIDLIST_ABSOLUTE chain[32];
    int n = 0;
    PIDLIST_ABSOLUTE p = ILClone(e->loc.pidl);
    while (p && !pidl_is_desktop(p) && n < 32) {
        chain[n++] = ILClone(p);
        if (!ILRemoveLastID((PUIDLIST_RELATIVE)p)) break;
    }
    if (p) CoTaskMemFree(p);
    if (!n) { chain[n++] = pidl_desktop(); }
    int first = n > 12 ? n - 12 : 0;
    for (int i = n - 1; i >= 0; i--) {
        if (i >= n - first && first) { CoTaskMemFree(chain[i]); continue; }
        if (e->ncrumbs < 12) {
            pidl_name(chain[i], SIGDN_NORMALDISPLAY, e->crumbs[e->ncrumbs].name, 80);
            e->crumbs[e->ncrumbs].pidl = chain[i];
            e->ncrumbs++;
        } else CoTaskMemFree(chain[i]);
    }
}

static void ex_notify_register(ExWin *e)
{
    if (e->notify) { SHChangeNotifyDeregister(e->notify); e->notify = 0; }
    if (e->loc.kind != LK_FOLDER || !e->loc.pidl || g_ex_shots) return;
    SHChangeNotifyEntry ent = { e->loc.pidl, FALSE };
    e->notify = SHChangeNotifyRegister(e->h, SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery,
                                       SHCNE_ALLEVENTS & ~(SHCNE_UPDATEIMAGE), WM_EX_NOTIFY, 1, &ent);
}

static void ex_set_order(ExWin *e);

static void ex_reload(ExWin *e, BOOL keep)
{
    if (e->loc.kind != LK_FOLDER) return;
    KillTimer(e->h, T_EX_REFRESH);
    enum_release(e->enumeration);
    e->gen++;
    if (!keep) {
        exlist_free(&e->list);
        free(e->order);
        e->order = NULL;
        e->norder = 0;
        e->hot = e->focus = e->anchor = -1;
        e->vs.pos = 0;
    }
    e->enumeration = enum_start(e->h, e->gen, e->loc.pidl, e->is_computer);
    e->loading = e->enumeration != NULL;
    e->failed = !e->loading;
}

static void ex_clear_crumb_menu(ExWin *e)
{
    tree_release(e->crumb_menu.pending);
    tree_free(e->crumb_menu.kids);
    memset(&e->crumb_menu, 0, sizeof(e->crumb_menu));
}

static void ex_follow_tree(ExWin *e)
{
    if (!e->tree || !e->show_tree || e->loc.kind != LK_FOLDER) return;
    tree_request(e->h, e->tree);
    e->tree_sel = tree_reveal(e->h, e->tree, e->loc.pidl);
}

static void ex_navigate(ExWin *e, const ExLoc *where, BOOL push)
{
    if (g_ex_shots) e->navigation_start = GetTickCount();
    RemovePropW(e->h, L"LonghornItemCount");
    ex_clear_crumb_menu(e);
    KillTimer(e->h, T_EX_REFRESH);
    e->tree_sel = NULL;
    ExLoc loc;
    loc_copy(&loc, where);
    if (loc.kind == LK_FOLDER && !loc.pidl) loc.pidl = pidl_desktop();
    /* Control Panel opens on the 4074 category pages unless the classic view was chosen */
    BOOL classic = FALSE;
    if (loc.kind == LK_FOLDER && pidl_is_cpl(loc.pidl, &classic)) {
        if (!g_ex_shots && !reg_dword(L"LonghornControlPanel", 1)) {
            loc_free(&loc);
            launch(L"control.exe", NULL);
            return;
        }
        if (!classic && !reg_dword(L"ControlPanelClassic", 0)) { loc_free(&loc); loc.kind = LK_CPL; }
        else if (!classic) { loc_free(&loc); loc.pidl = pidl_parse(L"::{21EC2020-3AEA-1069-A2DD-08002B30309D}"); classic = TRUE; }
    }
    if (e->tf == &e->rename) e->tf = NULL;
    e->rename_item = -1;
    /* history */
    if (push) {
        ExTab *tab = e->current;
        if (tab->ihist >= 0 && tab->ihist < tab->nhist) tab->hist[tab->ihist].scroll = e->vs.pos;
        for (int i = tab->ihist + 1; i < tab->nhist; i++) loc_free(&tab->hist[i]);
        tab->nhist = tab->ihist + 1;
        if (tab->nhist == 48) { loc_free(&tab->hist[0]); memmove(tab->hist, tab->hist + 1, sizeof(ExLoc) * 47); tab->nhist--; }
        loc_copy(&tab->hist[tab->nhist], &loc);
        tab->ihist = tab->nhist++;
    }
    BOOL was_settings = e->loc.kind == LK_SETTINGS;
    loc_free(&e->loc);
    e->loc = loc;
    if (was_settings || loc.kind == LK_SETTINGS) {
        if (e->tf == &e->search) ex_focus_field(e, NULL);
        tf_set(&e->search, L"");
        e->search_open = loc.kind == LK_SETTINGS;
        e->search.hint = e->search_open ? tr(L"Find a setting") : tr(L"Search");
        e->nlinks = e->link_focus = 0;
        ex_refresh_glass(e);
    }
    if (e->sf) { IShellFolder_Release(e->sf); e->sf = NULL; }
    e->is_computer = FALSE;
    e->is_cpl_classic = classic;
    e->fs_folder = FALSE;
    tf_set(&e->filter, L"");
    exlist_free(&e->list);
    free(e->order);
    e->order = NULL;
    e->norder = 0;
    e->hot = e->focus = e->anchor = -1;
    e->vs.pos = 0;
    e->ngrp = 0;
    e->nstacks = 0;
    e->stack_filter[0] = 0;
    e->failed = FALSE;
    if (loc.kind == LK_FOLDER) {
        e->sf = folder_of(loc.pidl);
        PIDLIST_ABSOLUTE comp = pidl_known(&FID_Computer);
        e->is_computer = comp && ILIsEqual(comp, loc.pidl);
        if (comp) CoTaskMemFree(comp);
        wchar_t path[MAX_PATH];
        e->fs_folder = SHGetPathFromIDListW(loc.pidl, path) && path[0];
        /* the 4074 defaults: tiles everywhere, grouped in Computer, icons for the classic Control Panel and pictures */
        wchar_t key[64];
        e->view = VW_TILES;
        e->groups = e->is_computer;
        e->sort_col = COL_NAME;
        e->sort_desc = 0;
        if (classic) e->view = VW_ICONS;
        PIDLIST_ABSOLUTE pics = pidl_known(&FID_Pictures);
        if (pics && (ILIsEqual(pics, loc.pidl) || ILIsParent(pics, loc.pidl, FALSE))) e->view = VW_THUMBS;
        if (pics) CoTaskMemFree(pics);
        /* a view chosen for this folder before */
        wchar_t pname[300];
        pidl_name(loc.pidl, SIGDN_DESKTOPABSOLUTEPARSING, pname, 300);
        DWORD hsh = 5381;
        for (wchar_t *q = pname; *q; q++) hsh = hsh * 33 + (DWORD)towlower(*q);
        _snwprintf(key, 64, L"View-%08lX", (unsigned long)hsh);
        DWORD v = reg_dword(key, 0xFFFFFFFF);
        if (v != 0xFFFFFFFF) { e->view = (int)(v & 0xFF) % VW_COUNT; e->groups = (v >> 8) & 1; e->sort_col = (int)((v >> 16) & 0xFF) % COL_COUNT; e->sort_desc = (v >> 24) & 1; }
        ex_reload(e, TRUE);
        ex_notify_register(e);
        ex_follow_tree(e);
    } else {
        e->loading = FALSE;
        if (e->notify) { SHChangeNotifyDeregister(e->notify); e->notify = 0; }
        enum_release(e->enumeration);
        e->enumeration = NULL;
        e->gen++;  /* discard any pending folder enumeration */
    }
    ex_title_crumbs(e);
    str_copy(e->current->title, e->title, ARRAYSIZE(e->current->title));
    SetWindowTextW(e->h, loc.kind == LK_SETTINGS ? tr(L"Settings") : e->title);
    /* Keep taskbar and Alt+Tab in sync when moving between folders and virtual pages. */
    int place = loc.kind == LK_FOLDER ? place_id(loc.pidl, SFGAO_FOLDER | SFGAO_FILESYSTEM) : PL_CP;
    for (int k = 0; k < 2; k++) {
        HICON hi = place >= 0 && place_images[place][k].px ? place_hicon(place, S(k ? 32 : 16)) : NULL;
        if (!hi && loc.kind == LK_FOLDER) {
            SHFILEINFOW sfi = {0};
            SHGetFileInfoW((LPCWSTR)loc.pidl, 0, &sfi, sizeof(sfi),
                           SHGFI_PIDL | SHGFI_ICON | (k ? SHGFI_LARGEICON : SHGFI_SMALLICON));
            hi = sfi.hIcon;
        }
        HICON old = (HICON)SendMessageW(e->h, WM_SETICON, k ? ICON_BIG : ICON_SMALL, (LPARAM)hi);
        if (old) DestroyIcon(old);
    }
    if (cfg.sounds) play_sound(L"nav", FALSE);
    ex_relayout(e);
    if (loc.kind == LK_SETTINGS) {
        int top = S(4) + set_nav_page(loc.cat) * S(30);
        if (top < e->tvs.pos) e->tvs.pos = top - S(4);
        else if (top + S(30) > e->tvs.pos + e->tvs.page) e->tvs.pos = top + S(34) - e->tvs.page;
        sb_clamp(&e->tvs);
    }
    ex_invalidate(e);
}

static void ex_go_pidl(ExWin *e, PCIDLIST_ABSOLUTE pidl)
{
    ExLoc l = { LK_FOLDER, 0, (PIDLIST_ABSOLUTE)pidl, 0 };
    ex_navigate(e, &l, TRUE);
}

static void ex_go_cp(ExWin *e, int kind, int cat)
{
    if (!g_ex_shots && !reg_dword(L"LonghornControlPanel", 1)) { launch(L"control.exe", NULL); return; }
    ExLoc l = { kind, cat, NULL, 0 };
    ex_navigate(e, &l, TRUE);
}

static void ex_back(ExWin *e, int d)
{
    ExTab *tab = e->current;
    int i = tab->ihist + d;
    if (i < 0 || i >= tab->nhist) return;
    tab->hist[tab->ihist].scroll = e->vs.pos;
    tab->ihist = i;
    int scroll = tab->hist[i].scroll;
    ex_navigate(e, &tab->hist[i], FALSE);
    tab->hist[i].scroll = scroll;
    e->vs.pos = scroll;
}

/* Each tab owns its navigation stack. Only the visible folder enumerates
   items. ex_navigate advances the generation to discard late worker results. */
static void tab_free(ExTab *tab)
{
    for (int i = 0; i < tab->nhist; i++) loc_free(&tab->hist[i]);
}

static void tab_activate(ExWin *e, ExTab *tab)
{
    if (e->tf) ex_focus_field(e, NULL);
    e->addr_open = e->search_open = FALSE;
    tf_set(&e->search, L"");
    e->current = tab;
    if (tab->nhist) {
        ExLoc *loc = &tab->hist[tab->ihist];
        ex_navigate(e, loc, FALSE);
        if (e->show_filter && e->loc.kind == LK_FOLDER) tf_set(&e->filter, tab->filter);
        e->vs.pos = loc->scroll;
    } else {
        tab->ihist = -1;
        PIDLIST_ABSOLUTE computer = pidl_known(&FID_Computer);
        ex_go_pidl(e, computer);
        CoTaskMemFree(computer);
    }
}

static void tab_select(ExWin *e, int index)
{
    if (index < 0 || index > e->ntabs || index >= (int)ARRAYSIZE(e->tabs) || &e->tabs[index] == e->current) return;
    str_copy(e->current->filter, e->filter.s, ARRAYSIZE(e->current->filter));
    if (e->current->ihist >= 0) e->current->hist[e->current->ihist].scroll = e->vs.pos;
    if (index == e->ntabs) e->ntabs++;
    tab_activate(e, &e->tabs[index]);
}

static void tab_close(ExWin *e, int index)
{
    if (index < 0 || index >= e->ntabs) return;
    if (e->ntabs == 1) { PostMessageW(e->h, WM_CLOSE, 0, 0); return; }
    int active = (int)(e->current - e->tabs);
    tab_free(&e->tabs[index]);
    e->ntabs--;
    memmove(&e->tabs[index], &e->tabs[index+1], (e->ntabs-index)*sizeof(ExTab));
    memset(&e->tabs[e->ntabs], 0, sizeof(ExTab));
    if (active == index) tab_activate(e, &e->tabs[min(index, e->ntabs-1)]);
    else e->current = &e->tabs[active - (active > index)];
    ex_invalidate(e);
}

static void ex_up(ExWin *e)
{
    if (e->loc.kind == LK_SETTINGS && e->loc.cat) {
        int parent = set_nav_page(e->loc.cat);
        ExLoc loc = { LK_SETTINGS, parent == e->loc.cat ? 0 : parent, NULL, 0 };
        ex_navigate(e, &loc, TRUE);
        return;
    }
    if (e->loc.kind == LK_CPLCAT) { ex_go_cp(e, LK_CPL, 0); return; }
    if (e->loc.kind != LK_FOLDER || !e->loc.pidl || pidl_is_desktop(e->loc.pidl)) return;
    PIDLIST_ABSOLUTE p = ILClone(e->loc.pidl);
    if (p && ILRemoveLastID((PUIDLIST_RELATIVE)p)) ex_go_pidl(e, p);
    if (p) CoTaskMemFree(p);
}

static void ex_save_view(ExWin *e)
{
    if (g_ex_shots || e->loc.kind != LK_FOLDER) return;
    wchar_t pname[300], key[64];
    pidl_name(e->loc.pidl, SIGDN_DESKTOPABSOLUTEPARSING, pname, 300);
    DWORD hsh = 5381;
    for (wchar_t *q = pname; *q; q++) hsh = hsh * 33 + (DWORD)towlower(*q);
    _snwprintf(key, 64, L"View-%08lX", (unsigned long)hsh);
    reg_set_dword(key, (DWORD)e->view | ((DWORD)(e->groups ? 1 : 0) << 8) | ((DWORD)e->sort_col << 16) | ((DWORD)(e->sort_desc ? 1 : 0) << 24));
}

/* ---------------------------------------------------------------------------------------------------- order and groups */
static int g_order_view_groups;
static ExWin *g_order_e;

static int order_cmp(const void *pa, const void *pb)
{
    ExWin *e = g_order_e;
    const ExItem *a = &e->list.items[*(const int *)pa], *b = &e->list.items[*(const int *)pb];
    if (g_order_view_groups && a->group != b->group) return a->group - b->group;
    if (e->is_computer && a->drive != b->drive) return a->drive ? -1 : 1;
    return item_cmp_sort(a, b);
}

static void ex_set_order(ExWin *e)
{
    free(e->order);
    e->order = (int *)malloc(sizeof(int) * (size_t)(e->list.n ? e->list.n : 1));
    e->norder = 0;
    e->ngrp = 0;
    e->nstacks = 0;
    if (!e->order || e->loc.kind != LK_FOLDER) return;
    const wchar_t *q = e->filter.s;
    for (int i = 0; i < e->list.n; i++) {
        ExItem *it = &e->list.items[i];
        const wchar_t *tp = it->type[0] ? it->type : L"Other";
        BOOL match_stack = !(e->view == VW_STACKS && e->stack_filter[0]) || !_wcsicmp(tp, e->stack_filter);
        it->hide = (q[0] && !StrStrIW(it->name, q)) || !match_stack;
        if (!it->hide) e->order[e->norder++] = i;
    }
    /* groups by type, in the order of the sorted items */
    g_order_e = e;
    g_sort_col = e->sort_col;
    g_sort_desc = e->sort_desc;
    /* File names are already in memory. Keep provider ordering for virtual folders. */
    g_sort_sf = !e->fs_folder && e->sort_col == COL_NAME ? e->sf : NULL;
    g_order_view_groups = 0;
    qsort(e->order, (size_t)e->norder, sizeof(int), order_cmp);
    if (e->view == VW_STACKS && !e->stack_filter[0]) {
        for (int k = 0; k < e->norder; k++) {
            int idx = e->order[k];
            ExItem *it = &e->list.items[idx];
            const wchar_t *g = it->type[0] ? it->type : L"Other";
            int si = -1;
            for (int j = 0; j < e->nstacks; j++) if (!_wcsicmp(e->stacks[j].name, g)) { si = j; break; }
            if (si < 0 && e->nstacks < 64) {
                si = e->nstacks++;
                memset(&e->stacks[si], 0, sizeof(ExStack));
                str_copy(e->stacks[si].name, g, 80);
                e->stacks[si].rep = idx;
            }
            if (si >= 0) e->stacks[si].count++;
        }
        for (int a = 1; a < e->nstacks; a++)
            for (int b = a; b > 0 && StrCmpLogicalW(e->stacks[b - 1].name, e->stacks[b].name) > 0; b--) {
                ExStack tmp = e->stacks[b]; e->stacks[b] = e->stacks[b - 1]; e->stacks[b - 1] = tmp;
            }
    } else if (e->groups) {
        for (int k = 0; k < e->norder; k++) {
            ExItem *it = &e->list.items[e->order[k]];
            const wchar_t *g = it->type[0] ? it->type : L"Other";
            int gi = -1;
            for (int j = 0; j < e->ngrp; j++) if (!_wcsicmp(e->grp[j].name, g)) { gi = j; break; }
            if (gi < 0 && e->ngrp < 64) { gi = e->ngrp++; memset(&e->grp[gi], 0, sizeof(ExGroup)); str_copy(e->grp[gi].name, g, 80); }
            if (gi < 0) gi = e->ngrp - 1;
            it->group = gi;
            e->grp[gi].count++;
        }
        /* 4074 lists the groups by name */
        int remap[64], idx[64];
        for (int j = 0; j < e->ngrp; j++) idx[j] = j;
        for (int a = 1; a < e->ngrp; a++)
            for (int b = a; b > 0 && StrCmpLogicalW(e->grp[idx[b - 1]].name, e->grp[idx[b]].name) > 0; b--) { int t = idx[b]; idx[b] = idx[b - 1]; idx[b - 1] = t; }
        ExGroup sorted[64];
        for (int j = 0; j < e->ngrp; j++) { sorted[j] = e->grp[idx[j]]; remap[idx[j]] = j; }
        memcpy(e->grp, sorted, sizeof(ExGroup) * (size_t)e->ngrp);
        for (int k = 0; k < e->norder; k++) { ExItem *it = &e->list.items[e->order[k]]; it->group = remap[it->group]; }
        g_order_view_groups = 1;
        qsort(e->order, (size_t)e->norder, sizeof(int), order_cmp);
    }
}

/* ---------------------------------------------------------------------------------------------------- layout */
static int ex_tree_w(ExWin *e)
{
    if (e->loc.kind == LK_SETTINGS) return S(200);   /* the categories of Settings */
    if (!e->show_tree || e->loc.kind != LK_FOLDER) return 0;
    int width = e->rc_client.right - e->rc_client.left;
    return min(S(200), max(S(142), width - S(434)));
}

/* the header is a sort bar over tiles and icons (4074: Name 100, Type 76, Total Size 100, Free Space 107 px) and
   becomes real columns in Details */
static void ex_cols(ExWin *e)
{
    BOOL det = e->view == VW_DETAILS;
    static const int wc[2][4] = { { 100, 76, 100, 107 }, { 230, 150, 100, 100 } };
    static const int wf[2][4] = { { 100, 76, 100, 107 }, { 260, 90, 160, 150 } };
    int cc[4] = { COL_NAME, COL_TYPE, COL_SIZE, COL_FREE }, cf[4] = { COL_NAME, COL_SIZE, COL_TYPE, COL_DATE };
    e->ncols = 0;
    int total = 0;
    for (int i = 0; i < 4; i++) {
        e->cols[e->ncols] = e->is_computer ? cc[i] : cf[i];
        e->col_w[e->ncols] = S(e->is_computer ? wc[det][i] : wf[det][i]);
        total += e->col_w[e->ncols++];
    }
    /* All four sort commands stay in the menu. Paint and hit-test only
       columns that fit, preserving a useful name field in Details. */
    int avail = e->rc_content.right - e->rc_content.left - (det ? S(23) : S(2));
    if (total <= avail) return;
    const int minimum[] = { S(det ? 115 : 66), S(60), S(60), S(111), S(82) };
    for (int i = 0; i < 4; i++) {
        int dim = e->cols[i];
        int limit = dim == COL_SIZE && e->is_computer ? S(79) : minimum[dim];
        if (det && dim != COL_NAME) limit = max(limit, S(86));
        int cut = min(total - avail, max(0, e->col_w[i] - limit));
        e->col_w[i] -= cut;
        total -= cut;
    }
    while (total > avail && e->ncols > 1) total -= e->col_w[--e->ncols];
    e->col_w[0] = max(S(32), e->col_w[0] + avail - total);
}

static const wchar_t *col_name(ExWin *e, int col)
{
    switch (col) {
    case COL_NAME: return tr(L"Name");
    case COL_SIZE: return e->is_computer ? tr(L"Total Size") : tr(L"Size");
    case COL_TYPE: return tr(L"Type");
    case COL_DATE: return tr(L"Date Modified");
    case COL_FREE: return tr(L"Free Space");
    }
    return L"";
}

/* item positions (content coordinates, before scrolling) */
static void ex_layout_items(ExWin *e)
{
    int w = e->rc_items.right - e->rc_items.left - S(17);
    if (e->view == VW_STACKS && !e->stack_filter[0]) {
        int cw = S(136), ch = S(128), gap = S(10), x0 = S(12), y = S(10);
        int per = max(1, (w - x0) / (cw + gap));
        e->cell_w = cw; e->cell_h = ch; e->per_row = per;
        int col = 0;
        for (int s = 0; s < e->nstacks; s++) {
            e->stacks[s].x = x0 + col * (cw + gap);
            e->stacks[s].y = y;
            e->stacks[s].w = cw;
            e->stacks[s].h = ch;
            if (++col >= per) { col = 0; y += ch + gap; }
        }
        if (col) y += ch + gap;
        e->content_h = y + S(10);
        return;
    }
    int x0 = S(5), y = (e->view == VW_STACKS && e->stack_filter[0]) ? S(32) : S(4);
    switch (e->view) {
    case VW_TILES: case VW_STACKS: e->cell_w = S(256); e->cell_h = S(56); break;
    case VW_THUMBS: e->cell_w = S(112); e->cell_h = S(126); break;
    case VW_ICONS: e->cell_w = S(84); e->cell_h = S(70); break;
    case VW_LIST: e->cell_w = S(220); e->cell_h = S(20); break;
    default: e->cell_w = w; e->cell_h = S(20); break;
    }
    if (e->view == VW_TILES || e->view == VW_STACKS || e->view == VW_LIST) e->cell_w = min(e->cell_w, max(S(100), w - x0));
    int gap = e->view == VW_DETAILS ? 0 : S(2);
    int per = e->view == VW_DETAILS ? 1 : (w - x0) / (e->cell_w + gap);
    if (per < 1) per = 1;
    e->per_row = per;
    int col = 0, cur_g = -1;
    if (e->view == VW_DETAILS) { x0 = S(4); y = 0; }
    for (int k = 0; k < e->norder; k++) {
        ExItem *it = &e->list.items[e->order[k]];
        if (e->groups && e->view != VW_STACKS && it->group != cur_g) {
            if (cur_g >= 0) { if (col) y += e->cell_h + gap; y += S(11); }
            cur_g = it->group;
            e->grp[cur_g].y = y;
            e->grp[cur_g].first = k;
            y += S(22) + S(3);
            col = 0;
        }
        if (e->groups && e->view != VW_STACKS && e->grp[cur_g].collapsed) { it->w = 0; continue; }
        it->x = x0 + col * (e->cell_w + gap);
        it->y = y;
        it->w = e->view == VW_DETAILS ? w - S(4) : e->cell_w;
        it->h = e->cell_h;
        if (++col >= per) { col = 0; y += e->cell_h + gap; }
    }
    if (col) y += e->cell_h + gap;
    y += S(10);
    e->content_h = y;
}

static void ex_relayout(ExWin *e)
{
    /* A hidden filter must not keep hiding files or accept invisible keystrokes. */
    if (!e->show_filter || e->loc.kind == LK_SETTINGS) {
        if (e->tf == &e->filter) ex_focus_field(e, NULL);
        if (e->filter.n) {
            tf_set(&e->filter, L"");
            e->vs.pos = 0;
            ex_set_order(e);
        }
    }
    frame_resized(&e->f);
    RECT cl = frame_client(&e->f);
    e->rc_client = cl;
    int tw = ex_tree_w(e);
    e->rc_tree = cl;
    e->rc_tree.right = cl.left + tw;
    e->rc_treehead = e->rc_tree;
    e->rc_treehead.bottom = cl.top + S(26);
    e->rc_main = cl;
    e->rc_main.left = cl.left + (tw ? tw + S(4) : 0);
    e->rc_menubar = e->rc_main;
    e->rc_menubar.bottom = cl.top + S(26);
    e->rc_band = e->rc_main;
    e->rc_band.top = e->rc_menubar.bottom;
    e->rc_band.bottom = e->rc_band.top + S(65);
    e->rc_filter = e->rc_main;
    e->rc_filter.top = e->rc_band.bottom + S(4);
    e->rc_filter.right = e->show_filter && e->loc.kind != LK_SETTINGS ? e->rc_main.left + S(150) : e->rc_main.left;
    e->rc_content = e->rc_main;
    e->rc_content.top = e->rc_filter.top;
    e->rc_content.left = e->show_filter ? e->rc_filter.right + (e->loc.kind == LK_FOLDER ? S(4) : 0) : e->rc_main.left;
    BOOL page = e->loc.kind != LK_FOLDER;
    e->rc_colhead = e->rc_content;
    e->rc_colhead.bottom = page ? e->rc_content.top : e->rc_content.top + S(22);
    e->rc_items = e->rc_content;
    e->rc_items.top = e->rc_colhead.bottom;
    if (!page && reg_dword(L"ExplorerPreviewPane", 1) && e->rc_items.bottom - e->rc_items.top > S(140)) {
        e->rc_preview = e->rc_items;
        e->rc_preview.top = e->rc_items.bottom - S(68);
        e->rc_items.bottom = e->rc_preview.top;
    } else {
        SetRectEmpty(&e->rc_preview);
    }
    ex_cols(e);
    if (!page) ex_layout_items(e);
    e->vs.r.left = e->rc_items.right - S(17);
    e->vs.r.right = e->rc_items.right;
    e->vs.r.top = e->rc_items.top;
    e->vs.r.bottom = e->rc_items.bottom;
    e->vs.page = e->rc_items.bottom - e->rc_items.top;
    if (!page) e->vs.total = e->content_h;
    sb_clamp(&e->vs);
    /* menubar items */
    const wchar_t *const M[5] = { tr(L"File"), tr(L"Edit"), tr(L"View"), tr(L"Tools"), tr(L"Help") };
    int x = e->rc_menubar.left + S(2);
    for (int i = 0; i < 5; i++) {
        int tw2 = text_width(font(12, FW_NORMAL), M[i], (int)wcslen(M[i]));
        e->menu_x[i][0] = x;
        e->menu_x[i][1] = x + tw2 + S(24);
        x = e->menu_x[i][1];
    }
    /* tree */
    e->nrows = e->tree ? tree_flatten(e->tree, e->rows, 2048, 0) : 0;
    e->tvs.r.left = e->rc_tree.right - S(17);
    e->tvs.r.right = e->rc_tree.right;
    e->tvs.r.top = e->rc_treehead.bottom;
    e->tvs.r.bottom = e->rc_tree.bottom;
    e->tvs.page = e->tvs.r.bottom - e->tvs.r.top;
    e->tvs.total = e->loc.kind == LK_SETTINGS ? set_page_count() * S(30) + S(8) : e->nrows * S(19) + S(6);
    sb_clamp(&e->tvs);
    /* text fields */
    /* the text inside the 116x22 sunken box at the top of the pane (61 px lower on Control Panel pages) */
    int fdx = e->loc.kind != LK_FOLDER ? S(2) : S(1), fdy = e->loc.kind != LK_FOLDER ? S(61) : 0;
    e->filter.r.left = e->rc_filter.left + fdx + S(4);
    e->filter.r.top = e->rc_filter.top + fdy + S(1);
    e->filter.r.right = e->rc_filter.left + fdx + S(116) - S(3);
    e->filter.r.bottom = e->filter.r.top + S(20);
    e->search.r.left = e->f.w - S(100) - S(12) - S(180) + S(5);
    e->search.r.right = e->f.w - S(100) - S(12) - S(3);
    e->search.r.top = S(42);
    e->search.r.bottom = S(64);
    e->addr.r.left = S(85) + S(3);
    e->addr.r.right = e->f.w - S(100) - S(12) - (e->search_open ? S(190) : 0);
    e->addr.r.top = S(45);
    e->addr.r.bottom = S(65);
}

/* ---------------------------------------------------------------------------------------------------- painting: header */
typedef struct { double cx, cy, r; BOOL hot, down, dim; } OrbCtx;

static uint32_t orb_px(void *ctx, double x, double y)
{
    OrbCtx *o = (OrbCtx *)ctx;
    double u = (x - (o->cx - o->r)) / (2 * o->r), v = (y - (o->cy - o->r)) / (2 * o->r);   /* 0..1 in the box */
    /* base: radial from (38%, 45%) #7c9fbd -> #6a90b0 40% -> #43739f 80% -> #335f93 */
    double d = hypot(u - .38, v - .45) / .62;
    if (d > 1) d = 1;
    int r, g, b;
    if (d < .4) { double t = d / .4; r = (int)(0x7c + (0x6a - 0x7c) * t); g = (int)(0x9f + (0x90 - 0x9f) * t); b = (int)(0xbd + (0xb0 - 0xbd) * t); }
    else if (d < .8) { double t = (d - .4) / .4; r = (int)(0x6a + (0x43 - 0x6a) * t); g = (int)(0x90 + (0x73 - 0x90) * t); b = (int)(0xb0 + (0x9f - 0xb0) * t); }
    else { double t = (d - .8) / .2; r = (int)(0x43 + (0x33 - 0x43) * t); g = (int)(0x73 + (0x5f - 0x73) * t); b = (int)(0x9f + (0x93 - 0x9f) * t); }
    double fr = r, fg = g, fb = b;
    /* the reflection of the sky at the top, the glow of the bottom */
    double e1 = hypot((u - .42) / .75, (v - .20) / .45);
    if (e1 < 1) { double a = .85 * (1 - e1 / .75 > 0 ? 1 - e1 / .75 : 0) + .0; if (e1 < .75) { fr += (165 - fr) * a; fg += (205 - fg) * a; fb += (228 - fb) * a; } }
    double e2 = hypot((u - .5) / .70, (v - .94) / .42);
    if (e2 < .75) { double a = .9 * (1 - e2 / .75); fr += (150 - fr) * a; fg += (200 - fg) * a; fb += (235 - fb) * a; }
    double e3 = hypot((u - .28) / .38, (v - .62) / .22);
    if (e3 < .8) { double a = .4 * (1 - e3 / .8); fr += (205 - fr) * a; fg += (232 - fg) * a; fb += (240 - fb) * a; }
    double e4 = hypot((u - .72) / .30, (v - .52) / .20);
    if (e4 < .8) { double a = .3 * (1 - e4 / .8); fr += (30 - fr) * a; fg += (70 - fg) * a; fb += (120 - fb) * a; }
    if (o->hot) { fr = fr * 1.12 + 8; fg = fg * 1.12 + 8; fb = fb * 1.12 + 10; }
    if (o->down) { fr *= .88; fg *= .88; fb *= .88; }
    if (fr > 255) fr = 255;
    if (fg > 255) fg = 255;
    if (fb > 255) fb = 255;
    uint32_t c = 0xFF000000 | ((uint32_t)fr << 16) | ((uint32_t)fg << 8) | (uint32_t)fb;
    if (o->dim) c = lerp_argb(c, 0xFF8FA3B5, 90);
    return c;
}

static void draw_arrow_glyph(Canvas *c, double cx, double cy, double s, BOOL right, uint32_t top, uint32_t bot)
{
    /* a fat arrow, s = its height: head half the width, shaft 3/8 of the height */
    double w = s * 1.15, hw = w * .5, sh = s * .38;
    int x0 = (int)floor(cx - w / 2) - 1, x1 = (int)ceil(cx + w / 2) + 1, y0 = (int)floor(cy - s / 2) - 1, y1 = (int)ceil(cy + s / 2) + 1;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int in = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    double px = x + (sx + .5) / 4 - cx, py = y + (sy + .5) / 4 - cy;
                    if (right) px = -px;
                    px += w / 2;   /* 0 at the tip */
                    BOOL inside = (px >= 0 && px <= hw && fabs(py) <= px * (s / 2) / hw) || (px > hw - .5 && px <= w && fabs(py) <= sh / 2);
                    if (inside) in++;
                }
            if (in) {
                double t = (y - (cy - s / 2)) / s;
                if (t < 0) t = 0;
                if (t > 1) t = 1;
                plot_cov(c, x, y, lerp_argb(top, bot, (int)(t * 256)), in / 16.0);
            }
        }
}

static void paint_nav(ExWin *e, Canvas *c)
{
    BOOL max = e->f.max;
    double bx = SF(31), by = SF(40.5);
    /* the socket around the Back orb and the capsule of Forward */
    {
        int cx0 = S(45), cy0 = S(28), cw = S(29), ch = S(26);
        static const Stop cap[] = { { 0, 0x42465046 }, { 250, 0x2EA0A8A0 }, { 500, 0x33FFFFFF }, { 850, 0x9EFFFFFF }, { 1000, 0xBFFFFFFF } };
        static const Stop capm[] = { { 0, 0x8CFFFFFF }, { 500, 0x66C8C8C8 }, { 510, 0x59969696 }, { 1000, 0x73BEBEBE } };
        fill_rrect_fn(c, cx0, cy0, cw, ch, 0, SF(13), SF(13), 0, rowc_vgrad, &(VGradCtx){ max ? capm : cap, max ? 4 : 5, ch });
        fill_rect(c, cx0, cy0, cw - S(13), 1, 0x47000000);
        stroke_rrect(c, cx0 - S(14), cy0, cw + S(14), ch, SF(13), max ? 0x66000000 : 0x26000000);
    }
    {
        double ro = SF(19.5), ri = SF(14.5);
        for (int y = (int)(by - ro) - 1; y <= (int)(by + ro) + 1; y++)
            for (int x = (int)(bx - ro) - 1; x <= (int)(bx + ro) + 1; x++) {
                double d = hypot(x + .5 - bx, y + .5 - by);
                double cov = fmin(1, fmax(0, ro - d + .5)) - fmin(1, fmax(0, ri - d + .5));
                if (cov <= 0) continue;
                double t = (y + .5 - (by - ro)) / (2 * ro);
                uint32_t col = t < .45 ? lerp_argb(0x4D3C463C, 0x33FFFFFF, (int)(t / .45 * 256)) : lerp_argb(0x33FFFFFF, 0xD9FFFFFF, (int)((t - .45) / .55 * 256));
                if (max) col = t < .45 ? 0x55000000 : lerp_argb(0x22FFFFFF, 0x66FFFFFF, (int)((t - .45) / .55 * 256));
                plot_cov(c, x, y, col, cov);
            }
        stroke_circle(c, bx, by, ro - SF(.5), SF(1), 0x26000000);
    }
    BOOL can_back = e->current->ihist > 0, can_fwd = e->current->ihist < e->current->nhist - 1;
    OrbCtx o = { bx, by, SF(15.5), e->hot_part == HP_BACK && can_back, e->down_part == HP_BACK && e->hot_part == HP_BACK, !can_back };
    fill_disc_fn(c, bx, by, o.r, orb_px, &o);
    stroke_circle(c, bx, by, o.r - SF(.5), SF(1), 0xFF2E5091);
    stroke_circle(c, bx, by, o.r - SF(1.5), SF(1), 0x38FFFFFF);
    if (o.hot) stroke_circle(c, bx, by, o.r + SF(1.5), SF(2), 0x8078BEFF);
    draw_arrow_glyph(c, bx, by + SF(1), SF(16), FALSE, 0x8C001E46, 0x8C001E46);
    draw_arrow_glyph(c, bx, by, SF(16), FALSE, can_back ? 0xFFFFFFFF : 0x80FFFFFF, can_back ? 0xFFD2D6DA : 0x80D2D6DA);
    if (can_fwd) {
        double fx = SF(63), fy = SF(41);
        OrbCtx o2 = { fx, fy, SF(10), e->hot_part == HP_FWD, e->down_part == HP_FWD && e->hot_part == HP_FWD, FALSE };
        fill_disc_fn(c, fx, fy, o2.r, orb_px, &o2);
        stroke_circle(c, fx, fy, o2.r - SF(.5), SF(1), 0xFF2E5091);
        draw_arrow_glyph(c, fx, fy + SF(.7), SF(9), TRUE, 0x8C001E46, 0x8C001E46);
        draw_arrow_glyph(c, fx, fy, SF(9), TRUE, 0xFFFFFFFF, 0xFFD2D6DA);
    }
}

static void paint_magnifier(Canvas *c, double x, double y, double s, BOOL hot)
{
    /* the 4074 search tool: a steel ring lens with a handle (web CSS .ex-searchbtn, 30x30) */
    double k = s / 30.0;
    draw_line(c, x + 12.2 * k, y + 17.8 * k, x + 3.4 * k, y + 26.6 * k, 3.8 * k, 0xFF505254, TRUE);
    draw_line(c, x + 12.2 * k, y + 17.8 * k, x + 3.4 * k, y + 26.6 * k, 1.5 * k, 0xFFE8EAEC, TRUE);
    fill_disc(c, x + 19.2 * k, y + 10.8 * k, 10.4 * k, 0xBF404244);
    for (int j = (int)(y + .4 * k); j < (int)(y + 21.2 * k) + 1; j++)
        for (int i = (int)(x + 8.8 * k); i < (int)(x + 29.6 * k) + 1; i++) {
            double d = hypot(i + .5 - (x + 19.2 * k), j + .5 - (y + 10.8 * k));
            double cov = fmin(1, fmax(0, 9.7 * k - d + .5)) - fmin(1, fmax(0, 8.1 * k - d + .5));
            if (cov <= 0) continue;
            double t = ((i - x) / k + (j - y) / k - 9) / 20.0;
            if (t < 0) t = 0;
            if (t > 1) t = 1;
            uint32_t col = t < .45 ? lerp_argb(0xFFF2F2F2, 0xFFA4A6A8, (int)(t / .45 * 256)) : lerp_argb(0xFFA4A6A8, 0xFF616365, (int)((t - .45) / .55 * 256));
            plot_cov(c, i, j, col, cov);
        }
    fill_disc(c, x + 19.2 * k, y + 10.8 * k, 8.1 * k, 0x14FFFFFF);
    /* glassy lens: a bright upper third */
    for (int j = (int)(y + 2.7 * k); j < (int)(y + 18.9 * k) + 1; j++)
        for (int i = (int)(x + 11.1 * k); i < (int)(x + 27.3 * k) + 1; i++) {
            double d = hypot(i + .5 - (x + 19.2 * k), j + .5 - (y + 10.8 * k)), cov = 8.1 * k - d + .5;
            if (cov <= 0) continue;
            double t = (j - (y + 2.7 * k)) / (16.2 * k);
            double a = t < .34 ? .5 - t * .65 : t < .36 ? .75 : t < .42 ? .3 : .3 + (t - .42) * .26;
            plot_cov(c, i, j, with_alpha(t < .4 ? 0xFFFFFF : 0xE4ECDC, a), fmin(1, cov));
        }
    stroke_circle(c, x + 19.2 * k, y + 10.8 * k, 8.1 * k, .6 * k, 0x99585A5C);
    if (hot) stroke_circle(c, x + 19.2 * k, y + 10.8 * k, 11 * k, 2 * k, 0x80FFFFFF);
}

static uint32_t star_orb_px(void *ctx, double x, double y)
{
    OrbCtx *o = (OrbCtx *)ctx;
    double u = (x - (o->cx - o->r)) / (2 * o->r), v = (y - (o->cy - o->r)) / (2 * o->r);
    double d = hypot(u - .40, v - .45) / .62;
    if (d > 1) d = 1;
    double r = 0x5d + (0x2a - 0x5d) * d, g = 0x8f + (0x57 - 0x8f) * d, b = 0xc6 + (0x99 - 0xc6) * d;
    double e1 = hypot((u - .66) / .6, (v - .22) / .4);
    if (e1 < .75) { double a = .8 * (1 - e1 / .75); r += (200 - r) * a; g += (230 - g) * a; b += (250 - b) * a; }
    double e2 = hypot((u - .45) / .7, (v - .92) / .4);
    if (e2 < .75) { double a = .8 * (1 - e2 / .75); r += (140 - r) * a; g += (195 - g) * a; b += (235 - b) * a; }
    if (o->hot) { r = r * 1.1 + 10; g = g * 1.1 + 10; b = b * 1.1 + 10; }
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return 0xFF000000 | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void fill_star(Canvas *c, double cx, double cy, double R, double r, uint32_t top, uint32_t bot)
{
    double px[10], py[10];
    for (int i = 0; i < 10; i++) {
        double a = -M_PI / 2 + i * M_PI / 5, rr = (i & 1) ? r : R;
        px[i] = cx + cos(a) * rr;
        py[i] = cy + sin(a) * rr;
    }
    int x0 = (int)(cx - R) - 1, x1 = (int)(cx + R) + 1, y0 = (int)(cy - R) - 1, y1 = (int)(cy + R) + 1;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int in = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    double qx = x + (sx + .5) / 4, qy = y + (sy + .5) / 4;
                    BOOL inside = FALSE;
                    for (int i = 0, j = 9; i < 10; j = i++)
                        if (((py[i] > qy) != (py[j] > qy)) && (qx < (px[j] - px[i]) * (qy - py[i]) / (py[j] - py[i]) + px[i])) inside = !inside;
                    if (inside) in++;
                }
            if (in) plot_cov(c, x, y, lerp_argb(top, bot, (int)((y - y0) * 256 / (y1 - y0 + 1))), in / 16.0);
        }
}

static void paint_tools(ExWin *e, Canvas *c)
{
    int w = e->f.w;
    int sx = w - S(100);
    static const Stop sep[] = { { 0, 0x00FFFFFF }, { 200, 0xBFFFFFFF }, { 800, 0xBFFFFFFF }, { 1000, 0x00FFFFFF } };
    static const Stop sepd[] = { { 0, 0x00000000 }, { 200, 0x4D000000 }, { 800, 0x4D000000 }, { 1000, 0x00000000 } };
    fill_vgrad(c, sx, S(29), 1, S(38), sep, 4);
    fill_vgrad(c, sx + 1, S(29), 1, S(38), sepd, 4);
    paint_magnifier(c, w - S(91), S(29), SF(30), e->hot_part == HP_SEARCHBTN || e->search_open);
    /* Favorites: a blue orb with a white star in a glass socket */
    double cx = w - SF(36), cy = SF(45);
    for (int y = (int)(cy - SF(20)); y <= (int)(cy + SF(20)); y++)
        for (int x = (int)(cx - SF(20)); x <= (int)(cx + SF(20)); x++) {
            double d = hypot(x + .5 - cx, y + .5 - cy), cov = SF(20) - d + .5;
            if (cov <= 0) continue;
            double t = (y + .5 - (cy - SF(20))) / SF(40);
            uint32_t col = t < .45 ? lerp_argb(0x523C4248, 0x40FFFFFF, (int)(t / .45 * 256)) : lerp_argb(0x40FFFFFF, 0xCCFFFFFF, (int)((t - .45) / .55 * 256));
            if (e->f.max) col = t < .45 ? 0x55000000 : lerp_argb(0x22FFFFFF, 0x66FFFFFF, (int)((t - .45) / .55 * 256));
            plot_cov(c, x, y, col, fmin(1, cov));
        }
    OrbCtx o = { cx, cy, SF(15.5), e->hot_part == HP_FAV, FALSE, FALSE };
    fill_disc_fn(c, cx, cy, o.r, star_orb_px, &o);
    stroke_circle(c, cx, cy, o.r - SF(.5), SF(1), 0xFF2C55A0);
    stroke_circle(c, cx, cy, o.r - SF(1.5), SF(1), 0x40FFFFFF);
    fill_star(c, cx, cy + SF(1), SF(10), SF(4.2), 0xFFFFFFFF, 0xFFC9CED2);
}

static TextFx header_fx(const ExWin *e)
{
    TextFx fx;
    memset(&fx, 0, sizeof(fx));
    if (e->f.max) { fx.shadow = 0xCC000000; fx.sdy = S(1) > 0 ? S(1) : 1; fx.shadow_r = S(1); }
    else { fx.glow = 0xFFFFFFFF; fx.glow_r = S(5); fx.glow_boost = 140; }
    return fx;
}

/* Share the exact geometry between painting and hit testing. The first
   folder keeps the 4074 title until a second tab is opened. */
static int ex_tabs(ExWin *e, Canvas *c, int mx, int my)
{
    if (e->ntabs < 2 && e->loc.kind != LK_FOLDER) return HP_NONE;
    int x = S(84), right = e->f.w - S(116);
    int width = min(S(150), (right - x - S(30)) / e->ntabs);
    if (width < S(34)) return HP_NONE;
    int y = S(17), h = S(23);
    if (e->ntabs == 1) {
        x += min(right-x-S(30), text_width(font(17, FW_NORMAL), e->title, (int)wcslen(e->title)) + S(16));
    } else for (int i = 0; i < e->ntabs; ++i, x += width) {
        int w = width - S(3);
        BOOL active = e->current == &e->tabs[i], hot = e->hot_part == HP_TAB+i;
        if (!c) {
            if (mx >= x && mx < x+w && my >= y && my < y+h)
                return mx >= x+w-S(18) ? HP_CLOSETAB+i : HP_TAB+i;
            continue;
        }
        static const Stop selected[] = {{0,0xFFFFFFFF},{430,0xF1F4FFFF},{500,0xE6B2DAEA},{1000,0xF4DBF8FA}};
        static const Stop idle[] = {{0,0xDFF7FAFF},{450,0xBED2E0E9},{510,0xB4A6B9CD},{1000,0xD0DAE9F3}};
        fill_rrect_vgrad(c,x,y,w,h,SF(5),active || hot ? selected : idle,4);
        stroke_rrect(c,x,y,w,h,SF(5),active ? 0xFF508798 : 0x998394A1);
        if (active) fill_rect(c,x+S(4),y+h-S(3),w-S(8),S(2),0xFF419FAD);
        text_at(c,font(12, FW_NORMAL),e->tabs[i].title,x+S(6),y,w-S(24),h,
                DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,INK);
        int cx=x+w-S(10), cy=y+h/2;
        if (e->hot_part == HP_CLOSETAB+i) fill_disc(c,cx,cy,SF(7),0xFFB34132);
        uint32_t ink = e->hot_part == HP_CLOSETAB+i ? 0xFFFFFFFF : 0xFF354966;
        for (int d=-1; d<=1; d+=2) draw_line(c,cx-SF(3),cy-d*SF(3),cx+SF(3),cy+d*SF(3),SF(1.4),ink,TRUE);
    }
    if (e->ntabs < (int)ARRAYSIZE(e->tabs)) {
        if (!c && mx >= x && mx < x+S(22) && my >= y && my < y+h) return HP_NEWTAB;
        if (c) {
            int cx=x+S(11), cy=y+h/2;
            fill_disc(c,cx,cy,SF(10),0xA54A687D);
            fill_disc(c,cx,cy,SF(9),e->hot_part == HP_NEWTAB ? 0xFFB4ECFF : 0xDBF9FDFF);
            draw_line(c,cx-SF(4),cy,cx+SF(4),cy,SF(1.6),INK,TRUE);
            draw_line(c,cx,cy-SF(4),cx,cy+SF(4),SF(1.6),INK,TRUE);
        }
    }
    return HP_NONE;
}

static void paint_header(ExWin *e, Canvas *c)
{
    paint_nav(e, c);
    TextFx fx = header_fx(e);
    uint32_t ink = e->f.max ? 0xFFFFFFFF : (e->f.active ? 0xFF04053E : 0xB304053E);
    int right = e->f.w - S(100) - S(12) - (e->search_open ? S(190) : 0);
    if (!e->f.max) {
        int bg_r = e->f.w - S(106);
        if (bg_r > S(140)) {
            static const Stop hpill[] = { { 0, 0xCCF5FBFE }, { 520, 0xB8E8F4FA }, { 1000, 0xA4DCECF5 } };
            fill_rrect_vgrad(c, S(81), S(14), bg_r - S(81), S(52), SF(7), hpill, 3);
            stroke_rrect(c, S(81), S(14), bg_r - S(81), S(52), S(7), 0x88FFFFFF);
        }
    }
    RECT tr = { S(85), S(18), e->f.w - S(148), S(39) };
    if (e->ntabs == 1) text_fx(c, font(17, FW_NORMAL), e->title, tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ink, &fx);
    ex_tabs(e, c, 0, 0);
    if (e->addr_open) {
        RECT a = e->addr.r;
        fill_rrect(c, a.left - S(3), a.top - S(1), a.right - a.left + S(6), a.bottom - a.top + S(2), S(2), 0xF2FFFFFF);
        stroke_rrect(c, a.left - S(3), a.top - S(1), a.right - a.left + S(6), a.bottom - a.top + S(2), S(2), 0x8C000000);
        tf_paint(&e->addr, c);
    } else {
        /* the crumbs */
        HFONT f = font(12, FW_NORMAL);
        int x = S(85) + S(6), y = S(46), h = S(18);
        for (int i = 0; i < e->ncrumbs; i++) {
            int tw = text_width(f, e->crumbs[i].name, (int)wcslen(e->crumbs[i].name));
            if (x + tw + S(12) > right) { e->crumbs[i].x0 = e->crumbs[i].x1 = -1; continue; }
            e->crumbs[i].x0 = x;
            e->crumbs[i].x1 = x + tw + S(12);
            if (e->hot_part == HP_CRUMB + i) {
                fill_rrect(c, x, y, tw + S(12), h, S(3), e->f.max ? 0x1FFFFFFF : 0x73FFFFFF);
                stroke_rrect(c, x, y, tw + S(12), h, S(3), e->f.max ? 0x80FFFFFF : 0xE6FFFFFF);
            }
            RECT r = { x + S(6), y, x + S(6) + tw + S(2), y + h };
            text_fx(c, f, e->crumbs[i].name, r, DT_SINGLELINE | DT_VCENTER, ink, &fx);
            x += tw + S(12);
            if (i < e->ncrumbs - 1) {
                double ax = x + SF(6), ay = y + SF(5);
                uint32_t col = e->hot_part == HP_CRUMBSEP + i ? 0xFF2F62A3 : (e->f.max ? 0xFFFFFFFF : 0xFF1D2A1A);
                if (!e->f.max) fill_tri(c, ax - SF(1), ay - SF(1), ax + SF(6), ay + SF(4), ax - SF(1), ay + SF(9), 0x99FFFFFF);
                fill_tri(c, ax, ay, ax + SF(5), ay + SF(4), ax, ay + SF(8), col);
                x += S(16);
            }
        }
    }
    if (e->search_open) {
        RECT s = e->search.r;
        fill_rrect(c, s.left - S(5), s.top, s.right - s.left + S(8), s.bottom - s.top, S(3), 0xEBFFFFFF);
        stroke_rrect(c, s.left - S(5), s.top, s.right - s.left + S(8), s.bottom - s.top, S(3), 0x73000000);
        tf_paint(&e->search, c);
    }
    paint_tools(e, c);
}

/* ---------------------------------------------------------------------------------------------------- painting: panes */
/* Write the background before text/icons, so foreground detail and selections
   stay solid. The two pane types are copied into the final DIB without blending. */
static uint32_t ex_paper(const ExWin *e, BOOL navigation)
{
    if (e->f.glass || !e->f.glass_panes) return 0xFFFFFFFF;
    if (e->loc.kind == LK_SETTINGS) return navigation ? 0xF6EDF7FC : 0xFCFFFFFF;
    return navigation ? 0xCFFFFFFF : 0xE2FFFFFF;
}

static void paint_tree(ExWin *e, Canvas *c)
{
    RECT r = e->rc_tree;
    if (r.right <= r.left) return;
    if (e->loc.kind == LK_SETTINGS) { set_nav_paint(e, c); return; }
    /* "Folders": a grey bar with a navy close box */
    fill_rect(c, r.left, r.top, r.right - r.left, S(26), 0xFFA0A0A0);
    RECT hr = { r.left + S(8), r.top, r.right - S(30), r.top + S(26) };
    TextFx sh;
    memset(&sh, 0, sizeof(sh));
    sh.shadow = 0x4D000000;
    sh.sdy = S(1) > 0 ? S(1) : 1;
    text_fx(c, font(13, FW_NORMAL), tr(L"Folders"), hr, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
    int xx = r.right - S(22), xy = r.top + S(5);
    if (e->hot_part == HP_TREEX) { fill_rect(c, xx, xy, S(16), S(16), 0x4DFFFFFF); frame_rect(c, xx, xy, S(16), S(16), 0xFFFFFFFF); }
    draw_line(c, xx + SF(4.5), xy + SF(4.5), xx + SF(11.5), xy + SF(11.5), SF(2.2), 0xFF1B2A52, FALSE);
    draw_line(c, xx + SF(11.5), xy + SF(4.5), xx + SF(4.5), xy + SF(11.5), SF(2.2), 0xFF1B2A52, FALSE);
    /* rows */
    int top = r.top + S(26), w = r.right - r.left, h = r.bottom - top;
    if (h <= 0 || !canvas_make(&e->pane, w, h)) return;
    Canvas *p = &e->pane;
    set_rect(p, 0, 0, w, h, ex_paper(e, TRUE));
    HFONT f = font(12, FW_NORMAL), fu = font_u(12, FW_NORMAL);
    BOOL focus = !e->view_focus && GetFocus() == e->h && !e->tf;
    int y = S(1) - e->tvs.pos;
    for (int i = 0; i < e->nrows; i++, y += S(19)) {
        if (y + S(19) < 0 || y > h) continue;
        TreeNode *n = e->rows[i];
        /* the root has no button; each level is 19 px in: button at 6, icon at 22, name at 42 */
        int x;
        if (n->depth == 0) x = S(3);
        else {
            int bx = S(6) + (n->depth - 1) * S(19), by = y + S(5);
            if (n->has_kids && (!n->loaded || n->kids)) {
                static const Stop tg[] = { { 0, 0xFFFFFFFF }, { 1000, 0xFFDCE0E5 } };
                fill_vgrad(p, bx, by, S(9), S(9), tg, 2);
                frame_rect(p, bx, by, S(9), S(9), 0xFF91A1B1);
                int t = S(1) > 0 ? S(1) : 1;
                fill_rect(p, bx + S(2), by + S(4), S(5), t, 0xFF1C2E52);
                if (!n->expanded) fill_rect(p, bx + S(4), by + S(2), t, S(5), 0xFF1C2E52);
            }
            x = S(22) + (n->depth - 1) * S(19);
        }
        Img *ic = place_image(n->icon, S(16));
        if (ic) draw_img_at(p, ic, x, y + (S(19) - S(16)) / 2, S(16), S(16), 255);
        x += S(16) + S(2);
        int tw = text_width(f, n->name, (int)wcslen(n->name));
        int room = w - x - S(6) - (sb_needed(&e->tvs) ? S(17) : 0);
        if (room <= 0) continue;
        tw = min(tw, room);
        BOOL sel = n == e->tree_sel, hot = i == e->tree_hot;
        if (sel) {
            fill_rect(p, x, y, tw + S(5), S(19), 0xFFC5E7F6);
            if (focus) {
                for (int k = 0; k < tw + S(5); k += 2) { plot_cov(p, x + k, y, 0xFF000000, 1); plot_cov(p, x + k, y + S(19) - 1, 0xFF000000, 1); }
                for (int k = 0; k < S(19); k += 2) { plot_cov(p, x, y + k, 0xFF000000, 1); plot_cov(p, x + tw + S(5) - 1, y + k, 0xFF000000, 1); }
            }
            text_at(p, f, n->name, x + S(2), y, tw + S(2), S(19), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
        } else text_at(p, hot ? fu : f, n->name, x + S(2), y, tw + S(2), S(19), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, hot ? 0xFF1D5BBF : INK);
    }
    canvas_blit(c, p, r.left, top);
    ScrollBar sb = e->tvs;
    OffsetRect(&sb.r, 0, 0);
    sb_paint(&sb, c);
    /* the splitter */
    int sx = r.right;
    fill_rect(c, sx, r.top, S(3), r.bottom - r.top, 0xFFF4F4F4);
    fill_rect(c, sx + S(3), r.top, S(1) > 0 ? S(1) : 1, r.bottom - r.top, 0xFFB4B4B4);
    fill_rect(c, sx, r.top, S(1) > 0 ? S(1) : 1, r.bottom - r.top, 0xFFB4B4B4);
}

static void paint_menubar(ExWin *e, Canvas *c)
{
    RECT r = e->rc_menubar;
    fill_rect(c, r.left, r.top, r.right - r.left, 1, 0xFF818E9C);
    fill_rect(c, r.left, r.top + 1, r.right - r.left, r.bottom - r.top - 1, 0xFF5A6B7D);
    const wchar_t *const M[5] = { tr(L"File"), tr(L"Edit"), tr(L"View"), tr(L"Tools"), tr(L"Help") };
    TextFx sh;
    memset(&sh, 0, sizeof(sh));
    sh.shadow = 0x66000000;
    sh.sdy = S(1) > 0 ? S(1) : 1;
    sh.shadow_r = S(1);
    for (int i = 0; i < 5; i++) {
        int x0 = e->menu_x[i][0], x1 = e->menu_x[i][1];
        BOOL open = menus_open() && e->down_part == HP_MENU + i;
        if (open) {
            static const Stop st[] = { { 0, 0x40000000 }, { 1000, 0x1A000000 } };
            fill_rrect_vgrad(c, x0, r.top + S(2), x1 - x0, r.bottom - r.top - S(4), S(2), st, 2);
            stroke_rrect(c, x0, r.top + S(2), x1 - x0, r.bottom - r.top - S(4), S(2), 0x66000000);
        } else if (e->hot_part == HP_MENU + i) {
            static const Stop st[] = { { 0, 0x47FFFFFF }, { 1000, 0x1AFFFFFF } };
            fill_rrect_vgrad(c, x0, r.top + S(2), x1 - x0, r.bottom - r.top - S(4), S(2), st, 2);
            stroke_rrect(c, x0, r.top + S(2), x1 - x0, r.bottom - r.top - S(4), S(2), 0x73FFFFFF);
        }
        RECT tr = { x0, r.top + 1, x1, r.bottom - S(1) };
        text_fx(c, font(12, FW_NORMAL), M[i], tr, DT_SINGLELINE | DT_VCENTER | DT_CENTER, 0xFFFFFFFF, &sh);
    }
}

static int ex_nsel(ExWin *e)
{
    int n = 0;
    for (int i = 0; i < e->list.n; i++) if (e->list.items[i].sel && !e->list.items[i].hide) n++;
    return n;
}

static int ex_first_sel(ExWin *e)
{
    for (int k = 0; k < e->norder; k++) if (e->list.items[e->order[k]].sel) return e->order[k];
    return -1;
}

/* 22:07 of the recording: a selection trades the item count for task buttons, a 32 px icon over a bold label */
static int ex_nsel_files(ExWin *e)
{
    int n = 0;
    for (int i = 0; i < e->list.n; i++) {
        ExItem *it = &e->list.items[i];
        if (it->sel && !it->hide && (!(it->attrs & SFGAO_FOLDER) || (it->attrs & SFGAO_STREAM))) n++;
    }
    return n;
}

static const wchar_t *band_task_label(ExWin *e, int i)
{
    if (e->rc_band.right - e->rc_band.left < S(475))
        return tr(i == 0 ? L"New folder" : i == 1 ? L"Print" : L"E-mail");
    BOOL many = ex_nsel_files(e) > 1;
    switch (i) {
    case 0: return tr(L"Make a new folder");
    case 1: return tr(many ? L"Print these files" : L"Print this file");
    default: return tr(many ? L"E-mail these files" : L"E-mail this file");
    }
}

static RECT band_task_rect(ExWin *e, int i)
{
    RECT r = e->rc_band;
    int x = r.left + S(23);
    HFONT fb = font(12, FW_BOLD);
    for (int k = 0; k < i; k++) { const wchar_t *l = band_task_label(e, k); x += text_width(fb, l, (int)wcslen(l)) + S(26); }
    const wchar_t *l = band_task_label(e, i);
    RECT t = { x, r.top + S(4), x + text_width(fb, l, (int)wcslen(l)), r.top + S(64) };
    return t;
}

static BOOL band_task_enabled(ExWin *e, int i)
{
    int n = ex_nsel(e), one = n == 1 ? ex_first_sel(e) : -1;
    ExItem *it = ex_item(e, one);
    switch (i) {
    case 0: return e->fs_folder;
    case 1: return it && e->printable;
    case 2: return ex_nsel_files(e) > 0;
    }
    return FALSE;
}

static int sysicon_stock(SHSTOCKICONID id)
{
    SHSTOCKICONINFO si;
    memset(&si, 0, sizeof(si));
    si.cbSize = sizeof(si);
    if (SUCCEEDED(SHGetStockIconInfo(id, SHGSI_SYSICONINDEX, &si))) return si.iSysImageIndex;
    return -1;
}

static void paint_band(ExWin *e, Canvas *c)
{
    RECT r = e->rc_band;
    int w = r.right - r.left, h = r.bottom - r.top;
    fill_rect(c, r.left, r.top, w, h, 0xFF305AA5);
    if (g_band.px) {
        int bw = S(790) < w ? S(790) : w;
        draw_img(c, &g_band, r.left, r.top, bw, h, 0, 0, (int)((double)g_band.w * bw / S(790)), g_band.h, 255);
    }
    fill_rect(c, r.left, r.bottom - 1, w, 1, 0x1AFFFFFF);
    TextFx sh;
    memset(&sh, 0, sizeof(sh));
    sh.shadow = 0x4D00001E;
    sh.sdy = S(1) > 0 ? S(1) : 1;
    sh.shadow_r = S(1);
    int nsel = ex_nsel(e);
    if (e->loc.kind == LK_SETTINGS) {
        RECT t = { r.left + S(17), r.top + S(9), r.right - S(40), r.top + S(35) };
        text_fx(c, font(21.33, FW_NORMAL), set_page_name(e->loc.cat), t, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF, &sh);
        RECT t2 = { r.left + S(17), r.top + S(35), r.right - S(40), r.top + S(53) };
        text_fx(c, font(12, FW_NORMAL), set_page_sub(e->loc.cat), t2, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFFFFFFF, &sh);
        return;
    }
    if (nsel > 0 && !e->loading && e->loc.kind == LK_FOLDER) {
        /* the selection's task buttons: a 32 px icon over a bold label */
        HFONT fb = font(12, FW_BOLD);
        TextFx bs = sh;
        bs.shadow = 0x59000000;
        for (int i = 0; i < 3; i++) {
            RECT t = band_task_rect(e, i);
            BOOL en = band_task_enabled(e, i), hot = e->hot_part == HP_BANDTASK + i && en;
            int cx = (t.left + t.right) / 2;
            Img *im = g_bt_icon[i].px ? &g_bt_icon[i] : NULL;
            if (im) draw_img_at(c, im, cx - S(16), t.top, S(32), S(32), en ? 255 : 140);
            if (i == 0) {
                /* the sparkle of "new" */
                double sx = cx - SF(15), sy = t.top + SF(4);
                fill_disc(c, sx, sy, SF(3.5), 0xCCFFD23A);
                fill_disc(c, sx, sy, SF(1.6), 0xFFFFFBE0);
            }
            RECT lr = { t.left - S(4), t.top + S(40), t.right + S(4), t.top + S(56) };
            text_fx(c, hot ? font_u(12, FW_BOLD) : fb, band_task_label(e, i), lr, DT_SINGLELINE | DT_CENTER | DT_VCENTER, en ? 0xFFFFFFFF : 0xFF9FB0D6, en ? &bs : NULL);
        }
        RECT last = band_task_rect(e, 2);
        int mx = last.right + S(19);
        RECT mr = { mx, r.top + S(19), mx + S(60), r.top + S(35) };
        const wchar_t *more_s = tr(L"More");
        text_fx(c, e->hot_part == HP_BANDMORE ? font_u(12, FW_NORMAL) : font(12, FW_NORMAL), more_s, mr, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
        int tw = text_width(font(12, FW_NORMAL), more_s, (int)wcslen(more_s));
        double ax = mx + tw + SF(6), ay = r.top + SF(23.5);
        fill_tri(c, ax, ay, ax + SF(4), ay + SF(4), ax, ay + SF(8), 0xFFFFFFFF);
        fill_tri(c, ax + SF(5), ay, ax + SF(9), ay + SF(4), ax + SF(5), ay + SF(8), 0xFFFFFFFF);
        /* the info button */
        int ix = r.right - S(11) - S(20), iy = r.top + S(5);
        static const Stop ib[] = { { 0, 0x47FFFFFF }, { 1000, 0x1FFFFFFF } };
        static const Stop ibh[] = { { 0, 0x73FFFFFF }, { 1000, 0x33FFFFFF } };
        fill_rrect_vgrad(c, ix, iy, S(20), S(16), S(3), e->hot_part == HP_BANDINFO ? ibh : ib, 2);
        stroke_rrect(c, ix, iy, S(20), S(16), S(3), 0x59FFFFFF);
        RECT irr = { ix, iy, ix + S(20), iy + S(16) };
        text_fx(c, font_px(L"Georgia", S(11), FW_BOLD, FALSE), L"i", irr, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF, NULL);
    } else {
        wchar_t big[32], unit[32];
        const wchar_t *line = tr(e->loading ? L"Searching this folder" : e->failed ? L"cannot be opened" : L"in this folder");
        int count = e->loc.kind == LK_FOLDER ? e->norder : e->nlinks;
        BOOL filtered = e->loc.kind != LK_FOLDER && e->filter.n;
        if (filtered) { count = e->nlinks; line = tr(L"matching the filter"); }
        if (e->loading) { big[0] = 0; str_copy(unit, tr(L"Loading\u2026"), 32); }
        else { _snwprintf(big, 32, L"%d", count); str_copy(unit, tr(count == 1 ? L"item" : L"items"), 32); }
        if (e->loc.kind != LK_FOLDER && !filtered) {
            count = e->nlinks;
            _snwprintf(big, 32, L"%d", count);
            str_copy(unit, tr(e->loc.kind == LK_CPL ? L"categories" : count == 1 ? L"item" : L"items"), 32);
            line = tr(e->loc.kind == LK_CPL ? L"in Control Panel" : L"in this category");
        }
        HFONT fbig = font(24, FW_NORMAL), funit = font(16, FW_NORMAL);
        int x = r.left + S(17), bw = big[0] ? text_width(fbig, big, (int)wcslen(big)) : 0;
        if (big[0]) {
            RECT b = { x, r.top + S(5), x + bw + S(4), r.top + S(35) };
            text_fx(c, fbig, big, b, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
            x += bw + S(5);
        }
        RECT u = { x, r.top + S(9), r.right - S(20), r.top + S(37) };
        text_fx(c, funit, unit, u, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
        RECT l = { r.left + S(17), r.top + S(34), r.right - S(20), r.top + S(52) };
        text_fx(c, font(13.33, FW_NORMAL), line, l, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &sh);
    }
    /* the 4 px rule under the band, across the main area */
    int y = r.bottom;
    fill_rect(c, r.left, y, w, 1, 0xFFB4B4B4);
    fill_rect(c, r.left, y + 1, w, 2, 0xFFF4F4F4);
    fill_rect(c, r.left, y + 3, w, 1, 0xFFB4B4B4);
}

static const struct { const wchar_t *name; const GUID *id; } FAVS[] = {
    { L"Documents", &FID_Documents }, { L"Pictures", &FID_Pictures }, { L"Music", &FID_Music }, { L"Videos", &FID_Videos },
    { L"Downloads", &FID_Downloads }, { L"Desktop", &FID_Desktop },
};

static int fav_icon(int i)
{
    static int ic[6] = { -2, -2, -2, -2, -2, -2 };
    if (ic[i] == -2) {
        PIDLIST_ABSOLUTE p = pidl_known(FAVS[i].id);
        ic[i] = p ? place_icon(p, SFGAO_FOLDER | SFGAO_FILESYSTEM) : -1;
        if (p) CoTaskMemFree(p);
    }
    return ic[i];
}

static void paint_filter(ExWin *e, Canvas *c)
{
    RECT r = e->rc_filter;
    if (r.right <= r.left) return;
    set_rect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, ex_paper(e, TRUE));
    if (e->loc.kind != LK_FOLDER) cp_side_paint(e, c);
    RECT fb = { r.left + S(e->loc.kind != LK_FOLDER ? 2 : 1), e->filter.r.top - S(1), r.left + S(e->loc.kind != LK_FOLDER ? 2 : 1) + S(116), e->filter.r.bottom + S(1) };
    sunken_box(c, fb.left, fb.top, fb.right - fb.left, fb.bottom - fb.top, e->tf == &e->filter);
    e->filter.hint = tr(L"Filter by");
    e->filter.ink = INK;
    tf_paint(&e->filter, c);
    if (e->loc.kind == LK_FOLDER) {
        /* Storage Favorites */
        int y = fb.bottom + S(7), x = r.left + S(1);
        if (e->hot_part == HP_FAVHEAD) {
            static const Stop hs[] = { { 0, 0xFFF7FBFF }, { 1000, 0xFFE6F0FB } };
            fill_rrect_vgrad(c, x, y, S(130), S(19), S(3), hs, 2);
            stroke_rrect(c, x, y, S(130), S(19), S(3), 0xFFB9D3EE);
        }
        double pcx = x + SF(9), pcy = y + SF(9.5);
        fill_disc(c, pcx, pcy, SF(5.5), 0xFF8C96A1);
        fill_disc(c, pcx, pcy, SF(4.6), 0xFFDCE0E5);
        fill_disc(c, pcx - SF(1), pcy - SF(1), SF(2.5), 0xFFFFFFFF);
        fill_rect(c, (int)(pcx - SF(2.5)), (int)pcy, S(5), S(1) > 0 ? S(1) : 1, 0xFF4A525A);
        if (!e->fav_open) fill_rect(c, (int)pcx, (int)(pcy - SF(2.5)), S(1) > 0 ? S(1) : 1, S(5), 0xFF4A525A);
        text_at(c, font(12, FW_NORMAL), tr(L"Storage Favorites"), x + S(19), y, S(120), S(19), DT_SINGLELINE | DT_VCENTER, INK);
        if (e->fav_open) {
            y += S(21);
            for (int i = 0; i < 6; i++, y += S(20)) {
                int ix = x + S(10);
                if (e->hot_part == HP_FAVITEM + i) {
                    static const Stop hs[] = { { 0, 0xFFF7FBFF }, { 1000, 0xFFE6F0FB } };
                    fill_rrect_vgrad(c, ix, y, S(126), S(19), S(3), hs, 2);
                    stroke_rrect(c, ix, y, S(126), S(19), S(3), 0xFFB9D3EE);
                }
                Img *im = place_image(fav_icon(i), S(16));
                if (im) draw_img_at(c, im, ix + S(3), y + S(2), S(16), S(16), 255);
                text_at(c, font(12, FW_NORMAL), tr(FAVS[i].name), ix + S(24), y, S(100), S(19), DT_SINGLELINE | DT_VCENTER, e->hot_part == HP_FAVITEM + i ? 0xFF1D5BBF : INK);
            }
        }
    }
    {
        /* the View control: tiles glyph and "View", a divider, the spin arrows */
        int vx = r.left + S(e->loc.kind == LK_FOLDER ? 1 : 2), vy = r.bottom - S(25), vw = S(77), vh = S(22);
        static const Stop vg[] = { { 0, 0xFFFEFEFE }, { 450, 0xFFFEFEFE }, { 500, 0xFFF9F9F9 }, { 920, 0xFFF2F2F2 }, { 1000, 0xFFF6F6F6 } };
        fill_rrect_vgrad(c, vx, vy, vw, vh, S(3), vg, 5);
        stroke_rrect(c, vx, vy, vw, vh, S(3), 0xFFD3DDE2);
        stroke_rrect(c, vx + 1, vy + 1, vw - 2, vh - 2, S(2), 0xFFD3DDE2);
        if (e->hot_part == HP_VIEWMAIN) fill_rect(c, vx + S(2), vy + S(2), S(56), vh - S(4), 0x8CC4DEF6);
        if (e->hot_part == HP_VIEWSPIN_UP || e->hot_part == HP_VIEWSPIN_DN)
            fill_rect(c, vx + S(60), e->hot_part == HP_VIEWSPIN_UP ? vy + S(2) : vy + vh / 2, S(15), vh / 2 - S(2), 0x8CC4DEF6);
        fill_rect(c, vx + S(58), vy + S(2), S(2), vh - S(4), 0xFFB4C5D0);
        if (g_viewglyph.px) draw_img_at(c, &g_viewglyph, vx + S(6), vy + S(5), S(11), S(12), 255);
        text_at(c, font(12, FW_NORMAL), tr(L"View"), vx + S(27), vy, S(30), vh, DT_SINGLELINE | DT_VCENTER, 0xFF34445E);
        double ax = vx + SF(63.5), ay = vy + SF(3);
        fill_tri(c, ax, ay + SF(4), ax + SF(7), ay + SF(4), ax + SF(3.5), ay, 0xFF0D1F43);
        fill_tri(c, ax, ay + SF(11), ax + SF(7), ay + SF(11), ax + SF(3.5), ay + SF(15), 0xFF0D1F43);
    }
    /* the rule between the pane and the items (Control Panel pages have none) */
    if (e->loc.kind != LK_FOLDER) return;
    int x = r.right;
    fill_rect(c, x, r.top, S(1) > 0 ? S(1) : 1, r.bottom - r.top, 0xFFB4B4B4);
    fill_rect(c, x + S(1), r.top, S(2), r.bottom - r.top, 0xFFF4F4F4);
    fill_rect(c, x + S(3), r.top, S(1) > 0 ? S(1) : 1, r.bottom - r.top, 0xFFB4B4B4);
}

static void paint_colhead(ExWin *e, Canvas *c)
{
    RECT r = e->rc_colhead;
    if (r.bottom <= r.top) return;
    fill_rect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, 0xFFFBFBFB);
    fill_rect(c, r.left, r.top, r.right - r.left, 1, 0xFFFFFFFF);
    fill_rect(c, r.left, r.bottom - S(2), r.right - r.left, S(2), 0xFFE7E7E7);
    int x = r.left + S(2);
    fill_rect(c, r.left, r.top + S(1), 1, r.bottom - r.top - S(3), 0xFFEEEEEE);
    fill_rect(c, r.left + 1, r.top + S(1), 1, r.bottom - r.top - S(3), 0xFFE6E6E6);
    for (int i = 0; i < e->ncols; i++) {
        int w = e->col_w[i];
        if (e->hot_part == HP_COL + i) {
            static const Stop hs[] = { { 0, 0xFFF8FCFF }, { 1000, 0xFFE4F0FB } };
            fill_vgrad(c, x, r.top + S(1), w - S(2), r.bottom - r.top - S(3), hs, 2);
        }
        text_at(c, font(12, FW_NORMAL), col_name(e, e->cols[i]), x + S(7), r.top, w - S(26), r.bottom - r.top - S(2), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
        if (e->cols[i] == e->sort_col) {
            int tw = text_width(font(12, FW_NORMAL), col_name(e, e->cols[i]), (int)wcslen(col_name(e, e->cols[i])));
            double ax = x + S(7) + tw + SF(10), ay = r.top + SF(7.5);
            if (!e->sort_desc) fill_tri(c, ax, ay + SF(5), ax + SF(10), ay + SF(5), ax + SF(5), ay, 0xFF9AA3AC);
            else fill_tri(c, ax, ay, ax + SF(10), ay, ax + SF(5), ay + SF(5), 0xFF9AA3AC);
        }
        x += w;
        fill_rect(c, x - S(2), r.top + S(1), 1, r.bottom - r.top - S(3), 0xFFEEEEEE);
        fill_rect(c, x - S(1), r.top + S(1), 1, r.bottom - r.top - S(3), 0xFFE6E6E6);
    }
}

static void sel_box(Canvas *c, int x, int y, int w, int h, int state)   /* 1 hot, 2 selected, 3 selected without focus, 4 drop */
{
    static const Stop hot[] = { { 0, 0xFFF7FBFF }, { 1000, 0xFFE6F0FB } };
    static const Stop sel[] = { { 0, 0xFFDCF4FC }, { 1000, 0xFFBDEDFC } };
    static const Stop nof[] = { { 0, 0xFFF8F8F8 }, { 1000, 0xFFE8EAEC } };
    static const Stop drp[] = { { 0, 0xFFCFE3F8 }, { 1000, 0xFFB9D5F2 } };
    const Stop *st = state == 1 ? hot : state == 2 ? sel : state == 3 ? nof : drp;
    uint32_t border = state == 1 ? 0xFFB9D3EE : state == 2 ? 0xFF9FD0E6 : state == 3 ? 0xFFD0D4D8 : 0xFF3A78C9;
    fill_rrect_vgrad(c, x, y, w, h, S(3), st, 2);
    stroke_rrect(c, x, y, w, h, S(3), border);
}

static void fmt_date(const FILETIME *ft, wchar_t *out, int n)
{
    out[0] = 0;
    if (!ft->dwLowDateTime && !ft->dwHighDateTime) return;
    FILETIME lt;
    SYSTEMTIME st;
    FileTimeToLocalFileTime(ft, &lt);
    FileTimeToSystemTime(&lt, &st);
    wchar_t d[64], t[32];
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, d, 64, NULL);
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, t, 32);
    _snwprintf(out, (size_t)n, L"%s %s", d, t);
}

static void paint_items(ExWin *e, Canvas *c)
{
    RECT r = e->rc_items;
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0 || !canvas_make(&e->pane, w, h)) return;
    Canvas *p = &e->pane;
    set_rect(p, 0, 0, w, h, ex_paper(e, FALSE));
    if (e->loc.kind != LK_FOLDER) {
        e->nlinks = 0;
        if (e->loc.kind == LK_SETTINGS) {
            set_paint(e, p, S(14), -e->vs.pos, w - S(17) - S(28));
            if (e->link_focus && e->link_focus <= e->nlinks && GetFocus() == e->h) {
                RECT link = e->links[e->link_focus-1].r;
                frame_rect(p, link.left-S(2), link.top-e->vs.pos-S(1), link.right-link.left+S(4), link.bottom-link.top+S(2), 0xFF407997);
            }
        } else cp_paint(e, p, 0, -e->vs.pos, w - S(17));
        canvas_blit(c, p, r.left, r.top);
        sb_paint(&e->vs, c);
        return;
    }
    int oy = -e->vs.pos;
    HFONT f = font(12, FW_NORMAL);
    BOOL focus = GetFocus() == e->h && e->view_focus && !e->tf;
    if (e->view == VW_STACKS && !e->stack_filter[0]) {
        for (int s = 0; s < e->nstacks; s++) {
            ExStack *st = &e->stacks[s];
            int sx = st->x, sy = st->y + oy, sw = st->w, sh = st->h;
            if (sy > h || sy + sh < 0) continue;
            BOOL hot = e->hot_part == HP_STACK + s;
            if (hot) sel_box(p, sx, sy, sw, sh, 1);
            /* 3 layered white-bordered 4074 stack cards */
            int cw = S(84), ch = S(68);
            int cx = sx + (sw - cw) / 2, cy = sy + S(12);
            for (int layer = 2; layer >= 0; layer--) {
                int ox2 = cx + layer * S(4) - S(4), oy2 = cy - layer * S(3) + S(3);
                fill_rrect(p, ox2 + S(2), oy2 + S(2), cw, ch, SF(3), 0x2A000000);
                fill_rrect(p, ox2, oy2, cw, ch, SF(3), layer == 0 ? 0xFFFFFFFF : 0xFFF5F8FC);
                stroke_rrect(p, ox2, oy2, cw, ch, SF(3), hot && layer == 0 ? 0xFF5B9CD6 : 0xFFB0BECB);
            }
            ExItem *rep = ex_item(e, st->rep);
            if (rep) {
                Img *ic = rep->thumb.px ? &rep->thumb : place_image(rep->icon, S(48));
                if (ic) draw_img_at(p, ic, cx + (cw - S(48)) / 2 - S(4), cy + (ch - S(48)) / 2 + S(3), S(48), S(48), 255);
            }
            wchar_t cnt[32];
            _snwprintf(cnt, 32, L"%d %s", st->count, st->count == 1 ? tr(L"item") : tr(L"items"));
            text_at(p, font(11.5, FW_BOLD), st->name, sx + S(4), cy + ch + S(8), sw - S(8), S(16), DT_SINGLELINE | DT_CENTER | DT_END_ELLIPSIS, INK);
            text_at(p, font(10.5, FW_NORMAL), cnt, sx + S(4), cy + ch + S(24), sw - S(8), S(15), DT_SINGLELINE | DT_CENTER | DT_END_ELLIPSIS, 0xFF5A6D84);
        }
        if (!e->loading && !e->nstacks) {
            text_at(p, f, tr(L"This folder is empty."), S(16), S(14), w - S(40), S(20), DT_SINGLELINE | DT_VCENTER, 0xFF6B7480);
        }
        canvas_blit(c, p, r.left, r.top);
        sb_paint(&e->vs, c);
        return;
    }
    if (e->view == VW_STACKS && e->stack_filter[0]) {
        int py = S(4) + oy;
        if (py + S(22) >= 0 && py < h) {
            BOOL hot = e->hot_part == HP_STACK_BACK;
            static const Stop pb[] = { { 0, 0xFFEAF4FC }, { 1000, 0xFFC8E0F4 } };
            static const Stop pbh[] = { { 0, 0xFFF4FAFF }, { 1000, 0xFFD8ECFC } };
            fill_rrect_vgrad(p, S(8), py, S(116), S(22), SF(11), hot ? pbh : pb, 2);
            stroke_rrect(p, S(8), py, S(116), S(22), SF(11), hot ? 0xFF4C8AC9 : 0xFF8CB4D6);
            text_at(p, font(11, FW_BOLD), tr(L"\u2190 All Stacks"), S(14), py, S(104), S(22), DT_SINGLELINE | DT_CENTER | DT_VCENTER, INK);
            wchar_t hdr[128];
            _snwprintf(hdr, 128, tr(L"Stack: %s (%d)"), e->stack_filter, e->norder);
            text_at(p, font(12, FW_BOLD), hdr, S(132), py, w - S(150), S(22), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF2A4A73);
        }
    }
    if (e->groups && e->view != VW_STACKS) {
        for (int g = 0; g < e->ngrp; g++) {
            int gy = e->grp[g].y + oy, gx = S(5), gw = w - S(17) - S(10);
            if (gy > h || gy + S(22) < 0) continue;
            BOOL hot = e->hot_part == HP_GROUP + g;
            uint32_t gl = hot ? 0xFFD4EDF6 : 0xFFDEDEDE, gl2 = hot ? 0xFFC1ECFC : 0xFFD6D6D6, gh = hot ? 0xFFF0FCFD : 0xFFF6F6F6, gb = hot ? 0xFFE5F6FE : 0xFFECECEC, gs = hot ? 0xFFC6E2F0 : 0xFFD2D2D2;
            Stop body[] = { { 0, gb }, { 136, gb }, { 590, 0xFFEEEEEE }, { 772, 0xFFF4F4F4 }, { 1000, 0xFFFFFFFF } };
            fill_rrect_fn(p, gx, gy, gw, S(22), SF(3), SF(3), 0, 0, rowc_vgrad, &(VGradCtx){ body, 5, S(22) });
            fill_rect(p, gx + S(2), gy, gw - S(4), 1, gl);
            fill_rect(p, gx + 1, gy + 1, gw - 2, 1, gl2);
            fill_rect(p, gx + 1, gy + 2, gw - 2, 1, gh);
            Stop side[] = { { 0, gs }, { 350, gs }, { 1000, 0x00FFFFFF } };
            fill_vgrad(p, gx, gy + S(2), 1, S(20), side, 3);
            fill_vgrad(p, gx + gw - 1, gy + S(2), 1, S(20), side, 3);
            wchar_t label[100];
            _snwprintf(label, 100, L"%s (%d)", e->grp[g].name, e->grp[g].count);
            text_at(p, f, label, gx + S(8), gy + S(4), gw - S(40), S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
            double ax = gx + gw - SF(13), ay = gy + SF(9);
            uint32_t ac = hot ? 0xFF2F62A3 : 0xFF646A6C;
            if (!e->grp[g].collapsed) fill_tri(p, ax, ay + SF(4), ax + SF(7), ay + SF(4), ax + SF(3.5), ay, ac);
            else fill_tri(p, ax, ay, ax + SF(7), ay, ax + SF(3.5), ay + SF(4), ac);
        }
    }
    int icon_px = (e->view == VW_TILES || e->view == VW_STACKS) ? S(48) : e->view == VW_THUMBS ? S(96) : e->view == VW_ICONS ? S(32) : S(16);
    for (int k = 0; k < e->norder; k++) {
        int idx = e->order[k];
        ExItem *it = &e->list.items[idx];
        if (!it->w) continue;
        int x = it->x, y = it->y + oy;
        if (y > h || y + it->h < 0) continue;
        int state = idx == e->drop_item ? 4 : it->sel ? (focus ? 2 : 3) : (idx == e->hot ? 1 : 0);
        int bx = x, bw = it->w;
        if (e->view == VW_LIST) { int tw = text_width(f, it->name, (int)wcslen(it->name)); bw = S(24) + tw + S(6); if (bw > it->w) bw = it->w; }
        if (state) sel_box(p, bx, y, bw, it->h, state);
        if (focus && idx == e->focus && !it->sel) {
            for (int q = 0; q < bw; q += 2) { plot_cov(p, bx + q, y, 0xFF808080, 1); plot_cov(p, bx + q, y + it->h - 1, 0xFF808080, 1); }
        }
        int ghost = (it->attrs & (SFGAO_HIDDEN | SFGAO_GHOSTED)) ? 140 : 255;
        Img *ic = NULL;
        if (e->view == VW_THUMBS && it->thumb.px) ic = &it->thumb;
        else ic = place_image(it->icon, icon_px);
        uint32_t ink = INK;
        switch (e->view) {
        case VW_TILES:
        case VW_STACKS: {
            if (ic) draw_img_at(p, ic, x + S(3), y + (it->h - S(4) - S(48)) / 2, S(48), S(48), ghost);
            int tx = x + S(3) + S(48) + S(4), tw = it->w - (tx - x) - S(4);
            /* 4074 tiles: the name, then "Type: File Folder"; drives: how full they are and the free space */
            wchar_t l2[128] = L"", l3[128] = L"", v[64];
            if (it->drive && it->cap) {
                _snwprintf(l2, 128, tr(L"Percent Full: %d%%"), (int)((it->cap - it->free) * 100 / it->cap));
                fmt_size(it->free, v, 64);
                _snwprintf(l3, 128, tr(L"Free Space: %s"), v);
            } else {
                if (it->type[0]) _snwprintf(l2, 128, tr(L"Type: %s"), it->type);
                if (!(it->attrs & SFGAO_FOLDER) && it->size) { fmt_size(it->size, v, 64); _snwprintf(l3, 128, tr(L"Size: %s"), v); }
            }
            int lines = 1 + (l2[0] ? 1 : 0) + (l3[0] ? 1 : 0);
            int ty = y + (it->h - S(4) - lines * S(16)) / 2 + S(1);
            text_at(p, f, it->name, tx, ty, tw, S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ink);
            if (l2[0]) text_at(p, f, l2, tx, ty + S(16), tw, S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ink);
            if (l3[0]) text_at(p, f, l3, tx, ty + S(32), tw, S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ink);
            break;
        }
        case VW_THUMBS: {
            int bxx = x + (it->w - S(98)) / 2, byy = y + S(4);
            if (it->thumb.px) {
                fill_rect(p, bxx, byy, S(98), S(98), 0xFFFFFFFF);
                frame_rect(p, bxx, byy, S(98), S(98), 0xFFC3C9CF);
                fill_rect(p, bxx + S(98), byy + S(2), S(1) > 0 ? S(1) : 1, S(98), 0x26000000);
                fill_rect(p, bxx + S(2), byy + S(98), S(98), S(1) > 0 ? S(1) : 1, 0x26000000);
                double k2 = fmin((double)S(92) / it->thumb.w, (double)S(92) / it->thumb.h);
                int dw = (int)(it->thumb.w * k2), dh = (int)(it->thumb.h * k2);
                draw_img_at(p, &it->thumb, bxx + (S(98) - dw) / 2, byy + (S(98) - dh) / 2, dw, dh, ghost);
            } else {
                Img *im = place_image(it->icon, S(64));
                if (im) draw_img_at(p, im, x + (it->w - S(64)) / 2, byy + S(17), S(64), S(64), ghost);
            }
            text_at(p, f, it->name, x + S(4), y + S(106), it->w - S(8), S(16), DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS, ink);
            break;
        }
        case VW_ICONS:
            if (ic) draw_img_at(p, ic, x + (it->w - S(32)) / 2, y + S(4), S(32), S(32), ghost);
            text_at(p, f, it->name, x + S(2), y + S(38), it->w - S(4), S(30), DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS, ink);
            break;
        case VW_LIST:
            if (ic) draw_img_at(p, ic, x + S(3), y + S(2), S(16), S(16), ghost);
            text_at(p, f, it->name, x + S(23), y, it->w - S(26), it->h, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ink);
            break;
        case VW_DETAILS: {
            int cx = x;
            for (int ci = 0; ci < e->ncols; ci++) {
                int cw = e->col_w[ci];
                wchar_t cell[128] = L"";
                int col = e->cols[ci];
                if (col == COL_NAME) {
                    if (ic) draw_img_at(p, ic, cx + S(2), y + S(2), S(16), S(16), ghost);
                    text_at(p, f, it->name, cx + S(22), y, cw - S(26), it->h, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ink);
                } else {
                    if (col == COL_SIZE) { if (it->drive) fmt_size(it->cap, cell, 128); else if (!(it->attrs & SFGAO_FOLDER) && it->size) fmt_size(it->size, cell, 128); }
                    else if (col == COL_TYPE) str_copy(cell, it->type, 128);
                    else if (col == COL_DATE) fmt_date(&it->mtime, cell, 128);
                    else if (col == COL_FREE && it->drive) fmt_size(it->free, cell, 128);
                    text_at(p, f, cell, cx + S(7), y, cw - S(14), it->h, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | (col == COL_SIZE || col == COL_FREE ? DT_RIGHT : 0), 0xFF555555);
                }
                cx += cw;
            }
            break;
        }
        }
        /* the shortcut arrow */
        if ((it->attrs & SFGAO_LINK) && e->view != VW_THUMBS) {
            static int link = -2;
            if (link == -2) link = sysicon_stock(SIID_LINK);
            Img *la = sysicon(link, e->view == VW_TILES ? S(16) : e->view == VW_ICONS ? S(16) : S(16));
            int lx = e->view == VW_TILES ? x + S(3) : e->view == VW_ICONS ? x + (it->w - S(32)) / 2 : (e->view == VW_DETAILS ? x + S(2) : x + S(3));
            int ly = e->view == VW_TILES ? y + (it->h - S(4) - S(48)) / 2 + S(32) : e->view == VW_ICONS ? y + S(20) : y + S(2);
            if (la && (e->view == VW_TILES || e->view == VW_ICONS)) draw_img_at(p, la, lx, ly, S(16), S(16), 255);
        }
    }
    if (!e->loading && !e->norder) {
        const wchar_t *msg = e->failed ? tr(L"Windows cannot open this location.") : e->filter.n ? tr(L"No items match the filter.") : tr(L"This folder is empty.");
        text_at(p, f, msg, S(16), S(14), w - S(40), S(20), DT_SINGLELINE | DT_VCENTER, 0xFF6B7480);
    }
    if (e->rubber) {
        RECT rr = e->rubber_r;
        OffsetRect(&rr, -r.left, -r.top);
        fill_rect(p, rr.left, rr.top, rr.right - rr.left, rr.bottom - rr.top, 0x333399FF);
        frame_rect(p, rr.left, rr.top, rr.right - rr.left, rr.bottom - rr.top, 0xFF3399FF);
    }
    canvas_blit(c, p, r.left, r.top);
    sb_paint(&e->vs, c);
    /* the rename box over the item's name */
    if (e->tf == &e->rename) {
        RECT b = e->rename.r;
        fill_rect(c, b.left - S(2), b.top - S(1), b.right - b.left + S(4), b.bottom - b.top + S(2), 0xFFFFFFFF);
        frame_rect(c, b.left - S(2), b.top - S(1), b.right - b.left + S(4), b.bottom - b.top + S(2), 0xFF000000);
        tf_paint(&e->rename, c);
    }
}

static void paint_preview(ExWin *e, Canvas *c)
{
    RECT r = e->rc_preview;
    if (r.right <= r.left || r.bottom <= r.top) return;
    int w = r.right - r.left, h = r.bottom - r.top;
    static const Stop bg[] = { { 0, 0xFFF2F7FC }, { 450, 0xFFE5F0FA }, { 1000, 0xFFD2E4F5 } };
    fill_vgrad(c, r.left, r.top, w, h, bg, 3);
    fill_rect(c, r.left, r.top, w, 1, 0xFF9EB9D4);
    fill_rect(c, r.left, r.top + 1, w, 1, 0xFFFFFFFF);
    int nsel = ex_nsel(e);
    int ix = r.left + S(14), iy = r.top + (h - S(48)) / 2;
    int tx = ix + S(58), tw = max(S(80), w - S(84));
    if (nsel == 1) {
        int idx = ex_first_sel(e);
        ExItem *it = ex_item(e, idx);
        if (it) {
            Img *ic = it->thumb.px ? &it->thumb : place_image(it->icon, S(48));
            if (ic) {
                if (it->thumb.px) {
                    fill_rect(c, ix - S(2), iy - S(2), S(52), S(52), 0xFFFFFFFF);
                    frame_rect(c, ix - S(2), iy - S(2), S(52), S(52), 0xFFB2C4D6);
                }
                draw_img_at(c, ic, ix, iy, S(48), S(48), 255);
            }
            text_at(c, font(13, FW_BOLD), it->name, tx, r.top + S(10), tw, S(18), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
            wchar_t meta1[180] = L"", meta2[180] = L"", sz[64] = L"", dt[64] = L"";
            if (it->type[0]) _snwprintf(meta1, 180, tr(L"Type: %s"), it->type);
            if (it->drive && it->cap) {
                wchar_t fs[64] = L"";
                fmt_size(it->free, fs, 64);
                fmt_size(it->cap, sz, 64);
                _snwprintf(meta2, 180, tr(L"Free Space: %s   Total Size: %s"), fs, sz);
            } else {
                if (!(it->attrs & SFGAO_FOLDER) && it->size) fmt_size(it->size, sz, 64);
                fmt_date(&it->mtime, dt, 64);
                if (sz[0] && dt[0]) _snwprintf(meta2, 180, tr(L"Size: %s   Date Modified: %s"), sz, dt);
                else if (sz[0]) _snwprintf(meta2, 180, tr(L"Size: %s"), sz);
                else if (dt[0]) _snwprintf(meta2, 180, tr(L"Date Modified: %s"), dt);
            }
            if (meta1[0]) text_at(c, font(11.5, FW_NORMAL), meta1, tx, r.top + S(30), tw, S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF2F4868);
            if (meta2[0]) text_at(c, font(11.5, FW_NORMAL), meta2, tx, r.top + S(46), tw, S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF4A6280);
        }
    } else if (nsel > 1) {
        ULONGLONG tot = 0;
        for (int i = 0; i < e->list.n; i++)
            if (e->list.items[i].sel && !e->list.items[i].hide && !(e->list.items[i].attrs & SFGAO_FOLDER)) tot += e->list.items[i].size;
        wchar_t l1[64], l2[128] = L"", sz[64];
        _snwprintf(l1, 64, tr(L"%d items selected"), nsel);
        if (tot) { fmt_size(tot, sz, 64); _snwprintf(l2, 128, tr(L"Total Size: %s"), sz); }
        text_at(c, font(13, FW_BOLD), l1, r.left + S(16), r.top + S(14), w - S(32), S(18), DT_SINGLELINE | DT_VCENTER, INK);
        if (l2[0]) text_at(c, font(11.5, FW_NORMAL), l2, r.left + S(16), r.top + S(36), w - S(32), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF3A5270);
    } else {
        int icon = e->loc.pidl ? place_icon(e->loc.pidl, SFGAO_FOLDER | SFGAO_FILESYSTEM) : -1;
        if (icon == -1) icon = sysicon_stock(SIID_DESKTOPPC);
        Img *ic = icon != -1 ? place_image(icon, S(48)) : NULL;
        if (ic) draw_img_at(c, ic, ix, iy, S(48), S(48), 255);
        int xtxt = ic ? tx : r.left + S(16);
        text_at(c, font(13, FW_BOLD), e->title, xtxt, r.top + S(14), w - (xtxt - r.left) - S(16), S(18), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
        wchar_t sub[128];
        if (e->view == VW_STACKS && !e->stack_filter[0]) _snwprintf(sub, 128, L"%d %s  (%d %s)", e->nstacks, e->nstacks == 1 ? tr(L"stack") : tr(L"stacks"), e->norder, e->norder == 1 ? tr(L"item") : tr(L"items"));
        else _snwprintf(sub, 128, L"%d %s", e->norder, e->norder == 1 ? tr(L"item") : tr(L"items"));
        text_at(c, font(11.5, FW_NORMAL), sub, xtxt, r.top + S(36), w - (xtxt - r.left) - S(16), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF4A6280);
    }
}

static void ex_render(ExWin *e)
{
    if (!canvas_make(&e->cv, e->f.w, e->f.hgt)) return;
    e->f.active = g_ex_shots || GetActiveWindow() == e->h;
    frame_paint(&e->f, &e->cv);
    /* Fill splitter gaps too. Otherwise unused client pixels become holes
       when maximized, or show stripes of wallpaper between opaque panes. */
    uint32_t split = e->f.glass || !e->f.glass_panes ? 0xFFE9EEF1 : 0xB7E9F1F5;
    set_rect(&e->cv, e->rc_main.left, e->rc_band.bottom, e->rc_main.right-e->rc_main.left,
             e->rc_filter.top-e->rc_band.bottom, split);
    if (e->loc.kind == LK_SETTINGS)
        set_rect(&e->cv, e->rc_tree.right, e->rc_tree.top, e->rc_main.left-e->rc_tree.right,
                 e->rc_tree.bottom-e->rc_tree.top, split);
    paint_header(e, &e->cv);
    paint_tree(e, &e->cv);
    paint_menubar(e, &e->cv);
    paint_filter(e, &e->cv);
    paint_colhead(e, &e->cv);
    paint_items(e, &e->cv);
    paint_preview(e, &e->cv);
    paint_band(e, &e->cv);
}

static void ex_paint_now(ExWin *e)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(e->h, &ps);
    ex_render(e);
    frame_present(&e->f, dc, &e->cv);
    EndPaint(e->h, &ps);
}

/* ---------------------------------------------------------------------------------------------------- Control Panel pages */
static void cp_add_link(ExWin *e, int x, int y, int w, int h, int kind, int arg)
{
    if (e->nlinks >= (int)ARRAYSIZE(e->links)) return;
    ExLink *l = &e->links[e->nlinks++];
    SetRect(&l->r, x, y, x + w, y + h);
    l->kind = kind;
    l->arg = arg;
}

/* Category mode has no shell item list. Filter its data directly and keep the
   category index in each result so a task launched from Home has the right target. */
static void cp_filter_results(ExWin *e, Canvas *c, int ox, int oy, int w)
{
    HFONT normal = font(12, FW_NORMAL), hover = font_u(12, FW_NORMAL);
    int y = oy + S(25);
    for (int cat = 0; cat < CP_NCATS; cat++) {
        if (e->loc.kind == LK_CPLCAT && e->loc.cat != cat) continue;
        const CpCat *a = &CP_CATS[cat];
        for (int row = -1; row < 15; row++) {
            const wchar_t *label = row < 0 ? a->name : row < 6 ? a->tasks[row][0] : a->applets[row - 6].name;
            if (!label || !matches_ui(label, e->filter.s) || (row < 0 && e->loc.kind == LK_CPLCAT)) continue;
            BOOL hot = e->hot_part == HP_LINK + e->nlinks;
            if (y + S(35) > 0 && y < c->h) {
                Img *icon = row < 0 ? &g_cpicon[cat] : row < 6 ? &g_taskarrow : cp_applet_icon(&a->applets[row - 6], cat * 9 + row - 6);
                int size = S(row >= 0 && row < 6 ? 16 : 32);
                draw_img_at(c, icon, ox + (S(38) - size)/2, y + (S(34) - size)/2, size, size, 255);
                text_at(c, hot ? hover : normal, tr(label), ox + S(43), y, w - S(47), S(18),
                        DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
                text_at(c, font(11, FW_NORMAL), row < 0 ? tr(L"Control Panel") : tr(a->name), ox + S(43), y + S(17),
                        w - S(47), S(16), DT_SINGLELINE | DT_END_ELLIPSIS, 0xFF627383);
            }
            cp_add_link(e, ox, y - oy, w, S(35), row < 0 ? 1 : 5, row < 0 ? cat : cat * 15 + row);
            y += S(37);
        }
    }
    text_at(c, font(13.33, FW_NORMAL), tr(e->nlinks ? L"Matching Control Panel items" : L"No items match the filter."),
            ox + S(3), oy, w - S(6), S(20), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
    e->vs.total = y - oy + S(6);
}

/* link kinds: 1 category, 2 task, 3 applet, 5 filtered task or applet */
/* measured on 22:34:32 and 22:34:41: everything sits on the content's left edge, headings in 13.33 px black, names in
   12 px navy. Home: two columns 245 px apart, 48 px icons every 50 px. A category: its 32 px icon and name, "Pick a
   task..." with 16 px rows behind green arrows, "Pick a Control Panel icon" with 32 px icons every 34 px. */
static void cp_paint(ExWin *e, Canvas *c, int ox, int oy, int w)
{
    HFONT f = font(12, FW_NORMAL), fu = font_u(12, FW_NORMAL), fh = font(13.33, FW_NORMAL);
    if (e->filter.n) { cp_filter_results(e, c, ox, oy, w); return; }
    int x0 = ox, y = oy;
    if (e->loc.kind == LK_CPL) {
        text_at(c, fh, tr(L"Pick a category"), x0, y, w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF000000);
        y += S(18);
        int colw = min(S(255), w / 2);
        BOOL one_col = w < S(245) + S(200);
        for (int i = 0; i < CP_NCATS; i++) {
            int cx = x0 + S(1) + (one_col ? 0 : (i % 2) * colw), cy = y + (one_col ? i : i / 2) * S(50);
            BOOL hot = e->hot_part == HP_LINK + e->nlinks;
            Img *im = &g_cpicon[i];
            if (im->px) draw_img_at(c, im, cx, cy, S(48), S(48), 255);
            const wchar_t *nm = tr(CP_CATS[i].name);
            int tw = text_width(f, nm, (int)wcslen(nm));
            int maxw = (one_col ? w : colw) - S(64);
            int lines = tw > maxw ? min(S(46), text_measure(f, nm, maxw, DT_WORDBREAK).cy) : S(48);
            UINT fmt = tw > maxw ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER;
            tw = min(tw, maxw);
            text_at(c, hot ? fu : f, nm, cx + S(57), cy + (S(48)-lines)/2, maxw, lines, fmt | DT_END_ELLIPSIS, INK);
            cp_add_link(e, cx, cy - oy, S(57) + tw, S(48), 1, i);
        }
        int rows = one_col ? CP_NCATS : (CP_NCATS + 1) / 2;
        e->vs.total = y - oy + rows * S(50) + S(10);
        return;
    }
    const CpCat *cat = &CP_CATS[e->loc.cat];
    Img *ci = &g_cpicon[e->loc.cat];
    if (ci->px) draw_img_at(c, ci, x0, y + S(1), S(32), S(32), 255);
    text_at(c, fh, tr(cat->name), x0 + S(32), y, w - S(32), S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF000000);
    y += S(31);
    int ntasks = 0;
    for (int i = 0; i < 6 && cat->tasks[i][0]; i++) ntasks++;
    if (ntasks) {
        text_at(c, fh, tr(L"Pick a task..."), x0, y, w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF000000);
        y += S(17);
        for (int i = 0; i < ntasks; i++, y += S(16)) {
            BOOL hot = e->hot_part == HP_LINK + e->nlinks;
            if (g_taskarrow.px) draw_img_at(c, &g_taskarrow, x0 + S(1), y, S(16), S(16), 255);
            const wchar_t *tn = tr(cat->tasks[i][0]);
            int tw = text_width(f, tn, (int)wcslen(tn));
            text_at(c, hot ? fu : f, tn, x0 + S(24), y, w - S(26), S(16), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
            cp_add_link(e, x0, y - oy, S(24) + tw, S(16), 2, i);
        }
        y -= S(1);
    }
    text_at(c, fh, tr(L"Pick a Control Panel icon"), x0, y, w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF000000);
    y += S(18);
    for (int i = 0; i < 9 && cat->applets[i].name; i++, y += S(34)) {
        BOOL hot = e->hot_part == HP_LINK + e->nlinks;
        Img *im = cp_applet_icon(&cat->applets[i], e->loc.cat * 9 + i);
        if (im) draw_img_at(c, im, x0 + S(1), y, S(32), S(32), 255);
        const wchar_t *an = tr(cat->applets[i].name);
        int tw = text_width(f, an, (int)wcslen(an));
        text_at(c, hot ? fu : f, an, x0 + S(42), y, w - S(44), S(32), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, INK);
        cp_add_link(e, x0, y - oy, S(42) + tw, S(32), 3, i);
    }
    e->vs.total = y - oy + S(10);
}

static void cp_side_paint(ExWin *e, Canvas *c)
{
    RECT r = e->rc_filter;
    int x = r.left + S(2), y = r.top + S(5);
    BOOL hot = e->hot_part == HP_CPSWITCH;
    if (g_cpclassic.px) draw_img_at(c, &g_cpclassic, x, y, S(30), S(30), 255);
    text_at(c, hot ? font_u(12, FW_NORMAL) : font(12, FW_NORMAL), tr(L"Switch to Classic View"), x + S(30), y, S(115), S(40), DT_WORDBREAK, INK);
}

static void cp_link_do(ExWin *e, int kind, int arg)
{
    if (kind == 5) {
        const CpCat *cat = &CP_CATS[arg / 15];
        int row = arg % 15;
        cp_run(row < 6 ? cat->tasks[row][1] : cat->applets[row - 6].target);
        return;
    }
    if (kind >= 10) { set_link_do(e, kind, arg); return; }
    if (kind == 1) {
        const CpCat *cat = &CP_CATS[arg];
        if (cat->open) cp_run(cat->open);
        else ex_go_cp(e, LK_CPLCAT, arg);
    } else if (kind == 2) cp_run(CP_CATS[e->loc.cat].tasks[arg][1]);
    else if (kind == 3) cp_run(CP_CATS[e->loc.cat].applets[arg].target);
}

/* ---------------------------------------------------------------------------------------------------- hit testing */
static int ex_item_at(ExWin *e, int x, int y)
{
    if (!pt_in(&e->rc_items, x, y) || x >= e->vs.r.left) return -1;
    if (e->view == VW_STACKS && !e->stack_filter[0]) return -1;
    int px = x - e->rc_items.left, py = y - e->rc_items.top + e->vs.pos;
    for (int k = 0; k < e->norder; k++) {
        ExItem *it = &e->list.items[e->order[k]];
        if (!it->w) continue;
        int w = it->w;
        if (e->view == VW_LIST || e->view == VW_DETAILS) {
            int tw = text_width(font(12, FW_NORMAL), it->name, (int)wcslen(it->name));
            w = (e->view == VW_DETAILS ? S(22) + e->col_w[0] - S(22) : S(24) + tw + S(6));
            if (e->view == VW_DETAILS) w = it->w;
            if (w > it->w) w = it->w;
        }
        if (px >= it->x && px < it->x + w && py >= it->y && py < it->y + it->h) return e->order[k];
    }
    return -1;
}

static int ex_group_at(ExWin *e, int x, int y)
{
    if (!e->groups || !pt_in(&e->rc_items, x, y)) return -1;
    int py = y - e->rc_items.top + e->vs.pos;
    for (int g = 0; g < e->ngrp; g++) if (py >= e->grp[g].y && py < e->grp[g].y + S(22)) return g;
    return -1;
}

static int ex_tree_row_at(ExWin *e, int x, int y)
{
    if (e->loc.kind == LK_SETTINGS) return set_nav_row_at(e, x, y);
    if (!e->show_tree || x < e->rc_tree.left || x >= (sb_needed(&e->tvs) ? e->tvs.r.left : e->rc_tree.right) || y < e->rc_treehead.bottom || y >= e->rc_tree.bottom) return -1;
    int y0 = y - e->rc_treehead.bottom - S(1) + e->tvs.pos;
    if (y0 < 0) return -1;
    int row = y0 / S(19);
    return (row >= 0 && row < e->nrows) ? row : -1;
}

static int ex_part_at(ExWin *e, int x, int y)
{
    if (e->addr_open && pt_in(&e->addr.r, x, y)) return HP_ADDR;
    if (e->search_open && pt_in(&e->search.r, x, y)) return HP_SEARCHBOX;
    if (y < S(e->f.top)) {
        int tab = ex_tabs(e, NULL, x, y);
        if (tab) return tab;
        if (hypot(x - SF(31), y - SF(40.5)) <= SF(16)) return HP_BACK;
        if (e->current->ihist < e->current->nhist - 1 && hypot(x - SF(63), y - SF(41)) <= SF(11)) return HP_FWD;
        if (x >= e->f.w - S(91) && x < e->f.w - S(61) && y >= S(29) && y < S(59)) return HP_SEARCHBTN;
        if (hypot(x - (e->f.w - SF(36)), y - SF(45)) <= SF(17)) return HP_FAV;
        if (!e->addr_open && y >= S(46) && y < S(64)) {
            for (int i = 0; i < e->ncrumbs; i++) {
                if (e->crumbs[i].x0 < 0) continue;
                if (x >= e->crumbs[i].x0 && x < e->crumbs[i].x1) return HP_CRUMB + i;
                if (i < e->ncrumbs - 1 && x >= e->crumbs[i].x1 && x < e->crumbs[i].x1 + S(16)) return HP_CRUMBSEP + i;
            }
            int right = e->f.w - S(100) - S(12) - (e->search_open ? S(190) : 0);
            if (x >= S(85) && x < right) return HP_CRUMBBAR;
        }
        return HP_NONE;
    }
    if (e->show_tree && e->loc.kind != LK_SETTINGS && pt_in(&e->rc_treehead, x, y)) {
        RECT xr = { e->rc_tree.right - S(22), e->rc_tree.top + S(5), e->rc_tree.right - S(6), e->rc_tree.top + S(21) };
        if (pt_in(&xr, x, y)) return HP_TREEX;
        return HP_NONE;
    }
    if (pt_in(&e->rc_menubar, x, y)) {
        for (int i = 0; i < 5; i++) if (x >= e->menu_x[i][0] && x < e->menu_x[i][1]) return HP_MENU + i;
        return HP_NONE;
    }
    if (pt_in(&e->rc_band, x, y) && e->loc.kind == LK_FOLDER && ex_nsel(e) > 0) {
        for (int i = 0; i < 3; i++) { RECT t = band_task_rect(e, i); InflateRect(&t, S(6), 0); if (pt_in(&t, x, y)) return HP_BANDTASK + i; }
        RECT last = band_task_rect(e, 2);
        RECT m = { last.right + S(19), e->rc_band.top + S(17), last.right + S(19) + S(50), e->rc_band.top + S(37) };
        if (pt_in(&m, x, y)) return HP_BANDMORE;
        RECT inf = { e->rc_band.right - S(31), e->rc_band.top + S(5), e->rc_band.right - S(11), e->rc_band.top + S(21) };
        if (pt_in(&inf, x, y)) return HP_BANDINFO;
        return HP_NONE;
    }
    if (pt_in(&e->rc_filter, x, y)) {
        RECT fb = { e->rc_filter.left, e->filter.r.top, e->rc_filter.left + S(118), e->filter.r.bottom };
        if (pt_in(&fb, x, y)) return HP_FILTERBOX;
        if (e->loc.kind != LK_FOLDER) {
            const wchar_t *sw_s = tr(L"Switch to Classic View");
            RECT sw = { e->rc_filter.left, e->rc_filter.top + S(4), e->rc_filter.left + S(32) + text_width(font(12, FW_NORMAL), sw_s, (int)wcslen(sw_s)), e->rc_filter.top + S(36) };
            if (pt_in(&sw, x, y)) return HP_CPSWITCH;
            RECT vm = { e->rc_filter.left + S(2), e->rc_filter.bottom - S(25), e->rc_filter.left + S(79), e->rc_filter.bottom - S(3) };
            return pt_in(&vm, x, y) ? HP_VIEWMAIN : HP_NONE;
        }
        int fy = e->filter.r.bottom + S(7);
        RECT fh = { e->rc_filter.left + S(1), fy, e->rc_filter.left + S(131), fy + S(19) };
        if (pt_in(&fh, x, y)) return HP_FAVHEAD;
        if (e->fav_open)
            for (int i = 0; i < 6; i++) {
                RECT fi = { e->rc_filter.left + S(11), fy + S(21) + i * S(20), e->rc_filter.left + S(137), fy + S(21) + i * S(20) + S(19) };
                if (pt_in(&fi, x, y)) return HP_FAVITEM + i;
            }
        int vx = e->rc_filter.left + S(1), vy = e->rc_filter.bottom - S(25);
        RECT vm = { vx, vy, vx + S(58), vy + S(22) };
        if (pt_in(&vm, x, y)) return HP_VIEWMAIN;
        RECT vu = { vx + S(60), vy, vx + S(77), vy + S(11) }, vd = { vx + S(60), vy + S(11), vx + S(77), vy + S(22) };
        if (pt_in(&vu, x, y)) return HP_VIEWSPIN_UP;
        if (pt_in(&vd, x, y)) return HP_VIEWSPIN_DN;
        return HP_NONE;
    }
    if (pt_in(&e->rc_colhead, x, y)) {
        int cx = e->rc_colhead.left + S(2);
        for (int i = 0; i < e->ncols; i++) { if (x >= cx && x < cx + e->col_w[i]) return HP_COL + i; cx += e->col_w[i]; }
        return HP_NONE;
    }
    if (e->loc.kind != LK_FOLDER && pt_in(&e->rc_items, x, y)) {
        int px = x - e->rc_items.left, py = y - e->rc_items.top + e->vs.pos;
        for (int i = 0; i < e->nlinks; i++) if (pt_in(&e->links[i].r, px, py)) return HP_LINK + i;
        return HP_NONE;
    }
    if (e->loc.kind == LK_FOLDER && e->view == VW_STACKS && pt_in(&e->rc_items, x, y) && x < e->vs.r.left) {
        int px = x - e->rc_items.left, py = y - e->rc_items.top + e->vs.pos;
        if (e->stack_filter[0]) {
            if (px >= S(8) && px < S(124) && py >= S(4) && py < S(26)) return HP_STACK_BACK;
        } else {
            for (int s = 0; s < e->nstacks; s++) {
                ExStack *st = &e->stacks[s];
                if (px >= st->x && px < st->x + st->w && py >= st->y && py < st->y + st->h) return HP_STACK + s;
            }
        }
    }
    int g = ex_group_at(e, x, y);
    if (g >= 0) return HP_GROUP + g;
    return HP_NONE;
}

/* ---------------------------------------------------------------------------------------------------- selection */
static void ex_select_none(ExWin *e) { for (int i = 0; i < e->list.n; i++) e->list.items[i].sel = FALSE; }

static void ex_update_printable(ExWin *e)
{
    e->printable = FALSE;
    int one = ex_nsel(e) == 1 ? ex_first_sel(e) : -1;
    ExItem *it = ex_item(e, one);
    if (!it || (it->attrs & SFGAO_FOLDER) || !e->fs_folder) return;
    const wchar_t *dot = wcsrchr(it->name, L'.');
    wchar_t path[MAX_PATH];
    PIDLIST_ABSOLUTE full = ILCombine(e->loc.pidl, it->pidl);
    if (full && SHGetPathFromIDListW(full, path)) dot = wcsrchr(path, L'.');
    if (full) CoTaskMemFree(full);
    if (!dot) return;
    wchar_t cmd[MAX_PATH];
    DWORD n = MAX_PATH;
    e->printable = SUCCEEDED(AssocQueryStringW(ASSOCF_NOTRUNCATE, ASSOCSTR_COMMAND, dot, L"print", cmd, &n));
}

static void ex_selection_changed(ExWin *e) { ex_update_printable(e); ex_invalidate(e); }

static int ex_order_pos(ExWin *e, int idx)
{
    for (int k = 0; k < e->norder; k++) if (e->order[k] == idx) return k;
    return -1;
}

static void ex_ensure_visible(ExWin *e, int idx)
{
    ExItem *it = ex_item(e, idx);
    if (!it || !it->w) return;
    int top = it->y, bot = it->y + it->h, page = e->vs.page;
    if (e->groups && e->grp[it->group].first == ex_order_pos(e, idx) && it->group >= 0) top = e->grp[it->group].y;
    if (top < e->vs.pos) e->vs.pos = top - S(4);
    else if (bot > e->vs.pos + page) e->vs.pos = bot - page + S(4);
    sb_clamp(&e->vs);
}

static void ex_click_item(ExWin *e, int idx, BOOL ctrl, BOOL shift)
{
    if (idx < 0) { if (!ctrl && !shift) ex_select_none(e); e->focus = -1; ex_selection_changed(e); return; }
    if (shift && e->anchor >= 0) {
        int a = ex_order_pos(e, e->anchor), b = ex_order_pos(e, idx);
        if (!ctrl) ex_select_none(e);
        if (a > b) { int t = a; a = b; b = t; }
        for (int k = a; k <= b && k >= 0; k++) e->list.items[e->order[k]].sel = TRUE;
    } else if (ctrl) {
        e->list.items[idx].sel = !e->list.items[idx].sel;
        e->anchor = idx;
    } else {
        ex_select_none(e);
        e->list.items[idx].sel = TRUE;
        e->anchor = idx;
    }
    e->focus = idx;
    ex_selection_changed(e);
}

/* ---------------------------------------------------------------------------------------------------- actions */
static PIDLIST_ABSOLUTE ex_item_pidl(ExWin *e, int idx)
{
    ExItem *it = ex_item(e, idx);
    return it ? ILCombine(e->loc.pidl, it->pidl) : NULL;
}

static void ex_open_window(PCIDLIST_ABSOLUTE pidl) { ex_open(pidl, LK_FOLDER, 0); }

static void ex_open_item(ExWin *e, int idx, BOOL new_window)
{
    ExItem *it = ex_item(e, idx);
    if (!it) return;
    PIDLIST_ABSOLUTE full = ex_item_pidl(e, idx);
    if (!full) return;
    BOOL folder = (it->attrs & SFGAO_FOLDER) != 0;
    /* a shortcut to a folder opens the folder here */
    if (it->attrs & SFGAO_LINK) {
        IShellLinkW *sl = NULL;
        PCUITEMID_CHILD one = it->pidl;
        if (e->sf && SUCCEEDED(IShellFolder_GetUIObjectOf(e->sf, e->h, 1, &one, &IID_IShellLinkW, NULL, (void **)&sl)) && sl) {
            PIDLIST_ABSOLUTE target = NULL;
            if (SUCCEEDED(IShellLinkW_GetIDList(sl, &target)) && target) {
                SFGAOF a = SFGAO_FOLDER | SFGAO_STREAM;
                if (SUCCEEDED(SHGetAttributesFromIDList_(target, &a)) && (a & SFGAO_FOLDER) && !(a & SFGAO_STREAM)) {
                    if (new_window) ex_open_window(target); else ex_go_pidl(e, target);
                    CoTaskMemFree(target);
                    IShellLinkW_Release(sl);
                    CoTaskMemFree(full);
                    return;
                }
                CoTaskMemFree(target);
            }
            IShellLinkW_Release(sl);
        }
        folder = FALSE;
    }
    if (folder) {
        if (new_window) ex_open_window(full);
        else ex_go_pidl(e, full);
    } else {
        SHELLEXECUTEINFOW sei;
        memset(&sei, 0, sizeof(sei));
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_IDLIST | SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_LOG_USAGE | SEE_MASK_ASYNCOK;
        sei.hwnd = e->h;
        sei.lpIDList = full;
        sei.nShow = SW_SHOWNORMAL;
        AllowSetForegroundWindow(ASFW_ANY);
        if (!ShellExecuteExW(&sei)) LOG(L"open failed: %lu", GetLastError());
    }
    CoTaskMemFree(full);
}

static int ex_sel_pidls(ExWin *e, PCUITEMID_CHILD *out, int max)
{
    int n = 0;
    for (int k = 0; k < e->norder && n < max; k++) {
        ExItem *it = &e->list.items[e->order[k]];
        if (it->sel) out[n++] = it->pidl;
    }
    return n;
}

static void ex_verb(ExWin *e, const char *verb, BOOL background)
{
    PCUITEMID_CHILD kids[512];
    int n = background ? 0 : ex_sel_pidls(e, kids, 512);
    if (!background && !n) return;
    if (!strcmp(verb, "properties") && background && e->is_computer) { prop_open(L"system"); return; }
    IContextMenu *cm = cm_get(e->h, e->sf, kids, n);
    if (cm) { cm_invoke_verb(e->h, cm, verb); IContextMenu_Release(cm); }
}

static void ex_new_folder(ExWin *e)
{
    wchar_t dir[MAX_PATH];
    if (!e->fs_folder || !SHGetPathFromIDListW(e->loc.pidl, dir)) return;
    wchar_t path[MAX_PATH + 40];
    for (int i = 1; i < 200; i++) {
        if (i == 1) _snwprintf(path, MAX_PATH + 40, L"%s\\New Folder", dir);
        else _snwprintf(path, MAX_PATH + 40, L"%s\\New Folder (%d)", dir, i);
        if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
            if (CreateDirectoryW(path, NULL)) {
                SHChangeNotify(SHCNE_MKDIR, SHCNF_PATHW | SHCNF_FLUSH, path, NULL);
                /* rename it as soon as it shows up */
                ex_reload(e, TRUE);
                wchar_t *name = wcsrchr(path, L'\\') + 1;
                SetPropW(e->h, L"LhRenameNew", (HANDLE)_wcsdup(name));
            }
            return;
        }
    }
}

static void ex_set_view(ExWin *e, int v)
{
    if (v < 0) v = VW_COUNT - 1;
    if (v >= VW_COUNT) v = 0;
    e->view = v;
    e->stack_filter[0] = 0;
    if (v == VW_THUMBS) for (int i = 0; i < e->list.n; i++) if (e->list.items[i].thumb_state == 3) e->list.items[i].thumb_state = 0;
    ex_set_order(e);
    ex_save_view(e);
    ex_relayout(e);
    ex_invalidate(e);
}

static void ex_request_thumbs(ExWin *e)
{
    if (e->view != VW_THUMBS || e->loc.kind != LK_FOLDER) return;
    ThumbJob *jobs = (ThumbJob *)calloc(65, sizeof(ThumbJob));
    if (!jobs) return;
    int n = 0;
    for (int k = 0; k < e->norder && n < 64; k++) {
        int idx = e->order[k];
        ExItem *it = &e->list.items[idx];
        if (it->thumb_state || !it->w) continue;
        if (it->y + it->h < e->vs.pos - e->vs.page || it->y > e->vs.pos + 2 * e->vs.page) continue;
        if ((it->attrs & SFGAO_FOLDER) && !(it->attrs & SFGAO_STREAM)) { it->thumb_state = 3; continue; }
        it->thumb_state = 1;
        jobs[n].reply = e->h;
        jobs[n].gen = e->gen;
        jobs[n].index = idx;
        jobs[n].pidl = ILCombine(e->loc.pidl, it->pidl);
        jobs[n].px = S(96);
        n++;
    }
    if (!n) { free(jobs); return; }
    HANDLE t = CreateThread(NULL, 0, thumb_thread, jobs, 0, NULL);
    if (t) CloseHandle(t);
    else { for (int i = 0; i < n; i++) CoTaskMemFree(jobs[i].pidl); free(jobs); }
}

/* ---------------------------------------------------------------------------------------------------- menus */
enum {
    MC_CLOSE = CM_OWN + 1, MC_NEWWIN, MC_UNDO, MC_CUT, MC_COPY, MC_PASTE, MC_PASTELINK, MC_SELALL, MC_INVERT, MC_DELETE, MC_RENAME,
    MC_PROPS, MC_VIEW0, MC_GROUPS = MC_VIEW0 + 8, MC_SORT0, MC_TREE = MC_SORT0 + 8, MC_FILTERPANE, MC_REFRESH, MC_UP,
    MC_MAPDRIVE, MC_DISCDRIVE, MC_FOLDEROPTIONS, MC_WINEXPLORER, MC_HELP, MC_ABOUT, MC_NEWFOLDER, MC_SETTINGS, MC_CPLCLASSIC, MC_CPLCATEGORY,
    MC_OPENNEW, MC_NEWTAB, MC_CLOSETAB
};

static ExWin *g_menu_ex;
static BOOL g_menu_ctx;
static POINT g_menu_pt;

static void ex_menu_cb(int id, MenuItem *it)
{
    (void)it;
    ExWin *e = g_menu_ex;
    if (!e || !ex_from(e->h)) return;
    e->down_part = HP_NONE;
    if (id >= CM_FIRST && id <= CM_LAST) {
        wchar_t verb[64];
        cm_verb(id, verb, 64);
        LOG(L"context menu: %d (%s)", id, verb);
        if (!_wcsicmp(verb, L"properties") && !g_menu_ctx && e->is_computer) { prop_open(L"system"); return; }
        if (!_wcsicmp(verb, L"rename")) { ex_rename_start(e, e->focus >= 0 && e->list.items[e->focus].sel ? e->focus : ex_first_sel(e)); return; }
        if ((!_wcsicmp(verb, L"open") || !_wcsicmp(verb, L"explore")) && g_menu_ctx) {
            int i = ex_first_sel(e);
            ExItem *x = ex_item(e, i);
            if (x && (x->attrs & SFGAO_FOLDER) && ex_nsel(e) == 1) { ex_open_item(e, i, FALSE); return; }
        }
        if (!_wcsicmp(verb, L"opennewwindow")) { int i = ex_first_sel(e); if (i >= 0) { ex_open_item(e, i, TRUE); return; } }
        cm_invoke(e->h, id, g_menu_pt);
        return;
    }
    switch (id) {
    case MC_NEWTAB: tab_select(e, e->ntabs); break;
    case MC_CLOSETAB: tab_close(e, (int)(e->current - e->tabs)); break;
    case MC_CLOSE: PostMessageW(e->h, WM_CLOSE, 0, 0); break;
    case MC_NEWWIN: ex_open(e->loc.pidl, e->loc.kind, e->loc.cat); break;
    case MC_NEWFOLDER: ex_new_folder(e); break;
    case MC_CUT: ex_verb(e, "cut", FALSE); break;
    case MC_COPY: ex_verb(e, "copy", FALSE); break;
    case MC_PASTE: ex_verb(e, "paste", TRUE); break;
    case MC_PASTELINK: ex_verb(e, "pastelink", TRUE); break;
    case MC_DELETE: ex_verb(e, "delete", FALSE); break;
    case MC_RENAME: ex_rename_start(e, ex_first_sel(e)); break;
    case MC_PROPS: if (ex_nsel(e)) ex_verb(e, "properties", FALSE); else ex_verb(e, "properties", TRUE); break;
    case MC_SELALL: for (int k = 0; k < e->norder; k++) e->list.items[e->order[k]].sel = TRUE; ex_selection_changed(e); break;
    case MC_INVERT: for (int k = 0; k < e->norder; k++) e->list.items[e->order[k]].sel = !e->list.items[e->order[k]].sel; ex_selection_changed(e); break;
    case MC_GROUPS: e->groups = !e->groups; ex_set_order(e); ex_save_view(e); ex_relayout(e); ex_invalidate(e); break;
    case MC_TREE: e->show_tree = !e->show_tree; ex_follow_tree(e); reg_set_dword(L"ExplorerFolders", e->show_tree); ex_relayout(e); ex_invalidate(e); break;
    case MC_FILTERPANE: e->show_filter = !e->show_filter; reg_set_dword(L"ExplorerFilterPane", e->show_filter); ex_relayout(e); ex_invalidate(e); break;
    case MC_REFRESH: ex_reload(e, TRUE); ex_invalidate(e); break;
    case MC_UP: ex_up(e); break;
    case MC_MAPDRIVE: WNetConnectionDialog(e->h, RESOURCETYPE_DISK); break;
    case MC_DISCDRIVE: WNetDisconnectDialog(e->h, RESOURCETYPE_DISK); break;
    case MC_FOLDEROPTIONS: prop_open(L"folders"); break;
    case MC_WINEXPLORER: {
        wchar_t p[600];
        if (e->loc.kind == LK_FOLDER) pidl_name(e->loc.pidl, SIGDN_DESKTOPABSOLUTEPARSING, p, 600);
        else str_copy(p, L"shell:::{26EE0668-A00A-44D7-9371-BEB064C98683}", 600);
        wchar_t arg[640];
        _snwprintf(arg, 640, L"/separate,\"%s\"", p);
        launch(L"explorer.exe", arg);
        break;
    }
    case MC_HELP: launch(L"https://go.microsoft.com/fwlink/?LinkId=2149611", NULL); break;
    case MC_ABOUT: about_open(); break;
    case MC_SETTINGS: settings_open(L"explorer"); break;
    case MC_CPLCATEGORY:
        reg_set_dword(L"ControlPanelClassic", 0);
        ex_go_cp(e, LK_CPL, 0);
        break;
    case MC_CPLCLASSIC: {
        PIDLIST_ABSOLUTE p = pidl_parse(L"::{21EC2020-3AEA-1069-A2DD-08002B30309D}");
        if (p) {
            reg_set_dword(L"ControlPanelClassic", 1);
            ex_go_pidl(e, p);
            CoTaskMemFree(p);
        }
        break;
    }
    default:
        if (id >= MC_VIEW0 && id < MC_VIEW0 + VW_COUNT) ex_set_view(e, id - MC_VIEW0);
        else if (id >= MC_SORT0 && id < MC_SORT0 + COL_COUNT) {
            int col = id - MC_SORT0;
            if (e->sort_col == col) e->sort_desc = !e->sort_desc; else { e->sort_col = col; e->sort_desc = 0; }
            ex_set_order(e);
            ex_save_view(e);
            ex_relayout(e);
            ex_invalidate(e);
        }
    }
}

static MenuDef *g_exmenu;

static void ex_menu_view_items(ExWin *e, MenuDef *m)
{
    for (int v = 0; v < VW_COUNT; v++) menu_add(m, tr(VIEW_NAMES[v]), MC_VIEW0 + v, e->view == v ? MI_CHECK : 0);
    menu_sep(m);
    MenuItem *ar = menu_add(m, tr(L"Arrange Icons By"), 0, 0);
    if (ar) {
        ar->sub = menu_new(MK_STATIC, FALSE);
        for (int i = 0; i < 4; i++) menu_add(ar->sub, col_name(e, e->cols[i]), MC_SORT0 + e->cols[i], e->sort_col == e->cols[i] ? MI_CHECK : 0);
        menu_sep(ar->sub);
        menu_add(ar->sub, tr(L"Show in &Groups"), MC_GROUPS, e->groups ? MI_CHECK : 0);
        ar->sub->prefix = TRUE;
    }
}

static void ex_menubar_open(ExWin *e, int idx)
{
    menu_close_all();
    if (g_exmenu) { menu_free(g_exmenu); g_exmenu = NULL; }
    MenuDef *m = menu_new(MK_STATIC, FALSE);
    if (!m) return;
    m->prefix = TRUE;
    int nsel = ex_nsel(e);
    BOOL page = e->loc.kind != LK_FOLDER;
    switch (idx) {
    case 0: {
        /* File: what the selection (or the folder) can do, as in File Explorer's menu, then New and Close */
        PCUITEMID_CHILD kids[512];
        int n = page ? 0 : ex_sel_pidls(e, kids, 512);
        if (!page && n) {
            IContextMenu *cm = cm_get(e->h, e->sf, kids, n);
            if (cm) { m->icons = TRUE; cm_fill(cm, m, CMF_NORMAL | CMF_CANRENAME | CMF_EXTENDEDVERBS * 0); }
            g_menu_ctx = TRUE;
        } else if (!page) {
            menu_add(m, tr(L"New &Window\tCtrl+N"), MC_NEWWIN, 0);
            if (e->fs_folder) menu_add(m, tr(L"New &Folder"), MC_NEWFOLDER, 0);
            menu_sep(m);
            menu_add(m, tr(L"P&roperties"), MC_PROPS, 0);
        } else menu_add(m, tr(L"New &Window\tCtrl+N"), MC_NEWWIN, 0);
        menu_sep(m);
        if (!page || e->ntabs > 1) menu_add(m, tr(L"New &Tab\tCtrl+T"), MC_NEWTAB, e->ntabs < (int)ARRAYSIZE(e->tabs) ? 0 : MI_DISABLED);
        if (e->ntabs > 1) menu_add(m, tr(L"Close Ta&b\tCtrl+W"), MC_CLOSETAB, 0);
        menu_add(m, tr(L"&Close Window\tAlt+F4"), MC_CLOSE, 0);
        break;
    }
    case 1:
        menu_add(m, tr(L"Cu&t\tCtrl+X"), MC_CUT, nsel && !page ? 0 : MI_DISABLED);
        menu_add(m, tr(L"&Copy\tCtrl+C"), MC_COPY, nsel && !page ? 0 : MI_DISABLED);
        menu_add(m, tr(L"&Paste\tCtrl+V"), MC_PASTE, page ? MI_DISABLED : 0);
        menu_add(m, tr(L"Paste &Shortcut"), MC_PASTELINK, page ? MI_DISABLED : 0);
        menu_sep(m);
        menu_add(m, tr(L"&Delete\tDel"), MC_DELETE, nsel && !page ? 0 : MI_DISABLED);
        menu_add(m, tr(L"Rena&me\tF2"), MC_RENAME, nsel == 1 && !page ? 0 : MI_DISABLED);
        menu_sep(m);
        menu_add(m, tr(L"Select &All\tCtrl+A"), MC_SELALL, page ? MI_DISABLED : 0);
        menu_add(m, tr(L"&Invert Selection"), MC_INVERT, page ? MI_DISABLED : 0);
        break;
    case 2:
        if (!page) ex_menu_view_items(e, m);
        menu_sep(m);
        if (e->is_cpl_classic) menu_add(m, tr(L"Switch to C&ategory View"), MC_CPLCATEGORY, 0);
        if (!page) menu_add(m, tr(L"&Folders"), MC_TREE, e->show_tree ? MI_CHECK : 0);
        if (e->loc.kind != LK_SETTINGS) menu_add(m, tr(L"Filter &Pane"), MC_FILTERPANE, e->show_filter ? MI_CHECK : 0);
        menu_sep(m);
        menu_add(m, tr(L"Go &Up a Level\tAlt+Up"), MC_UP, 0);
        menu_add(m, tr(L"&Refresh\tF5"), MC_REFRESH, page ? MI_DISABLED : 0);
        break;
    case 3:
        menu_add(m, tr(L"&Map Network Drive..."), MC_MAPDRIVE, 0);
        menu_add(m, tr(L"&Disconnect Network Drive..."), MC_DISCDRIVE, 0);
        menu_sep(m);
        menu_add(m, tr(L"Folder &Options..."), MC_FOLDEROPTIONS, 0);
        menu_add(m, tr(L"Longhorn &Settings..."), MC_SETTINGS, 0);
        menu_sep(m);
        menu_add(m, tr(L"Open in &Windows Explorer"), MC_WINEXPLORER, 0);
        break;
    case 4:
        menu_add(m, tr(L"&Help and Support Center"), MC_HELP, 0);
        menu_sep(m);
        menu_add(m, tr(L"&About Windows"), MC_ABOUT, 0);
        break;
    }
    g_exmenu = m;
    g_menu_ex = e;
    if (idx != 0) g_menu_ctx = FALSE;
    e->down_part = HP_MENU + idx;
    POINT pt = { e->menu_x[idx][0], e->rc_menubar.bottom - S(1) };
    ClientToScreen(e->h, &pt);
    g_menu_pt = pt;
    menu_show(m, pt.x, pt.y, FALSE, ex_menu_cb, e->h);
    ex_invalidate(e);
}

/* right-click: the Windows menu of the selection, or the folder's own (View, Arrange, Refresh, Paste, New...) */
static void ex_context_menu(ExWin *e, int sx, int sy, BOOL background)
{
    menu_close_all();
    if (g_exmenu) { menu_free(g_exmenu); g_exmenu = NULL; }
    MenuDef *m = menu_new(MK_STATIC, TRUE);
    if (!m) return;
    m->prefix = TRUE;
    if (e->loc.kind != LK_FOLDER) {
        m->icons = FALSE;
        if (e->loc.kind != LK_SETTINGS) menu_add(m, tr(L"Switch to &Classic View"), MC_CPLCLASSIC, 0);
        menu_add(m, tr(L"Open in &Windows Explorer"), MC_WINEXPLORER, 0);
    } else if (background) {
        if (e->is_cpl_classic) menu_add(m, tr(L"Switch to C&ategory View"), MC_CPLCATEGORY, 0);
        MenuItem *v = menu_add(m, tr(L"&View"), 0, 0);
        if (v) { v->sub = menu_new(MK_STATIC, FALSE); for (int i = 0; i < VW_COUNT; i++) menu_add(v->sub, tr(VIEW_NAMES[i]), MC_VIEW0 + i, e->view == i ? MI_CHECK : 0); v->sub->prefix = TRUE; }
        MenuItem *ar = menu_add(m, tr(L"Arrange &Icons By"), 0, 0);
        if (ar) {
            ar->sub = menu_new(MK_STATIC, FALSE);
            for (int i = 0; i < 4; i++) menu_add(ar->sub, col_name(e, e->cols[i]), MC_SORT0 + e->cols[i], e->sort_col == e->cols[i] ? MI_CHECK : 0);
            menu_sep(ar->sub);
            menu_add(ar->sub, tr(L"Show in &Groups"), MC_GROUPS, e->groups ? MI_CHECK : 0);
            ar->sub->prefix = TRUE;
        }
        menu_add(m, tr(L"R&efresh"), MC_REFRESH, 0);
        menu_sep(m);
        IContextMenu *cm = cm_get(e->h, e->sf, NULL, 0);
        if (cm) cm_fill(cm, m, CMF_NORMAL);
        g_menu_ctx = FALSE;
    } else {
        PCUITEMID_CHILD kids[512];
        int n = ex_sel_pidls(e, kids, 512);
        IContextMenu *cm = n ? cm_get(e->h, e->sf, kids, n) : NULL;
        if (cm) cm_fill(cm, m, CMF_NORMAL | CMF_CANRENAME | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0));
        g_menu_ctx = TRUE;
    }
    g_exmenu = m;
    g_menu_ex = e;
    g_menu_pt.x = sx;
    g_menu_pt.y = sy;
    menu_show(m, sx, sy, FALSE, ex_menu_cb, e->h);
}

/* ---------------------------------------------------------------------------------------------------- rename */
static void ex_rename_start(ExWin *e, int i)
{
    ExItem *it = ex_item(e, i);
    if (!it || !(it->attrs & SFGAO_CANRENAME) || !it->w) return;
    ex_ensure_visible(e, i);
    STRRET sr;
    wchar_t name[260];
    str_copy(name, it->name, 260);
    if (e->sf && SUCCEEDED(IShellFolder_GetDisplayNameOf(e->sf, it->pidl, SHGDN_INFOLDER | SHGDN_FOREDITING, &sr))) StrRetToBufW(&sr, it->pidl, name, 260);
    tf_set(&e->rename, name);
    e->rename.size = 12;
    e->rename.ink = 0xFF000000;
    const wchar_t *dot = (it->attrs & SFGAO_FOLDER) ? NULL : wcsrchr(name, L'.');
    e->rename.anchor = 0;
    e->rename.caret = dot && dot != name ? (int)(dot - name) : e->rename.n;
    int x = e->rc_items.left + it->x, y = e->rc_items.top + it->y - e->vs.pos;
    switch (e->view) {
    case VW_TILES: case VW_STACKS: SetRect(&e->rename.r, x + S(57), y + S(4), x + it->w - S(4), y + S(22)); break;
    case VW_THUMBS: SetRect(&e->rename.r, x + S(2), y + S(105), x + it->w - S(2), y + S(123)); break;
    case VW_ICONS: SetRect(&e->rename.r, x - S(10), y + S(38), x + it->w + S(10), y + S(56)); break;
    case VW_LIST: SetRect(&e->rename.r, x + S(22), y + S(1), x + it->w, y + S(19)); break;
    default: SetRect(&e->rename.r, x + S(22), y + S(1), x + e->col_w[0] - S(4), y + S(19)); break;
    }
    e->rename_item = i;
    e->tf = &e->rename;
    e->rename.focus = TRUE;
    SetTimer(e->h, T_EX_CARET, 530, NULL);
    ex_invalidate(e);
}

static void ex_rename_end(ExWin *e, BOOL commit)
{
    if (e->tf != &e->rename) return;
    e->tf = NULL;
    e->rename.focus = FALSE;
    ExItem *it = ex_item(e, e->rename_item);
    if (commit && it && e->sf && e->rename.n) {
        PITEMID_CHILD np = NULL;
        HRESULT hr = IShellFolder_SetNameOf(e->sf, e->h, it->pidl, e->rename.s, SHGDN_INFOLDER | SHGDN_FOREDITING, &np);
        if (SUCCEEDED(hr)) {
            if (np) { CoTaskMemFree(it->pidl); it->pidl = np; }
            STRRET sr;
            if (SUCCEEDED(IShellFolder_GetDisplayNameOf(e->sf, it->pidl, SHGDN_INFOLDER, &sr))) StrRetToBufW(&sr, it->pidl, it->name, 260);
            ex_set_order(e);
            ex_relayout(e);
        } else LOG(L"rename failed: %08lX", (unsigned long)hr);
    }
    e->rename_item = -1;
    ex_invalidate(e);
}

/* ---------------------------------------------------------------------------------------------------- drop target glue */
static IDropTarget *ex_drop_target_at(HWND h, POINTL pt, int *item)
{
    ExWin *e = ex_from(h);
    *item = -1;
    if (!e || !e->sf || e->loc.kind != LK_FOLDER) return NULL;
    POINT p = { pt.x, pt.y };
    ScreenToClient(h, &p);
    int i = ex_item_at(e, p.x, p.y);
    IDropTarget *dt = NULL;
    if (i >= 0 && (e->list.items[i].attrs & SFGAO_DROPTARGET) && !e->list.items[i].sel) {
        PCUITEMID_CHILD one = e->list.items[i].pidl;
        if (SUCCEEDED(IShellFolder_GetUIObjectOf(e->sf, h, 1, &one, &IID_IDropTarget_, NULL, (void **)&dt)) && dt) { *item = i; return dt; }
    }
    if (SUCCEEDED(IShellFolder_CreateViewObject(e->sf, h, &IID_IDropTarget_, (void **)&dt))) return dt;
    return NULL;
}

static void ex_drop_highlight(HWND h, int item)
{
    ExWin *e = ex_from(h);
    if (!e || e->drop_item == item) return;
    e->drop_item = item;
    ex_invalidate(e);
}

/* ---------------------------------------------------------------------------------------------------- keyboard */
static void ex_focus_field(ExWin *e, TextField *t)
{
    if (e->tf == &e->rename && t != &e->rename) ex_rename_end(e, TRUE);
    if (e->tf) e->tf->focus = FALSE;
    e->tf = t;
    if (t) { t->focus = TRUE; t->blink = GetTickCount(); SetTimer(e->h, T_EX_CARET, 530, NULL); tf_ime_pos(t, e->h); }
    else KillTimer(e->h, T_EX_CARET);
    ex_invalidate(e);
}

static void ex_addr_open(ExWin *e)
{
    wchar_t p[520] = L"";
    if (e->loc.kind == LK_FOLDER) {
        pidl_name(e->loc.pidl, SIGDN_DESKTOPABSOLUTEEDITING, p, 520);
        if (!p[0]) pidl_name(e->loc.pidl, SIGDN_NORMALDISPLAY, p, 520);
    } else str_copy(p, L"Control Panel", 520);
    tf_set(&e->addr, p);
    tf_select_all(&e->addr);
    e->addr.size = 12;
    e->addr.ink = 0xFF000000;
    e->addr_open = TRUE;
    ex_relayout(e);
    ex_focus_field(e, &e->addr);
}

static void ex_addr_go(ExWin *e)
{
    wchar_t s[520];
    str_copy(s, e->addr.s, 520);
    e->addr_open = FALSE;
    ex_focus_field(e, NULL);
    if (!_wcsicmp(s, L"Control Panel")) { ex_go_cp(e, LK_CPL, 0); return; }
    wchar_t ex[1024];
    ExpandEnvironmentStringsW(s, ex, 1024);
    PIDLIST_ABSOLUTE p = pidl_parse(ex);
    if (!p) {
        wchar_t sh[600];
        _snwprintf(sh, 600, L"shell:%s", ex);
        p = pidl_parse(sh);
    }
    if (p) {
        SFGAOF a = SFGAO_FOLDER | SFGAO_STREAM;
        if (SUCCEEDED(SHGetAttributesFromIDList_(p, &a)) && (a & SFGAO_FOLDER)) ex_go_pidl(e, p);
        else launch(ex, NULL);
        CoTaskMemFree(p);
    } else if (!launch(ex, NULL)) {
        MessageBoxW(e->h, tr(L"Windows cannot find this location. Check the spelling and try again."), e->addr.s, MB_ICONERROR);
    }
    ex_invalidate(e);
}

/* ---------------------------------------------------------------------------------------------- search results */
/* Search results as a folder the Explorer lists like any other: Windows' search folder (ISearchFolderItemFactory) for
   "the name contains <text>", in one folder and the folders under it. A search-ms: address cannot be used for this:
   the shell parses it as an Internet address. The condition factory is declared here, because the compiler's headers
   have no structuredquery.h. */
static const GUID LH_CLSID_SearchFolderItemFactory = { 0x14010e02, 0xbbbd, 0x41f0, { 0x88, 0xe3, 0xed, 0xa3, 0x71, 0x21, 0x65, 0x84 } };
static const GUID LH_IID_ISearchFolderItemFactory = { 0xa0ffbc28, 0x5482, 0x4366, { 0xbe, 0x27, 0x3e, 0x81, 0xe7, 0x8e, 0x06, 0xc2 } };
static const GUID LH_CLSID_ConditionFactory = { 0xe03e85b0, 0x7be3, 0x4000, { 0xba, 0x98, 0x6c, 0x13, 0xde, 0x9f, 0xa4, 0x86 } };
static const GUID LH_IID_IConditionFactory = { 0xa5efe073, 0xb16f, 0x474f, { 0x9f, 0x3e, 0x9f, 0x8b, 0x49, 0x7a, 0x3e, 0x08 } };
static const GUID LH_IID_IShellItem = { 0x43826d1e, 0xe718, 0x42ee, { 0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe } };
static const GUID LH_IID_IShellItemArray = { 0xb63ea76d, 0x1f85, 0x456f, { 0xa1, 0x9c, 0x48, 0x15, 0x9e, 0xfa, 0x85, 0x8b } };
static const GUID LH_FOLDERID_Profile = { 0x5e6c858f, 0x0e22, 0x4760, { 0x9a, 0xfe, 0xea, 0x33, 0x17, 0xb6, 0x71, 0x73 } };

typedef struct LhCondFactory LhCondFactory;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(LhCondFactory *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(LhCondFactory *);
    ULONG (STDMETHODCALLTYPE *Release)(LhCondFactory *);
    HRESULT (STDMETHODCALLTYPE *MakeNot)(LhCondFactory *, ICondition *, BOOL, ICondition **);
    HRESULT (STDMETHODCALLTYPE *MakeAndOr)(LhCondFactory *, CONDITION_TYPE, IEnumUnknown *, BOOL, ICondition **);
    HRESULT (STDMETHODCALLTYPE *MakeLeaf)(LhCondFactory *, LPCWSTR, CONDITION_OPERATION, LPCWSTR, const PROPVARIANT *,
                                          IUnknown *, IUnknown *, IUnknown *, BOOL, ICondition **);
} LhCondFactoryVtbl;
struct LhCondFactory { const LhCondFactoryVtbl *lpVtbl; };

/* scope NULL: the user's own folder (C:\Users\<name>) */
static PIDLIST_ABSOLUTE search_folder_pidl(const wchar_t *text, PCIDLIST_ABSOLUTE scope, const wchar_t *title)
{
    PIDLIST_ABSOLUTE out = NULL, prof = NULL;
    ISearchFolderItemFactory *sf = NULL;
    LhCondFactory *cf = NULL;
    ICondition *cond = NULL;
    IShellItem *si = NULL;
    IShellItemArray *arr = NULL;
    HRESULT hr = E_FAIL;
    if (!text || !*text) return NULL;
    if (!scope) scope = prof = pidl_known(&LH_FOLDERID_Profile);
    if (scope &&
        SUCCEEDED(hr = CoCreateInstance(&LH_CLSID_SearchFolderItemFactory, NULL, CLSCTX_INPROC_SERVER, &LH_IID_ISearchFolderItemFactory, (void **)&sf)) &&
        SUCCEEDED(hr = CoCreateInstance(&LH_CLSID_ConditionFactory, NULL, CLSCTX_INPROC_SERVER, &LH_IID_IConditionFactory, (void **)&cf))) {
        PROPVARIANT v;
        PropVariantInit(&v);
        v.vt = VT_LPWSTR;
        v.pwszVal = (LPWSTR)text;   /* only read: not cleared */
        if (SUCCEEDED(hr = cf->lpVtbl->MakeLeaf(cf, L"System.ItemNameDisplay", COP_VALUE_CONTAINS, NULL, &v, NULL, NULL, NULL, FALSE, &cond)) && cond &&
            SUCCEEDED(hr = SHCreateItemFromIDList(scope, &LH_IID_IShellItem, (void **)&si)) &&
            SUCCEEDED(hr = SHCreateShellItemArrayFromShellItem(si, &LH_IID_IShellItemArray, (void **)&arr))) {
            ISearchFolderItemFactory_SetDisplayName(sf, title && *title ? title : tr(L"Search Results"));
            ISearchFolderItemFactory_SetScope(sf, arr);
            ISearchFolderItemFactory_SetCondition(sf, cond);
            if (FAILED(hr = ISearchFolderItemFactory_GetIDList(sf, &out))) out = NULL;
        }
    }
    if (!out) LOG(L"search: no search folder for \"%s\" (0x%08lX)", text, (unsigned long)hr);
    if (arr) IShellItemArray_Release(arr);
    if (si) IShellItem_Release(si);
    if (cond) ICondition_Release(cond);
    if (cf) cf->lpVtbl->Release(cf);
    if (sf) ISearchFolderItemFactory_Release(sf);
    if (prof) CoTaskMemFree(prof);
    return out;
}

/* the parts of a search-ms: address that the Start menu and the Sidebar write: query=, displayname=, crumb=location: */
static void search_ms_params(const wchar_t *url, wchar_t *text, wchar_t *loc, wchar_t *dn)
{
    const wchar_t *p = url + 10;
    text[0] = loc[0] = dn[0] = 0;
    while (*p) {
        const wchar_t *amp = wcschr(p, L'&');
        size_t n = amp ? (size_t)(amp - p) : wcslen(p);
        wchar_t raw[1100], val[1100];
        if (n >= 1100) n = 1099;
        wcsncpy(raw, p, n);
        raw[n] = 0;
        DWORD m = 1100;
        if (FAILED(UrlUnescapeW(raw, val, &m, 0x00040000 /* URL_UNESCAPE_AS_UTF8 */))) str_copy(val, raw, 1100);
        if (!_wcsnicmp(val, L"query=", 6)) str_copy(text, val + 6, 600);
        else if (!_wcsnicmp(val, L"displayname=", 12)) str_copy(dn, val + 12, 300);
        else if (!_wcsnicmp(val, L"crumb=location:", 15)) ExpandEnvironmentStringsW(val + 15, loc, MAX_PATH);
        else if (!_wcsnicmp(val, L"crumb=System.Generic.String:", 28) && !text[0]) str_copy(text, val + 28, 600);
        if (!amp) break;
        p = amp + 1;
    }
}

static void ex_search_go(ExWin *e)
{
    if (!e->search.n) return;
    if (e->loc.kind == LK_SETTINGS) {
        ex_render(e);
        if (e->nlinks == 1) {
            ExLink link = e->links[0];
            ex_focus_field(e, NULL);
            cp_link_do(e, link.kind, link.arg);
        }
        return;
    }
    /* in this folder and the folders under it, if it is a folder on a disk; else in the user's own folder */
    PCIDLIST_ABSOLUTE scope = e->loc.kind == LK_FOLDER && e->fs_folder ? e->loc.pidl : NULL;
    wchar_t title[400];
    if (scope) _snwprintf(title, 400, tr(L"Search Results in %s"), e->title);
    else str_copy(title, tr(L"Search Results"), 400);
    PIDLIST_ABSOLUTE p = search_folder_pidl(e->search.s, scope, title);
    if (p) { ex_go_pidl(e, p); CoTaskMemFree(p); }
}

static int ex_move_focus(ExWin *e, WPARAM vk)
{
    if (!e->norder) return -1;
    int k = e->focus >= 0 ? ex_order_pos(e, e->focus) : -1;
    if (k < 0) return e->order[0];
    ExItem *cur = &e->list.items[e->order[k]];
    switch (vk) {
    case VK_LEFT: if (e->view == VW_DETAILS) return -2; return e->order[k > 0 ? k - 1 : 0];
    case VK_RIGHT: if (e->view == VW_DETAILS) return -2; return e->order[k + 1 < e->norder ? k + 1 : k];
    case VK_HOME: return e->order[0];
    case VK_END: return e->order[e->norder - 1];
    case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT: {
        int dy = vk == VK_UP ? -1 : vk == VK_DOWN ? 1 : 0;
        if (vk == VK_PRIOR || vk == VK_NEXT) {
            int target = cur->y + (vk == VK_NEXT ? e->vs.page : -e->vs.page);
            int best = e->order[k], bd = INT_MAX;
            for (int j = 0; j < e->norder; j++) {
                ExItem *it = &e->list.items[e->order[j]];
                if (!it->w) continue;
                int d = abs(it->y - target) * 4 + abs(it->x - cur->x);
                if (d < bd) { bd = d; best = e->order[j]; }
            }
            return best;
        }
        int best = -1, bd = INT_MAX;
        for (int j = 0; j < e->norder; j++) {
            ExItem *it = &e->list.items[e->order[j]];
            if (!it->w || it == cur) continue;
            if (dy < 0 && it->y >= cur->y) continue;
            if (dy > 0 && it->y <= cur->y) continue;
            int d = abs(it->y - cur->y) * 4 + abs(it->x - cur->x);
            if (d < bd) { bd = d; best = e->order[j]; }
        }
        return best >= 0 ? best : e->order[k];
    }
    }
    return -1;
}

static BOOL ex_key(ExWin *e, WPARAM vk)
{
    BOOL ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    /* Let DefWindowProc close the window even while a text field owns focus. */
    if (alt && vk == VK_F4) return FALSE;
    if (menus_open() && menu_key(vk)) return TRUE;
    if (ctrl && !alt && e->tf != &e->rename) {
        int active = (int)(e->current - e->tabs);
        if (vk == 'T' && (e->loc.kind == LK_FOLDER || e->ntabs > 1)) { tab_select(e, e->ntabs); return TRUE; }
        if (vk == 'W') { tab_close(e, active); return TRUE; }
        if (vk >= '1' && vk <= '9' && e->ntabs > 1) {
            int index = vk == '9' ? e->ntabs - 1 : (int)vk - '1';
            if (index < e->ntabs) tab_select(e, index);
            return TRUE;
        }
        if (vk == VK_TAB && e->ntabs > 1) {
            tab_select(e, (active + e->ntabs + (shift ? -1 : 1)) % e->ntabs);
            return TRUE;
        }
    }
    if (e->loc.kind == LK_SETTINGS && (!e->tf || e->tf == &e->search) && !ctrl && !alt) {
        if (vk == VK_ESCAPE && (e->search.n || e->link_focus)) {
            tf_set(&e->search, L"");
            e->link_focus = e->vs.pos = 0;
            ex_focus_field(e, NULL);
            return TRUE;
        }
        if (vk == VK_TAB || ((e->link_focus || e->tf) && (vk == VK_UP || vk == VK_DOWN))) {
            ex_render(e);
            if (!e->nlinks) return TRUE;
            int delta = vk == VK_UP || (vk == VK_TAB && shift) ? -1 : 1;
            e->link_focus = e->link_focus ? (e->link_focus - 1 + e->nlinks + delta) % e->nlinks + 1 :
                            delta > 0 ? 1 : e->nlinks;
            RECT link = e->links[e->link_focus-1].r;
            if (link.top < e->vs.pos+S(3)) e->vs.pos = link.top-S(3);
            if (link.bottom > e->vs.pos+e->vs.page-S(3)) e->vs.pos = link.bottom+S(3)-e->vs.page;
            sb_clamp(&e->vs);
            ex_invalidate(e);
            return TRUE;
        }
        if (e->link_focus && (vk == VK_RETURN || (vk == VK_SPACE && !e->tf))) {
            ex_render(e);
            if (e->link_focus <= e->nlinks) {
                ExLink link = e->links[e->link_focus-1];
                ex_focus_field(e, NULL);
                cp_link_do(e, link.kind, link.arg);
            }
            return TRUE;
        }
        if (vk != VK_SHIFT) e->link_focus = 0;
    }
    if (e->tf) {
        if (vk == VK_RETURN) {
            if (e->tf == &e->rename) ex_rename_end(e, TRUE);
            else if (e->tf == &e->addr) ex_addr_go(e);
            else if (e->tf == &e->search) ex_search_go(e);
            else if (e->tf == &e->filter && e->filter.n && (e->loc.kind == LK_CPL || e->loc.kind == LK_CPLCAT)) {
                ex_render(e);
                if (e->nlinks == 1) {
                    ExLink link = e->links[0];
                    ex_focus_field(e, NULL);
                    cp_link_do(e, link.kind, link.arg);
                }
            } else ex_focus_field(e, NULL);
            return TRUE;
        }
        if (vk == VK_ESCAPE) {
            if (e->tf == &e->rename) ex_rename_end(e, FALSE);
            else if (e->tf == &e->search && e->loc.kind == LK_SETTINGS) {
                tf_set(&e->search, L""); e->vs.pos = 0; ex_focus_field(e, NULL);
            }
            else if (e->tf == &e->addr) { e->addr_open = FALSE; ex_focus_field(e, NULL); ex_relayout(e); }
            else if (e->tf == &e->filter) { tf_set(&e->filter, L""); e->vs.pos = 0; ex_set_order(e); ex_relayout(e); ex_focus_field(e, NULL); }
            else ex_focus_field(e, NULL);
            return TRUE;
        }
        if (vk == VK_TAB) { ex_focus_field(e, NULL); e->view_focus = TRUE; return TRUE; }
        if (tf_key(e->tf, e->h, vk)) {
            if (e->tf == &e->filter) { ex_set_order(e); e->vs.pos = 0; ex_relayout(e); }
            else if (e->tf == &e->search && e->loc.kind == LK_SETTINGS) e->link_focus = e->vs.pos = 0;
        }
        tf_ime_pos(e->tf, e->h);
        ex_invalidate(e);
        return TRUE;
    }
    if (alt) {
        if (vk == VK_LEFT) { ex_back(e, -1); return TRUE; }
        if (vk == VK_RIGHT) { ex_back(e, 1); return TRUE; }
        if (vk == VK_UP) { ex_up(e); return TRUE; }
        if (vk == 'D') { ex_addr_open(e); return TRUE; }
        if (vk == VK_RETURN) { ex_menu_cb(MC_PROPS, NULL); return TRUE; }
        return FALSE;
    }
    if (ctrl) {
        switch (vk) {
        case 'A': g_menu_ex = e; ex_menu_cb(MC_SELALL, NULL); return TRUE;
        case 'C': ex_verb(e, "copy", FALSE); return TRUE;
        case 'X': ex_verb(e, "cut", FALSE); return TRUE;
        case 'V': ex_verb(e, "paste", TRUE); return TRUE;
        case 'N':
            if (shift && e->loc.kind == LK_FOLDER && e->fs_folder) ex_new_folder(e);
            else ex_open(e->loc.pidl, e->loc.kind, e->loc.cat);
            return TRUE;
        case 'L': ex_addr_open(e); return TRUE;
        case 'E': case 'F': e->link_focus = 0; e->search_open = TRUE; ex_relayout(e); ex_focus_field(e, &e->search); return TRUE;
        }
    }
    switch (vk) {
    case VK_F5: ex_reload(e, TRUE); return TRUE;
    case VK_F4: ex_addr_open(e); return TRUE;
    case VK_F3: e->search_open = TRUE; ex_relayout(e); ex_focus_field(e, &e->search); return TRUE;
    case VK_BACK: ex_back(e, -1); return TRUE;
    case VK_F2: ex_rename_start(e, e->focus >= 0 ? e->focus : ex_first_sel(e)); return TRUE;
    case VK_DELETE:
        if (ex_nsel(e)) {
            PCUITEMID_CHILD kids[512];
            int n = ex_sel_pidls(e, kids, 512);
            IContextMenu *cm = cm_get(e->h, e->sf, kids, n);
            if (cm) {
                HMENU hm = CreatePopupMenu();
                IContextMenu_QueryContextMenu(cm, hm, 0, CM_FIRST, CM_LAST, CMF_NORMAL);
                CMINVOKECOMMANDINFOEX ci;
                memset(&ci, 0, sizeof(ci));
                ci.cbSize = sizeof(ci);
                ci.fMask = CMIC_MASK_ASYNCOK | (shift ? CMIC_MASK_SHIFT_DOWN : 0);
                ci.hwnd = e->h;
                ci.lpVerb = "delete";
                ci.nShow = SW_SHOWNORMAL;
                IContextMenu_InvokeCommand(cm, (CMINVOKECOMMANDINFO *)&ci);
                DestroyMenu(hm);
                IContextMenu_Release(cm);
            }
        }
        return TRUE;
    case VK_RETURN: {
        int n = ex_nsel(e);
        if (n == 1) ex_open_item(e, ex_first_sel(e), FALSE);
        else if (n > 1) ex_verb(e, "open", FALSE);
        return TRUE;
    }
    case VK_APPS: {
        POINT pt = { e->rc_items.left + S(40), e->rc_items.top + S(20) };
        ExItem *it = ex_item(e, e->focus);
        if (it && it->sel) { pt.x = e->rc_items.left + it->x + S(20); pt.y = e->rc_items.top + it->y - e->vs.pos + S(20); }
        ClientToScreen(e->h, &pt);
        ex_context_menu(e, pt.x, pt.y, ex_nsel(e) == 0);
        return TRUE;
    }
    case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: {
        if (e->loc.kind != LK_FOLDER) {
            if (vk == VK_HOME) e->vs.pos = 0;
            else if (vk == VK_END) e->vs.pos = e->vs.total;
            else if (vk == VK_UP || vk == VK_PRIOR) e->vs.pos -= vk == VK_UP ? sb_line() : e->vs.page;
            else if (vk == VK_DOWN || vk == VK_NEXT) e->vs.pos += vk == VK_DOWN ? sb_line() : e->vs.page;
            sb_clamp(&e->vs);
            ex_invalidate(e);
            return TRUE;
        }
        int t = ex_move_focus(e, vk);
        if (t < 0) return TRUE;
        if (shift) {
            if (e->anchor < 0) e->anchor = e->focus >= 0 ? e->focus : t;
            int a = ex_order_pos(e, e->anchor), b = ex_order_pos(e, t);
            if (!ctrl) ex_select_none(e);
            if (a > b) { int q = a; a = b; b = q; }
            for (int k = a; k <= b && k >= 0; k++) e->list.items[e->order[k]].sel = TRUE;
            e->focus = t;
        } else if (ctrl) e->focus = t;
        else { ex_select_none(e); e->list.items[t].sel = TRUE; e->focus = e->anchor = t; }
        e->view_focus = TRUE;
        ex_ensure_visible(e, t);
        ex_selection_changed(e);
        return TRUE;
    }
    case VK_SPACE:
        if (ctrl && e->focus >= 0) { e->list.items[e->focus].sel = !e->list.items[e->focus].sel; ex_selection_changed(e); }
        return TRUE;
    }
    return FALSE;
}

/* type-ahead: letters select the next item whose name starts with them */
static void ex_typeahead(ExWin *e, wchar_t ch)
{
    DWORD now = GetTickCount();
    if (now - e->ta_t > 1000) e->ta[0] = 0;
    e->ta_t = now;
    size_t n = wcslen(e->ta);
    if (n < 62) { e->ta[n] = ch; e->ta[n + 1] = 0; }
    int start = e->focus >= 0 ? ex_order_pos(e, e->focus) : -1;
    BOOL same = n == 0 || (n == 1 && towlower(e->ta[0]) == towlower(ch) && 0);
    for (int j = 0; j < e->norder; j++) {
        int k = (start + (wcslen(e->ta) == 1 || same ? 1 : 0) + j) % e->norder;
        if (k < 0) k += e->norder;
        ExItem *it = &e->list.items[e->order[k]];
        if (!_wcsnicmp(it->name, e->ta, wcslen(e->ta))) {
            ex_select_none(e);
            it->sel = TRUE;
            e->focus = e->anchor = e->order[k];
            ex_ensure_visible(e, e->focus);
            ex_selection_changed(e);
            return;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------- mouse */
static void ex_tree_click(ExWin *e, int row, int x, BOOL dbl)
{
    if (e->loc.kind == LK_SETTINGS) {
        if (row != e->loc.cat || e->search.n) { ExLoc l = { LK_SETTINGS, row, NULL, 0 }; ex_navigate(e, &l, TRUE); }
        (void)x; (void)dbl;
        return;
    }
    TreeNode *n = e->rows[row];
    int tx = e->rc_tree.left + S(3) + (n->depth - 1) * S(19);
    if (n->depth > 0 && x >= tx && x < tx + S(16) && n->has_kids) {
        n->expanded = !n->expanded;
        if (n->expanded) tree_request(e->h, n);
        ex_relayout(e);
        ex_invalidate(e);
        return;
    }
    if (dbl && n->has_kids) { n->expanded = !n->expanded; if (n->expanded) tree_request(e->h, n); ex_relayout(e); }
    e->tree_sel = n;
    e->view_focus = FALSE;
    ex_go_pidl(e, n->pidl);
}

static void ex_part_click(ExWin *e, int part, int x, int y)
{
    if (part == HP_NEWTAB) { tab_select(e, e->ntabs); return; }
    if (part >= HP_TAB && part < HP_TAB+e->ntabs) { tab_select(e, part-HP_TAB); return; }
    if (part >= HP_CLOSETAB && part < HP_CLOSETAB+e->ntabs) { tab_close(e, part-HP_CLOSETAB); return; }
    switch (part) {
    case HP_BACK: ex_back(e, -1); break;
    case HP_FWD: ex_back(e, 1); break;
    case HP_CRUMBBAR: ex_addr_open(e); break;
    case HP_SEARCHBTN:
        if (e->loc.kind == LK_SETTINGS) {
            tf_set(&e->search, L""); e->vs.pos = 0; ex_focus_field(e, &e->search);
            break;
        }
        e->search_open = !e->search_open;
        ex_relayout(e);
        ex_focus_field(e, e->search_open ? &e->search : NULL);
        break;
    case HP_FAV: {
        /* Favorites: the Storage Favorites as a menu */
        menu_close_all();
        if (g_exmenu) { menu_free(g_exmenu); g_exmenu = NULL; }
        MenuDef *m = menu_new(MK_STATIC, TRUE);
        if (!m) break;
        for (int i = 0; i < 6; i++) {
            PIDLIST_ABSOLUTE p = pidl_known(FAVS[i].id);
            wchar_t path[MAX_PATH] = L"";
            if (p) { SHGetPathFromIDListW(p, path); CoTaskMemFree(p); }
            MenuItem *it = menu_add(m, tr(FAVS[i].name), 0, 0);
            if (it && path[0]) it->path = _wcsdup(path);
        }
        g_exmenu = m;
        g_menu_ex = e;
        POINT pt = { e->f.w - S(56), S(66) };
        ClientToScreen(e->h, &pt);
        menu_show(m, pt.x, pt.y, FALSE, ex_fav_cb, e->h);
        break;
    }
    case HP_TREEX: e->show_tree = FALSE; reg_set_dword(L"ExplorerFolders", 0); ex_relayout(e); break;
    case HP_BANDTASK + 0: ex_new_folder(e); break;
    case HP_BANDTASK + 1: if (band_task_enabled(e, 1)) ex_verb(e, "print", FALSE); break;
    case HP_BANDTASK + 2:
        /* E-mail: the Share pane of Windows (mail is one of its targets), else Send To > Mail Recipient */
        if (band_task_enabled(e, 2)) {
            PCUITEMID_CHILD kids[512];
            int n = ex_sel_pidls(e, kids, 512);
            IContextMenu *cm = cm_get(e->h, e->sf, kids, n);
            BOOL ok = cm && cm_invoke_verb(e->h, cm, "Windows.ModernShare");
            if (cm) IContextMenu_Release(cm);
            if (!ok) launch(L"mailto:", NULL);
        }
        break;
    case HP_BANDMORE: { POINT pt = { x, e->rc_band.top + S(37) }; ClientToScreen(e->h, &pt); ex_context_menu(e, pt.x, pt.y, FALSE); break; }
    case HP_BANDINFO: ex_verb(e, "properties", FALSE); break;
    case HP_FILTERBOX: ex_focus_field(e, &e->filter); tf_mouse_down(&e->filter, x, FALSE); break;
    case HP_FAVHEAD: e->fav_open = !e->fav_open; reg_set_dword(L"ExplorerFavoritesOpen", e->fav_open); break;
    case HP_VIEWMAIN: {
        menu_close_all();
        if (g_exmenu) { menu_free(g_exmenu); g_exmenu = NULL; }
        MenuDef *m = menu_new(MK_STATIC, FALSE);
        if (!m) break;
        m->prefix = TRUE;
        if (e->loc.kind != LK_FOLDER) {
            menu_add(m, tr(L"C&ategory View"), 0, MI_CHECK);
            menu_add(m, tr(L"&Classic View"), MC_CPLCLASSIC, 0);
        } else {
            for (int v = 0; v < VW_COUNT; v++) menu_add(m, tr(VIEW_NAMES[v]), MC_VIEW0 + v, e->view == v ? MI_CHECK : 0);
            menu_sep(m);
            menu_add(m, tr(L"Show in &Groups"), MC_GROUPS, e->groups ? MI_CHECK : 0);
        }
        g_exmenu = m;
        g_menu_ex = e;
        POINT pt = { e->rc_filter.left + S(1), e->rc_filter.bottom - S(25) };
        ClientToScreen(e->h, &pt);
        menu_show(m, pt.x, pt.y, TRUE, ex_menu_cb, e->h);
        break;
    }
    case HP_VIEWSPIN_UP: ex_set_view(e, e->view - 1); break;
    case HP_VIEWSPIN_DN: ex_set_view(e, e->view + 1); break;
    case HP_CPSWITCH: g_menu_ex = e; ex_menu_cb(MC_CPLCLASSIC, NULL); break;
    default:
        if (part >= HP_CRUMB && part < HP_CRUMB + 12) {
            int i = part - HP_CRUMB;
            if (e->loc.kind == LK_SETTINGS) {
                int page = !i ? 0 : i == e->ncrumbs-1 ? e->loc.cat : set_nav_page(e->loc.cat);
                if (page != e->loc.cat || e->search.n) {
                    ExLoc loc = { LK_SETTINGS, page, NULL, 0 };
                    ex_navigate(e, &loc, TRUE);
                }
            }
            else if (e->crumbs[i].pidl && i != e->ncrumbs - 1) ex_go_pidl(e, e->crumbs[i].pidl);
            else if (i == e->ncrumbs - 1) ex_addr_open(e);
        } else if (part >= HP_CRUMBSEP && part < HP_CRUMBSEP + 12) {
            /* the subfolders of that crumb, as a menu */
            int i = part - HP_CRUMBSEP;
            if (!e->crumbs[i].pidl) break;
            ex_clear_crumb_menu(e);
            e->crumb_index = i;
            /* tree_request clones the PIDL before returning. */
            e->crumb_menu.pidl = e->crumbs[i].pidl;
            tree_request(e->h, &e->crumb_menu);
            e->crumb_menu.pidl = NULL;
        } else if (part >= HP_MENU && part < HP_MENU + 5) ex_menubar_open(e, part - HP_MENU);
        else if (part >= HP_FAVITEM && part < HP_FAVITEM + 6) {
            PIDLIST_ABSOLUTE p = pidl_known(FAVS[part - HP_FAVITEM].id);
            if (p) { ex_go_pidl(e, p); CoTaskMemFree(p); }
        } else if (part >= HP_COL && part < HP_COL + COL_COUNT) {
            int col = e->cols[part - HP_COL];
            g_menu_ex = e;
            ex_menu_cb(MC_SORT0 + col, NULL);
        } else if (part >= HP_GROUP && part < HP_GROUP + 64) {
            ExGroup *g = &e->grp[part - HP_GROUP];
            g->collapsed = !g->collapsed;
            ex_relayout(e);
        } else if (part >= HP_LINK && part < HP_LINK + e->nlinks) {
            ExLink *l = &e->links[part - HP_LINK];
            cp_link_do(e, l->kind, l->arg);
        } else if (part == HP_STACK_BACK) {
            e->stack_filter[0] = 0;
            e->vs.pos = 0;
            ex_set_order(e);
            ex_relayout(e);
        } else if (part >= HP_STACK && part < HP_STACK + e->nstacks) {
            str_copy(e->stack_filter, e->stacks[part - HP_STACK].name, 80);
            e->vs.pos = 0;
            ex_set_order(e);
            ex_relayout(e);
        }
    }
    ex_invalidate(e);
}

/* Retain the enumerated PIDLs until a choice is made. Re-parsing drive names
   here would synchronously call providers again on the window thread. */
static void ex_crumb_cb(int id, MenuItem *it)
{
    (void)it;
    ExWin *e = g_menu_ex;
    if (!e || id < 1) return;
    TreeNode *n = e->crumb_menu.kids;
    while (n && --id) n = n->next;
    PIDLIST_ABSOLUTE target = n ? ILClone(n->pidl) : NULL;
    if (target) { ex_go_pidl(e, target); CoTaskMemFree(target); }
}

static void ex_show_crumb_menu(ExWin *e)
{
    int i = e->crumb_index;
    if (!e->crumb_menu.kids || i >= e->ncrumbs || GetForegroundWindow() != e->h) return;
    menu_close_all();
    if (g_exmenu) menu_free(g_exmenu);
    g_exmenu = menu_new(MK_STATIC, TRUE);
    if (!g_exmenu) return;
    int k = 0;
    for (TreeNode *n = e->crumb_menu.kids; n && k < 60; n = n->next) {
        MenuItem *it = menu_add(g_exmenu, n->name, ++k, 0);
        if (!it) break;
        Img *im = place_image(n->icon, S(16));
        if (im) {
            size_t bytes = (size_t)im->w * im->h * 4;
            it->icon.px = malloc(bytes);
            if (it->icon.px) {
                memcpy(it->icon.px, im->px, bytes);
                it->icon.w = im->w;
                it->icon.h = im->h;
            }
        }
        it->icon_tried = TRUE;
    }
    if (!g_exmenu->n) return;
    g_menu_ex = e;
    POINT pt = { e->crumbs[i].x1, S(64) };
    ClientToScreen(e->h, &pt);
    menu_show(g_exmenu, pt.x, pt.y, FALSE, ex_crumb_cb, e->h);
}

static void ex_fav_cb(int id, MenuItem *it)
{
    (void)id;
    ExWin *e = g_menu_ex;
    if (!e || !ex_from(e->h) || !it || !it->path) return;
    PIDLIST_ABSOLUTE p = pidl_parse(it->path);
    if (p) { ex_go_pidl(e, p); CoTaskMemFree(p); }
}

static void ex_drag_out(ExWin *e)
{
    PCUITEMID_CHILD kids[512];
    int n = ex_sel_pidls(e, kids, 512);
    if (!n || !e->sf) return;
    IDataObject *dobj = NULL;
    if (FAILED(IShellFolder_GetUIObjectOf(e->sf, e->h, (UINT)n, kids, &IID_IDataObject_, NULL, (void **)&dobj)) || !dobj) return;
    DWORD effect = 0;
    SHDoDragDrop(e->h, dobj, NULL, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect);
    IDataObject_Release(dobj);
}

static void ex_rubber_update(ExWin *e, int x, int y)
{
    RECT r;
    r.left = e->down_x < x ? e->down_x : x;
    r.right = e->down_x < x ? x : e->down_x;
    int dy = e->down_y - (e->rc_items.top - e->vs.pos);   /* the press point in content coordinates is kept in down_y */
    (void)dy;
    r.top = e->down_y < y ? e->down_y : y;
    r.bottom = e->down_y < y ? y : e->down_y;
    IntersectRect(&e->rubber_r, &r, &e->rc_items);
    for (int k = 0; k < e->norder; k++) {
        ExItem *it = &e->list.items[e->order[k]];
        if (!it->w) continue;
        RECT ir = { e->rc_items.left + it->x, e->rc_items.top + it->y - e->vs.pos, e->rc_items.left + it->x + it->w, e->rc_items.top + it->y - e->vs.pos + it->h };
        RECT t;
        it->sel = IntersectRect(&t, &ir, &r) || (GetKeyState(VK_CONTROL) < 0 && it->sel);
    }
}

/* ---------------------------------------------------------------------------------------------------- the window */
static LRESULT CALLBACK ex_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    /* Window creation can send these messages before ex_open receives its handle. */
    if (msg == WM_NCCALCSIZE) return frame_nccalcsize(h, wp, lp);
    if (msg == WM_NCPAINT) return 0;
    ExWin *e = ex_from(h);
    if (!e) return DefWindowProcW(h, msg, wp, lp);
    if (e->crumb_menu.pending && (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
        msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_CANCELMODE ||
        (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE))) ex_clear_crumb_menu(e);
    switch (msg) {
    case WM_NCACTIVATE: ex_invalidate(e); return DefWindowProcW(h, msg, wp, -1);
    case WM_ACTIVATE: ex_invalidate(e); if (LOWORD(wp) == WA_INACTIVE) menu_close_all(); break;
    case WM_NCHITTEST: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &p);
        int part = ex_part_at(e, p.x, p.y);
        return frame_hit(&e->f, p.x, p.y, part != HP_NONE);
    }
    case WM_NCRBUTTONUP:
        if (wp == HTCAPTION) { frame_sysmenu(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU && lp == ' ') { RECT r; GetWindowRect(h, &r); frame_sysmenu(h, r.left + S(10), r.top + S(30)); return 0; }
        if ((wp & 0xFFF0) == SC_KEYMENU && lp) {
            static const wchar_t K[5] = { L'f', L'e', L'v', L't', L'h' };
            for (int i = 0; i < 5; i++) if ((wchar_t)towlower((wint_t)lp) == K[i]) { ex_menubar_open(e, i); return 0; }
        }
        break;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        /* A popup otherwise maximizes to the full monitor, covering both app bars. */
        MONITORINFO mi = { sizeof(mi) };
        if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) {
            mm->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
            mm->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
            mm->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
            mm->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
        }
        /* Off-screen regression captures have a fixed canvas even in a small VM. */
        if (g_ex_shots) {
            mm->ptMaxTrackSize.x = S(2000);
            mm->ptMaxTrackSize.y = S(1600);
        }
        mm->ptMinTrackSize.x = S(560);
        mm->ptMinTrackSize.y = S(380);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_DPICHANGED:
        if (g_force_scale<=0) {
            RECT *r=(RECT*)lp;
            g_s=HIWORD(wp)/96.0;
            SetWindowPos(h,NULL,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
            ex_relayout(e);
            ex_invalidate(e);
        }
        return 0;
    case WM_PAINT: ex_paint_now(e); return 0;
    case WM_SIZE: ex_relayout(e); ex_invalidate(e); if (e->view == VW_THUMBS) ex_request_thumbs(e); return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: ex_invalidate(e); break;
    case WM_TIMER:
        if (wp == T_EX_CARET) { if (e->tf) ex_invalidate(e); else KillTimer(h, T_EX_CARET); }
        /* Coalesce changes during a scan. Never starve the first result in a busy folder. */
        else if (wp == T_EX_REFRESH && !e->loading) { KillTimer(h, T_EX_REFRESH); ex_reload(e, TRUE); }
        else if (wp == T_EX_HOVER) {
            POINT pt;
            GetCursorPos(&pt);
            RECT wr;
            GetWindowRect(h, &wr);
            if (!PtInRect(&wr, pt) || WindowFromPoint(pt) != h) {
                KillTimer(h, T_EX_HOVER);
                e->hot = -1; e->hot_part = HP_NONE; e->tree_hot = -1; e->vs.hot = e->tvs.hot = 0; e->f.cap_hot = 0;
                ex_invalidate(e);
            }
        }
        return 0;
    case WM_MOUSEWHEEL: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &p);
        int d = -GET_WHEEL_DELTA_WPARAM(wp) * sb_line() * 3 / (WHEEL_DELTA * 2);
        if ((e->show_tree || e->loc.kind == LK_SETTINGS) && p.x < e->rc_tree.right) { e->tvs.pos += d; sb_clamp(&e->tvs); }
        else { e->vs.pos += d; sb_clamp(&e->vs); ex_request_thumbs(e); }
        ex_invalidate(e);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        SetTimer(h, T_EX_HOVER, 120, NULL);
        BOOL ch;
        if (frame_mouse(&e->f, msg, x, y)) return 0;
        if (e->sb_cap) { sb_mouse(e->sb_cap, msg, x, y, &ch); if (ch) { ex_invalidate(e); ex_request_thumbs(e); } return 0; }
        if (e->tf && (wp & MK_LBUTTON) && GetCapture() == h && e->down_part == -1) { tf_mouse_drag(e->tf, x); ex_invalidate(e); return 0; }
        if (e->maybe_drag && (wp & MK_LBUTTON) && (abs(x - e->down_x) > GetSystemMetrics(SM_CXDRAG) || abs(y - e->down_y) > GetSystemMetrics(SM_CYDRAG))) {
            e->maybe_drag = FALSE;
            ReleaseCapture();
            ex_drag_out(e);
            return 0;
        }
        if (e->rubber) { ex_rubber_update(e, x, y); ex_invalidate(e); return 0; }
        if (e->rubber == FALSE && (wp & MK_LBUTTON) && GetCapture() == h && e->down_item == -2 &&
            (abs(x - e->down_x) > S(4) || abs(y - e->down_y) > S(4))) { e->rubber = TRUE; ex_rubber_update(e, x, y); ex_invalidate(e); return 0; }
        int part = ex_part_at(e, x, y), item = ex_item_at(e, x, y), row = ex_tree_row_at(e, x, y);
        BOOL c1 = FALSE, c2 = FALSE;
        sb_mouse(&e->vs, msg, x, y, &c1);
        sb_mouse(&e->tvs, msg, x, y, &c2);
        if (part != e->hot_part || item != e->hot || row != e->tree_hot || c1 || c2) {
            e->hot_part = part;
            e->hot = item;
            e->tree_hot = row;
            ex_invalidate(e);
        }
        /* a menubar menu is open: moving to another title opens that one */
        if (menus_open() && part >= HP_MENU && part < HP_MENU + 5 && e->down_part >= HP_MENU && e->down_part < HP_MENU + 5 && part != e->down_part)
            ex_menubar_open(e, part - HP_MENU);
        return 0;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        e->link_focus = 0;
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        BOOL dbl = msg == WM_LBUTTONDBLCLK;
        SetFocus(h);
        if (frame_mouse(&e->f, WM_LBUTTONDOWN, x, y)) return 0;
        BOOL ch;
        if (sb_mouse(&e->vs, msg, x, y, &ch)) { e->sb_cap = &e->vs; SetCapture(h); ex_invalidate(e); ex_request_thumbs(e); return 0; }
        if ((e->show_tree || e->loc.kind == LK_SETTINGS) && sb_mouse(&e->tvs, msg, x, y, &ch)) { e->sb_cap = &e->tvs; SetCapture(h); ex_invalidate(e); return 0; }
        /* text fields */
        TextField *fields[4] = { &e->rename, &e->addr, &e->search, &e->filter };
        for (int i = 0; i < 4; i++) {
            TextField *t = fields[i];
            BOOL shown = (t == &e->rename && e->tf == &e->rename) || (t == &e->addr && e->addr_open) || (t == &e->search && e->search_open) || t == &e->filter;
            RECT hr = t->r;
            if (t == &e->filter) { hr.left = e->rc_filter.left; hr.right = e->rc_filter.left + S(118); }
            if (shown && pt_in(&hr, x, y) && e->rc_filter.right > e->rc_filter.left - (t == &e->filter ? 0 : 100000)) {
                if (e->tf != t) ex_focus_field(e, t);
                tf_mouse_down(t, x, dbl);
                e->down_part = -1;
                SetCapture(h);
                ex_invalidate(e);
                return 0;
            }
        }
        if (e->tf == &e->rename) ex_rename_end(e, TRUE);
        if (e->tf) ex_focus_field(e, NULL);
        if (e->addr_open) { e->addr_open = FALSE; ex_relayout(e); }
        int row = ex_tree_row_at(e, x, y);
        if (row >= 0) { ex_tree_click(e, row, x, dbl); return 0; }
        int part = ex_part_at(e, x, y);
        if (part != HP_NONE) {
            if (part >= HP_MENU && part < HP_MENU + 5) { if (menus_open() && e->down_part == part) { menu_close_all(); e->down_part = HP_NONE; ex_invalidate(e); } else ex_part_click(e, part, x, y); return 0; }
            e->down_part = part;
            SetCapture(h);
            ex_invalidate(e);
            return 0;
        }
        if (pt_in(&e->rc_items, x, y) && e->loc.kind == LK_FOLDER) {
            e->view_focus = TRUE;
            int item = ex_item_at(e, x, y);
            BOOL ctrl = (wp & MK_CONTROL) != 0, shift = (wp & MK_SHIFT) != 0;
            if (dbl && item >= 0) { ex_open_item(e, item, ctrl); return 0; }
            if (item >= 0 && e->list.items[item].sel && !ctrl && !shift) { e->focus = item; }
            else ex_click_item(e, item, ctrl, shift);
            e->down_x = x;
            e->down_y = y;
            e->down_item = item >= 0 ? item : -2;
            e->maybe_drag = item >= 0;
            SetCapture(h);
            ex_invalidate(e);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&e->f, msg, x, y)) return 0;
        ScrollBar *sb_cap = e->sb_cap;
        BOOL rubber = e->rubber;
        BOOL maybe_drag = e->maybe_drag;
        int down_item = e->down_item;
        int part = e->down_part;
        e->sb_cap = NULL;
        e->rubber = FALSE;
        e->maybe_drag = FALSE;
        e->down_item = -1;
        e->down_part = HP_NONE;
        if (GetCapture() == h) ReleaseCapture();
        BOOL ch;
        if (sb_cap) { sb_mouse(sb_cap, msg, x, y, &ch); ex_invalidate(e); return 0; }
        if (rubber) { ex_selection_changed(e); return 0; }
        if (maybe_drag && down_item >= 0 && !(wp & (MK_CONTROL | MK_SHIFT))) {
            /* a click on one of several selected items selects just it */
            ExItem *it = ex_item(e, down_item);
            if (it && ex_nsel(e) > 1) ex_click_item(e, down_item, FALSE, FALSE);
        }
        if (part > HP_NONE && part == ex_part_at(e, x, y)) ex_part_click(e, part, x, y);
        ex_invalidate(e);
        return 0;
    }
    case WM_CAPTURECHANGED: {
        frame_mouse(&e->f, WM_CAPTURECHANGED, 0, 0);
        if (e->sb_cap) { BOOL ch; sb_mouse(e->sb_cap, WM_LBUTTONUP, 0, 0, &ch); e->sb_cap = NULL; }
        e->rubber = FALSE;
        e->maybe_drag = FALSE;
        e->down_item = -1;
        e->down_part = HP_NONE;
        ex_invalidate(e);
        return 0;
    }
    case WM_RBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        SetFocus(h);
        if (pt_in(&e->rc_items, x, y) && e->loc.kind == LK_FOLDER) {
            int item = ex_item_at(e, x, y);
            if (item >= 0 && !e->list.items[item].sel) ex_click_item(e, item, FALSE, FALSE);
            else if (item < 0) { ex_select_none(e); ex_selection_changed(e); }
            e->view_focus = TRUE;
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        POINT pt = { x, y };
        ClientToScreen(h, &pt);
        int row = ex_tree_row_at(e, x, y);
        if (row >= 0) {
            /* the menu of a tree folder */
            TreeNode *n = e->rows[row];
            PIDLIST_ABSOLUTE parent = ILClone(n->pidl);
            if (parent && ILRemoveLastID((PUIDLIST_RELATIVE)parent)) {
                IShellFolder *psf = folder_of(parent);
                PCUITEMID_CHILD last = ILFindLastID(n->pidl);
                if (psf) {
                    menu_close_all();
                    if (g_exmenu) { menu_free(g_exmenu); g_exmenu = NULL; }
                    MenuDef *m = menu_new(MK_STATIC, TRUE);
                    IContextMenu *cm = cm_get(h, psf, &last, 1);
                    if (m && cm && cm_fill(cm, m, CMF_NORMAL)) {
                        g_exmenu = m;
                        g_menu_ex = e;
                        g_menu_ctx = FALSE;
                        g_menu_pt = pt;
                        menu_show(m, pt.x, pt.y, FALSE, ex_menu_cb, h);
                    } else if (m) menu_free(m);
                    IShellFolder_Release(psf);
                }
            }
            if (parent) CoTaskMemFree(parent);
            return 0;
        }
        if (pt_in(&e->rc_items, x, y)) { ex_context_menu(e, pt.x, pt.y, ex_item_at(e, x, y) < 0); return 0; }
        if (y < S(e->f.top)) { frame_sysmenu(h, pt.x, pt.y); return 0; }
        return 0;
    }
    case WM_MBUTTONUP: {
        int part = ex_part_at(e, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (part >= HP_TAB && part < HP_TAB+e->ntabs) { tab_close(e,part-HP_TAB); return 0; }
        if (part >= HP_CLOSETAB && part < HP_CLOSETAB+e->ntabs) { tab_close(e,part-HP_CLOSETAB); return 0; }
        int item = ex_item_at(e, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (item >= 0) ex_open_item(e, item, TRUE);
        return 0;
    }
    case WM_XBUTTONUP: ex_back(e, GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? -1 : 1); return TRUE;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (ex_key(e, wp)) return 0;
        break;
    case WM_CHAR:
        if (e->tf) {
            if (tf_char(e->tf, (wchar_t)wp)) {
                if (e->tf == &e->filter) { ex_set_order(e); e->vs.pos = 0; ex_relayout(e); }
                else if (e->tf == &e->search && e->loc.kind == LK_SETTINGS) e->link_focus = e->vs.pos = 0;
                tf_ime_pos(e->tf, h);
                ex_invalidate(e);
            }
            return 0;
        }
        if (wp > 32 && e->loc.kind == LK_FOLDER) ex_typeahead(e, (wchar_t)wp);
        return 0;
    case WM_IME_STARTCOMPOSITION: if (e->tf) tf_ime_pos(e->tf, h); break;
    case WM_EX_ENUM: {
        EnumJob *job = e->enumeration;
        if (!job || job->gen != (UINT)wp || !InterlockedCompareExchange(&job->ready, 0, 0)) return 0;
        e->enumeration = NULL;
        /* keep the selection (by name) across a refresh */
        int nsel = 0;
        wchar_t **selnames = NULL;
        wchar_t focusname[260] = L"";
        if (e->list.n) {
            selnames = (wchar_t **)calloc((size_t)e->list.n, sizeof(wchar_t *));
            for (int i = 0; i < e->list.n && selnames; i++) if (e->list.items[i].sel) selnames[nsel++] = _wcsdup(e->list.items[i].name);
            if (e->focus >= 0 && e->focus < e->list.n) str_copy(focusname, e->list.items[e->focus].name, 260);
        }
        exlist_free(&e->list);
        e->list = job->result;
        memset(&job->result, 0, sizeof(job->result));
        enum_release(job);
        e->loading = FALSE;
        e->failed = e->list.failed;
        e->focus = e->anchor = e->hot = -1;
        for (int i = 0; i < e->list.n; i++) {
            for (int k = 0; k < nsel; k++) if (selnames[k] && !wcscmp(selnames[k], e->list.items[i].name)) e->list.items[i].sel = TRUE;
            if (focusname[0] && !wcscmp(focusname, e->list.items[i].name)) e->focus = i;
        }
        for (int k = 0; k < nsel; k++) free(selnames[k]);
        free(selnames);
        ex_set_order(e);
        ex_relayout(e);
        if (e->current->ihist >= 0 && e->current->ihist < e->current->nhist && e->current->hist[e->current->ihist].scroll && !e->vs.pos) { e->vs.pos = e->current->hist[e->current->ihist].scroll; sb_clamp(&e->vs); }
        wchar_t *rn = (wchar_t *)GetPropW(h, L"LhRenameNew");
        if (rn) {
            RemovePropW(h, L"LhRenameNew");
            for (int i = 0; i < e->list.n; i++)
                if (!_wcsicmp(e->list.items[i].name, rn)) { ex_select_none(e); e->list.items[i].sel = TRUE; e->focus = e->anchor = i; e->view_focus = TRUE; ex_rename_start(e, i); break; }
            free(rn);
        }
        ex_update_printable(e);
        ex_request_thumbs(e);
        ex_invalidate(e);
        if (e->list.n) SetPropW(h, L"LonghornItemCount", (HANDLE)(INT_PTR)e->list.n);
        else RemovePropW(h, L"LonghornItemCount");
        if (g_ex_shots) LOG(L"list ready gen=%u items=%d elapsed=%lu ms", e->gen, e->list.n,
                            (unsigned long)(GetTickCount() - e->navigation_start));
        return 0;
    }
    case WM_EX_THUMB: {
        ThumbDone *d = (ThumbDone *)lp;
        if (d) {
            ExItem *it = d->gen == e->gen ? ex_item(e, d->index) : NULL;
            if (it) { img_free(&it->thumb); it->thumb = d->img; it->thumb_state = d->ok ? 2 : 3; memset(&d->img, 0, sizeof(d->img)); ex_invalidate(e); }
            img_free(&d->img);
            free(d);
        }
        return 0;
    }
    case WM_EX_TREE:
        if (tree_receive(&e->crumb_menu, (LONG)wp)) ex_show_crumb_menu(e);
        else if (tree_receive(e->tree, (LONG)wp)) {
            if (!e->tree_sel) ex_follow_tree(e);
            ex_relayout(e);
            ex_invalidate(e);
        }
        return 0;
    case WM_EX_NOTIFY: {
        PIDLIST_ABSOLUTE *pidls = NULL;
        LONG ev = 0;
        HANDLE lock = SHChangeNotification_Lock((HANDLE)wp, (DWORD)lp, &pidls, &ev);
        if (lock) SHChangeNotification_Unlock(lock);
        SetTimer(h, T_EX_REFRESH, 350, NULL);
        /* folders were added or renamed: the tree reads them again when next expanded */
        if (ev & (SHCNE_MKDIR | SHCNE_RMDIR | SHCNE_RENAMEFOLDER)) {
            TreeNode *n = e->tree_sel;
            if (n) {
                tree_release(n->pending);
                n->pending = NULL;
                tree_free(n->kids);
                n->kids = NULL;
                n->loaded = FALSE;
                n->has_kids = TRUE;
                if (n->expanded) tree_request(e->h, n);
                ex_relayout(e);
                ex_invalidate(e);
            }
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY: {
        for (int k = 0; k < 2; k++) {
            HICON old = (HICON)SendMessageW(h, WM_SETICON, k ? ICON_BIG : ICON_SMALL, 0);
            if (old) DestroyIcon(old);
        }
        RevokeDragDrop(h);
        if (e->notify) SHChangeNotifyDeregister(e->notify);
        if (!g_ex_shots && !IsZoomed(h) && !IsIconic(h)) {
            RECT r;
            GetWindowRect(h, &r);
            reg_set_dword(L"ExplorerW", (DWORD)((r.right - r.left) * 96 / (int)(g_s * 96)));
            reg_set_dword(L"ExplorerH", (DWORD)((r.bottom - r.top) * 96 / (int)(g_s * 96)));
        }
        for (int i = 0; i < EXW_MAX; i++) if (g_exw[i] == e) g_exw[i] = NULL;
        if (g_menu_ex == e) { menu_close_all(); g_menu_ex = NULL; }
        exlist_free(&e->list);
        free(e->order);
        for (int i = 0; i < e->ntabs; i++) tab_free(&e->tabs[i]);
        loc_free(&e->loc);
        for (int i = 0; i < e->ncrumbs; i++) CoTaskMemFree(e->crumbs[i].pidl);
        if (e->sf) IShellFolder_Release(e->sf);
        ex_clear_crumb_menu(e);
        enum_release(e->enumeration);
        RemovePropW(h, L"LonghornItemCount");
        tree_free(e->tree);
        canvas_free(&e->cv);
        canvas_free(&e->pane);
        free(e);
        int left = 0;
        for (int i = 0; i < EXW_MAX; i++) if (g_exw[i]) left++;
        if (!left && !settings_windows() && g_explorer_mode) PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* opens an Explorer window on a folder (pidl), the Control Panel home (LK_CPL) or a category (LK_CPLCAT) */
static ExWin *ex_open(PCIDLIST_ABSOLUTE pidl, int kind, int cat)
{
    BOOL classic;
    if (!g_ex_shots && (kind == LK_CPL || kind == LK_CPLCAT || (pidl && pidl_is_cpl(pidl, &classic))) &&
        !reg_dword(L"LonghornControlPanel", 1)) { launch(L"control.exe", NULL); return NULL; }
    static BOOL registered;
    if (!registered) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = ex_proc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"LonghornExplorer";
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = TRUE;
    }
    int slot = -1;
    for (int i = 0; i < EXW_MAX; i++) if (!g_exw[i]) { slot = i; break; }
    if (slot < 0) return NULL;
    ExWin *e = (ExWin *)calloc(1, sizeof(ExWin));
    if (!e) return NULL;
    ex_assets();
    e->f.top = 76;
    e->f.explorer = TRUE;
    e->hot = e->focus = e->anchor = e->hot_part = e->drop_item = e->rename_item = e->tree_hot = -1;
    e->hot_part = HP_NONE;
    e->down_item = -1;
    e->show_tree = reg_dword(L"ExplorerFolders", 1);
    e->show_filter = reg_dword(L"ExplorerFilterPane", 1);
    e->fav_open = reg_dword(L"ExplorerFavoritesOpen", 0);
    e->filter.size = 12;
    e->search.size = 12;
    e->search.hint = L"Search";
    e->search.ink = 0xFF000000;
    e->ntabs = 1;
    e->current = &e->tabs[0];
    e->current->ihist = -1;
    g_exw[slot] = e;
    int saved_w = (int)reg_dword(L"ExplorerW", 900), saved_h = (int)reg_dword(L"ExplorerH", 640);
    int w = S(max(560, min(16384, saved_w))), hh = S(max(380, min(16384, saved_h)));
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    if (w > work.right - work.left) w = work.right - work.left;
    if (hh > work.bottom - work.top) hh = work.bottom - work.top;
    int n = 0;
    for (int i = 0; i < EXW_MAX; i++) if (g_exw[i] && g_exw[i]->h) n++;
    int x = work.left + (work.right - work.left - w) / 2 + (n % 6) * S(26) - S(52), y = work.top + (work.bottom - work.top - hh) / 2 + (n % 6) * S(26) - S(52);
    if (x + w > work.right) x = work.right - w;
    if (y + hh > work.bottom) y = work.bottom - hh;
    if (x < work.left) x = work.left;
    if (y < work.top) y = work.top;
    e->h = CreateWindowExW(WS_EX_APPWINDOW, L"LonghornExplorer", L"Explorer", JADE_WINDOW_STYLE | WS_CLIPCHILDREN, x, y, w, hh, NULL, NULL, g_inst, NULL);
    if (!e->h) { g_exw[slot] = NULL; free(e); return NULL; }
    e->f.h = e->h;
    frame_attach(&e->f);
    frame_resized(&e->f);
    ex_register_drop(e->h);
    /* the Folders tree: Desktop at the top, open */
    e->tree = tree_node_new(pidl_desktop(), NULL, SFGAO_FOLDER, NULL, NULL);
    if (e->tree) e->tree->expanded = TRUE;
    ExLoc l = { kind, cat, (PIDLIST_ABSOLUTE)pidl, 0 };
    if (kind == LK_FOLDER && !pidl) {
        PIDLIST_ABSOLUTE comp = pidl_known(&FID_Computer);
        l.pidl = comp;
        ex_navigate(e, &l, TRUE);
        if (comp) CoTaskMemFree(comp);
    } else if (kind == LK_CPL && !g_ex_shots && reg_dword(L"ControlPanelClassic", 0)) {
        PIDLIST_ABSOLUTE cp = pidl_parse(L"::{21EC2020-3AEA-1069-A2DD-08002B30309D}");
        if (cp) { ex_go_pidl(e, cp); CoTaskMemFree(cp); }
        else ex_navigate(e, &l, TRUE);
    } else ex_navigate(e, &l, TRUE);
    if (!g_demo) {
        frame_show(e->h, SW_SHOWNORMAL);
        force_foreground(e->h);
        SetFocus(e->h);
    }
    e->view_focus = TRUE;
    return e;
}

/* "LonghornShell.exe /explorer <what>": a path, a shell: or ::{} name, or one of the Longhorn words */
static void ex_open_arg(const wchar_t *arg_in)
{
    /* a folder handler's "%1" may come with stray quotes or spaces around it */
    wchar_t argbuf[1100];
    str_copy(argbuf, arg_in ? arg_in : L"", 1100);
    wchar_t *arg = argbuf;
    while (*arg == L' ' || *arg == L'"') arg++;
    size_t n = wcslen(arg);
    while (n && (arg[n - 1] == L' ' || arg[n - 1] == L'"')) arg[--n] = 0;
    if (n == 2 && arg[1] == L':') { arg[2] = L'\\'; arg[3] = 0; }
    if (!*arg || !_wcsicmp(arg, L"computer")) { ex_open(NULL, LK_FOLDER, 0); return; }
    if (!_wcsicmp(arg, L"controlpanel") || !_wcsicmp(arg, L"control")) { ex_open(NULL, LK_CPL, 0); return; }
    {
        /* what a folder handler is given for the desktop's Computer and Control Panel icons */
        const wchar_t *g = arg;
        if (!_wcsnicmp(g, L"shell:", 6)) g += 6;
        while (*g == L':') g++;
        if (!_wcsicmp(g, L"{20D04FE0-3AEA-1069-A2D8-08002B30309D}")) { ex_open(NULL, LK_FOLDER, 0); return; }
        if (!_wcsnicmp(g, L"{26EE0668-A00A-44D7-9371-BEB064C98683}", 38) || !_wcsnicmp(g, L"{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}", 38) ||
            !_wcsnicmp(g, L"{21EC2020-3AEA-1069-A2DD-08002B30309D}", 38)) {
            if (!g[38]) { ex_open(NULL, LK_CPL, 0); return; }
        }
    }
    if (!_wcsnicmp(arg, L"settings", 8) && (!arg[8] || arg[8] == L':')) { settings_open(arg[8] ? arg + 9 : NULL); return; }
    if (!_wcsnicmp(arg, L"search-ms:", 10)) {
        /* a search from the Start menu or the Sidebar: the results in a Longhorn window; Windows' own search window
           when there is nothing to search for, or no search folder could be made */
        wchar_t text[600], loc[MAX_PATH], dn[300];
        search_ms_params(arg, text, loc, dn);
        PIDLIST_ABSOLUTE scope = loc[0] ? pidl_parse(loc) : NULL;
        PIDLIST_ABSOLUTE sp = text[0] ? search_folder_pidl(text, scope, dn[0] ? dn : tr(L"Search Results")) : NULL;
        if (scope) CoTaskMemFree(scope);
        if (sp) { ex_open(sp, LK_FOLDER, 0); CoTaskMemFree(sp); }
        else ShellExecuteW(NULL, NULL, L"explorer.exe", arg, NULL, SW_SHOWNORMAL);
        return;
    }
    for (int i = 0; i < CP_NCATS; i++) {
        wchar_t k[64];
        _snwprintf(k, 64, L"cp:%s", CP_CATS[i].id);
        if (!_wcsicmp(arg, k)) { ex_open(NULL, LK_CPLCAT, i); return; }
    }
    const struct { const wchar_t *w; const GUID *id; } words[] = {
        { L"documents", &FID_Documents }, { L"pictures", &FID_Pictures }, { L"music", &FID_Music }, { L"videos", &FID_Videos },
        { L"downloads", &FID_Downloads }, { L"desktop", &FID_Desktop },
    };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (!_wcsicmp(arg, words[i].w)) { PIDLIST_ABSOLUTE p = pidl_known(words[i].id); ex_open(p, LK_FOLDER, 0); if (p) CoTaskMemFree(p); return; }
    wchar_t ex[1024];
    ExpandEnvironmentStringsW(arg, ex, 1024);
    PIDLIST_ABSOLUTE p = pidl_parse(ex);
    if (!p && !wcsncmp(ex, L"::", 2)) { wchar_t s[1100]; _snwprintf(s, 1100, L"shell:%s", ex); p = pidl_parse(s); }
    if (!p) { ex_open(NULL, LK_FOLDER, 0); return; }
    SFGAOF a = SFGAO_FOLDER | SFGAO_STREAM;
    if (SUCCEEDED(SHGetAttributesFromIDList_(p, &a)) && !(a & SFGAO_FOLDER)) {
        /* a file: open its folder with the file selected */
        PIDLIST_ABSOLUTE parent = ILClone(p);
        if (parent && ILRemoveLastID((PUIDLIST_RELATIVE)parent)) ex_open(parent, LK_FOLDER, 0);
        if (parent) CoTaskMemFree(parent);
    } else ex_open(p, LK_FOLDER, 0);
    CoTaskMemFree(p);
}

/* ---------------------------------------------------------------------------------------------------- /exshots (testing) */

static void ex_pump(ExWin *e, DWORD ms)
{
    DWORD t0 = GetTickCount();
    MSG m;
    for (;;) {
        for (int i=0; i<64 && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE); i++) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (GetTickCount() - t0 >= ms && (!e || !e->loading)) break;
        if (GetTickCount() - t0 > ms + 15000) break;
        Sleep(15);
    }
}

static void ex_shot(ExWin *e, const wchar_t *dir, const wchar_t *name)
{
    e->f.active = TRUE;
    ex_render(e);
    e->f.active = TRUE;
    GdiFlush();
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s\\ex-%s.bmp", dir, name);
    save_canvas_bmp(&e->cv, p);
    /* the open menus, placed relative to the window */
    POINT o = { 0, 0 };
    ClientToScreen(e->h, &o);
    FILE *lay = NULL;
    _snwprintf(p, MAX_PATH, L"%s\\ex-%s.txt", dir, name);
    lay = _wfopen(p, L"w");
    if (lay) fwprintf(lay, L"window %d %d %d %d %d\n", 0, 0, e->cv.w, e->cv.h, e->f.max ? 1 : 0);
    for (int i = 0; i < g_nmw; i++) {
        _snwprintf(p, MAX_PATH, L"%s\\ex-%s-menu%d.bmp", dir, name, i);
        save_canvas_bmp(&g_mw[i].cv, p);
        if (lay) fwprintf(lay, L"menu%d %d %d\n", i, g_mw[i].x - o.x, g_mw[i].y - o.y);
    }
    if (lay) fclose(lay);
    LOG(L"shot %s", name);
}

static BOOL ex_run_shots(const wchar_t *dir)
{
    g_ex_shots = TRUE;
    /* 1: Computer, tiles in groups */
    ExWin *e = ex_open(NULL, LK_FOLDER, 0);
    if (!e) return FALSE;
    SetWindowPos(e->h, NULL, 40, 40, S(900), S(640), SWP_NOZORDER | SWP_NOACTIVATE);
    ex_relayout(e);
    ex_pump(e, 1500);
    if (e->loading || e->failed || !e->list.n) goto incomplete;
    ex_shot(e, dir, L"01-computer");
    /* 2: a selected drive: the task buttons in the band */
    if (e->norder) { ex_click_item(e, e->order[0], FALSE, FALSE); e->view_focus = TRUE; SetFocus(e->h); e->hot = e->norder > 1 ? e->order[1] : -1; }
    ex_pump(e, 200);
    ex_shot(e, dir, L"02-selected");
    SetWindowPos(e->h, NULL, 0, 0, S(560), S(400), SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
    ex_shot(e, dir, L"02-narrow");
    SetWindowPos(e->h, NULL, 0, 0, S(900), S(640), SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
    /* 3: the Windows folder in tiles, a hot crumb */
    wchar_t windows[MAX_PATH];
    UINT len = GetWindowsDirectoryW(windows, ARRAYSIZE(windows));
    PIDLIST_ABSOLUTE p = len && len < ARRAYSIZE(windows) ? pidl_parse(windows) : NULL;
    if (!p) goto incomplete;
    ex_go_pidl(e, p);
    CoTaskMemFree(p);
    ex_pump(e, 1500);
    if (e->loading || e->failed || !e->list.n) goto incomplete;
    e->hot_part = HP_CRUMB + 1;
    ex_shot(e, dir, L"03-folder");
    e->hot_part = HP_NONE;
    /* 4: details, sorted by type */
    ex_set_view(e, VW_DETAILS);
    ex_pump(e, 300);
    ex_shot(e, dir, L"04-details");
    /* 5: icons with the File menu open */
    ex_set_view(e, VW_ICONS);
    ex_menubar_open(e, 2);
    if (g_nmw) { g_mw[0].hot = 2; menu_paint(0); }
    ex_pump(e, 300);
    ex_shot(e, dir, L"05-viewmenu");
    menu_close_all();
    e->down_part = HP_NONE;
    ex_set_view(e, VW_TILES);
    /* 6: Control Panel */
    ex_go_cp(e, LK_CPL, 0);
    ex_pump(e, 300);
    e->hot_part = HP_LINK + 2;
    ex_shot(e, dir, L"06-controlpanel");
    tf_set(&e->filter, L"display");
    ex_shot(e, dir, L"06-filter-display");
    tf_set(&e->filter, L"");
    /* 7: a category */
    ex_go_cp(e, LK_CPLCAT, 0);
    ex_pump(e, 300);
    e->hot_part = HP_NONE;
    ex_shot(e, dir, L"07-cpcategory");
    /* 8: maximized */
    PIDLIST_ABSOLUTE docs = pidl_known(&FID_Documents);
    if (docs) { ex_go_pidl(e, docs); CoTaskMemFree(docs); }
    ex_pump(e, 1000);
    e->f.max = TRUE;
    frame_resized(&e->f);
    e->f.max = TRUE;
    {
        RECT cl;
        GetClientRect(e->h, &cl);
        e->f.w = cl.right;
        e->f.hgt = cl.bottom;
    }
    ex_relayout(e);
    e->f.max = TRUE;
    ex_render(e);
    ex_shot(e, dir, L"08-max");
    e->f.max = FALSE;
    /* 9: the context menu of the background */
    ex_relayout(e);
    {
        POINT pt = { e->rc_items.left + S(200), e->rc_items.top + S(60) };
        ClientToScreen(e->h, &pt);
        ex_context_menu(e, pt.x, pt.y, TRUE);
        if (g_nmw) { g_mw[0].hot = 0; menu_paint(0); menu_open_sub(0, 0); }
        ex_pump(e, 300);
        ex_shot(e, dir, L"09-context");
        menu_close_all();
    }
    /* 10, 11: Longhorn Settings */
    {
        ExLoc l = { LK_SETTINGS, 0, NULL, 0 };
        ex_navigate(e, &l, TRUE);
        ex_pump(e, 300);
        e->tree_hot = 4;
        e->hot_part = HP_LINK + 3;
        ex_shot(e, dir, L"10-settings");
        ExLoc l2 = { LK_SETTINGS, set_page_index(L"appearance"), NULL, 0 };
        ex_navigate(e, &l2, TRUE);
        ex_pump(e, 300);
        e->tree_hot = -1;
        e->hot_part = HP_NONE;
        ex_shot(e, dir, L"11-settings-appearance");
        ExLoc l3 = { LK_SETTINGS, set_page_index(L"about"), NULL, 0 };
        ex_navigate(e, &l3, TRUE);
        ex_pump(e, 300);
        ex_shot(e, dir, L"12-settings-about");
    }
    DestroyWindow(e->h);
    /* 13: About Windows */
    about_open();
    if (g_about) {
        MSG m;
        DWORD until = GetTickCount() + 300;
        while (GetTickCount() < until) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(10); }
        HDC dc = GetDC(g_about);
        about_paint(dc);
        ReleaseDC(g_about, dc);
        wchar_t path[MAX_PATH];
        _snwprintf(path, MAX_PATH, L"%s\\ex-13-about.bmp", dir);
        save_canvas_bmp(&g_about_cv, path);
        DestroyWindow(g_about);
    }
    return TRUE;
incomplete:
    LOG(L"Explorer test incomplete gen=%u loading=%d failed=%d items=%d", e->gen, e->loading, e->failed, e->list.n);
    DestroyWindow(e->h);
    return FALSE;
}
