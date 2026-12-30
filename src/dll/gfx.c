/* Scaleform GFx 4 (AS2) hooks: ExternalInterface callbacks, Movie::Invoke,
 * reading menu selections via GetVariable/GetMember, Flash tree dumps,
 * translation of game text keys. All addresses for ManaGame.exe (Steam, 2025-01-04). */
#include "mod.h"

/* ---------------- addresses (image base 0x400000, no ASLR) ---------------- */
#define VT_EI_GENERIC   0x8419d0   /* ManaGenericEIHandler vtable, slot 1 = Callback */
#define VT_EI_GLOBAL    0x8419dc   /* ManaGlobalEIHandler vtable, slot 1 = Callback */
#define FN_EI_GENERIC   0x4ff410
#define FN_EI_GLOBAL    0x4fb9c0
#define THUNK_GETVAR    0x5907c0   /* MovieImpl::GetVariable thunk (root->vt[0xa8]) */
#define THUNK_INVOKE    0x590880   /* MovieImpl::Invoke(path, presult, args, n) thunk (root->vt[0xc4]) */
#define OI_VTABLE       0x8f11d0   /* AS2 ObjectInterface vtable */

static u32 g_delta;   /* relocation delta if the exe was rebased */
#define A(x) ((uintptr_t)(x) + g_delta)

/* ---------------- GFx::Value ---------------- */
typedef struct GValue {
    void* oi;
    u32 type;
    union { double n; int32_t i; u32 u; u8 b; const char* s; const char** sm; const WCHAR* ws; void* data; } v;
    u32 aux;
    u32 pad;
} GValue;

enum { VT_UNDEF = 0, VT_NULL = 1, VT_BOOL = 2, VT_INT = 3, VT_UINT = 4, VT_NUM = 5, VT_STR = 6, VT_STRW = 7,
       VT_OBJ = 8, VT_ARR = 9, VT_DOBJ = 10, VT_CLOSURE = 11 };
#define VT(v) ((v)->type & 0x8F & 0x0F)
#define MANAGED(v) (((v)->type & 0x40) != 0)

typedef void (THISCALL *OI_Release_t)(void* oi, GValue* v, void* data);
typedef u8   (THISCALL *OI_GetMember_t)(void* oi, void* data, const char* name, GValue* out, int isdobj);
typedef void (THISCALL *OI_Visit_t)(void* oi, void* data, void* visitor, int isdobj);
typedef u32  (THISCALL *OI_ArraySize_t)(void* oi, void* data);
typedef u8   (THISCALL *OI_GetElement_t)(void* oi, void* data, u32 idx, GValue* out);
typedef u8   (THISCALL *OI_GetText_t)(void* oi, void* data, GValue* out, int html);
typedef u8   (THISCALL *OI_Invoke_t)(void* oi, void* data, GValue* res, const char* name, const GValue* args, u32 n, int isdobj);
typedef u8   (THISCALL *GetVariable_t)(void* movie, GValue* out, const char* path);
typedef u8   (THISCALL *RootInvoke_t)(void* root, const char* path, GValue* res, const GValue* args, u32 n);
typedef void (THISCALL *EICallback_t)(void* self, void* movie, const char* method, const GValue* args, u32 argc);

static void** oi_vt(const GValue* v) { return v->oi ? *(void***)v->oi : 0; }
static int oi_ok(const GValue* v) {
    static int warned;
    void** vt = oi_vt(v);
    if (vt && (uintptr_t)vt == A(OI_VTABLE)) return 1;
    if (vt && warned < 5) { warned++; logf_("Unbekanntes ObjectInterface %p (Typ %x)", vt, v->type); }
    return 0;
}

static void val_init(GValue* v) { memset(v, 0, sizeof *v); }
static void val_release(GValue* v) {
    if (MANAGED(v) && v->oi && oi_ok(v)) ((OI_Release_t)oi_vt(v)[2])(v->oi, v, v->v.data);
    val_init(v);
}
static int is_obj(const GValue* v) { int t = VT(v); return t == VT_OBJ || t == VT_ARR || t == VT_DOBJ; }
static const char* val_str(const GValue* v) {
    if (VT(v) != VT_STR) return 0;
    if (MANAGED(v)) return v->v.sm ? *v->v.sm : 0;
    return v->v.s;
}
static int val_num(const GValue* v, double* out) {
    switch (VT(v)) {
    case VT_INT: *out = v->v.i; return 1;
    case VT_UINT: *out = v->v.u; return 1;
    case VT_NUM: *out = v->v.n; return 1;
    case VT_BOOL: *out = v->v.b; return 1;
    }
    return 0;
}
static int get_member(const GValue* obj, const char* name, GValue* out) {
    val_init(out);
    if (!is_obj(obj) || !oi_ok(obj)) return 0;
    if (!((OI_GetMember_t)oi_vt(obj)[4])(obj->oi, obj->v.data, name, out, VT(obj) == VT_DOBJ)) { val_init(out); return 0; }
    return VT(out) != VT_UNDEF;
}
/* calls an AS2 method without arguments (only while the VM is idle: from the main tick) */
static int call_method(const GValue* obj, const char* name, GValue* out) {
    val_init(out);
    if (!is_obj(obj) || !oi_ok(obj)) return 0;
    if (!((OI_Invoke_t)oi_vt(obj)[6])(obj->oi, obj->v.data, out, name, 0, 0, VT(obj) == VT_DOBJ)) { val_init(out); return 0; }
    return VT(out) != VT_UNDEF;
}
static int get_element(const GValue* arr, u32 idx, GValue* out) {
    val_init(out);
    if (VT(arr) != VT_ARR || !oi_ok(arr)) return 0;
    if (!((OI_GetElement_t)oi_vt(arr)[12])(arr->oi, arr->v.data, idx, out)) { val_init(out); return 0; }
    return 1;
}
static int array_size(const GValue* arr) {
    if (VT(arr) != VT_ARR || !oi_ok(arr)) return -1;
    return (int)((OI_ArraySize_t)oi_vt(arr)[10])(arr->oi, arr->v.data);
}
/* text of a TextField (or "text" member otherwise) into utf8 buffer */
static int get_text(const GValue* dobj, char* out, int cap) {
    GValue t;
    out[0] = 0;
    if (VT(dobj) != VT_DOBJ || !oi_ok(dobj)) return 0;
    val_init(&t);
    if (((OI_GetText_t)oi_vt(dobj)[32])(dobj->oi, dobj->v.data, &t, 0)) {
        const char* s = val_str(&t);
        if (s) str_cpy(out, cap, s);
        else if (VT(&t) == VT_STRW && t.v.ws) w_to_utf8(t.v.ws, -1, out, cap);
    }
    val_release(&t);
    return out[0] != 0;
}
static int get_var(void* movie, const char* path, GValue* out) {
    val_init(out);
    if (!movie) return 0;
    if (!((GetVariable_t)A(THUNK_GETVAR))(movie, out, path)) { val_init(out); return 0; }
    return VT(out) != VT_UNDEF && VT(out) != VT_NULL;
}

