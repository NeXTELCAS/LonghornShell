#pragma once
#include <stdio.h>
#define UPDATE_MESSAGE (WM_APP+204)
#define CLEANUP_OLD_MESSAGE (WM_APP+206)
#define RELEASE_ROOT PROJECT_PATH L"/releases/"
#if defined(__aarch64__) || defined(_M_ARM64)
#define CPU_NAME "arm64"
#else
#define CPU_NAME "x64"
#endif
#define CUR_VER_A 0u
#define CUR_VER_B 1u
#define CUR_VER_C 9u
#define CUR_VER_SUF ""
#define BUILD_REVISION 2u
#define WIDEN_LITERAL(x) L##x
#define WIDEN(x) WIDEN_LITERAL(x)
#define UPDATE_FILE_LIMIT (64u*1024*1024)
#define UPDATE_PREFIX L"LonghornUpdate-"
#define ARCHIVE_FOLDER L"Archive Versions"
#define ARCHIVE_SETTING L"ArchivePreviousVersion"

static HANDLE update_thread;
static int update_state;
static wchar_t update_new_path[MAX_PATH], g_old_exe[MAX_PATH];
static char update_expected_hash[65];
static void control_log(const wchar_t *msg);

static const wchar_t *update_label(void)
{
    if (update_thread) return BI("Checking GitHub and downloading updates…","正在检查 GitHub 并下载更新…");
    if (update_state==1) return BI("You're up to date.","已是最新版本。");
    if (update_state==2) return BI("Update verified. Restarting…","更新已校验，即将重启…");
    if (update_state==3) return BI("Update failed. Check your connection or disk.","更新失败，请检查网络或磁盘。");
    return BI("Updates replace this EXE in place.","更新会直接替换当前 EXE。");
}

static BOOL update_temp_path(const wchar_t *dir,wchar_t *path)
{
    GUID id;
    wchar_t guid[40], leaf[64];
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(&id,guid,ARRAYSIZE(guid))) return FALSE;
    if (swprintf(leaf,ARRAYSIZE(leaf),UPDATE_PREFIX L"%ls.new",guid)<0) return FALSE;
    return PathCombineW(path,dir,leaf)!=NULL;
}

static BOOL update_same_dir(const wchar_t *path,const wchar_t *exe)
{
    const wchar_t *leaf=PathFindFileNameW(exe);
    const wchar_t *other=PathFindFileNameW(path);
    size_t prefix=(size_t)(leaf-exe);
    return prefix && prefix==(size_t)(other-path) && !_wcsnicmp(path,exe,prefix) &&
        *other && !wcschr(other,L':') && !wcschr(other,L'/');
}

static BOOL update_helper_path(const wchar_t *path)
{
    const wchar_t *leaf=PathFindFileNameW(path);
    size_t prefix=ARRAYSIZE(UPDATE_PREFIX)-1;
    wchar_t guid[39];
    GUID id;
    if (wcslen(leaf)!=prefix+38+4 || _wcsnicmp(leaf,UPDATE_PREFIX,prefix) ||
        _wcsicmp(leaf+prefix+38,L".exe")) return FALSE;
    wmemcpy(guid,leaf+prefix,38);
    guid[38]=0;
    return SUCCEEDED(CLSIDFromString(guid,&id));
}

static BOOL update_digest(const wchar_t *path,char hash[65])
{
    if (!pack_file(path,UPDATE_FILE_LIMIT)) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER size;
    DWORD len=0,n=0;
    if (GetFileSizeEx(f,&size) && size.QuadPart>0 && size.QuadPart<UPDATE_FILE_LIMIT) len=size.LowPart;
    BYTE *data=len?malloc(len):NULL;
    BOOL ok=data && ReadFile(f,data,len,&n,NULL) && n==len && n>2 && data[0]=='M' && data[1]=='Z';
    CloseHandle(f);
    if (ok) {
        static const char hex[]="0123456789abcdef";
        BYTE digest[32];
        jade_hash(data,n,digest);
        for (int i=0;i<32;i++) {
            hash[i*2]=hex[digest[i]>>4];
            hash[i*2+1]=hex[digest[i]&15];
        }
        hash[64]=0;
    }
    free(data);
    return ok;
}

