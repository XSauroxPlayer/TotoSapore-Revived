/* The game's settings key, HKCU\Software\Artematica\<game name> ("TotoSapore", from Intro\Game.GLF), kept in the
   [settings] section of our ini instead of the registry. Artematica.exe reads and writes only DWORD values there
   (FUN_0041de10 / FUN_0041dee0): KeyJoyFlag, 1 when the player chose the joystick in the options.
   Only Artematica.exe's imports are hooked: every other key still goes to the Windows registry. */
#include "dd.h"
#include <stdlib.h>

#define GAME_KEY ((HKEY)(ULONG_PTR)0x544f5430u) /* a handle value of ours, never a real one */

static char g_ini[MAX_PATH];

static LSTATUS (WINAPI *real_RegOpenKeyExA)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
static LSTATUS (WINAPI *real_RegCreateKeyExA)(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM, const LPSECURITY_ATTRIBUTES,
                                              PHKEY, LPDWORD);
static LSTATUS (WINAPI *real_RegQueryValueExA)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
static LSTATUS (WINAPI *real_RegSetValueExA)(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD);
static LSTATUS (WINAPI *real_RegCloseKey)(HKEY);

static BOOL is_game_key(LPCSTR path) { return path && !_strnicmp(path, "Software\\Artematica\\", 20); }

static LSTATUS WINAPI my_RegOpenKeyExA(HKEY root, LPCSTR path, DWORD opts, REGSAM sam, PHKEY out)
{
    if (!is_game_key(path)) return real_RegOpenKeyExA(root, path, opts, sam, out);
    *out = GAME_KEY;
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI my_RegCreateKeyExA(HKEY root, LPCSTR path, DWORD res, LPSTR cls, DWORD opts, REGSAM sam,
                                         const LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp)
{
    if (!is_game_key(path)) return real_RegCreateKeyExA(root, path, res, cls, opts, sam, sa, out, disp);
    *out = GAME_KEY;
    if (disp) *disp = REG_OPENED_EXISTING_KEY;
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI my_RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size)
{
    if (key != GAME_KEY) return real_RegQueryValueExA(key, name, reserved, type, data, size);
    char v[32];
    if (!name || !GetPrivateProfileStringA("settings", name, "", v, sizeof v, g_ini) || !v[0]) return ERROR_FILE_NOT_FOUND;
    DWORD value = strtoul(v, NULL, 10);
    if (type) *type = REG_DWORD;
    if (data) {
        if (!size || *size < sizeof value) {
            if (size) *size = sizeof value;
            return ERROR_MORE_DATA;
        }
        memcpy(data, &value, sizeof value);
    }
    if (size) *size = sizeof value;
    log_debug("settings: %s = %lu", name, value);
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI my_RegSetValueExA(HKEY key, LPCSTR name, DWORD res, DWORD type, const BYTE *data, DWORD size)
{
    if (key != GAME_KEY) return real_RegSetValueExA(key, name, res, type, data, size);
    if (!name || type != REG_DWORD || !data || size < 4) return ERROR_INVALID_PARAMETER;
    DWORD value;
    memcpy(&value, data, sizeof value);
    char v[16];
    wsprintfA(v, "%lu", value);
    WritePrivateProfileStringA("settings", name, v, g_ini);
    log_debug("settings: %s := %lu", name, value);
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI my_RegCloseKey(HKEY key)
{
    return key == GAME_KEY ? ERROR_SUCCESS : real_RegCloseKey(key);
}

void registry_install_hooks(HMODULE mod, const char *ini)
{
    lstrcpynA(g_ini, ini, MAX_PATH);
    hook_iat(mod, "advapi32.dll", "RegOpenKeyExA", my_RegOpenKeyExA, (void **)&real_RegOpenKeyExA);
    hook_iat(mod, "advapi32.dll", "RegCreateKeyExA", my_RegCreateKeyExA, (void **)&real_RegCreateKeyExA);
    hook_iat(mod, "advapi32.dll", "RegQueryValueExA", my_RegQueryValueExA, (void **)&real_RegQueryValueExA);
    hook_iat(mod, "advapi32.dll", "RegSetValueExA", my_RegSetValueExA, (void **)&real_RegSetValueExA);
    hook_iat(mod, "advapi32.dll", "RegCloseKey", my_RegCloseKey, (void **)&real_RegCloseKey);
}
