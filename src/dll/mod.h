/* DDAccess - accessibility mod for Dungeons & Dragons: Chronicles of Mystara (Steam, PC). */
#pragma once
#include "rt.h"

#define MOD_NAME "DDAccess"
#define MOD_VERSION "0.2.3"
#define MENU_VERSION 2

#define THISCALL __attribute__((thiscall))

/* ---------- paths ---------- */
#define PATHMAX 520
extern WCHAR g_gameDir[PATHMAX];   /* folder of ManaGame.exe, with trailing backslash */
extern WCHAR g_modDir[PATHMAX];    /* data folder of the mod, with trailing backslash */
void paths_init(HMODULE self);
void path_mod(WCHAR* out, const char* rel);   /* g_modDir + rel */

/* ---------- logging ---------- */
void log_init(void);
void logf_(const char* f, ...);
void logv(const char* f, ...);                 /* only with VerboseLog */
void proto(const char* name, const char* f, ...);   /* Protokolle/<name>_<date>.txt */
void proto_raw(const char* name, const char* text, int len);
void time_stamp(char* out, int cap);           /* hh:mm:ss.mmm */

/* ---------- settings ---------- */
typedef struct {
    int MenuVersion;
    int FirstStartDone;
    int ReadMenus;
    int ReadDescriptions;
    int ReadPopups;
    int ReadNotifications;
    int GameAnnouncements;
    int RamLog;
    int DuckSpeech;
    int DuckTones;
    int DuckLevel;
    int ModLang;          /* 0 auto, 1 de, 2 en */
    char VoiceDe[160];
    char VoiceEn[160];
    int Rate;             /* -10..10 */
    int Volume;           /* 0..100 */
    int ToneVolume;       /* 0..100 */
    int PadL3, PadR3;     /* 0 nothing, 1 status, 2 surroundings, 3 repeat, 4 stop speech */
    int PadMenu;          /* View + R3 opens the mod menu */
    int VerboseLog;
    int MenuEveryStart;
    /* arcade games */
    int ReadDialogs, ReadPickups, ReadInventory;
    int EnemyTone, BossTone, EnemyNames, EnemyDefeated, AreaClear, BossHealth, ShotWarning;
    int ItemTone, ItemHints, WallTone;
    int HealthTone, HealthSay, LowHealth;   /* HealthSay: 0 off, 1 at 75/50/25 percent, 2 after every loss */
    int LineTol;                            /* line width in pixels, 12 = normal */
    int PlayerNo;                           /* 0 automatic, 1..4 */
    int VolEnemy, VolBoss, VolItems, VolHealth, VolEdge;   /* percent */
    int EaseHealth, EaseSilver, EaseTime;
    int ControlsMode, ControlsShown;        /* 0 off, 1 first time, 2 every start */
    int Output;                             /* 0 SAPI, 1 OneCore, 2 screen reader */
    char VoiceDeOC[160];
    char VoiceEnOC[160];
} Settings;
extern Settings S;
void settings_defaults(Settings* s);
void settings_load(void);
void settings_save(void);

/* ---------- language ---------- */
enum { L_DE = 0, L_EN = 1 };
int mod_lang(void);           /* resolved mod language */
int game_lang_index(void);    /* 0 en 1 fr 2 it 3 de 4 es, -1 unknown */
const char* game_lang_suffix(void);  /* en fr it ge sp */
const char* T(const char* key);      /* text in mod language */
void lang_tick(void);
void fmt_num1(char* out, int cap, double v);   /* "2,5" or "2.5" */

/* ---------- speech ---------- */
void sp_start(void);
void sp_shutdown(void);
void sp_say(const char* utf8);        /* interrupt */
void sp_queue(const char* utf8);      /* append */
void sp_sayf(int interrupt, const char* f, ...);
void sp_stop(void);
void sp_repeat(void);
void sp_tone(int freq, int ms, int pan, int vol, int wave, int endfreq, int delay);
void sp_apply_settings(void);
void sp_poll(void);
int  sp_speaking(void);
int  sp_ok(void);
int  sp_ready(void);
void sp_request_loc(const char* suffix);
int  sp_loc_ready(const char* suffix);
int  sp_reader(void);                 /* 1 = the screen reader speaks */
const char* sp_last(void);
enum { W_SINE = 0, W_TRI = 1, W_SQUARE = 2, W_NOISE = 3, W_SAW = 4, W_BELL = 5 };

