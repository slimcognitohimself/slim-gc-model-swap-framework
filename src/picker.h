/* 3.3.0: the Cosmetics Station's look picker (the user's mockup and answers, 31 Dec 2026). The look's description on
 * the left, Ratchet wearing it in the middle, its versions in a grid on the right (the X its original, then its colours,
 * its Duo or its team blue: each a two-tone swatch Import Looks worked out, a tick on the one he wears), its name in the
 * bar under them with Select and Exit, and the looks of a tab (GC, UYA, UYA Multiplayer, Deadlocked, Deadlocked
 * Multiplayer, Custom) in a strip at the bottom. Left/Right a look, Up into the grid, L1/R1 a tab, Cross picks (then
 * Protection, Helmet and Foot Items), Triangle leaves the grid, then the station.
 * 3.4.0 (the user's, 1 Jan 2027): its panels the game's own vendor art (see drawing); the tabs in the top bar, three at
 * most (the one shown in the middle, its neighbours by L1 and R1); the description scrolled as Up Your Arsenal's Armor
 * Vendor scrolls its text; Protection, Helmet and Foot Items on the same screen; on Oozla too (the slot holds the level's
 * own copy of Menu_Extras).
 *
 * The game draws it (the user's rule), with its own routines, while it draws its 2D: its vector pictures
 * (gfx_draw_scaled_object_two_axes), boxes (AppendScreenRectPacket, DrawFramebufferRect), lines (gfx_draw_screen_line),
 * icons (GetIconFrame, hud_draw_sprite_gradient) and fonts (text_draw_*). They are called from UI hook slot 0:
 * level_run_callbacks_and_draw calls the draw of each slot that has one, and nothing in the game sets slot 0. The slot's
 * draw is the loaded level's copy of Menu_Extras, a hook point the mod takes (every copy of it runs the mod's hook);
 * only the front end's extras menu and the pause menu's Special page call it, so in a vendor its call is the slot's
 * (menu_extras), which draws and answers 0 (the game goes on). Not its address in the program (3.3.0): a level's own code
 * may sit there (Oozla's does), and the game would run that instead.
 * While the picker is up the armor vendor's own pieces are hidden: its background art (the shop colours 0), its row of
 * icons (moved past its scissor), its scrolling text (spaces), its name and its Exit (empty texts). The regular Armor
 * Vendors never see any of it (g_sess is the stations' only). Without the hook nothing is hidden or drawn: the
 * vendor's own screen shows the look's versions as its row, the same keys working.
 * 3.8.0 (the user's, 2 Jan 2027): the helmets as the looks (each in the strip once, its colours in the grid), the ship's
 * wrench menu on this screen too (tabs Wrenches and Replacers, each wrench's finishes in the grid, then its damage), and
 * every strip entry its own icon (icons.h). */

#define PK_TABS 6
#define PK_COLS 4 /* 3.4.5 (the user's): four columns, the fifth never needed */
#define PK_CELLS 16
#define PK_MAX (MAX_LOOKS + 5)
/* 3.5.0 (the user's names) */
static const char* const PK_TAB_NAME[PK_TABS] = {"Megacorp", "Gadgetron", "Gadgetron +", "DreadZone", "DreadZone +", "Custom"};
/* The strip: a tab's looks (g_pk_list), the helmet groups or a tab's wrenches (g_pk_item); each one's icon */
static const look_entry* g_pk_list[PK_MAX];
static int g_pk_item[PK_MAX];
static uint32_t g_pk_key[PK_MAX];
static int g_pk_n, g_pk_tab, g_pk_at, g_pk_grid, g_pk_has[PK_TABS];
static int g_pk_live_was, g_pk_hold, g_pk_tri_held, g_pk_drawn = -9;
static uint32_t g_pk_btn, g_pk_was; /* PKB_* held, as the pad hook saw them, and at the last frame */
static float g_pk_k;                /* the screen's fade (the vendor's own: in as it opens, out as it closes) */
static openrac_rac2_Menu_Extras g_extras_original;
static int g_pk_hooked;  /* Menu_Extras taken: the picker can be drawn */
static int g_pk_slot_on; /* slot 0's draw is Menu_Extras' address (the mod's): its calls are the slot's */
static int g_pk_hidden;  /* the vendor's pictures are the picker's (pk_art_swap) */
static int pk_claimed(uint32_t* fill); /* 3.7.0: another mod draws the page (cosmetics_service.h); its fill 0xRRGGBBAA */
static int pk_highlighted(uint32_t* fill); /* 3.8.0: another mod's colour inside the strip's highlight, 0xRRGGBBAA */
/* 3.7.0: the icon strip's and the model window's rectangles (game units): the fills of the vendor art the picker uses, as
 * placed (its strip's band; its window, where Ratchet stands), measured from the art (the same on all three discs) */
static const float PK_STRIP_RECT[4] = {9.2f, 323.0f, 503.2f, 390.8f};
static const float PK_WINDOW_RECT[4] = {168.6f, 106.1f, 349.9f, 232.6f};
enum { PKB_LEFT = 1, PKB_RIGHT = 2, PKB_UP = 4, PKB_DOWN = 8, PKB_L1 = 16, PKB_R1 = 32, PKB_TRI = 64 };

/* Each disc's places (v1.01, v2.00, PAL: rac2-decomp's names, OpenRAC's release_names for the other two). */
static const uint32_t PK_EXTRAS[3] = {0x2CF340u, 0x2D02A0u, 0x2D0290u}; /* Menu_Extras in the program (3.3.0's slot) */
/* Each level's own copy of Menu_Extras (special_page_enter), 0 none (rac2-decomp config/levels, config/us2/levels and
 * config/pal/levels functions.tsv: func_002CF340, func_US2_002D02A0, func_PAL_002D0290). */
static const uint32_t PK_EXTRAS_LV[3][31] = {
    {0x3487A0u, 0x33EB78u, 0x34F718u, 0x349E78u, 0x36C1F0u, 0x35ACF8u, 0x389C20u, 0x33E880u, 0x356CD8u, 0x345B08u, 0x35CB08u,
     0x35D0B8u, 0x34E1F0u, 0x352248u, 0x352EC8u, 0x361468u, 0x340680u, 0x34BDB0u, 0x364AA8u, 0x3467D0u, 0x35E820u, 0,
     0x34C130u, 0x350848u, 0x33FE08u, 0x354D38u, 0x348190u, 0, 0, 0, 0x3491A8u},
    {0x349B10u, 0x33FE98u, 0x350B08u, 0x34B2E8u, 0x36D510u, 0x35C070u, 0x38B098u, 0x33FA90u, 0x358058u, 0x346DA8u, 0x35DE80u,
     0x35E3D0u, 0x34F3F8u, 0x353630u, 0x3542C0u, 0x3627E8u, 0x3419F0u, 0x34D1A0u, 0x365DF8u, 0x347920u, 0x35FB88u, 0,
     0x34D4A0u, 0x351BB8u, 0x341170u, 0x3560B0u, 0x349580u, 0, 0, 0, 0x34A358u},
    {0x34AE48u, 0x341020u, 0x351EC0u, 0x34C598u, 0x36E8A8u, 0x35D2D0u, 0x38C350u, 0x340D50u, 0x3593E8u, 0x348140u, 0x35F0E0u,
     0x35F708u, 0x350758u, 0x3548C0u, 0x355578u, 0x363B10u, 0x342C10u, 0x34E4A8u, 0x3670D0u, 0x348BD0u, 0x360FF8u, 0,
     0x34E750u, 0x352E68u, 0x3423B0u, 0x357310u, 0x34A8D8u, 0, 0, 0, 0x34B770u}};
static const uint32_t PK_UI[3] = {0x1A8CFCu, 0x1A8D04u, 0x1A8DACu};         /* g_ui */
static const uint32_t PK_SLOTS[3] = {0x3F370u, 0x3F9F8u, 0x3FAA8u};         /* g_ui + this: the slots {update, draw} */
static const uint32_t PK_SUB_FLAG[3] = {0x1AD230u, 0x1AD2B0u, 0x1AD330u};   /* g_shop_sub_menu_flag (f32) */
static const uint32_t PK_SCREEN[3] = {0x1A7340u, 0x1A7340u, 0x1A73C0u};     /* g_screen_width, height */
static const uint32_t PK_OFFSET[3] = {0x1AD1E0u, 0x1AD260u, 0x1AD2E0u};     /* g_shop_moby_offset_a; _b 0x10 on */
static const uint32_t PK_WIDE[3] = {0x1A7BB1u, 0x1A7BB9u, 0x1A7C39u};       /* g_display_mode_flag (u8): _b */
static const uint32_t PK_CAMERA[3] = {0x1B5200u, 0x1B5180u, 0x1B5200u};     /* g_camera (fov +0x3D8) */
static const char* const PK_FN[3][9] = {
    /* AppendScreenRectPacket, gfx_draw_screen_line, GetIconFrame, hud_draw_sprite_gradient, text_draw_centered_small,
     * text_draw_centered_medium, text_draw_window_small, PlayMobySound, DrawFramebufferRect */
    {"func_0028FC48", "func_0028FAB8", "func_0028E588", "func_0028EA58", "func_0027FAA8", "func_0027FB40", "func_00280190", "func_002E5CF8", "func_00285548"},
    {"func_002904B0", "func_00290320", "func_0028EDF0", "func_0028F2C0", "func_002801B8", "func_00280250", "func_00280B48", "func_002E6B30", "func_00285EF8"},
    {"func_002904C8", "func_00290338", "func_0028EE08", "func_0028F2D8", "func_00280050", "func_002800E8", "func_00280A58", "func_002E6AC8", "func_00285E08"}};
