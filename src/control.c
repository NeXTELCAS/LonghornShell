/* Independent portable control center (v0.1.9, left-right Jade layout with hover help & Experimental tab).
   Only the Start button launches /start. */
#define IDC_NAV 90
#define BI(en,zh) (ui_zh ? L##zh : L##en)
static HWND g_hwnd, g_edit_log;
static HBRUSH g_log_brush, g_warn_brush, g_log_w11_brush, g_warn_w11_brush, g_win11_brush, g_jade_brush;
static int g_cur_tab;
static HFONT g_font,g_font_bold,g_font_sub,g_font_title;
static wchar_t g_log_buf[8192];
#include "control_jade.h"
#include "theme_download.h"
#include "update.h"
#include "theme_list.h"

static void control_log(const wchar_t *msg)
{
    if (!msg || !*msg) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t line[512];
    _snwprintf(line,ARRAYSIZE(line),L"%02u:%02u:%02u  %s\r\n",st.wHour,st.wMinute,st.wSecond,msg);
    line[ARRAYSIZE(line)-1]=0;
    size_t cur=wcslen(g_log_buf), addlen=wcslen(line);
    if (cur+addlen+1>=ARRAYSIZE(g_log_buf)) {
        const wchar_t *cut=wcschr(g_log_buf+ARRAYSIZE(g_log_buf)/2,L'\n');
        if (cut && cut[1]) memmove(g_log_buf,cut+1,(wcslen(cut+1)+1)*sizeof(wchar_t));
        else g_log_buf[0]=0;
        cur=wcslen(g_log_buf);
    }
    if (cur+addlen+1<ARRAYSIZE(g_log_buf)) wcscat(g_log_buf,line);
    if (g_edit_log && IsWindow(g_edit_log)) {
        SetWindowTextW(g_edit_log,g_log_buf);
        int len=GetWindowTextLengthW(g_edit_log);
        SendMessageW(g_edit_log,EM_SETSEL,len,len);
        SendMessageW(g_edit_log,EM_SCROLLCARET,0,0);
    }
}

static void control_os_info(wchar_t *out,size_t n)
{
    HKEY k;
    DWORD build=win_build_number();
    wchar_t disp[32]={0};
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",0,KEY_READ,&k)==ERROR_SUCCESS) {
        DWORD cb=sizeof(disp), type=0;
        if (RegQueryValueExW(k,L"DisplayVersion",NULL,&type,(BYTE*)disp,&cb)!=ERROR_SUCCESS || !disp[0]) {
            cb=sizeof(disp);
            RegQueryValueExW(k,L"ReleaseId",NULL,&type,(BYTE*)disp,&cb);
        }
        RegCloseKey(k);
    }
    const wchar_t *osname=is_win11()?L"Windows 11":L"Windows 10";
    const wchar_t *arch=
#if defined(_M_ARM64) || defined(__aarch64__)
        L"ARM64";
#else
        L"x64";
#endif
    _snwprintf(out,n,BI("System: %s%s%s (Build %lu, %s)  ·  Portable","系统环境：%s%s%s (Build %lu, %s)  ·  免安装便携版"),
        osname,disp[0]?L" ":L"",disp[0]?disp:L"",(unsigned long)build,arch);
    out[n-1]=0;
}

