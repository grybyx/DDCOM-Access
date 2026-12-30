/* Spoken mod menu (F11) with submenus, also shown before the game window on first start. */
#include "mod.h"

enum { IT_TOGGLE, IT_NUM, IT_CHOICE, IT_VOICE, IT_ACTION, IT_SUB, IT_BACK };
enum { A_NONE, A_TONETEST, A_CONTROLS, A_DONATE, A_GRYBYX, A_SAVE, A_DISCARD };
enum { P_MAIN, P_SPEECH, P_READ, P_FIGHT, P_ORIENT, P_HEALTH, P_VOLUME, P_EASE, P_PAD, P_MORE, P_COUNT };

typedef struct {
    const char* label;
    const char* help;
    int type;
    int* val;
    int min, max, step;
    const char* const* choices;  /* text keys */
    int action;                  /* action, or page for IT_SUB */
    int tone;                    /* tone to play for this entry, -1 = none */
    int unit;                    /* 1 percent, 2 pixels */
} Item;
typedef struct { const char* title; Item it[20]; int n; } Page;

static const char* const C_LANG[] = { "auto", "lang_de", "lang_en" };
static const char* const C_OUT[] = { "out_sapi", "out_onecore", "out_reader" };
static const char* const C_PAD[] = { "pad_none", "pad_status", "pad_around", "pad_repeat", "pad_stop" };
static const char* const C_HP[] = { "off", "hp_steps", "hp_all" };
static const char* const C_PLAYER[] = { "auto", "player1", "player2", "player3", "player4" };
static const char* const C_CTRL[] = { "off", "ctrl_first", "ctrl_every" };

static Page g_pg[P_COUNT];
static int g_open, g_first;
static int g_page, g_sel, g_stackPage[6], g_stackSel[6], g_depth;
static Settings g_backup;
static u32 g_navTime, g_navDelay, g_prevAt;
static int g_navDir, g_prevTone = -1;
static VoiceInfo g_voices[64];
static int g_nVoices;
static int g_hintGiven;

int menu_is_open(void) { return g_open; }

static Item* add(int p, int type, const char* label, const char* help) {
    Item* it = &g_pg[p].it[g_pg[p].n++];
    it->type = type; it->label = label; it->help = help; it->tone = -1;
    return it;
}
static void tog(int p, const char* l, const char* h, int* v, int tone) { Item* it = add(p, IT_TOGGLE, l, h); it->val = v; it->tone = tone; }
static void num(int p, const char* l, const char* h, int* v, int a, int b, int s, int unit, int tone) { Item* it = add(p, IT_NUM, l, h); it->val = v; it->min = a; it->max = b; it->step = s; it->unit = unit; it->tone = tone; }
static void cho(int p, const char* l, const char* h, int* v, const char* const* c, int n) { Item* it = add(p, IT_CHOICE, l, h); it->val = v; it->choices = c; it->max = n - 1; }
static void act(int p, const char* l, const char* h, int a) { Item* it = add(p, IT_ACTION, l, h); it->action = a; }
static void sub(int p, int q, const char* l, const char* h) { Item* it = add(p, IT_SUB, l, h); it->action = q; g_pg[q].title = l; }

