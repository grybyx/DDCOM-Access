/* Emulated arcade game (CPS2 in ManaGame.exe): state, announcements, memory logs. */
#include "mod.h"

#define RAMBASE_PTR  0x978cb4   /* u8* base; 68k address A is at base + A (big endian words) */
#define GAMEMGR_PTR  0x96ac68   /* +0x70: active game 0 = Tower of Doom, 1 = Shadow over Mystara */
#define EMU_PTR      0x96ba70   /* +0x14: 4 = arcade game running */
#define WRAM         0xFF0000
#define WRAM_SIZE    0x10000

static u32 g_delta2;
#define A2(x) ((uintptr_t)(x) + g_delta2)

static u8* g_base;
static int g_baseOk;
static u32 g_baseCheckAt;

u8* game_ram(void) {
    u8* b;
    u8** pp = (u8**)A2(RAMBASE_PTR);
    if (!mem_readable(pp, 4)) return 0;
    b = *pp;
    if (!b || (uintptr_t)b < 0x10000) return 0;
    if (b != g_base) {
        g_base = b;
        g_baseOk = mem_readable(b + WRAM, WRAM_SIZE);
        g_baseCheckAt = tick_ms();
        logf_("Spielspeicher: Basis %p, Arbeitsspeicher %s", b, g_baseOk ? "lesbar" : "NICHT lesbar");
    } else g_baseOk = mem_readable(b + WRAM, WRAM_SIZE);   /* the block is freed when the arcade game ends */
    return g_baseOk ? b : 0;
}

static int read_ptr_field(uintptr_t global, int off) {
    u8** pp = (u8**)A2(global);
    u8* o;
    if (!mem_readable(pp, 4)) return -999;
    o = *pp;
    if (!o || !mem_readable(o + off, 4)) return -999;
    return *(int*)(o + off);
}

int game_active_index(void) {
    int v = read_ptr_field(GAMEMGR_PTR, 0x70);
    return (v == 0 || v == 1) ? v : -1;
}
/* the game keeps the video memory in a block of its own */
#define VRAM_PTR 0x978cb0
u8* game_vram(void) {
    u8** pp = (u8**)(uintptr_t)(VRAM_PTR + g_delta2);
    if (!game_ram() || !mem_readable(pp, 4) || !*pp || !mem_readable(*pp + 0x10000, 0x4000)) return 0;
    return *pp;
}
int game_online(void) { return gfx_online(); }
int game_running(void) { return read_ptr_field(EMU_PTR, 0x14) == 4; }

const char* game_name(int idx) { return idx == 0 ? T("game_tod") : idx == 1 ? T("game_som") : "-"; }
static const char* game_tag(int idx) { return idx == 0 ? "tod" : idx == 1 ? "som" : "xx"; }

/* player structures (found in the PC front end code) */
static u32 player_base(int game, int p) { return game == 0 ? 0xFF86C8 + 0x100 * p : 0xFF85DE + 0x200 * p; }
static int player_size(int game) { return game == 0 ? 0x100 : 0x200; }

/* ---------------- memory change log ---------------- */
typedef struct {
    char name[16];
    u32 addr;
    int size;
    u8 prev[0x200];
    u8 first[0x200];
    u16 count[0x200];
    u8 busyWin[0x200];
    u8 hist[0x200][6];
    int valid;
} Region;
static Region g_reg[4];
static int g_nReg;
static u32 g_winStart;
static int g_regGame = -1;
static int g_markers;

static void regions_setup(int game) {
    memset(g_reg, 0, sizeof g_reg);
    g_nReg = 0;
    if (game < 0) return;
    str_cpy(g_reg[0].name, 16, "P1"); g_reg[0].addr = player_base(game, 0); g_reg[0].size = player_size(game);
    str_cpy(g_reg[1].name, 16, "P2"); g_reg[1].addr = player_base(game, 1); g_reg[1].size = player_size(game);
    str_cpy(g_reg[2].name, 16, "G8000"); g_reg[2].addr = 0xFF8000; g_reg[2].size = 0x100;
    g_nReg = 3;
    g_regGame = game;
    g_winStart = tick_ms();
}

static void region_sample(Region* r) {
    u8* b = game_ram();
    int i;
    if (!b || !mem_readable(b + r->addr, r->size)) return;
    if (!r->valid) {
        memcpy(r->prev, b + r->addr, r->size);
        memcpy(r->first, r->prev, r->size);
        r->valid = 1;
        return;
    }
    for (i = 0; i < r->size; i++) {
        u8 v = b[r->addr + i];
        if (v != r->prev[i]) {
            if (r->count[i] < 6) r->hist[i][r->count[i]] = v;
            if (r->count[i] < 65000) r->count[i]++;
            r->prev[i] = v;
        }
    }
}

