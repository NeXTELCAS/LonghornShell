/* A pack is a reference to local media, never an installer. Only known names
   are used for icons and sounds. Enumerate once, not on every paint. */
#pragma once
extern void jade_hash(const BYTE *,size_t,BYTE *);
#define PACK_VALUE L"ResourceFolder"
typedef struct {
    wchar_t root[MAX_PATH];
    wchar_t walls[40][MAX_PATH], slides[20][MAX_PATH], calendar[12][MAX_PATH];
    wchar_t icons[16][MAX_PATH], sounds[12][MAX_PATH], cursors[16][MAX_PATH];
    int nw, ns, nc, ni, na, ncur;
    BOOL jade;
} ResourcePack;
static ResourcePack pack;
static const struct { const wchar_t *slot, *file; } pack_icon[] = {
    {L"startflag",L"start"}, {L"pl-computer",L"computer"}, {L"pl-documents",L"documents"},
    {L"pl-photos",L"photos"}, {L"pl-music",L"music"}, {L"pl-games",L"games"},
    {L"pl-contacts",L"contacts"}, {L"pl-controlpanel",L"controlpanel"},
    {L"sm-explorer",L"explorer"}, {L"sm-settings",L"settings"}, {L"m-folder",L"folder"},
    {L"set-longhorn",L"longhorn"}
};
static const wchar_t *const pack_sound[] = {
    L"menu", L"nav", L"balloon", L"sidebar-open", L"sidebar-close", L"logoff", L"shutdown"
};
static const struct { const wchar_t *reg, *file; } pack_cursor[] = {
    {L"Arrow",L"arrow.cur"}, {L"AppStarting",L"working.ani"}, {L"Wait",L"busy.ani"},
    {L"Hand",L"link.cur"}, {L"Help",L"help.cur"}, {L"SizeAll",L"move.cur"},
    {L"SizeWE",L"ew.cur"}, {L"SizeNS",L"ns.cur"}, {L"SizeNESW",L"nesw.cur"},
    {L"SizeNWSE",L"nwse.cur"}, {L"NWPen",L"pen.cur"}, {L"No",L"unavail.cur"},
    {L"UpArrow",L"up.cur"}
};
_Static_assert(ARRAYSIZE(pack_icon)<=ARRAYSIZE(pack.icons), "icon slots");
_Static_assert(ARRAYSIZE(pack_sound)<=ARRAYSIZE(pack.sounds), "sound slots");
_Static_assert(ARRAYSIZE(pack_cursor)<=ARRAYSIZE(pack.cursors), "cursor slots");

static BOOL pack_directory(const wchar_t *path)
{
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) &&
           !(a & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE));
}

/* Reject network paths and links, including a link in a parent directory. */
static BOOL pack_local(const wchar_t *root)
{
    wchar_t path[MAX_PATH];
    if (!root || wcslen(root)<3 || root[1]!=L':' || root[2]!=L'\\' ||
        !iswalpha(root[0]) || wcspbrk(root+2,L":/*?") || wcslen(root)>=MAX_PATH-32) return FALSE;
    DWORD n=GetFullPathNameW(root,MAX_PATH,path,NULL);
    if (!n || n>=MAX_PATH || _wcsicmp(path,root)) return FALSE;
    wchar_t volume[]={path[0],L':',L'\\',0};
    if (GetDriveTypeW(volume)!=DRIVE_FIXED) return FALSE;
    for (wchar_t *p=path+3; *p; ++p) if (*p==L'\\') {
        *p=0;
        if (!pack_directory(path)) return FALSE;
        *p=L'\\';
    }
    return pack_directory(path);
}

static BOOL pack_file(const wchar_t *path, DWORD limit)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    return GetFileAttributesExW(path,GetFileExInfoStandard,&a) && !a.nFileSizeHigh &&
        a.nFileSizeLow && a.nFileSizeLow<=limit &&
        !(a.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE));
}

static BOOL pack_image(const wchar_t *path,int w,int h,Img *im)
{
    if (!path[0] || !pack_file(path,24*1024*1024)) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    BYTE magic[8]; DWORD got=0;
    BOOL ok=ReadFile(f,magic,sizeof(magic),&got,NULL) && got==sizeof(magic);
    CloseHandle(f);
    if (!ok) return FALSE;
    const wchar_t *ext=PathFindExtensionW(path);
    if (!_wcsicmp(ext,L".ico")) ok=!memcmp(magic,"\0\0\1\0",4);
    else if (!_wcsicmp(ext,L".png")) ok=!memcmp(magic,"\x89PNG\r\n\x1a\n",8);
    else ok=magic[0]==0xff && magic[1]==0xd8 && magic[2]==0xff;
    return ok && wic_load_cover(path,w,h,im);
}

