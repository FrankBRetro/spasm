/* Look up: what the routines of the library, of GEM, TOS, C and BASIC do and want, from LIB\API.TXT. And calls of them,
 * written into the program with their parameters explained. */
#include "ide.h"
static char *text, *names; static char **at; static const char *group, *dflt; static int nat, nshown, sel = -1, lang; static int into; static char word[42], mine[400]; static short *shown;
#define ALL 700
static char *next_line(char *p) { p += strlen(p); return p + 1; }
static char *bar(char *p) { p = strchr(p, '|'); return p; }                      /* the next part; a | in the text is written &#124; */
static int same(const char *a, const char *b, int n) { for (; n; n--, a++, b++) if (toupper(*a) != toupper(*b)) return 0; return 1; }
/* the name in a prototype, and its length */
static const char *name_in(const char *p, int *n) { const char *e = p, *s; if (lang == 2) { while (isalnum(*e) || *e == '$' || *e == '_') e++; if (!strncmp(p, "LINE INPUT", 10)) e = p + 10; *n = e - p; return p; } e = strchr(p, '('); if (!e) e = p + strcspn(p, "|"); s = e; while (s > p && (isalnum(s[-1]) || s[-1] == '_')) s--; *n = e - s; return s; }
static int load(void) {
    char p[140], *q, *e; long n = 0, h; int in = 0; sprintf(p, "%sLIB\\API.TXT", tool_dir); h = Fopen(p, 0); if (h < 0) { cannot("nothing can be looked up", "LIB\\API.TXT is missing."); return 0; }
    n = Fseek(0, h, 2); Fseek(0, h, 0); text = malloc(n + 2); at = malloc(ALL * sizeof(char *)); shown = malloc(ALL * sizeof(short)); names = malloc(ALL * 20L);
    if (!text || !at || !shown || !names) { Fclose(h); return 0; } n = Fread(h, n, text); Fclose(h); if (n < 0) n = 0; text[n] = text[n+1] = 0; nat = 0;
    for (q = text; *q; q = e) { int l = strcspn(q, "\r\n"); e = q + l; if (*e == '\r') *e++ = 0; if (*e) *e++ = 0; if (*q == '@') in = !strcmp(bar(q) + 1, "BASIC") == (lang == 2); else if (in && l && *q != ';' && *q != '+' && nat < ALL) at[nat++] = q; }
    return 1;
}
static void unload(void) { free(text); free(at); free(shown); free(names); text = names = NULL; at = NULL; shown = NULL; }
static void surround(const char *entry) { char *q = text; group = dflt = ""; while (q < entry) { char *e = q + strlen(q) + 1; if (*q == '@') { group = q; dflt = e; } while (!*e && e < entry) e++; q = e; } }        /* the group of an entry */

/* ---- the parameters ---- */
/* parameter k of a prototype: its name in b. 0: there is none. *wide: how many bytes in assembly */
static int param(const char *p, int k, char *b, int *wide) {
    int n, depth = 0; const char *s = name_in(p, &n) + n, *e, *q; if (lang == 2) { while (*s == ' ' || *s == '(') s++; } else if (*s == '(') s++; else return 0;
    for (;; s++) {
        for (e = s; *e && *e != '|' && !(depth == 0 && (*e == ',' || *e == ')' || (lang == 2 && (*e == ';' || *e == ' ')))); e++) if (*e == '(') depth++; else if (*e == ')') depth--;
        if (e == s && (!*e || *e == '|' || *e == ')')) return 0;
        if (!k--) break; if (!*e || *e == '|' || *e == ')') return 0; s = e;
    }
    *wide = 4; if (lang == 2) { while (*s == '#') s++; n = e - s; } else {
        for (q = s; q < e && *q == ' '; q++) ; if (!strncmp(q, "double", 6)) { for (n = 0; q + n < e && q[n] != '*'; n++) ; if (q + n == e) *wide = 8; }
        for (q = s; q < e - 1 && !(q[0] == '(' && q[1] == '*'); q++) ; if (q < e - 1) { s = q + 2; for (n = 0; isalnum(s[n]) || s[n] == '_'; n++) ; } else { while (e > s && !isalnum(e[-1]) && e[-1] != '.') e--; for (q = e; q > s && (isalnum(q[-1]) || q[-1] == '_' || q[-1] == '.'); q--) ; n = e - q; s = q; }
        if (n == 4 && !strncmp(s, "void", 4)) return 0;
    }
    if (n > 40) n = 40; memcpy(b, s, n); b[n] = 0; return 1;
}
static int listed(const char *l, const char *name) { int n = strlen(name); while (*l && *l != '=' && *l != '|') { if (!strncmp(l, name, n) && (l[n] == ',' || l[n] == '=')) return 1; l += strcspn(l, ",=|"); if (*l == ',') l++; } return 0; }
/* the part that explains it: "x,y=the place" */
static const char *meaning(const char *entry, const char *name) {
    const char *q = bar((char *)entry); q = q ? bar((char *)q + 1) : NULL; for (; q; q = bar((char *)q + 1)) if (q[1] != '=' && listed(q + 1, name)) return q + 1;
    for (q = dflt; *q == '+'; q = next_line((char *)q)) { while (!*q) q++; if (listed(q + 1, name)) return q + 1; } return NULL;
}
static const char *result(const char *entry) { const char *q = strstr(entry, "|="); return q ? q + 2 : NULL; }
/* copies a part of the text: up to the next | */
static int part(char *b, const char *s, int max) { int n = 0; while (*s && *s != '|' && n < max - 1) if (!strncmp(s, "&#124;", 6)) { b[n++] = '|'; s += 6; } else b[n++] = *s++; b[n] = 0; return n; }

