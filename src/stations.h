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
/* 3.1.1: the stations are made the frame the level's own vendor is there (in its landing too: no popping in), or this
 * many frames in when it has none; before, 30 frames into play. */
#define STATION_WAIT 30
#define SROWS_MAX 64
#define WRENCH_LENGTH 7.0f /* the preview's wrench, in Ratchet's model units (he is about 9.7 tall) */
#define WRENCH_VIEW 1.615f /* the preview's wrench this many times its own size (2.13.29 1.9, user: nearly twice; 2.13.30
                            * 15% smaller) */
#define FACE_VENDOR 99.0f  /* a place's facing: the level's own vendor's (plus what is over 99) */

enum { SESS_NONE, SESS_LOOK, SESS_SKINS, SESS_DUO, SESS_PROT, SESS_HELM, SESS_FEET, SESS_WRENCH, SESS_DMG, SESS_FINISH, SESS_BUFF };
/* v: protection, helmet or wrench; sub: a looks' skins row (1 UYA Skins, 2 Deadlocked Skins: each opens its list) */
typedef struct { const look_entry* e; int c; int v; int armor; int sub; } srow;
static srow g_srows[SROWS_MAX];
static int g_srow_n, g_sess, g_sess_wait, g_sess_written;
static int g_skin_group; /* the skins' list open: 0 Up Your Arsenal's, 1 Deadlocked's, 2 Slim's Customs packs' */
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
/* Whether a level has a Cosmetics Station (its classes.json reads every look: model_swap.c lean_level). */
static int station_level(int level) {
    int k;
    for (k = 0; k < PLACES_N; k++)
        if (PLACES[k].level == level) return 1;
    return 0;
}

typedef void (*void_hook)(void);
typedef void (*buy_hook)(uint32_t, uint32_t);
typedef int (*notice_fn)(int, int, int);
static void_hook g_build_original, g_preview_original;
static int ship_swap_allowed(void);
static buy_hook g_buy_original;

/* --- the places -------------------------------------------------------------------------------- */

/* --- the stations in the level -------------------------------------------------------------------
 * Each is the game's own Megacorp Vendor (class 11), spawned at its place once play starts. Once it has
 * started, the game no longer runs its update (moby +0x64 cleared): the mod runs it once a tick, from the
 * hero's update, and paints it after (see station_run); its menu is the game's, handed back for it. */

static uint32_t moby_base(void) { return rd32(g_api->relocate_data(D->mobys)); }
static uint32_t moby_addr(int slot) { return moby_base() + 0x100u * (uint32_t)slot; }

static int g_st_level = -2, g_st_wait;
static uint32_t g_st_loads = 0xFFFFFFFFu; /* 3.1.1: the level load (play_status.loads) the stations were made in */
/* 3.1.1: where the stations are there and run: in play (game mode 0) and the level's scenes (2 and 6: a landing,
 * getting in or out of the ship, a cutscene), as the level's own vendors are. */
static int stations_live(uint32_t mode) { return mode == 0 || mode == 2 || mode == 6; }
static int g_st_n, g_st_slot[STATIONS_A_LEVEL];
/* A station's own update (moby +0x64), kept while the mod runs it instead (+0x64 0: the game skips it); 0
 * while the game's runs (starting up, and its menu). */
static uint32_t g_st_update[STATIONS_A_LEVEL];
static int g_near = -1; /* the station whose prompt is up, -1 none */
static int g_sq_down, g_sq_was, g_x_down, g_x_was, g_tri_down, g_tri_was;
static int g_back_down, g_back_was, g_back_held; /* Triangle in the skins' list: back to the looks */
static uint32_t g_ship_frame = 0xFFFFFFF0u; /* the frame the ship's notice was last asked */

static int is_station(uint32_t moby) {
    int k;
    for (k = 0; k < g_st_n; k++)
        if (g_st_slot[k] >= 0 && moby == moby_addr(g_st_slot[k])) return 1;
    return 0;
}
/* Station k's moby, 0 while its slot falls outside game memory. The pause menu has a moby table of its own
 * (select_moby_context(1), 002CA070-pause.c), and a slot of the level's read through it can run past the end of
 * memory: 2.13.40's crash on pausing on Endako (read at 0x2006660). */
static uint32_t station_moby(int k) {
    uint32_t m = moby_addr(g_st_slot[k]);
    return in_ram(m) && in_ram(m + 0xFFu) ? m : 0;
}
/* 3.1.2: each station's pvars, game memory of the mod's own. The game gives a spawned moby 0x80 bytes of them, its
 * slot's block of the pool (CreateMoby), and the vendor's are 0xA0 (MegacorpVendor11Vars: glow +0x90, bit +0x94,
 * hide_when_done +0x98), so a station's last 0x20 were the next slot's first: on Tabora the mining vehicle's marker
 * (class 2456, made as he boards it) found its owner, +0x10, as the station's glow, the vehicle's address taken down
 * 0.1 to -0.1 (0xBDCCCCCD), and read it: the crash entering it (the user, 29 Dec). */
#define STATION_PVARS 0xA0u
static uint32_t g_st_pvars; /* the block for STATIONS_A_LEVEL stations, 16-aligned (the game moves them 16 at a time) */
static uint32_t station_pvars_block(void) {
    static char text[STATIONS_A_LEVEL * STATION_PVARS + 16];
    uint32_t a, k;
    for (k = 0; k < sizeof text - 1; k++) text[k] = (char)('a' + k % 19); /* like no other text of the mod's */
    text[k] = 0;
    a = g_api->guest_text ? (uint32_t)g_api->guest_text(g_mod, text) : 0; /* the same each time, once made */
    return g_st_pvars = a ? (a + 15u) & ~15u : 0;
}
static int station_pvars(uint32_t v) { return g_st_pvars && v >= g_st_pvars && v < g_st_pvars + STATIONS_A_LEVEL * STATION_PVARS; }
static uint32_t station_vars(int k) {
    uint32_t m = station_moby(k), v = m ? rd32(m + 0x68) : 0;
    return in_ram(v) || station_pvars(v) ? v : 0;
}

static int g_beam_done = -1; /* the level the beam's colours were looked for on (beam_find); -1 again as the
                               * stations are made */
#define AV_MAX 4
static float g_av_at[AV_MAX][2]; /* the level's armor vendors (mode 2), across, found as the stations are made */
static int g_av_n, g_beam_busy;  /* busy: a beam was up at the last look (looked at till none is, near or not) */
static void beam_find(void);

/* The level's stations: a placed vendor's pose (its scale), at each place. 0 with none made while the level's own
 * vendor isn't there yet, unless `anyway` (3.1.1). */
