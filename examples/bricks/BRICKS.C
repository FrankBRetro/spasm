/* Bricks: a game in a window or over the whole screen, with any resolution and any number of colours. It draws only with the VDI and
 * waits only in evnt_multi, so other programs go on under every system that has them. Copyright (c) 2026 Francis C Bullen. MIT licence.
 *
 * The three ideas in it:
 *   - The picture is made in memory first and then copied, so nothing flickers. vr_recfl cannot draw there, but vrt_cpyfm can: it copies
 *     a pattern of one plane in a colour. One pattern with all dots set makes boxes, one with a circle makes the ball.
 *   - Only what has changed is copied, through the window's rectangle list.
 *   - "The whole screen" is a window without a frame, as big as the screen. It is on top like any other window and can be left like one. */
#include <gem.h>
#include <draw.h>                               /* only for the names of the colours */
#include <tos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the field in its own units; each is "scale" dots wide and high */
enum { WIDTH = 160, HEIGHT = 120, COLUMNS = 10, ROWS = 6, BRICK_W = 16, BRICK_H = 6, BRICKS_Y = 12, BAT_W = 26, BAT_H = 4, BAT_Y = 112, BALL = 4 };
enum { FINE = 16, STEP = 4 };                   /* the ball's place is 16 times as fine; a step is 4 ticks, 50 are a second */

static int vdi, planes, screen_w, screen_h, char_h, id;
static int window = -1, full, scale, bar, off_x, off_y;         /* bar: the line above the field, for the numbers */
static MFDB screen, picture, solid, round_;     /* screen stays empty: that is how the VDI knows the screen */
static char brick[ROWS][COLUMNS];
static int left_, lives = 3, bat = (WIDTH - BAT_W) / 2, ball_x, ball_y, dx, dy, waiting = 1, paused, done, tell;
static long points;
static struct { short row, column; } gone[8]; static int ngone, least_x, least_y, most_x, most_y;     /* what play has to draw anew: bricks, and where the ball was */

/* ---- pictures in memory ---- */

static int bitmap(MFDB *m, int w, int h, int n)
{
    free(m->fd_addr);
    memset(m, 0, sizeof *m);
    m->fd_w = w;
    m->fd_h = h;
    m->fd_wdwidth = (w + 15) / 16;
    m->fd_nplanes = n;
    m->fd_addr = malloc((long)m->fd_wdwidth * 2 * h * n);
    return m->fd_addr != NULL;
}

/* as big as "scale" says. 0: not enough memory */
static int make_pictures(void)
{
    int x, y, r = BALL * scale;
    long cx, cy;
    if (!bitmap(&picture, WIDTH * scale, HEIGHT * scale, planes) || !bitmap(&solid, WIDTH * scale, HEIGHT * scale, 1) || !bitmap(&round_, r, r, 1))
    {
        return 0;
    }
    memset(solid.fd_addr, 0xff, (long)solid.fd_wdwidth * 2 * solid.fd_h);
    memset(round_.fd_addr, 0, (long)round_.fd_wdwidth * 2 * r);
    for (y = 0; y < r; y++)
    {
        for (x = 0; x < r; x++)
        {
            cx = 2 * x + 1 - r;
            cy = 2 * y + 1 - r;
            if (cx * cx + cy * cy <= (long)r * r)
            {
                ((short *)round_.fd_addr)[y * round_.fd_wdwidth + x / 16] |= 0x8000 >> (x & 15);
            }
        }
    }
    return 1;
}

/* one plane into the picture, in a colour; place and size in units. mode 1: with the ground around it, 2: only the dots that are set */
static void stamp(const MFDB *from, int mode, int x, int y, int w, int h, int color)
{
    short p[8], c[2];
    if (x < 0)
    {
        w += x;
        x = 0;
    }
    if (y < 0)
    {
        h += y;
        y = 0;
    }
    if (x + w > WIDTH)
    {
        w = WIDTH - x;
    }
    if (y + h > HEIGHT)
    {
        h = HEIGHT - y;
    }
    if (w <= 0 || h <= 0)
    {
        return;
    }
    p[0] = p[1] = 0;
    p[2] = w * scale - 1;
    p[3] = h * scale - 1;
    p[4] = x * scale;
    p[5] = y * scale;
    p[6] = p[4] + p[2];
    p[7] = p[5] + p[3];
    c[0] = planes == 1 && color != WHITE ? BLACK : color;
    c[1] = WHITE;
    vrt_cpyfm(vdi, mode, p, from, &picture, c);
}

static void box(int x, int y, int w, int h, int color)
{
    stamp(&solid, 1, x, y, w, h, color);
}