/* ---------------- object visitor ---------------- */
typedef void (*VisitFn)(void* ctx, const char* name, const GValue* v);
typedef struct { void** vt; VisitFn fn; void* ctx; } Visitor;
static void* THISCALL vis_dtor(Visitor* self, u32 flags) { (void)flags; return self; }
static u8 THISCALL vis_as3(Visitor* self) { (void)self; return 0; }
static void THISCALL vis_visit(Visitor* self, const char* name, const GValue* v) { if (self->fn) self->fn(self->ctx, name, v); }
static void* g_visVt[3];
static void visit_members(const GValue* obj, VisitFn fn, void* ctx) {
    Visitor vis;
    if (!is_obj(obj) || !oi_ok(obj)) return;
    g_visVt[0] = (void*)vis_dtor; g_visVt[1] = (void*)vis_as3; g_visVt[2] = (void*)vis_visit;
    vis.vt = g_visVt; vis.fn = fn; vis.ctx = ctx;
    ((OI_Visit_t)oi_vt(obj)[9])(obj->oi, obj->v.data, &vis, VT(obj) == VT_DOBJ);
}

/* ---------------- translation table (cache written by the speech server) ---------------- */
typedef struct { char* key; char* val; } LocEnt;
static LocEnt* g_loc;
static int g_locCap, g_locCount;
static char g_locSfx[4];
static char* g_locBuf;

static u32 hash_s(const char* s) { u32 h = 2166136261u; while (*s) { h ^= (u8)*s++; h *= 16777619u; } return h; }
const char* loc_lookup(const char* key) {
    u32 h, i;
    if (!g_loc || !key || !*key) return 0;
    h = hash_s(key);
    for (i = 0; i < (u32)g_locCap; i++) {
        LocEnt* e = &g_loc[(h + i) & (g_locCap - 1)];
        if (!e->key) return 0;
        if (str_eq(e->key, key)) return e->val;
    }
    return 0;
}
static void loc_load(const char* sfx) {
    WCHAR p[PATHMAX];
    char rel[64];
    HANDLE h;
    DWORD size, rd = 0;
    int lines = 0;
    char* s;
    fmt(rel, sizeof rel, "cache\\loc_%s.txt", sfx);
    path_mod(p, rel);
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) { logf_("Uebersetzung %s nicht gefunden", sfx); return; }
    size = GetFileSize(h, 0);
    mem_free(g_locBuf); mem_free(g_loc);
    g_locBuf = (char*)mem_alloc(size + 1);
    ReadFile(h, g_locBuf, size, &rd, 0);
    CloseHandle(h);
    g_locBuf[rd] = 0;
    for (s = g_locBuf; *s; s++) if (*s == '\n') lines++;
    g_locCap = 1024;
    while (g_locCap < lines * 2 + 16) g_locCap *= 2;
    g_loc = (LocEnt*)mem_alloc(sizeof(LocEnt) * g_locCap);
    g_locCount = 0;
    s = g_locBuf;
    while (*s) {
        char* e = s; char* tab;
        while (*e && *e != '\n') e++;
        if (*e) *e++ = 0;
        if (e - 2 >= s && e[-2] == '\r') e[-2] = 0;
        tab = (char*)str_find(s, "\t");
        if (tab) {
            u32 hh, i;
            *tab = 0;
            hh = hash_s(s);
            for (i = 0; i < (u32)g_locCap; i++) {
                LocEnt* en = &g_loc[(hh + i) & (g_locCap - 1)];
                if (!en->key) { en->key = s; en->val = tab + 1; g_locCount++; break; }
                if (str_eq(en->key, s)) break;
            }
        }
        s = e;
    }
    str_cpy(g_locSfx, sizeof g_locSfx, sfx);
    logf_("Uebersetzung %s geladen: %d Eintraege", sfx, g_locCount);
}
void loc_tick(void) {
    static u32 last;
    const char* sfx;
    if (tick_ms() - last < 300) return;
    last = tick_ms();
    if (game_lang_index() < 0) return;
    sfx = game_lang_suffix();
    if (str_eq(sfx, g_locSfx)) return;
    if (sp_loc_ready(sfx)) loc_load(sfx);
}

/* "ARCADE-MODUS" -> "Arcade-modus": some voices spell out words in capitals */
static int is_up(const u8* p, int* len) {
    if (p[0] >= 'A' && p[0] <= 'Z') { *len = 1; return 1; }
    if (p[0] == 0xC3 && (p[1] == 0x84 || p[1] == 0x96 || p[1] == 0x9C)) { *len = 2; return 1; }
    return 0;
}
static int is_letter(const u8* p, int* len) {
    if (is_up(p, len)) return 1;
    if ((p[0] >= 'a' && p[0] <= 'z')) { *len = 1; return 1; }
    if (p[0] == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF) { *len = 2; return 1; }
    return 0;
}
static void soften_caps(char* s) {
    static const char* keep[] = { "GGPO", "XP", "SP", "VP", "PC", "CPU", "HP", "OK", "DLC", "PSN", "ID", "UI", "TV", "EP", "SM", 0 };
    u8* p = (u8*)s;
    int words = 0;
    while (*p) {
        int l, total = 0, upper = 1, letters = 0;
        u8* w = p;
        while (is_letter(p, &l)) { int ul; if (!is_up(p, &ul) && !(p[0] == 0xC3 && p[1] == 0x9F)) upper = 0; p += l; total += l; letters++; }
        if (letters >= 2 && upper) {
            int i, keepIt = 0;
            for (i = 0; keep[i]; i++) if (str_len(keep[i]) == total && memcmp(keep[i], w, total) == 0) keepIt = 1;
            if (!keepIt) {
                u8* q = w;
                /* short words in the middle of a phrase (UND, VON, DER) all lower case, else Capitalized */
                int first = !(letters <= 3 && words > 0);
                while (q < p) {
                    if (q[0] == 0xC3) { if (!first && q[1] >= 0x80 && q[1] <= 0x9E && q[1] != 0x97) q[1] += 0x20; q += 2; }
                    else { if (!first && q[0] >= 'A' && q[0] <= 'Z') q[0] += 32; q++; }
                    first = 0;
                }
            }
        }
        if (letters) words++;
        else p++;
    }
}

