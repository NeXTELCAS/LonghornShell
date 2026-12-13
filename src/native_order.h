/* Take one bounded, read-only snapshot while Explorer's taskbar is visible.
   UI Automation is optional. No window text is stored on disk. */
#include <uiautomation.h>
typedef struct { wchar_t id[MAX_PATH],name[256]; int left; } NativeButton;
typedef struct { NativeButton buttons[128]; int count; LONG refs; } NativeBar;
static NativeBar native_bar;
static DWORD WINAPI read_native_order(void *arg)
{
    NativeBar *bar=arg;
    const CLSID cls={0xff48dba4,0x60ef,0x4201,{0xaa,0x87,0x54,0x10,0x3e,0xef,0x59,0x4e}};
    const IID iid={0x30cbe57d,0xd9d0,0x452a,{0xab,0x13,0x7a,0xc5,0xac,0x48,0x25,0xee}};
    IUIAutomation *uia=NULL;
    IUIAutomationElement *root=NULL;
    IUIAutomationCondition *all=NULL;
    IUIAutomationElementArray *items=NULL;
    HWND tray=FindWindowW(L"Shell_TrayWnd",NULL);
    if (FAILED(CoInitializeEx(NULL,COINIT_MULTITHREADED))) goto done;
    if (tray && SUCCEEDED(CoCreateInstance(&cls,NULL,CLSCTX_INPROC_SERVER,&iid,(void**)&uia)) &&
        SUCCEEDED(IUIAutomation_ElementFromHandle(uia,(UIA_HWND)tray,&root)) && root &&
        SUCCEEDED(IUIAutomation_CreateTrueCondition(uia,&all)) && all &&
        SUCCEEDED(IUIAutomationElement_FindAll(root,TreeScope_Descendants,all,&items)) && items) {
        int count=0;
        IUIAutomationElementArray_get_Length(items,&count);
        for (int i=0;i<count && i<512 && bar->count<128;i++) {
            IUIAutomationElement *item=NULL;
            if (FAILED(IUIAutomationElementArray_GetElement(items,i,&item)) || !item) continue;
            BSTR id=NULL,name=NULL;
            RECT r;
            IUIAutomationElement_get_CurrentAutomationId(item,&id);
            if (id && !_wcsnicmp(id,L"Appid:",6) &&
                SUCCEEDED(IUIAutomationElement_get_CurrentBoundingRectangle(item,&r)) && r.right>r.left) {
                NativeButton *button=&bar->buttons[bar->count++];
                button->left=r.left;
                const wchar_t *value=id+6;
                while (*value==' ') value++;
                str_copy(button->id,value,MAX_PATH);
                IUIAutomationElement_get_CurrentName(item,&name);
                if (name) str_copy(button->name,name,256);
            }
            SysFreeString(name); SysFreeString(id);
            IUIAutomationElement_Release(item);
        }
    }
    if (items) IUIAutomationElementArray_Release(items);
    if (all) IUIAutomationCondition_Release(all);
    if (root) IUIAutomationElement_Release(root);
    if (uia) IUIAutomation_Release(uia);
    CoUninitialize();
done:
    if (!InterlockedDecrement(&bar->refs)) free(bar);
    return 0;
}
static void snapshot_order(void)
{
    NativeBar *bar=calloc(1,sizeof(*bar));
    if (!bar) return;
    bar->refs=2;
    HANDLE worker=CreateThread(NULL,0,read_native_order,bar,0,NULL);
    if (!worker) { free(bar); return; }
    if (WaitForSingleObject(worker,1200)==WAIT_OBJECT_0) native_bar=*bar;
    CloseHandle(worker);
    if (!InterlockedDecrement(&bar->refs)) free(bar);
}
static int native_rank(Task *t,const wchar_t *shortcut)
{
    wchar_t label[MAX_PATH];
    str_copy(label,PathFindFileNameW(shortcut?shortcut:t->app),MAX_PATH);
    PathRemoveExtensionW(label);
    int n=(int)wcslen(label);
    for (int i=0;i<native_bar.count;i++) {
        NativeButton *b=native_bar.buttons+i;
        if ((*t->appid && !_wcsicmp(t->appid,b->id)) ||
            (*t->app && !_wcsicmp(t->app,b->id)) ||
            (n && !_wcsnicmp(b->name,label,n) && !iswalnum(b->name[n])) ||
            (*t->title && !_wcsicmp(t->title,b->name)) ||
            (!_wcsicmp(PathFindFileNameW(t->app),L"explorer.exe") && !_wcsicmp(b->id,L"Microsoft.Windows.Explorer")))
            return b->left;
    }
    return 1000000;
}
