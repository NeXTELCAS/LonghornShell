/* --------------------------------------------------------------------------------------------
 * Longhorn Build 4074 Jade "Date and Time Properties" dialog (v0.1.8)
 * Pure user-mode, authentic Build 4074 Jade tabbed dialog:
 *   Tab 0: Date & Time  (interactive monthly calendar + live Jade analog clock face)
 *   Tab 1: Time Zone    (real system time zone, UTC offset, DST status + meridian band)
 *   Tab 2: Internet Time (reads real W32Time NTP server + Windows Time settings link)
 * -------------------------------------------------------------------------------------------- */

static HWND g_dt_wnd;
static Frame g_dt_f;
static Canvas g_dt_cv;
static int g_dt_tab;        /* 0=Date&Time, 1=Time Zone, 2=Internet Time */
static int g_dt_year, g_dt_month, g_dt_day;
static int g_dt_hot = -1, g_dt_down = -1;
static wchar_t g_dt_ntp[128];

enum {
    DT_HIT_TAB0 = 0, DT_HIT_TAB1, DT_HIT_TAB2,
    DT_HIT_PREV_Y, DT_HIT_PREV_M, DT_HIT_NEXT_M, DT_HIT_NEXT_Y,
    DT_HIT_TODAY,
    DT_HIT_WIN_CPL,
    DT_HIT_OK, DT_HIT_CANCEL,
    DT_HIT_DAY0 = 100
};

static int dt_days_in_month(int y, int m)
{
    static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m < 1 || m > 12) return 30;
    int n = d[m - 1];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) n = 29;
    return n;
}

static int dt_weekday(int y, int m, int d)
{
    /* Sakamoto's algorithm: 0=Sun .. 6=Sat */
    static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static void dt_read_ntp(void)
{
    str_copy(g_dt_ntp, L"time.windows.com", 128);
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Services\\W32Time\\Parameters", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        wchar_t buf[128] = {0};
        DWORD cb = sizeof(buf), type = 0;
        if (RegQueryValueExW(k, L"NtpServer", NULL, &type, (BYTE *)buf, &cb) == ERROR_SUCCESS && buf[0]) {
            wchar_t *comma = wcschr(buf, L',');
            if (comma) *comma = 0;
            str_copy(g_dt_ntp, buf, 128);
        }
        RegCloseKey(k);
    }
}

static RECT dt_tab_rect(int idx)
{
    int top = S(27) + S(12), x = S(14);
    int ws[3] = { S(98), S(92), S(106) };
    for (int i = 0; i < idx; i++) x += ws[i] + S(2);
    RECT r = { x, top, x + ws[idx], top + S(22) };
    return r;
}

static RECT dt_btn_rect(int id)
{
    int W = S(420), H = S(27) + S(356);
    RECT r = { 0, 0, 0, 0 };
    if (id == DT_HIT_OK)     { r.left = W - S(168); r.top = H - S(34); r.right = r.left + S(74); r.bottom = r.top + S(23); }
    if (id == DT_HIT_CANCEL) { r.left = W - S(88);  r.top = H - S(34); r.right = r.left + S(74); r.bottom = r.top + S(23); }
    if (id == DT_HIT_WIN_CPL) {
        r.left = S(24); r.top = H - S(34); r.right = r.left + S(188); r.bottom = r.top + S(23);
    }
    if (g_dt_tab == 0) {
        int gx = S(26), gy = S(27) + S(64);
        if (id == DT_HIT_PREV_Y) { r.left = gx + S(6);   r.top = gy + S(6); r.right = r.left + S(22); r.bottom = r.top + S(20); }
        if (id == DT_HIT_PREV_M) { r.left = gx + S(30);  r.top = gy + S(6); r.right = r.left + S(20); r.bottom = r.top + S(20); }
        if (id == DT_HIT_NEXT_M) { r.left = gx + S(132); r.top = gy + S(6); r.right = r.left + S(20); r.bottom = r.top + S(20); }
        if (id == DT_HIT_NEXT_Y) { r.left = gx + S(154); r.top = gy + S(6); r.right = r.left + S(22); r.bottom = r.top + S(20); }
        if (id == DT_HIT_TODAY)  { r.left = gx + S(48);  r.top = gy + S(184); r.right = r.left + S(86); r.bottom = r.top + S(21); }
    }
    return r;
}

