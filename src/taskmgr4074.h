/* --------------------------------------------------------------------------------------------
 * Longhorn Build 4074 Jade "Windows Task Manager" (v0.1.8)
 * Pure user-mode, authentic Build 4074 Jade Task Manager:
 *   Tab 0: Applications (running windows, Running/Not Responding, End Task, Switch To, New Task)
 *   Tab 1: Processes    (live CreateToolhelp32Snapshot + Working Set memory, End Process)
 *   Tab 2: Performance  (classic black CRT #00FF00 oscilloscope CPU & Memory history + LED bars)
 * -------------------------------------------------------------------------------------------- */
#include <tlhelp32.h>

typedef struct {
    DWORD cb;
    DWORD PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
} TM_PROC_MEM;

typedef BOOL (WINAPI *PFN_GetProcMem)(HANDLE, TM_PROC_MEM *, DWORD);

typedef struct {
    DWORD pid;
    DWORD threads;
    SIZE_T mem_kb;
    wchar_t name[64];
} TmProc;

typedef struct {
    HWND h;
    BOOL hung;
    wchar_t title[128];
} TmApp;

#define TM_MAX_PROCS 256
#define TM_MAX_APPS  64
#define TM_HIST_N    60

static HWND g_tm_wnd;
static Frame g_tm_f;
static Canvas g_tm_cv;
static int g_tm_tab;        /* 0=Applications, 1=Processes, 2=Performance */
static int g_tm_sel = -1;
static int g_tm_scroll;
static int g_tm_hot = -1, g_tm_down = -1;

static TmApp g_tm_apps[TM_MAX_APPS];
static int g_tm_napps;
static TmProc g_tm_procs[TM_MAX_PROCS];
static int g_tm_nprocs;
static int g_tm_total_threads;

static int g_tm_cpu_hist[TM_HIST_N];
static int g_tm_mem_hist[TM_HIST_N];
static int g_tm_cpu_pct, g_tm_mem_pct;
static ULONGLONG g_tm_mem_total_mb, g_tm_mem_used_mb, g_tm_mem_avail_mb;
static ULONGLONG g_tm_prev_idle, g_tm_prev_kern, g_tm_prev_user;
static BOOL g_tm_cpu_init;

enum {
    TM_HIT_TAB0 = 0, TM_HIT_TAB1, TM_HIT_TAB2,
    TM_HIT_BTN1, TM_HIT_BTN2, TM_HIT_BTN3,
    TM_HIT_WIN_TM,
    TM_HIT_ROW0 = 100
};

static PFN_GetProcMem tm_get_mem_fn(void)
{
    static PFN_GetProcMem fn;
    static BOOL tried;
    if (!tried) {
        tried = TRUE;
        HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
        if (k32) fn = (PFN_GetProcMem)(void *)GetProcAddress(k32, "K32GetProcessMemoryInfo");
        if (!fn) {
            HMODULE ps = LoadLibraryW(L"psapi.dll");
            if (ps) fn = (PFN_GetProcMem)(void *)GetProcAddress(ps, "GetProcessMemoryInfo");
        }
    }
    return fn;
}

static ULONGLONG tm_ft64(FILETIME ft)
{
    return ((ULONGLONG)ft.dwHighDateTime << 32) | (ULONGLONG)ft.dwLowDateTime;
}

