/* Response: how long a program keeps the user waiting. It notes when a key's byte comes from the keyboard (in the interrupt), when the event is here, and when the
 * answer is on the screen, while other programs are busy in several ways. The same program runs under MultiTOS, SpriNT and SpriNTtoMac.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see ../../LICENSE) */
#include <gem.h>
#include <mintbind.h>
#include <osbind.h>
#include <sprthrd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tos.h>

enum { NOTHING, BUSY, BUSY2, EVENTS, KERNEL, ALL, SLICES, THREAD, LOADS };
enum { KEYS = 60, SKIP = 3, GAP = 2700, HELLO = 0x7a00, PING, UNTOPPED = 30, TERM = 50 };    /* GAP: 70 ms without a byte, then it is a key that goes down */
static const char *const load_name[LOADS] = { "Nothing else", "1 busy program", "2 busy programs", "AES messages, redraws", "Files, pipes, programs", "All of these at once",
    "Own work, in slices", "Own work, in a thread" };

extern long keys_old, keys_ring[64];
extern volatile short keys_in;
extern long keys_irq(void), now(void);

static char me[] = "C:\\RESPONSE.PRG";
static int id, vdi, win, cw, ch, load, count, lines, all;
static short keys_out;
static long last_byte, sum;
static long come[KEYS], done[KEYS];
static char typed[61], text[8][72];
static int result[LOADS][6];                    /* median, 95 %, worst of both, in 10 microseconds */
static volatile long end, counted;
static GRECT inner;

/* ---- what the others do ---- */

static long compute(void *p)
{
    long i;
    while (!end)
    {
        for (i = 0; i < 2000; i++)
        {
            sum = sum * 5 + i;
        }
        counted++;
    }
    return 0;
}

static void files(void)
{
    static char dta[44], b[4096];
    static short end[2];
    long i, h;
    char *p;
    Fsetdta(dta);
    while (Fsfirst("C:\\RESPONSE.OFF", 0) != 0)         /* it ends by itself, not in the middle of something */
    {
        for (i = Fsfirst("C:\\*.*", 0x17); i == 0; i = Fsnext())
        {
        }
        h = Fcreate("C:\\RESPONSE.TMP", 0);
        for (i = 0; i < 8 && h > 0; i++)
        {
            Fwrite((int)h, sizeof b, b);
        }
        Fclose((int)h);
        h = Fopen("C:\\RESPONSE.TMP", 0);
        while (h > 0 && Fread((int)h, sizeof b, b) > 0)
        {
        }
        Fclose((int)h);
        if (Fpipe(end) == 0)
        {
            for (i = 0; i < 20; i++)
            {
                Fwrite(end[1], 512, b);
                Fread(end[0], 512, b);
            }
            Fclose(end[0]);
            Fclose(end[1]);
        }
        for (i = 0; i < 20; i++)
        {
            p = Malloc(1024 + i * 512);
            Mfree(p);
        }
        Pexec(0, me, "\010-nothing", NULL);
    }
}

static void events(int to)
{
    short msg[8], x;
    GRECT r = { 60, 60, 240, 80 };
    int n = 0, sent = 0, asked = 0;
    long next = 0, t;
    for (;;)
    {
        if (!sent)                              /* never a second one: a full queue would stop everything */
        {
            memset(msg, 0, sizeof msg);
            msg[0] = PING;
            appl_write(id, 16, msg);
            sent = 1;
        }
        evnt_multi(MU_MESAG, 0, 0, 0, 0, NULL, 0, NULL, msg, 0, &x, &x, &x, &x, &x, &x);
        if (msg[0] == TERM)
        {
            break;
        }
        asked = msg[0] == HELLO ? 0 : asked;    /* its answer: before that nothing more. MultiTOS 1.08 does not survive a queue that overflows */
        if (msg[0] != PING)
        {
            continue;
        }
        sent = 0;
        t = Supexec(now);
        if (!asked && t - next > 0)                       /* ten times a second one for the program that is watched, twice a second it and the desktop have to draw again, as after a dialog */
        {
            next = t + 3840;
            msg[0] = HELLO;
            msg[1] = (short)id;
            appl_write(to, 16, msg);
            asked = 1;
            if (++n % 5 == 0)
            {
                form_dial(FMD_FINISH, &r);
            }
        }
    }
}

/* ---- the window ---- */

static void draw(const GRECT *some, int only)   /* only: that line, -1: all */
{
    GRECT r;
    int i;
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    for (wind_rect(win, WF_FIRSTXYWH, &r); r.w && r.h; wind_rect(win, WF_NEXTXYWH, &r))
    {
        int x2 = r.x + r.w, y2 = r.y + r.h;
        r.x = r.x > some->x ? r.x : some->x;
        r.y = r.y > some->y ? r.y : some->y;
        x2 = x2 < some->x + some->w ? x2 : some->x + some->w;
        y2 = y2 < some->y + some->h ? y2 : some->y + some->h;
        r.w = x2 - r.x;
        r.h = y2 - r.y;
        if (r.w <= 0 || r.h <= 0)
        {
            continue;
        }
        vs_clip(vdi, 1, &r);
        if (only < 0)
        {
            vr_recfl(vdi, &r);
        }
        for (i = only < 0 ? 0 : only; i < (only < 0 ? lines : only + 1); i++)
        {
            v_gtext(vdi, inner.x + cw, inner.y + (i + 2) * ch, text[i]);
        }
    }
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
}