static void build(void) {
    int i;
    memset(g_pg, 0, sizeof g_pg);
    g_pg[P_MAIN].title = "menu_title";
    sub(P_MAIN, P_SPEECH, "s_speech", "hs_speech");
    sub(P_MAIN, P_READ, "s_read", "hs_read");
    sub(P_MAIN, P_FIGHT, "s_fight", "hs_fight");
    sub(P_MAIN, P_ORIENT, "s_orient", "hs_orient");
    sub(P_MAIN, P_HEALTH, "s_health", "hs_health");
    sub(P_MAIN, P_VOLUME, "s_volume", "hs_volume");
    sub(P_MAIN, P_EASE, "s_ease", "hs_ease");
    sub(P_MAIN, P_PAD, "s_pad", "hs_pad");
    sub(P_MAIN, P_MORE, "s_more", "hs_more");
    act(P_MAIN, "m_controls", "h_controls", A_CONTROLS);
    act(P_MAIN, "m_donate", "h_donate", A_DONATE);
    act(P_MAIN, "m_grybyx", "h_grybyx", A_GRYBYX);
    act(P_MAIN, "m_save", "h_save", A_SAVE);
    act(P_MAIN, "m_discard", "h_discard", A_DISCARD);

    cho(P_SPEECH, "m_output", "h_output", &S.Output, C_OUT, 3);
    cho(P_SPEECH, "m_modlang", "h_modlang", &S.ModLang, C_LANG, 3);
    add(P_SPEECH, IT_VOICE, "m_voicede", "h_voicede")->action = 0x407;
    add(P_SPEECH, IT_VOICE, "m_voiceen", "h_voiceen")->action = 0x409;
    num(P_SPEECH, "m_rate", "h_rate", &S.Rate, -10, 10, 1, 0, -1);
    num(P_SPEECH, "m_volume", "h_volume", &S.Volume, 0, 100, 10, 1, -1);
    tog(P_SPEECH, "m_duck", "h_duck", &S.DuckSpeech, -1);
    tog(P_SPEECH, "m_ducktones", "h_ducktones", &S.DuckTones, -1);
    num(P_SPEECH, "m_ducklevel", "h_ducklevel", &S.DuckLevel, 10, 100, 10, 1, -1);

    tog(P_READ, "m_readmenus", "h_readmenus", &S.ReadMenus, -1);
    tog(P_READ, "m_readdesc", "h_readdesc", &S.ReadDescriptions, -1);
    tog(P_READ, "m_readdialogs", "h_readdialogs", &S.ReadDialogs, TN_CHOICE);
    tog(P_READ, "m_readinv", "h_readinv", &S.ReadInventory, -1);
    tog(P_READ, "m_readpick", "h_readpick", &S.ReadPickups, TN_PICK);
    tog(P_READ, "m_readpopups", "h_readpopups", &S.ReadPopups, -1);
    tog(P_READ, "m_readnotif", "h_readnotif", &S.ReadNotifications, -1);
    tog(P_READ, "m_gameann", "h_gameann", &S.GameAnnouncements, TN_SWITCH);

    tog(P_FIGHT, "m_enemytone", "h_enemytone", &S.EnemyTone, TN_FOE_LINE);
    num(P_FIGHT, "m_linetol", "h_linetol", &S.LineTol, 4, 30, 2, 2, TN_FOE_LINE);
    tog(P_FIGHT, "m_bosstone", "h_bosstone", &S.BossTone, TN_BOSS);
    tog(P_FIGHT, "m_shot", "h_shot", &S.ShotWarning, TN_SHOT);
    tog(P_FIGHT, "m_enemynames", "h_enemynames", &S.EnemyNames, -1);
    tog(P_FIGHT, "m_bosshp", "h_bosshp", &S.BossHealth, -1);
    tog(P_FIGHT, "m_defeated", "h_defeated", &S.EnemyDefeated, TN_DEAD);
    tog(P_FIGHT, "m_clear", "h_clear", &S.AreaClear, TN_CLEAR);
    cho(P_FIGHT, "m_player", "h_player", &S.PlayerNo, C_PLAYER, 5);

    tog(P_ORIENT, "m_itemtone", "h_itemtone", &S.ItemTone, TN_ITEM);
    tog(P_ORIENT, "m_itemhint", "h_itemhint", &S.ItemHints, TN_BOX);
    tog(P_ORIENT, "m_wall", "h_wall", &S.WallTone, TN_WALL);

    cho(P_HEALTH, "m_hpsay", "h_hpsay", &S.HealthSay, C_HP, 3);
    tog(P_HEALTH, "m_hptone", "h_hptone", &S.HealthTone, TN_HURT);
    tog(P_HEALTH, "m_low", "h_low", &S.LowHealth, TN_HEART);

    num(P_VOLUME, "m_tonevol", "h_tonevol", &S.ToneVolume, 0, 100, 10, 1, TN_FOE_LINE);
    num(P_VOLUME, "m_volenemy", "h_volgroup", &S.VolEnemy, 0, 150, 10, 1, TN_FOE_LINE);
    num(P_VOLUME, "m_volboss", "h_volgroup", &S.VolBoss, 0, 150, 10, 1, TN_BOSS);
    num(P_VOLUME, "m_volitems", "h_volgroup", &S.VolItems, 0, 150, 10, 1, TN_ITEM);
    num(P_VOLUME, "m_volhealth", "h_volgroup", &S.VolHealth, 0, 150, 10, 1, TN_HEART);
    num(P_VOLUME, "m_voledge", "h_volgroup", &S.VolEdge, 0, 150, 10, 1, TN_WALL);
    act(P_VOLUME, "m_tonetest", "h_tonetest", A_TONETEST);

    tog(P_EASE, "m_easehp", "h_easehp", &S.EaseHealth, -1);
    tog(P_EASE, "m_easesilver", "h_easesilver", &S.EaseSilver, -1);
    tog(P_EASE, "m_easetime", "h_easetime", &S.EaseTime, -1);

    cho(P_PAD, "m_padl3", "h_padl3", &S.PadL3, C_PAD, 5);
    cho(P_PAD, "m_padr3", "h_padr3", &S.PadR3, C_PAD, 5);
    tog(P_PAD, "m_padmenu", "h_padmenu", &S.PadMenu, -1);

    cho(P_MORE, "m_ctrlmode", "h_ctrlmode", &S.ControlsMode, C_CTRL, 3);
    tog(P_MORE, "m_verbose", "h_verbose", &S.VerboseLog, -1);
    tog(P_MORE, "m_ramlog", "h_ramlog", &S.RamLog, -1);
    tog(P_MORE, "m_everystart", "h_everystart", &S.MenuEveryStart, -1);
    for (i = 1; i < P_COUNT; i++) add(i, IT_BACK, "m_back", "h_back");
}

