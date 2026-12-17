/*
 * sidebar.c - the 4074 Sidebar: a dark glass column at the right edge with stacked tiles (RSS feeds, contacts, the
 * clock, a slide show, search, notifications and the notification area), the clock and calendar flyout, the tile
 * pop-ups of the taskbar strip (Sidebar closed) and the volume pop-up.
 * Metrics from shell.css (#sidebar, .sb-*), the clock from sidebar.js drawClock().
 * Part of LonghornShell.exe; included by main.c.
 */

enum { TILE_FEEDS, TILE_CONTACTS, TILE_CLOCK, TILE_SLIDES, TILE_SEARCH, TILE_MSG, TILE_TRAY, TILE_PERF, TILE_MEDIA, TILE_NOTES, TILE_WEATHER, TILE_COUNT };
static const wchar_t *const TILE_ID[] = { L"feeds", L"contacts", L"clock", L"slideshow", L"search", L"messages", L"tray", L"perf", L"media", L"notes", L"weather" };
static const wchar_t *const TILE_NAME[] = { L"RSS Feeds", L"Contacts", L"Clock", L"Slide Show", L"Search", L"Notifications", L"Notification Area", L"Performance", L"Media Player", L"Notes", L"Weather" };
static const int TILE_H[] = { 100, 37, 102, 113, 45, 36, 70, 72, 54, 68, 70 };

static int g_order[TILE_COUNT], g_norder;

/* hit codes inside a tile view */
#define SBH_MENU    1
#define SBH_FEED    10   /* + 0, 1 */
#define SBH_PIN     20
#define SBH_CLOCK   30
#define SBH_SLIDE      40
#define SBH_SLIDE_PREV 41
#define SBH_SLIDE_PLAY 42
#define SBH_SLIDE_NEXT 43
#define SBH_SEARCH     50
#define WM_APP_WX_DONE  (WM_APP + 51)
#define WM_APP_RSS_DONE (WM_APP + 52)
#define T_AUTO_REF      49
#define SBH_BUBBLE  60   /* + 0 (notifications), 1 (mail) */
#define SBH_TRAY    70   /* + 0 browser, 1 show desktop */
#define SBH_ICON    80   /* + TR_* (up to ~24 tray slots) */
#define SBH_MEDIA   140  /* + 0 prev, 1 play/pause, 2 next */
#define SBH_NOTES   150
#define SBH_PERF    152
#define SBH_WEATHER 154
#define SBH_TILE    200  /* + tile: anywhere else on a tile */

typedef struct { RECT r; int code; } HitBox;

typedef struct {
    HWND h;
    Canvas cv, base;
    int list[TILE_COUNT], n;
    BOOL topbar;
    int hot, hot_tile;
    int ytile[TILE_COUNT];
    int x, y, w, hgt;
    HitBox hb[64];
    int nhb;
} View;

static View g_sbv, g_popv;
static int g_pop_tile = -1;

/* ---------------------------------------------------------------------------------------------------- tile state */
static const wchar_t *const HEADLINES[][2] = {
    { L"Visual Basic .NET Resource Kit CD", L"Free tools, components and samples for Visual Basic .NET developers." },
    { L"Using C# Browser Controls", L"How to host the WebBrowser control in a Windows Forms application." },
    { L"Longhorn SDK: Introducing \"Avalon\"", L"The presentation subsystem of Longhorn unifies documents, media and user interface." },
    { L"WinFS Data Model Overview", L"Items, relationships and extensions: how the new storage subsystem organizes your data." },
    { L"Indigo: Service-Oriented Programming", L"A preview of the communications subsystem that will ship with \"Longhorn\"." },
    { L"WinHEC 2004: Hardware for \"Longhorn\"", L"What hardware makers need to know about the Desktop Window Manager." },
    { L"Building Sidebar Tiles", L"Tiles are small applications that live in the Sidebar." },
    { L"MSDN Magazine: The Longhorn Shell", L"A tour of the new Explorer, its views, its filters and the Start menu." },
};
#define NHEAD 8
static int g_feed_at, g_feed_fade = 256; /* 0..256 opacity of the headlines */
static BOOL g_feed_out;
static wchar_t g_rss_title[16][160], g_rss_link[16][320];
static volatile LONG g_rss_count, g_rss_busy, g_sb_closing;
static CRITICAL_SECTION g_rss_cs;
static BOOL g_rss_cs_init;
static int g_wx_temp_c = 22, g_wx_code = 0;
static BOOL g_wx_metric = TRUE;
static wchar_t g_wx_city[64] = L"Redmond", g_wx_desc[64] = L"Partly Sunny";
static volatile LONG g_wx_busy;
static int g_cpu_pct, g_ram_pct;
static ULONGLONG g_cpu_idle0, g_cpu_kern0, g_cpu_user0;
static wchar_t g_media_title[128] = L"Media Player";
static DWORD g_media_tick;
static wchar_t g_note_text[512];
static HWND g_note_wnd, g_note_edit;
static HBRUSH g_note_br;
static Img g_slides[24];
static int g_nslides, g_slide_at, g_slide_next = -1, g_slide_mix; /* mix 0..256 */
static BOOL g_slide_paused;
static DWORD g_slide_t0;
static int g_clock_style;
static Img g_bubble1, g_bubble2, g_tray_img[6], g_img_contact;
static wchar_t g_search_text[256];

static ULONGLONG ft_u64(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }

static void perf_sample(void)
{
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu)) {
        ULONGLONG id = ft_u64(fi), kn = ft_u64(fk), us = ft_u64(fu);
        if (g_cpu_kern0 || g_cpu_user0) {
            ULONGLONG di = id - g_cpu_idle0, dk = kn - g_cpu_kern0, du = us - g_cpu_user0;
            ULONGLONG tot = dk + du;
            if (tot > 0) {
                int p = (int)((tot - di) * 100 / tot);
                if (p < 0) p = 0;
                if (p > 100) p = 100;
                g_cpu_pct = p;
            }
        }
        g_cpu_idle0 = id; g_cpu_kern0 = kn; g_cpu_user0 = us;
    }
    MEMORYSTATUSEX ms = { sizeof(ms) };
    if (GlobalMemoryStatusEx(&ms)) g_ram_pct = (int)ms.dwMemoryLoad;
}

static BOOL CALLBACK media_enum_cb(HWND h, LPARAM lp)
{
    wchar_t *out = (wchar_t *)lp;
    if (!IsWindowVisible(h)) return TRUE;
    wchar_t cls[64] = L"", ttl[256] = L"";
    GetClassNameW(h, cls, 64);
    GetWindowTextW(h, ttl, 256);
    if (!ttl[0]) return TRUE;
    if (!_wcsicmp(cls, L"WMPlayerApp") || StrStrIW(ttl, L"Spotify") || StrStrIW(ttl, L"VLC media player") ||
        StrStrIW(ttl, L"Media Player") || StrStrIW(ttl, L"foobar2000") || StrStrIW(ttl, L"MusicBee")) {
        str_copy(out, ttl, 128);
        return FALSE;
    }
    return TRUE;
}

static void media_scan(void)
{
    DWORD now = GetTickCount();
    if (now - g_media_tick < 2000 && g_media_tick) return;
    g_media_tick = now;
    wchar_t found[128] = L"";
    EnumWindows(media_enum_cb, (LPARAM)found);
    str_copy(g_media_title, found[0] ? found : L"Media Player", 128);
}

static void rss_decode_xml(const char *src, size_t len, wchar_t *out, int cap)
{
    if (len >= 9 && !memcmp(src, "<![CDATA[", 9)) {
        src += 9; len -= 9;
        if (len >= 3 && !memcmp(src + len - 3, "]]>", 3)) len -= 3;
    }
    char tmp[512];
    size_t j = 0;
    for (size_t i = 0; i < len && j + 1 < sizeof(tmp); i++) {
        if (src[i] == '&') {
            if (i + 4 < len && !memcmp(src + i, "&amp;", 5)) { tmp[j++] = '&'; i += 4; continue; }
            if (i + 3 < len && !memcmp(src + i, "&lt;", 4)) { tmp[j++] = '<'; i += 3; continue; }
            if (i + 3 < len && !memcmp(src + i, "&gt;", 4)) { tmp[j++] = '>'; i += 3; continue; }
            if (i + 5 < len && !memcmp(src + i, "&quot;", 6)) { tmp[j++] = '"'; i += 5; continue; }
            if (i + 4 < len && !memcmp(src + i, "&#39;", 5)) { tmp[j++] = '\''; i += 4; continue; }
        }
        char ch = src[i];
        if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
        tmp[j++] = ch;
    }
    tmp[j] = 0;
    while (j > 0 && tmp[j - 1] == ' ') tmp[--j] = 0;
    const char *p = tmp;
    while (*p == ' ') p++;
    MultiByteToWideChar(CP_UTF8, 0, p, -1, out, cap);
    out[cap - 1] = 0;
}

