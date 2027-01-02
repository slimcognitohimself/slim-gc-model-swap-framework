/* Model Swap Framework: the Cosmetics Station service (3.7.0, included by model_swap.c after stations.h).
 *
 * "rac2-model-swap-framework/cosmetics" (include/msf_cosmetics.h, the header other mods build with), made to what
 * glawks' Native+ UI asked for: what the picker shows (state, item), and "I'm drawing this page" (claim), renewed each
 * frame, lapsing after one without it. While it holds, the picker draws only the fill and the strip (pk_draw), and the
 * vendor its blank in place of the frames (pk_frame). Only reads the picker's own state, the same it draws from.
 * 3.8.0: the ship's wrench menu is the picker's too (steps 5 and 8), the helmets have a grid, and highlight() (glawks')
 * colours the inside of the strip's highlight while a claim holds. 4.0.0 (version 2): the station's style, how the texts
 * are laid out (their boxes, sizes as pk_fit works them out, the description's scroll, the recap as pk_recap writes it),
 * the versions' names, and each item's painted icon (its name and art). */

static uint32_t g_claim_frame, g_claim_fill; /* the frame of the last claim (0 none) and its colour (0xRRGGBBAA) */
static uint32_t g_hl_frame, g_hl_fill;       /* 3.8.0: the same for highlight() */

static int pk_claimed(uint32_t* fill) {
    int on = g_claim_frame && (uint32_t)g_frame - g_claim_frame <= 1u; /* this frame or the one before */
    if (fill) *fill = on ? g_claim_fill : 0;
    if (!on) g_claim_frame = 0;
    return on;
}
static int pk_highlighted(uint32_t* fill) { /* while a claim holds: highlight()'s colour, asked this frame or the one before */
    int on = g_hl_frame && (uint32_t)g_frame - g_hl_frame <= 1u && pk_claimed(0);
    if (fill) *fill = on ? g_hl_fill : 0;
    if (!on) g_hl_frame = 0;
    return on;
}

static int32_t svc_station(void) {
    static const int32_t STEP[7] = {MSF_STEP_NONE, MSF_STEP_LOOK, MSF_STEP_PROTECTION, MSF_STEP_HELMET, MSF_STEP_FEET,
                                    MSF_STEP_WRENCH, MSF_STEP_WRENCH_DAMAGE};
    if (g_level < 0 || (int32_t)rd32(A_GAME_MODE) != 5 || !armor_vendor() || g_sess <= SESS_NONE || g_sess > SESS_DMG)
        return MSF_STEP_NONE;
    return STEP[g_sess];
}
static int svc_shown(void) { return pk_step() && g_pk_slot_on && pk_live(); }

static int32_t svc_claim(struct openrac_mod* caller, uint32_t fill) {
    int32_t step = svc_station();
    (void)caller;
    if (!step || !svc_shown()) return 0;
    g_claim_frame = (uint32_t)g_frame ? (uint32_t)g_frame : 1u, g_claim_fill = fill;
    return 1;
}
static int32_t svc_highlight(struct openrac_mod* caller, uint32_t fill) {
    (void)caller;
    if (!svc_station() || !svc_shown() || !pk_claimed(0)) return 0;
    g_hl_frame = (uint32_t)g_frame ? (uint32_t)g_frame : 1u, g_hl_fill = fill;
    return 1;
}
/* 3.8.0: a helmet group's name in the strip: its first helmet's (Magnaplate for Up Your Arsenal's). */
static const char* svc_helm_name(int g) {
    int i;
    for (i = 0; i < g_hm_n; i++)
        if (g_hm_group[i] == g) return g_hm[i] == 1 ? "None" : g_helmet_text[g_hm[i] ? g_hm[i] - 1 : 0];
    return "";
}

/* A game address of a text (the game's, or the port's guest_text: below 1 MB or past the game's 32) as a string. */
static const char* svc_text(uint32_t a) { return a ? (const char*)(g_api->memory + a) : 0; }