/* ---------------- voices ---------------- */
static char* voice_str(const Item* it) {
    if (S.Output == 1) return it->action == 0x407 ? S.VoiceDeOC : S.VoiceEnOC;
    return it->action == 0x407 ? S.VoiceDe : S.VoiceEn;
}
static int voice_index(const Item* it, int* count) {
    int i, k = 0, cur = 0;
    const char* want = voice_str(it);
    for (i = 0; i < g_nVoices; i++) {
        if ((g_voices[i].lang & 0x3FF) != (it->action & 0x3FF)) continue;
        k++;
        if (want[0] && str_eq(g_voices[i].name, want)) cur = k;
    }
    if (count) *count = k;
    return cur;
}
static const char* voice_name_at(const Item* it, int idx) {
    int i, k = 0;
    for (i = 0; i < g_nVoices; i++) {
        if ((g_voices[i].lang & 0x3FF) != (it->action & 0x3FF)) continue;
        if (++k == idx) return g_voices[i].name;
    }
    return "";
}

static void value_text(const Item* it, char* out, int cap) {
    out[0] = 0;
    switch (it->type) {
    case IT_TOGGLE: str_cpy(out, cap, *it->val ? T("on") : T("off")); break;
    case IT_NUM:
        if (it->unit) fmt(out, cap, "%d %s", *it->val, T(it->unit == 1 ? "percent" : "pixels"));
        else fmt(out, cap, "%d", *it->val);
        break;
    case IT_CHOICE: str_cpy(out, cap, T(it->choices[*it->val])); break;
    case IT_VOICE:
        if (S.Output == 2) str_cpy(out, cap, T("voice_reader"));
        else {
            int cnt = 0, idx;
            g_nVoices = voices_load(g_voices, 64, S.Output == 1);
            idx = voice_index(it, &cnt);
            str_cpy(out, cap, idx ? voice_name_at(it, idx) : T("auto"));
        }
        break;
    case IT_SUB: str_cpy(out, cap, T("submenu")); break;
    default: break;
    }
}

static void preview(const Item* it) { g_prevTone = it->tone; g_prevAt = tick_ms() + 250; }

static void speak_item(int interrupt, const char* prefix) {
    char v[200], pos[64], line[600];
    const Item* it = &g_pg[g_page].it[g_sel];
    value_text(it, v, sizeof v);
    fmt(pos, sizeof pos, T("pos"), g_sel + 1, g_pg[g_page].n);
    if (v[0]) fmt(line, sizeof line, "%s%s%s%s %s. %s", prefix ? prefix : "", prefix ? " " : "", T(it->label), it->type == IT_SUB ? "," : ":", v, pos);
    else fmt(line, sizeof line, "%s%s%s. %s", prefix ? prefix : "", prefix ? " " : "", T(it->label), pos);
    if (interrupt) sp_say(line); else sp_queue(line);
    preview(it);
}
static void open_page(int p, int sel) {
    char t[100];
    g_page = p; g_sel = sel;
    tone_click();
    fmt(t, sizeof t, "%s.", T(g_pg[p].title));
    speak_item(1, t);
}
static void page_back(void) { if (g_depth > 0) { g_depth--; open_page(g_stackPage[g_depth], g_stackSel[g_depth]); } }

static void close_menu(int save) {
    if (save) {
        S.MenuVersion = MENU_VERSION;
        S.FirstStartDone = 1;
        settings_save();
        sp_apply_settings();
        sp_say(T(g_first ? "menu_saved_start" : "menu_saved"));
    } else {
        S = g_backup;
        if (g_first) { S.MenuVersion = MENU_VERSION; S.FirstStartDone = 1; settings_save(); }
        sp_apply_settings();
        sp_say(T("menu_discarded"));
    }
    tone_test_stop();
    tone_close();
    g_open = 0;
    logf_("Mod-Menue geschlossen (%s)", save ? "gespeichert" : "verworfen");
}

