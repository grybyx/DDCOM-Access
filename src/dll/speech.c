/* Client side of the speech server DDAccessSpeech.exe (stdin/stdout pipes). */
#include "mod.h"

const WCHAR* install_dir(void);

static HANDLE g_in = INVALID_HANDLE_VALUE;   /* we write */
static HANDLE g_out = INVALID_HANDLE_VALUE;  /* we read */
static HANDLE g_proc;
static int g_ok;
static int g_ready, g_reader;
int sp_reader(void) { return g_reader; }
static u32 g_startAt;
static int g_speaking;
static u32 g_speakChange;
static char g_last[2048];
static char g_rbuf[4096];
static int g_rlen;
static char g_locReady[8][4];
static int g_nLocReady;
static CRITICAL_SECTION g_cs;
static int g_csInit;

/* ---------- fallback: SAPI inside the game process, without tones ---------- */
typedef struct { u32 d1; u16 d2, d3; u8 d4[8]; } GUID_;
static const GUID_ CLSID_SpVoice_ = { 0x96749377, 0x3391, 0x11D2, { 0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96 } };
static const GUID_ IID_ISpVoice_ = { 0x6C44DF74, 0x72B9, 0x4992, { 0xA1, 0xEC, 0xEF, 0x99, 0x6E, 0x04, 0x22, 0xD4 } };
static int g_fb;                 /* fallback active */
static char* g_fbText;
static int g_fbFlag;             /* 1 interrupt, 2 queue, 3 stop */
static CRITICAL_SECTION g_fbCs;
static const GUID_ CLSID_TokCat_ = { 0xA910187F, 0x0C7A, 0x45AC, { 0x92, 0xCC, 0x59, 0xED, 0xAF, 0xB7, 0x7B, 0x53 } };
static const GUID_ IID_TokCat_ = { 0x2D3D3845, 0x39AF, 0x4850, { 0xBB, 0xF9, 0x40, 0xB4, 0x97, 0x80, 0x01, 0x1D } };
typedef long (WINAPI *Com2_t)(void* self, const void* a, DWORD b);
typedef long (WINAPI *Enum_t)(void* self, const WCHAR* req, const WCHAR* opt, void** out);
typedef long (WINAPI *Next_t)(void* self, DWORD n, void** out, DWORD* got);
typedef long (WINAPI *SetVoice_t)(void* self, void* tok);
static int g_fbLang = -1;
static void fb_pick_voice(void* voice) {
    void* cat = 0; void* en = 0; void* tok = 0;
    int want = mod_lang();
    if (want == g_fbLang) return;
    g_fbLang = want;
    if (CoCreateInstance(&CLSID_TokCat_, 0, 1 | 4 | 16, &IID_TokCat_, &cat) < 0 || !cat) return;
    if (((Com2_t)(*(void***)cat)[15])(cat, L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices", 0) >= 0 &&
        ((Enum_t)(*(void***)cat)[18])(cat, want == L_DE ? L"Language=407" : L"Language=409", 0, &en) >= 0 && en &&
        ((Next_t)(*(void***)en)[3])(en, 1, &tok, 0) == 0 && tok) {
        ((SetVoice_t)(*(void***)voice)[18])(voice, tok);
        logf_("Ersatz-SAPI: Stimme fuer %s gesetzt", want == L_DE ? "Deutsch" : "Englisch");
    }
}
typedef long (WINAPI *SpSpeak_t)(void* self, const WCHAR* text, DWORD flags, DWORD* stream);
typedef long (WINAPI *SpSetRate_t)(void* self, long rate);
static DWORD WINAPI fb_thread(void* arg) {
    void* voice = 0;
    (void)arg;
    CoInitializeEx(0, 0);
    if (CoCreateInstance(&CLSID_SpVoice_, 0, 1 | 4 | 16, &IID_ISpVoice_, &voice) < 0 || !voice) { logf_("Ersatz-SAPI nicht verfuegbar"); return 0; }
    logf_("Ersatz-SAPI im Spielprozess aktiv");
    for (;;) {
        char* t = 0; int f = 0;
        EnterCriticalSection(&g_fbCs);
        if (g_fbFlag) { t = g_fbText; g_fbText = 0; f = g_fbFlag; g_fbFlag = 0; }
        LeaveCriticalSection(&g_fbCs);
        if (f) {
            void** vt = *(void***)voice;
            fb_pick_voice(voice);
            ((SpSetRate_t)vt[28])(voice, S.Rate);
            if (f == 3 || !t) ((SpSpeak_t)vt[20])(voice, (const WCHAR*)L"", 1 | 2 | 0x10, 0);
            else {
                int n = str_len(t) + 1;
                WCHAR* w = (WCHAR*)mem_alloc(n * 2 + 2);
                utf8_to_w(t, w, n + 1);
                ((SpSpeak_t)vt[20])(voice, w, f == 1 ? (1 | 2 | 0x10) : (1 | 0x10), 0);
                mem_free(w);
            }
            mem_free(t);
        }
        Sleep(20);
    }
}
static void fb_start(void) {
    if (g_fb) return;
    g_fb = 1;
    InitializeCriticalSection(&g_fbCs);
    CreateThread(0, 0, fb_thread, 0, 0, 0);
}
static void fb_say(const char* utf8, int flag) {
    if (!g_fb) return;
    EnterCriticalSection(&g_fbCs);
    if (flag == 2 && g_fbText) {
        char* n = (char*)mem_alloc(str_len(g_fbText) + str_len(utf8) + 3);
        str_cpy(n, 1 << 20, g_fbText); str_cat(n, 1 << 20, " "); str_cat(n, 1 << 20, utf8);
        mem_free(g_fbText); g_fbText = n;
        if (!g_fbFlag) g_fbFlag = 2;
    } else {
        mem_free(g_fbText);
        g_fbText = utf8 ? str_dup(utf8) : 0;
        g_fbFlag = flag;
    }
    LeaveCriticalSection(&g_fbCs);
}

int sp_ok(void) { return g_ok || g_fb; }
int sp_speaking(void) { return g_speaking; }
const char* sp_last(void) { return g_last; }

static void send_line(const char* s) {
    DWORD w;
    int n;
    if (!g_ok) return;
    n = str_len(s);
    EnterCriticalSection(&g_cs);
    if (!WriteFile(g_in, s, n, &w, 0) || !WriteFile(g_in, "\n", 1, &w, 0)) {
        g_ok = 0;
        logf_("Sprachserver: Schreiben fehlgeschlagen (%u)", GetLastError());
    }
    LeaveCriticalSection(&g_cs);
}

void sp_start(void) {
    SECURITY_ATTRIBUTES sa;
    HANDLE inR, inW, outR, outW;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    WCHAR exe[PATHMAX], cmd[PATHMAX * 3];
    char pid[16];
    if (!g_csInit) { InitializeCriticalSection(&g_cs); g_csInit = 1; }
    if (g_ok) return;
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = 0; sa.bInheritHandle = TRUE;
    if (!CreatePipe(&inR, &inW, &sa, 65536)) { logf_("CreatePipe fehlgeschlagen"); return; }
    if (!CreatePipe(&outR, &outW, &sa, 65536)) { logf_("CreatePipe fehlgeschlagen"); return; }
    SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
    wstr_cpy(exe, PATHMAX, install_dir());
    wstr_cat_a(exe, PATHMAX, MOD_NAME "Speech.exe");
    cmd[0] = 0;
    wstr_cat_a(cmd, PATHMAX * 3, "\"");
    wstr_cat(cmd, PATHMAX * 3, exe);
    wstr_cat_a(cmd, PATHMAX * 3, "\" \"");
    wstr_cat(cmd, PATHMAX * 3, g_modDir);
    wstr_cat_a(cmd, PATHMAX * 3, ".\" \"");
    wstr_cat(cmd, PATHMAX * 3, g_gameDir);
    wstr_cat_a(cmd, PATHMAX * 3, ".\" ");
    fmt(pid, sizeof pid, "%u", GetCurrentProcessId());
    wstr_cat_a(cmd, PATHMAX * 3, pid);
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = inR;
    si.hStdOutput = outW;
    si.hStdError = outW;
    memset(&pi, 0, sizeof pi);
    if (!CreateProcessW(exe, cmd, 0, 0, TRUE, CREATE_NO_WINDOW, 0, install_dir(), &si, &pi)) {
        logf_("Sprachserver konnte nicht gestartet werden (%u): %S", GetLastError(), exe);
        CloseHandle(inR); CloseHandle(inW); CloseHandle(outR); CloseHandle(outW);
        fb_start();
        return;
    }
    CloseHandle(inR); CloseHandle(outW); CloseHandle(pi.hThread);
    g_proc = pi.hProcess;
    g_in = inW; g_out = outR;
    g_ok = 1;
    g_startAt = tick_ms();
    logf_("Sprachserver gestartet, PID %u", pi.dwProcessId);
}

void sp_shutdown(void) {
    if (!g_ok) return;
    send_line("Q");
    g_ok = 0;
}

static void say(const char* utf8, char flag) {
    char* b64;
    char* line;
    int n;
    if (!utf8 || !*utf8) return;
    n = str_len(utf8);
    if (flag == 'i') str_cpy(g_last, sizeof g_last, utf8);
    else if (str_len(g_last) + n + 2 < (int)sizeof g_last && g_speaking) { str_cat(g_last, sizeof g_last, " "); str_cat(g_last, sizeof g_last, utf8); }
    else str_cpy(g_last, sizeof g_last, utf8);
    logf_("Sage%s: %s", flag == 'q' ? " (an)" : "", utf8);
    if (!g_ok) { fb_say(utf8, flag == 'i' ? 1 : 2); return; }
    b64 = (char*)mem_alloc(n * 2 + 16);
    line = (char*)mem_alloc(n * 2 + 32);
    base64_enc((const u8*)utf8, n, b64, n * 2 + 16);
    fmt(line, n * 2 + 32, "S %c %s", flag, b64);
    send_line(line);
    g_speaking = 1;
    g_speakChange = tick_ms();
    mem_free(b64);
    mem_free(line);
}
void sp_say(const char* utf8) { say(utf8, 'i'); }
void sp_queue(const char* utf8) { say(utf8, 'q'); }
void sp_sayf(int interrupt, const char* f, ...) {
    char msg[2048];
    va_list ap; va_start(ap, f); fmtv(msg, sizeof msg, f, ap); va_end(ap);
    say(msg, interrupt ? 'i' : 'q');
}
void sp_stop(void) { if (g_ok) send_line("X"); else fb_say(0, 3); g_speaking = 0; }
void sp_repeat(void) {
    char tmp[2048];
    str_cpy(tmp, sizeof tmp, g_last);
    if (tmp[0]) say(tmp, 'i');
}

void sp_tone(int freq, int ms, int pan, int vol, int wave, int endfreq, int delay) {
    char line[128];
    int v = vol * S.ToneVolume / 100;
    if (v <= 0) return;
#ifdef TONELOG
    proto("toene", "%d Hz %d ms Seite %d Laut %d Welle %d bis %d nach %d", freq, ms, pan, v, wave, endfreq, delay);
#endif
    fmt(line, sizeof line, "B %d %d %d %d %d %d %d", freq, ms, pan, v, wave, endfreq, delay);
    send_line(line);
}

void sp_apply_settings(void) {
    char line[512], b64[400];
    fmt(line, sizeof line, "C rate %d", S.Rate); send_line(line);
    fmt(line, sizeof line, "C volume %d", S.Volume); send_line(line);
    fmt(line, sizeof line, "C duck %d", S.DuckSpeech); send_line(line);
    fmt(line, sizeof line, "C ducktones %d", S.DuckTones); send_line(line);
    fmt(line, sizeof line, "C ducklevel %d", S.DuckLevel); send_line(line);
    base64_enc((const u8*)S.VoiceDe, str_len(S.VoiceDe), b64, sizeof b64);
    fmt(line, sizeof line, "C voicede %s", b64[0] ? b64 : "-"); send_line(line);
    base64_enc((const u8*)S.VoiceEn, str_len(S.VoiceEn), b64, sizeof b64);
    fmt(line, sizeof line, "C voiceen %s", b64[0] ? b64 : "-"); send_line(line);
    fmt(line, sizeof line, "C lang %s", mod_lang() == L_DE ? "de" : "en"); send_line(line);
    base64_enc((const u8*)S.VoiceDeOC, str_len(S.VoiceDeOC), b64, sizeof b64);
    fmt(line, sizeof line, "C ocde %s", b64[0] ? b64 : "-"); send_line(line);
    base64_enc((const u8*)S.VoiceEnOC, str_len(S.VoiceEnOC), b64, sizeof b64);
    fmt(line, sizeof line, "C ocen %s", b64[0] ? b64 : "-"); send_line(line);
    fmt(line, sizeof line, "C engine %d", S.Output); send_line(line);
}

void sp_request_loc(const char* suffix) {
    char line[64];
    fmt(line, sizeof line, "Z %s", suffix);
    send_line(line);
}
int sp_loc_ready(const char* suffix) {
    int i;
    for (i = 0; i < g_nLocReady; i++) if (str_eq(g_locReady[i], suffix)) return 1;
    return 0;
}

int sp_ready(void) { return g_ready; }
static void handle_line(char* l) {
    if (l[0] == 'R' && (l[1] == ' ' || !l[1])) { g_ready = 1; logf_("Sprachserver bereit nach %u ms: %s", tick_ms() - g_startAt, l); return; }
    if (l[0] == 'D' && l[1] == '1') { g_speaking = 1; g_speakChange = tick_ms(); return; }
    if (l[0] == 'D' && l[1] == '0') { g_speaking = 0; g_speakChange = tick_ms(); return; }
    if (l[0] == 'Z' && l[1] == ' ') {
        char sfx[4];
        str_cpy(sfx, 3, l + 2);   /* "ge ok" -> "ge" */
        if (str_find(l, " ok") && g_nLocReady < 8) str_cpy(g_locReady[g_nLocReady++], 4, sfx);
        logf_("Sprachserver: %s", l);
        return;
    }
    if (str_starts(l, "G ")) g_reader = str_starts(l, "G reader");
    if (str_starts(l, "E novoice")) { sp_say(T("no_voice")); }
    if (str_starts(l, "E noreader")) { g_reader = 0; sp_queue(T("no_reader")); }
    if (str_starts(l, "E fallback")) { g_reader = 0; sp_queue(T("no_prism")); }
    logf_("Sprachserver: %s", l);
}

void sp_poll(void) {
    DWORD avail = 0, rd = 0;
    if (g_out == INVALID_HANDLE_VALUE) return;
    if (g_ok && g_proc) {
        DWORD code = 0;
        if (GetExitCodeProcess(g_proc, &code) && code != 259) {
            logf_("Sprachserver beendet (Code %u)", code);
            g_ok = 0;
            fb_start();
        }
    }
    while (PeekNamedPipe(g_out, 0, 0, 0, &avail, 0) && avail > 0) {
        int room = (int)sizeof g_rbuf - 1 - g_rlen;
        if (room <= 0) { g_rlen = 0; room = sizeof g_rbuf - 1; }
        if (avail > (DWORD)room) avail = room;
        if (!ReadFile(g_out, g_rbuf + g_rlen, avail, &rd, 0) || !rd) break;
        g_rlen += rd;
        g_rbuf[g_rlen] = 0;
        {
            char* s = g_rbuf;
            char* nl;
            while ((nl = (char*)str_find(s, "\n")) != 0) {
                *nl = 0;
                if (nl > s && nl[-1] == '\r') nl[-1] = 0;
                if (*s) handle_line(s);
                s = nl + 1;
            }
            g_rlen = str_len(s);
            memmove(g_rbuf, s, g_rlen + 1);
        }
    }
    /* server started but never reported ready: use SAPI inside the game process */
    if (g_ok && !g_ready && g_startAt && tick_ms() - g_startAt > 8000) {
        logf_("Sprachserver meldet sich nicht - Ersatz-SAPI wird benutzt");
        if (g_proc) TerminateProcess(g_proc, 1);
        g_ok = 0;
        fb_start();
        if (g_last[0]) fb_say(g_last, 1);
    }
    /* safety: if no end message arrives, do not stay "speaking" forever */
    if (g_speaking && tick_ms() - g_speakChange > 15000) g_speaking = 0;
}

/* ---------------- tones with fixed meaning ---------------- */
void tone_click(void) { sp_tone(1000, 18, 0, 50, W_SINE, 0, 0); }
void tone_open(void) { sp_tone(523, 70, 0, 70, W_SINE, 0, 0); sp_tone(784, 90, 0, 70, W_SINE, 0, 70); }
void tone_close(void) { sp_tone(784, 70, 0, 70, W_SINE, 0, 0); sp_tone(523, 90, 0, 70, W_SINE, 0, 70); }
void tone_marker(void) { sp_tone(1500, 40, 0, 70, W_TRI, 0, 0); sp_tone(1500, 40, 0, 70, W_TRI, 0, 80); }
void tone_game_switch(void) { sp_tone(392, 90, 0, 70, W_TRI, 784, 0); }

/* all tones of the mod in one table: menu preview, tone test */
static const char* const g_toneKeys[TN_COUNT] = { "tn_foeoff", "tn_foeline", "tn_foereach", "tn_ranged", "tn_boss", "tn_dead", "tn_clear", "tn_shot", "tn_item", "tn_box",
    "tn_pick", "tn_hurt", "tn_heal", "tn_heart", "tn_wall", "tn_choice", "tn_click", "tn_open", "tn_mark", "tn_switch" };
int tone_count(void) { return TN_COUNT; }
const char* tone_name(int i) { return g_toneKeys[i]; }
void tone_play(int i) {
    switch (i) {
    case TN_FOE_OFF: arcade_tone_foe(0, 1, 60, 0, S.VolEnemy); break;
    case TN_FOE_LINE: arcade_tone_foe(1, 1, 60, 0, S.VolEnemy); break;
    case TN_FOE_REACH: arcade_tone_foe(2, 1, 30, 0, S.VolEnemy); break;
    case TN_FOE_RANGED: arcade_tone_foe(1, 1, 60, 1, S.VolEnemy); break;
    case TN_BOSS: arcade_tone_boss(1, 1, 60, S.VolBoss); break;
    case TN_DEAD: arcade_tone_dead(40); break;
    case TN_CLEAR: arcade_tone_clear(); break;
    case TN_SHOT: arcade_tone_shot(80); break;
    case TN_ITEM: arcade_tone_item(0, 1, -60, 0, S.VolItems); break;
    case TN_BOX: arcade_tone_item(0, 1, -60, 1, S.VolItems); break;
    case TN_PICK: arcade_tone_pick(); break;
    case TN_HURT: arcade_tone_hurt(); break;
    case TN_HEAL: arcade_tone_heal(); break;
    case TN_HEART: arcade_tone_heart(); break;
    case TN_WALL: arcade_tone_wall(1, 0); break;
    case TN_CHOICE: arcade_tone_choice(); break;
    case TN_CLICK: tone_click(); break;
    case TN_OPEN: tone_open(); break;
    case TN_MARK: tone_marker(); break;
    case TN_SWITCH: tone_game_switch(); break;
    }
}
/* tone test: explanation, then the tone, one after the other */
static int g_ttIdx = -1, g_ttStep;
static u32 g_ttAt;
int tone_test_running(void) { return g_ttIdx >= 0; }
void tone_test_stop(void) { g_ttIdx = -1; }
void tone_test_start(void) { sp_say(T("tonetest")); g_ttIdx = 0; g_ttStep = 0; g_ttAt = tick_ms() + 300; }
void tone_test_tick(void) {
    if (g_ttIdx < 0 || (int)(tick_ms() - g_ttAt) < 0 || g_speaking) return;
    if (g_ttIdx >= TN_COUNT) { g_ttIdx = -1; return; }
    if (g_ttStep == 0) { sp_say(T(g_toneKeys[g_ttIdx])); g_ttStep = 1; g_ttAt = tick_ms() + 300; }
    else { tone_play(g_ttIdx); g_ttStep = 0; g_ttIdx++; g_ttAt = tick_ms() + 800; }
}

int voices_load(VoiceInfo* out, int max, int oneCore) {
    WCHAR p[PATHMAX];
    HANDLE h;
    char* buf;
    DWORD size, rd = 0;
    int n = 0;
    path_mod(p, oneCore ? MOD_NAME "VoicesOneCore.txt" : MOD_NAME "Voices.txt");
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    size = GetFileSize(h, 0);
    if (size > 65536) size = 65536;
    buf = (char*)mem_alloc(size + 1);
    ReadFile(h, buf, size, &rd, 0);
    CloseHandle(h);
    buf[rd] = 0;
    {
        char* l = buf;
        if ((u8)l[0] == 0xEF) l += 3;
        while (*l && n < max) {
            char* e = l; char* tab;
            while (*e && *e != '\n') e++;
            { char sv = *e; *e = 0;
              if (e > l && e[-1] == '\r') e[-1] = 0;
              tab = (char*)str_find(l, "\t");
              if (tab) {
                  *tab = 0;
                  out[n].lang = 0;
                  { const char* q = l; int v = 0; while (*q) { char c = *q++; v = v * 16 + (c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0'); } out[n].lang = v; }
                  str_cpy(out[n].name, sizeof out[n].name, tab + 1);
                  n++;
              }
              *e = sv; }
            l = *e ? e + 1 : e;
        }
    }
    mem_free(buf);
    return n;
}
