/* Jade property sheets. Coordinates in logical pixels, based on the 4074 demonstration
   at 11:40, 15:40 and 19:10. Each sheet owns its draft until OK or Apply. */
#include <commdlg.h>
enum { PS_DISPLAY, PS_TASKBAR, PS_SYSTEM, PS_FOLDERS, PS_COUNT };
enum { P_OK=1, P_CANCEL, P_APPLY, P_BROWSE, P_POS, P_WALL, P_TAB=10, P_CHECK=20, P_GLASS=40, P_LINK=50 };
enum { O_SEARCH, O_DESKS, O_START, O_ALPHA, O_WIN, O_BAR, O_TOP, O_SECONDS, O_MONTH, O_GLASS, O_TREE, O_FILTER, O_FAV, O_PANES, O_MAX_GLASS, O_COUNT };
static const wchar_t *const prop_keys[] = {
    L"TaskbarSearch",L"TaskbarDesktops",L"StartSearch",L"AllProgramsList",L"WindowsKeyOpensLonghornStart",
    L"Sidebar",L"SidebarOnTop",L"ClockSeconds",L"CalendarMonthPictures",L"GlassBlur",
    L"ExplorerFolders",L"ExplorerFilterPane",L"ExplorerFavoritesOpen",L"GlassPanes",L"GlassMaximized"
};
static const struct { const wchar_t *title; int count; const wchar_t *tabs[7]; } prop_sheets[] = {
    { L"Display Properties",5,{L"Themes",L"Desktop",L"Screen Saver",L"Appearance",L"Settings"} },
    { L"Taskbar and Start Menu Properties",3,{L"Taskbar",L"Start Menu",L"Sidebar"} },
    { L"System Properties",7,{L"General",L"Computer Name",L"Hardware",L"Advanced",L"System Restore",L"Automatic Updates",L"Remote"} },
    { L"Folder Options",2,{L"General",L"View"} }
};
typedef struct {
    Frame f;
    Canvas cv;
    int kind, tab, hot, down, focus;
    BOOL keyboard;
    struct { RECT r; int id; const wchar_t *target; } buttons[32];
    int count;
    DWORD saved[O_COUNT], value[O_COUNT];
    wchar_t path[MAX_PATH], original[MAX_PATH];
    Img preview;
    ScrollBar scroll;
    DESKTOP_WALLPAPER_POSITION pos, original_pos;
    BOOL can_position;
} PropSheet;
static PropSheet psheets[PS_COUNT];
static void refresh_glass(void)
{
    DWORD mode = reg_dword(L"GlassBlur", 0);
    for (int i = 0; i < EXW_MAX; i++)
        if (g_exw[i]) {
            ex_refresh_glass(g_exw[i]);
            ex_invalidate(g_exw[i]);
        }
    if (g_about) {
        if (g_about_f.glass!=mode) frame_glass(&g_about_f,mode);
        SetWindowTextW(g_about,tr(L"About Longhorn Shell"));
        InvalidateRect(g_about,NULL,FALSE);
    }
    for (int i = 0; i < PS_COUNT; i++) {
        PropSheet *p = &psheets[i];
        if (!p->f.h) continue;
        SetWindowTextW(p->f.h,tr(prop_sheets[i].title));
        for (int k = 0; k < O_COUNT; ++k)
            if (p->value[k] == p->saved[k])
                p->value[k] = p->saved[k] = reg_dword(prop_keys[k], k != O_GLASS && k != O_FAV && k < O_PANES);
        InvalidateRect(p->f.h, NULL, FALSE);
        if (p->f.glass != mode) frame_glass(&p->f, mode);
    }
}

static Img prop_folder, prop_flag, prop_winflag, prop_logo, prop_pic, prop_search, prop_desk;
static const wchar_t *const positions[]={L"Center",L"Tile",L"Stretch",L"Fit",L"Fill",L"Span"};
static void prop_position_cb(int id,MenuItem *it)
{
    (void)it;
    PropSheet *p=&psheets[PS_DISPLAY];
    if(!p->f.h || id<1 || id>6) return;
    p->pos=id-1;
    InvalidateRect(p->f.h,NULL,FALSE);
}
static void prop_position_menu(PropSheet *p)
{
    static MenuDef *menu;
    menu_close_all();
    menu_free(menu);
    menu=menu_new(MK_STATIC,FALSE);
    if(!menu) return;
    for(int i=0;i<6;i++) menu_add(menu,tr(positions[i]),i+1,(int)p->pos==i?MI_CHECK:0);
    POINT pt={S(307),S(339)};
    ClientToScreen(p->f.h,&pt);
    menu_show(menu,pt.x,pt.y,FALSE,prop_position_cb,p->f.h);
}
static int prop_count(void)
{
    int n=0;
    for(int i=0;i<PS_COUNT;i++) if(psheets[i].f.h) n++;
    return n;
}
static BOOL prop_changed(PropSheet *p)
{
    return memcmp(p->value,p->saved,sizeof(p->value)) || _wcsicmp(p->path,p->original) || p->pos!=p->original_pos;
}

