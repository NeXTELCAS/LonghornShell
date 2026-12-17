/*
 * run_power.h - Authentic Build 4074 Run dialog (Win+R / Start Menu Run) with MRU history & Browse,
 * and Authentic Build 4074 "Turn off computer" 3-button dialog matching session.c's Log Off Windows
 * (g_lo_dlg silver-slate metallic frame, 4-color Windows flag, classic glossy square icons & Cancel).
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

/* ============================================================================================
 * 1. Authentic Build 4074 Classic/Jade Run Dialog (LonghornRunDlg)
 * ============================================================================================ */
static HWND g_run_wnd, g_run_combo, g_run_ok, g_run_cancel, g_run_browse;
static HFONT g_run_font;
static HICON g_run_icon;
static WNDPROC g_run_edit_old;

#define ID_RUN_COMBO  301
#define ID_RUN_OK     302
#define ID_RUN_CANCEL 303
#define ID_RUN_BROWSE 304

static void run4074_load_mru(HWND combo)
{
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    wchar_t buf[2048];
    reg_str(L"RunMRU", buf, 2048, L"notepad.exe|cmd.exe|explorer.exe|calc.exe|regedit.exe");
    wchar_t *ctx = NULL;
    for (wchar_t *tok = wcstok(buf, L"|", &ctx); tok; tok = wcstok(NULL, L"|", &ctx)) {
        if (*tok) SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)tok);
    }
    if (SendMessageW(combo, CB_GETCOUNT, 0, 0) > 0) SendMessageW(combo, CB_SETCURSEL, 0, 0);
}

static void run4074_save_mru(const wchar_t *cmd)
{
    if (!cmd || !*cmd) return;
    wchar_t cur[2048], out[2048];
    reg_str(L"RunMRU", cur, 2048, L"");
    str_copy(out, cmd, 2048);
    int n = 1;
    wchar_t *ctx = NULL;
    for (wchar_t *tok = wcstok(cur, L"|", &ctx); tok && n < 10; tok = wcstok(NULL, L"|", &ctx)) {
        if (!*tok || !_wcsicmp(tok, cmd)) continue;
        if (wcslen(out) + wcslen(tok) + 2 < 2048) {
            wcscat(out, L"|");
            wcscat(out, tok);
            n++;
        }
    }
    reg_set_str(L"RunMRU", out);
}

static BOOL run4074_exec(const wchar_t *raw)
{
    if (!raw) return FALSE;
    while (*raw == L' ' || *raw == L'\t') raw++;
    if (!*raw) return FALSE;
    wchar_t exp[1024];
    ExpandEnvironmentStringsW(raw, exp, 1024);
    exp[1023] = 0;

    wchar_t file[1024] = {0}, params[1024] = {0};
    if (exp[0] == L'"') {
        const wchar_t *q = wcschr(exp + 1, L'"');
        if (q) {
            size_t len = (size_t)(q - (exp + 1));
            if (len >= 1024) len = 1023;
            wcsncpy(file, exp + 1, len);
            file[len] = 0;
            const wchar_t *p = q + 1;
            while (*p == L' ' || *p == L'\t') p++;
            str_copy(params, p, 1024);
        } else str_copy(file, exp + 1, 1024);
    } else {
        DWORD attr = GetFileAttributesW(exp);
        if (attr != INVALID_FILE_ATTRIBUTES || wcsstr(exp, L"://") || !_wcsnicmp(exp, L"ms-", 3) || !_wcsnicmp(exp, L"shell:", 6)) {
            str_copy(file, exp, 1024);
        } else {
            const wchar_t *sp = wcschr(exp, L' ');
            if (sp) {
                size_t len = (size_t)(sp - exp);
                if (len >= 1024) len = 1023;
                wcsncpy(file, exp, len);
                file[len] = 0;
                while (*sp == L' ' || *sp == L'\t') sp++;
                str_copy(params, sp, 1024);
            } else str_copy(file, exp, 1024);
        }
    }
    if (g_demo) { LOG(L"run4074: %s %s", file, params); return TRUE; }
    if (!params[0]) {
        if (!_wcsicmp(file, L"winver") || !_wcsicmp(file, L"winver.exe")) {
            if (lh_run(L"/about")) { run4074_save_mru(raw); return TRUE; }
        } else if ((!_wcsicmp(file, L"control") || !_wcsicmp(file, L"control.exe")) && reg_dword(L"LonghornControlPanel", 1)) {
            if (lh_run(L"/cpl")) { run4074_save_mru(raw); return TRUE; }
        } else if ((!_wcsicmp(file, L"explorer") || !_wcsicmp(file, L"explorer.exe")) && reg_dword(L"LonghornExplorer", 1)) {
            launch_explorer(NULL); run4074_save_mru(raw); return TRUE;
        } else if (!_wcsicmp(file, L"ms-settings:") && reg_dword(L"LonghornSettings", 1)) {
            if (lh_run(L"/settings")) { run4074_save_mru(raw); return TRUE; }
        }
    }
    AllowSetForegroundWindow(ASFW_ANY);
    SHELLEXECUTEINFOW sei;
    memset(&sei, 0, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.hwnd = g_run_wnd;
    sei.lpFile = file;
    sei.lpParameters = params[0] ? params : NULL;
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) {
        run4074_save_mru(raw);
        return TRUE;
    }
    return FALSE;
}

