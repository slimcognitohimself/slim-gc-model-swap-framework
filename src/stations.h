/* Model Swap Framework: Cosmetics Stations and the ship's Omniwrench menu (included by model_swap.c).
 *
 * Cosmetics Stations: the game's own Megacorp Vendor (class 11, posed as the level's placed one) spawned at
 * each place below and run by the mod (its screens, lettering and beam green). Triangle within its reach,
 * whichever way Ratchet faces, opens its armor vendor with the mod's rows: every look owned (each armor up to
 * the best owned, its colours, the imported skins), free, previewed in its own helmet (None for the skins).
 * Picking one swaps the list to the protections owned, then the helmets owned (with None); the third pick is
 * worn when play resumes. Nothing is bought; the list stays open.
 * The ship: on its "Triangle Enter ship." notice (once the ship is repaired on Tabora, or with Wrench Cheat)
 * the mod adds "Square Swap wrench."; Square opens the armor vendor (as the arenas' Circle) with the
 * Omniwrenches found (each previewed: Import Looks' copy of its model drawn in place of Ratchet), then which
 * one's damage. The vendor's hook points (ArmorVendor_BuildList, _Buy, Vendor_Preview) fill the rows, take a
 * pick in place of the purchase dialog and refresh the preview; without them (an older OpenRAC) both are off. */

#define PAD_SQUARE 0x80u /* report[1] */
#define PAD_CROSS 0x40u  /* report[1] */
#define STATION_REACH 4.0f /* the vendor's own reach (megacorp_vendor_update: 4 across, 2 up or down) */
#define PAD_TRIANGLE 0x10u /* report[1] */
#define STATIONS_A_LEVEL 4
#define SROWS_MAX 64
#define WRENCH_LENGTH 7.0f /* the preview's wrench, in Ratchet's model units (he is about 9.7 tall) */
#define FACE_VENDOR 99.0f  /* a place's facing: the level's own vendor's (plus what is over 99) */

enum { SESS_NONE, SESS_LOOK, SESS_PROT, SESS_HELM, SESS_FEET, SESS_WRENCH, SESS_DMG };
typedef struct { const look_entry* e; int c; int v; int armor; } srow; /* v: protection, helmet or wrench */
static srow g_srows[SROWS_MAX];
static int g_srow_n, g_sess, g_sess_wait, g_sess_written;
typedef struct { int level; float at[3], face; } station_place;
/* Placed in game (the Vendor Placement Tool): level, Ratchet's feet, the station's facing. Barlow faces as the
 * level's own vendor, turned. The Ship Shack has no vendor class: none there. */
static const station_place PLACES[] = {
    {1, {273.69f, 425.37f, 115.08f}, -0.64f},  /* Oozla */
    {2, {504.75f, 322.19f, 116.66f}, -1.54f},  /* Maktar */
    {3, {294.20f, 222.89f, 128.25f}, 0.72f},   /* Endako */
    {4, {279.21f, 291.05f, 50.00f}, FACE_VENDOR + 1.5708f}, /* Barlow: the vendor's, turned 90 degrees left */
    {6, {296.75f, 175.79f, 50.08f}, 2.63f},    /* Notak */
    {7, {495.02f, 230.30f, 217.93f}, -2.64f},  /* Siberius */
    {7, {315.16f, 741.13f, 210.00f}, 1.60f},
    {8, {551.39f, 329.99f, 170.16f}, -1.61f},  /* Tabora */
    {9, {480.04f, 249.89f, 409.00f}, 1.59f},   /* Dobbo */
    {11, {381.95f, 329.57f, 98.79f}, 0.15f},   /* Joba */
    {11, {348.79f, 595.85f, 155.47f}, -1.68f},
    {11, {362.95f, 685.45f, 155.73f}, -0.88f},
    {12, {315.42f, 226.48f, 164.91f}, -2.63f}, /* Todano */
    {13, {306.00f, 428.10f, 108.00f}, 0.02f},  /* Boldan */
    {16, {343.11f, 281.78f, 106.00f}, 0.48f},  /* Snivelak */
    {17, {151.19f, 372.89f, 130.63f}, 3.08f},  /* Smolg */
    {17, {451.92f, 365.97f, 83.22f}, 1.49f},
    {18, {501.98f, 233.70f, 110.26f}, 0.03f},  /* Damosel */
    {18, {394.28f, 365.62f, 106.02f}, 2.43f},
    {19, {236.59f, 290.33f, 306.09f}, 1.57f},  /* Grelbin */
    {20, {708.54f, 600.17f, 386.47f}, -1.54f}, /* Yeedil */
    {20, {503.97f, 160.04f, 101.69f}, 2.45f},
};
#define PLACES_N ((int)(sizeof PLACES / sizeof PLACES[0]))

typedef void (*void_hook)(void);
typedef void (*buy_hook)(uint32_t, uint32_t);
typedef int (*notice_fn)(int, int, int);
static void_hook g_build_original, g_preview_original;
static int ship_swap_allowed(void);
static buy_hook g_buy_original;
static int g_stations_on;

/* --- the places -------------------------------------------------------------------------------- */

static int put_int(char* out, int n, int v) {
    char d[12];
    int k = 0;
    unsigned u = v < 0 ? (unsigned)-v : (unsigned)v;
    if (v < 0) out[n++] = '-';
    do d[k++] = (char)('0' + u % 10), u /= 10; while (u && k < 11);
    while (k) out[n++] = d[--k];
    return n;
}
/* --- the stations in the level -------------------------------------------------------------------
 * Each is the game's own Megacorp Vendor (class 11), spawned at its place once play starts. Once it has
 * started, the game no longer runs its update (moby +0x64 cleared): the mod runs it once a tick, from the
 * hero's update, and paints it after (see station_run); its menu is the game's, handed back for it. */