static BOOL pack_wave(const wchar_t *path)
{
    if (!pack_file(path,4*1024*1024)) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    BYTE header[36]; DWORD got=0;
    BOOL ok=ReadFile(f,header,sizeof(header),&got,NULL) && got==sizeof(header) &&
        !memcmp(header,"RIFF",4) && !memcmp(header+8,"WAVE",4) && !memcmp(header+12,"fmt ",4) &&
        header[20]==1 && !header[21] && (header[22]==1 || header[22]==2) && !header[23] &&
        (header[34]==8 || header[34]==16) && !header[35] && GetFileSize(f,NULL)>44;
    CloseHandle(f);
    return ok;
}

static BOOL pack_cursor_file(const wchar_t *path)
{
    if (!pack_file(path, 2*1024*1024)) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    BYTE hdr[12]; DWORD got=0;
    BOOL ok=ReadFile(f,hdr,sizeof(hdr),&got,NULL) && got==sizeof(hdr);
    CloseHandle(f);
    if (!ok) return FALSE;
    const wchar_t *ext=PathFindExtensionW(path);
    if (!_wcsicmp(ext,L".cur")) return !memcmp(hdr,"\0\0\2\0",4);
    if (!_wcsicmp(ext,L".ani")) return !memcmp(hdr,"RIFF",4) && !memcmp(hdr+8,"ACON",4);
    return FALSE;
}

static int pack_pictures(const wchar_t *dir,wchar_t files[][MAX_PATH],int limit,BOOL verify)
{
    wchar_t path[MAX_PATH];
    if (!pack_directory(dir) || !PathCombineW(path,dir,L"*")) return 0;
    WIN32_FIND_DATAW fd;
    HANDLE f=FindFirstFileW(path,&fd);
    if (f==INVALID_HANDLE_VALUE) return 0;
    int count=0, seen=0;
    do {
        if (++seen>2048 || count==limit) break;
        const wchar_t *ext=PathFindExtensionW(fd.cFileName);
        if (_wcsicmp(ext,L".jpg") && _wcsicmp(ext,L".jpeg") && _wcsicmp(ext,L".png")) continue;
        if (!PathCombineW(path,dir,fd.cFileName) || !pack_file(path,24*1024*1024)) continue;
        if (verify) {
            Img thumb={0};
            if (!pack_image(path,48,30,&thumb)) continue;
            img_free(&thumb);
        }
        int j=count++;
        for (;j>0 && StrCmpLogicalW(files[j-1],path)>0;j--) wcscpy(files[j],files[j-1]);
        wcscpy(files[j],path);
    } while (FindNextFileW(f,&fd));
    FindClose(f);
    return count;
}

static BOOL pack_scan(ResourcePack *p,const wchar_t *root,BOOL verify)
{
    memset(p,0,sizeof(*p));
    if (!pack_local(root)) return FALSE;
    wchar_t d[MAX_PATH],file[64],path[MAX_PATH];
    wcscpy(p->root,root);
    PathCombineW(d,root,L"wallpapers");
    p->nw=pack_pictures(pack_directory(d)?d:root,p->walls,ARRAYSIZE(p->walls),verify);
    PathCombineW(d,root,L"sidebar");
    p->ns=pack_pictures(d,p->slides,ARRAYSIZE(p->slides),verify);
    PathCombineW(d,root,L"calendar");
    p->nc=pack_pictures(d,p->calendar,ARRAYSIZE(p->calendar),verify);
    PathCombineW(d,root,L"icons");
    if (pack_directory(d)) for (size_t i=0;i<ARRAYSIZE(pack_icon);i++) {
        for (int k=0;k<2;k++) {
            _snwprintf(file,64,L"%s.%s",pack_icon[i].file,k?L"ico":L"png");
            if (!PathCombineW(path,d,file) || !pack_file(path,4*1024*1024)) continue;
            Img icon={0};
            if (!pack_image(path,64,64,&icon)) continue;
            img_free(&icon);
            wcscpy(p->icons[i],path); p->ni++;
            break;
        }
    }
    PathCombineW(d,root,L"sounds");
    if (pack_directory(d)) for (size_t i=0;i<ARRAYSIZE(pack_sound);i++) {
        _snwprintf(file,64,L"%s.wav",pack_sound[i]);
        if (PathCombineW(path,d,file) && pack_wave(path)) {
            wcscpy(p->sounds[i],path); p->na++;
        }
    }
    PathCombineW(d,root,L"cursors");
    if (pack_directory(d)) for (size_t i=0;i<ARRAYSIZE(pack_cursor);i++) {
        if (PathCombineW(path,d,pack_cursor[i].file) && pack_cursor_file(path)) {
            wcscpy(p->cursors[i],path); p->ncur++;
        }
    }
    return p->nw || p->ns || p->nc || p->ni || p->na || p->ncur;
}

/* Both shipped packs use the four-colour Start flag from the earlier desktop.
   Keep any other custom Start image. The application icon remains Aero. */
