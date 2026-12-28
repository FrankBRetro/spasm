/* The game itself. full_open gives it the whole screen, full_close gives it back: between them it may write into its pages, because no
 * other program and no window is there. Everywhere else a program draws with the VDI.
 *
 * What makes it a good neighbour:
 *   - it waits in full_wait, asleep, and not in a loop of its own
 *   - it moves fifty times a second however long the drawing takes, so it is as fast on a Falcon as on an ST
 *   - it asks blit_run for its sprites: with the blitter where there is one, without getting in the way of others who use it
 *   - it makes a pause when the user has looked at something else (full_was_away)
 *   - it ends when full_wait says 0 (Esc does that, too), F9 puts it to sleep behind the desktop, F10 lets it go on there
 *   - full_close leaves everything as it was
 * Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <full.h>
#include <blit.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>
#include "GAME.H"

enum { WIDTH = 320, HEIGHT = 200, TOP = 12, ROCKS = 7, SHOTS = 4, STARS = 32, THINGS = ROCKS + SHOTS + 1 };
enum { KEY_P = 25 };                            /* where it is on the keyboard; FULL.H has names for those without a letter */
enum { SHIP, ROCK, ROCK2, SHOT, BANG, PICTURES };

/* . is nothing, the letters are colours: see palette */
static const char *const drawing[PICTURES][16] =
{
    {
        ".......ww.......", ".......ww.......", "......wllw......", "......wllw......",
        "......wccw......", ".....wwccww.....", ".....wlccgw.....", "....wwllggww....",
        "....wlllgggw....", "...wwlllgggww...", "..wwllllggggww..", ".wwlllrrrrgggww.",
        "wwllwwrrrrwwggww", "wlww..oooo..wwgw", "ww....yooy....ww", ".......yy......."
    },
    {
        ".....bbbbb......", "...bbnnnnbbb....", "..bnnnnnnnbbb...", ".bnnnddnnnnbbb..",
        ".bnnddddnnnnbb..", "bnnnnddnnnnnbbb.", "bnnnnnnnnnnnbbb.", "bnnnnnnnddnnnbb.",
        "bbnnnnnnddnnnbb.", "bbnnddnnnnnnbbb.", ".bbnddnnnnnnbb..", ".bbbnnnnnnnbbb..",
        "..bbbnnnnbbbb...", "...bbbbbbbbb....", ".....bbbbb......", "................"
    },
    {
        "......bbbb......", "....bbnnnbbb....", "...bnnnnnnnbb...", "..bnnnnnnddnbb..",
        ".bnnnnnnnddnnbb.", ".bnnddnnnnnnnbb.", ".bnnddnnnnnnnbb.", ".bnnnnnnnnnnbbb.",
        ".bbnnnnnddnnbbb.", "..bnnnnddddnbb..", "..bbnnnnddnbbb..", "...bbbnnnnbbb...",
        "....bbbbbbbb....", ".....bbbbb......", "................", "................"
    },
    {
        ".......yy.......", "......yyyy......", "......yyyy......", "......oyyo......",
        "......oyyo......", "......oooo......", ".......rr.......", ".......rr.......",
        "................", "................", "................", "................",
        "................", "................", "................", "................"
    },
    {
        "....y......y....", ".y...oo..oo...y.", "...oorroorroo...", "..ooyyrrrryyoo..",
        "..oyywwyywwyyo..", ".orywwwwwwwwyro.", ".oryywwwwwwyyro.", "yoryywwwwwwyyroy",
        ".oryywwwwwwyyro.", ".orywwwwwwwwyro.", "..oyywwyywwyyo..", "..ooyyrrrryyoo..",
        "...oorroorroo...", ".y...oo..oo...y.", "....y......y....", "................"
    }
};
static const char letters[] = ".wlgcrognbdy";
static const short palette[16] = { 0x000, 0x777, 0x556, 0x334, 0x067, 0x700, 0x740, 0x334, 0x431, 0x654, 0x210, 0x770, 0x222, 0x444, 0x555, 0x777 };
static short pictures[PICTURES][16 * 5];