static openrac_moby g_list[1024];
static int list_mobys(void) {
    int i, n;
    for (i = 0; i < 1024; i++) g_list[i].size = sizeof(openrac_moby);
    n = g_api->moby_list(g_list, 1024);
    return n > 1024 ? 1024 : n < 0 ? 0 : n;
}
static uint32_t moby_base(void) { return rd32(g_api->relocate_data(D->mobys)); }
static uint32_t moby_addr(int slot) { return moby_base() + 0x100u * (uint32_t)slot; }

static int g_st_level = -2, g_st_wait;
static int g_st_n, g_st_slot[STATIONS_A_LEVEL];
/* A station's own update (moby +0x64), kept while the mod runs it instead (+0x64 0: the game skips it); 0
 * while the game's runs (starting up, and its menu). */
static uint32_t g_st_update[STATIONS_A_LEVEL];
static int g_near = -1; /* the station whose prompt is up, -1 none */
static int g_sq_down, g_sq_was, g_x_down, g_x_was, g_tri_down, g_tri_was;
static uint32_t g_ship_frame = 0xFFFFFFF0u; /* the frame the ship's notice was last asked */

static int is_station(uint32_t moby) {
    int k;
    for (k = 0; k < g_st_n; k++)
        if (g_st_slot[k] >= 0 && moby == moby_addr(g_st_slot[k])) return 1;
    return 0;
}
static uint32_t station_vars(int k) {
    uint32_t m = moby_addr(g_st_slot[k]), v = rd32(m + 0x68);
    return in_ram(v) ? v : 0;
}

static int g_beam_done = -1; /* the level the beam's colours were looked for on (beam_green); -1 again as
                               * the stations are made: a save loaded or a death in the same level can
                               * bring the level's own colours back */

/* The level's stations, spawned once play starts: a placed vendor's pose (its scale), at each place. */
static void stations_spawn(void) {
    int i, k, n = list_mobys(), ref = -1;
    openrac_moby pose;
    for (i = 0; i < n; i++)
        if (g_list[i].oclass == 11 && (g_list[i].flags & OPENRAC_MOBY_PLACED) && !(g_list[i].flags & OPENRAC_MOBY_DEAD) && ref < 0) ref = i;
    if (ref >= 0) pose = g_list[ref];
    else {
        for (i = 0; i < (int)(sizeof pose / 4); i++) ((uint32_t*)&pose)[i] = 0;
        pose.scale = 0.06f; /* the placed vendors' */
    }
    pose.size = sizeof pose;
    g_st_n = 0;
    g_beam_done = -1; /* its colours looked at again */
    for (k = 0; k < PLACES_N && g_st_n < STATIONS_A_LEVEL; k++) {
        if (PLACES[k].level != g_level) continue;
        pose.position[0] = PLACES[k].at[0], pose.position[1] = PLACES[k].at[1], pose.position[2] = PLACES[k].at[2];
        pose.rotation[0] = pose.rotation[1] = 0.0f;
        pose.rotation[2] = PLACES[k].face >= FACE_VENDOR - 1.0f
                               ? (ref >= 0 ? g_list[ref].rotation[2] : 0.0f) + (PLACES[k].face - FACE_VENDOR)
                               : PLACES[k].face;
        g_st_update[g_st_n] = 0;
        g_st_slot[g_st_n] = g_api->moby_spawn(g_mod, 11, &pose);
        if (g_st_slot[g_st_n] < 0) {
            WARN("a Cosmetics Station could not be made here (this level has no vendor class)");
            continue;
        }
        g_st_n++;
    }
    if (g_st_n) logf_(OPENRAC_LOG_INFO, "Cosmetics Stations here: ", g_st_n, "");
}

/* Ratchet's feet (his moby's place) and facing, from the moby the player controls. */
static int hero_pose(float at[3], float* face) {
    uint32_t m = rd32(D->hero_char - 0x24u);
    if (!in_ram(m)) return 0;
    at[0] = rdf(m + 0x10), at[1] = rdf(m + 0x14), at[2] = rdf(m + 0x18);
    *face = rdf(m + 0xF8);
    return 1;
}

/* The vendors' beam colours (DrawVendorEffects): 9 words for a vendor of any mode but 2, then 9 for mode 2,
 * 0xAABBGGRR. Read when the beam is drawn, by the mode (pvars +0x94) the vendor has then. The stations are
 * drawn in mode 2 with that half green. */
static const uint32_t BEAM_BLUE[2] = {0x10800000u, 0x70800000u}, BEAM_YELLOW[2] = {0x10008080u, 0x70008080u};
static uint32_t g_beam_at; /* where it was made green last */

static void beam_green(void) {
    uint32_t a, found = 0;
    int i;
    if (g_beam_done == g_level) return;
    g_beam_done = g_level;
    if (g_beam_at && (rd32(g_beam_at + 36) & 0xFFFFFFu) == 0x208010u) return; /* still green */
    g_beam_at = 0;
    for (a = 0x100000u; a < 0x1FFFF00u; a += 4) {
        if (rd32(a) != BEAM_BLUE[0]) continue;
        for (i = 0; i < 18; i++)
            if (rd32(a + 4u * (uint32_t)i) != (i < 9 ? BEAM_BLUE[i >= 3] : BEAM_YELLOW[i >= 12])) break;
        if (i < 18) continue;
        for (i = 9; i < 18; i++) /* the mockup's green at the yellow's strength (0x80 a full channel) */
            wr32(a + 4u * (uint32_t)i, (rd32(a + 4u * (uint32_t)i) & 0xFF000000u) | 0x208010u);
        if (!found) g_beam_at = a;
        found++;
        a += 68;
    }
    if (!found) WARN("Cosmetics Stations: the beam's colours weren't found here (it keeps its own)");
}

typedef void (*moby_update_fn)(uint32_t moby);