static int dt_hit(int x, int y)
{
    for (int i = 0; i < 3; i++) {
        RECT r = dt_tab_rect(i);
        if (pt_in(&r, x, y)) return DT_HIT_TAB0 + i;
    }
    int ids[] = { DT_HIT_OK, DT_HIT_CANCEL, DT_HIT_WIN_CPL, DT_HIT_PREV_Y, DT_HIT_PREV_M, DT_HIT_NEXT_M, DT_HIT_NEXT_Y, DT_HIT_TODAY };
    for (int i = 0; i < (int)ARRAYSIZE(ids); i++) {
        RECT r = dt_btn_rect(ids[i]);
        if (r.right > r.left && pt_in(&r, x, y)) return ids[i];
    }
    if (g_dt_tab == 0) {
        int gx = S(32), gy = S(27) + S(114), cw = S(24), ch = S(18);
        int first = dt_weekday(g_dt_year, g_dt_month, 1);
        int days = dt_days_in_month(g_dt_year, g_dt_month);
        for (int d = 1; d <= days; d++) {
            int cell = first + d - 1;
            int col = cell % 7, row = cell / 7;
            RECT r = { gx + col * cw, gy + row * ch, gx + (col + 1) * cw, gy + (row + 1) * ch };
            if (pt_in(&r, x, y)) return DT_HIT_DAY0 + d;
        }
    }
    return -1;
}

static void dt_draw_small_btn(Canvas *c, RECT r, const wchar_t *lbl, BOOL hot, BOOL dn)
{
    static const Stop norm[] = { { 0, 0xFFFEFEFE }, { 1000, 0xFFE3E7EC } };
    static const Stop hv[]   = { { 0, 0xFFFFFFFF }, { 1000, 0xFFD9E9F8 } };
    static const Stop pr[]   = { { 0, 0xFFD0DFEE }, { 1000, 0xFFE8F1FA } };
    fill_rrect_vgrad(c, r.left, r.top, r.right - r.left, r.bottom - r.top, SF(3), dn ? pr : (hot ? hv : norm), 2);
    stroke_rrect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, SF(3), hot ? 0xFF3C7FB1 : 0xFF8E9AA6);
    text_at(c, font(11, FW_NORMAL), lbl, r.left, r.top, r.right - r.left, r.bottom - r.top,
            DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF1A222A);
}

