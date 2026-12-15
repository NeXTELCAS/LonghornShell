/* ZIP import. Only materialize known media in a new private directory.
   No archive-supplied name becomes part of a filesystem path. */
#pragma once
extern int jade_decode(const BYTE *,size_t,BYTE *,size_t,unsigned,DWORD);
extern void jade_hash(const BYTE *,size_t,BYTE *);
#define PACK_LIMIT (128u*1024*1024)
static unsigned z16(const BYTE *p) { return p[0] | ((unsigned)p[1]<<8); }
static unsigned z32(const BYTE *p) { return z16(p) | (z16(p+2)<<16); }
static const wchar_t *const pack_dirs[]={L"wallpapers",L"sidebar",L"icons",L"sounds",L"calendar",L"cursors"};

typedef struct {
    wchar_t root[MAX_PATH], files[160][MAX_PATH];
    int n;
} PackStage;

static void stage_drop(PackStage *tmp)
{
    if (!tmp->root[0]) return;
    while (tmp->n) DeleteFileW(tmp->files[--tmp->n]);
    for (int i=0;i<(int)ARRAYSIZE(pack_dirs);i++) {
        wchar_t d[MAX_PATH];
        if (PathCombineW(d,tmp->root,pack_dirs[i])) RemoveDirectoryW(d);
    }
    RemoveDirectoryW(tmp->root);
    tmp->root[0]=0;
}

static BOOL app_dir(const wchar_t *sub,wchar_t *dir)
{
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,0,dir)) || wcslen(dir)>MAX_PATH-115) return FALSE;
    if (!PathAppendW(dir,L"LonghornShell")) return FALSE;
    CreateDirectoryW(dir,NULL);
    if (!pack_local(dir) || !PathAppendW(dir,sub)) return FALSE;
    CreateDirectoryW(dir,NULL);
    return pack_local(dir);
}

static BOOL pack_base(wchar_t *dir) { return app_dir(L"Themes",dir); }

static BOOL write_new(const wchar_t *path,const BYTE *data,DWORD size)
{
    HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return FALSE;
    DWORD n=0;
    BOOL ok=WriteFile(file,data,size,&n,NULL) && n==size;
    CloseHandle(file);
    if (!ok) DeleteFileW(path);
    return ok;
}

static void install_license(void)
{
    wchar_t path[MAX_PATH];
    HRSRC r=FindResourceW(NULL,MAKEINTRESOURCEW(703),RT_RCDATA);
    if (!r || !app_dir(L"License",path) || !PathAppendW(path,L"Apache-2.0.md")) return;
    const BYTE *data=LockResource(LoadResource(NULL,r));
    if (data) write_new(path,data,SizeofResource(NULL,r));
}

static BOOL stage_new(PackStage *tmp)
{
    wchar_t dir[MAX_PATH],suffix[48],path[MAX_PATH];
    GUID id;
    if (!pack_base(dir) || FAILED(CoCreateGuid(&id)) || !StringFromGUID2(&id,suffix,48) ||
        !PathAppendW(dir,suffix) || !CreateDirectoryW(dir,NULL)) return FALSE;
    wcscpy(tmp->root,dir);
    for (int i=0;i<(int)ARRAYSIZE(pack_dirs);i++)
        if (!PathCombineW(path,dir,pack_dirs[i]) || !CreateDirectoryW(path,NULL)) return FALSE;
    return TRUE;
}