/* The station runs as the game's vendor would, but by the mod: its update is out of the game's list (moby
 * +0x64 cleared) and the mod runs it inside the game's tick, from the hero's update (Hero_Update,
 * after the mobys' updates and before the picture is drawn), so the beam it asks for (a draw callback, a
 * list the game empties as its mobys' updates start) is drawn, and what it sets is the mod's to change before
 * the picture: its screens green (moby +0x78; 0xBBGGRR as the game's 0x20100 blue and 0x101 yellow, with its
 * pulse), its logo's lettering green, and its mode 2 for the beam (whose mode-2 colours are made green). It
 * runs in mode 0 while far (state 1: coming near marks the planet's vendor seen; mode 2 would mark an armor
 * vendor), and mode 2 near (its prompt and menu the armor vendor's). */
#include "vendor_pace.h"
static uint32_t g_st_ran = 0xFFFFFFFFu, g_st_tick; /* the tick they last ran in, this tick (on_frame counts them) */
static float g_st_pulse;

static void station_run(uint32_t m, uint32_t v, uint32_t u, int s) {
    moby_update_fn run = (moby_update_fn)g_api->function_at(u);
    uint32_t p, logo;
    float d = g_st_pulse < 0 ? -g_st_pulse : g_st_pulse;
    if (!run) return;
    wr32(v + 0x94, s == 1 ? 0u : 2u);
    run(m);
    d = 16.0f * d * (3.1416f - d) / (49.348f - 4.0f * d * (3.1416f - d)); /* sin, Bhaskara's */
    p = (uint32_t)(96 + (int)(24.0f * (g_st_pulse < 0 ? -d : d))); /* 72 to 120 */
    wr32(m + 0x78, 0x80000000u | (p / 3u) | (p * 2u) << 8 | (p * 2u / 3u) << 16);
    logo = rd32(v + 0xC);
    if (in_ram(logo) && rd16(logo + 0xAA) == 1143) wr32(logo + 0x78, 0x8050F030u); /* the weapon vendor's
                                                                                       * 0x80F0F0B0, green */
    wr32(v + 0x94, 2);
}

/* Each station of the mod's, its update run once this frame (in play, its menu not up). */
static void stations_run(void) {
    int k;
    if (g_st_ran == g_st_tick) return;
    g_st_ran = g_st_tick;
    if ((g_st_pulse += 0.05f) > 3.14f) g_st_pulse = -3.14f;
    for (k = 0; k < g_st_n; k++) {
        uint32_t m = moby_addr(g_st_slot[k]), v;
        int s;
        if (!g_st_update[k] || g_sess || rd16(m + 0xAA) != 11 || !(v = station_vars(k))) continue;
        s = rd8(m + 0x20);
        if (s >= 1 && s <= 2) station_run(m, v, g_st_update[k], s);
    }
}

/* 2.1.26: from the hero's whole update (Hero_Update): Hero_ApproachSpeed is called only while he is on
 * the ground, so the stations' beams went in a jump (the user, 13 Dec). The same place in the tick. */
static openrac_rac2_Hero_Update g_speed_original;

/* His foot pieces (model_swap.c g_feet_armor): the game's armor number reads 4 (none made, as with
 * Carbonox) or 3 (made, also with Carbonox) for his update only, and is the game's own again before
 * anything else runs: saves, vendors and menus only ever see the game's. */
static void approach_speed(void) {
    int was = armor_live(), set = g_feet_armor && rd8(A_HERO_CHAR) == 0 && was >= 0 && was <= 4 ? g_feet_armor : was;
    if (set != was && g_armor_real < 0) { /* (not inside a call of its own: the death's frames) */
        g_armor_real = was;
        wr16(A_ARMOR, (uint16_t)set);
        g_speed_original();
        wr16(A_ARMOR, (uint16_t)was);
        g_armor_real = -1;
    } else
        g_speed_original();
    if (g_st_n && A_GAME_MODE && rd32(A_GAME_MODE) == 0) stations_run();
}