static int stations_spawn(int anyway) {
    int i, k, n = list_mobys(), ref = -1;
    openrac_moby pose;
    float face; /* the placed vendor's, kept: moby_spawn runs the game's code, after which the list isn't read */
    g_av_n = 0;
    for (i = 0; i < n; i++) {
        uint32_t v;
        if (g_list[i].oclass != 11 || (g_list[i].flags & OPENRAC_MOBY_DEAD) || is_station(moby_addr(g_list[i].slot))) continue;
        if ((g_list[i].flags & OPENRAC_MOBY_PLACED) && ref < 0) ref = i;
        v = rd32(moby_addr(g_list[i].slot) + 0x68);
        if (g_av_n < AV_MAX && in_ram(v) && in_ram(v + 0x97u) && rd32(v + 0x94) == 2)
            g_av_at[g_av_n][0] = g_list[i].position[0], g_av_at[g_av_n++][1] = g_list[i].position[1];
    }
    if (ref >= 0) pose = g_list[ref];
    else if (!anyway) return 0;
    else {
        for (i = 0; i < (int)(sizeof pose / 4); i++) ((uint32_t*)&pose)[i] = 0;
        pose.scale = 0.06f; /* the placed vendors' */
    }
    face = pose.rotation[2];
    pose.size = sizeof pose;
    g_st_n = 0;
    g_beam_done = -1; /* its colours looked at again */
    if (!station_pvars_block()) {
        WARN("no Cosmetics Stations here: no game memory for them (the mod's text memory is full)");
        return 1;
    }
    for (k = 0; k < PLACES_N && g_st_n < STATIONS_A_LEVEL; k++) {
        if (PLACES[k].level != g_level) continue;
        pose.position[0] = PLACES[k].at[0], pose.position[1] = PLACES[k].at[1], pose.position[2] = PLACES[k].at[2];
        pose.rotation[0] = pose.rotation[1] = 0.0f;
        pose.rotation[2] = PLACES[k].face >= FACE_VENDOR - 1.0f
                               ? face + (PLACES[k].face - FACE_VENDOR)
                               : PLACES[k].face;
        g_st_update[g_st_n] = 0;
        g_st_slot[g_st_n] = g_api->moby_spawn(g_mod, 11, &pose);
        if (g_st_slot[g_st_n] < 0) {
            WARN("a Cosmetics Station could not be made here (this level has no vendor class)");
            continue;
        }
        { /* 3.1.2: its pvars the mod's (before its first update, which makes its logo and points it at them) */
            uint32_t v = g_st_pvars + STATION_PVARS * (uint32_t)g_st_n, i;
            for (i = 0; i < STATION_PVARS; i += 4) wr32(v + i, 0);
            wr32(moby_addr(g_st_slot[g_st_n]) + 0x68, v);
        }
        g_st_n++;
    }
    g_beam_busy = 0;
    if (g_st_n) logf_(OPENRAC_LOG_INFO, "Cosmetics Stations here: ", g_st_n, ""), beam_find(); /* its one search, now */
    return 1;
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
 * 0xAABBGGRR, read as each beam is drawn, by the mode (pvars +0x94) its vendor has then. The stations are drawn in
 * mode 2, so they and the armor vendors share one colour a frame. Until 2.13.39 it was green the whole level, so
 * every armor vendor on a station's planet was green too. Now, from his update (after every vendor's update, before
 * the picture), it is green only in a frame with no armor vendor's beam up: a DrawVendorEffects entry in the draw
 * lists for a class 11 moby of mode 2 that isn't a station, its grow (pvars +0x90) over 0. In a frame with one it
 * is the game's yellow, and the stations' beams are drawn 0 wide (their grow 0 until on_frame puts it back). */
static const uint32_t DRAW_LIST[5][4] = { /* the callback lists: functions, arguments, count, room (v1.01 and PAL; v2.00
                                           * 0x80 lower), in the copy of the program loaded now (relocate_data) */
    {0x1B9E40u, 0x1B9F40u, 0x1B1608u, 64}, {0x1BA040u, 0x1BA140u, 0x1B160Cu, 64}, {0x1BA240u, 0x1BA340u, 0x1B1610u, 64},
    {0x1BA440u, 0x1BA540u, 0x1B1614u, 64}, {0x1B1618u, 0x1B1628u, 0x1B1638u, 4}};
#define BEAM_TABLES 8
#define BEAM_GREEN 0x208010u /* the mockup's green at the yellow's strength (0x80 a full channel) */
#define BEAM_GAME 0x008080u  /* the game's yellow */
static uint32_t g_beam_at[BEAM_TABLES], g_beam_frame = 0xFFFFFFFFu, g_hide_v[STATIONS_A_LEVEL];
static int g_beam_n, g_hide_n;
static float g_hide_g[STATIONS_A_LEVEL];

/* 18 words: alpha 0x10 three times then 0x70 six times in each half, a colour of its own in each, the mode-2 half's
 * the game's yellow or the stations' green (the first half can be Slim's Endgame's). */
static int beam_table(uint32_t a) {
    uint32_t rgb[2] = {rd32(a) & 0xFFFFFFu, rd32(a + 36u) & 0xFFFFFFu};
    int i;
    if (rgb[1] != BEAM_GAME && rgb[1] != BEAM_GREEN) return 0;
    for (i = 0; i < 18; i++)
        if (rd32(a + 4u * (uint32_t)i) != ((i % 9 < 3 ? 0x10000000u : 0x70000000u) | rgb[i >= 9])) return 0;
    return 1;
}
static void beam_find(void) { /* every copy, once a level */
    uint32_t a;
    if (g_beam_done == g_level) return;
    g_beam_done = g_level, g_beam_n = 0;
    for (a = 0x100000u; a < 0x1FFFF00u && g_beam_n < BEAM_TABLES; a += 4)
        if ((rd32(a) >> 24) == 0x10u && beam_table(a)) g_beam_at[g_beam_n++] = a, a += 68;
    if (!g_beam_n) WARN("Cosmetics Stations: the beam's colours weren't found here (it keeps its own)");
}
static void beam_colour(uint32_t rgb) { /* the mode-2 half of every copy still holding the table */
    int k, i;
    for (k = 0; k < g_beam_n; k++)
        if ((rd32(g_beam_at[k] + 36u) & 0xFFFFFFu) != rgb && beam_table(g_beam_at[k]))
            for (i = 9; i < 18; i++)
                wr32(g_beam_at[k] + 4u * (uint32_t)i, (rd32(g_beam_at[k] + 4u * (uint32_t)i) & 0xFF000000u) | rgb);
}
static int armor_beam_up(void) {
    uint32_t lower = D == &DISCS[1] ? 0x80u : 0u, args, cnt, n, f, m, v;
    int j;
    for (j = 0; j < 5; j++) {
        args = g_api->relocate_data(DRAW_LIST[j][1] - lower), cnt = g_api->relocate_data(DRAW_LIST[j][2] - lower);
        if (!in_ram(args) || !in_ram(cnt) || (n = rd32(cnt)) > DRAW_LIST[j][3]) continue;
        for (f = 0; f < n; f++) {
            m = rd32(args + 4u * f);
            if (!in_ram(m) || !in_ram(m + 0xFFu) || (int16_t)rd16(m + 0xAA) != 11 || is_station(m)) continue;
            v = rd32(m + 0x68);
            if (in_ram(v) && in_ram(v + 0x97u) && rd32(v + 0x94) == 2 && rdf(v + 0x90) > 0.0f) return 1;
        }
    }
    return 0;
}
/* Ratchet within 20 across of a station or an armor vendor: a vendor's beam grows from 16 and goes from 18
 * (megacorp_vendor_update), so past 20 of them all there is none of theirs to colour. Not known where he is: near. */