static BOOL period_start(Img *out)
{
    if (!pack.jade && pack.icons[0][0]) {
        static const BYTE old_start[32]={
            0xe8,0xd7,0xe2,0x30,0xb2,0xc8,0x42,0xc0,0xdf,0x57,0xde,0xbf,0xa2,0x27,0x38,0x0e,
            0x7e,0xc0,0x57,0x8b,0x46,0x23,0x84,0x41,0x4f,0x55,0x8e,0xf9,0x7d,0x5a,0xbd,0x02};
        BYTE data[8363],digest[32];
        DWORD got=0;
        HANDLE f=CreateFileW(pack.icons[0],GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
        if (f==INVALID_HANDLE_VALUE) return FALSE;
        BOOL ok=GetFileSize(f,NULL)==sizeof(data) && ReadFile(f,data,sizeof(data),&got,NULL) && got==sizeof(data);
        CloseHandle(f);
        if (!ok) return FALSE;
        jade_hash(data,sizeof(data),digest);
        if (memcmp(digest,old_start,32)) return FALSE;
    }
    HRSRC r=FindResourceW(NULL,MAKEINTRESOURCEW(702),RT_RCDATA);
    if (!r || SizeofResource(NULL,r)!=12+46*48*4) return FALSE;
    const DWORD *raw=LockResource(LoadResource(NULL,r));
    if (!raw || raw[0]!=0x3149484c || raw[1]!=46 || raw[2]!=48) return FALSE;
    out->px=malloc(46*48*4);
    if (!out->px) return FALSE;
    out->w=46; out->h=48;
    memcpy(out->px,raw+3,46*48*4);
    return TRUE;
}

static BOOL period_exband(Img *out)
{
    HRSRC r=FindResourceW(NULL,MAKEINTRESOURCEW(704),RT_RCDATA);
    if (!r) return FALSE;
    DWORD sz=SizeofResource(NULL,r);
    if (sz<12) return FALSE;
    const DWORD *raw=LockResource(LoadResource(NULL,r));
    if (!raw || raw[0]!=0x3149484c || !raw[1] || !raw[2]) return FALSE;
    size_t bytes=(size_t)raw[1]*raw[2]*4;
    if (sz!=12+bytes) return FALSE;
    out->px=malloc(bytes);
    if (!out->px) return FALSE;
    out->w=(int)raw[1]; out->h=(int)raw[2];
    memcpy(out->px,raw+3,bytes);
    return TRUE;
}

static const wchar_t *pack_aurora_wall(void)
{
    if (pack.nw <= 0) return NULL;
    for (int i = 0; i < pack.nw; i++) {
        const wchar_t *fn = PathFindFileNameW(pack.walls[i]);
        if (StrStrIW(fn, L"aurora-4074") || StrStrIW(fn, L"aurora-lht")) return pack.walls[i];
    }
    for (int i = 0; i < pack.nw; i++) {
        const wchar_t *fn = PathFindFileNameW(pack.walls[i]);
        if (StrStrIW(fn, L"aurora") || StrStrIW(fn, L"logon")) return pack.walls[i];
    }
    return pack.walls[0];
}

static const wchar_t *pack_bliss_wall(void)
{
    if (pack.nw <= 0) return NULL;
    for (int i = 0; i < pack.nw; i++) {
        const wchar_t *fn = PathFindFileNameW(pack.walls[i]);
        if (StrStrIW(fn, L"4074") && !StrStrIW(fn, L"aurora") && !StrStrIW(fn, L"logon")) return pack.walls[i];
    }
    return pack.walls[0];
}

static BOOL pack_art(const wchar_t *name,Img *out)
{
    if (!wcscmp(name,L"startflag") && period_start(out)) return TRUE;
    if (!wcscmp(name,L"ex-band") && period_exband(out)) return TRUE;
    if (!wcscmp(name,L"aurora") && !pack.jade && pack.nw>0) {
        const wchar_t *w = pack_aurora_wall();
        int tw = g_scr_w > 1280 ? g_scr_w : 1280, th = g_scr_h > 720 ? g_scr_h : 720;
        if (w && pack_image(w, tw, th, out)) return TRUE;
    }
    if (pack.nc && !wcsncmp(name,L"cal-",4)) {
        int m=_wtoi(name+4)-1;
        if (m>=0 && m<pack.nc && pack.calendar[m][0]) return pack_image(pack.calendar[m],436,220,out);
    }
    if (!pack.ni) return FALSE;
    for (size_t i=0;i<ARRAYSIZE(pack_icon);i++)
        if (!wcscmp(name,pack_icon[i].slot)) return pack_image(pack.icons[i],64,64,out);
    return FALSE;
}

static const wchar_t *pack_audio(const wchar_t *name)
{
    if (pack.na) for (size_t i=0;i<ARRAYSIZE(pack_sound);i++)
        if (!wcscmp(name,pack_sound[i]) && pack.sounds[i][0]) return pack.sounds[i];
    return NULL;
}

#include "packzip.h"

static void pack_load(void)
{
    wchar_t root[MAX_PATH];
    memset(&pack,0,sizeof(pack));
    if (g_demo || g_shotdir[0]) return;
    if (reg_str(PACK_VALUE,root,MAX_PATH,L"") && *root && pack_scan(&pack,root,FALSE)) return;
    if (!pack_jade(&pack)) memset(&pack,0,sizeof(pack));
}