static void stations_keep(void) {
    int k, s, press = g_tri_down && !g_tri_was, playing = 1;
    float at[3], face;
    g_tri_was = g_tri_down;
    g_near = -1;
    if (g_st_n) beam_green();
    if (HAS(play_status)) { /* paused, a dialog: the stations wait, as the game's vendors do */
        openrac_play_status ps;
        ps.size = sizeof ps;
        if (g_api->play_status(&ps) == OPENRAC_HOOK_OK && ps.phase != OPENRAC_PLAY_PLAYING) playing = 0;
    }
    for (k = 0; k < g_st_n; k++) {
        uint32_t m = moby_addr(g_st_slot[k]), v, u;
        float dx = 0, dy = 0, dz = 0;
        int here = 0;
        if (rd16(m + 0xAA) != 11) { /* the level's mobys were made again (a death): the stations too */
            g_st_n = 0;
            g_st_wait = 30;
            return;
        }
        if (!(v = station_vars(k))) continue;
        s = rd8(m + 0x20);
        if (hero_pose(at, &face)) dx = rdf(m + 0x10) - at[0], dy = rdf(m + 0x14) - at[1], dz = rdf(m + 0x18) - at[2];
        here = rd8(A_HERO_CHAR) == 0 && dx * dx + dy * dy <= STATION_REACH * STATION_REACH && dz <= 2.0f && dz >= -2.0f;
        u = rd32(m + 0x64);
        if (!g_st_update[k] && s >= 1 && s <= 2 && !g_sess && u >= 0x100000u && u < 0x2000000u) {
            g_st_update[k] = u;
            wr32(m + 0x64, 0);
        }
        if (g_st_update[k]) {
            if (s >= 3 || g_sess) { /* its menu: the game runs it again, as it opens and closes it */
                wr32(m + 0x64, g_st_update[k]);
                g_st_update[k] = 0;
            } else if (playing) {
                stations_run(); /* if the hero's update didn't this tick (no hook point, or a state of his
                                 * without it): after the tick, the beam left out this once */
                s = rd8(m + 0x20);
                if (here && s == 2) { /* its prompt whichever way Ratchet faces, Triangle as the vendor's own */
                    notice_fn notice = (notice_fn)level_fn(D->notice);
                    g_near = k;
                    if (notice && notice(1, D->armor_prompt, 1) && press) wr8(m + 0x20, 4);
                }
                continue;
            } else
                continue;
        }
        /* the game runs it (starting up, its menu): the armor vendor's mode, for its menu */
        if (s >= 2) wr32(v + 0x94, 2);
        if (s == 2 && here && !g_sess) {
            notice_fn notice = (notice_fn)level_fn(D->notice);
            g_near = k;
            if (notice && notice(1, D->armor_prompt, 1) && press) wr8(m + 0x20, 4);
        }
        if (s == 4 && !g_sess) { /* Triangle: its vendor is opening */
            g_sess = SESS_LOOK;
            g_sess_written = 0;
            g_sess_wait = 120;
        }
    }
    { /* 2.1.26: the beams and logos at the game's pace with the stations running (vendor_pace.h) */
        static int said = -2, was = -1;
        uint32_t code = 0;
        for (k = 0; k < g_st_n && !code; k++) code = g_st_update[k];
        if (code && playing) {
            vendor_pace_find(g_level, code, D == &DISCS[2] ? 0x1AF070u : 0x1AEFF0u);
            if (said != g_level || was != g_vp_ok) {
                said = g_level, was = g_vp_ok;
                g_api->log(g_mod, OPENRAC_LOG_INFO, g_vp_ok ? "vendor pace: the beam's scroll and the logos' turns found"
                                                            : "vendor pace: not found (the beams keep the stations' extra speed)");
            }
            if (g_vp_level == g_level) vendor_pace_tick();
        }
    }
    g_st_tick++;
}

/* --- the vendor's rows ------------------------------------------------------------------------------ */

static srow g_sel_look;
static int g_sel_prot, g_sel_wrench, g_sel_helmet = 0xFF, g_close_wait;
static char g_row_name[SROWS_MAX][56];

static const look_entry* game_entry(int n) {
    char id[4] = {'g', 'c', (char)('0' + n), 0};
    const look_entry* e = g_imports_ready ? look_id(id) : 0;
    return e ? e : &g_plain[n];
}
static int game_number(const look_entry* e) { return e->id[0] == 'g' ? e->id[2] - '0' : e == &g_plain[0] ? 0 : (int)(e - g_plain); }
static int is_game(const look_entry* e) { return e->id[0] == 'g' || (e >= g_plain && e < g_plain + 5); }
static int colours_ok(void) { return g_imports_ready && g_draw_ready; }

static int game_look_owned(int n) { return prog_of_game(n) <= prog_best(); }
static int import_owned(const look_entry* l) { return colours_ok() && is_import(l) && !locked(l); }

/* A helmet the save may wear: the Commando Helmet; an armor's own (and its colours) once that armor is owned. */
static int helmet_owned(int k) {
    static const char* const OF[5][2] = {{"carbonox", "gc4"}, {"infernox", "uya4"}, {"magnaplate", "uya1"},
                                         {"adamantine", "uya2"}, {"aegis", "uya3"}};
    const char* key = g_helmet_keys[k];
    int i, n;
    if (k == 0) return 1;
    for (i = 0; i < 5; i++) {
        const look_entry* l;
        for (n = 0; OF[i][0][n] && key[n] == OF[i][0][n]; n++) {}
        if (OF[i][0][n] || (key[n] && key[n] != '~')) continue;
        l = look_id(OF[i][1]);
        return l && (is_game(l) ? game_look_owned(4) : import_owned(l));
    }
    return 1;
}

/* The slot a look row is drawn in (its own helmet) and whether the game's helmet object shows with it. */
static int row_draw(const look_entry* e, int c, int helmet, int* game_helmet) {
    int h;
    if (!colours_ok() || !e->id[0]) {
        *game_helmet = -1; /* the game's own preview, as it is */
        return game_number(e);
    }
    if (helmet == 0xFF) helmet = default_menu(e, c);
    h = helmet_for(e, helmet, c);
    *game_helmet = h == 0; /* the Commando Helmet is the game's own piece; any other or none hides it */
    return draw_of(e, h == 0 ? NONE_AT : h, c);
}
/* A row's armor for the vendor (never 0: the vendor's "Can't buy any armor"). The preview is made with the
 * look word at it (PrepareVendorSelectionPreview), and the game hides its own helmet piece (class 1290)
 * only when that is 4: so 4 for a look drawn without the game's helmet (its own helmet, or none), else the
 * game armor's own number (its pack) or 1. The mod's look word is written after. */
static int row_armor(const look_entry* e, int c, int helmet) {
    int gh;
    row_draw(e, c, helmet, &gh);
    if (gh == 0) return 4;
    return is_game(e) && game_number(e) > 0 ? game_number(e) : 1;
}

static void name_row(int r, const char* a, const char* b, int cls) {
    int n = str_cat(g_row_name[r], 0, 56, a);
    if (b) {
        n = str_cat(g_row_name[r], n, 56, " (");
        n = str_cat(g_row_name[r], n, 56, b);
        n = str_cat(g_row_name[r], n, 56, ")");
    }
    if (g_slot_numbers && cls > 0) {
        n = str_cat(g_row_name[r], n, 56, " (");
        n = put_int(g_row_name[r], n, 6000 + cls);
        n = str_cat(g_row_name[r], n, 56, ")");
        g_row_name[r][n] = 0;
    }
}