typedef void (*pk_box_fn)(int32_t, int32_t, int32_t, int32_t, uint64_t, int32_t);
typedef void (*pk_line_fn)(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
typedef int32_t (*pk_icon_fn)(int32_t, int32_t);
typedef void (*pk_sprite_fn)(int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t);
typedef int32_t (*pk_text_fn)(int32_t, int32_t, uint64_t, uint32_t, int32_t);
typedef void (*pk_window_fn)(uint32_t, uint64_t, uint32_t, int32_t);
typedef int32_t (*pk_sound_fn)(int32_t, int32_t, uint32_t);
static void* pk_fn(int k) { return g_api->function(PK_FN[D - DISCS][k]); }
/* 3.5.0: the tabs' names at 70 % (the user's), drawn as Platinum Weapons' quick select draws its names: the game's
 * FontPrintScaled with the medium font's texture (GetEffectTextureDescriptor(2)) and glyphs (g_font_glyphs_medium, the
 * level's copy), as text_draw_centered_medium has them (rac2-decomp; OpenRAC's release_names for v2.00 and PAL). */
static const uint32_t PK_FPS[3] = {0x27F640u, 0x27FCB0u, 0x27FB48u};    /* FontPrintScaled */
static const uint32_t PK_ETD[3] = {0x27C878u, 0x27CED8u, 0x27CD60u};    /* GetEffectTextureDescriptor */
static const uint32_t PK_GLYPHS[3] = {0x263EF0u, 0x263EB0u, 0x263C70u}; /* g_font_glyphs_medium */
#define PK_TAB_SCALE 0.7f
typedef void (*pk_fps_fn)(float, float, uint64_t, uint32_t, int32_t, float, uint64_t, uint32_t);
typedef uint64_t (*pk_etd_fn)(int32_t);

/* --- the looks of a tab ------------------------------------------------------------------------------ */

static uint32_t look_about(const look_entry* e);
static int refresh_preview(int at);
static int session_row(void);
/* 3.8.0: the picker's steps with a grid (the look, the helmet, the wrench) and those with tabs (the look, the wrench) */
static int pk_grid_step(void) { return g_sess == SESS_LOOK || g_sess == SESS_HELM || g_sess == SESS_WRENCH; }
static int pk_tab_step(void) { return g_sess == SESS_LOOK || g_sess == SESS_WRENCH; }
static int pk_tabs(void) { return g_sess == SESS_WRENCH ? 2 : PK_TABS; }
static const char* pk_tab_label(int t) { return g_sess == SESS_WRENCH ? WRENCH_TAB[t] : PK_TAB_NAME[t]; }
static int pk_tab_of(const look_entry* e) {
    if (is_game(e)) return 0;
    if (e->id[0] == 'm' && e->id[1] == 'p') return 2;
    if (is_md(e)) return 4;
    if (is_dl(e) || is_dl_skin(e)) return 3;
    if (e->id[0] == 'p' && e->id[1] == 'k') return 5;
    return 1;
}
static void pk_add(const look_entry* e) {
    if (g_pk_n < PK_MAX) g_pk_list[g_pk_n++] = e;
}
/* The owned looks of tab `t` into g_pk_list (as the old list had them): the game's armors and the imported suits in
 * tier order, Deadlocked's armors, then the skins (Up Your Arsenal's as the catalogue lists them, the others by name). */
static int pk_build(int t) {
    static char done[MAX_LOOKS];
    int p, k, best;
    g_pk_n = 0;
    for (p = 0; p < PROG_COUNT && t <= 1; p++) {
        if (PROG[p].game >= 0) {
            if (t == 0 && game_look_owned(PROG[p].game)) pk_add(game_entry(PROG[p].game));
        } else {
            const look_entry* l = look_id(PROG[p].id);
            if (l && import_owned(l) && pk_tab_of(l) == t) pk_add(l);
        }
    }
    for (k = 0; k < g_look_count && t == 3; k++) /* Deadlocked's armors (their Duos: a version of each) */
        if (is_dl(&g_looks[k]) && !g_looks[k].id[3] && import_owned(&g_looks[k])) pk_add(&g_looks[k]);
    for (k = 0; k < g_look_count; k++) done[k] = 0;
    for (;;) {
        for (best = -1, k = 0; k < g_look_count; k++)
            if (!done[k] && skin_listed(&g_looks[k]) && pk_tab_of(&g_looks[k]) == t &&
                (best < 0 || (t >= 3 && name_before(g_looks[k].name, g_looks[best].name)))) best = k;
        if (best < 0) break;
        done[best] = 1;
        pk_add(&g_looks[best]);
    }
    return g_pk_n;
}
/* 3.8.0: the wrenches of tab `t` the save may pick, into g_pk_item. */
static int pk_wrench_build(int t) {
    int w;
    g_pk_n = 0;
    for (w = 0; w < WRENCH_ROWS; w++)
        if (WRENCHES[w].tab == t && wrench_row_has(w)) g_pk_item[g_pk_n++] = w;
    return g_pk_n;
}
/* 3.8.0: the strip's icons (icons.h paints those it needs now). */
static void pk_icons(void) {
    int i;
    mi_begin();
    for (i = 0; i < g_pk_n; i++)
        g_pk_key[i] = g_sess == SESS_LOOK ? look_icon_key(g_pk_list[i]) : g_sess == SESS_HELM ? helm_icon_key(g_pk_item[i])
                                                                                             : mi_key(WRENCHES[g_pk_item[i]].icon, ROW_ICON + 4u);
}

/* The look he wears and its version: a game armor's while Style is 0 (the one picked, else the best owned), else the
 * import in that slot; the colour the tier's. */
static const look_entry* pk_worn(int* c) {
    const look_entry* e = 0;
    int k, p;
    if (g_style == 0) e = game_entry(g_pick >= 0 ? g_pick : owned());
    for (k = 0; !e && k < g_look_count; k++)
        if (g_looks[k].slot == g_style) e = &g_looks[k];
    p = e ? look_tier(e) : -1;
    *c = p > 0 && p < PROG_COUNT && e->colours > 1 ? g_colour[p] : 0;
    return e;
}
/* Is the look `e` (with its versions) the one he wears. */
static int pk_wears(const look_entry* e) {
    int c;
    const look_entry* w = pk_worn(&c);
    return w && (w == e || w == look_twin(e));
}
/* 3.8.0: the helmet he wears now (a menu value), -1 when the look picked isn't the one he wears (its helmets differ). */
static int pk_helmet_worn(void) {
    int c;
    const look_entry* w = pk_worn(&c);
    if (!w || w != g_sel_look.e || c != g_sel_look.c) return -1;
    return g_helmet != 0xFF ? g_helmet : default_menu(w, c);
}
/* The row (version) shown that he wears, -1 none: the look's, the helmet's, the wrench's finish. */
static int pk_worn_row(void) {
    int c, r, v = -1;
    const look_entry* e;
    if (g_sess == SESS_LOOK) {
        e = pk_worn(&c);
        for (r = 0; e && r < g_srow_n; r++)
            if (g_srows[r].e == e && g_srows[r].c == c) return r;
        return -1;
    }
    if (g_sess == SESS_HELM) v = pk_helmet_worn();
    else if (g_sess == SESS_WRENCH && g_pk_n && g_pk_item[g_pk_at] == wrench_row_worn()) v = finish_worn();
    for (r = 0; v >= 0 && r < g_srow_n; r++)
        if (g_srows[r].v == v) return r;
    return -1;
}
/* Is strip item i the one he wears (its tick). */
static int pk_item_worn(int i) {
    int r, v;
    if (g_sess == SESS_LOOK) return pk_wears(g_pk_list[i]);
    if (g_sess == SESS_WRENCH) return g_pk_item[i] == wrench_row_worn();
    v = pk_helmet_worn();
    for (r = 0; v >= 0 && r < g_hm_n; r++)
        if (g_hm[r] == v) return g_hm_group[r] == g_pk_item[i];
    return 0;
}

/* The versions of the look shown, as rows: as it is, its colours, its Duo or blue (a Deadlocked skin's: Red, Blue). */
static void rows_versions(void) {
    const look_entry* e = g_pk_n ? g_pk_list[g_pk_at] : game_entry(0);
    const look_entry* d = look_twin(e);
    int gh, cls;
    g_srow_n = 0;
    add_look_colours(e);
    if (d && g_srow_n < PK_CELLS) add_look(d, 0);
    if (d && is_md(d)) {
        cls = row_draw(g_srows[0].e, 0, 0xFF, &gh);
        name_row(0, g_srows[0].e->name, "Red", cls > 8 ? cls : 0);
        cls = row_draw(d, 0, 0xFF, &gh);
        name_row(g_srow_n - 1, g_srows[0].e->name, "Blue", cls > 8 ? cls : 0);
    }
}
/* 3.8.0: the grid's rows of the strip's item shown (its versions, a helmet's colours, a wrench's finishes). */
static void pk_rows(void) {
    if (g_sess == SESS_LOOK) rows_versions();
    else if (g_sess == SESS_HELM) rows_helm_group(g_pk_n ? g_pk_item[g_pk_at] : 0);
    else rows_wrench_finish(g_pk_n ? g_pk_item[g_pk_at] : 0);
}
/* The row shown first: the one he wears, else the helmet picked so far (its default), else the first. */
static int pk_version_shown(void) {
    int r = pk_worn_row();
    if (r < 0 && g_sess == SESS_HELM)
        for (r = g_srow_n - 1; r >= 0 && g_srows[r].v != g_sel_helmet; r--) {}
    return r >= 0 ? r : 0;
}
/* The grid step as it opens: on what he wears (its tab), else the first. Returns the row to show. */
static int pk_open(void) {
    int t, k, c, w = -1, i;
    const look_entry* e = 0;
    g_pk_tab = 0, g_pk_at = 0, g_pk_grid = 0, g_pk_tri_held = 0, g_pk_hold = 0;
    if (g_sess == SESS_LOOK) {
        e = pk_worn(&c);
        for (t = 0; t < PK_TABS; t++) g_pk_has[t] = pk_build(t) > 0;
        for (t = 0; e && t < PK_TABS; t++) {
            if (!g_pk_has[t]) continue;
            pk_build(t);
            for (k = 0; k < g_pk_n && g_pk_list[k] != e && look_twin(g_pk_list[k]) != e; k++) {}
            if (k < g_pk_n) {
                g_pk_tab = t, g_pk_at = k;
                break;
            }
        }
        pk_build(g_pk_tab);
    } else if (g_sess == SESS_WRENCH) {
        w = wrench_row_worn();
        for (t = 0; t < 2; t++) g_pk_has[t] = pk_wrench_build(t) > 0;
        if (g_pk_has[WRENCHES[w].tab]) g_pk_tab = WRENCHES[w].tab;
        pk_wrench_build(g_pk_tab);
        for (k = 0; k < g_pk_n && g_pk_item[k] != w; k++) {}
        g_pk_at = k < g_pk_n ? k : 0;
    } else { /* the helmets: groups in the strip, on the one picked so far */
        helm_menus();
        for (g_pk_n = 0; g_pk_n < g_hg_n && g_pk_n < PK_MAX; g_pk_n++) g_pk_item[g_pk_n] = g_pk_n;
        for (i = 0; i < g_hm_n; i++)
            if (g_hm[i] == g_sel_helmet) g_pk_at = g_hm_group[i];
    }
    pk_icons();
    pk_rows();
    return pk_version_shown();
}

/* --- the preview in the middle ------------------------------------------------------------------------- *
 * PrepareVendorSelectionPreview puts the hero at model_pos (vendor +0xC0, in the vendor's frame: x toward the camera,
 * y to its right, z up) 3.5 times his size, right of the middle. The picker's puts him in the middle box, smaller:
 * worked out from where the vendor's camera is (g_shop_moby_offset_a, in the same frame; level, looking back along x)
 * and its field of view; where the port can say where a point of the level is on the picture (overlay project), that
 * answer is used instead (pk_fit_overlay). */
#define PK_BOX_Y 169.0f    /* the window's middle (game units, 416 tall; 3.4.0: the Weapon Vendor's window) */
#define PK_BOX_H 118.0f    /* his height in it */
#define PK_HERO_H 1.4146f  /* Ratchet's height, a scale of 1 (9.7 model units at his class's 0.1458) */
static float g_pk_fit[3]; /* model_pos y, z and model_scale */
static int g_pk_fit_ok, g_pk_exact, g_pk_tries, g_pk_told;
static float pk_tan(float x) { /* 0 < x < 1.3 */
    float x2 = x * x;
    return x * (1.0f + x2 * (1.0f / 3.0f + x2 * (2.0f / 15.0f + x2 * (17.0f / 315.0f + x2 * (62.0f / 2835.0f)))));
}
static void pk_fit_guess(void) {
    uint32_t off = g_api->relocate_data(PK_OFFSET[D - DISCS]) + (rd8(g_api->relocate_data(PK_WIDE[D - DISCS])) ? 0x10u : 0u);
    float cx = rdf(off), cy = rdf(off + 4), cz = rdf(off + 8), fov = rdf(g_api->relocate_data(PK_CAMERA[D - DISCS]) + 0x3D8u);
    float d = cx - rdf(vendor_at() + 0xC0u), tv, h; /* his depth: model_pos x (the game's -9) */
    if (!(fov > 0.3f && fov < 2.4f)) fov = 1.0f;
    if (!(d > 1.0f && d < 200.0f) || !(cy > -100.0f && cy < 100.0f) || !(cz > -100.0f && cz < 100.0f)) {
        g_pk_fit_ok = 0;
        return;
    }
    tv = pk_tan(fov * 0.5f) * 0.75f; /* the field of view across, the picture 4:3 */
    h = PK_BOX_H / 208.0f * d * tv;
    g_pk_fit[0] = cy;
    g_pk_fit[1] = cz + d * tv * (208.0f - PK_BOX_Y) / 208.0f - h * 0.5f;
    g_pk_fit[2] = h / PK_HERO_H;
    g_pk_fit_ok = g_pk_fit[2] > 0.2f && g_pk_fit[2] < 10.0f;
}
/* From the overlay (any thread): where his middle and two points beside it are on the picture, so the place and size
 * that put him in the box exactly. Once a time the menu opens. */
static void pk_fit_overlay(const openrac_overlay* o) {
    uint32_t v, mob, m;
    float V[3], R[3][3], mp[3], gw[3], w[3][3], sx[3], sy[3], s, H, ms, det, dy, dz, ty, k;
    int i, j, col;
    if (g_pk_exact || g_pk_tries > 60 || !g_pk_live_was || !o->project) return;
    v = vendor_at(), mob = rd32(v + 0x28), m = rd32(v + 0x2C);
    if (!in_ram(mob) || !in_ram(m) || !rd32(v + 0x88) || (int32_t)rd32(v + 0x34) < 1) return;
    g_pk_tries++;
    for (i = 0; i < 3; i++) {
        V[i] = rdf(mob + 0x10u + 4u * (uint32_t)i), mp[i] = rdf(v + 0xC0u + 4u * (uint32_t)i), gw[i] = rdf(m + 0x10u + 4u * (uint32_t)i);
        for (j = 0; j < 3; j++) R[i][j] = rdf(mob + 0xC0u + 16u * (uint32_t)i + 4u * (uint32_t)j);
    }
    for (col = 0; col < 2; col++) { /* the matrix's rows the frame's axes, or its columns: the one the game used */
        float e = 0.0f;
        for (i = 0; i < 3; i++) {
            float t = V[i];
            for (j = 0; j < 3; j++) t += mp[j] * (col ? R[i][j] : R[j][i]);
            e += (t - gw[i]) * (t - gw[i]);
        }
        if (e < 0.0025f) break;
    }
    if (col == 2) return;
    ms = rdf(m + 0x2Cu);
    H = PK_HERO_H / 0.1458333f * ms; /* his height now (the moby's scale: his class's times model_scale) */
    if (!(H > 0.01f && H < 100.0f)) return;
    for (i = 0; i < 3; i++) { /* his middle, 1 to his right, 1 up */
        float p[3] = {mp[0], mp[1] + (i == 1), mp[2] + H * 0.5f + (i == 2)};
        for (j = 0; j < 3; j++) {
            int q;
            w[i][j] = V[j];
            for (q = 0; q < 3; q++) w[i][j] += p[q] * (col ? R[j][q] : R[q][j]);
        }
        if (!o->project(o->context, w[i], &sx[i], &sy[i])) return;
    }
    {
        float a = sx[1] - sx[0], b = sx[2] - sx[0], c = sy[1] - sy[0], d = sy[2] - sy[0];
        det = a * d - b * c;
        if (det > -1e-4f && det < 1e-4f) return;
        ty = PK_BOX_Y * 448.0f / 416.0f; /* the overlay's picture is 448 tall */
        k = PK_BOX_H * 448.0f / 416.0f / (H * (d < 0.0f ? -d : d)); /* his height on the picture to the box's */
        dy = ((256.0f - sx[0]) * d - b * (ty - sy[0])) / det;
        dz = (a * (ty - sy[0]) - c * (256.0f - sx[0])) / det;
        s = rdf(v + 0x98u) * k;
        if (!(s > 0.2f && s < 10.0f)) return;
        g_pk_fit[0] = mp[1] + dy;
        g_pk_fit[1] = mp[2] + H * 0.5f + dz - H * k * 0.5f;
        g_pk_fit[2] = s;
        g_pk_exact = 1;
    }
}
static void pk_fit_apply(void) {
    uint32_t v = vendor_at();
    if (!g_pk_exact) pk_fit_guess();
    if (!g_pk_exact && !g_pk_fit_ok) return;
    wrf(v + 0xC4u, g_pk_fit[0]);
    wrf(v + 0xC8u, g_pk_fit[1]);
    if ((int32_t)rd32(v + 0x90) != 1) wrf(v + 0x98u, g_pk_fit[2]); /* not while the models leave (they shrink) */
    if (g_pk_told != (g_pk_exact ? 2 : 1)) {
        g_pk_told = g_pk_exact ? 2 : 1;
        logf_(OPENRAC_LOG_INFO, g_pk_exact ? "Cosmetics Station: the preview placed from the picture, scale x1000 "
                                           : "Cosmetics Station: the preview placed from the camera, scale x1000 ",
              (int)(g_pk_fit[2] * 1000.0f), "");
    }
}

/* --- the panels: the vendor's own pictures, drawn by the vendor ------------------------------------------- *
 * 3.4.0 (the user's: "approximate it using in-game UI elements"): the panels are the game's own vendor art, the vector
 * pictures of its UI image table (g_ui + 0x8710), with the pieces moved where the picker wants them: the Weapon Vendor's
 * art (ids 0x67-0x6A: the top bar, the preview window, the name bar, the strip of icons) without its two wings and with
 * its window 56 narrower, and the Armor Vendor's tall right panel (0x75 its fill, 0x77 its frame) 58 narrower and 105
 * shorter, once as it is (right) and once mirrored (left). Moved by their points (a vertex left of a cut moves, right of it
 * stays), so their strokes keep the game's thickness. The same pictures on all three discs (the objects' bytes match).
 * 3.4.2: made once into a block of game memory (guest_block) as four pictures, one for each of the armor vendor's layers
 * (its fill, its second fill, its two of lines), and while the picker is up the vendor's image table points at them
 * (ids 0x75-0x78, and 0x7C-0x7F): the vendor draws them itself, with its own fade, zoom and drawing state
 * (shop_draw_purchase_menu_scene). Drawn from slot 0 (3.4.0, 3.4.1) the game's routine drew nothing there.
 *
 * A picture's point is a word: x = bits 0-13 (signed) x 4, y = bits 12-27 (signed), the top 4 bits its bone (15: none);
 * the two shared bits are x's top and y's bottom (draw_packed_native_quad_vertices). In game units (512 x 416) a point
 * is at 256 + x * s, 208 - y * s, s its picture's scale (relocated: x 0.0032116) times PK_ART_KK. */
#define PK_ART_KK 27.774f /* a picture's unit, relocated scale 1: game units (measured on the vendor's own screens) */
#define PK_ART_SQ 28.0f   /* the window narrower by this each side */
#define PK_ART_PW 58.4f   /* the side panels narrower by this */
#define PK_ART_PH 105.0f  /* and shorter by this */
#define PK_ART_OBJ 2160u  /* a picture: its header 0x30, 256 points, a marker and 273 quads */
#define PK_ART_N 8        /* the pieces copied */
#define PK_ART_OBJS 4     /* the pictures they go in: the vendor's layers */
static const uint32_t PK_ART_SRC[PK_ART_N] = {0x67, 0x68, 0x69, 0x6A, 0x75, 0x77, 0x75, 0x77};
static const uint8_t PK_ART_GROUP[PK_ART_N] = {0, 1, 2, 3, 0, 2, 0, 2}; /* 0 the fill, 1 the second fill, 2 and 3 lines */
static const uint32_t PK_ART_IDS[2][PK_ART_OBJS] = {{0x75, 0x76, 0x77, 0x78}, {0x7C, 0x7D, 0x7E, 0x7F}}; /* the armor vendor's */
static int g_pk_art_bad;         /* a copy failed: the vendor's own pictures stay */
static uint32_t g_pk_swap_t;     /* the image table pointed at the copies, 0 none */
static uint32_t g_pk_swap_old[2][PK_ART_OBJS];
static float g_pk_zoom_old = -1.0f; /* the vendor's zoom at full open (g_shop_zoom_b) before the picker set it to 1, -1 none */
static uint32_t pk_ui(void) { return rd32(g_api->relocate_data(PK_UI[D - DISCS])); }
static uint32_t pk_entry(uint32_t t, uint32_t id) { /* image_table_find's entry of `id`: the word holding its picture */
    uint32_t n = rd32(t + 0x18u), i;
    for (i = 0; i < n && i < 1024u; i++)
        if (rd32(t + 0x1Cu + 8u * i) == id) return t + 0x20u + 8u * i;
    return 0;
}
static uint32_t pk_image(uint32_t id) { /* the vendor's own picture `id` (the kept one while swapped) */
    uint32_t ui = pk_ui(), t = ui + 0x8710u, e, s, i;
    if (!in_ram(ui) || !(e = pk_entry(t, id))) return 0;
    for (s = 0; g_pk_swap_t == t && s < 2; s++)
        for (i = 0; i < PK_ART_OBJS; i++)
            if (PK_ART_IDS[s][i] == id) return in_ram(g_pk_swap_old[s][i]) ? g_pk_swap_old[s][i] : 0;
    return in_ram(rd32(e)) ? rd32(e) : 0;
}
static int32_t pk_vx(uint32_t w) { return ((int32_t)(w << 18) >> 18) * 4; }
static int32_t pk_vy(uint32_t w) { return (int32_t)(w << 4) >> 16; }
static uint32_t pk_venc(float x, float y, uint32_t top) {
    int32_t xq = (int32_t)(x >= 0.0f ? x * 0.25f + 0.5f : x * 0.25f - 0.5f), yq = (int32_t)(y >= 0.0f ? y + 0.5f : y - 0.5f);
    uint32_t lo;
    if (xq < -8192) xq = -8192;
    if (xq > 8191) xq = 8191;
    if (yq < -32768) yq = -32768;
    if (yq > 32767) yq = 32767;
    lo = (uint32_t)xq & 0x3FFFu;
    return (top & 0xF0000000u) | (((uint32_t)yq & 0xFFFCu) | (lo >> 12 & 3u)) << 12 | lo;
}
/* Which piece a quad is (its bounds, game units): 0 as it is, 1 the window (narrowed), 2 a side panel, -1 left out. */
static int pk_art_piece(int panel, const float* b) {
    if (panel) return b[0] >= 300.0f && b[1] >= 85.0f && b[3] <= 342.0f ? 2 : -1;
    if (b[3] <= 95.5f) return 0;                                                /* the top bar */
    if (b[0] >= 118.0f && b[2] <= 395.0f && b[1] >= 88.0f && b[3] <= 252.0f) /* the window, not its wings' ties */
        return b[2] < 128.0f || b[0] > 384.0f ? -1 : 1;
    return b[1] >= 236.0f ? 0 : -1; /* the name bar and the strip; the wings left out */
}
static void pk_art_move(int piece, int mirror, float* x, float* y) {
    if (piece == 1) *x += *x < 256.0f ? PK_ART_SQ : -PK_ART_SQ;
    if (piece == 2) {
        if (*x <= 450.0f) *x += PK_ART_PW;
        *y += *y >= 260.0f ? 3.1f - PK_ART_PH : 3.1f;
        if (mirror) *x = 512.0f - *x;
    }
}
/* Piece `k` added to the picture at `dst` (scale `sd`, *n points and *q quads in it so far): its quads kept and their
 * points moved. Returns its quads, -1 if the picture isn't as expected or the picture is full. */
static int pk_art_add(int k, uint32_t dst, float sd, int* n, int* q) {
    uint32_t src = pk_image(PK_ART_SRC[k]), vp, qp, p, w, vd = dst + 0x30u, qd = dst + 0x434u;
    int nv, nq, i, j, q0 = *q, panel = k >= 4, mirror = k >= 6;
    int16_t map[512];
    float s;
    if (!src) return -1;
    nv = (int16_t)rd16(src), nq = (int16_t)rd16(src + 2u), s = rdf(src + 0xCu) * PK_ART_KK;
    vp = rd32(src + 0x10u), qp = rd32(src + 0x14u);
    if (nv < 1 || nv > 256 || nq < 1 || nq > 400 || rd16(src + 6u) || rd16(src + 8u) || rd32(src + 0x24u) != 1u ||
        !(s > 0.001f && s < 0.1f) || !in_ram(vp) || !in_ram(qp))
        return -1;
    for (i = 0; i < 512; i++) map[i] = -1;
    for (p = qp, i = 0; i < nq && p < qp + 4u * 1024u; p += 4u) {
        float b[4] = {1e9f, 1e9f, -1e9f, -1e9f}, x, y;
        int piece;
        w = rd32(p);
        if ((int32_t)w >> 8 == -1) continue; /* a texture's marker */
        i++;
        for (j = 0; j < 4; j++) {
            uint32_t v = rd8(p + (uint32_t)j);
            if ((int)v >= nv) return -1;
            w = rd32(vp + 4u * v), x = 256.0f + (float)pk_vx(w) * s, y = 208.0f - (float)pk_vy(w) * s;
            if (x < b[0]) b[0] = x;
            if (y < b[1]) b[1] = y;
            if (x > b[2]) b[2] = x;
            if (y > b[3]) b[3] = y;
        }
        if ((piece = pk_art_piece(panel, b)) < 0) continue;
        if (*q >= (int)(PK_ART_OBJ - 0x434u) / 4) return -1;
        for (j = 0; j < 4; j++) {
            uint32_t v = rd8(p + (uint32_t)j), key = v * 2u + (piece == 1);
            if (map[key] < 0) {
                if (*n >= 256) return -1;
                w = rd32(vp + 4u * v), x = 256.0f + (float)pk_vx(w) * s, y = 208.0f - (float)pk_vy(w) * s;
                pk_art_move(piece, mirror, &x, &y);
                wr32(vd + 4u * (uint32_t)*n, pk_venc((x - 256.0f) / sd, (208.0f - y) / sd, w));
                map[key] = (int16_t)(*n)++;
            }
            wr8(qd + 4u * (uint32_t)*q + (uint32_t)j, (uint8_t)map[key]);
        }
        (*q)++;
    }
    return *q - q0;
}
/* The copies' block: made (again) whenever it doesn't hold them (a first open, a savestate from another run). */
#define PK_ART_BLANK 0x40u /* 3.7.0: after the copies, a picture of one point and one quad on it (nothing drawn): in place
                           * of the frames and fills while another mod draws the page (pk_claimed) */
#define PK_ART_SIZE (16u + PK_ART_OBJS * PK_ART_OBJ + PK_ART_BLANK)
static uint32_t pk_art(void) {
    uint32_t b = g_api->guest_block ? (uint32_t)g_api->guest_block(g_mod, "picker art", PK_ART_SIZE, 16u) : 0, z;
    int g, k;
    /* the blocks sit below the game's 1 MB (OpenRAC's: 0xA0000 on): not in_ram's range (every build 3.4.0-3.4.2 gave up here) */
    if (!b || g_pk_art_bad || b < 0x1000u || b > 0x2000000u - PK_ART_SIZE) return 0;
    if (rd32(b) == 0x4B504D33u) return b + 16u; /* "3MPK" (3.7.0: with the blank; "2MPK" before) */
    for (g = 0; g < PK_ART_OBJS; g++) {
        uint32_t dst = b + 16u + (uint32_t)g * PK_ART_OBJ, head = 0;
        int n = 0, q = 0, got;
        float sd = 0.0f;
        for (k = 0; k < PK_ART_N; k++) {
            if (PK_ART_GROUP[k] != g) continue;
            if (!head && (head = pk_image(PK_ART_SRC[k])) != 0) sd = rdf(head + 0xCu) * PK_ART_KK;
            got = sd > 0.001f && sd < 0.1f ? pk_art_add(k, dst, sd, &n, &q) : -1;
            if (got < 1 || (k >= 4 && (k & 1 ? got < 10 : got != 3))) { /* a panel: its 3 fill quads, its frame's dozen */
                g_pk_art_bad = 1;
                logf_(OPENRAC_LOG_WARN, "Cosmetics Station: the vendor art isn't as expected (picture ", (int)PK_ART_SRC[k],
                      "): the vendor's own background is shown");
                return 0;
            }
        }
        for (k = 0; k < 0x30; k += 4) wr32(dst + (uint32_t)k, rd32(head + (uint32_t)k));
        wr16(dst, (uint16_t)n);
        wr16(dst + 2u, (uint16_t)q);
        wr32(dst + 0x10u, dst + 0x30u);
        wr32(dst + 0x14u, dst + 0x430u);
        wr32(dst + 0x430u, 0xFFFFFFFFu); /* the untextured quads' marker */
    }
    z = b + 16u + PK_ART_OBJS * PK_ART_OBJ; /* the blank: the fill's header, its point (0, 0) and a quad all on it */
    for (k = 0; k < 0x30; k += 4) wr32(z + (uint32_t)k, rd32(b + 16u + (uint32_t)k));
    wr16(z, 1u), wr16(z + 2u, 1u);
    wr32(z + 0x10u, z + 0x30u), wr32(z + 0x14u, z + 0x34u);
    wr32(z + 0x30u, 0xF0000000u), wr32(z + 0x34u, 0xFFFFFFFFu), wr32(z + 0x38u, 0u);
    wr32(b, 0x4B504D33u);
    return b + 16u;
}
/* The vendor's image table pointed at the copies (on), or back at its own pictures. The regular Armor Vendors never see
 * the copies: only while the picker is up, put back as soon as it isn't (pk_guard), and the level's own table comes back
 * with each level load. */
static void pk_art_swap(int on) { /* 3.7.0: on 2, the blank in their place */
    uint32_t ui = pk_ui(), t = in_ram(ui) ? ui + 0x8710u : 0, art = 0, e, z, to;
    int s, i;
    if (on && t && (art = pk_art()) != 0) {
        for (s = 0; s < 2; s++)
            for (i = 0; i < PK_ART_OBJS; i++)
                if ((e = pk_entry(t, PK_ART_IDS[s][i])) != 0 &&
                    rd32(e) != (to = on == 2 ? art + PK_ART_OBJS * PK_ART_OBJ : art + (uint32_t)i * PK_ART_OBJ)) {
                    if (g_pk_swap_t != t) g_pk_swap_old[s][i] = rd32(e);
                    wr32(e, to);
                }
        g_pk_swap_t = t;
        z = g_api->relocate_data(PK_SUB_FLAG[D - DISCS]) + 8u; /* g_shop_zoom_b: the scale it draws them at, open */
        if (rdf(z) != 1.0f && rdf(z) > 0.5f && rdf(z) < 2.0f) {
            if (g_pk_zoom_old < 0.0f) g_pk_zoom_old = rdf(z);
            wrf(z, 1.0f);
        }
        return;
    }
    if (g_pk_swap_t && g_pk_swap_t == t)
        for (s = 0; s < 2; s++)
            for (i = 0; i < PK_ART_OBJS; i++)
                if ((e = pk_entry(t, PK_ART_IDS[s][i])) != 0 && in_ram(g_pk_swap_old[s][i]) && rd32(e) != g_pk_swap_old[s][i])
                    wr32(e, g_pk_swap_old[s][i]);
    g_pk_swap_t = 0;
    if (g_pk_zoom_old >= 0.0f) {
        z = g_api->relocate_data(PK_SUB_FLAG[D - DISCS]) + 8u;
        if (rdf(z) == 1.0f) wrf(z, g_pk_zoom_old);
        g_pk_zoom_old = -1.0f;
    }
}

/* --- the description: scrolled as Up Your Arsenal's Armor Vendor scrolls its text box -------------------- *
 * UYA (rac3-decomp text_box_widget_draw; gui_table_create's text boxes, gui_textbox_set_scroll_timing(id, 240, 0,
 * 0.0005)): text taller than its box waits 240 sixtieths (stored as 200 frames), then rises 0.0005 x 5/6 of the screen's
 * height a frame until it has left the box's top, then starts again just under its bottom (0.005 of the screen), waits
 * 200 frames and rises again. A new text starts at the top. */
#define PK_SCROLL_WAIT 200
static struct {
    uint32_t text;
    int state, timer, once, h;
    float y;
} g_pk_scroll;
static void pk_scroll_step(float box, float screen) { /* once a frame */
    float speed = 0.0005f * 0.8333333f * screen;
    if ((float)g_pk_scroll.h <= box) {
        g_pk_scroll.y = 0.0f;
        return;
    }
    switch (g_pk_scroll.state) {
    case 0:
        if (--g_pk_scroll.timer > 0) break;
        g_pk_scroll.timer = 0, g_pk_scroll.state = 1;
        g_pk_scroll.once = 1; /* fallthrough */
    case 1:
        if ((float)g_pk_scroll.h + g_pk_scroll.y < 0.0f) g_pk_scroll.timer = 0, g_pk_scroll.state = 2; /* end wait 0 */
        g_pk_scroll.y -= speed;
        break;
    default:
        if (--g_pk_scroll.timer > 0) break;
        g_pk_scroll.timer = PK_SCROLL_WAIT, g_pk_scroll.state = 0;
        g_pk_scroll.y = box + 0.005f * screen;
        break;
    }
}

/* --- the screen --------------------------------------------------------------------------------------------------- */
typedef void (*pk_fb_fn)(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint32_t);
typedef struct {
    pk_box_fn box;
    pk_line_fn line;
    float ys, k;      /* the screen's lines a game unit down (416 NTSC, 448 PAL), the fade */
    uint32_t mem, at; /* the stack room for texts, and the next free byte */
} pk_ctx;
static int pk_x(float u) { return (int)(u * 16.0f + 0.5f); }
static int pk_y(const pk_ctx* c, float u) { return (int)(u * c->ys + 0.5f); }
static uint32_t pk_a(const pk_ctx* c, uint32_t rgba) { /* the fade on its alpha */
    return (uint32_t)((float)(rgba >> 24) * c->k + 0.5f) << 24 | (rgba & 0xFFFFFFu);
}
static void pk_box(const pk_ctx* c, float x0, float y0, float x1, float y1, uint32_t rgba) {
    c->box(pk_x(x0), pk_x(y0 * c->ys), pk_x(x1), pk_x(y1 * c->ys), pk_a(c, rgba), 1);
}
static void pk_line(const pk_ctx* c, float x0, float y0, float x1, float y1, uint32_t rgba) {
    c->line(pk_x(x0), pk_x(y0 * c->ys), pk_x(x1), pk_x(y1 * c->ys), (int32_t)pk_a(c, rgba), 1);
}
/* A stroke `w` thick (lines of a pixel side by side). */
static void pk_stroke(const pk_ctx* c, float x0, float y0, float x1, float y1, float w, uint32_t rgba) {
    float dx = x1 - x0, dy = (y1 - y0) * c->ys, l2 = dx * dx + dy * dy, l, nx, ny, t;
    int n = (int)(w / 0.7f) + 1, i;
    if (l2 < 1e-6f) return;
    for (l = 1.0f, i = 0; i < 12; i++) l = 0.5f * (l + l2 / l); /* its length */
    nx = -dy / l, ny = dx / l / c->ys;
    for (i = 0; i < n; i++) {
        t = n > 1 ? -w * 0.5f + w * (float)i / (float)(n - 1) : 0.0f;
        pk_line(c, x0 + nx * t, y0 + ny * t, x1 + nx * t, y1 + ny * t, rgba);
    }
}
static uint32_t pk_text(pk_ctx* c, const char* s) { /* a text into the stack room */
    uint32_t t = c->mem + c->at;
    int n;
    for (n = 0; s[n] && c->at + (uint32_t)n < 1000u; n++) wr8(t + (uint32_t)n, (uint8_t)s[n]);
    wr8(t + (uint32_t)n, 0);
    c->at += (uint32_t)n + 1u;
    return t;
}
static uint32_t pk_gs(uint32_t rgb) { /* 0xRRGGBB to the game's 0xAABBGGRR, opaque */
    return 0x80000000u | (rgb & 255u) << 16 | (rgb & 0xFF00u) | (rgb >> 16 & 255u);
}
static uint32_t pk_rgba(uint32_t fill) { /* 0xRRGGBBAA to the game's colour (alpha 0-0x80) */
    return ((fill & 255u) * 128u + 127u) / 255u << 24 | (pk_gs(fill >> 8) & 0xFFFFFFu);
}
#define PK_BLUE 0xF0C070u /* the HUD's blue (0xBBGGRR) */
#define PK_WHITE 0x80F0F0F0u
static void pk_tick(const pk_ctx* c, float x, float y) { /* a tick, its corner at (x, y) */
    pk_stroke(c, x - 3.0f, y - 3.0f, x, y, 1.6f, PK_WHITE);
    pk_stroke(c, x, y, x + 6.0f, y - 8.0f, 1.6f, PK_WHITE);
}
static void pk_frame4(const pk_ctx* c, float x0, float y0, float x1, float y1, float t, uint32_t rgba) { /* a frame */
    pk_box(c, x0 - t, y0 - t, x1 + t, y0, rgba);
    pk_box(c, x0 - t, y1, x1 + t, y1 + t, rgba);
    pk_box(c, x0 - t, y0, x0, y1, rgba);
    pk_box(c, x1, y0, x1 + t, y1, rgba);
}
/* Text in a box with the game's word wrap (text_draw_window_small: FontPrintWindow, its scissor the box), its top line
 * at y (sixteenths below it in sub). Returns its height (lines x line height). */
static int pk_window(pk_ctx* c, pk_window_fn window, float x0, float y0, float x1, float y1, float y, uint32_t rgba,
                     uint32_t text) {
    uint32_t w = c->mem + 32u;
    float top = y0 + y;
    int16_t f[12];
    float ty = top * c->ys;
    int n, yi = (int)ty;
    if (!text) return 0;
    if ((float)yi > ty) yi--;
    f[0] = (int16_t)pk_y(c, y0), f[1] = (int16_t)pk_y(c, y1), f[2] = (int16_t)x0, f[3] = (int16_t)x1, f[4] = (int16_t)(x0 + 4.0f); /* the text 4 in from its scissor: no glyph cut */
    f[5] = (int16_t)yi, f[6] = f[7] = 0, f[8] = (int16_t)pk_y(c, 16.0f), f[9] = 8, f[10] = 0;
    f[11] = (int16_t)((ty - (float)yi) * 16.0f); /* flags 8: drawn at y + sub / 16 */
    for (n = 0; n < 12; n++) wr16(w + 2u * (uint32_t)n, (uint16_t)f[n]);
    window(w, (uint64_t)pk_a(c, rgba), text, -1);
    return (int)((float)(int16_t)rd16(w + 14u) / c->ys + 0.5f);
}
/* 3.9.5: the description at 80 % (the user's: the game's window text, text_draw_window_small, is in its large font, and
 * cut words off: a word wider than its line FontPrintWindow breaks a letter or two past the line, which its scissor
 * cuts): the same font at PK_ABOUT_SCALE, or smaller when its widest word would not fit a line whole (never below
 * PK_ABOUT_LEAST), wrapped here by its glyphs' widths at that scale with 3 to spare (a new line at 1), each line by
 * FontPrintScaled in the box's scissor (VU1_setScissor, as FontPrintWindow sets it, then the whole screen again).
 * 4.0.0: `fit` (the right panel's recap and note: they don't scroll) shrinks it further till all of it is in the box.
 * y is where the full-size window's top line would be; its capitals stay where they were. Returns its height (lines x
 * line height, in the game's units); -1 without the game's pieces (the window then). */
#define PK_ABOUT_SCALE 0.8f
#define PK_ABOUT_LEAST 0.55f
static const uint32_t PK_GLYPHS_L[3] = {0x263B50u, 0x263B10u, 0x2638D0u}; /* g_font_glyphs_small: the large font's */
static const uint32_t PK_SCISSOR[3] = {0x2FC620u, 0x2FD4B0u, 0x2FD678u};   /* VU1_setScissor */
typedef void (*pk_scissor_fn)(int32_t, int32_t, int32_t, int32_t);
/* 4.0.0: the next line of `text` from i at scale k in `room` (as pk_about breaks them): its end in *end, where the next
 * starts returned; the text's end (0) returns -1. */
static int pk_wrap(uint32_t g, const char* text, int i, float room, float k, int* end) {
    int start = i, brk = -1;
    float w = 0.0f;
    uint8_t ch;
    for (;;) { /* the line: to its last space before the room runs out */
        float adv;
        ch = (uint8_t)text[i];
        if (ch < 2) break; /* the end, or a new line */
        if (ch == ' ') brk = i;
        adv = (float)(int8_t)rd8(g + 4u * ch + 3u) * k;
        if (w + adv > room && i > start) break;
        w += adv, i++;
    }
    if (ch < 2) return *end = i, ch ? i + 1 : -1;
    if (brk > start) return *end = brk, brk + 1;
    return *end = i, i; /* one word wider than the line */
}
static int pk_lines(uint32_t g, const char* text, float room, float k) {
    int i = 0, end, n = 0;
    while (i >= 0 && n < 64 && text[i]) i = pk_wrap(g, text, i, room, k, &end), n++;
    return n;
}
/* 4.0.0: the scale pk_about draws `text` at in a box x0-x1 by y0-y1 (`fit`: all of it in the box), the large font's
 * glyphs in *glyphs; 0 without them (the game's window then, at full size). The service gives it (msf_cosmetics.h). */
static const float PK_ABOUT_RECT[4] = {30.0f, 112.0f, 144.0f, 226.0f}, PK_RECAP_RECT[4] = {376.0f, 116.0f, 488.0f, 226.0f},
                   PK_NOTE_RECT[4] = {376.0f, 196.0f, 488.0f, 224.0f};
static float pk_fit(const char* text, const float box[4], int fit, uint32_t* glyphs) {
    uint32_t g = g_api->relocate_data(PK_GLYPHS_L[D - DISCS]);
    float room = box[2] - (box[0] + 4.0f) - 3.0f, k = PK_ABOUT_SCALE, word = 0.0f, widest = 0.0f;
    int i, sp, a;
    uint8_t ch;
    if (!text || g < 0x1000u || g > 0x2000000u - 1024u) return 0.0f;
    sp = (int8_t)rd8(g + 4u * ' ' + 3u), a = (int8_t)rd8(g + 4u * 'A' + 3u);
    if (sp <= 0 || sp > 24 || a <= sp || a > 40) return 0.0f; /* not the font's table */
    for (i = 0; i < 1024 && (ch = (uint8_t)text[i]) != 0; i++) { /* its widest word, at full size */
        if (ch < 2 || ch == ' ') word = 0.0f;
        else word += (float)(int8_t)rd8(g + 4u * ch + 3u);
        if (word > widest) widest = word;
    }
    if (widest * k > room) k = (room - 0.05f) / widest; /* (a hair under: no rounding tips its last letter over) */
    if (k < PK_ABOUT_LEAST) k = PK_ABOUT_LEAST;
    while (fit && k > PK_ABOUT_LEAST && (float)pk_lines(g, text, room, k) * 16.0f * k > box[3] - box[1] - 2.1f * k)
        k = k * 0.95f > PK_ABOUT_LEAST ? k * 0.95f : PK_ABOUT_LEAST; /* 4.0.0: all of it in the box */
    if (glyphs) *glyphs = g;
    return k;
}
static int pk_about(pk_ctx* c, const float box[4], float y, float sw, float sh, uint32_t rgba, uint32_t text, int fit) {
    pk_fps_fn fps = (pk_fps_fn)g_api->function_at(PK_FPS[D - DISCS]);
    pk_etd_fn etd = (pk_etd_fn)g_api->function_at(PK_ETD[D - DISCS]);
    pk_scissor_fn scissor = (pk_scissor_fn)g_api->function_at(PK_SCISSOR[D - DISCS]);
    uint32_t g = 0;
    float x0 = box[0], y0 = box[1], x1 = box[2], y1 = box[3], room = x1 - (x0 + 4.0f) - 3.0f, k, lh, top;
    int i = 0, lines = 0;
    uint64_t tex;
    const char* t = (const char*)(g_api->memory + text); /* (the port's texts too: the memory's view reaches them) */
    if (!text) return 0;
    if (!fps || !etd || !scissor || !((k = pk_fit(t, box, fit, &g)) > 0.0f)) return -1;
    lh = 16.0f * k, y += 2.1f * (1.0f - k);
    tex = etd(1);
    scissor((int32_t)x0, (int32_t)x1 - 1, pk_y(c, y0), pk_y(c, y1) - 1);
    while (i >= 0 && lines < 64 && t[i]) {
        int start = i, end;
        i = pk_wrap(g, t, i, room, k, &end);
        top = y0 + y + (float)lines * lh;
        if (end > start && top + lh >= y0 && top <= y1)
            fps(x0 + 4.0f, top * c->ys, (uint64_t)pk_a(c, rgba), text + (uint32_t)start, end - start, k, tex, g);
        lines++;
    }
    scissor(0, (int32_t)sw - 1, 0, (int32_t)sh - 1);
    return (int)((float)lines * lh + 0.5f);
}
static char g_pk_picked[3][48]; /* the look's version (the wrench), its protection, its helmet */
/* The right panel's recap in the steps without a grid: what was picked so far (4.0.0: written once, for the panel and
 * the service). */
static void pk_recap(char* recap, int size) {
    int n = str_cat(recap, 0, size, g_pk_picked[0]);
    if (g_sess > SESS_PROT && g_sess < SESS_WRENCH && g_pk_picked[1][0]) n = str_cat(recap, str_cat(recap, n, size, "\x01\x01Protection: "), size, g_pk_picked[1]);
    if (g_sess > SESS_HELM && g_sess < SESS_WRENCH && g_pk_picked[2][0]) str_cat(recap, str_cat(recap, n, size, "\x01\x01Helmet: "), size, g_pk_picked[2]);
}
/* A grid cell's two colours (0xRRGGBB, bit 24 set when known): a look version's (Import Looks'), a helmet's (its look
 * version's), a wrench finish's (3.8.0). */
static void pk_swatch(int i, uint32_t* a, uint32_t* b) {
    static const uint32_t FIN[3][2] = {{0, 0}, {0x1D9A122u, 0x18A6414u}, {0x1C8D2E0u, 0x18C96A8u}};
    *a = *b = 0;
    if (g_sess == SESS_LOOK) *a = g_srows[i].e->swatch[g_srows[i].c][0], *b = g_srows[i].e->swatch[g_srows[i].c][1];
    else if (g_sess == SESS_HELM) helm_swatch(g_srows[i].v, a, b);
    else if (g_srows[i].v >= 1 && g_srows[i].v <= 2) *a = FIN[g_srows[i].v][0], *b = FIN[g_srows[i].v][1];
}
/* The grid's cells: the X (the look as it is), then a swatch each version, empty after; the tick on the worn one. */
static void pk_grid(const pk_ctx* c, int cur, int worn, uint32_t pulse) {
    int i;
    for (i = 0; i < PK_CELLS; i++) {
        float x0 = 386.0f + 24.0f * (float)(i % PK_COLS), y0 = 118.0f + 28.0f * (float)(i / PK_COLS), x1 = x0 + 18.0f, y1 = y0 + 20.0f; /* 3.5.0: 3 lower, the tick under the panel's edge */
        if (i == cur) pk_frame4(c, x0, y0, x1, y1, g_pk_grid ? 2.0f : 1.0f, g_pk_grid ? pulse : 0x80000000u | PK_BLUE);
        if (i >= g_srow_n) {
            pk_box(c, x0, y0, x1, y1, 0x14000000u | PK_BLUE);
            continue;
        }
        if (i == 0) {
            pk_box(c, x0, y0, x1, y1, 0x14000000u | PK_BLUE);
            pk_stroke(c, x0 + 4.0f, y0 + 4.0f, x1 - 4.0f, y1 - 4.0f, 2.0f, 0x80000000u | PK_BLUE);
            pk_stroke(c, x1 - 4.0f, y0 + 4.0f, x0 + 4.0f, y1 - 4.0f, 2.0f, 0x80000000u | PK_BLUE);
        } else {
            uint32_t a, b;
            int n = 26, s;
            pk_swatch(i, &a, &b);
            if (!(a & 0x1000000u) || !(b & 0x1000000u)) a = 0x606870u, b = 0x3C4248u; /* Import Looks not run again yet */
            pk_box(c, x0, y0, x1, y1, pk_gs(a));
            for (s = 0; s <= n; s++) { /* the corner under the diagonal: lines along it */
                float f = (float)s / (float)n;
                pk_line(c, x1, y0 + f * (y1 - y0), x0 + f * (x1 - x0), y1, pk_gs(b));
            }
        }
        if (i == worn) pk_tick(c, x0 + 1.0f, y0 + 4.0f);
    }
}
/* The steps after the first (Protection, Helmet, Foot Items; the wrench's damage: the user's, all in this design): what
 * was picked so far. */
static void pk_note_pick(int sess, int r) {
    int i = sess == SESS_LOOK || sess == SESS_WRENCH ? 0 : sess == SESS_PROT ? 1 : sess == SESS_HELM ? 2 : -1, n;
    if (i < 0 || r < 0 || r >= g_srow_n) return;
    for (n = 0; n < 47 && g_row_name[r][n]; n++) g_pk_picked[i][n] = g_row_name[r][n];
    g_pk_picked[i][n] = 0;
    for (n = i + 1; n < 3 && i == 0; n++) g_pk_picked[n][0] = 0;
}
static uint32_t session_about(int r);
/* 3.5.0: a text in the medium font at `scale` (the tabs' names: 70 %), shrunk further to `fit` wide if it is wider (3.5.1:
 * the name bar's long names, which went to the game's "small" font: larger, lower), centred on cx but kept between lo and
 * hi, its letters' middle where the medium font's is at line yu (capitals rows 2.1 to 13.3 of its 16: 7.7 down). Full size
 * and in room: the game's text_draw_centered_medium, as before; so too without FontPrintScaled or the glyphs. */
#define PK_CAP_MID 7.7f
static void pk_text_at(pk_ctx* c, pk_text_fn medium, float cx, float lo, float hi, float yu, float scale, float fit, uint32_t rgba,
                       const char* s) {
    pk_fps_fn fps = (pk_fps_fn)g_api->function_at(PK_FPS[D - DISCS]);
    pk_etd_fn etd = (pk_etd_fn)g_api->function_at(PK_ETD[D - DISCS]);
    uint32_t g = g_api->relocate_data(PK_GLYPHS[D - DISCS]), i;
    float w = 0.0f, x;
    int y = pk_y(c, yu);
    if (!fps || !etd || g < 0x1000u || g > 0x2000000u - 1024u || rd8(g + 4u * ' ' + 3u) != 4 || rd8(g + 4u * 'A' + 3u) != 12) {
        medium((int32_t)cx, y, (uint64_t)pk_a(c, rgba), pk_text(c, s), -1);
        return;
    }
    for (i = 0; s[i]; i++)
        if ((uint8_t)s[i] < 8 || (uint8_t)s[i] > 15) w += (float)(int8_t)rd8(g + 4u * (uint8_t)s[i] + 3u);
    if (fit > 0.0f && w * scale > fit) scale = fit / w;
    if (scale < 0.5f) scale = 0.5f;
    w *= scale, x = cx - w * 0.5f;
    if (x + w > hi) x = hi - w;
    if (x < lo) x = lo;
    if (scale > 0.999f && x == cx - w * 0.5f) {
        medium((int32_t)cx, y, (uint64_t)pk_a(c, rgba), pk_text(c, s), -1);
        return;
    }
    fps(x, (float)y + PK_CAP_MID * (1.0f - scale) * c->ys, (uint64_t)pk_a(c, rgba), pk_text(c, s), -1, scale, etd(2), g);
}
static void pk_tab_name(pk_ctx* c, pk_text_fn medium, float cx, float lo, float hi, uint32_t rgba, const char* s) {
    pk_text_at(c, medium, cx, lo, hi, 63.0f, PK_TAB_SCALE, 0.0f, rgba, s);
}
static void pk_draw(void) {
    static const char* const STEP[7] = {0, 0, "Protection", "Helmet", "Foot Items", 0, "Damage"};
    uint32_t fill = 0, inside = 0x80442D00u;
    int claimed = pk_claimed(&fill), grid = pk_grid_step(); /* 3.7.0: another mod draws the page: only the fill and the strip here */
    pk_ctx c;
    pk_icon_fn icon = (pk_icon_fn)pk_fn(2);
    pk_sprite_fn sprite = (pk_sprite_fn)pk_fn(3);
    pk_text_fn medium = (pk_text_fn)pk_fn(5);
    pk_window_fn window = (pk_window_fn)pk_fn(6);
    pk_fb_fn fb = (pk_fb_fn)pk_fn(8);
    openrac_gaddr saved = 0;
    uint32_t v = vendor_at(), pulse, scr = g_api->relocate_data(PK_SCREEN[D - DISCS]), about;
    float sw = (float)(int32_t)rd32(scr), sh = (float)(int32_t)rd32(scr + 4u);
    int r = session_row(), worn, t, k, p, n, look = g_sess == SESS_LOOK, shown[PK_TABS], at, count, tabs = pk_tabs();
    c.box = (pk_box_fn)pk_fn(0), c.line = (pk_line_fn)pk_fn(1);
    if (!c.box || !c.line || !icon || !sprite || !medium || !window || !fb || r < 0 || g_pk_k <= 0.0f) return;
    if (sh < 300.0f || sh > 600.0f) sh = 416.0f;
    if (sw < 300.0f || sw > 1200.0f) sw = 512.0f;
    c.ys = sh / 416.0f, c.k = g_pk_k;
    c.mem = g_api->stack_push(1024, &saved), c.at = 64;
    p = (int)((rd32(v + 4) * 4u) & 63u) - 32;
    p = 64 + (p < 0 ? -p : p);
    pulse = 0x80000000u | (uint32_t)p * 0x10202u; /* the vendor's own pulsing highlight */
    if (claimed && (fill & 255u)) { /* its colour in the strip and the model window, under the icons (the model the game's, last) */
        uint32_t rgba = pk_rgba(fill);
        pk_box(&c, PK_STRIP_RECT[0], PK_STRIP_RECT[1], PK_STRIP_RECT[2], PK_STRIP_RECT[3], rgba);
        pk_box(&c, PK_WINDOW_RECT[0], PK_WINDOW_RECT[1], PK_WINDOW_RECT[2], PK_WINDOW_RECT[3], rgba);
    }
    if (pk_highlighted(&fill)) inside = pk_rgba(fill); /* 3.8.0: another mod's colour inside the strip's highlight */
    if (c.k < 0.999f) {
        g_api->stack_pop(saved);
        return;
    }
    if (claimed) goto strip;
    /* the top bar: the tabs (the one shown in the middle, its neighbours by L1 and R1), or the step */
    if (pk_tab_step()) {
        for (n = 0, t = 0; t < tabs; t++)
            if (g_pk_has[t]) shown[n++] = t;
        for (k = 0; k < n && shown[k] != g_pk_tab; k++) {}
        pk_tab_name(&c, medium, 256.0f, 0.0f, 512.0f, PK_WHITE, pk_tab_label(g_pk_tab));
        if (n > 1) { /* 3.5.0: L1 and R1 4 in (the user's green dot), the names with them, 2 clear of their boxes (4 to 23 of
                      * the 25 the prompt takes, centred) */
            uint32_t dim = 0x58000000u | PK_BLUE;
            if (k > 0) pk_tab_name(&c, medium, 128.0f, 84.0f + 11.0f + 2.0f, 512.0f, dim, pk_tab_label(shown[k - 1]));
            if (k + 1 < n) pk_tab_name(&c, medium, 384.0f, 0.0f, 428.0f - 8.0f - 2.0f, dim, pk_tab_label(shown[k + 1]));
            medium(84, pk_y(&c, 63.0f), (uint64_t)pk_a(&c, k > 0 ? PK_WHITE : 0x30000000u | PK_BLUE), pk_text(&c, "\x14"), -1);
            medium(428, pk_y(&c, 63.0f), (uint64_t)pk_a(&c, k + 1 < n ? PK_WHITE : 0x30000000u | PK_BLUE), pk_text(&c, "\x15"), -1);
        }
    } else
        medium(256, pk_y(&c, 63.0f), (uint64_t)pk_a(&c, PK_WHITE), pk_text(&c, STEP[g_sess]), -1);
    /* the left panel: the description, scrolled as UYA's */
    about = look ? look_about(g_srows[0].e) : session_about(r);
    {
        uint32_t key = look ? ((uint32_t)(uintptr_t)(const void*)g_srows[0].e & 0x7FFFFFF0u) + (uint32_t)g_pk_tab
                            : 0x80000000u | (uint32_t)g_sess << 16 | (uint32_t)g_pk_tab << 12 | (uint32_t)(grid ? g_pk_at : r);
        if (key != g_pk_scroll.text) { /* a new text: from the top, waiting first */
            g_pk_scroll.text = key, g_pk_scroll.state = 0, g_pk_scroll.timer = PK_SCROLL_WAIT, g_pk_scroll.once = 0;
            g_pk_scroll.y = 0.0f, g_pk_scroll.h = 0;
        }
    }
    if (about) {
        /* 3.5.0 (the user's green dot): the text's left edge 6 right (34), its first line's letters 2 px under the panel's
         * top (the scissor at its inner edge, 112; the line 1.6 above it: the font's capitals 2.1 down its cell), its right
         * 3 further (144) so no word is wider than the room left */
        n = pk_about(&c, PK_ABOUT_RECT, g_pk_scroll.y - 1.6f, sw, sh, PK_WHITE, about, 0); /* 3.9.5: 80 % */
        if (n < 0) n = pk_window(&c, window, 30.0f, 112.0f, 144.0f, 226.0f, g_pk_scroll.y - 1.6f, PK_WHITE, about);
        if (n > 0) g_pk_scroll.h = n;
    }
#ifndef LOOK_LIMIT_LIFTS
    if (!g_limit_lifted) /* 3.1.0: the imported looks need a newer OpenRAC here */
        if (pk_about(&c, PK_NOTE_RECT, 0.0f, sw, sh, 0x60000000u | PK_BLUE, pk_text(&c, LOOKS_OFF), 1) < 0)
            pk_window(&c, window, 376.0f, 196.0f, 488.0f, 224.0f, 0.0f, 0x60000000u | PK_BLUE, pk_text(&c, LOOKS_OFF)); /* 4.0.0 */
#endif
    /* the right panel: the look's versions (a helmet's colours, a wrench's finishes); after it, what was picked */
    worn = grid ? pk_worn_row() : -1;
    if (grid)
        pk_grid(&c, r, worn, pulse);
    else {
        char recap[160];
        uint32_t rt;
        pk_recap(recap, (int)sizeof recap);
        rt = pk_text(&c, recap);
        if (pk_about(&c, PK_RECAP_RECT, 0.0f, sw, sh, 0x80000000u | PK_BLUE, rt, 1) < 0) /* 4.0.0: as the */
            pk_window(&c, window, 376.0f, 116.0f, 488.0f, 226.0f, 0.0f, 0x80000000u | PK_BLUE, rt);    /* description, all in */
    }
    /* the name bar: Select, the name, Exit (Back in the grid) */
    pk_text_at(&c, medium, 256.0f, 0.0f, 512.0f, 274.0f, 1.0f, 190.0f, PK_WHITE, g_row_name[r]); /* 3.5.1: a long one shrunk to fit */
    medium(122, pk_y(&c, 274.0f), (uint64_t)pk_a(&c, PK_WHITE), pk_text(&c, "\x10 Select"), -1);
    medium(390, pk_y(&c, 274.0f), (uint64_t)pk_a(&c, PK_WHITE), pk_text(&c, grid && g_pk_grid ? "\x12 Back" : "\x12 Exit"), -1);
strip:
    /* the strip: as the Weapon Vendor's (DrawVendorItemSelectList): the highlight, the icons fading to its ends */
    at = grid ? g_pk_at : r, count = grid ? g_pk_n : g_srow_n;
    fb(229, pk_y(&c, 325.0f), 285, pk_y(&c, 381.0f), (int32_t)sw, (int32_t)sh, grid && g_pk_grid ? 0x80000000u | 0x605030u : pulse);
    fb(231, pk_y(&c, 327.0f), 283, pk_y(&c, 379.0f), (int32_t)sw, (int32_t)sh, inside);
    for (k = -4; k <= 4; k++) {
        int i = at + k, x = 237 + 56 * k, a0, a1;
        uint32_t col = c.mem + 16u, tint = 0xF0F0B0u;
        if (i < 0 || i >= count || x < 58 || x + 40 > 456) continue;
        a0 = 128 - (int)((float)(x - 2 > 256 ? x - 2 - 256 : 256 - (x - 2)) * 0.75f); /* the vendor's: its y + 2, y + 40 */
        a1 = 128 - (int)((float)(x + 36 > 256 ? x + 36 - 256 : 256 - (x + 36)) * 0.75f);
        a0 = (int)((float)(a0 < 0 ? 0 : a0) * c.k), a1 = (int)((float)(a1 < 0 ? 0 : a1) * c.k);
        if (g_sess == SESS_DMG && g_srows[i].v >= 3) tint = g_srows[i].v >= 6 ? 0xE0D2C8u : 0x22A1D9u; /* 3.8.0: Gold, Platinum */
        wr32(col, (uint32_t)a0 << 24 | tint), wr32(col + 8u, (uint32_t)a0 << 24 | tint);
        wr32(col + 4u, (uint32_t)a1 << 24 | tint), wr32(col + 12u, (uint32_t)a1 << 24 | tint);
        sprite(icon((int32_t)(grid ? g_pk_key[i] : g_row_key[i]), 0), x, pk_y(&c, 329.0f), 40, pk_y(&c, 40.0f), col);
        if (grid && pk_item_worn(i)) pk_tick(&c, (float)x + 33.0f, 340.0f);
    }
    g_api->stack_pop(saved);
}
/* Slot 0's draw (Menu_Extras' hook point, the level's own copy of it): in a station's picker it draws, once a frame,
 * and answers 0; anywhere else it is the front end's extras menu (or the pause menu's Special page), as it was. */
static int pk_live(void);
static int32_t menu_extras(void) {
    if (!g_pk_slot_on) return g_extras_original ? g_extras_original() : 0;
    if (g_level >= 0 && (int32_t)rd32(A_GAME_MODE) == 5 && g_pk_live_was && g_pk_drawn != (int)g_frame) {
        g_pk_drawn = (int)g_frame;
        pk_scroll_step(114.0f, 416.0f);
        pk_draw();
    }
    return 0;
}

/* --- each frame ------------------------------------------------------------------------------------------- */

/* The steps on this screen: the look, then Protection, Helmet and Foot Items (3.4.0); the wrench, then its damage
 * (3.8.0). */
static int pk_step(void) { return g_sess >= SESS_LOOK && g_sess <= SESS_DMG; }
static int pk_live(void) {
    return pk_step() && g_sess_written && armor_vendor() && g_srow_n > 0 && (int32_t)rd32(vendor_at() + V_COUNT) == g_srow_n;
}
static uint32_t pk_slot_at(void) { /* slot 0's draw, 0 without the UI */
    uint32_t ui = pk_ui();
    return in_ram(ui) ? ui + PK_SLOTS[D - DISCS] + 4u : 0;
}
static int pk_slot_ours(uint32_t a) { /* one of the mod's: a level's copy of Menu_Extras, or 3.3.0's */
    int l;
    if (!a) return 0;
    for (l = 0; l < 31; l++)
        if (a == PK_EXTRAS_LV[D - DISCS][l]) return 1;
    return a == PK_EXTRAS[D - DISCS];
}
static void pk_slot(int on) {
    uint32_t s = pk_slot_at(), ours = g_level >= 0 && g_level < 31 ? PK_EXTRAS_LV[D - DISCS][g_level] : 0;
    g_pk_slot_on = 0;
    if (!s) return;
    if (!on || !ours) {
        if (pk_slot_ours(rd32(s))) wr32(s, 0u);
        return;
    }
    if (rd32(s) == 0u || (pk_slot_ours(rd32(s)) && rd32(s) != ours)) wr32(s, ours);
    g_pk_slot_on = rd32(s) == ours; /* someone else's: left as it is, nothing hidden */
}
/* Each frame, first (on_frame): slot 0 let go of as soon as the picker isn't up (in play the slot is drawn too), and the
 * picker counted as closed (the next one opens afresh: its preview placed again). */
static void pk_unhide(void) { /* the vendor's own pictures back, once its screen has faded out */
    if (g_pk_swap_t && g_level >= 0 && (int32_t)rd32(A_GAME_MODE) == 5 && armor_vendor() && (int32_t)rd32(vendor_at()) == 2)
        return;
    pk_art_swap(0);
    g_pk_hidden = 0;
}
static void pk_guard(void) {
    if (g_level >= 0 && (int32_t)rd32(A_GAME_MODE) == 5 && pk_step()) return;
    if (g_pk_hidden) pk_unhide();
    if (g_pk_slot_on || pk_slot_ours(pk_slot_at() ? rd32(pk_slot_at()) : 0)) pk_slot(0);
    g_pk_live_was = 0;
}
static void pk_sound(void) { /* the vendor's own move sound: PlayMobySound(1, 17, the vendor) */
    pk_sound_fn play = (pk_sound_fn)pk_fn(7);
    uint32_t m = rd32(vendor_at() + 0x28);
    if (play && in_ram(m)) play(1, 17, m);
}
static void pk_show(int at) { /* a version (row) under the cursor: the preview made again */
    if (at < 0 || at >= g_srow_n) at = 0;
    refresh_preview(at);
    pk_sound();
}
static void pk_look(int at) { /* the strip's item `at` (a look, a helmet, a wrench) */
    if (at < 0 || at >= g_pk_n || at == g_pk_at) return;
    g_pk_at = at;
    pk_rows();
    pk_show(pk_version_shown());
}
static void pk_tab(int dir) {
    int t = g_pk_tab, n, k, c, tabs = pk_tabs(), w = g_sess == SESS_WRENCH ? wrench_row_worn() : -1;
    const look_entry* e = pk_worn(&c);
    for (n = 0; n < tabs; n++) {
        t = (t + dir + tabs) % tabs;
        if (g_pk_has[t]) break;
    }
    if (t == g_pk_tab) return;
    g_pk_tab = t, g_pk_grid = 0;
    if (g_sess == SESS_WRENCH) {
        pk_wrench_build(t);
        for (k = 0; k < g_pk_n && g_pk_item[k] != w; k++) {}
    } else {
        pk_build(t);
        for (k = 0; k < g_pk_n && g_pk_list[k] != e && look_twin(g_pk_list[k]) != e; k++) {}
    }
    g_pk_at = k < g_pk_n ? k : 0;
    pk_icons();
    pk_rows();
    pk_show(pk_version_shown());
}
/* The keys (pad hook: g_pk_btn): a press, or held a while (the vendor's own repeat). */
static void pk_keys(void) {
    uint32_t b = g_pk_btn, press = b & ~g_pk_was, dirs = PKB_LEFT | PKB_RIGHT | PKB_UP | PKB_DOWN;
    int r = session_row(), n = g_srow_n;
    g_pk_was = b;
    if (b & dirs) {
        if (press & dirs) g_pk_hold = 0;
        else if (++g_pk_hold >= 16 && (g_pk_hold - 16) % 5 == 0) press |= b & dirs;
    }
    if (!pk_grid_step()) { /* 3.5.1: Protection, Foot Items, the damage: Left and Right (the vendor's own Right needs its
                            * row of icons scrolled in, and its preview waits for that: hidden, it never moved right) */
        if ((press & PKB_LEFT) && r > 0) pk_show(r - 1);
        else if ((press & PKB_RIGHT) && r >= 0 && r + 1 < n) pk_show(r + 1);
        return;
    }
    if (press & (PKB_L1 | PKB_R1)) {
        if (pk_tab_step()) pk_tab(press & PKB_L1 ? -1 : 1);
        return;
    }
    if (!g_pk_grid) {
        if (press & PKB_LEFT) pk_look(g_pk_at - 1);
        else if (press & PKB_RIGHT) pk_look(g_pk_at + 1);
        else if (press & PKB_UP) g_pk_grid = 1, pk_sound();
        return;
    }
    if (press & PKB_TRI) g_pk_grid = 0, pk_sound();
    else if ((press & PKB_LEFT) && r % PK_COLS > 0) pk_show(r - 1);
    else if ((press & PKB_RIGHT) && r % PK_COLS < PK_COLS - 1 && r + 1 < n) pk_show(r + 1);
    else if ((press & PKB_UP) && r >= PK_COLS) pk_show(r - PK_COLS);
    else if (press & PKB_DOWN) {
        if (r + PK_COLS < n) pk_show(r + PK_COLS);
        else if (r / PK_COLS < (n - 1) / PK_COLS) pk_show(n - 1);
        else g_pk_grid = 0, pk_sound();
    }
}
/* In the vendor, each frame (stations_vendor_frame): the slot, the vendor's own pieces hidden, the keys, the preview. */
static void pk_frame(void) {
    int live = pk_live();
    uint32_t v = vendor_at();
    if (!live) {
        if (g_pk_hidden) pk_unhide();
        if (g_pk_live_was) pk_slot(0);
        g_pk_live_was = 0;
        return;
    }
    if (!g_pk_live_was) g_pk_exact = 0, g_pk_tries = 0, g_pk_told = 0, g_pk_btn = g_pk_was = 0;
    g_pk_live_was = 1;
    {
        float f = rdf(g_api->relocate_data(PK_SUB_FLAG[D - DISCS]));
        if (!(f >= 0.0f)) f = 0.0f;
        if (f > 1.0f) f = 1.0f;
        g_pk_k = (int32_t)rd32(v) == 2 ? 1.0f - f : f; /* the vendor's own fade, in as it opens, out as it closes */
    }
    pk_fit_apply();
    if (g_pk_hooked) pk_slot(1);
    if (!g_pk_slot_on && g_pk_hidden) pk_unhide(); /* the slot lost (someone else's, a level without the copy) */
    if (g_pk_slot_on) {
        uint32_t text = rd32(v + 0x3C);
        int n;
        g_pk_hidden = 1;
        pk_art_swap(pk_claimed(0) ? 2 : 1); /* its pictures the picker's: drawn by the vendor (the vendor's own if they
                                            * couldn't be made; 3.7.0: none while another mod draws the page) */
        wr32(v + V_SCROLL, 1000u); /* its row of icons past its scissor (48-298) */
        wr32(v + 0x64, 0u);        /* its scrolling text: spaces, from the start */
        if (in_ram(text) && rd8(text) != ' ')
            for (n = 0; n <= 48; n++) wr8(text + (uint32_t)n, n < 48 ? ' ' : 0);
    }
    if ((int32_t)rd32(v) != 2) pk_keys();
}
/* 3.5.1: after a row is written and its preview made (refresh_preview), in the same frame: the vendor's row of icons
 * hidden again and the preview placed, so the next frame never shows them as the vendor has them (a frame of its icons,
 * and of Ratchet at its own place, each time a look or version changed). */
static void pk_hold(void) {
    if (!g_pk_slot_on || !pk_step() || !pk_live()) return;
    wr32(vendor_at() + V_SCROLL, 1000u);
    pk_fit_apply();
}
/* The pad (port 0): while the picker has the screen, the D-pad, the left stick, L1 and R1 are its own; Triangle too while
 * the grid has the cursor (and until it is let go). */
static int pk_pad(uint8_t* report, int size) {
    uint32_t b = 0;
    int k;
    if (!g_pk_live_was || !pk_step() || (int32_t)rd32(A_GAME_MODE) != 5) { /* 3.5.1: all its steps (Cross and Triangle the vendor's) */
        g_pk_btn = 0, g_pk_tri_held = 0;
        return 0;
    }
    if (!(report[0] & 0x80)) b |= PKB_LEFT;
    if (!(report[0] & 0x20)) b |= PKB_RIGHT;
    if (!(report[0] & 0x10)) b |= PKB_UP;
    if (!(report[0] & 0x40)) b |= PKB_DOWN;
    if (size >= 6) {
        if (report[4] < 0x40) b |= PKB_LEFT;
        if (report[4] > 0xC0) b |= PKB_RIGHT;
        if (report[5] < 0x40) b |= PKB_UP;
        if (report[5] > 0xC0) b |= PKB_DOWN;
        report[4] = report[5] = 0x80;
    }
    if (!(report[1] & 0x04)) b |= PKB_L1;
    if (!(report[1] & 0x08)) b |= PKB_R1;
    report[0] |= 0xF0;
    report[1] |= 0x0C;
    for (k = 6; k < size && k < 16; k++)
        if (k <= 9 || k >= 14) report[k] = 0; /* their pressures */
    if (!(report[1] & PAD_TRIANGLE) && pk_grid_step() && (g_pk_grid || g_pk_tri_held)) {
        b |= PKB_TRI;
        g_pk_tri_held = 1;
        report[1] |= PAD_TRIANGLE;
    } else if (report[1] & PAD_TRIANGLE)
        g_pk_tri_held = 0;
    g_pk_btn = b;
    return 1;
}