static void change(int dir) {
    Item* it = &g_pg[g_page].it[g_sel];
    char v[200];
    switch (it->type) {
    case IT_TOGGLE: *it->val = !*it->val; break;
    case IT_NUM: {
        int n = *it->val + dir * it->step;
        if (n < it->min) n = it->min;
        if (n > it->max) n = it->max;
        *it->val = n;
        break; }
    case IT_CHOICE: {
        int n = *it->val + dir;
        if (n < 0) n = it->max;
        if (n > it->max) n = 0;
        *it->val = n;
        break; }
    case IT_VOICE: {
        int cnt = 0, idx;
        if (S.Output == 2) { sp_say(T("voice_reader")); return; }
        g_nVoices = voices_load(g_voices, 64, S.Output == 1);
        idx = voice_index(it, &cnt) + dir;
        if (idx < 0) idx = cnt;
        if (idx > cnt) idx = 0;
        str_cpy(voice_str(it), 160, idx ? voice_name_at(it, idx) : "");
        break; }
    default: return;
    }
    sp_apply_settings();
    value_text(it, v, sizeof v);
    sp_say(v);
    preview(it);
}

static void activate(void) {
    Item* it = &g_pg[g_page].it[g_sel];
    if (it->type == IT_SUB) { if (g_depth < 6) { g_stackPage[g_depth] = g_page; g_stackSel[g_depth] = g_sel; g_depth++; open_page(it->action, 0); } return; }
    if (it->type == IT_BACK) { page_back(); return; }
    if (it->type != IT_ACTION) { change(1); return; }
    switch (it->action) {
    case A_TONETEST: g_prevTone = -1; tone_test_start(); break;
    case A_CONTROLS: { SB b; g_prevTone = -1; sb_init(&b); controls_text(&b); sp_say(b.p); sb_free(&b); break; }
    case A_DONATE: sp_sayf(1, T("browser"), "Donation"); open_url("https://buymeacoffee.com/blindretrogamer/"); break;
    case A_GRYBYX: sp_sayf(1, T("browser"), "Accessibility Mods by Grybyx"); open_url("https://github.com/grybyx/"); break;
    case A_SAVE: close_menu(1); break;
    case A_DISCARD: close_menu(0); break;
    }
}

static int nav_dir(void) {
    int d = 0;
    if (key_down(0x26) || pad_down(XI_DPAD_UP) || IN.ly > 20000) d = -1;
    else if (key_down(0x28) || pad_down(XI_DPAD_DOWN) || IN.ly < -20000) d = 1;
    else if (key_down(0x25) || pad_down(XI_DPAD_LEFT) || IN.lx < -20000) d = -2;
    else if (key_down(0x27) || pad_down(XI_DPAD_RIGHT) || IN.lx > 20000) d = 2;
    return d;
}

/* one round of the modal loop; returns 0 when the menu is closed */
static int menu_step(void) {
    int d, n = g_pg[g_page].n;
    u32 now = tick_ms();
    if (!g_open) return 0;
    if (key_pressed(0x11)) { sp_stop(); tone_test_stop(); g_prevTone = -1; }
    d = nav_dir();
    if (d != g_navDir) { g_navDir = d; g_navTime = now; g_navDelay = 400; }
    else if (d && now - g_navTime >= g_navDelay) { g_navTime = now; g_navDelay = 140; }
    else d = 0;
    if (tone_test_running()) {
        if (d || any_input()) { tone_test_stop(); sp_stop(); return 1; }
        tone_test_tick();
        return 1;
    }
    if (g_prevTone >= 0 && (int)(now - g_prevAt) >= 0 && !sp_speaking()) { tone_play(g_prevTone); g_prevTone = -1; }
    if (d == -1 || d == 1) {
        g_sel += d;
        if (g_sel < 0) g_sel = n - 1;
        if (g_sel >= n) g_sel = 0;
        tone_click();
        speak_item(1, 0);
    } else if (d == -2 || d == 2) change(d / 2);
    if (key_pressed(0x0D) || key_pressed(0x20) || pad_pressed(XI_A)) activate();
    else if (key_pressed(0x70) || pad_pressed(XI_Y)) { g_prevTone = -1; sp_say(T(g_pg[g_page].it[g_sel].help)); preview(&g_pg[g_page].it[g_sel]); }
    else if (key_pressed(0x08) || key_pressed(0x1B) || pad_pressed(XI_B)) {
        if (g_depth) page_back();
        else if (g_first) sp_say(T("menu_first_b"));
        else close_menu(0);
    }
    else if (key_pressed(0x7A) || pad_pressed(XI_START)) close_menu(1);
    else if (key_pressed(0x24)) { g_sel = 0; tone_click(); speak_item(1, 0); }
    else if (key_pressed(0x23)) { g_sel = n - 1; tone_click(); speak_item(1, 0); }
    return g_open;
}