static void tm_sample_perf(void)
{
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu)) {
        ULONGLONG idl = tm_ft64(fi), krn = tm_ft64(fk), usr = tm_ft64(fu);
        if (g_tm_cpu_init) {
            ULONGLONG di = idl - g_tm_prev_idle;
            ULONGLONG dt = (krn - g_tm_prev_kern) + (usr - g_tm_prev_user);
            if (dt > 0) {
                int pct = (int)((dt > di ? (dt - di) * 100 : 0) / dt);
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;
                g_tm_cpu_pct = pct;
            }
        }
        g_tm_prev_idle = idl;
        g_tm_prev_kern = krn;
        g_tm_prev_user = usr;
        g_tm_cpu_init = TRUE;
    }

    MEMORYSTATUSEX ms;
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        g_tm_mem_pct = (int)ms.dwMemoryLoad;
        g_tm_mem_total_mb = ms.ullTotalPhys / (1024ULL * 1024ULL);
        g_tm_mem_avail_mb = ms.ullAvailPhys / (1024ULL * 1024ULL);
        g_tm_mem_used_mb  = (ms.ullTotalPhys > ms.ullAvailPhys) ? ((ms.ullTotalPhys - ms.ullAvailPhys) / (1024ULL * 1024ULL)) : 0;
    }

    memmove(&g_tm_cpu_hist[0], &g_tm_cpu_hist[1], (TM_HIST_N - 1) * sizeof(int));
    g_tm_cpu_hist[TM_HIST_N - 1] = g_tm_cpu_pct;
    memmove(&g_tm_mem_hist[0], &g_tm_mem_hist[1], (TM_HIST_N - 1) * sizeof(int));
    g_tm_mem_hist[TM_HIST_N - 1] = g_tm_mem_pct;
}

static int tm_proc_cmp(const void *a, const void *b)
{
    const TmProc *pa = (const TmProc *)a, *pb = (const TmProc *)b;
    if (pb->mem_kb != pa->mem_kb) return (pb->mem_kb > pa->mem_kb) ? 1 : -1;
    return _wcsicmp(pa->name, pb->name);
}

