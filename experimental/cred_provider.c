/* Longhorn 4074 Official Windows Credential Provider (ICredentialProvider COM DLL)
 * Registers a Longhorn 4074 Jade user tile on the native Windows 11 LogonUI screen
 * without modifying System32\LogonUI.exe.
 *
 * CLSID: {4074C0DE-2004-4074-9001-4C4843524544}
 * Install (Admin):   regsvr32 /s LonghornCredProvider.dll
 * Uninstall (Admin): regsvr32 /u /s LonghornCredProvider.dll
 */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <ntsecapi.h>
#include <wchar.h>
#include <stdlib.h>
#include <string.h>

/* ---- Official Windows Credential Provider ABI definitions ---- */
typedef enum _CREDENTIAL_PROVIDER_USAGE_SCENARIO {
    CPUS_INVALID = 0,
    CPUS_LOGON = 1,
    CPUS_UNLOCK_WORKSTATION = 2,
    CPUS_CHANGE_PASSWORD = 3,
    CPUS_CREDUI = 4,
    CPUS_PLAP = 5
} CREDENTIAL_PROVIDER_USAGE_SCENARIO;

typedef enum _CREDENTIAL_PROVIDER_FIELD_TYPE {
    CPFT_INVALID = 0,
    CPFT_LARGE_TEXT = 1,
    CPFT_SMALL_TEXT = 2,
    CPFT_COMMAND_LINK = 3,
    CPFT_EDIT_TEXT = 4,
    CPFT_PASSWORD_TEXT = 5,
    CPFT_TILE_IMAGE = 6,
    CPFT_CHECKBOX = 7,
    CPFT_SUBMIT_BUTTON = 8,
    CPFT_COMBOBOX = 9
} CREDENTIAL_PROVIDER_FIELD_TYPE;

typedef enum _CREDENTIAL_PROVIDER_FIELD_STATE {
    CPFS_HIDDEN = 0,
    CPFS_DISPLAY_IN_SELECTED_TILE = 1,
    CPFS_DISPLAY_IN_DESELECTED_TILE = 2,
    CPFS_DISPLAY_IN_BOTH = 3
} CREDENTIAL_PROVIDER_FIELD_STATE;

typedef enum _CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE {
    CPFIS_NONE = 0,
    CPFIS_READONLY = 1,
    CPFIS_DISABLED = 2,
    CPFIS_FOCUSED = 3
} CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE;

typedef enum _CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE {
    CPGSR_NO_CREDENTIAL_NOT_FINISHED = 0,
    CPGSR_NO_CREDENTIAL_FINISHED = 1,
    CPGSR_RETURN_CREDENTIAL_FINISHED = 2,
    CPGSR_RETURN_NO_CREDENTIAL_FINISHED = 3
} CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE;

typedef enum _CREDENTIAL_PROVIDER_STATUS_ICON {
    CPSI_NONE = 0,
    CPSI_ERROR = 1,
    CPSI_WARNING = 2,
    CPSI_SUCCESS = 3
} CREDENTIAL_PROVIDER_STATUS_ICON;

typedef struct _CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR {
    DWORD dwFieldID;
    CREDENTIAL_PROVIDER_FIELD_TYPE cpft;
    LPWSTR pszLabel;
    GUID guidFieldType;
} CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR;

typedef struct _CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION {
    ULONG ulAuthenticationPackage;
    GUID clsidCredentialProvider;
    ULONG cbSerialization;
    BYTE *rgbSerialization;
} CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION;

/* GUIDs */
static const GUID CLSID_LonghornCP =
    {0x4074C0DE, 0x2004, 0x4074, {0x90,0x01,0x4C,0x48,0x43,0x52,0x45,0x44}};
static const wchar_t *CLSID_STR = L"{4074C0DE-2004-4074-9001-4C4843524544}";