static int32_t svc_state(msf_cosmetics_state* out) {
    static const char* const TITLE[7] = {0, 0, "Protection", "Helmet", "Foot Items", 0, "Damage"};
    static char recap[160];
    msf_cosmetics_state s;
    int32_t step = svc_station();
    int r = session_row(), grid = pk_grid_step(), k, n, shown[PK_TABS];
    uint32_t size;
    float f;
    if (!out || out->size < 8u) return 0;
    size = out->size < (uint32_t)sizeof s ? out->size : (uint32_t)sizeof s;
    for (k = 0; k < (int)sizeof s; k++) ((unsigned char*)&s)[k] = 0;
    s.size = out->size, s.step = step, s.cell_worn = -1;
    if (step) {
        s.shown = svc_shown();
        s.fade = s.shown ? g_pk_k : 0.0f;
        if (pk_tab_step()) { /* as pk_draw shows them */
            s.tab = g_pk_tab, s.tab_current = pk_tab_label(g_pk_tab);
            for (n = 0, k = 0; k < pk_tabs(); k++)
                if (g_pk_has[k]) shown[n++] = k;
            for (k = 0; k < n && shown[k] != g_pk_tab; k++) {}
            if (k < n) {
                s.tab_prev = k > 0 ? pk_tab_label(shown[k - 1]) : 0;
                s.tab_next = k + 1 < n ? pk_tab_label(shown[k + 1]) : 0;
            }
        }
        s.tab_keys[0] = "\x14", s.tab_keys[1] = "\x15";
        if (TITLE[g_sess]) {
            s.title = TITLE[g_sess];
            for (k = 0; k < 3; k++) s.picked[k] = g_sess == SESS_DMG ? (k ? "" : g_pk_picked[0]) : g_sess >= k + 2 ? g_pk_picked[k] : "";
        }
        if (r >= 0 && r < g_srow_n) s.about = svc_text(session_about(r)), s.name = g_row_name[r];
#ifndef LOOK_LIMIT_LIFTS
        if (step <= MSF_STEP_FEET && !g_limit_lifted) s.note = LOOKS_OFF;
#endif
        if (grid) {
            s.grid = g_pk_grid;
            s.cells = g_srow_n < MSF_CELLS ? g_srow_n : MSF_CELLS;
            s.cell = r, s.cell_worn = pk_worn_row();
            for (k = 0; k < s.cells; k++) {
                uint32_t a, b;
                s.cell_kind[k] = k ? MSF_CELL_COLOURS : MSF_CELL_AS_IS;
                if (!k) continue;
                pk_swatch(k, &a, &b);
                if (!(a & 0x1000000u) || !(b & 0x1000000u)) a = 0x606870u, b = 0x3C4248u; /* as pk_grid draws it */
                s.cell_colour[k][0] = a & 0xFFFFFFu, s.cell_colour[k][1] = b & 0xFFFFFFu;
            }
        }
        s.prompt[0] = "\x10 Select", s.prompt[1] = grid && g_pk_grid ? "\x12 Back" : "\x12 Exit";
        s.items = grid ? g_pk_n : g_srow_n;
        s.item = grid ? g_pk_at : r;
        for (k = 0; k < 4; k++) s.strip_rect[k] = PK_STRIP_RECT[k], s.window_rect[k] = PK_WINDOW_RECT[k];
        s.preview[0] = 256.0f, s.preview[1] = PK_BOX_Y, s.preview[2] = PK_BOX_H;
        /* 4.0.0 (version 2) */
        s.style = g_sess >= SESS_LOOK && g_sess <= SESS_FEET ? (g_pods_on ? MSF_STYLE_MODERN : MSF_STYLE_CLASSIC) : MSF_STYLE_NONE;
        for (k = 0; k < 4; k++)
            s.about_rect[k] = PK_ABOUT_RECT[k], s.recap_rect[k] = PK_RECAP_RECT[k], s.note_rect[k] = PK_NOTE_RECT[k];
        if (s.about) s.about_scale = (f = pk_fit(s.about, PK_ABOUT_RECT, 0, 0)) > 0.0f ? f : 1.0f;
        s.about_scroll = g_pk_scroll.y;
        if (!grid) {
            pk_recap(recap, (int)sizeof recap);
            s.recap = recap, s.recap_scale = (f = pk_fit(recap, PK_RECAP_RECT, 1, 0)) > 0.0f ? f : 1.0f;
        }
        if (s.note) s.note_scale = (f = pk_fit(s.note, PK_NOTE_RECT, 1, 0)) > 0.0f ? f : 1.0f;
        for (k = 0; grid && k < s.cells; k++) s.cell_name[k] = g_row_name[k];
    }
    for (k = 0; k < (int)size; k++) ((unsigned char*)out)[k] = ((const unsigned char*)&s)[k];
    return step;
}

static int32_t svc_item(int32_t index, msf_cosmetics_item* out) {
    msf_cosmetics_item it;
    int32_t step = svc_station();
    int grid = pk_grid_step(), k;
    uint32_t size;
    if (!out || out->size < 8u || !step || index < 0 || index >= (grid ? g_pk_n : g_srow_n)) return 0;
    it.size = out->size;
    it.name = g_sess == SESS_LOOK ? look_title(g_pk_list[index]) : g_sess == SESS_HELM ? svc_helm_name(g_pk_item[index])
            : g_sess == SESS_WRENCH ? WRENCHES[g_pk_item[index]].name : g_row_name[index];
    it.icon = (int32_t)(grid ? g_pk_key[index] : g_row_key[index]);
    it.worn = grid && pk_item_worn(index);
    it.icon_name = 0, it.icon_art = mi_painted((uint32_t)it.icon, &it.icon_name); /* 4.0.0 */
    if (!it.icon_art) it.icon_name = 0;
    size = out->size < (uint32_t)sizeof it ? out->size : (uint32_t)sizeof it;
    for (k = 0; k < (int)size; k++) ((unsigned char*)out)[k] = ((const unsigned char*)&it)[k];
    return 1;
}

static const msf_cosmetics g_svc = {sizeof(msf_cosmetics), svc_station, svc_claim, svc_state, svc_item, svc_highlight};
