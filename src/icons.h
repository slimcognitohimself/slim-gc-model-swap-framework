/* icons.h (3.8.0, the user's): icons for what the game has none of, in the Cosmetics Stations, the wrench menu and the
 * Armor Vendors (their imported suits). Import Looks makes them from the player's own files (imports/icons.bin): Up Your
 * Arsenal's and Deadlocked's own armor icons, a face-on outline of each other look's head and of the helmets GC has no
 * icon for, the wrenches' heads and the lightsaber's handle; the X (nothing) is made here. While a menu shows them each
 * is painted over the picture of an inventory item (keys 0xEA64-0xEA91, not the helmet's and the Grindboots' the
 * stations show), which no menu of an Armor Vendor draws (hud_paint.h), and put back once the vendor has closed. A
 * painted picture is the game's own texture: a texture pack replaces it by its hash, as any other.
 *
 * imports/icons.bin: "MSFJ", count (u16), side, a spare byte, then per icon its name (16 bytes: a look's id, h:<helmet>,
 * w<wrench>) and side x side / 2 bytes of 4-bit opacity (two texels a byte, the left one high, rows top first). */

#define MI_SIDE 64
#define MI_ART (MI_SIDE * MI_SIDE / 2)
#define MI_MAX 192
#define MI_DONORS 46
#define MI_DONOR_MAX 64
#define MI_KEY_FIRST 0xEA64u
#define MI_KEY_LAST 0xEA91u
#define MI_HELMET_KEY 0xEA86u /* the Megacorp Helmet's: the Commando Helmet and Up Your Arsenal's (the user's) */
#define MI_BOOTS_KEY 0xEA8Cu  /* the Grindboots': Foot Items shown */

static uint8_t g_mi_buf[8 + MI_MAX * (16 + MI_ART)];
static uint8_t g_mi_x[MI_ART]; /* the X */
static int g_mi_count;         /* icons in g_mi_buf */
static uint32_t g_md_key[MI_DONORS], g_md_tex[MI_DONORS], g_md_gen[MI_DONORS], g_mi_gen, g_md_loads;
static int g_md_icon[MI_DONORS]; /* the icon painted there (-1 none; MI_MAX the X) */
static uint8_t g_md_saved[MI_DONORS];
static uint8_t g_md_kept[MI_DONORS][MI_DONOR_MAX * MI_DONOR_MAX];
static int g_md_n = -1, g_md_painted;

/* The X: two strokes corner to corner, an eighth of the side thick, a fifth in from each edge, as the grid's. */
static void mi_make_x(void) {
    int x, y, sx, sy;
    for (y = 0; y < MI_SIDE; y++)
        for (x = 0; x < MI_SIDE; x++) {
            int in = 0, i = y * MI_SIDE + x, a;
            for (sy = 0; sy < 4; sy++)
                for (sx = 0; sx < 4; sx++) {
                    float px = (float)x + (sx + 0.5f) / 4.0f, py = (float)y + (sy + 0.5f) / 4.0f, lo = MI_SIDE * 0.21f,
                          hi = MI_SIDE * 0.79f, t, d1, d2;
                    if (px < lo - 3.0f || px > hi + 3.0f || py < lo - 3.0f || py > hi + 3.0f) continue;
                    t = (px - lo + py - lo) * 0.5f; /* along the falling diagonal */
                    t = t < 0.0f ? 0.0f : t > hi - lo ? hi - lo : t;
                    d1 = (px - lo - t) * (px - lo - t) + (py - lo - t) * (py - lo - t);
                    t = (px - lo + hi - py) * 0.5f; /* along the rising one */
                    t = t < 0.0f ? 0.0f : t > hi - lo ? hi - lo : t;
                    d2 = (px - lo - t) * (px - lo - t) + (py - hi + t) * (py - hi + t);
                    in += d1 <= 16.0f || d2 <= 16.0f;
                }
            a = (in * 15 + 8) / 16;
            g_mi_x[i >> 1] = (uint8_t)(g_mi_x[i >> 1] | a << (i & 1 ? 0 : 4));
        }
}

static void icons_read(void) {
    int n = mf_read("imports/icons.bin", (char*)g_mi_buf, sizeof g_mi_buf), count;
    static int made;
    if (!made) made = 1, mi_make_x();
    g_mi_count = 0;
    if (n < 8 || g_mi_buf[0] != 'M' || g_mi_buf[1] != 'S' || g_mi_buf[2] != 'F' || g_mi_buf[3] != 'J' || g_mi_buf[6] != MI_SIDE)
        return;
    count = g_mi_buf[4] | g_mi_buf[5] << 8;
    if (count > MI_MAX) count = MI_MAX;
    if (count > (n - 8) / (16 + MI_ART)) count = (n - 8) / (16 + MI_ART);
    g_mi_count = count;
    logf_(OPENRAC_LOG_INFO, "icons: ", g_mi_count, " made by the installer");
}
static const char* mi_name(int i) { return (const char*)g_mi_buf + 8 + i * (16 + MI_ART); }
static const uint8_t* mi_art(int i) { return i == MI_MAX ? g_mi_x : g_mi_buf + 8 + i * (16 + MI_ART) + 16; }
static int mi_find(const char* name) {
    int i, k;
    if (name[0] == 'x' && !name[1]) return MI_MAX;
    for (i = 0; i < g_mi_count; i++) {
        const char* s = mi_name(i);
        for (k = 0; k < 15 && name[k] && s[k] == name[k]; k++) {}
        if (k == 15 || (!name[k] && !s[k])) return i;
    }
    return -1;
}

