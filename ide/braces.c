/* Braces: on lines of their own, one below the other, or at the end of the line as in K&R. Only whole lines are changed:
 * { a; b; } in one line, initializers and macros stay as they are. Functions have theirs on its own line in both styles. */
#include "ide.h"
int kr_braces, align_braces = 1;
/* where the code of a line ends, without a comment behind it; com: inside a comment at the start, and set for the next line */
int code_end(const char *s, int *com) {
    int i = 0, e = 0;
    while (s[i]) {
        if (*com) { if (s[i] == '*' && s[i+1] == '/') { *com = 0; i += 2; } else i++; continue; }
        if (s[i] == '/' && s[i+1] == '*') { *com = 1; i += 2; continue; } if (s[i] == '/' && s[i+1] == '/') break;
        if (s[i] == '"' || s[i] == '\'') { int c = s[i++]; while (s[i] && s[i] != c) { if (s[i] == '\\' && s[i+1]) i++; i++; } if (s[i]) i++; e = i; continue; }
        if (s[i] != ' ' && s[i] != '\t') e = i + 1; i++;
    }
    return e;
}
static int indent(const char *s) { int i = 0; while (s[i] == ' ' || s[i] == '\t') i++; return i; }
/* s: lines with \n; com: it starts inside a comment. The result is to be freed; NULL: no memory */
char *braces(const char *s, int kr, int com) {
    long n = strlen(s), at = 0; char *o = malloc(n * 2 + 100), *l; int was, macro = 0; long pe = -1, pstart = 0; int pin = 0;       /* pe: the end of the code in the line before, pstart: its start, in o */
    if (!o) return NULL; l = malloc(n + 1); if (!l) { free(o); return NULL; }
    while (*s) {
        int k = strcspn(s, "\n"), nl = s[k] == '\n', in, e, m; memcpy(l, s, k); l[k] = 0; s += k + nl; was = com; m = macro; in = indent(l); if (l[in] == '#' && !com) m = 1; e = code_end(l, &com); macro = m && k && l[k-1] == '\\';
        if (!m && !was && !com && e > in) {
            if (!kr) {
                int else_ = l[in] == '}' && !strncmp(l + in + 1 + indent(l + in + 1), "else", 4);
                if (else_) { memcpy(o + at, l, in); at += in; o[at++] = '}'; o[at++] = '\n'; { int q = in + 1 + indent(l + in + 1); memmove(l + in, l + q, strlen(l + q) + 1); e -= q - in; } }
                if (l[e-1] == '{' && e - 1 > in) {
                    int b = e - 1; while (b > in && (l[b-1] == ' ' || l[b-1] == '\t')) b--;
                    if (l[b-1] != '=' && l[b-1] != ',' && l[b-1] != '{' && l[b-1] != ']') {
                        memcpy(o + at, l, b); at += b; { char *rest = l + e; rest += indent(rest); if (*rest) { o[at++] = ' '; o[at++] = ' '; strcpy(o + at, rest); at += strlen(rest); } }
                        o[at++] = '\n'; memcpy(o + at, l, in); at += in; o[at++] = '{'; if (nl) o[at++] = '\n'; continue;
                    }
                }
            } else if (pe >= 0 && (in || o[pe-1] != ')')) {
                if (l[in] == '{' && e == in + 1 && !l[e] && in == pin && !strchr(";{},=", o[pe-1])) { memmove(o + pe + 2, o + pe, at - pe); o[pe] = ' '; o[pe+1] = '{'; at += 2; pe += 2; continue; }
                if (!strncmp(l + in, "else", 4) && !isalnum(l[in+4]) && l[in+4] != '_' && in == pin && pe == pstart + pin + 1 && o[pe-1] == '}' && pe == at - 1) { at = pe; o[at++] = ' '; pstart = at - pin - 2; strcpy(o + at, l + in); pe = at + e - in; at += strlen(l + in); if (nl) o[at++] = '\n'; continue; }
            }
        }
        pstart = at; pin = in; strcpy(o + at, l); pe = !m && !was && e > in ? at + e : -1; at += strlen(l); if (nl) o[at++] = '\n';
    }
    o[at] = 0; free(l); return o;
}