static void tm_refresh(void)
{
    /* 1. Applications from g_tasks */
    g_tm_napps = 0;
    for (int i = 0; i < g_ntasks && g_tm_napps < TM_MAX_APPS; i++) {
        HWND h = g_tasks[i].h;
        if (!h || !IsWindow(h) || h == g_tm_wnd) continue;
        TmApp *a = &g_tm_apps[g_tm_napps++];
        a->h = h;
        a->hung = IsHungAppWindow(h);
        str_copy(a->title, g_tasks[i].title[0] ? g_tasks[i].title : L"(Untitled)", 128);
    }

    /* 2. Processes snapshot */
    g_tm_nprocs = 0;
    g_tm_total_threads = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe;
        pe.dwSize = sizeof(pe);
        PFN_GetProcMem pMem = tm_get_mem_fn();
        if (Process32FirstW(snap, &pe)) {
            do {
                g_tm_total_threads += (int)pe.cntThreads;
                if (g_tm_nprocs < TM_MAX_PROCS) {
                    TmProc *pr = &g_tm_procs[g_tm_nprocs++];
                    pr->pid = pe.th32ProcessID;
                    pr->threads = pe.cntThreads;
                    pr->mem_kb = 0;
                    str_copy(pr->name, pe.szExeFile, 64);
                    if (pMem && pe.th32ProcessID > 4) {
                        HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID);
                        if (hp) {
                            TM_PROC_MEM pm = {0};
                            pm.cb = sizeof(pm);
                            if (pMem(hp, &pm, sizeof(pm))) pr->mem_kb = pm.WorkingSetSize / 1024;
                            CloseHandle(hp);
                        }
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
    if (g_tm_nprocs > 1) qsort(g_tm_procs, (size_t)g_tm_nprocs, sizeof(TmProc), tm_proc_cmp);

    /* 3. Performance metrics */
    tm_sample_perf();

    int cnt = (g_tm_tab == 0) ? g_tm_napps : (g_tm_tab == 1 ? g_tm_nprocs : 0);
    if (g_tm_sel >= cnt) g_tm_sel = cnt - 1;
}

static RECT tm_tab_rect(int idx)
{
    int top = S(27) + S(10), x = S(14);
    int ws[3] = { S(96), S(86), S(96) };
    for (int i = 0; i < idx; i++) x += ws[i] + S(2);
    RECT r = { x, top, x + ws[idx], top + S(22) };
    return r;
}

static RECT tm_list_rect(void)
{
    int W = g_tm_f.w ? g_tm_f.w : S(460);
    int H = g_tm_f.hgt ? g_tm_f.hgt : S(27) + S(428);
    RECT r = { S(20), S(27) + S(42), W - S(20), H - S(68) };
    return r;
}

static RECT tm_btn_rect(int id)
{
    int W = g_tm_f.w ? g_tm_f.w : S(460);
    int H = g_tm_f.hgt ? g_tm_f.hgt : S(27) + S(428);
    RECT r = { 0, 0, 0, 0 };
    int by = H - S(58);
    if (id == TM_HIT_WIN_TM) {
        r.left = S(20); r.top = by; r.right = r.left + S(148); r.bottom = r.top + S(23);
        return r;
    }
    if (g_tm_tab == 0) {
        if (id == TM_HIT_BTN1) { r.left = W - S(264); r.top = by; r.right = r.left + S(78); r.bottom = r.top + S(23); }
        if (id == TM_HIT_BTN2) { r.left = W - S(180); r.top = by; r.right = r.left + S(78); r.bottom = r.top + S(23); }
        if (id == TM_HIT_BTN3) { r.left = W - S(96);  r.top = by; r.right = r.left + S(76); r.bottom = r.top + S(23); }
    } else if (g_tm_tab == 1) {
        if (id == TM_HIT_BTN1) { r.left = W - S(116); r.top = by; r.right = r.left + S(96); r.bottom = r.top + S(23); }
    }
    return r;
}

static int tm_visible_rows(void)
{
    RECT lr = tm_list_rect();
    int rh = S(20);
    int avail = (lr.bottom - lr.top) - S(22);
    return max(1, avail / rh);
}

static int tm_hit(int x, int y)
{
    for (int i = 0; i < 3; i++) {
        RECT r = tm_tab_rect(i);
        if (pt_in(&r, x, y)) return TM_HIT_TAB0 + i;
    }
    int bids[] = { TM_HIT_BTN1, TM_HIT_BTN2, TM_HIT_BTN3, TM_HIT_WIN_TM };
    for (int i = 0; i < (int)ARRAYSIZE(bids); i++) {
        RECT r = tm_btn_rect(bids[i]);
        if (r.right > r.left && pt_in(&r, x, y)) return bids[i];
    }
    if (g_tm_tab == 0 || g_tm_tab == 1) {
        RECT lr = tm_list_rect();
        int y0 = lr.top + S(22), rh = S(20);
        if (x >= lr.left && x < lr.right && y >= y0 && y < lr.bottom) {
            int idx = g_tm_scroll + (y - y0) / rh;
            int cnt = (g_tm_tab == 0) ? g_tm_napps : g_tm_nprocs;
            if (idx >= 0 && idx < cnt) return TM_HIT_ROW0 + idx;
        }
    }
    return -1;
}

static void tm_draw_btn(Canvas *c, RECT r, const wchar_t *lbl, BOOL hot, BOOL dn, BOOL disabled)
{
    static const Stop norm[] = { { 0, 0xFFFEFEFE }, { 1000, 0xFFE3E7EC } };
    static const Stop hv[]   = { { 0, 0xFFFFFFFF }, { 1000, 0xFFD9E9F8 } };
    static const Stop pr[]   = { { 0, 0xFFD0DFEE }, { 1000, 0xFFE8F1FA } };
    fill_rrect_vgrad(c, r.left, r.top, r.right - r.left, r.bottom - r.top, SF(3),
                     disabled ? norm : (dn ? pr : (hot ? hv : norm)), 2);
    stroke_rrect(c, r.left, r.top, r.right - r.left, r.bottom - r.top, SF(3),
                 disabled ? 0xFFC0C8D0 : (hot ? 0xFF3C7FB1 : 0xFF8E9AA6));
    text_at(c, font(11, FW_NORMAL), lbl, r.left, r.top, r.right - r.left, r.bottom - r.top,
            DT_SINGLELINE | DT_CENTER | DT_VCENTER, disabled ? 0xFF909AA4 : 0xFF1A222A);
}

static void tm_draw_oscilloscope(Canvas *c, int x, int y, int w, int h, const int *hist, int n, uint32_t line_col)
{
    fill_rect(c, x, y, w, h, 0xFF000000);
    int step = max(6, S(12));
    for (int gx = x + step; gx < x + w; gx += step) fill_rect(c, gx, y + 1, 1, h - 2, 0xFF004800);
    for (int gy = y + step; gy < y + h; gy += step) fill_rect(c, x + 1, gy, w - 2, 1, 0xFF004800);
    for (int i = 1; i < n; i++) {
        double x0 = x + 2 + (double)(i - 1) * (w - 4) / (double)(n - 1);
        double x1 = x + 2 + (double)i * (w - 4) / (double)(n - 1);
        double y0 = y + h - 3 - (double)hist[i - 1] * (h - 6) / 100.0;
        double y1 = y + h - 3 - (double)hist[i] * (h - 6) / 100.0;
        draw_line(c, x0, y0, x1, y1, SF(1.4), line_col, TRUE);
    }
    stroke_rrect(c, x, y, w, h, 0, 0xFF5A6A7A);
}

static void tm_draw_meter(Canvas *c, int x, int y, int w, int h, int pct, uint32_t lit_col)
{
    fill_rect(c, x, y, w, h, 0xFF000000);
    int inner_h = h - S(24);
    int segs = max(6, inner_h / S(4));
    int lit = (pct * segs + 50) / 100;
    int bar_w = (w - S(16)) / 2;
    for (int i = 0; i < segs; i++) {
        int sy = y + S(6) + (segs - 1 - i) * (inner_h / segs);
        uint32_t col = (i < lit) ? lit_col : 0xFF003B00;
        fill_rect(c, x + S(6), sy, bar_w, max(1, S(2)), col);
        fill_rect(c, x + S(10) + bar_w, sy, bar_w, max(1, S(2)), col);
    }
    wchar_t ps[16];
    _snwprintf(ps, 16, L"%d%%", pct);
    text_at(c, font(11, FW_BOLD), ps, x, y + h - S(18), w, S(16), DT_SINGLELINE | DT_CENTER | DT_VCENTER, lit_col);
    stroke_rrect(c, x, y, w, h, 0, 0xFF5A6A7A);
}

static void tm_paint(HDC dc)
{
    Frame *f = &g_tm_f;
    int W = f->w, H = f->hgt;
    if (W < 10 || H < 10 || !canvas_make(&g_tm_cv, W, H)) return;
    Canvas *c = &g_tm_cv;
    canvas_clear(c);
    frame_paint(f, c);
    frame_title(f, c, tr(L"Windows Task Manager"), NULL);

    int top = S(27);
    fill_rect(c, S(4), top, W - S(8), H - top - S(4), 0xFFF0F2F5);

    /* Tab sheet body */
    int body_y = top + S(31), body_h = H - body_y - S(28);
    fill_rect(c, S(12), body_y, W - S(24), body_h, 0xFFFCFCFD);
    stroke_rrect(c, S(12), body_y, W - S(24), body_h, 0, 0xFFA4B2C0);

    const wchar_t *tabs[3] = { tr(L"Applications"), tr(L"Processes"), tr(L"Performance") };
    for (int i = 0; i < 3; i++) {
        RECT trc = tm_tab_rect(i);
        BOOL sel = (i == g_tm_tab);
        BOOL hot = (g_tm_hot == TM_HIT_TAB0 + i);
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

    HFONT f11 = font(11, FW_NORMAL), f11b = font(11, FW_BOLD);
    RECT lr = tm_list_rect();

    if (g_tm_tab == 0 || g_tm_tab == 1) {
        fill_rect(c, lr.left, lr.top, lr.right - lr.left, lr.bottom - lr.top, 0xFFFFFFFF);
        static const Stop hdr[] = { { 0, 0xFFF8FAFC }, { 1000, 0xFFDDE5EE } };
        fill_rrect_vgrad(c, lr.left + 1, lr.top + 1, lr.right - lr.left - 2, S(21), 0, hdr, 2);
        fill_rect(c, lr.left + 1, lr.top + S(21), lr.right - lr.left - 2, 1, 0xFFB8C4D0);

        int lw = lr.right - lr.left;
        if (g_tm_tab == 0) {
            text_at(c, f11b, tr(L"Task"), lr.left + S(8), lr.top, lw - S(116), S(21), DT_SINGLELINE | DT_VCENTER, 0xFF1A2530);
            text_at(c, f11b, tr(L"Status"), lr.right - S(104), lr.top, S(96), S(21), DT_SINGLELINE | DT_VCENTER, 0xFF1A2530);
        } else {
            text_at(c, f11b, tr(L"Image Name"), lr.left + S(8), lr.top, lw - S(204), S(21), DT_SINGLELINE | DT_VCENTER, 0xFF1A2530);
            text_at(c, f11b, tr(L"PID"), lr.right - S(192), lr.top, S(54), S(21), DT_SINGLELINE | DT_RIGHT | DT_VCENTER, 0xFF1A2530);
            text_at(c, f11b, tr(L"Threads"), lr.right - S(134), lr.top, S(50), S(21), DT_SINGLELINE | DT_RIGHT | DT_VCENTER, 0xFF1A2530);
            text_at(c, f11b, tr(L"Mem Usage"), lr.right - S(80), lr.top, S(72), S(21), DT_SINGLELINE | DT_RIGHT | DT_VCENTER, 0xFF1A2530);
        }

        int vis = tm_visible_rows();
        int cnt = (g_tm_tab == 0) ? g_tm_napps : g_tm_nprocs;
        int max_sc = max(0, cnt - vis);
        if (g_tm_scroll > max_sc) g_tm_scroll = max_sc;
        if (g_tm_scroll < 0) g_tm_scroll = 0;

        int rh = S(20), y0 = lr.top + S(22);
        for (int r = 0; r < vis && g_tm_scroll + r < cnt; r++) {
            int idx = g_tm_scroll + r;
            int ry = y0 + r * rh;
            BOOL sel = (idx == g_tm_sel);
            BOOL hot = (g_tm_hot == TM_HIT_ROW0 + idx);
            if (sel) fill_rect(c, lr.left + 1, ry, lw - 2, rh, 0xFF3E7CB1);
            else if (hot) fill_rect(c, lr.left + 1, ry, lw - 2, rh, 0xFFEAF3FB);
            else if (r & 1) fill_rect(c, lr.left + 1, ry, lw - 2, rh, 0xFFF7F9FB);
            uint32_t fg = sel ? 0xFFFFFFFF : 0xFF1A222A;
            if (g_tm_tab == 0) {
                TmApp *a = &g_tm_apps[idx];
                text_at(c, f11, a->title, lr.left + S(8), ry, lw - S(116), rh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, fg);
                text_at(c, f11, a->hung ? tr(L"Not Responding") : tr(L"Running"), lr.right - S(104), ry, S(96), rh,
                        DT_SINGLELINE | DT_VCENTER, sel ? 0xFFFFFFFF : (a->hung ? 0xFFC02818 : 0xFF286834));
            } else {
                TmProc *pr = &g_tm_procs[idx];
                wchar_t s_pid[16], s_thr[16], s_mem[24];
                _snwprintf(s_pid, 16, L"%lu", (unsigned long)pr->pid);
                _snwprintf(s_thr, 16, L"%lu", (unsigned long)pr->threads);
                if (pr->mem_kb > 0) _snwprintf(s_mem, 24, L"%llu K", (unsigned long long)pr->mem_kb);
                else str_copy(s_mem, L"--", 24);
                text_at(c, f11, pr->name, lr.left + S(8), ry, lw - S(204), rh, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, fg);
                text_at(c, f11, s_pid, lr.right - S(192), ry, S(54), rh, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, fg);
                text_at(c, f11, s_thr, lr.right - S(134), ry, S(50), rh, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, fg);
                text_at(c, f11, s_mem, lr.right - S(80), ry, S(72), rh, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, fg);
            }
        }
        stroke_rrect(c, lr.left, lr.top, lr.right - lr.left, lr.bottom - lr.top, 0, 0xFF8FA4B8);

        if (g_tm_tab == 0) {
            BOOL has_sel = (g_tm_sel >= 0 && g_tm_sel < g_tm_napps);
            tm_draw_btn(c, tm_btn_rect(TM_HIT_BTN1), tr(L"End Task"),  g_tm_hot == TM_HIT_BTN1, g_tm_down == TM_HIT_BTN1, !has_sel);
            tm_draw_btn(c, tm_btn_rect(TM_HIT_BTN2), tr(L"Switch To"), g_tm_hot == TM_HIT_BTN2, g_tm_down == TM_HIT_BTN2, !has_sel);
            tm_draw_btn(c, tm_btn_rect(TM_HIT_BTN3), tr(L"New Task..."), g_tm_hot == TM_HIT_BTN3, g_tm_down == TM_HIT_BTN3, FALSE);
        } else {
            BOOL has_sel = (g_tm_sel >= 0 && g_tm_sel < g_tm_nprocs);
            tm_draw_btn(c, tm_btn_rect(TM_HIT_BTN1), tr(L"End Process"), g_tm_hot == TM_HIT_BTN1, g_tm_down == TM_HIT_BTN1, !has_sel);
        }
    } else {
        /* Performance tab: authentic Build 4074 black CRT oscilloscope + LED meters */
        int px = S(22), pw = W - S(44);
        int m_w = S(82), g_x = px + m_w + S(12), g_w = pw - m_w - S(12), row_h = S(104);

        /* CPU Row */
        int y1 = top + S(44);
        text_at(c, f11b, tr(L"CPU Usage"), px, y1, m_w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        text_at(c, f11b, tr(L"CPU Usage History"), g_x, y1, g_w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        tm_draw_meter(c, px, y1 + S(18), m_w, row_h - S(18), g_tm_cpu_pct, 0xFF00FF00);
        tm_draw_oscilloscope(c, g_x, y1 + S(18), g_w, row_h - S(18), g_tm_cpu_hist, TM_HIST_N, 0xFF00FF00);

        /* Memory Row */
        int y2 = y1 + row_h + S(10);
        text_at(c, f11b, tr(L"Memory Usage"), px, y2, m_w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        text_at(c, f11b, tr(L"Memory Usage History"), g_x, y2, g_w, S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        tm_draw_meter(c, px, y2 + S(18), m_w, row_h - S(18), g_tm_mem_pct, 0xFF38E890);
        tm_draw_oscilloscope(c, g_x, y2 + S(18), g_w, row_h - S(18), g_tm_mem_hist, TM_HIST_N, 0xFF38E890);

        /* Totals & Physical Memory boxes */
        int y3 = y2 + row_h + S(12), half = (pw - S(12)) / 2, bh = S(76);
        stroke_rrect(c, px, y3, half, bh, SF(3), 0xFFC5CFD9);
        stroke_rrect(c, px + half + S(12), y3, half, bh, SF(3), 0xFFC5CFD9);
        text_at(c, f11b, tr(L"Totals"), px + S(8), y3 + S(4), half - S(16), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);
        text_at(c, f11b, tr(L"Physical Memory (MB)"), px + half + S(20), y3 + S(4), half - S(16), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF24527A);

        wchar_t buf[64];
        _snwprintf(buf, 64, L"%s: %d", tr(L"Processes"), g_tm_nprocs);
        text_at(c, f11, buf, px + S(10), y3 + S(24), half - S(20), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);
        _snwprintf(buf, 64, L"%s: %d", tr(L"Threads"), g_tm_total_threads);
        text_at(c, f11, buf, px + S(10), y3 + S(42), half - S(20), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);
        _snwprintf(buf, 64, L"%s: %d%%", tr(L"CPU Usage"), g_tm_cpu_pct);
        text_at(c, f11, buf, px + S(10), y3 + S(58), half - S(20), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);

        int rx = px + half + S(22);
        _snwprintf(buf, 64, L"%s: %llu MB", tr(L"Total"), (unsigned long long)g_tm_mem_total_mb);
        text_at(c, f11, buf, rx, y3 + S(24), half - S(20), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);
        _snwprintf(buf, 64, L"%s: %llu MB", tr(L"Available"), (unsigned long long)g_tm_mem_avail_mb);
        text_at(c, f11, buf, rx, y3 + S(42), half - S(20), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);
        _snwprintf(buf, 64, L"%s: %llu MB", tr(L"In Use"), (unsigned long long)g_tm_mem_used_mb);
        text_at(c, f11, buf, rx, y3 + S(58), half - S(20), S(16), DT_SINGLELINE | DT_VCENTER, 0xFF1A222A);
    }

    tm_draw_btn(c, tm_btn_rect(TM_HIT_WIN_TM), tr(L"Windows Task Manager..."), g_tm_hot == TM_HIT_WIN_TM, g_tm_down == TM_HIT_WIN_TM, FALSE);

    /* Classic Build 4074 bottom status bar */
    int sy = H - S(24);
    fill_rect(c, S(4), sy, W - S(8), S(20), 0xFFE6EBF0);
    fill_rect(c, S(4), sy, W - S(8), 1, 0xFFB8C4D0);
    wchar_t sb[128];
    _snwprintf(sb, 128, L"%s: %d   |   %s: %d%%   |   %s: %d%%",
               tr(L"Processes"), g_tm_nprocs, tr(L"CPU Usage"), g_tm_cpu_pct, tr(L"Memory"), g_tm_mem_pct);
    text_at(c, f11, sb, S(12), sy, W - S(24), S(20), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF22303E);

    frame_present(f, dc, c);
}

static void tm_exec(int id)
{
    if (id >= TM_HIT_TAB0 && id <= TM_HIT_TAB2) {
        g_tm_tab = id - TM_HIT_TAB0;
        g_tm_sel = -1;
        g_tm_scroll = 0;
        return;
    }
    if (id == TM_HIT_WIN_TM) { launch(L"taskmgr.exe", NULL); return; }
    if (id >= TM_HIT_ROW0) { g_tm_sel = id - TM_HIT_ROW0; return; }
    if (g_tm_tab == 0) {
        if (id == TM_HIT_BTN3) { run4074_open(); return; }
        if (g_tm_sel < 0 || g_tm_sel >= g_tm_napps) return;
        HWND th = g_tm_apps[g_tm_sel].h;
        if (!th || !IsWindow(th)) return;
        if (id == TM_HIT_BTN1) { PostMessageW(th, WM_SYSCOMMAND, SC_CLOSE, 0); }
        else if (id == TM_HIT_BTN2) {
            if (IsIconic(th)) ShowWindow(th, SW_RESTORE);
            force_foreground(th);
        }
    } else if (g_tm_tab == 1 && id == TM_HIT_BTN1) {
        if (g_tm_sel < 0 || g_tm_sel >= g_tm_nprocs) return;
        TmProc *pr = &g_tm_procs[g_tm_sel];
        wchar_t msg[256];
        _snwprintf(msg, 256, tr(L"Do you want to end process \"%s\" (PID %lu)?"), pr->name, (unsigned long)pr->pid);
        if (MessageBoxW(g_tm_wnd, msg, tr(L"Windows Task Manager"), MB_YESNO | MB_ICONWARNING) == IDYES) {
            HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pr->pid);
            if (hp) { TerminateProcess(hp, 1); CloseHandle(hp); tm_refresh(); }
        }
    }
}

static LRESULT CALLBACK tm_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_NCPAINT: return 0;
    case WM_NCCALCSIZE: return frame_nccalcsize(h, wp, lp);
    case WM_NCHITTEST: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &p);
        BOOL on = (tm_hit(p.x, p.y) >= 0) || frame_cap_hit(&g_tm_f, p.x, p.y);
        return frame_hit(&g_tm_f, p.x, p.y, on);
    }
    case WM_NCACTIVATE:
        g_tm_f.active = wp != 0;
        InvalidateRect(h, NULL, FALSE);
        return DefWindowProcW(h, msg, wp, -1);
    case WM_SIZE:
        frame_resized(&g_tm_f);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_TIMER:
        if (wp == 1) { tm_refresh(); InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        tm_paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_tm_f, msg, x, y)) return 0;
        int hit = tm_hit(x, y);
        if (hit != g_tm_hot) { g_tm_hot = hit; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        frame_mouse(&g_tm_f, msg, 0, 0);
        if (g_tm_hot >= 0) { g_tm_hot = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_MOUSEWHEEL: {
        if (g_tm_tab == 0 || g_tm_tab == 1) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            g_tm_scroll -= (d > 0 ? 3 : -3);
            if (g_tm_scroll < 0) g_tm_scroll = 0;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int hit = tm_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (g_tm_tab == 0 && hit >= TM_HIT_ROW0) {
            g_tm_sel = hit - TM_HIT_ROW0;
            tm_exec(TM_HIT_BTN2);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_tm_f, msg, x, y)) return 0;
        int hit = tm_hit(x, y);
        if (hit >= 0) { g_tm_down = hit; SetCapture(h); InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (frame_mouse(&g_tm_f, msg, x, y)) return 0;
        if (g_tm_down >= 0) {
            int was = g_tm_down;
            g_tm_down = -1;
            if (GetCapture() == h) ReleaseCapture();
            if (tm_hit(x, y) == was) tm_exec(was);
            if (IsWindow(h)) InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        frame_mouse(&g_tm_f, WM_CAPTURECHANGED, 0, 0);
        if (g_tm_down >= 0) { g_tm_down = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        if (wp == VK_TAB) { g_tm_tab = (g_tm_tab + 1) % 3; g_tm_sel = -1; g_tm_scroll = 0; InvalidateRect(h, NULL, FALSE); return 0; }
        if (wp == VK_F5) { tm_refresh(); InvalidateRect(h, NULL, FALSE); return 0; }
        return 0;
    case WM_NCRBUTTONUP:
        if (wp == HTCAPTION) { frame_sysmenu(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
        break;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        KillTimer(h, 1);
        canvas_free(&g_tm_cv);
        g_tm_wnd = NULL;
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void taskmgr4074_open(void)
{
    if (g_tm_wnd && IsWindow(g_tm_wnd)) {
        ShowWindow(g_tm_wnd, SW_RESTORE);
        force_foreground(g_tm_wnd);
        return;
    }
    static BOOL reg;
    if (!reg) {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = tm_proc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = L"LonghornTaskMgr4074";
        wc.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
        wc.hIconSm = wc.hIcon;
        RegisterClassExW(&wc);
        reg = TRUE;
    }
    g_tm_tab = 0;
    g_tm_sel = -1;
    g_tm_scroll = 0;
    g_tm_hot = g_tm_down = -1;
    tm_refresh();

    memset(&g_tm_f, 0, sizeof(g_tm_f));
    g_tm_f.top = 27;
    g_tm_f.dialog = TRUE;
    g_tm_f.no_max = TRUE;

    int w = S(460), hgt = S(27) + S(428);
    RECT wa = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    POINT cur;
    MONITORINFO mi = { sizeof(mi) };
    if (GetCursorPos(&cur) && GetMonitorInfoW(MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - hgt) / 3;
    if (y < wa.top + S(12)) y = wa.top + S(12);

    g_tm_wnd = CreateWindowExW(WS_EX_APPWINDOW, L"LonghornTaskMgr4074", tr(L"Windows Task Manager"),
                               JADE_DIALOG_STYLE, x, y, w, hgt, NULL, NULL, g_inst, NULL);
    if (!g_tm_wnd) return;
    g_tm_f.h = g_tm_wnd;
    frame_attach(&g_tm_f);
    frame_resized(&g_tm_f);
    frame_show(g_tm_wnd, SW_SHOW);
    force_foreground(g_tm_wnd);
    SetTimer(g_tm_wnd, 1, 1000, NULL);
}