/* ---- the window ---- */

static void work_area(GRECT *r)
{
    wind_rect(window, WF_WORKXYWH, r);
}

/* the numbers are drawn on the screen itself: they have a line of their own, where nothing moves */
static void draw_numbers(int x, int y, int w)
{
    char b[50];
    GRECT r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = bar;
    vsf_color(vdi, WHITE);
    vr_recfl(vdi, &r);
    sprintf(b, "%ld   Balls %d", points, lives);
    v_gtext(vdi, x + 8, y + 2, b);
    if (paused || waiting)
    {
        const char *s = lives <= 0 ? "Again: click" : paused ? "Pause" : full ? "Click. Back: Esc" : "Click. All: F";
        v_gtext(vdi, x + w - vqt_width(vdi, s, (int)strlen(s)) - 8, y + 2, s);
    }
}

/* shows what is in "area" of the screen, but only where no other window is. numbers: that line, too */
static void show(const GRECT *area, int numbers)
{
    GRECT r, work, all;
    short p[8];
    work_area(&work);
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    wind_rect(window, WF_FIRSTXYWH, &r);
    while (r.w && r.h)
    {
        all.x = all.y = 0;                      /* a window can be partly outside */
        all.w = screen_w;
        all.h = screen_h;
        if (rc_intersect(area, &r) && rc_intersect(&all, &r))
        {
            vs_clip(vdi, 1, &r);
            if (numbers)
            {
                if (full)                       /* what the field leaves free */
                {
                    vsf_color(vdi, BLACK);
                    vr_recfl(vdi, &r);
                }
                draw_numbers(off_x + work.x, off_y + work.y, WIDTH * scale);
            }
            all.x = work.x + off_x;             /* the part of the picture that is here */
            all.y = work.y + off_y + bar;
            all.w = WIDTH * scale;
            all.h = HEIGHT * scale;
            if (rc_intersect(&r, &all))
            {
                p[0] = all.x - work.x - off_x;
                p[1] = all.y - work.y - off_y - bar;
                p[2] = p[0] + all.w - 1;
                p[3] = p[1] + all.h - 1;
                p[4] = all.x;
                p[5] = all.y;
                p[6] = all.x + all.w - 1;
                p[7] = all.y + all.h - 1;
                vro_cpyfm(vdi, 3, p, &picture, &screen);
            }
            vs_clip(vdi, 0, &r);
        }
        wind_rect(window, WF_NEXTXYWH, &r);
    }
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
}

/* makes a part of the picture anew and shows it. Units */
static void renew(int x, int y, int w, int h)
{
    static const short color[ROWS] = { RED, YELLOW, GREEN, CYAN, BLUE, MAGENTA };
    int i, k;
    GRECT r, work;
    box(x, y, w, h, BLACK);
    for (i = 0; i < ROWS; i++)
    {
        for (k = 0; k < COLUMNS; k++)
        {
            int bx = k * BRICK_W, by = BRICKS_Y + i * BRICK_H;
            if (brick[i][k] && bx < x + w && bx + BRICK_W > x && by < y + h && by + BRICK_H > y)
            {
                box(bx, by, BRICK_W - 1, BRICK_H - 1, planes == 1 ? WHITE : color[i]);
            }
        }
    }
    box(bat, BAT_Y, BAT_W, BAT_H, WHITE);
    stamp(&round_, 2, ball_x / FINE, ball_y / FINE, BALL, BALL, WHITE);
    work_area(&work);
    r.x = work.x + off_x + x * scale;
    r.y = work.y + off_y + bar + y * scale;
    r.w = w * scale;
    r.h = h * scale;
    show(&r, 0);
}

static void show_numbers(void)
{
    GRECT r;
    work_area(&r);
    r.x += off_x;
    r.y += off_y;
    r.w = WIDTH * scale;
    r.h = bar;
    show(&r, 1);
    tell = 0;
}

