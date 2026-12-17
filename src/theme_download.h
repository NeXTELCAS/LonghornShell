/* Optional original pack. No network request is made until the user chooses Download. */
#pragma once
#include <winhttp.h>

#define ORIGINAL_ZIP L"Theme-Longhorn-4074-v0.1.3.zip"
#define PROJECT_PATH L"/NeXTELCAS/LonghornShell"
#define THEMES_PATH PROJECT_PATH L"-Themes"
#define GITHUB_URL L"https://github.com"
#define ORIGINAL_PATH THEMES_PATH L"/releases/download/longhorn-4074-v0.1.3/" ORIGINAL_ZIP
#define JADE_ZIP L"Theme-Jade-v0.1.1.zip"
#define JADE_PATH THEMES_PATH L"/releases/download/jade-v0.1.1/" JADE_ZIP
#define PACK_REMIND L"RecommendLonghorn"
#define OFFER_MESSAGE (WM_APP+201)
#define FETCH_MESSAGE (WM_APP+202)
#define FETCH_PROGRESS (WM_APP+203)
enum { ORIGINAL_BYTES=11312776, MEDIA_BYTES=11920887, MEDIA_COUNT=86 };
static const char original_sha[]="8ffb516a6af197b56ba42c1e6287fb99feafc51f860dd694ee8cac30835c2cf9";
static const char media_sha[]="5080f568ab55a69684c9bd1cec080b549ae1b50f95854283a45c38c318bcb1e3";

static BOOL digest_matches(const BYTE *data,size_t size,const char *expected)
{
    const char *hex="0123456789abcdef";
    BYTE digest[32];
    jade_hash(data,size,digest);
    for (int i=0;i<32;i++)
        if (hex[digest[i]>>4]!=expected[2*i] || hex[digest[i]&15]!=expected[2*i+1]) return FALSE;
    return TRUE;
}
static int compare_digest(const void *a,const void *b) { return memcmp(a,b,32); }

/* ZIP imports rename pictures. Compare a sorted set of hashes, never a directory name.
   v0.1.3 includes 24 wallpapers, 20 authentic 4074 slides, 12 monthly calendar photos, 12 icons, 5 sounds and 13 cursors. */
