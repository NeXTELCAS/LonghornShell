/* Longhorn 4074 Experimental LogonUI Replacement (VM Only, v0.1.8)
 * 1:1 Build 4074 Aurora + Centered Frosted Lavender-Silver Glass Card LogonUI
 * faithfully modeled on assets/reference/longhorn-4074-03.jpg & longhorn-4074-10.jpg:
 *   - Full-screen edge-to-edge Build 4074 purple-violet Aurora (lh-aurora-lht.jpg / procedural)
 *   - Floating frosted-glass Windows flag above the top-center of the card
 *   - Centered translucent lavender-silver glass card with diagonal glass sheen
 *   - Clean white inner box, chrome-beveled silver user tile, password box, glossy green arrow orb
 *   - Bottom glass bezel with centered white shadowed links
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
static HWND g_hwnd, g_edit_pwd, g_btn_go;
static HDC g_bg_dc;
static HBITMAP g_bg_bmp, g_bg_old;
static int g_w, g_h, g_dpi = 96;
static BOOL g_preview = FALSE;
static BOOL g_handoff = FALSE;
static BOOL g_zh = FALSE;
static int g_hot_link = 0; /* 0=none, 1=shutdown, 2=exit */
static BOOL g_track_leave = FALSE;
static RECT g_rc_exit, g_rc_shutdown;
static wchar_t g_user[128] = L"Administrator";
static wchar_t g_orig_args[1024] = {0};
static HFONT g_f_title, g_f_user, g_f_ui, g_f_small, g_f_small_u;

static int DS(int v) { return MulDiv(v, g_dpi, 96); }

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

/* Blend a translucent RGBA rectangle onto a 32bpp BGRA pixel buffer */
static void blend_px_buf(BYTE *px, int w, int h, int x, int y, BYTE r, BYTE g, BYTE b, BYTE a) {
    if (x < 0 || y < 0 || x >= w || y >= h || a == 0) return;
    BYTE *p = px + ((size_t)y * w + x) * 4;
    unsigned ia = 255 - a;
    p[0] = (BYTE)((p[0] * ia + b * a) / 255);
    p[1] = (BYTE)((p[1] * ia + g * a) / 255);
    p[2] = (BYTE)((p[2] * ia + r * a) / 255);
}

/* Draw Build 4074 frosted glass monochrome Windows flag floating above the logon card */
static void draw_4074_glass_flag(BYTE *px, int w, int h, int cx, int cy, int sz) {
    int pw = sz * 44 / 100;
    int ph = sz * 42 / 100;
    int gap = sz / 12;
    if (gap < 2) gap = 2;
    for (int py = -sz; py <= sz; py++) {
        for (int px0 = -sz; px0 <= sz; px0++) {
            /* Gentle wave & perspective tilt like the real 4074 glass flag */
            double fx = (double)px0 - (double)py * 0.16;
            double fy = (double)py + sin((double)px0 * 0.11) * 2.2;
            BOOL in_pane = FALSE;
            int col = 0, row = 0;
            if (fx >= -pw - gap && fx <= -gap && fy >= -ph - gap && fy <= -gap) { in_pane = TRUE; col = 0; row = 0; }
            else if (fx >= gap && fx <= pw + gap && fy >= -ph - gap && fy <= -gap) { in_pane = TRUE; col = 1; row = 0; }
            else if (fx >= -pw - gap && fx <= -gap && fy >= gap && fy <= ph + gap) { in_pane = TRUE; col = 0; row = 1; }
            else if (fx >= gap && fx <= pw + gap && fy >= gap && fy <= ph + gap) { in_pane = TRUE; col = 1; row = 1; }
            if (in_pane) {
                double shade = 0.55 + 0.35 * (1.0 - (fy + ph + gap) / (double)(2 * ph + 2 * gap));
                if (col == 1) shade *= 0.88;
                if (row == 1) shade *= 0.90;
                BYTE v = (BYTE)(min(255, (int)(220 + 35 * shade)));
                BYTE a = (BYTE)(min(240, (int)(160 + 70 * shade)));
                blend_px_buf(px, w, h, cx + px0, cy + py, v, v, (BYTE)min(255, v + 12), a);
            }
        }
    }
}

