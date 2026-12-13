/* Independent portable control center. Only the Start button launches /start. */
#define IDC_NAV 90
#define BI(en,zh) (ui_zh ? L##zh : L##en)
static HWND g_hwnd;
static int g_cur_tab;
static HFONT g_font,g_font_bold,g_font_sub,g_font_title;
#include "control_jade.h"

static void set_resources(HWND owner,const wchar_t *action)
{
    if (g_demo || g_shotdir[0]) return;
    BOOL reset=!wcscmp(action,L"reset"), zip=!wcscmp(action,L"import");
    const wchar_t *title=tr(L"Longhorn Resources");
    PackStage tmp={0};
    ResourcePack *next=calloc(1,sizeof(*next));
    if (!next) return;
    if (!reset) {
        IFileOpenDialog *dlg=NULL;
        IShellItem *item=NULL;
        PWSTR path=NULL;
        if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,
                                    &IID_IFileOpenDialog,(void**)&dlg))) {
            MessageBoxW(owner,tr(L"Windows could not open the folder picker."),title,MB_ICONERROR);
            goto done;
        }
        IFileOpenDialog_SetTitle(dlg,zip?tr(L"Import a resource pack"):tr(L"Link a local resource folder"));
        COMDLG_FILTERSPEC types[]={{tr(L"Resource packs (*.zip)"),L"*.zip"}};
        if (zip) IFileOpenDialog_SetFileTypes(dlg,1,types);
        IFileOpenDialog_SetOptions(dlg,(zip?FOS_FILEMUSTEXIST:FOS_PICKFOLDERS)|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_DONTADDTORECENT);
        IFileOpenDialog_SetOkButtonLabel(dlg,zip?tr(L"Import"):tr(L"Link folder"));
        if (SUCCEEDED(IFileOpenDialog_Show(dlg,owner)) && SUCCEEDED(IFileOpenDialog_GetResult(dlg,&item))) {
            IShellItem_GetDisplayName(item,SIGDN_FILESYSPATH,&path);
            IShellItem_Release(item);
        }
        IFileOpenDialog_Release(dlg);
        if (!path) goto done;
        HCURSOR old=SetCursor(LoadCursorW(NULL,IDC_WAIT));
        BOOL ok=zip?pack_archive(next,path,&tmp):pack_scan(next,path,TRUE);
        wchar_t source[MAX_PATH];
        str_copy(source,path,MAX_PATH);
        SetCursor(old);
        CoTaskMemFree(path);
        if (!ok) {
            MessageBoxW(owner,zip?tr(L"Could not import this ZIP. Use a local, unencrypted ZIP with supported pictures, icons or WAV files (128 MiB maximum). Check the pack layout and file formats."):tr(L"Choose a local folder containing JPG or PNG pictures or a supported resource pack."),title,MB_ICONWARNING);
            goto done;
        }
        wchar_t prompt[800];
        _snwprintf(prompt,ARRAYSIZE(prompt),tr(L"%s\n\nWallpapers: %d     Sidebar pictures: %d\nIcons: %d     Sounds: %d\n\n%s\nYour wallpaper will stay as it is. Use only trusted media."),source,next->nw,next->ns,next->ni,next->na,
            zip?tr(L"Keep a local copy of these resources and apply now?"):tr(L"Link this folder and apply now? Keep the folder in place."));
        if (MessageBoxW(owner,prompt,title,MB_YESNO|MB_ICONQUESTION)!=IDYES) goto done;
    } else {
        if (MessageBoxW(owner,tr(L"Switch to the built-in Jade pack? Your wallpaper and files will stay as they are."),title,MB_YESNO|MB_ICONQUESTION)!=IDYES) goto done;
        if (!pack_jade(next)) {
            MessageBoxW(owner,tr(L"Could not load Jade. Check your local application data folder."),title,MB_ICONERROR);
            goto done;
        }
    }
    LONG result=reset ? RegDeleteKeyValueW(HKEY_CURRENT_USER,REG_KEY,PACK_VALUE)
        : RegSetKeyValueW(HKEY_CURRENT_USER,REG_KEY,PACK_VALUE,REG_SZ,next->root,(DWORD)((wcslen(next->root)+1)*sizeof(wchar_t)));
    if (result!=ERROR_SUCCESS && !(reset && result==ERROR_FILE_NOT_FOUND)) {
        MessageBoxW(owner,tr(L"Could not save the resource preference."),title,MB_ICONERROR);
        goto done;
    }
    pack=*next;
    tmp.root[0]=0; /* The selected ZIP is now retained for this user. */
    reset_media_cache();
    HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
    if (host && host!=g_exhost) PostMessageW(host,WM_APP_RELOAD,1,0);
    HWND taskbar=FindWindowW(L"LonghornPortableTaskbar",NULL);
    if (taskbar) PostMessageW(taskbar,WM_APP_RELOAD,1,0);