static DWORD WINAPI rss_fetch_thread(LPVOID arg)
{
    wchar_t *url = (wchar_t *)arg;
    if (!url) { InterlockedExchange(&g_rss_busy, 0); return 0; }
    URL_COMPONENTSW uc;
    memset(&uc, 0, sizeof(uc));
    wchar_t host[256] = L"", path[512] = L"";
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 512;
    if (!WinHttpCrackUrl(url, 0, 0, &uc) || !host[0]) { free(url); InterlockedExchange(&g_rss_busy, 0); return 0; }
    HINTERNET hS = WinHttpOpen(L"LonghornShell/" LH_SHELL_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (hS) {
        WinHttpSetTimeouts(hS, 4000, 4000, 4000, 4000);
        HINTERNET hC = WinHttpConnect(hS, host, uc.nPort, 0);
        if (hC) {
            DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
            HINTERNET hR = WinHttpOpenRequest(hC, L"GET", path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
            if (hR) {
                if (WinHttpSendRequest(hR, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hR, NULL)) {
                    size_t cap = 65536, used = 0;
                    char *buf = (char *)malloc(cap + 1);
                    if (buf) {
                        DWORD got = 0;
                        while (used < cap && WinHttpReadData(hR, buf + used, (DWORD)(cap - used), &got) && got > 0) used += got;
                        buf[used] = 0;
                        wchar_t local_t[16][160], local_l[16][320];
                        int cnt = 0;
                        const char *p = buf;
                        while (cnt < 16) {
                            const char *it = strstr(p, "<item");
                            const char *en = strstr(p, "<entry");
                            const char *node = (it && (!en || it < en)) ? it : en;
                            if (!node) break;
                            const char *t1 = strstr(node, "<title");
                            if (!t1) break;
                            const char *t1e = strchr(t1, '>');
                            const char *t2 = t1e ? strstr(t1e + 1, "</title>") : NULL;
                            if (!t1e || !t2) break;
                            wchar_t wt[160] = L"", wl[320] = L"";
                            rss_decode_xml(t1e + 1, (size_t)(t2 - (t1e + 1)), wt, 160);
                            const char *l1 = strstr(node, "<link");
                            if (l1 && l1 < node + 1200) {
                                const char *href = strstr(l1, "href=\"");
                                const char *l1e = strchr(l1, '>');
                                if (href && l1e && href < l1e) {
                                    const char *hq = strchr(href + 6, '"');
                                    if (hq) rss_decode_xml(href + 6, (size_t)(hq - (href + 6)), wl, 320);
                                } else if (l1e) {
                                    const char *l2 = strstr(l1e + 1, "</link>");
                                    if (l2) rss_decode_xml(l1e + 1, (size_t)(l2 - (l1e + 1)), wl, 320);
                                }
                            }
                            if (wt[0]) {
                                str_copy(local_t[cnt], wt, 160);
                                str_copy(local_l[cnt], wl, 320);
                                cnt++;
                            }
                            p = t2 + 8;
                        }
                        if (cnt > 0 && !InterlockedCompareExchange(&g_sb_closing, 0, 0)) {
                            if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
                            for (int i = 0; i < cnt; i++) {
                                str_copy(g_rss_title[i], local_t[i], 160);
                                str_copy(g_rss_link[i], local_l[i], 320);
                            }
                            InterlockedExchange(&g_rss_count, cnt);
                            if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
                            if (g_sb && !InterlockedCompareExchange(&g_sb_closing, 0, 0)) PostMessageW(g_sb, WM_APP_RSS_DONE, 0, 0);
                        }
                        free(buf);
                    }
                }
                WinHttpCloseHandle(hR);
            }
            WinHttpCloseHandle(hC);
        }
        WinHttpCloseHandle(hS);
    }
    free(url);
    InterlockedExchange(&g_rss_busy, 0);
    return 0;
}

static void rss_start_fetch(void)
{
    if (g_demo || g_shotdir[0]) return;
    wchar_t url[512] = L"";
    reg_str(L"FeedUrl", url, 512, L"");
    if (!url[0]) { InterlockedExchange(&g_rss_count, 0); return; }
    if (InterlockedCompareExchange(&g_rss_busy, 1, 0) != 0) return;
    wchar_t *copy = _wcsdup(url);
    if (!copy) { InterlockedExchange(&g_rss_busy, 0); return; }
    HANDLE th = CreateThread(NULL, 0, rss_fetch_thread, copy, 0, NULL);
    if (th) CloseHandle(th);
    else { free(copy); InterlockedExchange(&g_rss_busy, 0); }
}

static int wx_classify(const wchar_t *desc)
{
    if (!desc || !*desc) return 0;
    if (StrStrIW(desc, L"thunder") || StrStrIW(desc, L"storm")) return 4;
    if (StrStrIW(desc, L"snow") || StrStrIW(desc, L"sleet") || StrStrIW(desc, L"blizzard")) return 3;
    if (StrStrIW(desc, L"rain") || StrStrIW(desc, L"drizzle") || StrStrIW(desc, L"shower")) return 2;
    if (StrStrIW(desc, L"cloud") || StrStrIW(desc, L"overcast") || StrStrIW(desc, L"mist") || StrStrIW(desc, L"fog")) return 1;
    return 0;
}

static DWORD WINAPI wx_fetch_thread(LPVOID arg)
{
    wchar_t *city = (wchar_t *)arg;
    if (!city) { InterlockedExchange(&g_wx_busy, 0); return 0; }
    wchar_t esc[128] = L"", path[256] = L"";
    DWORD n = 128;
    if (UrlEscapeW(city, esc, &n, URL_ESCAPE_SEGMENT_ONLY | URL_ESCAPE_PERCENT) != S_OK) str_copy(esc, city, 128);
    _snwprintf(path, 256, L"/%s?format=%%t|%%C&m", esc);
    HINTERNET hS = WinHttpOpen(L"LonghornShell/" LH_SHELL_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (hS) {
        WinHttpSetTimeouts(hS, 4000, 4000, 4000, 4000);
        HINTERNET hC = WinHttpConnect(hS, L"wttr.in", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hC) {
            HINTERNET hR = WinHttpOpenRequest(hC, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
            if (hR) {
                if (WinHttpSendRequest(hR, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hR, NULL)) {
                    char buf[256] = "";
                    DWORD got = 0, used = 0;
                    while (used + 1 < sizeof(buf) && WinHttpReadData(hR, buf + used, (DWORD)(sizeof(buf) - 1 - used), &got) && got > 0) used += got;
                    buf[used] = 0;
                    char *bar = strchr(buf, '|');
                    if (bar && used > 3 && !strstr(buf, "Unknown")) {
                        *bar = 0;
                        const char *tp = buf;
                        while (*tp && *tp != '-' && (*tp < '0' || *tp > '9')) tp++;
                        if (*tp) {
                            int tc = atoi(tp);
                            char *dp = bar + 1;
                            while (*dp == ' ') dp++;
                            size_t dl = strlen(dp);
                            while (dl > 0 && (dp[dl - 1] == '\r' || dp[dl - 1] == '\n' || dp[dl - 1] == ' ')) dp[--dl] = 0;
                            wchar_t wdesc[64] = L"";
                            MultiByteToWideChar(CP_UTF8, 0, dp, -1, wdesc, 64);
                            wdesc[63] = 0;
                            if (tc >= -60 && tc <= 60 && wdesc[0] && !InterlockedCompareExchange(&g_sb_closing, 0, 0)) {
                                if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
                                g_wx_temp_c = tc;
                                str_copy(g_wx_desc, wdesc, 64);
                                g_wx_code = wx_classify(wdesc);
                                if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
                                if (g_sb && !InterlockedCompareExchange(&g_sb_closing, 0, 0)) PostMessageW(g_sb, WM_APP_WX_DONE, 0, 0);
                            }
                        }
                    }
                }
                WinHttpCloseHandle(hR);
            }
            WinHttpCloseHandle(hC);
        }
        WinHttpCloseHandle(hS);
    }
    free(city);
    InterlockedExchange(&g_wx_busy, 0);
    return 0;
}

static void wx_start_fetch(void)
{
    if (g_demo || g_shotdir[0]) return;
    reg_str(L"WeatherCity", g_wx_city, 64, L"Redmond");
    g_wx_metric = reg_dword(L"WeatherMetric", 1) != 0;
    if (InterlockedCompareExchange(&g_wx_busy, 1, 0) != 0) return;
    wchar_t *copy = _wcsdup(g_wx_city[0] ? g_wx_city : L"Redmond");
    if (!copy) { InterlockedExchange(&g_wx_busy, 0); return; }
    HANDLE th = CreateThread(NULL, 0, wx_fetch_thread, copy, 0, NULL);
    if (th) CloseHandle(th);
    else { free(copy); InterlockedExchange(&g_wx_busy, 0); }
}

static void tiles_load_order(void)
{
    wchar_t s[256];
    reg_str(L"SidebarTiles", s, 256, L"feeds,contacts,clock,slideshow,search,messages,tray");
    g_norder = 0;
    wchar_t *ctx = NULL;
    for (wchar_t *tok = wcstok(s, L",", &ctx); tok; tok = wcstok(NULL, L",", &ctx))
        for (int t = 0; t < TILE_COUNT; t++)
            if (!_wcsicmp(tok, TILE_ID[t])) {
                BOOL dup = FALSE;
                for (int k = 0; k < g_norder; k++) if (g_order[k] == t) dup = TRUE;
                if (!dup) g_order[g_norder++] = t;
            }
}

static void tiles_save_order(void)
{
    wchar_t s[256] = L"";
    for (int k = 0; k < g_norder; k++) { if (k) wcscat(s, L","); wcscat(s, TILE_ID[g_order[k]]); }
    reg_set_str(L"SidebarTiles", s);
}

/* ---------------------------------------------------------------------------------------------------- drawing helpers */
typedef struct { double cx, cy, r0, dx, dy, dr; const Stop *st; int n; } RadialCtx;

/* the two-circle radial gradient of canvas (createRadialGradient(x0, y0, r0, x1, y1, r1)) */
static uint32_t pixc_radial(void *ctx, double x, double y)
{
    RadialCtx *g = (RadialCtx *)ctx;
    double px = x - g->cx, py = y - g->cy;
    double a = g->dx * g->dx + g->dy * g->dy - g->dr * g->dr;
    double b = px * g->dx + py * g->dy + g->r0 * g->dr;
    double c = px * px + py * py - g->r0 * g->r0;
    double t;
    if (fabs(a) < 1e-9) t = b != 0 ? c / (2 * b) : 0;
    else {
        double disc = b * b - a * c;
        if (disc < 0) disc = 0;
        double t1 = (b + sqrt(disc)) / a, t2 = (b - sqrt(disc)) / a;
        t = t1 > t2 ? t1 : t2;
        if (g->r0 + t * g->dr < 0) t = t1 < t2 ? t1 : t2;
    }
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return grad_at(g->st, g->n, (int)(t * 1000));
}

typedef struct { double x0, y0, x1, y1; const Stop *st; int n; } LinCtx;
static uint32_t pixc_linear(void *ctx, double x, double y)
{
    LinCtx *g = (LinCtx *)ctx;
    double dx = g->x1 - g->x0, dy = g->y1 - g->y0, len2 = dx * dx + dy * dy;
    double t = len2 > 0 ? ((x - g->x0) * dx + (y - g->y0) * dy) / len2 : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return grad_at(g->st, g->n, (int)(t * 1000));
}

/* a clock hand: rotated about the centre, from tail behind the centre to len in front of it */
static void clock_hand(Canvas *c, double cx, double cy, double a, double len, double w, double tail, uint32_t col, double k)
{
    double sx = sin(a), sy = -cos(a);
    double x0 = cx - sx * tail, y0 = cy - sy * tail, x1 = cx + sx * len, y1 = cy + sy * len;
    /* shadow: rgba(0,0,0,.7), blur 3k, offset y 1.5k - two soft passes */
    draw_line(c, x0, y0 + 1.5 * k, x1, y1 + 1.5 * k, w + 2.2 * k, 0x26000000, FALSE);
    draw_line(c, x0, y0 + 1.5 * k, x1, y1 + 1.5 * k, w + 0.8 * k, 0x40000000, FALSE);
    draw_line(c, x0, y0, x1, y1, w, col, FALSE);
}

/* the clock face of the 4074 Sidebar: 0=4074 Blue Groove, 1=Jade Pearl Silver, 2=Dark Glass Slate */
static void draw_clock(Canvas *c, double ox, double oy, double size, const SYSTEMTIME *t)
{
    int st = g_clock_style;
    if (st < 0 || st > 2) st = 0;
    double r = size / 2, k = size / 252, cx = ox + r, cy = oy + r;
    fill_disc(c, cx, cy, r - .5, st == 1 ? 0xFF4A596E : 0xFF05070C);
    static const Stop bez0[] = { { 0, 0xFFF4F7FB }, { 300, 0xFFA7B2C2 }, { 550, 0xFF3D4656 }, { 800, 0xFF8F9BAE }, { 1000, 0xFFE3E9F1 } };
    static const Stop bez1[] = { { 0, 0xFFFFFFFF }, { 300, 0xFFC5D2E0 }, { 550, 0xFF6B7B90 }, { 800, 0xFFB0C0D2 }, { 1000, 0xFFF2F6FA } };
    static const Stop bez2[] = { { 0, 0xFFC8D2DE }, { 300, 0xFF707A88 }, { 550, 0xFF232830 }, { 800, 0xFF5A6472 }, { 1000, 0xFFAAB4C2 } };
    LinCtx lg = { cx - r, cy - r, cx + r, cy + r, st == 1 ? bez1 : (st == 2 ? bez2 : bez0), 5 };
    fill_disc_fn(c, cx, cy, r - 1.5 * k, pixc_linear, &lg);
    fill_disc(c, cx, cy, r - 5 * k, st == 1 ? 0xFF8EA0B6 : 0xFF060B16);
    static const Stop face0[] = { { 0, 0xFF24478F }, { 500, 0xFF0D2259 }, { 1000, 0xFF030A1F } };
    static const Stop face1[] = { { 0, 0xFFF8FBFE }, { 550, 0xFFDDE7F2 }, { 1000, 0xFFAABBD0 } };
    static const Stop face2[] = { { 0, 0xFF343B46 }, { 500, 0xFF1A1F28 }, { 1000, 0xFF090C11 } };
    RadialCtx rg = { cx + r * .28, cy + r * .32, r * .05, -r * .28, -r * .32, r - r * .05, st == 1 ? face1 : (st == 2 ? face2 : face0), 3 };
    fill_disc_fn(c, cx, cy, r - 6.5 * k, pixc_radial, &rg);
    double lw = fmax(.5, .7 * k);
    uint32_t gr1 = st == 1 ? 0x10405878 : (st == 2 ? 0x0C92A6C0 : 0x0B82AAF0);
    uint32_t gr2 = st == 1 ? 0x20405878 : (st == 2 ? 0x1892A6C0 : 0x1782AAF0);
    uint32_t min_col = st == 1 ? 0x8C425B7E : (st == 2 ? 0x889AA8B8 : 0x8C96AFDC);
    uint32_t hr_col  = st == 1 ? 0xFF264C88 : (st == 2 ? 0xFF72C6F2 : 0xFF4C82DC);
    uint32_t hand_col = st == 1 ? 0xFF1A2A42 : 0xFFF2F6FC;
    uint32_t sec_col = st == 1 ? 0xFF2B6BD6 : (st == 2 ? 0xFF4ED4FF : 0xFF79A9E8);
    uint32_t pin_col = st == 1 ? 0xFF3A5270 : 0xFFE6EDF7;
    int i = 0;
    for (double rad = r * .12; rad < r - 9 * k; rad += 2.3 * k, i++)
        stroke_circle(c, cx, cy, rad, lw, (i % 3) ? gr1 : gr2);
    for (i = 0; i < 60; i++) {
        double a = i / 60.0 * M_PI * 2, sx = sin(a), sy = -cos(a);
        if (i % 5) fill_disc(c, cx + sx * r * .88, cy + sy * r * .88, fmax(.6, k), min_col);
        else draw_line(c, cx + sx * r * .79, cy + sy * r * .79, cx + sx * r * .9, cy + sy * r * .9, 2.6 * k, hr_col, FALSE);
    }
    double s = t->wSecond, mi = t->wMinute + s / 60, hr = t->wHour % 12 + mi / 60;
    clock_hand(c, cx, cy, hr / 12 * M_PI * 2, r * .47, 4.4 * k, r * .1, hand_col, k);
    clock_hand(c, cx, cy, mi / 60 * M_PI * 2, r * .83, 2.6 * k, r * .12, hand_col, k);
    double sa = s / 60 * M_PI * 2;
    if (cfg.clock_seconds) draw_line(c, cx - sin(sa) * r * .16, cy + cos(sa) * r * .16, cx + sin(sa) * r * .86, cy - cos(sa) * r * .86, 1.3 * k, sec_col, FALSE);
    fill_disc(c, cx, cy, 3.2 * k, pin_col);
    /* a faint reflection on the upper left of the glass */
    double ro = r - 7 * k, ri = r * .55;
    int x0 = (int)floor(cx - ro), y0 = (int)floor(cy - ro), x1 = (int)ceil(cx), y1 = (int)ceil(cy + ro * .2);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1 + (int)(ro * .2); x++) {
            double px = x + .5 - cx, py = y + .5 - cy, d = hypot(px, py);
            if (d > ro + .5 || d < ri - .5) continue;
            double ang = atan2(py, px);
            if (ang < 0) ang += 2 * M_PI;
            if (ang < M_PI * .95 || ang > M_PI * 1.55) continue;
            double cov = fmin(1, ro + .5 - d) * fmin(1, d - (ri - .5));
            double tt = ((px + r) + (py + r)) / (2 * r);
            double al = .16 * (1 - fmin(1, fmax(0, tt)));
            if (al > 0) plot_cov(c, x, y, 0xFFFFFFFF, cov * al);
        }
}

/* ---------------------------------------------------------------------------------------------------- layout */
static void hb_add(View *v, int l, int t, int r, int b, int code)
{
    if (v->nhb >= 64) return;
    RECT rc = { l, t, r, b };
    v->hb[v->nhb].r = rc;
    v->hb[v->nhb].code = code;
    v->nhb++;
}

static void view_layout(View *v)
{
    v->nhb = 0;
    int y = v->topbar ? S(18) : 0;
    int W = v->w;
    if (v->topbar) hb_add(v, W - S(18), 0, W, S(16), SBH_MENU);
    for (int k = 0; k < v->n; k++) {
        int t = v->list[k];
        v->ytile[k] = y;
        int h = S(TILE_H[t]);
        switch (t) {
        case TILE_FEEDS:
            hb_add(v, S(10), y + S(14), W - S(6), y + S(14 + 26), SBH_FEED);
            hb_add(v, S(10), y + S(14 + 51), W - S(6), y + S(14 + 51 + 26), SBH_FEED + 1);
            break;
        case TILE_CONTACTS: {
            SIZE sz = text_measure(font_u(12, FW_NORMAL), tr(L"Pin a Contact to Bar..."), 0, DT_SINGLELINE);
            hb_add(v, S(6), y + S(18), S(6) + sz.cx, y + S(34), SBH_PIN);
            break;
        }
        case TILE_CLOCK: hb_add(v, W / 2 - S(40), y + S(4), W / 2 + S(40), y + S(84), SBH_CLOCK); break;
        case TILE_SLIDES: {
            int bw = S(24), bh = S(18), by = y + S(90), bx = (W - S(78)) / 2;
            hb_add(v, bx, by, bx + bw, by + bh, SBH_SLIDE_PREV);
            hb_add(v, bx + S(27), by, bx + S(27) + bw, by + bh, SBH_SLIDE_PLAY);
            hb_add(v, bx + S(54), by, bx + S(54) + bw, by + bh, SBH_SLIDE_NEXT);
            hb_add(v, 0, y, W, y + S(112), SBH_SLIDE);
            break;
        }
        case TILE_SEARCH: hb_add(v, S(7), y + S(11), W - S(15), y + S(37), SBH_SEARCH); break;
        case TILE_MSG: {
            int r1 = W - S(12), x1 = r1 - S(16), x2 = x1 - S(9) - S(20);
            if (cfg.notifications) hb_add(v, x2 - S(2), y + S(10), x2 + S(22), y + S(31), SBH_BUBBLE);
            hb_add(v, x1 - S(2), y + S(13), r1 + S(2), y + S(31), SBH_BUBBLE + 1);
            break;
        }
        case TILE_TRAY: {
            for (int i = 0; i < 2; i++) hb_add(v, S(7+i*27), y+S(6), S(31+i*27), y+S(30), SBH_TRAY+i);
            hb_add(v, S(61), y+S(6), S(85), y+S(30), SBH_ICON+TR_CONTROL);
            hb_add(v, W-S(31), y+S(6), W-S(7), y+S(30), SBH_ICON+TR_MORE);
            for (int i = 0; i < tray_count; i++)
                hb_add(v, S(7+i*27), y+S(40), S(31+i*27), y+S(64), SBH_ICON+tray_pins[i]);
            break;
        }
        case TILE_PERF:
            hb_add(v, S(6), y + S(4), W - S(6), y + S(68), SBH_PERF);
            break;
        case TILE_MEDIA:
            hb_add(v, S(12), y + S(26), S(48), y + S(48), SBH_MEDIA);
            hb_add(v, S(54), y + S(26), S(96), y + S(48), SBH_MEDIA + 1);
            hb_add(v, S(102), y + S(26), S(138), y + S(48), SBH_MEDIA + 2);
            break;
        case TILE_NOTES:
            hb_add(v, S(8), y + S(6), W - S(8), y + S(62), SBH_NOTES);
            break;
        case TILE_WEATHER:
            hb_add(v, S(6), y + S(4), W - S(6), y + S(66), SBH_WEATHER);
            break;
        }
        y += h;
    }
}

static int view_hit(View *v, int x, int y, int *tile)
{
    *tile = -1;
    for (int k = 0; k < v->n; k++) {
        int y0 = v->ytile[k], y1 = y0 + S(TILE_H[v->list[k]]);
        if (y >= y0 && y < y1) *tile = v->list[k];
    }
    for (int i = 0; i < v->nhb; i++) if (pt_in(&v->hb[i].r, x, y)) return v->hb[i].code;
    if (*tile >= 0) return SBH_TILE + *tile;
    return -1;
}

static RECT view_box(View *v, int code)
{
    for (int i = 0; i < v->nhb; i++) if (v->hb[i].code == code) return v->hb[i].r;
    RECT r = { 0, 0, 0, 0 };
    return r;
}

/* ---------------------------------------------------------------------------------------------------- painting */
static void sb_background(Canvas *c, int W, int H, BOOL popup)
{
    BOOL sb_left = !popup && reg_dword(L"SidebarSide", 0) != 0;
    if (g_maxmode && !popup) {
        set_rect(c, 0, 0, W, H, 0xFF161616);
        fill_rect(c, sb_left ? W - 1 : 0, 0, 1, H, 0x99000000);
        fill_rect(c, sb_left ? W - 2 : 1, 0, 1, H, 0x33FFFFFF);
        return;
    }
    for (int i = 0; i < W; i++) {
        double x = ((sb_left ? (W - 1 - i) : i) + .5) / g_s, frac = x / 150.0;
        double a;
        if (frac < .14) a = .55 + (.74 - .55) * frac / .14;
        else if (frac < .6) a = .74 + (.88 - .74) * (frac - .14) / .46;
        else a = .88 + (.95 - .88) * (frac - .6) / .4;
        double sh;
        if (x < 20) sh = .2 - .05 * x / 20;
        else if (x < 42) sh = .15 - .1 * (x - 20) / 22;
        else if (x < 62) sh = .05 - .05 * (x - 42) / 20;
        else sh = 0;
        uint32_t base = premul(with_alpha(0, a));
        uint32_t px = sh > 0 ? blend_px(base, premul(with_alpha(0xFFFFFF, sh))) : base;
        for (int j = 0; j < H; j++) c->px[(size_t)j * c->w + i] = px;
    }
    if (!popup) {
        if (sb_left) {
            fill_rect(c, W - 1, 0, 1, H, 0x99000000);
            fill_rect(c, W - 2, 0, 1, H, 0x61FFFFFF);
            fill_rect(c, W - 3, 0, 1, H, 0x66000000);
        } else {
            fill_rect(c, 0, 0, 1, H, 0x99000000);  /* -1px 0 0 rgb(0 0 0 / .6) */
            fill_rect(c, 1, 0, 1, H, 0x61FFFFFF);  /* border-left rgb(255 255 255 / .38) */
            fill_rect(c, 2, 0, 1, H, 0x66000000);  /* inset 1px 0 0 rgb(0 0 0 / .4) */
        }
    } else {
        frame_rect(c, 0, 0, W, H, 0x61FFFFFF);
    }
}

static void tile_sep(Canvas *c, int y, int W)
{
    fill_rect(c, 0, y - 1, W, 1, 0x24FFFFFF);
    fill_rect(c, 0, y, W, 1, 0xB3000000);
}

static void paint_feeds(View *v, Canvas *c, int y)
{
    HFONT f = font(11, FW_NORMAL), fu = font_u(11, FW_NORMAL);
    int rcnt = (int)InterlockedCompareExchange(&g_rss_count, 0, 0);
    wchar_t heads[2][160] = { L"", L"" };
    if (rcnt > 0) {
        if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
        int c2 = (int)InterlockedCompareExchange(&g_rss_count, 0, 0);
        if (c2 > 0) {
            for (int i = 0; i < 2; i++) str_copy(heads[i], g_rss_title[(g_feed_at + i) % c2], 160);
        }
        if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
    }
    for (int i = 0; i < 2; i++) {
        RECT r = view_box(v, SBH_FEED + i);
        BOOL hot = v->hot == SBH_FEED + i;
        int op = g_feed_fade;
        /* the bullet: radial #fff / #b8bcc0 / #6c7075 with a soft dark edge */
        double bx = r.left + SF(4.5), by = r.top + SF(2) + SF(4.5);
        static const Stop bs[] = { { 0, 0xFFFFFFFF }, { 450, 0xFFB8BCC0 }, { 1000, 0xFF6C7075 } };
        RadialCtx rg = { bx - SF(1.35), by - SF(1.8), 0, SF(1.35), SF(1.8), SF(5.5), bs, 3 };
        fill_disc(c, bx, by, SF(5.5), (uint32_t)(op * 0x50 / 256) << 24);
        fill_disc_fn(c, bx, by, SF(4.5), pixc_radial, &rg);
        const wchar_t *head = heads[i][0] ? heads[i] : HEADLINES[(g_feed_at + i) % NHEAD][0];
        TextFx fx = { 0, 0, 0, 0x80000000, 0, S(1), 0 };
        RECT tr = { r.left + S(17), r.top, r.right, r.bottom };
        uint32_t ink = ((uint32_t)(op > 255 ? 255 : op) << 24) | 0xFFFFFF;
        text_fx(c, hot ? fu : f, head, tr, DT_WORDBREAK | DT_END_ELLIPSIS, ink, &fx);
    }
    (void)y;
}

static void draw_weather_icon(Canvas *c, double cx, double cy, double r, int code)
{
    if (code == 0) {
        /* Build 4074 glossy golden sun + soft cloud */
        fill_disc(c, cx - r * .18, cy - r * .15, r * .68, 0x38FFCF48);
        static const Stop sun[] = { { 0, 0xFFFFFAAD }, { 500, 0xFFFFC838 }, { 1000, 0xFFE68A00 } };
        RadialCtx sg = { cx - r * .28, cy - r * .25, r * .05, r * .1, r * .1, r * .55, sun, 3 };
        fill_disc_fn(c, cx - r * .18, cy - r * .15, r * .52, pixc_radial, &sg);
    }
    /* glossy cloud */
    double clx = cx + (code == 0 ? r * .14 : 0), cly = cy + r * .18;
    uint32_t c_bot = code >= 2 ? 0xFFA4B8CC : 0xFFD8E6F2;
    uint32_t c_top = code >= 2 ? 0xFFDCE6F0 : 0xFFFFFFFF;
    fill_disc(c, clx - r * .36, cly + r * .08, r * .30, c_bot);
    fill_disc(c, clx + r * .32, cly + r * .10, r * .27, c_bot);
    fill_disc(c, clx - r * .05, cly - r * .10, r * .36, c_top);
    fill_rrect(c, (int)(clx - r * .38), (int)(cly + r * .04), (int)(r * .74), (int)(r * .34), r * .16, c_bot);
    if (code == 2 || code == 4) {
        for (int i = -1; i <= 1; i++)
            draw_line(c, clx + i * r * .25, cly + r * .44, clx + i * r * .25 - r * .10, cly + r * .72, SF(1.6), 0xFF66C8FF, TRUE);
    } else if (code == 3) {
        for (int i = -1; i <= 1; i++)
            fill_disc(c, clx + i * r * .24, cly + r * .58, SF(1.8), 0xFFEAF6FF);
    }
}

static void draw_perf_dial(Canvas *c, double cx, double cy, double r, int pct, const wchar_t *label)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    static const Stop bez[] = { { 0, 0xFFE8EEF5 }, { 450, 0xFF6B7788 }, { 1000, 0xFFC5CFD9 } };
    LinCtx lg = { cx - r, cy - r, cx + r, cy + r, bez, 3 };
    fill_disc(c, cx, cy, r + SF(1), 0xAA000000);
    fill_disc_fn(c, cx, cy, r, pixc_linear, &lg);
    static const Stop face[] = { { 0, 0xFF1E3E78 }, { 550, 0xFF0A1B3D }, { 1000, 0xFF020714 } };
    RadialCtx rg = { cx, cy - r * .2, r * .1, 0, r * .2, r * .9, face, 3 };
    fill_disc_fn(c, cx, cy, r - SF(2.2), pixc_radial, &rg);
    /* gauge ticks from -135 deg to +135 deg */
    for (int i = 0; i <= 10; i++) {
        double a = (-135.0 + i * 27.0) * M_PI / 180.0;
        double sx = sin(a), sy = -cos(a);
        uint32_t tc = i >= 8 ? 0xFFE86644 : 0xFF7CAEE8;
        draw_line(c, cx + sx * (r * .64), cy + sy * (r * .64), cx + sx * (r * .82), cy + sy * (r * .82), SF(1.2), tc, FALSE);
    }
    double na = (-135.0 + pct * 2.7) * M_PI / 180.0;
    uint32_t nc = pct >= 80 ? 0xFFFF7A4D : 0xFF5EE8FF;
    draw_line(c, cx, cy, cx + sin(na) * (r * .72), cy - cos(na) * (r * .72), SF(1.8), nc, TRUE);
    fill_disc(c, cx, cy, SF(2.6), 0xFFEAF2FA);
    wchar_t num[16];
    _snwprintf(num, 16, L"%d%%", pct);
    text_at(c, font(9.5, FW_BOLD), num, (int)(cx - r), (int)(cy + r * .22), (int)(2 * r), S(12), DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFEAF6FF);
    text_at(c, font(9, FW_NORMAL), label, (int)(cx - r), (int)(cy + r + SF(1)), (int)(2 * r), S(12), DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFC5D5E8);
}

static void paint_tile(View *v, Canvas *c, int k)
{
    int t = v->list[k], y = v->ytile[k], W = v->w, h = S(TILE_H[t]);
    if (v->hot_tile == t) fill_rect(c, 0, y, W, h - 1, 0x0AFFFFFF);
    TextFx fx = { 0, 0, 0, 0xFF000000, 0, S(1), S(1) };
    switch (t) {
    case TILE_FEEDS: paint_feeds(v, c, y); break;
    case TILE_CONTACTS: {
        BOOL hot = v->hot == SBH_PIN;
        RECT r = view_box(v, SBH_PIN);
        text_at(c, font_u(12, FW_NORMAL), tr(L"Pin a Contact to Bar..."), r.left, r.top, r.right - r.left + S(4), r.bottom - r.top,
                DT_SINGLELINE | DT_VCENTER, hot ? 0xFFCFE3FF : 0xFFFFFFFF);
        break;
    }
    case TILE_CLOCK: {
        SYSTEMTIME st;
        GetLocalTime(&st);
        draw_clock(c, W / 2.0 - SF(40), y + SF(4), SF(80), &st);
        wchar_t tm[64], dt[64], line[140];
        const wchar_t *loc = ui_zh ? L"zh-CN" : LOCALE_NAME_USER_DEFAULT;
        GetTimeFormatEx(loc, TIME_NOSECONDS, &st, NULL, tm, 64);
        GetDateFormatEx(loc, 0, &st, ui_zh ? L"M\u6708d\u65e5" : L"MMM d", dt, 64, NULL);
        _snwprintf(line, 140, ui_zh ? L"%s %s" : L"%s, %s", tm, dt);
        RECT r = { 0, y + S(85), W, y + S(98) };
        text_fx(c, font(11, FW_NORMAL), line, r, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF, &fx);
        break;
    }
    case TILE_SLIDES: {
        int hh = S(112);
        set_rect(c, 0, y, W, hh, 0xFF000000);
        if (g_nslides) {
            Img *a = &g_slides[g_slide_at % g_nslides];
            if (a->px && a->w > 0 && a->h > 0 && hh > 0) {
                double sw = a->w, sh = a->w * (double)hh / W;
                if (sh > a->h) { sh = a->h; sw = a->h * (double)W / hh; }
                draw_img(c, a, 0, y, W, hh, (int)((a->w - sw) / 2), (int)((a->h - sh) / 2), (int)sw, (int)sh, 255);
            }
            if (g_slide_next >= 0 && g_slide_mix > 0) {
                Img *b = &g_slides[g_slide_next % g_nslides];
                if (b->px && b->w > 0 && b->h > 0 && hh > 0) {
                    double sw = b->w, sh = b->w * (double)hh / W;
                    if (sh > b->h) { sh = b->h; sw = b->h * (double)W / hh; }
                    draw_img(c, b, 0, y, W, hh, (int)((b->w - sw) / 2), (int)((b->h - sh) / 2), (int)sw, (int)sh, g_slide_mix >= 256 ? 255 : g_slide_mix);
                }
            }
            if (v->hot_tile == TILE_SLIDES && g_nslides > 1) {
                int px = (W - S(84)) / 2, py = y + S(88), pw = S(84), ph = S(22);
                fill_rrect(c, px, py, pw, ph, SF(10), 0xB00C1824);
                stroke_rrect(c, px, py, pw, ph, SF(10), 0x70A8D4F5);
                const wchar_t *glyphs[3] = { L"<", g_slide_paused ? L">" : L"||", L">" };
                int codes[3] = { SBH_SLIDE_PREV, SBH_SLIDE_PLAY, SBH_SLIDE_NEXT };
                for (int i = 0; i < 3; i++) {
                    RECT br = view_box(v, codes[i]);
                    int bw = br.right - br.left, bh = br.bottom - br.top;
                    if (v->hot == codes[i]) fill_rrect(c, br.left, br.top, bw, bh, SF(8), 0x60A0D8FF);
                    text_at(c, font(10, FW_BOLD), glyphs[i], br.left, br.top, bw, bh, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF);
                }
            }
        }
        break;
    }
    case TILE_SEARCH: {
        RECT r = view_box(v, SBH_SEARCH);
        int w = r.right - r.left, hh = r.bottom - r.top;
        stroke_rrect(c, r.left - 1, r.top - 1, w + 2, hh + 2, SF(5), 0x59000000);
        fill_rrect(c, r.left, r.top, w, hh, SF(4), 0xFF767879);
        fill_rrect(c, r.left + 1, r.top + 1, w - 2, hh - 2, SF(3), 0xFF565D5F);
        fill_rect(c, r.left + S(3), r.top + 1, w - S(6), 1, 0x40000000);
        BOOL editing = g_search && IsWindowVisible(g_search);
        if (!editing)
            text_at(c, font(12, FW_NORMAL), g_search_text[0] ? g_search_text : tr(L"Search for..."), r.left + S(6), r.top, w - S(10), hh,
                    DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFE6E8EA);
        break;
    }
    case TILE_MSG: {
        RECT b2 = view_box(v, SBH_BUBBLE), b1 = view_box(v, SBH_BUBBLE + 1);
        /* the bubbles carry a 2 px shadow margin */
        if (cfg.notifications) draw_img_at(c, &g_bubble2, b2.left + S(2) - S(2), b2.top + S(2) - S(2), S(24), S(22), v->hot == SBH_BUBBLE ? 255 : 235);
        draw_img_at(c, &g_bubble1, b1.left + S(2) - S(2), b1.top + S(5) - S(2) - S(3), S(20), S(19), v->hot == SBH_BUBBLE + 1 ? 255 : 235);
        if (v->hot == SBH_BUBBLE) fill_disc(c, (b2.left + b2.right) / 2.0, (b2.top + b2.bottom) / 2.0, SF(12), 0x14FFFFFF);
        if (v->hot == SBH_BUBBLE + 1) fill_disc(c, (b1.left + b1.right) / 2.0, (b1.top + b1.bottom) / 2.0, SF(11), 0x14FFFFFF);
        break;
    }
    case TILE_TRAY: {
        fill_rect(c, 0, y + S(34), W, 1, 0x1AFFFFFF);
        for (int i = 0; i < 2; i++) {
            RECT r = view_box(v, SBH_TRAY+i);
            if (v->hot == SBH_TRAY+i) fill_rrect(c, r.left, r.top, r.right-r.left, r.bottom-r.top, SF(3), 0x44FFFFFF);
            draw_img_at(c, &g_tray_img[i], r.left + S(4), r.top + S(4), S(16), S(16), 255);
        }
        for (int i = 0; i < v->nhb; i++) if (v->hb[i].code >= SBH_ICON && v->hb[i].code < SBH_MEDIA)
            tray_draw(c, v->hb[i].r, v->hb[i].code-SBH_ICON, v->hot == v->hb[i].code);
        break;
    }
    case TILE_PERF: {
        draw_perf_dial(c, W * 0.28, y + SF(31), SF(23), g_cpu_pct, L"CPU");
        draw_perf_dial(c, W * 0.72, y + SF(31), SF(23), g_ram_pct, L"RAM");
        break;
    }
    case TILE_MEDIA: {
        media_scan();
        RECT mr = { S(8), y + S(6), W - S(8), y + S(22) };
        const wchar_t *mtitle = !wcscmp(g_media_title, L"Media Player") ? tr(L"Media Player") : g_media_title;
        text_fx(c, font(11, FW_NORMAL), mtitle, mr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFCFE8FF, &fx);
        static const wchar_t *const MGLYPH[3] = { L"|<", L">||", L">|" };
        for (int i = 0; i < 3; i++) {
            RECT r = view_box(v, SBH_MEDIA + i);
            int bw = r.right - r.left, bh = r.bottom - r.top;
            BOOL hot = v->hot == SBH_MEDIA + i;
            static const Stop mb_n[] = { { 0, 0xCC4B6A88 }, { 480, 0xCC243B54 }, { 520, 0xDD15283C }, { 1000, 0xCC2B4E6E } };
            static const Stop mb_h[] = { { 0, 0xE678A8D6 }, { 480, 0xE63C6B98 }, { 520, 0xEE22486C }, { 1000, 0xE64B88BD } };
            fill_rrect_vgrad(c, r.left, r.top, bw, bh, SF(bh / 2.0), hot ? mb_h : mb_n, 4);
            stroke_rrect(c, r.left, r.top, bw, bh, SF(bh / 2.0), hot ? 0xFFAEE0FF : 0x807CA5C8);
            text_at(c, font(10, FW_BOLD), MGLYPH[i], r.left, r.top, bw, bh, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF);
        }
        break;
    }
    case TILE_NOTES: {
        RECT r = view_box(v, SBH_NOTES);
        int nw = r.right - r.left, nh = r.bottom - r.top;
        static const Stop ng[] = { { 0, 0xEBFFF8C8 }, { 1000, 0xE2F3DF8E } };
        fill_rrect_vgrad(c, r.left, r.top, nw, nh, SF(4), ng, 2);
        fill_rect(c, r.left + 1, r.top + 1, nw - 2, S(11), 0x55D4B648);
        stroke_rrect(c, r.left, r.top, nw, nh, SF(4), v->hot == SBH_NOTES ? 0xFFFFFFFF : 0xA0C8AE52);
        const wchar_t *txt = g_note_text[0] ? g_note_text : tr(L"Click to write a note...");
        text_at(c, font(10.5, FW_NORMAL), txt, r.left + S(5), r.top + S(13), nw - S(10), nh - S(15),
                DT_WORDBREAK | DT_END_ELLIPSIS, g_note_text[0] ? 0xFF3A3214 : 0xFF7B6F42);
        break;
    }
    case TILE_WEATHER: {
        int tc = 22, wc = 0;
        wchar_t city[64] = L"Redmond", desc[64] = L"Partly Sunny";
        if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
        tc = g_wx_temp_c; wc = g_wx_code;
        str_copy(city, g_wx_city, 64);
        str_copy(desc, g_wx_desc, 64);
        if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
        int disp = g_wx_metric ? tc : (tc * 9 / 5 + 32);
        draw_weather_icon(c, S(30), y + SF(32), SF(20), wc);
        wchar_t tbuf[24];
        _snwprintf(tbuf, 24, L"%d°%s", disp, g_wx_metric ? L"C" : L"F");
        RECT r1 = { S(56), y + S(8), W - S(6), y + S(32) };
        text_fx(c, font(18, FW_BOLD), tbuf, r1, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF, &fx);
        RECT r2 = { S(56), y + S(31), W - S(6), y + S(47) };
        text_fx(c, font(10.5, FW_NORMAL), tr(desc), r2, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFFCFE8FF, &fx);
        RECT r3 = { S(56), y + S(49), W - S(6), y + S(65) };
        text_fx(c, font(10, FW_NORMAL), city, r3, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF9EC2DE, &fx);
        break;
    }
    }
    tile_sep(c, y + h, W);
}

static void view_paint(View *v, BOOL popup)
{
    if (!v->h) return;
    int W = v->w, H = v->hgt;
    if (!canvas_make(&v->cv, W, H)) return;
    Canvas *c = &v->cv;
    sb_background(c, W, H, popup);
    if (v->topbar) {
        fill_rect(c, 0, S(18) - 1, W, 1, 0x1FFFFFFF);
        fill_rect(c, 0, S(18), W, 1, 0x99000000);
        double ax = W - S(18) + SF(5), ay = SF(6);
        fill_tri(c, ax, ay, ax + SF(8), ay, ax + SF(4), ay + SF(5), v->hot == SBH_MENU ? 0xFFFFFFFF : 0xFFC8CCD0);
    }
    for (int k = 0; k < v->n; k++) paint_tile(v, c, k);
    if (!popup) {
        BOOL sb_left = reg_dword(L"SidebarSide", 0) != 0;
        if (g_maxmode) {
            fill_rect(c, sb_left ? W - 1 : 0, 0, 1, H, 0x99000000);
            fill_rect(c, sb_left ? W - 2 : 1, 0, 1, H, 0x33FFFFFF);
        } else if (sb_left) {
            fill_rect(c, W - 1, 0, 1, H, 0x99000000);
            fill_rect(c, W - 2, 0, 1, H, 0x61FFFFFF);
            fill_rect(c, W - 3, 0, 1, H, 0x66000000);
        } else {
            fill_rect(c, 0, 0, 1, H, 0x99000000);
            fill_rect(c, 1, 0, 1, H, 0x61FFFFFF);
            fill_rect(c, 2, 0, 1, H, 0x66000000);
        }
    }
    layered_update(v->h, c, v->x, v->y, 255);
}

static void sidebar_paint(void)
{
    if (!g_sb || !g_sidebar_on) return;
    view_paint(&g_sbv, FALSE);
}

static void tiles_repaint_kind(int tile)
{
    for (int k = 0; k < g_sbv.n; k++) if (g_sbv.list[k] == tile) { sidebar_paint(); break; }
    if (g_fly && IsWindowVisible(g_fly) && tile == TILE_CLOCK) { /* the flyout ticks on its own */ }
    if (g_pop_tile == tile && g_popv.h && IsWindowVisible(g_popv.h)) view_paint(&g_popv, TRUE);
}

/* ---------------------------------------------------------------------------------------------------- flyout */
static Canvas g_fly_cv;
static int g_fly_y, g_cal_month, g_cal_year, g_fly_hot;
static Img g_month_img[12];
static BOOL g_month_tried[12];

static void fly_paint(void)
{
    if (!g_fly) return;
    int W = S(505), H = S(330), pad = S(10);
    if (!canvas_make(&g_fly_cv, W + pad, H + pad)) return;
    Canvas *c = &g_fly_cv;
    canvas_clear(c);
    /* 0 2px 10px rgb(0 0 0 / .35) */
    uint8_t *a = (uint8_t *)calloc((size_t)c->w * c->h, 1);
    if (a) {
        for (int j = S(2); j < H + S(2) && j < c->h; j++) memset(a + (size_t)j * c->w, 255, (size_t)W);
        box_blur(a, c->w, c->h, S(5));
        coverage_paint(c, a, c->w, c->h, 0, 0, 0x5A000000, 16);
        free(a);
    }
    static const Stop bg[] = { { 0, 0x9E282C28 }, { 1000, 0xB30A0C0A } };
    for (int j = 0; j < H; j++) set_rect(c, 0, j, W, 1, 0);
    fill_vgrad(c, 0, 0, W, H, bg, 2);
    frame_rect(c, 0, 0, W, H, 0x5CFFFFFF);
    frame_rect(c, 1, 1, W - 2, H - 2, 0x73000000);
    fill_tri(c, W - SF(4) - SF(6), SF(4), W - SF(4), SF(4), W - SF(7), SF(8), 0xFFD8DCD8);
    SYSTEMTIME st;
    GetLocalTime(&st);
    draw_clock(c, (S(276) - S(252)) / 2.0, S(19), SF(252), &st);
    wchar_t tm[64];
    GetTimeFormatEx(ui_zh ? L"zh-CN" : LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, tm, 64);
    TextFx fx = { 0, 0, 0, 0x99000000, 0, S(1), S(1) };
    RECT tr = { 0, S(19 + 252 + 10), S(276), S(19 + 252 + 10 + 26) };
    text_fx(c, font(22, FW_NORMAL), tm, tr, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFFFFFFFF, &fx);
    /* the white card: the current picture over a month calendar */
    int cx = S(276), cy = S(19), cw = S(218), ch = S(291);
    fill_rect(c, cx, cy + S(1), cw, ch, 0x60000000);
    fill_rrect(c, cx, cy, cw, ch, SF(3), 0xFFFFFFFF);
    /* 4074: every month has its own picture (cal-01 ... cal-12); the slide show is the fallback */
    BOOL monthly = reg_dword(L"CalendarMonthPictures", 1) != 0;
    if (monthly && !g_month_tried[g_cal_month]) {
        wchar_t n[16];
        _snwprintf(n, 16, L"cal-%02d", g_cal_month + 1);
        img_load(n, &g_month_img[g_cal_month]);
        g_month_tried[g_cal_month] = TRUE;
    }
    if (monthly && g_month_img[g_cal_month].px) {
        Img *im = &g_month_img[g_cal_month];
        draw_img(c, im, cx, cy, cw, S(110), 0, 0, im->w, im->h, 255);
    } else if (g_nslides) {
        Img *im = &g_slides[g_slide_at % g_nslides];
        /* object-fit: cover into 218 x 110 */
        double sw = im->w, sh = im->w * 110.0 / 218.0;
        if (sh > im->h) { sh = im->h; sw = im->h * 218.0 / 110.0; }
        draw_img(c, im, cx, cy, cw, S(110), (int)((im->w - sw) / 2), (int)((im->h - sh) / 2), (int)sw, (int)sh, 255);
    }
    int y = cy + S(110) + S(8);
    /* head: round back / forward buttons around "MONTH, YEAR" */
    static const wchar_t *const MON[] = { L"JANUARY", L"FEBRUARY", L"MARCH", L"APRIL", L"MAY", L"JUNE", L"JULY", L"AUGUST", L"SEPTEMBER",
                                         L"OCTOBER", L"NOVEMBER", L"DECEMBER" };
    wchar_t head[40];
    if (ui_zh) {
        if (g_cal_year != st.wYear) _snwprintf(head, 40, L"%d年 %d月", g_cal_year, g_cal_month + 1);
        else _snwprintf(head, 40, L"%d月", g_cal_month + 1);
    } else {
        if (g_cal_year != st.wYear) _snwprintf(head, 40, L"%s, %d", MON[g_cal_month], g_cal_year);
        else _snwprintf(head, 40, L"%s", MON[g_cal_month]);
    }
    text_at(c, font(11.5, FW_BOLD), head, cx + S(18), y, cw - S(36), S(26), DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF8190AD);
    for (int b = 0; b < 2; b++) {
        double bx = b ? cx + cw - S(16) - SF(9.5) : cx + S(18) + SF(9.5), by = y + SF(13);
        static const Stop ns[] = { { 0, 0xFFFFFFFF }, { 600, 0xFFDFE3E8 }, { 1000, 0xFFC3C9D0 } };
        static const Stop nsh[] = { { 0, 0xFFFFFFFF }, { 600, 0xFFFFEEBA }, { 1000, 0xFFE9AA4C } };
        BOOL hot = g_fly_hot == 1 + b;
        RadialCtx rg = { bx, by - SF(9.5) * .4, 0, 0, SF(9.5) * .4, SF(11), hot ? nsh : ns, 3 };
        fill_disc(c, bx, by, SF(9.5), hot ? 0xFF6F8EA4 : 0xFF9BA3AD);
        fill_disc_fn(c, bx, by, SF(8.5), pixc_radial, &rg);
        if (!b) {
            fill_tri(c, bx - SF(3.5), by, bx + SF(2.5), by - SF(4), bx + SF(2.5), by + SF(4), 0xFF2A2F36);
            fill_rect(c, (int)(bx - SF(5.5)), (int)(by - SF(4)), S(2), S(8), 0xFF2A2F36);
        } else {
            fill_tri(c, bx + SF(3.5), by, bx - SF(2.5), by - SF(4), bx - SF(2.5), by + SF(4), 0xFF2A2F36);
            fill_rect(c, (int)(bx + SF(3.5)), (int)(by - SF(4)), S(2), S(8), 0xFF2A2F36);
        }
    }
    y += S(26) + S(2);
    static const wchar_t *const DOW[] = { L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat" };
    static const wchar_t *const DOW_ZH[] = { L"日", L"一", L"二", L"三", L"四", L"五", L"六" };
    HFONT f = font(11, FW_NORMAL);
    int gx = cx + (cw - S(7 * 26)) / 2, lh = (int)SF(17.75);
    for (int d = 0; d < 7; d++) text_at(c, f, ui_zh ? DOW_ZH[d] : DOW[d], gx + d * S(26), y, S(26), lh, DT_SINGLELINE | DT_CENTER | DT_VCENTER, 0xFF6C7178);
    SYSTEMTIME first;
    memset(&first, 0, sizeof(first));
    first.wYear = (WORD)g_cal_year;
    first.wMonth = (WORD)(g_cal_month + 1);
    first.wDay = 1;
    FILETIME ft;
    SystemTimeToFileTime(&first, &ft);
    FileTimeToSystemTime(&ft, &first); /* fills wDayOfWeek */
    static const int MDAYS[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int days = MDAYS[g_cal_month] + (g_cal_month == 1 && ((g_cal_year % 4 == 0 && g_cal_year % 100) || g_cal_year % 400 == 0));
    int pm = (g_cal_month + 11) % 12, py = g_cal_month ? g_cal_year : g_cal_year - 1;
    int pdays = MDAYS[pm] + (pm == 1 && ((py % 4 == 0 && py % 100) || py % 400 == 0));
    int weeks = (first.wDayOfWeek + days + 6) / 7;
    for (int i = 0; i < weeks * 7; i++) {
        int day = i - first.wDayOfWeek + 1;
        BOOL other = day < 1 || day > days;
        int shown = day < 1 ? pdays + day : (day > days ? day - days : day);
        BOOL today = !other && day == st.wDay && g_cal_month + 1 == st.wMonth && g_cal_year == st.wYear;
        int x = gx + (i % 7) * S(26), yy = y + (i / 7 + 1) * lh;
        wchar_t n[4];
        _snwprintf(n, 4, L"%d", shown);
        if (today) fill_rrect(c, x + S(2), yy, S(22), lh, SF(2), 0xFF6D8FBF);
        text_at(c, f, n, x, yy, S(26), lh, DT_SINGLELINE | DT_CENTER | DT_VCENTER, today ? 0xFFFFFFFF : (other ? 0xFFA8ACB2 : 0xFF333333));
    }
    layered_update(g_fly, c, g_fly_x, g_fly_y, 255);
}

static void fly_open(void)
{
    if (!g_fly || IsWindowVisible(g_fly) || g_sm_open) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    g_cal_month = st.wMonth - 1;
    g_cal_year = st.wYear;
    g_fly_hot = 0;
    MONITORINFO mi = { sizeof(mi) };
    RECT wa = { 0, 0, g_scr_w, g_scr_h };
    if (!g_demo && GetMonitorInfoW(MonitorFromWindow(g_sidebar_on && g_sb ? g_sb : g_tb, MONITOR_DEFAULTTOPRIMARY), &mi)) wa = mi.rcWork;
    int fw = S(515), fh = S(340);
    int top = g_sbv.y + S(4);
    for (int k = 0; k < g_sbv.n; k++)
        if (g_sbv.list[k] == TILE_CLOCK || g_sbv.list[k] == TILE_SLIDES) { top = g_sbv.y + g_sbv.ytile[k] - S(2); break; }
    if (!g_sidebar_on) top = g_tb_y - fh;
    if (top + fh > wa.bottom) top = wa.bottom - fh;
    if (top < wa.top + S(4)) top = wa.top + S(4);
    int x;
    if (g_sidebar_on) {
        BOOL sb_left = (g_sbv.x + g_sbv.w / 2) < (wa.left + wa.right) / 2;
        x = sb_left ? (g_sbv.x + g_sbv.w + S(4)) : (g_sbv.x - fw - S(4));
    } else {
        x = wa.right - fw - S(4);
    }
    if (x + fw > wa.right) x = wa.right - fw;
    if (x < wa.left) x = wa.left;
    g_fly_x = x;
    g_fly_y = top;
    SetWindowPos(g_fly, HWND_TOPMOST, x, top, fw, fh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    fly_paint();
    SetTimer(g_fly, T_CLOCK, 1000, NULL);
    SetTimer(g_fly, T_HOVER, 500, NULL);
}

static void fly_close(void)
{
    if (g_sb) KillTimer(g_sb, T_HOVER);
    if (!g_fly || !IsWindowVisible(g_fly)) return;
    KillTimer(g_fly, T_CLOCK);
    KillTimer(g_fly, T_HOVER);
    ShowWindow(g_fly, SW_HIDE);
}

static LRESULT CALLBACK fly_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_TIMER:
        if (wp == T_CLOCK) fly_paint();
        else if (wp == T_HOVER) {
            POINT pt;
            GetCursorPos(&pt);
            RECT r, s;
            GetWindowRect(h, &r);
            GetWindowRect(g_sidebar_on ? g_sb : g_tb, &s);
            if (menus_open() || g_sm_open || (!pt_in(&r, pt.x, pt.y) && !pt_in(&s, pt.x, pt.y))) { KillTimer(h, T_HOVER); fly_close(); }
        }
        return 0;
    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        int hot = 0;
        int by = S(19) + S(110) + S(8);
        if (y >= by && y < by + S(26)) {
            if (x >= S(276) && x < S(276) + S(40)) hot = 1;
            else if (x >= S(276) + S(218) - S(40) && x < S(276) + S(218)) hot = 2;
        }
        if (hot != g_fly_hot) { g_fly_hot = hot; fly_paint(); }
        SetTimer(h, T_HOVER, 350, NULL);
        return 0;
    }
    case WM_LBUTTONUP:
        if (g_fly_hot == 1) { if (--g_cal_month < 0) { if (g_cal_year > 1601) { g_cal_month = 11; g_cal_year--; } else g_cal_month = 0; } fly_paint(); }
        else if (g_fly_hot == 2) { if (++g_cal_month > 11) { if (g_cal_year < 9999) { g_cal_month = 0; g_cal_year++; } else g_cal_month = 11; } fly_paint(); }
        return 0;
    case WM_LBUTTONDBLCLK:
        fly_close();
        launch(L"control.exe", L"timedate.cpl");
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* ---------------------------------------------------------------------------------------------------- volume */
static const GUID CLSID_MMDeviceEnumerator_ = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID IID_IMMDeviceEnumerator_ = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID IID_IAudioEndpointVolume_ = { 0x5CDF2C82, 0x841E, 0x4546, { 0x97, 0x22, 0x0C, 0xF7, 0x40, 0x78, 0x22, 0x9A } };

static IAudioEndpointVolume *vol_endpoint(void)
{
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *dev = NULL;
    IAudioEndpointVolume *ev = NULL;
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator_, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator_, (void **)&en)) || !en) return NULL;
    if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eMultimedia, &dev)) && dev) {
        IMMDevice_Activate(dev, &IID_IAudioEndpointVolume_, CLSCTX_ALL, NULL, (void **)&ev);
        IMMDevice_Release(dev);
    }
    IMMDeviceEnumerator_Release(en);
    return ev;
}

