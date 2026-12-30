/* Settings in DDAccess.ini */
#include "mod.h"

Settings S;

void settings_defaults(Settings* s) {
    memset(s, 0, sizeof *s);
    s->MenuVersion = 0;
    s->FirstStartDone = 0;
    s->ReadMenus = 1;
    s->ReadDescriptions = 1;
    s->ReadPopups = 1;
    s->ReadNotifications = 1;
    s->GameAnnouncements = 1;
    s->RamLog = 0;
    s->DuckSpeech = 1;
    s->DuckTones = 0;
    s->DuckLevel = 60;
    s->ModLang = 0;
    s->Rate = 2;
    s->Volume = 100;
    s->ToneVolume = 70;
    s->PadL3 = 1; s->PadR3 = 2; s->PadMenu = 1;
    s->ReadDialogs = s->ReadPickups = s->ReadInventory = 1;
    s->EnemyTone = s->BossTone = s->EnemyNames = s->EnemyDefeated = s->AreaClear = s->BossHealth = s->ShotWarning = 1;
    s->ItemTone = s->ItemHints = s->WallTone = 1;
    s->HealthTone = 1; s->HealthSay = 1; s->LowHealth = 1;
    s->LineTol = 12;
    s->VolEnemy = s->VolBoss = s->VolItems = s->VolHealth = s->VolEdge = 100;
    s->ControlsMode = 1;
    s->VerboseLog = 0;      /* off for new installations since the first published version */
    s->MenuEveryStart = 0;
}

typedef struct { const char* key; int* ip; char* sp; int scap; } Field;

static int fields(Field* f) {
    int n = 0;
#define I(k) f[n].key = #k; f[n].ip = &S.k; f[n].sp = 0; n++;
#define STR(k) f[n].key = #k; f[n].ip = 0; f[n].sp = S.k; f[n].scap = sizeof S.k; n++;
    I(MenuVersion) I(FirstStartDone) I(ReadMenus) I(ReadDescriptions) I(ReadPopups) I(ReadNotifications)
    I(GameAnnouncements) I(RamLog) I(DuckSpeech) I(DuckTones) I(DuckLevel) I(ModLang)
    STR(VoiceDe) STR(VoiceEn) I(Rate) I(Volume) I(ToneVolume) I(PadL3) I(PadR3) I(PadMenu) I(VerboseLog) I(MenuEveryStart)
    I(ReadDialogs) I(ReadPickups) I(ReadInventory) I(EnemyTone) I(BossTone) I(EnemyNames) I(EnemyDefeated) I(AreaClear) I(BossHealth) I(ShotWarning)
    I(ItemTone) I(ItemHints) I(WallTone) I(HealthTone) I(HealthSay) I(LowHealth) I(LineTol) I(PlayerNo)
    I(VolEnemy) I(VolBoss) I(VolItems) I(VolHealth) I(VolEdge) I(EaseHealth) I(EaseSilver) I(EaseTime) I(ControlsMode) I(ControlsShown)
    I(Output) STR(VoiceDeOC) STR(VoiceEnOC)
#undef I
#undef STR
    return n;
}

void settings_load(void) {
    WCHAR p[PATHMAX];
    HANDLE h;
    char* buf;
    DWORD size, rd = 0;
    Field f[80];
    int nf, i;
    settings_defaults(&S);
    path_mod(p, MOD_NAME ".ini");
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    size = GetFileSize(h, 0);
    if (size > 65536) size = 65536;
    buf = (char*)mem_alloc(size + 1);
    ReadFile(h, buf, size, &rd, 0);
    CloseHandle(h);
    buf[rd] = 0;
    nf = fields(f);
    {
        char* line = buf;
        if ((u8)line[0] == 0xEF && (u8)line[1] == 0xBB && (u8)line[2] == 0xBF) line += 3;
        while (*line) {
            char* end = line;
            char* eq;
            while (*end && *end != '\n') end++;
            {
                char save = *end;
                *end = 0;
                eq = (char*)str_find(line, "=");
                if (eq && line[0] != ';' && line[0] != '[') {
                    char key[64], val[256];
                    int kl = (int)(eq - line);
                    if (kl > 63) kl = 63;
                    memcpy(key, line, kl); key[kl] = 0; str_trim(key);
                    str_cpy(val, sizeof val, eq + 1); str_trim(val);
                    for (i = 0; i < nf; i++) if (str_ieq(f[i].key, key)) {
                        if (f[i].ip) *f[i].ip = str_to_int(val, *f[i].ip);
                        else str_cpy(f[i].sp, f[i].scap, val);
                    }
                }
                *end = save;
            }
            line = *end ? end + 1 : end;
        }
    }
    mem_free(buf);
    if (S.Rate < -10 || S.Rate > 10) S.Rate = 2;
    if (S.Volume < 0 || S.Volume > 100) S.Volume = 100;
    if (S.ToneVolume < 0 || S.ToneVolume > 100) S.ToneVolume = 70;
    if (S.DuckLevel < 10 || S.DuckLevel > 100) S.DuckLevel = 60;
    if (S.ModLang < 0 || S.ModLang > 2) S.ModLang = 0;
#define LIM(k, a, b, d) if (S.k < a || S.k > b) S.k = d;
    LIM(PadL3, 0, 4, 1) LIM(PadR3, 0, 4, 2) LIM(HealthSay, 0, 2, 1) LIM(LineTol, 4, 30, 12) LIM(PlayerNo, 0, 4, 0) LIM(ControlsMode, 0, 2, 1) LIM(Output, 0, 2, 0)
    LIM(VolEnemy, 0, 150, 100) LIM(VolBoss, 0, 150, 100) LIM(VolItems, 0, 150, 100) LIM(VolHealth, 0, 150, 100) LIM(VolEdge, 0, 150, 100)
}

void settings_save(void) {
    WCHAR p[PATHMAX];
    HANDLE h;
    SB b;
    Field f[80];
    int nf, i;
    DWORD w;
    sb_init(&b);
    sb_add(&b, "[" MOD_NAME "]\r\n");
    nf = fields(f);
    for (i = 0; i < nf; i++) {
        if (f[i].ip) sb_addf(&b, "%s=%d\r\n", f[i].key, *f[i].ip);
        else sb_addf(&b, "%s=%s\r\n", f[i].key, f[i].sp);
    }
    path_mod(p, MOD_NAME ".ini");
    h = CreateFileW(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE) {
        WriteFile(h, b.p, b.len, &w, 0);
        CloseHandle(h);
    }
    sb_free(&b);
}