done:
    stage_drop(&tmp);
    free(next);
}

typedef struct { const wchar_t *key,*en,*zh; int def; } Option;
/* The first nine switches form the layout preset. The rest are independent. */
enum { PRESET_COUNT=9, TAB_COUNT=3 };
static const Option options[]={
    {L"StartSearch",L"Start search box",L"开始菜单搜索框",1},
    {L"AllProgramsList",L"A–Z program list",L"按字母排列所有程序",1},
    {L"TaskbarSearch",L"Taskbar search button",L"任务栏搜索按钮",1},
    {L"TaskbarDesktops",L"Desktops button",L"任务栏桌面按钮",1},
    {L"TrayOnTaskbar",L"Tray with Sidebar closed",L"侧边栏关闭时显示图标",0},
    {L"ClockOnTaskbar",L"Clock with Sidebar closed",L"侧边栏关闭时显示时间",0},
    {L"NotificationCenter",L"Notification Center",L"通知中心按钮",0},
    {L"GlassPanes",L"Translucent folder panes",L"半透明文件夹和控制面板",0},
    {L"GlassMaximized",L"Dark glass when maximized",L"最大化时使用深色玻璃",0},
    {L"HideWindowsTaskbar",L"Longhorn taskbar",L"使用 Longhorn 任务栏",1},
    {L"WindowsKeyOpensLonghornStart",L"Win opens Start",L"Win 键打开开始菜单",1},
    {L"DesktopMenu",L"Desktop context menu",L"桌面右键菜单",1},
    {L"Watermark",L"Desktop build number",L"桌面版本号",1},
    {L"PowerScreen",L"Shutdown and sign-out UI",L"关机和注销画面",1},
    {L"Sounds",L"Longhorn sounds",L"Longhorn 音效",1},
    {L"Sidebar",L"Show the Sidebar",L"显示侧边栏",1},
    {L"SidebarOnTop",L"Keep Sidebar on top",L"侧边栏置顶",1},
    {L"ClockSeconds",L"Clock second hand",L"时钟秒针",1},
    {L"CalendarMonthPictures",L"Monthly calendar pictures",L"日历使用每月图片",1},
    {L"ControlTrayIcon",L"Control icon in tray",L"控制中心托盘图标",1},
    {L"JadeFrames",L"Jade title bars",L"Jade 窗口标题栏",1},
    {L"LonghornExplorer",L"Longhorn Explorer (Win+E)",L"资源管理器 (Win+E)",1},
    {L"LonghornSettings",L"Longhorn Settings (Win+I)",L"设置 (Win+I)",1},
    {L"LonghornControlPanel",L"Longhorn Control Panel",L"Longhorn 控制面板",1},
    {L"LonghornProperties",L"Longhorn property sheets",L"Longhorn 属性页",1},
    {L"ControlPanelClassic",L"Classic Control Panel view",L"控制面板经典视图",0},
    {L"SettingsGlass",L"Transparent Settings",L"透明设置窗口",1},
};
_Static_assert(ARRAYSIZE(options)==27,"three columns of layout and independent options");