static void add_look(const look_entry* e, int c) {
    int gh, cls;
    if (g_srow_n >= SROWS_MAX) return;
    g_srows[g_srow_n].e = e;
    g_srows[g_srow_n].c = c;
    g_srows[g_srow_n].v = 0;
    g_srows[g_srow_n].armor = row_armor(e, c, 0xFF);
    cls = row_draw(e, c, 0xFF, &gh);
    name_row(g_srow_n, is_game(e) ? ARMOR_NAMES[game_number(e)] : e->name, c ? e->cname[c] : 0, cls > 8 ? cls : 0);
    g_srow_n++;
}
static void add_look_colours(const look_entry* e) {
    int c;
    add_look(e, 0);
    for (c = 1; colours_ok() && c < e->colours && c < MAX_COLOURS; c++)
        if (e->cwhole[c]) add_look(e, c);
}

/* Every look owned, in tier order (the game's armors and the imported suits), then the imported skins. */
static void rows_looks(void) {
    int p, k;
    g_srow_n = 0;
    for (p = 0; p < PROG_COUNT; p++) {
        if (PROG[p].game >= 0) {
            if (game_look_owned(PROG[p].game)) add_look_colours(game_entry(PROG[p].game));
        } else {
            const look_entry* l = look_id(PROG[p].id);
            if (l && import_owned(l)) add_look_colours(l);
        }
    }
    for (k = 0; k < g_look_count; k++)
        if (is_import(&g_looks[k]) && tier_of_look(&g_looks[k]) < 0 && import_owned(&g_looks[k])) add_look_colours(&g_looks[k]);
}

static void rows_prot(void) {
    int n = protect_list(), k, pct;
    char d[8];
    g_srow_n = 0;
    for (k = 0; k < n && k < SROWS_MAX; k++) {
        g_srows[k] = g_sel_look;
        g_srows[k].v = g_prot_vals[k];
        pct = put_int(d, 0, (int)((1.0f - taken_of(g_prot_vals[k])) * 100.0f + 0.5f));
        d[pct++] = '%';
        d[pct] = 0;
        name_row(k, g_prot_names[k], d, 0);
        g_srow_n++;
    }
}

static void rows_helm(void) {
    int k, gh;
    g_srow_n = 0;
    if (!colours_ok() || !g_helmet_count) return;
    for (k = 0; k <= g_helmet_count && g_srow_n < SROWS_MAX; k++) { /* menu 0 the Commando Helmet, 1 None, k + 1 helmet k */
        int menu = k == 0 ? 0 : k == 1 ? 1 : k, h = k <= 1 ? (k ? NONE_AT : 0) : k - 1, cls;
        if (k >= 2 && !helmet_owned(k - 1)) continue;
        /* a helmet made with this look, or the one it wears itself (the look as it is: no combo of its own) */
        if (h != NONE_AT && h != 0 && h != own_helmet(g_sel_look.e, g_sel_look.c) &&
            !(g_sel_look.c ? g_sel_look.e->ccombo[g_sel_look.c][h] : g_sel_look.e->combo[h])) continue;
        g_srows[g_srow_n] = g_sel_look;
        g_srows[g_srow_n].v = menu;
        g_srows[g_srow_n].armor = row_armor(g_sel_look.e, g_sel_look.c, menu);
        cls = row_draw(g_sel_look.e, g_sel_look.c, menu, &gh);
        name_row(g_srow_n, k == 1 ? "None" : g_helmet_text[k ? k - 1 : 0], 0, cls > 8 ? cls : 0);
        g_srow_n++;
    }
}

/* Foot Items: shown (v 0) or invisible (v 1), with the look and helmet picked. */
static void rows_feet(void) {
    int k, gh;
    g_srow_n = 0;
    for (k = 0; k < 2; k++) {
        g_srows[k] = g_sel_look;
        g_srows[k].v = k;
        g_srows[k].armor = row_armor(g_sel_look.e, g_sel_look.c, g_sel_helmet);
        row_draw(g_sel_look.e, g_sel_look.c, g_sel_helmet, &gh);
        name_row(k, k ? "Invisible" : "Shown", 0, 0);
        g_srow_n++;
    }
}

static const char* const WRENCH_LABELS[3] = {"Omniwrench 8000", "Omniwrench 10000", "Omniwrench 12000"};
static const char* const WRENCH_ABOUT[3] = {
    "Ratchet's trusty old Omniwrench from all the way back on Veldin. Old faithful.",
    "A hardened, custom Omniwrench found in the caves of Tabora. Packs a punch.",
    "Thugs-4-Less' experimental Omniwrench, found on their prison ship. Careful with this one."};

static void rows_wrench(int damage) {
    int v, hi = wrench_available();
    g_srow_n = 0;
    for (v = 0; v <= hi && v < 3; v++) {
        g_srows[g_srow_n].e = 0;
        g_srows[g_srow_n].c = 0;
        g_srows[g_srow_n].v = v;
        g_srows[g_srow_n].armor = 4;
        name_row(g_srow_n, WRENCH_LABELS[v], damage ? "damage" : 0, 0);
        g_srow_n++;
    }
}

/* The rows into the vendor (icon, price 0, armor), the cursor on `at`. */
static void write_rows(int at) {
    uint32_t v = vendor_at(), e;
    int i, old = (int32_t)rd32(v + V_COUNT), visible;
    for (i = 0; i < g_srow_n; i++) {
        e = v + V_ENTRIES + 12u * (uint32_t)i;
        wr32(e + 0, (uint32_t)(ROW_ICON + g_srows[i].armor));
        wr32(e + 4, 0);
        wr32(e + 8, (uint32_t)g_srows[i].armor);
    }
    for (; i < (old > 0 ? old : 1) && i < 128; i++) {
        e = v + V_ENTRIES + 12u * (uint32_t)i;
        wr32(e + 0, 0), wr32(e + 4, 0), wr32(e + 8, 0);
    }
    if (at < 0 || at >= g_srow_n) at = 0;
    wr32(v + V_COUNT, (uint32_t)g_srow_n);
    visible = g_srow_n < 3 ? 1 : g_srow_n / 2;
    wr32(v + V_CURSOR, (uint32_t)at);
    wr32(v + V_SCROLL, (uint32_t)((visible - at) * 40));
    g_sess_written = 1;
}