static IDesktopWallpaper *prop_desktop(void)
{
    static const GUID cls={0xc2cf3110,0x460e,0x4fc1,{0xb9,0xd0,0x8a,0x1c,0x0c,0x9c,0xc4,0xbd}};
    static const GUID iid={0xb92b56a9,0x8b55,0x4e14,{0x9a,0x89,0x01,0x99,0xbb,0xb6,0xf9,0x3b}};
    IDesktopWallpaper *desk=NULL;
    CoCreateInstance(&cls,NULL,CLSCTX_ALL,&iid,(void **)&desk);
    return desk;
}
static BOOL prop_apply(PropSheet *p)
{
    if(!prop_changed(p)) return TRUE;
    if(g_ex_shots) return FALSE;
    if(_wcsicmp(p->path,p->original) || p->pos!=p->original_pos) {
        IDesktopWallpaper *desk=prop_desktop();
        BOOL ok=TRUE;
        if(p->pos!=p->original_pos) {
            ok=desk && SUCCEEDED(IDesktopWallpaper_SetPosition(desk,p->pos));
            if(ok) p->original_pos=p->pos;
        }
        if(ok && _wcsicmp(p->path,p->original)) {
            ok=file_exists(p->path) && (desk ? SUCCEEDED(IDesktopWallpaper_SetWallpaper(desk,NULL,p->path)) :
                SystemParametersInfoW(SPI_SETDESKWALLPAPER,0,p->path,SPIF_UPDATEINIFILE|SPIF_SENDCHANGE));
            if(ok) {
                str_copy(p->original,p->path,MAX_PATH);
                reg_set_str(L"Wallpaper",p->path);
            }
        }
        if(desk) IDesktopWallpaper_Release(desk);
        if(!ok) {
            MessageBoxW(p->f.h,tr(L"Windows could not apply the background. Check the picture and its location."),tr(L"Display Properties"),MB_ICONWARNING);
            return FALSE;
        }
    }
    BOOL ok=TRUE;
    BOOL layout = p->kind == PS_FOLDERS && (p->value[O_TREE] != p->saved[O_TREE] ||
        p->value[O_FILTER] != p->saved[O_FILTER] || p->value[O_FAV] != p->saved[O_FAV]);
    for(int i=0;i<O_COUNT;i++) if(p->value[i]!=p->saved[i]) {
        set_store(prop_keys[i],p->value[i]);
        if(reg_dword(prop_keys[i],~p->value[i])==p->value[i]) p->saved[i]=p->value[i];
        else ok=FALSE;
    }
    set_broadcast();
    if (layout) for (int i=0; i<EXW_MAX; ++i) {
        ExWin *e = g_exw[i];
        if (!e) continue;
        e->show_tree = reg_dword(L"ExplorerFolders", 1) != 0;
        e->show_filter = reg_dword(L"ExplorerFilterPane", 1) != 0;
        e->fav_open = reg_dword(L"ExplorerFavoritesOpen", 0) != 0;
        ex_relayout(e);
        ex_invalidate(e);
    }
    if(!ok) MessageBoxW(p->f.h,tr(L"Some desktop settings could not be saved."),tr(prop_sheets[p->kind].title),MB_ICONWARNING);
    return ok;
}
static void prop_select_wall(PropSheet *p,const wchar_t *path)
{
    Img next={0};
    if(!wic_load_cover(path,S(156),S(114),&next)) {
        if(!g_ex_shots) MessageBoxW(p->f.h,tr(L"Cannot preview this picture. Choose another file."),tr(L"Display Properties"),MB_ICONWARNING);
        return;
    }
    img_free(&p->preview);
    p->preview=next;
    str_copy(p->path,path,MAX_PATH);
}
static void prop_browse(PropSheet *p)
{
    wchar_t file[MAX_PATH]=L"";
    OPENFILENAMEW of={0};
    of.lStructSize=sizeof(of);
    of.hwndOwner=p->f.h;
    of.lpstrFilter=ui_zh?L"桌面图片\0*.jpg;*.jpeg;*.bmp;*.png\0\0":L"Desktop pictures\0*.jpg;*.jpeg;*.bmp;*.png\0\0";
    of.lpstrFile=file;
    of.nMaxFile=MAX_PATH;
    of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(GetOpenFileNameW(&of)) prop_select_wall(p,file);
}

/* A control is registered once, where it is painted. Hit testing and tab order use the same geometry. */
static RECT prop_rect(int x,int y,int w,int h)
{
    return (RECT){S(x),S(y),S(x+w),S(y+h)};
}
static void prop_control(PropSheet *p,int id,RECT r,const wchar_t *target)
{
    if(p->count>=32) return;
    int i=p->count++;
    p->buttons[i].r=r;
    p->buttons[i].target=target;
    p->buttons[i].id=id;
}
static void prop_label(PropSheet *p,int x,int y,int w,const wchar_t *s)
{
    text_at(&p->cv,font(12,FW_NORMAL),s,S(x),S(y),S(w),S(18),DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,0xFF101124);
}
static void prop_note(PropSheet *p,int x,int y,int w,int h,const wchar_t *s)
{
    text_at(&p->cv,font(12,FW_NORMAL),s,S(x),S(y),S(w),S(h),DT_WORDBREAK,0xFF111427);
}
static void prop_button(PropSheet *p,int id,int x,int y,int w,const wchar_t *s,const wchar_t *target)
{
    RECT r=prop_rect(x,y,w,23);
    BOOL enabled=(id!=P_APPLY || prop_changed(p)) && (id!=P_POS || p->can_position);
    BOOL hot=p->hot==id && enabled,down=hot && p->down==id;
    static const Stop face[]={{0,0xFFFFFFFF},{460,0xFFF5F5F5},{530,0xFFE3E3E4},{1000,0xFFC8C9CB}};
    static const Stop hi[]={{0,0xFFFFFFFF},{480,0xFFE6F9FF},{550,0xFFB5E6F7},{1000,0xFFF1FBFF}};
    Canvas *c=&p->cv;
    if(enabled) {
        fill_vgrad(c,r.left,r.top,r.right-r.left,r.bottom-r.top,hot?hi:face,4);
        frame_rect(c,r.left+1,r.top+1,r.right-r.left-2,r.bottom-r.top-2,down?0xFF737789:0xFFFCFCFC);
        prop_control(p,id,r,target);
    }
    frame_rect(c,r.left,r.top,r.right-r.left,r.bottom-r.top,!enabled?0xFFBABABA:hot?0xFF2A7B9F:id==P_OK?0xFF10104C:0xFF71737B);
    if(id==P_OK) frame_rect(c,r.left+1,r.top+1,r.right-r.left-2,r.bottom-r.top-2,0xFF8A8BB2);
    if(id==P_POS) {
        double a=r.right-S(10),b=r.top+S(10);
        fill_tri(c,a-S(4),b,a+S(4),b,a,b+S(4),0xFF242D4C);
        r.right-=S(14);
    }
    if(down) OffsetRect(&r,1,1);
    text_fx(c,font(12,FW_NORMAL),s,r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_END_ELLIPSIS,enabled?0xFF0E1043:0xFF999999,NULL);
}
static void prop_link(PropSheet *p,int x,int y,int w,const wchar_t *s,const wchar_t *target)
{
    prop_button(p,P_LINK+p->count,x,y,w,s,target);
}
static void prop_group(PropSheet *p,int y,int h,const wchar_t *s)
{
    stroke_rrect(&p->cv,S(32),S(y),S(352),S(h),SF(4),0xFFC9D3DF);
    HFONT f=font(12,FW_NORMAL);
    int w=text_width(f,s,(int)wcslen(s))+S(8);
    fill_rect(&p->cv,S(39),S(y-9),w,S(18),0xFFFCFCFC);
    text_at(&p->cv,f,s,S(43),S(y-9),w,S(18),DT_SINGLELINE|DT_VCENTER,0xFF10235C);
}
static void prop_option(PropSheet *p,int key,int y,const wchar_t *s)
{
    int id=P_CHECK+key;
    prop_control(p,id,prop_rect(43,y,328,22),NULL);
    set_check_box(&p->cv,S(46),S(y+5),p->value[key]!=0,p->hot==id);
    prop_label(p,65,y+2,303,s);
}

