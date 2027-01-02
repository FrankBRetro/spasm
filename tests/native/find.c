/* find.c - objc_find for mock.c, with our OBJECT. Copyright (c) 2027 Francis C Bullen. MIT licence. */
#include <gem.h>
static int found(OBJECT *t, int o, int x, int y)
{
    int k, hit = -1;
    x -= t[o].ob_x;
    y -= t[o].ob_y;
    if (x < 0 || y < 0 || x >= t[o].ob_width || y >= t[o].ob_height || t[o].ob_flags & OF_HIDETREE)
    {
        return -1;
    }
    for (k = t[o].ob_head; k >= 0 && k != o; k = t[k].ob_next)
    {
        int r = found(t, k, x, y);
        hit = r >= 0 ? r : hit;
    }
    return hit >= 0 ? hit : o;
}
int mock_find(void *t, int x, int y)
{
    return found(t, 0, x, y);
}
