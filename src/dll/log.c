/* Logging: main log and dated protocol files. */
#include "mod.h"

static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_cs;
static int g_csInit;

void time_stamp(char* out, int cap) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    fmt(out, cap, "%02d:%02d:%02d.%03d", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}

static void write_all(HANDLE h, const char* s, int n) {
    DWORD w;
    if (h == INVALID_HANDLE_VALUE || n <= 0) return;
    WriteFile(h, s, n, &w, 0);
}

void log_init(void) {
    WCHAR p[PATHMAX];
    SYSTEMTIME t;
    char line[256];
    if (!g_csInit) { InitializeCriticalSection(&g_cs); g_csInit = 1; }
    path_mod(p, MOD_NAME ".log");
    {
        WCHAR old[PATHMAX];
        path_mod(old, MOD_NAME "_vorher.log");
        MoveFileExW(p, old, 1 /* MOVEFILE_REPLACE_EXISTING */);
    }
    g_log = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    write_all(g_log, "\xEF\xBB\xBF", 3);
    GetLocalTime(&t);
    fmt(line, sizeof line, "%s %s - Start %04d-%02d-%02d %02d:%02d:%02d\r\n", MOD_NAME, MOD_VERSION, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    write_all(g_log, line, str_len(line));
    path_mod(p, "Protokolle");
    CreateDirectoryW(p, 0);
}

static void log_write(const char* msg) {
    char ts[32], line[2300];
    int n;
    if (!g_csInit) return;
    time_stamp(ts, sizeof ts);
    n = fmt(line, sizeof line, "[%s] %s\r\n", ts, msg);
    if (n > (int)sizeof line - 1) n = sizeof line - 1;
    EnterCriticalSection(&g_cs);
    write_all(g_log, line, n);
    LeaveCriticalSection(&g_cs);
}

void logf_(const char* f, ...) {
    char msg[2048];
    va_list ap; va_start(ap, f); fmtv(msg, sizeof msg, f, ap); va_end(ap);
    log_write(msg);
}
void logv(const char* f, ...) {
    char msg[2048];
    if (!S.VerboseLog) return;
    va_list ap; va_start(ap, f); fmtv(msg, sizeof msg, f, ap); va_end(ap);
    log_write(msg);
}

/* protocol files: kept open per name */
typedef struct { char name[32]; HANDLE h; int day; } ProtoFile;
static ProtoFile g_pf[16];

static HANDLE proto_handle(const char* name) {
    SYSTEMTIME t;
    int i, free = -1;
    GetLocalTime(&t);
    for (i = 0; i < 16; i++) {
        if (g_pf[i].h && str_eq(g_pf[i].name, name)) {
            if (g_pf[i].day == t.wDay) return g_pf[i].h;
            CloseHandle(g_pf[i].h); g_pf[i].h = 0; free = i; break;
        }
        if (!g_pf[i].h && free < 0) free = i;
    }
    if (free < 0) return INVALID_HANDLE_VALUE;
    {
        char rel[128]; WCHAR p[PATHMAX]; HANDLE h;
        fmt(rel, sizeof rel, "Protokolle\\%s_%04d-%02d-%02d.txt", name, t.wYear, t.wMonth, t.wDay);
        path_mod(p, rel);
        h = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
        if (h == INVALID_HANDLE_VALUE) return h;
        if (SetFilePointer(h, 0, 0, FILE_END) == 0) write_all(h, "\xEF\xBB\xBF", 3);
        {
            char head[160];
            fmt(head, sizeof head, "==== %s %s, Sitzung %02d:%02d:%02d ====\r\n", MOD_NAME, MOD_VERSION, t.wHour, t.wMinute, t.wSecond);
            write_all(h, head, str_len(head));
        }
        str_cpy(g_pf[free].name, sizeof g_pf[free].name, name);
        g_pf[free].h = h;
        g_pf[free].day = t.wDay;
        return h;
    }
}

void proto(const char* name, const char* f, ...) {
    char msg[4096], line[4200], ts[32];
    int n;
    HANDLE h;
    if (!g_csInit || !(S.VerboseLog || (S.RamLog && str_eq(name, "ram")))) return;
    {   va_list ap; va_start(ap, f); fmtv(msg, sizeof msg, f, ap); va_end(ap); }
    time_stamp(ts, sizeof ts);
    n = fmt(line, sizeof line, "[%s] %s\r\n", ts, msg);
    if (n > (int)sizeof line - 1) n = sizeof line - 1;
    EnterCriticalSection(&g_cs);
    h = proto_handle(name);
    write_all(h, line, n);
    LeaveCriticalSection(&g_cs);
}

void proto_raw(const char* name, const char* text, int len) {
    HANDLE h;
    if (!g_csInit) return;
    EnterCriticalSection(&g_cs);
    h = proto_handle(name);
    write_all(h, text, len);
    LeaveCriticalSection(&g_cs);
}
