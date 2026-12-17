/* Keep paths separate from display names: an imported ZIP is extracted into
   a unique directory, while a linked directory stays under user control. */
typedef struct { wchar_t path[MAX_PATH],label[MAX_PATH]; } ThemeEntry;
static ThemeEntry themes[64];
static int original_slot=-1;
static void theme_key(int i,wchar_t *key) { swprintf(key,40,L"ThemePath%d",i); }
static void theme_load(void)
{
    original_slot=(int)reg_dword(L"OriginalSlot",0)-1;
    if (original_slot<0 || original_slot>=64) original_slot=-1;
    for (int i=0;i<64;i++) {
        wchar_t key[40]; theme_key(i,key);
        reg_str(key,themes[i].path,MAX_PATH,L"");
        wcscat(key,L"Label");
        reg_str(key,themes[i].label,MAX_PATH,L"");
    }
}
static void theme_save(int i)
{
    wchar_t key[40]; theme_key(i,key);
    reg_set_str(key,themes[i].path);
    wcscat(key,L"Label");
    reg_set_str(key,themes[i].label);
    reg_set_dword(L"OriginalSlot",original_slot+1);
}
static void remember_theme(const wchar_t *source)
{
    if (pack.jade || !*pack.root) return;
    int slot=-1;
    for (int i=0;i<64;i++) {
        if (!_wcsicmp(themes[i].path,pack.root)) { slot=i; break; }
        if (slot<0 && !*themes[i].path) slot=i;
    }
    if (slot<0) return;
    ThemeEntry *t=themes+slot;
    wcscpy(t->path,pack.root);
    if (using_original) { original_slot=slot; wcscpy(t->label,L"Longhorn 4074"); }
    else {
        if (original_slot==slot) original_slot=-1;
        if (source || !*t->label) str_copy(t->label,PathFindFileNameW(source?source:pack.root),MAX_PATH);
    }
    theme_save(slot);
}
static void theme_list(void)
{
    HWND box=GetDlgItem(g_hwnd,944);
    if (!box) return;
    SendMessageW(box,CB_RESETCONTENT,0,0);
    int selected=0;
    for (int i=0;i<64;i++) if (*themes[i].path) {
        wchar_t text[300];
        swprintf(text,300,L"%02d   %ls",i+1,themes[i].label);
        int row=(int)SendMessageW(box,CB_ADDSTRING,0,(LPARAM)text);
        SendMessageW(box,CB_SETITEMDATA,row,i);
        if (!_wcsicmp(themes[i].path,pack.root)) selected=row;
    }
    SendMessageW(box,CB_SETCURSEL,selected,0);
}
static int theme_selected(void)
{
    HWND box=GetDlgItem(g_hwnd,944);
    int row=(int)SendMessageW(box,CB_GETCURSEL,0,0);
    return row<0?-1:(int)SendMessageW(box,CB_GETITEMDATA,row,0);
}
static BOOL has_local_original(void)
{
    wchar_t path[MAX_PATH];
    return (original_slot>=0 && pack_local(themes[original_slot].path)) ||
        (theme_cache(path,&original_download) && pack_file(path,ORIGINAL_BYTES));
}