/* clean up text for speech: translate keys, remove markup and line breaks */
static void clean_text(const char* in, char* out, int cap) {
    const char* tr = 0;
    int n = 0, inTag = 0;
    char c;
    out[0] = 0;
    if (!in) return;
    if (in[0] == '%' || (in[0] >= 'A' && in[0] <= 'Z')) tr = loc_lookup(in);
    if (tr) in = tr;
    while ((c = *in++) != 0 && n < cap - 1) {
        if (c == '<') { inTag = 1; continue; }
        if (c == '>' && inTag) { inTag = 0; continue; }
        if (inTag) continue;
        if (c == '\\' && (*in == 'n' || *in == 'r')) { in++; c = ' '; }
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ' && (n == 0 || out[n - 1] == ' ')) continue;
        out[n++] = c;
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = 0;
    /* keys that were not found stay unspoken */
    if (out[0] == '%' && !str_find(out, " ")) out[0] = 0;
    soften_caps(out);
}

/* ---------------- value formatting for the protocol ---------------- */
typedef struct { SB* sb; int depth; int count; } FmtCtx;
static void fmt_val(SB* sb, const GValue* v, int depth);
static void fmt_member(void* c, const char* name, const GValue* v) {
    FmtCtx* fc = (FmtCtx*)c;
    if (fc->count++ > 40 || fc->sb->len > 6000) return;
    if (fc->count > 1) sb_add(fc->sb, ", ");
    sb_addf(fc->sb, "%s:", name);
    fmt_val(fc->sb, v, fc->depth);
}
static void fmt_val(SB* sb, const GValue* v, int depth) {
    double d;
    const char* s;
    switch (VT(v)) {
    case VT_UNDEF: sb_add(sb, "undef"); return;
    case VT_NULL: sb_add(sb, "null"); return;
    case VT_BOOL: sb_add(sb, v->v.b ? "true" : "false"); return;
    case VT_STR: s = val_str(v); sb_addc(sb, '"'); sb_add(sb, s ? s : ""); sb_addc(sb, '"'); return;
    case VT_STRW: { char tmp[512]; w_to_utf8(v->v.ws, -1, tmp, sizeof tmp); sb_addf(sb, "w\"%s\"", tmp); return; }
    case VT_CLOSURE: sb_add(sb, "closure"); return;
    }
    if (val_num(v, &d)) { char t[40]; fmt(t, sizeof t, "%f", d); sb_add(sb, t); return; }
    if (VT(v) == VT_ARR) {
        int n = array_size(v), i;
        sb_addf(sb, "[%d", n);
        if (depth < 3) for (i = 0; i < n && i < 12; i++) { GValue e; sb_add(sb, i ? ", " : ": "); if (get_element(v, i, &e)) { fmt_val(sb, &e, depth + 1); val_release(&e); } }
        sb_add(sb, "]");
        return;
    }
    if (VT(v) == VT_DOBJ) {
        char t[256];
        if (get_text(v, t, sizeof t)) { sb_addf(sb, "dobj(text=\"%s\")", t); return; }
    }
    if (depth >= 3) { sb_add(sb, VT(v) == VT_DOBJ ? "dobj" : "obj"); return; }
    {
        FmtCtx fc; fc.sb = sb; fc.depth = depth + 1; fc.count = 0;
        sb_add(sb, VT(v) == VT_DOBJ ? "dobj{" : "{");
        visit_members(v, fmt_member, &fc);
        sb_add(sb, "}");
    }
}

/* collect speakable strings from a value (depth limited) */
typedef struct { SB* sb; int depth; } CollCtx;
static void collect_strings(SB* sb, const GValue* v, int depth);
static int skip_member(const char* name) {
    static const char* skip[] = { "type", "id", "platform", "imgPath", "imgPathLocked", "imgPathUnlocked", "charPath", "button", "btn", "keyName", "controller", "controllerActive", "icon", "frame", "color", "levelColor", 0 };
    int i;
    for (i = 0; skip[i]; i++) if (str_eq(name, skip[i])) return 1;
    return 0;
}
static void coll_member(void* c, const char* name, const GValue* v) {
    CollCtx* cc = (CollCtx*)c;
    if (skip_member(name)) return;
    collect_strings(cc->sb, v, cc->depth);
}
static void collect_strings(SB* sb, const GValue* v, int depth) {
    if (VT(v) == VT_STR) {
        char t[1024];
        clean_text(val_str(v), t, sizeof t);
        if (t[0] && !str_find(sb->p ? sb->p : "", t)) { if (sb->len) sb_add(sb, ". "); sb_add(sb, t); }
        return;
    }
    if (depth >= 3) return;
    if (VT(v) == VT_ARR) {
        int n = array_size(v), i;
        for (i = 0; i < n && i < 16; i++) { GValue e; if (get_element(v, i, &e)) { collect_strings(sb, &e, depth + 1); val_release(&e); } }
        return;
    }
    if (VT(v) == VT_OBJ) {
        CollCtx cc; cc.sb = sb; cc.depth = depth + 1;
        visit_members(v, coll_member, &cc);
    }
}

/* ---------------- movies ---------------- */
typedef struct {
    void* movie;
    u32 seen;
    char selPath[200];     /* path to the object with currentSelection/btnArray */
    u32 searchedAt;
    int lastIdx;
    char lastLabel[300];
} MovieInfo;
static MovieInfo g_mov[8];
static void* g_lastMovie;
static void* g_pendMovie;
static u32 g_pendAt;
static int g_pendForce;
static int g_dumpReq;
static char g_lastSel[600];
static char g_lastPopup[1200];
static char g_screen[64];
static u32 g_screenAt;
static u32 g_lastNavAt;
static int g_paused;
static int g_hooksOk;

static MovieInfo* movie_info(void* m) {
    int i, oldest = 0;
    for (i = 0; i < 8; i++) if (g_mov[i].movie == m) { g_mov[i].seen = tick_ms(); return &g_mov[i]; }
    for (i = 1; i < 8; i++) if (g_mov[i].seen < g_mov[oldest].seen) oldest = i;
    memset(&g_mov[oldest], 0, sizeof g_mov[oldest]);
    g_mov[oldest].movie = m;
    g_mov[oldest].seen = tick_ms();
    g_mov[oldest].lastIdx = -1;
    logf_("Flash-Film registriert: %p", m);
    return &g_mov[oldest];
}

static void schedule_read(void* movie, u32 delay, int force) {
    g_pendMovie = movie;
    g_pendAt = tick_ms() + delay;
    if (force) g_pendForce = 1;
}

/* ---------------- label of a menu button ---------------- */
static int button_label(const GValue* btn, char* out, int cap) {
    static const char* direct[] = { "myString", "str", "label", "labelStr", "btnName", "nameStr", "text", 0 };
    static const char* kids[] = { "txt", "mcText", "label", "tf", "txtLabel", "mcLabel", "textField", "mcTxt", 0 };
    GValue m, m2;
    int i;
    out[0] = 0;
    for (i = 0; direct[i]; i++) {
        if (get_member(btn, direct[i], &m)) {
            const char* s = val_str(&m);
            if (s && *s) { clean_text(s, out, cap); }
            val_release(&m);
            if (out[0]) return 1;
        }
    }
    if (get_text(btn, out, cap)) { char t[600]; clean_text(out, t, sizeof t); str_cpy(out, cap, t); if (out[0]) return 1; }
    for (i = 0; kids[i]; i++) {
        if (get_member(btn, kids[i], &m)) {
            if (VT(&m) == VT_DOBJ) {
                char t[600];
                if (get_text(&m, t, sizeof t)) clean_text(t, out, cap);
                if (!out[0] && get_member(&m, "txt", &m2)) { if (get_text(&m2, t, sizeof t)) clean_text(t, out, cap); val_release(&m2); }
            }
            val_release(&m);
            if (out[0]) return 1;
        }
    }
    return 0;
}

/* menu containers: (index member, array member) pairs used by the game's Flash screens */
/* index member, array member, optional condition member (must be true) */
static const char* g_pairs[][3] = {
    { "currentSelection", "btnArray", 0 },        /* main menu (MenuObject), end of match */
    { "btnLoc", "objArr", 0 },                    /* options, house rules */
    { "btnPauseLoc", "objArray2", "optionsFlag" },/* pause menu, options sub list */
    { "btnLoc", "objArray", 0 },                  /* pause menu */
    { "currentSelection", "activeArr", 0 },       /* control configuration */
    { "btnLoc", "chaptersArr", 0 },               /* chapter selection (online) */
    { "difficultyLoc", "difficultyArr", "difficultyOnscreen" }, /* difficulty */
    { 0, 0, 0 }
};
/* frontend sections load into _root.mcLoadLevel, in-game sections into _root.mcHighLevel, pause into _root.pauseMenu */
static const char* g_containers[] = { "_root.mcHighLevel.MenuObject", "_root.mcHighLevel", "_root.pauseMenu", "_root.mcLoadLevel.MenuObject",
                                      "_root.mcLoadLevel", "_root.MenuObject", "_root", 0 };

/* value shown next to an option (toggle/slider): mcToggleDat.txt.txt */
static void element_value(const GValue* el, char* out, int cap) {
    GValue a, b, c;
    out[0] = 0;
    if (!get_member(el, "mcToggleDat", &a)) return;
    if (get_member(&a, "txt", &b)) {
        char t[300];
        if (get_member(&b, "txt", &c)) { if (get_text(&c, t, sizeof t)) clean_text(t, out, cap); val_release(&c); }
        if (!out[0] && get_text(&b, t, sizeof t)) clean_text(t, out, cap);
        val_release(&b);
    }
    val_release(&a);
}

static int element_label(const GValue* el, char* out, int cap) {
    GValue m;
    out[0] = 0;
    if (get_member(el, "myID", &m)) {
        const char* s = val_str(&m);
        if (s && *s) clean_text(s, out, cap);
        val_release(&m);
        if (out[0]) return 1;
    }
    if (button_label(el, out, cap)) return 1;
    if (VT(el) == VT_OBJ || VT(el) == VT_STR) {
        SB sb; sb_init(&sb);
        collect_strings(&sb, el, 1);
        if (sb.len) str_cpy(out, cap, sb.p);
        sb_free(&sb);
    }
    return out[0] != 0;
}

typedef struct { int idx, count, disabled; char label[400]; char value[200]; char path[200]; } Sel;
static const char* arg_member_str(const GValue* args, u32 n, const char* member, char* buf, int cap);

static int read_container(const GValue* obj, Sel* r) {
    int i;
    for (i = 0; g_pairs[i][0]; i++) {
        GValue sel, arr, el, dis;
        double d;
        if (g_pairs[i][2]) {
            GValue c; int ok = 0;
            if (get_member(obj, g_pairs[i][2], &c)) { ok = VT(&c) == VT_BOOL && c.v.b; val_release(&c); }
            if (!ok) continue;
        }
        if (!get_member(obj, g_pairs[i][0], &sel)) continue;
        if (!val_num(&sel, &d)) { val_release(&sel); continue; }
        val_release(&sel);
        if (!get_member(obj, g_pairs[i][1], &arr)) continue;
        if (VT(&arr) != VT_ARR) { val_release(&arr); continue; }
        r->count = array_size(&arr);
        r->idx = (int)d;
        r->disabled = 0;
        r->label[0] = r->value[0] = 0;
        if (r->count > 0 && r->idx >= 0 && r->idx < r->count && get_element(&arr, r->idx, &el)) {
            if (!element_label(&el, r->label, sizeof r->label)) {
                static const char* diff[] = { "%difficultyEasy", "%difficultyMedium", "%difficultyHard", "%difficultyExtreme" };
                if (str_eq(g_pairs[i][1], "difficultyArr") && r->idx < 4) clean_text(diff[r->idx], r->label, sizeof r->label);
                if (!r->label[0]) { logv("Eintrag ohne Text in %s: Typ %x", g_pairs[i][1], el.type); fmt(r->label, sizeof r->label, T("unknown_item"), r->idx + 1, r->count); }
            }
            element_value(&el, r->value, sizeof r->value);
            if (get_member(&el, "disabled", &dis)) { if (VT(&dis) == VT_BOOL && dis.v.b) r->disabled = 1; val_release(&dis); }
            val_release(&el);
            val_release(&arr);
            return 1;
        }
        val_release(&arr);
    }
    /* grid screens (chapter select, vault, challenges ...): gridObj.getGridData() */
    {
        GValue grid, loc, arr, data, t;
        double d;
        if (!get_member(obj, "gridObj", &grid)) return 0;
        r->count = 0; r->idx = 0; r->disabled = 0; r->label[0] = r->value[0] = 0;
        if (get_member(&grid, "objArray", &arr)) { r->count = array_size(&arr); val_release(&arr); }
        if (get_member(&grid, "gridLocID", &loc)) { if (val_num(&loc, &d)) r->idx = (int)d; val_release(&loc); }
        if (r->count > 0 && call_method(&grid, "getGridData", &data)) {
            static const char* names[] = { "name", "title", "str", "label", "displayName", 0 };
            int k;
            for (k = 0; names[k] && !r->label[0]; k++)
                if (get_member(&data, names[k], &t)) { const char* s2 = val_str(&t); if (s2) clean_text(s2, r->label, sizeof r->label); val_release(&t); }
            if (!r->label[0]) { SB sb; sb_init(&sb); collect_strings(&sb, &data, 1); if (sb.len) str_cpy(r->label, sizeof r->label, sb.p); sb_free(&sb); }
            if (get_member(&data, "locked", &t)) { if (VT(&t) == VT_BOOL && t.v.b) r->disabled = 1; val_release(&t); }
            if (S.ReadDescriptions && get_member(&data, "desc", &t)) { const char* s2 = val_str(&t); if (s2) clean_text(s2, r->value, sizeof r->value); val_release(&t); }
            val_release(&data);
        }
        val_release(&grid);
        if (!r->label[0]) return 0;
        if (r->idx >= r->count) r->idx = r->count - 1;
        return 1;
    }
}

static int find_selection(MovieInfo* mi, Sel* r) {
    GValue obj;
    int i;
    if (mi->selPath[0] && get_var(mi->movie, mi->selPath, &obj)) {
        int ok = read_container(&obj, r);
        val_release(&obj);
        if (ok) { str_cpy(r->path, sizeof r->path, mi->selPath); return 1; }
    }
    for (i = 0; g_containers[i]; i++) {
        if (str_eq(g_containers[i], mi->selPath)) continue;
        if (get_var(mi->movie, g_containers[i], &obj)) {
            int ok = read_container(&obj, r);
            val_release(&obj);
            if (ok) {
                str_cpy(mi->selPath, sizeof mi->selPath, g_containers[i]);
                str_cpy(r->path, sizeof r->path, mi->selPath);
                return 1;
            }
        }
    }
    return 0;
}

static void* g_menuMovie;   /* last movie in which a selection was found */
static char g_lastValue[200];

static void read_selection(void* movie, int force) {
    MovieInfo* mi = movie_info(movie);
    Sel r;
    char line[800], pos[64];
    if (!S.ReadMenus && !force) return;
    memset(&r, 0, sizeof r);
    if (!find_selection(mi, &r)) {
        logv("Keine Auswahl gefunden in %p", movie);
        if (force == 2) sp_say(T("nosel"));
        return;
    }
    if (str_starts(r.path, "_root.pauseMenu") && !g_paused && force != 2) return;   /* the pause film stays loaded during play */
    g_menuMovie = movie;
    if (!force && r.idx == mi->lastIdx && str_eq(r.label, mi->lastLabel)) {
        if (r.value[0] && !str_eq(r.value, g_lastValue)) {
            str_cpy(g_lastValue, sizeof g_lastValue, r.value);
            proto("ui", "Wert %s: %s", r.label, r.value);
            sp_say(r.value);
        }
        return;
    }
    mi->lastIdx = r.idx;
    str_cpy(mi->lastLabel, sizeof mi->lastLabel, r.label);
    str_cpy(g_lastValue, sizeof g_lastValue, r.value);
    fmt(pos, sizeof pos, T("pos"), r.idx + 1, r.count);
    fmt(line, sizeof line, "%s%s%s%s, %s", r.label, r.value[0] ? ": " : "", r.value,
        r.disabled ? (mod_lang() == L_DE ? ", nicht verfügbar" : ", not available") : "", pos);
    str_cpy(g_lastSel, sizeof g_lastSel, line);
    proto("ui", "Auswahl %s [%d/%d] %s | %s", r.path, r.idx + 1, r.count, r.label, r.value);
    if (tick_ms() - g_screenAt < 1500) sp_queue(line);   /* do not cut the screen title */
    else sp_say(line);
}

/* ---------------- events ---------------- */
static void screen_entered(const char* name) {
    char key[80];
    const char* t;
    if (!name || !*name) return;
    str_cpy(g_screen, sizeof g_screen, name);
    g_screenAt = tick_ms();
    fmt(key, sizeof key, "scr_%s", name);
    t = T(key);
    if (!str_eq(t, key) && S.ReadMenus) sp_say(t);
    if (str_eq(name, "mainMenu")) {
        int gi = game_active_index();
        if (gi >= 0 && S.ReadMenus) sp_sayf(0, T("mainmenu_game"), T(gi == 0 ? "game_tod" : "game_som"));
    }
}

/* ---------------- online ---------------- */
static int g_online;
int gfx_online(void) { return g_online; }
int gfx_paused(void) { return g_paused; }
static void online_check(const char* name) {
    int was = g_online;
    if (str_ifind(name, "lobby") || str_eq(name, "findMatch") || str_eq(name, "createMatch")) g_online = 1;
    else if (str_eq(name, "mainMenu") || str_eq(name, "trialMode")) g_online = 0;
    if (was != g_online) logf_("Online-Modus: %d (%s)", g_online, name);
}

/* ---------------- character select (arcade game, names from the PC front end) ---------------- */
static int g_charSel;
static char g_charName[4][64];
static void charsel_reset(void) { g_charSel = 0; memset(g_charName, 0, sizeof g_charName); }
static void charsel_begin(void) {
    if (g_charSel) return;
    charsel_reset();
    g_charSel = 1;
    if (S.ReadMenus) sp_say(T(game_active_index() == 0 ? "charsel_tod" : "charsel_start"));
}
static void on_player_info(const GValue* args, u32 n) {
    GValue t;
    double d = 0;
    char nm[64];
    int p;
    if (!n || !is_obj(&args[0])) return;
    if (get_member(&args[0], "player", &t)) { val_num(&t, &d); val_release(&t); }
    p = (int)d;
    if (p < 0 || p > 3) return;
    {
        char raw[64];
        arg_member_str(args, n, "name", raw, sizeof raw);
        clean_text(raw, nm, sizeof nm);
    }
    if (!nm[0] || str_eq(nm, g_charName[p])) return;
    str_cpy(g_charName[p], sizeof g_charName[p], nm);
    if (!S.ReadMenus) return;
    if (g_charSel && arcade_selecting()) return;      /* Tower of Doom: arcade.c reads the figure under the hand */
    if (p == 0) { if (g_charSel == 1) { sp_queue(nm); g_charSel = 2; } else sp_say(nm); }
    else sp_sayf(0, T("charsel_player"), p + 1, nm);
}

static void speak_popup(const GValue* args, u32 n) {
    SB sb;
    u32 i;
    if (!S.ReadPopups) return;
    sb_init(&sb);
    for (i = 0; i < n; i++) {
        const GValue* a = &args[i];
        if (VT(a) == VT_OBJ) {
            GValue t;
            if (get_member(a, "title", &t)) { collect_strings(&sb, &t, 2); val_release(&t); }
            if (get_member(a, "message", &t)) { collect_strings(&sb, &t, 2); val_release(&t); }
            if (get_member(a, "buttons", &t)) {
                SB b2; sb_init(&b2);
                collect_strings(&b2, &t, 0);
                if (b2.len) { if (sb.len) sb_add(&sb, ". "); sb_add(&sb, b2.p); }
                sb_free(&b2);
                val_release(&t);
            }
        } else collect_strings(&sb, a, 0);
    }
    if (sb.len) {
        str_cpy(g_lastPopup, sizeof g_lastPopup, sb.p);
        sp_say(sb.p);
    }
    sb_free(&sb);
}

static void speak_notification(const GValue* args, u32 n) {
    static char last[400];
    static u32 lastAt;
    char mode[40], t[300], line[400];
    SB sb;
    int i;
    static const char* names[] = { "title", "description", "desc", 0 };
    if (!S.ReadNotifications || !n) return;
    arg_member_str(args, n, "mode", mode, sizeof mode);
    if (str_eq(mode, "inProgress")) return;
    sb_init(&sb);
    for (i = 0; names[i]; i++) {
        char raw[300];
        if (!is_obj(&args[0])) break;
        arg_member_str(args, n, names[i], raw, sizeof raw);
        clean_text(raw, t, sizeof t);
        if (t[0]) { if (sb.len) sb_add(&sb, ". "); sb_add(&sb, t); }
    }
    if (!sb.len) collect_strings(&sb, &args[0], 0);
    if (sb.len) {
        fmt(line, sizeof line, T("challenge_done"), sb.p);
        if (!str_eq(line, last) || tick_ms() - lastAt > 5000) { sp_queue(line); str_cpy(last, sizeof last, line); lastAt = tick_ms(); }
    }
    sb_free(&sb);
}

static void log_call(const char* kind, void* movie, const char* name, const GValue* args, u32 n) {
    SB sb;
    u32 i;
    sb_init(&sb);
    sb_addf(&sb, "%s %p %s(", kind, movie, name ? name : "?");
    for (i = 0; i < n && i < 8; i++) { if (i) sb_add(&sb, ", "); fmt_val(&sb, &args[i], 0); }
    sb_add(&sb, ")");
    if (sb.len > 3500) { sb.p[3500] = 0; }
    proto("ui", "%s", sb.p);
    sb_free(&sb);
}

static const char* arg_member_str(const GValue* args, u32 n, const char* member, char* buf, int cap) {
    GValue t;
    buf[0] = 0;
    if (!n) return buf;
    if (VT(&args[0]) == VT_STR) { str_cpy(buf, cap, val_str(&args[0])); return buf; }
    if (get_member(&args[0], member, &t)) { const char* s = val_str(&t); if (s) str_cpy(buf, cap, s); val_release(&t); }
    return buf;
}

static void on_ei(void* movie, const char* name, const GValue* args, u32 n) {
    char buf[128];
    if (!g_flashTidKnown) { g_flashTid = GetCurrentThreadId(); g_flashTidKnown = 1; logf_("Flash-Thread %u (Hauptthread %u)", g_flashTid, g_mainTid); }
    g_lastMovie = movie;
    movie_info(movie);
    if (!name) return;
    if (str_eq(name, "LocalizeString")) {
        static const char* prompts[] = { "%pressStartButton", 0 };
        int i;
        if (S.VerboseLog) log_call("EI", movie, name, args, n);
        arg_member_str(args, n, "strToLoc", buf, sizeof buf);
        for (i = 0; prompts[i]; i++) if (str_eq(buf, prompts[i])) {
            static u32 lastPrompt;
            if (S.ReadMenus && tick_ms() - lastPrompt > 8000) { char t[400]; clean_text(buf, t, sizeof t); if (t[0]) sp_queue(t); lastPrompt = tick_ms(); }
            proto("ui", "Hinweis %s", buf);
        }
        return;
    }
    log_call("EI", movie, name, args, n);
    if (str_eq(name, "PlaySound")) {
        int back;
        g_lastNavAt = tick_ms();
        arg_member_str(args, n, "id", buf, sizeof buf);
        back = str_eq(buf, "back");
        schedule_read(movie, back ? 600 : 50, back);
        return;
    }
    if (str_eq(name, "EnterScreen") || str_eq(name, "EnterSubMenu")) {
        char leaving[64];
        arg_member_str(args, n, "entering", buf, sizeof buf);
        arg_member_str(args, n, "leaving", leaving, sizeof leaving);
        online_check(buf);
        if (str_eq(buf, "pauseMenu")) g_paused = 1;
        if (str_eq(buf, "notifications") && g_charSel) {
            g_charSel = 0;      /* names are kept: the game reports them once more */
            if (S.ReadMenus && game_active_index() != 0) sp_queue(T("charsel_done"));
        }
        if (buf[0] && !str_eq(buf, leaving)) screen_entered(buf);
        if (buf[0]) schedule_read(movie, 700, 1);
        return;
    }
    if (str_eq(name, "PauseLoaded")) { g_paused = 0; return; }   /* the pause film is loaded at game start, not shown */
    if (str_eq(name, "OpenCharacterSelect") || str_eq(name, "ChapterSelected")) { charsel_begin(); return; }
    if (str_eq(name, "ToggleActiveGame")) {
        char gm[32];
        int idx = game_active_index();
        arg_member_str(args, n, "game", gm, sizeof gm);
        if (str_eq(gm, "vh")) idx = 0; else if (str_eq(gm, "vs")) idx = 1;
        logf_("Spielwechsel gemeldet: %d", idx);
        game_switched(idx);
        return;
    }
    if (str_eq(name, "ResumeGame") || str_eq(name, "QuitGame")) { g_paused = 0; if (str_eq(name, "QuitGame")) charsel_reset(); return; }
    if (str_eq(name, "enterStartScreen")) { if (S.ReadMenus) sp_say(T("startscreen")); return; }
    if (str_eq(name, "RequestMetaData") || str_eq(name, "GetActiveGame") || str_eq(name, "CompleteTransition")) {
        schedule_read(movie, 1000, 0);   /* front end (re)built: announce the current selection once */
        return;
    }
}

static void on_invoke(void* movie, const char* path, const GValue* args, u32 n) {
    if (!g_flashTidKnown) { g_flashTid = GetCurrentThreadId(); g_flashTidKnown = 1; logf_("Flash-Thread %u (Hauptthread %u)", g_flashTid, g_mainTid); }
    movie_info(movie);
    if (!path) return;
    if (str_eq(path, "InputPressed") || str_eq(path, "InputReleased")) {
        if (S.VerboseLog) log_call("INV", movie, path, args, n);
        /* only for the movie that showed a menu before (menus without navigation sound) */
        if (str_eq(path, "InputPressed") && movie == g_menuMovie && (!game_running() || g_paused)) schedule_read(movie, 80, 0);
        return;
    }
    if (str_eq(path, "UpdateTimer") || str_eq(path, "UpdateProgress") || str_eq(path, "UpdateCredits") || str_eq(path, "UpdatePlayerCredits")) {
        if (S.VerboseLog) log_call("INV", movie, path, args, n);
        return;
    }
    log_call("INV", movie, path, args, n);
    if (str_eq(path, "ClosePopup")) { g_lastPopup[0] = 0; if (g_menuMovie) schedule_read(g_menuMovie, 400, 0); return; }
    if (str_eq(path, "UpdatePopup")) { speak_popup(args, n); return; }
    if (str_eq(path, "AddNotification")) { speak_notification(args, n); return; }
    if (str_eq(path, "OpenResultPopup")) { speak_popup(args, n); return; }
    if (str_eq(path, "UpdatePlayerInfo")) { on_player_info(args, n); return; }
}

/* ---------------- hooks ---------------- */
static EICallback_t orig_cb_generic, orig_cb_global;
static int g_inHook;

typedef struct { void* movie; const char* name; const GValue* args; u32 n; } CallArgs;
static void learn_root_vt(void* m);
static void ei_thunk(void* p) { CallArgs* c = (CallArgs*)p; learn_root_vt(c->movie); on_ei(c->movie, c->name, c->args, c->n); }
static void inv_thunk(void* p) { CallArgs* c = (CallArgs*)p; on_invoke(c->movie, c->name, c->args, c->n); }
static int g_flashOff, g_flashFaults;

static void check_faults(void) {
    if (++g_flashFaults >= 3 && !g_flashOff) {
        g_flashOff = 1;
        logf_("Zu viele Fehler beim Lesen der Flash-Menues - Menue-Lesen abgeschaltet");
    }
}

static void protected_call(void (*fn)(void*), CallArgs* c) {
    if (g_flashOff) return;
    if (!guarded(fn, c)) { logf_("Fehler bei %s abgefangen", c->name ? c->name : "?"); check_faults(); }
}

static void THISCALL hk_cb_generic(void* self, void* movie, const char* method, const GValue* args, u32 argc) {
    if (!g_inHook) { CallArgs c = { movie, method, args, argc }; g_inHook = 1; protected_call(ei_thunk, &c); g_inHook = 0; }
    orig_cb_generic(self, movie, method, args, argc);
}
static void THISCALL hk_cb_global(void* self, void* movie, const char* method, const GValue* args, u32 argc) {
    if (!g_inHook) { CallArgs c = { movie, method, args, argc }; g_inHook = 1; protected_call(ei_thunk, &c); g_inHook = 0; }
    orig_cb_global(self, movie, method, args, argc);
}

static void flash_work(void);
static int movie_alive(void* m);
static uintptr_t g_rootVt;   /* vtable of the AS2 movie root, learned from a live movie */

static u8 THISCALL hk_invoke(void* movie, const char* path, GValue* res, const GValue* args, u32 n) {
    void* root = *(void**)((u8*)movie + 0xc);
    RootInvoke_t fn = (RootInvoke_t)(*(void***)root)[0xc4 / 4];
    u8 r;
    if (!g_inHook) { CallArgs c = { movie, path, args, n }; g_inHook = 1; protected_call(inv_thunk, &c); g_inHook = 0; }
    r = fn(root, path, res, args, n);
    if (!g_inHook && g_flashTidKnown && g_flashTid != g_mainTid) { g_inHook = 1; flash_work(); g_inHook = 0; }
    return r;
}

static int hook_vtable(uintptr_t vt, int slot, uintptr_t expect, void* fn, void** orig) {
    void** p = (void**)(vt + slot * 4);
    if (!mem_readable(p, 4)) return 0;
    if ((uintptr_t)*p != expect) { logf_("vtable %x[%d] = %p, erwartet %x - Hook ausgelassen", (u32)vt, slot, *p, (u32)expect); return 0; }
    *orig = *p;
    return patch_bytes(p, &fn, 4);
}

void gfx_install_vtable_hooks(void) {
    uintptr_t base = (uintptr_t)GetModuleHandleW(0);
    int a, b;
    g_delta = (u32)(base - 0x400000);
    if (g_delta) logf_("Spiel verschoben geladen, Versatz %x", g_delta);
    a = hook_vtable(A(VT_EI_GENERIC), 1, A(FN_EI_GENERIC), (void*)hk_cb_generic, (void**)&orig_cb_generic);
    b = hook_vtable(A(VT_EI_GLOBAL), 1, A(FN_EI_GLOBAL), (void*)hk_cb_global, (void**)&orig_cb_global);
    logf_("ExternalInterface-Hooks: %d %d", a, b);
    g_hooksOk = a || b;
}

int gfx_install_code_hooks(void) {
    static const u8 expect[17] = { 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x0c, 0x8b, 0x01, 0x8b, 0x80, 0xc4, 0x00, 0x00, 0x00, 0x5d, 0xff, 0xe0 };
    static const u8 expectGv[17] = { 0x55, 0x8b, 0xec, 0x8b, 0x49, 0x0c, 0x8b, 0x01, 0x8b, 0x80, 0xa8, 0x00, 0x00, 0x00, 0x5d, 0xff, 0xe0 };
    static int tries;
    u8* t = (u8*)A(THUNK_INVOKE);
    u8 jmp[5];
    if (!mem_readable(t, 17)) return 0;
    if (memcmp(t, expect, 17) != 0) {
        if (++tries == 600) logf_("Invoke-Thunk unbekannt (Code noch verschluesselt oder andere Spielversion)");
        return tries > 2000;   /* give up after a while */
    }
    if (memcmp((void*)A(THUNK_GETVAR), expectGv, 17) != 0) { logf_("GetVariable-Thunk unbekannt"); return 1; }
    jmp[0] = 0xE9;
    *(u32*)(jmp + 1) = (u32)((uintptr_t)hk_invoke - ((uintptr_t)t + 5));
    if (patch_bytes(t, jmp, 5)) logf_("Invoke-Hook aktiv");
    return 1;
}

/* ---------------- dump of the Flash tree (Ctrl+F12) ---------------- */
typedef struct { SB* sb; int depth; int count; char path[256]; } DumpCtx;
static void dump_member(void* c, const char* name, const GValue* v);
static void dump_obj(DumpCtx* dc, const GValue* v) {
    if (dc->depth >= 6 || dc->count > 6000) return;
    visit_members(v, dump_member, dc);
}
static void dump_member(void* c, const char* name, const GValue* v) {
    DumpCtx* dc = (DumpCtx*)c;
    int t = VT(v), i, len;
    if (dc->count++ > 6000) return;
    for (i = 0; i < dc->depth; i++) sb_add(dc->sb, "  ");
    sb_addf(dc->sb, "%s = ", name ? name : "?");
    if (t == VT_OBJ || t == VT_DOBJ) {
        char txt[300];
        if (t == VT_DOBJ && get_text(v, txt, sizeof txt)) sb_addf(dc->sb, "dobj text=\"%s\"\r\n", txt);
        else sb_add(dc->sb, t == VT_DOBJ ? "dobj\r\n" : "obj\r\n");
        if (!name || str_eq(name, "com") || str_eq(name, "_parent") || str_eq(name, "_root") || str_eq(name, "_global") ||
            str_eq(name, "__proto__") || str_eq(name, "prototype") || str_eq(name, "constructor") || str_eq(name, "this") || str_starts(name, "_tween"))
            return;
        len = str_len(dc->path);
        str_cat(dc->path, sizeof dc->path, ".");
        str_cat(dc->path, sizeof dc->path, name);
        dc->depth++;
        dump_obj(dc, v);
        dc->depth--;
        dc->path[len] = 0;
    } else {
        fmt_val(dc->sb, v, 3);
        sb_add(dc->sb, "\r\n");
    }
}
static void do_dump(void) {
    int i;
    SB sb;
    sb_init(&sb);
    for (i = 0; i < 8; i++) {
        GValue root;
        DumpCtx dc;
        if (!g_mov[i].movie) continue;
        if (!movie_alive(g_mov[i].movie)) { sb_addf(&sb, "\r\n===== Film %p nicht mehr vorhanden =====\r\n", g_mov[i].movie); continue; }
        sb_addf(&sb, "\r\n===== Film %p (zuletzt %u ms her), Auswahlpfad %s =====\r\n", g_mov[i].movie, tick_ms() - g_mov[i].seen, g_mov[i].selPath);
        if (!get_var(g_mov[i].movie, "_root", &root)) { sb_add(&sb, "(kein _root)\r\n"); continue; }
        memset(&dc, 0, sizeof dc);
        dc.sb = &sb;
        str_cpy(dc.path, sizeof dc.path, "_root");
        dump_obj(&dc, &root);
        val_release(&root);
    }
    proto_raw("flash", sb.p ? sb.p : "", sb.len);
    logf_("Flash-Dump geschrieben (%d Bytes)", sb.len);
    sb_free(&sb);
}

/* ---------------- tick ---------------- */
#define ASROOT_VTABLE 0x8f3038
/* a movie that was unloaded must not be touched: check its AS2 root object */
static int movie_alive(void* m) {
    void* root;
    if (!m || !mem_readable(m, 0x10)) return 0;
    root = *(void**)((u8*)m + 0xc);
    if (!root || !mem_readable(root, 4)) return 0;
    if (!g_rootVt) return 1;
    return (uintptr_t)*(void**)root == g_rootVt;
}
static void learn_root_vt(void* m) {
    void* root;
    if (g_rootVt || !m || !mem_readable(m, 0x10)) return;
    root = *(void**)((u8*)m + 0xc);
    if (!root || !mem_readable(root, 4)) return;
    g_rootVt = (uintptr_t)*(void**)root;
    logf_("AS2-Wurzel-vtable %x (erwartet %x)", (u32)g_rootVt, (u32)A(ASROOT_VTABLE));
}
typedef struct { void* movie; int force; } ReadArgs;
static void read_thunk(void* p) { ReadArgs* r = (ReadArgs*)p; read_selection(r->movie, r->force); }
static void dump_thunk(void* p) { (void)p; do_dump(); }

static void flash_work(void) {
    if (g_flashOff) { g_pendMovie = 0; g_dumpReq = 0; return; }
    if (g_pendMovie && (int)(tick_ms() - g_pendAt) >= 0) {
        ReadArgs ra;
        ra.movie = g_pendMovie;
        ra.force = g_pendForce;
        g_pendMovie = 0; g_pendForce = 0;
        if (!movie_alive(ra.movie)) {
            int i;
            logf_("Flash-Film %p nicht mehr vorhanden", ra.movie);
            for (i = 0; i < 8; i++) if (g_mov[i].movie == ra.movie) memset(&g_mov[i], 0, sizeof g_mov[i]);
            if (g_menuMovie == ra.movie) g_menuMovie = 0;
        } else if (!guarded(read_thunk, &ra)) { logf_("Fehler beim Lesen der Auswahl abgefangen"); check_faults(); }
    }
    if (g_dumpReq) { g_dumpReq = 0; if (!guarded(dump_thunk, 0)) logf_("Fehler beim Flash-Dump abgefangen"); }
}

void gfx_tick(void) {
    if (!g_flashTidKnown || GetCurrentThreadId() != g_flashTid) return;
    if (!g_inHook) { g_inHook = 1; flash_work(); g_inHook = 0; }
}

void gfx_read_again(void) {
    if (g_lastPopup[0]) sp_say(g_lastPopup);
    else if (g_lastMovie) { schedule_read(g_lastMovie, 0, 1); g_pendForce = 2; }
    else sp_say(T("nosel"));
}
void gfx_repeat_selection(void) {
    if (g_lastSel[0]) sp_say(g_lastSel);
}
void gfx_dump_all(void) { g_dumpReq = 1; }
