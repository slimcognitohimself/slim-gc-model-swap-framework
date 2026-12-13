/* vendor_pace.h: the vendors' shared animation at the game's own pace with the mods' vendors running
 * (Slim's Endgame and Model Swap Framework carry the same copy).
 *
 * Each vendor update (L01_003808C0) steps four globals of the level's small data: the logo's two
 * turns (g_vendor_rotation_a +0.01, _b -0.02), the screens' pulse (g_vendor_glow_phase +0.05) and each
 * beam it draws (DrawVendorEffects) the beam's scroll (g_scroll_phase +0.01). One game vendor steps
 * them once a tick; a mod's vendor or station run beside it steps them again, so every beam and logo
 * in the level ran two or three times as fast while the mods' vendors ran. Once a tick, after the
 * game's tick: a global that moved since the last tick is put one step on from where it was. Two mods
 * doing it agree (the second finds the first's value and keeps to one step).
 *
 * Its addresses come from the vendor update's own code (rac2-decomp: the three swc1 ...($gp) stores,
 * a, b, glow at +0, +4, +8; the scroll 8 before a, as in every level's copy), placed for the loaded
 * level by relocate_level_data. */

static uint32_t g_vp_at[4]; /* scroll, a, b, glow */
static float g_vp_last[4];
static int g_vp_level = -2, g_vp_ok, g_vp_seen;
static uint32_t g_vp_code;

static float vp_wrap(int k, float v) {
    if (k == 0) return v > 1.0f ? v - 1.0f : v;
    if (k == 3) return v > 3.14f ? -3.14f : v;
    if (v > 3.14159265f) v -= 6.28318531f;
    if (v < -3.14159265f) v += 6.28318531f;
    return v;
}

/* Finds the globals in `code` (a vendor update, the level's copy) once a level; gp the disc's. */
static int vendor_pace_find(int level, uint32_t code, uint32_t gp) { /* 1 when found anew */
    uint32_t off[8], a = 0;
    int n = 0, k, i;
    if (level == g_vp_level && (g_vp_ok || code == g_vp_code)) return 0;
    g_vp_level = level, g_vp_code = code, g_vp_ok = 0, g_vp_seen = 0;
    if (!in_ram(code) || level < 0) return 0;
    for (k = 0; k < 400 && n < 8; k++) {
        uint32_t w = rd32(code + 4u * (uint32_t)k);
        if (w >> 26 == 0x39 && ((w >> 21) & 31) == 28) { /* swc1 $f, off($gp) */
            uint32_t o = gp + (uint32_t)(int32_t)(int16_t)(w & 0xFFFFu);
            for (i = 0; i < n && off[i] != o; i++) {}
            if (i == n) off[n++] = o;
        }
    }
    for (k = 0; k < n; k++) {
        int b = 0, g = 0;
        for (i = 0; i < n; i++) b |= off[i] == off[k] + 4u, g |= off[i] == off[k] + 8u;
        if (b && g) { a = off[k]; break; }
    }
    if (!a) return 0;
    g_vp_at[0] = g_api->relocate_level_data(level, a - 8u);
    for (k = 1; k < 4; k++) g_vp_at[k] = g_api->relocate_level_data(level, a + 4u * (uint32_t)(k - 1));
    for (k = 0; k < 4; k++)
        if (!in_ram(g_vp_at[k])) return 0;
    { /* the scroll is 0..1, the others -pi..pi: anything else is not them */
        float s = rdf(g_vp_at[0]);
        if (!(s >= 0.0f && s <= 1.0f)) return 0;
        for (k = 1; k < 4; k++) {
            s = rdf(g_vp_at[k]);
            if (!(s >= -3.2f && s <= 3.2f)) return 0;
        }
    }
    g_vp_ok = 1;
    return 1;
}

/* After the game's tick (on_frame), while a mod's vendor ran this level. */
static void vendor_pace_tick(void) {
    static const float STEP[4] = {0.01f, 0.01f, -0.02f, 0.05f};
    int k;
    if (!g_vp_ok) return;
    for (k = 0; k < 4; k++) {
        float v = rdf(g_vp_at[k]);
        if (!g_vp_seen) g_vp_last[k] = v;
        else if (v != g_vp_last[k]) wrf(g_vp_at[k], g_vp_last[k] = vp_wrap(k, g_vp_last[k] + STEP[k]));
    }
    g_vp_seen = 1;
}
