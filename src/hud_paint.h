/* hud_paint.h (3.8.0, from 2.9.0's ship_icons.h): painting one of the game's HUD pictures with an icon of the mod's.
 *
 * The game draws an icon from its HUD pictures (GetIconFrame, GetHudIconTex0: the element table's row for the icon's key
 * gives its frame's pair of a palette and an 8-bit picture, each an 8-byte record: data (top bit: not linked), VRAM
 * address, log2 width, log2 height; a picture of bank 1, in memory from the level's load, is sent to video memory each
 * frame it is drawn from that data: gfx_draw_screen_tint_step forgets its place there each frame). No picture can be added there, so a
 * menu borrows the picture of something it never shows and paints its own icon over it (4-bit opacities, two texels a
 * byte, the left one high, rows top first): each texel the palette's nearest to the colour most of the picture's solid
 * texels have at that opacity. The menu puts the picture back when it closes. */

#define ICON_GAME_MAX 128 /* the largest side of a game picture painted over */

/* Per disc: the HUD tables' pointers (the element table, the pairs, the pictures, the palettes; rac2-decomp
 * GetHudIconTex0 0x28E640 / 0x28EEA8 / 0x28EEC0 reads the last three, GetIconFrame the first). */
typedef struct { uint32_t element, pairs, images, palettes, header; } hud_addrs;
static const hud_addrs HUD[3] = {
    {0x1B188Cu, 0x1B1890u, 0x1B1894u, 0x1B1898u, 0x1B1888u},
    {0x1B180Cu, 0x1B1810u, 0x1B1814u, 0x1B1818u, 0x1B1808u},
    {0x1B188Cu, 0x1B1890u, 0x1B1894u, 0x1B1898u, 0x1B1888u},
};

/* The first picture of the icon with key `key`: its texels' address, its size, its palette. Returns its frame count (0
 * when it isn't there, isn't bank 1's, its bank isn't loaded or its size is out of range). 3.9.1: bank 1's alone (the
 * header's image_ends: from ends[0] to ends[1]), kept in memory from the level's load: bank 0's is sent to video memory
 * once, from memory the game draws into afterwards (hud_load_banks: the draw lists'), and banks 2 to 4 are the pause
 * menu's. */
static int icon_picture(uint32_t key, uint32_t* texels, uint32_t* palette, int* w, int* h) {
    const hud_addrs* t = &HUD[D - DISCS];
    /* 3.9.1: the level's own copy of the four (a level's program keeps the executable's globals elsewhere: read at the
     * executable's addresses, they are not the level's HUD, so no picture was ever found to paint) */
    uint32_t el = rd32(g_api->relocate_data(t->element)), pairs = rd32(g_api->relocate_data(t->pairs));
    uint32_t images = rd32(g_api->relocate_data(t->images)), pals = rd32(g_api->relocate_data(t->palettes));
    uint32_t head = rd32(g_api->relocate_data(t->header)), row, pair, ie, pe;
    int i, im;
    if (!in_ram(el) || !in_ram(pairs) || !in_ram(images) || !in_ram(pals) || !in_ram(head)) return 0;
    for (i = 0; i < 4096 && rd16(el + 8u * (uint32_t)i) != 0xFFFFu && rd16(el + 8u * (uint32_t)i) != (key & 0xFFFFu); i++) {}
    row = el + 8u * (uint32_t)i;
    if (i == 4096 || rd16(row) == 0xFFFFu || rd16(row + 2) == 0) return 0;
    pair = pairs + 4u * rd16(row + 4);
    im = (int16_t)rd16(pair + 2);
    if (im < (int32_t)rd32(head + 0x34) || im >= (int32_t)rd32(head + 0x38)) return 0; /* not bank 1's */
    pe = pals + 8u * (uint32_t)(int16_t)rd16(pair), ie = images + 8u * (uint32_t)im;
    if (!in_ram(pe) || !in_ram(ie) || (rd32(pe) & 0x80000000u) || (rd32(ie) & 0x80000000u)) return 0;
    *texels = rd32(ie), *palette = rd32(pe), *w = 1 << rd8(ie + 6), *h = 1 << rd8(ie + 7);
    return in_ram(*texels) && in_ram(*palette) && *w >= 8 && *h >= 8 && *w <= ICON_GAME_MAX && *h <= ICON_GAME_MAX ?
           (int)rd16(row + 2) : 0;
}

/* An 8-bit texel's colour: the palette entry stored at its value with bits 3 and 4 swapped (CSM1); RGBA, A 0-0x80. */
static uint32_t icon_colour(uint32_t palette, int v) {
    return rd32(palette + 4u * (uint32_t)((v & ~0x18) | ((v & 8) << 1) | ((v & 16) >> 1)));
}

/* The art's opacity (0-0x80) over the game picture's texel (x, y) of w x h: its texels under it, averaged. */
static int hud_art_alpha(const uint8_t* art, int s, int x, int y, int w, int h) {
    int x0 = x * s / w, x1 = (x + 1) * s / w, y0 = y * s / h, y1 = (y + 1) * s / h, sum = 0, n = 0, a, b;
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    for (b = y0; b < y1; b++)
        for (a = x0; a < x1; a++, n++) {
            int k = b * s + a;
            sum += (art[k >> 1] >> (k & 1 ? 0 : 4)) & 15;
        }
    return (sum * 0x80 + n * 15 / 2) / (n * 15);
}

/* The art (side x side) painted over the picture at `texels` (its old texels into `kept`, w x h of them): in the colour
 * most of its solid texels have, the rest the colour most of its clear ones have; each texel the palette's nearest.
 * 0 when the picture has no solid or no clear colour. */
static int hud_paint(const uint8_t* art, int side, uint8_t* kept, uint32_t texels, uint32_t palette, int w, int h) {
    int x, y, v, k, count[256], ink = -1, clear = -1;
    uint32_t c0;
    for (v = 0; v < 256; v++) count[v] = 0;
    for (k = 0; k < w * h; k++) count[rd8(texels + (uint32_t)k)]++;
    for (v = 0; v < 256; v++) {
        uint32_t a = icon_colour(palette, v) >> 24;
        if (a >= 0x70 && (ink < 0 || count[v] > count[ink])) ink = v;
        if (a == 0 && (clear < 0 || count[v] > count[clear])) clear = v;
    }
    if (ink < 0 || clear < 0) return 0;
    if (kept)
        for (k = 0; k < w * h; k++) kept[k] = rd8(texels + (uint32_t)k);
    c0 = icon_colour(palette, ink);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            long a = hud_art_alpha(art, side, x, y, w, h), bd = -1;
            int best = clear;
            if (a >= 4)
                for (v = 0; v < 256; v++) {
                    uint32_t c = icon_colour(palette, v);
                    long dr = (long)(c & 0xFF) - (long)(c0 & 0xFF), dg = (long)(c >> 8 & 0xFF) - (long)(c0 >> 8 & 0xFF);
                    long db = (long)(c >> 16 & 0xFF) - (long)(c0 >> 16 & 0xFF), da = (long)(c >> 24) - a;
                    long d = dr * dr + dg * dg + db * db + 16 * da * da;
                    if (bd < 0 || d < bd) bd = d, best = v;
                }
            wr8(texels + (uint32_t)(y * w + x), (uint8_t)best);
        }
    return 1;
}