static HWND g_vol;
static Canvas g_vol_cv;
static float g_vol_level = .5f;
static BOOL g_vol_mute, g_vol_drag;
static int g_vol_x, g_vol_y;

static void vol_read(void)
{
    IAudioEndpointVolume *ev = vol_endpoint();
    if (!ev) return;
    IAudioEndpointVolume_GetMasterVolumeLevelScalar(ev, &g_vol_level);
    BOOL m = FALSE;
    IAudioEndpointVolume_GetMute(ev, &m);
    g_vol_mute = m;
    IAudioEndpointVolume_Release(ev);
}

static void vol_write(void)
{
    IAudioEndpointVolume *ev = vol_endpoint();
    if (!ev) return;
    IAudioEndpointVolume_SetMasterVolumeLevelScalar(ev, g_vol_level, NULL);
    IAudioEndpointVolume_SetMute(ev, g_vol_mute, NULL);
    IAudioEndpointVolume_Release(ev);
}

static void vol_paint(void);
static void vol_step(int delta)
{
    if (!g_demo) vol_read();
    g_vol_level += delta > 0 ? .04f : -.04f;
    if (g_vol_level < 0.0f) g_vol_level = 0.0f;
    if (g_vol_level > 1.0f) g_vol_level = 1.0f;
    if (delta > 0 && g_vol_mute) g_vol_mute = FALSE;
    if (!g_demo) vol_write();
    if (g_vol && IsWindowVisible(g_vol)) vol_paint();
}

