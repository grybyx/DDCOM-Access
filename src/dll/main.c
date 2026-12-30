/* DDAccess: entry point, xinput1_3 proxy, IAT hooks, main tick, input. */
#include "mod.h"

WCHAR g_gameDir[PATHMAX];
WCHAR g_modDir[PATHMAX];
static WCHAR g_installDir[PATHMAX];
HWND g_gameWnd;
DWORD g_mainTid;
int g_blockGameInput;
int g_quitting;
static u32 g_closeAt;
int g_flashTidKnown;
DWORD g_flashTid;
Input IN;

static HMODULE g_self;
static HMODULE g_realXInput;
XInputGetState_t real_XInputGetState;
typedef DWORD (WINAPI *XInputSetState_t)(DWORD, void*);
typedef DWORD (WINAPI *XInputGetCapabilities_t)(DWORD, DWORD, void*);
typedef void (WINAPI *XInputEnable_t)(BOOL);
typedef DWORD (WINAPI *XInputGetDSound_t)(DWORD, void*, void*);
typedef DWORD (WINAPI *XInputGetBattery_t)(DWORD, BYTE, void*);
typedef DWORD (WINAPI *XInputGetKeystroke_t)(DWORD, DWORD, void*);
typedef DWORD (WINAPI *XInputWaitGuide_t)(DWORD, DWORD, void*);
typedef DWORD (WINAPI *XInputOne_t)(DWORD);
static XInputSetState_t real_XInputSetState;
static XInputGetCapabilities_t real_XInputGetCapabilities;
static XInputEnable_t real_XInputEnable;
static XInputGetDSound_t real_XInputGetDSound;
static XInputGetBattery_t real_XInputGetBattery;
static XInputGetKeystroke_t real_XInputGetKeystroke;
static XInputGetState_t real_XInputGetStateEx;
static XInputWaitGuide_t real_XInput101;
static XInputOne_t real_XInput102, real_XInput103;

#define ERROR_DEVICE_NOT_CONNECTED 1167

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */
int patch_bytes(void* addr, const void* data, int n) {
    DWORD old;
    if (!VirtualProtect(addr, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(addr, data, n);
    VirtualProtect(addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), addr, n);
    return 1;
}

int mem_readable(const void* p, int n) {
    const u8* a = (const u8*)p;
    const u8* end = a + n;
    if (!p || (uintptr_t)p < 0x10000) return 0;
    while (a < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery(a, &mbi, sizeof mbi)) return 0;
        if (mbi.State != MEM_COMMIT) return 0;
        if (mbi.Protect & 0x101) return 0;            /* PAGE_NOACCESS | PAGE_GUARD */
        if (!(mbi.Protect & 0xEE)) return 0;           /* any readable */
        a = (const u8*)mbi.BaseAddress + mbi.RegionSize;
    }
    return 1;
}

void open_url(const char* url) {
    WCHAR w[512];
    utf8_to_w(url, w, 512);
    ShellExecuteW(0, (const WCHAR*)L"open", w, 0, 0, SW_SHOWNORMAL);
}