static void region_flush(Region* r, SB* out) {
    int i, any = 0;
    for (i = 0; i < r->size; i++) {
        int c = r->count[i];
        if (!c) { if (r->busyWin[i]) r->busyWin[i]--; continue; }
        if (c > 12) {
            if (r->busyWin[i] < 250) r->busyWin[i] += 2;
            if (r->busyWin[i] > 6 && (r->busyWin[i] & 7) != 0) { r->count[i] = 0; memcpy(&r->first[i], &r->prev[i], 1); continue; }
        }
        if (!any) { sb_addf(out, " %s", r->name); any = 1; }
        if (c <= 6) {
            int k;
            sb_addf(out, " +%X:%02X", i, r->first[i]);
            for (k = 0; k < c; k++) sb_addf(out, ">%02X", r->hist[i][k]);
        } else sb_addf(out, " +%X:%02X..%02X(%dx)", i, r->first[i], r->prev[i], c);
        r->count[i] = 0;
        r->first[i] = r->prev[i];
    }
}

static void ramlog_tick(int game) {
    int i;
    if (game != g_regGame) regions_setup(game);
    for (i = 0; i < g_nReg; i++) region_sample(&g_reg[i]);
    if (tick_ms() - g_winStart >= 1000) {
        SB sb;
        sb_init(&sb);
        for (i = 0; i < g_nReg; i++) region_flush(&g_reg[i], &sb);
        if (sb.len) proto("ram", "%s%s", game_tag(game), sb.p);
        sb_free(&sb);
        g_winStart = tick_ms();
    }
}

static void hexdump(SB* sb, u32 addr, int size) {
    u8* b = game_ram();
    int i, j;
    if (!b || !mem_readable(b + addr, size)) return;
    for (i = 0; i < size; i += 16) {
        sb_addf(sb, "  %06X:", addr + i);
        for (j = 0; j < 16 && i + j < size; j++) sb_addf(sb, " %02X", b[addr + i + j]);
        sb_add(sb, "\r\n");
    }
}

/* ---------------- state and announcements ---------------- */
static int g_lastGame = -2;
static int g_lastRun = -1;
static u32 g_lastCheck;
static int g_announced;
static u32 g_firstTick;
static u32 g_switchAt;
static int g_ramOff, g_arcOff, g_arcFaults;

static void ramlog_thunk(void* p) { ramlog_tick(*(int*)p); }
static void arcade_thunk(void* p) { arcade_tick(*(int*)p); }
static void status_thunk(void* p) { arcade_status(*(int*)p); }
static void surround_thunk(void* p) { arcade_surround(*(int*)p); }
static void marker_thunk(void* p) { arcade_marker((SB*)p); }

void game_switched(int idx) {
    if (idx < 0 || idx == g_lastGame) return;
    g_lastGame = idx;
    g_switchAt = tick_ms();
    tone_game_switch();
    if (S.GameAnnouncements) sp_sayf(1, T("game_selected"), game_name(idx));
}

void game_tick(void) {
    u32 now = tick_ms();
    int game, run;
    if (!g_firstTick) { g_firstTick = now; g_delta2 = (u32)((uintptr_t)GetModuleHandleW(0) - 0x400000); }
    if (!g_announced && now - g_firstTick > 1500 && sp_ok()) {
        g_announced = 1;
        sp_sayf(0, T("start"), MOD_VERSION);
    }
    run = game_running();
    if (now - g_lastCheck >= 200 || run != g_lastRun) {
        g_lastCheck = now;
        game = game_active_index();
        if (g_switchAt && (game == g_lastGame || now - g_switchAt > 12000)) g_switchAt = 0;
        if (game != g_lastGame && !g_switchAt) {   /* the real change follows some seconds after the key */
            if (g_lastGame != -2 && game >= 0) game_switched(game);
            logf_("Aktives Spiel: %d", game);
            g_lastGame = game;
        }
        if (run != g_lastRun) {
            if (g_lastRun != -1) {
                if (run && S.GameAnnouncements) sp_sayf(0, T("game_started"), game_name(game));
                if (!run && S.GameAnnouncements) sp_say(T("game_ended"));
                proto("ram", "=== Arcade-Spiel %s: %s ===", run ? "startet" : "endet", game_tag(game));
                proto("arcade", "=== Arcade-Spiel %s: %s ===", run ? "startet" : "endet", game_tag(game));
            }
            logf_("Arcade-Spiel laeuft: %d", run);
            g_lastRun = run;
            g_ramOff = g_arcOff = g_arcFaults = 0;
            g_base = 0;
            regions_setup(-1);
            g_regGame = -1;
            arcade_reset();
        }
    }
    game = game_active_index();
    if (run != 1 || game < 0) return;
    if (S.RamLog && !g_ramOff && !guarded(ramlog_thunk, &game)) { g_ramOff = 1; logf_("RAM-Protokoll nach Fehler abgeschaltet"); }
    if (!g_arcOff && !guarded(arcade_thunk, &game)) {
        logf_("Fehler beim Lesen des Arcade-Spiels abgefangen");
        arcade_reset();
        if (++g_arcFaults >= 5) { g_arcOff = 1; logf_("Arcade-Lesen abgeschaltet"); sp_queue(T("arcade_off")); }
    }
}

