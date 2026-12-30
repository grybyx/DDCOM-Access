/* Vectored exception handler: protects Flash reads (jump back like longjmp) and logs crashes. */
#include "mod.h"

typedef struct { u32 ebx, esi, edi, ebp, esp, eip; } GuardBuf;
int guard_setjmp(GuardBuf* b);

typedef struct { u32 code, flags; void* rec; void* addr; u32 nparams; uintptr_t info[15]; } ExcRecord;
typedef struct { ExcRecord* rec; u8* ctx; } ExcPointers;

#define CTX_EDI 0x9C
#define CTX_ESI 0xA0
#define CTX_EBX 0xA4
#define CTX_EAX 0xB0
#define CTX_EBP 0xB4
#define CTX_EIP 0xB8
#define CTX_ESP 0xC4

static GuardBuf g_buf[4];
static volatile int g_depth;
static volatile DWORD g_guardTid;
static int g_logged;
static uintptr_t g_selfLo, g_selfHi, g_exeLo, g_exeHi;
int g_guardFaults;

static void mod_range(HMODULE m, uintptr_t* lo, uintptr_t* hi) {
    u8* b = (u8*)m;
    u32 pe = *(u32*)(b + 0x3c);
    *lo = (uintptr_t)b;
    *hi = (uintptr_t)b + *(u32*)(b + pe + 0x50);
}

static void where(uintptr_t a, char* out, int cap) {
    MEMORY_BASIC_INFORMATION mbi;
    if (a >= g_selfLo && a < g_selfHi) { fmt(out, cap, "M+%x", (u32)(a - g_selfLo)); return; }
    if (a >= g_exeLo && a < g_exeHi) { fmt(out, cap, "S+%x (%x)", (u32)(a - g_exeLo), (u32)(a - g_exeLo + 0x400000)); return; }
    if (VirtualQuery((void*)a, &mbi, sizeof mbi) && mbi.AllocationBase) {
        WCHAR name[260]; char n8[300]; int i, s = 0;
        if (GetModuleFileNameW((HMODULE)mbi.AllocationBase, name, 260)) {
            w_to_utf8(name, -1, n8, sizeof n8);
            for (i = 0; n8[i]; i++) if (n8[i] == '\\') s = i + 1;
            fmt(out, cap, "%s+%x", n8 + s, (u32)(a - (uintptr_t)mbi.AllocationBase));
            return;
        }
    }
    fmt(out, cap, "%x", (u32)a);
}

static long WINAPI veh(ExcPointers* ep) {
    u32 code = ep->rec->code;
    u8* c = ep->ctx;
    int fatal = code == 0xC0000005 || code == 0xC000001D || code == 0xC0000094 || code == 0xC0000096 || code == 0xC00000FD || code == 0xC0000409 || code == 0xC0000374;
    if (!fatal) return 0;   /* EXCEPTION_CONTINUE_SEARCH */
    if (g_depth > 0 && GetCurrentThreadId() == g_guardTid) {
        GuardBuf* b = &g_buf[g_depth - 1];
        char w[200];
        where(*(u32*)(c + CTX_EIP), w, sizeof w);
        logf_("Geschuetzter Zugriff abgefangen: %x bei %s", code, w);
        g_guardFaults++;
        *(u32*)(c + CTX_EBX) = b->ebx; *(u32*)(c + CTX_ESI) = b->esi; *(u32*)(c + CTX_EDI) = b->edi;
        *(u32*)(c + CTX_EBP) = b->ebp; *(u32*)(c + CTX_ESP) = b->esp; *(u32*)(c + CTX_EIP) = b->eip;
        *(u32*)(c + CTX_EAX) = 1;
        g_depth--;
        return -1;   /* EXCEPTION_CONTINUE_EXECUTION */
    }
    if (g_logged < 12) {
        char w[200], line[1200];
        int i, n = 0;
        u32* sp = (u32*)(uintptr_t)*(u32*)(c + CTX_ESP);
        g_logged++;
        where(*(u32*)(c + CTX_EIP), w, sizeof w);
        n = fmt(line, sizeof line, "AUSNAHME %x bei %s, Thread %u, Adresse %x, Stapel:", code, w, GetCurrentThreadId(),
                ep->rec->nparams >= 2 ? (u32)ep->rec->info[1] : 0);
        if (mem_readable(sp, 4 * 96)) {
            for (i = 0; i < 96 && n < (int)sizeof line - 40; i++) {
                uintptr_t v = sp[i];
                if ((v >= g_selfLo && v < g_selfHi) || (v >= g_exeLo + 0x1000 && v < g_exeLo + 0x43c000)) {
                    where(v, w, sizeof w);
                    n += fmt(line + n, sizeof line - n, " %s", w);
                }
            }
        }
        logf_("%s", line);
    }
    return 0;
}

void guard_install(HMODULE self) {
    mod_range(self, &g_selfLo, &g_selfHi);
    mod_range(GetModuleHandleW(0), &g_exeLo, &g_exeHi);
    AddVectoredExceptionHandler(1, (void*)veh);
}

/* runs fn(arg) protected; returns 0 if it faulted */
int guarded(void (*fn)(void*), void* arg) {
    volatile int ok = 1;
    if (g_depth >= 4) { fn(arg); return 1; }
    g_guardTid = GetCurrentThreadId();
    if (guard_setjmp(&g_buf[g_depth])) {
        ok = 0;   /* g_depth already decremented by the handler */
    } else {
        g_depth++;
        fn(arg);
        g_depth--;
    }
    return ok;
}