/* Silver CRT, with a recessed screen, metal foot and power lamp. */
static void prop_monitor(PropSheet *p,int x,int y,int w,BOOL logo)
{
    Canvas *c=&p->cv;
    static const Stop metal[]={{0,0xFFDDDEDB},{50,0xFFFEFEFB},{420,0xFFF5F5F0},{750,0xFFE1E1E0},{970,0xFFC3C7CD},{1000,0xFF898E98}};
    static const Stop foot[]={{0,0xFF64676D},{240,0xFFB7B7B4},{510,0xFFF9F9F8},{820,0xFF93959A},{1000,0xFF434756}};
    int h=w*82/100;
    fill_rrect(c,S(x+w/5),S(y+h-7),S(w*3/5),S(w/9),SF(5),0xFF727377);
    fill_hgrad(c,S(x+w/5)+1,S(y+h),S(w*3/5)-2,S(w/9-8),foot,5);
    fill_rrect(c,S(x),S(y),S(w),S(h),SF(5),0xFF8B8D90);
    fill_hgrad(c,S(x)+1,S(y)+1,S(w)-2,S(h)-2,metal,6);
    fill_rect(c,S(x+3),S(y+1),S(w-8),S(1),0xEEFFFFFF);
    int sx=S(x+w/16),sy=S(y+w/13),sw=S(w*87/100),sh=S(w*64/100);
    fill_rect(c,sx-1,sy-1,sw+3,sh+3,0xFFFFFFFF);
    fill_rect(c,sx-1,sy-1,sw+1,sh+1,0xFF777A80);
    fill_rect(c,sx,sy,sw,sh,logo?0xFFF8F8F5:0xFF345375);
    if(logo) {
        int pad=sh/8,fs=sh-pad*2;
        draw_img_at(c,prop_winflag.px?&prop_winflag:&prop_flag,sx+(sw-fs)/2,sy+pad,fs,fs,255);
    }
    else if(p->preview.px && p->tab!=2) {
        Img *im=&p->preview;
        int iw=im->w,ih=im->h;
        if(p->pos==DWPOS_FIT || p->pos==DWPOS_CENTER) {
            double k=fmin((double)sw/iw,(double)sh/ih);
            int a=(int)(iw*k),b=(int)(ih*k);
            draw_img_at(c,im,sx+(sw-a)/2,sy+(sh-b)/2,a,b,255);
        } else if(p->pos==DWPOS_TILE) {
            for(int j=0;j<2;j++) for(int i=0;i<2;i++)
                draw_img_at(c,im,sx+i*(sw/2),sy+j*(sh/2),sw/2+i*(sw%2),sh/2+j*(sh%2),255);
        } else {
            if(p->pos!=DWPOS_STRETCH) {
                iw=min(im->w,im->h*sw/sh);
                ih=min(im->h,im->w*sh/sw);
            }
            draw_img(c,im,sx,sy,sw,sh,(im->w-iw)/2,(im->h-ih)/2,iw,ih,255);
        }
    }
    if(!logo && p->tab==2) {
        fill_rect(c,sx,sy,sw,sh,0xFF000000);
        draw_img_at(c,&prop_flag,sx+sw/2-S(12),sy+sh/2-S(24),S(24),S(24),255);
        text_at(c,font(12,FW_NORMAL),L"Longhorn",sx,sy+sh/2+S(2),sw,S(18),DT_CENTER|DT_SINGLELINE,0xFFFFFFFF);
    }
    fill_disc(c,S(x+w*.85),S(y+h-w*.05),SF(w*.022),0xFF757B83);
    fill_disc(c,S(x+w*.85),S(y+h-w*.05),SF(w*.015),0xFFE8E8E8);
    fill_disc(c,S(x+w*.79),S(y+h-w*.05),SF(1.3),0xFF56CA75);
}