void game_status(void) {
    int game = game_active_index();
    if (game < 0) { sp_say(T("status_none")); return; }
    if (!game_running()) { sp_sayf(1, T("status_menu"), game_name(game)); return; }
    if (!guarded(status_thunk, &game)) sp_sayf(1, T("status_game"), game_name(game));
}
void game_surround(void) {
    int game = game_active_index();
    if (game < 0 || !game_running()) { sp_say(T("status_noarcade")); return; }
    if (!guarded(surround_thunk, &game)) sp_sayf(1, T("status_game"), game_name(game));
}

void game_marker(void) {
    SB sb;
    int game = game_active_index();
    g_markers++;
    tone_marker();
    sp_sayf(1, T("marker"), g_markers);
    sb_init(&sb);
    sb_addf(&sb, "=== Markierung %d (Spiel %s, laeuft %d) ===\r\n", g_markers, game_tag(game), game_running());
    if (game >= 0 && game_running() && game_ram()) {
        guarded(marker_thunk, &sb);
        sb_add(&sb, " P1:\r\n"); hexdump(&sb, player_base(game, 0), player_size(game));
        sb_add(&sb, " G8000:\r\n"); hexdump(&sb, 0xFF8000, 0x100);
    }
    proto_raw("arcade", sb.p, sb.len);
    sb_free(&sb);
    if (S.VerboseLog && g_markers <= 12) game_dump_gfx();
}

/* video memory (text and tile layers) into a file, for the development */
void game_dump_gfx(void) {
    int game = game_active_index();
    u8* v = game_running() ? game_vram() : 0;
    SYSTEMTIME t;
    char rel[96];
    WCHAR p[PATHMAX];
    HANDLE h;
    DWORD w;
    if (!v || game < 0 || !mem_readable(v, 0x30000)) { logf_("Grafikspeicher nicht lesbar"); return; }
    GetLocalTime(&t);
    fmt(rel, sizeof rel, "Protokolle\\gfx_%04d-%02d-%02d_%02d%02d%02d_%s.bin", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, game_tag(game));
    path_mod(p, rel);
    h = CreateFileW(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    WriteFile(h, v, 0x30000, &w, 0);
    CloseHandle(h);
    proto("ram", "=== Grafikspeicher %s ===", rel);
}
void game_dump(void) {
    int game = game_active_index();
    u8* b = game_running() ? game_ram() : 0;
    if (b && game >= 0) {
        SYSTEMTIME t;
        char rel[96];
        WCHAR p[PATHMAX];
        HANDLE h;
        GetLocalTime(&t);
        fmt(rel, sizeof rel, "Protokolle\\ram_%04d-%02d-%02d_%02d%02d%02d_%s.bin", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, game_tag(game));
        path_mod(p, rel);
        h = CreateFileW(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD w;
            WriteFile(h, b + WRAM, WRAM_SIZE, &w, 0);
            CloseHandle(h);
        }
        /* CPS graphics RAM (text and tile layers) and CPS-A/B registers, for later text reading */
        game_dump_gfx();
        if (mem_readable(b + 0x800100, 0x80)) {
            SB sb; sb_init(&sb);
            sb_add(&sb, "CPS-A/B Register 800100:\r\n");
            hexdump(&sb, 0x800100, 0x80);
            proto("ram", "%s", sb.p);
            sb_free(&sb);
        }
        proto("ram", "=== Speicherabbild %s ===", rel);
        sp_say(T("dumped"));
    } else sp_say(T("dump_none"));
}