static int get_update(void)
{
    char manifest[8193]={0};
    DWORD len=0;
    if (github_get(RELEASE_ROOT L"latest/download/SHA256SUMS.txt",(BYTE*)manifest,8192,&len,NULL,0)!=FETCH_OK) return 3;
    unsigned a=0,b=0,c=0,revision=1;
    char suf[16]={0};
    if (sscanf(manifest,"# LonghornShell %4u.%4u.%4u%15[0-9A-Za-z._-]",&a,&b,&c,suf)<3) return 3;
    const char *line=strchr(manifest,'\n');
    if (!line) return 3;
    sscanf(line+1,"# Build revision %u",&revision);
    int order=(a!=CUR_VER_A)?(a>CUR_VER_A?1:-1):(b!=CUR_VER_B)?(b>CUR_VER_B?1:-1):
              (c!=CUR_VER_C)?(c>CUR_VER_C?1:-1):strcmp(suf,CUR_VER_SUF);
    if (order<0 || (!order && revision<=BUILD_REVISION)) return 1;

    char ver[40]={0},target_name[96]={0};
    static const char legacy_name[]="LonghornShell-" CPU_NAME ".exe";
    _snprintf(ver,sizeof(ver),"%u.%u.%u%s",a,b,c,suf);
    _snprintf(target_name,sizeof(target_name),"LonghornShell-v%s-" CPU_NAME ".exe",ver);
    const char *matched_name=NULL, *legacy_line=NULL;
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

    wchar_t self[MAX_PATH],wver[40]={0},wmatched[96]={0},url[240],temp[MAX_PATH];
    char current_hash[65];
    DWORD path_size=GetModuleFileNameW(NULL,self,MAX_PATH);
    if (!path_size || path_size>=MAX_PATH || !update_digest(self,current_hash)) return 3;
    if (!strncmp(current_hash,line,64)) return 1;
    for (size_t i=0;ver[i];i++) wver[i]=(wchar_t)(unsigned char)ver[i];
    for (size_t i=0;matched_name[i];i++) wmatched[i]=(wchar_t)(unsigned char)matched_name[i];
    if (swprintf(url,ARRAYSIZE(url),RELEASE_ROOT L"download/v%ls/%ls",wver,wmatched)<0) return 3;

    BYTE *data=malloc(UPDATE_FILE_LIMIT);
    if (!data) return 3;
    BOOL ok=github_get(url,data,UPDATE_FILE_LIMIT,&len,NULL,0)==FETCH_OK && len>2 &&
        data[0]=='M' && data[1]=='Z' && digest_matches(data,len,line) &&
        update_temp_path(g_dir,temp) && write_new(temp,data,len);
    free(data);
    if (!ok) return 3;
    str_copy(update_new_path,temp,MAX_PATH);
    memcpy(update_expected_hash,line,64);
    update_expected_hash[64]=0;
    return 2;
}

static BOOL update_launch(const wchar_t *exe,const wchar_t *args)
{
    wchar_t cmd[MAX_PATH*3+180];
    if (swprintf(cmd,ARRAYSIZE(cmd),L"\"%ls\" %ls",exe,args)<0) return FALSE;
    STARTUPINFOW si={.cb=sizeof(si)};
    PROCESS_INFORMATION pi={0};
    if (!CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)) return FALSE;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return TRUE;
}

static BOOL wait_update_process(DWORD pid)
{
    if (!pid) return TRUE;
    HANDLE h=OpenProcess(SYNCHRONIZE,FALSE,pid);
    if (!h) return GetLastError()==ERROR_INVALID_PARAMETER;
    BOOL stopped=WaitForSingleObject(h,20000)==WAIT_OBJECT_0;
    CloseHandle(h);
    return stopped;
}

static BOOL archive_update_copy(const wchar_t *source,const wchar_t *name,wchar_t *archive)
{
    wchar_t dir[MAX_PATH],leaf[MAX_PATH];
    SYSTEMTIME now;
    GetLocalTime(&now);
    if (!app_dir(ARCHIVE_FOLDER,dir) ||
        swprintf(leaf,ARRAYSIZE(leaf),L"%04u%02u%02u-%02u%02u%02u-%03u-%lu-%ls",
            now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,now.wMilliseconds,
            GetCurrentProcessId(),name)<0 || !PathCombineW(archive,dir,leaf)) return FALSE;
    return CopyFileW(source,archive,TRUE);
}

