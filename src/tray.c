/* Shared notification area. The Longhorn pins are per-user shortcuts.
   Windows still owns live third-party icons and their context menus. */
enum { TR_NET, TR_VOL, TR_SECURITY, TR_APP, TR_COUNT = TR_APP + 5, TR_MORE, TR_CLOCK, TR_NOTIFY, TR_CONTROL };
#define TR_SLOTS 5
static const wchar_t *const tray_key[] = {L"TrayPin0", L"TrayPin1", L"TrayPin2", L"TrayPin3", L"TrayPin4"};
static const wchar_t *const tray_builtin[] = {L"Network connections", L"Volume", L"Windows Security"};
static Img tray_images[TR_COUNT], tray_bell, tray_control;
static wchar_t tray_paths[TR_SLOTS][MAX_PATH];
static DWORD tray_mask;
static int tray_pins[TR_SLOTS], tray_count;
static void taskbar_layout(void);
static void taskbar_paint(void);
static void view_relayout(void);
static void tray_activate(int item, int x, int y);

static const wchar_t *tray_name(int i)
{
    if (i < 0) return L"";
    if (i < TR_APP) return tr(tray_builtin[i]);
    if (i < TR_COUNT) return PathFindFileNameW(tray_paths[i - TR_APP]);
    switch (i) {
    case TR_NOTIFY: return tr(is_win11() ? L"Notification Center  (Win+N)" : L"Notification Center  (Win+A)");
    case TR_CONTROL: return tr(L"Longhorn Control");
    case TR_CLOCK: return tr(L"Clock and calendar");
    default: return tr(L"Expand notification area");
    }
}

static void tray_load(void)
{
    const wchar_t *const src[] = {L"t-net", L"t-vol", L"t-security"};
    for (int i = 0; i < TR_APP; i++) if (!tray_images[i].px) img_load(src[i], &tray_images[i]);
    if (!tray_bell.px) img_load(L"t-msg", &tray_bell);
    if (!tray_control.px) img_load(L"set-longhorn", &tray_control);
    tray_count = 0;
    tray_mask = reg_dword(L"TrayPins", 7);
    for (int i = 0; i < TR_COUNT; i++) {
        if (i >= TR_APP) {
            int j = i - TR_APP;
            img_free(&tray_images[i]);
            reg_str(tray_key[j], tray_paths[j], MAX_PATH, L"");
            if (!tray_paths[j][0]) continue;
            SHFILEINFOW info = {0};
            if (SHGetFileInfoW(tray_paths[j], 0, &info, sizeof(info), SHGFI_ICON | SHGFI_SMALLICON) && info.hIcon) {
                icon_to_img(info.hIcon, S(16), &tray_images[i]);
                DestroyIcon(info.hIcon);
            }
            if (!tray_images[i].px) img_load(L"m-app", &tray_images[i]);
        }
        if ((tray_mask & (1u << i)) && tray_count < TR_SLOTS) tray_pins[tray_count++] = i;
    }
}

static void tray_sync_windows(BOOL enable)
{
    if (g_demo || !g_tb) return;
    NOTIFYICONDATAW ni = {0};
    ni.cbSize = sizeof(ni);
    ni.hWnd = g_tb;
    ni.uID = 4074;
    if (!enable) { Shell_NotifyIconW(NIM_DELETE, &ni); return; }
    ni.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    ni.uCallbackMessage = WM_APP_TRAYCMD;
    ni.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
    str_copy(ni.szTip, tr(L"Longhorn Control"), ARRAYSIZE(ni.szTip));
    if (!Shell_NotifyIconW(NIM_MODIFY, &ni)) Shell_NotifyIconW(NIM_ADD, &ni);
}

static void tray_draw(Canvas *c, RECT r, int item, BOOL hot)
{
    int w = r.right - r.left, h = r.bottom - r.top, sz = S(16);
    if (w < 1 || h < 1) return;
    if (hot) fill_rrect(c, r.left, r.top, w, h, SF(3), 0x44FFFFFF);
    int cx = r.left + w / 2, cy = r.top + h / 2;
    if (item == TR_MORE) {
        for (int k = -1; k <= 1; k += 2) {
            double x = cx + k * SF(2.3);
            draw_line(c, x + SF(1.7), cy - SF(3.5), x - SF(1.7), cy, SF(1.6), 0xFFFFFFFF, TRUE);
            draw_line(c, x - SF(1.7), cy, x + SF(1.7), cy + SF(3.5), SF(1.6), 0xFFFFFFFF, TRUE);
        }
    } else if (item == TR_CLOCK) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t s[24];
        _snwprintf(s, 24, L"%d:%02d %s", (t.wHour + 11) % 12 + 1, t.wMinute, t.wHour >= 12 ? L"PM" : L"AM");
        TextFx fx = {0, 0, 0, 0xCC000000, 0, S(1), S(1)};
        text_fx(c, font(12, FW_NORMAL), s, r, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF, &fx);
    } else {
        Img *img = item == TR_NOTIFY ? &tray_bell : item == TR_CONTROL ? &tray_control : &tray_images[item];
        draw_img_at(c, img, cx - sz / 2, cy - sz / 2, sz, sz, 255);
    }
}

