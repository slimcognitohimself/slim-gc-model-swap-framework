/* showroom.h (2.13.0): Showroom Star Explorer, a separate mod before, now part of MSF.
 *
 * Always:
 * - Paint 17, the game's finished but unlisted paint, is Showroom Silver: its picture (assets/showroom_silver.png in
 *   the mod's folder) is linked into every level's folder as textures/ship_paint_17.png (alt_install), so the game's
 *   own paint 17 is never drawn. The Ship Shack lists it right after Blargian Red (Vendor_Preview: an entry added
 *   to the list the game built, so the game's own preview, purchase and save handle it); its name is the unused
 *   text "Pokitaru Purple" (Blargian Red's id + 2), answered "Showroom Silver"; its icon colour goes in the paint
 *   colour table's spare pair.
 * - Blargian Red and the Split Nose need no skill points (level 24's skill column), so a ship can go back to
 *   both for the usual 5 Raritanium.
 * The launcher's Starting Ship choice (read only at New Game, so a save keeps its ship; Star Explorer: the game's):
 * - showroom: New Game starts with the showroom Star Explorer: Split Nose 0x1, Hi-Lift Wings 0x4, Triple
 *   Boost Acceleration Engine 0x10, Fusion Laser Cannons 0x40, Mega-Mine Launcher 0x100, Multi-Torpedo Launcher
 *   0x800 and Showroom Silver.
 * - aphelion: New Game starts with the Aphelion in its own colours. */
#define SR_TEXT_SILVER (SR_TEXT_RED[D - DISCS] + 2)
#define SR_SILVER (17u << 16)
#define SR_PARTS 0x955u
#define SR_ICON_RED 0x00152056u
#define SR_ICON_SILVER 0x007A7670u /* R 0x70, G 0x76, B 0x7A */
static const int32_t SR_TEXT_RED[3] = {0x30BF, 0x2F55, 0x0FE2}; /* Blargian Red's name id: v1.01, v2.00, PAL */
static openrac_rac2_Save_NewGame g_new_game_original;
static int starting_ship(const char* value);

static uint32_t showroom_text(int32_t id) {
    return id == SR_TEXT_SILVER ? long_text("Showroom Silver", SLOT_NAME) : 0;
}

/* The game's paint list (not Browse Customs'): Showroom Silver after Blargian Red (or before the first paint),
 * unless it is worn (the game leaves the worn one out too) or there already. The cursor stays on its entry. */
static void showroom_list(void) {
    uint32_t ui = vendor_at(), list = ui + V_ENTRIES, count = rd32(ui + V_COUNT), i, k, at;
    uint32_t from = 0xFFFFFFFFu, red = 0xFFFFFFFFu, cursor;
    if (rd32(ui + V_MODE) != 2 || count >= ENTRIES_MAX || (ship_word() & SHIP_PAINT_MASK) == SR_SILVER) return;
    for (i = 0; i < count; i++) {
        uint32_t e = list + ENTRY_BYTES * i;
        if (rd32(e + 8) != SHIP_PAINT_MASK || rd32(e + 24) == CHROME_TEXT) continue;
        if (rd32(e + 12) == SR_SILVER) return;
        if (from == 0xFFFFFFFFu) from = i;
        if (rd32(e + 12) == 0) red = i;
    }
    at = red != 0xFFFFFFFFu ? red + 1 : from != 0xFFFFFFFFu ? from : count;
    for (i = count; i > at; i--)
        for (k = 0; k < ENTRY_BYTES; k += 4) wr32(list + i * ENTRY_BYTES + k, rd32(list + (i - 1) * ENTRY_BYTES + k));
    k = from == 0xFFFFFFFFu ? 0 : list + ENTRY_BYTES * (from < at ? from : from + 1); /* icon and price as the others */
    wr32(list + at * ENTRY_BYTES + 0, k ? rd32(k) : 0);
    wr32(list + at * ENTRY_BYTES + 4, k ? rd32(k + 4) : 5);
    wr32(list + at * ENTRY_BYTES + 8, SHIP_PAINT_MASK);
    wr32(list + at * ENTRY_BYTES + 12, SR_SILVER);
    wr32(list + at * ENTRY_BYTES + 16, k ? rd32(k + 16) : 0);
    wr32(list + at * ENTRY_BYTES + 20, showroom_text(SR_TEXT_SILVER));
    wr32(list + at * ENTRY_BYTES + 24, (uint32_t)SR_TEXT_SILVER);
    wr32(ui + V_COUNT, count + 1);
    cursor = rd32(ui + V_CURSOR);
    if (cursor >= at && cursor < count) wr32(ui + V_CURSOR, cursor + 1);
}

/* In the Ship Shack, while level 24's tables hold the game's values (a level load brings them back): the skill
 * column (36 rows; row 17 the Scoop Nose 18, row 18 the Split Nose 26, rows 19-21 3 each confirm it) and the
 * paint icons' colours (17 pairs, then a spare {0, 0}, then another table whose first id is 1). */
static void showroom_frame(void) {
    uint32_t t = C->options + 5u * 0x90u, c = C->icons;
    if (!in_shack() || g_customs) return;
    if (rd32(t + 17 * 4) == 18 && rd32(t + 20 * 4) == 3 && rd32(t + 21 * 4) == 3) {
        if (rd32(t + 18 * 4) == 26) wr32(t + 18 * 4, 0), LOG("the Split Nose needs no skill points");
        if (rd32(t + 19 * 4) == 3) wr32(t + 19 * 4, 0), LOG("Blargian Red needs no skill points");
    }
    if (rd32(c) == (uint32_t)SR_TEXT_RED[D - DISCS] && rd32(c + 4) == SR_ICON_RED && rd32(c + 17 * 8) == 0 &&
        rd32(c + 18 * 8) == 1) {
        wr32(c + 17 * 8 + 4, SR_ICON_SILVER);
        wr32(c + 17 * 8, (uint32_t)SR_TEXT_SILVER);
    }
}

/* New Game: the disc's default save just loaded; the starting ship on it before its first level. */
static void new_game(void) {
    const ship_entry* s = ship_code(APH_CODE, 0);
    uint32_t w;
    g_new_game_original();
    w = ship_word();
    if (starting_ship("showroom") && (w & 0x1FFFFFu) == 0) {
        wr32(C->ship, w | SR_PARTS | SR_SILVER);
        LOG("New Game: the showroom Star Explorer");
    } else if (starting_ship("aphelion") && s && s->made) {
        w = (w & ~SHIP_BITS) | ((uint32_t)APH_CODE << SHIP_SHIFT);
        if (s->own) w = (w & 0x00FFFFFFu) | ((uint32_t)OWN_PAINT << 24);
        wr32(C->ship, w);
        LOG("New Game: the Aphelion");
    }
}

/* The Starting Ship setting (a choice: star_explorer, showroom, aphelion; more ships can be added to it). */
static int starting_ship(const char* value) { return setting_is("starting_ship", value); }
