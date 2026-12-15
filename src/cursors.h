/*
 * cursors.h - Pure user-mode Longhorn Build 4074 Aero cursor pack manager.
 *
 * Backs up the user's current HKCU\Control Panel\Cursors values once to
 * HKCU\Software\NeXTELCAS\LonghornShell\OrigCursors before applying the
 * 13 authentic Build 4074 .cur/.ani files from the active resource pack.
 * Restores the exact original cursor scheme cleanly when disabled or on /restore.
 */
#pragma once

#define CUR_SYS_KEY L"Control Panel\\Cursors"
#define CUR_BAK_KEY L"Software\\NeXTELCAS\\LonghornShell\\OrigCursors"

static BOOL cursors_reg_get(HKEY root, const wchar_t *sub, const wchar_t *name, wchar_t *out, DWORD cch)
{
    out[0] = 0;
    DWORD cb = cch * sizeof(wchar_t);
    return RegGetValueW(root, sub, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, NULL, out, &cb) == ERROR_SUCCESS;
}

static void cursors_reg_set(HKEY k, const wchar_t *name, const wchar_t *val)
{
    RegSetValueExW(k, name, 0, REG_EXPAND_SZ, (const BYTE *)val, (DWORD)((wcslen(val) + 1) * sizeof(wchar_t)));
}

static BOOL cursors_backup_once(void)
{
    DWORD saved = 0, cb = sizeof(saved);
    if (RegGetValueW(HKEY_CURRENT_USER, CUR_BAK_KEY, L"Saved", RRF_RT_REG_DWORD, NULL, &saved, &cb) == ERROR_SUCCESS && saved == 1)
        return TRUE;

    HKEY bk = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, CUR_BAK_KEY, 0, NULL, 0, KEY_WRITE, NULL, &bk, NULL) != ERROR_SUCCESS)
        return FALSE;

    wchar_t v[MAX_PATH * 2];
    if (cursors_reg_get(HKEY_CURRENT_USER, CUR_SYS_KEY, NULL, v, ARRAYSIZE(v)))
        cursors_reg_set(bk, L"SchemeName", v);
    else
        cursors_reg_set(bk, L"SchemeName", L"");

    for (size_t i = 0; i < ARRAYSIZE(pack_cursor); i++) {
        if (cursors_reg_get(HKEY_CURRENT_USER, CUR_SYS_KEY, pack_cursor[i].reg, v, ARRAYSIZE(v)))
            cursors_reg_set(bk, pack_cursor[i].reg, v);
        else
            cursors_reg_set(bk, pack_cursor[i].reg, L"");
    }

    DWORD one = 1;
    RegSetValueExW(bk, L"Saved", 0, REG_DWORD, (const BYTE *)&one, sizeof(one));
    RegCloseKey(bk);
    return TRUE;
}

static BOOL cursors_apply_pack(void)
{
    if (pack.ncur <= 0) return FALSE;
    if (!cursors_backup_once()) return FALSE;

    HKEY ck = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, CUR_SYS_KEY, 0, NULL, 0, KEY_WRITE, NULL, &ck, NULL) != ERROR_SUCCESS)
        return FALSE;

    const wchar_t *scheme = L"Longhorn 4074 Aero";
    RegSetValueExW(ck, NULL, 0, REG_SZ, (const BYTE *)scheme, (DWORD)((wcslen(scheme) + 1) * sizeof(wchar_t)));

    int applied = 0;
    for (size_t i = 0; i < ARRAYSIZE(pack_cursor); i++) {
        if (pack.cursors[i][0] && pack_cursor_file(pack.cursors[i])) {
            cursors_reg_set(ck, pack_cursor[i].reg, pack.cursors[i]);
            applied++;
        }
    }
    RegCloseKey(ck);

    if (applied > 0) {
        SystemParametersInfoW(SPI_SETCURSORS, 0, NULL, SPIF_SENDCHANGE);
        LOG(L"cursors: applied %d Longhorn 4074 Aero cursors", applied);
        return TRUE;
    }
    return FALSE;
}

static BOOL cursors_restore(void)
{
    DWORD saved = 0, cb = sizeof(saved);
    if (RegGetValueW(HKEY_CURRENT_USER, CUR_BAK_KEY, L"Saved", RRF_RT_REG_DWORD, NULL, &saved, &cb) != ERROR_SUCCESS || saved != 1)
        return FALSE;

    HKEY ck = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, CUR_SYS_KEY, 0, NULL, 0, KEY_WRITE, NULL, &ck, NULL) != ERROR_SUCCESS)
        return FALSE;

    wchar_t v[MAX_PATH * 2];
    if (cursors_reg_get(HKEY_CURRENT_USER, CUR_BAK_KEY, L"SchemeName", v, ARRAYSIZE(v)))
        RegSetValueExW(ck, NULL, 0, REG_SZ, (const BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t)));

    for (size_t i = 0; i < ARRAYSIZE(pack_cursor); i++) {
        if (cursors_reg_get(HKEY_CURRENT_USER, CUR_BAK_KEY, pack_cursor[i].reg, v, ARRAYSIZE(v)))
            cursors_reg_set(ck, pack_cursor[i].reg, v);
        else
            cursors_reg_set(ck, pack_cursor[i].reg, L"");
    }
    RegCloseKey(ck);

    HKEY bk = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, CUR_BAK_KEY, 0, KEY_WRITE, &bk) == ERROR_SUCCESS) {
        DWORD zero = 0;
        RegSetValueExW(bk, L"Saved", 0, REG_DWORD, (const BYTE *)&zero, sizeof(zero));
        RegCloseKey(bk);
    }

    SystemParametersInfoW(SPI_SETCURSORS, 0, NULL, SPIF_SENDCHANGE);
    LOG(L"cursors: restored original Windows cursor scheme");
    return TRUE;
}

static void cursors_sync(BOOL enable)
{
    if (g_demo || g_shotdir[0]) return;
    if (enable && pack.ncur > 0) cursors_apply_pack();
    else cursors_restore();
}
