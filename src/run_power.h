/*
 * run_power.h - Build 4074 Run dialog (Win+R / Start Menu Run) with MRU history & Browse,
 * and Build 4074 dimmed-screen 3-button "Turn off computer" dialog (Stand By / Turn Off / Restart / Cancel).
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

/* ============================================================================================
 * 1. Build 4074 Run Dialog (LonghornRunDlg)
 * ============================================================================================ */
static HWND g_run_wnd, g_run_combo, g_run_ok, g_run_cancel, g_run_browse;
static HFONT g_run_font, g_run_font_b;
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
        /* Try whole string first if it exists as a file/folder or URI */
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

static void run4074_open(void)
{
    if (!g_run_wnd) return;
    int W = S(390), H = S(186);
    int x = S(16);
    int y = g_tb_y - H - S(12);
    if (y < S(16)) y = (g_scr_h - H) / 2;
    SetWindowTextW(g_run_wnd, ui_zh ? L"\u8fd0\u884c - Windows Longhorn" : L"Run - Windows Longhorn");
    if (g_run_ok) SetWindowTextW(g_run_ok, ui_zh ? L"\u786e\u5b9a" : L"OK");
    if (g_run_cancel) SetWindowTextW(g_run_cancel, ui_zh ? L"\u53d6\u6d88" : L"Cancel");
    if (g_run_browse) SetWindowTextW(g_run_browse, ui_zh ? L"\u6d4f\u89c8..." : L"Browse...");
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
        g_run_font_b = CreateFontW(-S(13), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, g_ui_font);
        g_run_combo = CreateWindowExW(0, L"COMBOBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL,
            S(62), S(86), S(308), S(160), h, (HMENU)ID_RUN_COMBO, g_inst, NULL);
        g_run_ok = CreateWindowExW(0, L"BUTTON", L"OK",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            S(130), S(124), S(76), S(25), h, (HMENU)ID_RUN_OK, g_inst, NULL);
        g_run_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            S(212), S(124), S(76), S(25), h, (HMENU)ID_RUN_CANCEL, g_inst, NULL);
        g_run_browse = CreateWindowExW(0, L"BUTTON", L"Browse...",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            S(294), S(124), S(76), S(25), h, (HMENU)ID_RUN_BROWSE, g_inst, NULL);
        HWND ctrls[] = { g_run_combo, g_run_ok, g_run_cancel, g_run_browse };
        for (int i = 0; i < 4; i++) if (ctrls[i]) SendMessageW(ctrls[i], WM_SETFONT, (WPARAM)g_run_font, TRUE);
        COMBOBOXINFO cbi = { .cbSize = sizeof(cbi) };
        if (g_run_combo && GetComboBoxInfo(g_run_combo, &cbi) && cbi.hwndItem) {
            g_run_edit_old = (WNDPROC)SetWindowLongPtrW(cbi.hwndItem, GWLP_WNDPROC, (LONG_PTR)run4074_edit_proc);
        }
        if (is_win11()) {
            DWORD cap = RGB(188, 220, 228), txt = RGB(4, 5, 62), brd = RGB(53, 102, 117), crn = 3;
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
        /* Build 4074 Jade/Aurora header band */
        int bh = S(36);
        for (int y = 0; y < bh; y++) {
            double t = (double)y / (double)bh;
            int r = (int)(26 + 34 * t), g = (int)(74 + 62 * t), b = (int)(98 + 64 * t);
            HBRUSH br = CreateSolidBrush(RGB(r, g, b));
            RECT row = { 0, y, rc.right, y + 1 };
            FillRect(dc, &row, br);
            DeleteObject(br);
        }
        HBRUSH sep = CreateSolidBrush(RGB(140, 212, 224));
        RECT sr = { 0, bh, rc.right, bh + 1 };
        FillRect(dc, &sr, sep);
        DeleteObject(sep);

        /* Soft pearl Jade body */
        HBRUSH bg = CreateSolidBrush(RGB(238, 243, 246));
        RECT body = { 0, bh + 1, rc.right, rc.bottom };
        FillRect(dc, &body, bg);
        DeleteObject(bg);

        SetBkMode(dc, TRANSPARENT);
        HGDIOBJ of = SelectObject(dc, g_run_font_b);
        SetTextColor(dc, RGB(245, 252, 255));
        RECT hdr = { S(14), S(6), rc.right - S(14), bh };
        DrawTextW(dc, ui_zh ? L"\u8f93\u5165\u7a0b\u5e8f\u3001\u6587\u4ef6\u5939\u3001\u6587\u6863\u6216 Internet \u8d44\u6e90\u7684\u540d\u79f0"
                            : L"Type the name of a program, folder, document, or Internet resource",
                  -1, &hdr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

        SelectObject(dc, g_run_font);
        SetTextColor(dc, RGB(28, 42, 56));
        RECT desc = { S(16), bh + S(10), rc.right - S(16), bh + S(44) };
        DrawTextW(dc, ui_zh ? L"Windows Longhorn \u5c06\u4e3a\u4f60\u6253\u5f00\u5b83\u3002\u652f\u6301\u73af\u5883\u53d8\u91cf\u4e0e\u5386\u53f2\u8bb0\u5f55\u3002"
                            : L"Windows will open it for you. Environment variables and history are supported.",
                  -1, &desc, DT_WORDBREAK);

        RECT lbl = { S(16), S(86), S(58), S(108) };
        DrawTextW(dc, ui_zh ? L"\u6253\u5f00:" : L"Open:", -1, &lbl, DT_SINGLELINE | DT_VCENTER);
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
            ofn.lpstrFilter = L"Programs (*.exe;*.bat;*.cmd;*.msc)\0*.exe;*.bat;*.cmd;*.msc\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile = path;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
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
        if (g_run_font_b) { DeleteObject(g_run_font_b); g_run_font_b = NULL; }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* ============================================================================================
 * 2. Build 4074 Dimmed-Screen "Turn off computer" 3-Button Dialog (LonghornPowerDlg)
 * ============================================================================================ */
static HWND g_pw_wnd;
static Canvas g_pw_cv;
static int g_pw_hot = -1, g_pw_press = -1, g_pw_alpha;
static BOOL g_pw_preview;

#define PW_BTN_STANDBY  0
#define PW_BTN_TURNOFF  1
#define PW_BTN_RESTART  2
#define PW_BTN_CANCEL   3

static RECT pw_dlg_rect(void)
{
    int w = S(380), h = S(214);
    RECT r;
    r.left = (g_scr_w - w) / 2;
    r.top = (g_scr_h - h) / 2 - S(24);
    if (r.top < S(16)) r.top = S(16);
    r.right = r.left + w;
    r.bottom = r.top + h;
    return r;
}

static RECT pw_part(int p)
{
    RECT d = pw_dlg_rect(), r;
    if (p == PW_BTN_CANCEL) {
        r.left = d.right - S(82); r.top = d.bottom - S(34);
        r.right = d.right - S(16); r.bottom = d.bottom - S(12);
    } else {
        int bw = S(96), gap = S(22);
        int start_x = d.left + (d.right - d.left - (bw * 3 + gap * 2)) / 2;
        r.left = start_x + p * (bw + gap);
        r.top = d.top + S(74);
        r.right = r.left + bw;
        r.bottom = r.top + S(78);
    }
    return r;
}

static void pw_draw_orb(Canvas *c, double cx, double cy, double rad, int kind, BOOL hot, BOOL dn)
{
    static const Stop amber[] = { { 0, 0xFFFFF0B8 }, { 450, 0xFFF2AD2E }, { 1000, 0xFFB86C08 } };
    static const Stop red[]   = { { 0, 0xFFFFC4B4 }, { 450, 0xFFE04832 }, { 1000, 0xFF9C1A10 } };
    static const Stop green[] = { { 0, 0xFFC8F6C8 }, { 450, 0xFF42B852 }, { 1000, 0xFF1A7828 } };
    const Stop *st = kind == 0 ? amber : (kind == 1 ? red : green);

    fill_disc(c, cx, cy + SF(2), rad + SF(2), 0x48000000);
    fill_disc(c, cx, cy, rad + SF(1.5), hot ? 0xFFFFFFFF : 0xCCDFE8F0);
    RadialCtx rg = { cx - rad * 0.25, cy - rad * 0.3, rad * 0.08, rad * 0.25, rad * 0.3, rad, st, 3 };
    fill_disc_fn(c, cx, cy, rad, pixc_radial, &rg);
    if (hot && !dn) fill_disc(c, cx, cy - rad * 0.22, rad * 0.68, 0x44FFFFFF);
    if (dn) fill_disc(c, cx, cy, rad, 0x38000000);

    /* Crisp white vector symbol inside each orb */
    uint32_t fg = 0xFFFFFFFF;
    if (kind == 0) {
        /* Crescent moon (Stand By) */
        fill_disc(c, cx + SF(1), cy, rad * 0.42, fg);
        fill_disc(c, cx + SF(5.5), cy - SF(2.5), rad * 0.36, 0xFFE2961C);
    } else if (kind == 1) {
        /* Power icon (circle + vertical stem) */
        stroke_circle(c, cx, cy + SF(1), rad * 0.38, SF(2.6), fg);
        draw_line(c, cx, cy - rad * 0.48, cx, cy + SF(1), SF(2.8), fg, TRUE);
    } else {
        /* Restart circular arrow */
        stroke_circle(c, cx, cy, rad * 0.38, SF(2.5), fg);
        fill_tri(c, cx + rad * 0.32, cy - rad * 0.36, cx + rad * 0.56, cy - rad * 0.05, cx + rad * 0.14, cy - rad * 0.05, fg);
    }
}

static void pw_paint(void)
{
    if (!g_pw_wnd) return;
    if (!canvas_make(&g_pw_cv, g_scr_w, g_scr_h)) return;
    Canvas *c = &g_pw_cv;
    set_rect(c, 0, 0, c->w, c->h, 0xC8050A10);

    RECT d = pw_dlg_rect();
    int dw = d.right - d.left, dh = d.bottom - d.top;
    /* Outer soft shadow + rounded 4074 blue-pearl shell */
    fill_rrect(c, d.left + S(4), d.top + S(6), dw, dh, SF(10), 0x70000000);
    fill_rrect(c, d.left, d.top, dw, dh, SF(8), 0xFF224258);

    /* Header bar */
    static const Stop hdr[] = { { 0, 0xFF1A3A54 }, { 550, 0xFF2C6688 }, { 1000, 0xFF1C4664 } };
    fill_rrect_vgrad(c, d.left + 1, d.top + 1, dw - 2, S(46), SF(7), hdr, 3);
    fill_rect(c, d.left + 1, d.top + S(46), dw - 2, 1, 0x80B0ECFA);

    /* Body gradient */
    static const Stop body[] = { { 0, 0xFFEAF2F8 }, { 550, 0xFFD2E2EE }, { 1000, 0xFFC0D4E4 } };
    fill_vgrad(c, d.left + 1, d.top + S(47), dw - 2, dh - S(94), body, 3);

    /* Footer bar */
    static const Stop ftr[] = { { 0, 0xFF285878 }, { 1000, 0xFF16344C } };
    fill_vgrad(c, d.left + 1, d.bottom - S(46), dw - 2, S(45), ftr, 2);
    fill_rect(c, d.left + 1, d.bottom - S(47), dw - 2, 1, 0x60FFFFFF);
    stroke_rrect(c, d.left, d.top, dw, dh, SF(8), 0x99A0D8E8);

    TextFx tfx = { 0, 0, 0, 0x80000000, 0, S(1), S(1) };
    RECT tr = { d.left + S(18), d.top + S(8), d.right - S(58), d.top + S(40) };
    text_fx(c, font(18, FW_NORMAL), ui_zh ? L"\u5173\u95ed\u8ba1\u7b97\u673a" : L"Turn off computer",
            tr, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &tfx);
    if (g_img_flag.px) draw_img_at(c, &g_img_flag, d.right - S(42), d.top + S(10), S(26), S(26), 255);

    const wchar_t *labels[3] = {
        ui_zh ? L"\u5f85\u673a" : L"Stand By",
        ui_zh ? L"\u5173\u95ed" : L"Turn Off",
        ui_zh ? L"\u91cd\u65b0\u542f\u52a8" : L"Restart"
    };
    for (int i = 0; i < 3; i++) {
        RECT r = pw_part(i);
        BOOL hot = (g_pw_hot == i), dn = hot && (g_pw_press == i);
        if (hot) fill_rrect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, SF(6), 0x44FFFFFF);
        double cx = (r.left + r.right) / 2.0, cy = r.top + SF(26);
        pw_draw_orb(c, cx, cy, SF(20), i, hot, dn);
        text_at(c, font(12, FW_BOLD), labels[i], r.left - S(4), r.top + S(54), r.right - r.left + S(8), S(20),
                DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF102438);
    }

    if (g_pw_preview) {
        text_at(c, font(11, FW_NORMAL), ui_zh ? L"\u9884\u89c8\u6a21\u5f0f\uff1a\u70b9\u51fb\u4efb\u610f\u6309\u94ae\u6216 Esc \u5173\u95ed"
                                              : L"Preview mode: click any button or Esc to close",
                d.left + S(16), d.bottom - S(34), dw - S(106), S(22), DT_SINGLELINE | DT_VCENTER, 0xFFD4EAF8);
    }

    RECT rc = pw_part(PW_BTN_CANCEL);
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    BOOL chot = (g_pw_hot == PW_BTN_CANCEL), cdn = chot && (g_pw_press == PW_BTN_CANCEL);
    static const Stop cn[] = { { 0, 0xFFFFFFFF }, { 500, 0xFFE6ECF2 }, { 1000, 0xFFCFD8E2 } };
    static const Stop chv[] = { { 0, 0xFFFFFFFF }, { 500, 0xFFDCF0FC }, { 1000, 0xFFB8DCF2 } };
    fill_rrect(c, rc.left, rc.top, cw, ch, SF(3), chot ? 0xFF8CC4E4 : 0xFF6B849A);
    fill_rrect_vgrad(c, rc.left + 1, rc.top + 1, cw - 2, ch - 2, SF(2), cdn ? cn : (chot ? chv : cn), 3);
    text_at(c, font(11, FW_NORMAL), ui_zh ? L"\u53d6\u6d88" : L"Cancel", rc.left, rc.top, cw, ch, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF162436);

    layered_update(g_pw_wnd, c, 0, 0, (BYTE)(g_pw_alpha > 255 ? 255 : g_pw_alpha));
}

static void pw_close(void)
{
    if (g_pw_wnd) { KillTimer(g_pw_wnd, T_ANIM); ShowWindow(g_pw_wnd, SW_HIDE); }
    canvas_free(&g_pw_cv);
}

static void session_shutdown_prompt(BOOL preview_only)
{
    if (!g_pw_wnd) return;
    g_pw_preview = preview_only;
    g_pw_hot = g_pw_press = -1;
    g_pw_alpha = 0;
    pw_paint();
    SetWindowPos(g_pw_wnd, HWND_TOPMOST, 0, 0, g_scr_w, g_scr_h, SWP_SHOWWINDOW);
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
    case WM_LBUTTONUP: {
        ReleaseCapture();
        int hit = pw_hit((short)LOWORD(lp), (short)HIWORD(lp)), was = g_pw_press;
        g_pw_press = -1;
        pw_paint();
        if (hit != was || hit < 0) return 0;
        BOOL prev = g_pw_preview;
        pw_close();
        if (prev || hit == PW_BTN_CANCEL) return 0;
        if (hit == PW_BTN_STANDBY) session_power(PW_STANDBY);
        else if (hit == PW_BTN_TURNOFF) session_power(PW_SHUTDOWN);
        else if (hit == PW_BTN_RESTART) session_power(PW_RESTART);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) pw_close();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && IsWindowVisible(h)) pw_close();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