/* Run from a copy of the old EXE, so rollback remains possible until the new EXE restarts. */
static int apply_staged_update(int argc,LPWSTR *argv)
{
    if (argc!=8 || wcslen(argv[2])>=MAX_PATH || wcslen(argv[3])!=64 ||
        wcsspn(argv[3],L"0123456789abcdef")!=64) return 1;
    wchar_t helper[MAX_PATH],candidate[MAX_PATH],backup[MAX_PATH],lock_path[MAX_PATH],dir[MAX_PATH];
    DWORD size=GetModuleFileNameW(NULL,helper,MAX_PATH);
    const wchar_t *target=argv[2];
    if (!size || size>=MAX_PATH || !update_helper_path(helper) || !update_same_dir(target,helper) ||
        _wcsicmp(PathFindExtensionW(target),L".exe") || !_wcsicmp(helper,target)) return 1;
    str_copy(dir,helper,MAX_PATH);
    PathRemoveFileSpecW(dir);
    if (!PathCombineW(lock_path,dir,L".longhorn-update.lock")) return 1;
    str_copy(candidate,helper,MAX_PATH);
    str_copy(backup,helper,MAX_PATH);
    wcscpy(PathFindExtensionW(candidate),L".new");
    wcscpy(PathFindExtensionW(backup),L".bak");

    ui_language_load();
    DWORD control_pid=wcstoul(argv[4],NULL,10),shell_pid=wcstoul(argv[5],NULL,10),host_pid=wcstoul(argv[6],NULL,10);
    BOOL keep=!wcscmp(argv[7],L"1"), saved=FALSE, replaced=FALSE, started=FALSE, restore_failed=FALSE;
    wchar_t archive[MAX_PATH]={0};
    HANDLE lock=CreateFileW(lock_path,GENERIC_WRITE,0,NULL,OPEN_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE|FILE_FLAG_OPEN_REPARSE_POINT,NULL);

    char old_hash[65],target_hash[65],candidate_hash[65];
    if (lock!=INVALID_HANDLE_VALUE && wait_update_process(control_pid) && wait_update_process(shell_pid) &&
        (host_pid==shell_pid || wait_update_process(host_pid)) && update_digest(helper,old_hash) &&
        update_digest(target,target_hash) && !strcmp(old_hash,target_hash) &&
        update_digest(candidate,candidate_hash)) {
        wchar_t verified[65];
        for (size_t i=0;i<ARRAYSIZE(verified);i++) verified[i]=(wchar_t)(unsigned char)candidate_hash[i];
        if (!wcscmp(verified,argv[3]) && CopyFileW(target,backup,TRUE)) {
            saved=!keep || archive_update_copy(backup,L"LonghornShell-v" LH_SHELL_VERSION L"-" WIDEN(CPU_NAME) L".exe",archive);
            if (saved) replaced=MoveFileExW(candidate,target,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
            if (!replaced) DeleteFileW(backup);
        }
    }
    wchar_t args[MAX_PATH+96];
    if (swprintf(args,ARRAYSIZE(args),L"/after=%lu /cleanup-update=\"%ls\"%ls",
            GetCurrentProcessId(),helper,shell_pid?L" /restart-shell":L"")<0) return 1;
    if (replaced) {
        started=update_launch(target,args);
        if (started) DeleteFileW(backup);
        else restore_failed=!MoveFileExW(backup,target,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }
    if (!started && !restore_failed && keep && saved) DeleteFileW(archive);
    DeleteFileW(candidate);
    if (lock!=INVALID_HANDLE_VALUE) CloseHandle(lock);
    if (started) return 0;

    wchar_t message[MAX_PATH+160];
    if (restore_failed)
        swprintf(message,ARRAYSIZE(message),BI("Update could not restart. Your previous EXE is here:\n%ls",
            "更新后无法重启。旧版 EXE 保存在：\n%ls"),backup);
    else
        str_copy(message,BI("Could not replace or restart Longhorn Shell. Your previous EXE was kept.",
            "无法替换或重启 Longhorn Shell。已保留旧版 EXE。"),ARRAYSIZE(message));
    MessageBoxW(NULL,message,BI("Longhorn Shell Update","Longhorn Shell 更新"),MB_ICONWARNING);
    if (!restore_failed) update_launch(target,args);
    return 1;
}

static BOOL update_restart_into_new(HWND owner)
{
    wchar_t self[MAX_PATH],helper[MAX_PATH],args[MAX_PATH+150],hash[65];
    DWORD size=GetModuleFileNameW(NULL,self,MAX_PATH);
    if (!update_new_path[0] || !size || size>=MAX_PATH) return FALSE;
    str_copy(helper,update_new_path,MAX_PATH);
    wcscpy(PathFindExtensionW(helper),L".exe");
    DWORD shell_pid=0,host_pid=0;
    HWND tb=FindWindowW(L"LonghornPortableTaskbar",NULL);
    HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
    if (tb) GetWindowThreadProcessId(tb,&shell_pid);
    if (host && host!=g_exhost) GetWindowThreadProcessId(host,&host_pid);
    for (size_t i=0;i<ARRAYSIZE(hash);i++) hash[i]=(wchar_t)(unsigned char)update_expected_hash[i];
    if (swprintf(args,ARRAYSIZE(args),L"/apply-update \"%ls\" %ls %lu %lu %lu %u",self,hash,
            GetCurrentProcessId(),shell_pid,host_pid,(unsigned)(reg_dword(ARCHIVE_SETTING,0)!=0))<0 ||
        !CopyFileW(self,helper,TRUE)) return FALSE;
    if (!update_launch(helper,args)) {
        DeleteFileW(helper);
        return FALSE;
    }
    update_new_path[0]=0;
    if (tb) PostMessageW(tb,WM_APP_EXIT,0,0);
    if (host_pid) PostMessageW(host,WM_CLOSE,0,0);
    DestroyWindow(owner);
    return TRUE;
}

static void update_cleanup_helper(const wchar_t *helper)
{
    wchar_t self[MAX_PATH];
    DWORD size=GetModuleFileNameW(NULL,self,MAX_PATH);
    if (!size || size>=MAX_PATH || !update_same_dir(helper,self) || !update_helper_path(helper) ||
        !_wcsicmp(helper,self)) return;
    for (int attempt=0;attempt<24;attempt++) {
        if (DeleteFileW(helper)) return;
        DWORD error=GetLastError();
        if (error!=ERROR_SHARING_VIOLATION && error!=ERROR_ACCESS_DENIED) return;
        Sleep(125);
    }
}

static void update_prompt_archive_old(HWND owner)
{
    wchar_t old_path[MAX_PATH],self[MAX_PATH],archive[MAX_PATH];
    char hash[65];
    str_copy(old_path,g_old_exe,MAX_PATH);
    g_old_exe[0]=0;
    DWORD size=GetModuleFileNameW(NULL,self,MAX_PATH);
    if (!old_path[0] || !size || size>=MAX_PATH || !_wcsicmp(old_path,self) ||
        !update_same_dir(old_path,self) || _wcsnicmp(PathFindFileNameW(old_path),L"LonghornShell-",14) ||
        _wcsicmp(PathFindExtensionW(old_path),L".exe") || !update_digest(old_path,hash)) return;
    int choice=MessageBoxW(owner,BI("Archive the previous EXE? Choose No to remove it or Cancel to leave it in this folder.",
        "要归档旧版 EXE 吗？选择“否”将移除旧版，选择“取消”将保留在当前目录。"),
        BI("Longhorn Shell Update","Longhorn Shell 更新"),MB_YESNOCANCEL|MB_DEFBUTTON1);
    if (choice==IDCANCEL) return;
    if (choice==IDYES && !archive_update_copy(old_path,PathFindFileNameW(old_path),archive)) {
        control_log(BI("Could not archive the previous EXE. It is still in the app folder.","无法归档旧版 EXE，已保留在程序目录。"));
        return;
    }
    if (!DeleteFileW(old_path))
        control_log(BI("Could not remove the previous EXE from the app folder.","无法从程序目录移除旧版 EXE。"));
}

static DWORD WINAPI update_worker(void *context)
{
    int state=get_update();
    if (!PostMessageW(context,UPDATE_MESSAGE,state,0) && update_new_path[0]) DeleteFileW(update_new_path);
    return 0;
}

static void check_update(void)
{
    if (update_thread || g_demo || g_shotdir[0]) return;
    update_thread=CreateThread(NULL,0,update_worker,g_hwnd,0,NULL);
    if (!update_thread) update_state=3;
    EnableWindow(GetDlgItem(g_hwnd,970),!update_thread);
}
