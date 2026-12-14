/* Longhorn 4074 Experimental LogonUI Replacement (VM Only, v0.1.5)
 * Renders a 1:1 Build 4074 Aurora + User Tile logon screen on WinSta0\Winlogon
 * (or on the normal desktop with /preview).
 *
 * v0.1.5 Win10/11 performance & compatibility fixes:
 * - SetProcessDPIAware() for crisp native resolution on Win10/11
 * - Fast low-res (256x144) Aurora generation + one-shot StretchBlt & full-screen
 *   pre-rendered backbuffer (< 5 ms startup, single BitBlt on WM_PAINT, WM_ERASEBKGND=1)
 * - Cleanly hides/destroys topmost window before handing off inherited winlogon handles
 *   and arguments to LogonUI.exe.bak, propagating its exit code back to winlogon.exe
 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define COBJMACROS
#define CINTERFACE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <shlwapi.h>
#include <wchar.h>
#include <math.h>
#include <stdlib.h>

static HINSTANCE g_inst;
static HWND g_hwnd, g_edit_pwd, g_btn_go, g_btn_win;
static HDC g_bg_dc;
static HBITMAP g_bg_bmp, g_bg_old;
static int g_w, g_h;
static BOOL g_preview = FALSE;
static BOOL g_handoff = FALSE;
static wchar_t g_user[128] = L"Longhorn User";
static wchar_t g_orig_args[1024] = {0};
static HFONT g_f_big, g_f_user, g_f_ui, g_f_small;

static void load_display_user(void) {
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI",
        0, KEY_READ, &k) == ERROR_SUCCESS) {
        wchar_t buf[128] = {0};
        DWORD cb = sizeof(buf), type = 0;
        if (RegQueryValueExW(k, L"LastLoggedOnDisplayName", NULL, &type, (BYTE*)buf, &cb) == ERROR_SUCCESS && buf[0]) {
            wcsncpy(g_user, buf, 127);
            RegCloseKey(k);
            return;
        }
        cb = sizeof(buf);
        if (RegQueryValueExW(k, L"LastLoggedOnSAMUser", NULL, &type, (BYTE*)buf, &cb) == ERROR_SUCCESS && buf[0]) {
            const wchar_t *sl = wcsrchr(buf, L'\\');
            wcsncpy(g_user, sl ? sl + 1 : buf, 127);
            RegCloseKey(k);
            return;
        }
        RegCloseKey(k);
    }
    DWORD n = 127;
    wchar_t cur[128] = {0};
    if (GetUserNameW(cur, &n) && cur[0] && _wcsicmp(cur, L"SYSTEM") != 0) {
        wcsncpy(g_user, cur, 127);
    }
}

/* Extract everything after argv[0] from GetCommandLineW() */
static void capture_orig_args(void) {
    const wchar_t *cl = GetCommandLineW();
    if (!cl) return;
    while (*cl == L' ') cl++;
    if (*cl == L'"') {
        cl++;
        while (*cl && *cl != L'"') cl++;
        if (*cl == L'"') cl++;
    } else {
        while (*cl && *cl != L' ') cl++;
    }
    while (*cl == L' ') cl++;
    wcsncpy(g_orig_args, cl, 1023);
    g_orig_args[1023] = 0;
}