static void set_resources(HWND owner,const wchar_t *action,const wchar_t *downloaded)
{
    if (g_demo || g_shotdir[0]) return;
    BOOL reset=!wcscmp(action,L"reset"), zip=!wcscmp(action,L"import");
    const wchar_t *title=tr(L"Longhorn Resources");
    PackStage tmp={0};
    ResourcePack *next=calloc(1,sizeof(*next));
    if (!next) return;
    wchar_t source[MAX_PATH]={0};
    BOOL reuse=!wcscmp(action,L"switch");
    if (reuse) {
        if (!pack_scan(next,downloaded,TRUE)) {
            MessageBoxW(owner,BI("Cannot read this theme. Check its folder.","无法读取此主题，请检查主题目录。"),title,MB_ICONWARNING);
            goto done;
        }
    } else if (!reset) {
        BOOL ok;
        if (downloaded) {
            str_copy(source,downloaded,MAX_PATH);
            ok=stage_unpack(&tmp,fetch_bytes,ORIGINAL_BYTES) && pack_scan(next,tmp.root,TRUE) &&
                original_pack(next);
        } else {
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
            ok=zip?pack_archive(next,path,&tmp):pack_scan(next,path,TRUE);
            str_copy(source,path,MAX_PATH);
            SetCursor(old);
            CoTaskMemFree(path);
        }
        if (!ok) {
            MessageBoxW(owner,zip?tr(L"Could not import this ZIP. Use a local, unencrypted ZIP with supported pictures, icons or WAV files (128 MiB maximum). Check the pack layout and file formats."):tr(L"Choose a local folder containing JPG or PNG pictures or a supported resource pack."),title,MB_ICONWARNING);
            goto done;
        }
        wchar_t prompt[800];
        _snwprintf(prompt,ARRAYSIZE(prompt),BI("%s\n\nWallpapers: %d     Sidebar slides: %d     Calendar photos: %d\nIcons: %d     Sounds: %d     Cursors: %d\n\n%s\nYour wallpaper will stay as it is. Use only trusted media.","%s\n\n壁纸：%d     侧边栏轮播图：%d     日历配图：%d\n图标：%d     音效：%d     光标：%d\n\n%s\n当前桌面壁纸保持不变。请仅使用可信来源素材。"),source,next->nw,next->ns,next->nc,next->ni,next->na,next->ncur,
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
    using_original=original_pack(&pack);
    remember_theme(reuse?NULL:source);
    theme_list();
    tmp.root[0]=0; /* The selected ZIP is now retained for this user. */
    reset_media_cache();
    img_free(&g_st_bg);
    g_st_bg_tried=FALSE;
    img_free(&ctrl_images[5]);
    img_load(L"aurora",&ctrl_images[5]);
    control_log(reset?BI("Switched to the built-in Jade resource pack.","已切换到内置 Jade 素材包。"):
        using_original?BI("Applied the Longhorn 4074 resource pack.","已应用 Longhorn 4074 原版素材包。"):
        BI("Applied custom resource pack.","已应用自定义素材包。"));
    HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
    if (host && host!=g_exhost) PostMessageW(host,WM_APP_RELOAD,1,0);
    HWND taskbar=FindWindowW(L"LonghornPortableTaskbar",NULL);
    if (taskbar) PostMessageW(taskbar,WM_APP_RELOAD,1,0);
done:
    stage_drop(&tmp);
    free(next);
}

typedef struct { const wchar_t *key,*en,*zh,*hen,*hzh; int def,group; BOOL preset; } Option;
enum { TAB_COUNT=5 };
static const Option options[]={
    /* Group 0: Taskbar & Start menu (10 items) */
    {L"HideWindowsTaskbar",L"Use Longhorn taskbar (uncheck for Windows)",L"使用 Longhorn 任务栏（取消恢复原生）",
     L"Replaces the Windows 10/11 taskbar with the Build 4074 Jade taskbar while the shell is running. Uncheck to keep the native Windows taskbar alongside Longhorn Sidebar and Explorer.",
     L"运行外壳时隐藏 Windows 10/11 原生任务栏并显示 Longhorn 4074 Jade 任务栏。取消勾选可保留原生任务栏，仅使用 Longhorn 侧边栏与资源管理器。",1,0,FALSE},
    {L"WindowsKeyOpensLonghornStart",L"Win key opens Longhorn Start menu",L"Win 键打开 Longhorn 开始菜单",
     L"Intercepts the single Windows key press so it opens the Longhorn 4074 Start menu instead of the Windows 10/11 Start menu. Combo shortcuts like Win+R or Win+D continue working normally.",
     L"按下单独的 Windows 键时弹出 Longhorn 4074 开始菜单，而非 Windows 10/11 原生开始菜单；Win+R、Win+D 等组合键仍按系统原样工作。",1,0,FALSE},
    {L"StartSearch",L"Start menu search box",L"开始菜单搜索框",
     L"Adds a quick search bar inside the Longhorn Start menu so you can filter installed apps and jump directly to Windows search results without leaving the menu.",
     L"在 Longhorn 开始菜单底部显示搜索栏，可直接输入关键词快速查找已安装程序或跳转系统文件搜索，适合习惯现代搜索流的用户。",1,0,TRUE},
    {L"AllProgramsList",L"A–Z program list (uncheck for cascading)",L"所有程序按 A–Z 排列（取消用级联）",
     L"Shows All Programs as an alphabetical A–Z scrolling list like Windows 10/11. Uncheck to use the classic Longhorn/XP multi-column cascading flyout menus.",
     L"将“所有程序”以按字母 A–Z 排序的滚动列表展示；取消勾选则恢复 Longhorn 4074 / XP 原版风格的多级级联弹出菜单。",1,0,TRUE},
    {L"TaskbarSearch",L"Taskbar search button",L"任务栏搜索按钮",
     L"Displays a dedicated magnifier search button next to the Start pill on the Longhorn taskbar for quick access to system search.",
     L"在 Longhorn 任务栏的 Start 按钮旁增加一个独立的搜索图标，点击即可快速唤出搜索界面。",1,0,TRUE},
    {L"TaskbarDesktops",L"Taskbar virtual desktops button",L"任务栏虚拟桌面按钮",
     L"Adds a Task View / Virtual Desktops switcher button on the Longhorn taskbar so you can manage Windows 10/11 virtual desktops with one click.",
     L"在 Longhorn 任务栏上显示虚拟桌面/任务视图切换按钮，方便在多工作区之间一键切换。",1,0,TRUE},
    {L"TrayOnTaskbar",L"Show tray on taskbar when Sidebar closed",L"收起侧边栏时在任务栏显示托盘",
     L"Moves the notification tray icons onto the bottom taskbar whenever the Longhorn Sidebar is hidden or collapsed, ensuring tray apps stay accessible.",
     L"当 Longhorn 侧边栏处于关闭或收起状态时，自动将系统托盘图标迁回底部任务栏右侧，避免找不到后台程序图标。",0,0,TRUE},
    {L"ClockOnTaskbar",L"Show clock on taskbar when Sidebar closed",L"收起侧边栏时在任务栏显示时间",
     L"Displays a compact digital clock on the bottom taskbar whenever the Longhorn Sidebar (which hosts the analog Jade clock) is turned off.",
     L"收起或关闭带有模拟时钟的 Longhorn 侧边栏时，在底部任务栏右下角显示简洁的数字时钟。",0,0,TRUE},
    {L"NotificationCenter",L"Show Notification Center button",L"显示通知中心按钮",
     L"Shows a Notification / Action Center toggle icon on the taskbar/tray strip (Win+N on Windows 11, Win+A on Windows 10).",
     L"在任务栏或托盘区域保留系统通知/操作中心入口按钮（Windows 11 为 Win+N，Windows 10 为 Win+A）。",0,0,TRUE},
    {L"ControlTrayIcon",L"Show Control Center icon in tray",L"在托盘显示 Longhorn 控制中心",
     L"Places a small Longhorn flag icon in the system notification area so you can reopen this Control Center or restore Windows with a right-click.",
     L"在系统托盘区显示一个 Longhorn 旗帜图标，方便随时双击重新打开本控制中心，或右键快速恢复 Windows 原生桌面。",1,0,FALSE},
    {L"TaskbarThumbnails",L"Taskbar live thumbnail previews",L"任务栏悬停实时缩略图预览",
     L"Shows a dark-glass Build 4074 DWM live thumbnail card with window title and quick close button when hovering over taskbar buttons.",
     L"鼠标悬停在任务栏窗口按钮上时，弹出 Build 4074 深色玻璃 DWM 实时缩略图卡片，支持预览内容与快捷关闭。",1,0,FALSE},
    {L"LonghornSwitcher",L"Longhorn glass Alt+Tab switcher",L"Longhorn 玻璃 Alt+Tab 窗口切换",
     L"Replaces Alt+Tab with a horizontal Build 4074 glass carousel featuring live DWM window thumbnails, glowing active card, and wheel/click switching.",
     L"按 Alt+Tab 时弹出 Build 4074 横向玻璃 DWM 缩略图切换器，居中放大高亮当前窗口，支持键盘、滚轮和鼠标点击切换。",1,0,FALSE},
    /* Group 1: Sidebar, windows & desktop (19 items) */
    {L"Sidebar",L"Show Longhorn Sidebar",L"显示 Longhorn 侧边栏",
     L"Displays the iconic Build 4074 right-hand Jade Sidebar with the analog clock, photo slide show, quick launch tiles, and tray strip.",
     L"在屏幕右侧显示经典的 Build 4074 Jade 侧边栏，包含模拟表盘时钟、照片轮播磁贴、快捷启动区与托盘栏。",1,1,FALSE},
    {L"SidebarOnTop",L"Keep Sidebar on top",L"侧边栏置顶",
     L"Reserves desktop work area and keeps the Longhorn Sidebar visible above normal windows. Uncheck if you want maximized windows to cover it.",
     L"让 Longhorn 侧边栏保持置顶并保留工作区边距；取消勾选后普通窗口或最大化窗口可覆盖在侧边栏之上。",1,1,FALSE},
    {L"ClockSeconds",L"Analog clock second hand",L"模拟时钟秒针",
     L"Animates a smooth sweeping second hand on the Sidebar analog clock tile. Disable to slightly reduce idle redraws on battery or low-power VMs.",
     L"在侧边栏模拟时钟表盘上绘制实时走动的秒针；在虚拟机或低功耗笔记本上取消勾选可略微降低空闲重绘开销。",1,1,FALSE},
    {L"CalendarMonthPictures",L"Monthly calendar pictures",L"日历每月配图",
     L"Shows the Longhorn 4074 seasonal banner picture at the top of the clock/calendar flyout when clicking the Sidebar clock.",
     L"点击侧边栏时钟弹出日历浮层时，在顶部显示对应月份的 Longhorn 4074 风格主题配图。",1,1,FALSE},
    {L"JadeFrames",L"Jade colors for system title bars (Win11)",L"系统标题栏 Jade 配色边框 (Win11)",
     L"Applies matching Jade blue-teal accent colors to standard Windows 11 DWM title bars and borders (Windows 10 does not expose per-window DWM caption tinting; Longhorn windows still use Jade glass).",
     L"为 Windows 11 常规应用程序的 DWM 标题栏和边框套用与 Longhorn Jade 一致的蓝绿色调（Windows 10 不支持单窗口 DWM 标题栏着色，但 Longhorn 自带窗口仍正常使用 Jade 玻璃）。",1,1,FALSE},
    {L"LonghornExplorer",L"Use Longhorn Explorer (Win+E)",L"使用 Longhorn 资源管理器 (Win+E)",
     L"Opens the built-in Longhorn 4074 File Explorer (with glass header, blue Aurora band, filter pane, and tabs) when pressing Win+E or opening folders from the shell.",
     L"按 Win+E 或从外壳打开文件夹时，启动内置的 Longhorn 4074 资源管理器（含玻璃顶栏、v3.3 蓝色极光横幅、筛选栏与多标签页）。",1,1,FALSE},
    {L"LonghornSettings",L"Use Longhorn Settings (Win+I)",L"使用 Longhorn 设置 (Win+I)",
     L"Routes Win+I and shell settings links to the Longhorn Jade Settings window instead of the default Windows 10/11 Settings app.",
     L"按 Win+I 或从开始菜单点击“设置”时，打开 Longhorn 风格的 Jade 设置窗口，而非 Windows 10/11 默认现代设置。",1,1,FALSE},
    {L"SettingsGlass",L"Transparent Settings window",L"设置窗口独立使用清透玻璃",
     L"Keeps the Longhorn Settings window rendered with an independent clear layered glass surface even when Explorer panes are set to opaque.",
     L"让 Longhorn 设置窗口独立启用清透分层玻璃效果，即使资源管理器主体面板使用原版实色背景也不受影响。",1,1,FALSE},
    {L"LonghornControlPanel",L"Use Longhorn Control Panel",L"使用 Longhorn 控制面板",
     L"Renders Control Panel inside the Longhorn Explorer frame using the 4074 category layout and task links.",
     L"在 Longhorn 资源管理器窗口中以 Build 4074 分类视图和任务链接样式呈现控制面板。",1,1,FALSE},
    {L"ControlPanelClassic",L"Classic Control Panel view",L"控制面板使用经典视图",
     L"Opens Control Panel directly in the classic icon grid view instead of the 4074 category home page.",
     L"打开控制面板时直接显示传统的经典图标平铺视图，而不是 Build 4074 的分类主页。",0,1,FALSE},
    {L"LonghornProperties",L"Use Longhorn property sheets",L"使用 Longhorn 属性窗口",
     L"Uses Longhorn-styled Display, Folder Options, Taskbar, and System property sheets when opened from the shell or Control Panel.",
     L"从桌面右键、任务栏或控制面板打开显示、文件夹选项、任务栏与系统属性时，使用 Longhorn 风格的属性对话框。",1,1,FALSE},
    {L"DesktopMenu",L"Use Longhorn desktop context menu",L"使用 Longhorn 桌面右键菜单",
     L"Shows a Longhorn-themed context menu on desktop right-click with direct shortcuts to Longhorn Display Properties and Settings.",
     L"在桌面空白处右键时显示 Longhorn 风格菜单，并提供直达 Longhorn 显示属性与外壳设置的快捷项。",1,1,FALSE},
    {L"Watermark",L"Build 4074 desktop watermark",L"Build 4074 桌面水印",
     L"Draws the classic bottom-right evaluation watermark (“Longhorn Build 4074”) on the desktop wallpaper layer without modifying system files.",
     L"在桌面右下角绘制经典的 Build 4074 测试版水印，仅在桌面层叠加绘制，不修改系统内核或注册表测试签名。",1,1,FALSE},
    {L"Sounds",L"Longhorn shell sounds",L"外壳交互音效",
     L"Plays authentic Longhorn 4074 WAV sounds for menu popups, Explorer navigation, Sidebar toggle, and logoff/shutdown transitions.",
     L"在菜单展开、资源管理器导航、侧边栏切换以及注销/关机过渡时播放 Longhorn 4074 交互音效。",1,1,FALSE},
    {L"GlassPanes",L"Translucent folder & nav panes (Clear)",L"清透模式下让文件区和导航栏半透明",
     L"Extends translucency into the Explorer folder tree, filter pane, and file list when using Clear Jade glass mode (Extended Glass style).",
     L"在 Jade 清透玻璃模式下，将半透明效果从标题栏延伸至左侧文件夹树、筛选栏与文件列表区（即“扩展·整窗半透明”风格）。",0,1,TRUE},
    {L"GlassMaximized",L"Dark translucent title bar when maximized",L"清透模式下最大化保留深色半透明标题栏",
     L"Keeps maximized Longhorn Explorer windows topped with a dark translucent glass header instead of turning completely opaque.",
     L"最大化 Longhorn 资源管理器窗口时，仍保留深色半透明玻璃标题栏，而非切换为完全不透明的纯色顶栏。",0,1,TRUE},
    {L"JadeChromeOverlay",L"4074 glass chrome on third-party windows",L"第三方窗口 4074 玻璃标题栏叠层",
     L"Draws a pure user-mode Build 4074 Jade glass reflection and recessed 3D Minimize/Maximize/Close overlay on standard third-party windows (zero DLL injection).",
     L"纯用户态在常规第三方窗口标题栏上叠加 Build 4074 Jade 玻璃反光与立体凹槽最小化/最大化/关闭按钮，零注入且安全可随时关闭。",1,1,FALSE},
    {L"ExplorerPreviewPane",L"Explorer bottom 4074 preview & metadata bar",L"资源管理器底部 4074 预览与属性栏",
     L"Shows the classic Build 4074 blue-jade preview & metadata strip at the bottom of Longhorn Explorer displaying selected file details, size, and date.",
     L"在 Longhorn 资源管理器底部显示经典的 Build 4074 蓝绿色预览与元数据栏，实时展示选中文件的图标、类型、大小与修改时间。",1,1,FALSE},
    {L"LiveAuroraWallpaper",L"Animated 4074 Aurora live wallpaper",L"动态 4074 Aurora 极光壁纸",
     L"Renders an animated Build 4074 Aurora ribbon canvas behind your desktop icons via WorkerW, automatically pausing while full-screen apps run.",
     L"通过 WorkerW 在桌面图标底层实时渲染流动的 Build 4074 Aurora 极光光带，并在全屏应用运行时自动暂停以节省资源。",0,1,FALSE},
    /* Group 2: Left-bottom card extras (3 items) */
    {L"LonghornRunDialog",L"Build 4074 Run dialog (Win+R)",L"Build 4074 运行对话框 (Win+R)",
     L"Replaces Win+R and Start menu Run with the Build 4074 Jade/Aurora Run dialog featuring command history (MRU) and Browse.",
     L"按 Win+R 或从开始菜单点击“运行”时，弹出 Build 4074 Jade 极光横幅风格运行对话框，支持历史记录与浏览选择程序。",1,2,FALSE},
    {L"MultiMonTaskbar",L"Secondary-monitor Longhorn taskbars",L"多显示器副屏 Longhorn 任务栏",
     L"Displays matching Longhorn 4074 Jade glass taskbars on secondary monitors with per-monitor DPI scaling.",
     L"在多显示器环境下的副屏底部同步绘制 Longhorn 4074 Jade 玻璃任务栏，支持单屏独立 DPI 缩放。",1,2,FALSE},
    {L"LonghornCursors",L"Build 4074 Aero cursor scheme",L"Build 4074 Aero 光标方案",
     L"Applies the 13 authentic Build 4074 Aero cursors from the active resource pack in pure user mode, automatically backing up and restoring your Windows cursors on exit.",
     L"纯用户态套用当前素材包中的 13 个原版 Build 4074 Aero 光标，首次启用自动备份原光标，退出或恢复时自动还原。",0,2,FALSE},
    /* Group 3: Startup & power transitions (3 items) */
    {L"BootScreen",L"Play Longhorn boot logo animation on sign-in",L"登录时播放 Longhorn 徽标与橙色进度条动画",
     L"Plays a short full-screen Build 4074 boot logo and scrolling orange progress bar animation when starting the Longhorn shell. Purely user-mode; never modifies UEFI or BCD.",
     L"启动 Longhorn 外壳时全屏播放 Build 4074 经典徽标与橙色滚动进度条过渡动画。完全运行在用户态，绝不修改 UEFI 或 BCD 引导项。",1,3,FALSE},
    {L"LogonScreen",L"Show Aurora welcome screen (Waiting for DIMS...)",L"显示 Aurora 欢迎画面（Waiting for DIMS...）",
     L"Displays the Build 4074 Aurora welcome overlay (“Waiting for DIMS...”) right after launching the shell, recreating the iconic Longhorn sign-in feel safely.",
     L"进入 Longhorn 桌面时显示标志性的 Aurora 极光欢迎过渡画面（Waiting for DIMS...），安全复刻 4074 登录氛围。",1,3,FALSE},
    {L"PowerScreen",L"Show Aurora screen on restart, shut down or sign out",L"从 Longhorn 菜单重启、关机或注销时显示过渡画面",
     L"Shows the matching Longhorn Aurora status screen whenever you trigger Restart, Shut Down, or Sign Out from the Longhorn Start menu.",
     L"通过 Longhorn 开始菜单执行重启、关机或注销操作时，显示与之配套的 Aurora 极光全屏状态过渡画面。",1,3,FALSE},
};

static void hover_info(int id, const wchar_t **title, const wchar_t **desc, BOOL *danger)
{
    *danger=FALSE;
    if (id>=1000 && id<1000+(int)ARRAYSIZE(options)) {
        const Option *o=&options[id-1000];
        *title=ui_zh?o->zh:o->en;
        *desc=ui_zh?o->hzh:o->hen;
        return;
    }
    switch (id) {
    case IDC_NAV+0:
        *title=BI("Overview","概览");
        *desc=BI("Shows your Windows 10/11 version, active shell status, loaded resource pack, quick actions, one-click presets, and live activity log.",
                 "查看当前 Windows 10/11 系统信息、外壳运行状态、已加载素材包与更新状态，提供一键启停、预设切换以及实时操作日志。");
        return;
    case IDC_NAV+1:
        *title=BI("Desktop & windows","桌面与窗口");
        *desc=BI("Fine-tune the Longhorn taskbar, Start menu, Sidebar, Explorer glass style, window grouping, and desktop overlays individually.",
                 "精细微调 Longhorn 任务栏、开始菜单、侧边栏、资源管理器玻璃效果、窗口合并方式以及桌面水印和音效。");
        return;
    case IDC_NAV+2:
        *title=BI("Resources & themes","素材包与主题");
        *desc=BI("Download the Longhorn 4074 resource pack from GitHub, import local ZIP archives, link custom folders, or switch back to the built-in Jade pack.",
                 "从 GitHub 下载 Longhorn 4074 原版素材包、手动导入本地 ZIP 压缩包、关联自定义目录，或随时切回内置 Jade 图形包。");
        return;
    case IDC_NAV+3:
        *title=BI("Startup & power","启动与关机");
        *desc=BI("Configure user-mode boot logo and Aurora welcome/power transition screens, and preview any full-screen effect safely without logging out.",
                 "配置用户态启动徽标动画与 Aurora 欢迎/关机过渡画面，无需真正重启或注销即可随时全屏预览每项视觉效果。");
        return;
    case IDC_NAV+4:
        *danger=TRUE;
        *title=BI("Experimental (High Risk)","实验性栏目（高风险）");
        *desc=BI("Advanced logon and system-component experiments including official Credential Provider tiles and 1:1 LogonUI replacement. Strongly recommended for VMs only.",
                 "包含官方 Credential Provider 登录磁贴以及 1:1 替换 LogonUI 系统组件等高风险实验选项。可能导致系统崩溃，强烈建议仅在虚拟机中使用。");
        return;
    case 912:
        *title=BI("Start Longhorn","启动 Longhorn");
        *desc=BI("Launches LonghornShell.exe /start to activate the Jade taskbar, Start menu, Sidebar, and Explorer shell. Does not modify system files or require admin rights.",
                 "以 /start 参数启动 Longhorn 桌面外壳（任务栏、开始菜单、侧边栏与资源管理器）。纯免安装用户态运行，不修改系统文件。");
        return;
    case 913:
        *title=BI("Restore Windows","恢复 Windows");
        *desc=BI("Cleanly exits the Longhorn shell and immediately brings back the native Windows 10/11 taskbar and desktop environment.",
                 "安全退出 Longhorn 桌面外壳并立即恢复 Windows 10/11 原生任务栏与默认桌面环境，任何时候都可一键还原。");
        return;
    case 902:
        *title=BI("Switch Language","切换界面语言");
        *desc=BI("Toggles the Control Center, Settings, and Explorer interface between Simplified Chinese and English immediately.",
                 "在简体中文与英文之间即时切换控制中心、Longhorn 设置以及资源管理器菜单的界面语言，并自动保存偏好。");
        return;
    case 903:
        *title=BI("Control Center Visual Style","控制中心界面风格");
        *desc=BI("Switches this Control Center window live between Modern Windows 11 Fluent style (rounded native frame & left rail) and Longhorn 4074 Jade style (glass frame & top tab bar).",
                 "实时切换控制中心窗口外观：在“现代 Windows 11 风格（原生圆角窗口与左侧导航栏）”和“Longhorn 4074 Jade 玻璃风格（4074 玻璃外框与顶部标签栏）”之间自由切换并自动记忆。");
        return;
    case 914:
        *title=BI("Longhorn Settings","Longhorn 设置");
        *desc=BI("Opens the standalone Longhorn 4074 Jade Settings window to browse appearance, display, system, and shell options.",
                 "直接打开独立的 Longhorn 4074 Jade 设置窗口，可调整外观、壁纸、显示、声音及系统信息等页面。");
        return;
    case 915:
        *title=BI("Longhorn File Explorer","Longhorn 文件资源管理器");
        *desc=BI("Opens a new Longhorn 4074 Explorer window featuring the glass header, restored v3.3 blue Aurora top banner, Folders tree, and multi-tab browsing.",
                 "打开一个新的 Longhorn 4074 文件资源管理器窗口，内置清透玻璃顶栏、回归的 v3.3 蓝色极光横幅、文件夹树与多标签页。");
        return;
    case 970:
        *title=BI("Check & download updates","检查并下载更新");
        *desc=BI("Downloads and verifies the update, replaces this EXE in place, and restarts Longhorn Shell.",
                 "下载并校验更新，原地替换当前 EXE，然后重启 Longhorn Shell。");
        return;
    case 954:
        *title=BI("Preset: Classic 4074","预设：纯净 4074 复古");
        *desc=BI("Restores authentic Build 4074 defaults: cascading All Programs, Clear Jade glass with solid folder panes, and no modern taskbar search/virtual desktop buttons.",
                 "一键恢复最接近 Build 4074 原版的复古组合：级联式“所有程序”菜单、Jade 清透边框配实色文件区，隐藏现代搜索与虚拟桌面按钮。");
        return;
    case 955:
        *title=BI("Preset: Modern layout","预设：现代布局");
        *desc=BI("Enables quality-of-life Windows 10/11 conveniences on top of Longhorn: Start search box, A–Z program list, taskbar search, virtual desktops, and Notification Center.",
                 "在 Longhorn 外观基础上开启现代高效特性：开始菜单搜索框、A–Z 程序列表、任务栏搜索/虚拟桌面按钮、托盘与通知中心。");
        return;
    case 958:
    case 956:
        *title=BI("Extended Glass (Translucent panes)","扩展 · 整窗半透明");
        *desc=BI("Switches Explorer to Clear Jade glass with translucent navigation, filter, and folder panes plus a dark translucent maximized title bar.",
                 "启用 Longhorn 资源管理器并将 Jade 清透半透明效果扩展至整个窗口的文件区、导航栏以及最大化后的深色标题栏。");
        return;
    case 957:
        *title=BI("Original 4074 (Solid panes)","原版 4074 · 文件区实色");
        *desc=BI("Uses Clear Jade glass for the outer Explorer frame while keeping the folder tree, filter pane, and item list crisp solid white like real Build 4074.",
                 "仅在资源管理器外框与标题栏使用清透 Jade 玻璃，保持文件夹树、筛选栏与文件列表为原版 4074 的实色白色背景。");
        return;
    case 953:
        *title=BI("Folder Options","文件夹选项");
        *desc=BI("Opens the Longhorn-styled Folder Options property sheet to configure hidden files, file extensions, and browsing behavior.",
                 "打开 Longhorn 风格的文件夹选项属性页，用于设置显示隐藏文件、文件扩展名以及浏览行为。");
        return;
    case 971:
        *title=BI("Auto-download updates on startup","启动时自动检查并下载更新");
        *desc=BI("Checks GitHub Releases and installs available updates when Control Center opens.",
                 "打开控制中心时检查 GitHub Releases 并安装可用更新。");
        return;
    case 972:
        *title=BI("Open app folder","打开程序目录");
        *desc=BI("Opens the current program folder where versioned LonghornShell executables are stored.",
                 "在资源管理器中打开当前程序所在目录，方便查看或管理带版本号的 LonghornShell 可执行文件。");
        return;
    case 973:
        *title=BI("Archive previous EXE","归档旧版 EXE");
        *desc=BI("Copies the previous EXE to LocalAppData\\LonghornShell\\Archive Versions during updates.",
                 "更新时将旧版 EXE 保存到 LocalAppData\\LonghornShell\\Archive Versions。");
        return;
    case 974:
        *title=BI("Open archives","打开历史版本");
        *desc=BI("Opens the folder containing your archived executables.","打开存放已归档 EXE 的目录。");
        return;
    case 975:
        *title=BI("Project repository","打开项目仓库");
        *desc=BI("Opens LonghornShell on GitHub.","在浏览器中打开 LonghornShell GitHub 仓库。");
        return;
    case 976:
        *title=BI("Themes repository","打开主题仓库");
        *desc=BI("Opens LonghornShell-Themes on GitHub.","在浏览器中打开 LonghornShell-Themes GitHub 仓库。");
        return;
    case 977:
        *title=BI("Download Jade ZIP","下载 Jade ZIP");
        *desc=BI("Saves the verified Jade template in the local Themes folder.","校验 Jade 模板 ZIP，并保存到本地 Themes 目录。");
        return;
    case 978:
        *title=BI("Copy 4074 download link","复制 4074 下载链接");
        *desc=BI("Copies the direct link to the Longhorn 4074 ZIP on GitHub.","复制 Longhorn 4074 ZIP 在 GitHub 上的直接下载地址。");
        return;
    case 980:
        *title=BI("Keep pinned app icons when closed","关闭所有窗口后仍保留固定应用图标");
        *desc=BI("Keeps apps you pinned to the Longhorn taskbar visible as quick-launch icons even after all of their windows are closed.",
                 "勾选后，已固定在 Longhorn 任务栏上的应用在全部窗口关闭后仍会保留图标，随时单击即可重新启动。");
        return;
    case 988:
        *title=BI("Window button grouping","任务栏窗口合并方式");
        *desc=BI("Controls whether multiple windows of the same application combine into one taskbar button: Always, When full, Never, or Follow Windows.",
                 "控制同一应用的多个窗口在任务栏上的合并策略：始终合并、任务栏已满时合并、从不合并，或自动跟随 Windows 系统设置。");
        return;
    case 949:
        *title=BI("Longhorn window glass","Longhorn 窗口玻璃");
        *desc=BI("Selects the compositor material behind Longhorn Explorer and Settings frames: Clear Jade (no blur, closest to 4074), Blur, or Windows 10/11 Acrylic.",
                 "选择 Longhorn 窗口玻璃边框的合成材质：Jade 清透（无模糊，最接近 4074 原版）、模糊玻璃 (Blur) 或 Windows 10/11 亚克力磨砂 (Acrylic)。");
        return;
    case 941:
        *title=BI("Download / Use Longhorn 4074 pack","下载 / 使用 Longhorn 4074 素材包");
        *desc=BI("Downloads the verified 10.8 MiB Longhorn 4074 v0.1.3 resource pack (24 wallpapers, 20 authentic 4074 slides, 12 Jan–Dec calendar photos, 12 icons, 5 sounds, 13 Aero cursors) from GitHub or reuses your saved copy.",
                 "从 GitHub 下载并校验 10.8 MiB 的 Longhorn 4074 v0.1.3 素材包（含 24 张壁纸、20 张原版 4074 轮播图、12 张 1–12 月日历配图、12 个图标、5 个音效与 13 个 Aero 光标），若本地已缓存则直接切换。");
        return;
    case 932:
        *title=BI("Import ZIP...","手动导入 ZIP...");
        *desc=BI("Imports a local unencrypted ZIP archive containing wallpapers, sidebar pictures, ICO icons, or WAV sounds into an isolated Themes subfolder.",
                 "从本地选择未加密的 ZIP 素材压缩包，校验格式后解压至独立的 Themes 子目录并应用，不会修改你当前的桌面壁纸。");
        return;
    case 933:
        *title=BI("Link folder...","关联文件夹...");
        *desc=BI("Links an existing local directory of pictures/icons/sounds directly without copying files. Keep the linked folder in place while using it.",
                 "直接关联本地已有的图片/图标/音效目录而无需复制文件；使用期间请保持该目录路径不被移动或删除。");
        return;
    case 942:
        *title=BI("Recommend 4074 on startup","启动时推荐 Longhorn 4074");
        *desc=BI("Shows a one-click suggestion dialog on Control Center launch when you are currently using the built-in Jade or another pack.",
                 "当前使用内置 Jade 或其他主题包时，启动控制中心会弹出一次推荐提示，方便快速获取 Longhorn 4074 素材包。");
        return;
    case 944:
    case 945:
    case 946:
        *title=BI("Theme manager","主题管理");
        *desc=BI("Pick any previously imported or linked theme pack from the list, click Switch to activate it immediately, or Forget to remove only its menu entry.",
                 "从下拉列表选择已导入或关联的主题包，点击“切换”即可实时生效；“移除记录”仅清理列表条目，不会删除磁盘上的素材文件。");
        return;
    case 935:
        *title=BI("Choose wallpaper...","选择壁纸...");
        *desc=BI("Opens Longhorn Settings directly on the Appearance & Wallpaper page so you can preview and apply any wallpaper from your active pack.",
                 "直接打开 Longhorn 设置的“外观与壁纸”页面，可预览并一键应用当前素材包中的壁纸。");
        return;
    case 934:
        *title=BI("Use Jade","使用 Jade");
        *desc=BI("Switches back to the built-in lightweight Jade resource pack shipped inside LonghornShell.exe without changing your desktop wallpaper.",
                 "切换回内置在 LonghornShell.exe 中的轻量 Jade 素材包，不依赖任何外部目录，也不会更改当前桌面壁纸。");
        return;
    case 947:
        *title=BI("Open Themes folder","打开主题目录");
        *desc=BI("Opens your user Themes folder where imported ZIP packs and cached downloads are stored.",
                 "打开当前用户的本地 Themes 目录，方便查看、备份或手动整理已导入的主题压缩包文件。");
        return;
    case 948:
        *title=BI("Pack Theme ZIP...","打包主题 ZIP...");
        *desc=BI("Scans a local folder of wallpapers, slides, calendar photos, icons, or WAV sounds and packages it into a standard LonghornShell theme ZIP.",
                 "扫描本地图片、轮播图、日历配图、图标或 WAV 音效目录，一键打包为标准 LonghornShell 主题包 ZIP，打包后可直接导入应用。");
        return;
    case 9401:
        *title=BI("Sidebar Slideshow Folder...","侧边栏相册目录...");
        *desc=BI("Choose a custom local photo folder for the Sidebar Slide Show tile (or cancel to clear and use the active theme pack's slides).",
                 "为侧边栏图片放映磁贴选择自定义本地照片文件夹；若留空则自动使用当前主题包内置的 4074 轮播图。");
        return;
    case 9402:
    case 968:
        *title=BI("Aurora Screensaver Preview","动态 Aurora 极光屏保预览");
        *desc=BI("Launches a full-screen animated Build 4074 Aurora ribbon screensaver preview. Click anywhere or press Esc to exit.",
                 "全屏预览流动的 Build 4074 Aurora 极光动态屏保效果。单击屏幕或按 Esc 键即可随时退出。");
        return;
    case 9403:
        *title=BI("Apply 4074 Bliss Wallpaper","一键应用 4074 Bliss 桌面壁纸");
        *desc=BI("Sets the authentic Build 4074 Bliss wallpaper (01-lh-4074.jpg) from the active pack as your desktop wallpaper immediately.",
                 "立即将当前素材包中的 Build 4074 原版 Bliss 壁纸（01-lh-4074.jpg）设为桌面壁纸。");
        return;
    case 9404:
        *title=BI("Toggle 4074 Aero Cursors","一键切换 4074 Aero 光标方案");
        *desc=BI("Enables or restores the 13 authentic Build 4074 Aero mouse cursors from the active theme pack without requiring admin rights.",
                 "纯用户态一键启用或还原当前主题包中的 13 个 Build 4074 Aero 光标，无需管理员权限。");
        return;
    case 967:
        *title=BI("Turn Off Computer Dialog Preview","经典关机对话框预览");
        *desc=BI("Previews the Build 4074 dimmed-screen Turn Off Computer 3-button dialog (Stand By / Turn Off / Restart) safely without executing any power action.",
                 "安全预览 Build 4074 全屏暗化“关闭计算机”三按钮对话框（待机 / 关机 / 重新启动），不会执行任何真实电源操作。");
        return;
    case 9891:
        *title=BI("Sidebar Edge (Right / Left)","侧边栏停靠位置（右侧 / 左侧）");
        *desc=BI("Chooses whether the Longhorn Sidebar docks to the Right edge (4074 default) or Left edge of your chosen monitor.",
                 "选择 Longhorn 侧边栏停靠在屏幕右侧（4074 原版默认）还是左侧，支持多显示器环境。");
        return;
    case 960: case 961: case 962: case 963:
        *title=BI("Full-screen transition preview","全屏过渡画面预览");
        *desc=BI("Displays the selected Longhorn 4074 Aurora screen full-screen for a few seconds without starting the shell or triggering any power action. Press Esc or click to exit.",
                 "无需启动外壳，立即全屏演示所选的 Longhorn 4074 Aurora 过渡画面（欢迎/重启/关机/注销）。不会执行真实电源操作，单击或按 Esc 立即返回。");
        return;
    case 981:
        *title=BI("Official Credential Provider tile config","官方 Credential Provider 登录磁贴配置");
        *desc=BI("Records your preference to use Microsoft's documented ICredentialProvider COM API for a Longhorn-style user tile on the Windows logon screen without patching LogonUI.exe.",
                 "记录启用微软官方 ICredentialProvider / V2 COM 接口登录磁贴的实验标记。该方式通过系统原生扩展机制在登录框左下角增加独立用户磁贴，不篡改 LogonUI.exe。");
        return;
    case 982:
        *title=BI("Register / Deploy Credential Provider","注册与部署官方 Credential Provider");
        *desc=BI("Shows the required Administrator (UAC) permissions, COM CLSID registry path under HKLM, and architecture requirements (x64/ARM64 DLL) for deploying a custom logon tile.",
                 "查看部署官方 Credential Provider 所需的管理员 (UAC) 权限、HKLM 注册表路径与原生架构（x64 / ARM64 COM DLL）要求，并检测当前进程权限状态。");
        return;
    case 986:
        *title=BI("Open Windows Sign-in & Lock Screen Settings","打开 Windows 登录与锁屏设置");
        *desc=BI("Opens the native Windows 10/11 Lock Screen & Sign-in settings page where you can safely set a Longhorn Aurora lock screen background without modifying system binaries.",
                 "打开 Windows 10/11 系统原生的锁屏界面设置，可安全更换 Longhorn Aurora 极光锁屏壁纸，无任何系统崩溃风险。");
        return;
    case 983:
        *danger=TRUE;
        *title=BI("Replace LogonUI & System Components (VM ONLY)","替换 LogonUI 等系统组件（仅建议虚拟机）");
        *desc=BI("CRITICAL RISK: Automatically downloads LonghornLogonUI into %LOCALAPPDATA%\\LonghornShell\\Resources if missing, elevates via UAC, backs up LogonUI.exe to LogonUI.exe.bak, and replaces System32\\LogonUI.exe.",
                 "极高风险：若本地缺少 LonghornLogonUI 组件会自动下载到 %LOCALAPPDATA%\\LonghornShell\\Resources，通过 UAC 提权接管并备份原版为 LogonUI.exe.bak 后替换 System32\\LogonUI.exe。");
        return;
    case 989:
        *title=BI("Restore Original LogonUI","恢复原版 LogonUI");
        *desc=BI("Elevates via UAC to restore the original Windows System32\\LogonUI.exe from LogonUI.exe.bak and verifies the restored file size.",
                 "通过 UAC 提权从 System32\\LogonUI.exe.bak 还原 Windows 原版 LogonUI.exe，并校验文件大小确认恢复成功。");
        return;
    case 984:
        *title=BI("Safe 1:1 Welcome Screen Preview","安全预览 1:1 欢迎画面");
        *desc=BI("Previews the full-screen Longhorn 4074 Aurora welcome screen (“Waiting for DIMS...”) safely in user mode with zero system modifications.",
                 "在用户态安全全屏预览 Longhorn 4074 Aurora 欢迎画面（Waiting for DIMS...），完全不触碰任何系统文件，按 Esc 随时退出。");
        return;
    case IDCANCEL:
        *title=BI("Close Control Center","关闭控制中心");
        *desc=BI("Closes this Control Center window. Your preferences are already saved, and if the Longhorn desktop shell is running it stays active in the background.",
                 "关闭控制中心窗口。所有更改均已自动保存；若 Longhorn 桌面外壳正在运行，它将继续在后台保持运行，不受影响。");
        return;
    default:
        if (g_cur_tab==4) {
            *danger=TRUE;
            *title=BI("Experimental Warning","实验性功能提示");
            *desc=BI("Hover any option to read detailed technical explanations, crash warnings, and required Windows permissions (UAC / TrustedInstaller).",
                     "将鼠标悬浮在任意选项或按钮上，即可在此查看详细的功能说明、潜在风险以及所需的 Windows 系统权限（管理员 UAC / TrustedInstaller）。");
        } else {
            *title=BI("Hover Tip","悬浮说明");
            *desc=BI("Move your mouse over any tab, checkbox, dropdown, or button to view a detailed explanation of what it changes and how it works.",
                     "将鼠标指针悬浮在任意栏目、复选框、下拉框或按钮上，这里会显示该选项的详细文字说明与生效方式。");
        }
        return;
    }
}

static void update_hover(int id)
{
    if (id==g_hover_id) return;
    g_hover_id=id;
    RECT r={S(12),S(474),S(748),S(552)};
    InvalidateRect(g_hwnd,&r,FALSE);
}

static BOOL is_process_admin(void)
{
    return IsUserAnAdmin()!=FALSE;
}

static void control_sync(void);
static ULONGLONG exp_file_size(const wchar_t *path)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(path,GetFileExInfoStandard,&d) || (d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))
        return 0;
    return ((ULONGLONG)d.nFileSizeHigh<<32)|d.nFileSizeLow;
}