#define VOL_W 68
#define VOL_H 150
static void vol_paint(void)
{
    int W = S(VOL_W), H = S(VOL_H);
    if (!canvas_make(&g_vol_cv, W + S(4), H + S(4))) return;
    Canvas *c = &g_vol_cv;
    canvas_clear(c);
    fill_rect(c, S(3), S(3), W, H, 0x30000000);
    set_rect(c, 0, 0, W, H, 0xFFF3F3F3);
    frame_rect(c, 0, 0, W, H, 0xFF66696C);
    frame_rect(c, 1, 1, W - 2, H - 2, 0xFFFFFFFF);
    text_at(c, font(12, FW_NORMAL), tr(L"Volume"), 0, S(6), W, S(16), DT_SINGLELINE | DT_CENTER, 0xFF00025C);
    /* the track and the thumb */
    int tx = W / 2, ty0 = S(30), ty1 = S(112);
    fill_rect(c, tx - S(2), ty0, S(4), ty1 - ty0, 0xFFB9BDC3);
    fill_rect(c, tx - S(1), ty0 + 1, S(2), ty1 - ty0 - 2, 0xFFFFFFFF);
    for (int i = 0; i <= 10; i++) fill_rect(c, tx + S(8), ty0 + (ty1 - ty0) * i / 10, S(4), 1, 0xFF8E9399);
    int thy = ty1 - (int)((ty1 - ty0) * g_vol_level);
    static const Stop th[] = { { 0, 0xFFFFFFFF }, { 500, 0xFFE4ECF3 }, { 1000, 0xFFB9CADB } };
    fill_rrect(c, tx - S(11), thy - S(5), S(22), S(10), SF(2), 0xFF4C6A86);
    fill_rrect_vgrad(c, tx - S(10), thy - S(4), S(20), S(8), SF(1.5), th, 3);
    /* Mute */
    int bx = S(8), by = S(124);
    set_rect(c, bx, by, S(13), S(13), 0xFF1C5180);
    set_rect(c, bx + 1, by + 1, S(13) - 2, S(13) - 2, 0xFFFFFFFF);
    if (g_vol_mute) {
        draw_line(c, bx + SF(3), by + SF(6.5), bx + SF(5.5), by + SF(9.5), SF(1.8), 0xFF21A121, FALSE);
        draw_line(c, bx + SF(5.2), by + SF(9.5), bx + SF(10), by + SF(3.5), SF(1.8), 0xFF21A121, FALSE);
    }
    text_at(c, font(12, FW_NORMAL), tr(L"Mute"), bx + S(18), by - S(2), W - bx - S(18), S(17), DT_SINGLELINE | DT_VCENTER, 0xFF00025C);
    layered_update(g_vol, c, g_vol_x, g_vol_y, 255);
}

