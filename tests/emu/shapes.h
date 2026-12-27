/* SpriNTtoMac's shapes, for the simulated VDI (EMU_SHAPES=1): the escape "SH" of its SHAPES-FOR-SPIDE.txt. There are two pixels for one, both
 * ways, in a second picture; "shot" writes that one then. EMU_SHAPES=2 says what is drawn. A list with a mistake ends the test. SVG is only
 * shown as a round box. Included by gem.c. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <math.h>

static uint8_t hi[2 * MAXH][2 * MAXW][3];       /* the picture with all pixels... */
static bool is_fine[MAXH][MAXW];                /* ...good where a shape was the last that was drawn */
static int fine_on;

typedef struct
{
    double x, y;
} Pt;
enum { MOST_PTS = 4000, MOST_SUBS = 200 };
static Pt pts[MOST_PTS];
static int npts, sub[MOST_SUBS + 1], nsub;
static bool closed[MOST_SUBS];
static struct
{
    int kind, n;                                /* 0 one colour, 1 linear, 2 radial */
    double x1, y1, x2, y2, at[16], a[16], c[16][3], alpha;
} ink;

static void pen_rgb(int pen, double *c)
{
    for (int k = 0; k < 3; k++)
    {
        c[k] = pen < 16 ? pal[pen & 15][k] : pens[pen & 255][k] * 255 / 1000;
    }
}

static void colour_at(double x, double y, double *c, double *a)
{
    double t = 0;
    int i;
    if (ink.kind == 1)
    {
        double dx = ink.x2 - ink.x1, dy = ink.y2 - ink.y1, l = dx * dx + dy * dy;
        t = l > 0 ? ((x - ink.x1) * dx + (y - ink.y1) * dy) / l : 1;
    }
    else if (ink.kind == 2)
    {
        t = hypot(x - ink.x1, y - ink.y1) / (ink.x2 > 0 ? ink.x2 : 1);
    }
    for (i = 0; i + 1 < ink.n && ink.at[i + 1] < t; i++)
    {
    }
    double f = i + 1 < ink.n && ink.at[i + 1] > ink.at[i] ? (t - ink.at[i]) / (ink.at[i + 1] - ink.at[i]) : 0;
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    int j = i + 1 < ink.n ? i + 1 : i;
    for (int k = 0; k < 3; k++)
    {
        c[k] = ink.c[i][k] + f * (ink.c[j][k] - ink.c[i][k]);
    }
    *a = (ink.a[i] + f * (ink.a[j] - ink.a[i])) * ink.alpha;
}

static void add_pt(double x, double y)
{
    if (npts == MOST_PTS)
    {
        stop("shapes: a path is too long for the simulator");
    }
    pts[npts++] = (Pt){ x, y };
    sub[nsub] = npts;
}

static void curve(Pt a, Pt b, Pt c, Pt d)
{
    for (int i = 1; i <= 12; i++)
    {
        double t = i / 12.0, u = 1 - t;
        add_pt(u * u * u * a.x + 3 * u * u * t * b.x + 3 * u * t * t * c.x + t * t * t * d.x, u * u * u * a.y + 3 * u * u * t * b.y + 3 * u * t * t * c.y + t * t * t * d.y);
    }
}

static void round_box(double x, double y, double w, double h, const double *r)
{
    static const int cx[4] = { 0, 1, 1, 0 }, cy[4] = { 0, 0, 1, 1 };
    double most = (w < h ? w : h) / 2;
    npts = nsub = 0;
    sub[0] = 0;
    for (int i = 0; i < 4; i++)
    {
        double q = r[i] < 0 ? 0 : r[i] > most ? most : r[i], mx_ = x + (cx[i] ? w - q : q), my_ = y + (cy[i] ? h - q : q);
        for (int k = 0; k <= 8; k++)
        {
            double a = M_PI + i * M_PI / 2 + k * M_PI / 16;
            add_pt(mx_ + q * cos(a), my_ + q * sin(a));
        }
    }
    closed[0] = true;
    nsub = 1;
}