static BOOL exp_logonui_paths(wchar_t *cur, size_t n1, wchar_t *bak, size_t n2)
{
    wchar_t sys[MAX_PATH]={0};
    if (!GetSystemDirectoryW(sys,MAX_PATH)) return FALSE;
    _snwprintf(cur,n1,L"%s\\LogonUI.exe",sys); cur[n1-1]=0;
    _snwprintf(bak,n2,L"%s\\LogonUI.exe.bak",sys); bak[n2-1]=0;
    return TRUE;
}

static BOOL exp_find_component(const wchar_t *base, const wchar_t *ext, wchar_t *out, size_t n)
{
    const wchar_t *arch=WIDEN(CPU_NAME);
    wchar_t res[MAX_PATH]={0};
    if (app_dir(L"Resources",res)) {
        _snwprintf(out,n,L"%s\\%s-%s.%s",res,base,arch,ext); out[n-1]=0;
        if (exp_file_size(out)>4096) return TRUE;
        _snwprintf(out,n,L"%s\\%s.%s",res,base,ext); out[n-1]=0;
        if (exp_file_size(out)>4096) return TRUE;
    }
    wchar_t dir[MAX_PATH]={0};
    if (GetModuleFileNameW(NULL,dir,MAX_PATH)) {
        wchar_t *sl=wcsrchr(dir,L'\\');
        if (sl) {
            *sl=0;
            _snwprintf(out,n,L"%s\\%s-%s.%s",dir,base,arch,ext); out[n-1]=0;
            if (exp_file_size(out)>4096) return TRUE;
            _snwprintf(out,n,L"%s\\%s.%s",dir,base,ext); out[n-1]=0;
            if (exp_file_size(out)>4096) return TRUE;
        }
    }
    out[0]=0;
    return FALSE;
}