static int prop_wall_index(PropSheet *p)
{
    for(int i=0;i<g_nwalls;i++) if(!_wcsicmp(p->path,g_walls[i].path)) return i;
    return -1;
}
static void prop_desktop_page(PropSheet *p)
{
    Canvas *c=&p->cv;
    int sel=prop_wall_index(p);
    prop_label(p,31,239,120,tr(L"Background:"));
    if(sel<0 && p->path[0]) prop_label(p,110,239,275,PathFindFileNameW(p->path));
    RECT list=prop_rect(31,260,266,110);
    fill_rect(c,list.left,list.top,list.right-list.left,list.bottom-list.top,0xFFFFFFFF);
    frame_rect(c,list.left,list.top,list.right-list.left,list.bottom-list.top,0xFFA1A1A1);
    ScrollBar *b=&p->scroll;
    b->r=prop_rect(279,261,17,108);
    b->page=6*S(18);
    b->total=g_nwalls*S(18);
    sb_clamp(b);
    sb_paint(b,c);
    list.right=b->r.left;
    if(g_nwalls) prop_control(p,P_WALL,list,NULL);
    for(int i=0;i<6;i++) {
        int k=b->pos/S(18)+i;
        if(k>=g_nwalls) break;
        int y=S(261+18*i);
        if(k==sel) fill_rect(c,S(33),y,S(245),S(18),0xFFC2EAF6);
        draw_img_at(c,&prop_pic,S(36),y+1,S(16),S(16),255);
        wchar_t s[MAX_PATH];
        str_copy(s,PathFindFileNameW(g_walls[k].path),MAX_PATH);
        PathRemoveExtensionW(s);
        wchar_t *name=!_wcsnicmp(s,L"lh-",3)?s+3:s;
        for(int j=0;name[j];j++) {
            if(name[j]=='-') name[j]=' ';
            else if(!j || name[j-1]==' ') name[j]=towupper(name[j]);
        }
        prop_label(p,56,261+18*i,220,k==0 && !wcscmp(name,L"4074")?tr(L"Longhorn 4074 (Leaves)"):name);
    }
    prop_button(p,P_BROWSE,307,260,78,tr(L"Browse..."),NULL);
    prop_label(p,307,296,80,tr(L"Position:"));
    prop_button(p,P_POS,307,316,78,tr(positions[p->pos]),NULL);
    prop_link(p,31,375,134,tr(L"Desktop Items..."),L"rundll32.exe shell32.dll,Control_RunDLL desk.cpl,,0");
    prop_link(p,307,375,78,tr(L"Colors..."),L"ms-settings:colors");
}
static void prop_display_page(PropSheet *p)
{
    prop_monitor(p,119,73,178,FALSE);
    switch(p->tab) {
    case 0:
        prop_group(p,254,95,tr(L"Theme"));
        prop_label(p,46,271,321,L"Windows Code Name \"Longhorn\" (Jade)");
        prop_label(p,46,293,320,tr(L"Desktop, window borders and taskbar"));
        prop_link(p,46,317,142,tr(L"Longhorn Settings..."),L"lh:settings:appearance");
        prop_link(p,220,317,148,tr(L"Windows Themes..."),L"ms-settings:themes");
        prop_note(p,34,364,346,40,tr(L"Choose the Desktop tab to change the background or Appearance to change the glass effect."));
        break;
    case 1: prop_desktop_page(p); break;
    case 2: {
        wchar_t path[MAX_PATH];
        set_reg_str(HKEY_CURRENT_USER,L"Control Panel\\Desktop",L"SCRNSAVE.EXE",path,MAX_PATH);
        prop_group(p,254,70,tr(L"Screen saver"));
        prop_label(p,46,278,180,path[0]?PathFindFileNameW(path):tr(L"(None)"));
        prop_link(p,227,276,142,tr(L"Screen Saver..."),L"control.exe desk.cpl,,@screensaver");
        prop_group(p,343,55,tr(L"Monitor power"));
        prop_link(p,46,362,142,tr(L"Power Options..."),L"control.exe powercfg.cpl");
        break;
    }
    case 3: {
        prop_group(p,251,106,tr(L"Windows and buttons"));
        static const wchar_t *const labels[]={L"Clear Jade glass (no blur)",L"Jade glass with blur",L"Frosted glass (acrylic)"};
        for(int i=0;i<3;i++) {
            prop_control(p,P_GLASS+i,prop_rect(44,267+i*26,324,22),NULL);
            set_radio(&p->cv,S(46),S(271+i*26),p->value[O_GLASS]==(DWORD)i,p->hot==P_GLASS+i);
            prop_label(p,65,269+i*26,270,tr(labels[i]));
        }
        prop_link(p,32,373,132,tr(L"Colors..."),L"ms-settings:colors");
        prop_link(p,254,373,130,tr(L"Effects..."),L"SystemPropertiesPerformance.exe");
        break;
    }
    case 4: {
        DEVMODEW mode={0};
        mode.dmSize=sizeof(mode);
        wchar_t line[140];
        str_copy(line,tr(L"Primary display"),140);
        if(EnumDisplaySettingsW(NULL,ENUM_CURRENT_SETTINGS,&mode))
            _snwprintf(line,140,tr(L"%lu by %lu pixels, %lu bit, %lu Hz"),mode.dmPelsWidth,mode.dmPelsHeight,mode.dmBitsPerPel,mode.dmDisplayFrequency);
        prop_group(p,251,97,tr(L"Display"));
        prop_label(p,46,267,324,line);
        DISPLAY_DEVICEW dev={0}; dev.cb=sizeof(dev);
        if(EnumDisplayDevicesW(NULL,0,&dev,0)) prop_label(p,46,290,320,dev.DeviceString);
        _snwprintf(line,140,tr(L"Scale: %.0f%%"),g_s*100);
        prop_label(p,46,313,310,line);
        prop_link(p,32,370,156,tr(L"Change resolution..."),L"ms-settings:display");
        prop_link(p,235,370,149,tr(L"Advanced..."),L"ms-settings:display-advanced");
        break;
    }
    }
}
static void prop_system_page(PropSheet *p)
{
    wchar_t s[256];
    if(!p->tab) {
        prop_monitor(p,52,132,111,TRUE);
        prop_label(p,195,92,180,tr(L"System:"));
        prop_label(p,204,111,182,L"Microsoft® Windows®");
        prop_label(p,204,130,182,L"Longhorn 4074 (Jade)");
        set_fact(L"os",s,256); prop_label(p,204,149,182,s);
        set_fact(L"build",s,256); prop_note(p,204,168,182,44,s);
        prop_label(p,195,214,175,tr(L"Registered to:"));
        set_reg_str(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"RegisteredOwner",s,256);
        if(!*s) set_fact(L"user",s,256);
        prop_label(p,204,234,182,s);
        prop_label(p,195,268,180,tr(L"Computer:"));
        set_fact(L"cpu",s,256); prop_note(p,204,290,180,50,s);
        set_fact(L"ram",s,256); wcscat(s,tr(L" of RAM")); prop_label(p,204,343,182,s);
        prop_link(p,44,370,123,tr(L"About Windows"),L"lh:about");
        return;
    }
    static const struct { const wchar_t *group,*description,*button,*target; } groups[][3]={
        {{0}},
        {{L"Computer name",NULL,L"Change...",L"ms-settings:about"},
         {L"Network identification",L"Manage the computer name and domain membership.",L"Properties...",L"control.exe sysdm.cpl"}},
        {{L"Device Manager",L"View installed hardware and driver information.",L"Device Manager",L"devmgmt.msc"},
         {L"Devices",L"Manage printers and connected hardware.",L"Devices...",L"ms-settings:bluetooth"},
         {L"System information",L"View hardware resources and components.",L"Information...",L"msinfo32.exe"}},
        {{L"Performance",L"Visual effects, processor scheduling and virtual memory.",L"Settings...",L"SystemPropertiesPerformance.exe"},
         {L"User Profiles",L"Desktop settings related to your sign-in.",L"Settings...",L"SystemPropertiesAdvanced.exe"},
         {L"Startup and Recovery",L"System startup, system failure and debugging information.",L"Settings...",L"SystemPropertiesAdvanced.exe"}},
        {{L"System Restore",L"Manage protection and restore points for your drives.",L"Protection...",L"SystemPropertiesProtection.exe"},
         {L"Recovery",L"Review recovery options in Windows.",L"Recovery...",L"ms-settings:recovery"}},
        {{L"Automatic Updates",L"Review available updates for this computer.",L"Windows Update",L"ms-settings:windowsupdate"},
         {L"Update history",L"Review installed updates.",L"View history...",L"ms-settings:windowsupdate-history"}},
        {{L"Remote Desktop",L"Manage remote connections to this computer.",L"Settings...",L"ms-settings:remotedesktop"},
         {L"Remote Assistance",L"Review remote assistance options.",L"Remote...",L"SystemPropertiesRemote.exe"}}
    };
    set_fact(L"name",s,256);
    for(int i=0;i<3 && groups[p->tab][i].group;i++) {
        int y=100+105*i;
        prop_group(p,y,87,tr(groups[p->tab][i].group));
        const wchar_t *str=groups[p->tab][i].description;
        prop_note(p,46,y+15,322,38,str?tr(str):s);
        prop_link(p,247,y+54,123,tr(groups[p->tab][i].button),groups[p->tab][i].target);
    }
}
static void prop_bar_page(PropSheet *p)
{
    Canvas *c=&p->cv;
    prop_group(p,86,102,tr(L"Preview"));
    Img *im=g_nwalls ? set_wall_thumb(0,S(322),S(180)) : NULL;
    if(im) {
        int sh=min(im->h,im->w*69/322);
        draw_img(c,im,S(47),S(102),S(322),S(69),0,(im->h-sh)/2,im->w,sh,255);
    }
    else fill_rect(c,S(47),S(102),S(322),S(69),0xFF497194);
    frame_rect(c,S(46),S(101),S(324),S(71),0xFF747980);
    int right=p->value[O_BAR]?336:369;
    if(p->value[O_BAR]) fill_rect(c,S(336),S(102),S(33),S(69),0xB3000000);
    static const Stop bar[]={{0,0xBBFFFFFF},{450,0x7767757A},{490,0xAD020509},{1000,0x99000000}};
    fill_vgrad(c,S(47),S(153),S(right-47),S(18),bar,4);
    fill_rrect(c,S(47),S(153),S(46),S(18),SF(8),0xDC07080A);
    draw_img_at(c,&prop_logo,S(62),S(154),S(16),S(16),255);
    int x=97;
    if(p->value[O_SEARCH]) { draw_img_at(c,&prop_search,S(x),S(155),S(14),S(14),255); x+=18; }
    if(p->value[O_DESKS]) draw_img_at(c,&prop_desk,S(x),S(155),S(14),S(14),255);
    if(p->tab==1) {
        fill_rect(c,S(47),S(106),S(76),S(47),0xEF030405);
        fill_rrect(c,S(86),S(108),S(35),S(42),SF(2),0xFFFFFFFF);
        for(int j=0;j<4;j++) fill_rect(c,S(52),S(112+8*j),S(27),S(2),0xFFBABDBE);
        if(p->value[O_START]) fill_rect(c,S(50),S(144),S(33),S(6),0xFFFFFFFF);
    }
    prop_group(p,215,130,tr(prop_sheets[PS_TASKBAR].tabs[p->tab]));
    switch(p->tab) {
    case 0:
        prop_option(p,O_SEARCH,233,tr(L"Show the Search button"));
        prop_option(p,O_DESKS,265,tr(L"Show the Desktops button"));
        prop_option(p,O_BAR,297,tr(L"Show the Sidebar"));
        break;
    case 1:
        prop_option(p,O_WIN,233,tr(L"Open the Longhorn Start menu with the Windows key"));
        prop_option(p,O_START,265,tr(L"Show the search box"));
        prop_option(p,O_ALPHA,297,tr(L"Show All Programs as an A to Z list"));
        break;
    case 2:
        prop_option(p,O_BAR,225,tr(L"Show the Sidebar"));
        prop_option(p,O_TOP,253,tr(L"Keep the Sidebar on top of other windows"));
        prop_option(p,O_SECONDS,281,tr(L"Show the second hand of the clock"));
        prop_option(p,O_MONTH,309,tr(L"Show a different calendar picture each month"));
        break;
    }
    prop_link(p,225,369,159,tr(L"Longhorn Control..."),L"lh:settings:longhorn");
}