/* numbers and a few words, 8 dots wide */
static const char font_letters[] = "0123456789AEGMOPRSUVHI ";
static const unsigned char font[][7] =
{
    { 0x3c, 0x66, 0x6e, 0x76, 0x66, 0x66, 0x3c }, { 0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7e }, { 0x3c, 0x66, 0x06, 0x1c, 0x30, 0x60, 0x7e },
    { 0x3c, 0x66, 0x06, 0x1c, 0x06, 0x66, 0x3c }, { 0x0c, 0x1c, 0x3c, 0x6c, 0x7e, 0x0c, 0x0c }, { 0x7e, 0x60, 0x7c, 0x06, 0x06, 0x66, 0x3c },
    { 0x3c, 0x60, 0x7c, 0x66, 0x66, 0x66, 0x3c }, { 0x7e, 0x06, 0x0c, 0x18, 0x30, 0x30, 0x30 }, { 0x3c, 0x66, 0x66, 0x3c, 0x66, 0x66, 0x3c },
    { 0x3c, 0x66, 0x66, 0x3e, 0x06, 0x0c, 0x38 }, { 0x18, 0x3c, 0x66, 0x66, 0x7e, 0x66, 0x66 }, { 0x7e, 0x60, 0x60, 0x7c, 0x60, 0x60, 0x7e },
    { 0x3c, 0x66, 0x60, 0x6e, 0x66, 0x66, 0x3e }, { 0x63, 0x77, 0x7f, 0x6b, 0x63, 0x63, 0x63 }, { 0x3c, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3c },
    { 0x7c, 0x66, 0x66, 0x7c, 0x60, 0x60, 0x60 }, { 0x7c, 0x66, 0x66, 0x7c, 0x6c, 0x66, 0x66 }, { 0x3c, 0x66, 0x60, 0x3c, 0x06, 0x66, 0x3c },
    { 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3c }, { 0x66, 0x66, 0x66, 0x66, 0x66, 0x3c, 0x18 }, { 0x66, 0x66, 0x66, 0x7e, 0x66, 0x66, 0x66 }, { 0x3c, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3c },
    { 0, 0, 0, 0, 0, 0, 0 }
};

/* for the sound chip: Dosound plays such a list by itself. Register, value... $82, n: wait n fiftieths */
static const unsigned char shot_sound[] = { 0, 0x40, 1, 0, 7, 0xfe, 8, 12, 0x82, 1, 0, 0x80, 8, 9, 0x82, 1, 0, 0xe0, 8, 6, 0x82, 1, 8, 0, 0x82, 0 };
static const unsigned char bang_sound[] = { 6, 12, 7, 0xf7, 8, 15, 0x82, 3, 6, 20, 8, 12, 0x82, 5, 6, 31, 8, 8, 0x82, 7, 8, 4, 0x82, 7, 8, 0, 7, 0xff, 0x82, 0 };

/* places are 16 times as fine as dots */
typedef struct { short x, y, dx, dy, on, picture; } THING;
static THING ship, rock[ROCKS], shot[SHOTS];
static struct { short x, y, speed; } star[STARS];
static short bang, lives, waits, with_sound;
static long points;

/* what each of the three pages shows, to take it away again */
static struct { short n, x[THINGS], y[THINGS], h[THINGS], sx[STARS], sy[STARS]; } seen[3];
static BLIT list[2 * THINGS]; static int nlist;             /* what blit_run has to do for this picture */
static short panel;                             /* on so many pages the numbers at the top are still old */

static void make_pictures(void)
{
    int i, y, x, k, c;
    for (i = 0; i < PICTURES; i++)
    {
        for (y = 0; y < 16; y++)
        {
            short *line = &pictures[i][y * 5];
            memset(line, 0, 10);
            for (x = 0; x < 16; x++)
            {
                c = (int)(strchr(letters, drawing[i][y][x]) - letters);
                line[0] |= c ? 0x8000 >> x : 0;
                for (k = 0; k < 4; k++)
                {
                    line[k + 1] |= c >> k & 1 ? 0x8000 >> x : 0;
                }
            }
        }
    }
}

static void sound(const unsigned char *list)
{
    if (with_sound)
    {
        Dosound(list);
    }
}

/* ---- moving: once for each fiftieth of a second ---- */

static void new_rock(THING *r)
{
    r->x = rand() % (304 * 16);
    r->y = -(16 + rand() % 60) * 16;
    r->dx = rand() % 17 - 8;
    r->dy = 12 + rand() % 16 + (points > 4000 ? 20 : (int)points / 200);
    r->picture = rand() & 1 ? ROCK : ROCK2;
    r->on = 1;
}