static void rows_for(int kind) {
    g_sess = kind;
    if (kind == SESS_LOOK) rows_looks();
    else if (kind == SESS_PROT) rows_prot();
    else if (kind == SESS_HELM) rows_helm();
    else if (kind == SESS_FEET) rows_feet();
    else rows_wrench(kind == SESS_DMG);
}

static int session_row(void) {
    int c = (int32_t)rd32(vendor_at() + V_CURSOR);
    return g_sess && g_sess_written && c >= 0 && c < g_srow_n && (int32_t)rd32(vendor_at() + V_COUNT) == g_srow_n ? c : -1;
}

/* --- the preview ------------------------------------------------------------------------------------ */

#include "wrench_icons.h"
/* The wrench of the row under the cursor (or the one picked, in the damage step), drawn over the preview
 * window from its picture's runs: its middle at the window's, 200 of the picture's 448 tall, square pixels
 * on the game's 4:3 picture. */
static void wrench_icon_draw(void* user, const openrac_overlay* o) {
    static const uint8_t* const DATA[3] = {WICON_8000, WICON_10000, WICON_12000};
    static const uint32_t* const PAL[3] = {WICON_PAL_8000, WICON_PAL_10000, WICON_PAL_12000};
    static const int W[3] = {WICON_W_8000, WICON_W_10000, WICON_W_12000};
    const uint8_t* p;
    int r, v, y, n;
    float sy = 200.0f / 180.0f, sx = sy * 512.0f * 3.0f / (448.0f * 4.0f), x0, y0; /* a unit across is 7/6 of one down */
    (void)user;
    if (g_sess < SESS_WRENCH || g_level < 0 || (int32_t)rd32(A_GAME_MODE) != 5 || (r = session_row()) < 0) return;
    v = g_sess == SESS_DMG ? g_sel_wrench : g_srows[r].v;
    if (v < 0 || v > 2) return;
    x0 = 405.0f - (float)W[v] * sx * 0.5f, y0 = 232.0f - 100.0f;
    for (p = DATA[v], y = 0; y < 180; y++)
        for (n = *p++; n > 0; n--, p += 3)
            o->rect(o->context, x0 + (float)p[0] * sx, y0 + (float)y * sy, (float)p[1] * sx + 0.05f, sy + 0.05f, PAL[v][p[2]]);
}

/* The preview of the row under the cursor: the look word (the game made the objects with the row's armor,
 * hiding its helmet piece or not); the wrench menu shows no objects (count 0): its picture is drawn by the
 * overlay (wrench_icon_draw). */
static void session_preview(void) {
    uint32_t v = vendor_at();
    int r = session_row(), draw, gh, helmet;
    if (r < 0) return;
    if (g_sess >= SESS_WRENCH) {
        if ((int32_t)rd32(v + 0x34) != 0) wr32(v + 0x34, 0);
        return;
    }
    helmet = g_sess == SESS_HELM ? g_srows[r].v : g_sess == SESS_PROT || g_sess == SESS_FEET ? g_sel_helmet : 0xFF;
    draw = row_draw(g_srows[r].e, g_srows[r].c, helmet, &gh);
    if (draw > 8 && !g_draw_ready) draw = game_number(g_srows[r].e);
    if ((int32_t)rd32(A_LOOK) != draw) wr32(A_LOOK, (uint32_t)draw);
}

/* --- picks ------------------------------------------------------------------------------------------ */

static void apply_look(int helmet) {
    const look_entry* e = g_sel_look.e;
    int p = look_tier(e);
    if (is_game(e)) {
        int n = game_number(e);
        g_pick = n == owned() ? -1 : n;
        g_style = 0;
    } else {
        g_pick = -1;
        g_style = e->slot;
    }
    if (p > 0 && p < PROG_COUNT) g_colour[p] = (uint8_t)g_sel_look.c;
    g_protect = g_sel_prot;
    g_helmet = colours_ok() ? helmet : 0xFF;
    logf_(OPENRAC_LOG_INFO, "Cosmetics Station: look chosen, helmet ", g_helmet, "");
}

static int refresh_preview(int at) {
    write_rows(at);
    if (g_preview_original) g_preview_original();
    session_preview();
    return 1;
}

/* A row picked (Cross, in place of the purchase dialog). */
static void session_pick(int r) {
    int k;
    if (r < 0 || r >= g_srow_n) return;
    if (g_sess == SESS_LOOK) {
        g_sel_look = g_srows[r];
        g_sel_helmet = default_menu(g_sel_look.e, g_sel_look.c);
        rows_for(SESS_PROT);
        if (g_srow_n > 1) {
            for (k = 0; k < g_srow_n && g_srows[k].v != protect_now(); k++) {}
            refresh_preview(k < g_srow_n ? k : g_srow_n - 1);
            return;
        }
        r = 0;
    }
    if (g_sess == SESS_PROT) {
        g_sel_prot = g_srow_n ? g_srows[r].v : -1;
        rows_for(SESS_HELM);
        if (g_srow_n > 1) {
            for (k = 0; k < g_srow_n && g_srows[k].v != g_sel_helmet; k++) {}
            refresh_preview(k < g_srow_n ? k : 0);
            return;
        }
        g_sel_helmet = g_srow_n ? g_srows[0].v : g_sel_helmet;
        r = -1;
    } else if (g_sess == SESS_HELM) {
        g_sel_helmet = g_srows[r].v;
        r = -1;
    } else if (g_sess == SESS_FEET) {
        g_feet_hide = g_srows[r].v;
        apply_look(g_sel_helmet);
        g_close_wait = 2; /* the menu closes (its Triangle, pad): back to play */
        return;
    } else if (g_sess == SESS_WRENCH) {
        g_sel_wrench = g_srows[r].v;
        rows_for(SESS_DMG);
        if (g_srow_n > 1) {
            refresh_preview(wrench_damage_shown());
            return;
        }
        wrench_choose(g_sel_wrench);
        rows_for(SESS_WRENCH);
        refresh_preview(g_sel_wrench);
        return;
    } else if (g_sess == SESS_DMG) {
        wrench_choose(g_sel_wrench);
        wrench_damage_choose(g_srows[r].v);
        LOG("ship: Omniwrench and its damage chosen");
        rows_for(SESS_WRENCH);
        refresh_preview(g_sel_wrench);
        return;
    }
    /* the helmet chosen: whether Foot Items show */
    rows_for(SESS_FEET);
    refresh_preview(g_feet_hide ? 1 : 0);
}