static int zip_media(wchar_t *name,int *count,wchar_t *dest)
{
    wchar_t *parent=wcsrchr(name,L'/'),*leaf=parent?parent+1:name;
    if (!*leaf) return -1;
    int kind=0;
    if (parent) {
        *parent=0;
        wchar_t *dir=wcsrchr(name,L'/');
        dir=dir?dir+1:name;
        for (kind=0;kind<(int)ARRAYSIZE(pack_dirs);kind++) if (!_wcsicmp(dir,pack_dirs[kind])) break;
        if (kind==(int)ARRAYSIZE(pack_dirs)) return -1;
    }
    const wchar_t *ext=PathFindExtensionW(leaf);
    if (kind<2) {
        if (count[kind]>=(kind?20:40)) return -1;
        const wchar_t *suffix=!_wcsicmp(ext,L".png")?L"png":
            (!_wcsicmp(ext,L".jpg") || !_wcsicmp(ext,L".jpeg"))?L"jpg":NULL;
        if (!suffix) return -1;
        const wchar_t *tag=L"";
        if (kind==0) {
            if (StrStrIW(leaf,L"aurora-4074") || StrStrIW(leaf,L"aurora-lht")) tag=L"-aurora-lht";
            else if (StrStrIW(leaf,L"aurora") || StrStrIW(leaf,L"logon")) tag=L"-aurora";
            else if (StrStrIW(leaf,L"4074")) tag=L"-4074";
        }
        _snwprintf(dest,64,L"%03d%s.%s",++count[kind],tag,suffix);
        return kind;
    }
    if (kind==4) {
        const wchar_t *suffix=!_wcsicmp(ext,L".png")?L"png":
            (!_wcsicmp(ext,L".jpg") || !_wcsicmp(ext,L".jpeg"))?L"jpg":NULL;
        if (!suffix) return -1;
        int m=0;
        for (const wchar_t *q=leaf; *q; ++q) {
            if (*q>=L'0' && *q<=L'9') { m=_wtoi(q); break; }
        }
        if (m>=1 && m<=12) {
            _snwprintf(dest,64,L"month-%02d.%s",m,suffix);
            return kind;
        }
        if (count[2]>=12) return -1;
        _snwprintf(dest,64,L"month-%02d.%s",++count[2],suffix);
        return kind;
    }
    if (kind==2 && (_wcsicmp(ext,L".png")==0 || !_wcsicmp(ext,L".ico"))) {
        for (size_t i=0;i<ARRAYSIZE(pack_icon);i++) {
            _snwprintf(dest,64,L"%s.%s",pack_icon[i].file,!_wcsicmp(ext,L".png")?L"png":L"ico");
            if (!_wcsicmp(dest,leaf)) return kind;
        }
    } else if (kind==3) {
        for (size_t i=0;i<ARRAYSIZE(pack_sound);i++) {
            _snwprintf(dest,64,L"%s.wav",pack_sound[i]);
            if (!_wcsicmp(dest,leaf)) return kind;
        }
    } else if (kind==5) {
        for (size_t i=0;i<ARRAYSIZE(pack_cursor);i++) {
            if (!_wcsicmp(pack_cursor[i].file,leaf)) {
                wcsncpy(dest,pack_cursor[i].file,63); dest[63]=0;
                return kind;
            }
        }
    }
    return -1;
}