/* ---- the dialog ---- */
static int yy, cols;
static void wrap(const char *s, int in, int in2) {              /* writes a text folded; the first line at in, the others at in2 */
    while (*s) { int n = strlen(s), w = cols - in, k; if (n > w) { for (k = w; k > 0 && s[k] != ' '; k--) ; n = k > 0 ? k : w; } draw_textn(in * app_tw + 4, yy, s, n); yy += app_th; s += n; while (*s == ' ') s++; in = in2; }
}
/* for others: a text folded into a canvas, from y on; how far it went */
int api_wrap(CONTROL *c, const char *s, int bold, int y) { GRECT r; (void)bold; ctl_rect(c, &r); cols = r.w / app_tw - 1; yy = y ? y : 2; draw_font(FIXED_FONT); wrap(s, 0, 0); return yy; }
void api_draw(FORM *f, CONTROL *c) {
    char b[400], n[42]; const char *e, *m, *last = NULL; GRECT r; int k, wide, l; (void)f; ctl_rect(c, &r); cols = r.w / app_tw - 1; yy = 2; draw_font(FIXED_FONT);
    if (sel < 0) { wrap("Nothing here has that name.", 0, 0); yy += app_th / 2; wrap("For a routine of your own, put the cursor on its name and press Control-J.", 0, 0); return; }
    e = at[sel]; surround(e); part(b, e, sizeof b); draw_style(BOLD); wrap(b, 0, 4); draw_style(PLAIN); yy += app_th / 2; part(b, bar((char *)e) + 1, sizeof b); wrap(b, 0, 0); yy += app_th / 2;
    for (k = 0; param(e, k, n, &wide); k++) { m = meaning(e, n); if (!m || m == last) continue; last = m; l = strcspn(m, "="); memcpy(b, m, l); b[l] = ':'; b[l+1] = ' '; part(b + l + 2, m + l + 1, sizeof b - l - 2); draw_color(BLACK); wrap(b, 1, 3); }
    if (lang != 2 && *mine && strstr(meaning(e, "f") ? meaning(e, "f") : meaning(e, "pattern") ? meaning(e, "pattern") : "", "&frm_") && param(e, 0, n, &wide)) {      /* which forms there are */
        const char *q = mine; int o = sprintf(b, "This project's forms: "); while (*q && o < 340) { l = strcspn(q, "\n"); if (q > mine) o += sprintf(b + o, ", "); o += sprintf(b + o, lang ? "_frm_%.*s" : "&frm_%.*s", l, q); q += l; if (*q) q++; } yy += app_th / 2; draw_color(BLUE); wrap(b, 0, 2); draw_color(BLACK);
    }
    m = result(e); if (m) { strcpy(b, "Result: "); part(b + 8, m, sizeof b - 8); yy += app_th / 2; wrap(b, 0, 2); }
    if (lang != 2) { sprintf(b, "In LIB\\%s", bar((char *)group) + 1); yy += app_th / 2; wrap(b, 0, 0); }
}
static int inside(const char *a, const char *b, const char *w, int n) { for (; a + n <= b; a++) if (same(a, w, n)) return 1; return 0; }
void api_find(FORM *f, CONTROL *c) {                            /* names that start so, then those that have it in them, then descriptions */
    const char *w = ctl_text(&api_text); int n = strlen(w), pass, i, l; char *q = names; (void)f; (void)c; nshown = 0;
    for (pass = 0; pass < (n ? 3 : 1); pass++) for (i = 0; i < nat; i++) {
        const char *s = name_in(at[i], &l), *d = bar(at[i]) + 1; int first = l >= n && same(s, w, n), in = first || inside(s, s + l, w, n);
        if (pass == 0 ? !first : pass == 1 ? !in || first : in || !inside(d, d + strcspn(d, "|"), w, n)) continue; if (q - names > ALL * 20L - 40) break; memcpy(q, s, l); q += l; *q++ = '\n'; shown[nshown++] = i;
    }
    if (q > names) q--; *q = 0; ctl_set_text(&api_names, names); sel = nshown ? shown[0] : -1; if (nshown) ctl_set(&api_names, 0); ctl_enable(&api_insert, sel >= 0 && into); ctl_enable(&api_header, sel >= 0 && lang != 2); ctl_redraw(&api_view);
}
void api_pick(FORM *f, CONTROL *c) { int i = ctl_value(&api_names); (void)f; (void)c; if (i < 0 || i >= nshown) return; sel = shown[i]; ctl_redraw(&api_view); }
/* the cursor keys go through the list */
void api_key(FORM *f, CONTROL *c) { int k = f->keycode >> 8 & 255, i = ctl_value(&api_names); (void)c; if (k == 0x50 && i < nshown - 1) i++; else if (k == 0x48 && i > 0) i--; else return; f->keycode = 0; ctl_set(&api_names, i); api_pick(f, NULL); }