static BOOL original_pack(const ResourcePack *p)
{
    if (p->jade || p->nw!=24 || p->ns!=20 || p->nc!=12 || p->ni!=12 || p->na!=5 || p->ncur!=13) return FALSE;
    const wchar_t *paths[MEDIA_COUNT];
    int n=0;
    for (int i=0;i<p->nw;i++) paths[n++]=p->walls[i];
    for (int i=0;i<p->ns;i++) paths[n++]=p->slides[i];
    for (int i=0;i<p->nc;i++) paths[n++]=p->calendar[i];
    for (size_t i=0;i<ARRAYSIZE(p->icons);i++) if (*p->icons[i]) paths[n++]=p->icons[i];
    for (size_t i=0;i<ARRAYSIZE(p->sounds);i++) if (*p->sounds[i]) paths[n++]=p->sounds[i];
    for (size_t i=0;i<ARRAYSIZE(p->cursors);i++) if (*p->cursors[i]) paths[n++]=p->cursors[i];
    if (n!=MEDIA_COUNT) return FALSE;
    BYTE hashes[MEDIA_COUNT][32];
    DWORD total=0;
    for (int i=0;i<n;i++) {
        HANDLE f=CreateFileW(paths[i],GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if (f==INVALID_HANDLE_VALUE) return FALSE;
        LARGE_INTEGER size;
        BYTE *data=NULL;
        if (GetFileSizeEx(f,&size) && size.QuadPart>0 && size.QuadPart<=MEDIA_BYTES-total)
            data=malloc(size.LowPart);
        DWORD got=0;
        BOOL ok=data && ReadFile(f,data,size.LowPart,&got,NULL) && got==size.LowPart;
        CloseHandle(f);
        if (ok) jade_hash(data,got,hashes[i]);
        free(data);
        if (!ok) return FALSE;
        total+=got;
    }
    qsort(hashes,n,32,compare_digest);
    return total==MEDIA_BYTES && digest_matches(&hashes[0][0],sizeof(hashes),media_sha);
}

typedef struct {
    const wchar_t *name, *path;
    DWORD size;
    const char *sha;
} ThemeDownload;

static const ThemeDownload original_download={ORIGINAL_ZIP,ORIGINAL_PATH,ORIGINAL_BYTES,original_sha};
static const ThemeDownload jade_download={JADE_ZIP,JADE_PATH,960978,
    "6f4042440b15b0de26818e484e260e71f961ff633e3e32c87090ba053e686422"};
static const ThemeDownload *active_download;
static BOOL using_original;
static HANDLE fetch_thread;
static LONG volatile cancel_fetch;
static BYTE *fetch_bytes;
static BOOL cancelled(void) { return InterlockedCompareExchange(&cancel_fetch,0,0)!=0; }
enum { FETCH_OK, FETCH_NETWORK, FETCH_BAD, FETCH_CANCEL, FETCH_DISK };

static DWORD github_get(const wchar_t *path,BYTE *bytes,DWORD capacity,DWORD *length,HWND owner,DWORD total)
{
    DWORD result=FETCH_NETWORK, status=0, cb=sizeof(status);
    HINTERNET session=WinHttpOpen(L"LonghornShell/0.1.9",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET connection=NULL, request=NULL;
    if (!session) goto done;
    WinHttpSetTimeouts(session,10000,15000,15000,30000);
    connection=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if (!connection) goto done;
    request=WinHttpOpenRequest(connection,L"GET",path,NULL,WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if (!request) goto done;
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    DWORD disable=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if (!WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy)) ||
        !WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)) ||
        !WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0) ||
        !WinHttpReceiveResponse(request,NULL) ||
        !WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                             NULL,&status,&cb,NULL) || status!=200) goto done;
    DWORD used=0,last=0;
    while (!owner || !cancelled()) {
        DWORD got=0,left=capacity-used;
        if (!left) { result=FETCH_BAD; break; }
        if (!WinHttpReadData(request,bytes+used,min(left,65536u),&got)) break;
        if (!got) {
            *length=used;
            result=FETCH_OK;
            break;
        }
        used+=got;
        if (owner && total) {
            DWORD percent=(DWORD)min(100ULL,(ULONGLONG)used*100ULL/total);
            if (percent!=last) { last=percent; PostMessageW(owner,FETCH_PROGRESS,percent,0); }
        }
    }
done:
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    return result;
}

static DWORD WINAPI fetch_theme(void *context)
{
    HWND owner=context;
    if (!fetch_bytes) { PostMessageW(owner,FETCH_MESSAGE,FETCH_DISK,0); return 0; }
    const ThemeDownload *theme=active_download;
    DWORD n=0,result=github_get(theme->path,fetch_bytes,theme->size+1,&n,owner,theme->size);
    if (result==FETCH_OK && (n!=theme->size || !digest_matches(fetch_bytes,n,theme->sha))) result=FETCH_BAD;
    PostMessageW(owner,FETCH_MESSAGE,cancelled()?FETCH_CANCEL:result,0);
    return 0;
}

static BOOL verified_file(const wchar_t *path,BYTE *bytes,DWORD size,const char *hash)
{
    if (!pack_file(path,size)) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    DWORD n=0;
    BOOL ok=ReadFile(f,bytes,size,&n,NULL) && n==size;
    CloseHandle(f);
    return ok && digest_matches(bytes,size,hash);
}

static BOOL theme_cache(wchar_t *path,const ThemeDownload *theme)
{
    return pack_base(path) && PathAppendW(path,theme->name);
}

static BOOL save_download(wchar_t *path,const ThemeDownload *theme)
{
    wchar_t dir[MAX_PATH],temp[MAX_PATH],name[48];
    GUID id;
    if (!theme_cache(path,theme) || !pack_base(dir) || FAILED(CoCreateGuid(&id)) ||
        !StringFromGUID2(&id,name,ARRAYSIZE(name)) || !PathCombineW(temp,dir,name) ||
        !write_new(temp,fetch_bytes,theme->size)) return FALSE;
    if (MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return TRUE;
    DeleteFileW(temp);
    return FALSE;
}