static BOOL stage_unpack(PackStage *tmp,const BYTE *data,size_t len)
{
    if (len<22 || len>PACK_LIMIT) return FALSE;
    size_t end=len-22;
    while (z32(data+end)!=0x06054b50 || end+22+z16(data+end+20)!=len) {
        if (!end || len-end>65557) return FALSE;
        end--;
    }
    const BYTE *e=data+end;
    unsigned num=z16(e+10);
    size_t cd=z32(e+16),pos=cd,total=0;
    if (!num || num>512 || z32(e+4) || z16(e+8)!=num || cd+z32(e+12)!=end || !stage_new(tmp)) return FALSE;
    int count[3]={0};
    for (unsigned i=0;i<num;i++) {
        if (pos+46>end || z32(data+pos)!=0x02014b50) return FALSE;
        const BYTE *p=data+pos;
        unsigned flags=z16(p+8),method=z16(p+10),namesz=z16(p+28);
        size_t packed=z32(p+20),size=z32(p+24),off=z32(p+42);
        pos+=46+namesz+z16(p+30)+z16(p+32);
        if (pos>end || !namesz || namesz>512 || memchr(p+46,0,namesz) ||
            flags&1 || z16(p+34) || ((z32(p+38)>>16)&0170000)==0120000) return FALSE;
        wchar_t name[513],dest[64],dir[MAX_PATH],path[MAX_PATH];
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)p+46,namesz,name,512);
        if (!n) return FALSE;
        name[n]=0;
        if (name[0]==L'/' || wcspbrk(name,L"\\:") || wcsstr(name,L"../") || wcsstr(name,L"//")) return FALSE;
        if (!wcsncmp(name,L"__MACOSX/",9) || wcsstr(name,L"/._")) continue;
        int kind=zip_media(name,count,dest);
        if (kind<0) continue;
        if (!size || size>(kind<2 || kind==4?24u:4u)*1024*1024 || (total+=size)>PACK_LIMIT ||
            tmp->n>=(int)ARRAYSIZE(tmp->files) || off+30>cd) return FALSE;
        const BYTE *local=data+off;
        size_t start=off+30+namesz+z16(local+28);
        if (z32(local)!=0x04034b50 || z16(local+6)!=flags || z16(local+8)!=method ||
            z16(local+26)!=namesz || start+packed>cd || memcmp(local+30,p+46,namesz) ||
            !PathCombineW(dir,tmp->root,pack_dirs[kind]) || !PathCombineW(path,dir,dest)) return FALSE;
        BYTE *out=malloc(size);
        if (!out) return FALSE;
        BOOL ok=jade_decode(data+start,packed,out,size,method,z32(p+16));
        if (ok) {
            HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
            ok=f!=INVALID_HANDLE_VALUE;
            if (ok) {
                wcscpy(tmp->files[tmp->n++],path);
                DWORD written=0;
                ok=WriteFile(f,out,(DWORD)size,&written,NULL) && written==size;
                CloseHandle(f);
            }
        }
        free(out);
        if (!ok) return FALSE;
    }
    return pos==end && tmp->n;
}

static BOOL pack_archive(ResourcePack *dst,const wchar_t *path,PackStage *tmp)
{
    wchar_t dir[MAX_PATH];
    if (!path || wcslen(path)>=MAX_PATH || _wcsicmp(PathFindExtensionW(path),L".zip")) return FALSE;
    wcscpy(dir,path);
    if (!PathRemoveFileSpecW(dir) || !pack_local(dir) || !pack_file(path,PACK_LIMIT)) return FALSE;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f==INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER len;
    BYTE *data=NULL;
    if (GetFileSizeEx(f,&len) && len.QuadPart>0 && len.QuadPart<=PACK_LIMIT)
        data=malloc((size_t)len.QuadPart);
    DWORD got=0;
    BOOL ok=data && ReadFile(f,data,len.LowPart,&got,NULL) && got==len.LowPart;
    CloseHandle(f);
    if (ok) ok=stage_unpack(tmp,data,got) && pack_scan(dst,tmp->root,TRUE) &&
        dst->nw+dst->ns+dst->nc+dst->ni+dst->na+dst->ncur==tmp->n;
    free(data);
    return ok;
}

static BOOL pack_jade(ResourcePack *dst)
{
    HRSRC r=FindResourceW(NULL,MAKEINTRESOURCEW(701),RT_RCDATA);
    HGLOBAL h=r?LoadResource(NULL,r):NULL;
    const BYTE *data=h?LockResource(h):NULL;
    DWORD len=r?SizeofResource(NULL,r):0;
    wchar_t dir[MAX_PATH],suffix[40];
    if (!data || !len || !pack_base(dir)) return FALSE;
    BYTE digest[32];
    jade_hash(data,len,digest);
    _snwprintf(suffix,40,L"Jade-%02x%02x%02x%02x%02x%02x%02x%02x",digest[0],digest[1],digest[2],digest[3],digest[4],digest[5],digest[6],digest[7]);
    if (!PathAppendW(dir,suffix)) return FALSE;
    if (!pack_directory(dir)) {
        PackStage tmp={0};
        BOOL ok=stage_unpack(&tmp,data,len) && MoveFileW(tmp.root,dir);
        if (!ok) stage_drop(&tmp);
    }
    if (!pack_scan(dst,dir,FALSE)) return FALSE;
    dst->jade=TRUE;
    return TRUE;
}