static void run4074_close(void)
{
    if (g_run_wnd && IsWindowVisible(g_run_wnd)) ShowWindow(g_run_wnd, SW_HIDE);
}

static void run4074_submit(void)
{
    wchar_t cmd[1024] = {0};
    if (g_run_combo) GetWindowTextW(g_run_combo, cmd, 1024);
    if (!cmd[0]) return;
    ShowWindow(g_run_wnd, SW_HIDE);
    if (!run4074_exec(cmd)) {
        ShowWindow(g_run_wnd, SW_SHOW);
        force_foreground(g_run_wnd);
    }
}

static LRESULT CALLBACK run4074_edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN) {
        if (wp == VK_RETURN) { run4074_submit(); return 0; }
        if (wp == VK_ESCAPE) { run4074_close(); return 0; }
    }
    return CallWindowProcW(g_run_edit_old, h, msg, wp, lp);
}

static void run4074_layout(void)
{
    HFONT nf = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, g_ui_font);
    if (nf) {
        HWND ctrls[] = { g_run_combo, g_run_ok, g_run_cancel, g_run_browse };
        for (int i = 0; i < 4; i++) if (ctrls[i]) SendMessageW(ctrls[i], WM_SETFONT, (WPARAM)nf, TRUE);
        if (g_run_font) DeleteObject(g_run_font);
        g_run_font = nf;
    }
    if (g_run_combo) MoveWindow(g_run_combo, S(64), S(68), S(278), S(160), TRUE);
    if (g_run_ok) MoveWindow(g_run_ok, S(106), S(108), S(74), S(24), TRUE);
    if (g_run_cancel) MoveWindow(g_run_cancel, S(186), S(108), S(74), S(24), TRUE);
    if (g_run_browse) MoveWindow(g_run_browse, S(266), S(108), S(76), S(24), TRUE);
}

static void run4074_open(void)
{
    if (!g_run_wnd) return;
    int W = S(366), H = S(178);
    int x = g_tb_x + S(12);
    int y = g_tb_y - H - S(8);
    POINT cur;
    MONITORINFO mi = { sizeof(mi) };
    if (GetCursorPos(&cur) && GetMonitorInfoW(MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST), &mi)) {
        if (!(mi.dwFlags & MONITORINFOF_PRIMARY)) {
            x = mi.rcWork.left + S(12);
            y = mi.rcWork.bottom - H - S(38);
        }
        if (y < mi.rcWork.top + S(12)) y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - H) / 2;
    } else if (y < S(12)) {
        y = (g_scr_h - H) / 2;
    }
    run4074_layout();
    SetWindowTextW(g_run_wnd, ui_zh ? L"\u8fd0\u884c" : L"Run");
    if (g_run_ok) SetWindowTextW(g_run_ok, ui_zh ? L"\u786e\u5b9a" : L"OK");
    if (g_run_cancel) SetWindowTextW(g_run_cancel, ui_zh ? L"\u53d6\u6d88" : L"Cancel");
    if (g_run_browse) SetWindowTextW(g_run_browse, ui_zh ? L"\u6d4f\u89c8(B)..." : L"Browse...");
    run4074_load_mru(g_run_combo);
    SetWindowPos(g_run_wnd, HWND_TOPMOST, x, y, W, H, SWP_SHOWWINDOW);
    InvalidateRect(g_run_wnd, NULL, TRUE);
    force_foreground(g_run_wnd);
    if (g_run_combo) {
        SetFocus(g_run_combo);
        SendMessageW(g_run_combo, CB_SETEDITSEL, 0, MAKELPARAM(0, -1));
    }
    play_sound(L"menu", FALSE);
}

