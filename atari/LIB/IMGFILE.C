/* Pictures as dots, for programs that change them. See image.h. Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include <formlow.h>
#include <image.h>
#include <tos.h>
#include <stdlib.h>
#include <string.h>

extern char _image_fixed;               /* image.c: take the usual colours, not those of this screen */

/* white, black, red... in the VDI's order; and the value that each has in a file with 4 planes */
static const short usual[16][3] =
{
    { 1000, 1000, 1000 }, { 0, 0, 0 }, { 1000, 0, 0 }, { 0, 1000, 0 }, { 0, 0, 1000 }, { 0, 1000, 1000 }, { 1000, 1000, 0 }, { 1000, 0, 1000 },
    { 800, 800, 800 }, { 533, 533, 533 }, { 600, 0, 0 }, { 0, 600, 0 }, { 0, 0, 600 }, { 0, 600, 600 }, { 600, 600, 0 }, { 600, 0, 600 }
};
static const char value_of[16] = { 0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13 };

char *image_read(const char *path, int *w, int *h)
{
    IMAGE *im;
    char *dots;
    long x, y;
    int k;
    _image_fixed = 1;
    im = image_load(path);
    _image_fixed = 0;
    if (!im)
    {
        return NULL;
    }
    dots = calloc(im->h, im->w);
    if (dots)
    {
        *w = im->w;
        *h = im->h;
        for (k = 0; k < im->n; k++)
        {
            for (y = 0; y < im->h; y++)
            {
                const unsigned char *s = (const unsigned char *)im->bits[k] + y * im->words * 2;
                char *d = dots + y * im->w;
                for (x = 0; x < im->w; x++)
                {
                    if (s[x >> 3] & 128 >> (x & 7))
                    {
                        d[x] = im->pen[k];
                    }
                }
            }
        }
    }
    image_free(im);
    return dots;
}

static void put(unsigned char **p, int n)
{
    *(*p)++ = n >> 8;
    *(*p)++ = n;
}

/* bytes as they are, or how often 0 or 255 comes */
static void pack(unsigned char **to, const unsigned char *s, int n)
{
    unsigned char *p = *to;
    int i = 0, k;
    while (i < n)
    {
        if (!s[i] || s[i] == 255)
        {
            for (k = i; k < n && s[k] == s[i] && k - i < 127; k++)
            {
            }
            *p++ = (s[i] & 128) | (k - i);
        }
        else
        {
            for (k = i; k < n && s[k] && s[k] != 255 && k - i < 255; k++)
            {
            }
            *p++ = 128;
            *p++ = k - i;
            memcpy(p, s + i, k - i);
            p += k - i;
        }
        i = k;
    }
    *to = p;
}

int image_write(const char *path, const char *dots, int w, int h)
{
    int planes = 1, bytes = (w + 7) / 8, i, k, x, y;
    long n = (long)w * h, f, size;
    unsigned char *file, *p, *line;
    for (size = 0; size < n; size++)
    {
        if (dots[size] > 1)
        {
            planes = 4;
        }
    }
    file = malloc(120 + (long)h * planes * (bytes * 2 + 2) + bytes);
    if (!file)
    {
        return 0;
    }
    p = file;
    put(&p, 1);
    put(&p, planes == 4 ? 59 : 8);              /* words before the picture */
    put(&p, planes);
    put(&p, 1);
    put(&p, 372);                               /* a dot, in 1/1000 mm */
    put(&p, 372);
    put(&p, w);
    put(&p, h);
    if (planes == 4)
    {
        memcpy(p, "XIMG", 4);
        p += 4;
        put(&p, 0);
        for (i = 0; i < 16; i++)
        {
            for (k = 0; k < 3; k++)
            {
                put(&p, usual[i][k]);
            }
        }
    }
    line = file + 120 + (long)h * planes * (bytes * 2 + 2);
    for (y = 0; y < h; y++, dots += w)
    {
        for (k = 0; k < planes; k++)
        {
            memset(line, 0, bytes);
            for (x = 0; x < w; x++)
            {
                if ((planes == 1 ? dots[x] : value_of[dots[x] & 15]) >> k & 1)
                {
                    line[x >> 3] |= 128 >> (x & 7);
                }
            }
            pack(&p, line, bytes);
        }
    }
    size = p - file;
    f = Fcreate(path, 0);
    n = f < 0 ? f : Fwrite(f, size, file);
    if (f >= 0)
    {
        Fclose(f);
    }
    free(file);
    return n == size;
}

/* the nearest dot for each */
IMAGE *image_scaled(const char *path, int w, int h)
{
    IMAGE *s = image_load(path), *d;
    int k, x, y;
    if (!s || w < 1 || h < 1 || (s->w == w && s->h == h))
    {
        return s;
    }
    d = calloc(1, sizeof *d);
    if (!d)
    {
        return s;
    }
    d->w = w;
    d->h = h;
    d->words = (w + 15) / 16;
    for (k = 0; k < s->n; k++)
    {
        d->bits[k] = calloc(h, d->words * 2L);
        if (!d->bits[k])
        {
            break;
        }
        d->pen[k] = s->pen[k];
        d->n++;
        for (y = 0; y < h; y++)
        {
            const unsigned char *from = (const unsigned char *)s->bits[k] + (long)y * s->h / h * s->words * 2;
            unsigned char *to = (unsigned char *)d->bits[k] + (long)y * d->words * 2;
            long at = 0, step = ((long)s->w << 16) / w;
            for (x = 0; x < w; x++, at += step)
            {
                int sx = at >> 16;
                if (from[sx >> 3] & 128 >> (sx & 7))
                {
                    to[x >> 3] |= 128 >> (x & 7);
                }
            }
        }
    }
    image_free(s);
    return d;
}
