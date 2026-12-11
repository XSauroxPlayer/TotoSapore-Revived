/* DirectInput as the game uses it: DirectInputCreateA (version 0x500), the keyboard (FUN_0040b750: c_dfDIKeyboard,
   DISCL_NONEXCLUSIVE | DISCL_FOREGROUND, read with GetDeviceState) and, when chosen in the options, a joystick.
   The system DirectInput does the work.

   Tests (TOTO_TEST_INPUT=1): the keyboard the game reads is scripted, never the real one, so a test running on a
   hidden desktop sends nothing anywhere and the user's typing does not reach it:
   TOTO_TEST_KEYS="4:Esc 6:Return 8:Right+2000 9:Left~Space" (seconds since start : DirectInput key names, ~ joins
   keys pressed together, +ms holds them, default 150 ms). */
#define CINTERFACE
#include "dd.h"
#define DIRECTINPUT_VERSION 0x0500
#include <dinput.h>
#include <stdlib.h>

static const struct { const char *name; BYTE dik; } key_names[] = {
    { "Esc", DIK_ESCAPE }, { "Return", DIK_RETURN }, { "Enter", DIK_RETURN }, { "Space", DIK_SPACE }, { "Tab", DIK_TAB },
    { "Back", DIK_BACK }, { "Shift", DIK_LSHIFT }, { "Ctrl", DIK_LCONTROL }, { "Alt", DIK_LMENU },
    { "Left", DIK_LEFT }, { "Right", DIK_RIGHT }, { "Up", DIK_UP }, { "Down", DIK_DOWN },
    { "F1", DIK_F1 }, { "F2", DIK_F2 }, { "F3", DIK_F3 }, { "F4", DIK_F4 }, { "F5", DIK_F5 }, { "F6", DIK_F6 },
    { "F7", DIK_F7 }, { "F8", DIK_F8 }, { "F9", DIK_F9 }, { "F10", DIK_F10 }, { "F11", DIK_F11 }, { "F12", DIK_F12 },
    { "A", DIK_A }, { "B", DIK_B }, { "C", DIK_C }, { "D", DIK_D }, { "E", DIK_E }, { "F", DIK_F }, { "G", DIK_G },
    { "H", DIK_H }, { "I", DIK_I }, { "J", DIK_J }, { "K", DIK_K }, { "L", DIK_L }, { "M", DIK_M }, { "N", DIK_N },
    { "O", DIK_O }, { "P", DIK_P }, { "Q", DIK_Q }, { "R", DIK_R }, { "S", DIK_S }, { "T", DIK_T }, { "U", DIK_U },
    { "V", DIK_V }, { "W", DIK_W }, { "X", DIK_X }, { "Y", DIK_Y }, { "Z", DIK_Z },
    { "1", DIK_1 }, { "2", DIK_2 }, { "3", DIK_3 }, { "4", DIK_4 }, { "5", DIK_5 }, { "6", DIK_6 }, { "7", DIK_7 },
    { "8", DIK_8 }, { "9", DIK_9 }, { "0", DIK_0 },
};

static BYTE key_code(const char *n)
{
    if (n[0] == '0' && (n[1] == 'x' || n[1] == 'X')) return (BYTE)strtoul(n, NULL, 16);
    for (int i = 0; i < ARRAYSIZE(key_names); i++)
        if (!lstrcmpiA(n, key_names[i].name)) return key_names[i].dik;
    log_line("keys: unknown key name \"%s\"", n);
    return 0;
}

/* ---- tests: scripted keys ---- */

typedef struct { DWORD at, until; BYTE keys[4]; } TestKey;
static TestKey g_test[256];
static int g_ntest = -1;                /* -1: not read yet */

static void load_test_keys(void)
{
    static char buf[4096];
    char *ctx = NULL;
    g_ntest = 0;
    if (!GetEnvironmentVariableA("TOTO_TEST_KEYS", buf, sizeof buf)) return;
    for (char *tok = strtok_s(buf, " ", &ctx); tok && g_ntest < ARRAYSIZE(g_test); tok = strtok_s(NULL, " ", &ctx)) {
        char *colon = strchr(tok, ':');
        if (!colon) continue;
        *colon = 0;
        TestKey *t = &g_test[g_ntest];
        t->at = (DWORD)(atof(tok) * 1000);
        char *what = colon + 1, *plus = strchr(what, '+');
        t->until = t->at + (plus ? (DWORD)atoi(plus + 1) : 150);
        if (plus) *plus = 0;
        int n = 0;
        char *kctx = NULL;
        for (char *k = strtok_s(what, "~", &kctx); k && n < 4; k = strtok_s(NULL, "~", &kctx))
            if ((t->keys[n] = key_code(k)) != 0) n++;
        if (n) g_ntest++;
    }
    log_line("tests: %d scripted keys", g_ntest);
}