/* ---- a call ---- */
static void put(char **o, const char *fmt, const char *a, const char *b) { sprintf(*o, fmt, a, b); *o += strlen(*o); }
static void write_call(Win *w, int on_name) {
    const char *e = at[sel], *m, *last = NULL, *in; char n[42], b[400], *o, *t = malloc(6000), nm[42]; int k, l, wide, sum = 0, words = 0; if (!t) return; o = t; surround(e); in = edit_indent(w); { int z; const char *s = name_in(e, &z); if (z > 40) z = 40; memcpy(nm, s, z); nm[z] = 0; }
    { static const char *const open[] = { "/* ", "; ", "' " }, *const more[] = { "   ", "; ", "' " }; int s = lang;
      part(b, bar((char *)e) + 1, sizeof b); if (s != 1) { put(&o, "%s", in, ""); } else in = ""; put(&o, "%s%s", open[s], b);
      for (k = 0; param(e, k, n, &wide); k++) { m = meaning(e, n); if (!m || m == last || s == 1) continue; last = m; l = strcspn(m, "="); put(&o, "\n%s%s", in, more[s]); memcpy(o, m, l); o += l; *o++ = ':'; *o++ = ' '; o += part(o, m + l + 1, 300); }
      m = result(e); if (m) { put(&o, "\n%s%sresult: ", in, more[s]); o += part(o, m, 300); if (s == 1) put(&o, "%s", ", in d0", ""); } put(&o, "%s", s ? "\n" : " */\n", ""); }
    if (on_name) { *o = 0; edit_put(w, t, 0); free(t); return; }        /* the call is there already */
    if (lang == 1) {
        for (k = 0; param(e, k, n, &wide); k++) if (strcmp(n, "...")) words++;
        for (k = words - 1; k >= 0; k--) { param(e, k, n, &wide); m = meaning(e, n); if (wide == 8) put(&o, "\tmove.l\t#0,-(sp)\n\tmove.l\t#0,-(sp)\t; %s (64 bits): ", n, ""); else put(&o, "\tmove.l\t#0,-(sp)\t; %s: ", n, ""); if (m) o += part(o, strchr(m, '=') + 1, 200); *o++ = '\n'; sum += wide; }
        put(&o, "\tjsr\t_%s\n", nm, ""); if (sum) { sprintf(o, sum <= 8 ? "\taddq.l\t#%d,sp\n" : "\tlea\t%d(sp),sp\n", sum); o += strlen(o); }
    } else if (lang == 2) { put(&o, "%s", in, ""); o += part(o, e, 200); *o++ = '\n'; }
    else { put(&o, "%s%s(", in, nm); for (k = 0; param(e, k, n, &wide); k++) if (strcmp(n, "...")) put(&o, "%s%s", k ? ", " : "", n); put(&o, "%s", ");\n", ""); }
    *o = 0; edit_put(w, t, 1); free(t);
}
/* w: the name at its cursor, or the one that is marked, is looked up */
void api_look(void) {
    Win *w = win_top_edit(); int r, on = 0; char p[140]; into = w != NULL && !((Doc *)w->d)->readonly; *word = 0; lang = 0;
    if (w) { int s = is_source(((Doc *)w->d)->path); lang = s == 3 ? 2 : s == 2 ? 1 : 0; on = edit_word(w, word, sizeof word); if (lang == 1 && *word == '_') memmove(word, word + 1, strlen(word)); } else if (have_prj) lang = prj.type == PT_BASIC ? 2 : prj.type == PT_ASM ? 1 : 0;
    graf_mouse(BUSYBEE, NULL); r = load(); form_names(mine, sizeof mine); graf_mouse(ARROW, NULL); if (!r) { unload(); return; }
    ctl_set_text(&api_text, word); api_find(NULL, NULL); if (*word && !nshown) { ctl_set_text(&api_text, ""); api_find(NULL, NULL); sel = -1; ctl_set(&api_names, -1); ctl_enable(&api_insert, 0); ctl_enable(&api_header, 0); }
    r = form_modal(&frm_api); if (!r || sel < 0) { unload(); return; } if (r == &api_header - frm_api.ctl + 1) { int l; const char *s = name_in(at[sel], &l); surround(at[sel]); sprintf(p, "%sLIB\\%s", tool_dir, bar((char *)group) + 1); memcpy(word, s, l); word[l] = 0; open_file(p, 0); w = win_top_edit(); if (w) { ((Doc *)w->d)->readonly = 1; edit_goto(w, 1); edit_find(w, word, 1, 1); } }
    else if (w) { int l; const char *s = name_in(at[sel], &l); int z = l == strlen(word) && same(s, word, l); if (z && on == 1) edit_drop_word(w); write_call(w, z && on == 2); }
    unload();
}
