/* Independent portable controller. Opening the dialog never starts the shell. */
static const wchar_t *const control_options[]={
    L"Sidebar",L"JadeFrames",L"Sounds",L"WindowsKeyOpensLonghornStart",L"LonghornExplorer",L"LonghornSettings"
};
static BOOL control_cn;
static HFONT control_title;
static HWND control_taskbar(void) { return FindWindowW(L"LonghornPortableTaskbar",NULL); }

static void control_status(HWND h)
{
    BOOL running=control_taskbar()!=NULL;
    const wchar_t *status=running ?
        (control_cn?L"Longhorn 桌面正在运行":L"Longhorn desktop is running") :
        (control_cn?L"Windows 桌面  ·  Longhorn 未启动":L"Windows desktop  ·  Longhorn is off");
    SetDlgItemTextW(h,901,status);
    EnableWindow(GetDlgItem(h,912),!running);
    SetDlgItemTextW(h,911,running?
        (control_cn?L"关闭面板不会退出桌面。点击“恢复 Windows”即可退出 Longhorn。":L"Closing this panel leaves Longhorn running. Restore Windows to exit."):
        (control_cn?L"只有点击“启动 Longhorn”后才会切换任务栏、开始菜单和快捷键。":L"Your taskbar, Start menu and shortcuts stay unchanged until you start Longhorn."));
}
static void control_sync(HWND h)
{
    for (int i=0;i<(int)ARRAYSIZE(control_options);++i)
        CheckDlgButton(h,921+i,reg_dword(control_options[i],1)?BST_CHECKED:BST_UNCHECKED);
    pack_load();
    wchar_t text[300];
    set_fact(L"resources",text,ARRAYSIZE(text));
    if (control_cn && pack.root[0])
        _snwprintf(text,ARRAYSIZE(text),L"%s  ·  %d 张壁纸，%d 张轮播图，%d 个图标，%d 个音效",
            pack.jade?L"Jade":L"自定义",pack.nw,pack.ns,pack.ni,pack.na);
    SetDlgItemTextW(h,931,text);
}
static void control_language(HWND h)
{
    static const struct { int id; const wchar_t *cn,*en; } labels[]={
        {900,L"Longhorn 控制中心",L"Longhorn Control"},
        {902,L"English",L"简体中文"},
        {910,L"桌面控制",L"Desktop"},
        {912,L"启动 Longhorn",L"Start Longhorn"},
        {913,L"恢复 Windows",L"Restore Windows"},
        {914,L"更多设置...",L"More settings..."},
        {920,L"桌面与窗口",L"Desktop and windows"},
        {921,L"侧边栏",L"Sidebar"},{922,L"Jade 窗口标题栏",L"Jade title bars"},{923,L"音效",L"Sounds"},
        {924,L"Win 开始菜单",L"Win  Start menu"},{925,L"Win+E 资源管理器",L"Win+E  Explorer"},{926,L"Win+I 设置",L"Win+I  Settings"},
        {930,L"素材包",L"Resource packs"},{932,L"导入 ZIP...",L"Import ZIP..."},
        {933,L"关联文件夹...",L"Link folder..."},{934,L"使用 Jade",L"Use Jade"},
        {935,L"选择壁纸...",L"Wallpaper..."},{940,L"v0.1.0  ·  免安装  ·  更换壁纸需单独确认",L"v0.1.0  ·  Portable  ·  Wallpaper changes require confirmation."},
        {IDCANCEL,L"关闭",L"Close"}
    };
    for (size_t i=0;i<ARRAYSIZE(labels);i++)
        SetDlgItemTextW(h,labels[i].id,control_cn?labels[i].cn:labels[i].en);
    control_status(h);
    control_sync(h);
}
static INT_PTR CALLBACK control_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    switch(msg) {
    case WM_INITDIALOG: {
        LOGFONTW lf={0};
        GetObjectW((HFONT)SendMessageW(h,WM_GETFONT,0,0),sizeof(lf),&lf);
        lf.lfHeight=MulDiv(lf.lfHeight,14,9);
        lf.lfWeight=FW_SEMIBOLD;
        control_title=CreateFontIndirectW(&lf);
        SendDlgItemMessageW(h,900,WM_SETFONT,(WPARAM)control_title,TRUE);
        SendMessageW(h,WM_SETICON,ICON_BIG,(LPARAM)LoadIconW(g_inst,MAKEINTRESOURCEW(1)));
        control_cn=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_CHINESE;
        control_language(h);
        SetTimer(h,1,500,NULL);
        SetFocus(GetDlgItem(h,IDCANCEL));
        return FALSE;
    }
    case WM_TIMER:
        if (IsWindowEnabled(GetDlgItem(h,912))==(control_taskbar()!=NULL)) control_status(h);
        return TRUE;
    case WM_ACTIVATE:
        if (LOWORD(wp)!=WA_INACTIVE && control_title) control_sync(h);
        return FALSE;
    case WM_CLOSE: EndDialog(h,0); return TRUE;
    case WM_DESTROY: KillTimer(h,1); DeleteObject(control_title); control_title=NULL; return TRUE;
    case WM_COMMAND: {
        int id=LOWORD(wp);
        if (HIWORD(wp)!=BN_CLICKED) return FALSE;
        if (id==IDCANCEL) { EndDialog(h,0); return TRUE; }
        if (id==902) { control_cn=!control_cn; control_language(h); return TRUE; }
        if (id>=921 && id<=926) {
            const wchar_t *key=control_options[id-921];
            reg_set_dword(key,IsDlgButtonChecked(h,id)==BST_CHECKED);
            HWND tb=control_taskbar();
            if (tb) PostMessageW(tb,WM_APP_RELOAD,0,0);
            return TRUE;
        }
        if (id>=932 && id<=934) {
            set_resources(h,id==932?L"import":id==933?L"folder":L"reset");
            control_sync(h);
            return TRUE;
        }
        const wchar_t *cmd=NULL;
        if (id==912 && !control_taskbar()) cmd=L"/start";
        if (id==913) cmd=L"/restore";
        if (id==914) cmd=L"/settings longhorn";
        if (id==935) cmd=L"/settings appearance";
        if (!cmd) return FALSE;
        if (!lh_run(cmd)) MessageBoxW(h,control_cn?L"无法启动程序。":L"Could not start the program.",L"Longhorn Control",MB_ICONERROR);
        else if (id==912) ShowWindow(h,SW_MINIMIZE);
        return TRUE;
    }
    }
    return FALSE;
}

static int control_main(void)
{
    HWND existing=FindWindowW(L"#32770",L"Longhorn Control");
    if (existing) { ShowWindow(existing,SW_RESTORE); SetForegroundWindow(existing); return 0; }
    HRESULT hr=OleInitialize(NULL);
    INITCOMMONCONTROLSEX icc={sizeof(icc),ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    INT_PTR result=DialogBoxParamW(g_inst,MAKEINTRESOURCEW(702),NULL,control_proc,0);
    if (SUCCEEDED(hr)) OleUninitialize();
    return result==-1;
}
