/* Tiny runtime for the freestanding DLL. */
#pragma once
#include "win.h"
#include <stdarg.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t i32;

void* memcpy(void* d, const void* s, size_t n);
void* memset(void* d, int c, size_t n);
void* memmove(void* d, const void* s, size_t n);
int memcmp(const void* a, const void* b, size_t n);

void* mem_alloc(size_t n);          /* zeroed */
void* mem_realloc(void* p, size_t n);
void mem_free(void* p);

int str_len(const char* s);
int wstr_len(const WCHAR* s);
void str_cpy(char* d, int cap, const char* s);
void str_cat(char* d, int cap, const char* s);
int str_eq(const char* a, const char* b);
int str_ieq(const char* a, const char* b);
int str_starts(const char* s, const char* prefix);
int str_istarts(const char* s, const char* prefix);
const char* str_find(const char* s, const char* sub);
const char* str_ifind(const char* s, const char* sub);
char* str_dup(const char* s);
int str_to_int(const char* s, int def);
void str_trim(char* s);
void str_lower(char* s);
int to_lower(int c);

void wstr_cpy(WCHAR* d, int cap, const WCHAR* s);
void wstr_cat(WCHAR* d, int cap, const WCHAR* s);
void wstr_cat_a(WCHAR* d, int cap, const char* ascii);

int fmtv(char* out, int cap, const char* f, va_list ap);
int fmt(char* out, int cap, const char* f, ...);

/* UTF-8 <-> UTF-16 */
int utf8_to_w(const char* s, WCHAR* out, int cap);
int w_to_utf8(const WCHAR* s, int wlen, char* out, int cap);

int base64_enc(const u8* in, int n, char* out, int cap);

/* growable string */
typedef struct { char* p; int len; int cap; } SB;
void sb_init(SB* b);
void sb_free(SB* b);
void sb_clear(SB* b);
void sb_add(SB* b, const char* s);
void sb_addn(SB* b, const char* s, int n);
void sb_addf(SB* b, const char* f, ...);
void sb_addc(SB* b, char c);

u32 tick_ms(void);
double now_s(void);