/* --- the hook points ------------------------------------------------------------------------------- */

static void build_list(void) {
    if (!g_sess) {
        g_build_original();
        return;
    }
    rows_for(g_sess);
    write_rows(0);
    logf_(OPENRAC_LOG_INFO, g_sess == SESS_LOOK ? "Cosmetics Station open: looks " : "ship: wrenches ", g_srow_n, "");
}

static void armor_buy(uint32_t answer, uint32_t unused) {
    uint32_t v = vendor_at();
    if (!g_sess) {
        g_buy_original(answer, unused);
        return;
    }
    wr32(v + 0x84, 0); /* no dialog: nothing is bought */
}

static void vendor_preview(void) {
    g_preview_original();
    if (g_sess) session_preview();
}

/* --- texts ------------------------------------------------------------------------------------------ */

/* The skins' descriptions (the user's), by their names in the catalogue. */
static const char* const SKIN_ABOUT[7][2] = {
    {"Old School Ratchet", "Armor is for losers, this is how a real Lombax goes commando!"},
    {"Buginoid", "Play as an insectoid alien."},
    {"Brainius", "Play as the lost cousin of the B2 Brawler."},
    {"Constructobot", "Play as an armored robot warrior."},
    {"Robo Rooster", "Play as a bug-eyed robot."},
    {"Trooper", "Play as one of your robotic enemies."},
    {"Robo", "Play as a tricked-out robot break dancer."}};
static uint32_t look_about(const look_entry* e) {
    int p = look_tier(e), k;
    if (is_game(e) && !game_number(e)) return long_text("Megacorp's standard issue commando armor provides only marginal protection against weaponry.", SLOT_ABOUT);
    if (is_game(e)) return (uint32_t)g_text_original(D->text_about + game_number(e));
    if (p > 0 && PROG[p].about) return import_about(p);
    for (k = 0; k < 7; k++)
        if (same(e->name, SKIN_ABOUT[k][0])) return long_text(SKIN_ABOUT[k][1], SLOT_ABOUT);
    return long_text("A look from Ratchet & Clank 3, brought in by Import Looks.", SLOT_ABOUT);
}
static uint32_t stations_text(int32_t id) {
    static char buf[200];
    int r, a, n;
    uint32_t t;
    if (id == D->armor_prompt && g_near >= 0) return slot_text(SLOT_NAME, "\x12 Activate Cosmetics Station", 0);
    if (id == D->ship_prompt && g_sess == SESS_NONE) {
        g_ship_frame = g_frame;
        if (g_level == 8) g_ship_ok = 1; /* the ship repaired on Tabora */
        if (!ship_swap_allowed()) {
            static int told_level = -2;
            if (told_level != g_level) {
                told_level = g_level;
                logf_(OPENRAC_LOG_INFO, "ship: no wrench swap yet (wrenches found past the first: ", wrench_available(),
                      g_stations_on ? "; needs the ship repaired on Tabora)" : "; vendor hook points missing)");
            }
            return 0;
        }
        t = (uint32_t)g_text_original(id);
        if (!in_ram(t)) return 0;
        for (n = 0; n < 150 && rd8(t + (uint32_t)n); n++) buf[n] = (char)rd8(t + (uint32_t)n);
        str_cat(buf, n, sizeof buf, "\x01\x13 Swap wrench.");
        return long_text(buf, SLOT_NAME);
    }
    if (!g_sess || !armor_vendor() || (r = session_row()) < 0) return 0;
    if (id == D->exit_prompt) return slot_text(SLOT_NAME, "\x10 Select   \x12 Exit", 0);
    if (id == D->buy_prompt) return slot_text(SLOT_NAME, "\x10 Select", 0);
    a = g_srows[r].armor; /* 1-4: its name and description ids */
    if (id == D->name_first + a - 1 || id == D->name_none || id == D->text_none) return slot_text(SLOT_NAME, g_row_name[r], 0);
    if (id == D->text_about + a) {
        if (g_sess == SESS_LOOK) return look_about(g_srows[r].e);
        if (g_sess == SESS_WRENCH) return long_text(WRENCH_ABOUT[g_srows[r].v], SLOT_ABOUT);
        if (g_sess == SESS_DMG) {
            n = str_cat(buf, 0, sizeof buf, "Swing the ");
            n = str_cat(buf, n, sizeof buf, WRENCH_LABELS[g_sel_wrench]);
            n = str_cat(buf, n, sizeof buf, " with the ");
            n = str_cat(buf, n, sizeof buf, WRENCH_LABELS[g_srows[r].v]);
            str_cat(buf, n, sizeof buf, "'s damage.");
        } else if (g_sess == SESS_PROT) {
            n = str_cat(buf, 0, sizeof buf, "Protection: ");
            n = str_cat(buf, n, sizeof buf, g_row_name[r]);
            str_cat(buf, n, sizeof buf, " damage reduction. Next, a helmet.");
        } else if (g_sess == SESS_FEET) {
            str_cat(buf, 0, sizeof buf, g_srows[r].v ? "Foot Items are invisible. They still work." : "Foot Items show when equipped.");
        } else {
            n = str_cat(buf, 0, sizeof buf, "A helmet to wear with the ");
            n = str_cat(buf, n, sizeof buf, is_game(g_sel_look.e) ? ARMOR_NAMES[game_number(g_sel_look.e)] : g_sel_look.e->name);
            str_cat(buf, n, sizeof buf, ". Next, Foot Items.");
        }
        return long_text(buf, SLOT_ABOUT);
    }
    return 0;
}