static LRESULT CALLBACK run4074_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g_run_font = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, g_ui_font);
        ExtractIconExW(L"shell32.dll", 24, &g_run_icon, NULL, 1);
        g_run_combo = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL,
            S(64), S(68), S(278), S(160), h, (HMENU)ID_RUN_COMBO, g_inst, NULL);
        g_run_ok = CreateWindowExW(0, L"BUTTON", L"OK",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            S(106), S(108), S(74), S(24), h, (HMENU)ID_RUN_OK, g_inst, NULL);
        g_run_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            S(186), S(108), S(74), S(24), h, (HMENU)ID_RUN_CANCEL, g_inst, NULL);
        g_run_browse = CreateWindowExW(0, L"BUTTON", L"Browse...",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            S(266), S(108), S(76), S(24), h, (HMENU)ID_RUN_BROWSE, g_inst, NULL);
        HWND ctrls[] = { g_run_combo, g_run_ok, g_run_cancel, g_run_browse };
        for (int i = 0; i < 4; i++) if (ctrls[i]) SendMessageW(ctrls[i], WM_SETFONT, (WPARAM)g_run_font, TRUE);
        COMBOBOXINFO cbi = { .cbSize = sizeof(cbi) };
        if (g_run_combo && GetComboBoxInfo(g_run_combo, &cbi) && cbi.hwndItem) {
            g_run_edit_old = (WNDPROC)SetWindowLongPtrW(cbi.hwndItem, GWLP_WNDPROC, (LONG_PTR)run4074_edit_proc);
        }
        if (is_win11()) {
            DWORD cap = RGB(208, 224, 232), txt = RGB(12, 24, 38), brd = RGB(104, 134, 148), crn = 3;
            DwmSetWindowAttribute(h, DWMWA_WINDOW_CORNER_PREFERENCE, &crn, sizeof(crn));
            DwmSetWindowAttribute(h, DWMWA_CAPTION_COLOR, &cap, sizeof(cap));
            DwmSetWindowAttribute(h, DWMWA_TEXT_COLOR, &txt, sizeof(txt));
            DwmSetWindowAttribute(h, DWMWA_BORDER_COLOR, &brd, sizeof(brd));
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        /* Authentic Build 4074 classic light silver-pearl dialog surface */
        HBRUSH bg = CreateSolidBrush(RGB(239, 241, 244));
        FillRect(dc, &rc, bg);
        DeleteObject(bg);

        /* Classic Run icon from shell32.dll (index 24) cached in WM_CREATE */
        if (g_run_icon) {
            DrawIconEx(dc, S(16), S(16), g_run_icon, S(32), S(32), 0, NULL, DI_NORMAL);
        }

        SetBkMode(dc, TRANSPARENT);
        HGDIOBJ of = SelectObject(dc, g_run_font);
        SetTextColor(dc, RGB(18, 24, 32));
        RECT desc = { S(60), S(14), rc.right - S(16), S(56) };
        DrawTextW(dc, ui_zh ? L"\u8bf7\u952e\u5165\u7a0b\u5e8f\u3001\u6587\u4ef6\u5939\u3001\u6587\u6863\u6216 Internet \u8d44\u6e90\u7684\u540d\u79f0\uff0cWindows \u5c06\u4e3a\u60a8\u6253\u5f00\u5b83\u3002"
                            : L"Type the name of a program, folder, document, or Internet resource, and Windows will open it for you.",
                  -1, &desc, DT_WORDBREAK);

        RECT lbl = { S(16), S(68), S(60), S(90) };
        DrawTextW(dc, ui_zh ? L"\u6253\u5f00(O):" : L"Open:", -1, &lbl, DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, of);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_RUN_OK) { run4074_submit(); return 0; }
        if (id == ID_RUN_CANCEL) { run4074_close(); return 0; }
        if (id == ID_RUN_BROWSE) {
            wchar_t path[MAX_PATH] = {0};
            OPENFILENAMEW ofn = { sizeof(ofn) };
            ofn.hwndOwner = h;
            ofn.lpstrFilter = ui_zh
                ? L"\u7a0b\u5e8f (*.exe;*.bat;*.cmd;*.msc)\0*.exe;*.bat;*.cmd;*.msc\0\u6240\u6709\u6587\u4ef6 (*.*)\0*.*\0"
                : L"Programs (*.exe;*.bat;*.cmd;*.msc)\0*.exe;*.bat;*.cmd;*.msc\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile = path;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&ofn)) {
                wchar_t quoted[MAX_PATH + 4];
                if (wcschr(path, L' ')) _snwprintf(quoted, MAX_PATH + 4, L"\"%s\"", path);
                else str_copy(quoted, path, MAX_PATH + 4);
                SetWindowTextW(g_run_combo, quoted);
            }
            return 0;
        }
        break;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { run4074_close(); return 0; }
        if (wp == VK_RETURN) { run4074_submit(); return 0; }
        break;
    case WM_CLOSE:
        run4074_close();
        return 0;
    case WM_DESTROY:
        if (g_run_font) { DeleteObject(g_run_font); g_run_font = NULL; }
        if (g_run_icon) { DestroyIcon(g_run_icon); g_run_icon = NULL; }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* ============================================================================================
 * 2. Authentic Build 4074 "Turn off computer" 3-Button Dialog (LonghornPowerDlg)
 *    Reuses the exact embedded Build 4074 logoff-dlg bitmap (315x201 silver-slate metallic
 *    header + 4-color Windows flag + #EAEAEA body + classic Cancel button from session.c).
 * ============================================================================================ */
static HWND g_pw_wnd;
static Canvas g_pw_cv;
static int g_pw_hot = -1, g_pw_press = -1, g_pw_alpha;
static BOOL g_pw_preview, g_pw_shift;

#define PW_BTN_STANDBY  0
#define PW_BTN_TURNOFF  1
#define PW_BTN_RESTART  2
#define PW_BTN_CANCEL   3
static RECT g_pw_mon;

static RECT pw_dlg_rect(void)
{
    int mw = (g_pw_mon.right > g_pw_mon.left) ? (g_pw_mon.right - g_pw_mon.left) : g_scr_w;
    int mh = (g_pw_mon.bottom > g_pw_mon.top) ? (g_pw_mon.bottom - g_pw_mon.top) : g_scr_h;
    RECT r;
    r.left = mw / 2 - S(157);
    r.top = mh / 2 - S(120);
    if (r.top < S(16)) r.top = S(16);
    r.right = r.left + S(315);
    r.bottom = r.top + S(201);
    return r;
}

static RECT pw_part(int p)
{
    RECT d = pw_dlg_rect(), r;
    if (p == PW_BTN_CANCEL) {
        r.left = d.left + S(245); r.top = d.top + S(169);
        r.right = r.left + S(59); r.bottom = r.top + S(19);
    } else {
        int xs[3] = { 26, 117, 208 };
        r.left = d.left + S(xs[p]);
        r.top = d.top + S(78);
        r.right = r.left + S(80);
        r.bottom = r.top + S(58);
    }
    return r;
}

/* Classic Build 4074 / XP 34x34 glossy rounded-square power tile matching logoff-key / logoff-switch */
static void pw_draw_tile_icon(Canvas *c, int x, int y, int sz, int kind, BOOL hot, BOOL dn)
{
    static const Stop amber[] = { { 0, 0xFFFFDF88 }, { 480, 0xFFE8A018 }, { 1000, 0xFFB06408 } };
    static const Stop red[]   = { { 0, 0xFFFF9888 }, { 480, 0xFFD63222 }, { 1000, 0xFF8C140C } };
    static const Stop green[] = { { 0, 0xFF98E888 }, { 480, 0xFF2FA836 }, { 1000, 0xFF14681A } };
    const Stop *st = kind == 0 ? amber : (kind == 1 ? red : green);

    /* Subtle drop shadow + metallic outer rim + glossy square body */
    fill_rrect(c, x + S(1), y + S(2), sz, sz, SF(5), 0x42000000);
    fill_rrect(c, x, y, sz, sz, SF(5), hot ? 0xFF4A6884 : 0xFF666666);
    fill_rrect_vgrad(c, x + 1, y + 1, sz - 2, sz - 2, SF(4), st, 3);
    /* Classic top half glass gloss */
    static const Stop gl[] = { { 0, 0xAAFFFFFF }, { 1000, 0x18FFFFFF } };
    fill_rrect_vgrad(c, x + S(2), y + S(2), sz - S(4), sz / 2 - S(1), SF(3), gl, 2);
    stroke_rrect(c, x + 1, y + 1, sz - 2, sz - 2, SF(4), 0x80FFFFFF);
    if (hot && !dn) fill_rrect(c, x + 1, y + 1, sz - 2, sz - 2, SF(4), 0x2EFFFFFF);
    if (dn) fill_rrect(c, x + 1, y + 1, sz - 2, sz - 2, SF(4), 0x40000000);

    double cx = x + sz / 2.0, cy = y + sz / 2.0;
    uint32_t fg = 0xFFFFFFFF;
    if (kind == 0) {
        /* Classic Stand By crescent moon */
        fill_disc(c, cx + SF(0.5), cy, sz * 0.25, fg);
        fill_disc(c, cx + SF(3.5), cy - SF(1.5), sz * 0.21, 0xFFD88E14);
    } else if (kind == 1) {
        /* Classic Turn Off power ring + vertical bar */
        stroke_circle(c, cx, cy + SF(1), sz * 0.24, SF(2.2), fg);
        draw_line(c, cx, cy - sz * 0.28, cx, cy + SF(1), SF(2.4), fg, TRUE);
    } else {
        /* Classic Restart circular arrow */
        stroke_circle(c, cx, cy, sz * 0.23, SF(2.1), fg);
        fill_tri(c, cx + sz * 0.18, cy - sz * 0.24, cx + sz * 0.34, cy - sz * 0.04, cx + sz * 0.06, cy - sz * 0.04, fg);
    }
}

static void pw_paint(void)
{
    if (!g_pw_wnd) return;
    int mw = (g_pw_mon.right > g_pw_mon.left) ? (g_pw_mon.right - g_pw_mon.left) : g_scr_w;
    int mh = (g_pw_mon.bottom > g_pw_mon.top) ? (g_pw_mon.bottom - g_pw_mon.top) : g_scr_h;
    if (!canvas_make(&g_pw_cv, mw, mh)) return;
    Canvas *c = &g_pw_cv;
    /* Dimmed backdrop matching session.c's Log Off Windows */
    set_rect(c, 0, 0, c->w, c->h, 0xCC000000);

    RECT d = pw_dlg_rect();
    if (g_lo_dlg.px) {
        draw_img_at(c, &g_lo_dlg, d.left, d.top, S(315), S(201), 255);
    } else {
        /* Fallback matching exact logoff-dlg colors if bitmap wasn't loaded */
        fill_rect(c, d.left, d.top, S(315), S(201), 0xFFEAEAEA);
        static const Stop hdr[] = { { 0, 0xFF606870 }, { 500, 0xFF42484E }, { 1000, 0xFF2C3238 } };
        fill_vgrad(c, d.left + 1, d.top + 1, S(313), S(44), hdr, 3);
        frame_rect(c, d.left, d.top, S(315), S(201), 0xFF202020);
        if (g_img_flag.px) draw_img_at(c, &g_img_flag, d.right - S(40), d.top + S(8), S(28), S(28), 255);
    }

    text_at(c, font_px(ui_zh ? g_ui_font : L"Segoe UI", S(19.5), FW_NORMAL, FALSE),
            ui_zh ? L"\u5173\u95ed\u8ba1\u7b97\u673a" : L"Turn off computer",
            d.left + S(13), d.top + S(9), S(256), S(26), DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF);

    const wchar_t *labels[3] = {
        g_pw_shift ? (ui_zh ? L"\u4f11\u7720" : L"Hibernate") : (ui_zh ? L"\u5f85\u673a" : L"Stand By"),
        ui_zh ? L"\u5173\u95ed" : L"Turn Off",
        ui_zh ? L"\u91cd\u65b0\u542f\u52a8" : L"Restart"
    };
    HFONT tb = font_px(ui_zh ? g_ui_font : L"Tahoma", S(11), FW_BOLD, FALSE);
    for (int i = 0; i < 3; i++) {
        RECT r = pw_part(i);
        if (g_pw_hot == i) {
            fill_rrect(c, r.left - S(4), r.top - S(4), r.right - r.left + S(8), r.bottom - r.top + S(4), SF(5), 0x18346090);
            stroke_rrect(c, r.left - S(4), r.top - S(4), r.right - r.left + S(8), r.bottom - r.top + S(4), SF(5), 0x555A82B0);
        }
        int ix = r.left + (r.right - r.left - S(34)) / 2;
        pw_draw_tile_icon(c, ix, r.top, S(34), i, g_pw_hot == i, g_pw_hot == i && g_pw_press == i);
        text_at(c, tb, labels[i], r.left - S(6), r.top + S(39), r.right - r.left + S(12), S(15),
                DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF000000);
    }

    if (g_pw_preview) {
        text_at(c, font_px(ui_zh ? g_ui_font : L"Tahoma", S(10.5), FW_NORMAL, FALSE),
                ui_zh ? L"\u9884\u89c8\u6a21\u5f0f (\u6309 Esc \u8fd4\u56de)" : L"Preview mode (Esc to close)",
                d.left + S(14), d.top + S(170), S(220), S(18), DT_SINGLELINE | DT_VCENTER, 0xE6E8F4FF);
    } else {
        text_at(c, font_px(ui_zh ? g_ui_font : L"Tahoma", S(9.5), FW_NORMAL, FALSE),
                ui_zh ? L"\u6309\u4f4f Shift \u5207\u6362\u4f11\u7720" : L"Hold Shift for Hibernate",
                d.left + S(14), d.top + S(170), S(220), S(18), DT_SINGLELINE | DT_VCENTER, 0xB8E8F4FF);
    }

    /* Exact Build 4074 silver Cancel button from session.c lo_paint() */
    RECT r = pw_part(PW_BTN_CANCEL);
    int w = r.right - r.left, h = r.bottom - r.top;
    BOOL hot = g_pw_hot == PW_BTN_CANCEL, down = hot && g_pw_press == PW_BTN_CANCEL;
    static const Stop n[] = { { 0, 0xFFFFFFFF }, { 450, 0xFFFBFBFD }, { 500, 0xFFE9E8EE }, { 1000, 0xFFDCDCE0 } };
    static const Stop hv[] = { { 0, 0xFFFFFFFF }, { 450, 0xFFF4F8FD }, { 500, 0xFFE2E9F4 }, { 1000, 0xFFD5DEEC } };
    static const Stop dn[] = { { 0, 0xFFD9D9DE }, { 1000, 0xFFECECF0 } };
    fill_rrect(c, r.left, r.top, w, h, SF(3), hot ? 0xFF7D8AA8 : 0xFF9FA2A8);
    fill_rrect_vgrad(c, r.left + 1, r.top + 1, w - 2, h - 2, SF(2), down ? dn : (hot ? hv : n), down ? 2 : 4);
    stroke_rrect(c, r.left + 1, r.top + 1, w - 2, h - 2, SF(2), 0xB3FFFFFF);
    text_at(c, font_px(ui_zh ? g_ui_font : L"Tahoma", S(11), FW_NORMAL, FALSE),
            ui_zh ? L"\u53d6\u6d88" : L"Cancel", r.left, r.top, w - S(2), h - S(1),
            DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF25205F);

    layered_update(g_pw_wnd, c, g_pw_mon.left, g_pw_mon.top, (BYTE)(g_pw_alpha > 255 ? 255 : g_pw_alpha));
}

static void pw_close(void)
{
    if (g_pw_wnd) { KillTimer(g_pw_wnd, T_ANIM); ShowWindow(g_pw_wnd, SW_HIDE); }
    canvas_free(&g_pw_cv);
}

static void pw_exec_btn(int hit)
{
    BOOL prev = g_pw_preview;
    BOOL sh = g_pw_shift;
    pw_close();
    if (prev || hit == PW_BTN_CANCEL || hit < 0) return;
    if (hit == PW_BTN_STANDBY) session_power(sh ? PW_HIBERNATE : PW_STANDBY);
    else if (hit == PW_BTN_TURNOFF) session_power(PW_SHUTDOWN);
    else if (hit == PW_BTN_RESTART) session_power(PW_RESTART);
}

static void session_shutdown_prompt(BOOL preview_only)
{
    if (!g_pw_wnd) return;
    if (!g_lo_dlg.px) img_load(L"logoff-dlg", &g_lo_dlg);
    g_pw_mon.left = 0; g_pw_mon.top = 0; g_pw_mon.right = g_scr_w; g_pw_mon.bottom = g_scr_h;
    POINT cur;
    MONITORINFO mi = { sizeof(mi) };
    if (GetCursorPos(&cur) && GetMonitorInfoW(MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST), &mi)) g_pw_mon = mi.rcMonitor;
    g_pw_preview = preview_only;
    g_pw_hot = PW_BTN_TURNOFF;
    g_pw_press = -1;
    g_pw_shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    g_pw_alpha = 0;
    pw_paint();
    SetWindowPos(g_pw_wnd, HWND_TOPMOST, g_pw_mon.left, g_pw_mon.top, g_pw_mon.right - g_pw_mon.left, g_pw_mon.bottom - g_pw_mon.top, SWP_SHOWWINDOW);
    force_foreground(g_pw_wnd);
    SetFocus(g_pw_wnd);
    SetTimer(g_pw_wnd, T_ANIM, 15, NULL);
}