/* opens the window: a normal one, or the whole screen. 0: not possible */
static int open_window(int whole)
{
    GRECT desk, in, out;
    int kind = whole ? 0 : NAME | CLOSER | MOVER | FULLER, was = window;
    wind_rect(0, WF_WORKXYWH, &desk);
    bar = char_h + 4;
    scale = 1;
    while (WIDTH * (scale + 1) <= (whole ? desk.w : desk.w * 3 / 4) && HEIGHT * (scale + 1) + bar <= (whole ? desk.h : desk.h * 3 / 4))
    {
        scale++;
    }
    while (!make_pictures())
    {
        if (--scale < 1)
        {
            return 0;
        }
    }
    if (whole)
    {
        out.x = out.y = 0;
        out.w = screen_w;
        out.h = screen_h;
        off_x = desk.x + (desk.w - WIDTH * scale) / 2;          /* below the menu bar: some systems never let a window cover it */
        off_y = desk.y + (desk.h - HEIGHT * scale - bar) / 2;
    }
    else
    {
        in.x = desk.x + (desk.w - WIDTH * scale) / 2;
        in.y = desk.y + (desk.h - HEIGHT * scale - bar) / 2;
        in.w = WIDTH * scale;
        in.h = HEIGHT * scale + bar;
        wind_calc(WC_BORDER, kind, &in, &out);
        off_x = off_y = 0;
    }
    full = whole;
    if (was >= 0)                               /* first the old one away: some systems have only a few windows */
    {
        wind_close(was);
        wind_delete(was);
    }
    window = wind_create(kind, &out);
    if (window < 0)
    {
        return 0;
    }
    if (!whole)
    {
        wind_str(window, WF_NAME, " Bricks ");
    }
    wind_open(window, &out);
    renew(0, 0, WIDTH, HEIGHT);
    return 1;                                   /* the system sends a WM_REDRAW for the rest */
}

/* ---- the game: 50 steps a second ---- */

static void new_ball(void)
{
    waiting = 1;
    dx = (rand() & 1 ? 1 : -1) * (12 + rand() % 8);
    dy = -20;
    tell = 1;
}

static void new_wall(void)
{
    memset(brick, 1, sizeof brick);
    left_ = ROWS * COLUMNS;
}

static int hit(int x, int y)                    /* a brick there? Then it is gone */
{
    int i = (y - BRICKS_Y) / BRICK_H, k = x / BRICK_W;
    if (y < BRICKS_Y || i >= ROWS || k < 0 || k >= COLUMNS || !brick[i][k])
    {
        return 0;
    }
    brick[i][k] = 0;
    left_--;
    points += 10 * (ROWS - i);
    tell = 1;
    if (ngone < 8)
    {
        gone[ngone].row = i;
        gone[ngone++].column = k;
    }
    return 1;
}

static void been(void)                          /* the ball has been here */
{
    int x = ball_x / FINE, y = ball_y / FINE;
    least_x = x < least_x ? x : least_x;
    least_y = y < least_y ? y : least_y;
    most_x = x > most_x ? x : most_x;
    most_y = y > most_y ? y : most_y;
}

static void step(void)
{
    int x, y, half = BALL / 2;
    if (waiting)                                /* it lies on the bat */
    {
        ball_x = (bat + BAT_W / 2 - half) * FINE;
        ball_y = (BAT_Y - BALL) * FINE;
        return;
    }
    ball_x += dx;
    x = ball_x / FINE;
    y = ball_y / FINE;
    if (ball_x < 0 || x + BALL > WIDTH || hit(dx > 0 ? x + BALL - 1 : x, y + half))
    {
        ball_x -= dx;
        dx = -dx;
        x = ball_x / FINE;
    }
    ball_y += dy;
    y = ball_y / FINE;
    if (ball_y < 0 || hit(x + half, dy > 0 ? y + BALL - 1 : y))
    {
        ball_y -= dy;
        dy = -dy;
    }
    else if (dy > 0 && y + BALL > BAT_Y && y < BAT_Y + BAT_H && x + BALL > bat && x < bat + BAT_W)
    {
        dy = -dy;
        dx = (x + half - bat - BAT_W / 2) * 2;  /* the further out, the flatter */
        dx = dx ? dx : 1;
    }
    else if (y > HEIGHT)
    {
        lives--;
        new_ball();
    }
    if (!left_)
    {
        new_wall();
        new_ball();
        renew(0, 0, WIDTH, HEIGHT);
    }
}

/* moves as much as the time wants, then draws once */
static void play(int mouse_x, int steps)
{
    int old_bat = bat, was_x = ball_x, was_y = ball_y, i;
    GRECT r;
    work_area(&r);
    bat = (mouse_x - r.x - off_x) / scale - BAT_W / 2;
    bat = bat < 0 ? 0 : bat > WIDTH - BAT_W ? WIDTH - BAT_W : bat;
    ngone = 0;
    least_x = least_y = 1000;
    most_x = most_y = 0;
    been();
    while (steps--)
    {
        step();
        been();
    }
    for (i = 0; i < ngone; i++)
    {
        renew(gone[i].column * BRICK_W, BRICKS_Y + gone[i].row * BRICK_H, BRICK_W, BRICK_H);
    }
    if (bat != old_bat)
    {
        renew(bat < old_bat ? bat : old_bat, BAT_Y, abs(bat - old_bat) + BAT_W, BAT_H);
    }
    if (ball_x != was_x || ball_y != was_y)     /* one rectangle with all places since the last picture */
    {
        renew(least_x, least_y, most_x - least_x + BALL, most_y - least_y + BALL);
    }
    if (tell)
    {
        show_numbers();
    }
}