static void dt_draw_clock(Canvas *c, int cx, int cy, int rad, const SYSTEMTIME *st)
{
    /* Classic Build 4074 Jade glass clock dial */
    fill_disc(c, cx + S(1), cy + S(2), rad + SF(1.5), 0x36000000);
    fill_disc(c, cx, cy, rad + SF(1.5), 0xFF7B93A8);
    fill_disc(c, cx, cy, rad, 0xFFF4F8FC);
    fill_disc(c, cx, cy - rad * 0.22, rad * 0.78, 0x30FFFFFF);
    stroke_circle(c, cx, cy, rad, SF(1.3), 0xFF5A7790);

    for (int i = 0; i < 12; i++) {
        double a = (i * 30.0 - 90.0) * M_PI / 180.0;
        double r0 = rad * ((i % 3 == 0) ? 0.76 : 0.84);
        double r1 = rad * 0.92;
        draw_line(c, cx + cos(a) * r0, cy + sin(a) * r0, cx + cos(a) * r1, cy + sin(a) * r1,
                  (i % 3 == 0) ? SF(2.0) : SF(1.1), (i % 3 == 0) ? 0xFF285578 : 0xFF6B859B, TRUE);
    }

    double sec = st->wSecond + st->wMilliseconds / 1000.0;
    double mn  = st->wMinute + sec / 60.0;
    double hr  = (st->wHour % 12) + mn / 60.0;

    double ah = (hr * 30.0 - 90.0) * M_PI / 180.0;
    double am = (mn * 6.0 - 90.0) * M_PI / 180.0;
    double as = (sec * 6.0 - 90.0) * M_PI / 180.0;

    draw_line(c, cx, cy, cx + cos(ah) * rad * 0.52, cy + sin(ah) * rad * 0.52, SF(2.8), 0xFF1B3A54, TRUE);
    draw_line(c, cx, cy, cx + cos(am) * rad * 0.74, cy + sin(am) * rad * 0.74, SF(1.9), 0xFF285578, TRUE);
    draw_line(c, cx - cos(as) * rad * 0.14, cy - sin(as) * rad * 0.14,
              cx + cos(as) * rad * 0.80, cy + sin(as) * rad * 0.80, SF(1.0), 0xFFC83828, TRUE);
    fill_disc(c, cx, cy, SF(3.0), 0xFF285578);
    fill_disc(c, cx, cy, SF(1.4), 0xFFE8F2FA);
}

