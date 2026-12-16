#pragma once
#include <stdio.h>
#define UPDATE_MESSAGE (WM_APP+204)
#define CLEANUP_OLD_MESSAGE (WM_APP+206)
#define RELEASE_ROOT L"/NeXTELCAS/LonghornShell/releases/"
#if defined(__aarch64__) || defined(_M_ARM64)
#define CPU_NAME "arm64"
#else
#define CPU_NAME "x64"
#endif
#define CUR_VER_A 0u
#define CUR_VER_B 1u
#define CUR_VER_C 8u
#define CUR_VER_SUF ""
#define WIDEN_LITERAL(x) L##x
#define WIDEN(x) WIDEN_LITERAL(x)
static HANDLE update_thread;
static int update_state;
static wchar_t update_new_path[MAX_PATH];
static wchar_t update_new_ver[40];
static wchar_t g_old_exe[MAX_PATH];
static void control_log(const wchar_t *msg);
static const wchar_t *update_label(void)
{
    if (update_thread) return BI("Checking GitHub and downloading if newer…","正在检查 GitHub，如有新版将自动下载…");
    if (update_state==1) return BI("You're up to date.","已是最新版本。");
    if (update_state==2) return BI("Verified new version saved to app folder. Restarting…","新版已校验并保存到程序目录，正在重启…");
    if (update_state==3) return BI("Update failed. Check your connection or disk.","更新失败，请检查网络或磁盘。");
    return BI("Downloads the new versioned EXE into this folder and restarts into it.","下载带版本号的新版到当前目录，并重启至新版。");
}

/* Read the version and hash together. Pin the binary request to that tag
   so publishing another release mid-download cannot change our target. */
