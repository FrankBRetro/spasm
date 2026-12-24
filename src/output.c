/* Output formats: raw binary, Atari TOS program, Amiga hunk object and executable, ELF object, S-records.
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "spasm.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "asm.h"

static const struct { const char *n; bool obj; } fmts[] = { {"bin",false},{"tos",false},{"hunkexe",false},{"srec",false},{"hunk",true},{"elf",true},{"test",false} };
bool fmt_known(const char *f) { for (size_t i = 0; i < sizeof fmts / sizeof *fmts; i++) if (!strcmp(f, fmts[i].n)) return true; return false; }
bool fmt_object(const char *f) { for (size_t i = 0; i < sizeof fmts / sizeof *fmts; i++) if (!strcmp(f, fmts[i].n)) return fmts[i].obj; return false; }

static uint8_t *ob; static size_t on, ocap;
static void oroom(size_t n) { if (on + n > ocap) ob = xrealloc(ob, ocap = on + n + (on < 65536 ? on : on / 4) + 4096); }
static void o8(unsigned v) { oroom(1); ob[on++] = (uint8_t)v; }
static void o16(unsigned v) { o8(v >> 8); o8(v); }
static void o32(uint32_t v) { o16((unsigned)(v >> 16)); o16((unsigned)v & 0xffff); }
static void omem(const void *p, size_t n) { if (n) { oroom(n); memcpy(ob + on, p, n); on += n; } }
static void ofill(size_t n) { while (n--) o8(0); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void set32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static bool live(Sect *s) { return s->pass == g_pass && s->type != S_OFFSET; }
static void rerr(Reloc *r, const char *m) { error("line %d of \"%s\": %s", r->line, r->file, m); clear_stmt(); }
static bool putrel(Sect *s, Reloc *r, int64_t v) {      /* store a resolved value */
    uint8_t *b = s->buf + r->off;
    if (r->size == 4) { set32(b, (uint32_t)v); return true; }
    if (r->size == 2 ? v < -32768 || v > (r->pcrel ? 32767 : 65535) : v < -128 || v > (r->pcrel ? 127 : 255)) { rerr(r, "the address does not fit"); return false; }
    if (r->size == 2) { b[0] = (uint8_t)(v >> 8); b[1] = (uint8_t)v; } else b[0] = (uint8_t)v;
    return true;
}
/* everything at its final address: fixes PC-relative references; others are left if keep */
static void resolve(Sect *s, bool keep) {
    for (size_t i = 0; i < s->nrel; i++) {
        Reloc *r = &s->rel[i];
        if (!r->sect) { rerr(r, "undefined external symbol"); continue; }
        int64_t v = r->sect->addr + r->add - (r->sect->abs ? r->sect->org : 0);
        if (r->pcrel) putrel(s, r, v - (s->addr + (int64_t)r->off + r->pcadj));
        else if (keep) { if (r->size != 4) rerr(r, "only 32-bit addresses can be relocated in this format"); else set32(s->buf + r->off, (uint32_t)v); }
        else putrel(s, r, v);
    }
}
static int cmpoff(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static const char *cleanname(Sym *s, char *b, size_t n) {       /* scope\1.local -> .local */
    char *d = strchr(s->name, 1); snprintf(b, n, "%s", d ? d + 1 : s->name); return b;
}

/* ---- Atari TOS ---- */
static void out_tos(void) {
    int64_t a = 0, start[4]; Sect *s;
    for (int t = S_CODE; t <= S_BSS; t++) {
        start[t] = a;
        for (s = g_sects; s; s = s->next) if (live(s) && s->type == t && s->size) {
            if (s->abs) { error("an ORG section can't go in a TOS program"); return; }
            if (a & 1) a++;
            s->addr = a; a += (int64_t)s->size;
        }
        if (t < S_BSS && a & 1) a++;
    }
    start[3] = a;
    size_t nr = 0;
    for (s = g_sects; s; s = s->next) if (live(s)) { if (!s->size) s->addr = start[s->type]; }
    for (s = g_sects; s; s = s->next) if (live(s) && !s->abs) { resolve(s, true); nr += s->nrel; }
    o16(0x601a); o32((uint32_t)(start[1] - start[0])); o32((uint32_t)(start[2] - start[1])); o32((uint32_t)(start[3] - start[2]));
    o32(0); o32(0); o32(O.tosflags); o16(0);
    for (int t = S_CODE; t < S_BSS; t++) for (s = g_sects; s; s = s->next) if (live(s) && s->type == t && s->size) { ofill((size_t)(s->addr + 28) - on); omem(s->buf, s->size); }
    ofill((size_t)(start[2] + 28) - on);
    if (!O.nosym) {
        size_t s0 = on;
        for (Sym *y = g_syms; y; y = y->next) {
            if (y->pass != g_pass || y->internal || (y->kind != K_LABEL && !(y->kind == K_EQU && O.monst)) || strchr(y->name, 1)) continue;
            unsigned ty = y->xdef ? 0xa000 : 0x8000; int64_t v = y->val.v; Sect *b = y->val.base; size_t l = strlen(y->name); char n[22] = {0};
            if (b && !b->abs) { ty |= b->type == S_CODE ? 0x200u : b->type == S_DATA ? 0x400u : 0x100u; v += b->addr; } else ty |= 0x4000;
            memcpy(n, y->name, l > 22 ? 22 : l);
            if (O.monst && l > 8) ty |= 0x48;
            omem(n, 8); o16(ty); o32((uint32_t)v);
            if (ty & 0x48) omem(n + 8, 14);
        }
        set32(ob + 14, (uint32_t)(on - s0));
    }
    uint32_t *f = xmalloc(sizeof *f * (nr + 1)); size_t k = 0;
    for (s = g_sects; s; s = s->next) if (live(s)) for (size_t i = 0; i < s->nrel; i++) if (!s->rel[i].pcrel && s->rel[i].sect && !s->rel[i].sect->abs) f[k++] = (uint32_t)s->addr + s->rel[i].off;
    qsort(f, k, sizeof *f, cmpoff);
    if (k && !f[0]) error("an address at the very start of the program can't be relocated (the format uses 0 for none): put code first");
    o32(k ? f[0] : 0);
    if (k) {
        for (size_t i = 1; i < k; i++) { uint32_t d = f[i] - f[i-1]; while (d > 254) { o8(1); d -= 254; } o8((unsigned)d); }
        o8(0);
    }
    free(f);
}

/* ---- raw binary, S-records ---- */
static int cmpaddr(const void *a, const void *b) { Sect *x = *(Sect *const *)a, *y = *(Sect *const *)b; return x->addr != y->addr ? (x->addr < y->addr ? -1 : 1) : x->idx - y->idx; }
static Sect **layout(int *cnt) {
    Sect **v = NULL; int n = 0; int64_t a = 0;
    for (Sect *s = g_sects; s; s = s->next) if (live(s)) {
        if (s->abs) s->addr = s->org;
        else { int al = s->align > 2 ? s->align : 2; a = (a + al - 1) / al * al; s->addr = a; }
        a = s->addr + (int64_t)s->size; s->idx = n;
        v = xrealloc(v, sizeof *v * (size_t)(n + 1)); v[n++] = s;
    }
    for (int i = 0; i < n; i++) resolve(v[i], false);
    if (n) qsort(v, (size_t)n, sizeof *v, cmpaddr);
    int64_t end = n ? v[0]->addr : 0; Sect *last = NULL;
    for (int i = 0; i < n; i++) if (v[i]->size) {
        if (v[i]->addr < end && last) { error("sections %s and %s overlap", last->name, v[i]->name); clear_stmt(); }
        end = v[i]->addr + (int64_t)v[i]->size; last = v[i];
    }
    while (n && (!v[n-1]->size || v[n-1]->type == S_BSS)) n--;          /* nothing to store after the last data */
    *cnt = n;
    return v;
}
static void out_bin(void) {
    int n; Sect **v = layout(&n); if (g_errcount()) return;
    int i0 = 0; while (i0 < n && !v[i0]->size) i0++;
    int64_t a0 = i0 < n ? v[i0]->addr : 0;
    for (int i = i0; i < n; i++) if (v[i]->size) {
        int64_t gap = v[i]->addr - a0 - (int64_t)on;
        if (gap > 0x4000000) { error("the gap before section %s is too big for a binary file", v[i]->name); return; }
        ofill((size_t)gap);
        if (v[i]->type == S_BSS) ofill(v[i]->size); else omem(v[i]->buf, v[i]->size);
    }
}
static void srec(int type, int alen, uint32_t a, const uint8_t *d, size_t n) {
    char t[8]; unsigned sum = (unsigned)n + (unsigned)alen + 1;
    snprintf(t, sizeof t, "S%d%02X", type, sum & 255); omem(t, 4);
    for (int i = alen - 1; i >= 0; i--) { unsigned b = (unsigned)(a >> 8*i) & 255; sum += b; snprintf(t, sizeof t, "%02X", b); omem(t, 2); }
    for (size_t i = 0; i < n; i++) { sum += d[i]; snprintf(t, sizeof t, "%02X", d[i]); omem(t, 2); }
    snprintf(t, sizeof t, "%02X\n", ~sum & 255); omem(t, 3);
}
static void out_srec(void) {
    int n, al = O.srecaddr; Sect **v = layout(&n); if (g_errcount()) return;
    srec(0, 2, 0, (const uint8_t *)"spasm", 5);
    for (int i = 0; i < n; i++) if (v[i]->type != S_BSS) for (size_t o = 0; o < v[i]->size; o += 32) {
        int64_t a = v[i]->addr + (int64_t)o;
        if (al < 4 && a >> 8*al) { error("address too big for this S-record type"); return; }
        srec(al - 1, al, (uint32_t)a, v[i]->buf + o, v[i]->size - o < 32 ? v[i]->size - o : 32);
    }
    srec(11 - al, al, n ? (uint32_t)v[0]->addr : 0, NULL, 0);
}

/* ---- Amiga ---- */
static void ostr(const char *s, uint32_t type) { size_t l = strlen(s), w = (l + 3) / 4; o32((uint32_t)w | type << 24); omem(s, l); ofill(w * 4 - l); }
static void out_hunk(bool exe) {
    static const uint32_t ids[] = { 0x3e9, 0x3ea, 0x3eb }; int n = 0; Sect *s, *t; char nb[256];
    for (s = g_sects; s; s = s->next) if (live(s) && (s->size || !exe)) {
        if (s->abs) { error("an ORG section can't go in an Amiga file"); return; }
        s->idx = n++; s->addr = 0;
    } else s->idx = -1;
    if (exe) {
        o32(0x3f3); o32(0); o32((uint32_t)n); o32(0); o32((uint32_t)n - 1);
        for (s = g_sects; s; s = s->next) if (s->idx >= 0) o32((uint32_t)((s->size + 3) / 4) | s->memf);
    } else { o32(0x3e7); ostr("spasm", 0); }
    for (s = g_sects; s; s = s->next) {
        if (s->idx < 0) continue;
        for (size_t i = 0; i < s->nrel; i++) {          /* PC-relative within this hunk is done already; the rest needs the linker */
            Reloc *r = &s->rel[i];
            if (exe && (r->pcrel || r->size != 4 || !r->sect || r->sect->idx < 0)) { rerr(r, r->pcrel ? "PC-relative reference to another section" : "only 32-bit addresses can be relocated in this format"); continue; }
            if (r->sect && !r->pcrel && r->size == 4) set32(s->buf + r->off, (uint32_t)r->add);
            else if (!r->pcrel && r->size != 4 && r->sect) rerr(r, "only 32-bit addresses can be relocated in this format");
            else if (r->pcrel && r->sect) rerr(r, "PC-relative reference to another section");
            else if (r->ext) { int64_t v = r->add - (r->pcrel ? r->pcadj : 0); putrel(s, r, v); }
        }
        if (!exe) { o32(0x3e8); ostr(s->name, 0); }
        size_t w = (s->size + 3) / 4;
        o32(ids[s->type] | (exe ? 0 : s->memf)); o32((uint32_t)w);
        if (s->type != S_BSS) { omem(s->buf, s->size); ofill(w * 4 - s->size); }
        bool head = false;
        for (t = g_sects; t; t = t->next) {
            uint32_t c = 0; if (t->idx < 0) continue;
            for (size_t i = 0; i < s->nrel; i++) if (s->rel[i].sect == t && !s->rel[i].pcrel) c++;
            if (!c) continue;
            if (!head) { o32(0x3ec); head = true; }
            o32(c); o32((uint32_t)t->idx);
            for (size_t i = 0; i < s->nrel; i++) if (s->rel[i].sect == t && !s->rel[i].pcrel) o32(s->rel[i].off);
        }
        if (head) o32(0);
        if (!exe) {
            head = false;
            for (Sym *y = g_syms; y; y = y->next) {
                if (y->xdef && y->pass == g_pass && (y->val.base == s || (!y->val.base && s->idx == 0 && (y->kind == K_EQU || y->kind == K_LABEL)))) {
                    if (!head) { o32(0x3ef); head = true; }
                    ostr(y->name, y->val.base ? 1 : 2); o32((uint32_t)y->val.v);
                }
                if (!y->xref) continue;
                static const struct { int size; bool pc; uint32_t id; } k[] = { {4,false,129},{2,true,131},{1,true,132},{4,true,136},{2,false,138},{1,false,139} };
                for (size_t j = 0; j < sizeof k / sizeof *k; j++) {
                    uint32_t c = 0; for (size_t i = 0; i < s->nrel; i++) if (s->rel[i].ext == y && s->rel[i].size == k[j].size && s->rel[i].pcrel == k[j].pc) c++;
                    if (!c) continue;
                    if (!head) { o32(0x3ef); head = true; }
                    ostr(y->name, k[j].id); o32(c);
                    for (size_t i = 0; i < s->nrel; i++) if (s->rel[i].ext == y && s->rel[i].size == k[j].size && s->rel[i].pcrel == k[j].pc) o32(s->rel[i].off);
                }
            }
            if (head) o32(0);
        }
        if (!O.nosym) {
            head = false;
            for (Sym *y = g_syms; y; y = y->next) if (y->kind == K_LABEL && y->pass == g_pass && y->val.base == s && !strchr(y->name, 1)) {
                if (!head) { o32(0x3f0); head = true; }
                ostr(cleanname(y, nb, sizeof nb), 0); o32((uint32_t)y->val.v);
            }
            if (head) o32(0);
        }
        o32(0x3f2);
    }
}

/* ---- ELF object ---- */
static char *strtab; static size_t strn;
static uint32_t addstr(const char *s) { size_t l = strlen(s) + 1; strtab = xrealloc(strtab, strn + l); memcpy(strtab + strn, s, l); uint32_t r = (uint32_t)strn; strn += l; return r; }
static void out_elf(void) {
    int n = 0; Sect *s; strn = 0; addstr("");
    for (s = g_sects; s; s = s->next) if (live(s)) { if (s->abs) { error("an ORG section can't go in an ELF object"); return; } s->idx = ++n; }
    /* symbols: null, one per section, locals, then globals; sym->line is reused as the index */
    uint8_t *save = ob; size_t so = on, sc = ocap; ob = NULL; on = ocap = 0;
    ofill(16);
    for (s = g_sects; s; s = s->next) if (live(s)) { o32(0); o32(0); o32(0); o8(3); o8(0); o16((unsigned)s->idx); }
    uint32_t idx = (uint32_t)n + 1, nlocal = 0;
    for (int g = 0; g < 2; g++) {
        if (g) nlocal = idx;
        for (Sym *y = g_syms; y; y = y->next) {
            bool def = y->pass == g_pass && (y->kind == K_LABEL || (y->kind == K_EQU && y->xdef)), ext = y->xref && y->pass != g_pass && y->used, glob = y->xdef || ext;
            if ((!def && !ext) || y->internal || glob != (g == 1) || (!g && (strchr(y->name, 1) || O.nosym))) continue;
            o32(addstr(y->name)); o32(def ? (uint32_t)y->val.v : 0); o32(0);
            o8((unsigned)(glob ? y->weak ? 2 : 1 : 0) << 4); o8(0); o16(!def ? 0 : y->val.base ? (unsigned)y->val.base->idx : 0xfff1);
            y->line = (int)idx++;
        }
    }
    uint8_t *symb = ob; size_t symn = on; ob = save; on = so; ocap = sc;
    /* file: header, section contents, relocations, symtab, strtab, section headers */
    struct H { uint32_t name, type, flags, off, size, link, info, align, ent; } *h = xmalloc(sizeof *h * (size_t)(2 * n + 4)); int nh = 1;
    memset(h, 0, sizeof *h * (size_t)(2 * n + 4)); ofill(52);
    char nm[300]; static const char *const std[] = { ".text", ".data", ".bss" };
    for (s = g_sects; s; s = s->next) if (live(s)) {
        while (on & 3) o8(0);
        static const char *const dn[] = { "CODE", "DATA", "BSS" };
        struct H *x = &h[nh++]; x->name = addstr(!strcmp(s->name, dn[s->type]) ? std[s->type] : s->name); x->type = s->type == S_BSS ? 8 : 1;
        x->flags = s->type == S_CODE ? 6 : 3; x->off = (uint32_t)on; x->size = (uint32_t)s->size; x->align = (uint32_t)(s->align > 2 ? s->align : 2);
        if (s->type != S_BSS) omem(s->buf, s->size);
    }
    int symi = 1 + n; for (s = g_sects; s; s = s->next) if (live(s) && s->nrel) symi++;
    for (s = g_sects; s; s = s->next) if (live(s) && s->nrel) {
        while (on & 3) o8(0);
        struct H *x = &h[nh++]; Sect *t = s; snprintf(nm, sizeof nm, ".rela%s", strtab + h[t->idx].name); x->name = addstr(nm); x->type = 4; x->off = (uint32_t)on; x->link = (uint32_t)symi; x->info = (uint32_t)t->idx; x->align = 4; x->ent = 12;
        for (size_t i = 0; i < s->nrel; i++) {
            Reloc *r = &s->rel[i]; uint32_t ty = (r->pcrel ? 4u : 1u) + (r->size == 4 ? 0u : r->size == 2 ? 1u : 2u);
            o32(r->off); o32((r->ext ? (uint32_t)r->ext->line : (uint32_t)r->sect->idx) << 8 | ty); o32((uint32_t)(r->add - (r->pcrel ? r->pcadj : 0)));
        }
        x->size = (uint32_t)on - x->off;
    }
    while (on & 3) o8(0);
    { struct H *x = &h[nh++]; x->name = addstr(".symtab"); x->type = 2; x->off = (uint32_t)on; x->size = (uint32_t)symn; x->link = (uint32_t)symi + 1; x->info = nlocal; x->align = 4; x->ent = 16; omem(symb, symn); }
    { struct H *x = &h[nh++]; x->name = addstr(".strtab"); x->type = 3; x->off = (uint32_t)on; x->size = (uint32_t)strn; x->align = 1; omem(strtab, strn); }
    while (on & 3) o8(0);
    uint32_t sh = (uint32_t)on;
    for (int i = 0; i < nh; i++) { o32(h[i].name); o32(h[i].type); o32(h[i].flags); o32(0); o32(h[i].off); o32(h[i].size); o32(h[i].link); o32(h[i].info); o32(h[i].align); o32(h[i].ent); }
    static const uint8_t id[] = { 0x7f,'E','L','F',1,2,1,0,0,0,0,0,0,0,0,0, 0,1, 0,4, 0,0,0,1, 0,0,0,0, 0,0,0,0 };
    memcpy(ob, id, sizeof id); set32(ob + 32, sh); set32(ob + 36, 0);
    static const uint8_t tl[] = { 0,52, 0,0, 0,0, 0,40 }; memcpy(ob + 40, tl, 8);
    ob[48] = (uint8_t)(nh >> 8); ob[49] = (uint8_t)nh; ob[50] = (uint8_t)((nh - 1) >> 8); ob[51] = (uint8_t)(nh - 1);
    free(h); free(symb);
}

void write_output(void) {
    (void)get32; on = 0;
    if (!strcmp(O.fmt, "tos")) out_tos();
    else if (!strcmp(O.fmt, "bin")) out_bin();
    else if (!strcmp(O.fmt, "srec")) out_srec();
    else if (!strcmp(O.fmt, "hunk")) out_hunk(false);
    else if (!strcmp(O.fmt, "hunkexe")) out_hunk(true);
    else if (!strcmp(O.fmt, "elf")) out_elf();
    if (g_errcount()) { flush_messages(); return; }
    if (!strcmp(O.fmt, "test")) return;
    FILE *f = fopen(O.out, "wb");
    if (!f || fwrite(ob, 1, on, f) != on || fclose(f)) { fprintf(stderr, "fatal error: can't write <%s>\n", O.out); exit(1); }
}