static void dt_paint(HDC dc)
{
    Frame *f = &g_dt_f;
    int W = f->w, H = f->hgt;
    if (W < 10 || H < 10 || !canvas_make(&g_dt_cv, W, H)) return;
    Canvas *c = &g_dt_cv;
    canvas_clear(c);
    frame_paint(f, c);
    frame_title(f, c, tr(L"Date and Time Properties"), NULL);

    int top = S(27);
    fill_rect(c, S(4), top, W - S(8), H - top - S(4), 0xFFF0F2F5);

    /* Tab sheet body */
    int body_y = top + S(33), body_h = H - body_y - S(44);
    fill_rect(c, S(12), body_y, W - S(24), body_h, 0xFFFCFCFD);
    stroke_rrect(c, S(12), body_y, W - S(24), body_h, 0, 0xFFA4B2C0);

    const wchar_t *tabs[3] = { tr(L"Date & Time"), tr(L"Time Zone"), tr(L"Internet Time") };
    for (int i = 0; i < 3; i++) {
        RECT trc = dt_tab_rect(i);
        BOOL sel = (i == g_dt_tab);
        BOOL hot = (g_dt_hot == DT_HIT_TAB0 + i);
        int ty = sel ? trc.top - S(2) : trc.top;
        int th = sel ? (trc.bottom - ty + S(2)) : (trc.bottom - ty);
        static const Stop tb_sel[] = { { 0, 0xFFFFFFFF }, { 1000, 0xFFFCFCFD } };
        static const Stop tb_off[] = { { 0, 0xFFF3F6FA }, { 1000, 0xFFDCE4EC } };
        static const Stop tb_hot[] = { { 0, 0xFFFFFFFF }, { 1000, 0xFFE5EFF8 } };
        fill_rrect_vgrad(c, trc.left, ty, trc.right - trc.left, th, SF(3), sel ? tb_sel : (hot ? tb_hot : tb_off), 2);
        stroke_rrect(c, trc.left, ty, trc.right - trc.left, th, SF(3), sel ? 0xFF6B8EAA : 0xFFA4B2C0);
        if (sel) fill_rect(c, trc.left + 1, body_y, trc.right - trc.left - 2, S(2), 0xFFFCFCFD);
        text_at(c, font(11, sel ? FW_SEMIBOLD : FW_NORMAL), tabs[i], trc.left, ty, trc.right - trc.left, th,
                DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF1A2530);
    }

    SYSTEMTIME st;
    GetLocalTime(&st);
    HFONT f11 = font(11, FW_NORMAL), f11b = font(11, FW_BOLD), f12 = font(12, FW_NORMAL);

    if (g_dt_tab == 0) {
        /* Left Group: Date */
        int gx = S(24), gy = top + S(52), gw = S(186), gh = S(226);
        stroke_rrect(c, gx, gy, gw, gh, SF(4), 0xFFC5CFD9);
        fill_rect(c, gx + S(8), gy - S(6), S(42), S(12), 0xFFFCFCFD);
        text_at(c, f11b, tr(L"Date"), gx + S(10), gy - S(8), S(50), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);

        dt_draw_small_btn(c, dt_btn_rect(DT_HIT_PREV_Y), L"<<", g_dt_hot == DT_HIT_PREV_Y, g_dt_down == DT_HIT_PREV_Y);
        dt_draw_small_btn(c, dt_btn_rect(DT_HIT_PREV_M), L"<",  g_dt_hot == DT_HIT_PREV_M, g_dt_down == DT_HIT_PREV_M);
        dt_draw_small_btn(c, dt_btn_rect(DT_HIT_NEXT_M), L">",  g_dt_hot == DT_HIT_NEXT_M, g_dt_down == DT_HIT_NEXT_M);
        dt_draw_small_btn(c, dt_btn_rect(DT_HIT_NEXT_Y), L">>", g_dt_hot == DT_HIT_NEXT_Y, g_dt_down == DT_HIT_NEXT_Y);

        wchar_t ym[32];
        _snwprintf(ym, 32, L"%04d-%02d", g_dt_year, g_dt_month);
        text_at(c, f11b, ym, gx + S(52), gy + S(18), S(82), S(20), DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF1A2530);

        const wchar_t *wd_en[7] = { L"Su", L"Mo", L"Tu", L"We", L"Th", L"Fr", L"Sa" };
        const wchar_t *wd_zh[7] = { L"\u65e5", L"\u4e00", L"\u4e8c", L"\u4e09", L"\u56db", L"\u4e94", L"\u516d" };
        int cx0 = S(32), cy0 = top + S(94), cw = S(24), ch = S(18);
        fill_rect(c, cx0, cy0, cw * 7, S(18), 0xFFEAF1F7);
        for (int i = 0; i < 7; i++) {
            text_at(c, f11, ui_zh ? wd_zh[i] : wd_en[i], cx0 + i * cw, cy0, cw, S(18),
                    DT_SINGLELINE | DT_CENTER | DT_VCENTER, (i == 0 || i == 6) ? 0xFF9A3828 : 0xFF2A4A68);
        }

        int first = dt_weekday(g_dt_year, g_dt_month, 1);
        int days = dt_days_in_month(g_dt_year, g_dt_month);
        for (int d = 1; d <= days; d++) {
            int cell = first + d - 1;
            int col = cell % 7, row = cell / 7;
            int dx = cx0 + col * cw, dy = top + S(114) + row * ch;
            BOOL is_today = (g_dt_year == st.wYear && g_dt_month == st.wMonth && d == st.wDay);
            BOOL is_sel = (d == g_dt_day);
            BOOL is_hot = (g_dt_hot == DT_HIT_DAY0 + d);
            if (is_sel) fill_rrect(c, dx + 1, dy + 1, cw - 2, ch - 2, SF(2), 0xFF3E7CB1);
            else if (is_hot) fill_rrect(c, dx + 1, dy + 1, cw - 2, ch - 2, SF(2), 0xFFD9EAF8);
            if (is_today) stroke_rrect(c, dx + 1, dy + 1, cw - 2, ch - 2, SF(2), 0xFFC84028);
            wchar_t ds[8];
            _snwprintf(ds, 8, L"%d", d);
            text_at(c, is_today || is_sel ? f11b : f11, ds, dx, dy, cw, ch, DT_SINGLELINE | DT_CENTER | DT_VCENTER,
                    is_sel ? 0xFFFFFFFF : 0xFF1A222A);
        }
        dt_draw_small_btn(c, dt_btn_rect(DT_HIT_TODAY), tr(L"Today"), g_dt_hot == DT_HIT_TODAY, g_dt_down == DT_HIT_TODAY);

        /* Right Group: Time */
        int tx = S(222), ty = top + S(52), tw = S(174), th = S(226);
        stroke_rrect(c, tx, ty, tw, th, SF(4), 0xFFC5CFD9);
        fill_rect(c, tx + S(8), ty - S(6), S(42), S(12), 0xFFFCFCFD);
        text_at(c, f11b, tr(L"Time"), tx + S(10), ty - S(8), S(50), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);

        dt_draw_clock(c, tx + tw / 2, ty + S(96), S(68), &st);

        wchar_t tstr[48];
        if (!GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, NULL, tstr, 48))
            _snwprintf(tstr, 48, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
        fill_rrect(c, tx + S(20), ty + S(182), tw - S(40), S(24), SF(3), 0xFFFFFFFF);
        stroke_rrect(c, tx + S(20), ty + S(182), tw - S(40), S(24), SF(3), 0xFF8FA4B8);
        text_at(c, font(13, FW_SEMIBOLD), tstr, tx + S(20), ty + S(182), tw - S(40), S(24),
                DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF16324A);

        /* Current timezone summary line */
        TIME_ZONE_INFORMATION tzi;
        DWORD tz_res = GetTimeZoneInformation(&tzi);
        const wchar_t *tzn = (tz_res == TIME_ZONE_ID_DAYLIGHT && tzi.DaylightName[0]) ? tzi.DaylightName : tzi.StandardName;
        wchar_t tzline[160];
        _snwprintf(tzline, 160, L"%s %s", tr(L"Current time zone:"), tzn);
        text_at(c, f11, tzline, S(24), top + S(284), W - S(48), S(18), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF3A4B5C);
    } else if (g_dt_tab == 1) {
        TIME_ZONE_INFORMATION tzi;
        DWORD tz_res = GetTimeZoneInformation(&tzi);
        int bias_min = -(tzi.Bias + (tz_res == TIME_ZONE_ID_DAYLIGHT ? tzi.DaylightBias : tzi.StandardBias));
        int bh = abs(bias_min) / 60, bm = abs(bias_min) % 60;
        wchar_t utc[64];
        _snwprintf(utc, 64, L"UTC%c%02d:%02d  (%s)", bias_min >= 0 ? L'+' : L'-', bh, bm,
                   (tz_res == TIME_ZONE_ID_DAYLIGHT && tzi.DaylightName[0]) ? tzi.DaylightName : tzi.StandardName);
        text_at(c, f11b, tr(L"Current time zone:"), S(26), top + S(52), W - S(52), S(18), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        fill_rrect(c, S(26), top + S(74), W - S(52), S(26), SF(3), 0xFFFFFFFF);
        stroke_rrect(c, S(26), top + S(74), W - S(52), S(26), SF(3), 0xFF8FA4B8);
        text_at(c, f12, utc, S(34), top + S(74), W - S(68), S(26), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF1A222A);

        /* Stylized Build 4074 meridian timezone band */
        int mx = S(26), my = top + S(112), mw = W - S(52), mh = S(130);
        static const Stop ocean[] = { { 0, 0xFF3E78A8 }, { 1000, 0xFF234D73 } };
        fill_rrect_vgrad(c, mx, my, mw, mh, SF(4), ocean, 2);
        for (int i = 1; i < 24; i++) {
            int lx = mx + mw * i / 24;
            fill_rect(c, lx, my + 2, 1, mh - 4, 0x28FFFFFF);
        }
        fill_rect(c, mx + 2, my + mh / 2, mw - 4, 1, 0x40FFFFFF);
        /* Highlight current UTC band */
        int band = (int)((bias_min / 60.0 + 12.0) * mw / 24.0);
        if (band < 0) band = 0;
        if (band > mw - S(16)) band = mw - S(16);
        fill_rect(c, mx + band, my + 2, S(16), mh - 4, 0x5588E888);
        stroke_rrect(c, mx + band, my + 2, S(16), mh - 4, 0, 0xCC98FF98);
        stroke_rrect(c, mx, my, mw, mh, SF(4), 0xFF5A7790);

        wchar_t dst[128];
        _snwprintf(dst, 128, L"%s %s", tr(L"Daylight Saving Time:"),
                   tz_res == TIME_ZONE_ID_DAYLIGHT ? tr(L"Active") : tr(L"Inactive"));
        text_at(c, f11, dst, S(26), top + S(254), W - S(52), S(20), DT_SINGLELINE | DT_VCENTER, 0xFF2A3B4C);
    } else {
        text_at(c, f11b, tr(L"Synchronize with an Internet time server"), S(26), top + S(54), W - S(52), S(20), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        text_at(c, f11, tr(L"Server:"), S(26), top + S(86), S(70), S(24), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);
        fill_rrect(c, S(96), top + S(86), W - S(124), S(24), SF(3), 0xFFFFFFFF);
        stroke_rrect(c, S(96), top + S(86), W - S(124), S(24), SF(3), 0xFF8FA4B8);
        text_at(c, f12, g_dt_ntp, S(104), top + S(86), W - S(140), S(24), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF1A222A);
        text_at(c, f11, tr(L"Windows Time synchronizes your clock automatically when connected to the Internet. Use Windows Date and Time settings to change the system clock or server."),
                S(26), top + S(126), W - S(52), S(70), DT_WORDBREAK, 0xFF455565);
    }

    /* Bottom action buttons */
    dt_draw_small_btn(c, dt_btn_rect(DT_HIT_WIN_CPL), tr(L"Change date and time..."), g_dt_hot == DT_HIT_WIN_CPL, g_dt_down == DT_HIT_WIN_CPL);
    dt_draw_small_btn(c, dt_btn_rect(DT_HIT_OK), tr(L"OK"), g_dt_hot == DT_HIT_OK, g_dt_down == DT_HIT_OK);
    dt_draw_small_btn(c, dt_btn_rect(DT_HIT_CANCEL), tr(L"Cancel"), g_dt_hot == DT_HIT_CANCEL, g_dt_down == DT_HIT_CANCEL);

    frame_present(f, dc, c);
}

static void dt_exec(int id)
{
    if (id >= DT_HIT_TAB0 && id <= DT_HIT_TAB2) { g_dt_tab = id - DT_HIT_TAB0; return; }
    if (id == DT_HIT_OK || id == DT_HIT_CANCEL) { DestroyWindow(g_dt_wnd); return; }
    if (id == DT_HIT_WIN_CPL) { launch(L"timedate.cpl", NULL); return; }
    if (id == DT_HIT_PREV_Y) { if (g_dt_year > 1980) g_dt_year--; }
    else if (id == DT_HIT_NEXT_Y) { if (g_dt_year < 2099) g_dt_year++; }
    else if (id == DT_HIT_PREV_M) { g_dt_month--; if (g_dt_month < 1) { g_dt_month = 12; if (g_dt_year > 1980) g_dt_year--; } }
    else if (id == DT_HIT_NEXT_M) { g_dt_month++; if (g_dt_month > 12) { g_dt_month = 1; if (g_dt_year < 2099) g_dt_year++; } }
    else if (id == DT_HIT_TODAY) { SYSTEMTIME st; GetLocalTime(&st); g_dt_year = st.wYear; g_dt_month = st.wMonth; g_dt_day = st.wDay; }
    else if (id >= DT_HIT_DAY0 + 1 && id <= DT_HIT_DAY0 + 31) { g_dt_day = id - DT_HIT_DAY0; }
    int md = dt_days_in_month(g_dt_year, g_dt_month);
    if (g_dt_day > md) g_dt_day = md;
}

static LRESULT CALLBACK dt_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_NCPAINT: return 0;
    case WM_NCCALCSIZE: return frame_nccalcsize(h, wp, lp);
    case WM_NCHITTEST: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &p);
        BOOL on = (dt_hit(p.x, p.y) >= 0) || frame_cap_hit(&g_dt_f, p.x, p.y);
        return frame_hit(&g_dt_f, p.x, p.y, on);
    }
    case WM_NCACTIVATE:
        g_dt_f.active = wp != 0;
        InvalidateRect(h, NULL, FALSE);
        return DefWindowProcW(h, msg, wp, -1);
    case WM_SIZE:
        frame_resized(&g_dt_f);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_TIMER:
        if (wp == 1 && g_dt_tab == 0) InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        dt_paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_dt_f, msg, x, y)) return 0;
        int hit = dt_hit(x, y);
        if (hit != g_dt_hot) { g_dt_hot = hit; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        frame_mouse(&g_dt_f, msg, 0, 0);
        if (g_dt_hot >= 0) { g_dt_hot = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_dt_f, msg, x, y)) return 0;
        int hit = dt_hit(x, y);
        if (hit >= 0) { g_dt_down = hit; SetCapture(h); InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_dt_f, msg, x, y)) return 0;
        if (g_dt_down >= 0) {
            int was = g_dt_down;
            g_dt_down = -1;
            if (GetCapture() == h) ReleaseCapture();
            if (dt_hit(x, y) == was) dt_exec(was);
            if (IsWindow(h)) InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        frame_mouse(&g_dt_f, WM_CAPTURECHANGED, 0, 0);
        if (g_dt_down >= 0) { g_dt_down = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE || wp == VK_RETURN) { DestroyWindow(h); return 0; }
        if (wp == VK_TAB) { g_dt_tab = (g_dt_tab + 1) % 3; InvalidateRect(h, NULL, FALSE); return 0; }
        return 0;
    case WM_NCRBUTTONUP:
        if (wp == HTCAPTION) { frame_sysmenu(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
        break;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        KillTimer(h, 1);
        canvas_free(&g_dt_cv);
        g_dt_wnd = NULL;
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void datetime_open(void)
{
    if (g_dt_wnd && IsWindow(g_dt_wnd)) {
        ShowWindow(g_dt_wnd, SW_RESTORE);
        force_foreground(g_dt_wnd);
        return;
    }
    static BOOL reg;
    if (!reg) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = dt_proc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = L"LonghornDateTime4074";
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
        wc.hIconSm = wc.hIcon;
        RegisterClassExW(&wc);
        reg = TRUE;
    }
    SYSTEMTIME st;
    GetLocalTime(&st);
    g_dt_year = st.wYear;
    g_dt_month = st.wMonth;
    g_dt_day = st.wDay;
    g_dt_tab = 0;
    g_dt_hot = g_dt_down = -1;
    dt_read_ntp();

    memset(&g_dt_f, 0, sizeof(g_dt_f));
    g_dt_f.top = 27;
    g_dt_f.dialog = TRUE;
    g_dt_f.no_min = g_dt_f.no_max = TRUE;

    int w = S(420), hgt = S(27) + S(356);
    RECT wa = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    POINT cur;
    MONITORINFO mi = { sizeof(mi) };
    if (GetCursorPos(&cur) && GetMonitorInfoW(MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - hgt) / 3;
    if (y < wa.top + S(12)) y = wa.top + S(12);

    g_dt_wnd = CreateWindowExW(WS_EX_APPWINDOW, L"LonghornDateTime4074", tr(L"Date and Time Properties"),
                               JADE_DIALOG_STYLE, x, y, w, hgt, NULL, NULL, g_inst, NULL);
    if (!g_dt_wnd) return;
    g_dt_f.h = g_dt_wnd;
    frame_attach(&g_dt_f);
    frame_resized(&g_dt_f);
    frame_show(g_dt_wnd, SW_SHOW);
    force_foreground(g_dt_wnd);
    SetTimer(g_dt_wnd, 1, 250, NULL);
}
