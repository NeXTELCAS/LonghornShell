/*
 * exdata.c - the shell namespace side of the Longhorn Explorer: folder items read on a worker thread, sorting and
 * grouping, the Folders tree, Windows context menus shown as 4074 menus, and drag and drop.
 * Part of LonghornShell.exe; included by main.c.
 */

/* ---------------------------------------------------------------------------------------------------- GUIDs */
static const PROPERTYKEY PK_ItemTypeText = { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 4 };
static const PROPERTYKEY PK_Size = { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 12 };
static const PROPERTYKEY PK_DateModified = { { 0xB725F130, 0x47EF, 0x101A, { 0xA5, 0xF1, 0x02, 0x60, 0x8C, 0x9E, 0xEB, 0xAC } }, 14 };
static const PROPERTYKEY PK_FreeSpace = { { 0x9B174B35, 0x40FF, 0x11D2, { 0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71 } }, 2 };
static const PROPERTYKEY PK_Capacity = { { 0x9B174B35, 0x40FF, 0x11D2, { 0xA2, 0x7E, 0x00, 0xC0, 0x4F, 0xC3, 0x08, 0x71 } }, 3 };
static const GUID IID_IShellFolder_ = { 0x000214E6, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IShellFolder2_ = { 0x93F2F68C, 0x1D1B, 0x11D3, { 0xA3, 0x0E, 0x00, 0xC0, 0x4F, 0x79, 0xAB, 0xD1 } };
static const GUID IID_IContextMenu_ = { 0x000214E4, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IContextMenu2_ = { 0x000214F4, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IContextMenu3_ = { 0xBCFCE0A0, 0xEC17, 0x11D0, { 0x8D, 0x10, 0x00, 0xA0, 0xC9, 0x0F, 0x27, 0x19 } };
static const GUID IID_IDataObject_ = { 0x0000010E, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IDropTarget_ = { 0x00000122, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IUnknown_ = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID IID_IShellItemImageFactory_ = { 0xBCC18B79, 0xBA16, 0x442F, { 0x80, 0xC4, 0x8A, 0x59, 0xC3, 0x0C, 0x46, 0x3B } };
static const GUID IID_IShellItem_ = { 0x43826D1E, 0xE718, 0x42EE, { 0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE } };
static const GUID CLSID_DragDropHelper_ = { 0x4657278A, 0x411B, 0x11D2, { 0x83, 0x9A, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0xD0 } };
static const GUID IID_IDropTargetHelper_ = { 0x4657278B, 0x411B, 0x11D2, { 0x83, 0x9A, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0xD0 } };
static const GUID FID_Computer = { 0x0AC0837C, 0xBBF8, 0x452A, { 0x85, 0x0D, 0x79, 0xD0, 0x8E, 0x66, 0x7C, 0xA7 } };
static const GUID FID_Documents = { 0xFDD39AD0, 0x238F, 0x46AF, { 0xAD, 0xB4, 0x6C, 0x85, 0x48, 0x03, 0x69, 0xC7 } };
static const GUID FID_Pictures = { 0x33E28130, 0x4E1E, 0x4676, { 0x83, 0x5A, 0x98, 0x39, 0x5C, 0x3B, 0xC3, 0xBB } };
static const GUID FID_Music = { 0x4BD8D571, 0x6D19, 0x48D3, { 0xBE, 0x97, 0x42, 0x22, 0x20, 0x08, 0x0E, 0x43 } };
static const GUID FID_Videos = { 0x18989B1D, 0x99B5, 0x455B, { 0x84, 0x1C, 0xAB, 0x7C, 0x74, 0xE4, 0xDD, 0xFC } };
static const GUID FID_Downloads = { 0x374DE290, 0x123F, 0x4565, { 0x91, 0x64, 0x39, 0xC4, 0x92, 0x5E, 0x46, 0x7B } };
static const GUID FID_Desktop = { 0xB4BFCC3A, 0xDB2C, 0x424C, { 0xB0, 0x29, 0x7F, 0xE9, 0x9A, 0x87, 0xC6, 0x41 } };

/* ---------------------------------------------------------------------------------------------------- pidls */
static PIDLIST_ABSOLUTE pidl_desktop(void)
{
    PIDLIST_ABSOLUTE p = (PIDLIST_ABSOLUTE)CoTaskMemAlloc(sizeof(USHORT));
    if (p) p->mkid.cb = 0;
    return p;
}

static PIDLIST_ABSOLUTE pidl_known(const GUID *id)
{
    PIDLIST_ABSOLUTE p = NULL;
    if (FAILED(SHGetKnownFolderIDList(id, 0, NULL, &p))) p = NULL;
    return p;
}

static PIDLIST_ABSOLUTE pidl_parse(const wchar_t *s)
{
    PIDLIST_ABSOLUTE p = NULL;
    if (!s || !*s) return NULL;
    if (FAILED(SHParseDisplayName(s, NULL, &p, 0, NULL))) p = NULL;
    return p;
}

static BOOL pidl_is_desktop(PCIDLIST_ABSOLUTE p) { return p && p->mkid.cb == 0; }

/* the attributes of an absolute pidl (asked of its parent folder) */
static HRESULT SHGetAttributesFromIDList_(PCIDLIST_ABSOLUTE p, SFGAOF *a)
{
    IShellFolder *parent = NULL;
    PCUITEMID_CHILD last = NULL;
    if (!p) return E_INVALIDARG;
    HRESULT hr = SHBindToParent(p, &IID_IShellFolder_, (void **)&parent, &last);
    if (FAILED(hr) || !parent) return FAILED(hr) ? hr : E_FAIL;
    hr = IShellFolder_GetAttributesOf(parent, 1, &last, a);
    IShellFolder_Release(parent);
    return hr;
}

static void pidl_name(PCIDLIST_ABSOLUTE p, SIGDN how, wchar_t *out, int n)
{
    out[0] = 0;
    PWSTR s = NULL;
    if (p && SUCCEEDED(SHGetNameFromIDList(p, how, &s)) && s) { str_copy(out, s, (size_t)n); CoTaskMemFree(s); }
}

static BOOL pidl_equal(PCIDLIST_ABSOLUTE a, PCIDLIST_ABSOLUTE b)
{
    if (!a || !b) return a == b;
    return ILIsEqual(a, b);
}

/* Resolve places by shell identity, including localized and redirected folders.
   Prepare the cache before starting enumeration. Workers only read it. */
enum Place { PL_PC, PL_CP, PL_NETWORK, PL_BIN, PL_DESK, PL_DOC, PL_MUSIC, PL_PHOTOS,
             PL_FOLDER, PL_SHARED, PL_DISK, PL_DVD, PL_COUNT };
static struct { const GUID *id; int place; wchar_t path[MAX_PATH]; } place_paths[] = {
    { &FID_Desktop, PL_DESK }, { &FID_Documents, PL_DOC }, { &FID_Pictures, PL_PHOTOS },
    { &FID_Music, PL_MUSIC }, { &FID_Videos, PL_FOLDER }, { &FID_Downloads, PL_FOLDER }
};
static Img place_images[PL_COUNT][2];
static HICON place_hicon(int place, int px)
{
    static const SHSTOCKICONID ids[PL_COUNT] = {
        SIID_DESKTOPPC, SIID_APPLICATION, SIID_MYNETWORK, SIID_RECYCLER, SIID_DESKTOPPC,
        SIID_DOCASSOC, SIID_AUDIOFILES, SIID_IMAGEFILES, SIID_FOLDER, SIID_FOLDER,
        SIID_DRIVEFIXED, SIID_DRIVEDVD
    };
    SHSTOCKICONINFO info = { .cbSize=sizeof(info) };
    UINT flags = SHGSI_ICON | (px <= 16 ? SHGSI_SMALLICON : SHGSI_LARGEICON);
    if (FAILED(SHGetStockIconInfo(ids[place], flags, &info))) return NULL;
    return info.hIcon;
}

static void places_init(void)
{
    if (!reg_dword(L"EffectIcons", 1)) return;
    for (int i = 0; i < PL_COUNT; i++) {
        for (int k = 0; k < 2; k++) {
            int px = S(k ? 48 : 16);
            HICON h = place_hicon(i, px);
            if (h) { icon_to_img(h, px, &place_images[i][k]); DestroyIcon(h); }
        }
    }
    for (int i = 0; i < (int)ARRAYSIZE(place_paths); i++) {
        PWSTR s = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(place_paths[i].id, KF_FLAG_DONT_VERIFY, NULL, &s)))
            str_copy(place_paths[i].path, s, MAX_PATH);
        CoTaskMemFree(s);
    }
}

static int place_lookup(PCIDLIST_ABSOLUTE p, SFGAOF attrs, IShellFolder *parent, PCUITEMID_CHILD child)
{
    if (!p || !(attrs & SFGAO_FOLDER) || (attrs & (SFGAO_STREAM | SFGAO_LINK))) return -1;
    if (pidl_is_desktop(p)) return PL_DESK;
    wchar_t s[MAX_PATH];
    if (parent && child) {
        /* Use the already bound parent. Rebinding every drive via
           SHGetNameFromIDList can stall indefinitely on shell providers. */
        STRRET sr;
        if (FAILED(IShellFolder_GetDisplayNameOf(parent, child, SHGDN_FORPARSING, &sr)) ||
            FAILED(StrRetToBufW(&sr, child, s, MAX_PATH))) return -1;
    } else pidl_name(p, SIGDN_DESKTOPABSOLUTEPARSING, s, MAX_PATH);
    if (!s[0]) return -1;
    if (!_wcsicmp(s, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}")) return PL_PC;
    if (!_wcsicmp(s, L"::{26EE0668-A00A-44D7-9371-BEB064C98683}") ||
        !_wcsicmp(s, L"::{26EE0668-A00A-44D7-9371-BEB064C98683}\\0") ||
        !_wcsicmp(s, L"::{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0}") ||
        !_wcsicmp(s, L"::{21EC2020-3AEA-1069-A2DD-08002B30309D}")) return PL_CP;
    if (!_wcsicmp(s, L"::{F02C1A0D-BE21-4350-88B0-7367FC96EF3C}")) return PL_NETWORK;
    if (!_wcsicmp(s, L"::{645FF040-5081-101B-9F08-00AA002F954E}")) return PL_BIN;
    if (!_wcsicmp(s, L"::{59031A47-3F72-44A7-89C5-5595FE6B30EE}") ||
        !_wcsicmp(s, L"::{031E4825-7B94-4DC3-B131-E946B44C8DD5}")) return PL_FOLDER;
    if (PathIsRelativeW(s) || s[0] == L':') return -1;
    if (PathIsRootW(s)) {
        if (PathIsUNCW(s)) return PL_NETWORK;
        switch (GetDriveTypeW(s)) {
        case DRIVE_CDROM: return PL_DVD;
        case DRIVE_REMOTE: return PL_NETWORK;
        case DRIVE_FIXED: return PL_DISK;
        default: return -1;
        }
    }
    for (int i = 0; i < (int)ARRAYSIZE(place_paths); i++)
        if (!_wcsicmp(s, place_paths[i].path)) return place_paths[i].place;
    if (!(attrs & SFGAO_FILESYSTEM)) return -1;
    return (attrs & SFGAO_SHARE) ? PL_SHARED : PL_FOLDER;
}

/* Negative indices below -2 are local. -1 means missing and -2 means not queried yet. */
static int place_id(PCIDLIST_ABSOLUTE p, SFGAOF attrs)
{
    return place_lookup(p, attrs, NULL, NULL);
}

static int child_icon(PCIDLIST_ABSOLUTE p, SFGAOF attrs, IShellFolder *sf, PCUITEMID_CHILD child)
{
    int i = place_lookup(p, attrs, sf, child);
    if (i >= 0 && place_images[i][0].px && place_images[i][1].px) return -3 - i;
    return pidl_icon(p, FALSE);
}

static int place_icon(PCIDLIST_ABSOLUTE p, SFGAOF attrs)
{
    return child_icon(p, attrs, NULL, NULL);
}

static Img *place_image(int idx, int px)
{
    if (idx <= -3 && idx > -3 - PL_COUNT) return &place_images[-3 - idx][px > S(16)];
    return sysicon(idx, px);
}

static BOOL is_computer_pidl(PCIDLIST_ABSOLUTE p)
{
    PIDLIST_ABSOLUTE pc = pidl_known(&FID_Computer);
    BOOL match = pc && pidl_equal(p, pc);
    CoTaskMemFree(pc);
    return match;
}

/* the folder object of an absolute pidl (the desktop for the empty one) */
static IShellFolder *folder_of(PCIDLIST_ABSOLUTE p)
{
    IShellFolder *sf = NULL;
    if (!p || pidl_is_desktop(p)) { SHGetDesktopFolder(&sf); return sf; }
    if (FAILED(SHBindToObject(NULL, p, NULL, &IID_IShellFolder_, (void **)&sf))) sf = NULL;
    return sf;
}

/* ---------------------------------------------------------------------------------------------------- items */
typedef struct {
    PITEMID_CHILD pidl;
    wchar_t name[260];
    wchar_t type[80];
    wchar_t sub[96];        /* the tile's second line */
    ULONGLONG size, free, cap;
    FILETIME mtime;
    SFGAOF attrs;
    int icon, group;
    BOOL sel, hide, drive;
    int x, y, w, h;         /* layout, content px */
    Img thumb;
    int thumb_state;        /* 0 not asked, 1 asked, 2 done, 3 none */
} ExItem;

typedef struct {
    ExItem *items;
    int n, cap;
    UINT gen;
    BOOL failed;
    HRESULT hr;
} ExList;

static void exlist_free(ExList *l)
{
    if (!l) return;
    for (int i = 0; i < l->n; i++) { CoTaskMemFree(l->items[i].pidl); img_free(&l->items[i].thumb); }
    free(l->items);
    memset(l, 0, sizeof(*l));
}

static ExItem *exlist_add(ExList *l)
{
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 64;
        ExItem *p = (ExItem *)realloc(l->items, (size_t)cap * sizeof(ExItem));
        if (!p) return NULL;
        l->items = p;
        l->cap = cap;
    }
    ExItem *it = &l->items[l->n++];
    memset(it, 0, sizeof(*it));
    it->icon = -1;
    return it;
}

static void fmt_size(ULONGLONG v, wchar_t *out, int n)
{
    StrFormatByteSizeW((LONGLONG)v, out, (UINT)n);
}

static BOOL var_u64(const VARIANT *v, ULONGLONG *out)
{
    switch (v->vt) {
    case VT_UI8: *out = v->ullVal; return TRUE;
    case VT_I8: *out = (ULONGLONG)v->llVal; return TRUE;
    case VT_UI4: *out = v->ulVal; return TRUE;
    case VT_I4: *out = (ULONGLONG)(LONGLONG)v->lVal; return TRUE;
    }
    return FALSE;
}

/* reads one child: name, attributes, type, size, date, icon; drives get their free space */
static void item_read(IShellFolder *sf, IShellFolder2 *sf2, PCIDLIST_ABSOLUTE parent, ExItem *it, BOOL in_computer)
{
    STRRET sr;
    if (SUCCEEDED(IShellFolder_GetDisplayNameOf(sf, it->pidl, SHGDN_INFOLDER, &sr))) StrRetToBufW(&sr, it->pidl, it->name, 260);
    SFGAOF a = SFGAO_FOLDER | SFGAO_STREAM | SFGAO_LINK | SFGAO_HIDDEN | SFGAO_GHOSTED | SFGAO_FILESYSTEM | SFGAO_CANRENAME |
               SFGAO_CANDELETE | SFGAO_DROPTARGET | SFGAO_BROWSABLE | SFGAO_HASSUBFOLDER | SFGAO_SHARE | SFGAO_REMOVABLE;
    PCUITEMID_CHILD one = it->pidl;
    if (SUCCEEDED(IShellFolder_GetAttributesOf(sf, 1, &one, &a))) it->attrs = a;
    if (sf2) {
        VARIANT v;
        VariantInit(&v);
        if (SUCCEEDED(IShellFolder2_GetDetailsEx(sf2, it->pidl, (const SHCOLUMNID *)&PK_ItemTypeText, &v))) {
            if (v.vt == VT_BSTR && v.bstrVal) str_copy(it->type, v.bstrVal, 80);
            VariantClear(&v);
        }
        if (!(it->attrs & SFGAO_FOLDER) && SUCCEEDED(IShellFolder2_GetDetailsEx(sf2, it->pidl, (const SHCOLUMNID *)&PK_Size, &v))) {
            var_u64(&v, &it->size);
            VariantClear(&v);
        }
        if (SUCCEEDED(IShellFolder2_GetDetailsEx(sf2, it->pidl, (const SHCOLUMNID *)&PK_DateModified, &v))) {
            if (v.vt == VT_DATE) {
                SYSTEMTIME st;
                if (VariantTimeToSystemTime(v.date, &st)) SystemTimeToFileTime(&st, &it->mtime);
            }
            VariantClear(&v);
        }
        if (in_computer) {
            ULONGLONG fr = 0, cap = 0;
            if (SUCCEEDED(IShellFolder2_GetDetailsEx(sf2, it->pidl, (const SHCOLUMNID *)&PK_FreeSpace, &v))) { var_u64(&v, &fr); VariantClear(&v); }
            if (SUCCEEDED(IShellFolder2_GetDetailsEx(sf2, it->pidl, (const SHCOLUMNID *)&PK_Capacity, &v))) { var_u64(&v, &cap); VariantClear(&v); }
            if (cap) {
                wchar_t a1[32], a2[32];
                fmt_size(fr, a1, 32);
                fmt_size(cap, a2, 32);
                _snwprintf(it->sub, 96, L"%s free of %s", a1, a2);
                it->free = fr;
                it->cap = cap;
                it->drive = TRUE;
            }
        }
    }
    if (!it->sub[0]) {
        if (it->type[0]) _snwprintf(it->sub, 96, L"%s", it->type);
    }
    PIDLIST_ABSOLUTE full = ILCombine(parent, it->pidl);
    if (full) { it->icon = child_icon(full, it->attrs, sf, it->pidl); CoTaskMemFree(full); }
}

/* folders whose Windows 11 pages are not folders (Home, Gallery): left out of the Longhorn Explorer */
static BOOL item_skip(IShellFolder *sf, PCUITEMID_CHILD pidl)
{
    STRRET sr;
    wchar_t p[MAX_PATH];
    if (FAILED(IShellFolder_GetDisplayNameOf(sf, pidl, SHGDN_INFOLDER | SHGDN_FORPARSING, &sr))) return FALSE;
    if (FAILED(StrRetToBufW(&sr, pidl, p, MAX_PATH))) return FALSE;
    return StrStrIW(p, L"F874310E-B6B7-47DC-BC84-B9E6B38F5903") || StrStrIW(p, L"E88865EA-0E1C-4E20-9AA6-EDCD0212C87C");
}

typedef struct {
    HWND reply;
    UINT gen;
    PIDLIST_ABSOLUTE pidl;
    BOOL in_computer;
    LONG refs, ready;
    ExList result;
} EnumJob;

/* Dropping the UI reference cancels further work, even if the window is
   already gone when a provider returns. The worker never accesses ExWin. */
static void enum_release(EnumJob *job)
{
    if (job && !InterlockedDecrement(&job->refs)) {
        exlist_free(&job->result);
        CoTaskMemFree(job->pidl);
        free(job);
    }
}

static BOOL enum_active(EnumJob *job)
{
    return InterlockedCompareExchange(&job->refs, 0, 0) == 2;
}

static DWORD WINAPI enum_thread(LPVOID arg)
{
    EnumJob *job = (EnumJob *)arg;
    HRESULT init = OleInitialize(NULL);
    ExList *l = &job->result;
    if (FAILED(init)) l->failed = TRUE;
    else if (enum_active(job)) {
        l->gen = job->gen;
        IShellFolder *sf = folder_of(job->pidl);
        if (!sf) l->failed = TRUE;
        else {
            IShellFolder2 *sf2 = NULL;
            IShellFolder_QueryInterface(sf, &IID_IShellFolder2_, (void **)&sf2);
            SHELLSTATEW ss;
            memset(&ss, 0, sizeof(ss));
            SHGetSetSettings(&ss, SSF_SHOWALLOBJECTS | SSF_SHOWSUPERHIDDEN, FALSE);
            SHCONTF fl = SHCONTF_FOLDERS | SHCONTF_NONFOLDERS | (ss.fShowAllObjects ? SHCONTF_INCLUDEHIDDEN : 0) |
                         (ss.fShowSuperHidden ? SHCONTF_INCLUDESUPERHIDDEN : 0) | SHCONTF_ENABLE_ASYNC;
            IEnumIDList *en = NULL;
            HRESULT hr = IShellFolder_EnumObjects(sf, NULL, fl, &en);
            l->hr = hr;
            if (hr == S_OK && en) {
                PITEMID_CHILD c;
                ULONG got;
                while (enum_active(job) && IEnumIDList_Next(en, 1, &c, &got) == S_OK && got) {
                    if (pidl_is_desktop(job->pidl) && item_skip(sf, c)) { CoTaskMemFree(c); continue; }
                    ExItem *it = exlist_add(l);
                    if (!it) { CoTaskMemFree(c); break; }
                    it->pidl = c;
                    item_read(sf, sf2, job->pidl, it, job->in_computer);
                    if (l->n >= 20000) break;
                }
                IEnumIDList_Release(en);
            } else if (FAILED(hr)) l->failed = TRUE;
            if (sf2) IShellFolder2_Release(sf2);
            IShellFolder_Release(sf);
        }
    }
    InterlockedExchange(&job->ready, 1);
    while (enum_active(job) && !PostMessageW(job->reply, WM_APP + 40, job->gen, 0)
           && GetLastError() == ERROR_NOT_ENOUGH_QUOTA) Sleep(30);
    enum_release(job);
    if (SUCCEEDED(init)) OleUninitialize();
    return 0;
}

static EnumJob *enum_start(HWND reply, UINT gen, PCIDLIST_ABSOLUTE pidl, BOOL in_computer)
{
    EnumJob *job = calloc(1, sizeof(*job));
    if (!job) return NULL;
    job->reply = reply;
    job->gen = gen;
    job->pidl = ILClone(pidl);
    job->in_computer = in_computer;
    job->refs = 2;
    if (!job->pidl || !QueueUserWorkItem(enum_thread, job, WT_EXECUTELONGFUNCTION)) {
        job->refs = 1;
        enum_release(job);
        return NULL;
    }
    return job;
}

/* thumbnails, one worker per batch */
typedef struct { HWND reply; UINT gen; int index; PIDLIST_ABSOLUTE pidl; int px; } ThumbJob;
typedef struct { UINT gen; int index; Img img; BOOL ok; } ThumbDone;

static DWORD WINAPI thumb_thread(LPVOID arg)
{
    ThumbJob *jobs = (ThumbJob *)arg;
    OleInitialize(NULL);
    for (int k = 0; jobs[k].pidl; k++) {
        ThumbDone *d = (ThumbDone *)calloc(1, sizeof(ThumbDone));
        if (!d) break;
        d->gen = jobs[k].gen;
        d->index = jobs[k].index;
        IShellItemImageFactory *f = NULL;
        if (SUCCEEDED(SHCreateItemFromIDList(jobs[k].pidl, &IID_IShellItemImageFactory_, (void **)&f)) && f) {
            SIZE sz = { jobs[k].px, jobs[k].px };
            HBITMAP hb = NULL;
            if (SUCCEEDED(IShellItemImageFactory_GetImage(f, sz, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &hb)) && hb) {
                d->ok = hbitmap_to_img(hb, &d->img, TRUE);
                DeleteObject(hb);
            }
            IShellItemImageFactory_Release(f);
        }
        if (!PostMessageW(jobs[k].reply, WM_APP + 42, 0, (LPARAM)d)) { img_free(&d->img); free(d); }
        CoTaskMemFree(jobs[k].pidl);
    }
    free(jobs);
    OleUninitialize();
    return 0;
}

/* ---------------------------------------------------------------------------------------------------- sorting */
enum { COL_NAME, COL_SIZE, COL_TYPE, COL_DATE, COL_FREE, COL_COUNT };
static int g_sort_col, g_sort_desc;
static IShellFolder *g_sort_sf;

static int item_cmp_sort(const void *pa, const void *pb)
{
    const ExItem *a = (const ExItem *)pa, *b = (const ExItem *)pb;
    BOOL fa = (a->attrs & SFGAO_FOLDER) && !(a->attrs & SFGAO_STREAM), fb = (b->attrs & SFGAO_FOLDER) && !(b->attrs & SFGAO_STREAM);
    if (fa != fb) return fa ? -1 : 1;
    int r = 0;
    switch (g_sort_col) {
    case COL_SIZE: r = a->size < b->size ? -1 : a->size > b->size ? 1 : 0; if (a->drive) r = a->cap < b->cap ? -1 : a->cap > b->cap; break;
    case COL_TYPE: r = _wcsicmp(a->type, b->type); break;
    case COL_DATE: r = CompareFileTime(&a->mtime, &b->mtime); break;
    case COL_FREE: r = a->free < b->free ? -1 : a->free > b->free; break;
    }
    if (!r) {
        if (g_sort_sf) {
            HRESULT hr = IShellFolder_CompareIDs(g_sort_sf, 0, a->pidl, b->pidl);
            if (SUCCEEDED(hr)) r = (short)HRESULT_CODE(hr);
        }
        if (!r) r = StrCmpLogicalW(a->name, b->name);
    }
    return g_sort_desc ? -r : r;
}

/* ---------------------------------------------------------------------------------------------------- tree */
#define WM_EX_TREE (WM_APP + 43)
typedef struct TreeJob TreeJob;
static void tree_release(TreeJob *job);

typedef struct TreeNode {
    TreeJob *pending;
    PIDLIST_ABSOLUTE pidl;
    wchar_t name[200];
    int icon, depth;
    BOOL expanded, loaded, has_kids;
    struct TreeNode *parent, *kids, *next;
} TreeNode;

static TreeNode *tree_node_new(PIDLIST_ABSOLUTE pidl, TreeNode *parent, SFGAOF attrs, IShellFolder *sf, PCUITEMID_CHILD child)
{
    TreeNode *n = (TreeNode *)calloc(1, sizeof(TreeNode));
    if (!n) { CoTaskMemFree(pidl); return NULL; }
    n->pidl = pidl;
    n->parent = parent;
    n->depth = parent ? parent->depth + 1 : 0;
    STRRET sr;
    if (sf && child && SUCCEEDED(IShellFolder_GetDisplayNameOf(sf, child, SHGDN_INFOLDER, &sr)))
        StrRetToBufW(&sr, child, n->name, ARRAYSIZE(n->name));
    if (!n->name[0]) pidl_name(pidl, SIGDN_NORMALDISPLAY, n->name, ARRAYSIZE(n->name));
    n->icon = child_icon(pidl, attrs, sf, child);
    n->has_kids = TRUE;
    return n;
}

static void tree_free(TreeNode *n)
{
    while (n) {
        TreeNode *next = n->next;
        tree_release(n->pending);
        tree_free(n->kids);
        CoTaskMemFree(n->pidl);
        free(n);
        n = next;
    }
}

static int tree_name_cmp(const void *a, const void *b)
{
    const TreeNode *x = *(TreeNode *const *)a, *y = *(TreeNode *const *)b;
    return StrCmpLogicalW(x->name, y->name);
}

/* Enumerate a detached node. No pointers into a live window cross apartments. */
static void tree_load(TreeNode *n)
{
    if (n->loaded) return;
    n->loaded = TRUE;
    IShellFolder *sf = folder_of(n->pidl);
    if (!sf) { n->has_kids = FALSE; return; }
    IEnumIDList *en = NULL;
    TreeNode *list[512];
    int cnt = 0;
    BOOL keep_order = pidl_is_desktop(n->pidl);
    if (IShellFolder_EnumObjects(sf, NULL, SHCONTF_FOLDERS, &en) == S_OK && en) {
        PITEMID_CHILD c;
        ULONG got;
        while (cnt < 512 && IEnumIDList_Next(en, 1, &c, &got) == S_OK && got) {
            SFGAOF a = SFGAO_FOLDER | SFGAO_HASSUBFOLDER | SFGAO_STREAM | SFGAO_HIDDEN | SFGAO_FILESYSTEM | SFGAO_LINK | SFGAO_SHARE;
            PCUITEMID_CHILD one = c;
            IShellFolder_GetAttributesOf(sf, 1, &one, &a);
            BOOL zip = (a & SFGAO_STREAM) != 0;
            if (!(a & SFGAO_FOLDER) || zip || (keep_order && item_skip(sf, c))) { CoTaskMemFree(c); continue; }
            PIDLIST_ABSOLUTE full = ILCombine(n->pidl, c);
            TreeNode *k = full ? tree_node_new(full, n, a, sf, c) : NULL;
            CoTaskMemFree(c);
            if (!k) continue;
            k->has_kids = (a & SFGAO_HASSUBFOLDER) != 0;
            list[cnt++] = k;
        }
        IEnumIDList_Release(en);
    }
    IShellFolder_Release(sf);
    if (!keep_order) qsort(list, (size_t)cnt, sizeof(list[0]), tree_name_cmp);
    TreeNode **tail = &n->kids;
    for (int i = 0; i < cnt; i++) { *tail = list[i]; tail = &list[i]->next; }
    n->has_kids = cnt > 0;
}

/* The UI and worker own one reference each. Only an integer is posted, so
   closing a window, removing a subtree or reusing an HWND cannot leak results
   or transfer them to another node. */
struct TreeJob {
    TreeNode detached;
    LONG refs, ticket, ready;
    HWND reply;
};

static void tree_release(TreeJob *job)
{
    if (job && !InterlockedDecrement(&job->refs)) {
        tree_free(job->detached.kids);
        CoTaskMemFree(job->detached.pidl);
        free(job);
    }
}

static DWORD WINAPI tree_worker(void *arg)
{
    TreeJob *job = arg;
    if (SUCCEEDED(OleInitialize(NULL))) {
        tree_load(&job->detached);
        OleUninitialize();
    }
    InterlockedExchange(&job->ready, 1);
    /* A busy queue can reject notifications. Retry while the UI still owns this job. */
    while (!PostMessageW(job->reply, WM_EX_TREE, (WPARAM)job->ticket, 0)
           && GetLastError() == ERROR_NOT_ENOUGH_QUOTA && InterlockedCompareExchange(&job->refs,0,0) > 1)
        Sleep(30);
    tree_release(job);
    return 0;
}

static void tree_request(HWND reply, TreeNode *n)
{
    static LONG next_ticket;
    if (!n || n->loaded || n->pending) return;
    TreeJob *job = calloc(1, sizeof(*job));
    if (!job) return;
    job->detached.pidl = ILClone(n->pidl);
    if (!job->detached.pidl) { free(job); return; }
    job->detached.depth = n->depth;
    job->reply = reply;
    job->ticket = InterlockedIncrement(&next_ticket);
    job->refs = 2;
    n->pending = job;
    if (!QueueUserWorkItem(tree_worker, job, WT_EXECUTELONGFUNCTION)) {
        n->pending = NULL;
        job->refs = 1;
        tree_release(job);
    }
}

static BOOL tree_receive(TreeNode *root, LONG ticket)
{
    for (TreeNode *n = root; n; n = n->next) {
        TreeJob *job = n->pending;
        if (job && job->ticket == ticket && InterlockedCompareExchange(&job->ready, 0, 0)) {
            n->pending = NULL;
            n->kids = job->detached.kids;
            job->detached.kids = NULL;
            for (TreeNode *child=n->kids; child; child=child->next) child->parent=n;
            n->has_kids = n->kids != NULL;
            n->loaded = TRUE;
            tree_release(job);
            return TRUE;
        }
        if (tree_receive(n->kids, ticket)) return TRUE;
    }
    return FALSE;
}

/* the visible rows, depth first */
static int tree_flatten(TreeNode *n, TreeNode **out, int max, int k)
{
    for (; n && k < max; n = n->next) {
        out[k++] = n;
        if (n->expanded && n->kids) k = tree_flatten(n->kids, out, max, k);
    }
    return k;
}

/* expands the path down to pidl and returns its node (NULL when it is not under the tree) */
static TreeNode *tree_reveal(HWND reply, TreeNode *root, PCIDLIST_ABSOLUTE pidl)
{
    TreeNode *n = root;
    if (!pidl) return NULL;
    for (int guard = 0; n && guard < 64; guard++) {
        if (ILIsEqual(n->pidl, pidl)) return n;
        if (!ILIsParent(n->pidl, pidl, FALSE)) return NULL;
        if (!n->loaded) { tree_request(reply, n); return NULL; }
        TreeNode *k;
        for (k = n->kids; k; k = k->next) if (ILIsEqual(k->pidl, pidl) || ILIsParent(k->pidl, pidl, FALSE)) break;
        if (!k) return NULL;
        n->expanded = TRUE;
        n = k;
    }
    return NULL;
}

/* ---------------------------------------------------------------------------------------------------- context menus */
/* A Windows context menu (IContextMenu) is read into an HMENU and copied into a 4074 MenuDef, submenus included
   (they are filled through IContextMenu2 first: Send to, Open with, New). The chosen id goes back to the IContextMenu. */
#define CM_FIRST 1
#define CM_LAST  0x7FFF
#define CM_OWN   0x8000     /* ids of the Longhorn Explorer's own items */

static IContextMenu *g_cm;
static IContextMenu2 *g_cm2;
static HMENU g_cm_menu;

static void cm_release(void)
{
    if (g_cm2) { IContextMenu2_Release(g_cm2); g_cm2 = NULL; }
    if (g_cm) { IContextMenu_Release(g_cm); g_cm = NULL; }
    if (g_cm_menu) { DestroyMenu(g_cm_menu); g_cm_menu = NULL; }
}

static void hmenu_to_def(HMENU hm, MenuDef *def, int depth)
{
    int n = GetMenuItemCount(hm);
    BOOL last_sep = TRUE;
    for (int i = 0; i < n; i++) {
        wchar_t buf[256];
        MENUITEMINFOW mi;
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING | MIIM_BITMAP;
        mi.dwTypeData = buf;
        mi.cch = 255;
        buf[0] = 0;
        if (!GetMenuItemInfoW(hm, (UINT)i, TRUE, &mi)) continue;
        if (mi.fType & MFT_SEPARATOR) {
            if (!last_sep) { menu_sep(def); last_sep = TRUE; }
            continue;
        }
        if (!buf[0]) continue;
        /* the Longhorn Explorer's own View / Arrange Icons By / Refresh come first: leave out the same items of Windows */
        {
            wchar_t a[256], b[96];
            int k = 0;
            for (const wchar_t *q = buf; *q && k < 255; q++) if (*q != L'&') a[k++] = *q;
            a[k] = 0;
            wchar_t *tab = wcschr(a, L'\t');
            if (tab) *tab = 0;
            BOOL dup = FALSE;
            for (int j = 0; j < def->n && !dup; j++) {
                k = 0;
                for (const wchar_t *q = def->items[j].text; *q && k < 95; q++) if (*q != L'&') b[k++] = *q;
                b[k] = 0;
                if (!_wcsicmp(a, b)) dup = TRUE;
            }
            if (dup) continue;
        }
        int flags = 0;
        if (mi.fState & (MFS_DISABLED | MFS_GRAYED)) flags |= MI_DISABLED;
        if (mi.fState & MFS_DEFAULT) flags |= MI_BOLD;
        if (mi.fState & MFS_CHECKED) flags |= MI_CHECK;
        MenuItem *it = menu_add(def, buf, (int)mi.wID, flags);
        if (!it) break;
        it->icon_tried = TRUE;
        if (mi.hbmpItem && mi.hbmpItem != HBMMENU_CALLBACK && (UINT_PTR)mi.hbmpItem > 11) {
            Img raw;
            if (hbitmap_to_img(mi.hbmpItem, &raw, TRUE)) {
                int px = S(16);
                Canvas t;
                memset(&t, 0, sizeof(t));
                if (canvas_make(&t, px, px)) {
                    canvas_clear(&t);
                    draw_img_at(&t, &raw, 0, 0, px, px, 255);
                    it->icon.px = (uint32_t *)malloc((size_t)px * px * 4);
                    if (it->icon.px) { memcpy(it->icon.px, t.px, (size_t)px * px * 4); it->icon.w = it->icon.h = px; }
                    canvas_free(&t);
                }
                img_free(&raw);
            }
        }
        if (mi.hSubMenu && depth < 4) {
            if (g_cm2) IContextMenu2_HandleMenuMsg(g_cm2, WM_INITMENUPOPUP, (WPARAM)mi.hSubMenu, (LPARAM)i);
            it->sub = menu_new(MK_STATIC, TRUE);
            if (it->sub) {
                hmenu_to_def(mi.hSubMenu, it->sub, depth + 1);
                if (!it->sub->n) menu_add(it->sub, tr(L"(Empty)"), 0, MI_DISABLED);
            }
        }
        last_sep = FALSE;
    }
    while (def->n && (def->items[def->n - 1].flags & MI_SEP)) def->n--;
}

/* the verb of an id from the current context menu ("open", "rename", "delete", ...) */
static BOOL cm_verb(int id, wchar_t *out, int n)
{
    out[0] = 0;
    if (!g_cm || id < CM_FIRST || id > CM_LAST) return FALSE;
    if (FAILED(IContextMenu_GetCommandString(g_cm, (UINT_PTR)(id - CM_FIRST), GCS_VERBW, NULL, (LPSTR)out, (UINT)n))) { out[0] = 0; return FALSE; }
    return out[0] != 0;
}

static void cm_invoke(HWND h, int id, POINT pt)
{
    if (!g_cm) return;
    CMINVOKECOMMANDINFOEX ci;
    memset(&ci, 0, sizeof(ci));
    ci.cbSize = sizeof(ci);
    ci.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE | CMIC_MASK_ASYNCOK;
    if (GetKeyState(VK_CONTROL) < 0) ci.fMask |= CMIC_MASK_CONTROL_DOWN;
    if (GetKeyState(VK_SHIFT) < 0) ci.fMask |= CMIC_MASK_SHIFT_DOWN;
    ci.hwnd = h;
    ci.lpVerb = MAKEINTRESOURCEA(id - CM_FIRST);
    ci.lpVerbW = MAKEINTRESOURCEW(id - CM_FIRST);
    ci.nShow = SW_SHOWNORMAL;
    ci.ptInvoke = pt;
    HRESULT hr = IContextMenu_InvokeCommand(g_cm, (CMINVOKECOMMANDINFO *)&ci);
    if (FAILED(hr)) LOG(L"InvokeCommand %d failed: %08lX", id, (unsigned long)hr);
}

/* invokes a verb by name on a context menu without showing it (cut, copy, paste, delete, properties) */
static BOOL cm_invoke_verb(HWND h, IContextMenu *cm, const char *verb)
{
    if (!cm) return FALSE;
    HMENU hm = CreatePopupMenu();
    IContextMenu_QueryContextMenu(cm, hm, 0, CM_FIRST, CM_LAST, CMF_NORMAL);
    CMINVOKECOMMANDINFOEX ci;
    memset(&ci, 0, sizeof(ci));
    ci.cbSize = sizeof(ci);
    ci.fMask = CMIC_MASK_ASYNCOK;
    ci.hwnd = h;
    ci.lpVerb = verb;
    ci.nShow = SW_SHOWNORMAL;
    HRESULT hr = IContextMenu_InvokeCommand(cm, (CMINVOKECOMMANDINFO *)&ci);
    DestroyMenu(hm);
    return SUCCEEDED(hr);
}

/* the context menu of some children of a folder, or of the folder's background (n == 0) */
static IContextMenu *cm_get(HWND h, IShellFolder *sf, PCUITEMID_CHILD *kids, int n)
{
    IContextMenu *cm = NULL;
    if (!sf) return NULL;
    if (n > 0) IShellFolder_GetUIObjectOf(sf, h, (UINT)n, kids, &IID_IContextMenu_, NULL, (void **)&cm);
    else IShellFolder_CreateViewObject(sf, h, &IID_IContextMenu_, (void **)&cm);
    return cm;
}

/* fills def with the Windows items of cm (which becomes the current context menu) */
static BOOL cm_fill(IContextMenu *cm, MenuDef *def, UINT flags)
{
    cm_release();
    if (!cm) return FALSE;
    g_cm = cm;
    IContextMenu_QueryInterface(cm, &IID_IContextMenu2_, (void **)&g_cm2);
    g_cm_menu = CreatePopupMenu();
    if (FAILED(IContextMenu_QueryContextMenu(cm, g_cm_menu, 0, CM_FIRST, CM_LAST, flags))) return FALSE;
    hmenu_to_def(g_cm_menu, def, 0);
    return TRUE;
}

/* ---------------------------------------------------------------------------------------------------- drag and drop */
/* The window is a drop target: what is dropped goes to the folder under the pointer (a folder item) or to the folder
   shown; the folder's own IDropTarget does the work (copy, move, link, its menu for a right-button drag). */
typedef struct ExDrop {
    IDropTargetVtbl *lpVtbl;
    LONG refs;
    HWND h;
    IDataObject *data;
    IDropTarget *cur;           /* the folder's drop target the pointer is over */
    int cur_item;               /* the item it belongs to (-1: the folder itself) */
    IDropTargetHelper *helper;
    DWORD keys;
} ExDrop;

/* implemented by explorer.c: which item (or -1) is under a screen point, and the drop target for it */
static IDropTarget *ex_drop_target_at(HWND h, POINTL pt, int *item);
static void ex_drop_highlight(HWND h, int item);

static HRESULT STDMETHODCALLTYPE xd_qi(IDropTarget *t, REFIID r, void **out)
{
    if (IsEqualIID(r, &IID_IUnknown_) || IsEqualIID(r, &IID_IDropTarget_)) { *out = t; IDropTarget_AddRef(t); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE xd_addref(IDropTarget *t) { return (ULONG)InterlockedIncrement(&((ExDrop *)t)->refs); }
static ULONG STDMETHODCALLTYPE xd_release(IDropTarget *t)
{
    ExDrop *d = (ExDrop *)t;
    LONG r = InterlockedDecrement(&d->refs);
    if (!r) {
        if (d->helper) IDropTargetHelper_Release(d->helper);
        free(d);
    }
    return (ULONG)r;
}

static void xd_switch(ExDrop *d, POINTL pt, DWORD keys, DWORD *effect)
{
    int item = -1;
    IDropTarget *nt = ex_drop_target_at(d->h, pt, &item);
    if (nt && d->cur && item == d->cur_item) {
        IDropTarget_Release(nt);
        IDropTarget_DragOver(d->cur, keys, pt, effect);
        return;
    }
    if (d->cur) { IDropTarget_DragLeave(d->cur); IDropTarget_Release(d->cur); d->cur = NULL; }
    d->cur = nt;
    d->cur_item = item;
    ex_drop_highlight(d->h, item);
    if (d->cur) {
        DWORD e = *effect;
        if (FAILED(IDropTarget_DragEnter(d->cur, d->data, keys, pt, &e))) e = DROPEFFECT_NONE;
        *effect = e;
    } else *effect = DROPEFFECT_NONE;
}

static HRESULT STDMETHODCALLTYPE xd_enter(IDropTarget *t, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect)
{
    ExDrop *d = (ExDrop *)t;
    d->data = data;
    IDataObject_AddRef(data);
    d->cur = NULL;
    d->cur_item = -2;
    d->keys = keys;
    POINT p = { pt.x, pt.y };
    if (d->helper) IDropTargetHelper_DragEnter(d->helper, d->h, data, &p, *effect);
    xd_switch(d, pt, keys, effect);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xd_over(IDropTarget *t, DWORD keys, POINTL pt, DWORD *effect)
{
    ExDrop *d = (ExDrop *)t;
    d->keys = keys;
    POINT p = { pt.x, pt.y };
    xd_switch(d, pt, keys, effect);
    if (d->helper) IDropTargetHelper_DragOver(d->helper, &p, *effect);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xd_leave(IDropTarget *t)
{
    ExDrop *d = (ExDrop *)t;
    if (d->helper) IDropTargetHelper_DragLeave(d->helper);
    if (d->cur) { IDropTarget_DragLeave(d->cur); IDropTarget_Release(d->cur); d->cur = NULL; }
    if (d->data) { IDataObject_Release(d->data); d->data = NULL; }
    ex_drop_highlight(d->h, -1);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE xd_drop(IDropTarget *t, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect)
{
    ExDrop *d = (ExDrop *)t;
    POINT p = { pt.x, pt.y };
    if (d->helper) IDropTargetHelper_Drop(d->helper, data, &p, *effect);
    xd_switch(d, pt, keys, effect);
    if (d->cur) IDropTarget_Drop(d->cur, data, keys, pt, effect);
    else *effect = DROPEFFECT_NONE;
    if (d->cur) { IDropTarget_Release(d->cur); d->cur = NULL; }
    if (d->data) { IDataObject_Release(d->data); d->data = NULL; }
    ex_drop_highlight(d->h, -1);
    return S_OK;
}

static IDropTargetVtbl g_xd_vtbl = { xd_qi, xd_addref, xd_release, xd_enter, xd_over, xd_leave, xd_drop };

static void ex_register_drop(HWND h)
{
    ExDrop *d = (ExDrop *)calloc(1, sizeof(ExDrop));
    if (!d) return;
    d->lpVtbl = &g_xd_vtbl;
    d->refs = 1;
    d->h = h;
    CoCreateInstance(&CLSID_DragDropHelper_, NULL, CLSCTX_INPROC_SERVER, &IID_IDropTargetHelper_, (void **)&d->helper);
    if (FAILED(RegisterDragDrop(h, (IDropTarget *)d))) LOG(L"RegisterDragDrop failed");
    IDropTarget_Release((IDropTarget *)d);
}