static void volume_popup(int x, int y)
{
    if (!g_vol) return;
    if (IsWindowVisible(g_vol)) { ShowWindow(g_vol, SW_HIDE); return; }
    if (!g_demo) vol_read();
    MONITORINFO mi = { sizeof(mi) };
    RECT wa = { 0, 0, g_scr_w, g_scr_h };
    POINT pt = { x, y };
    if (!g_demo && GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    g_vol_x = x - S(VOL_W) / 2;
    g_vol_y = y - S(VOL_H) - S(6);
    if (g_vol_x + S(VOL_W) > wa.right - S(2)) g_vol_x = wa.right - S(VOL_W) - S(2);
    if (g_vol_x < wa.left + S(2)) g_vol_x = wa.left + S(2);
    if (g_vol_y < wa.top + S(2)) g_vol_y = y + S(24);
    if (g_vol_y + S(VOL_H) > wa.bottom - S(2)) g_vol_y = wa.bottom - S(VOL_H) - S(2);
    SetWindowPos(g_vol, HWND_TOPMOST, g_vol_x, g_vol_y, S(VOL_W) + S(4), S(VOL_H) + S(4), SWP_SHOWWINDOW);
    vol_paint();
    force_foreground(g_vol);
}

static void vol_set_from(int y)
{
    int ty0 = S(30), ty1 = S(112);
    double v = (double)(ty1 - y) / (ty1 - ty0);
    if (v < 0) v = 0;
    if (v > 1) v = 1;
    g_vol_level = (float)v;
    if (!g_demo) vol_write();
    vol_paint();
}

static LRESULT CALLBACK vol_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) ShowWindow(h, SW_HIDE);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        if (y >= S(120) && y < S(142)) { g_vol_mute = !g_vol_mute; if (!g_demo) vol_write(); vol_paint(); play_sound(L"menu", FALSE); return 0; }
        if (y >= S(24) && y < S(118) && abs(x - S(VOL_W) / 2) < S(16)) { g_vol_drag = TRUE; SetCapture(h); vol_set_from(y); }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g_vol_drag) vol_set_from((short)HIWORD(lp));
        return 0;
    case WM_LBUTTONUP:
        if (g_vol_drag) { g_vol_drag = FALSE; ReleaseCapture(); MessageBeep(MB_OK); }
        return 0;
    case WM_CAPTURECHANGED:
        if (g_vol_drag) { g_vol_drag = FALSE; vol_paint(); }
        return 0;
    case WM_MOUSEWHEEL: {
        int d = GET_WHEEL_DELTA_WPARAM(wp);
        g_vol_level += d > 0 ? .02f : -.02f;
        if (g_vol_level < 0) g_vol_level = 0;
        if (g_vol_level > 1) g_vol_level = 1;
        if (!g_demo) vol_write();
        vol_paint();
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void net_open(void) { launch(L"ms-settings:network-status", NULL); }

static void win_notifications(void)
{
    if (g_demo) { LOG(L"notification center"); return; }
    WORD key = is_win11() ? 'N' : 'A';
    INPUT in[4];
    memset(in, 0, sizeof(in));
    for (int i = 0; i < 4; i++) in[i].type = INPUT_KEYBOARD;
    in[0].ki.wVk = VK_LWIN;
    in[1].ki.wVk = key;
    in[2].ki.wVk = key; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].ki.wVk = VK_LWIN; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

static void tray_activate(int item, int x, int y)
{
    switch (item) {
    case TR_NET: net_open(); break;
    case TR_VOL: volume_popup(x, y); break;
    case TR_SECURITY: launch(L"windowsdefender:", NULL); break;
    case TR_CONTROL: open_control(); break;
    case TR_MORE: tray_menu(x, y, -1); break;
    case TR_CLOCK:
        if (IsWindowVisible(g_fly)) fly_close();
        else { fly_open(); SetTimer(g_fly, T_HOVER, 500, NULL); }
        break;
    case TR_NOTIFY: win_notifications(); break;
    default:
        if (item >= TR_APP && item < TR_COUNT) {
            const wchar_t *path = tray_paths[item-TR_APP];
            if (file_exists(path)) launch(path, NULL);
            else MessageBoxW(NULL, tr(L"The pinned program has moved. Right-click its icon to unpin it."), L"Longhorn", MB_ICONINFORMATION);
        }
        break;
    }
}

/* ---------------------------------------------------------------------------------------------------- search box */
static HWND g_search_edit;
static WNDPROC g_edit_old;

static void search_hide(void)
{
    if (g_search && IsWindowVisible(g_search)) ShowWindow(g_search, SW_HIDE);
    sidebar_paint();
}

static LRESULT CALLBACK edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        wchar_t q[256], url[600];
        GetWindowTextW(h, q, 256);
        if (q[0]) {
            /* search-ms: wants the query escaped */
            wchar_t esc[700];
            DWORD n = 700;
            if (UrlEscapeW(q, esc, &n, URL_ESCAPE_SEGMENT_ONLY | URL_ESCAPE_PERCENT) != S_OK) str_copy(esc, q, 700);
            _snwprintf(url, 600, L"search-ms:query=%s&crumb=location:%%USERPROFILE%%", esc);
            wchar_t ex[700];
            ExpandEnvironmentStringsW(url, ex, 700);
            launch_explorer(ex);   /* the results in the Longhorn Explorer, or in Windows' when that is off */
        }
        SetWindowTextW(h, L"");
        search_hide();
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { SetWindowTextW(h, L""); search_hide(); return 0; }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == VK_ESCAPE)) return 0;
    if (msg == WM_KILLFOCUS) { LRESULT r = CallWindowProcW(g_edit_old, h, msg, wp, lp); search_hide(); return r; }
    return CallWindowProcW(g_edit_old, h, msg, wp, lp);
}

