/* SpriNTtoMac's SprGL for the simulated Atari: EMU_GL=n draws every nth picture, with the processor, and writes it as GL1.PPM, GL2.PPM... Written from SPRGLOP.H and
 * SPRGL.TXT. What it does not have: textures, culling, fog other than linear. Copyright (c) 2026 Francis C Bullen. MIT licence. */
typedef struct { float x, y, z, w, r, g, b, a; } GLV;
static struct {
    int every, shown, files, w, h, mode, nv, tri, vp[4]; bool blend, light, depth, zwrite, mat, on[8]; int src, dst, mm, sp[2], list, lmode;
    float m[2][32][16], col[4], nor[3], ps, clr[4], lpos[8][4], ldif[8][4], amb[4], mdif[4], mamb[4], mem[4]; bool far, fog; float fcol[4], f0, f1;
    GLV *v; int room; uint32_t *cmd[1000]; int cn[1000], cr[1000];
    float *pix, *zb; int pw, ph;
} gl;
static float gl_f(uint32_t v) { union { uint32_t u; float f; } x; x.u = v; return x.f; }
static void gl_id(float *m) { memset(m, 0, 64); m[0] = m[5] = m[10] = m[15] = 1; }
static void gl_reset(void) { gl.sp[0] = gl.sp[1] = 0; gl_id(gl.m[0][0]); gl_id(gl.m[1][0]); gl.ps = 1; gl.zwrite = true; gl.src = 1; gl.far = true; for (int i = 0; i < 4; i++) { gl.col[i] = 1; gl.amb[i] = .2f; gl.mdif[i] = .8f; gl.mamb[i] = .2f; } gl.ldif[0][0] = gl.ldif[0][1] = gl.ldif[0][2] = 1; gl.lpos[0][2] = 1; }
static float *gl_top(void) { return gl.m[gl.mm][gl.sp[gl.mm]]; }
static void gl_mul(const float *b) { float *a = gl_top(), r[16]; for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++) { r[c*4+i] = 0; for (int k = 0; k < 4; k++) r[c*4+i] += a[k*4+i] * b[c*4+k]; } memcpy(a, r, 64); }
static void gl_xf(const float *m, const float *p, float *o) { for (int i = 0; i < 4; i++) o[i] = m[i] * p[0] + m[4+i] * p[1] + m[8+i] * p[2] + m[12+i] * p[3]; }
static void gl_dot(int x, int y, float z, float r, float g, float b, float a) {
    if (x < 0 || y < 0 || x >= gl.pw || y >= gl.ph) return; int i = y * gl.pw + x; if (gl.depth) { if (z >= gl.zb[i]) return; if (gl.zwrite) gl.zb[i] = z; }
    float *p = gl.pix + i * 3, c[3] = { r, g, b }; for (int k = 0; k < 3; k++) p[k] = !gl.blend ? c[k] : gl.dst != 1 ? c[k] * a + p[k] * (1 - a) : gl.src == 1 ? p[k] + c[k] : p[k] + c[k] * a;
}
static void gl_tri(const GLV *a, const GLV *b, const GLV *c) {
    float d = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y); if (!(d > 1e-6f || d < -1e-6f)) return; gl.tri++;
    int x0 = (int)fmaxf(0, floorf(fminf(a->x, fminf(b->x, c->x)))), x1 = (int)fminf((float)gl.pw - 1, ceilf(fmaxf(a->x, fmaxf(b->x, c->x)))), y0 = (int)fmaxf(0, floorf(fminf(a->y, fminf(b->y, c->y)))), y1 = (int)fminf((float)gl.ph - 1, ceilf(fmaxf(a->y, fmaxf(b->y, c->y))));
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { float px = x + .5f, py = y + .5f, v = ((px - a->x) * (c->y - a->y) - (c->x - a->x) * (py - a->y)) / d, w = ((b->x - a->x) * (py - a->y) - (px - a->x) * (b->y - a->y)) / d, u = 1 - v - w; if (u < 0 || v < 0 || w < 0 || (!u && d < 0) || (!v && d < 0) || (!w && d < 0)) continue;
#define GLM(n) (a->n * u + b->n * v + c->n * w)
        gl_dot(x, y, GLM(z), GLM(r), GLM(g), GLM(b), GLM(a)); }
}
static bool gl_near(GLV *a) { return a->w > 1e-3f; }
static GLV gl_screen(GLV v) { v.x = gl.vp[0] + (v.x / v.w + 1) * gl.vp[2] / 2; v.y = gl.ph - gl.vp[1] - (v.y / v.w + 1) * gl.vp[3] / 2; v.z /= v.w; return v; }
static GLV gl_cut(GLV a, GLV b) { float t = (a.w - 2e-3f) / (a.w - b.w); GLV o; float *p = &o.x, *q = &a.x, *r = &b.x; for (int i = 0; i < 8; i++) p[i] = q[i] + (r[i] - q[i]) * t; return o; }
static void gl_poly(const GLV *a, const GLV *b, const GLV *c) {        /* what is behind the eye is cut off */
    GLV in[3] = { *a, *b, *c }, o[4]; int n = 0; for (int i = 0; i < 3; i++) { GLV *p = &in[i], *q = &in[(i + 1) % 3]; if (gl_near(p)) o[n++] = gl_screen(*p); if (gl_near(p) != gl_near(q)) o[n++] = gl_screen(gl_near(p) ? gl_cut(*p, *q) : gl_cut(*q, *p)); }
    for (int i = 2; i < n; i++) gl_tri(&o[0], &o[i-1], &o[i]);
}
static void gl_line(GLV a, GLV b) { if (!gl_near(&a) && !gl_near(&b)) return; if (!gl_near(&a)) a = gl_cut(b, a); else if (!gl_near(&b)) b = gl_cut(a, b); a = gl_screen(a); b = gl_screen(b); float dx = b.x - a.x, dy = b.y - a.y, n = fmaxf(fabsf(dx), fabsf(dy)); if (n > 5000) return; for (int i = 0; i <= (int)n; i++) { float t = n > 0 ? i / n : 0; gl_dot((int)(a.x + dx * t), (int)(a.y + dy * t), a.z + (b.z - a.z) * t, a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t); } }
static void gl_point(GLV a) { if (!gl_near(&a)) return; float s = gl.ps / (gl.far ? a.w : 1) / 2; a = gl_screen(a); s = s < .5f ? .5f : s > 200 ? 200 : s; for (int y = (int)(a.y - s); y <= a.y + s; y++) for (int x = (int)(a.x - s); x <= a.x + s; x++) { float d = hypotf(x + .5f - a.x, y + .5f - a.y) / s; if (d < 1) gl_dot(x, y, a.z, a.r, a.g, a.b, a.a * (1 - d * d)); } }
static void gl_vertex(const float *p) {
    float e[4], c[4], q[4] = { p[0], p[1], p[2], 1 }; GLV *v; if (gl.nv == gl.room) gl.v = realloc(gl.v, (size_t)(gl.room = gl.room * 2 + 1000) * sizeof(GLV)); v = &gl.v[gl.nv++]; const float *m = gl.m[0][gl.sp[0]]; gl_xf(m, q, e); gl_xf(gl.m[1][gl.sp[1]], e, c); v->x = c[0]; v->y = c[1]; v->z = c[2]; v->w = c[3];
    float o[4]; memcpy(o, gl.col, 16);
    if (gl.light) { float n[3], l = 0, *d = gl.mat ? gl.col : gl.mdif, *am = gl.mat ? gl.col : gl.mamb; for (int i = 0; i < 3; i++) { n[i] = m[i] * gl.nor[0] + m[4+i] * gl.nor[1] + m[8+i] * gl.nor[2]; l += n[i] * n[i]; } l = sqrtf(l); if (l > 0) for (int i = 0; i < 3; i++) n[i] /= l;
        for (int i = 0; i < 3; i++) o[i] = gl.mem[i] + am[i] * gl.amb[i]; o[3] = d[3];
        for (int k = 0; k < 8; k++) if (gl.on[k]) { float t[3], s = 0; for (int i = 0; i < 3; i++) { t[i] = gl.lpos[k][i] - (gl.lpos[k][3] ? e[i] : 0); s += t[i] * t[i]; } s = sqrtf(s); s = s > 0 ? (t[0] * n[0] + t[1] * n[1] + t[2] * n[2]) / s : 0; if (s > 0) for (int i = 0; i < 3; i++) o[i] += d[i] * gl.ldif[k][i] * s; } }
    if (gl.fog) { float d = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]), k = gl.f1 == gl.f0 ? 1 : (gl.f1 - d) / (gl.f1 - gl.f0); k = k < 0 ? 0 : k > 1 ? 1 : k; for (int i = 0; i < 3; i++) o[i] = o[i] * k + gl.fcol[i] * (1 - k); }
    v->r = o[0]; v->g = o[1]; v->b = o[2]; v->a = o[3];
}
static void gl_end(void) {
    GLV *v = gl.v; int n = gl.nv, i; if (!gl.pix) { gl.nv = 0; return; }
    switch (gl.mode) { case 0: for (i = 0; i < n; i++) gl_point(v[i]); break; case 1: for (i = 0; i + 1 < n; i += 2) gl_line(v[i], v[i+1]); break; case 2: case 3: for (i = 0; i + 1 < n; i++) gl_line(v[i], v[i+1]); if (gl.mode == 2 && n > 2) gl_line(v[n-1], v[0]); break;
    case 4: for (i = 0; i + 2 < n; i += 3) gl_poly(&v[i], &v[i+1], &v[i+2]); break; case 5: case 8: for (i = 0; i + 2 < n; i++) gl_poly(&v[i], &v[i+1], &v[i+2]); break; case 6: case 9: for (i = 1; i + 1 < n; i++) gl_poly(&v[0], &v[i], &v[i+1]); break; case 7: for (i = 0; i + 3 < n; i += 4) { gl_poly(&v[i], &v[i+1], &v[i+2]); gl_poly(&v[i], &v[i+2], &v[i+3]); } }
    gl.nv = 0;
}
static void gl_floats(uint32_t a, int n, float *to) { while (n--) { *to++ = gl_f(rd(a, 4)); a += 4; } }
static void gl_do(int op, const uint32_t *p, int n) {
    float f[16]; int i; for (i = 0; i < n && i < 16; i++) f[i] = gl_f(p[i]);
    if (gl.list && op != 34) { int l = gl.list; if (gl.cn[l] + n + 1 > gl.cr[l]) gl.cmd[l] = realloc(gl.cmd[l], (size_t)(gl.cr[l] = gl.cr[l] * 2 + n + 100) * 4); gl.cmd[l][gl.cn[l]++] = (uint32_t)op << 16 | (uint32_t)n; memcpy(gl.cmd[l] + gl.cn[l], p, (size_t)n * 4); gl.cn[l] += n; if (gl.lmode != 0x1301) return; }
    switch (op) {
    case 1: gl.mode = (int)p[0]; gl.nv = 0; break; case 2: gl_end(); break; case 3: gl_vertex(f); break; case 4: memcpy(gl.nor, f, 12); break; case 5: memcpy(gl.col, f, 16); break; case 6: break;
    case 7: gl.mm = p[0] == 0x1701; break; case 8: memcpy(gl_top(), f, 64); break; case 9: gl_mul(f); break; case 10: if (gl.sp[gl.mm] < 31) { gl.sp[gl.mm]++; memcpy(gl_top(), gl_top() - 16, 64); } break; case 11: if (gl.sp[gl.mm]) gl.sp[gl.mm]--; else fault(0, " glPopMatrix() without glPushMatrix()"); break;
    case 12: { float m[16]; gl_id(m); memcpy(m + 12, f, 12); gl_mul(m); break; } case 14: { float m[16]; gl_id(m); m[0] = f[0]; m[5] = f[1]; m[10] = f[2]; gl_mul(m); break; }
    case 13: { float m[16], l = sqrtf(f[1] * f[1] + f[2] * f[2] + f[3] * f[3]), x = f[1] / l, y = f[2] / l, z = f[3] / l, c = cosf(f[0] * .01745329f), s = sinf(f[0] * .01745329f), k = 1 - c; gl_id(m); m[0] = x*x*k+c; m[1] = y*x*k+z*s; m[2] = x*z*k-y*s; m[4] = x*y*k-z*s; m[5] = y*y*k+c; m[6] = y*z*k+x*s; m[8] = x*z*k+y*s; m[9] = y*z*k-x*s; m[10] = z*z*k+c; gl_mul(m); break; }
    case 15: { bool on = p[1]; switch (p[0]) { case 0xBE2: gl.blend = on; break; case 0xB50: gl.light = on; break; case 0xB71: gl.depth = on; break; case 0xB57: gl.mat = on; break; case 0x5301: gl.far = on; break; case 0xB60: gl.fog = on; break; default: if (p[0] >= 0x4000 && p[0] < 0x4008) gl.on[p[0] - 0x4000] = on; } break; }
    case 16: if (p[1] == 0x1203) gl_xf(gl.m[0][gl.sp[0]], f + 2, gl.lpos[p[0]]); else if (p[1] == 0x1201) memcpy(gl.ldif[p[0]], f + 2, 16); break;
    case 17: if (p[0] == 0x1201 || p[0] == 0x1602) memcpy(gl.mdif, f + 1, 16); if (p[0] == 0x1200 || p[0] == 0x1602) memcpy(gl.mamb, f + 1, 16); if (p[0] == 0x1600) memcpy(gl.mem, f + 1, 16); break;
    case 18: if (p[0] == 0xB53) memcpy(gl.amb, f + 1, 16); break; case 19: if (p[0] == 0xB63) gl.f0 = f[1]; if (p[0] == 0xB64) gl.f1 = f[1]; if (p[0] == 0xB66) memcpy(gl.fcol, f + 1, 16); break; case 20: gl.src = (int)p[0]; gl.dst = (int)p[1]; break; case 22: gl.zwrite = p[0]; break; case 26: gl.ps = f[0]; break; case 27: memcpy(gl.clr, f, 16); break;
    case 28: if (gl.pix) for (i = 0; i < gl.pw * gl.ph; i++) { if (p[0] & 0x4000) for (int k = 0; k < 3; k++) gl.pix[i*3+k] = gl.clr[k]; if (p[0] & 0x100) gl.zb[i] = 1; } break;
    case 29: for (i = 0; i < 4; i++) gl.vp[i] = (int)p[i]; break;
    case 33: if (p[0] > 0 && p[0] < 1000) { gl.list = (int)p[0]; gl.cn[gl.list] = 0; gl.lmode = (int)p[1]; } break; case 34: gl.list = 0; break;
    case 35: if (p[0] < 1000) { int l = (int)p[0], k = 0; while (k < gl.cn[l]) { uint32_t c = gl.cmd[l][k]; gl_do((int)(c >> 16), gl.cmd[l] + k + 1, (int)(c & 0xffff)); k += 1 + (int)(c & 0xffff); } } break;
    case 37: { gl.mode = (int)p[0]; gl.nv = 0; int z = p[3] == 0x1401 ? 1 : p[3] == 0x1403 ? 2 : 4; if (gl.pix) for (uint32_t k = 0; k < p[2]; k++) { uint32_t j = p[3] ? rd(p[4] + k * (uint32_t)z, z) : p[1] + k; float w[4]; if (p[7]) { gl_floats(p[7] + j * p[8], 3, w); memcpy(gl.nor, w, 12); } if (p[9]) { gl_floats(p[9] + j * p[10], 4, w); memcpy(gl.col, w, 16); } gl_floats(p[5] + j * p[6], 3, w); gl_vertex(w); } gl_end(); break; }
    default: break; }
}
/* a picture is drawn while its commands come, so whether it is wanted is known at the end of the one before it */
static void gl_next(void) { bool want = gl.every && gl.shown % gl.every == gl.every - 1; free(gl.pix); free(gl.zb); gl.pix = gl.zb = NULL; if (want && gl.w) { gl.pw = gl.w; gl.ph = gl.h; gl.pix = calloc((size_t)(gl.pw * gl.ph), 12); gl.zb = calloc((size_t)(gl.pw * gl.ph), 4); for (int i = 0; i < gl.pw * gl.ph; i++) gl.zb[i] = 1; } gl.tri = 0; }
static uint32_t gl_call(uint32_t sp) {          /* sp: the feature, then the long words */
    uint32_t what = rd(sp + 4, 4), a = rd(sp + 12, 4), b = rd(sp + 16, 4); static uint32_t buf[70000];
    switch (what) { case 0: return 1; case 1: gl_reset(); puts("SPRGL opened"); return 1;
    case 2: { if (b > 70000) return 0; for (uint32_t i = 0; i < b; i++) buf[i] = rd(a + i * 4, 4); for (uint32_t i = 0; i < b; ) { int n = (int)(buf[i] & 0xffff), op = (int)(buf[i] >> 16); if (op < 1 || op > 37 || i + 1 + (uint32_t)n > b) fault(0, " a wrong SprGL command"); gl_do(op, buf + i + 1, n); i += 1 + (uint32_t)n; } return 1; }
    case 3: gl.w = (int)a; gl.h = (int)b; if (gl.pix) { char n[30]; snprintf(n, sizeof n, "GL%d.PPM", ++gl.files); FILE *f = fopen(n, "wb"); if (f) { fprintf(f, "P6 %d %d 255\n", gl.pw, gl.ph); for (int i = 0; i < gl.pw * gl.ph * 3; i++) fputc(gl.pix[i] >= 1 ? 255 : gl.pix[i] > 0 ? (int)(gl.pix[i] * 255) : 0, f); fclose(f); } } gl.shown++; gl_next(); return 1;
    case 4: return 1; case 5: printf("SPRGL closed after %d pictures\n", gl.shown); return 1; case 6: return a ? (uint32_t)gl.tri : 1; default: return 1; }
}