/* how: 0 filled, winding; 1 filled, even-odd; otherwise an outline so wide. soft: a shadow's edge */
static void paint_shape(double how, double wide, double soft, const double *box_)
{
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9, out = wide / 2 + soft + 1;
    for (int i = 0; i < npts; i++)
    {
        x0 = fmin(x0, pts[i].x);
        y0 = fmin(y0, pts[i].y);
        x1 = fmax(x1, pts[i].x);
        y1 = fmax(y1, pts[i].y);
    }
    int l = (int)floor((x0 - out) * 2), t = (int)floor((y0 - out) * 2), r = (int)ceil((x1 + out) * 2), b = (int)ceil((y1 + out) * 2);
    l = l < clip.x * 2 ? clip.x * 2 : l;
    t = t < clip.y * 2 ? clip.y * 2 : t;
    r = r > (clip.x + clip.w) * 2 ? (clip.x + clip.w) * 2 : r;
    b = b > (clip.y + clip.h) * 2 ? (clip.y + clip.h) * 2 : b;
    for (int y = t; y < b; y++)
    {
        for (int x = l; x < r; x++)
        {
            double cover = 0;
            for (int k = 0; k < 16; k++)
            {
                double px_ = (x + (k % 4 + 0.5) / 4) / 2, py_ = (y + (k / 4 + 0.5) / 4) / 2;
                if (soft > 0)
                {
                    double q = box_[4], dx = fmax(fmax(box_[0] + q - px_, px_ - box_[0] - box_[2] + q), 0), dy = fmax(fmax(box_[1] + q - py_, py_ - box_[1] - box_[3] + q), 0), d = hypot(dx, dy) - q, f = 0.5 - d / (2 * soft);
                    cover += f < 0 ? 0 : f > 1 ? 1 : f;
                    k += 4;
                    continue;
                }
                int wind = 0;
                bool near = false;
                for (int s = 0; s < nsub && !near; s++)
                {
                    int from = s ? sub[s] : 0, to = s + 1 < nsub ? sub[s + 1] : npts, n = to - from;
                    for (int i = 0; i < n; i++)
                    {
                        Pt p = pts[from + i], q = pts[from + (i + 1) % n];
                        if (wide > 0)
                        {
                            if (i == n - 1 && !closed[s])
                            {
                                break;
                            }
                            double dx = q.x - p.x, dy = q.y - p.y, len = dx * dx + dy * dy, f = len > 0 ? ((px_ - p.x) * dx + (py_ - p.y) * dy) / len : 0;
                            f = f < 0 ? 0 : f > 1 ? 1 : f;
                            if (hypot(px_ - p.x - f * dx, py_ - p.y - f * dy) <= wide / 2)
                            {
                                near = true;
                                break;
                            }
                        }
                        else if ((p.y <= py_) != (q.y <= py_) && p.x + (py_ - p.y) * (q.x - p.x) / (q.y - p.y) > px_)
                        {
                            wind += p.y < q.y ? 1 : -1;
                        }
                    }
                }
                cover += wide > 0 ? near : how == 1 ? wind & 1 : wind != 0;
            }
            cover /= soft > 0 ? 4 : 16;
            if (cover <= 0)
            {
                continue;
            }
            if (!is_fine[y / 2][x / 2])
            {
                double c[3];
                pen_rgb(scr[y / 2][x / 2], c);
                for (int k = 0; k < 12; k++)
                {
                    hi[y / 2 * 2 + k / 6][x / 2 * 2 + k / 3 % 2][k % 3] = (uint8_t)c[k % 3];
                }
                is_fine[y / 2][x / 2] = true;
            }
            double c[3], a;
            colour_at((x + 0.5) / 2, (y + 0.5) / 2, c, &a);
            for (int k = 0; k < 3; k++)
            {
                hi[y][x][k] = (uint8_t)(hi[y][x][k] + (c[k] - hi[y][x][k]) * a * cover + 0.5);
            }
        }
    }
}

static void one_colour(double r, double g, double b)
{
    ink.kind = 0;
    ink.n = 1;
    ink.at[0] = 0;
    ink.a[0] = 1;
    ink.c[0][0] = r;
    ink.c[0][1] = g;
    ink.c[0][2] = b;
}