static HWND children[96];
static int pages[96], count;
static HWND add(int page,int id,const wchar_t *s,int kind,int x,int y,int w,int h)
{
    HWND b=CreateWindowExW(0,kind?L"BUTTON":L"STATIC",s,WS_CHILD|
        (kind?WS_TABSTOP|(kind==JADE_CHECK?BS_AUTOCHECKBOX:BS_PUSHBUTTON):SS_NOPREFIX),
        S(x),S(y),S(x+w)-S(x),S(y+h)-S(y),g_hwnd,(HMENU)(INT_PTR)id,g_inst,NULL);
    SendMessageW(b,WM_SETFONT,(WPARAM)g_font,FALSE);
    if (kind) SetWindowSubclass(b,jade_control,1,kind);
    pages[count]=page;
    children[count++]=b;
    return b;
}
static void group(int page,int x,int y,int w,int h,const wchar_t *name)
{
    g_groups[g_ngroups++]=(JadeGroup){page,x,y,w,h,name};
}
static void select_page(int page)
{
    g_cur_tab=page;
    for (int i=0;i<count;i++) ShowWindow(children[i],pages[i]<0 || pages[i]==page?SW_SHOWNA:SW_HIDE);
    RedrawWindow(g_hwnd,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void control_status(void)
{
    BOOL on=FindWindowW(L"LonghornPortableTaskbar",NULL)!=NULL;
    SetDlgItemTextW(g_hwnd,901,on?BI("Longhorn desktop is running","Longhorn 桌面正在运行"):BI("Windows desktop  ·  Longhorn is off","Windows 桌面  ·  Longhorn 未启动"));
    EnableWindow(GetDlgItem(g_hwnd,912),!on);
}
static void control_sync(void)
{
    wchar_t s[256];
    if (ui_zh) _snwprintf(s,256,L"%s  ·  %d 张壁纸，%d 张轮播图，%d 个图标，%d 个音效",pack.jade?L"Jade":pack.root[0]?L"自定义":L"内置图形",pack.nw,pack.ns,pack.ni,pack.na);
    else set_fact(L"resources",s,256);
    SetDlgItemTextW(g_hwnd,931,s);
    SetDlgItemTextW(g_hwnd,930,s);
    int enabled=0;
    for (int i=0;i<(int)ARRAYSIZE(options);++i) {
        BOOL on=!!reg_dword(options[i].key,options[i].def);
        CheckDlgButton(g_hwnd,1000+i,on?BST_CHECKED:BST_UNCHECKED);
        if (i<PRESET_COUNT && on) enabled++;
    }
    SetDlgItemTextW(g_hwnd,956,enabled==0?BI("Current: Longhorn 4074","当前布局　Longhorn 4074"):
        enabled==PRESET_COUNT?BI("Current: Modern","当前布局　现代"):BI("Current: Custom","当前布局　自定义"));
    const wchar_t *glass[]={BI("Clear","透明"),BI("Blurred","模糊"),BI("Frosted","磨砂")};
    for (int i=0;i<3;i++) {
        _snwprintf(s,256,L"%s%s",reg_dword(L"GlassBlur",0)==(DWORD)i?L"✓  ":L"",glass[i]);
        SetDlgItemTextW(g_hwnd,950+i,s);
    }
    control_status();
}
static void control_layout(void)
{
    SendMessageW(g_hwnd,WM_SETREDRAW,FALSE,0);
    while (count) DestroyWindow(children[--count]);
    g_ngroups=0;
    g_font=font(13,FW_NORMAL); g_font_bold=font(13,FW_BOLD);
    g_font_title=font(20,FW_BOLD); g_font_sub=font(12,FW_NORMAL);
    const wchar_t *tabs[]={BI("Overview","概览"),BI("Desktop and windows","桌面和窗口"),BI("Resources","素材包")};
    for (int i=0;i<TAB_COUNT;i++) add(-1,IDC_NAV+i,tabs[i],JADE_TAB,i*240,0,240,44);
    group(0,20,62,680,147,BI("Desktop session","桌面会话"));
    add(0,901,L"",0,40,92,614,24);
    add(0,912,BI("Start Longhorn","启动 Longhorn"),JADE_PUSH,40,120,198,36);
    add(0,913,BI("Restore Windows","恢复 Windows"),JADE_PUSH,254,120,198,36);
    add(0,911,BI("Only Start Longhorn switches desktops. Closing this window leaves the desktop as it is.","点击“启动 Longhorn”才会切换桌面。关闭本窗口不会改变当前桌面。"),0,40,170,635,30);
    group(0,20,225,680,108,BI("Language / 语言","语言 / Language"));
    add(0,903,BI("Longhorn Control, Settings and Start","控制中心、设置和开始菜单"),0,40,258,370,25);
    add(0,902,BI("简体中文","English"),JADE_PUSH,478,251,198,34);
    add(0,904,BI("Windows dialogs use the system language.","Windows 系统对话框沿用系统语言。"),0,40,294,605,26);
    group(0,20,349,680,120,BI("Current theme","当前主题"));
    add(0,930,L"",0,40,378,636,25);
    add(0,914,tr(L"Settings"),JADE_PUSH,40,414,198,34);
    add(0,915,BI("File Explorer","文件资源管理器"),JADE_PUSH,254,414,198,34);
    add(0,916,tabs[2],JADE_PUSH,468,414,208,34);
    group(1,16,54,688,167,BI("Layout presets","布局预设"));
    for (int i=0;i<PRESET_COUNT;i++) {
        const Option *o=&options[i];
        add(1,1000+i,ui_zh?o->zh:o->en,JADE_CHECK,32+222*(i%3),78+30*(i/3),216,25);
    }
    add(1,954,BI("Restore Longhorn 4074","还原 Longhorn 4074"),JADE_PUSH,32,175,210,32);
    add(1,955,BI("Modern layout","现代布局"),JADE_PUSH,254,175,210,32);
    add(1,956,L"",0,482,182,210,24);
    group(1,16,232,688,244,BI("Independent options","独立选项（不随预设改变）"));
    for (int i=PRESET_COUNT;i<(int)ARRAYSIZE(options);++i) {
        const Option *o=&options[i];
        int n=i-PRESET_COUNT;
        add(1,1000+i,ui_zh?o->zh:o->en,JADE_CHECK,32+222*(n/6),255+28*(n%6),216,24);
    }
    for (int i=0;i<3;i++) add(1,950+i,L"",JADE_PUSH,32+i*148,433,139,31);
    add(1,953,BI("Folder Options...","文件夹选项..."),JADE_PUSH,476,433,209,31);
    group(2,20,62,680,191,BI("Resource packs","素材包"));
    add(2,931,L"",0,40,96,630,30);
    add(2,932,BI("Import ZIP...","导入 ZIP..."),JADE_PUSH,40,135,198,35);
    add(2,933,BI("Link folder...","关联文件夹..."),JADE_PUSH,254,135,198,35);
    add(2,934,BI("Use Jade","使用 Jade"),JADE_PUSH,468,135,208,35);
    add(2,936,BI("Jade is built in. Import the optional Longhorn 4074 ZIP here. A linked folder must stay in place.","内置 Jade。在此导入可选的 Longhorn 4074 素材包。关联文件夹后请保留原路径。"),0,40,191,620,50);
    group(2,20,276,680,196,BI("Desktop background","桌面背景"));
    add(2,937,BI("Importing a pack leaves your Windows wallpaper unchanged. Choose a picture in Personalization and confirm to apply it. It remains after you exit Longhorn.","导入素材包会保留当前 Windows 壁纸。请在“个性化”中选择图片并确认应用。退出 Longhorn 后，壁纸会保留。"),0,40,315,610,78);
    add(2,935,BI("Choose wallpaper...","选择壁纸..."),JADE_PUSH,40,405,198,35);
    add(-1,940,BI("v0.1.1   ·   Portable   ·   Preferences are saved automatically.","v0.1.1   ·   免安装   ·   更改自动保存。"),0,26,501,510,26);
    add(-1,IDCANCEL,BI("Close","关闭"),JADE_PUSH,572,490,128,34);
    control_sync(); select_page(g_cur_tab);
    SendMessageW(g_hwnd,WM_SETREDRAW,TRUE,0);
    RedrawWindow(g_hwnd,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
    jade_rim(TRUE);
}
static void control_notify(void)
{
    HWND tb=FindWindowW(L"LonghornPortableTaskbar",NULL);
    HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
    if (tb) PostMessageW(tb,WM_APP_RELOAD,0,0);
    else if (host) PostMessageW(host,WM_APP_RELOAD,0,0);
}
static void control_size(RECT *suggested,UINT dpi)
{
    MONITORINFO m={.cbSize=sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(g_hwnd,MONITOR_DEFAULTTONEAREST),&m);
    RECT a=m.rcWork;
    int w=a.right-a.left,h=a.bottom-a.top;
    g_s=g_force_scale>0?g_force_scale:dpi/96.0;
    if (g_force_scale<=0) g_s=min(g_s,min(w/750.0,h/635.0));
    int x=suggested?suggested->left:a.left+(w-S(720))/2;
    int y=suggested?suggested->top:a.top+(h-S(540)+S(64))/2;
    SetWindowPos(g_hwnd,NULL,x,y,S(720),S(540),SWP_NOZORDER|SWP_NOACTIVATE);
    control_layout();
}
static LRESULT CALLBACK control_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); jade_page(dc); EndPaint(h,&ps); return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp,RGB(16,47,66)); SetBkColor((HDC)wp,RGB(255,255,255));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_WINDOWPOSCHANGED: jade_rim(FALSE); break;
    case WM_ACTIVATE: if (LOWORD(wp)!=WA_INACTIVE && count) control_sync(); g_frame.active=LOWORD(wp)!=WA_INACTIVE; jade_rim(TRUE); break;
    case WM_DPICHANGED: if (g_hwnd) control_size((RECT*)lp,HIWORD(wp)); return 0;
    case WM_TIMER: control_status(); return 0;
    case WM_APP_RELOAD: control_sync(); return 0;
    case WM_APP+200: control_layout(); SetFocus(GetDlgItem(h,902)); return 0;
    case WM_COMMAND: {
        int id=LOWORD(wp);
        if (HIWORD(wp)!=BN_CLICKED) break;
        if (id>=IDC_NAV && id<IDC_NAV+TAB_COUNT) { select_page(id-IDC_NAV); return 0; }
        if (id==IDCANCEL) { DestroyWindow(h); return 0; }
        if (id==902) {
            reg_set_dword(L"LanguageZH",!ui_zh); ui_language_load(); control_notify();
            PostMessageW(h,WM_APP+200,0,0); return 0;
        }
        if (id==916) { select_page(2); SetFocus(GetDlgItem(h,932)); return 0; }
        if (id>=932 && id<=934) {
            set_resources(h,id==932?L"import":id==933?L"folder":L"reset"); control_sync(); return 0;
        }
        const wchar_t *cmd=id==912?L"/start":id==913?L"/restore":id==914?L"/settings":
            id==915?L"/explorer":id==935?L"/settings appearance":id==953?L"/properties folders":NULL;
        if (cmd) {
            if (!lh_run(cmd)) MessageBoxW(h,BI("Keep both EXEs in the same folder.","请将两个 EXE 放在同一文件夹。"),L"Longhorn Control",MB_ICONERROR);
            return 0;
        }
        if (id>=1000 && id<1000+(int)ARRAYSIZE(options))
            reg_set_dword(options[id-1000].key,IsDlgButtonChecked(h,id)==BST_CHECKED);
        else if (id>=950 && id<=952) reg_set_dword(L"GlassBlur",id-950);
        else if (id==954 || id==955) {
            for (int i=0;i<PRESET_COUNT;i++) reg_set_dword(options[i].key,id==955);
        } else break;
        control_sync();
        RedrawWindow(h,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        control_notify(); return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static int control_main(void)
{
    HANDLE mx=CreateMutexW(NULL,TRUE,L"Local\\LonghornPortableControl-4074");
    if (mx && GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND prev=NULL;
        for (int i=0;i<50 && !prev;i++) { prev=FindWindowW(L"LonghornControlWnd",NULL); if (!prev) Sleep(40); }
        if (prev) { ShowWindow(prev,SW_RESTORE); SetForegroundWindow(prev); }
        return 0;
    }
    OleInitialize(NULL);
    INITCOMMONCONTROLSEX cc={sizeof(cc),ICC_STANDARD_CLASSES}; InitCommonControlsEx(&cc);
    pack_load();
    const wchar_t *art[]={L"pl-computer",L"sm-settings",L"m-folder",L"pl-photos",L"lhflag"};
    for (int i=0;i<5;i++) img_load(art[i],&ctrl_images[i]);
    WNDCLASSW wc={.hInstance=g_inst,.lpfnWndProc=control_proc,.lpszClassName=L"LonghornControlWnd",
        .hCursor=LoadCursorW(NULL,IDC_ARROW),.hIcon=LoadIconW(g_inst,MAKEINTRESOURCEW(1))};
    if (!RegisterClassW(&wc)) return 1;
    g_hwnd=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"Longhorn Control",WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,0,0,1,1,NULL,NULL,g_inst,NULL);
    wc.lpfnWndProc=jade_proc; wc.lpszClassName=L"LonghornControlRim";
    if (!g_hwnd || !RegisterClassW(&wc)) return 1;
    g_rim=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,g_hwnd,NULL,g_inst,NULL);
    if (!g_rim) return 1;
    control_size(NULL,GetDpiForWindow(g_hwnd));
    ShowWindow(g_hwnd,SW_SHOW); jade_rim(TRUE); SetTimer(g_hwnd,1,1200,NULL);
    MSG m;
    while (GetMessageW(&m,NULL,0,0)>0) {
        if (m.message==WM_KEYDOWN && m.wParam==VK_TAB && GetKeyState(VK_CONTROL)<0) {
            select_page((g_cur_tab+(GetKeyState(VK_SHIFT)<0?TAB_COUNT-1:1))%TAB_COUNT);
            SetFocus(GetDlgItem(g_hwnd,IDC_NAV+g_cur_tab)); continue;
        }
        if (!IsDialogMessageW(g_hwnd,&m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    OleUninitialize();
    return 0;
}