#define BEAM_NEAR 20.0f
static int beam_close(float x, float y, const float* at) {
    return (x - at[0]) * (x - at[0]) + (y - at[1]) * (y - at[1]) <= BEAM_NEAR * BEAM_NEAR;
}
static int beams_near(void) {
    float at[3], face;
    uint32_t m;
    int k;
    if (!hero_pose(at, &face)) return 1;
    for (k = 0; k < g_st_n; k++)
        if ((m = station_moby(k)) && beam_close(rdf(m + 0x10), rdf(m + 0x14), at)) return 1;
    for (k = 0; k < g_av_n; k++)
        if (beam_close(g_av_at[k][0], g_av_at[k][1], at)) return 1;
    return 0;
}
/* From his update, each frame he is near one, or a beam was up at the last look (one fading as he runs off): the
 * colour, and the stations' beams left out with an armor vendor's up. */
static void stations_beams(void) {
    uint32_t v;
    int k, up, shown = 0;
    if (!g_beam_busy && !beams_near()) return;
    beam_find();
    if (!g_beam_n) return;
    up = armor_beam_up();
    beam_colour(up ? BEAM_GAME : BEAM_GREEN);
    g_beam_frame = g_frame;
    for (k = 0; k < g_st_n; k++) {
        uint32_t m = station_moby(k);
        if (!m || rd16(m + 0xAA) != 11 || !(v = station_vars(k)) || !(rdf(v + 0x90) > 0.0f)) continue;
        shown = 1;
        if (up && g_hide_n < STATIONS_A_LEVEL) g_hide_v[g_hide_n] = v, g_hide_g[g_hide_n++] = rdf(v + 0x90), wrf(v + 0x90, 0.0f);
    }
    g_beam_busy = up || shown;
}
/* on_frame, first (after the picture): the stations' grow back. In play (game mode 0), in a frame his update didn't
 * run (no station's beam drawn by the mod), near one, an armor vendor's beam in the lists still turns it yellow for
 * the next. */
static void stations_beam_after(void) {
    int k, lv;
    for (k = 0; k < g_hide_n; k++)
        if ((in_ram(g_hide_v[k] + 0x93u) || station_pvars(g_hide_v[k])) && rdf(g_hide_v[k] + 0x90) == 0.0f)
            wrf(g_hide_v[k] + 0x90, g_hide_g[k]);
    g_hide_n = 0;
    if (g_beam_frame == g_frame - 1u || !g_beam_n || !A_GAME_MODE || !stations_live(rd32(A_GAME_MODE))) return;
    if ((lv = level_now()) < 0 || g_beam_done != lv) return;
    if ((g_beam_busy || beams_near()) && armor_beam_up()) beam_colour(BEAM_GAME);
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
        uint32_t m = station_moby(k), v;
        int s;
        if (!m || !g_st_update[k] || g_sess || rd16(m + 0xAA) != 11 || !(v = station_vars(k))) continue;
        s = rd8(m + 0x20);
        if (s >= 1 && s <= 2) station_run(m, v, g_st_update[k], s);
    }
}

/* 2.1.26: from the hero's whole update (Hero_Update): Hero_ApproachSpeed is called only while he is on
 * the ground, so the stations' beams went in a jump (the user, 13 Dec). The same place in the tick. */
static openrac_rac2_Hero_Update g_speed_original;
static void space_flames_tick(void); /* customs.h */

/* His foot pieces (model_swap.c g_feet_armor): the game's armor number reads 4 (none made, as with
 * Carbonox) or 3 (made, also with Carbonox) for his update only, and is the game's own again before
 * anything else runs: saves, vendors and menus only ever see the game's. With 4 the game deletes his helmet
 * piece too: when a helmet goes on it (g_piece_wanted), his update doesn't see it, and helmet_kept puts it back. */
static void approach_speed(void) {
    int was = armor_live(), set = g_feet_armor && rd8(A_HERO_CHAR) == 0 && was >= 0 && was <= 4 ? g_feet_armor : was;
    /* his update reads 4 (ours, or Carbonox owned): his helmet piece kept from it when a helmet goes on it */
    int keep = set == 4 && g_piece_wanted && g_armor_real < 0 && rd8(A_HERO_CHAR) == 0, i;
    uint32_t rec[20], req = 0;
    if (keep) {
        for (i = 0; i < 20; i++) rec[i] = rd32(HERO_STATE + 0x12C0u + 4u * (uint32_t)i); /* its slot's record */
        req = rd32(HERO_STATE + 0x22D0u);
        wr32(HERO_STATE + 0x12C0u, 0);
    }
    if (set != was && g_armor_real < 0) { /* (not inside a call of its own: the death's frames) */
        g_armor_real = was;
        wr16(A_ARMOR, (uint16_t)set);
        g_speed_original();
        wr16(A_ARMOR, (uint16_t)was);
        g_armor_real = -1;
    } else
        g_speed_original();
    if (keep) helmet_kept(rec, req);
    space_flames_tick(); /* the space fights' engine flames (the mobys' updates, before his, register them) */
    if (g_st_n && A_GAME_MODE && stations_live(rd32(A_GAME_MODE))) {
        stations_run();
        stations_beams(); /* 2.13.39: armor vendors' beams never green (where the stations run) */
    }
}