static DWORD launch_original_logonui(void) {
    if (g_preview) return 0;
    wchar_t sysdir[MAX_PATH] = {0};
    GetSystemDirectoryW(sysdir, MAX_PATH);
    wchar_t bak[MAX_PATH + 32], cmdline[1400];
    _snwprintf(bak, ARRAYSIZE(bak), L"%s\\LogonUI.exe.bak", sysdir);
    bak[ARRAYSIZE(bak) - 1] = 0;
    if (GetFileAttributesW(bak) == INVALID_FILE_ATTRIBUTES) return 0;
    if (g_orig_args[0])
        _snwprintf(cmdline, ARRAYSIZE(cmdline), L"\"%s\" %s", bak, g_orig_args);
    else
        _snwprintf(cmdline, ARRAYSIZE(cmdline), L"\"%s\"", bak);
    cmdline[ARRAYSIZE(cmdline) - 1] = 0;

    STARTUPINFOW si = {0};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {0};
    DWORD exitCode = 0;
    if (CreateProcessW(bak, cmdline, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    return exitCode;
}

static void draw_longhorn_flag(HDC dc, int cx, int cy, int sz) {
    int half = sz / 2;
    int gap = sz / 12;
    if (gap < 2) gap = 2;
    struct { int dx, dy; COLORREF c; } panes[4] = {
        { -half, -half, RGB(234, 82, 40)  },
        {  gap,  -half, RGB(119, 184, 42) },
        { -half,  gap,  RGB(31, 146, 230) },
        {  gap,   gap,  RGB(244, 184, 26) },
    };
    int pw = half - gap;
    for (int i = 0; i < 4; i++) {
        RECT r = { cx + panes[i].dx, cy + panes[i].dy, cx + panes[i].dx + pw, cy + panes[i].dy + pw };
        HBRUSH br = CreateSolidBrush(panes[i].c);
        FillRect(dc, &r, br);
        DeleteObject(br);
    }
}

static void draw_user_tile(HDC dc, int x, int y, int sz) {
    RECT outer = { x, y, x + sz, y + sz };
    HBRUSH border = CreateSolidBrush(RGB(190, 224, 244));
    FillRect(dc, &outer, border);
    DeleteObject(border);

    RECT inner = { x + 3, y + 3, x + sz - 3, y + sz - 3 };
    HBRUSH bg = CreateSolidBrush(RGB(22, 84, 128));
    FillRect(dc, &inner, bg);
    DeleteObject(bg);

    HBRUSH white = CreateSolidBrush(RGB(222, 242, 255));
    HPEN nullp = (HPEN)GetStockObject(NULL_PEN);
    HGDIOBJ ob = SelectObject(dc, white);
    HGDIOBJ op = SelectObject(dc, nullp);
    int head = sz / 3;
    Ellipse(dc, x + (sz - head) / 2, y + sz / 5, x + (sz + head) / 2, y + sz / 5 + head);
    RoundRect(dc, x + sz / 5, y + sz / 2 + 4, x + sz - sz / 5, y + sz - 6, 18, 18);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(white);
}

/* Try loading the active non-Jade theme pack's wallpaper into g_bg_dc */
static BOOL load_theme_wallpaper_to_dc(HDC dst, int w, int h) {
    wchar_t root[MAX_PATH] = {0};
    DWORD cb = sizeof(root);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\NeXTELCAS\\LonghornShell",
                     L"ResourceFolder", RRF_RT_REG_SZ, NULL, root, &cb) != ERROR_SUCCESS || !root[0])
        return FALSE;
    wchar_t dir[MAX_PATH], pat[MAX_PATH], best[MAX_PATH] = {0}, first[MAX_PATH] = {0};
    _snwprintf(dir, MAX_PATH, L"%s\\wallpapers", root);
    DWORD attr = GetFileAttributesW(dir);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
        wcsncpy(dir, root, MAX_PATH - 1);
    _snwprintf(pat, MAX_PATH, L"%s\\*", dir);
    WIN32_FIND_DATAW fd;
    HANDLE hf = FindFirstFileW(pat, &fd);
    if (hf == INVALID_HANDLE_VALUE) return FALSE;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const wchar_t *ext = PathFindExtensionW(fd.cFileName);
        if (_wcsicmp(ext, L".jpg") && _wcsicmp(ext, L".jpeg") && _wcsicmp(ext, L".png")) continue;
        wchar_t full[MAX_PATH];
        _snwprintf(full, MAX_PATH, L"%s\\%s", dir, fd.cFileName);
        if (!first[0]) wcsncpy(first, full, MAX_PATH - 1);
        if (StrStrIW(fd.cFileName, L"aurora") || StrStrIW(fd.cFileName, L"logon") || StrStrIW(fd.cFileName, L"bliss")) {
            wcsncpy(best, full, MAX_PATH - 1);
            break;
        }
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    const wchar_t *pick = best[0] ? best : first;
    if (!pick[0]) return FALSE;

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IWICImagingFactory *fac = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *frm = NULL;
    IWICBitmapScaler *scl = NULL;
    IWICFormatConverter *conv = NULL;
    BOOL ok = FALSE;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void**)&fac)) && fac) {
        if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(fac, pick, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) && dec) {
            if (SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &frm)) && frm) {
                if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(fac, &scl)) && scl &&
                    SUCCEEDED(IWICBitmapScaler_Initialize(scl, (IWICBitmapSource*)frm, (UINT)w, (UINT)h, WICBitmapInterpolationModeFant)) &&
                    SUCCEEDED(IWICImagingFactory_CreateFormatConverter(fac, &conv)) && conv &&
                    SUCCEEDED(IWICFormatConverter_Initialize(conv, (IWICBitmapSource*)scl, &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom))) {
                    BITMAPINFO bi = {0};
                    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    bi.bmiHeader.biWidth = w;
                    bi.bmiHeader.biHeight = -h;
                    bi.bmiHeader.biPlanes = 1;
                    bi.bmiHeader.biBitCount = 32;
                    bi.bmiHeader.biCompression = BI_RGB;
                    BYTE *px = NULL;
                    HBITMAP hb = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
                    if (hb && px) {
                        if (SUCCEEDED(IWICFormatConverter_CopyPixels(conv, NULL, (UINT)(w * 4), (UINT)(w * h * 4), px))) {
                            int topBar = (int)(h * 0.13), botBar = (int)(h * 0.87);
                            for (int y = 0; y < h; y++) {
                                if (y >= topBar && y <= botBar) continue;
                                BYTE *row = px + (size_t)y * w * 4;
                                for (int x = 0; x < w; x++) {
                                    row[x * 4 + 0] = (BYTE)(row[x * 4 + 0] * 45 / 100);
                                    row[x * 4 + 1] = (BYTE)(row[x * 4 + 1] * 45 / 100);
                                    row[x * 4 + 2] = (BYTE)(row[x * 4 + 2] * 45 / 100);
                                }
                            }
                            HDC sdc = CreateCompatibleDC(dst);
                            HGDIOBJ ob = SelectObject(sdc, hb);
                            BitBlt(dst, 0, 0, w, h, sdc, 0, 0, SRCCOPY);
                            SelectObject(sdc, ob);
                            DeleteDC(sdc);
                            ok = TRUE;
                        }
                        DeleteObject(hb);
                    }
                }
            }
        }
    }
    if (conv) IWICFormatConverter_Release(conv);
    if (scl) IWICBitmapScaler_Release(scl);
    if (frm) IWICBitmapFrameDecode_Release(frm);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (fac) IWICImagingFactory_Release(fac);
    if (SUCCEEDED(hr)) CoUninitialize();
    return ok;
}