static void answer(int key)                     /* what an editor does: the letter goes into its line */
{
    int n = (int)strlen(typed);
    if (n >= 60)
    {
        n = 0;
        memset(text[2], ' ', 60);
    }
    typed[n] = (char)(key & 255) < ' ' ? '.' : (char)key;
    typed[n + 1] = 0;
    memcpy(text[2], typed, n + 1);
    text[2][60] = 0;
    draw(&inner, 2);
}

/* the byte that this key began with: the first one after a pause. The rest are for keys that go up */
static long pressed(void)
{
    while (keys_out != keys_in)
    {
        long t = keys_ring[keys_out++ & 63], gap = t - last_byte;
        last_byte = t;
        if (gap > GAP)
        {
            return t;
        }
    }
    return 0;
}

static int up(const void *a, const void *b)
{
    long d = *(const long *)a - *(const long *)b;
    return d < 0 ? -1 : d > 0;
}

static void sorted(long *t, int *to)
{
    qsort(t, KEYS, sizeof *t, up);
    to[0] = (int)(t[KEYS / 2] * 125 / 48);      /* 38400 in a second */
    to[1] = (int)(t[KEYS * 95 / 100] * 125 / 48);
    to[2] = (int)(t[KEYS - 1] * 125 / 48);
}

static int look(int wait)                       /* one event. 0: the user has closed the window */
{
    short msg[8], x, key;
    GRECT r;
    int got = evnt_multi(MU_KEYBD | MU_MESAG | (wait ? 0 : MU_TIMER), 0, 0, 0, 0, NULL, 0, NULL, msg, 0, &x, &x, &x, &x, &key, &x);
    if (got & MU_KEYBD)
    {
        long at = Supexec(now), from = pressed(), ready;
        answer(key);
        ready = Supexec(now);
        if (from && ++count > 0 && count <= KEYS)
        {
            come[count - 1] = at - from;
            done[count - 1] = ready - from;
        }
    }
    if (got & MU_MESAG)
    {
        if (msg[0] == WM_REDRAW)
        {
            r.x = msg[4]; r.y = msg[5]; r.w = msg[6]; r.h = msg[7];
            draw(&r, -1);
        }
        else if (msg[0] == HELLO)
        {
            x = msg[1];
            msg[1] = (short)id;
            appl_write(x, 16, msg);
        }
        else if (msg[0] == WM_CLOSED || msg[0] == TERM)
        {
            return 0;
        }
        else if (msg[0] == WM_TOPPED || msg[0] == UNTOPPED)     /* the keys belong to the window in front */
        {
            wind_set(win, WF_TOP, win, 0, 0, 0);
        }
        else if (msg[0] == WM_MOVED)
        {
            wind_set(win, WF_CURRXYWH, msg[4], msg[5], msg[6], msg[7]);
            wind_rect(win, WF_WORKXYWH, &inner);
        }
    }
    return 1;
}

static int child(const char *tail)
{
    char s[40];
    *s = (char)strlen(tail);
    strcpy(s + 1, tail);
    return (int)Pexec(100, me, s, NULL);
}