/* --- each tick ------------------------------------------------------------------------------------- */

static int ship_swap_allowed(void) {
    return g_stations_on && wrench_available() >= 1 &&
           (g_ship_ok || g_cheat_on || challenge_count() > 0 || rd8(D->planets + 9u));
}

static void pad(void* user, int port, uint8_t* report, int size) {
    int play = g_level >= 0 && (int32_t)rd32(A_GAME_MODE) == 0;
    (void)user;
    if (port != 0 || size < 2 || !g_stations_on) return;
    g_x_down = g_sess && g_sess_written && (int32_t)rd32(A_GAME_MODE) == 5 && !(report[1] & PAD_CROSS);
    if (g_x_down) report[1] |= PAD_CROSS; /* the mod's pick: the game's purchase never starts */
    if (g_close_wait > 0 && g_sess && (int32_t)rd32(A_GAME_MODE) == 5) { /* the last pick made: close the menu */
        report[1] &= (uint8_t)~PAD_TRIANGLE;
        g_close_wait--;
    } else if (!g_sess || (int32_t)rd32(A_GAME_MODE) != 5)
        g_close_wait = 0;
    g_tri_down = play && !(report[1] & PAD_TRIANGLE);
    if (g_tri_down && g_near >= 0) report[1] |= PAD_TRIANGLE; /* the station's (no quick select there) */
    g_sq_down = !(report[1] & PAD_SQUARE);
    if (play && g_frame - g_ship_frame <= 3 && ship_swap_allowed() && g_sq_down) report[1] |= PAD_SQUARE; /* no swing */
}

/* In a vendor: 1 while it is the mod's. */
static int stations_vendor_frame(void) {
    if (!g_sess) return 0;
    g_sess_wait = 0;
    if (armor_vendor()) {
        if (!g_sess_written) build_list(); /* the game listed before the mod's hook was in */
        if (g_x_down && !g_x_was && session_row() >= 0 && !g_close_wait) {
            /* the vendor's purchase sound, as its Cross plays it: PlayMobySound(0, 17, the vendor's moby) */
            static const char* const PLAY[3] = {"func_002E5CF8", "func_002E6B30", "func_002E6AC8"};
            typedef int (*play_fn)(int, int, uint32_t);
            play_fn play = (play_fn)g_api->function(PLAY[D - DISCS]);
            uint32_t m = rd32(vendor_at() + 0x28);
            if (play && in_ram(m)) play(0, 17, m);
            logf_(OPENRAC_LOG_INFO, "picked row ", session_row(), "");
            session_pick(session_row());
        }
        session_preview();
    }
    g_x_was = g_x_down;
    return 1;
}

/* In play (not a vendor): the stations; the ship's Square (its vendor opened as the arenas' is). */
static void stations_play_frame(int mode) {
    int press_sq = g_sq_down && !g_sq_was;
    g_sq_was = g_sq_down;
    if (g_sess) {
        if (g_sess_wait > 0 && --g_sess_wait > 0) return; /* asked: waiting for the vendor */
        g_sess = SESS_NONE; /* closed */
        g_sess_written = 0;
    }
    if (!g_stations_on) return;
    if (g_level != g_st_level) {
        g_st_level = g_level;
        g_st_n = 0, g_near = -1, g_st_wait = 30;
    }
    if (mode != 0) {
        g_near = -1;
        return;
    }
    if (g_st_wait > 0 && --g_st_wait == 0) stations_spawn();
    stations_keep();
    if (press_sq && g_frame - g_ship_frame <= 3 && ship_swap_allowed()) {
        request_fn request = (request_fn)level_fn(L_REQUEST);
        g_sel_wrench = wrench_shown();
        g_sess = SESS_WRENCH;
        g_sess_written = 0;
        g_sess_wait = 120;
        if (!request || request(5, 1, 3, 0, 0) != 0) {
            g_sess = SESS_NONE;
            WARN("the wrench menu didn't open");
        }
    }
}

static void stations_load(const openrac_api* api, openrac_mod* mod) {
    g_stations_on = OPENRAC_RAC2_HOOK(api, mod, ArmorVendor_BuildList, build_list, &g_build_original) == OPENRAC_HOOK_OK &&
                    OPENRAC_RAC2_HOOK(api, mod, ArmorVendor_Buy, armor_buy, &g_buy_original) == OPENRAC_HOOK_OK &&
                    OPENRAC_RAC2_HOOK(api, mod, Vendor_Preview, vendor_preview, &g_preview_original) == OPENRAC_HOOK_OK &&
                    api->moby_spawn && api->moby_list;
    if (!g_stations_on) {
        api->log(mod, OPENRAC_LOG_WARN, "this OpenRAC lacks the armor vendor's hook points: Cosmetics Stations "
                                        "and the ship's wrench menu are off (update OpenRAC)");
        return;
    }
    api->on_pad(mod, pad, 0);
    if (!HAS(on_overlay_phases) || api->on_overlay_phases(mod, wrench_icon_draw, 0, OPENRAC_OVERLAY_MENU) != 0)
        api->log(mod, OPENRAC_LOG_WARN, "no overlay in menus here: the ship menu shows no wrench pictures");

}