static BOOL exp_ensure_component(HWND owner, const wchar_t *base, const wchar_t *ext, wchar_t *out, size_t n)
{
    const wchar_t *arch=WIDEN(CPU_NAME);
    wchar_t res[MAX_PATH]={0}, dest[MAX_PATH]={0};
    BOOL has_res=app_dir(L"Resources",res);
    if (has_res) {
        _snwprintf(dest,ARRAYSIZE(dest),L"%s\\%s-%s.%s",res,base,arch,ext);
        dest[ARRAYSIZE(dest)-1]=0;
        if (exp_file_size(dest)>4096) { str_copy(out,dest,n); return TRUE; }
    }
    wchar_t found[MAX_PATH]={0};
    if (exp_find_component(base,ext,found,ARRAYSIZE(found))) {
        if (has_res && CopyFileW(found,dest,FALSE)) { str_copy(out,dest,n); return TRUE; }
        str_copy(out,found,n);
        return TRUE;
    }
    if (!has_res) return FALSE;
    /* Auto-download missing component from GitHub Releases into %LOCALAPPDATA%\LonghornShell\Resources */
    control_log(BI("Component missing locally; auto-downloading into LocalAppData\\LonghornShell\\Resources...",
                   "本地未找到组件，正在自动下载到 LocalAppData\\LonghornShell\\Resources..."));
    HCURSOR old_cur=SetCursor(LoadCursorW(NULL,IDC_WAIT));
    DWORD cap=16*1024*1024, got=0;
    BYTE *buf=malloc(cap);
    BOOL ok=FALSE;
    if (buf) {
        wchar_t url1[256], url2[256];
        _snwprintf(url1,ARRAYSIZE(url1),RELEASE_ROOT L"download/v0.1.9/%s-%s.%s",base,arch,ext);
        _snwprintf(url2,ARRAYSIZE(url2),RELEASE_ROOT L"latest/download/%s-%s.%s",base,arch,ext);
        url1[ARRAYSIZE(url1)-1]=0; url2[ARRAYSIZE(url2)-1]=0;
        DWORD r=github_get(url1,buf,cap,&got,NULL,0);
        if (r!=FETCH_OK || got<=4096 || buf[0]!='M' || buf[1]!='Z') {
            got=0;
            r=github_get(url2,buf,cap,&got,NULL,0);
        }
        if (r==FETCH_OK && got>4096 && buf[0]=='M' && buf[1]=='Z') {
            HANDLE f=CreateFileW(dest,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
            if (f!=INVALID_HANDLE_VALUE) {
                DWORD wr=0;
                ok=WriteFile(f,buf,got,&wr,NULL) && wr==got;
                CloseHandle(f);
                if (!ok) DeleteFileW(dest);
            }
        }
        free(buf);
    }
    SetCursor(old_cur);
    if (ok) {
        str_copy(out,dest,n);
        control_log(BI("Auto-downloaded experimental component into LocalAppData\\LonghornShell\\Resources.",
                       "已自动下载实验性组件至 LocalAppData\\LonghornShell\\Resources。"));
        return TRUE;
    }
    (void)owner;
    control_log(BI("Auto-download failed. Place component in %LOCALAPPDATA%\\LonghornShell\\Resources or beside LonghornShell.exe.",
                   "自动下载失败。请检查网络，或手动将组件放入 %LOCALAPPDATA%\\LonghornShell\\Resources。"));
    return FALSE;
}

static BOOL exp_run_elevated_script(HWND owner, const char *script_utf8, DWORD *exit_code)
{
    if (exit_code) *exit_code=1;
    wchar_t tmpdir[MAX_PATH]={0}, spath[MAX_PATH]={0};
    if (!GetTempPathW(MAX_PATH,tmpdir)) return FALSE;
    _snwprintf(spath,ARRAYSIZE(spath),L"%sLonghornShell-exp-%lu.cmd",tmpdir,(unsigned long)GetTickCount());
    spath[ARRAYSIZE(spath)-1]=0;
    HANDLE f=CreateFileW(spath,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    DWORD len=(DWORD)strlen(script_utf8), wr=0;
    BOOL wrok=WriteFile(f,script_utf8,len,&wr,NULL) && wr==len;
    CloseHandle(f);
    if (!wrok) { DeleteFileW(spath); return FALSE; }
    wchar_t params[MAX_PATH+32];
    _snwprintf(params,ARRAYSIZE(params),L"/c \"%s\"",spath);
    params[ARRAYSIZE(params)-1]=0;
    SHELLEXECUTEINFOW sei={.cbSize=sizeof(sei),.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC,
        .hwnd=owner,.lpVerb=L"runas",.lpFile=L"cmd.exe",.lpParameters=params,.nShow=SW_HIDE};
    if (!ShellExecuteExW(&sei)) {
        DeleteFileW(spath);
        return FALSE;
    }
    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess,60000);
        DWORD ec=1;
        GetExitCodeProcess(sei.hProcess,&ec);
        CloseHandle(sei.hProcess);
        if (exit_code) *exit_code=ec;
    }
    DeleteFileW(spath);
    if (owner && IsWindow(owner)) SetForegroundWindow(owner);
    return TRUE;
}

static void exp_credential_provider_action(HWND owner)
{
    wchar_t dll[MAX_PATH]={0};
    BOOL has_dll=exp_find_component(L"LonghornCredProvider",L"dll",dll,ARRAYSIZE(dll));
    BOOL admin=is_process_admin();
    wchar_t msg[1600];
    _snwprintf(msg,ARRAYSIZE(msg),
        BI("Official Windows Credential Provider (Logon User Tile)\n\n"
           "Component file: %s\n"
           "Current process privilege: %s\n\n"
           "Required permissions:\n"
           "• Administrator (UAC) elevation to copy LonghornCredProvider.dll into C:\\Windows\\System32 and register COM CLSID {4074C0DE-2004-4074-9001-4C4843524544} under HKLM\\...\\Credential Providers.\n"
           "• Missing files will be auto-downloaded into %LOCALAPPDATA%\\LonghornShell\\Resources.\n"
           "• Does NOT touch LogonUI.exe; safe to uninstall at any time.\n\n"
           "Click YES to install & register (triggers UAC)\n"
           "Click NO to uninstall & unregister (triggers UAC)\n"
           "Click CANCEL to do nothing.",
           "官方 Windows Credential Provider（登录框用户磁贴）\n\n"
           "组件文件：%s\n"
           "当前进程权限：%s\n\n"
           "需要授予的权限：\n"
           "• 管理员权限 (UAC 提权)：将 LonghornCredProvider.dll 复制到 C:\\Windows\\System32 并通过 regsvr32 注册 CLSID {4074C0DE-2004-4074-9001-4C4843524544}。\n"
           "• 若本地缺失组件，将自动下载到 %LOCALAPPDATA%\\LonghornShell\\Resources。\n"
           "• 不修改 LogonUI.exe，随时可卸载还原。\n\n"
           "点击【是】自动获取组件并提权安装注册磁贴\n"
           "点击【否】提权卸载并注销磁贴\n"
           "点击【取消】不执行操作。"),
        has_dll?dll:BI("Will auto-download into %LOCALAPPDATA%\\LonghornShell\\Resources","未缓存（点击【是】将自动下载到 %LOCALAPPDATA%\\LonghornShell\\Resources）"),
        admin?BI("Administrator (Elevated)","管理员（已提权）"):BI("Standard User (asInvoker)","标准用户 (asInvoker，执行时将弹出 UAC)"));
    int ans=MessageBoxW(owner,msg,BI("Official Credential Provider","官方 Credential Provider 登录磁贴"),MB_YESNOCANCEL|MB_ICONINFORMATION|MB_DEFBUTTON3);
    if (ans==IDYES) {
        if (!exp_ensure_component(owner,L"LonghornCredProvider",L"dll",dll,ARRAYSIZE(dll))) {
            MessageBoxW(owner,BI("Could not locate or auto-download LonghornCredProvider DLL. Check your internet connection or place it in %LOCALAPPDATA%\\LonghornShell\\Resources.","未能找到或自动下载 LonghornCredProvider DLL，请检查网络或将其放入 %LOCALAPPDATA%\\LonghornShell\\Resources。"),L"Longhorn",MB_ICONWARNING);
            return;
        }
        char dll_u8[MAX_PATH*3]={0}, script[1536];
        WideCharToMultiByte(CP_UTF8,0,dll,-1,dll_u8,sizeof(dll_u8),NULL,NULL);
        _snprintf(script,sizeof(script),
            "@echo off\r\nchcp 65001 >nul\r\n"
            "copy /Y \"%s\" \"%%SystemRoot%%\\System32\\LonghornCredProvider.dll\" >nul 2>&1\r\n"
            "if errorlevel 1 exit /b 21\r\n"
            "regsvr32 /s \"%%SystemRoot%%\\System32\\LonghornCredProvider.dll\"\r\n"
            "exit /b %%errorlevel%%\r\n",dll_u8);
        script[sizeof(script)-1]=0;
        DWORD ec=1;
        if (exp_run_elevated_script(owner,script,&ec) && ec==0) {
            reg_set_dword(L"ExperimentalCredProvider",1);
            control_sync();
            control_log(BI("Installed & registered LonghornCredProvider.dll successfully.","已成功提权安装并注册官方 LonghornCredProvider.dll。"));
            MessageBoxW(owner,BI("LonghornCredProvider.dll installed and registered. Lock Windows (Win+L) to see the tile.","LonghornCredProvider.dll 已安装并注册成功，按 Win+L 锁屏即可看到磁贴。"),L"Longhorn",MB_ICONINFORMATION|MB_SETFOREGROUND);
        } else {
            control_log(BI("Credential Provider installation failed or UAC was cancelled.","Credential Provider 安装失败或已取消 UAC 提权。"));
        }
    } else if (ans==IDNO) {
        DWORD ec=1;
        const char *script="@echo off\r\nchcp 65001 >nul\r\n"
            "regsvr32 /u /s \"%SystemRoot%\\System32\\LonghornCredProvider.dll\"\r\n"
            "del /F /Q \"%SystemRoot%\\System32\\LonghornCredProvider.dll\" >nul 2>&1\r\n"
            "exit /b 0\r\n";
        if (exp_run_elevated_script(owner,script,&ec) && ec==0) {
            reg_set_dword(L"ExperimentalCredProvider",0);
            control_sync();
            control_log(BI("Uninstalled LonghornCredProvider.dll successfully.","已成功卸载 LonghornCredProvider.dll。"));
        }
    }
}

static void exp_logonui_restore(HWND owner)
{
    wchar_t cur[MAX_PATH]={0}, bak[MAX_PATH]={0};
    if (!exp_logonui_paths(cur,ARRAYSIZE(cur),bak,ARRAYSIZE(bak))) return;
    ULONGLONG bak_sz=exp_file_size(bak);
    if (bak_sz<4096) {
        MessageBoxW(owner,
            BI("No backup file (C:\\Windows\\System32\\LogonUI.exe.bak) was found.\n\nIf Windows still uses the original LogonUI.exe, no restore is needed. Otherwise run 'sfc /scannow' from an elevated prompt.",
               "未找到原版备份文件（C:\\Windows\\System32\\LogonUI.exe.bak）。\n\n如果当前尚未替换则无需恢复；若曾手动替换且无备份，请在管理员命令行运行 sfc /scannow 修复。"),
            BI("Restore Original LogonUI","恢复原版 LogonUI"),MB_ICONINFORMATION);
        return;
    }
    if (MessageBoxW(owner,
        BI("Restore original Windows C:\\Windows\\System32\\LogonUI.exe from LogonUI.exe.bak?\n\nThis requires Administrator (UAC) elevation.",
           "确认从 C:\\Windows\\System32\\LogonUI.exe.bak 恢复 Windows 原版 LogonUI.exe 吗？\n\n该操作需要管理员 (UAC) 提权。"),
        BI("Restore Original LogonUI","恢复原版 LogonUI"),MB_YESNO|MB_ICONQUESTION)!=IDYES) return;
    const char *script=
        "@echo off\r\nchcp 65001 >nul\r\n"
        "set \"SYS=%SystemRoot%\\System32\"\r\n"
        "if not exist \"%SYS%\\LogonUI.exe.bak\" exit /b 12\r\n"
        "takeown /f \"%SYS%\\LogonUI.exe\" /a >nul 2>&1\r\n"
        "if errorlevel 1 takeown /f \"%SYS%\\LogonUI.exe\" >nul 2>&1\r\n"
        "icacls \"%SYS%\\LogonUI.exe\" /grant *S-1-5-32-544:F >nul 2>&1\r\n"
        "del /F /Q \"%SYS%\\LogonUI.exe.old\" >nul 2>&1\r\n"
        "ren \"%SYS%\\LogonUI.exe\" \"LogonUI.exe.old\" >nul 2>&1\r\n"
        "copy /Y \"%SYS%\\LogonUI.exe.bak\" \"%SYS%\\LogonUI.exe\" >nul 2>&1\r\n"
        "if errorlevel 1 exit /b 13\r\n"
        "del /F /Q \"%SYS%\\LogonUI.exe.old\" >nul 2>&1\r\n"
        "exit /b 0\r\n";
    DWORD ec=1;
    if (!exp_run_elevated_script(owner,script,&ec)) {
        control_log(BI("UAC elevation was cancelled for LogonUI restore.","已取消恢复原版 LogonUI 的 UAC 提权。"));
        return;
    }
    ULONGLONG new_sz=exp_file_size(cur);
    if (ec==0 && new_sz==bak_sz) {
        reg_set_dword(L"ExperimentalLogonUI",0);
        control_sync();
        control_log(BI("Restored original C:\\Windows\\System32\\LogonUI.exe successfully.","已成功还原原版 C:\\Windows\\System32\\LogonUI.exe（大小校验一致）。"));
        MessageBoxW(owner,
            BI("Original Windows LogonUI.exe has been restored and verified.","已成功恢复并校验 Windows 原版 LogonUI.exe。"),
            BI("Restore Original LogonUI","恢复原版 LogonUI"),MB_ICONINFORMATION|MB_SETFOREGROUND);
    } else {
        control_log(BI("Failed to restore LogonUI.exe. Check UAC / TrustedInstaller permissions.","恢复原版 LogonUI.exe 失败，请检查管理员权限或尝试以管理员运行 sfc /scannow。"));
        MessageBoxW(owner,
            BI("Could not restore LogonUI.exe (file size mismatch or permission denied). Try running from an elevated prompt.",
               "未能恢复 LogonUI.exe（权限不足或文件大小校验未通过），请检查 UAC 授权或在管理员命令行手动还原 LogonUI.exe.bak。"),
            BI("Restore Original LogonUI","恢复原版 LogonUI"),MB_ICONWARNING|MB_SETFOREGROUND);
    }
}