static void tray_pick(void)
{
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW dlg = {0};
    dlg.lStructSize = sizeof(dlg);
    dlg.lpstrFile = path;
    dlg.nMaxFile = MAX_PATH;
    dlg.lpstrFilter = ui_zh?L"程序和快捷方式\0*.exe;*.lnk\0\0":L"Programs and shortcuts\0*.exe;*.lnk\0\0";
    dlg.lpstrTitle = tr(L"Pin a program to the notification area");
    dlg.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_DONTADDTORECENT | OFN_NODEREFERENCELINKS;
    if (!GetOpenFileNameW(&dlg)) return;
    const wchar_t *ext = PathFindExtensionW(path);
    if (_wcsicmp(ext, L".exe") && _wcsicmp(ext, L".lnk")) return;
    int slot = -1;
    for (int j = 0; j < TR_SLOTS; j++) {
        if (!_wcsicmp(path, tray_paths[j])) return;
        if (slot < 0 && !tray_paths[j][0]) slot = j;
    }
    if (slot < 0) return;
    reg_set_str(tray_key[slot], path);
    tray_mask |= 1u << (TR_APP + slot);
}

enum { TR_RUN = 100, TR_PIN = 200, TR_ADD = 300, TR_NATIVE, TR_CENTER, TR_DATETIME, TR_SETTINGS, TR_SHOW, TR_EXIT };
static void tray_menu_cb(int id, MenuItem *it)
{
    (void)it;
    POINT pt;
    GetCursorPos(&pt);
    if (id == TR_NATIVE) { win_taskbar_peek(); return; }
    if (id == TR_SETTINGS) { open_control(); return; }
    if (id == TR_DATETIME) { launch(L"control.exe", L"timedate.cpl"); return; }
    if (id == TR_CENTER) { tray_activate(TR_NOTIFY, pt.x, pt.y); return; }
    if (id == TR_EXIT) { PostMessageW(g_tb, WM_APP_EXIT, 0, 0); return; }
    if (id == TR_SHOW) { PostMessageW(g_tb, WM_APP_START, 0, 0); return; }
    if (id >= TR_RUN && id < TR_RUN + TR_COUNT) { tray_activate(id - TR_RUN, pt.x, pt.y); return; }
    if (id == TR_ADD && tray_count < TR_SLOTS) tray_pick();
    else if (id >= TR_PIN && id < TR_PIN + TR_COUNT) {
        int i = id - TR_PIN;
        if (i >= TR_APP) reg_set_str(tray_key[i - TR_APP], L"");
        tray_mask ^= 1u << i;
    } else return;
    reg_set_dword(L"TrayPins", tray_mask);
    tray_load();
    view_relayout();
    taskbar_layout();
    taskbar_paint();
}

static void tray_menu(int x, int y, int selected)
{
    static MenuDef *m;
    menu_close_all();
    menu_free(m);
    m = menu_new(MK_STATIC, TRUE);
    if (!m) return;
    if (selected >= 0 && selected < TR_COUNT) {
        menu_add(m, tray_name(selected), TR_RUN + selected, MI_BOLD);
        menu_add(m, tr(L"Unpin from notification area"), TR_PIN + selected, 0);
        menu_sep(m);
    } else {
        for (int i = 0; i < TR_COUNT; i++) {
            if (i >= TR_APP && !tray_paths[i - TR_APP][0]) continue;
            MenuItem *a = menu_add(m, tray_name(i), TR_RUN + i, 0);
            Img *img = &tray_images[i];
            if (!a || !img->px) continue;
            size_t n = (size_t)img->w * img->h * 4;
            a->icon.px = malloc(n);
            if (a->icon.px) { memcpy(a->icon.px, img->px, n); a->icon.w = img->w; a->icon.h = img->h; }
            a->icon_tried = TRUE;
        }
        menu_sep(m);
    }
    MenuItem *pins = menu_add(m, tr(L"Pinned icons"), 0, 0);
    if (pins && (pins->sub = menu_new(MK_STATIC, FALSE))) {
        for (int i = 0; i < TR_COUNT; i++) {
            if (i >= TR_APP && !tray_paths[i - TR_APP][0]) continue;
            menu_add(pins->sub, tray_name(i), TR_PIN + i, tray_mask & (1u << i) ? MI_CHECK : tray_count >= TR_SLOTS ? MI_DISABLED : 0);
        }
    }
    menu_add(m, tray_count < TR_SLOTS ? tr(L"Pin a program...") : tr(L"Unpin an icon to add another"), TR_ADD, tray_count < TR_SLOTS ? 0 : MI_DISABLED);
    menu_add(m, tr(L"Show Windows notification area"), TR_NATIVE, MI_BOLD);
    menu_add(m, tr(L"Adjust Date/Time..."), TR_DATETIME, 0);
    menu_add(m, tr(L"Notification Center"), TR_CENTER, 0);
    menu_sep(m);
    menu_add(m, tr(L"Longhorn Control..."), TR_SETTINGS, 0);
    menu_add(m, tr(L"Exit Longhorn Shell"), TR_EXIT, 0);
    menu_show(m, x, y, TRUE, tray_menu_cb, g_tb);
}