static void menu_begin(int firstStart) {
    build();
    g_open = 1; g_first = firstStart; g_page = P_MAIN; g_sel = 0; g_depth = 0;
    g_backup = S; g_navDir = nav_dir(); g_prevTone = -1;
    tone_open();
    if (firstStart) {
        sp_sayf(1, T(S.MenuVersion > 0 ? "menu_new" : "menu_first"), MOD_VERSION);
        speak_item(0, 0);
    } else {
        char t[100];
        fmt(t, sizeof t, "%s.", T("menu_title"));
        speak_item(1, t);
        if (!g_hintGiven) { sp_queue(T("menu_hint")); g_hintGiven = 1; }
    }
    logf_("Mod-Menue geoeffnet (Erststart %d)", firstStart);
}
/* modal: the game stands still while the menu is open */
void menu_open(int firstStart) {
    if (g_open) return;
    if (!firstStart && game_running() && game_online()) { sp_say(T("menu_online")); return; }
    menu_begin(firstStart);
    if (!firstStart) { modal_run(menu_step); g_open = 0; }
}

int menu_needed_at_start(void) {
    return !S.FirstStartDone || S.MenuVersion < MENU_VERSION || S.MenuEveryStart;
}

/* ---------------- first start: own window in the foreground ---------------- */
static LRESULT CALLBACK setup_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_SYSCOMMAND && (w & 0xFFF0) == SC_KEYMENU) return 0;
    if (m == WM_CLOSE) { quit_game("Einrichtungsfenster geschlossen"); return 0; }
    if (m == WM_SYSKEYDOWN && w == 0x73) return DefWindowProcW(h, m, w, l);   /* Alt+F4 */
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_CHAR || m == WM_SYSCHAR) return 0;
    return DefWindowProcW(h, m, w, l);
}

static void force_foreground(HWND h) {
    HWND fg = GetForegroundWindow();
    DWORD fgTid = fg ? GetWindowThreadProcessId(fg, 0) : 0;
    DWORD me = GetCurrentThreadId();
    if (fgTid && fgTid != me) AttachThreadInput(me, fgTid, TRUE);
    keybd_event(VK_MENU, 0, 0, 0);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    SetForegroundWindow(h);
    BringWindowToTop(h);
    SetFocus(h);
    if (fgTid && fgTid != me) AttachThreadInput(me, fgTid, FALSE);
}

void menu_first_start_window(void) {
    WNDCLASSEXW wc;
    HWND h;
    MSG msg;
    u32 start = tick_ms(), lastFg = 0;
    int waited = 0;
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = setup_proc;
    wc.hInstance = GetModuleHandleW(0);
    wc.lpszClassName = (const WCHAR*)L"DDAccessSetup";
    RegisterClassExW(&wc);
    h = CreateWindowExW(WS_EX_APPWINDOW, (const WCHAR*)L"DDAccessSetup", (const WCHAR*)L"DDAccess - Einrichtung / Setup",
                        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 640, 240, 0, 0, wc.hInstance, 0);
    if (!h) { logf_("Einrichtungsfenster fehlgeschlagen"); return; }
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    force_foreground(h);
    /* wait a moment for the speech server and its voice list */
    while (tick_ms() - start < 1500 || (tick_ms() - start < 6000 && voices_load(g_voices, 64, 0) == 0)) {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        sp_poll();
        Sleep(50);
    }
    lang_tick();
    logf_("Erststart: Sprachserver bereit %d, Stimmen %d, Vordergrund %d, Sprache %s", sp_ready(), voices_load(g_voices, 64, 0),
          GetForegroundWindow() == h, mod_lang() == L_DE ? "de" : "en");
    menu_open(1);
    while (g_open) {
        while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        sp_poll();
        if (tick_ms() - lastFg > 2000 && GetForegroundWindow() != h && !waited) { lastFg = tick_ms(); }
        input_poll(GetForegroundWindow() == h);
        if (key_down(0x12) && key_pressed(0x73)) quit_game("Alt+F4");
        menu_step();
        Sleep(15);
    }
    DestroyWindow(h);
    while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
}