static int touch(const THING *a, const THING *b, int near)
{
    return abs(a->x - b->x) < near * 16 && abs(a->y - b->y) < near * 16;
}

static void add_points(int n)
{
    points += n;
    panel = 3;
}

static void move(int stick)
{
    int i, k;
    if (bang)                                   /* the ship is gone for a while */
    {
        bang--;
        if (!bang)
        {
            ship.x = 152 * 16;
            ship.y = 176 * 16;
            for (i = 0; i < ROCKS; i++)
            {
                new_rock(&rock[i]);
            }
        }
    }
    else
    {
        ship.x += stick & STICK_RIGHT ? 40 : stick & STICK_LEFT ? -40 : 0;
        ship.y += stick & STICK_DOWN ? 32 : stick & STICK_UP ? -32 : 0;
        ship.x = ship.x < 0 ? 0 : ship.x > 304 * 16 ? 304 * 16 : ship.x;
        ship.y = ship.y < 100 * 16 ? 100 * 16 : ship.y > 184 * 16 ? 184 * 16 : ship.y;
    }
    waits -= waits > 0;
    if (stick & STICK_FIRE && !waits && !bang)
    {
        for (i = 0; i < SHOTS && shot[i].on; i++)
        {
        }
        if (i < SHOTS)
        {
            shot[i].x = ship.x;
            shot[i].y = ship.y - 8 * 16;
            shot[i].on = 1;
            waits = 10;
            sound(shot_sound);
        }
    }
    for (i = 0; i < SHOTS; i++)
    {
        shot[i].y -= 80;
        if (shot[i].y < TOP * 16)
        {
            shot[i].on = 0;
        }
    }
    for (i = 0; i < ROCKS; i++)
    {
        THING *r = &rock[i];
        if (r->on > 1)                          /* it is breaking up */
        {
            r->on--;
            if (r->on == 1)
            {
                new_rock(r);
            }
            continue;
        }
        r->x += r->dx;
        r->y += r->dy;
        if (r->x < 0 || r->x > 304 * 16)
        {
            r->dx = -r->dx;
            r->x += 2 * r->dx;
        }
        if (r->y > HEIGHT * 16)
        {
            new_rock(r);
        }
        for (k = 0; k < SHOTS; k++)
        {
            if (shot[k].on && touch(r, &shot[k], 12))
            {
                shot[k].on = 0;
                r->on = 12;
                add_points(10);
                sound(bang_sound);
            }
        }
        if (!bang && r->on == 1 && touch(r, &ship, 11))
        {
            bang = 75;
            lives--;
            panel = 3;
            sound(bang_sound);
        }
    }
    for (i = 0; i < STARS; i++)
    {
        star[i].y += star[i].speed;
        if (star[i].y >= HEIGHT * 16)
        {
            star[i].y = TOP * 16;
            star[i].x = rand() % WIDTH;
        }
    }
}

/* ---- drawing: once for each picture ---- */

static short *place(short *page, int x, int y)  /* the four words with this dot */
{
    return page + y * 80 + (x >> 4 << 2);
}

static void word(short *page, int x, int y, const char *s, int color)            /* x is a multiple of 8 */
{
    int i, k;
    for (; *s; s++, x += 8)
    {
        const unsigned char *f = font[strchr(font_letters, *s) - font_letters];
        char *to = (char *)place(page, x, y) + (x >> 3 & 1);
        for (i = 0; i < 7; i++, to += 160)
        {
            for (k = 0; k < 4; k++)
            {
                to[2 * k] = color >> k & 1 ? f[i] : 0;
            }
        }
    }
}

static void number(short *page, int x, int y, long n, int digits, int color)
{
    char b[12];
    b[digits] = 0;
    while (digits--)
    {
        b[digits] = '0' + (int)(n % 10);
        n /= 10;
    }
    word(page, x, y, b, color);
}

static void thing(short *page, int p, const THING *t, int picture)
{
    int x = t->x >> 4, y = t->y >> 4, from = 0, lines = 16, n = seen[p].n;
    if (y < TOP)                                /* cut at the top and at the bottom */
    {
        from = TOP - y;
        lines -= from;
        y = TOP;
    }
    if (y + lines > HEIGHT)
    {
        lines = HEIGHT - y;
    }
    if (lines <= 0)
    {
        return;
    }
    nlist = blit_sprite(list, nlist, page, x, y, &pictures[picture][from * 5], 16, lines);
    seen[p].x[n] = x;
    seen[p].y[n] = y;
    seen[p].h[n] = lines;
    seen[p].n++;
}