/* Draw authentic Build 4074 chrome-beveled silver user tile */
static void draw_4074_user_tile(HDC dc, int x, int y, int sz) {
    /* Soft outer shadow + silver chrome bevel */
    HPEN pOuter = CreatePen(PS_SOLID, 1, RGB(154, 162, 174));
    HBRUSH bOuter = CreateSolidBrush(RGB(238, 241, 246));
    HGDIOBJ op = SelectObject(dc, pOuter), ob = SelectObject(dc, bOuter);
    RoundRect(dc, x, y, x + sz, y + sz, 6, 6);
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(pOuter); DeleteObject(bOuter);

    /* Shaded silver-grey interior */
    for (int iy = y + 3; iy < y + sz - 3; iy++) {
        double t = (double)(iy - (y + 3)) / (double)(sz - 6);
        int v = (int)(242 - 36 * t);
        HBRUSH br = CreateSolidBrush(RGB(v, v + 2, min(255, v + 6)));
        RECT r = { x + 3, iy, x + sz - 3, iy + 1 };
        FillRect(dc, &r, br);
        DeleteObject(br);
    }

    /* Classic silver-grey silhouette matching longhorn-4074-03.jpg & 10.jpg */
    HBRUSH sil = CreateSolidBrush(RGB(122, 130, 144));
    HPEN silP = CreatePen(PS_SOLID, 1, RGB(96, 104, 118));
    op = SelectObject(dc, silP); ob = SelectObject(dc, sil);
    int head = sz * 32 / 100;
    Ellipse(dc, x + (sz - head) / 2, y + sz * 18 / 100, x + (sz + head) / 2, y + sz * 18 / 100 + head);
    RoundRect(dc, x + sz * 20 / 100, y + sz * 52 / 100, x + sz - sz * 20 / 100, y + sz - 5, 16, 16);
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(sil); DeleteObject(silP);
}

static void draw_shadow_text(HDC dc, HFONT f, const wchar_t *txt, RECT r, UINT flags, COLORREF col) {
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    RECT sh = r; OffsetRect(&sh, 1, 1);
    SetTextColor(dc, RGB(48, 38, 76));
    DrawTextW(dc, txt, -1, &sh, flags);
    SetTextColor(dc, col);
    DrawTextW(dc, txt, -1, &r, flags);
    SelectObject(dc, of);
}

/* Load active theme pack's Aurora logon wallpaper (prioritizing aurora-4074 / lh-aurora-lht, NEVER Bliss) */
static BOOL load_theme_aurora_to_pixels(BYTE *px, int w, int h) {
    wchar_t root[MAX_PATH] = {0};
    DWORD cb = sizeof(root);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\NeXTELCAS\\LonghornShell",
                     L"ResourceFolder", RRF_RT_REG_SZ, NULL, root, &cb) != ERROR_SUCCESS || !root[0])
        return FALSE;
    wchar_t dir[MAX_PATH], pat[MAX_PATH], best1[MAX_PATH] = {0}, best2[MAX_PATH] = {0};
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
        if (!best1[0] && (StrStrIW(fd.cFileName, L"aurora-4074") || StrStrIW(fd.cFileName, L"aurora-lht")))
            wcsncpy(best1, full, MAX_PATH - 1);
        else if (!best2[0] && (StrStrIW(fd.cFileName, L"aurora") || StrStrIW(fd.cFileName, L"logon")))
            wcsncpy(best2, full, MAX_PATH - 1);
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    const wchar_t *pick = best1[0] ? best1 : best2;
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
                    if (SUCCEEDED(IWICFormatConverter_CopyPixels(conv, NULL, (UINT)(w * 4), (UINT)(w * h * 4), px)))
                        ok = TRUE;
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