static void exp_logonui_action(HWND owner)
{
    /* Confirmation 1 */
    if (MessageBoxW(owner,
        BI("You are about to run \"Replace LogonUI & System Components (1:1 Replication)\".\n\n"
           "WARNING: This option very easily causes system crashes, black screens, or inability to sign in, and will be automatically reverted after Windows Updates.\n"
           "Strongly recommended for virtual machines with a snapshot only.\n\n"
           "Do you want to continue? (Confirmation 1 of 3)",
           "即将执行“替换 LogonUI 等系统组件（1:1 复刻锁屏与登录）”。\n\n"
           "警告：本选项极易导致系统崩溃、登录黑屏或无法进入桌面，且在 Windows 更新后会被自动还原。\n"
           "强烈建议仅在已创建快照的虚拟机中运行。\n\n"
           "是否继续？（第 1 次确认 / 共 3 次）"),
        BI("Experimental Warning — Confirmation 1/3","实验性警告 — 第 1 次确认 (1/3)"),
        MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES) {
        control_log(BI("Cancelled LogonUI replacement at confirmation 1.","已在第 1 次确认时取消替换 LogonUI 操作。"));
        return;
    }
    /* Confirmation 2 */
    if (MessageBoxW(owner,
        BI("SECOND WARNING:\n\n"
           "This option very easily causes system crashes and is automatically reverted after Windows Updates (CBS / SFC).\n"
           "Proceeding requires Administrator (UAC) and TrustedInstaller permissions on protected System32 binaries.\n\n"
           "Are you sure you still want to continue? (Confirmation 2 of 3)",
           "二次确认警告：\n\n"
           "本选项极易导致系统崩溃，且更新后会被自动还原（Windows Update / SFC 文件保护会自动覆盖还原）。\n"
           "继续操作需要授予管理员 (UAC) 与 TrustedInstaller 权限以接管 System32 受保护组件。\n\n"
           "如果依然继续，将进入最终确认。是否继续？（第 2 次确认 / 共 3 次）"),
        BI("High-Risk Operation — Confirmation 2/3","高危操作 — 第 2 次确认 (2/3)"),
        MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES) {
        control_log(BI("Cancelled LogonUI replacement at confirmation 2.","已在第 2 次确认时取消替换 LogonUI 操作。"));
        return;
    }
    /* Confirmation 3 */
    if (MessageBoxW(owner,
        BI("Are you really sure you want to continue?\n\nAll consequences and any resulting system damage are solely your own responsibility. (Confirmation 3 of 3)",
           "您真的要继续吗？任何后果由您自行承担。"),
        BI("Final Confirmation — Confirmation 3/3","最终确认 — 第 3 次确认 (3/3)"),
        MB_YESNO|MB_ICONSTOP|MB_DEFBUTTON2)!=IDYES) {
        control_log(BI("Cancelled LogonUI replacement at final confirmation 3.","已在第 3 次最终确认时取消替换 LogonUI 操作。"));
        return;
    }

    /* Ensure replacement binary exists (auto-download to %LOCALAPPDATA%\LonghornShell\Resources if missing) */
    wchar_t lui[MAX_PATH]={0};
    if (!exp_ensure_component(owner,L"LonghornLogonUI",L"exe",lui,ARRAYSIZE(lui))) {
        MessageBoxW(owner,
            BI("Could not find or auto-download LonghornLogonUI for this architecture.\n\nCheck your internet connection, or place LonghornLogonUI-" CPU_NAME ".exe into %LOCALAPPDATA%\\LonghornShell\\Resources.",
               "未在本地找到且未能自动下载适用于当前架构的 LonghornLogonUI 组件。\n\n请检查网络连接，或手动将 LonghornLogonUI-" CPU_NAME ".exe 放入 %LOCALAPPDATA%\\LonghornShell\\Resources。"),
            L"Longhorn",MB_ICONWARNING);
        return;
    }
    ULONGLONG src_sz=exp_file_size(lui);
    wchar_t cur[MAX_PATH]={0}, bak[MAX_PATH]={0};
    if (!exp_logonui_paths(cur,ARRAYSIZE(cur),bak,ARRAYSIZE(bak))) return;

    char lui_u8[MAX_PATH*3]={0}, script[2048];
    WideCharToMultiByte(CP_UTF8,0,lui,-1,lui_u8,sizeof(lui_u8),NULL,NULL);
    _snprintf(script,sizeof(script),
        "@echo off\r\nchcp 65001 >nul\r\n"
        "set \"SYS=%%SystemRoot%%\\System32\"\r\n"
        "takeown /f \"%%SYS%%\\LogonUI.exe\" /a >nul 2>&1\r\n"
        "if errorlevel 1 takeown /f \"%%SYS%%\\LogonUI.exe\" >nul 2>&1\r\n"
        "icacls \"%%SYS%%\\LogonUI.exe\" /grant *S-1-5-32-544:F >nul 2>&1\r\n"
        "if not exist \"%%SYS%%\\LogonUI.exe.bak\" (\r\n"
        "  ren \"%%SYS%%\\LogonUI.exe\" \"LogonUI.exe.bak\" >nul 2>&1\r\n"
        "  if errorlevel 1 copy /Y \"%%SYS%%\\LogonUI.exe\" \"%%SYS%%\\LogonUI.exe.bak\" >nul 2>&1\r\n"
        ") else (\r\n"
        "  del /F /Q \"%%SYS%%\\LogonUI.exe.old\" >nul 2>&1\r\n"
        "  ren \"%%SYS%%\\LogonUI.exe\" \"LogonUI.exe.old\" >nul 2>&1\r\n"
        ")\r\n"
        "copy /Y \"%s\" \"%%SYS%%\\LogonUI.exe\" >nul 2>&1\r\n"
        "if errorlevel 1 exit /b 11\r\n"
        "del /F /Q \"%%SYS%%\\LogonUI.exe.old\" >nul 2>&1\r\n"
        "exit /b 0\r\n",lui_u8);
    script[sizeof(script)-1]=0;

    DWORD ec=1;
    if (!exp_run_elevated_script(owner,script,&ec)) {
        control_log(BI("UAC elevation was cancelled for LogonUI replacement.","已取消 LogonUI 替换的 UAC 提权。"));
        return;
    }
    ULONGLONG dst_sz=exp_file_size(cur), bak_sz=exp_file_size(bak);
    if (ec==0 && dst_sz==src_sz && bak_sz>4096) {
        reg_set_dword(L"ExperimentalLogonUI",1);
        control_sync();
        control_log(BI("Replaced C:\\Windows\\System32\\LogonUI.exe and verified backup LogonUI.exe.bak.","已提权接管并成功替换 System32\\LogonUI.exe（原版已备份为 LogonUI.exe.bak，按 Win+L 可测试）。"));
        MessageBoxW(owner,
            BI("System32\\LogonUI.exe has been replaced and verified!\n\nOriginal backup: C:\\Windows\\System32\\LogonUI.exe.bak\nPress Win+L to test (press Esc on the Longhorn screen to hand off to Windows sign-in). Use 'Restore Original LogonUI' anytime to revert.",
               "System32\\LogonUI.exe 已提权替换并校验成功！\n\n原版备份：C:\\Windows\\System32\\LogonUI.exe.bak\n现在可以按 Win+L 测试锁屏（在 Longhorn 登录画面按 Esc 或点击按钮可无缝转交原版完成解锁）。随时可点击旁边的“恢复原版 LogonUI”还原。"),
            BI("LogonUI Replaced","LogonUI 替换成功"),MB_ICONINFORMATION|MB_SETFOREGROUND);
    } else {
        control_log(BI("LogonUI replacement failed (permission denied or antivirus/file protection blocked write).","替换 LogonUI.exe 失败（可能被权限、文件占用或安全软件拦截）。"));
        MessageBoxW(owner,
            BI("Could not replace C:\\Windows\\System32\\LogonUI.exe.\n\nMake sure you accepted the UAC prompt and that no security software is blocking TrustedInstaller ownership changes.",
               "未能替换 C:\\Windows\\System32\\LogonUI.exe。\n\n请确认已在 UAC 弹窗点击“是”授权管理员权限，且未被安全软件拦截对 System32 文件的写入。"),
            BI("LogonUI Replacement Failed","替换 LogonUI 失败"),MB_ICONERROR|MB_SETFOREGROUND);
    }
}

static HWND children[240];
static int pages[240], count;
static HWND add(int page,int id,const wchar_t *s,int kind,int x,int y,int w,int h)
{
    HWND b=CreateWindowExW(0,kind?L"BUTTON":L"STATIC",s,WS_CHILD|
        (kind?WS_TABSTOP|(kind==JADE_CHECK?BS_AUTOCHECKBOX:BS_PUSHBUTTON):SS_NOPREFIX),
        S(x),S(y),S(x+w)-S(x),S(y+h)-S(y),g_hwnd,(HMENU)(INT_PTR)id,g_inst,NULL);
    SendMessageW(b,WM_SETFONT,(WPARAM)((id==991 || id==994)?g_font_bold:g_font),FALSE);
    if (kind) SetWindowSubclass(b,jade_control,1,kind);
    pages[count]=page;
    children[count++]=b;
    return b;
}
static HWND add_combo(int page,int id,int x,int y,int w,int h)
{
    HWND b=CreateWindowExW(0,L"COMBOBOX",NULL,WS_CHILD|WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST,
        S(x),S(y),S(x+w)-S(x),S(y+h)-S(y),g_hwnd,(HMENU)(INT_PTR)id,g_inst,NULL);
    SendMessageW(b,WM_SETFONT,(WPARAM)g_font,FALSE);
    SetWindowSubclass(b,jade_control,1,JADE_COMBO);
    pages[count]=page;
    children[count++]=b;
    return b;
}
static void group(int page,int x,int y,int w,int h,const wchar_t *name)
{
    if (g_ngroups<(int)ARRAYSIZE(g_groups))
        g_groups[g_ngroups++]=(JadeGroup){page,x,y,w,h,name};
}
static void select_page(int page)
{
    g_cur_tab=page;
    g_hover_id=0;
    for (int i=0;i<count;i++) ShowWindow(children[i],pages[i]<0 || pages[i]==page?SW_SHOWNA:SW_HIDE);
    RedrawWindow(g_hwnd,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void control_status(void)
{
    BOOL on=FindWindowW(L"LonghornPortableTaskbar",NULL)!=NULL;
    SetDlgItemTextW(g_hwnd,901,on?BI("Desktop shell: Running (Longhorn 4074 mode)","桌面外壳：正在运行（Longhorn 4074 模式）"):
        BI("Desktop shell: Off (Windows desktop)","桌面外壳：未启动（Windows 原生桌面）"));
    EnableWindow(GetDlgItem(g_hwnd,912),!on);
}
static void control_sync(void)
{
    wchar_t os[160], s[256], pinfo[300], uinfo[300];
    control_os_info(os,ARRAYSIZE(os));
    SetDlgItemTextW(g_hwnd,905,os);
    if (ui_zh) _snwprintf(s,256,L"%s  ·  %d 壁纸，%d 轮播，%d 日历，%d 图标，%d 音效，%d 光标",pack.jade?L"Jade":pack.root[0]?L"自定义":L"内置图形",pack.nw,pack.ns,pack.nc,pack.ni,pack.na,pack.ncur);
    else set_fact(L"resources",s,256);
    if (using_original) wcscpy(s,BI("Longhorn 4074 v0.1.3  ·  24 walls, 20 slides, 12 cal, 12 icons, 5 sounds, 13 cursors","Longhorn 4074 v0.1.3  ·  24 壁纸，20 轮播，12 日历，12 图标，5 音效，13 光标"));
    _snwprintf(pinfo,ARRAYSIZE(pinfo),BI("Resources: %s","当前素材：%s"),s);
    SetDlgItemTextW(g_hwnd,906,pinfo);
    SetDlgItemTextW(g_hwnd,931,s);
    _snwprintf(uinfo,ARRAYSIZE(uinfo),BI("Updates: %s","软件更新：%s"),update_label());
    SetDlgItemTextW(g_hwnd,930,uinfo);
    CheckDlgButton(g_hwnd,942,reg_dword(PACK_REMIND,1)?BST_CHECKED:BST_UNCHECKED);
    SetDlgItemTextW(g_hwnd,941,active_download==&original_download?BI("Cancel download","取消下载"):
        has_local_original()?BI("Use saved 4074","使用本地 4074"):BI("Download Longhorn 4074","下载 Longhorn 4074"));
    SetDlgItemTextW(g_hwnd,977,active_download==&jade_download?BI("Cancel download","取消下载"):
        BI("Download Jade ZIP","下载 Jade ZIP"));
    EnableWindow(GetDlgItem(g_hwnd,941),active_download!=&jade_download);
    EnableWindow(GetDlgItem(g_hwnd,977),active_download!=&original_download);
    for (int id=932;id<=934;id++) EnableWindow(GetDlgItem(g_hwnd,id),!fetch_thread);
    EnableWindow(GetDlgItem(g_hwnd,902),!fetch_thread);
    EnableWindow(GetDlgItem(g_hwnd,970),!update_thread);
    CheckDlgButton(g_hwnd,971,reg_dword(L"AutoUpdate",0)?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(g_hwnd,973,reg_dword(ARCHIVE_SETTING,0)?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(g_hwnd,980,reg_dword(L"KeepPins",1)?BST_CHECKED:BST_UNCHECKED);
    CheckDlgButton(g_hwnd,981,reg_dword(L"ExperimentalCredProvider",0)?BST_CHECKED:BST_UNCHECKED);
    wchar_t cur_lui[MAX_PATH]={0}, bak_lui[MAX_PATH]={0};
    ULONGLONG cur_sz=0, bak_sz=0;
    if (exp_logonui_paths(cur_lui,ARRAYSIZE(cur_lui),bak_lui,ARRAYSIZE(bak_lui))) {
        cur_sz=exp_file_size(cur_lui);
        bak_sz=exp_file_size(bak_lui);
    }
    BOOL has_bak=bak_sz>4096;
    BOOL restored_orig=has_bak && cur_sz==bak_sz;
    SetDlgItemTextW(g_hwnd,996,restored_orig?
        BI("Original LogonUI.exe is active (safety backup System32\\LogonUI.exe.bak kept).",
           "当前已是原版 LogonUI.exe（已保留安全备份 System32\\LogonUI.exe.bak）。"):has_bak?
        BI("Backup detected: System32\\LogonUI.exe.bak exists · Click 'Restore Original LogonUI' anytime to revert.",
           "检测到原版备份：System32\\LogonUI.exe.bak 已存在 · 随时可点击“恢复原版 LogonUI”一键还原。"):is_process_admin()?
        BI("Current privilege: Administrator (UAC elevated) · Components auto-cache in %LOCALAPPDATA%\\LonghornShell\\Resources.",
           "当前权限：管理员 (已提权) · 实验组件自动缓存至 %LOCALAPPDATA%\\LonghornShell\\Resources。"):
        BI("Current privilege: Standard User (asInvoker) · No system files modified.",
           "当前权限：标准用户 (asInvoker) · 尚未修改任何系统文件。"));
    DWORD mode=reg_dword(L"TaskGrouping",3);
    if (mode>3) mode=3;
    HWND grp=GetDlgItem(g_hwnd,988);
    if (grp) { SendMessageW(grp,CB_SETCURSEL,mode,0); InvalidateRect(grp,NULL,FALSE); }
    DWORD side=reg_dword(L"SidebarSide",0);
    if (side>1) side=0;
    HWND sbc=GetDlgItem(g_hwnd,9891);
    if (sbc) { SendMessageW(sbc,CB_SETCURSEL,side,0); InvalidateRect(sbc,NULL,FALSE); }
    DWORD blur=reg_dword(L"GlassBlur",0);
    if (blur>2) blur=0;
    HWND gls=GetDlgItem(g_hwnd,949);
    if (gls) { SendMessageW(gls,CB_SETCURSEL,blur,0); InvalidateRect(gls,NULL,FALSE); }
    for (int i=945;i<=946;i++) EnableWindow(GetDlgItem(g_hwnd,i),!fetch_thread && theme_selected()>=0);
    for (int i=0;i<(int)ARRAYSIZE(options);++i) {
        BOOL on=!!reg_dword(options[i].key,options[i].def);
        CheckDlgButton(g_hwnd,1000+i,on?BST_CHECKED:BST_UNCHECKED);
    }
    control_status();
}
static void control_layout(void)
{
    SendMessageW(g_hwnd,WM_SETREDRAW,FALSE,0);
    while (count) DestroyWindow(children[--count]);
    g_edit_log=NULL;
    g_ngroups=0;
    BOOL win11=(g_ctrl_style==0);
    g_font=font(12,FW_NORMAL); g_font_bold=font(12,FW_BOLD);
    g_font_title=font(19,FW_BOLD); g_font_sub=font(12,FW_NORMAL);

    const wchar_t *tabs[]={
        BI("Overview","概览"),
        BI("Desktop & UI","桌面与窗口"),
        BI("Themes & packs","素材包与主题"),
        BI("Startup & power","启动与关机"),
        BI("Experimental","实验性")
    };
    const wchar_t *style_btn=win11?BI("Style: Longhorn 4074","样式：Longhorn 4074"):
        BI("Style: Windows 11","样式：现代 Windows 11");

    if (win11) {
        /* Left navigation rail (x: 0..175) */
        for (int i=0;i<TAB_COUNT;i++) add(-1,IDC_NAV+i,tabs[i],JADE_TAB,12,64+i*40,152,34);
        add(-1,940,BI("v0.1.9 · Portable\nChanges auto-save","v0.1.9 · 免安装便携版\n更改自动保存"),0,14,436,148,34);
        add(-1,903,style_btn,JADE_PUSH,12,478,152,32);
        add(-1,IDCANCEL,BI("Close","关闭"),JADE_PUSH,12,516,152,32);
    } else {
        /* Top horizontal glossy Jade tab strip (y: 0..46) + bottom-right utility buttons */
        for (int i=0;i<TAB_COUNT;i++) add(-1,IDC_NAV+i,tabs[i],JADE_TAB,14+i*148,7,140,32);
        add(-1,903,style_btn,JADE_PUSH,590,478,156,32);
        add(-1,IDCANCEL,BI("Close","关闭"),JADE_PUSH,590,516,156,32);
    }

    int px=win11?184:14, pw=win11?562:732, top=win11?12:54;
    int ix=px+14, iw=pw-28;
    int bw3=(iw-20)/3, bw2=(iw-10)/2;

    /* ---- Tab 0: Overview ---- */
    group(0,px,top,pw,98,BI("Current status","当前状态"));
    add(0,905,L"",0,ix,top+30,iw,16);
    add(0,901,L"",0,ix,top+47,iw,16);
    add(0,906,L"",0,ix,top+64,iw,16);
    add(0,930,L"",0,ix,top+80,iw,16);

    group(0,px,top+104,pw,94,BI("Quick actions","快捷操作"));
    add(0,912,BI("Start Longhorn","启动 Longhorn"),JADE_PUSH,ix,top+132,bw3,28);
    add(0,913,BI("Restore Windows","恢复 Windows"),JADE_PUSH,ix+bw3+10,top+132,bw3,28);
    add(0,902,BI("简体中文","English"),JADE_PUSH,ix+(bw3+10)*2,top+132,iw-(bw3+10)*2,28);
    add(0,914,tr(L"Settings"),JADE_PUSH,ix,top+165,bw3,28);
    add(0,915,BI("File Explorer","文件资源管理器"),JADE_PUSH,ix+bw3+10,top+165,bw3,28);
    add(0,970,BI("Check & download","检查并下载更新"),JADE_PUSH,ix+(bw3+10)*2,top+165,iw-(bw3+10)*2,28);

    group(0,px,top+204,pw,62,BI("One-click presets (fine-tune in Desktop & windows)","一键预设（可在“桌面与窗口”微调单项）"));
    add(0,954,BI("Classic 4074","纯净 4074 复古"),JADE_PUSH,ix,top+232,bw3,28);
    add(0,955,BI("Modern layout","现代布局"),JADE_PUSH,ix+bw3+10,top+232,bw3,28);
    add(0,958,BI("Extended glass","扩展 · 整窗半透明"),JADE_PUSH,ix+(bw3+10)*2,top+232,iw-(bw3+10)*2,28);

    int log_card_y=top+272, log_card_h=470-log_card_y;
    group(0,px,log_card_y,pw,log_card_h,BI("Activity log & updates","操作日志与更新"));
    add(0,971,BI("Update at startup","启动时自动更新"),JADE_CHECK,ix,log_card_y+28,bw3,22);
    add(0,973,BI("Archive previous EXE","归档旧版 EXE"),JADE_CHECK,ix+bw3+10,log_card_y+28,bw3,22);
    add(0,974,BI("Open archives","打开历史版本"),JADE_PUSH,ix+(bw3+10)*2,log_card_y+26,bw3,26);
    add(0,972,BI("Open app folder","打开程序目录"),JADE_PUSH,ix,log_card_y+56,bw3,26);
    add(0,975,BI("Project repository","打开项目仓库"),JADE_PUSH,ix+bw3+10,log_card_y+56,bw3,26);
    add(0,976,BI("Themes repository","打开主题仓库"),JADE_PUSH,ix+(bw3+10)*2,log_card_y+56,bw3,26);
    g_edit_log=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",g_log_buf,
        WS_CHILD|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY,
        S(ix),S(log_card_y+88),S(iw),S(470-(log_card_y+88)-10),g_hwnd,(HMENU)990,g_inst,NULL);
    SendMessageW(g_edit_log,WM_SETFONT,(WPARAM)g_font,FALSE);
    pages[count]=0; children[count++]=g_edit_log;

    /* ---- Tab 1: Desktop & windows (two columns inside content pane) ---- */
    int col_gap=10, col_w=(pw-col_gap)/2, c1x=px, c2x=px+col_w+col_gap;
    int c1i=c1x+12, c2i=c2x+12, cw=col_w-24;
    int g0_h=win11?240:216;
    int g2_y=top+g0_h+6, g2_h=414-g2_y;
    int g1_h=414-top;
    group(1,c1x,top,col_w,g0_h,BI("Taskbar & Start menu","任务栏与开始菜单"));
    group(1,c1x,g2_y,col_w,g2_h,BI("Pins, Run, cursors & multi-mon","固定、运行、光标与多屏"));
    group(1,c2x,top,pw-col_w-col_gap,g1_h,BI("Sidebar, windows & desktop","侧边栏、窗口与桌面"));

    int row_step=win11?17:15, row_h=win11?16:15;
    int y0=top+(win11?30:28), y1=top+(win11?29:28), y2=g2_y+(win11?47:43), y3=top+36;
    for (int i=0;i<(int)ARRAYSIZE(options);++i) {
        const Option *o=&options[i];
        const wchar_t *txt=ui_zh?o->zh:o->en;
        if (o->group==0) {
            add(1,1000+i,txt,JADE_CHECK,c1i,y0,cw,row_h);
            y0+=row_step;
        } else if (o->group==1) {
            add(1,1000+i,txt,JADE_CHECK,c2i,y1,pw-col_w-col_gap-24,row_h);
            y1+=row_step;
        } else if (o->group==2) {
            add(1,1000+i,txt,JADE_CHECK,c1i,y2,cw,row_h);
            y2+=row_step;
        } else if (o->group==3) {
            add(3,1000+i,txt,JADE_CHECK,ix,y3,iw-196,24);
            y3+=34;
        }
    }

    add(1,980,BI("Keep pinned app icons when closed","关闭所有窗口后仍保留固定应用图标"),JADE_CHECK,c1i,g2_y+(win11?30:28),cw,row_h);
    int cb_lbl_y=win11?360:366, cb_y=win11?377:383;
    int half_c=(cw-8)*42/100;
    add(1,985,BI("Sidebar edge","侧边栏位置"),0,c1i,cb_lbl_y,half_c,15);
    HWND sbc=add_combo(1,9891,c1i,cb_y,half_c,100);
    SendMessageW(sbc,CB_ADDSTRING,0,(LPARAM)BI("Right edge","右侧停靠"));
    SendMessageW(sbc,CB_ADDSTRING,0,(LPARAM)BI("Left edge","左侧停靠"));

    add(1,987,BI("Window grouping","窗口合并方式"),0,c1i+half_c+8,cb_lbl_y,cw-half_c-8,15);
    HWND grp=add_combo(1,988,c1i+half_c+8,cb_y,cw-half_c-8,130);
    SendMessageW(grp,CB_ADDSTRING,0,(LPARAM)BI("Always combine","始终合并"));
    SendMessageW(grp,CB_ADDSTRING,0,(LPARAM)BI("Combine when full","任务栏已满时合并"));
    SendMessageW(grp,CB_ADDSTRING,0,(LPARAM)BI("Never combine","从不合并"));
    SendMessageW(grp,CB_ADDSTRING,0,(LPARAM)BI("Follow Windows","跟随 Windows"));

    int c2w=pw-col_w-col_gap-24;
    add(1,959,BI("Window glass","窗口玻璃"),0,c2i,win11?380:385,88,18);
    HWND gls=add_combo(1,949,c2i+92,win11?377:382,c2w-92,120);
    SendMessageW(gls,CB_ADDSTRING,0,(LPARAM)BI("Clear Jade (default)","Jade 清透（默认）"));
    SendMessageW(gls,CB_ADDSTRING,0,(LPARAM)BI("Blurred (Blur)","模糊玻璃 (Blur)"));
    SendMessageW(gls,CB_ADDSTRING,0,(LPARAM)BI("Frosted (Acrylic)","亚克力磨砂 (Acrylic)"));

    int pbw=(pw-16)/3;
    add(1,957,BI("Original 4074 · Solid panes","原版 4074 · 文件区实色"),JADE_PUSH,px,420,pbw,26);
    add(1,956,BI("Extended · Translucent panes","扩展 · 整窗半透明"),JADE_PUSH,px+pbw+8,420,pbw,26);
    add(1,953,BI("Folder Options...","文件夹选项..."),JADE_PUSH,px+(pbw+8)*2,420,pw-(pbw+8)*2,26);
    add(1,950,BI("Choosing a glass style enables Longhorn Explorer with Clear glass and previews it if running.","选择玻璃风格会启用 Longhorn 资源管理器并关闭模糊；外壳运行时立即打开预览。"),0,px,450,pw,18);

    /* ---- Tab 2: Resources & themes ---- */
    int t2_c1h=win11?196:180;
    group(2,px,top,pw,t2_c1h,BI("Longhorn 4074  ·  Recommended pack","Longhorn 4074  ·  推荐原版素材包"));
    add(2,936,BI("For study and research only. Rights belong to Microsoft and other owners. Redistribution permission is unverified. Download from GitHub (10.8 MiB, v0.1.3) or import a local ZIP.","仅供学习与研究使用。素材归微软及其他权利人所有，未核实再分发授权。可从 GitHub 下载（10.8 MiB，v0.1.3），也可导入已下载的 ZIP。"),0,ix,top+32,iw,win11?42:34);
    add(2,941,L"",JADE_PUSH,ix,top+(win11?80:70),bw3,28);
    add(2,932,BI("Import ZIP...","手动导入 ZIP..."),JADE_PUSH,ix+bw3+10,top+(win11?80:70),bw3,28);
    add(2,933,BI("Link folder...","关联文件夹..."),JADE_PUSH,ix+(bw3+10)*2,top+(win11?80:70),iw-(bw3+10)*2,28);
    add(2,943,L"",0,ix,top+(win11?114:103),iw,20);
    add(2,942,BI("Recommend Longhorn 4074 on startup when another pack is active","使用其他素材包时，启动控制中心会推荐 Longhorn 4074"),JADE_CHECK,ix,top+(win11?138:126),iw,22);
    add(2,978,BI("Copy 4074 download link","复制 4074 下载链接"),JADE_PUSH,ix,top+(win11?164:150),bw2,26);
    add(2,977,BI("Download Jade ZIP","下载 Jade ZIP"),JADE_PUSH,ix+bw2+10,top+(win11?164:150),iw-bw2-10,26);

    int t2_c2y=top+t2_c1h+(win11?8:6), t2_c2h=470-t2_c2y;
    group(2,px,t2_c2y,pw,t2_c2h,BI("Theme manager, builder & slideshow","主题管理、打包器与相册"));
    add(2,931,L"",0,ix,t2_c2y+30,iw,18);
    add_combo(2,944,ix,t2_c2y+54,iw-266,170);
    theme_list();
    add(2,945,BI("Switch","切换"),JADE_PUSH,ix+iw-256,t2_c2y+52,92,28);
    add(2,946,BI("Forget (keep files)","移除记录（保留文件）"),JADE_PUSH,ix+iw-156,t2_c2y+52,156,28);
    add(2,935,BI("Choose wallpaper...","选择壁纸..."),JADE_PUSH,ix,t2_c2y+86,bw3,28);
    add(2,934,BI("Use Jade","使用 Jade"),JADE_PUSH,ix+bw3+10,t2_c2y+86,bw3,28);
    add(2,947,BI("Open Themes","打开主题目录"),JADE_PUSH,ix+(bw3+10)*2,t2_c2y+86,iw-(bw3+10)*2,28);
    add(2,948,BI("Pack Theme ZIP...","打包主题 ZIP..."),JADE_PUSH,ix,t2_c2y+120,bw3,28);
    add(2,9401,BI("Slideshow folder...","侧边栏相册目录..."),JADE_PUSH,ix+bw3+10,t2_c2y+120,bw3,28);
    add(2,9402,BI("Aurora Preview","动态极光预览"),JADE_PUSH,ix+(bw3+10)*2,t2_c2y+120,iw-(bw3+10)*2,28);
    add(2,9403,BI("Apply 4074 Bliss Wallpaper","一键应用 4074 Bliss 壁纸"),JADE_PUSH,ix,t2_c2y+154,bw2,28);
    add(2,9404,BI("Toggle 4074 Aero Cursors","切换 4074 Aero 光标方案"),JADE_PUSH,ix+bw2+10,t2_c2y+154,iw-bw2-10,28);
    add(2,938,BI("Pack a local folder into a theme ZIP, apply 4074 Bliss wallpaper, or toggle authentic 4074 Aero cursors.","支持一键打包本地主题 ZIP、应用 Build 4074 Bliss 桌面壁纸，或纯用户态切换原版 Aero 光标。"),0,ix,t2_c2y+188,iw,470-(t2_c2y+188)-6);

    /* ---- Tab 3: Startup & power ---- */
    group(3,px,top,pw,144,BI("Sign-in & exit screens","登录与退出效果"));
    group(3,px,top+152,pw,144,BI("Full-screen preview","全屏预览"));
    const wchar_t *screens[]={
        BI("Welcome screen","欢迎画面"),
        BI("Restart","重新启动"),
        BI("Shut down","关机"),
        BI("Sign out","注销")
    };
    int bw4=(iw-30)/4;
    for (int i=0;i<4;i++) add(3,960+i,screens[i],JADE_PUSH,ix+(bw4+10)*i,top+184,bw4,28);
    add(3,967,BI("Turn Off dialog (4074)","经典关机对话框 (4074)"),JADE_PUSH,ix,top+218,bw2,28);
    add(3,968,BI("Aurora screensaver","动态 Aurora 极光屏保"),JADE_PUSH,ix+bw2+10,top+218,iw-bw2-10,28);
    add(3,964,BI("Preview anytime without starting the shell. Click or press Esc to return; no power action is performed.","无需启动外壳即可全屏预览。单击画面或按 Esc 立即返回，预览不会执行任何电源操作。"),0,ix,top+252,iw,36);

    int t3_c3y=top+304, t3_c3h=470-t3_c3y;
    group(3,px,t3_c3y,pw,t3_c3h,BI("Portable mode & recovery","免安装说明与恢复"));
    add(3,965,BI("Portable edition runs alongside Explorer without administrator rights and never patches UEFI, BCD, or Windows system files.","免安装版与 Windows 资源管理器并行运行，无需管理员权限，不修改 UEFI、BCD 或任何系统文件。"),0,ix,t3_c3y+30,iw,34);
    add(3,966,BI("To exit at any time, click Restore Windows on Overview, choose Exit Longhorn Shell from the taskbar menu, or run LonghornShell.exe /restore.","随时可在“概览”点击“恢复 Windows”、在任务栏右键选择“退出 Longhorn Shell”，或运行 LonghornShell.exe /restore 恢复原生桌面。"),0,ix,t3_c3y+68,iw,470-(t3_c3y+68)-6);

    /* ---- Tab 4: Experimental (High Risk) ---- */
    add(4,991,BI("WARNING: May cause system crashes. Use at your own risk.",
                 "警告：可能导致系统崩溃，后果自负"),0,ix,top+6,iw,18);
    add(4,992,BI("Features below touch Windows sign-in architecture or protected system files. Test in a VM with snapshots.",
                 "以下选项涉及 Windows 登录架构与系统文件，仅建议在虚拟机快照中测试。"),0,ix,top+24,iw,30);

    int t4_c1y=top+66, t4_c1h=win11?144:128;
    group(4,px,t4_c1y,pw,t4_c1h,BI("Official Credential Provider (Logon User Tile)","官方 Credential Provider（登录框用户磁贴）"));
    add(4,993,BI("Uses Microsoft's official ICredentialProvider COM API to register a Longhorn-styled user tile on the sign-in screen without modifying LogonUI.exe. Requires Administrator (UAC) rights.",
                 "通过微软官方 ICredentialProvider COM 接口在登录界面注册 Longhorn 风格用户磁贴，不修改 LogonUI.exe，需管理员 (UAC) 权限注册原生 COM DLL。"),0,ix,t4_c1y+30,iw,win11?42:34);
    add(4,981,BI("Enable official Credential Provider logon tile experiment flag","启用官方 Credential Provider 登录磁贴实验配置标记"),JADE_CHECK,ix,t4_c1y+(win11?76:66),iw,22);
    add(4,982,BI("Register / Permission Guide...","查看权限与部署说明 / 注册磁贴..."),JADE_PUSH,ix,t4_c1y+(win11?106:94),bw2,28);
    add(4,986,BI("Open Windows Lock Screen Settings","打开 Windows 锁屏界面设置"),JADE_PUSH,ix+bw2+10,t4_c1y+(win11?106:94),iw-bw2-10,28);

    int t4_c2y=t4_c1y+t4_c1h+8, t4_c2h=470-t4_c2y;
    group(4,px,t4_c2y,pw,t4_c2h,BI("Replace LogonUI & System Components (1:1 Replication)","替换 LogonUI 等系统组件（1:1 复刻锁屏与登录）"));
    add(4,994,BI("VM RECOMMENDED · Critical risk: replacing LogonUI can crash Windows",
                 "建议在虚拟机运行 · 极高风险：替换系统登录组件极易导致崩溃与黑屏"),0,ix,t4_c2y+30,iw,18);
    add(4,995,BI("1:1 lockscreen & logon replication replaces C:\\Windows\\System32\\LogonUI.exe and related components. Requires Administrator + TrustedInstaller ownership, and Windows Updates automatically revert it.",
                 "实现 1:1 复刻原生锁屏/登录需要替换 C:\\Windows\\System32\\LogonUI.exe 等受保护系统组件。需授予管理员及 TrustedInstaller 权限，且 Windows 更新后会被自动还原。"),0,ix,t4_c2y+50,iw,win11?52:44);
    int b1w=(iw-20)*38/100, b2w=(iw-20)*32/100, b3w=iw-20-b1w-b2w;
    int t4_by=t4_c2y+(win11?110:100);
    add(4,983,BI("Replace LogonUI (VM)","替换 LogonUI（虚拟机）"),JADE_DANGER,ix,t4_by,b1w,32);
    add(4,989,BI("Restore Original LogonUI","恢复原版 LogonUI"),JADE_PUSH,ix+b1w+10,t4_by,b2w,32);
    add(4,984,BI("Safe 1:1 Preview","安全预览 1:1"),JADE_PUSH,ix+b1w+b2w+20,t4_by,b3w,32);
    int t4_sy=t4_by+40;
    add(4,996,L"",0,ix,t4_sy,iw,470-t4_sy-6);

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
static void control_preview(int index)
{
    if (index<0 || index>3 || g_demo || g_shotdir[0]) return;
    g_scr_w=GetSystemMetrics(SM_CXSCREEN);
    g_scr_h=GetSystemMetrics(SM_CYSCREEN);
    if (index==0) {
        status_display(L"Waiting for DIMS...",FALSE,TRUE,TRUE);
        status_end_after(2600);
    } else {
        status_display(power_lines[index-1],FALSE,FALSE,TRUE);
        status_end_after(2800);
    }
}
static void apply_glass_style(BOOL extended)
{
    reg_set_dword(L"LonghornExplorer",1);
    reg_set_dword(L"GlassBlur",0);
    reg_set_dword(L"GlassPanes",extended?1:0);
    reg_set_dword(L"GlassMaximized",extended?1:0);
    control_sync();
    control_notify();
    control_log(extended?BI("Applied Extended glass style (translucent panes & dark maximized bar).","已应用扩展风格（清透整窗半透明与深色最大化标题栏）。"):
        BI("Applied Original 4074 glass style (solid panes & opaque maximized bar).","已应用原版 4074 风格（清透边框、文件区实色）。"));
    HWND tb=FindWindowW(L"LonghornPortableTaskbar",NULL);
    if (tb) {
        DWORD pid=0;
        GetWindowThreadProcessId(tb,&pid);
        if (pid) AllowSetForegroundWindow(pid);
        PostMessageW(tb,WM_APP_EXPLORER,0,0);
    }
}
static void control_size(RECT *suggested,UINT dpi)
{
    MONITORINFO m={.cbSize=sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(g_hwnd,MONITOR_DEFAULTTONEAREST),&m);
    RECT a=m.rcWork;
    int w=a.right-a.left,h=a.bottom-a.top;
    g_s=g_force_scale>0?g_force_scale:dpi/96.0;
    if (g_force_scale<=0) g_s=min(g_s,min(w/790.0,h/(g_ctrl_style==0?620.0:650.0)));
    int cw=S(CTRL_W), ch=S(CTRL_H);
    int ww=cw, wh=ch;
    if (g_ctrl_style==0) {
        RECT wr={0,0,cw,ch};
        DWORD st=(DWORD)GetWindowLongPtrW(g_hwnd,GWL_STYLE);
        DWORD ex=(DWORD)GetWindowLongPtrW(g_hwnd,GWL_EXSTYLE);
        AdjustWindowRectEx(&wr,st,FALSE,ex);
        ww=wr.right-wr.left;
        wh=wr.bottom-wr.top;
    }
    int x=suggested?suggested->left:a.left+(w-ww)/2;
    int y=suggested?suggested->top:a.top+(h-wh+(g_ctrl_style==0?0:S(64)))/2;
    if (y<a.top+(g_ctrl_style==0?0:S(g_frame.top)+2)) y=a.top+(g_ctrl_style==0?0:S(g_frame.top)+2);
    SetWindowPos(g_hwnd,NULL,x,y,ww,wh,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    control_layout();
}
static void apply_control_style(int style)
{
    g_ctrl_style=style?1:0;
    reg_set_dword(L"ControlStyle",(DWORD)g_ctrl_style);
    if (!g_hwnd) return;
    BOOL vis=IsWindowVisible(g_hwnd);
    DWORD st=(g_ctrl_style==0)
        ?(WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN)
        :(WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN);
    if (vis) st|=WS_VISIBLE;
    SetWindowLongPtrW(g_hwnd,GWL_STYLE,(LONG_PTR)st);
    DWORD corner=(g_ctrl_style==0)?2:1;
    DwmSetWindowAttribute(g_hwnd,33,&corner,sizeof(corner));
    if (g_ctrl_style==0) {
        COLORREF cap=RGB(243,243,243), txt=RGB(26,26,26);
        DwmSetWindowAttribute(g_hwnd,35,&cap,sizeof(cap));
        DwmSetWindowAttribute(g_hwnd,36,&txt,sizeof(txt));
    }
    SetWindowTextW(g_hwnd,tr(L"Longhorn Control"));
    control_size(NULL,lh_dpi_window(g_hwnd));
    jade_rim(TRUE);
}
static void download_done(DWORD result)
{
    WaitForSingleObject(fetch_thread,INFINITE);
    CloseHandle(fetch_thread);
    fetch_thread=NULL;
    const ThemeDownload *theme=active_download;
    active_download=NULL;
    if (cancelled()) result=FETCH_CANCEL;
    wchar_t path[MAX_PATH];
    if (result==FETCH_OK && !save_download(path,theme)) result=FETCH_DISK;
    const wchar_t *status=result==FETCH_OK?BI("Verified ZIP saved to Themes.","已校验并保存到主题目录。"):
        result==FETCH_CANCEL?BI("Download cancelled.","已取消下载。"):
        result==FETCH_BAD?BI("Verification failed. Check the source or import manually.","文件校验失败，未保存。请检查来源或手动导入。"):
        result==FETCH_DISK?BI("Cannot save to Themes. Use a local folder and import manually.","无法保存到主题目录，请下载到本地后手动导入。"):
        BI("Download failed. Check your connection or import a local ZIP.","下载失败。请检查网络，或手动导入本地 ZIP。");
    SetDlgItemTextW(g_hwnd,943,status);
    control_log(status);
    if (result==FETCH_OK && theme==&original_download) set_resources(g_hwnd,L"import",path);
    free(fetch_bytes); fetch_bytes=NULL;
    control_sync();
    if (result!=FETCH_OK && result!=FETCH_CANCEL)
        MessageBoxW(g_hwnd,status,theme==&jade_download?L"Jade":L"Longhorn 4074",MB_ICONWARNING);
}

static void download_start(const ThemeDownload *theme)
{
    if (g_demo || g_shotdir[0]) return;
    if (fetch_thread) {
        if (theme==active_download) {
            InterlockedExchange(&cancel_fetch,1);
            SetDlgItemTextW(g_hwnd,943,BI("Cancelling...","正在取消..."));
        }
        return;
    }
    select_page(2);
    if (theme==&original_download && original_slot>=0) {
        ResourcePack *local=calloc(1,sizeof(*local));
        BOOL valid=local && pack_scan(local,themes[original_slot].path,TRUE) && original_pack(local);
        free(local);
        if (valid) { set_resources(g_hwnd,L"switch",themes[original_slot].path); control_sync(); return; }
    }
    InterlockedExchange(&cancel_fetch,0);
    fetch_bytes=malloc(theme->size+1);
    wchar_t path[MAX_PATH];
    if (fetch_bytes && theme_cache(path,theme) && verified_file(path,fetch_bytes,theme->size,theme->sha)) {
        if (theme==&original_download) set_resources(g_hwnd,L"import",path);
        else {
            const wchar_t *status=BI("Verified Jade ZIP is in Themes.","已校验，Jade ZIP 位于主题目录。");
            SetDlgItemTextW(g_hwnd,943,status);
            control_log(status);
        }
        free(fetch_bytes); fetch_bytes=NULL; control_sync(); return;
    }
    active_download=theme;
    if (fetch_bytes) fetch_thread=CreateThread(NULL,0,fetch_theme,g_hwnd,0,NULL);
    if (!fetch_thread) {
        active_download=NULL;
        free(fetch_bytes); fetch_bytes=NULL;
        SetDlgItemTextW(g_hwnd,943,BI("Could not start the download.","无法启动下载。")); return;
    }
    SetDlgItemTextW(g_hwnd,943,BI("Connecting to GitHub...","正在连接 GitHub..."));
    control_log(theme==&jade_download?BI("Downloading Jade from LonghornShell-Themes...","正在从主题仓库下载 Jade..."):
        BI("Downloading Longhorn 4074 from LonghornShell-Themes...","正在从主题仓库下载 Longhorn 4074..."));
    control_sync();
}

static void recommend_pack(void)
{
    if (using_original || !reg_dword(PACK_REMIND,1) || g_demo || g_shotdir[0]) return;
    TASKDIALOG_BUTTON buttons[]={
        {960,has_local_original()?BI("Use saved 4074","使用本地 4074"):BI("Download (10.8 MiB)","下载（10.8 MiB）")},
        {961,BI("Import ZIP...","手动导入 ZIP...")},
        {IDCANCEL,BI("Not now","暂不使用")}
    };
    TASKDIALOGCONFIG config={.cbSize=sizeof(config),.hwndParent=g_hwnd,.hInstance=g_inst,
        .dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_POSITION_RELATIVE_TO_WINDOW|TDF_SIZE_TO_CONTENT,
        .pszWindowTitle=L"Longhorn 4074",
        .pszMainInstruction=BI("Try the original Longhorn 4074 resource pack","推荐使用 Longhorn 4074 原版素材包"),
        .pszContent=BI("Download wallpapers, icons and sounds from GitHub or import a ZIP you already have. You can review the pack before applying it. Your wallpaper stays unchanged.\n\nFor study and research only. Rights belong to Microsoft and other owners. Redistribution permission is unverified.",
            "从 GitHub 下载壁纸、图标和音效，或导入已下载的 ZIP。确认后才会应用，当前壁纸保持不变。\n\n仅供学习与研究使用。素材归微软及其他权利人所有，未核实再分发授权。"),
        .cButtons=ARRAYSIZE(buttons),.pButtons=buttons,.nDefaultButton=IDCANCEL,
        .pszVerificationText=BI("Do not show again (change in Resources)","不再提示（可在“素材包与主题”页重新开启）")};
    int chosen=IDCANCEL;
    BOOL hide=FALSE;
    if (FAILED(TaskDialogIndirect(&config,&chosen,NULL,&hide))) return;
    if (hide) { reg_set_dword(PACK_REMIND,0); control_sync(); }
    if (chosen==960) download_start(&original_download);
    else if (chosen==961) { select_page(2); set_resources(g_hwnd,L"import",NULL); control_sync(); }
}

static LRESULT CALLBACK control_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps); jade_page(dc); EndPaint(h,&ps); return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HWND ctl=(HWND)lp;
        int cid=GetDlgCtrlID(ctl);
        BOOL win11=(g_ctrl_style==0);
        if (ctl==g_edit_log) {
            SetTextColor((HDC)wp,win11?RGB(26,26,26):RGB(16,47,66));
            SetBkColor((HDC)wp,win11?RGB(250,250,250):RGB(247,251,253));
            HBRUSH br=win11?g_log_w11_brush:g_log_brush;
            return (LRESULT)(br?br:GetStockObject(WHITE_BRUSH));
        }
        if (cid==991 || cid==992) {
            SetTextColor((HDC)wp,cid==991?RGB(196,43,28):RGB(122,28,22));
            SetBkColor((HDC)wp,win11?RGB(253,243,242):RGB(255,238,238));
            HBRUSH br=win11?g_warn_w11_brush:g_warn_brush;
            return (LRESULT)(br?br:GetStockObject(WHITE_BRUSH));
        }
        if (cid==994) {
            SetTextColor((HDC)wp,RGB(196,43,28));
            SetBkColor((HDC)wp,RGB(255,255,255));
            return (LRESULT)GetStockObject(WHITE_BRUSH);
        }
        if (cid==940 || cid==950) {
            SetTextColor((HDC)wp,win11?RGB(95,95,95):RGB(34,72,94));
            SetBkColor((HDC)wp,win11?RGB(243,243,243):RGB(242,248,251));
            HBRUSH br=win11?g_win11_brush:g_jade_brush;
            return (LRESULT)(br?br:GetStockObject(WHITE_BRUSH));
        }
        SetTextColor((HDC)wp,win11?RGB(26,26,26):RGB(16,47,66));
        SetBkColor((HDC)wp,RGB(255,255,255));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    case WM_APP_HOVER:
        update_hover((int)wp);
        return 0;
    case WM_MOVING: {
        if (g_ctrl_style==0) return FALSE;
        RECT *r=(RECT*)lp;
        MONITORINFO mi={.cbSize=sizeof(mi)};
        if (GetMonitorInfoW(MonitorFromRect(r,MONITOR_DEFAULTTONEAREST),&mi)) {
            int y=mi.rcWork.top+S(g_frame.top)+1;
            if (r->top<y) OffsetRect(r,0,y-r->top);
        }
        return TRUE;
    }
    case WM_WINDOWPOSCHANGED: jade_rim(FALSE); break;
    case WM_ACTIVATE: if (LOWORD(wp)!=WA_INACTIVE && count) control_sync(); g_frame.active=LOWORD(wp)!=WA_INACTIVE; jade_rim(TRUE); break;
    case WM_DPICHANGED: if (g_hwnd) control_size((RECT*)lp,HIWORD(wp)); return 0;
    case UPDATE_MESSAGE:
        if (update_thread) {
            WaitForSingleObject(update_thread,INFINITE);
            CloseHandle(update_thread); update_thread=NULL;
            update_state=(int)wp;
            control_log(update_label());
            control_sync();
            if (update_state==2 && update_new_path[0]) {
                if (!update_restart_into_new(h)) {
                    DeleteFileW(update_new_path);
                    update_new_path[0]=0;
                    update_state=3;
                    control_log(BI("Could not start the update. The current EXE was kept.","无法启动更新，已保留当前 EXE。"));
                    control_sync();
                }
            }
        }
        return 0;
    case CLEANUP_OLD_MESSAGE:
        update_prompt_archive_old(h);
        return 0;
    case OFFER_MESSAGE: recommend_pack(); return 0;
    case FETCH_MESSAGE: if (fetch_thread) download_done((DWORD)wp); return 0;
    case FETCH_PROGRESS:
        if (fetch_thread && !cancelled()) {
            wchar_t s[80];
            _snwprintf(s,80,BI("Downloading from GitHub... %u%%","正在从 GitHub 下载... %u%%"),(unsigned)wp);
            SetDlgItemTextW(h,943,s);
        }
        return 0;
    case WM_TIMER: control_status(); return 0;
    case WM_APP_RELOAD: control_sync(); return 0;
    case WM_APP+200: control_layout(); SetFocus(GetDlgItem(h,902)); return 0;
    case WM_COMMAND: {
        int id=LOWORD(wp), code=HIWORD(wp);
        if (code==CBN_SELCHANGE) {
            int sel=(int)SendMessageW((HWND)lp,CB_GETCURSEL,0,0);
            InvalidateRect((HWND)lp,NULL,FALSE);
            if (id==949 && sel>=0 && sel<=2) {
                reg_set_dword(L"GlassBlur",(DWORD)sel);
                control_log(sel==0?BI("Window glass set to Clear Jade.","窗口玻璃已切换为 Jade 清透。"):
                    sel==1?BI("Window glass set to Blurred.","窗口玻璃已切换为模糊玻璃。"):
                    BI("Window glass set to Frosted (Acrylic).","窗口玻璃已切换为亚克力磨砂。"));
                control_notify();
            } else if (id==988 && sel>=0 && sel<=3) {
                reg_set_dword(L"TaskGrouping",(DWORD)sel);
                control_log(BI("Updated taskbar window grouping mode.","已更新任务栏窗口合并方式。"));
                control_notify();
            } else if (id==9891 && sel>=0 && sel<=1) {
                reg_set_dword(L"SidebarSide",(DWORD)sel);
                control_log(sel==0?BI("Sidebar docked to Right edge.","侧边栏已设为右侧停靠。"):
                    BI("Sidebar docked to Left edge.","侧边栏已设为左侧停靠。"));
                control_notify();
            } else if (id==944) {
                control_sync();
            }
            return 0;
        }
        if (code!=BN_CLICKED) break;
        if (id>=IDC_NAV && id<IDC_NAV+TAB_COUNT) { select_page(id-IDC_NAV); return 0; }
        if (id==IDCANCEL) { DestroyWindow(h); return 0; }
        if (id==902) {
            reg_set_dword(L"LanguageZH",!ui_zh); ui_language_load(); control_notify();
            SetWindowTextW(h,tr(L"Longhorn Control"));
            control_log(BI("Switched interface language to English.","已将界面语言切换为简体中文。"));
            PostMessageW(h,WM_APP+200,0,0); return 0;
        }
        if (id==903) {
            apply_control_style(!g_ctrl_style);
            control_log(g_ctrl_style==0
                ?BI("Switched Control Center style to Modern Windows 11.","已将控制中心切换为现代 Windows 11 风格。")
                :BI("Switched Control Center style to Longhorn 4074 Jade.","已将控制中心切换为 Longhorn 4074 Jade 玻璃风格。"));
            return 0;
        }
        if (id==970) {
            control_log(BI("Checking GitHub for updates...","正在检查 GitHub 更新..."));
            check_update(); control_sync(); return 0;
        }
        if (id==971) { reg_set_dword(L"AutoUpdate",IsDlgButtonChecked(h,id)==BST_CHECKED); return 0; }
        if (id==972) { launch(g_dir,NULL); return 0; }
        if (id==973) { reg_set_dword(ARCHIVE_SETTING,IsDlgButtonChecked(h,id)==BST_CHECKED); return 0; }
        if (id==974) {
            wchar_t path[MAX_PATH];
            if (!app_dir(ARCHIVE_FOLDER,path) || !launch(path,NULL))
                control_log(BI("Could not open the archive folder.","无法打开历史版本目录。"));
            return 0;
        }
        if (id==975 || id==976) {
            if (!launch(id==975?GITHUB_URL PROJECT_PATH:GITHUB_URL THEMES_PATH,NULL))
                control_log(BI("Could not open the GitHub repository.","无法打开 GitHub 仓库。"));
            return 0;
        }
        if (id==977) { download_start(&jade_download); return 0; }
        if (id==978) {
            const wchar_t url[]=GITHUB_URL ORIGINAL_PATH;
            const wchar_t *status=clipboard_copy_text(h,url,ARRAYSIZE(url)-1)?
                BI("4074 download link copied.","已复制 4074 下载链接。"):
                BI("Could not copy the link.","无法复制下载链接。");
            SetDlgItemTextW(h,943,status);
            control_log(status);
            return 0;
        }
        if (id==947) {
            wchar_t path[MAX_PATH];
            if (app_dir(L"Themes",path)) launch(path,NULL);
            return 0;
        }
        if (id==948) {
            wchar_t out_zip[MAX_PATH]={0};
            if (pack_build_zip_dialog(h,out_zip,ARRAYSIZE(out_zip)) && out_zip[0]) {
                control_log(BI("Built custom theme ZIP; importing...","已生成自定义主题 ZIP，正在导入..."));
                PackStage tmp={0};
                ResourcePack *next=calloc(1,sizeof(*next));
                if (next && pack_archive(next,out_zip,&tmp)) {
                    if (RegSetKeyValueW(HKEY_CURRENT_USER,REG_KEY,PACK_VALUE,REG_SZ,next->root,(DWORD)((wcslen(next->root)+1)*sizeof(wchar_t)))==ERROR_SUCCESS) {
                        pack=*next;
                        using_original=original_pack(&pack);
                        remember_theme(out_zip);
                        theme_list();
                        tmp.root[0]=0;
                        reset_media_cache();
                        img_free(&g_st_bg); g_st_bg_tried=FALSE;
                        img_free(&ctrl_images[5]); img_load(L"aurora",&ctrl_images[5]);
                        HWND host=FindWindowExW(HWND_MESSAGE,NULL,L"LonghornPortableExplorerHost",NULL);
                        if (host && host!=g_exhost) PostMessageW(host,WM_APP_RELOAD,1,0);
                        HWND tb=FindWindowW(L"LonghornPortableTaskbar",NULL);
                        if (tb) PostMessageW(tb,WM_APP_RELOAD,1,0);
                        control_log(BI("Applied newly built custom theme ZIP.","已应用新打包的自定义主题 ZIP。"));
                    }
                }
                stage_drop(&tmp);
                free(next);
                control_sync();
            }
            return 0;
        }
        if (id==9401) {
            IFileOpenDialog *dlg=NULL;
            IShellItem *item=NULL;
            PWSTR path=NULL;
            if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&dlg))) {
                IFileOpenDialog_SetTitle(dlg,BI("Choose Sidebar Slideshow photo folder (Cancel to clear)","选择侧边栏图片放映相册目录（取消可恢复默认主题包轮播）"));
                IFileOpenDialog_SetOptions(dlg,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
                if (SUCCEEDED(IFileOpenDialog_Show(dlg,h)) && SUCCEEDED(IFileOpenDialog_GetResult(dlg,&item))) {
                    IShellItem_GetDisplayName(item,SIGDN_FILESYSPATH,&path);
                    IShellItem_Release(item);
                }
                IFileOpenDialog_Release(dlg);
            }
            if (path) {
                reg_set_str(L"SidebarSlidesFolder",path);
                CoTaskMemFree(path);
                control_log(BI("Updated custom Sidebar slideshow folder.","已更新侧边栏自定义相册目录。"));
            } else {
                RegDeleteKeyValueW(HKEY_CURRENT_USER,REG_KEY,L"SidebarSlidesFolder");
                control_log(BI("Reset Sidebar slideshow to active theme pack.","已恢复侧边栏轮播为当前主题包图片。"));
            }
            HWND tb=FindWindowW(L"LonghornPortableTaskbar",NULL);
            if (tb) PostMessageW(tb,WM_APP_RELOAD,1,0);
            return 0;
        }
        if (id==9402 || id==968) {
            g_scr_w=GetSystemMetrics(SM_CXSCREEN);
            g_scr_h=GetSystemMetrics(SM_CYSCREEN);
            aurora_start(TRUE);
            control_log(BI("Opened full-screen 4074 Aurora screensaver preview.","已打开 Build 4074 动态极光屏保预览。"));
            return 0;
        }
        if (id==9403) {
            const wchar_t *bliss=pack_bliss_wall();
            if (bliss && bliss[0]) {
                SystemParametersInfoW(SPI_SETDESKWALLPAPER,0,(void*)bliss,SPIF_UPDATEINIFILE|SPIF_SENDCHANGE);
                control_log(BI("Applied Build 4074 Bliss wallpaper to desktop.","已将 Build 4074 Bliss 壁纸应用到桌面。"));
            } else {
                MessageBoxW(h,BI("No Build 4074 Bliss wallpaper was found in the active pack. Download or import the Longhorn 4074 pack first.","当前素材包中未找到 Build 4074 Bliss 壁纸，请先下载或导入 Longhorn 4074 素材包。"),L"Longhorn",MB_ICONINFORMATION);
            }
            return 0;
        }
        if (id==9404) {
            BOOL next_on=!reg_dword(L"LonghornCursors",0);
            if (next_on && pack.ncur<=0) {
                MessageBoxW(h,BI("No Build 4074 Aero cursors were found in the active pack. Download or import the Longhorn 4074 v0.1.3 resource pack first.","当前素材包中未找到 Build 4074 Aero 光标文件，请先下载或导入 Longhorn 4074 v0.1.3 素材包。"),L"Longhorn",MB_ICONINFORMATION);
                return 0;
            }
            reg_set_dword(L"LonghornCursors",next_on?1:0);
            cursors_sync(next_on);
            control_log(next_on?BI("Applied Build 4074 Aero cursor scheme.","已启用 Build 4074 Aero 光标方案。"):BI("Restored original Windows cursor scheme.","已恢复 Windows 原版光标方案。"));
            control_sync();
            control_notify();
            return 0;
        }
        if (id==967) {
            g_scr_w=GetSystemMetrics(SM_CXSCREEN);
            g_scr_h=GetSystemMetrics(SM_CYSCREEN);
            session_shutdown_prompt(TRUE);
            control_log(BI("Opened Build 4074 Turn Off Computer dialog preview.","已打开 Build 4074 经典关机对话框预览。"));
            return 0;
        }
        if (id==945 || id==946) {
            int i=theme_selected();
            if (i<0 || i>=64 || fetch_thread) return 0;
            if (id==945) set_resources(h,L"switch",themes[i].path);
            else if (!_wcsicmp(pack.root,themes[i].path))
                MessageBoxW(h,BI("Switch to another theme first.","请先切换到其他主题。"),L"Longhorn",MB_OK);
            else {
                *themes[i].path=*themes[i].label=0;
                if (i==original_slot) original_slot=-1;
                theme_save(i); theme_list();
                control_log(BI("Removed theme entry from list (files kept).","已从列表移除主题记录（保留本地文件）。"));
            }
            control_sync(); return 0;
        }
        if (id==980) {
            reg_set_dword(L"KeepPins",IsDlgButtonChecked(h,id)==BST_CHECKED);
            control_sync(); control_notify(); return 0;
        }
        if (id==981) {
            reg_set_dword(L"ExperimentalCredProvider",IsDlgButtonChecked(h,id)==BST_CHECKED);
            control_log(IsDlgButtonChecked(h,id)==BST_CHECKED?
                BI("Enabled official Credential Provider experiment flag.","已开启官方 Credential Provider 登录磁贴实验标记。"):
                BI("Disabled official Credential Provider experiment flag.","已关闭官方 Credential Provider 登录磁贴实验标记。"));
            return 0;
        }
        if (id==982) { exp_credential_provider_action(h); return 0; }
        if (id==986) { launch(L"ms-settings:lockscreen",NULL); return 0; }
        if (id==983) { exp_logonui_action(h); return 0; }
        if (id==989) { exp_logonui_restore(h); return 0; }
        if (id==984) {
            wchar_t lui[MAX_PATH]={0};
            if (exp_find_component(L"LonghornLogonUI",L"exe",lui,ARRAYSIZE(lui))) launch(lui,L"/preview");
            else control_preview(0);
            return 0;
        }
        if (id==941) { download_start(&original_download); return 0; }
        if (id==942) { reg_set_dword(PACK_REMIND,IsDlgButtonChecked(h,id)==BST_CHECKED); return 0; }
        if (id>=932 && id<=934) {
            set_resources(h,id==932?L"import":id==933?L"folder":L"reset",NULL); control_sync(); return 0;
        }
        if (id==956 || id==957 || id==958) {
            apply_glass_style(id!=957); return 0;
        }
        if (id>=960 && id<=963) {
            control_preview(id-960); return 0;
        }
        const wchar_t *cmd=id==912?L"/start":id==913?L"/restore":id==914?L"/settings":
            id==915?L"/explorer":id==935?L"/settings appearance":id==953?L"/properties folders":NULL;
        if (cmd) {
            if (!lh_run(cmd)) MessageBoxW(h,BI("Could not start Longhorn Shell.","无法启动 Longhorn Shell。"),L"Longhorn Control",MB_ICONERROR);
            else if (id==912) control_log(BI("Starting Longhorn desktop...","正在启动 Longhorn 桌面..."));
            else if (id==913) control_log(BI("Restoring Windows taskbar...","正在恢复 Windows 原生任务栏..."));
            return 0;
        }
        if (id>=1000 && id<1000+(int)ARRAYSIZE(options)) {
            BOOL on=IsDlgButtonChecked(h,id)==BST_CHECKED;
            if (!wcscmp(options[id-1000].key,L"LonghornCursors")) {
                if (on && pack.ncur<=0) {
                    CheckDlgButton(h,id,BST_UNCHECKED);
                    MessageBoxW(h,BI("No Build 4074 Aero cursors were found in the active pack. Download or import the Longhorn 4074 v0.1.3 resource pack first.","当前素材包中未找到 Build 4074 Aero 光标文件，请先下载或导入 Longhorn 4074 v0.1.3 素材包。"),L"Longhorn",MB_ICONINFORMATION);
                    return 0;
                }
                reg_set_dword(options[id-1000].key,on);
                cursors_sync(on);
            } else {
                reg_set_dword(options[id-1000].key,on);
            }
        } else if (id==954 || id==955) {
            for (int i=0;i<(int)ARRAYSIZE(options);i++)
                if (options[i].preset) reg_set_dword(options[i].key,id==955);
            if (id==954) reg_set_dword(L"GlassBlur",0);
            control_log(id==954?BI("Applied Classic 4074 preset.","已应用“纯净 4074 复古”预设。"):
                BI("Applied Modern layout preset.","已应用“现代布局”预设。"));
        } else break;
        control_sync();
        RedrawWindow(h,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        control_notify(); return 0;
    }
    case WM_DESTROY:
        InterlockedExchange(&cancel_fetch,1);
        if (g_log_brush) { DeleteObject(g_log_brush); g_log_brush=NULL; }
        if (g_warn_brush) { DeleteObject(g_warn_brush); g_warn_brush=NULL; }
        if (g_log_w11_brush) { DeleteObject(g_log_w11_brush); g_log_w11_brush=NULL; }
        if (g_warn_w11_brush) { DeleteObject(g_warn_w11_brush); g_warn_w11_brush=NULL; }
        if (g_win11_brush) { DeleteObject(g_win11_brush); g_win11_brush=NULL; }
        if (g_jade_brush) { DeleteObject(g_jade_brush); g_jade_brush=NULL; }
        PostQuitMessage(0); return 0;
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
    install_license();
    pack_load();
    using_original=original_pack(&pack);
    theme_load();
    remember_theme(NULL);
    g_log_brush=CreateSolidBrush(RGB(247,251,253));
    g_warn_brush=CreateSolidBrush(RGB(255,238,238));
    g_log_w11_brush=CreateSolidBrush(RGB(250,250,250));
    g_warn_w11_brush=CreateSolidBrush(RGB(253,243,242));
    g_win11_brush=CreateSolidBrush(RGB(243,243,243));
    g_jade_brush=CreateSolidBrush(RGB(242,248,251));
    g_ctrl_style=reg_dword(L"ControlStyle",0)?1:0;
    const wchar_t *art[]={L"pl-computer",L"sm-settings",L"sm-paint",L"standby",L"lhflag",L"aurora",L"security"};
    for (int i=0;i<7;i++) img_load(art[i],&ctrl_images[i]);
    WNDCLASSW wc={.hInstance=g_inst,.lpfnWndProc=control_proc,.lpszClassName=L"LonghornControlWnd",
        .hCursor=LoadCursorW(NULL,IDC_ARROW),.hIcon=LoadIconW(g_inst,MAKEINTRESOURCEW(1))};
    if (!RegisterClassW(&wc)) return 1;
    wc.lpfnWndProc=jade_proc; wc.lpszClassName=L"LonghornControlRim";
    if (!RegisterClassW(&wc)) return 1;
    wc.lpfnWndProc=st_proc; wc.lpszClassName=L"LonghornStatus";
    RegisterClassW(&wc);
    wc.lpfnWndProc=pw_proc; wc.lpszClassName=L"LonghornPowerDlg";
    RegisterClassW(&wc);
    g_hwnd=CreateWindowExW(WS_EX_APPWINDOW,L"LonghornControlWnd",L"Longhorn Control",WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,0,0,1,1,NULL,NULL,g_inst,NULL);
    if (!g_hwnd) return 1;
    g_rim=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"LonghornControlRim",L"",WS_POPUP,0,0,1,1,g_hwnd,NULL,g_inst,NULL);
    if (!g_rim) return 1;
    g_pw_wnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,L"LonghornPowerDlg",L"",WS_POPUP,0,0,1,1,NULL,NULL,g_inst,NULL);
    control_log(BI("Longhorn Control v0.1.9 ready. Click Start Longhorn to switch desktops.","Longhorn 控制中心 v0.1.9 已就绪。点击“启动 Longhorn”才会切换桌面。"));
    apply_control_style(g_ctrl_style);
    ShowWindow(g_hwnd,SW_SHOW); jade_rim(TRUE); SetTimer(g_hwnd,1,1200,NULL);
    if (reg_dword(L"AutoUpdate",0)) check_update();
    if (g_old_exe[0]) PostMessageW(g_hwnd,CLEANUP_OLD_MESSAGE,0,0);
    else PostMessageW(g_hwnd,OFFER_MESSAGE,0,0);
    MSG m;
    while (GetMessageW(&m,NULL,0,0)>0) {
        if (g_st && IsWindowVisible(g_st) && (m.message==WM_KEYDOWN || m.message==WM_SYSKEYDOWN)) {
            if (m.wParam==VK_ESCAPE) status_hide();
            continue;
        }
        if (g_pw_wnd && IsWindowVisible(g_pw_wnd) && (m.message==WM_KEYDOWN || m.message==WM_SYSKEYDOWN)) {
            if (m.wParam==VK_ESCAPE) pw_close();
            continue;
        }
        if (m.message==WM_KEYDOWN && m.wParam==VK_TAB && GetKeyState(VK_CONTROL)<0) {
            select_page((g_cur_tab+(GetKeyState(VK_SHIFT)<0?TAB_COUNT-1:1))%TAB_COUNT);
            SetFocus(GetDlgItem(g_hwnd,IDC_NAV+g_cur_tab)); continue;
        }
        if (!IsDialogMessageW(g_hwnd,&m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    aurora_destroy();
    pw_close();
    OleUninitialize();
    return 0;
}
