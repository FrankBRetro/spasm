/* four works at once that use malloc, files and sprintf, while the first thread uses them, too */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <form.h>
#include <work.h>
#include <sprthrd.h>
#include "FORMS.H"
enum { WORKS = 4, TIMES = 300 };
static WORK w[WORKS], endless;
static int left, wrong, shown;
static thr_sem sem;

static int once(int who, int i, char **keep)
{
    char s[80], t[80];
    char *p;
    int n = 20 + (who * 37 + i * 91) % 700, k, bad = 0;
    if (keep[i & 7])
    {
        for (k = 0; k < 20; k++)
        {
            bad += keep[i & 7][k] != (char)(who + 1);
        }
        free(keep[i & 7]);
    }
    p = malloc(n);
    memset(p, who + 1, n);
    keep[i & 7] = p;
    sprintf(s, "%d %.3f %d", who, i + who / 8.0, i);
    sprintf(t, "%d %d.%03d %d", who, i, who * 125, i);
    bad += strcmp(s, t) != 0;
    bad += strtod(s + 2, NULL) != i + who / 8.0;
    if (i % 50 == 0)
    {
        FILE *f;
        sprintf(s, "W%d.TMP", who);
        f = fopen(s, "w");
        if (!f)
        {
            return bad + 1;
        }
        fputs(t, f);
        fclose(f);
        f = fopen(s, "r");
        bad += !f || !fgets(s, sizeof s, f) || strcmp(s, t);
        if (f)
        {
            fclose(f);
        }
    }
    return bad;
}

static long asked(void *p)
{
    ctl_set_text(&main_said, "asked");
    return *(int *)p + 5;
}

static long job(WORK *q)
{
    char *keep[8];
    int i, bad = 0, who = (int)(long)q->data;
    memset(keep, 0, sizeof keep);
    for (i = 0; i < TIMES; i++)
    {
        bad += once(who, i, keep);
        if (!work_report(q, i * 100 / TIMES))
        {
            break;
        }
    }
    bad += work_call(q, asked, &who) != who + 5;
    thr_post(&sem);
    return bad * 1000L + i;
}

static void show(WORK *q)
{
    shown++;
}

static void ready(WORK *q)
{
    char s[80];
    wrong += q->value != TIMES;
    if (--left == 0)
    {
        sprintf(s, "All are ready, %d wrong", wrong);
        ctl_set_text(&main_said, s);
        sprintf(s, "%s, %s", shown > 8 ? "shown often" : "hardly shown", thr_take(&sem, 0) == 0 ? "counted" : "not counted");
        ctl_set_text(&main_more, s);
    }
}

static long forever(WORK *q)
{
    FILE *f;
    while (work_report(q, 1))
    {
        ;
    }
    f = fopen("STOPPED.TMP", "w");
    fputs("stopped", f);
    fclose(f);
    return 0;
}

void begin(FORM *f, CONTROL *c)
{
    char *keep[8];
    int i;
    memset(keep, 0, sizeof keep);
    left = WORKS;
    for (i = 0; i < WORKS; i++)
    {
        wrong += !work_start(&w[i], job, show, ready, (void *)(long)i);
    }
    for (i = 0; i < TIMES; i++)
    {
        wrong += once(7, i, keep);
    }
    if (thr_there())
    {
        wrong += !work_start(&endless, forever, NULL, NULL, NULL) || work_start(&endless, forever, NULL, NULL, NULL);
    }
}