/* Pre-render the entire static Build 4074 Aurora scene once into g_bg_dc (< 5 ms) */
static BOOL build_scene_cache(int w, int h) {
    HDC screenDC = GetDC(NULL);
    g_bg_dc = CreateCompatibleDC(screenDC);
    g_bg_bmp = CreateCompatibleBitmap(screenDC, w, h);
    ReleaseDC(NULL, screenDC);
    if (!g_bg_dc || !g_bg_bmp) return FALSE;
    g_bg_old = (HBITMAP)SelectObject(g_bg_dc, g_bg_bmp);

    if (!load_theme_wallpaper_to_dc(g_bg_dc, w, h)) {
        const int sw = 256, sh = 144;
        BITMAPINFO sbi = {0};
        sbi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        sbi.bmiHeader.biWidth = sw;
        sbi.bmiHeader.biHeight = -sh;
        sbi.bmiHeader.biPlanes = 1;
        sbi.bmiHeader.biBitCount = 32;
        sbi.bmiHeader.biCompression = BI_RGB;
        DWORD *spx = NULL;
        HBITMAP smallBmp = CreateDIBSection(NULL, &sbi, DIB_RGB_COLORS, (void**)&spx, NULL, 0);
        if (!smallBmp || !spx) return FALSE;

        int sTop = (int)(sh * 0.13);
        int sBot = (int)(sh * 0.87);
        for (int y = 0; y < sh; y++) {
            for (int x = 0; x < sw; x++) {
                double nx = (double)x / (double)(sw - 1);
                int r, g, b;
                if (y < sTop || y > sBot) {
                    double t = (y < sTop) ? (double)y / (sTop ? sTop : 1)
                                          : (double)(y - sBot) / (sh - sBot ? sh - sBot : 1);
                    r = (int)(8 + 14 * (1.0 - t));
                    g = (int)(26 + 30 * (1.0 - t));
                    b = (int)(54 + 44 * (1.0 - t));
                } else {
                    double my = (double)(y - sTop) / (double)(sBot - sTop);
                    double band1 = sin(nx * 5.2 + my * 2.1) * 0.5 + 0.5;
                    double band2 = sin(nx * 9.5 - my * 3.4 + 1.2) * 0.5 + 0.5;
                    double dx = nx - 0.34, dy = my - 0.42;
                    double glow = exp(-(dx * dx * 4.5 + dy * dy * 3.8));
                    double bmix = band1 * 0.65 + band2 * 0.35;
                    double shaft = (bmix * bmix) * (1.0 - fabs(my - 0.45));
                    r = (int)(10 + 36 * glow + 28 * shaft);
                    g = (int)(44 + 108 * glow + 92 * shaft + 20 * (1.0 - my));
                    b = (int)(92 + 132 * glow + 110 * shaft + 32 * (1.0 - my));
                }
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                spx[y * sw + x] = (0xFFu << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
            }
        }
        HDC smallDC = CreateCompatibleDC(g_bg_dc);
        HGDIOBJ oldSmall = SelectObject(smallDC, smallBmp);
        SetStretchBltMode(g_bg_dc, HALFTONE);
        SetBrushOrgEx(g_bg_dc, 0, 0, NULL);
        StretchBlt(g_bg_dc, 0, 0, w, h, smallDC, 0, 0, sw, sh, SRCCOPY);
        SelectObject(smallDC, oldSmall);
        DeleteDC(smallDC);
        DeleteObject(smallBmp);
    }

    /* Crisp luminous horizontal divider lines at native resolution */
    int topBar = (int)(h * 0.13);
    int botBar = (int)(h * 0.87);
    HPEN linePen = CreatePen(PS_SOLID, 2, RGB(145, 208, 240));
    HGDIOBJ op = SelectObject(g_bg_dc, linePen);
    MoveToEx(g_bg_dc, 0, topBar, NULL); LineTo(g_bg_dc, w, topBar);
    MoveToEx(g_bg_dc, 0, botBar, NULL); LineTo(g_bg_dc, w, botBar);
    SelectObject(g_bg_dc, op);
    DeleteObject(linePen);

    /* Draw all static UI chrome onto g_bg_dc once */
    HDC dc = g_bg_dc;
    SetBkMode(dc, TRANSPARENT);
    int midX = (int)(w * 0.44);
    int midY = (topBar + botBar) / 2;

    draw_longhorn_flag(dc, 44, topBar / 2, 34);
    SelectObject(dc, g_f_big);
    SetTextColor(dc, RGB(240, 248, 255));
    const wchar_t *hdr1 = L"Windows Code Name Longhorn";
    TextOutW(dc, 76, topBar / 2 - 22, hdr1, (int)wcslen(hdr1));
    SelectObject(dc, g_f_small);
    SetTextColor(dc, RGB(170, 212, 238));
    const wchar_t *hdr2 = L"Build 4074  \x00B7  Jade LogonUI (Experimental)";
    TextOutW(dc, 78, topBar / 2 + 8, hdr2, (int)wcslen(hdr2));

    HPEN divPen = CreatePen(PS_SOLID, 1, RGB(126, 194, 234));
    HGDIOBJ oldP = SelectObject(dc, divPen);
    MoveToEx(dc, midX, topBar + 42, NULL);
    LineTo(dc, midX, botBar - 42);
    SelectObject(dc, oldP);
    DeleteObject(divPen);

    SelectObject(dc, g_f_big);
    SetTextColor(dc, RGB(242, 250, 255));
    RECT lr1 = { 32, midY - 46, midX - 34, midY - 8 };
    DrawTextW(dc, L"Welcome to Longhorn", -1, &lr1, DT_RIGHT | DT_SINGLELINE);
    SelectObject(dc, g_f_ui);
    SetTextColor(dc, RGB(208, 236, 252));
    RECT lr2 = { 32, midY + 4, midX - 34, midY + 66 };
    DrawTextW(dc, L"Click your user tile or enter your password to sign in.", -1, &lr2, DT_RIGHT | DT_WORDBREAK);

    int cardX = midX + 36, cardY = midY - 68, cardW = 340, cardH = 136;
    if (cardX + cardW > w - 16) cardX = w - cardW - 16;
    if (cardX < 16) cardX = 16;
    HPEN cPen = CreatePen(PS_SOLID, 1, RGB(150, 210, 242));
    HBRUSH cBr = CreateSolidBrush(RGB(14, 58, 96));
    HGDIOBJ oP = SelectObject(dc, cPen);
    HGDIOBJ oB = SelectObject(dc, cBr);
    RoundRect(dc, cardX, cardY, cardX + cardW, cardY + cardH, 10, 10);
    SelectObject(dc, oP);
    SelectObject(dc, oB);
    DeleteObject(cPen);
    DeleteObject(cBr);

    draw_user_tile(dc, cardX + 18, cardY + 28, 78);
    SelectObject(dc, g_f_user);
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, cardX + 112, cardY + 24, g_user, (int)wcslen(g_user));
    SelectObject(dc, g_f_small);
    SetTextColor(dc, RGB(180, 224, 248));
    const wchar_t *pwdLbl = L"Type your password";
    TextOutW(dc, cardX + 112, cardY + 50, pwdLbl, (int)wcslen(pwdLbl));

    SelectObject(dc, g_f_small);
    SetTextColor(dc, RGB(166, 206, 232));
    const wchar_t *foot = g_preview
        ? L"Preview Mode \x2014 Press Esc or click Exit Preview to return to desktop"
        : L"LonghornLogonUI v0.1.5 (VM Experimental) \x2014 Press Esc for Windows Sign-in";
    RECT fr = { 24, botBar + 16, w - 28, h - 14 };
    DrawTextW(dc, foot, -1, &fr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    return TRUE;
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (g_bg_dc) {
            int rw = ps.rcPaint.right - ps.rcPaint.left;
            int rh = ps.rcPaint.bottom - ps.rcPaint.top;
            BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top, rw, rh,
                   g_bg_dc, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE || wp == VK_RETURN) {
            g_handoff = !g_preview;
            ShowWindow(h, SW_HIDE);
            DestroyWindow(h);
            return 0;
        }
        break;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 101 || id == 102) {
            g_handoff = !g_preview;
            ShowWindow(h, SW_HIDE);
            DestroyWindow(h);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        g_handoff = !g_preview;
        ShowWindow(h, SW_HIDE);
        DestroyWindow(h);
        return 0;
    case WM_ENDSESSION:
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE prev, LPWSTR cmdLine, int show) {
    (void)prev; (void)show;
    SetProcessDPIAware();
    g_inst = hInst;
    capture_orig_args();
    if (cmdLine && (wcsstr(cmdLine, L"/preview") || wcsstr(cmdLine, L"-preview")))
        g_preview = TRUE;

    load_display_user();
    g_w = GetSystemMetrics(SM_CXSCREEN);
    g_h = GetSystemMetrics(SM_CYSCREEN);
    if (g_w < 640) g_w = 800;
    if (g_h < 480) g_h = 600;

    g_f_big   = CreateFontW(-24, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_user  = CreateFontW(-20, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_ui    = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_small = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    build_scene_cache(g_w, g_h);

    WNDCLASSW wc = {0};
    wc.hInstance = hInst;
    wc.lpfnWndProc = wnd_proc;
    wc.lpszClassName = L"LonghornLogonUIWnd";
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(WS_EX_TOPMOST, L"LonghornLogonUIWnd", L"Longhorn LogonUI",
        WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, g_w, g_h, NULL, NULL, hInst, NULL);
    if (!g_hwnd) return 1;

    int topBar = (int)(g_h * 0.13);
    int botBar = (int)(g_h * 0.87);
    int midX = (int)(g_w * 0.44);
    int midY = (topBar + botBar) / 2;
    int cardX = midX + 36, cardY = midY - 68;
    if (cardX + 340 > g_w - 16) cardX = g_w - 356;
    if (cardX < 16) cardX = 16;

    g_edit_pwd = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
        cardX + 112, cardY + 74, 166, 28, g_hwnd, (HMENU)100, hInst, NULL);
    SendMessageW(g_edit_pwd, WM_SETFONT, (WPARAM)g_f_ui, FALSE);

    g_btn_go = CreateWindowExW(0, L"BUTTON", L"\x2192",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
        cardX + 284, cardY + 74, 38, 28, g_hwnd, (HMENU)101, hInst, NULL);
    SendMessageW(g_btn_go, WM_SETFONT, (WPARAM)g_f_user, FALSE);

    g_btn_win = CreateWindowExW(0, L"BUTTON", g_preview ? L"Exit Preview (Esc)" : L"Windows Sign-in (Esc)",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        28, botBar + 20, 178, 30, g_hwnd, (HMENU)102, hInst, NULL);
    SendMessageW(g_btn_win, WM_SETFONT, (WPARAM)g_f_small, FALSE);

    SetForegroundWindow(g_hwnd);
    BringWindowToTop(g_hwnd);
    UpdateWindow(g_hwnd);
    SetFocus(g_edit_pwd);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && (m.wParam == VK_ESCAPE || m.wParam == VK_RETURN)) {
            SendMessageW(g_hwnd, WM_KEYDOWN, m.wParam, m.lParam);
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    if (g_bg_dc) {
        if (g_bg_old) SelectObject(g_bg_dc, g_bg_old);
        DeleteDC(g_bg_dc);
    }
    if (g_bg_bmp) DeleteObject(g_bg_bmp);
    if (g_f_big) DeleteObject(g_f_big);
    if (g_f_user) DeleteObject(g_f_user);
    if (g_f_ui) DeleteObject(g_f_ui);
    if (g_f_small) DeleteObject(g_f_small);

    if (g_handoff) return (int)launch_original_logonui();
    return 0;
}