/* Fallback procedural Build 4074 purple-violet Aurora matching assets/lockscreen/aurora-4074.jpg */
static void render_procedural_4074_aurora(BYTE *px, int w, int h) {
    const int sw = 256, sh = 144;
    DWORD *small = (DWORD*)malloc((size_t)sw * sh * 4);
    if (!small) return;
    for (int y = 0; y < sh; y++) {
        double ny = (double)y / (double)(sh - 1);
        double horiz = exp(-pow((ny - 0.84) * 14.0, 2.0));
        double lower = ny > 0.84 ? exp(-pow((ny - 0.84) * 4.5, 2.0)) : 0.0;
        double baseR = 26.0 + 78.0 * pow(ny, 1.8) + 195.0 * horiz + 75.0 * lower;
        double baseG = 12.0 + 36.0 * pow(ny, 2.1) + 185.0 * horiz + 58.0 * lower;
        double baseB = 96.0 + 96.0 * pow(ny, 1.3) + 170.0 * horiz + 80.0 * lower;
        for (int x = 0; x < sw; x++) {
            double nx = (double)x / (double)(sw - 1);
            double l1 = exp(-pow((nx - (0.095 + 0.025 * ny)) * 34.0, 2.0));
            double l2 = exp(-pow((nx - (0.135 - 0.018 * ny)) * 44.0, 2.0));
            double r1 = exp(-pow((nx - (0.835 + 0.045 * ny)) * 36.0, 2.0));
            double r2 = exp(-pow((nx - (0.945 - 0.035 * ny)) * 28.0, 2.0));
            double beam = (l1 * 0.85 + l2 * 0.65 + r1 * 0.80 + r2 * 0.95) * (0.45 + 0.55 * (1.0 - fabs(ny - 0.52)));
            int r = (int)(baseR + 125.0 * beam + 70.0 * beam * beam);
            int g = (int)(baseG + 195.0 * beam + 60.0 * beam * beam);
            int b = (int)(baseB + 235.0 * beam + 40.0 * beam * beam);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            small[y * sw + x] = (0xFFu << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
        }
    }
    /* True bilinear upscale into px */
    for (int y = 0; y < h; y++) {
        double fy = (h > 1) ? ((double)y * (sh - 1) / (double)(h - 1)) : 0.0;
        int y0 = (int)fy, y1 = (y0 + 1 < sh) ? y0 + 1 : y0;
        double wy = fy - y0, iwy = 1.0 - wy;
        for (int x = 0; x < w; x++) {
            double fx = (w > 1) ? ((double)x * (sw - 1) / (double)(w - 1)) : 0.0;
            int x0 = (int)fx, x1 = (x0 + 1 < sw) ? x0 + 1 : x0;
            double wx = fx - x0, iwx = 1.0 - wx;
            DWORD c00 = small[y0 * sw + x0], c10 = small[y0 * sw + x1];
            DWORD c01 = small[y1 * sw + x0], c11 = small[y1 * sw + x1];
            double w00 = iwx * iwy, w10 = wx * iwy, w01 = iwx * wy, w11 = wx * wy;
            BYTE *p = px + ((size_t)y * w + x) * 4;
            p[0] = (BYTE)((c00 & 0xFF) * w00 + (c10 & 0xFF) * w10 + (c01 & 0xFF) * w01 + (c11 & 0xFF) * w11);
            p[1] = (BYTE)(((c00 >> 8) & 0xFF) * w00 + ((c10 >> 8) & 0xFF) * w10 + ((c01 >> 8) & 0xFF) * w01 + ((c11 >> 8) & 0xFF) * w11);
            p[2] = (BYTE)(((c00 >> 16) & 0xFF) * w00 + ((c10 >> 16) & 0xFF) * w10 + ((c01 >> 16) & 0xFF) * w01 + ((c11 >> 16) & 0xFF) * w11);
            p[3] = 255;
        }
    }
    free(small);
}

static BOOL build_scene_cache(int w, int h) {
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    BYTE *px = NULL;
    HDC screenDC = GetDC(NULL);
    g_bg_dc = CreateCompatibleDC(screenDC);
    g_bg_bmp = CreateDIBSection(screenDC, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    ReleaseDC(NULL, screenDC);
    if (!g_bg_dc || !g_bg_bmp || !px) return FALSE;
    g_bg_old = (HBITMAP)SelectObject(g_bg_dc, g_bg_bmp);

    /* 1. Full-screen edge-to-edge Build 4074 Aurora */
    if (!load_theme_aurora_to_pixels(px, w, h))
        render_procedural_4074_aurora(px, w, h);

    /* 2. Centered frosted lavender-silver translucent glass card (matching longhorn-4074-03.jpg) */
    int cardW = DS(420), cardH = DS(196);
    int cardX = (w - cardW) / 2;
    int cardY = (h - cardH) / 2 + DS(12);

    /* Floating monochrome glass Windows flag centered right above the card */
    draw_4074_glass_flag(px, w, h, w / 2, cardY - DS(34), DS(44));

    /* Soft drop shadow under card */
    int shOff = DS(3), shPad = DS(7);
    for (int y = cardY + shOff; y < cardY + cardH + shPad; y++)
        for (int x = cardX + shOff; x < cardX + cardW + shPad; x++)
            blend_px_buf(px, w, h, x, y, 10, 6, 26, 54);

    /* Translucent frosted lavender-silver glass bezel with diagonal white glass reflection */
    for (int y = cardY; y < cardY + cardH; y++) {
        double fy = (double)(y - cardY) / (double)cardH;
        for (int x = cardX; x < cardX + cardW; x++) {
            double fx = (double)(x - cardX) / (double)cardW;
            double diag = fx * 0.72 + fy * 0.55;
            double sheen = (diag < 0.62) ? (0.28 * (1.0 - diag / 0.62)) : 0.0;
            BYTE r = (BYTE)min(255, (int)(218 + 37 * sheen));
            BYTE g = (BYTE)min(255, (int)(216 + 39 * sheen));
            BYTE b = (BYTE)min(255, (int)(234 + 21 * sheen));
            BYTE a = (BYTE)(176 + (int)(44 * sheen));
            blend_px_buf(px, w, h, x, y, r, g, b, a);
        }
    }

    /* Outer crisp border + inner white glass highlight */
    for (int x = cardX; x < cardX + cardW; x++) {
        blend_px_buf(px, w, h, x, cardY, 255, 255, 255, 210);
        blend_px_buf(px, w, h, x, cardY + cardH - 1, 90, 82, 120, 200);
        blend_px_buf(px, w, h, x, cardY + 1, 255, 255, 255, 130);
    }
    for (int y = cardY; y < cardY + cardH; y++) {
        blend_px_buf(px, w, h, cardX, y, 255, 255, 255, 190);
        blend_px_buf(px, w, h, cardX + cardW - 1, y, 90, 82, 120, 190);
    }

    /* 3. Clean white inner panel (#FFFFFF) matching longhorn-4074-03.jpg & 10.jpg */
    int inX = cardX + DS(18), inY = cardY + DS(34), inW = cardW - DS(36), inH = cardH - DS(64);
    HDC dc = g_bg_dc;
    HPEN inPen = CreatePen(PS_SOLID, 1, RGB(154, 160, 176));
    HBRUSH inBr = CreateSolidBrush(RGB(255, 255, 255));
    HGDIOBJ op = SelectObject(dc, inPen), ob = SelectObject(dc, inBr);
    RoundRect(dc, inX, inY, inX + inW, inY + inH, DS(4), DS(4));
    SelectObject(dc, op); SelectObject(dc, ob);
    DeleteObject(inPen); DeleteObject(inBr);

    /* Top glass bezel centered title */
    RECT tr = { cardX + DS(12), cardY + DS(5), cardX + cardW - DS(12), cardY + DS(31) };
    draw_shadow_text(dc, g_f_title, g_preview ? L"Unlock Computer" : L"Log On to Windows",
                     tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE, RGB(255, 255, 255));

    /* Silver glossy user tile inside white panel */
    int tileSz = DS(60);
    int tileX = inX + DS(34), tileY = inY + (inH - tileSz) / 2;
    draw_4074_user_tile(dc, tileX, tileY, tileSz);

    /* Bold username above password box */
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ of = SelectObject(dc, g_f_user);
    SetTextColor(dc, RGB(24, 30, 42));
    TextOutW(dc, tileX + DS(74), tileY + DS(4), g_user, (int)wcslen(g_user));
    SelectObject(dc, of);

    /* Bottom glass bezel link hit rects (drawn dynamically in WM_PAINT for hover highlight) */
    g_rc_shutdown.left = cardX + DS(86); g_rc_shutdown.top = cardY + cardH - DS(26);
    g_rc_shutdown.right = cardX + DS(196); g_rc_shutdown.bottom = cardY + cardH - DS(4);

    g_rc_exit.left = cardX + DS(224); g_rc_exit.top = cardY + cardH - DS(26);
    g_rc_exit.right = cardX + DS(346); g_rc_exit.bottom = cardY + cardH - DS(4);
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
        if (GetKeyState(VK_CAPITAL) & 1) {
            int cardW = DS(420), cardH = DS(196);
            int cardX = (g_w - cardW) / 2, cardY = (g_h - cardH) / 2 + DS(12);
            RECT cr = { cardX + DS(24), cardY + cardH - DS(48), cardX + cardW - DS(24), cardY + cardH - DS(30) };
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(178, 36, 24));
            HGDIOBJ of = SelectObject(dc, g_f_small);
            DrawTextW(dc, g_zh ? L"\u5927\u5199\u9501\u5b9a (Caps Lock) \u5df2\u5f00\u542f" : L"Caps Lock is on", -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, of);
        }
        draw_shadow_text(dc, g_hot_link == 1 ? g_f_small_u : g_f_small,
                         g_zh ? L"\u5173\u95ed\u8ba1\u7b97\u673a \x25B8" : L"Shut down \x25B8",
                         g_rc_shutdown, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                         g_hot_link == 1 ? RGB(255, 255, 255) : RGB(242, 246, 255));
        draw_shadow_text(dc, g_hot_link == 2 ? g_f_small_u : g_f_small,
                         g_preview ? (g_zh ? L"\u53d6\u6d88 (Esc)" : L"Cancel (Esc)") : (g_zh ? L"Windows \u767b\u5f55" : L"Windows Sign-in"),
                         g_rc_exit, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                         g_hot_link == 2 ? RGB(255, 255, 255) : RGB(242, 246, 255));
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int nl = PtInRect(&g_rc_shutdown, pt) ? 1 : (PtInRect(&g_rc_exit, pt) ? 2 : 0);
        if (!g_track_leave) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
            TrackMouseEvent(&tme);
            g_track_leave = TRUE;
        }
        if (nl != g_hot_link) {
            g_hot_link = nl;
            InvalidateRect(h, &g_rc_shutdown, FALSE);
            InvalidateRect(h, &g_rc_exit, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_track_leave = FALSE;
        if (g_hot_link != 0) {
            g_hot_link = 0;
            InvalidateRect(h, &g_rc_shutdown, FALSE);
            InvalidateRect(h, &g_rc_exit, FALSE);
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && g_hot_link != 0) {
            SetCursor(LoadCursorW(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_DRAWITEM: {
        /* Owner-drawn glossy green circular submit orb matching longhorn-4074-03.jpg */
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
        if (dis && dis->CtlID == 101) {
            HDC dc = dis->hDC;
            RECT r = dis->rcItem;
            HBRUSH wbr = CreateSolidBrush(RGB(255, 255, 255));
            FillRect(dc, &r, wbr);
            DeleteObject(wbr);
            BOOL pressed = (dis->itemState & ODS_SELECTED) != 0;
            HPEN gp = CreatePen(PS_SOLID, 1, RGB(34, 118, 44));
            HBRUSH gb = CreateSolidBrush(pressed ? RGB(36, 132, 48) : RGB(62, 174, 68));
            HGDIOBJ op = SelectObject(dc, gp), ob = SelectObject(dc, gb);
            Ellipse(dc, r.left + 1, r.top + 1, r.right - 1, r.bottom - 1);
            /* Top gloss highlight */
            HBRUSH hl = CreateSolidBrush(RGB(142, 224, 146));
            HPEN np = (HPEN)GetStockObject(NULL_PEN);
            SelectObject(dc, np); SelectObject(dc, hl);
            Ellipse(dc, r.left + 5, r.top + 3, r.right - 5, (r.top + r.bottom) / 2 + 1);
            SelectObject(dc, op); SelectObject(dc, ob);
            DeleteObject(gp); DeleteObject(gb); DeleteObject(hl);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            HGDIOBJ of = SelectObject(dc, g_f_user);
            DrawTextW(dc, L"\x2192", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, of);
            return TRUE;
        }
        break;
    }
    case WM_LBUTTONUP: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        if (PtInRect(&g_rc_exit, pt) || PtInRect(&g_rc_shutdown, pt)) {
            g_handoff = !g_preview;
            ShowWindow(h, SW_HIDE);
            DestroyWindow(h);
            return 0;
        }
        break;
    }
    case WM_KEYDOWN:
        if (wp == VK_CAPITAL) { InvalidateRect(h, NULL, FALSE); return 0; }
        if (wp == VK_ESCAPE || wp == VK_RETURN) {
            g_handoff = !g_preview;
            ShowWindow(h, SW_HIDE);
            DestroyWindow(h);
            return 0;
        }
        break;
    case WM_KEYUP:
        if (wp == VK_CAPITAL) { InvalidateRect(h, NULL, FALSE); return 0; }
        break;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 101) {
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
    g_zh = (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE);
    capture_orig_args();
    if (cmdLine && (wcsstr(cmdLine, L"/preview") || wcsstr(cmdLine, L"-preview")))
        g_preview = TRUE;

    HDC sdc = GetDC(NULL);
    if (sdc) {
        g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
        if (g_dpi < 96) g_dpi = 96;
        ReleaseDC(NULL, sdc);
    }
    load_display_user();
    g_w = GetSystemMetrics(SM_CXSCREEN);
    g_h = GetSystemMetrics(SM_CYSCREEN);
    if (g_w < 640) g_w = 800;
    if (g_h < 480) g_h = 600;

    g_f_title   = CreateFontW(-DS(17), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_user    = CreateFontW(-DS(16), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_ui      = CreateFontW(-DS(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_small   = CreateFontW(-DS(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_f_small_u = CreateFontW(-DS(12), 0, 0, 0, FW_NORMAL, 0, 1, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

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

    int cardW = DS(420), cardH = DS(196);
    int cardX = (g_w - cardW) / 2;
    int cardY = (g_h - cardH) / 2 + DS(12);
    int inX = cardX + DS(18), inY = cardY + DS(34), inH = cardH - DS(64);
    int tileX = inX + DS(34), tileY = inY + (inH - DS(60)) / 2;

    g_edit_pwd = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
        tileX + DS(74), tileY + DS(30), DS(184), DS(24), g_hwnd, (HMENU)100, hInst, NULL);
    SendMessageW(g_edit_pwd, WM_SETFONT, (WPARAM)g_f_ui, FALSE);

    g_btn_go = CreateWindowExW(0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        tileX + DS(264), tileY + DS(28), DS(28), DS(28), g_hwnd, (HMENU)101, hInst, NULL);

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
    if (g_f_title) DeleteObject(g_f_title);
    if (g_f_user) DeleteObject(g_f_user);
    if (g_f_ui) DeleteObject(g_f_ui);
    if (g_f_small) DeleteObject(g_f_small);
    if (g_f_small_u) DeleteObject(g_f_small_u);

    if (g_handoff) return (int)launch_original_logonui();
    return 0;
}