/* gi(n): the words of the list; pt(): the origin */
static int shapes(int n)
{
    static const signed char size[17] = { 0, 1, 2, 1, 5, 4, 0, 2, 1, 2, 4, 5, 8, 4, 1, 8, 6 };
    double ox = pt(0), oy = pt(1), wide = 0;
    int rule = 0, i = 0;
    if (!fine_on)
    {
        return 0;
    }
    if (getenv("EMU_SHAPES")[0] == '2' && n)
    {
        printf("SHAPES %d words at %d %d\n", n, pt(0), pt(1));
    }
    memset(&ink, 0, sizeof ink);
    ink.alpha = 1;
    one_colour(0, 0, 0);
    while (i < n && gi(i))
    {
        int op = gi(i++) & 0xffff, a = i;
        if (op > 16 || a + size[op] > n)
        {
            stop("shapes: an unknown word, or a list that ends too early");
        }
        i += size[op];
        #define G(k) (gi(a + (k)) / 16.0)
        #define U(k) (gi(a + (k)) & 0xffff)
        double x = ox + G(0), y = oy + G(1), w = G(2), h = G(3), c[3];
        switch (op)
        {
            case 1:
                pen_rgb(U(0), c);
                one_colour(c[0], c[1], c[2]);
                continue;
            case 2:
                one_colour(U(0) & 255, U(1) >> 8, U(1) & 255);
                continue;
            case 3:
                if (U(0) > 256)
                {
                    stop("shapes: 0 to 256 for alpha");
                }
                ink.alpha = U(0) / 256.0;
                continue;
            case 4:
            case 5:
            {
                int m = U(op == 4 ? 4 : 3);
                ink.kind = op - 3;
                ink.x1 = x;
                ink.y1 = y;
                ink.x2 = op == 4 ? ox + G(2) : G(2);
                ink.y2 = oy + G(3);
                ink.n = m;
                if (m < 2 || m > 16 || i + 4 * m > n)
                {
                    stop("shapes: 2 to 16 colours for a gradient");
                }
                for (int k = 0; k < m; k++, i += 4)
                {
                    a = i;
                    ink.at[k] = U(0) / 256.0;
                    ink.a[k] = U(1) / 256.0;
                    if (U(0) > 256 || U(1) > 256 || (k && ink.at[k] < ink.at[k - 1]))
                    {
                        stop("shapes: the colours of a gradient");
                    }
                    if (U(2) == 0x8000)
                    {
                        pen_rgb(U(3), ink.c[k]);
                    }
                    else
                    {
                        ink.c[k][0] = U(2) & 255;
                        ink.c[k][1] = U(3) >> 8;
                        ink.c[k][2] = U(3) & 255;
                    }
                }
                continue;
            }
            case 6:
                wide = 0;
                continue;
            case 7:
                wide = G(0);
                continue;
            case 8:
                rule = U(0) & 1;
                continue;
            case 9:
                ox = x;
                oy = y;
                continue;
            case 10:
            case 11:
            case 12:
            case 16:
            {
                double r[4] = { 0, 0, 0, 0 };
                for (int k = 0; k < 4 && op != 10; k++)
                {
                    r[k] = G(op == 12 ? 4 + k : 4);
                }
                if (w < 0 || h < 0)
                {
                    stop("shapes: a box with a negative size");
                }
                round_box(x, y, w, h, r);
                if (op == 16)
                {
                    double b_[5] = { x, y, w, h, fmin(r[0], fmin(w, h) / 2) };
                    paint_shape(0, 0, G(5) > 0 ? G(5) : 0.1, b_);
                    continue;
                }
                break;
            }
            case 13:
                npts = nsub = 0;
                sub[0] = 0;
                for (int k = 0; k < 40; k++)
                {
                    add_pt(x + w / 2 + w / 2 * cos(k * M_PI / 20), y + h / 2 + h / 2 * sin(k * M_PI / 20));
                }
                closed[0] = true;
                nsub = 1;
                break;
            case 14:
            {
                int end = i + U(0);
                Pt at = { 0, 0 };
                if (end > n)
                {
                    stop("shapes: a path that ends too late");
                }
                npts = nsub = 0;
                sub[0] = 0;
                while (i < end)
                {
                    int k = gi(i++);
                    a = i;
                    #define Q(j) ((Pt){ ox + G(2 * (j)), oy + G(2 * (j) + 1) })
                    if (k == 0)
                    {
                        closed[nsub - 1] = true;
                    }
                    else if (k == 1)
                    {
                        sub[nsub] = npts;
                        closed[nsub] = false;
                        nsub++;
                        at = Q(0);
                        pts[npts++] = at;
                        i += 2;
                    }
                    else if (k == 2)
                    {
                        at = Q(0);
                        pts[npts++] = at;
                        i += 2;
                    }
                    else if (k == 4)
                    {
                        int keep = nsub;
                        nsub = MOST_SUBS;       /* add_pt() notes the end of one that is not there */
                        curve(at, Q(0), Q(1), Q(2));
                        nsub = keep;
                        at = Q(2);
                        i += 6;
                    }
                    else
                    {
                        stop("shapes: a path of 0, 1, 2 and 4 is simulated");
                    }
                    if (i > end || nsub >= MOST_SUBS || npts > MOST_PTS - 20)
                    {
                        stop("shapes: a path with a wrong length");
                    }
                }
                break;
            }
            case 15:
            {
                uint32_t p = (uint32_t)U(4) << 16 | (uint32_t)U(5), len = (uint32_t)U(6) << 16 | (uint32_t)U(7);
                double r[4] = { 4, 4, 4, 4 };
                if (rd(p, 4) != 0x3c737667 && rd(p, 4) != 0x3c3f786d)          /* <svg, <?xm */
                {
                    stop("shapes: this is not SVG");
                }
                printf("SVG %g %g %u %g\n", w, h, len, ink.alpha);
                round_box(x + 1, y + 1, w - 2, h - 2, r);
                break;
            }
        }
        paint_shape(rule, wide, 0, NULL);
    }
    return 1;
}