static int mi_shown_key(uint32_t k) { return k == MI_HELMET_KEY || k == MI_BOOTS_KEY; }
static uint32_t mi_loads(void) { /* the level's load count (play_status), 0 without it */
    openrac_play_status ps;
    ps.size = sizeof ps;
    return g_api->play_status && g_api->play_status(&ps) == OPENRAC_HOOK_OK ? ps.loads : 0u;
}
/* The pictures that may be painted over, once a menu wants one (the level's HUD as it is then): single, 8-bit, no larger
 * than MI_DONOR_MAX, none sharing its texels with another or with an icon the menus show. */
static void mi_scan(void) {
    uint32_t k, t, p, shown[2] = {0, 0};
    int w, h, i, j;
    g_md_n = 0;
    g_md_loads = mi_loads();
    if (icon_picture(MI_HELMET_KEY, &t, &p, &w, &h)) shown[0] = t;
    if (icon_picture(MI_BOOTS_KEY, &t, &p, &w, &h)) shown[1] = t;
    for (k = MI_KEY_FIRST; k <= MI_KEY_LAST && g_md_n < MI_DONORS; k++) {
        if (mi_shown_key(k) || icon_picture(k, &t, &p, &w, &h) != 1 || w > MI_DONOR_MAX || h > MI_DONOR_MAX) continue;
        for (i = 0, j = t == shown[0] || t == shown[1]; i < g_md_n; i++) j |= g_md_tex[i] == t;
        if (j) continue;
        g_md_key[g_md_n] = k, g_md_tex[g_md_n] = t, g_md_icon[g_md_n] = -1, g_md_saved[g_md_n] = 0, g_md_gen[g_md_n] = 0;
        g_md_n++;
    }
    logf_(OPENRAC_LOG_INFO, "icons: ", g_md_n, " pictures to paint them on");
}

/* A menu's new screen: the icons it wants from now on (older ones give way first). */
static void mi_begin(void) { g_mi_gen++; }

/* The key to draw icon `name` with: a picture painted with it (painted now if need be), else `fallback`. */
static uint32_t mi_key(const char* name, uint32_t fallback) {
    int i = mi_find(name), d, best = -1, w, h;
    uint32_t t, p;
    if (i < 0) return fallback;
    if (g_md_n < 0) mi_scan();
    for (d = 0; d < g_md_n; d++)
        if (g_md_icon[d] == i) {
            g_md_gen[d] = g_mi_gen;
            return g_md_key[d];
        }
    for (d = 0; d < g_md_n; d++) /* a free one, else the one wanted longest ago (not by this screen) */
        if (g_md_icon[d] < 0 || g_md_gen[d] != g_mi_gen)
            if (best < 0 || (g_md_icon[best] >= 0 && (g_md_icon[d] < 0 || g_md_gen[d] < g_md_gen[best]))) best = d;
    if (best < 0 || !icon_picture(g_md_key[best], &t, &p, &w, &h) || t != g_md_tex[best]) return fallback;
    if (!hud_paint(mi_art(i), MI_SIDE, g_md_saved[best] ? 0 : g_md_kept[best], t, p, w, h)) return fallback;
    g_md_saved[best] = 1, g_md_icon[best] = i, g_md_gen[best] = g_mi_gen, g_md_painted = 1;
    return g_md_key[best];
}

/* 4.0.0 (the service's item): the MSF icon painted on the picture of `key` now: its art, its name in *name; 0 none. */
static const uint8_t* mi_painted(uint32_t key, const char** name) {
    int d;
    for (d = 0; d < g_md_n; d++)
        if (g_md_key[d] == key && g_md_icon[d] >= 0 && g_md_saved[d]) {
            int i = g_md_icon[d];
            *name = i == MI_MAX ? "x" : (const char*)(g_mi_buf + 8 + i * (16 + MI_ART));
            return mi_art(i);
        }
    return 0;
}

/* The pictures as they were (`write` 0: a new level's, nothing to write back); looked for again next time. */
static void mi_put_back(int write) {
    int d, w, h, k;
    uint32_t t, p;
    for (d = 0; d < g_md_n; d++)
        if (write && g_md_saved[d] && icon_picture(g_md_key[d], &t, &p, &w, &h) && t == g_md_tex[d])
            for (k = 0; k < w * h; k++) wr8(t + (uint32_t)k, g_md_kept[d][k]);
    g_md_n = -1, g_md_painted = 0;
}
/* Each frame, first: once no vendor is open (or another level is loaded) the pictures back. */
static void mi_guard(int level) {
    if (!g_md_painted && g_md_n < 0) return;
    if (mi_loads() != g_md_loads) mi_put_back(0);
    else if (level < 0 || (int32_t)rd32(A_GAME_MODE) != 5) mi_put_back(1);
}