static int dir_exists(const WCHAR* p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static int dir_writable(const WCHAR* dir) {
    WCHAR t[PATHMAX];
    wstr_cpy(t, PATHMAX, dir);
    wstr_cat_a(t, PATHMAX, "_schreibtest.tmp");
    HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(h);
    DeleteFileW(t);
    return 1;
}

void paths_init(HMODULE self) {
    WCHAR p[PATHMAX];
    int n, i;
    GetModuleFileNameW(0, p, PATHMAX);
    n = wstr_len(p);
    for (i = n - 1; i >= 0; i--) if (p[i] == '\\' || p[i] == '/') { p[i + 1] = 0; break; }
    wstr_cpy(g_gameDir, PATHMAX, p);
    wstr_cpy(g_installDir, PATHMAX, p);
    wstr_cat_a(g_installDir, PATHMAX, MOD_NAME "\\");
    CreateDirectoryW(g_installDir, 0);
    if (dir_exists(g_installDir) && dir_writable(g_installDir)) {
        wstr_cpy(g_modDir, PATHMAX, g_installDir);
    } else {
        WCHAR la[PATHMAX];
        if (GetEnvironmentVariableW((const WCHAR*)L"LOCALAPPDATA", la, PATHMAX)) {
            wstr_cpy(g_modDir, PATHMAX, la);
            wstr_cat_a(g_modDir, PATHMAX, "\\" MOD_NAME "\\");
            CreateDirectoryW(g_modDir, 0);
        } else wstr_cpy(g_modDir, PATHMAX, g_installDir);
    }
    (void)self;
}
void path_mod(WCHAR* out, const char* rel) {
    wstr_cpy(out, PATHMAX, g_modDir);
    WCHAR w[PATHMAX];
    utf8_to_w(rel, w, PATHMAX);
    wstr_cat(out, PATHMAX, w);
}
const WCHAR* install_dir(void) { return g_installDir; }

/* ------------------------------------------------------------------ */
/* real xinput                                                         */
/* ------------------------------------------------------------------ */
static void load_real_xinput(void) {
    static const char* names[] = { "xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll" };
    WCHAR p[PATHMAX];
    int i;
    for (i = 0; i < 3 && !g_realXInput; i++) {
        UINT n = GetSystemDirectoryW(p, PATHMAX);
        if (!n) continue;
        wstr_cat_a(p, PATHMAX, "\\");
        wstr_cat_a(p, PATHMAX, names[i]);
        g_realXInput = LoadLibraryW(p);
    }
    if (!g_realXInput) return;
    real_XInputGetState = (XInputGetState_t)GetProcAddress(g_realXInput, "XInputGetState");
    real_XInputSetState = (XInputSetState_t)GetProcAddress(g_realXInput, "XInputSetState");
    real_XInputGetCapabilities = (XInputGetCapabilities_t)GetProcAddress(g_realXInput, "XInputGetCapabilities");
    real_XInputEnable = (XInputEnable_t)GetProcAddress(g_realXInput, "XInputEnable");
    real_XInputGetDSound = (XInputGetDSound_t)GetProcAddress(g_realXInput, "XInputGetDSoundAudioDeviceGuids");
    real_XInputGetBattery = (XInputGetBattery_t)GetProcAddress(g_realXInput, "XInputGetBatteryInformation");
    real_XInputGetKeystroke = (XInputGetKeystroke_t)GetProcAddress(g_realXInput, "XInputGetKeystroke");
    real_XInputGetStateEx = (XInputGetState_t)GetProcAddress(g_realXInput, (const char*)(uintptr_t)100);
    real_XInput101 = (XInputWaitGuide_t)GetProcAddress(g_realXInput, (const char*)(uintptr_t)101);
    real_XInput102 = (XInputOne_t)GetProcAddress(g_realXInput, (const char*)(uintptr_t)102);
    real_XInput103 = (XInputOne_t)GetProcAddress(g_realXInput, (const char*)(uintptr_t)103);
}

static void main_tick(void);

/* what the game may see: nothing while a mod window is open, never the stick clicks used by the mod */
static void hide_pad(XINPUT_STATE* st) {
    if (g_blockGameInput) { memset(&st->Gamepad, 0, sizeof st->Gamepad); return; }
    if (S.PadL3) st->Gamepad.wButtons &= (u16)~XI_LTHUMB;
    if (S.PadR3 || S.PadMenu) st->Gamepad.wButtons &= (u16)~XI_RTHUMB;
}

DWORD WINAPI Proxy_XInputGetState(DWORD i, XINPUT_STATE* st) {
    DWORD r;
    if (!real_XInputGetState) return ERROR_DEVICE_NOT_CONNECTED;
    r = real_XInputGetState(i, st);
    if (r == 0 && st) hide_pad(st);
    if (g_mainTid && GetCurrentThreadId() == g_mainTid) main_tick();
    return r;
}
DWORD WINAPI Proxy_XInputSetState(DWORD i, void* v) { return real_XInputSetState ? real_XInputSetState(i, v) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI Proxy_XInputGetCapabilities(DWORD i, DWORD f, void* c) { return real_XInputGetCapabilities ? real_XInputGetCapabilities(i, f, c) : ERROR_DEVICE_NOT_CONNECTED; }
void WINAPI Proxy_XInputEnable(BOOL e) { if (real_XInputEnable) real_XInputEnable(e); }
DWORD WINAPI Proxy_XInputGetDSoundAudioDeviceGuids(DWORD i, void* a, void* b) { return real_XInputGetDSound ? real_XInputGetDSound(i, a, b) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI Proxy_XInputGetBatteryInformation(DWORD i, BYTE t, void* b) { return real_XInputGetBattery ? real_XInputGetBattery(i, t, b) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI Proxy_XInputGetKeystroke(DWORD i, DWORD r, void* k) { return real_XInputGetKeystroke ? real_XInputGetKeystroke(i, r, k) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI Proxy_XInputGetStateEx(DWORD i, XINPUT_STATE* st) {
    DWORD r;
    if (!real_XInputGetStateEx) return Proxy_XInputGetState(i, st);
    r = real_XInputGetStateEx(i, st);
    if (r == 0 && st) hide_pad(st);
    return r;
}
DWORD WINAPI Proxy_XInput101(DWORD i, DWORD f, void* p) { return real_XInput101 ? real_XInput101(i, f, p) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI Proxy_XInput102(DWORD i) { return real_XInput102 ? real_XInput102(i) : ERROR_DEVICE_NOT_CONNECTED; }
DWORD WINAPI Proxy_XInput103(DWORD i) { return real_XInput103 ? real_XInput103(i) : ERROR_DEVICE_NOT_CONNECTED; }

/* ------------------------------------------------------------------ */
/* IAT hooks in the game exe                                           */
/* ------------------------------------------------------------------ */
static void** find_iat(HMODULE mod, const char* dll, const char* func) {
    u8* base = (u8*)mod;
    u32 pe = *(u32*)(base + 0x3c);
    u32 impRva = *(u32*)(base + pe + 0x80);
    u32* d;
    if (!impRva) return 0;
    for (d = (u32*)(base + impRva); d[3]; d += 5) {
        const char* name = (const char*)(base + d[3]);
        u32* oft = (u32*)(base + (d[0] ? d[0] : d[4]));
        void** ft = (void**)(base + d[4]);
        int i;
        if (!str_ieq(name, dll)) continue;
        for (i = 0; oft[i]; i++) {
            if (oft[i] & 0x80000000) continue;
            if (str_eq((const char*)(base + oft[i] + 2), func)) return &ft[i];
        }
    }
    return 0;
}
static int hook_iat(const char* dll, const char* func, void* fn, void** orig) {
    void** slot = find_iat(GetModuleHandleW(0), dll, func);
    void* v = fn;
    if (!slot) return 0;
    if (*slot == fn) return 1;
    if (orig && !*orig) *orig = *slot;
    return patch_bytes(slot, &v, 4);
}

typedef BOOL (WINAPI *PeekMessageW_t)(MSG*, HWND, UINT, UINT, UINT);
typedef HWND (WINAPI *CreateWindowExW_t)(DWORD, const WCHAR*, const WCHAR*, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void*);
static PeekMessageW_t orig_PeekMessageW;
static CreateWindowExW_t orig_CreateWindowExW;
static WNDPROC orig_WndProc;
static int g_earlyDone;
static int g_lateDone;
static int g_codeHooksDone;

static int is_mod_key(WPARAM vk) {
    switch (vk) {
    case 0x71: case 0x72: case 0x73: case 0x77: case 0x74: case 0x75: case 0x76: case 0x78: case 0x79: case 0x7A: case 0x7B:
        return 1;   /* F2 F3 F5 F6 F7 F9 F10 F11 F12 */
    }
    return 0;
}

static LRESULT CALLBACK hk_WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CLOSE || (m == WM_SYSCOMMAND && (w & 0xFFF0) == SC_CLOSE)) { g_quitting = 1; g_closeAt = tick_ms(); }
    if (m == WM_SYSKEYDOWN && w == 0x73) return CallWindowProcW(orig_WndProc, h, m, w, l);   /* Alt+F4 always reaches the game */
    if (m == WM_KEYDOWN || m == WM_KEYUP || m == WM_SYSKEYDOWN || m == WM_SYSKEYUP || m == WM_CHAR || m == WM_SYSCHAR) {
        if (g_blockGameInput) return 0;
        if ((m == WM_KEYDOWN || m == WM_KEYUP || m == WM_SYSKEYDOWN || m == WM_SYSKEYUP) && is_mod_key(w)) return 0;
    }
    return CallWindowProcW(orig_WndProc, h, m, w, l);
}

static void early_start(void) {
    if (g_earlyDone) return;
    g_earlyDone = 1;
    sp_start();
    sp_apply_settings();
}

static BOOL WINAPI hk_PeekMessageW(MSG* m, HWND h, UINT a, UINT b, UINT r) {
    BOOL res = orig_PeekMessageW(m, h, a, b, r);
    if (g_mainTid && GetCurrentThreadId() == g_mainTid) main_tick();
    return res;
}

static HWND WINAPI hk_CreateWindowExW(DWORD ex, const WCHAR* cls, const WCHAR* title, DWORD style, int x, int y, int w, int hh, HWND parent, HMENU menu, HINSTANCE inst, void* param) {
    HWND r;
    if (!parent && !g_gameWnd) {
        early_start();
        if (menu_needed_at_start()) {
            logf_("Erststart-Menue vor dem Spielfenster");
            menu_first_start_window();
            g_blockGameInput = 2;
        }
    }
    r = orig_CreateWindowExW(ex, cls, title, style, x, y, w, hh, parent, menu, inst, param);
    if (r && !parent && !g_gameWnd) {
        g_gameWnd = r;
        g_mainTid = GetCurrentThreadId();
        orig_WndProc = (WNDPROC)(intptr_t)SetWindowLongW(r, GWL_WNDPROC, (LONG)(intptr_t)hk_WndProc);
        logf_("Spielfenster %p, Thread %u", r, g_mainTid);
    }
    return r;
}

/* ------------------------------------------------------------------ */
/* input                                                               */
/* ------------------------------------------------------------------ */
static const u8 g_keys[] = { 0x08, 0x09, 0x0D, 0x10, 0x11, 0x12, 0x1B, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B };
static u32 g_padScanAt;

int game_foreground(void) {
    DWORD pid = 0;
    HWND f = GetForegroundWindow();
    if (!f) return 0;
    GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}

void input_poll(int allowKeyboard) {
    int i;
    memcpy(IN.prev, IN.down, sizeof IN.down);
    for (i = 0; i < (int)sizeof g_keys; i++) {
        int vk = g_keys[i];
        IN.down[vk] = allowKeyboard ? ((GetAsyncKeyState(vk) & 0x8000) != 0) : 0;
    }
    IN.pbtn = IN.btn; IN.plx = IN.lx; IN.ply = IN.ly;
    IN.btn = 0; IN.lx = IN.ly = 0; IN.lt = IN.rt = 0;
    if (!real_XInputGetState) return;
    {
        XINPUT_STATE st;
        u32 now = tick_ms();
        if (IN.pad < 0 || now - g_padScanAt > 3000) {
            int found = -1;
            if (IN.pad >= 0) { memset(&st, 0, sizeof st); if (real_XInputGetState(IN.pad, &st) == 0) found = IN.pad; }
            if (found < 0 && now - g_padScanAt > 3000) {
                for (i = 0; i < 4; i++) { memset(&st, 0, sizeof st); if (real_XInputGetState(i, &st) == 0) { found = i; break; } }
                g_padScanAt = now;
                if (found != IN.pad) logf_("Controller: %d", found);
            }
            IN.pad = found;
        }
        if (IN.pad >= 0) {
            memset(&st, 0, sizeof st);
            if (real_XInputGetState(IN.pad, &st) == 0) {
                if (allowKeyboard || game_foreground()) {
                    IN.btn = st.Gamepad.wButtons;
                    IN.lx = st.Gamepad.sThumbLX; IN.ly = st.Gamepad.sThumbLY;
                    IN.lt = st.Gamepad.bLeftTrigger; IN.rt = st.Gamepad.bRightTrigger;
                }
            } else IN.pad = -1;
        }
    }
}
int key_down(int vk) { return IN.down[vk & 255]; }
int key_pressed(int vk) { return IN.down[vk & 255] && !IN.prev[vk & 255]; }
int pad_down(u16 b) { return (IN.btn & b) != 0; }
int pad_pressed(u16 b) { return (IN.btn & b) && !(IN.pbtn & b); }

static u8 g_letters[256];
int any_input(void) {
    int i, hit = 0, fg = game_foreground();
    for (i = 0x30; i <= 0x5A; i++) { u8 d = fg && (GetAsyncKeyState(i) & 0x8000) != 0; if (d && !g_letters[i]) hit = 1; g_letters[i] = d; }
    for (i = 0; i < (int)sizeof g_keys; i++) if (g_keys[i] != 0x10 && key_pressed(g_keys[i])) hit = 1;
    if (IN.btn & ~IN.pbtn) hit = 1;
    return hit;
}
int all_released(void) {
    int i;
    any_input();
    for (i = 0; i < (int)sizeof g_keys; i++) if (IN.down[g_keys[i]]) return 0;
    for (i = 0x30; i <= 0x5A; i++) if (g_letters[i]) return 0;
    return IN.btn == 0;
}

/* ------------------------------------------------------------------ */
/* leaving the game, holding the game                                  */
/* ------------------------------------------------------------------ */
static DWORD WINAPI quit_thread(void* p) {
    (void)p;
    Sleep(5000);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
void quit_game(const char* why) {
    static int asked;
    logf_("Spiel beenden: %s", why);
    g_quitting = 1;
    if (asked) return;
    asked = 1;
    sp_stop();
    if (!g_gameWnd) { sp_shutdown(); Sleep(300); TerminateProcess(GetCurrentProcess(), 0); return; }
    PostMessageW(g_gameWnd, WM_CLOSE, 0, 0);
    CreateThread(0, 0, quit_thread, 0, 0, 0);   /* if the game does not react */
}
static void check_alt_f4(void) { if (key_down(0x12) && key_pressed(0x73)) quit_game("Alt+F4"); }

void modal_run(int (*step)(void)) {
    MSG m;
    u32 start = tick_ms();
    int f0 = arcade_frame();
    g_blockGameInput = 1;
    for (;;) {
        while (orig_PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) {
            if (m.message == 0x12) { g_quitting = 1; PostQuitMessage((int)m.wParam); break; }   /* WM_QUIT */
            TranslateMessage(&m); DispatchMessageW(&m);
        }
        if (g_quitting) break;
        sp_poll();
        lang_tick();
        input_poll(game_foreground());
        check_alt_f4();
        if (g_quitting || !step()) break;
        Sleep(10);
    }
    logf_("Spiel angehalten fuer %u ms, Bildzaehler %d -> %d", tick_ms() - start, f0, arcade_frame());
    g_blockGameInput = 2;   /* released by the main tick once all buttons are up */
}

/* ------------------------------------------------------------------ */
/* hotkeys and tick                                                    */
/* ------------------------------------------------------------------ */
static void pad_action(int a) {
    if (a == 1) game_status(); else if (a == 2) game_surround(); else if (a == 3) sp_repeat(); else if (a == 4) sp_stop();
}
static void controls_key(void) {
    SB b;
    sb_init(&b);
    controls_text(&b);
    sb_addf(&b, " %s", T("ct_keys"));
    sp_say(b.p);
    sb_free(&b);
}
static void hotkeys(void) {
    int shift = key_down(0x10);
    if (key_pressed(0x11)) { sp_stop(); tone_test_stop(); }   /* Ctrl stops speech */
    if (key_pressed(0x79)) sp_stop();            /* F10 */
    if (key_pressed(0x78)) sp_repeat();          /* F9 */
    if (key_pressed(0x76)) {                     /* F7 */
        S.Rate += shift ? -1 : 1;
        if (S.Rate > 10) S.Rate = 10;
        if (S.Rate < -10) S.Rate = -10;
        sp_apply_settings();
        sp_sayf(1, "%s %d", T("rate"), S.Rate);
        settings_save();
    }
    if (key_pressed(0x7A)) { menu_open(0); return; }   /* F11 */
    if (key_pressed(0x74)) game_status();        /* F5 */
    if (key_pressed(0x77)) game_surround();      /* F8 */
    if (key_pressed(0x73) && !key_down(0x12)) controls_key();   /* F4 */
    if (key_pressed(0x75)) { if (tone_test_running()) { tone_test_stop(); sp_stop(); } else tone_test_start(); }   /* F6 */
    if (key_pressed(0x71)) gfx_read_again();     /* F2 */
    if (key_pressed(0x72)) { if (game_running() && !gfx_paused()) arcade_repeat_dialog(); else gfx_repeat_selection(); } /* F3 */
    if (key_pressed(0x7B)) {                     /* F12 */
        if (key_down(0x11)) { game_dump(); gfx_dump_all(); }
        else game_marker();
    }
    if (S.PadMenu && pad_down(XI_BACK) && pad_pressed(XI_RTHUMB)) { menu_open(0); return; }
    if (pad_pressed(XI_LTHUMB)) pad_action(S.PadL3);
    if (pad_pressed(XI_RTHUMB)) pad_action(S.PadR3);
}

static int g_inTick;
static u32 g_lastTick;

static void late_init(void) {
    if (!g_codeHooksDone) g_codeHooksDone = gfx_install_code_hooks();
    if (g_codeHooksDone) g_lateDone = 1;
}

static void main_tick(void) {
    u32 now;
    if (g_inTick) return;
    now = tick_ms();
    if (now - g_lastTick < 8) return;
    g_inTick = 1;
    g_lastTick = now;
    if (!g_lateDone) late_init();
    sp_poll();
    lang_tick();
    loc_tick();
    input_poll(game_foreground());
    check_alt_f4();
    if (g_quitting && g_closeAt && now - g_closeAt > 3000) { g_quitting = 0; g_closeAt = 0; }   /* the game stayed open (question refused) */
    if (g_blockGameInput == 2) {
        int i, any = IN.btn != 0;
        for (i = 0; i < (int)sizeof g_keys; i++) if (IN.down[g_keys[i]]) any = 1;
        if (!any) g_blockGameInput = 0;
    }
    tone_test_tick();
    if (!g_quitting) hotkeys();
    gfx_tick();
    game_tick();
    if (controls_needed() && !g_quitting) controls_run(0);
    g_inTick = 0;
}

/* ------------------------------------------------------------------ */
/* DllMain                                                             */
/* ------------------------------------------------------------------ */
BOOL WINAPI DllMain(HMODULE h, DWORD reason, void* res) {
    (void)res;
    if (reason == 1) {
        g_self = h;
        DisableThreadLibraryCalls(h);
        IN.pad = -1;
        load_real_xinput();
        paths_init(h);
        settings_load();
        log_init();
        guard_install(h);
        logf_("%s %s geladen. xinput: %s", MOD_NAME, MOD_VERSION, g_realXInput ? "ok" : "FEHLT");
        if (!hook_iat("USER32.dll", "PeekMessageW", (void*)hk_PeekMessageW, (void**)&orig_PeekMessageW)) logf_("Hook PeekMessageW fehlgeschlagen");
        if (!hook_iat("USER32.dll", "CreateWindowExW", (void*)hk_CreateWindowExW, (void**)&orig_CreateWindowExW)) logf_("Hook CreateWindowExW fehlgeschlagen");
        if (!orig_PeekMessageW) orig_PeekMessageW = PeekMessageW;
        if (!orig_CreateWindowExW) orig_CreateWindowExW = CreateWindowExW;
        gfx_install_vtable_hooks();
    } else if (reason == 0) {
        sp_shutdown();
    }
    return TRUE;
}
