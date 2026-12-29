/* the same list with the blitter and with the processor: every shift, both widths, cut sprites, wiping, background, rectangles. The answer goes into R.TXT */
#include <gem.h>
#include <full.h>
#include <blit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static short pic[2][32 * 10], a[16000], b[16000], ground[16000];
static int k_x;
static BLIT list[80], bars[70];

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

/* rectangles, against one made dot by dot */
static int rectangles(short *page, int how)
{
    int i, n = 0, x, y, p, w;
    blit_use(how);
    for (i = 0; i < 16000; i++)
    {
        page[i] = a[i] = i * 7919;
    }
    for (i = 0; i < 64; i++)
    {
        x = i < 40 ? i * 7 % 47 : i * 3;
        w = i < 40 ? i + 1 : (i - 39) * (i - 39) / 5 + 1;
        w = i == 63 ? 320 - x : w;
        n = blit_fill(bars, n, page, x, i * 3, w, 1 + i % 5, i & 15);
        for (y = i * 3; y < i * 3 + 1 + i % 5; y++)
        {
            for (k_x = x; k_x < x + w; k_x++)
            {
                for (p = 0; p < 4; p++)
                {
                    unsigned short *to = (unsigned short *)&a[y * 80 + (k_x >> 4 << 2) + p], bit = 0x8000u >> (k_x & 15);
                    *to = i >> p & 1 ? *to | bit : *to & ~bit;
                }
            }
        }
    }
    n = blit_fill(bars, n, page, 100, 100, 0, 9, 15);
    blit_run(bars, n);
    return memcmp(page, a, 32000) != 0;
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
    wrong |= memcmp(a, b, 32000) != 0;
    wrong |= rectangles(full_page(), 0) << 1;
    wrong |= rectangles(full_page(), 1) << 2;
    full_close();
    f = fopen("R.TXT", "w");
    fprintf(f, "%d %d", i, wrong);
    fclose(f);
    return 0;
}
