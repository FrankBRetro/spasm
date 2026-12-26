/* a program as it was written for gcc, gemlib and MiNTLib: nothing here knows of SpIDE */
#include <gem.h>
#include <gemx.h>
#include <osbind.h>
#include <mint/cookie.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <dirent.h>

static short h, win, work_out[57];
char told[200];

static int older(const char *name)
{
    struct stat st;
    return stat(name, &st) == 0 && S_ISREG(st.st_mode) ? (int)st.st_size : -1;
}

void old_draw(void)
{
    GRECT r;
    short p[8], ext[8], a, b, c, d;
    wind_get_grect(win, WF_WORKXYWH, &r);
    p[0] = r.g_x; p[1] = r.g_y; p[2] = r.g_x + r.g_w - 1; p[3] = r.g_y + r.g_h - 1;
    vs_clip(h, 1, p);
    vsf_color(h, G_WHITE); vsf_interior(h, FIS_SOLID);
    vr_recfl(h, p);
    vsf_color(h, G_RED);
    p[0] += 10; p[1] += 10; p[2] = p[0] + 40; p[3] = p[1] + 20;
    v_bar(h, p);
    v_circle(h, r.g_x + 90, r.g_y + 20, 10);
    vst_height(h, 13, &a, &b, &c, &d);
    vst_alignment(h, 0, 5, &a, &b);
    v_gtext(h, r.g_x + 10, r.g_y + 40, "Old windows live on");
    vqt_extent(h, "1234", ext);
    vs_clip(h, 0, p);
    sprintf(told + strlen(told), "extent %d;", ext[2]);
}

int old_main(void)
{
    static OBJECT box[1] = { { -1, -1, -1, G_BOX, OF_LASTOB, 0, { 0x11100L }, 0, 0, 5, 5 } };
    short in[11] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2 }, sizes[] = { 3, 4, 5 };
    char word[20];
    int n, k = 0;
    long mint;
    DIR *dir;
    struct dirent *e;
    time_t t = 1000000000L;
    h = graf_handle(&in[0], &in[1], &in[2], &in[3]);
    in[0] = 1;
    v_opnvwk(in, &h, work_out);
    if (form_alert(1, "[2][Shall the old|window open?][Yes|No]") != 1) return 0;
    win = wind_create(NAME | MOVER, 0, 0, 640, 400);
    wind_set_str(win, WF_NAME, "Old");
    wind_open(win, 300, 200, 220, 100);
    old_draw();
    n = sscanf("size 12x34 blue", "size %hdx%hd %s", &in[1], &in[2], word);
    if ((dir = opendir(".")) != NULL) { while ((e = readdir(dir)) != NULL) k += !strcmp(e->d_name, "FILE.TXT"); closedir(dir); }
    sprintf(told + strlen(told), "%d %d %d %s;%d;%d;%d;", n, in[1], in[2], word, older("FILE.TXT"), k, (int)(sizeof(sizes) / sizeof sizes[0]));
    sprintf(told + strlen(told), "%d;%lx;", localtime(&t)->tm_year, box[0].ob_spec.index);
    sprintf(told + strlen(told), "%s", Getcookie(C_MiNT, &mint) == C_FOUND ? "MiNT" : "TOS");
    return 1;
}

void old_end(void)
{
    wind_close(win); wind_delete(win); v_clsvwk(h);
}