static void click(void)
{
    if (lives <= 0)
    {
        lives = 3;
        points = 0;
        new_wall();
        new_ball();
        renew(0, 0, WIDTH, HEIGHT);
    }
    else if (paused)
    {
        paused = 0;
    }
    else
    {
        waiting = 0;
    }
    tell = 1;
}

/* ---- the rest of the world ---- */

static long counter(void)
{
    return *(volatile long *)0x4ba;             /* 200 a second */
}

/* may the game go on? Not if another window is in front, or if nobody sees this one: SpriNT has several workspaces */
static int seen(void)
{
    short top, a, b, c, d;
    wind_get(0, WF_TOP, &top, &a, &b, &c);
    if (top != window)
    {
        return 0;
    }
    return aes_version < 0x400 || !appl_getinfo(0x5753, &a, &b, &c, &d) || b == c;           /* how many there are, ours, the one that is shown */
}

static void message(short *m)
{
    GRECT r;
    r.x = m[4];
    r.y = m[5];
    r.w = m[6];
    r.h = m[7];
    if (m[0] == AP_TERM)                        /* the system is shut down */
    {
        done = 1;
    }
    if (m[3] != window)
    {
        return;
    }
    switch (m[0])
    {
    case WM_REDRAW:
        show(&r, 1);
        break;
    case WM_TOPPED:
        wind_set(window, WF_TOP, window, 0, 0, 0);
        break;
    case WM_MOVED:
        wind_set(window, WF_CURRXYWH, r.x, r.y, r.w, r.h);
        break;
    case WM_FULLED:
        done = !open_window(1);
        break;
    case WM_CLOSED:
        done = 1;
        break;
    }
}

static void key(int code)
{
    switch (code & 0xff)
    {
    case 'f':
    case 'F':
        done = !open_window(!full);
        break;
    case 'p':
    case 'P':
        paused = !paused;
        tell = 1;
        break;
    case ' ':
        click();
        break;
    case 27:
        if (full)
        {
            done = !open_window(0);
        }
        break;
    case 17:                                    /* Control-Q */
        done = 1;
        break;
    }
}

int main(void)
{
    short in[11], out[57], msg[8], x, y, b, ks, k, n, cw, ch;
    int i, e;
    long now, next;
    if (appl_init() < 0)
    {
        return 1;
    }
    for (i = 0; i < 10; i++)
    {
        in[i] = 1;
    }
    in[10] = 2;
    vdi = v_opnvwk(in, out);
    screen_w = out[0] + 1;
    screen_h = out[1] + 1;
    in[0] = 1;
    vdi_call(vdi, 102, 0, NULL, 0, in, 1, NULL, 0, out, 45);    /* vq_extnd */
    planes = out[4];
    vqt_cell(vdi, &cw, &ch);                    /* how big a letter is */
    char_h = ch;
    vswr_mode(vdi, 1);
    vsf_interior(vdi, 1);
    vsf_perimeter(vdi, 0);
    vst_alignment(vdi, 0, 5);                   /* text by its top */
    new_wall();
    new_ball();
    step();
    graf_mouse(ARROW, NULL);
    done = !open_window(0);
    next = Supexec(counter);
    while (!done)
    {
        e = evnt_multi(MU_MESAG | MU_KEYBD | MU_BUTTON | MU_TIMER, 1, 1, 1, 0, NULL, 0, NULL, msg, seen() && !paused ? 10 : 200, &x, &y, &b, &ks, &k, &n);
        if (e & MU_MESAG)
        {
            message(msg);
        }
        if (e & MU_KEYBD && !done)
        {
            key(k);
        }
        if (e & MU_BUTTON && !done && wind_find(x, y) == window)
        {
            click();
        }
        now = Supexec(counter);
        if (done)
        {
            break;
        }
        if (!seen() || paused || now - next > 100)              /* stand still, and do not catch up later */
        {
            next = now;
            if (tell)
            {
                show_numbers();
            }
        }
        else if (now - next >= STEP)
        {
            i = (int)(now - next) / STEP;
            next += i * STEP;
            play(x, i);
        }
    }
    if (window >= 0)
    {
        wind_close(window);
        wind_delete(window);
    }
    v_clsvwk(vdi);
    appl_exit();
    return 0;
}
