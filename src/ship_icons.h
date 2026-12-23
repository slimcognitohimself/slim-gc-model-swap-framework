/* Model Swap Framework: the ships' icons in Browse Customs (included by customs.h).
 *
 * The game draws a part's icon from its HUD pictures (GetIconFrame, GetHudIconTex0: the element table's row for the
 * icon's key gives its frame's pair of a palette and an 8-bit picture, each an 8-byte record: data (top bit: not
 * linked), VRAM address, log2 width, log2 height; sent to video memory each frame from that data). No picture can be
 * added there, so while Browse Customs is open the pictures of parts it never lists (the Split and Scoop Noses', the
 * wings', then the other parts') are painted with the ships' icons (imports/ship_icons.bin, made by Import Looks:
 * each ship's outline seen from above, its canopy parted from it, as 4-bit opacities), each in the colour its own
 * picture is drawn in, and put back when it closes. */

#define ICON_GAME_MAX 128 /* the largest side of a game picture painted over */
#define ICON_SIDE_MAX 64

/* Per disc: the HUD tables' pointers (the element table, the pairs, the pictures, the palettes; rac2-decomp
 * GetHudIconTex0 0x28E640 / 0x28EEA8 / 0x28EEC0 reads the last three, GetIconFrame the first). */
typedef struct { uint32_t element, pairs, images, palettes; } hud_addrs;
static const hud_addrs HUD[3] = {
    {0x1B188Cu, 0x1B1890u, 0x1B1894u, 0x1B1898u},
    {0x1B180Cu, 0x1B1810u, 0x1B1814u, 0x1B1818u},
    {0x1B188Cu, 0x1B1890u, 0x1B1894u, 0x1B1898u},
};
/* The option table's rows whose pictures may be painted over: Split and Scoop Noses, the wings' rows, the rest. */
static const unsigned char ICON_ROWS[] = {17, 18, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};

static uint8_t g_icon_art[SHIPS_MAX][ICON_SIDE_MAX * ICON_SIDE_MAX / 2];
static int g_icon_code[SHIPS_MAX], g_icon_count, g_icon_side;
static uint8_t g_icon_kept[SHIPS_MAX][ICON_GAME_MAX * ICON_GAME_MAX];
static uint32_t g_icon_at[SHIPS_MAX]; /* the game picture painted for icon i (its texels), 0 none */
static int g_icon_n[SHIPS_MAX], g_icon_row[SHIPS_MAX], g_icons_tried;

/* imports/ship_icons.bin: "MSFI", count, side, then per ship its code and side x side / 2 bytes (two texels a byte,
 * the left one high, rows top first). */
static void ship_icons_read(void) {
    static uint8_t buf[6 + SHIPS_MAX * (1 + ICON_SIDE_MAX * ICON_SIDE_MAX / 2)];
    int n = mf_read("imports/ship_icons.bin", (char*)buf, (int)sizeof buf), i, side, size;
    g_icon_count = 0;
    if (n < 6 || buf[0] != 'M' || buf[1] != 'S' || buf[2] != 'F' || buf[3] != 'I') return;
    side = buf[5], size = side * side / 2;
    if (side < 8 || side > ICON_SIDE_MAX || (side & 1)) return;
    for (i = 0; i < buf[4] && i < SHIPS_MAX && 6 + (i + 1) * (1 + size) <= n; i++) {
        const uint8_t* at = buf + 6 + i * (1 + size);
        int k;
        g_icon_code[i] = at[0];
        for (k = 0; k < size; k++) g_icon_art[i][k] = at[1 + k];
    }
    g_icon_count = i, g_icon_side = side;
}

/* The picture of the icon with key `key`: its texels' address, its size, its palette; 0 when not found. */
static int icon_picture(uint32_t key, uint32_t* texels, uint32_t* palette, int* w, int* h) {
    const hud_addrs* t = &HUD[D - DISCS];
    uint32_t el = rd32(t->element), pairs = rd32(t->pairs), images = rd32(t->images), pals = rd32(t->palettes);
    uint32_t row, pair, ie, pe;
    int i;
    if (!in_ram(el) || !in_ram(pairs) || !in_ram(images) || !in_ram(pals)) return 0;
    for (i = 0; i < 4096 && rd16(el + 8u * (uint32_t)i) != 0xFFFFu && rd16(el + 8u * (uint32_t)i) != (key & 0xFFFFu); i++) {}
    row = el + 8u * (uint32_t)i;
    if (i == 4096 || rd16(row) == 0xFFFFu || rd16(row + 2) == 0) return 0;
    pair = pairs + 4u * rd16(row + 4);
    pe = pals + 8u * (uint32_t)(int16_t)rd16(pair), ie = images + 8u * (uint32_t)(int16_t)rd16(pair + 2);
    if (!in_ram(pe) || !in_ram(ie) || (rd32(pe) & 0x80000000u) || (rd32(ie) & 0x80000000u)) return 0;
    *texels = rd32(ie), *palette = rd32(pe), *w = 1 << rd8(ie + 6), *h = 1 << rd8(ie + 7);
    return in_ram(*texels) && in_ram(*palette) && *w >= 8 && *h >= 8 && *w <= ICON_GAME_MAX && *h <= ICON_GAME_MAX;
}

