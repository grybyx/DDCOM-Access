#include "rt.h"

int _fltused = 0;

void* memcpy(void* d, const void* s, size_t n) {
    u8* a = (u8*)d; const u8* b = (const u8*)s;
    while (n--) *a++ = *b++;
    return d;
}
void* memset(void* d, int c, size_t n) {
    u8* a = (u8*)d;
    while (n--) *a++ = (u8)c;
    return d;
}
void* memmove(void* d, const void* s, size_t n) {
    u8* a = (u8*)d; const u8* b = (const u8*)s;
    if (a < b) { while (n--) *a++ = *b++; }
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
int memcmp(const void* x, const void* y, size_t n) {
    const u8* a = (const u8*)x; const u8* b = (const u8*)y;
    for (; n; n--, a++, b++) if (*a != *b) return *a < *b ? -1 : 1;
    return 0;
}

static HANDLE g_heap;
void* mem_alloc(size_t n) {
    if (!g_heap) g_heap = GetProcessHeap();
    return HeapAlloc(g_heap, 8 /*HEAP_ZERO_MEMORY*/, n ? n : 1);
}
void* mem_realloc(void* p, size_t n) {
    if (!p) return mem_alloc(n);
    if (!g_heap) g_heap = GetProcessHeap();
    return HeapReAlloc(g_heap, 8, p, n ? n : 1);
}
void mem_free(void* p) { if (p) HeapFree(g_heap ? g_heap : GetProcessHeap(), 0, p); }

int str_len(const char* s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
int wstr_len(const WCHAR* s) { int n = 0; if (!s) return 0; while (s[n]) n++; return n; }
void str_cpy(char* d, int cap, const char* s) {
    int i = 0; if (cap <= 0) return; if (!s) s = "";
    while (s[i] && i < cap - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}
void str_cat(char* d, int cap, const char* s) { int n = str_len(d); if (n < cap) str_cpy(d + n, cap - n, s); }
int to_lower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
int str_eq(const char* a, const char* b) {
    if (!a || !b) return a == b;
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
int str_ieq(const char* a, const char* b) {
    if (!a || !b) return a == b;
    while (*a && to_lower((u8)*a) == to_lower((u8)*b)) { a++; b++; }
    return to_lower((u8)*a) == to_lower((u8)*b);
}
int str_starts(const char* s, const char* p) {
    if (!s || !p) return 0;
    while (*p) { if (*s != *p) return 0; s++; p++; }
    return 1;
}
int str_istarts(const char* s, const char* p) {
    if (!s || !p) return 0;
    while (*p) { if (to_lower((u8)*s) != to_lower((u8)*p)) return 0; s++; p++; }
    return 1;
}
const char* str_find(const char* s, const char* sub) {
    if (!s || !sub) return 0;
    if (!*sub) return s;
    for (; *s; s++) if (str_starts(s, sub)) return s;
    return 0;
}
const char* str_ifind(const char* s, const char* sub) {
    if (!s || !sub) return 0;
    if (!*sub) return s;
    for (; *s; s++) if (str_istarts(s, sub)) return s;
    return 0;
}
char* str_dup(const char* s) {
    int n = str_len(s);
    char* p = (char*)mem_alloc(n + 1);
    if (p) memcpy(p, s ? s : "", n + 1);
    return p;
}
int str_to_int(const char* s, int def) {
    int neg = 0, v = 0, any = 0;
    if (!s) return def;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; any = 1; }
    return any ? (neg ? -v : v) : def;
}
void str_trim(char* s) {
    int n = str_len(s), i = 0;
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    if (i) memmove(s, s + i, n - i + 1);
}
void str_lower(char* s) { for (; s && *s; s++) *s = (char)to_lower((u8)*s); }

void wstr_cpy(WCHAR* d, int cap, const WCHAR* s) {
    int i = 0; if (cap <= 0) return;
    while (s && s[i] && i < cap - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}
void wstr_cat(WCHAR* d, int cap, const WCHAR* s) { int n = wstr_len(d); if (n < cap) wstr_cpy(d + n, cap - n, s); }
void wstr_cat_a(WCHAR* d, int cap, const char* a) {
    int n = wstr_len(d);
    while (*a && n < cap - 1) d[n++] = (WCHAR)(u8)*a++;
    d[n] = 0;
}

/* ---- formatting ---- */
static void put(char* out, int cap, int* n, char c) { if (*n < cap - 1) out[*n] = c; (*n)++; }
static void put_s(char* out, int cap, int* n, const char* s, int width, int left) {
    int l = str_len(s), i;
    if (!left) for (i = l; i < width; i++) put(out, cap, n, ' ');
    while (*s) put(out, cap, n, *s++);
    if (left) for (i = l; i < width; i++) put(out, cap, n, ' ');
}
static void put_u(char* out, int cap, int* n, u32 v, int base, int upper, int width, char padc) {
    char tmp[16]; int i = 0;
    const char* dig = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    do { tmp[i++] = dig[v % base]; v /= base; } while (v && i < 15);
    while (i < width && i < 15) tmp[i++] = padc;
    while (i) put(out, cap, n, tmp[--i]);
}
int fmtv(char* out, int cap, const char* f, va_list ap) {
    int n = 0;
    for (; *f; f++) {
        if (*f != '%') { put(out, cap, &n, *f); continue; }
        f++;
        int left = 0; char padc = ' '; int width = 0, prec = -1;
        if (*f == '-') { left = 1; f++; }
        if (*f == '0') { padc = '0'; f++; }
        while (*f >= '0' && *f <= '9') { width = width * 10 + (*f - '0'); f++; }
        if (*f == '.') { f++; prec = 0; while (*f >= '0' && *f <= '9') { prec = prec * 10 + (*f - '0'); f++; } }
        switch (*f) {
        case 'd': case 'i': {
            int v = va_arg(ap, int);
            if (v < 0) { put(out, cap, &n, '-'); put_u(out, cap, &n, (u32)(-(int64_t)v), 10, 0, width ? width - 1 : 0, padc); }
            else put_u(out, cap, &n, (u32)v, 10, 0, width, padc);
            break; }
        case 'u': put_u(out, cap, &n, va_arg(ap, u32), 10, 0, width, padc); break;
        case 'x': put_u(out, cap, &n, va_arg(ap, u32), 16, 0, width, padc); break;
        case 'X': put_u(out, cap, &n, va_arg(ap, u32), 16, 1, width, padc); break;
        case 'p': put(out, cap, &n, '0'); put(out, cap, &n, 'x'); put_u(out, cap, &n, (u32)(uintptr_t)va_arg(ap, void*), 16, 0, 8, '0'); break;
        case 'c': put(out, cap, &n, (char)va_arg(ap, int)); break;
        case 's': { const char* s = va_arg(ap, const char*); put_s(out, cap, &n, s ? s : "(null)", width, left); break; }
        case 'S': { const WCHAR* w = va_arg(ap, const WCHAR*); char tmp[512]; w_to_utf8(w ? w : (const WCHAR*)L"", -1, tmp, sizeof tmp); put_s(out, cap, &n, tmp, width, left); break; }
        case 'f': {
            double v = va_arg(ap, double);
            if (prec < 0) prec = 2;
            if (v < 0) { put(out, cap, &n, '-'); v = -v; }
            double m = 1; int i; for (i = 0; i < prec; i++) m *= 10;
            double r = v * m + 0.5;
            if (r > 4000000000.0) r = 4000000000.0;
            u32 t = (u32)r; u32 ip = (u32)(t / (u32)m); u32 fp = t - ip * (u32)m;
            put_u(out, cap, &n, ip, 10, 0, 0, ' ');
            if (prec > 0) { put(out, cap, &n, '.'); put_u(out, cap, &n, fp, 10, 0, prec, '0'); }
            break; }
        case '%': put(out, cap, &n, '%'); break;
        case 0: f--; break;
        default: put(out, cap, &n, *f); break;
        }
    }
    if (cap > 0) out[n < cap ? n : cap - 1] = 0;
    return n;
}
int fmt(char* out, int cap, const char* f, ...) {
    va_list ap; va_start(ap, f); int r = fmtv(out, cap, f, ap); va_end(ap); return r;
}

int utf8_to_w(const char* s, WCHAR* out, int cap) {
    int r = MultiByteToWideChar(65001, 0, s, -1, out, cap);
    if (r <= 0) { if (cap) out[0] = 0; return 0; }
    out[cap - 1] = 0;
    return r - 1;
}
int w_to_utf8(const WCHAR* s, int wlen, char* out, int cap) {
    int r = WideCharToMultiByte(65001, 0, s, wlen, out, cap - 1, 0, 0);
    if (r < 0) r = 0;
    if (r > cap - 1) r = cap - 1;
    out[r] = 0;
    if (wlen < 0 && r > 0 && out[r - 1] == 0) r--;
    return r;
}

int base64_enc(const u8* in, int n, char* out, int cap) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int o = 0, i;
    for (i = 0; i + 2 < n; i += 3) {
        if (o + 4 >= cap) break;
        u32 v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];
        out[o++] = T[(v >> 18) & 63]; out[o++] = T[(v >> 12) & 63]; out[o++] = T[(v >> 6) & 63]; out[o++] = T[v & 63];
    }
    if (i < n && o + 4 < cap) {
        u32 v = in[i] << 16; if (i + 1 < n) v |= in[i + 1] << 8;
        out[o++] = T[(v >> 18) & 63]; out[o++] = T[(v >> 12) & 63];
        out[o++] = (i + 1 < n) ? T[(v >> 6) & 63] : '=';
        out[o++] = '=';
    }
    out[o] = 0;
    return o;
}

void sb_init(SB* b) { b->p = 0; b->len = 0; b->cap = 0; }
void sb_free(SB* b) { mem_free(b->p); sb_init(b); }
void sb_clear(SB* b) { b->len = 0; if (b->p) b->p[0] = 0; }
static void sb_grow(SB* b, int need) {
    if (b->len + need + 1 <= b->cap) return;
    int nc = b->cap ? b->cap * 2 : 256;
    while (nc < b->len + need + 1) nc *= 2;
    b->p = (char*)mem_realloc(b->p, nc);
    b->cap = nc;
}
void sb_addn(SB* b, const char* s, int n) {
    if (n <= 0) return;
    sb_grow(b, n);
    memcpy(b->p + b->len, s, n);
    b->len += n; b->p[b->len] = 0;
}
void sb_add(SB* b, const char* s) { sb_addn(b, s, str_len(s)); }
void sb_addc(SB* b, char c) { sb_addn(b, &c, 1); }
void sb_addf(SB* b, const char* f, ...) {
    char tmp[2048]; va_list ap; va_start(ap, f); int n = fmtv(tmp, sizeof tmp, f, ap); va_end(ap);
    if (n > (int)sizeof tmp - 1) n = sizeof tmp - 1;
    sb_addn(b, tmp, n);
}

u32 tick_ms(void) { return GetTickCount(); }
double now_s(void) {
    static LONGLONG freq;
    LONGLONG c;
    if (!freq) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    /* avoid 64-bit division helper: convert to double first */
    return (double)c / (double)freq;
}
