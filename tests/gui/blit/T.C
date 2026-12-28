/* the same list with the blitter and with the processor: every shift, both widths, cut sprites, wiping, background. The answer goes into R.TXT */
#include <gem.h>
#include <full.h>
#include <blit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static short pic[2][32 * 10], a[16000], b[16000], ground[16000];
static BLIT list[80];

static void paint(short *page, int how)
{
    int i, n = 0;
    blit_use(how);
    for (i = 0; i < 16000; i++)
    {
        page[i] = i * 7919;
    }
    for (i = 0; i < 17; i++)
    {
        n = blit_sprite(list, n, page, i * 17, i * 5, pic[0], 16, 16);
        n = blit_sprite(list, n, page, i * 17, 100 + i * 2, pic[1], 32, 32 - i);
    }
    for (i = 0; i < 16; i++)
    {
        n = blit_wipe(list, n, page, i * 18, 60 + i, 16, 5);
        n = blit_wipe(list, n, page, i * 17, 170, 32, 9);
    }
    for (i = 0; i < 4; i++)                     /* and out of another page */
    {
        n = blit_back(list, n, page, ground, 3 + i * 50, 140 + i, 16, 16);
        n = blit_back(list, n, page, ground, 20 + i * 61, 30 + i * 9, 32, 32);
    }
    n = blit_sprite(list, n, page, 304, 184, pic[0], 16, 16);
    n = blit_sprite(list, n, page, 0, 0, pic[0], 16, 0);
    blit_run(list, n);
}

int main(void)
{
    int i, k, wrong = 0;
    FILE *f;
    appl_init();
    for (i = 0; i < 640; i++)
    {
        pic[0][i] = rand() * 3;
    }
    for (i = 0; i < 16000; i++)
    {
        ground[i] = i * 31 + 5;
    }
    if (!full_open(FULL_LOW))
    {
        return 1;
    }
    paint(full_page(), 0);
    memcpy(a, full_page(), 32000);
    full_show();
    paint(full_page(), 1);
    memcpy(b, full_page(), 32000);
    i = blit_can();
    for (k = 0; k < 32; k++)                    /* it is really the other page: x 20 begins in the second 16 dots */
    {
        wrong |= memcmp(&b[(30 + k) * 80 + 4], &ground[(30 + k) * 80 + 4], 24) != 0;
    }
    full_close();
    f = fopen("R.TXT", "w");
    fprintf(f, "%d %d", i, wrong || memcmp(a, b, 32000) != 0);
    fclose(f);
    return 0;
}