static int measure(void)                        /* with this load. 0: the end */
{
    int pid[3] = { 0, 0, 0 }, app = 0, thread = 0, go = 1;
    long t;
    char s[40];
    short msg[8], x;
    Fdelete("C:\\RESPONSE.OFF");
    end = counted = 0;
    if (load == BUSY || load == BUSY2 || load == ALL)
    {
        pid[0] = child("-busy");
    }
    if (load == BUSY2)
    {
        pid[1] = child("-busy");
    }
    if (load == KERNEL || load == ALL)
    {
        pid[2] = child("-files");
    }
    if (load == EVENTS || load == ALL)
    {
        sprintf(s + 1, "-events%d", id);
        *s = (char)strlen(s + 1);
        app = shel_write(1, 1, 1, me, s);
        evnt_timer(1500);
    }
    if (load == THREAD)
    {
        thread = (int)spr_thread(compute, NULL, NULL, 8192L, 0);
    }
    if (load)
    {
        evnt_timer(1000);
    }
    wind_set(win, WF_TOP, win, 0, 0, 0);
    sprintf(text[0], "%d of %d: %-40s", load + 1, all, load_name[load]);
    strcpy(text[1], "Press a key, again and again, not too fast. Leave the mouse.");
    draw(&inner, -1);
    do                                          /* keys from before: they have to go, or each would get the time of the one before it */
    {
        keys_out = keys_in;
        last_byte = Supexec(now);
        evnt_timer(20);
        while (evnt_multi(MU_KEYBD | MU_TIMER, 0, 0, 0, 0, NULL, 0, NULL, msg, 0, &x, &x, &x, &x, &x, &x) & MU_KEYBD)
        {
        }
    }
    while (keys_out != keys_in);
    for (count = -SKIP; go && count < KEYS; )
    {
        if (load == SLICES)                     /* as work_report() does it without threads */
        {
            t = Supexec(now) + 3840;
            do
            {
                int i;
                for (i = 0; i < 2000; i++)
                {
                    sum = sum * 5 + i;
                }
            }
            while (Supexec(now) - t < 0);
        }
        go = look(load != SLICES);
    }
    end = 1;
    if (thread > 0)
    {
        spr_thread_join(thread, NULL, THR_FOREVER);
    }
    if (pid[2] > 0)
    {
        Fclose((int)Fcreate("C:\\RESPONSE.OFF", 0));
        evnt_timer(5000);
    }
    for (t = 0; t < 2; t++)
    {
        if (pid[t] > 0)
        {
            Pkill(pid[t], 9);
        }
    }
    if (app > 0)
    {
        memset(msg, 0, sizeof msg);
        msg[0] = TERM;
        appl_write(app, 16, msg);
    }
    evnt_timer(1000);
    while (Pwaitpid(-1, 1, NULL) > 0)
    {
    }
    if (go)
    {
        FILE *f = fopen("C:\\RESPONSE.CSV", load ? "a" : "w");
        int i;
        for (i = 0; f && i < KEYS; i++)
        {
            fprintf(f, "%s;%ld;%ld\r\n", load_name[load], come[i] * 625 / 24, done[i] * 625 / 24);      /* microseconds */
        }
        if (f)
        {
            fclose(f);
        }
        sorted(come, result[load]);
        sorted(done, result[load] + 3);
    }
    return go;
}

static void put(FILE *f, int all)
{
    int i, k;
    fprintf(f, "Milliseconds after the key     until the event is there    until the answer is drawn\r\n");
    fprintf(f, "%d keys for each line           median     95%%   worst      median     95%%   worst\r\n", KEYS);
    for (i = 0; i < all; i++)
    {
        fprintf(f, "%-26s", load_name[i]);
        for (k = 0; k < 6; k++)
        {
            fprintf(f, "%s%5d.%d", k == 3 ? "    " : " ", result[i][k] / 100, result[i][k] / 10 % 10);
        }
        fprintf(f, "\r\n");
    }
}

int main(int argc, char **argv)
{
    GRECT r;
    short x, y;
    FILE *f;
    if (argc > 1 && !strcmp(argv[1], "-nothing"))
    {
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "-busy"))
    {
        compute(NULL);
    }
    if (argc > 1 && !strcmp(argv[1], "-files"))
    {
        files();
        return 0;
    }
    id = appl_init();
    if (argc > 1 && !strncmp(argv[1], "-events", 7))
    {
        events(atoi(argv[1] + 7));
        appl_exit();
        return 0;
    }
    all = thr_there() ? LOADS : THREAD;
    if (aes_count == 1)
    {
        form_alert(1, "[1][This needs MultiTOS|or SpriNT.][Oh]");
        appl_exit();
        return 1;
    }
    {
        short in[11] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 2 }, out[57];
        in[0] = 1;
        vdi = v_opnvwk(in, out);
    }
    vsf_color(vdi, 0);
    vqt_cell(vdi, &x, &y);
    cw = x;
    ch = y;
    lines = 3;
    memset(text[2], ' ', 60);
    wind_rect(0, WF_WORKXYWH, &r);
    r.x += 8;
    r.y += 8;
    r.w = 64 * cw;
    r.h = 7 * ch;
    win = wind_create(NAME | CLOSER | MOVER, &r);
    wind_str(win, WF_NAME, "Response");
    wind_open(win, &r);
    wind_rect(win, WF_WORKXYWH, &inner);
    graf_mouse(ARROW, NULL);
    keys_old = Setexc(0x118 / 4, keys_irq);
    evnt_timer(3000);                           /* the desktop is still busy */
    for (load = 0; load < all && measure(); load++)
    {
        f = fopen("C:\\RESPONSE.TXT", "w");
        if (f)
        {
            put(f, load + 1);
            fclose(f);
        }
    }
    Setexc(0x118 / 4, (void *)keys_old);
    Fdelete("C:\\RESPONSE.OFF");
    Fdelete("C:\\RESPONSE.TMP");
    f = fopen("C:\\RESPONSE.END", "w");
    if (f)
    {
        fclose(f);
    }
    wind_close(win);
    wind_delete(win);
    v_clsvwk(vdi);
    if (load == all)
    {
        form_alert(1, "[1][The times are in|C:\\RESPONSE.TXT.][OK]");
    }
    appl_exit();
    return 0;
}