static const GUID MY_IID_IUnknown =
    {0x00000000, 0x0000, 0x0000, {0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID MY_IID_IClassFactory =
    {0x00000001, 0x0000, 0x0000, {0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
static const GUID MY_IID_ICredentialProvider =
    {0xD27C3481, 0x5A1C, 0x45B2, {0x8A,0xAA,0xC2,0x0E,0xBB,0xE8,0x22,0x9E}};
static const GUID MY_IID_ICredentialProviderCredential =
    {0x63913A93, 0x40C1, 0x481A, {0x81,0x8D,0x40,0x72,0xFF,0x8C,0x70,0xCC}};

static const GUID CPFG_LOGON_USERNAME =
    {0x286BBFF3, 0xBAD4, 0x438F, {0xB0,0x07,0x79,0xB7,0x26,0x7C,0x3D,0x48}};
static const GUID CPFG_LOGON_PASSWORD =
    {0x60624CFA, 0xA477, 0x47B1, {0x8A,0x8E,0x3A,0x4A,0x19,0x98,0x18,0x27}};
static const GUID CPFG_CREDENTIAL_PROVIDER_LOGO =
    {0x2D837775, 0xF6CD, 0x464E, {0xA7,0x45,0x48,0x2F,0xD0,0xB4,0x74,0x93}};

static HINSTANCE g_hInst = NULL;
static LONG g_cRefDll = 0;

static void dll_addref(void) { InterlockedIncrement(&g_cRefDll); }
static void dll_release(void) { InterlockedDecrement(&g_cRefDll); }

static LPWSTR dup_cotask(const wchar_t *s) {
    if (!s) s = L"";
    size_t cb = (wcslen(s) + 1) * sizeof(wchar_t);
    LPWSTR p = (LPWSTR)CoTaskMemAlloc(cb);
    if (p) memcpy(p, s, cb);
    return p;
}

/* ---- Render 128x128 Longhorn 4074 Jade Flag User Tile Bitmap ---- */
static HBITMAP make_longhorn_tile(void) {
    const int W = 128, H = 128;
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    DWORD *px = NULL;
    HBITMAP hbm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    if (!hbm || !px) return NULL;

    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            /* Deep Longhorn 4074 Jade / Aurora blue-teal vertical + diagonal glow */
            double nx = (double)x / (W - 1), ny = (double)y / (H - 1);
            double wave = 0.5 + 0.5 * ((nx * 0.7 + ny * 0.4) - (nx - 0.5) * (nx - 0.5) * 0.8);
            if (wave < 0) wave = 0;
            if (wave > 1) wave = 1;
            int r = (int)(12 + 34 * wave + (ny < 0.35 ? (0.35 - ny) * 110 : 0));
            int g = (int)(54 + 98 * wave + (ny < 0.35 ? (0.35 - ny) * 120 : 0));
            int b = (int)(92 + 128 * wave + (ny < 0.35 ? (0.35 - ny) * 90 : 0));
            /* Crisp Jade glass border */
            if (x < 3 || y < 3 || x >= W - 3 || y >= H - 3) {
                r = 178; g = 216; b = 236;
            } else if (x == 3 || y == 3 || x == W - 4 || y == H - 4) {
                r = 38; g = 88; b = 122;
            }
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            px[y * W + x] = (0xFFu << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
        }
    }

    /* Draw stylized 4-pane Longhorn 4074 waving flag in the center */
    const int cx = 64, cy = 62;
    for (int py = -30; py <= 30; py++) {
        for (int pxo = -32; pxo <= 32; pxo++) {
            int gapx = (pxo >= -2 && pxo <= 2);
            int gapy = (py >= -2 && py <= 2);
            if (gapx || gapy) continue;
            int wavey = (int)(3.5 * ((double)pxo / 32.0));
            int x = cx + pxo;
            int y = cy + py + wavey;
            if (x < 6 || x >= W - 6 || y < 6 || y >= H - 6) continue;
            DWORD col;
            if (pxo < 0 && py < 0)      col = 0xFFEA5228; /* Red-orange */
            else if (pxo > 0 && py < 0) col = 0xFF77B82A; /* Green */
            else if (pxo < 0 && py > 0) col = 0xFF1F92E6; /* Blue */
            else                        col = 0xFFF4B81A; /* Yellow */
            /* Slight glass specular highlight on upper half */
            if (py < -8) {
                int r = (((col >> 16) & 255) * 3 + 255) / 4;
                int g = (((col >> 8) & 255) * 3 + 255) / 4;
                int b = ((col & 255) * 3 + 255) / 4;
                col = 0xFF000000u | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
            }
            px[y * W + x] = col;
        }
    }
    return hbm;
}

/* ---- Field definitions ---- */
enum {
    FID_TILE = 0,
    FID_TITLE = 1,
    FID_SUBTITLE = 2,
    FID_USERNAME = 3,
    FID_PASSWORD = 4,
    FID_SUBMIT = 5,
    FID_COUNT = 6
};

typedef struct {
    DWORD id;
    CREDENTIAL_PROVIDER_FIELD_TYPE type;
    const wchar_t *label;
    CREDENTIAL_PROVIDER_FIELD_STATE state;
    CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE istate;
} FieldDef;

static const FieldDef g_fields[FID_COUNT] = {
    { FID_TILE,     CPFT_TILE_IMAGE,    L"Longhorn 4074 Tile", CPFS_DISPLAY_IN_BOTH,          CPFIS_NONE },
    { FID_TITLE,    CPFT_LARGE_TEXT,    L"Longhorn 4074",      CPFS_DISPLAY_IN_BOTH,          CPFIS_NONE },
    { FID_SUBTITLE, CPFT_SMALL_TEXT,    L"Jade Build 4074",    CPFS_DISPLAY_IN_SELECTED_TILE, CPFIS_NONE },
    { FID_USERNAME, CPFT_EDIT_TEXT,     L"Username",           CPFS_DISPLAY_IN_SELECTED_TILE, CPFIS_FOCUSED },
    { FID_PASSWORD, CPFT_PASSWORD_TEXT, L"Password",           CPFS_DISPLAY_IN_SELECTED_TILE, CPFIS_NONE },
    { FID_SUBMIT,   CPFT_SUBMIT_BUTTON, L"Submit",             CPFS_DISPLAY_IN_SELECTED_TILE, CPFIS_NONE },
};

/* ---- Forward declarations of COM interfaces ---- */
typedef struct LonghornCred LonghornCred;
typedef struct LonghornCredVtbl LonghornCredVtbl;
struct LonghornCredVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(LonghornCred*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(LonghornCred*);
    ULONG   (STDMETHODCALLTYPE *Release)(LonghornCred*);
    HRESULT (STDMETHODCALLTYPE *Advise)(LonghornCred*, void*);
    HRESULT (STDMETHODCALLTYPE *UnAdvise)(LonghornCred*);
    HRESULT (STDMETHODCALLTYPE *SetSelected)(LonghornCred*, BOOL*);
    HRESULT (STDMETHODCALLTYPE *SetDeselected)(LonghornCred*);
    HRESULT (STDMETHODCALLTYPE *GetFieldState)(LonghornCred*, DWORD, CREDENTIAL_PROVIDER_FIELD_STATE*, CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE*);
    HRESULT (STDMETHODCALLTYPE *GetStringValue)(LonghornCred*, DWORD, LPWSTR*);
    HRESULT (STDMETHODCALLTYPE *GetBitmapValue)(LonghornCred*, DWORD, HBITMAP*);
    HRESULT (STDMETHODCALLTYPE *GetCheckboxValue)(LonghornCred*, DWORD, BOOL*, LPWSTR*);
    HRESULT (STDMETHODCALLTYPE *GetSubmitButtonValue)(LonghornCred*, DWORD, DWORD*);
    HRESULT (STDMETHODCALLTYPE *GetComboBoxValueCount)(LonghornCred*, DWORD, DWORD*, DWORD*);
    HRESULT (STDMETHODCALLTYPE *GetComboBoxValueAt)(LonghornCred*, DWORD, DWORD, LPWSTR*);
    HRESULT (STDMETHODCALLTYPE *SetStringValue)(LonghornCred*, DWORD, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *SetCheckboxValue)(LonghornCred*, DWORD, BOOL);
    HRESULT (STDMETHODCALLTYPE *SetComboBoxSelectedValue)(LonghornCred*, DWORD, DWORD);
    HRESULT (STDMETHODCALLTYPE *CommandLinkClicked)(LonghornCred*, DWORD);
    HRESULT (STDMETHODCALLTYPE *GetSerialization)(LonghornCred*, CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE*, CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION*, LPWSTR*, CREDENTIAL_PROVIDER_STATUS_ICON*);
    HRESULT (STDMETHODCALLTYPE *ReportResult)(LonghornCred*, NTSTATUS, NTSTATUS, LPWSTR*, CREDENTIAL_PROVIDER_STATUS_ICON*);
};

struct LonghornCred {
    const LonghornCredVtbl *lpVtbl;
    LONG cRef;
    CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus;
    wchar_t username[256];
    wchar_t password[256];
};

static HRESULT STDMETHODCALLTYPE cred_qi(LonghornCred *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualGUID(riid, &MY_IID_IUnknown) || IsEqualGUID(riid, &MY_IID_ICredentialProviderCredential)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE cred_addref(LonghornCred *self) {
    return (ULONG)InterlockedIncrement(&self->cRef);
}
static ULONG STDMETHODCALLTYPE cred_release(LonghornCred *self) {
    LONG r = InterlockedDecrement(&self->cRef);
    if (r == 0) {
        SecureZeroMemory(self->password, sizeof(self->password));
        HeapFree(GetProcessHeap(), 0, self);
        dll_release();
    }
    return (ULONG)r;
}
static HRESULT STDMETHODCALLTYPE cred_advise(LonghornCred *self, void *ev) { (void)self; (void)ev; return S_OK; }
static HRESULT STDMETHODCALLTYPE cred_unadvise(LonghornCred *self) { (void)self; return S_OK; }
static HRESULT STDMETHODCALLTYPE cred_set_selected(LonghornCred *self, BOOL *pbAutoLogon) {
    (void)self;
    if (pbAutoLogon) *pbAutoLogon = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cred_set_deselected(LonghornCred *self) { (void)self; return S_OK; }
static HRESULT STDMETHODCALLTYPE cred_get_field_state(LonghornCred *self, DWORD id, CREDENTIAL_PROVIDER_FIELD_STATE *ps, CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE *pis) {
    (void)self;
    if (id >= FID_COUNT) return E_INVALIDARG;
    if (ps) *ps = g_fields[id].state;
    if (pis) *pis = g_fields[id].istate;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cred_get_string(LonghornCred *self, DWORD id, LPWSTR *ppsz) {
    if (!ppsz) return E_POINTER;
    switch (id) {
    case FID_TITLE:    *ppsz = dup_cotask(L"Longhorn 4074"); return *ppsz ? S_OK : E_OUTOFMEMORY;
    case FID_SUBTITLE: *ppsz = dup_cotask(L"Windows Code Name Longhorn · Build 4074"); return *ppsz ? S_OK : E_OUTOFMEMORY;
    case FID_USERNAME: *ppsz = dup_cotask(self->username); return *ppsz ? S_OK : E_OUTOFMEMORY;
    case FID_PASSWORD: *ppsz = dup_cotask(self->password); return *ppsz ? S_OK : E_OUTOFMEMORY;
    default: return E_INVALIDARG;
    }
}
static HRESULT STDMETHODCALLTYPE cred_get_bitmap(LonghornCred *self, DWORD id, HBITMAP *phbmp) {
    (void)self;
    if (!phbmp) return E_POINTER;
    if (id != FID_TILE) return E_INVALIDARG;
    *phbmp = make_longhorn_tile();
    return *phbmp ? S_OK : E_FAIL;
}
static HRESULT STDMETHODCALLTYPE cred_get_checkbox(LonghornCred *self, DWORD id, BOOL *pb, LPWSTR *ppsz) {
    (void)self; (void)id; (void)pb; (void)ppsz; return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE cred_get_submit(LonghornCred *self, DWORD id, DWORD *pdwAdj) {
    (void)self;
    if (!pdwAdj || id != FID_SUBMIT) return E_INVALIDARG;
    *pdwAdj = FID_PASSWORD;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cred_get_combo_cnt(LonghornCred *self, DWORD id, DWORD *pc, DWORD *psel) {
    (void)self; (void)id; (void)pc; (void)psel; return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE cred_get_combo_at(LonghornCred *self, DWORD id, DWORD idx, LPWSTR *ppsz) {
    (void)self; (void)id; (void)idx; (void)ppsz; return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE cred_set_string(LonghornCred *self, DWORD id, LPCWSTR psz) {
    if (!psz) psz = L"";
    if (id == FID_USERNAME) {
        wcsncpy(self->username, psz, 255);
        self->username[255] = 0;
        return S_OK;
    }
    if (id == FID_PASSWORD) {
        wcsncpy(self->password, psz, 255);
        self->password[255] = 0;
        return S_OK;
    }
    return E_INVALIDARG;
}
static HRESULT STDMETHODCALLTYPE cred_set_checkbox(LonghornCred *self, DWORD id, BOOL b) {
    (void)self; (void)id; (void)b; return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE cred_set_combo(LonghornCred *self, DWORD id, DWORD idx) {
    (void)self; (void)id; (void)idx; return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE cred_cmd_link(LonghornCred *self, DWORD id) {
    (void)self; (void)id; return E_NOTIMPL;
}

/* Pack KERB_INTERACTIVE_UNLOCK_LOGON for Windows LogonUI */
typedef struct {
    ULONG MessageType; /* 2 = KerbInteractiveLogon, 13 = KerbWorkstationUnlockLogon */
    UNICODE_STRING LogonDomainName;
    UNICODE_STRING UserName;
    UNICODE_STRING Password;
} MY_KERB_INTERACTIVE_LOGON;

typedef struct {
    MY_KERB_INTERACTIVE_LOGON Logon;
    LUID LogonId;
} MY_KERB_INTERACTIVE_UNLOCK_LOGON;

static HRESULT STDMETHODCALLTYPE cred_get_serialization(
    LonghornCred *self,
    CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE *pcpgsr,
    CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION *pcpcs,
    LPWSTR *ppszStatus,
    CREDENTIAL_PROVIDER_STATUS_ICON *pcpsi)
{
    if (!pcpgsr || !pcpcs) return E_POINTER;
    *pcpgsr = CPGSR_NO_CREDENTIAL_NOT_FINISHED;
    if (ppszStatus) *ppszStatus = NULL;
    if (pcpsi) *pcpsi = CPSI_NONE;

    if (!self->username[0]) {
        if (ppszStatus) *ppszStatus = dup_cotask(L"Please enter your Windows username.");
        if (pcpsi) *pcpsi = CPSI_WARNING;
        return S_OK;
    }

    HANDLE hLsa = NULL;
    if (LsaConnectUntrusted(&hLsa) != 0 || !hLsa) return E_FAIL;
    LSA_STRING pkg = { (USHORT)strlen("Negotiate"), (USHORT)strlen("Negotiate"), "Negotiate" };
    ULONG authPkg = 0;
    NTSTATUS st = LsaLookupAuthenticationPackage(hLsa, &pkg, &authPkg);
    LsaDeregisterLogonProcess(hLsa);
    if (st != 0) return E_FAIL;

    wchar_t domain[128] = L".";
    DWORD domLen = 128;
    GetComputerNameW(domain, &domLen);

    USHORT domBytes = (USHORT)(wcslen(domain) * sizeof(wchar_t));
    USHORT usrBytes = (USHORT)(wcslen(self->username) * sizeof(wchar_t));
    USHORT pwdBytes = (USHORT)(wcslen(self->password) * sizeof(wchar_t));
    ULONG total = (ULONG)(sizeof(MY_KERB_INTERACTIVE_UNLOCK_LOGON) + domBytes + usrBytes + pwdBytes);

    BYTE *buf = (BYTE*)CoTaskMemAlloc(total);
    if (!buf) return E_OUTOFMEMORY;
    ZeroMemory(buf, total);

    MY_KERB_INTERACTIVE_UNLOCK_LOGON *kiul = (MY_KERB_INTERACTIVE_UNLOCK_LOGON*)buf;
    kiul->Logon.MessageType = (self->cpus == CPUS_UNLOCK_WORKSTATION) ? 13 : 2;
    BYTE *cur = buf + sizeof(MY_KERB_INTERACTIVE_UNLOCK_LOGON);

    kiul->Logon.LogonDomainName.Length = domBytes;
    kiul->Logon.LogonDomainName.MaximumLength = domBytes;
    kiul->Logon.LogonDomainName.Buffer = (PWSTR)(ULONG_PTR)(cur - buf);
    memcpy(cur, domain, domBytes);
    cur += domBytes;

    kiul->Logon.UserName.Length = usrBytes;
    kiul->Logon.UserName.MaximumLength = usrBytes;
    kiul->Logon.UserName.Buffer = (PWSTR)(ULONG_PTR)(cur - buf);
    memcpy(cur, self->username, usrBytes);
    cur += usrBytes;

    kiul->Logon.Password.Length = pwdBytes;
    kiul->Logon.Password.MaximumLength = pwdBytes;
    kiul->Logon.Password.Buffer = (PWSTR)(ULONG_PTR)(cur - buf);
    memcpy(cur, self->password, pwdBytes);

    pcpcs->ulAuthenticationPackage = authPkg;
    pcpcs->clsidCredentialProvider = CLSID_LonghornCP;
    pcpcs->cbSerialization = total;
    pcpcs->rgbSerialization = buf;
    *pcpgsr = CPGSR_RETURN_CREDENTIAL_FINISHED;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE cred_report_result(LonghornCred *self, NTSTATUS st, NTSTATUS sub, LPWSTR *ppsz, CREDENTIAL_PROVIDER_STATUS_ICON *picon) {
    (void)self; (void)st; (void)sub;
    if (ppsz) *ppsz = NULL;
    if (picon) *picon = CPSI_NONE;
    return S_OK;
}

static const LonghornCredVtbl g_cred_vtbl = {
    cred_qi, cred_addref, cred_release,
    cred_advise, cred_unadvise, cred_set_selected, cred_set_deselected,
    cred_get_field_state, cred_get_string, cred_get_bitmap,
    cred_get_checkbox, cred_get_submit, cred_get_combo_cnt, cred_get_combo_at,
    cred_set_string, cred_set_checkbox, cred_set_combo, cred_cmd_link,
    cred_get_serialization, cred_report_result
};

/* ---- ICredentialProvider ---- */
typedef struct LonghornProvider LonghornProvider;
typedef struct LonghornProviderVtbl LonghornProviderVtbl;
struct LonghornProviderVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(LonghornProvider*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(LonghornProvider*);
    ULONG   (STDMETHODCALLTYPE *Release)(LonghornProvider*);
    HRESULT (STDMETHODCALLTYPE *SetUsageScenario)(LonghornProvider*, CREDENTIAL_PROVIDER_USAGE_SCENARIO, DWORD);
    HRESULT (STDMETHODCALLTYPE *SetSerialization)(LonghornProvider*, const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION*);
    HRESULT (STDMETHODCALLTYPE *Advise)(LonghornProvider*, void*, UINT_PTR);
    HRESULT (STDMETHODCALLTYPE *UnAdvise)(LonghornProvider*);
    HRESULT (STDMETHODCALLTYPE *GetFieldDescriptorCount)(LonghornProvider*, DWORD*);
    HRESULT (STDMETHODCALLTYPE *GetFieldDescriptorAt)(LonghornProvider*, DWORD, CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR**);
    HRESULT (STDMETHODCALLTYPE *GetCredentialCount)(LonghornProvider*, DWORD*, DWORD*, BOOL*);
    HRESULT (STDMETHODCALLTYPE *GetCredentialAt)(LonghornProvider*, DWORD, void**);
};

struct LonghornProvider {
    const LonghornProviderVtbl *lpVtbl;
    LONG cRef;
    CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus;
    LonghornCred *cred;
};

static HRESULT STDMETHODCALLTYPE prov_qi(LonghornProvider *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualGUID(riid, &MY_IID_IUnknown) || IsEqualGUID(riid, &MY_IID_ICredentialProvider)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE prov_addref(LonghornProvider *self) {
    return (ULONG)InterlockedIncrement(&self->cRef);
}
static ULONG STDMETHODCALLTYPE prov_release(LonghornProvider *self) {
    LONG r = InterlockedDecrement(&self->cRef);
    if (r == 0) {
        if (self->cred) self->cred->lpVtbl->Release(self->cred);
        HeapFree(GetProcessHeap(), 0, self);
        dll_release();
    }
    return (ULONG)r;
}
static HRESULT STDMETHODCALLTYPE prov_set_usage(LonghornProvider *self, CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus, DWORD flags) {
    (void)flags;
    if (cpus != CPUS_LOGON && cpus != CPUS_UNLOCK_WORKSTATION && cpus != CPUS_CREDUI)
        return E_NOTIMPL;
    self->cpus = cpus;
    if (!self->cred) {
        self->cred = (LonghornCred*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(LonghornCred));
        if (!self->cred) return E_OUTOFMEMORY;
        self->cred->lpVtbl = &g_cred_vtbl;
        self->cred->cRef = 1;
        self->cred->cpus = cpus;
        dll_addref();
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE prov_set_ser(LonghornProvider *self, const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION *p) {
    (void)self; (void)p; return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE prov_advise(LonghornProvider *self, void *ev, UINT_PTR ctx) {
    (void)self; (void)ev; (void)ctx; return S_OK;
}
static HRESULT STDMETHODCALLTYPE prov_unadvise(LonghornProvider *self) { (void)self; return S_OK; }
static HRESULT STDMETHODCALLTYPE prov_get_fd_count(LonghornProvider *self, DWORD *pdw) {
    (void)self;
    if (!pdw) return E_POINTER;
    *pdw = FID_COUNT;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE prov_get_fd_at(LonghornProvider *self, DWORD idx, CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR **ppfd) {
    (void)self;
    if (!ppfd || idx >= FID_COUNT) return E_INVALIDARG;
    CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR *fd = (CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR*)CoTaskMemAlloc(sizeof(*fd));
    if (!fd) return E_OUTOFMEMORY;
    ZeroMemory(fd, sizeof(*fd));
    fd->dwFieldID = g_fields[idx].id;
    fd->cpft = g_fields[idx].type;
    fd->pszLabel = dup_cotask(g_fields[idx].label);
    if (idx == FID_USERNAME) fd->guidFieldType = CPFG_LOGON_USERNAME;
    else if (idx == FID_PASSWORD) fd->guidFieldType = CPFG_LOGON_PASSWORD;
    else if (idx == FID_TILE) fd->guidFieldType = CPFG_CREDENTIAL_PROVIDER_LOGO;
    *ppfd = fd;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE prov_get_cred_count(LonghornProvider *self, DWORD *pc, DWORD *pdef, BOOL *pauto) {
    if (!pc || !pdef || !pauto) return E_POINTER;
    *pc = self->cred ? 1 : 0;
    *pdef = 0xFFFFFFFFu; /* CREDENTIAL_PROVIDER_NO_DEFAULT */
    *pauto = FALSE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE prov_get_cred_at(LonghornProvider *self, DWORD idx, void **ppcpc) {
    if (!ppcpc || idx != 0 || !self->cred) return E_INVALIDARG;
    return self->cred->lpVtbl->QueryInterface(self->cred, &MY_IID_ICredentialProviderCredential, ppcpc);
}

static const LonghornProviderVtbl g_prov_vtbl = {
    prov_qi, prov_addref, prov_release,
    prov_set_usage, prov_set_ser, prov_advise, prov_unadvise,
    prov_get_fd_count, prov_get_fd_at, prov_get_cred_count, prov_get_cred_at
};

/* ---- IClassFactory ---- */
typedef struct LonghornFactory LonghornFactory;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(LonghornFactory*, REFIID, void**);
    ULONG   (STDMETHODCALLTYPE *AddRef)(LonghornFactory*);
    ULONG   (STDMETHODCALLTYPE *Release)(LonghornFactory*);
    HRESULT (STDMETHODCALLTYPE *CreateInstance)(LonghornFactory*, IUnknown*, REFIID, void**);
    HRESULT (STDMETHODCALLTYPE *LockServer)(LonghornFactory*, BOOL);
} LonghornFactoryVtbl;

struct LonghornFactory {
    const LonghornFactoryVtbl *lpVtbl;
    LONG cRef;
};

static HRESULT STDMETHODCALLTYPE fac_qi(LonghornFactory *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualGUID(riid, &MY_IID_IUnknown) || IsEqualGUID(riid, &MY_IID_IClassFactory)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE fac_addref(LonghornFactory *self) { return (ULONG)InterlockedIncrement(&self->cRef); }
static ULONG STDMETHODCALLTYPE fac_release(LonghornFactory *self) {
    LONG r = InterlockedDecrement(&self->cRef);
    if (r == 0) { HeapFree(GetProcessHeap(), 0, self); dll_release(); }
    return (ULONG)r;
}
static HRESULT STDMETHODCALLTYPE fac_create(LonghornFactory *self, IUnknown *outer, REFIID riid, void **ppv) {
    (void)self;
    if (outer) return CLASS_E_NOAGGREGATION;
    LonghornProvider *p = (LonghornProvider*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(LonghornProvider));
    if (!p) return E_OUTOFMEMORY;
    p->lpVtbl = &g_prov_vtbl;
    p->cRef = 1;
    dll_addref();
    HRESULT hr = p->lpVtbl->QueryInterface(p, riid, ppv);
    p->lpVtbl->Release(p);
    return hr;
}
static HRESULT STDMETHODCALLTYPE fac_lock(LonghornFactory *self, BOOL lock) {
    (void)self;
    if (lock) dll_addref(); else dll_release();
    return S_OK;
}
static const LonghornFactoryVtbl g_fac_vtbl = { fac_qi, fac_addref, fac_release, fac_create, fac_lock };

/* ---- Standard COM DLL Exports ---- */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdll-attribute-on-redeclaration"
#endif
__declspec(dllexport) HRESULT STDAPICALLTYPE DllCanUnloadNow(void) {
    return (g_cRefDll == 0) ? S_OK : S_FALSE;
}

__declspec(dllexport) HRESULT STDAPICALLTYPE DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv) {
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!IsEqualGUID(rclsid, &CLSID_LonghornCP)) return CLASS_E_CLASSNOTAVAILABLE;
    LonghornFactory *f = (LonghornFactory*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(LonghornFactory));
    if (!f) return E_OUTOFMEMORY;
    f->lpVtbl = &g_fac_vtbl;
    f->cRef = 1;
    dll_addref();
    HRESULT hr = f->lpVtbl->QueryInterface(f, riid, ppv);
    f->lpVtbl->Release(f);
    return hr;
}

static LONG reg_write_sz(HKEY root, const wchar_t *sub, const wchar_t *name, const wchar_t *val) {
    HKEY k = NULL;
    LONG r = RegCreateKeyExW(root, sub, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL);
    if (r != ERROR_SUCCESS) return r;
    r = RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)val, (DWORD)((wcslen(val) + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return r;
}

__declspec(dllexport) HRESULT STDAPICALLTYPE DllRegisterServer(void) {
    wchar_t mod[MAX_PATH] = {0};
    if (!GetModuleFileNameW(g_hInst, mod, MAX_PATH)) return E_FAIL;

    wchar_t k1[256], k2[256], k3[256];
    _snwprintf(k1, 256, L"CLSID\\%s", CLSID_STR);
    _snwprintf(k2, 256, L"CLSID\\%s\\InprocServer32", CLSID_STR);
    _snwprintf(k3, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\Credential Providers\\%s", CLSID_STR);

    if (reg_write_sz(HKEY_CLASSES_ROOT, k1, NULL, L"Longhorn 4074 Credential Provider") != ERROR_SUCCESS) return E_ACCESSDENIED;
    if (reg_write_sz(HKEY_CLASSES_ROOT, k2, NULL, mod) != ERROR_SUCCESS) return E_ACCESSDENIED;
    if (reg_write_sz(HKEY_CLASSES_ROOT, k2, L"ThreadingModel", L"Apartment") != ERROR_SUCCESS) return E_ACCESSDENIED;
    if (reg_write_sz(HKEY_LOCAL_MACHINE, k3, NULL, L"Longhorn 4074 Credential Provider") != ERROR_SUCCESS) return E_ACCESSDENIED;
    return S_OK;
}

__declspec(dllexport) HRESULT STDAPICALLTYPE DllUnregisterServer(void) {
    wchar_t k1[256], k2[256], k3[256];
    _snwprintf(k1, 256, L"CLSID\\%s", CLSID_STR);
    _snwprintf(k2, 256, L"CLSID\\%s\\InprocServer32", CLSID_STR);
    _snwprintf(k3, 256, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\Credential Providers\\%s", CLSID_STR);
    RegDeleteKeyW(HKEY_CLASSES_ROOT, k2);
    RegDeleteKeyW(HKEY_CLASSES_ROOT, k1);
    RegDeleteKeyW(HKEY_LOCAL_MACHINE, k3);
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE hInst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = hInst;
        DisableThreadLibraryCalls(hInst);
    }
    return TRUE;
}