/* The preview follows the pending pane layout without changing any open folder. */
static void prop_folder_page(PropSheet *p)
{
    Canvas *c = &p->cv;
    BOOL clear = !p->value[O_GLASS];
    uint32_t paper = clear && p->value[O_PANES] ? 0xCFFFFFFF : 0xFFFFFFFF;
    prop_group(p,80,140,tr(L"Preview"));
    int x=S(53), y=S(97), w=S(310), h=S(106);
    if (p->preview.px) draw_img_at(c,&p->preview,x,y,w,h,255);
    else {
        static const Stop desktop[]={{0,0xFF3B6E99},{600,0xFF69ACBC},{1000,0xFF81BD72}};
        fill_hgrad(c,x,y,w,h,desktop,3);
    }
    frame_rect(c,x,y,w,h,0xFF7D91A1);
    BOOL dark=p->tab==1;
    uint32_t glass = dark ? (clear && p->value[O_MAX_GLASS] ? 0xAC202224 : 0xFF3D3D3D) : 0xA6D1DEE3;
    x+=S(14); y+=S(8); w-=S(28); h-=S(16);
    fill_rect(c,x,y,w,S(24),glass);
    fill_rect(c,x,y+S(24),S(4),S(61),glass);
    fill_rect(c,x+w-S(4),y+S(24),S(4),S(61),glass);
    fill_rect(c,x,y+S(24)+S(61),w,h-S(24)-S(61),glass);
    frame_rect(c,x,y,w,h,0xCA283038);
    draw_img_at(c,&prop_folder,x+S(6),y+S(4),S(16),S(16),255);
    text_at(c,font(12,FW_NORMAL),tr(L"Documents"),x+S(27),y+S(3),S(180),S(18),
            DT_SINGLELINE|DT_VCENTER,dark?0xFFFFFFFF:0xFF0D1F43);
    int left=x+S(4),right=x+w-S(4);
    y+=S(24);
    fill_rect(c,left,y,right-left,S(61),paper);
    if (p->value[O_TREE]) {
        fill_rect(c,left,y,S(73),S(17),0xFF949DA7);
        text_at(c,font(11,FW_NORMAL),tr(L"Folders"),left+S(4),y,S(67),S(17),DT_SINGLELINE|DT_VCENTER,0xFFFFFFFF);
        for(int i=0;i<2;i++) draw_img_at(c,&prop_folder,left+S(5+i*11),y+S(20+i*18),S(15),S(15),255);
        left+=S(73); fill_rect(c,left,y,S(1),S(61),0xFF97A6B6);
    }
    fill_rect(c,left,y,right-left,S(17),0xFF305AA5);
    if(p->value[O_FILTER]) {
        prop_label(p,(int)(left/g_s)+5,149,64,tr(L"Filter by"));
        left+=S(68); fill_rect(c,left,y+S(17),S(1),S(44),0xFF97A6B6);
    }
    for(int i=0;i<3;i++) draw_img_at(c,&prop_folder,left+S(9+i*42),y+S(23),S(31),S(31),255);
    if(!p->tab) {
        prop_group(p,242,106,tr(L"Explorer panes"));
        prop_option(p,O_TREE,254,tr(L"Show the Folders tree"));
        prop_option(p,O_FILTER,282,tr(L"Show the Filter by pane"));
        prop_option(p,O_FAV,310,tr(L"Expand Storage Favorites in the filter pane"));
        prop_link(p,44,371,157,tr(L"Windows options..."),L"control.exe folders");
        prop_link(p,222,371,149,tr(L"Longhorn Control..."),L"lh:settings:longhorn");
    } else {
        prop_group(p,242,106,tr(L"Clear Jade glass"));
        prop_option(p,O_PANES,254,tr(L"Translucent file and navigation panes"));
        prop_option(p,O_MAX_GLASS,282,tr(L"Keep the maximized title bar translucent"));
        prop_label(p,46,313,320,clear?tr(L"Clear glass is active. Text and icons stay sharp."):tr(L"Select clear glass in Display Properties to use these."));
        prop_link(p,44,371,157,tr(L"Display Properties..."),L"lh:props:appearance");
        prop_link(p,222,371,149,tr(L"Windows options..."),L"control.exe folders");
    }
}