static LRESULT CALLBACK search_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, RGB(0, 0, 0));
        SetBkColor((HDC)wp, RGB(255, 255, 255));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) search_hide();
        else if (g_search_edit) SetFocus(g_search_edit);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(dc, &r, b);
        DeleteObject(b);
        HPEN p = CreatePen(PS_SOLID, 1, RGB(118, 120, 121));
        HGDIOBJ op = SelectObject(dc, p), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, 0, 0, r.right, r.bottom, S(8), S(8));
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(p);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void search_show(View *v)
{
    if (!g_search) return;
    RECT r = view_box(v, SBH_SEARCH);
    int x = v->x + r.left, y = v->y + r.top, w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(g_search, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, S(8), S(8));
    SetWindowRgn(g_search, rgn, TRUE);
    if (g_search_edit) {
        SendMessageW(g_search_edit, WM_SETFONT, (WPARAM)font(12, FW_NORMAL), TRUE);
        int eh = S(16);
        SetWindowPos(g_search_edit, NULL, S(5), (h - eh) / 2, w - S(10), eh, SWP_NOZORDER);
        SendMessageW(g_search_edit, EM_SETCUEBANNER, TRUE, (LPARAM)tr(L"Search for..."));
    }
    force_foreground(g_search);
    SetFocus(g_search_edit);
    view_paint(v, v == &g_popv);
}

/* ---------------------------------------------------------------------------------------------------- quick notes popup */
static WNDPROC g_note_edit_old;

static void note_hide(BOOL save)
{
    if (save && g_note_edit) {
        GetWindowTextW(g_note_edit, g_note_text, 512);
        reg_set_str(L"SidebarNote", g_note_text);
    }
    if (g_note_wnd && IsWindowVisible(g_note_wnd)) ShowWindow(g_note_wnd, SW_HIDE);
    tiles_repaint_kind(TILE_NOTES);
}

static LRESULT CALLBACK note_edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { note_hide(FALSE); return 0; }
    if (msg == WM_KEYDOWN && wp == VK_RETURN && (GetKeyState(VK_CONTROL) < 0)) { note_hide(TRUE); return 0; }
    if (msg == WM_KILLFOCUS) { LRESULT r = CallWindowProcW(g_note_edit_old, h, msg, wp, lp); note_hide(TRUE); return r; }
    return CallWindowProcW(g_note_edit_old, h, msg, wp, lp);
}