/* tones with fixed meaning */
void tone_click(void);
void tone_open(void);
void tone_close(void);
void tone_marker(void);
void tone_game_switch(void);
int  tone_count(void);
const char* tone_name(int i);         /* text key */
void tone_play(int i);
enum { TN_FOE_OFF, TN_FOE_LINE, TN_FOE_REACH, TN_FOE_RANGED, TN_BOSS, TN_DEAD, TN_CLEAR, TN_SHOT, TN_ITEM, TN_BOX, TN_PICK, TN_HURT, TN_HEAL, TN_HEART,
       TN_WALL, TN_CHOICE, TN_CLICK, TN_OPEN, TN_MARK, TN_SWITCH, TN_COUNT };
void tone_test_start(void);
int  tone_test_running(void);
void tone_test_stop(void);
void tone_test_tick(void);

/* ---------- voices ---------- */
typedef struct { char name[160]; int lang; } VoiceInfo;
int voices_load(VoiceInfo* out, int max, int oneCore);

/* ---------- input ---------- */
typedef struct {
    u8 down[256], prev[256];
    int pad;              /* controller index or -1 */
    u16 btn, pbtn;
    short lx, ly, plx, ply;
    u8 lt, rt;
} Input;
extern Input IN;
int key_pressed(int vk);
int key_down(int vk);
int pad_pressed(u16 b);
int pad_down(u16 b);
void input_poll(int allowKeyboard);
int any_input(void);          /* any key or button newly pressed (all letters too) */
int all_released(void);
int game_foreground(void);
void modal_run(int (*step)(void));   /* holds the game while step() returns 1 */
void quit_game(const char* why);
extern int g_quitting;
extern HWND g_gameWnd;
extern int g_blockGameInput;
typedef DWORD (WINAPI *XInputGetState_t)(DWORD, XINPUT_STATE*);
extern XInputGetState_t real_XInputGetState;

/* ---------- mod menu ---------- */
void menu_open(int firstStart);
int  menu_is_open(void);
void menu_first_start_window(void);
int  menu_needed_at_start(void);

/* ---------- controls announcement ---------- */
void controls_first_play(void);      /* called when the arcade game can be played for the first time */
int  controls_needed(void);
const char* controls_button(int act);
int arcade_selecting(void);
void controls_run(int fromMenu);     /* modal */
void controls_text(SB* b);

/* ---------- gfx / Scaleform ---------- */
int  gfx_online(void);
int  gfx_paused(void);
void gfx_install_vtable_hooks(void);
int  gfx_install_code_hooks(void);   /* returns 1 when done */
void gfx_tick(void);
void gfx_read_again(void);
void gfx_repeat_selection(void);
void gfx_dump_all(void);
const char* loc_lookup(const char* key);   /* translated game text or NULL */
void loc_tick(void);

/* ---------- emulated game ---------- */
void game_tick(void);
void game_status(void);
void game_marker(void);
void game_dump(void);
int  game_active_index(void);   /* 0 TOD, 1 SOM, -1 */
int  game_running(void);
int  game_online(void);
void game_switched(int idx);
void game_surround(void);
const char* game_name(int idx);
void game_dump_gfx(void);
u8*  game_ram(void);
u8*  game_vram(void);                  /* video memory 0x900000..0x92FFFF of the emulated board, or 0 */

/* ---------- arcade games ---------- */
void arcade_reset(void);
int  arcade_frame(void);
void arcade_tick(int game);
void arcade_status(int game);
void arcade_surround(int game);
void arcade_marker(SB* b);
void arcade_repeat_dialog(void);
void arcade_tone_foe(int state, int dir, int pan, int ranged, int volume);
void arcade_tone_boss(int state, int dir, int pan, int volume);
void arcade_tone_item(int state, int dir, int pan, int box, int volume);
void arcade_tone_dead(int pan);
void arcade_tone_clear(void);
void arcade_tone_hurt(void);
void arcade_tone_heal(void);
void arcade_tone_heart(void);
void arcade_tone_pick(void);
void arcade_tone_wall(int dx, int dz);
void arcade_tone_shot(int pan);
void arcade_tone_choice(void);

/* ---------- guard ---------- */
void guard_install(HMODULE self);
int guarded(void (*fn)(void*), void* arg);
extern int g_guardFaults;

/* ---------- misc ---------- */
extern DWORD g_mainTid;
extern int g_flashTidKnown;
extern DWORD g_flashTid;
int patch_bytes(void* addr, const void* data, int n);
int mem_readable(const void* p, int n);
void open_url(const char* url);
