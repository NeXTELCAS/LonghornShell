/*
 * pack_builder.h - Pure-C Custom Theme Pack ZIP Builder (uncompressed STORE ZIP with IEEE CRC32).
 * Scans a local folder (structured or flat) and creates a standard LonghornShell theme pack ZIP
 * with wallpapers/, sidebar/, calendar/, icons/, sounds/ — zero external tools required.
 * Part of LonghornShell.exe; included by main.c.
 */
#pragma once

static uint32_t pb_crc32(const uint8_t *buf, size_t len)
{
    static uint32_t tab[256];
    static BOOL init;
    if (!init) {
        init = TRUE;
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            tab[i] = c;
        }
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) crc = tab[(crc ^ buf[i]) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

typedef struct {
    char name[260];
    uint32_t crc, size, offset;
} PbEntry;

typedef struct {
    HANDLE f;
    PbEntry *ents;
    int n, cap;
    uint32_t pos;
} PbZip;

static BOOL pb_write(PbZip *z, const void *data, DWORD len)
{
    DWORD wr = 0;
    if (!WriteFile(z->f, data, len, &wr, NULL) || wr != len) return FALSE;
    z->pos += len;
    return TRUE;
}

static void pb_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void pb_u32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static BOOL pb_add_file(PbZip *z, const wchar_t *disk_path, const char *zip_name)
{
    HANDLE in = CreateFileW(disk_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (in == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(in, &sz) || sz.QuadPart > 64 * 1024 * 1024) { CloseHandle(in); return FALSE; }
    uint32_t len = (uint32_t)sz.QuadPart;
    if ((uint64_t)z->pos + 30u + strlen(zip_name) + len > 0x70000000ull) { CloseHandle(in); return FALSE; }
    uint8_t *buf = len ? (uint8_t *)malloc(len) : NULL;
    if (len && !buf) { CloseHandle(in); return FALSE; }
    DWORD rd = 0;
    if (len && (!ReadFile(in, buf, len, &rd, NULL) || rd != len)) { free(buf); CloseHandle(in); return FALSE; }
    CloseHandle(in);

    uint32_t crc = pb_crc32(buf, len);
    uint16_t nlen = (uint16_t)strlen(zip_name);
    uint32_t off = z->pos;

    uint8_t lfh[30] = {0};
    pb_u32(lfh + 0, 0x04034B50u);
    pb_u16(lfh + 4, 20);
    pb_u16(lfh + 6, 0x0800); /* UTF-8 */
    pb_u16(lfh + 8, 0);      /* STORE */
    pb_u32(lfh + 14, crc);
    pb_u32(lfh + 18, len);
    pb_u32(lfh + 22, len);
    pb_u16(lfh + 26, nlen);
    BOOL ok = pb_write(z, lfh, 30) && pb_write(z, zip_name, nlen) && (!len || pb_write(z, buf, len));
    free(buf);
    if (!ok) return FALSE;

    if (z->n >= z->cap) {
        int nc = z->cap ? z->cap * 2 : 64;
        PbEntry *ne = (PbEntry *)realloc(z->ents, (size_t)nc * sizeof(PbEntry));
        if (!ne) return FALSE;
        z->ents = ne;
        z->cap = nc;
    }
    PbEntry *e = &z->ents[z->n++];
    strncpy(e->name, zip_name, 259);
    e->name[259] = 0;
    e->crc = crc;
    e->size = len;
    e->offset = off;
    return TRUE;
}

static BOOL pb_finish(PbZip *z)
{
    uint32_t cd_start = z->pos;
    for (int i = 0; i < z->n; i++) {
        PbEntry *e = &z->ents[i];
        uint16_t nlen = (uint16_t)strlen(e->name);
        uint8_t cdh[46] = {0};
        pb_u32(cdh + 0, 0x02014B50u);
        pb_u16(cdh + 4, 20);
        pb_u16(cdh + 6, 20);
        pb_u16(cdh + 8, 0x0800);
        pb_u16(cdh + 10, 0);
        pb_u32(cdh + 16, e->crc);
        pb_u32(cdh + 20, e->size);
        pb_u32(cdh + 24, e->size);
        pb_u16(cdh + 28, nlen);
        pb_u32(cdh + 42, e->offset);
        if (!pb_write(z, cdh, 46) || !pb_write(z, e->name, nlen)) return FALSE;
    }
    uint32_t cd_size = z->pos - cd_start;
    uint8_t eocd[22] = {0};
    pb_u32(eocd + 0, 0x06054B50u);
    pb_u16(eocd + 8, (uint16_t)z->n);
    pb_u16(eocd + 10, (uint16_t)z->n);
    pb_u32(eocd + 12, cd_size);
    pb_u32(eocd + 16, cd_start);
    return pb_write(z, eocd, 22);
}

static BOOL pb_is_supported(const wchar_t *name)
{
    const wchar_t *ext = PathFindExtensionW(name);
    if (!ext || !*ext) return FALSE;
    return !_wcsicmp(ext, L".png") || !_wcsicmp(ext, L".jpg") || !_wcsicmp(ext, L".jpeg") ||
           !_wcsicmp(ext, L".bmp") || !_wcsicmp(ext, L".webp") || !_wcsicmp(ext, L".wav") ||
           !_wcsicmp(ext, L".ico") || !_wcsicmp(ext, L".cur") || !_wcsicmp(ext, L".ani") ||
           !_wcsicmp(ext, L".txt");
}

static void pb_scan_dir(PbZip *z, const wchar_t *root, const wchar_t *rel, int depth)
{
    if (depth > 4) return;
    wchar_t pat[MAX_PATH];
    if (rel[0]) _snwprintf(pat, MAX_PATH, L"%s\\%s\\*", root, rel);
    else _snwprintf(pat, MAX_PATH, L"%s\\*", root);
    WIN32_FIND_DATAW fd;
    HANDLE ff = FindFirstFileW(pat, &fd);
    if (ff == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        wchar_t sub[MAX_PATH], full[MAX_PATH];
        if (rel[0]) _snwprintf(sub, MAX_PATH, L"%s/%s", rel, fd.cFileName);
        else str_copy(sub, fd.cFileName, MAX_PATH);
        if (rel[0]) _snwprintf(full, MAX_PATH, L"%s\\%s\\%s", root, rel, fd.cFileName);
        else _snwprintf(full, MAX_PATH, L"%s\\%s", root, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            pb_scan_dir(z, root, sub, depth + 1);
        } else if (pb_is_supported(fd.cFileName)) {
            /* If user put loose files at root, route them into standard folders automatically */
            wchar_t zrel[MAX_PATH];
            if (!rel[0]) {
                const wchar_t *ext = PathFindExtensionW(fd.cFileName);
                if (!_wcsicmp(ext, L".wav")) _snwprintf(zrel, MAX_PATH, L"sounds/%s", fd.cFileName);
                else if (!_wcsicmp(ext, L".ico")) _snwprintf(zrel, MAX_PATH, L"icons/%s", fd.cFileName);
                else if (!_wcsicmp(ext, L".cur") || !_wcsicmp(ext, L".ani")) _snwprintf(zrel, MAX_PATH, L"cursors/%s", fd.cFileName);
                else if (!_wcsicmp(ext, L".txt")) str_copy(zrel, fd.cFileName, MAX_PATH);
                else if (!_wcsnicmp(fd.cFileName, L"cal-", 4)) _snwprintf(zrel, MAX_PATH, L"calendar/%s", fd.cFileName);
                else if (!_wcsnicmp(fd.cFileName, L"slide", 5)) _snwprintf(zrel, MAX_PATH, L"sidebar/%s", fd.cFileName);
                else _snwprintf(zrel, MAX_PATH, L"wallpapers/%s", fd.cFileName);
            } else {
                str_copy(zrel, sub, MAX_PATH);
                for (wchar_t *p = zrel; *p; p++) if (*p == L'\\') *p = L'/';
            }
            char u8[260];
            if (WideCharToMultiByte(CP_UTF8, 0, zrel, -1, u8, sizeof(u8), NULL, NULL) > 1) {
                pb_add_file(z, full, u8);
            }
        }
    } while (FindNextFileW(ff, &fd));
    FindClose(ff);
}

static BOOL pack_build_zip_dialog(HWND owner, wchar_t *out_zip, size_t out_n)
{
    BROWSEINFOW bi = {0};
    bi.hwndOwner = owner;
    bi.lpszTitle = ui_zh ? L"\u9009\u62e9\u5305\u542b\u58c1\u7eb8\u3001\u8f6e\u64ad\u56fe\u3001\u56fe\u6807\u6216\u97f3\u6548\u7684\u7d20\u6750\u6587\u4ef6\u5939"
                         : L"Select a folder containing wallpapers, sidebar photos, icons, or sounds";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return FALSE;
    wchar_t src[MAX_PATH] = {0};
    BOOL ok = SHGetPathFromIDListW(pidl, src);
    CoTaskMemFree(pidl);
    if (!ok || !src[0]) return FALSE;

    wchar_t dst[MAX_PATH] = L"Longhorn-Custom-Theme.zip";
    OPENFILENAMEW ofn = { sizeof(ofn) };
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Longhorn Theme Pack (*.zip)\0*.zip\0";
    ofn.lpstrFile = dst;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"zip";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return FALSE;

    PbZip z = {0};
    z.f = CreateFileW(dst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (z.f == INVALID_HANDLE_VALUE) {
        MessageBoxW(owner, ui_zh ? L"\u65e0\u6cd5\u521b\u5efa\u76ee\u6807 ZIP \u6587\u4ef6\u3002" : L"Could not create the output ZIP file.", L"Longhorn Control", MB_ICONERROR);
        return FALSE;
    }
    pb_scan_dir(&z, src, L"", 0);
    BOOL done = z.n > 0 && pb_finish(&z);
    CloseHandle(z.f);
    free(z.ents);
    if (!done) {
        DeleteFileW(dst);
        MessageBoxW(owner, ui_zh ? L"\u6240\u9009\u6587\u4ef6\u5939\u4e2d\u672a\u627e\u5230\u652f\u6301\u7684\u56fe\u7247\u3001\u56fe\u6807\u6216 WAV \u97f3\u6548\u6587\u4ef6\u3002"
                                 : L"No supported image, icon, or WAV sound files were found in that folder.",
                    L"Longhorn Control", MB_ICONWARNING);
        return FALSE;
    }
    if (out_zip && out_n) str_copy(out_zip, dst, out_n);
    wchar_t msg[512];
    _snwprintf(msg, 512, ui_zh ? L"\u5df2\u6210\u529f\u6253\u5305 %d \u4e2a\u7d20\u6750\u6587\u4ef6\u5230\uff1a\n%s\n\n\u662f\u5426\u7acb\u5373\u5e94\u7528\u6b64\u4e3b\u9898\u5305\uff1f"
                               : L"Packed %d theme asset(s) into:\n%s\n\nApply this theme pack now?",
               z.n, dst);
    return MessageBoxW(owner, msg, L"Longhorn Control", MB_YESNO | MB_ICONINFORMATION) == IDYES;
}