BOOL input_test_key(BYTE dik)
{
    if (g_ntest < 0) load_test_keys();
    DWORD now = log_ms();
    for (int i = 0; i < g_ntest; i++)
        if (now >= g_test[i].at && now < g_test[i].until)
            for (int k = 0; k < 4 && g_test[i].keys[k]; k++)
                if (g_test[i].keys[k] == dik) return TRUE;
    return FALSE;
}

/* ---- the keyboard device ---- */

typedef IDirectInputDeviceA Dev;
static Dev *g_keyboard;

static HRESULT (WINAPI *real_CreateDevice)(IDirectInputA *, REFGUID, Dev **, IUnknown *);
static HRESULT (WINAPI *real_GetDeviceState)(Dev *, DWORD, void *);
static HRESULT (WINAPI *real_Acquire)(Dev *);
static HRESULT (WINAPI *real_SetCooperativeLevel)(Dev *, HWND, DWORD);

static void patch_vtbl(void **slot, void *repl, void **orig)
{
    DWORD old;
    if (*slot == repl) return;
    VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old);
    if (!*orig) *orig = *slot;
    *slot = repl;
    VirtualProtect(slot, sizeof *slot, old, &old);
}

static HRESULT WINAPI my_GetDeviceState(Dev *d, DWORD size, void *data)
{
    if (d != g_keyboard || !test_input()) return real_GetDeviceState(d, size, data);
    BYTE *keys = data;
    memset(keys, 0, size);
    for (DWORD i = 0; i < size && i < 256; i++)
        if (input_test_key((BYTE)i)) keys[i] = 0x80;
    return DI_OK;
}

/* tests: the window is never in front, which a foreground device needs */
static HRESULT WINAPI my_Acquire(Dev *d)
{
    HRESULT hr = real_Acquire(d);
    return d == g_keyboard && test_input() ? DI_OK : hr;
}

static HRESULT WINAPI my_SetCooperativeLevel(Dev *d, HWND h, DWORD flags)
{
    if (d == g_keyboard && test_input()) flags = DISCL_NONEXCLUSIVE | DISCL_BACKGROUND;
    return real_SetCooperativeLevel(d, h, flags);
}

static HRESULT WINAPI my_CreateDevice(IDirectInputA *di, REFGUID guid, Dev **out, IUnknown *outer)
{
    HRESULT hr = real_CreateDevice(di, guid, out, outer);
    BOOL keyboard = IsEqualGUID(guid, &GUID_SysKeyboard);
    log_line("DirectInput CreateDevice(%s) => 0x%08lx", keyboard ? "keyboard" : fmt_guid(guid), (unsigned long)hr);
    if (SUCCEEDED(hr) && *out && keyboard) {
        g_keyboard = *out;
        IDirectInputDeviceAVtbl *v = (*out)->lpVtbl;
        patch_vtbl((void **)&v->GetDeviceState, my_GetDeviceState, (void **)&real_GetDeviceState);
        patch_vtbl((void **)&v->Acquire, my_Acquire, (void **)&real_Acquire);
        patch_vtbl((void **)&v->SetCooperativeLevel, my_SetCooperativeLevel, (void **)&real_SetCooperativeLevel);
    }
    return hr;
}

static HRESULT (WINAPI *real_DirectInputCreateA)(HINSTANCE, DWORD, IDirectInputA **, IUnknown *);

static HRESULT WINAPI my_DirectInputCreateA(HINSTANCE inst, DWORD version, IDirectInputA **out, IUnknown *outer)
{
    HRESULT hr = real_DirectInputCreateA(inst, version, out, outer);
    log_line("DirectInputCreateA(0x%lx) => 0x%08lx", version, (unsigned long)hr);
    if (SUCCEEDED(hr) && *out)
        patch_vtbl((void **)&(*out)->lpVtbl->CreateDevice, my_CreateDevice, (void **)&real_CreateDevice);
    return hr;
}

void input_install_hooks(HMODULE mod, const char *ini)
{
    if (test_input()) load_test_keys();
    hook_iat(mod, "dinput.dll", "DirectInputCreateA", my_DirectInputCreateA, (void **)&real_DirectInputCreateA);
}