static void draw(void)
{
    short *page = full_page();
    int p = full_page_number(), i;
    nlist = 0;
    for (i = 0; i < seen[p].n; i++)
    {
        nlist = blit_wipe(list, nlist, page, seen[p].x[i], seen[p].y[i], 16, seen[p].h[i]);
    }
    blit_run(list, nlist);                      /* before the stars: it would wipe new ones, too */
    nlist = 0;
    seen[p].n = 0;
    for (i = 0; i < STARS; i++)                 /* first all old ones away, then the new ones: the slow ones are darker */
    {
        short *w = place(page, seen[p].sx[i], seen[p].sy[i]);
        int keep = ~(0x8000 >> (seen[p].sx[i] & 15));
        w[0] &= keep;
        w[1] &= keep;
    }
    for (i = 0; i < STARS; i++)
    {
        int x = star[i].x, y = star[i].y >> 4;
        short *w = place(page, x, y);
        w[0] |= star[i].speed > 10 ? 0x8000 >> (x & 15) : 0;
        w[1] |= star[i].speed > 10 ? 0 : 0x8000 >> (x & 15);
        seen[p].sx[i] = x;
        seen[p].sy[i] = y;
    }
    for (i = 0; i < ROCKS; i++)
    {
        thing(page, p, &rock[i], rock[i].on > 1 ? BANG : rock[i].picture);
    }
    for (i = 0; i < SHOTS; i++)
    {
        if (shot[i].on)
        {
            thing(page, p, &shot[i], SHOT);
        }
    }
    if (bang > 50)
    {
        thing(page, p, &ship, BANG);
    }
    else if (!bang && lives >= 0)
    {
        thing(page, p, &ship, SHIP);
    }
    blit_run(list, nlist);
    if (panel)
    {
        panel--;
        number(page, 8, 2, points, 6, 11);
        word(page, 240, 2, "SHIPS", 2);
        number(page, 296, 2, lives < 0 ? 0 : lives, 1, 1);
    }
}

/* words over the picture until a key is pressed. 0: end the program */
static int message(const char *s)
{
    int i, x = (WIDTH - 8 * (int)strlen(s)) / 16 * 8;
    for (i = 0; i < 3; i++)                     /* it is one picture that stays, so one page is enough: the one that is shown last */
    {
        draw();
        word(full_page(), x, 96, s, 1);
        full_show();
        if (!full_wait())
        {
            return 0;
        }
    }
    full_forget();
    while (!full_any())
    {
        if (!full_wait())
        {
            return 0;
        }
    }
    for (i = 0; i < 3; i++)                     /* away with the words */
    {
        int y;
        for (y = 96; y < 103; y++)
        {
            memset(full_page() + y * 80, 0, 160);
        }
        draw();
        full_show();
        full_wait();
    }
    full_was_away();
    return 1;
}

long play(int sound_wanted)
{
    int i, steps, stick;
    if (!full_open(FULL_LOW))
    {
        return -1;
    }
    make_pictures();
    full_colours(palette);
    with_sound = sound_wanted;
    memset(seen, 0, sizeof seen);
    memset(shot, 0, sizeof shot);
    points = 0;
    lives = 3;
    bang = waits = 0;
    panel = 3;
    ship.x = 152 * 16;
    ship.y = 176 * 16;
    for (i = 0; i < ROCKS; i++)
    {
        new_rock(&rock[i]);
        rock[i].y -= i * 40 * 16;
    }
    for (i = 0; i < STARS; i++)
    {
        star[i].x = rand() % WIDTH;
        star[i].y = (TOP + rand() % (HEIGHT - TOP)) * 16;
        star[i].speed = 4 + rand() % 14;
    }
    full_name = "Meteors";
    while ((steps = full_wait()) != 0 && !full_hit(KEY_UNDO))
    {
        if (full_was_away() || full_hit(KEY_P))
        {
            if (!message("PAUSE"))
            {
                break;
            }
            continue;
        }
        stick = full_stick();
        while (steps--)
        {
            move(stick);
        }
        draw();
        full_show();
        if (lives <= 0 && bang == 1)
        {
            message("GAME OVER");
            break;
        }
    }
    if (with_sound)
    {
        Dosound(bang_sound + sizeof bang_sound - 6);            /* silence */
    }
    full_close();
    return points;
}
