/* Model Swap Framework: the ships' icons in Browse Customs (included by customs.h).
 *
 * No picture can be added to the game's HUD pictures (hud_paint.h), so while Browse Customs is open the pictures of parts
 * it never lists (the Split and Scoop Noses', the wings', then the other parts') are painted with the ships' icons
 * (imports/ship_icons.bin, made by Import Looks: each ship's outline seen from above, its canopy parted from it, as 4-bit
 * opacities), each in the colour its own picture is drawn in, and put back when it closes. */

#define ICON_SIDE_MAX 64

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

/* Icon i painted over the picture at `texels` (hud_paint.h), its old texels kept. */
static int icon_paint(int i, uint32_t texels, uint32_t palette, int w, int h) {
    if (!hud_paint(g_icon_art[i], g_icon_side, g_icon_kept[i], texels, palette, w, h)) return 0;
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