static void stations_keep(void) {
    int k, s, press = g_tri_down && !g_tri_was, playing = 1, scene = 0;
    float at[3], face;
    g_tri_was = g_tri_down;
    g_near = -1;
    { /* paused, a dialog: the stations wait, as the game's vendors do */
        openrac_play_status ps;
        ps.size = sizeof ps;
        if (g_api->play_status(&ps) == OPENRAC_HOOK_OK && ps.phase != OPENRAC_PLAY_PLAYING)
            playing = 0, scene = ps.phase == OPENRAC_PLAY_SCENE; /* 3.1.1: a scene: they run, no prompt */
    }
    for (k = 0; k < g_st_n; k++) {
        uint32_t m = station_moby(k), v, u;
        float dx = 0, dy = 0, dz = 0;
        int here = 0;
        if (!m) continue; /* its slot outside game memory (never in play so far): this frame left out */
        if (rd16(m + 0xAA) != 11) { /* the level's mobys were made again (a death): the stations too */
            g_st_n = 0;
            g_st_wait = STATION_WAIT;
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
            } else if (playing || scene) {
                stations_run(); /* if the hero's update didn't this tick (no hook point, or a state of his
                                 * without it): after the tick, the beam left out this once */
                if (!playing) continue;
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
        if (s == 2 && here && playing && !g_sess) {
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
        if (code && (playing || scene)) {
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
static int g_sel_finish, g_sel_dmg = -1, g_sel_buff; /* 2.12.0: the wrench menu's picks before it closes */
static void rewards_read(void); /* rewards.h */
static uint32_t reward_material(int finish);
static uint32_t reward_rgb(int finish);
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
/* A look's name: a game armor's the game's, unless a Slim's Customs pack replaced it (2.13.34). */
static const char* look_title(const look_entry* e) {
    return is_game(e) && !e->name[0] ? ARMOR_NAMES[game_number(e)] : e->name;
}
static int import_owned(const look_entry* l) { return colours_ok() && is_import(l) && !locked(l); }

/* A helmet the save may wear: the Commando Helmet; an armor's own (and its colours) once that armor is owned. */
static int helmet_owned(int k) {
    static const char* const OF[5][2] = {{"carbonox", "gc4"}, {"infernox", "uya4"}, {"magnaplate", "uya1"},
                                         {"adamantine", "uya2"}, {"aegis", "uya3"}};
    const char* key = g_helmet_keys[k];
    int i, n;
    if (k == 0) return 1;
    if (key[0] == 'd' && key[1] == 'l') return dl_owned(key[2] - '0'); /* Deadlocked's (and its Duo's) */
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
    int h, k, draw;
    if (!colours_ok() || !e->id[0]) {
        *game_helmet = -1; /* the game's own preview, as it is */
        return game_number(e);
    }
    if (helmet == 0xFF) helmet = default_menu(e, c);
    h = helmet_for(e, helmet, c);
    draw = look_with(e, h, c, &k, 1);
    /* the Commando Helmet is the game's own piece; any other or none hides it (a helmet apart is drawn on it:
     * session_preview shows the piece again) */
    *game_helmet = h == 0;
    return k >= 0 ? draw : draw_of(e, h == 0 ? NONE_AT : h, c);
}
/* The helmet a row draws apart, on the preview's helmet piece (-1 none). */
static int row_apart(const look_entry* e, int c, int helmet) {
    if (!colours_ok() || !e->id[0]) return -1;
    if (helmet == 0xFF) helmet = default_menu(e, c);
    return helmet_apart(e, helmet_for(e, helmet, c), c, 1);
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
    if (g_slot_numbers && cls > 0 && n + 15 <= (int)sizeof g_row_name[r]) { /* " (", the number, ")": room left */
        n = str_cat(g_row_name[r], n, 56, " (");
        n = put_dec(g_row_name[r], n, (int)sizeof g_row_name[r], 6000 + cls);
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
    g_srows[g_srow_n].sub = 0;
    g_srows[g_srow_n].armor = row_armor(e, c, 0xFF);
    cls = row_draw(e, c, 0xFF, &gh);
    name_row(g_srow_n, look_title(e), 0, cls > 8 ? cls : 0);
    if (c) { /* a colour: "Carbonox Crimson" */
        char base[56];
        int n = str_cat(base, 0, 56, look_title(e));
        n = str_cat(base, n, 56, " ");
        str_cat(base, n, 56, e->cname[c]);
        name_row(g_srow_n, base, 0, cls > 8 ? cls : 0);
    }
    g_srow_n++;
}
/* A look's versions: its colours (Import Looks' recolours), Deadlocked's Duo, a Deadlocked skin's blue. */
static const look_entry* look_twin(const look_entry* e);
static int has_versions(const look_entry* e) {
    int c;
    for (c = 1; colours_ok() && c < e->colours && c < MAX_COLOURS; c++)
        if (e->cwhole[c]) return 1;
    return look_twin(e) != 0;
}
static void add_look_colours(const look_entry* e) {
    int c;
    add_look(e, 0);
    for (c = 1; colours_ok() && c < e->colours && c < MAX_COLOURS; c++)
        if (e->cwhole[c]) add_look(e, c);
}

/* The skins: Import Looks' looks that aren't armors, in two lists of their own (2.11.0, the user's): UYA Skins (Up
 * Your Arsenal's, and its multiplayer skins) and Deadlocked Skins (its multiplayer skins). A Deadlocked skin's blue
 * is picked after its red. */
static const char* const SKIN_GROUPS[3] = {"UYA Skins", "Deadlocked Skins", "Custom Looks"};
/* 3.0.0 (the user's): where OpenRAC's look limit stays (LOOK_LIMIT_LIFTS unset: Android, ARM Linux, Mac, on an OpenRAC from
 * before 27 Dec 2026, which doesn't draw looks past 8 itself), the looks end on a row that says so in place of the imported
 * looks' (sub 4, More Looks: it picks nothing). */
#ifdef __ANDROID__
#define LOOKS_OFF_ON "Android"
#else
#define LOOKS_OFF_ON "this device"
#endif
#define LOOKS_OFF "This OpenRAC can't draw more Ratchet looks on " LOOKS_OFF_ON ". Update OpenRAC to use them." /* 3.1.0 */
static int is_md(const look_entry* l) { return l->id[0] == 'm' && l->id[1] == 'd'; }
/* Deadlocked's skins: its multiplayer ones (md) and Ninja Ratchet (dn16, 2.12.0: only its armor file has it). */
static int is_dl_skin(const look_entry* l) { return is_md(l) || (l->id[0] == 'd' && l->id[1] == 'n'); }
/* A skin's list: Up Your Arsenal's (0), Deadlocked's (1), the new looks of Slim's Customs packs (2, pk<slot>: 2.13.34;
 * a pack's look in place of another stays in that one's list). */
static int skin_group(const look_entry* l) { return is_dl_skin(l) ? 1 : l->id[0] == 'p' && l->id[1] == 'k' ? 2 : 0; }
static int skin_listed(const look_entry* l) {
    return is_import(l) && !is_dl(l) && tier_of_look(l) < 0 && !(is_md(l) && l->id[6]) && import_owned(l);
}
static int name_before(const char* a, const char* b) {
    while (*a && *a == *b) a++, b++;
    return (unsigned char)*a < (unsigned char)*b;
}
static void rows_skins(void) { /* UYA's as the catalogue lists them; Deadlocked's by name */
    static char done[MAX_LOOKS];
    int k, best;
    g_srow_n = 0;
    for (k = 0; k < g_look_count; k++) done[k] = 0;
    for (;;) {
        for (best = -1, k = 0; k < g_look_count; k++)
            if (!done[k] && skin_listed(&g_looks[k]) && skin_group(&g_looks[k]) == g_skin_group &&
                (best < 0 || (g_skin_group && name_before(g_looks[k].name, g_looks[best].name)))) best = k;
        if (best < 0) return;
        done[best] = 1;
        add_look(&g_looks[best], 0);
    }
}

/* Every look owned, in tier order (the game's armors and the imported suits), Deadlocked's armors, then a row that
 * opens each list of skins there are (previewing the one worn, else its first). */
static void rows_looks(void) {
    int p, k, g, first, worn;
    g_srow_n = 0;
    for (p = 0; p < PROG_COUNT; p++) {
        if (PROG[p].game >= 0) {
            if (game_look_owned(PROG[p].game)) add_look(game_entry(PROG[p].game), 0);
        } else {
            const look_entry* l = look_id(PROG[p].id);
            if (l && import_owned(l)) add_look(l, 0);
        }
    }
    for (k = 0; k < g_look_count; k++) /* Deadlocked's armors (their Duos: picked after) */
        if (is_dl(&g_looks[k]) && !g_looks[k].id[3] && import_owned(&g_looks[k])) add_look(&g_looks[k], 0);
    for (g = 0; g < 3; g++) {
        for (first = worn = -1, k = 0; k < g_look_count; k++)
            if (skin_listed(&g_looks[k]) && skin_group(&g_looks[k]) == g) {
                if (g_looks[k].slot == g_style) worn = k;
                if (first < 0 || (g && name_before(g_looks[k].name, g_looks[first].name))) first = k;
            }
        if (worn >= 0) first = worn;
        if (first >= 0 && g_srow_n < SROWS_MAX) {
            add_look(&g_looks[first], 0);
            g_srows[g_srow_n - 1].sub = g + 1;
            name_row(g_srow_n - 1, SKIN_GROUPS[g], 0, 0);
        }
    }
#ifndef LOOK_LIMIT_LIFTS
    if (!g_limit_lifted && g_srow_n > 0 && g_srow_n < SROWS_MAX) { /* More Looks (3.1.0: an OpenRAC older than 27 Dec's) */
        g_srows[g_srow_n] = g_srows[g_srow_n - 1];
        g_srows[g_srow_n].sub = 4;
        name_row(g_srow_n++, "More Looks", 0, 0);
    }
#endif
}
/* The looks' row that opens the skins' list `g`, or the last. */
static int skins_row(int g) {
    int k;
    for (k = 0; k < g_srow_n && g_srows[k].sub != g + 1; k++) {}
    return k < g_srow_n ? k : g_srow_n - 1;
}

/* A look's other version: a Deadlocked armor's Duo (its co-op colours), a Deadlocked skin's blue; 0 none. */
static const look_entry* look_twin(const look_entry* e) {
    char id[8] = {'d', 'l', e->id[2], 'd', 0};
    int n;
    if (is_md(e) && !e->id[6]) {
        for (n = 0; n < 6; n++) id[n] = e->id[n];
        id[6] = 'b', id[7] = 0;
        return look_id(id);
    }
    return is_dl(e) ? look_id(id) : 0;
}
/* A look with versions picked: the look as it is, its colours, its Duo or blue (a Deadlocked skin's: Red, Blue). */
static void rows_duo(void) {
    const look_entry* d = look_twin(g_sel_look.e);
    int gh, cls;
    g_srow_n = 0;
    add_look_colours(g_sel_look.e);
    if (d) add_look(d, 0);
    if (d && is_md(d)) {
        cls = row_draw(g_srows[0].e, 0, 0xFF, &gh);
        name_row(0, g_srows[0].e->name, "Red", cls > 8 ? cls : 0);
        cls = row_draw(d, 0, 0xFF, &gh);
        name_row(g_srow_n - 1, g_srows[0].e->name, "Blue", cls > 8 ? cls : 0);
    }
}

static void rows_prot(void) {
    int n = protect_list(), k, pct;
    char d[16];
    g_srow_n = 0;
    for (k = 0; k < n && k < SROWS_MAX; k++) {
        g_srows[k] = g_sel_look;
        g_srows[k].v = g_prot_vals[k];
        pct = put_dec(d, 0, (int)sizeof d, (int)((1.0f - taken_of(g_prot_vals[k])) * 100.0f + 0.5f));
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
        if (g_sel_look.e->nohats && h != NONE_AT && g_helmet_kind[h] == 'o') continue; /* 2.12.0: it would float */
        /* a helmet made with this look, drawn apart, or the one it wears itself (the look as it is) */
        if (h != NONE_AT && h != 0 && h != own_helmet(g_sel_look.e, g_sel_look.c) &&
            !(g_sel_look.c ? g_sel_look.e->ccombo[g_sel_look.c][h] : g_sel_look.e->combo[h]) &&
            helmet_apart(g_sel_look.e, h, g_sel_look.c, 0) < 0) continue;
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

/* 2.12.0: the wrench's finish (after the wrench) and its buff (last): the ones this save has (rewards.h). */
static const char* const FINISH_LABELS[3] = {"Standard", "Gold", "Platinum"};
static const char* const BUFF_LABELS[3] = {"None", "Gold", "Platinum"};
static void rows_reward(const char* const* labels) {
    int v;
    g_srow_n = 0;
    for (v = 0; v < 3; v++) {
        if ((v == 1 && !g_wgold) || (v == 2 && !g_wplat)) continue;
        g_srows[g_srow_n].e = 0;
        g_srows[g_srow_n].c = 0;
        g_srows[g_srow_n].v = v;
        g_srows[g_srow_n].armor = 4;
        g_srows[g_srow_n].sub = 0;
        name_row(g_srow_n, labels[v], 0, 0);
        g_srow_n++;
    }
}
static int row_of_value(int v) {
    int r;
    for (r = 0; r < g_srow_n && g_srows[r].v != v; r++) {}
    return r < g_srow_n ? r : 0;
}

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
    else if (kind == SESS_SKINS) rows_skins();
    else if (kind == SESS_DUO) rows_duo();
    else if (kind == SESS_PROT) rows_prot();
    else if (kind == SESS_HELM) rows_helm();
    else if (kind == SESS_FEET) rows_feet();
    else if (kind == SESS_FINISH) rows_reward(FINISH_LABELS);
    else if (kind == SESS_BUFF) rows_reward(BUFF_LABELS);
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
/* A picture's colour (0xRRGGBBAA) in a finish: Gold, its lightness in the Gold Devastator's gold; Platinum, grey and
 * lighter. */
static uint32_t finish_colour(uint32_t c, int f) {
    uint32_t r = c >> 24, g = c >> 16 & 255, b = c >> 8 & 255, l = (r * 3 + g * 6 + b) / 10;
    if (f == 1) r = l * 0xD9 / 160, g = l * 0xA1 / 160, b = l * 0x22 / 160;
    else if (f == 2) r = g = b = 60 + l * 3 / 4;
    else return c;
    r = r > 255 ? 255 : r, g = g > 255 ? 255 : g, b = b > 255 ? 255 : b;
    return r << 24 | g << 16 | b << 8 | (c & 255);
}

/* 2.12.0: the wrench itself in the preview window, where the port can (interface 1.33, with its finish 1.34): the
 * picture's figure (class 0, Ratchet, and his look's class) drawn in the menus as the wrench's model (Import Looks
 * copies the levels' three: catalogue wrench|n|path), upright, its middle at his, at its own size beside him; the
 * figure's other pieces hidden. The pictures above stay for a catalogue without the models (Import Looks not run). */
static int g_wm_model[3] = {-1, -1, -1}, g_wm_on, g_wm_cls[2];
static uint32_t g_wm_loads = 0xFFFFFFFFu;
static void wrench_model_off(void) {
    openrac_moby_model m;
    int i;
    if (!g_wm_on) return;
    m.size = sizeof m, m.flags = 0, m.model = -1;
    for (i = 0; i < 16; i++) m.matrix[i] = i % 5 == 0 ? 1.0f : 0.0f;
    for (i = 0; i < 2; i++) {
        g_api->moby_model_class(g_mod, g_wm_cls[i], OPENRAC_MODEL_MENU, &m);
        g_api->moby_material_class(g_mod, g_wm_cls[i], OPENRAC_MODEL_MENU, 0, 0xFFFFFFu);
    }
    g_wm_on = 0;
}
static int wrench_model_show(int v, int finish) {
    openrac_moby_model m;
    openrac_play_status ps;
    const float s = 0.2083333f / 0.1458333f * WRENCH_VIEW; /* the wrench's class scale over his, enlarged */
    uint32_t vend = vendor_at(), objects = rd32(vend + 0x2C), o;
    int count = (int32_t)rd32(vend + 0x34), i, ok = 0;
    if (v < 0 || v > 2 || !g_wrench_glb[v][0]) return 0;
    ps.size = sizeof ps;
    if (g_api->play_status(&ps) != OPENRAC_HOOK_OK) return 0;
    if (ps.loads != g_wm_loads) g_wm_loads = ps.loads, g_wm_model[0] = g_wm_model[1] = g_wm_model[2] = -1;
    if (g_wm_model[v] < 0) g_wm_model[v] = g_api->model_create(g_mod, g_wrench_glb[v]);
    if (g_wm_model[v] < 0) return 0;
    /* its length (x) up, its hook's side (y) as it is, its flat face (z) toward the camera (his front, x); its
     * middle (0.9, -0.7, -0.2 of its model) at his chest (0, 0, 3.6 of his), so it grows about that point */
    m.size = sizeof m, m.flags = 0, m.model = g_wm_model[v];
    for (i = 0; i < 16; i++) m.matrix[i] = 0.0f;
    m.matrix[2] = s, m.matrix[5] = s, m.matrix[8] = -s, m.matrix[15] = 1.0f;
    m.matrix[12] = -0.2f * s, m.matrix[13] = 0.7f * s, m.matrix[14] = 3.6f - 0.9f * s;
    g_wm_cls[0] = 0, g_wm_cls[1] = 6000 + (int)(rd32(A_LOOK) & 0xFFu);
    for (i = 0; i < 2; i++) {
        ok |= g_api->moby_model_class(g_mod, g_wm_cls[i], OPENRAC_MODEL_MENU, &m) == OPENRAC_HOOK_OK;
        g_api->moby_material_class(g_mod, g_wm_cls[i], OPENRAC_MODEL_MENU, finish ? reward_material(finish) : 0,
                                   finish ? reward_rgb(finish) : 0xFFFFFFu);
    }
    if (!ok) return 0;
    for (i = 0; in_ram(objects) && i < count && i < 8; i++) { /* his helmet, boots: hidden */
        o = objects + 0x100u * (uint32_t)i;
        if (rd16(o + 0xAA) != 0 && !(rd16(o + 0x34) & 1)) wr16(o + 0x34, (uint16_t)(rd16(o + 0x34) | 1));
    }
    if (!g_wm_on) LOG("ship: the wrench's model drawn in the menu's picture");
    g_wm_on = 1;
    return 1;
}

static void wrench_icon_draw(void* user, const openrac_overlay* o) {
    static const uint8_t* const DATA[3] = {WICON_8000, WICON_10000, WICON_12000};
    static const uint32_t* const PAL[3] = {WICON_PAL_8000, WICON_PAL_10000, WICON_PAL_12000};
    static const int W[3] = {WICON_W_8000, WICON_W_10000, WICON_W_12000};
    const uint8_t* p;
    int r, v, y, n, f;
    float sy = 200.0f / 180.0f, sx = sy * 512.0f * 3.0f / (448.0f * 4.0f), x0, y0; /* a unit across is 7/6 of one down */
    (void)user;
    if (g_sess < SESS_WRENCH || g_level < 0 || (int32_t)rd32(A_GAME_MODE) != 5 || (r = session_row()) < 0 || g_wm_on) return;
    v = g_sess == SESS_WRENCH ? g_srows[r].v : g_sel_wrench;
    f = g_sess == SESS_FINISH ? g_srows[r].v : g_sess == SESS_WRENCH ? 0 : g_sel_finish;
    if (v < 0 || v > 2) return;
    x0 = 405.0f - (float)W[v] * sx * 0.5f, y0 = 232.0f - 100.0f;
    for (p = DATA[v], y = 0; y < 180; y++)
        for (n = *p++; n > 0; n--, p += 3)
            o->rect(o->context, x0 + (float)p[0] * sx, y0 + (float)y * sy, (float)p[1] * sx + 0.05f, sy + 0.05f,
                    finish_colour(PAL[v][p[2]], f));
}

/* The preview of the row under the cursor: the look word (the game made the objects with the row's armor,
 * hiding its helmet piece or not); the wrench menu shows no objects (count 0): its picture is drawn by the
 * overlay (wrench_icon_draw). */
static void session_preview(void) {
    uint32_t v = vendor_at();
    int r = session_row(), draw, gh, helmet, k;
    if (r < 0) return;
    if (g_sess >= SESS_WRENCH) {
        int w = g_sess == SESS_WRENCH ? g_srows[r].v : g_sel_wrench;
        int f = g_sess == SESS_FINISH ? g_srows[r].v : g_sess == SESS_WRENCH ? 0 : g_sel_finish;
        if (!wrench_model_show(w, f)) {
            wrench_model_off();
            if ((int32_t)rd32(v + 0x34) != 0) wr32(v + 0x34, 0); /* no objects: the picture over it */
        }
        return;
    }
    helmet = g_sess == SESS_HELM ? g_srows[r].v : g_sess == SESS_PROT || g_sess == SESS_FEET ? g_sel_helmet : 0xFF;
    draw = row_draw(g_srows[r].e, g_srows[r].c, helmet, &gh);
    if (gh == 0 && look_bare(g_srows[r].e)) { /* armor 4 (row_armor): no boots made, as in play its twin */
        int twin = boot_twin(draw);
        if (twin) draw = twin;
    }
    if (draw > 8 && !g_draw_ready) draw = game_number(g_srows[r].e);
    if ((int32_t)rd32(A_LOOK) != draw) wr32(A_LOOK, (uint32_t)draw);
    k = row_apart(g_srows[r].e, g_srows[r].c, helmet); /* the picture's helmet piece drawn as its helmet */
    preview_piece(k >= 0 ? 0 : -1, k >= 0 ? 6000 + g_helmet_slot[k] : 1290);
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
    if (g_sess == SESS_LOOK && g_srows[r].sub) { /* that skins' own list, on the one previewed */
        const look_entry* shown = g_srows[r].e;
        g_skin_group = g_srows[r].sub - 1;
        rows_for(SESS_SKINS);
        for (k = 0; k < g_srow_n && g_srows[k].e != shown; k++) {}
        refresh_preview(k < g_srow_n ? k : 0);
        return;
    }
    if (g_sess == SESS_LOOK || g_sess == SESS_SKINS || g_sess == SESS_DUO) {
        g_sel_look = g_srows[r];
        if (g_sess != SESS_DUO && has_versions(g_sel_look.e)) { /* its versions first, then Protection */
            rows_for(SESS_DUO);
            refresh_preview(0);
            return;
        }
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
    } else if (g_sess >= SESS_WRENCH) { /* the wrench, its finish, its damage, its buff; the menu closes after */
        static const int NEXT[4] = {SESS_FINISH, SESS_BUFF, SESS_DMG, SESS_NONE}; /* by g_sess - SESS_WRENCH */
        int s = g_sess, v = g_srows[r].v;
        if (s == SESS_WRENCH) g_sel_wrench = v, g_sel_dmg = -1;
        else if (s == SESS_FINISH) g_sel_finish = v;
        else if (s == SESS_DMG) g_sel_dmg = v;
        else g_sel_buff = v;
        while ((s = NEXT[s - SESS_WRENCH]) != SESS_NONE) {
            rows_for(s);
            if (g_srow_n > 1) {
                refresh_preview(s == SESS_DMG ? wrench_damage_shown() : row_of_value(s == SESS_FINISH ? g_sel_finish : g_sel_buff));
                return;
            }
        }
        wrench_choose(g_sel_wrench);
        if (g_sel_dmg >= 0) wrench_damage_choose(g_sel_dmg);
        g_wfinish = g_sel_finish, g_wbuff = g_sel_buff;
        logf_(OPENRAC_LOG_INFO, "ship: Omniwrench chosen, finish ", g_wfinish, g_wbuff ? " (0 Standard, 1 Gold, 2 Platinum), buffed" : " (0 Standard, 1 Gold, 2 Platinum)");
        g_close_wait = 2; /* the menu closes: back to play */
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
    customs_preview_before();
    g_preview_original();
    customs_preview_after();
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
    if (is_game(e)) return p > 0 ? about_text(p) : (uint32_t)g_text_original(D->text_about + game_number(e)); /* its
                                                                     * percentage the tier's (a pack's, Rebalanced's) */
    if (p > 0 && PROG[p].about) return import_about(p);
    if (e->pack && p <= 0) return long_text("A look made in Slim's Customs, brought in by Import Looks. A look only: it adds no protection.", SLOT_ABOUT);
    if (is_dl(e)) return long_text("An armor from Ratchet: Deadlocked, brought in by Import Looks. A look only: it adds no protection. Next, its colours.", SLOT_ABOUT);
    if (is_md(e)) return long_text("A multiplayer skin from Ratchet: Deadlocked, brought in by Import Looks. A look only: it adds no protection. Next, its team colour.", SLOT_ABOUT);
    if (is_dl_skin(e)) return long_text("A skin from Ratchet: Deadlocked, brought in by Import Looks, with its own head. A look only: it adds no protection.", SLOT_ABOUT);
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
                      "; needs the ship repaired on Tabora)");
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
    if (id == D->exit_prompt) return slot_text(SLOT_NAME, g_sess == SESS_SKINS ? "\x10 Select   \x12 Back" : "\x10 Select   \x12 Exit", 0);
    if (id == D->buy_prompt) return slot_text(SLOT_NAME, "\x10 Select", 0);
    a = g_srows[r].armor; /* 1-4: its name and description ids */
    if (id == D->name_first + a - 1 || id == D->name_none || id == D->text_none) return slot_text(SLOT_NAME, g_row_name[r], 0);
    if (id == D->text_about + a) {
        if (g_sess == SESS_LOOK && g_srows[r].sub) {
            static const char* const ABOUT[4] = {
                "UYA Skins: characters and outfits from Ratchet & Clank: Up Your Arsenal and its multiplayer, brought in by Import Looks. Looks only: they add no protection.",
                "Deadlocked Skins: Ratchet: Deadlocked's skins, brought in by Import Looks. Looks only: they add no protection.",
                "Custom Looks: looks made in Slim's Customs, brought in by Import Looks. Looks only: they add no protection.",
                LOOKS_OFF};
            return long_text(ABOUT[(g_srows[r].sub - 1) & 3], SLOT_ABOUT);
        }
        if (g_sess == SESS_LOOK || g_sess == SESS_SKINS) return look_about(g_srows[r].e);
        if (g_sess == SESS_DUO && is_md(g_srows[r].e)) {
            n = str_cat(buf, 0, sizeof buf, "The ");
            n = str_cat(buf, n, sizeof buf, g_sel_look.e->name);
            n = str_cat(buf, n, sizeof buf, g_srows[r].e->id[6] ? " in the blue team's colours." : " in the red team's colours.");
            str_cat(buf, n, sizeof buf, " Next, protection.");
            return long_text(buf, SLOT_ABOUT);
        }
        if (g_sess == SESS_DUO && !is_dl(g_srows[r].e)) {
            n = str_cat(buf, 0, sizeof buf, g_srows[r].c ? "The " : "The standard ");
            n = str_cat(buf, n, sizeof buf, g_row_name[r]);
            str_cat(buf, n, sizeof buf, ". Next, protection.");
            return long_text(buf, SLOT_ABOUT);
        }
        if (g_sess == SESS_DUO) {
            n = str_cat(buf, 0, sizeof buf, "The ");
            n = str_cat(buf, n, sizeof buf, g_sel_look.e->name);
            n = str_cat(buf, n, sizeof buf, g_srows[r].e->id[3] ? " in Deadlocked's co-op colours, as Player 2 wears it."
                                                                : " as Ratchet wears it in Deadlocked's story.");
            str_cat(buf, n, sizeof buf, " Next, protection.");
            return long_text(buf, SLOT_ABOUT);
        }
        if (g_sess == SESS_WRENCH) return long_text(WRENCH_ABOUT[g_srows[r].v], SLOT_ABOUT);
        if (g_sess == SESS_FINISH) {
            static const char* const ABOUT[3] = {
                " as it comes. Next, its damage.",
                " in gold: Slim's Endgame's reward for finishing a first playthrough in Hardcore Mode. Next, its damage.",
                " in platinum: Slim's Endgame's reward for finishing a first playthrough in Hardcore Mode without dying. Next, its damage."};
            n = str_cat(buf, 0, sizeof buf, "The ");
            n = str_cat(buf, n, sizeof buf, WRENCH_LABELS[g_sel_wrench]);
            str_cat(buf, n, sizeof buf, ABOUT[g_srows[r].v]);
            return long_text(buf, SLOT_ABOUT);
        }
        if (g_sess == SESS_BUFF) {
            static const char* const ABOUT[3] = {"No buff: the wrench's damage as chosen.",
                                                 "Gold buff: twice the wrench's damage.",
                                                 "Platinum buff: four times the wrench's damage."};
            return long_text(ABOUT[g_srows[r].v], SLOT_ABOUT);
        }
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
            n = str_cat(buf, n, sizeof buf, look_title(g_sel_look.e));
            str_cat(buf, n, sizeof buf, ". Next, Foot Items.");
        }
        return long_text(buf, SLOT_ABOUT);
    }
    return 0;
}

/* --- each tick ------------------------------------------------------------------------------------- */

static int ship_swap_allowed(void) {
    return wrench_available() >= 1 &&
           (g_ship_ok || g_cheat_on || challenge_count() > 0 || rd8(D->planets + 9u));
}

static void shine_pad(uint8_t* report);
static void pad(void* user, int port, uint8_t* report, int size) {
    int play = g_level >= 0 && (int32_t)rd32(A_GAME_MODE) == 0;
    (void)user;
    if (port == 0 && size >= 2) shine_pad(report);
    if (port != 0 || size < 2) return;
    g_x_down = g_sess && g_sess_written && (int32_t)rd32(A_GAME_MODE) == 5 && !(report[1] & PAD_CROSS);
    if (g_x_down) report[1] |= PAD_CROSS; /* the mod's pick: the game's purchase never starts */
    /* 2.7.0: Triangle in the skins' list goes back to the looks; the vendor sees none of it until it is let go */
    if (report[1] & PAD_TRIANGLE) g_back_held = 0;
    g_back_down = g_sess == SESS_SKINS && g_sess_written && (int32_t)rd32(A_GAME_MODE) == 5 && !(report[1] & PAD_TRIANGLE);
    if (g_back_down) g_back_held = 1;
    if (g_back_held && g_sess && (int32_t)rd32(A_GAME_MODE) == 5) report[1] |= PAD_TRIANGLE;
    if (g_close_wait > 0 && g_sess && (int32_t)rd32(A_GAME_MODE) == 5) { /* the last pick made: close the menu */
        report[1] &= (uint8_t)~PAD_TRIANGLE;
        g_close_wait--;
    } else if (!g_sess || (int32_t)rd32(A_GAME_MODE) != 5)
        g_close_wait = 0;
    g_tri_down = play && !(report[1] & PAD_TRIANGLE);
    if (g_tri_down && g_near >= 0) report[1] |= PAD_TRIANGLE; /* the station's (no quick select there) */
    g_sq_down = !(report[1] & PAD_SQUARE);
    if (play && g_frame - g_ship_frame <= 3 && ship_swap_allowed() && g_sq_down) report[1] |= PAD_SQUARE; /* no swing */
    customs_pad(report, play);
}

/* The vendor's purchase sound, as its Cross plays it: PlayMobySound(0, 17, the vendor's moby). */
static void vendor_buy_sound(void) {
    static const char* const PLAY[3] = {"func_002E5CF8", "func_002E6B30", "func_002E6AC8"};
    typedef int (*play_fn)(int, int, uint32_t);
    play_fn play = (play_fn)g_api->function(PLAY[D - DISCS]);
    uint32_t m = rd32(vendor_at() + 0x28);
    if (play && in_ram(m)) play(0, 17, m);
}

/* In a vendor: 1 while it is the mod's. */
static int stations_vendor_frame(void) {
    if (g_sess < SESS_WRENCH) wrench_model_off();
    if (!g_sess) return 0;
    g_sess_wait = 0;
    if (armor_vendor()) {
        if (!g_sess_written) build_list(); /* the game listed before the mod's hook was in */
        if (g_x_down && !g_x_was && session_row() >= 0 && !g_close_wait &&
            !(g_sess == SESS_LOOK && g_srows[session_row()].sub == 4)) { /* More Looks picks nothing */
            vendor_buy_sound();
            logf_(OPENRAC_LOG_INFO, "picked row ", session_row(), "");
            session_pick(session_row());
        }
        if (g_back_down && !g_back_was && g_sess == SESS_SKINS) { /* back to the looks, on that skins' row */
            rows_for(SESS_LOOK);
            refresh_preview(skins_row(g_skin_group));
        }
        session_preview();
    }
    g_x_was = g_x_down;
    g_back_was = g_back_down;
    return 1;
}

/* In play (not a vendor): the stations; the ship's Square (its vendor opened as the arenas' is). */
static void stations_play_frame(int mode) {
    int press_sq = g_sq_down && !g_sq_was;
    g_sq_was = g_sq_down;
    customs_play(press_sq);
    if (g_sess) {
        if (g_sess_wait > 0 && --g_sess_wait > 0) return; /* asked: waiting for the vendor */
        g_sess = SESS_NONE; /* closed */
        g_sess_written = 0;
        wrench_model_off();
    }
    if (g_level != g_st_level) {
        g_st_level = g_level;
        g_st_n = 0, g_near = -1, g_st_wait = STATION_WAIT;
    }
    if (!stations_live((uint32_t)mode)) {
        g_near = -1;
        return;
    }
    { /* 3.1.1: a level loaded or made again (a death): its mobys and the stations gone, made again at once */
        openrac_play_status ps;
        ps.size = sizeof ps;
        if (g_api->play_status(&ps) == OPENRAC_HOOK_OK) {
            if (ps.phase == OPENRAC_PLAY_LOADING || ps.phase == OPENRAC_PLAY_FRONT_END) return;
            if (ps.loads != g_st_loads) g_st_loads = ps.loads, g_st_n = 0, g_near = -1, g_st_wait = STATION_WAIT;
        }
    }
    if (g_st_wait > 0 && stations_spawn(--g_st_wait == 0)) g_st_wait = 0;
    stations_keep();
    if (mode == 0 && press_sq && g_frame - g_ship_frame <= 3 && ship_swap_allowed()) {
        request_fn request = (request_fn)level_fn(L_REQUEST);
        g_sel_wrench = wrench_shown();
        rewards_read(); /* what this save has of Slim's Endgame's rewards now */
        g_sel_finish = (g_wfinish == 1 && g_wgold) || (g_wfinish == 2 && g_wplat) ? g_wfinish : 0;
        g_sel_buff = (g_wbuff == 1 && g_wgold) || (g_wbuff == 2 && g_wplat) ? g_wbuff : 0;
        g_sel_dmg = -1;
        g_sess = SESS_WRENCH;
        g_sess_written = 0;
        g_sess_wait = 120;
        if (!request || request(5, 1, 3, 0, 0) != 0) {
            g_sess = SESS_NONE;
            WARN("the wrench menu didn't open");
        }
    }
}