/* An 8-bit texel's colour: the palette entry stored at its value with bits 3 and 4 swapped (CSM1); RGBA, A 0-0x80. */
static uint32_t icon_colour(uint32_t palette, int v) {
    return rd32(palette + 4u * (uint32_t)((v & ~0x18) | ((v & 8) << 1) | ((v & 16) >> 1)));
}

/* Icon i's opacity (0-0x80) over the game picture's texel (x, y) of w x h: its texels under it, averaged. */
static int icon_art_alpha(int i, int x, int y, int w, int h) {
    int s = g_icon_side, x0 = x * s / w, x1 = (x + 1) * s / w, y0 = y * s / h, y1 = (y + 1) * s / h, sum = 0, n = 0, a, b;
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    for (b = y0; b < y1; b++)
        for (a = x0; a < x1; a++, n++) {
            int k = b * s + a;
            sum += (g_icon_art[i][k >> 1] >> (k & 1 ? 0 : 4)) & 15;
        }
    return (sum * 0x80 + n * 15 / 2) / (n * 15);
}

/* Icon i painted over the picture at `texels`: in the colour most of its solid texels have, the rest the colour most of
 * its clear ones have; each texel the palette's nearest. 0 when the picture has no solid or clear colour. */
static int icon_paint(int i, uint32_t texels, uint32_t palette, int w, int h) {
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
    for (k = 0; k < w * h; k++) g_icon_kept[i][k] = rd8(texels + (uint32_t)k);
    c0 = icon_colour(palette, ink);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            long a = icon_art_alpha(i, x, y, w, h), bd = -1;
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
    g_icon_at[i] = texels, g_icon_n[i] = w * h;
    return 1;
}

/* While Browse Customs is open: every ship's icon painted, once, each over a picture of its own. */
static void ship_icons_paint(void) {
    int i, r = 0, painted = 0;
    if (g_icons_tried) return;
    g_icons_tried = 1;
    for (i = 0; i < g_icon_count; i++) {
        g_icon_at[i] = 0;
        for (; r < (int)sizeof ICON_ROWS; r++) {
            uint32_t texels, palette;
            int w, h, j, row = ICON_ROWS[r], taken = 0;
            if (!icon_picture(rd32(C->options + 4u * 0x90u + 4u * (uint32_t)row), &texels, &palette, &w, &h)) continue;
            for (j = 0; j < i; j++) taken |= g_icon_at[j] == texels;
            if (taken || !icon_paint(i, texels, palette, w, h)) continue;
            g_icon_row[i] = row, r++, painted++;
            break;
        }
    }
    if (painted == g_icon_count) LOG("Browse Customs: the ships' icons painted over parts' it doesn't list");
    else logf_(OPENRAC_LOG_WARN, "Browse Customs: ships' icons painted: ", painted, " (the others show the Standard Nose's)");
}

/* The icon key of ship `code` in Browse Customs: its painted picture's, else the Standard Nose's. */
static uint32_t ship_icon_key(int code) {
    int i;
    for (i = 0; i < g_icon_count; i++)
        if (g_icon_code[i] == code && g_icon_at[i]) return rd32(C->options + 4u * 0x90u + 4u * (uint32_t)g_icon_row[i]);
    return rd32(C->options + 4u * 0x90u + 4u * 16u);
}

/* Browse Customs closed: the pictures as they were. A level left first: nothing to put back. */
static void ship_icons_put_back(void) {
    int i, k;
    for (i = 0; i < g_icon_count; i++) {
        if (g_icon_at[i] && in_ram(g_icon_at[i]) && g_level == LEVEL_SHIP_SHACK)
            for (k = 0; k < g_icon_n[i]; k++) wr8(g_icon_at[i] + (uint32_t)k, g_icon_kept[i][k]);
        g_icon_at[i] = 0;
    }
    g_icons_tried = 0;
}
