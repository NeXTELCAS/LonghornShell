#pragma once
#include <stdio.h>
#define UPDATE_MESSAGE (WM_APP+204)
#define RELEASE_ROOT L"/NeXTELCAS/LonghornShell/releases/"
#if defined(__aarch64__) || defined(_M_ARM64)
#define CPU_NAME "arm64"
#else
#define CPU_NAME "x64"
#endif
#define UPDATE_NAME "LonghornShell-" CPU_NAME ".exe"
#define WIDEN_LITERAL(x) L##x
#define WIDEN(x) WIDEN_LITERAL(x)
static HANDLE update_thread;
static int update_state;
static const wchar_t *update_label(void)
{
    if (update_thread) return BI("Checking GitHub and downloading if newer…","正在检查 GitHub，如有新版将自动下载…");
    if (update_state==1) return BI("You're up to date.","已是最新版本。");
    if (update_state==2) return BI("Verified EXE saved. Open Updates to run it manually.","新版已校验，请打开更新目录手动运行。");
    if (update_state==3) return BI("Update failed. Check your connection or disk.","更新失败，请检查网络或磁盘。");
    return BI("Downloads only. Run the verified EXE yourself.","仅下载新版，校验通过后由你手动运行。");
}

/* Read the version and hash together. Pin the binary request to that tag
   so publishing another release mid-download cannot change our target. */
static int get_update(void)
{
    char manifest[8193]={0};
    DWORD len=0;
    if (github_get(RELEASE_ROOT L"latest/download/SHA256SUMS.txt",(BYTE*)manifest,8192,&len,NULL)!=FETCH_OK) return 3;
    unsigned a,b,c;
    if (sscanf(manifest,"# LonghornShell %4u.%4u.%4u",&a,&b,&c)!=3) return 3;
    if (!a && (b<1 || (b==1 && c<=2))) return 1;
    char *line=strchr(manifest,'\n');
    while (line) {
        line++;
        size_t n=strcspn(line,"\r\n");
        if (n==66+strlen(UPDATE_NAME) && !memcmp(line+64,"  " UPDATE_NAME,n-64) &&
            strspn(line,"0123456789abcdef")==64) break;
        line=strchr(line,'\n');
    }
    if (!line) return 3;
    wchar_t url[240],path[MAX_PATH],name[80];
    swprintf(url,240,RELEASE_ROOT L"download/v%u.%u.%u/" WIDEN("LonghornShell-") WIDEN(CPU_NAME) L".exe",a,b,c);
    swprintf(name,80,L"v%u.%u.%u-LonghornShell-" WIDEN(CPU_NAME) L".exe",a,b,c);
    if (!app_dir(L"Updates",path) || !PathAppendW(path,name)) return 3;
    DWORD cap=64*1024*1024;
    BYTE *data=malloc(cap);
    if (!data) return 3;
    WIN32_FILE_ATTRIBUTE_DATA info;
    BOOL ok=GetFileAttributesExW(path,GetFileExInfoStandard,&info) && info.nFileSizeLow<cap &&
        verified_file(path,data,info.nFileSizeLow,line);
    if (!ok) ok=github_get(url,data,cap,&len,NULL)==FETCH_OK && len>2 &&
        data[0]=='M' && data[1]=='Z' && digest_matches(data,len,line) && write_new(path,data,len);
    free(data);
    return ok?2:3;
}
static DWORD WINAPI update_worker(void *context)
{
    int state=get_update();
    PostMessageW(context,UPDATE_MESSAGE,state,0);
    return 0;
}
static void check_update(void)
{
    if (update_thread || g_demo || g_shotdir[0]) return;
    update_thread=CreateThread(NULL,0,update_worker,g_hwnd,0,NULL);
    if (!update_thread) update_state=3;
    EnableWindow(GetDlgItem(g_hwnd,970),!update_thread);
    SetDlgItemTextW(g_hwnd,930,update_label());
}