static void prop_paint(PropSheet *p)
{
    Frame *f=&p->f;
    Canvas *c=&p->cv;
    if(!canvas_make(c,f->w,f->hgt)) return;
    canvas_clear(c);
    frame_paint(f,c);
    frame_title(f,c,tr(prop_sheets[p->kind].title),&prop_flag);
    RECT cl=frame_client(f);
    fill_rect(c,cl.left,cl.top,cl.right-cl.left,cl.bottom-cl.top,0xFFF2F2F2);
    int rows=p->kind==PS_SYSTEM?2:1, top=56+18*(rows-1);
    fill_rect(c,S(16),S(top),S(384),S(415-top),0xFFFCFCFC);
    frame_rect(c,S(16),S(top),S(384),S(415-top),0xFFA8A8A8);
    static const Stop tabs[]={{0,0xFFFFFFFF},{490,0xFFF4F4F4},{510,0xFFE6E6E6},{1000,0xFFC9C9CC}};
    static const Stop hi[]={{0,0xFFFFFFFF},{490,0xFFEAFBFF},{510,0xFFBAE4F2},{1000,0xFFF3FAFF}};
    p->count=0;
    for(int row=0;row<rows;row++) {
        int x=17,first=row*4,end=row?7:rows==2?4:prop_sheets[p->kind].count;
        int y=top-19-((rows==2 && row!=p->tab/4)?18:0);
        for(int i=first;i<end;i++) {
            int id=P_TAB+i;
            const wchar_t *s=tr(prop_sheets[p->kind].tabs[i]);
            static const int widths[]={82,119,88,93,134,151,97};
            int w=rows==2?widths[i]:16+(int)ceil(text_width(font(12,FW_NORMAL),s,(int)wcslen(s))/g_s);
            int sel=p->tab==i;
            RECT r=prop_rect(x,y-2*sel,w,20+2*sel);
            if(sel) fill_rect(c,r.left,r.top,r.right-r.left,r.bottom-r.top,0xFFFCFCFC);
            else fill_vgrad(c,r.left,r.top,r.right-r.left,r.bottom-r.top,p->hot==id?hi:tabs,4);
            frame_rect(c,r.left,r.top,r.right-r.left,r.bottom-r.top,p->hot==id?0xFF4782A2:0xFFA8A8A8);
            if(sel) fill_rect(c,r.left+1,r.bottom-1,r.right-r.left-2,1,0xFFFCFCFC);
            text_fx(c,font(12,FW_NORMAL),s,r,DT_CENTER|DT_SINGLELINE|DT_VCENTER,0xFF080927,NULL);
            prop_control(p,id,r,NULL);
            x+=w;
        }
    }
    if(p->kind==PS_DISPLAY) prop_display_page(p);
    else if(p->kind==PS_TASKBAR) prop_bar_page(p);
    else if(p->kind==PS_FOLDERS) prop_folder_page(p);
    else prop_system_page(p);
    prop_button(p,P_OK,165,423,75,tr(L"OK"),NULL);
    prop_button(p,P_CANCEL,245,423,75,tr(L"Cancel"),NULL);
    prop_button(p,P_APPLY,325,423,75,tr(L"Apply"),NULL);
    if(p->keyboard) for(int i=0;i<p->count;i++) if(p->buttons[i].id==p->focus) {
        RECT r=p->buttons[i].r;
        frame_rect(c,r.left+2,r.top+2,r.right-r.left-4,r.bottom-r.top-4,0xFF548AA7);
    }
}
static int prop_hit(PropSheet *p,int x,int y)
{
    for(int i=0;i<p->count;i++) if(pt_in(&p->buttons[i].r,x,y)) return p->buttons[i].id;
    return 0;
}
static void prop_tab(PropSheet *p,int tab)
{
    int n=prop_sheets[p->kind].count;
    p->tab=(tab+n)%n;
    p->focus=P_TAB+p->tab;
    p->hot=p->down=0;
    p->scroll.hot=p->scroll.down=0;
    InvalidateRect(p->f.h,NULL,FALSE);
}
static void prop_move_wall(PropSheet *p,int k)
{
    if(k<0 || k>=g_nwalls) return;
    prop_select_wall(p,g_walls[k].path);
    int first=p->scroll.pos/S(18);
    if(k<first) p->scroll.pos=k*S(18);
    if(k>=first+6) p->scroll.pos=(k-5)*S(18);
    InvalidateRect(p->f.h,NULL,FALSE);
}
static void prop_action(PropSheet *p,int id,int y)
{
    HWND h=p->f.h;
    if(!id) return;
    p->focus=id;
    if(id==P_CANCEL || (id==P_OK && prop_apply(p))) { DestroyWindow(h); return; }
    if(id==P_APPLY) { if(prop_apply(p)) p->focus=P_OK; }
    else if(id==P_BROWSE) prop_browse(p);
    else if(id==P_POS && p->can_position) prop_position_menu(p);
    else if(id==P_WALL && y>=S(261) && y<S(369)) prop_move_wall(p,p->scroll.pos/S(18)+(int)((y-S(261))/g_s/18));
    else if(id>=P_TAB && id<P_CHECK) prop_tab(p,id-P_TAB);
    else if(id>=P_CHECK && id<P_CHECK+O_COUNT) p->value[id-P_CHECK]^=1;
    else if(id>=P_GLASS && id<P_GLASS+3) p->value[O_GLASS]=id-P_GLASS;
    else if(id>=P_LINK) for(int i=0;i<p->count;i++) if(p->buttons[i].id==id) { cp_run(p->buttons[i].target); break; }
    InvalidateRect(h,NULL,FALSE);
}
static LRESULT CALLBACK prop_proc(HWND h,UINT m,WPARAM wp,LPARAM lp)
{
    PropSheet *p=(PropSheet *)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(m==WM_NCCREATE) {
        p=(PropSheet *)((CREATESTRUCTW *)lp)->lpCreateParams;
        p->f.h=h;
        SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)p);
    }
    if(!p) return DefWindowProcW(h,m,wp,lp);
    Frame *f=&p->f;
    int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    BOOL list=p->kind==PS_DISPLAY && p->tab==1;
    switch(m) {
    case WM_NCPAINT: return 0;
    case WM_NCCALCSIZE: return frame_nccalcsize(h,wp,lp);
    case WM_NCHITTEST: {
        POINT pt={x,y}; ScreenToClient(h,&pt);
        return frame_hit(f,pt.x,pt.y,FALSE);
    }
    case WM_NCACTIVATE:
        f->active=wp!=0; InvalidateRect(h,NULL,FALSE);
        return DefWindowProcW(h,m,wp,-1);
    case WM_NCRBUTTONUP:
        if(wp==HTCAPTION) { frame_sysmenu(h,x,y); return 0; }
        break;
    case WM_SIZE: frame_resized(f); InvalidateRect(h,NULL,FALSE); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(h,&ps);
        prop_paint(p);
        frame_present(f,dc,&p->cv);
        EndPaint(h,&ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEWHEEL:
        if(list) {
            p->scroll.pos-=GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA*3*S(18);
            sb_clamp(&p->scroll); InvalidateRect(h,NULL,FALSE);
        }
        return 0;
    case WM_MOUSELEAVE:
        frame_mouse(f,m,0,0);
        p->hot=p->scroll.hot=0; InvalidateRect(h,NULL,FALSE); return 0;
    case WM_CAPTURECHANGED:
        p->down=f->cap_down=p->scroll.down=0;
        InvalidateRect(h,NULL,FALSE); return 0;
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: {
        if(m==WM_MOUSEMOVE) { TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0}; TrackMouseEvent(&t); }
        if(frame_mouse(f,m,x,y)) return 0;
        if(list && !p->down) {
            BOOL changed;
            BOOL taken=sb_mouse(&p->scroll,m,x,y,&changed);
            if(changed) InvalidateRect(h,NULL,FALSE);
            if(taken) {
                if(m==WM_LBUTTONDOWN) SetCapture(h);
                if(m==WM_LBUTTONUP) ReleaseCapture();
                return 0;
            }
        }
        int id=prop_hit(p,x,y);
        if(m==WM_MOUSEMOVE && p->hot==id) return 0;
        p->hot=id;
        if(m==WM_LBUTTONDOWN) { p->keyboard=FALSE; p->down=id; if(id) SetCapture(h); }
        if(m==WM_LBUTTONUP && p->down) {
            int was=p->down; p->down=0; ReleaseCapture();
            if(was==id) { prop_action(p,id,y); return 0; }
        }
        InvalidateRect(h,NULL,FALSE); return 0;
    }
    case WM_KEYDOWN: {
        if(menus_open() && menu_key(wp)) return 0;
        p->keyboard=TRUE;
        BOOL tab=p->focus>=P_TAB && p->focus<P_CHECK;
        int dir=GetKeyState(VK_SHIFT)<0?-1:1;
        if(wp==VK_ESCAPE) { DestroyWindow(h); return 0; }
        if(wp==VK_TAB && GetKeyState(VK_CONTROL)<0) prop_tab(p,p->tab+dir);
        else if(wp==VK_TAB && p->count) {
            int i=0;
            while(i<p->count && p->buttons[i].id!=p->focus) i++;
            p->focus=p->buttons[(i+dir+p->count)%p->count].id;
        } else if(tab && (wp==VK_LEFT || wp==VK_RIGHT)) prop_tab(p,p->tab+(wp==VK_LEFT?-1:1));
        else if(p->focus==P_WALL && (wp==VK_UP || wp==VK_DOWN || wp==VK_HOME || wp==VK_END))
            prop_move_wall(p,wp==VK_HOME?0:wp==VK_END?g_nwalls-1:prop_wall_index(p)+(wp==VK_UP?-1:1));
        else if(wp==VK_RETURN || wp==VK_SPACE) {
            prop_action(p,wp==VK_RETURN && (tab || p->focus==P_WALL)?P_OK:p->focus,-1);
            return 0;
        }
        InvalidateRect(h,NULL,FALSE); return 0;
    }
    case WM_DESTROY:
        if(g_menu_owner==h) menu_close_all();
        canvas_free(&p->cv);
        img_free(&p->preview);
        f->h=NULL;
        PostMessageW(g_exhost,WM_APP+51,0,0);
        return 0;
    }
    return DefWindowProcW(h,m,wp,lp);
}
static void prop_open(const wchar_t *key)
{
    int kind=PS_DISPLAY,tab=0;
    if(!key) key=L"";
    if (!g_ex_shots && !reg_dword(L"LonghornProperties",1)) {
        if (!_wcsicmp(key,L"system")) launch(L"sysdm.cpl",NULL);
        else if (!_wcsicmp(key,L"folders")) launch(L"control.exe",L"folders");
        else if (!_wcsicmp(key,L"saver")) launch(L"control.exe",L"desk.cpl,,@screensaver");
        else if (!_wcsicmp(key,L"resolution")) launch(L"ms-settings:display",NULL);
        else if (!_wcsicmp(key,L"start")) launch(L"ms-settings:personalization-start",NULL);
        else if (!_wcsicmp(key,L"taskbar") || !_wcsicmp(key,L"sidebar")) launch(L"ms-settings:taskbar",NULL);
        else launch(L"ms-settings:personalization",NULL);
        return;
    }
    if(!_wcsicmp(key,L"system")) kind=PS_SYSTEM;
    else if(!_wcsicmp(key,L"folders")) kind=PS_FOLDERS;
    else if(!_wcsicmp(key,L"taskbar") || !_wcsicmp(key,L"start") || !_wcsicmp(key,L"sidebar")) {
        kind=PS_TASKBAR;
        tab=!_wcsicmp(key,L"start")?1:!_wcsicmp(key,L"sidebar")?2:0;
    } else if(!_wcsicmp(key,L"desktop")) tab=1;
    else if(!_wcsicmp(key,L"saver")) tab=2;
    else if(!_wcsicmp(key,L"appearance")) tab=3;
    else if(!_wcsicmp(key,L"resolution")) tab=4;
    PropSheet *p=&psheets[kind];
    if(p->f.h) {
        prop_tab(p,tab); ShowWindow(p->f.h,SW_RESTORE); SetForegroundWindow(p->f.h); return;
    }
    static BOOL registered;
    if(!registered) {
        WNDCLASSW wc={0};
        wc.lpfnWndProc=prop_proc; wc.hInstance=g_inst;
        wc.hCursor=LoadCursorW(NULL,(LPCWSTR)IDC_ARROW);
        wc.hIcon=LoadIconW(g_inst,MAKEINTRESOURCEW(1));
        wc.lpszClassName=L"LonghornProperties";
        if(!RegisterClassW(&wc)) return;
        img_load(L"lhflag",&prop_flag);
        img_load(L"startflag",&prop_winflag);
        img_load(L"sm-explorer",&prop_folder);
        img_load(L"set-longhorn@2x",&prop_logo);
        img_load(L"t-search",&prop_search);
        img_load(L"t-showdesk",&prop_desk);
        img_load(L"t-photos",&prop_pic);
        registered=TRUE;
    }
    memset(p,0,sizeof(*p));
    p->kind=kind; p->tab=tab; p->focus=P_TAB+tab;
    for(int i=0;i<O_COUNT;i++) p->saved[i]=p->value[i]=reg_dword(prop_keys[i],i==O_GLASS || i==O_FAV || i>=O_PANES ? 0 : 1);
    if(kind==PS_DISPLAY || kind==PS_TASKBAR) set_walls_load();
    if(kind==PS_FOLDERS) {
        set_wall_now();
        if(g_wall_now[0]) wic_load_cover(g_wall_now,S(310),S(106),&p->preview);
    }
    if(kind==PS_DISPLAY) {
        set_wall_now();
        str_copy(p->path,g_wall_now,MAX_PATH);
        IDesktopWallpaper *d=prop_desktop();
        p->pos=DWPOS_FILL;
        if(d) {
            p->can_position=SUCCEEDED(IDesktopWallpaper_GetPosition(d,&p->pos));
            IDesktopWallpaper_Release(d);
        }
        if(g_ex_shots && g_nwalls) str_copy(p->path,g_walls[0].path,MAX_PATH);
        str_copy(p->original,p->path,MAX_PATH);
        p->original_pos=p->pos;
        if(p->path[0]) wic_load_cover(p->path,S(156),S(114),&p->preview);
        if(prop_wall_index(p)>5) p->scroll.pos=(prop_wall_index(p)-5)*S(18);
    }

    p->f.top=26; p->f.dialog=TRUE; p->f.no_max=TRUE;
    RECT area={0,0,g_scr_w,g_scr_h};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    int w=S(416),ht=S(464);
    HWND h=CreateWindowExW(WS_EX_APPWINDOW,L"LonghornProperties",tr(prop_sheets[kind].title),
        JADE_DIALOG_STYLE|WS_MINIMIZEBOX,
        area.left+(area.right-area.left-w)/2,area.top+max(0,(area.bottom-area.top-ht)/3),w,ht,NULL,NULL,g_inst,p);
    if(!h) { p->f.h=NULL; img_free(&p->preview); return; }
    frame_attach(&p->f); frame_resized(&p->f);
    frame_show(h,SW_SHOW); SetForegroundWindow(h);
}
static void prop_shots(const wchar_t *dir)
{
    const wchar_t *keys[]={L"desktop",L"start",L"system",L"folders"};
    for(int i=0;i<PS_COUNT;i++) {
        prop_open(keys[i]);
        PropSheet *p=&psheets[i];
        if(!p->f.h) continue;
        for(int j=0;j<prop_sheets[i].count;j++) {
            prop_tab(p,j);
            p->f.active=TRUE;
            prop_paint(p);
            wchar_t path[MAX_PATH];
            _snwprintf(path,MAX_PATH,L"%s\\prop-%d-%d.bmp",dir,i,j);
            save_canvas_bmp(&p->cv,path);
        }
        DestroyWindow(p->f.h);
    }
}
