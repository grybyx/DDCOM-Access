/* Announcement of the controls: real key assignment of the game, spoken before the first fight and on demand. */
#include "mod.h"

#define PROFILES   0x96ace8   /* -> object, +4 first / +8 end of the list of player profiles */
#define CFG_OFFSET 0x199b8    /* profile + this + 8 * player: action per button place */
/* places 0..7 of the game's table and the button they belong to */
static const char* const PLACE[8] = { "A", "X", "Y", "B", "RT", "LT", "RB", "LB" };
static const u8 DEF[8] = { 0, 1, 2, 3, 4, 4, 4, 4 };   /* 0 attack, 1 use, 2 choose item, 3 jump, 4 nothing */

static int g_need;

static int read_assign(u8* out) {
    u32 d = (u32)((uintptr_t)GetModuleHandleW(0) - 0x400000);
    u8** pp = (u8**)(uintptr_t)(PROFILES + d);
    u8 *o, *first; u8** list;
    int i, attack = 0;
    memcpy(out, DEF, 8);
    if (!mem_readable(pp, 4)) return 0;
    o = *pp;
    if (!mem_readable(o, 12)) return 0;
    list = *(u8***)(o + 4);
    if (!mem_readable(list, 4) || *(u8***)(o + 8) <= list) return 0;
    first = *list;
    if (!mem_readable(first + CFG_OFFSET, 8)) return 0;
    for (i = 0; i < 8; i++) { if (first[CFG_OFFSET + i] > 4) return 0; if (first[CFG_OFFSET + i] == 0) attack = 1; }
    if (!attack) return 0;
    memcpy(out, first + CFG_OFFSET, 8);
    return 1;
}

void controls_text(SB* b) {
    static const char* const K[4] = { "ct_attack", "ct_use", "ct_choose", "ct_jump" };
    static const int order[4] = { 0, 3, 1, 2 };
    u8 a[8];
    int i, k, real = read_assign(a);
    logf_("Tastenbelegung %s: %d %d %d %d %d %d %d %d", real ? "aus dem Spiel" : "Standard", a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    sb_add(b, T("ct_move"));
    for (k = 0; k < 4; k++) {
        int any = 0;
        sb_addf(b, " %s: ", T(K[order[k]]));
        for (i = 0; i < 8; i++) if (a[i] == order[k]) { if (any) sb_add(b, T("ct_or")); sb_add(b, PLACE[i]); any = 1; }
        if (!any) sb_add(b, T("ct_none"));
        sb_add(b, ".");
    }
    sb_addf(b, " %s", T("ct_pick"));
    if (S.PadL3 == 1) sb_addf(b, " %s", T("ct_l3")); 
    if (S.PadR3 == 2) sb_addf(b, " %s", T("ct_r3"));
    sb_addf(b, " %s", T(S.PadMenu ? "ct_menu" : "ct_menu_f11"));
}

/* name of the first button with this action (1 use, 2 choose) */
const char* controls_button(int act) {
    u8 a[8]; int i;
    read_assign(a);
    for (i = 0; i < 8; i++) if (a[i] == act) return PLACE[i];
    return act == 1 ? "X" : act == 2 ? "Y" : act == 3 ? "B" : "A";
}
int controls_needed(void) { return g_need; }
void controls_first_play(void) {
    static int shown;
    if (shown || S.ControlsMode == 0 || (S.ControlsMode == 1 && S.ControlsShown) || game_online()) return;
    shown = 1;
    g_need = 1;   /* the main tick opens it: not inside the protected reading */
}

static u32 g_from;
static int g_released;
static void say_it(int first) {
    SB b;
    sb_init(&b);
    if (first) { sb_add(&b, T("ct_title")); sb_add(&b, " "); }
    controls_text(&b);
    sb_addf(&b, " %s", T("ct_go"));
    sp_say(b.p);
    sb_free(&b);
}
static int step(void) {
    if (!g_released) { if (all_released() && tick_ms() - g_from > 500) g_released = 1; return 1; }
    if (key_pressed(0x11)) { sp_stop(); return 1; }
    if (key_pressed(0x78) || pad_pressed(XI_RTHUMB)) { say_it(0); return 1; }
    if (key_down(0x12) || key_down(0x11)) return 1;    /* Alt+Tab, Ctrl */
    return !any_input();
}
void controls_run(int fromMenu) {
    (void)fromMenu;
    g_need = 0;
    g_from = tick_ms(); g_released = 0;
    logf_("Steuerungsansage");
    say_it(1);
    modal_run(step);
    if (g_quitting) return;
    sp_stop();
    S.ControlsShown = 1;
    settings_save();
}