static LRESULT CALLBACK note_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CTLCOLOREDIT:
        if (!g_note_br) g_note_br = CreateSolidBrush(RGB(255, 248, 200));
        SetTextColor((HDC)wp, RGB(58, 50, 20));
        SetBkColor((HDC)wp, RGB(255, 248, 200));
        return (LRESULT)g_note_br;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) note_hide(TRUE);
        else if (g_note_edit) SetFocus(g_note_edit);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(RGB(255, 248, 200));
        FillRect(dc, &r, b);
        DeleteObject(b);
        HPEN p = CreatePen(PS_SOLID, 1, RGB(200, 174, 82));
        HGDIOBJ op = SelectObject(dc, p), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, 0, 0, r.right, r.bottom);
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(p);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void note_show(View *v)
{
    if (!g_note_wnd) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = note_proc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = L"LonghornNotePop";
        RegisterClassExW(&wc);
        g_note_wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"LonghornNotePop", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_inst, NULL);
        if (g_note_wnd) {
            g_note_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
                                          0, 0, 10, 10, g_note_wnd, NULL, g_inst, NULL);
            if (g_note_edit) {
                SendMessageW(g_note_edit, EM_SETLIMITTEXT, 500, 0);
                g_note_edit_old = (WNDPROC)SetWindowLongPtrW(g_note_edit, GWLP_WNDPROC, (LONG_PTR)note_edit_proc);
            }
        }
    }
    if (!g_note_wnd || !g_note_edit) return;
    MONITORINFO mi = { sizeof(mi) };
    RECT wa = { 0, 0, g_scr_w, g_scr_h };
    if (!g_demo && GetMonitorInfoW(MonitorFromWindow(v->h ? v->h : g_sb, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    RECT r = view_box(v, SBH_NOTES);
    int w = max(r.right - r.left, S(180)), h = max(r.bottom - r.top, S(110));
    int x = v->x + r.left;
    if (x + w > wa.right - S(4)) x = wa.right - w - S(4);
    if (x < wa.left + S(4)) x = wa.left + S(4);
    int y = v->y + r.top;
    if (y + h > wa.bottom - S(4)) y = wa.bottom - h - S(4);
    if (y < wa.top + S(4)) y = wa.top + S(4);
    SetWindowPos(g_note_wnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    SendMessageW(g_note_edit, WM_SETFONT, (WPARAM)font(11, FW_NORMAL), TRUE);
    SetWindowPos(g_note_edit, NULL, S(4), S(4), w - S(8), h - S(8), SWP_NOZORDER);
    SetWindowTextW(g_note_edit, g_note_text);
    SendMessageW(g_note_edit, EM_SETSEL, (WPARAM)wcslen(g_note_text), (LPARAM)wcslen(g_note_text));
    force_foreground(g_note_wnd);
    SetFocus(g_note_edit);
}

/* ---------------------------------------------------------------------------------------------------- menus */
#define SBM_ADD      200   /* + tile */
#define SBM_ONTOP    1
#define SBM_CLOSE    2
#define SBM_REFRESH  3
#define SBM_DATETIME 4
#define SBM_FOLDER   5
#define SBM_REMOVE   6
#define SBM_UP       7
#define SBM_DOWN     8
#define SBM_WINTRAY  9
#define SBM_SHOW     10
#define SBM_PROPERTIES 11
#define SBM_CONTROL 12
#define SBM_WX_REF  13
#define SBM_WX_UNIT 14
#define SBM_WX_CITY 300
#define SBM_CLK_STYLE 320

static const wchar_t *const WX_CITIES[] = { L"Redmond", L"Seattle", L"Beijing", L"Shanghai", L"Shenzhen", L"Hong Kong", L"Taipei", L"Tokyo", L"London", L"New York" };
static int g_menu_tile = -1;
static void view_relayout(void);

static void sb_menu_cb(int id, MenuItem *it)
{
    (void)it;
    int t = g_menu_tile;
    if (id >= SBM_CLK_STYLE && id < SBM_CLK_STYLE + 3) {
        g_clock_style = id - SBM_CLK_STYLE;
        reg_set_dword(L"ClockStyle", (DWORD)g_clock_style);
        tiles_repaint_kind(TILE_CLOCK);
        if (g_fly && IsWindowVisible(g_fly)) fly_paint();
        return;
    }
    if (id >= SBM_WX_CITY && id < SBM_WX_CITY + (int)ARRAYSIZE(WX_CITIES)) {
        const wchar_t *c = WX_CITIES[id - SBM_WX_CITY];
        reg_set_str(L"WeatherCity", c);
        if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
        str_copy(g_wx_city, c, 64);
        if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
        tiles_repaint_kind(TILE_WEATHER);
        wx_start_fetch();
        return;
    }
    if (id >= SBM_ADD && id < SBM_ADD + TILE_COUNT) {
        int tile = id - SBM_ADD, at = -1;
        for (int k = 0; k < g_norder; k++) if (g_order[k] == tile) at = k;
        if (at >= 0) { memmove(&g_order[at], &g_order[at + 1], (size_t)(g_norder - at - 1) * sizeof(int)); g_norder--; }
        else {
            /* new tiles go above the notification area, as in the Web Windows Sidebar */
            int pos = g_norder;
            for (int k = 0; k < g_norder; k++) if (g_order[k] == TILE_TRAY) pos = k;
            memmove(&g_order[pos + 1], &g_order[pos], (size_t)(g_norder - pos) * sizeof(int));
            g_order[pos] = tile;
            g_norder++;
        }
        tiles_save_order();
        view_relayout();
        return;
    }
    switch (id) {
    case SBM_ONTOP: cfg.sidebar_top = !cfg.sidebar_top; reg_set_dword(L"SidebarOnTop", cfg.sidebar_top); apply_layout(); break;
    case SBM_CLOSE: sidebar_set_open(FALSE); break;
    case SBM_SHOW: sidebar_set_open(TRUE); break;
    case SBM_CONTROL: open_control(); break;
    case SBM_PROPERTIES: lh_run(L"/properties sidebar"); break;
    case SBM_WX_REF: wx_start_fetch(); tiles_repaint_kind(TILE_WEATHER); break;
    case SBM_WX_UNIT: g_wx_metric = !g_wx_metric; reg_set_dword(L"WeatherMetric", g_wx_metric ? 1 : 0); tiles_repaint_kind(TILE_WEATHER); break;
    case SBM_REFRESH: {
        rss_start_fetch();
        int n = (int)InterlockedCompareExchange(&g_rss_count, 0, 0);
        g_feed_at = (g_feed_at + 2) % (n > 0 ? n : NHEAD);
        tiles_repaint_kind(TILE_FEEDS);
        break;
    }
    case SBM_DATETIME: launch(L"control.exe", L"timedate.cpl"); break;
    case SBM_FOLDER: { launch_explorer(L"pictures"); break; }
    case SBM_WINTRAY: win_taskbar_peek(); break;
    case SBM_REMOVE: case SBM_UP: case SBM_DOWN: {
        int at = -1;
        for (int k = 0; k < g_norder; k++) if (g_order[k] == t) at = k;
        if (at < 0) break;
        if (id == SBM_REMOVE) { memmove(&g_order[at], &g_order[at + 1], (size_t)(g_norder - at - 1) * sizeof(int)); g_norder--; }
        else {
            int to = at + (id == SBM_UP ? -1 : 1);
            if (to < 0 || to >= g_norder) break;
            int tmp = g_order[at]; g_order[at] = g_order[to]; g_order[to] = tmp;
        }
        tiles_save_order();
        view_relayout();
        break;
    }
    }
}

static void sb_menu_common(MenuDef *m)
{
    MenuDef *sub = menu_new(MK_STATIC, FALSE);
    MenuItem *add = menu_add(m, tr(L"Add Tiles"), 0, 0);
    if (add && sub) {
        add->sub = sub;
        for (int t = 0; t < TILE_COUNT; t++) {
            BOOL on = FALSE;
            for (int k = 0; k < g_norder; k++) if (g_order[k] == t) on = TRUE;
            menu_add(sub, tr(TILE_NAME[t]), SBM_ADD + t, on ? MI_CHECK : 0);
        }
        sub->minw = 170;
    }
    menu_sep(m);
    menu_add(m, tr(L"Keep Sidebar on top of other windows"), SBM_ONTOP, cfg.sidebar_top ? MI_CHECK : 0);
    menu_add(m, tr(L"Longhorn Control..."), SBM_CONTROL, 0);
    menu_add(m, tr(L"Show Windows Notification Area"), SBM_WINTRAY, 0);
    menu_sep(m);
    menu_add(m, tr(L"P&roperties"), SBM_PROPERTIES, 0);
    menu_add(m, tr(L"Close Sidebar"), SBM_CLOSE, 0);
}

static void sb_menu(int x, int y, int tile)
{
    static MenuDef *m;
    menu_free(m);
    m = menu_new(MK_STATIC, FALSE);
    if (!m) return;
    m->prefix = TRUE;
    g_menu_tile = tile;
    if (tile >= 0) {
        if (tile == TILE_CLOCK) {
            menu_add(m, tr(L"Adjust Date/Time"), SBM_DATETIME, 0);
            MenuDef *csub = menu_new(MK_STATIC, FALSE);
            MenuItem *ci = menu_add(m, tr(L"Clock Style"), 0, 0);
            if (ci && csub) {
                ci->sub = csub;
                static const wchar_t *const CSTYLES[3] = { L"4074 Blue Groove", L"Jade Pearl Silver", L"Dark Glass Slate" };
                for (int i = 0; i < 3; i++)
                    menu_add(csub, tr(CSTYLES[i]), SBM_CLK_STYLE + i, g_clock_style == i ? MI_CHECK : 0);
                csub->minw = 150;
            }
        }
        if (tile == TILE_SLIDES) menu_add(m, tr(L"Open Pictures"), SBM_FOLDER, 0);
        if (tile == TILE_FEEDS) menu_add(m, tr(L"Refresh"), SBM_REFRESH, 0);
        if (tile == TILE_WEATHER) {
            menu_add(m, tr(L"Refresh Weather"), SBM_WX_REF, 0);
            menu_add(m, tr(g_wx_metric ? L"Switch to °F" : L"Switch to °C"), SBM_WX_UNIT, 0);
            MenuDef *csub = menu_new(MK_STATIC, FALSE);
            MenuItem *ci = menu_add(m, tr(L"City"), 0, 0);
            if (ci && csub) {
                ci->sub = csub;
                for (int i = 0; i < (int)ARRAYSIZE(WX_CITIES); i++)
                    menu_add(csub, WX_CITIES[i], SBM_WX_CITY + i, !_wcsicmp(g_wx_city, WX_CITIES[i]) ? MI_CHECK : 0);
                csub->minw = 120;
            }
        }
        if (tile == TILE_CLOCK || tile == TILE_SLIDES || tile == TILE_FEEDS || tile == TILE_WEATHER) menu_sep(m);
        int at = -1;
        for (int k = 0; k < g_norder; k++) if (g_order[k] == tile) at = k;
        menu_add(m, tr(L"Remove Tile"), SBM_REMOVE, 0);
        menu_add(m, tr(L"Move Up"), SBM_UP, at <= 0 ? MI_DISABLED : 0);
        menu_add(m, tr(L"Move Down"), SBM_DOWN, at < 0 || at >= g_norder - 1 ? MI_DISABLED : 0);
        menu_sep(m);
    }
    sb_menu_common(m);
    m->minw = 150;
    menu_show(m, x, y, FALSE, sb_menu_cb, g_sb);
}

/* ---------------------------------------------------------------------------------------------------- actions */
static void view_click(View *v, int code)
{
    switch (code) {
    case SBH_MENU: {
        RECT r = view_box(v, SBH_MENU);
        sb_menu(v->x + r.right - S(150), v->y + r.bottom, -1);
        break;
    }
    case SBH_FEED: case SBH_FEED + 1: {
        wchar_t link[320] = L"";
        if (InterlockedCompareExchange(&g_rss_count, 0, 0) > 0) {
            if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
            int rcnt = (int)InterlockedCompareExchange(&g_rss_count, 0, 0);
            if (rcnt > 0) str_copy(link, g_rss_link[(g_feed_at + code - SBH_FEED) % rcnt], 320);
            if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
        }
        if (link[0]) { launch(link, NULL); break; }
        const wchar_t *head = HEADLINES[(g_feed_at + code - SBH_FEED) % NHEAD][0];
        wchar_t esc[300], url[400];
        DWORD n = 300;
        if (UrlEscapeW(head, esc, &n, URL_ESCAPE_SEGMENT_ONLY | URL_ESCAPE_PERCENT) != S_OK) str_copy(esc, L"Longhorn", 300);
        _snwprintf(url, 400, L"https://learn.microsoft.com/search/?terms=%s", esc);
        launch(url, NULL);
        break;
    }
    case SBH_PIN: launch_explorer(L"shell:Contacts"); break;
    case SBH_SEARCH: search_show(v); break;
    case SBH_BUBBLE: win_notifications(); break;
    case SBH_BUBBLE + 1: { const wchar_t *t[] = { L"outlookmail:", L"ms-outlook:", L"mailto:" }; launch_any(t, 3); break; }
    case SBH_TRAY: { const wchar_t *t[] = { L"msedge.exe", L"microsoft-edge:" }; wchar_t exe[MAX_PATH]; DWORD n = MAX_PATH;
        if (!g_demo && AssocQueryStringW(0, ASSOCSTR_EXECUTABLE, L"http", L"open", exe, &n) == S_OK && file_exists(exe) && launch(exe, NULL)) break;
        launch_any(t, 2); break; }
    case SBH_TRAY + 1: show_desktop(); break;
    case SBH_SLIDE_PREV: case SBH_SLIDE_NEXT: {
        if (g_nslides > 1) {
            int step = (code == SBH_SLIDE_PREV) ? -1 : 1;
            g_slide_next = (g_slide_at + step + g_nslides) % g_nslides;
            g_slide_mix = 0;
            g_slide_t0 = GetTickCount();
            if (g_sb) SetTimer(g_sb, T_ANIM, 30, NULL);
            tiles_repaint_kind(TILE_SLIDES);
        }
        break;
    }
    case SBH_SLIDE_PLAY:
        g_slide_paused = !g_slide_paused;
        tiles_repaint_kind(TILE_SLIDES);
        break;
    case SBH_PERF: launch(L"taskmgr.exe", NULL); break;
    case SBH_WEATHER: wx_start_fetch(); tiles_repaint_kind(TILE_WEATHER); break;
    case SBH_MEDIA: case SBH_MEDIA + 1: case SBH_MEDIA + 2: {
        if (!g_demo) {
            static const WORD MVK[3] = { VK_MEDIA_PREV_TRACK, VK_MEDIA_PLAY_PAUSE, VK_MEDIA_NEXT_TRACK };
            INPUT in[2];
            memset(in, 0, sizeof(in));
            in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = MVK[code - SBH_MEDIA];
            in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = MVK[code - SBH_MEDIA]; in[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, in, sizeof(INPUT));
        }
        g_media_tick = 0;
        media_scan();
        tiles_repaint_kind(TILE_MEDIA);
        break;
    }
    case SBH_NOTES: note_show(v); break;
    default:
        if (code >= SBH_ICON && code < SBH_MEDIA) {
            RECT r = view_box(v, code);
            tray_activate(code-SBH_ICON, v->x + (r.left+r.right)/2, v->y + r.top);
        }
        break;
    }
}

static void view_dblclick(View *v, int code)
{
    (void)v;
    if (code == SBH_CLOCK) { fly_close(); launch(L"control.exe", L"timedate.cpl"); }
    else if (code == SBH_SLIDE) { launch_explorer(L"pictures"); }
    else if (code == SBH_PERF) launch(L"taskmgr.exe", NULL);
}

static const wchar_t *view_tip(int code)
{
    static wchar_t buf[300];
    switch (code) {
    case SBH_FEED: case SBH_FEED + 1: {
        if (InterlockedCompareExchange(&g_rss_count, 0, 0) > 0) {
            buf[0] = 0;
            if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
            int rcnt = (int)InterlockedCompareExchange(&g_rss_count, 0, 0);
            if (rcnt > 0) str_copy(buf, g_rss_title[(g_feed_at + code - SBH_FEED) % rcnt], 300);
            if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
            if (buf[0]) return buf;
        }
        return HEADLINES[(g_feed_at + code - SBH_FEED) % NHEAD][1];
    }
    case SBH_CLOCK: {
        SYSTEMTIME st;
        GetLocalTime(&st);
        GetDateFormatEx(ui_zh ? L"zh-CN" : LOCALE_NAME_USER_DEFAULT, DATE_LONGDATE, &st, NULL, buf, 300, NULL);
        return buf;
    }
    case SBH_SLIDE_PREV: return tr(L"Previous Slide");
    case SBH_SLIDE_PLAY: return tr(g_slide_paused ? L"Resume Slide Show" : L"Pause Slide Show");
    case SBH_SLIDE_NEXT: return tr(L"Next Slide");
    case SBH_BUBBLE: return tr(L"Notifications\nClick to see your Windows notifications.");
    case SBH_BUBBLE + 1: return tr(L"E-mail\nClick to open your mail.");
    case SBH_TRAY: return tr(L"Launch Internet Browser");
    case SBH_TRAY + 1: return tr(L"Show Desktop");
    case SBH_PERF:
        _snwprintf(buf, 300, L"CPU: %d%% | RAM: %d%%\n%s", g_cpu_pct, g_ram_pct, tr(L"Click to open Task Manager"));
        return buf;
    case SBH_WEATHER: {
        int tc = 22;
        wchar_t city[64] = L"Redmond", desc[64] = L"Partly Sunny";
        if (g_rss_cs_init) EnterCriticalSection(&g_rss_cs);
        tc = g_wx_temp_c; str_copy(city, g_wx_city, 64); str_copy(desc, g_wx_desc, 64);
        if (g_rss_cs_init) LeaveCriticalSection(&g_rss_cs);
        int disp = g_wx_metric ? tc : (tc * 9 / 5 + 32);
        _snwprintf(buf, 300, L"%s: %d°%s (%s)\n%s", city, disp, g_wx_metric ? L"C" : L"F", tr(desc), tr(L"Click to refresh, right-click for city/unit"));
        return buf;
    }
    case SBH_MEDIA: return tr(L"Previous Track");
    case SBH_MEDIA + 1: return tr(L"Play / Pause");
    case SBH_MEDIA + 2: return tr(L"Next Track");
    case SBH_NOTES: return tr(L"Quick Notes\nClick to edit");
    default:
        if (code >= SBH_ICON && code < SBH_MEDIA) return tray_name(code-SBH_ICON);
    }
    return NULL;
}

/* ---------------------------------------------------------------------------------------------------- windows */
static LRESULT view_proc(View *v, BOOL popup, HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        int tile;
        int hit = view_hit(v, (short)LOWORD(lp), (short)HIWORD(lp), &tile);
        if (hit != v->hot || tile != v->hot_tile) {
            BOOL tile_changed = tile != v->hot_tile;
            v->hot = hit;
            v->hot_tile = tile;
            tip_hide();
            view_paint(v, popup);
            KillTimer(h, T_TIP);
            if (hit >= 0) SetTimer(h, T_TIP, 600, NULL);
            if (!popup && tile_changed) {
                KillTimer(h, T_HOVER);
                if (tile == TILE_CLOCK || tile == TILE_SLIDES) SetTimer(h, T_HOVER, 450, NULL);
            }
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (v->hot >= 0 || v->hot_tile >= 0) { v->hot = -1; v->hot_tile = -1; view_paint(v, popup); }
        KillTimer(h, T_TIP);
        tip_hide();
        if (!popup && g_fly && IsWindowVisible(g_fly)) SetTimer(g_fly, T_HOVER, 350, NULL);
        if (!popup) KillTimer(h, T_HOVER);
        return 0;
    case WM_TIMER:
        if (wp == T_TIP) {
            KillTimer(h, T_TIP);
            const wchar_t *t = view_tip(v->hot);
            if (t && !menus_open()) {
                POINT pt;
                GetCursorPos(&pt);
                tip_show(t, pt.x, pt.y, FALSE);
            }
        } else if (wp == T_HOVER) {
            KillTimer(h, T_HOVER);
            if (v->hot_tile == TILE_CLOCK || v->hot_tile == TILE_SLIDES) fly_open();
        }
        return 0;
    case WM_LBUTTONUP: {
        int tile;
        int hit = view_hit(v, (short)LOWORD(lp), (short)HIWORD(lp), &tile);
        tip_hide();
        menu_close_all();
        if (hit >= 0 && hit < SBH_TILE) view_click(v, hit);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int tile;
        int hit = view_hit(v, (short)LOWORD(lp), (short)HIWORD(lp), &tile);
        view_dblclick(v, hit);
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (v->hot == SBH_ICON + TR_VOL) { vol_step(GET_WHEEL_DELTA_WPARAM(wp)); return 0; }
        break;
    case WM_RBUTTONUP: {
        int tile;
        int hit = view_hit(v, (short)LOWORD(lp), (short)HIWORD(lp), &tile);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ClientToScreen(h, &pt);
        tip_hide();
        menu_close_all();
        if (hit >= SBH_ICON && hit < SBH_MEDIA) tray_menu(pt.x, pt.y, hit-SBH_ICON);
        else sb_menu(pt.x, pt.y, tile);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static LRESULT CALLBACK sb_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_APPBAR) {
        if (wp == ABN_POSCHANGED && g_tb) SetTimer(g_tb, T_ANIM, 150, NULL);   /* see the taskbar's WM_APPBAR */
        return 0;
    }
    if (msg == WM_APP_WX_DONE) {
        tiles_repaint_kind(TILE_WEATHER);
        return 0;
    }
    if (msg == WM_APP_RSS_DONE) {
        g_feed_fade = 256;
        tiles_repaint_kind(TILE_FEEDS);
        return 0;
    }
    if (msg == WM_TIMER && wp == T_AUTO_REF) {
        wx_start_fetch();
        rss_start_fetch();
        return 0;
    }
    if (msg == WM_TIMER && wp == T_CLOCK) {
        /* the clock, the headlines, performance dials and media title */
        static BOOL auto_ref_init = FALSE;
        if (!auto_ref_init) { auto_ref_init = TRUE; SetTimer(h, T_AUTO_REF, 30 * 60 * 1000, NULL); }
        SYSTEMTIME st;
        GetLocalTime(&st);
        static int last_sec = -1;
        if (st.wSecond != last_sec) {
            last_sec = st.wSecond;
            perf_sample();
            tiles_repaint_kind(TILE_CLOCK);
            tiles_repaint_kind(TILE_PERF);
            if (st.wSecond % 3 == 0) { media_scan(); tiles_repaint_kind(TILE_MEDIA); }
        }
        return 0;
    }
    if (msg == WM_TIMER && wp == T_FEEDS) {
        if (g_feed_out) {
            g_feed_fade -= 40;
            if (g_feed_fade <= 0) {
                int n = (int)InterlockedCompareExchange(&g_rss_count, 0, 0);
                g_feed_fade = 0;
                g_feed_at = (g_feed_at + 2) % (n > 0 ? n : NHEAD);
                g_feed_out = FALSE;
                KillTimer(h, T_FEEDS);
                SetTimer(h, T_FEEDS + 100, 30, NULL);
            }
            tiles_repaint_kind(TILE_FEEDS);
        } else KillTimer(h, T_FEEDS);
        return 0;
    }
    if (msg == WM_TIMER && wp == T_FEEDS + 100) {
        g_feed_fade += 40;
        if (g_feed_fade >= 256) { g_feed_fade = 256; KillTimer(h, T_FEEDS + 100); }
        tiles_repaint_kind(TILE_FEEDS);
        return 0;
    }
    if (msg == WM_TIMER && wp == T_SLIDE) {
        if (!g_slide_paused && g_nslides > 1) { g_slide_next = (g_slide_at + 1) % g_nslides; g_slide_mix = 0; g_slide_t0 = GetTickCount(); SetTimer(h, T_ANIM, 30, NULL); }
        return 0;
    }
    if (msg == WM_TIMER && wp == T_FEEDS + 200) {
        /* the headlines rotate every 15 s with a short fade */
        g_feed_out = TRUE;
        SetTimer(h, T_FEEDS, 30, NULL);
        return 0;
    }
    if (msg == WM_TIMER && wp == T_ANIM) {
        DWORD el = GetTickCount() - g_slide_t0;
        g_slide_mix = (int)(el * 256 / 1200);
        if (g_slide_mix >= 256) { g_slide_at = g_slide_next; g_slide_next = -1; g_slide_mix = 0; KillTimer(h, T_ANIM); }
        tiles_repaint_kind(TILE_SLIDES);
        if (g_fly && IsWindowVisible(g_fly) && g_slide_next < 0) fly_paint();
        return 0;
    }
    return view_proc(&g_sbv, FALSE, h, msg, wp, lp);
}

static LRESULT CALLBACK pop_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ACTIVATE) return 0;
    if (msg == WM_RBUTTONUP) {
        /* the pop-up's menu: show the Sidebar or remove the tile */
        static MenuDef *m;
        menu_free(m);
        m = menu_new(MK_STATIC, FALSE);
        if (!m) return 0;
        g_menu_tile = g_pop_tile;
        menu_add(m, tr(L"Show Sidebar"), SBM_SHOW, MI_BOLD);
        menu_sep(m);
        menu_add(m, tr(L"Remove Tile"), SBM_REMOVE, 0);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ClientToScreen(h, &pt);
        menu_show(m, pt.x, pt.y, FALSE, sb_menu_cb, h);
        return 0;
    }
    return view_proc(&g_popv, TRUE, h, msg, wp, lp);
}

/* a tile above its cell of the taskbar strip (the Sidebar is closed) */
static void pop_close(void)
{
    if (g_popv.h && IsWindowVisible(g_popv.h)) ShowWindow(g_popv.h, SW_HIDE);
    g_pop_tile = -1;
}

static void tiles_pop(int cell)
{
    static const int CELL_TILE[] = { TILE_FEEDS, TILE_CONTACTS, TILE_CLOCK, TILE_SLIDES, TILE_SEARCH, TILE_MSG };
    if (cell < 0 || cell > 5 || !g_popv.h) return;
    int tile = CELL_TILE[cell];
    BOOL same = g_pop_tile == tile && IsWindowVisible(g_popv.h);
    pop_close();
    if (same) return;
    g_pop_tile = tile;
    g_popv.list[0] = tile;
    g_popv.n = 1;
    g_popv.topbar = FALSE;
    g_popv.w = SB_W;
    g_popv.hgt = S(TILE_H[tile]);
    int cx = g_tb_x + g_strip.left + cell * S(32) + S(32);
    g_popv.x = cx - g_popv.w;
    if (g_popv.x + g_popv.w > g_scr_w - S(2)) g_popv.x = g_scr_w - S(2) - g_popv.w;
    if (g_popv.x < S(2)) g_popv.x = S(2);
    g_popv.y = g_tb_y - S(3) - g_popv.hgt;
    g_popv.hot = g_popv.hot_tile = -1;
    view_layout(&g_popv);
    SetWindowPos(g_popv.h, HWND_TOPMOST, g_popv.x, g_popv.y, g_popv.w, g_popv.hgt, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    view_paint(&g_popv, TRUE);
}

/* ---------------------------------------------------------------------------------------------------- open / close */
static void view_relayout(void)
{
    g_sbv.n = g_norder;
    for (int k = 0; k < g_norder; k++) g_sbv.list[k] = g_order[k];
    /* Keep the tray reachable on short screens without rewriting the user's tile order. */
    for (int t = 0; t < g_sbv.n; t++) {
        if (g_sbv.list[t] != TILE_TRAY) continue;
        int total = S(18);
        for (int k = 0; k <= t; k++) total += S(TILE_H[g_sbv.list[k]]);
        if (total > g_sbv.hgt) {
            memmove(g_sbv.list+1, g_sbv.list, (size_t)t * sizeof(int));
            g_sbv.list[0] = TILE_TRAY;
        }
        break;
    }
    g_sbv.topbar = TRUE;
    view_layout(&g_sbv);
    sidebar_paint();
}

static void reload_slides(void)
{
    if (g_sb) KillTimer(g_sb,T_ANIM);
    g_slide_next=-1;
    g_slide_mix=0;
    for (int i=0;i<12;i++) { img_free(&g_month_img[i]); g_month_tried[i]=FALSE; }
    for (int i=0;i<g_nslides;i++) img_free(&g_slides[i]);
    g_nslides = 0;
    wchar_t custom_dir[MAX_PATH] = L"";
    reg_str(L"SidebarSlidesFolder", custom_dir, MAX_PATH, L"");
    if (custom_dir[0]) {
        wchar_t files[24][MAX_PATH];
        int n = pack_pictures(custom_dir, files, 24, FALSE);
        for (int i = 0; i < n && g_nslides < 24; i++)
            if (pack_image(files[i], 320, 192, &g_slides[g_nslides])) g_nslides++;
    }
    if (!g_nslides) for (int i=0;i<pack.ns && g_nslides < 24;i++)
        if (pack_image(pack.slides[i],320,192,&g_slides[g_nslides])) g_nslides++;
    if (!g_nslides) for (int i = 1; i <= 20 && g_nslides < 24; i++) {
        wchar_t n[16];
        _snwprintf(n, 16, L"slide%02d", i);
        if (img_load(n, &g_slides[g_nslides])) g_nslides++;
    }
    g_slide_at = g_nslides ? (int)(GetTickCount() / 1000 % g_nslides) : 0;
    if (g_fly && IsWindowVisible(g_fly)) fly_paint();
}

static void tiles_init(void)
{
    if (!g_rss_cs_init) { InitializeCriticalSection(&g_rss_cs); g_rss_cs_init = TRUE; }
    g_clock_style = (int)reg_dword(L"ClockStyle", 0);
    if (g_clock_style < 0 || g_clock_style > 2) g_clock_style = 0;
    tiles_load_order();
    perf_sample();
    reg_str(L"SidebarNote", g_note_text, 512, L"");
    rss_start_fetch();
    wx_start_fetch();
    img_load(L"bubble1", &g_bubble1);
    img_load(L"bubble2", &g_bubble2);
    static const wchar_t *const TRAY[] = { L"t-ie", L"t-showdesk", L"t-net", L"t-vol", L"t-security", NULL };
    for (int i = 0; i < 6; i++) if (TRAY[i]) img_load(TRAY[i], &g_tray_img[i]);
    for (int k = 0; k < 9; k++) img_load(CELL_ICON[k], &g_cell_img[k]);
    reload_slides();
    g_feed_at = (int)(GetTickCount() / 7000 % 4) * 2;
}

static void sidebar_destroy(void)
{
    InterlockedExchange(&g_sb_closing, 1);
    if (g_note_wnd && IsWindow(g_note_wnd)) { DestroyWindow(g_note_wnd); g_note_wnd = NULL; g_note_edit = NULL; }
    if (g_note_br) { DeleteObject(g_note_br); g_note_br = NULL; }
    if (g_rss_cs_init && !InterlockedCompareExchange(&g_rss_busy, 0, 0) && !InterlockedCompareExchange(&g_wx_busy, 0, 0)) {
        DeleteCriticalSection(&g_rss_cs);
        g_rss_cs_init = FALSE;
    }
}

static void sidebar_set_open(BOOL on)
{
    if (on == g_sidebar_on && (!on || (g_sb && IsWindowVisible(g_sb)))) return;
    g_sidebar_on = on;
    cfg.sidebar = on;
    reg_set_dword(L"Sidebar", on);
    pop_close();
    fly_close();
    apply_layout();
    play_sound(on ? L"sidebar-open" : L"sidebar-close", FALSE);
}