static int get_update(void)
{
    char manifest[8193]={0};
    DWORD len=0;
    if (github_get(RELEASE_ROOT L"latest/download/SHA256SUMS.txt",(BYTE*)manifest,8192,&len,NULL)!=FETCH_OK) return 3;
    unsigned a=0,b=0,c=0;
    char suf[16]={0};
    if (sscanf(manifest,"# LonghornShell %4u.%4u.%4u%15[0-9A-Za-z._-]",&a,&b,&c,suf)<3) return 3;
    int newer=(a!=CUR_VER_A)?(a>CUR_VER_A):(b!=CUR_VER_B)?(b>CUR_VER_B):
              (c!=CUR_VER_C)?(c>CUR_VER_C):(strcmp(suf,CUR_VER_SUF)>0);
    if (!newer) return 1;
    char ver[40]={0}, target_name[96]={0};
    static const char legacy_name[]="LonghornShell-" CPU_NAME ".exe";
    _snprintf(ver,sizeof(ver),"%u.%u.%u%s",a,b,c,suf);
    _snprintf(target_name,sizeof(target_name),"LonghornShell-v%s-" CPU_NAME ".exe",ver);
    const char *matched_name=NULL;
    char *legacy_line=NULL;
    char *line=strchr(manifest,'\n');
    while (line) {
        line++;
        size_t n=strcspn(line,"\r\n");
        if (n>66 && line[64]==' ' && line[65]==' ' && strspn(line,"0123456789abcdef")==64) {
            if (n==66+strlen(target_name) && !memcmp(line+66,target_name,n-66)) {
                matched_name=target_name;
                break;
            }
            if (!legacy_line && n==66+strlen(legacy_name) && !memcmp(line+66,legacy_name,n-66))
                legacy_line=line;
        }
        line=strchr(line,'\n');
    }
    if (!line && legacy_line) { line=legacy_line; matched_name=legacy_name; }
    if (!line || !matched_name) return 3;
    wchar_t wver[40]={0}, wmatched[96]={0};
    for (size_t i=0;i<ARRAYSIZE(wver)-1 && ver[i];i++) wver[i]=(wchar_t)(unsigned char)ver[i];
    for (size_t i=0;i<ARRAYSIZE(wmatched)-1 && matched_name[i];i++) wmatched[i]=(wchar_t)(unsigned char)matched_name[i];
    wchar_t url[240],path[MAX_PATH],tmp[MAX_PATH],name[96],self_exe[MAX_PATH]={0};
    swprintf(url,240,RELEASE_ROOT L"download/v%ls/%ls",wver,wmatched);
    swprintf(name,96,L"LonghornShell-v%ls-" WIDEN(CPU_NAME) L".exe",wver);
    if (wcslen(g_dir)+wcslen(name)+5>=MAX_PATH) return 3;
    swprintf(path,MAX_PATH,L"%ls%ls",g_dir,name);
    if (GetModuleFileNameW(NULL,self_exe,MAX_PATH) && !_wcsicmp(path,self_exe)) return 1;
    DWORD cap=64*1024*1024;
    BYTE *data=malloc(cap);
    if (!data) return 3;
    WIN32_FILE_ATTRIBUTE_DATA info;
    BOOL ok=GetFileAttributesExW(path,GetFileExInfoStandard,&info) &&
        info.nFileSizeHigh==0 && info.nFileSizeLow>0 && info.nFileSizeLow<cap &&
        verified_file(path,data,info.nFileSizeLow,line);
    if (!ok) {
        if (github_get(url,data,cap,&len,NULL)==FETCH_OK && len>2 &&
            data[0]=='M' && data[1]=='Z' && digest_matches(data,len,line)) {
            swprintf(tmp,MAX_PATH,L"%ls.tmp",path);
            DeleteFileW(tmp);
            if (write_new(tmp,data,len)) {
                ok=MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING);
                if (!ok) DeleteFileW(tmp);
            }
        }
    }
    free(data);
    if (ok) {
        str_copy(update_new_path,path,MAX_PATH);
        str_copy(update_new_ver,wver,ARRAYSIZE(update_new_ver));
    }
    return ok?2:3;
}
static BOOL update_restart_into_new(HWND owner)
{
    if (!update_new_path[0]) return FALSE;
    wchar_t self_exe[MAX_PATH]={0};
    if (!GetModuleFileNameW(NULL,self_exe,MAX_PATH)) return FALSE;
    DWORD cur_pid=GetCurrentProcessId(), shell_pid=0;
    HWND tb=FindWindowW(L"LonghornPortableTaskbar",NULL);
    if (tb) GetWindowThreadProcessId(tb,&shell_pid);
    wchar_t cmd[MAX_PATH*3+128];
    if (tb && shell_pid)
        _snwprintf(cmd,ARRAYSIZE(cmd),L"\"%ls\" /after=%lu /after=%lu /restart-shell /oldexe=\"%ls\"",
            update_new_path,(unsigned long)cur_pid,(unsigned long)shell_pid,self_exe);
    else
        _snwprintf(cmd,ARRAYSIZE(cmd),L"\"%ls\" /after=%lu /oldexe=\"%ls\"",
            update_new_path,(unsigned long)cur_pid,self_exe);
    cmd[ARRAYSIZE(cmd)-1]=0;
    STARTUPINFOW si={.cb=sizeof(si)};
    PROCESS_INFORMATION pi={0};
    if (!CreateProcessW(update_new_path,cmd,NULL,NULL,FALSE,0,NULL,g_dir,&si,&pi)) return FALSE;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (tb) PostMessageW(tb,WM_APP_EXIT,0,0);
    HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
    if (host && host!=g_exhost) PostMessageW(host,WM_CLOSE,0,0);
    DestroyWindow(owner);
    return TRUE;
}
static void update_prompt_delete_old(HWND owner)
{
    wchar_t old_path[MAX_PATH]={0}, cur_exe[MAX_PATH]={0};
    str_copy(old_path,g_old_exe,MAX_PATH);
    g_old_exe[0]=0;
    if (!old_path[0] || GetFileAttributesW(old_path)==INVALID_FILE_ATTRIBUTES) return;
    if (!GetModuleFileNameW(NULL,cur_exe,MAX_PATH) || !_wcsicmp(old_path,cur_exe)) return;
    size_t dlen=wcslen(g_dir);
    if (!dlen || _wcsnicmp(old_path,g_dir,dlen)!=0 ||
        wcschr(old_path+dlen,L'\\') || wcschr(old_path+dlen,L'/')) return;
    if (_wcsicmp(PathFindExtensionW(old_path),L".exe")!=0) return;
    wchar_t msg[MAX_PATH+160];
    _snwprintf(msg,ARRAYSIZE(msg),
        BI("Updated and restarted into the new version.\n\nDelete the previous version?\n%ls",
           "已更新并重启至新版本。\n\n是否删除旧版本文件？\n%ls"),old_path);
    msg[ARRAYSIZE(msg)-1]=0;
    int ans=MessageBoxW(owner,msg,BI("Longhorn Shell Update","Longhorn Shell 更新"),MB_YESNO|MB_ICONQUESTION);
    if (ans==IDYES) {
        BOOL deleted=FALSE;
        for (int i=0;i<20;i++) {
            if (DeleteFileW(old_path)) { deleted=TRUE; break; }
            DWORD err=GetLastError();
            if (err!=ERROR_ACCESS_DENIED && err!=ERROR_SHARING_VIOLATION) break;
            Sleep(100);
        }
        if (deleted) {
            control_log(BI("Deleted previous version.","已删除旧版本文件。"));
        } else {
            MessageBoxW(owner,
                BI("Could not delete the previous version (it may still be in use). You can delete it manually.",
                   "无法删除旧版本文件（可能仍被占用），请稍后手动删除。"),
                BI("Longhorn Shell Update","Longhorn Shell 更新"),MB_OK|MB_ICONWARNING);
        }
    } else {
        control_log(BI("Kept previous version.","已保留旧版本文件。"));
    }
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