static int pw_hit(int x, int y)
{
    for (int i = 0; i < 4; i++) { RECT r = pw_part(i); if (pt_in(&r, x, y)) return i; }
    return -1;
}

static LRESULT CALLBACK pw_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER:
        if (wp == T_ANIM) {
            g_pw_alpha += 45;
            if (g_pw_alpha >= 255) { g_pw_alpha = 255; KillTimer(h, T_ANIM); }
            pw_paint();
        }
        return 0;
    case WM_MOUSEMOVE: {
        int hit = pw_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (hit != g_pw_hot) { g_pw_hot = hit; pw_paint(); }
        return 0;
    }
    case WM_LBUTTONDOWN:
        g_pw_press = pw_hit((short)LOWORD(lp), (short)HIWORD(lp));
        SetCapture(h);
        pw_paint();
        return 0;
    case WM_CAPTURECHANGED:
        if (g_pw_press != -1) { g_pw_press = -1; pw_paint(); }
        return 0;
    case WM_LBUTTONUP: {
        int was = g_pw_press;
        g_pw_press = -1;
        if (GetCapture() == h) ReleaseCapture();
        int hit = pw_hit((short)LOWORD(lp), (short)HIWORD(lp));
        pw_paint();
        if (hit != was || hit < 0) return 0;
        pw_exec_btn(hit);
        return 0;
    }
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wp == VK_SHIFT) {
            if (!g_pw_shift) { g_pw_shift = TRUE; pw_paint(); }
            return 0;
        }
        if (wp == VK_ESCAPE) { pw_close(); return 0; }
        if (wp == VK_LEFT) {
            g_pw_hot = (g_pw_hot <= 0) ? 3 : g_pw_hot - 1;
            pw_paint(); return 0;
        }
        if (wp == VK_RIGHT || wp == VK_TAB) {
            BOOL rev = (wp == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000));
            g_pw_hot = rev ? ((g_pw_hot <= 0) ? 3 : g_pw_hot - 1) : ((g_pw_hot < 0 || g_pw_hot >= 3) ? 0 : g_pw_hot + 1);
            pw_paint(); return 0;
        }
        if (wp == VK_RETURN || wp == VK_SPACE) {
            if (g_pw_hot >= 0) pw_exec_btn(g_pw_hot);
            return 0;
        }
        if (wp == 'S') { g_pw_shift = FALSE; pw_exec_btn(PW_BTN_STANDBY); return 0; }
        if (wp == 'H') { g_pw_shift = TRUE; pw_exec_btn(PW_BTN_STANDBY); return 0; }
        if (wp == 'U') { pw_exec_btn(PW_BTN_TURNOFF); return 0; }
        if (wp == 'R') { pw_exec_btn(PW_BTN_RESTART); return 0; }
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wp == VK_SHIFT && g_pw_shift) { g_pw_shift = FALSE; pw_paint(); }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && IsWindowVisible(h)) pw_close();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
