/* Pictures of buttons and icons from SVG, on SpriNTtoMac: only in programs whose project has the option "svg". Copyright (c) 2026 Francis C
 * Bullen. MIT licence. */
#include <formlow.h>
#include <shapes.h>

/* svg: its length, then the text. how: 1 pressed, with a shade over it; 2 greyed. 0: not on this screen, the .IMG does it */
int _svg_put(const int32_t *svg, int x, int y, int w, int h, int how)
{
    static SHAPES s;
    shp_begin(&s, x, y);
    shp_pen(&s, app_ink);                       /* currentColor */
    shp_alpha(&s, how == 2 ? 100 : how ? 170 : 256);
    shp_svg(&s, 0, 0, SHP(w), SHP(h), (const char *)(svg + 1), *svg);
    return shp_draw(app_vdi, &s);
}
