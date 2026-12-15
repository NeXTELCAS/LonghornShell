#include "native_order.h"
#include <appmodel.h>
/* Windows owns its pins. Only read shortcuts, never rewrite Explorer's Taskband. */
typedef struct { wchar_t path[MAX_PATH],target[MAX_PATH]; } TaskPin;
static TaskPin pins[96];
static int npins;
static BOOL compact_tasks;
static DWORD group_mode(void)
{
    DWORD n=0,cb=sizeof(n);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
        L"TaskbarGlomLevel",RRF_RT_REG_DWORD,NULL,&n,&cb);
    DWORD custom=reg_dword(L"TaskGrouping",3);
    return custom<3?custom:n<=2?n:0;
}

static void load_pins(void)
{
    npins=0;
    wchar_t dir[MAX_PATH],pattern[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_APPDATA,NULL,0,dir)) ||
        !PathAppendW(dir,L"Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar") ||
        !PathCombineW(pattern,dir,L"*.lnk")) return;
    WIN32_FIND_DATAW fd;
    HANDLE search=FindFirstFileW(pattern,&fd);
    if (search==INVALID_HANDLE_VALUE) return;
    do {
        TaskPin *p=&pins[npins];
        IShellLinkW *link=NULL;
        if (!PathCombineW(p->path,dir,fd.cFileName) ||
            FAILED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&link))) continue;
        IPersistFile *file=NULL;
        if (SUCCEEDED(IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&file))) {
            p->target[0]=0;
            if (SUCCEEDED(IPersistFile_Load(file,p->path,STGM_READ)) &&
                SUCCEEDED(IShellLinkW_GetPath(link,p->target,MAX_PATH,NULL,0)) && *p->target) npins++;
            IPersistFile_Release(file);
        }
        IShellLinkW_Release(link);
    } while (npins<(int)ARRAYSIZE(pins) && FindNextFileW(search,&fd));
    FindClose(search);
}

static BOOL same_app(Task *a,Task *b)
{
    if (*a->appid && *b->appid) return !_wcsicmp(a->appid,b->appid);
    return a==b || (*a->app && !_wcsicmp(a->app,b->app));
}

static void task_identity(Task *t)
{
    DWORD pid=0,len=MAX_PATH;
    GetWindowThreadProcessId(t->h,&pid);
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if (!process) return;
    if (!QueryFullProcessImageNameW(process,0,t->app,&len)) *t->app=0;
    UINT32 id_len=MAX_PATH;
    if (GetApplicationUserModelId(process,&id_len,t->appid)!=ERROR_SUCCESS) *t->appid=0;
    FILETIME created,exit,kernel,user;
    if (GetProcessTimes(process,&created,&exit,&kernel,&user))
        t->born=((ULONGLONG)created.dwHighDateTime<<32)|created.dwLowDateTime;
    CloseHandle(process);
}

/* Keep the last live app sequence across shell restarts. Break first-run
   ties by launch time instead of foreground Z order. */
static void order_tasks(void)
{
    static wchar_t prev[128][MAX_PATH];
    static int nprev=-1;
    static ULONGLONG next_read;
    if (nprev<0) {
        for (nprev=0;nprev<128;nprev++) {
            wchar_t key[32]; swprintf(key,32,L"TaskOrder%d",nprev);
            if (!reg_str(key,prev[nprev],MAX_PATH,L"") || !*prev[nprev]) break;
        }
    }
    if (GetTickCount64()>=next_read) { load_pins(); next_read=GetTickCount64()+10000; }
    BOOL keep=reg_dword(L"KeepPins",1);
    for (int j=0;j<npins;j++) {
        TaskPin *p=pins+j;
        int i=0;
        while (i<g_ntasks && _wcsicmp(g_tasks[i].app,p->target)) i++;
        if (i==g_ntasks && keep && i<128) {
            Task *t=&g_tasks[g_ntasks++];
            memset(t,0,sizeof(*t));
            wcscpy(t->app,p->target);
            wcscpy(t->shortcut,p->path);
            str_copy(t->title,PathFindFileNameW(p->path),256);
            PathRemoveExtensionW(t->title);
        }
    }
    for (int i=0;i<g_ntasks;i++) {
        Task *t=&g_tasks[i];
        int j=0;
        while (j<npins && _wcsicmp(pins[j].target,t->app)) j++;
        t->rank=j;
        if (j==npins) {
            int k=0;
            while (k<nprev && _wcsicmp(t->app,prev[k])) k++;
            t->rank+=k;
        }
        int native=native_rank(t,j<npins?pins[j].path:NULL);
        t->rank=native<1000000?native:native+t->rank;
        Task tmp=*t;
        int k=i;
        while (k && (g_tasks[k-1].rank>tmp.rank ||
            (g_tasks[k-1].rank==tmp.rank && g_tasks[k-1].born>tmp.born))) {
            g_tasks[k]=g_tasks[k-1]; k--;
        }
        g_tasks[k]=tmp;
    }
    int n=0;
    for (int i=0;i<g_ntasks;i++) {
        Task *t=&g_tasks[i];
        if (!*t->app) continue;
        int k=0;
        while (k<n && _wcsicmp(prev[k],t->app)) k++;
        if (k<n) continue;
        if (n>=nprev || _wcsicmp(prev[n],t->app)) {
            wchar_t key[32]; swprintf(key,32,L"TaskOrder%d",n);
            wcscpy(prev[n],t->app);
            reg_set_str(key,t->app);
        }
        n++;
    }
    for (int i=n;i<nprev;i++) {
        wchar_t key[32]; swprintf(key,32,L"TaskOrder%d",i);
        RegDeleteKeyValueW(HKEY_CURRENT_USER,REG_KEY,key);
    }
    nprev=n;
}
