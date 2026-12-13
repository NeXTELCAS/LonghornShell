/* Optional original pack. No network request is made until the user chooses Download. */
#pragma once
#include <winhttp.h>

#define ORIGINAL_ZIP L"Longhorn-4074-v0.1.1.zip"
#define ORIGINAL_PATH L"/NeXTELCAS/LonghornShell/releases/download/v0.1.1/" ORIGINAL_ZIP
#define PACK_REMIND L"RecommendLonghorn"
#define OFFER_MESSAGE (WM_APP+201)
#define FETCH_MESSAGE (WM_APP+202)
#define FETCH_PROGRESS (WM_APP+203)
enum { ORIGINAL_BYTES=9921997, MEDIA_BYTES=10371432, MEDIA_COUNT=61 };
static const char original_sha[]="0ba3e575f50afdf6f255ecb752f1f537d7baca2d73ce68ba0d0924168e64ebe3";
static const char media_sha[]="9f96fb8264606f5d3833167a4c1c8fcffe1a5fcc78575172bec7a69347ac14d4";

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
   The optional packs from 0.1.0 and 0.1.1 have the same 61 media files. */
static BOOL original_pack(const ResourcePack *p)
{
    if (p->jade || p->nw!=24 || p->ns!=20 || p->ni!=12 || p->na!=5) return FALSE;
    const wchar_t *paths[MEDIA_COUNT];
    int n=0;
    for (int i=0;i<p->nw;i++) paths[n++]=p->walls[i];
    for (int i=0;i<p->ns;i++) paths[n++]=p->slides[i];
    for (size_t i=0;i<ARRAYSIZE(p->icons);i++) if (*p->icons[i]) paths[n++]=p->icons[i];
    for (size_t i=0;i<ARRAYSIZE(p->sounds);i++) if (*p->sounds[i]) paths[n++]=p->sounds[i];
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

static BOOL using_original;
static HANDLE fetch_thread;
static LONG volatile cancel_fetch;
static BYTE *fetch_bytes;
static BOOL cancelled(void) { return InterlockedCompareExchange(&cancel_fetch,0,0)!=0; }
enum { FETCH_OK, FETCH_NETWORK, FETCH_BAD, FETCH_CANCEL, FETCH_DISK };

static DWORD WINAPI fetch_original(void *context)
{
    HWND owner=(HWND)context;
    DWORD result=FETCH_NETWORK, status=0, cb=sizeof(status);
    HINTERNET session=WinHttpOpen(L"LonghornControl/0.1.1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    HINTERNET connection=NULL, request=NULL;
    if (!session) goto done;
    WinHttpSetTimeouts(session,10000,15000,15000,30000);
    connection=WinHttpConnect(session,L"github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if (!connection) goto done;
    request=WinHttpOpenRequest(connection,L"GET",ORIGINAL_PATH,NULL,WINHTTP_NO_REFERER,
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
    while (!cancelled()) {
        DWORD got=0,left=ORIGINAL_BYTES+1-used;
        if (!left) { result=FETCH_BAD; break; }
        if (!WinHttpReadData(request,fetch_bytes+used,min(left,65536u),&got)) break;
        if (!got) {
            result=used==ORIGINAL_BYTES && digest_matches(fetch_bytes,used,original_sha)?FETCH_OK:FETCH_BAD;
            break;
        }
        used+=got;
        DWORD percent=used*100/ORIGINAL_BYTES;
        if (percent!=last) { last=percent; PostMessageW(owner,FETCH_PROGRESS,percent,0); }
    }
done:
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    PostMessageW(owner,FETCH_MESSAGE,cancelled()?FETCH_CANCEL:result,0);
    return 0;
}

/* Create only after verification. Never replace an existing download. */
static BOOL save_download(wchar_t *path)
{
    PWSTR folder=NULL;
    if (FAILED(SHGetKnownFolderPath(&FOLDERID_Downloads,KF_FLAG_CREATE,NULL,&folder))) return FALSE;
    BOOL ok=FALSE;
    if (pack_local(folder) && wcslen(folder)<MAX_PATH-45) {
        for (int i=0;i<100;i++) {
            wchar_t name[48];
            if (i) _snwprintf(name,48,L"Longhorn-4074-v0.1.1 (%d).zip",i);
            else wcscpy(name,ORIGINAL_ZIP);
            if (!PathCombineW(path,folder,name)) break;
            HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
            if (f==INVALID_HANDLE_VALUE) {
                if (GetLastError()==ERROR_FILE_EXISTS) continue;
                break;
            }
            DWORD written=0;
            ok=WriteFile(f,fetch_bytes,ORIGINAL_BYTES,&written,NULL) && written==ORIGINAL_BYTES;
            CloseHandle(f);
            if (!ok) DeleteFileW(path);
            break;
        }
    }
    CoTaskMemFree(folder);
    return ok;
}
