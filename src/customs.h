/* Model Swap Framework: Slim's Customs' ship paints (included by model_swap.c).
 *
 * Import Looks makes, for each paint of a Slim's Customs pack, a copy of every class that wears the ship's
 * paint (the hulls, the Ship Shack's parts, the parked ship's) whose texture is that paint. The levels'
 * classes.json put the worn paint's copies in place of those classes, so the game itself never sees a paint
 * past its 18.
 *
 * - A new paint (Slim's Customs slot 18 and up) is worn through the ship word's top byte (bits 24-31,
 *   1-255: the catalogue's paint number). The game keeps paint bits 16-20 as they were and ignores the
 *   rest (its loaders read the low five bits), and the word goes with the game's own save.
 * - A paint replacing one of the game's (slot 0-17) is drawn whenever that paint is worn, and named in
 *   its place in the Ship Shack.
 * - The Ship Shack (level 24): its vendor's notice gets "Square Browse Customs."; Square opens the Ship
 *   Shack's own menu with only the new paints (each its raritanium price; locked by skill points as the
 *   game locks its own). Its preview shows the ship as it is; a paint bought shows from the next level load. Its own preview, purchase dialog and save code run on them: each entry is a
 *   paint entry (mask 0x1F0000) keeping the paint worn; after the game's preview the mod puts the paint's
 *   number in the preview word's top byte, which the purchase stores. A game paint's preview word gets
 *   0 there, so buying a game paint takes a new one off.
 * - Ships (2.9.0): whole ships for the Star Explorer, made by Import Looks (msf_ships.py) from the player's own
 *   games, each in every paint; sold in Browse Customs too (see SHIPS_MAX). */

#define PAINTS_MAX 64
#define PAINT_CLASSES 27
#define PAINT_TEXT 0x7E00    /* a new paint's name: text id PAINT_TEXT + its number */
#define LEVEL_SHIP_SHACK 24
#define SHACK_MOBY 4873      /* the Ship Shack's vendor (OpenVendorMenu opens its parts and paints for it) */
#define SHIP_PAINT_MASK 0x1F0000u
#define ENTRY_BYTES 0x1Cu    /* icon, price, mask, value, extra, name string, name id */
#define ENTRIES_MAX 54
#define V_EQUIP 0x4Cu        /* the preview's ship word: (ship & ~mask) | value; the purchase stores it */
#define ICON_PAIRS 17
#define V_OBJECTS 0x2Cu      /* the preview's models (moby records, 0x100 bytes) and their count */
#define V_OBJECT_COUNT 0x34u

/* The classes wearing the ship's paint, in every extracted level (OpenRAC's export of all three discs):
 * hull 0 (3412) and hulls 1-2 (the port's 6031, 6032), the wreck on Tabora (3512), the Ship Shack's
 * noses, and every other part. */
static const int PAINT_ORIG[PAINT_CLASSES] = {3412, 6031, 6032, 3512, 4305, 4306, 4307, 4308, 4309, 4310, 4311,
    4312, 4313, 4314, 4315, 4316, 4317, 4318, 4319, 4320, 4321, 4322, 4324, 4325, 4742, 4743, 4744};

/* Ships (2.9.0): whole ships for the Star Explorer, made by Import Looks (msf_ships.py) from the player's own games
 * (catalogue ship|code|key|price|name, sclass|code|paint|class|scale with paint g0-g17, m<n> or o (2.9.2: its own
 * colours, then their icon colour), sempty|part|class, sthrust: its engines). Each is a model on the hull's skeleton
 * (its seat on the Star Explorer's), in every paint: its own colours, the game's 18 and every new one. Worn through the ship word's bits 21-23 (the game uses none of them; its
 * own parts stay as bought and keep working): the ship's code, 1-7 (4 is none: 2.8.0's Praetorian Nose was bit
 * 23; 1-3 and 5, Ratchet & Clank's four ships, were set aside in 2.12.0: a code with no ship made is none).
 * While one is worn the levels' classes.json draw the hulls (the flown and parked one, 3412/6031/6032, and the
 * Ship Shack's previews 4305-4307) as it, and every other part of the Star Explorer (4308-4325, 4742-4744) as
 * nothing; Tabora's wreck (3512) as hers (2.15.5: moby_<c>_wreck.glb, Import Looks' msf_ships.py wreck_prims; the
 * Star Explorer's in the worn paint where it wasn't made). Sold in Browse Customs, first: each its price, its own
 * icon (ship_icons.h); a free "Star Explorer" entry while one is worn takes it off. Their entries are paints' (mask
 * 0x1F0000: the whole ship's camera, the paint kept); Cross puts the ship's code in the preview word's bits 21-23,
 * which the purchase stores. */
#define SHIPS_MAX 6
#define SHIP_CODES (1 << 6) /* the ships worn now: the Aphelion (an older catalogue's other ships are left out) */
#define SHIP_SHIFT 21
#define SHIP_BITS (7u << SHIP_SHIFT)
#define SHIP_TEXT 0x7DF0      /* a ship's name: SHIP_TEXT + its code; SHIP_TEXT itself the Star Explorer's */
#define GAME_PAINTS 18
#define EMPTY_MAX 24
#define HULL_KEY 10000        /* paint_orig of a ship's class: a hull, the game's by the nose shown */
static int is_hull(int c) { return (c >= 4305 && c <= 4307) || c == 3412 || c == 6031 || c == 6032 || c == HULL_KEY; }
#define THRUST_ROWS 7
typedef struct {
    int code, price, made;
    char name[32];
    int game[GAME_PAINTS];          /* its class in the game's paints 0-17 */
    int msf_n[PAINTS_MAX], msf_c[PAINTS_MAX], msf_count; /* in the new paints (by number) */
    int own;                        /* in its own colours (Original Colors, 2.9.2), 0 none */
    uint32_t own_icon;              /* their icon colour, 0x00BBGGRR */
    float glow[THRUST_ROWS][4], flame[3][4], puff[3]; /* its engines (sthrust lines, thrust_frame) */
    int n_glow, n_flame, n_puff;
} ship_entry;
static ship_entry g_ships[SHIPS_MAX];
static int g_ship_count;
static char g_ship_scale[24];
static int g_empty_from[EMPTY_MAX], g_empty_to[EMPTY_MAX], g_empty_n; /* each part's stand-in with nothing to draw */
static char g_empty_scale[EMPTY_MAX][24]; /* its scale ("1" for nothing; a thruster's own with the ship's fire, 2.13.2) */
static ship_entry* ship_code(int code, int create) {
    int k;
    for (k = 0; k < g_ship_count; k++)
        if (g_ships[k].code == code) return &g_ships[k];
    if (!create || g_ship_count >= SHIPS_MAX || !(SHIP_CODES >> code & 1)) return 0;
    g_ships[g_ship_count].code = code;
    return &g_ships[g_ship_count++];
}
/* 2.14.2, the wings opening at the take-off (the user: from the first frame the ship moves, open when she stops in the
 * air). Her class has the Star Explorer's four joints and no more, so her plates (each with its hinge rods and gun)
 * ride the Star Explorer's wing part instead, which the game draws twice with the ship (the second mirrored: her right
 * plates are her left ones mirrored, on the same texels) and which has two joints, one a plate: swing lines from
 * Import Looks, a part a line (its model's suffix, scale, its joint 1's place, the hinges along x and the turns, and
 * twice her middle's y: the mirror is the part's, about its own middle). Parked she wears her hull without them. */
#define SWING_MAX 4
typedef struct {
    int code, part;
    char suffix[8], scale[24];
    float j1[3], up[2], lo[2], turn_up, turn_lo, mirror; /* the part's units */
} swing_entry;
static swing_entry g_swing[SWING_MAX];
static int g_swing_n;
static int empty_of(int part) {
    int k;
    for (k = 0; k < g_empty_n; k++)
        if (g_empty_from[k] == part) return g_empty_to[k];
    return 0;
}

typedef struct {
    int n, slot, price, skill;
    uint32_t icon;              /* 0x00BBGGRR */
    char name[40];
    int copy[PAINT_CLASSES];    /* the class drawn for PAINT_ORIG[i], 0 none */
    int aph_only;               /* 2.13.27: a Slim's Customs paint made for the Aphelion only (paint line's 9th field
                                 * "a"): no Star Explorer copies, listed only while the Aphelion is worn */
} paint_entry;
#define APH_CODE 6              /* the Aphelion's ship code (catalogue ship|6|aphelion|...) */
static paint_entry g_paints[PAINTS_MAX];
/* Original Colors (2.9.2): a ship's own colours, a paint of its own apart from the game's paints (the game's default,
 * Blargian Red, is repainted on it as every other paint): number OWN_PAINT in the ship word's top byte, listed in
 * Browse Customs while a ship is worn, free, and put on with each ship chosen there. */
#define OWN_PAINT 255
static paint_entry g_own_paint = {OWN_PAINT, -1, 0, 0, 0, "Original Colors", {0}, 0};
/* The game's classes copied as they are (catalogue pclass|0|...): in the Ship Shack, the game's own paints on
 * a model whose class number is taken by the worn paint's copy there. */
static paint_entry g_plain_paint;
static int g_paint_count;
static int ships_made(void) {
    int k, n = 0;
    for (k = 0; k < g_ship_count; k++) n += g_ships[k].made;
    return n;
}
static char g_pscale[PAINT_CLASSES][24]; /* each class's scale, as the level manifests have it */

/* Per disc: the ship word, the skill points (32 bytes, one a skill point earned), and level 24's tables:
 * the shop's option table (its name column; values at + 3 x 0x90) and the paint icons' colours. */
typedef struct { uint32_t ship, skills, options, icons; int32_t shack_prompt; } customs_addrs;
static const customs_addrs CUSTOMS[3] = {
    {0x1A7AF0u, 0x1A7A60u, 0x2A1268u, 0x28E1F0u, 0x2799},
    {0x1A7AF8u, 0x1A7A68u, 0x2A12A8u, 0x28E1F0u, 0x12EB},
    {0x1A7B78u, 0x1A7AE8u, 0x2A1028u, 0x28DF70u, 0x12EB},
};
#define C (&CUSTOMS[D - DISCS])

static int g_customs;           /* the Ship Shack's menu is open with the new paints */
static int g_customs_wait;      /* frames left for it to open */
static int g_customs_written;   /* its list has been written once (the cursor centred) */
static uint32_t g_shack_frame = 0xFFFFFFF0u; /* the frame the Ship Shack's notice was last asked */
static uint32_t g_board_notice = 0xFFFFFFF0u; /* 2.13.29: the frame its notice (Enter ship) was last asked at all */
static uint32_t g_icons_kept[ICON_PAIRS * 2];
static int g_icons_on;

/* Chrome Finish (Ship Shine, moved from Slim's Endgame in 2.3.2): Import Looks makes each class wearing the
 * paint, the game's and every paint's copy, also without its chrome (the "_metal" node), each a class of its own
 * (catalogue pmatte|class|matte|scale). Chosen in the Ship Shack's list (chrome_entry). */
#define MATTE_MAX 1024
static int g_matte_from[MATTE_MAX], g_matte_to[MATTE_MAX];
static int matte_of(int c) {
    int i;
    for (i = 0; i < g_matte_n; i++)
        if (g_matte_from[i] == c) return g_matte_to[i];
    return c;
}

/* Catalogue lines: paint|n|slot|price|skill|icon|name|key[|a] and pclass|n|orig|copy|scale. */
static paint_entry* paint_n(int n) {
    int k;
    if (n == OWN_PAINT) return ships_made() ? &g_own_paint : 0;
    for (k = 0; k < g_paint_count; k++)
        if (g_paints[k].n == n) return &g_paints[k];
    return 0;
}
static int snum(const char* s) { return *s == '-' ? -num(s + 1) : num(s); }
static int hexnum(const char* s) {
    int v = 0;
    for (; *s; s++) v = v * 16 + (*s >= 'a' ? *s - 'a' + 10 : *s >= 'A' ? *s - 'A' + 10 : *s - '0');
    return v;
}
static void paint_line(char** f, int c) {
    int k;
    if (c >= 7 && same(f[0], "paint") && g_paint_count < PAINTS_MAX) {
        paint_entry* p = &g_paints[g_paint_count++];
        p->n = num(f[1]), p->slot = num(f[2]), p->price = num(f[3]), p->skill = num(f[4]);
        p->icon = (uint32_t)hexnum(f[5]);
        copy_to(p->name, sizeof p->name, f[6]);
        p->aph_only = c >= 9 && same(f[8], "a");
        if (p->n < 1 || p->n > 255) g_paint_count--;
    } else if (c >= 3 && same(f[0], "pmatte") && g_matte_n < MATTE_MAX && num(f[2]) >= 8000 && num(f[2]) <= 9999) {
        g_matte_from[g_matte_n] = num(f[1]), g_matte_to[g_matte_n++] = num(f[2]);
    } else if (c >= 5 && same(f[0], "ship")) {
        ship_entry* s = ship_code(num(f[1]), 1);
        if (s) {
            s->made = 1;
            s->price = num(f[3]);
            copy_to(s->name, sizeof s->name, f[4]);
        }
    } else if (c >= 5 && same(f[0], "sclass")) {
        ship_entry* s = ship_code(num(f[1]), 1);
        int cl = num(f[3]), v = num(f[2] + 1);
        if (s && cl >= 8000 && cl <= 9999) {
            if (same(f[2], "o")) {
                s->own = cl;
                if (c >= 6) s->own_icon = (uint32_t)hexnum(f[5]);
            } else if (f[2][0] == 'g' && v >= 0 && v < GAME_PAINTS) s->game[v] = cl;
            else if (f[2][0] == 'm' && v >= 1 && v <= 255 && s->msf_count < PAINTS_MAX)
                s->msf_n[s->msf_count] = v, s->msf_c[s->msf_count++] = cl;
            copy_to(g_ship_scale, sizeof g_ship_scale, f[4]);
        }
    } else if (c >= 7 && same(f[0], "sthrust")) { /* sthrust|code|g/f/p|x|y|z|w, thousandths */
        ship_entry* s = ship_code(num(f[1]), 1);
        float v[4];
        for (k = 0; k < 4; k++) v[k] = (float)snum(f[3 + k]) / 1000.0f;
        if (s && f[2][0] == 'g' && s->n_glow < THRUST_ROWS)
            for (k = 0; k < 4; k++) s->glow[s->n_glow][k] = v[k];
        if (s && f[2][0] == 'g' && s->n_glow < THRUST_ROWS) s->n_glow++;
        if (s && f[2][0] == 'f' && s->n_flame < 3)
            for (k = 0; k < 4; k++) s->flame[s->n_flame][k] = v[k];
        if (s && f[2][0] == 'f' && s->n_flame < 3) s->n_flame++;
        if (s && f[2][0] == 'p')
            for (k = 0; k < 3; k++) s->puff[k] = v[k], s->n_puff = 1;
    } else if (c >= 15 && same(f[0], "swing") && g_swing_n < SWING_MAX && num(f[2]) >= 4308 && num(f[2]) <= 4310) {
        /* swing|code|part|suffix|scale|j1 x y z|upper y z|lower y z|up|down|mirror */
        swing_entry* w = &g_swing[g_swing_n];
        for (k = 0; k < 8 && f[3][k]; k++) {}
        if (k < 1 || k > 6) return;
        g_swing_n++;
        w->code = num(f[1]), w->part = num(f[2]);
        copy_to(w->suffix, sizeof w->suffix, f[3]);
        copy_to(w->scale, sizeof w->scale, f[4]);
        for (k = 0; k < 3; k++) w->j1[k] = (float)snum(f[5 + k]) / 1000.0f;
        w->up[0] = (float)snum(f[8]) / 1000.0f, w->up[1] = (float)snum(f[9]) / 1000.0f;
        w->lo[0] = (float)snum(f[10]) / 1000.0f, w->lo[1] = (float)snum(f[11]) / 1000.0f;
        w->turn_up = (float)num(f[12]), w->turn_lo = (float)num(f[13]), w->mirror = (float)snum(f[14]) / 1000.0f;
    } else if (c >= 3 && same(f[0], "sempty") && g_empty_n < EMPTY_MAX && num(f[2]) >= 8000 && num(f[2]) <= 9999) {
        copy_to(g_empty_scale[g_empty_n], sizeof g_empty_scale[g_empty_n], c >= 4 ? f[3] : "1");
        g_empty_from[g_empty_n] = num(f[1]), g_empty_to[g_empty_n++] = num(f[2]);
    } else if (c >= 5 && same(f[0], "pclass")) {
        paint_entry* p = num(f[1]) == 0 ? &g_plain_paint : paint_n(num(f[1]));
        for (k = 0; k < PAINT_CLASSES; k++)
            if (PAINT_ORIG[k] == num(f[2])) break;
        if (p && k < PAINT_CLASSES && num(f[3]) >= 8000 && num(f[3]) <= 9999) {
            p->copy[k] = num(f[3]);
            copy_to(g_pscale[k], sizeof g_pscale[k], f[4]);
        }
    }
}

/* --- what is worn ----------------------------------------------------------------------------- */

static uint32_t ship_word(void) { return rd32(C->ship); }
static int skill_points(void) {
    int i, n = 0;
    for (i = 0; i < 32; i++) n += rd8(C->skills + (uint32_t)i) != 0;
    return n;
}
/* The ship worn with ship word w (0: the Star Explorer). */
static const ship_entry* ship_worn(uint32_t w) {
    const ship_entry* s = ship_code((int)(w >> SHIP_SHIFT & 7u), 0);
    return s && s->made ? s : 0;
}
/* The paint drawn for ship word `w`: its new paint, else a replacement of its game paint, else none. Original Colors
 * only on a ship that has them (the Star Explorer wears its game paint under it). */
static paint_entry* paint_of(uint32_t w) {
    int k, game = (int)((w & SHIP_PAINT_MASK) >> 16);
    const ship_entry* s = ship_worn(w);
    paint_entry* p = (w >> 24) == OWN_PAINT ? (s && s->own ? &g_own_paint : 0) : w >> 24 ? paint_n((int)(w >> 24)) : 0;
    if (p) return p;
    for (k = g_paint_count - 1; k >= 0; k--)
        if (g_paints[k].slot == game) return &g_paints[k];
    return 0;
}
static int in_shack(void) { return g_level == LEVEL_SHIP_SHACK; }
static int shack_menu(void) {
    return in_shack() && (int32_t)rd32(A_GAME_MODE) == 5 && rd32(vendor_at() + V_MODE) == 2;
}
/* The list's entry under the cursor, 0 when the cursor is on none. */
static uint32_t cursor_entry(void) {
    uint32_t ui = vendor_at();
    int c = (int32_t)rd32(ui + V_CURSOR);
    return c >= 0 && c < (int32_t)rd32(ui + V_COUNT) ? ui + V_ENTRIES + ENTRY_BYTES * (uint32_t)c : 0;
}
/* New paints the menu would list now: not the one worn, none past the skill points earned, the Aphelion's own only
 * while she is worn. */
static int paints_for_sale(void) {
    const ship_entry* s = ships_made() ? ship_worn(ship_word()) : 0;
    int k, n = 0, sp = skill_points(), worn = (int)(ship_word() >> 24), aph = s && s->code == APH_CODE;
    for (k = 0; k < g_paint_count; k++)
        n += g_paints[k].slot >= 18 && g_paints[k].n != worn && g_paints[k].skill <= sp && (aph || !g_paints[k].aph_only);
    return n;
}
/* A ship's class in the paint drawn with w. */
static int ship_class_in(const ship_entry* s, const paint_entry* p, int game) {
    int k;
    if (!s) return 0;
    if (p == &g_own_paint && s->own) return s->own;
    for (k = 0; p && k < s->msf_count; k++)
        if (s->msf_n[k] == p->n) return s->msf_c[k];
    if (game < 0 || game >= GAME_PAINTS || !s->game[game]) game = 0;
    return s->game[game] ? s->game[game] : s->own;
}
static int ship_class(const ship_entry* s, uint32_t w) {
    return ship_class_in(s, paint_of(w), (int)((w & SHIP_PAINT_MASK) >> 16));
}
/* Ships the menu lists: those not worn, and the Star Explorer while one is: as many as are made. */
static int ships_for_sale(void) { return ships_made(); }
static int customs_for_sale(void) { return paints_for_sale() + ships_for_sale(); }
static int customs_any(void) { return g_paint_count || ships_made(); }
#include "ship_icons.h"

/* --- the Ship Shack's menu --------------------------------------------------------------------- */

static void icons_put_back(void) {
    int i;
    if (!g_icons_on) return;
    for (i = 0; i < ICON_PAIRS * 2; i++) wr32(C->icons + 4u * (uint32_t)i, g_icons_kept[i]);
    g_icons_on = 0;
}
/* Chrome Finish: the last entry of the Ship Shack's paints-and-parts list (and of Browse Customs), free. Cross on
 * it turns the ship's chrome (the shine over the paint) off or on for every paint, for the save (the book's flags
 * bit 3; a new game has it on); the press is the mod's, so the game buys nothing. Its preview is the ship as worn,
 * with the finish chosen. Off: the levels' classes.json draw the ship's classes by their copies without chrome
 * (made by Import Looks: pmatte lines); the parked ship there shows it from the next level load. */
#define CHROME_TEXT PAINT_TEXT /* its name's text id (no paint has number 0) */
static uint32_t chrome_name(void) { return long_text(g_shine_off ? "Chrome Finish: Off" : "Chrome Finish: On", SLOT_NAME); }
static void chrome_entry(void) {
    uint32_t ui = vendor_at(), list = ui + V_ENTRIES, count = rd32(ui + V_COUNT), i, e;
    if (!g_matte_n || rd32(ui + V_MODE) != 2 || count >= ENTRIES_MAX) return;
    for (i = 0; i < count; i++)
        if (rd32(list + ENTRY_BYTES * i + 24) == CHROME_TEXT) return;
    e = list + ENTRY_BYTES * count;
    wr32(e + 0, rd32(C->options + 4u * 0x90u + 4u * 16u)); /* the standard nose's icon */
    wr32(e + 4, 0);
    wr32(e + 8, SHIP_PAINT_MASK); /* the paints' camera; the word as worn */
    wr32(e + 12, ship_word() & SHIP_PAINT_MASK);
    wr32(e + 16, 0);
    wr32(e + 20, chrome_name());
    wr32(e + 24, CHROME_TEXT);
    wr32(ui + V_COUNT, count + 1);
}
static int on_chrome(void) {
    uint32_t e = shack_menu() ? cursor_entry() : 0;
    return e && rd32(e + 24) == CHROME_TEXT;
}

/* The price of the game's paints (uya 0) and of Up Your Arsenal's (1), chosen in the mod menu: 5 Raritanium (the
 * game's own, the default), 500 Bolts or Free (2.14.1; 0-5 Raritanium from 2.13.14), the Aphelion's own two while
 * she is worn. A pack's paint (Slim's Customs) keeps the price it was made with. */
#define UYA_PAINT_SLOT 100 /* a UYA paint's pack slot is 100 + its number (Import Looks) */
#define BOLT_PRICE 500u
static int paint_choice(int uya, const char* value) {
    const ship_entry* s = ships_made() ? ship_worn(ship_word()) : 0;
    return setting_is(s && s->code == APH_CODE ? (uya ? "aphelion_uya_paint_price" : "aphelion_gc_paint_price")
                                               : (uya ? "uya_paint_price" : "gc_paint_price"), value);
}
/* The price a paint's entry holds, as the menu shows it. */
static uint32_t paint_price(int uya) {
    return paint_choice(uya, "bolts") ? BOLT_PRICE : paint_choice(uya, "free") ? 0u : 5u;
}
/* An entry sold for bolts: a game paint's (Showroom Silver's and the one put back included) or a UYA paint's, with
 * 500 Bolts chosen for it. Not a ship, Original Colors, the chrome line, a pack's own paint or a part. */
static int bolt_entry(uint32_t e) {
    uint32_t id = rd32(e + 24);
    int uya = 0;
    if (rd32(e + 8) != SHIP_PAINT_MASK || (id >= SHIP_TEXT && id < SHIP_TEXT + 8)) return 0;
    if (id >= PAINT_TEXT && id < PAINT_TEXT + 256) {
        const paint_entry* p = id > CHROME_TEXT && id - PAINT_TEXT != OWN_PAINT ? paint_n((int)(id - PAINT_TEXT)) : 0;
        if (!p || p->slot < UYA_PAINT_SLOT) return 0;
        uya = 1;
    }
    return paint_choice(uya, "bolts");
}
/* The game's own paints' price: the Ship Shack's option table (level 24), its price column (C->options + 0x39C, as
 * customs_carrier_back reads it), rows 19-35 (5 each), set to the menu's price while every one of them holds a
 * price of 0-5 or 500 (the game's or one set here; anything else is not that table: left alone). The game's list
 * takes its prices from there as it builds itself. */
static void prices_frame(void) {
    uint32_t at = C->options + 0x39Cu, row, want, v;
    if (!in_shack() || !in_ram(at + 4u * 19u) || !in_ram(at + 4u * 35u + 3u)) return;
    for (row = 19; row < 36; row++)
        if ((v = rd32(at + 4u * row)) > 5u && v != BOLT_PRICE) return;
    want = paint_price(0);
    for (row = 19; row < 36; row++)
        if (rd32(at + 4u * row) != want) wr32(at + 4u * row, want);
}

/* The list as the menu opens, as the cursor moves and after each purchase (the game's just rebuilt): the
 * new paints for sale, each with its own icon colour (icons_window: the colour table's 17 pairs borrowed while it
 * is open). */
static void customs_list(void) {
    uint32_t ui = vendor_at(), list = ui + V_ENTRIES, carrier = ship_word() & SHIP_PAINT_MASK;
    int k, n = 0, sp = skill_points(), worn = (int)(ship_word() >> 24), cursor, aph = 0;
    if (rd32(ui + V_MODE) != 2) return;
    if (!g_icons_on) {
        for (k = 0; k < ICON_PAIRS * 2; k++) g_icons_kept[k] = rd32(C->icons + 4u * (uint32_t)k);
        g_icons_on = 1;
    }
    if (ships_made()) { /* the ships first, as the game lists its parts before its paints */
        const ship_entry* worn_ship = ship_worn(ship_word());
        aph = worn_ship && worn_ship->code == APH_CODE;
        ship_icons_paint();
        for (k = -1; k < g_ship_count && n < ENTRIES_MAX; k++) {
            const ship_entry* s = k < 0 ? 0 : &g_ships[k];
            uint32_t e = list + ENTRY_BYTES * (uint32_t)n;
            if (k < 0 ? !worn_ship : (!s->made || s == worn_ship)) continue;
            wr32(e + 0, s ? ship_icon_key(s->code) : rd32(C->options + 4u * 0x90u + 4u * 16u)); /* the Star Explorer:
                                                                                            * the Standard Nose's */
            wr32(e + 4, s ? (uint32_t)s->price : 0);
            wr32(e + 8, SHIP_PAINT_MASK); /* the paints' camera: the whole ship; the paint kept */
            wr32(e + 12, carrier);
            wr32(e + 16, 0);
            wr32(e + 20, long_text(s ? s->name : "Star Explorer", SLOT_NAME));
            wr32(e + 24, (uint32_t)(SHIP_TEXT + (s ? s->code : 0)));
            n++;
        }
        if (worn_ship && worn_ship->own && worn != OWN_PAINT && n < ENTRIES_MAX) { /* its own colours, free */
            uint32_t e = list + ENTRY_BYTES * (uint32_t)n;
            wr32(e + 0, 0);
            wr32(e + 4, 0);
            wr32(e + 8, SHIP_PAINT_MASK);
            wr32(e + 12, carrier);
            wr32(e + 16, 0);
            wr32(e + 20, long_text(g_own_paint.name, SLOT_NAME));
            wr32(e + 24, (uint32_t)(PAINT_TEXT + OWN_PAINT));
            n++;
        }
    }
    for (k = 0; k < g_paint_count && n < ENTRIES_MAX; k++) {
        const paint_entry* p = &g_paints[k];
        uint32_t e = list + ENTRY_BYTES * (uint32_t)n;
        if (p->slot < 18 || p->n == worn || p->skill > sp || (p->aph_only && !aph)) continue;
        wr32(e + 0, 0);
        wr32(e + 4, p->slot >= UYA_PAINT_SLOT ? (uint32_t)paint_price(1) : (uint32_t)p->price); /* UYA's: the menu's price */
        wr32(e + 8, SHIP_PAINT_MASK);
        wr32(e + 12, carrier);
        wr32(e + 16, 0);
        wr32(e + 20, long_text(p->name, SLOT_NAME));
        wr32(e + 24, (uint32_t)(PAINT_TEXT + p->n));
        n++;
    }
    wr32(ui + V_COUNT, (uint32_t)n);
    chrome_entry();
    n = (int)rd32(ui + V_COUNT);
    cursor = (int32_t)rd32(ui + V_CURSOR);
    if (!g_customs_written) { /* centred, as the game opens its own list (OpenVendorMenu) */
        g_customs_written = 1;
        wr32(ui + V_CURSOR, (uint32_t)(n / 2));
        wr32(ui + V_SCROLL, (uint32_t)(((n < 3 ? 1 : n / 2) - n / 2) * 40));
    } else if (cursor >= n)
        wr32(ui + V_CURSOR, (uint32_t)(n > 0 ? n - 1 : 0));
}

/* 3.1.0: OpenRAC from 27 Dec 2026 (#1217) compares bits 16-23 with a paint row's as it builds its list, so with a
 * ship's code in bits 21-23 it lists the paint worn too: taken out, as it is under the Star Explorer (where a new paint
 * is worn over it, customs_carrier_back wants it listed: left). */
static void customs_worn_out(void) {
    uint32_t ui = vendor_at(), list = ui + V_ENTRIES, w = ship_word(), count = rd32(ui + V_COUNT), at, k;
    int cursor = (int32_t)rd32(ui + V_CURSOR);
    if (!(w & SHIP_BITS) || ((w >> 24) && g_paint_count) || rd32(ui + V_MODE) != 2 || count > ENTRIES_MAX) return;
    for (at = 0; at < count; at++) {
        uint32_t e = list + ENTRY_BYTES * at;
        if (rd32(e + 8) == SHIP_PAINT_MASK && rd32(e + 12) == (w & SHIP_PAINT_MASK) && rd32(e + 24) < SHIP_TEXT) break;
    }
    if (at == count) return;
    for (k = at * ENTRY_BYTES; k + ENTRY_BYTES < count * ENTRY_BYTES; k += 4) wr32(list + k, rd32(list + k + ENTRY_BYTES));
    wr32(ui + V_COUNT, count - 1);
    if (cursor > (int)at || (cursor == (int)at && at == count - 1 && cursor > 0)) wr32(ui + V_CURSOR, (uint32_t)(cursor - 1));
}

/* The game's paint worn under a new one is fitted as far as the game knows, so its own list leaves it out:
 * put back (from the option table's row for it, as the game would list it) for a way back to it. */
static void customs_carrier_back(void) {
    uint32_t ui = vendor_at(), list = ui + V_ENTRIES, w = ship_word(), value = w & SHIP_PAINT_MASK;
    uint32_t count = rd32(ui + V_COUNT), i, k, row, at = count, cursor;
    if (!(w >> 24) || rd32(ui + V_MODE) != 2 || count >= ENTRIES_MAX) return;
    for (i = 0; i < count; i++) {
        uint32_t e = list + ENTRY_BYTES * i;
        if (rd32(e + 8) != SHIP_PAINT_MASK) continue;
        if (rd32(e + 12) == value) return;
        if (at == count && rd32(e + 12) > value) at = i;
    }
    for (row = 19; row < 36; row++)
        if (rd32(C->options + 3u * 0x90u + 4u * row) == value) break;
    if (row == 36) return;
    for (i = count; i > at; i--)
        for (k = 0; k < ENTRY_BYTES; k += 4) wr32(list + i * ENTRY_BYTES + k, rd32(list + (i - 1) * ENTRY_BYTES + k));
    wr32(list + at * ENTRY_BYTES + 0, rd32(C->options + 4u * 0x90u + 4u * row));
    wr32(list + at * ENTRY_BYTES + 4, rd32(C->options + 0x39Cu + 4u * row)); /* the price column, after the skill
                                                                              * points (38) and specials (13) */
    wr32(list + at * ENTRY_BYTES + 8, SHIP_PAINT_MASK);
    wr32(list + at * ENTRY_BYTES + 12, value);
    wr32(list + at * ENTRY_BYTES + 16, 0);
    wr32(list + at * ENTRY_BYTES + 20, (uint32_t)(g_text_named ? g_text_named : g_text_original)((int32_t)rd32(C->options + 4u * row)));
    wr32(list + at * ENTRY_BYTES + 24, rd32(C->options + 4u * row));
    wr32(ui + V_COUNT, count + 1);
    cursor = rd32(ui + V_CURSOR);
    if (cursor >= at && cursor < count) wr32(ui + V_CURSOR, cursor + 1);
}

/* The ship the entry under the cursor shows: a ship's entry that ship, the Star Explorer's none, else the one worn. */
static const ship_entry* cursor_ship(void) {
    uint32_t e = cursor_entry(), id;
    if (e) {
        id = rd32(e + 24);
        if (g_customs && id >= SHIP_TEXT && id < SHIP_TEXT + 8) {
            const ship_entry* s = ship_code((int)(id - SHIP_TEXT), 0);
            return s && s->made ? s : 0;
        }
    }
    return ship_worn(ship_word());
}

/* The paint the entry under the cursor shows: a new paint's own, a game paint's (or its replacement), the worn
 * one for a part. */
static const paint_entry* cursor_paint(void) {
    uint32_t e = cursor_entry(), id;
    if (!e || rd32(e + 8) != SHIP_PAINT_MASK) return paint_of(ship_word());
    id = rd32(e + 24);
    if (g_customs && id >= SHIP_TEXT && id < SHIP_TEXT + 8) { /* a ship comes in its own colours */
        const ship_entry* s = ship_code((int)(id - SHIP_TEXT), 0);
        uint32_t w = ship_word();
        if (s && s->made && s->own) return &g_own_paint;
        return paint_of((w >> 24) == OWN_PAINT ? w & 0x00FFFFFFu : w);
    }
    if (id == CHROME_TEXT || (id >= SHIP_TEXT && id < SHIP_TEXT + 8)) return paint_of(ship_word());
    if (g_customs && id > PAINT_TEXT && id < PAINT_TEXT + 256) return paint_n((int)(id - PAINT_TEXT));
    return paint_of(rd32(e + 12) & SHIP_PAINT_MASK);
}

/* A purchase in the Ship Shack's menu (ship_buy), on a paint: the preview word (+0x4C, which the purchase stores in
 * the ship word) gets the new paint's number in its top byte, 0 for a game paint; on a ship, its code in bits 21-23.
 * Only then: the game compares the preview word with what it previewed each frame, and a word changed at every cursor
 * move kept it refreshing (the eaten left and right presses of 2.2.0-2.2.3). */
static void customs_buy_mark(void) {
    uint32_t ui = vendor_at(), e = cursor_entry(), id, w;
    if (!e) return;
    id = rd32(e + 24);
    if (g_customs && id >= SHIP_TEXT && id < SHIP_TEXT + 8) { /* a ship: its code in bits 21-23 (0: the Star Explorer) */
        const ship_entry* s = ship_code((int)(id - SHIP_TEXT), 0);
        w = (rd32(ui + V_EQUIP) & ~SHIP_BITS) | ((id - SHIP_TEXT) << SHIP_SHIFT);
        if (s && s->made && s->own) w = (w & 0x00FFFFFFu) | ((uint32_t)OWN_PAINT << 24); /* in its own colours */
        else if ((w >> 24) == OWN_PAINT) w &= 0x00FFFFFFu; /* the Star Explorer: its game paint */
        wr32(ui + V_EQUIP, w);
        return;
    }
    if (rd32(e + 8) != SHIP_PAINT_MASK) return;
    /* 3.1.0: the ship worn kept. OpenRAC from 27 Dec 2026 (#1217) reads the paint as bits 16-23, so its preview word
     * comes with bits 21-23 cleared (buying a paint took the Aphelion off); before, they came as worn. */
    w = (rd32(ui + V_EQUIP) & 0x001FFFFFu) | (ship_word() & SHIP_BITS);
    if (g_customs && id > PAINT_TEXT && id < PAINT_TEXT + 256) w |= (id - PAINT_TEXT) << 24;
    wr32(ui + V_EQUIP, w);
}

/* rac2.ship_vendor.buy (ShipVendor_Buy, 2.14.0): Slim Cognito's purchase dialog, once a frame while it is up
 * (rac2-decomp L00_00374348.c). In state 3 with its answer yes it buys: the crystals taken, the preview word stored in
 * the ship word. The row's mark goes in just before (until 2.13.41: on Cross's press in the menu, watched in the pad).
 * 2.14.1, an entry sold for bolts: the game tests and takes its price in crystals (here, in state 1's warning sound and
 * in state 3) and its dialog's lines test it too as they are drawn (L00_00378578.c, L00_00378E90.c). So while the
 * dialog is up the entry holds 0 when the bolts pay (the game takes no crystals) or more than anyone has, and the
 * bolts are taken as it buys; refused, the entry's 500 is put back. Its price line puts the 500 back as it is drawn
 * (cost_text). */
#define V_STATE 0x84u
#define TOO_DEAR 0x7FFFFFFFu
static openrac_rac2_ShipVendor_Buy g_ship_buy_original;
static void ship_buy(uint32_t answer, uint32_t unused) {
    uint32_t e = shack_menu() ? cursor_entry() : 0, state = rd32(vendor_at() + V_STATE);
    int yes = in_ram(answer) && rd32(answer), bolt = e && bolt_entry(e), pays = bolts() >= (int32_t)BOLT_PRICE;
    if (bolt) wr32(e + 4, pays ? 0u : TOO_DEAR);
    if (customs_any() && e && state == 3 && yes) customs_buy_mark();
    g_ship_buy_original(answer, unused);
    if (bolt && state == 3) {
        if (yes && pays) wr32(A_MAP + 8u, (uint32_t)(bolts() - (int32_t)BOLT_PRICE)); /* bought: the list is new */
        else wr32(e + 4, BOLT_PRICE);
    }
}

/* Text_ById, the price line of an entry sold for bolts (DrawSelectedItemInfoPanel, rac2-decomp L00_00358D98.c: the
 * label, then the entry's price drawn as a number): the game's label with Bolts for its currency (in its language:
 * "Cost (Raritanium):", "Prix (Raritanium) :", "Coste (raritanio):"...), and the entry's 500 back for the number. */
static uint32_t cost_text(int32_t id) {
    static char buf[160];
    uint32_t e, t;
    int n = 0, i, from = -1, to = -1;
    if (id != D->cost_label || !shack_menu() || !(e = cursor_entry()) || !bolt_entry(e)) return 0;
    wr32(e + 4, BOLT_PRICE);
    t = (uint32_t)g_text_original(id);
    if (in_ram(t))
        for (i = 0; i < 100 && rd8(t + (uint32_t)i); i++) {
            uint8_t ch = rd8(t + (uint32_t)i);
            if (ch == '(' && from < 0) from = i + 1;
            else if (ch == 0x0C && from >= 0 && to < 0) from = i + 1; /* inside its colour */
            else if ((ch == 0x08 || ch == ')') && from >= 0 && to < 0) to = i;
        }
    if (from < 0 || to < 0) return long_text("Cost (\x0c" "Bolts\x08):", SLOT_NAME);
    for (i = 0; i < from; i++) buf[n++] = (char)rd8(t + (uint32_t)i);
    n = str_cat(buf, n, sizeof buf, "Bolts");
    for (i = to; i < 100 && rd8(t + (uint32_t)i) && n < (int)sizeof buf - 1; i++) buf[n++] = (char)rd8(t + (uint32_t)i);
    buf[n] = 0;
    return long_text(buf, SLOT_NAME);
}

/* 2.13.23: the icons' colours. The list draws its icons from 5 before the cursor to 6 after it
 * (shop_draw_vendor_item_list, rac2-decomp src/levels/shared/L00_003769C0.c), each paint's colour found by its name's
 * text id in the colour table, and a paint not found there drawn pale (0xF0F0B0). The table has 17 pairs, so with more
 * new paints than that only the first 17 had colours: the pairs now hold the paints from 8 before the cursor to 8
 * after (17 entries, more than the 12 drawn), written each time the list is (the menu opening, the cursor moving, a
 * purchase). The pairs not needed keep the game's own. */
static int paint_icon_of(uint32_t key, uint32_t* c) {
    const ship_entry* s;
    const paint_entry* p;
    if (key == (uint32_t)(PAINT_TEXT + OWN_PAINT)) {
        s = ship_worn(ship_word());
        if (!s) return 0;
        *c = s->own_icon;
        return 1;
    }
    if (key <= PAINT_TEXT || key >= PAINT_TEXT + 256u) return 0;
    p = paint_n((int)(key - PAINT_TEXT));
    if (!p) return 0;
    *c = p->icon;
    return 1;
}
static void icons_window(void) {
    uint32_t ui = vendor_at(), list = ui + V_ENTRIES, c;
    int n = (int)rd32(ui + V_COUNT), cur = (int32_t)rd32(ui + V_CURSOR), i, k = 0;
    if (!g_icons_on || rd32(ui + V_MODE) != 2) return;
    for (i = cur - 8; i <= cur + 8 && k < ICON_PAIRS; i++) {
        uint32_t e, key;
        if (i < 0 || i >= n) continue;
        e = list + ENTRY_BYTES * (uint32_t)i;
        if (rd32(e) != 0) continue; /* a part's or a ship's icon: not a paint's */
        key = rd32(e + 24);
        if (!paint_icon_of(key, &c)) continue;
        wr32(C->icons + 8u * (uint32_t)k, key);
        wr32(C->icons + 8u * (uint32_t)k + 4, c);
        k++;
    }
    for (; k < ICON_PAIRS; k++) {
        wr32(C->icons + 8u * (uint32_t)k, g_icons_kept[2 * k]);
        wr32(C->icons + 8u * (uint32_t)k + 4, g_icons_kept[2 * k + 1]);
    }
}

/* rac2.vendor.preview, in the Ship Shack: before the game's, the list. */
static void showroom_list(void); /* showroom.h */
static void customs_preview_before(void) {
    if (!shack_menu()) return;
    if (g_customs) customs_list();
    else {
        if (ships_made()) customs_worn_out();
        showroom_list();
        if (g_paint_count) customs_carrier_back();
    }
    chrome_entry();
    if (g_customs) icons_window();
}
static void customs_preview_after(void) {}

/* Text_ById: the new paints' names; a replaced game paint's name in the Ship Shack; the notice's line. */
static uint32_t customs_text(int32_t id) {
    static char buf[200];
    paint_entry* p;
    uint32_t t, row;
    int n, k;
    if (id == CHROME_TEXT && g_matte_n) return chrome_name();
    if (id >= SHIP_TEXT && id < SHIP_TEXT + 8 && ships_made()) {
        const ship_entry* sh = ship_code(id - SHIP_TEXT, 0);
        return long_text(id == SHIP_TEXT ? "Star Explorer" : sh && sh->made ? sh->name : " ", SLOT_NAME);
    }
    if (id >= PAINT_TEXT && id < PAINT_TEXT + 256) /* every id of the range answered: none is left to the game's table */
        return (p = paint_n(id - PAINT_TEXT)) != 0 ? long_text(p->name, SLOT_NAME) : long_text(" ", SLOT_NAME);
    if (id == D->cost_label) return cost_text(id);
    if (!customs_any() || !in_shack()) return 0;
    if (id == C->shack_prompt) g_board_notice = g_frame;
    if (id == C->shack_prompt && !g_customs && customs_for_sale() > 0 && rd8(A_HERO_CHAR) == 0) {
        g_shack_frame = g_frame;
        t = (uint32_t)g_text_original(id);
        if (!in_ram(t)) return 0;
        for (n = 0; n < 150 && rd8(t + (uint32_t)n); n++) buf[n] = (char)rd8(t + (uint32_t)n);
        str_cat(buf, n, sizeof buf, "\x01\x13 Browse Customs.");
        return long_text(buf, SLOT_NAME);
    }
    for (row = 19; row < 36; row++) /* a game paint's name, where a paint replaces it */
        if ((int32_t)rd32(C->options + 4u * row) == id) {
            int game = (int)((rd32(C->options + 3u * 0x90u + 4u * row) & SHIP_PAINT_MASK) >> 16);
            for (k = g_paint_count - 1; k >= 0; k--)
                if (g_paints[k].slot == game) return long_text(g_paints[k].name, SLOT_NAME);
            return 0;
        }
    return 0;
}

/* --- drawing -------------------------------------------------------------------------------------
 * Every level but the Ship Shack: the worn paint by the level's classes.json, each class wearing the ship's
 * paint replaced, under its own number, by its copy in that paint (read at each level load).
 * The Ship Shack (level 24): every paint's copies are classes of their own there, and the mod sets the class
 * number (+0xAA) of the menu's preview models to the copy of the paint shown, as the cursor moves. OpenRAC
 * draws a moby's model by that number and poses it by its class header (+0x24), which stays the game's. Nothing
 * else of the game reads it in a preview. The parked ship is left to the classes.json (customs_shack). */

static const paint_entry* g_json_paint; /* the paint the levels' classes.json have now */
static int g_json_known;
static int write_level_classes(void); /* model_swap.c: every level's classes.json; returns the failures */

static int paint_index(int oclass) {
    int k;
    for (k = 0; k < PAINT_CLASSES; k++)
        if (PAINT_ORIG[k] == oclass) return k;
    return -1;
}
/* The game's class a copy stands for (the class itself when it is none), and its copy in paint p (the hull by
 * the hull the ship word fits; the class itself for none). */
static int paint_orig(int oclass) {
    int p, k;
    if (oclass < 8000 || oclass > 9999) return oclass;
    for (k = 0; k < g_empty_n; k++) /* a part's stand-in: that part */
        if (g_empty_to[k] == oclass) return g_empty_from[k];
    for (p = 0; p < g_ship_count; p++) { /* a ship: a hull */
        for (k = 0; k < GAME_PAINTS; k++)
            if (g_ships[p].game[k] == oclass) return HULL_KEY;
        for (k = 0; k < g_ships[p].msf_count; k++)
            if (g_ships[p].msf_c[k] == oclass) return HULL_KEY;
        if (g_ships[p].own == oclass) return HULL_KEY;
    }
    for (k = 0; k < g_matte_n; k++) /* a class without chrome: the class it was made of */
        if (g_matte_to[k] == oclass) {
            oclass = g_matte_from[k];
            if (oclass < 8000) return oclass;
            break;
        }
    for (k = 0; k < PAINT_CLASSES; k++)
        if (g_plain_paint.copy[k] == oclass) return PAINT_ORIG[k];
    for (p = 0; p < g_paint_count; p++)
        for (k = 0; k < PAINT_CLASSES; k++)
            if (g_paints[p].copy[k] == oclass) return PAINT_ORIG[k];
    return oclass;
}
static int paint_copy(const paint_entry* p, int orig, uint32_t w) {
    int k = paint_index(orig);
    if (!p || k < 0) return orig;
    if (orig == 3412 && (w & 3)) k = paint_index(6030 + (int)(w & 3));
    return k >= 0 && p->copy[k] ? p->copy[k] : orig;
}

static int put_class_scaled(char* out, int n, int max, int first, int id, int mesh, const char* scale) {
    char d[8];
    d[0] = (char)('0' + id / 1000), d[1] = (char)('0' + id / 100 % 10), d[2] = (char)('0' + id / 10 % 10);
    d[3] = (char)('0' + id % 10), d[4] = 0;
    n = str_cat(out, n, max, first ? "\"" : ", \"");
    n = str_cat(out, n, max, d);
    n = str_cat(out, n, max, "\": {\"mesh\": \"");
    n = put_mesh(out, n, max, mesh);
    n = str_cat(out, n, max, "\", \"scale\": ");
    n = str_cat(out, n, max, scale[0] ? scale : "1");
    return str_cat(out, n, max, "}");
}
static int put_class(char* out, int n, int max, int first, int id, int mesh, int k) {
    return put_class_scaled(out, n, max, first, id, mesh, g_pscale[k]);
}
/* The paint classes of a level's classes.json, after the looks': the Ship Shack's every copy, another level's
 * the worn paint's in place of the game's. */
static int g_json_matte; /* Ship Shine off in the levels' classes.json now */
static int g_json_ship; /* the worn ship's class in them now (its paint's), 0 none */
static const ship_entry* g_json_worn;
static int g_json_open; /* the levels the ship flies in (0, 5, 10, 15, 25, 95-98): its model as flown, if made (2.13.15) */
static int g_json_bare; /* the levels it parks in (all but the flown ones): its wings on the wing parts (2.14.2) */
static int g_json_wings; /* and they were written so (the worn ship has them, Import Looks made them) */
static int flown_level(int l) { return l == 0 || l == 5 || l == 10 || l == 15 || l == 25 || l >= 95; }
/* Import Looks made the ship's model moby_<c><suffix>.glb (in imports/, where it's named). */
static int ship_variant_made(int c, const char* suffix) {
    char rel[48] = "imports/mobys/moby_";
    int n = 19;
    rel[n++] = (char)('0' + c / 1000), rel[n++] = (char)('0' + c / 100 % 10), rel[n++] = (char)('0' + c / 10 % 10);
    rel[n++] = (char)('0' + c % 10);
    n = str_cat(rel, n, (int)sizeof rel, suffix);
    str_cat(rel, n, (int)sizeof rel, ".glb");
    return !is_local(c) && mf_exists(rel);
}

static const swing_entry* swing_of(int code, int part) {
    int k;
    for (k = 0; k < g_swing_n; k++)
        if (g_swing[k].code == code && g_swing[k].part == part) return &g_swing[k];
    return 0;
}
static int ship_wings_made(int code, int c) { /* her hull without them and each wing part's model of them */
    char suffix[12] = "_";
    int k, n = 0;
    if (!ship_variant_made(c, "_bare")) return 0;
    for (k = 0; k < g_swing_n; k++) {
        if (g_swing[k].code != code) continue;
        str_cat(suffix, 1, (int)sizeof suffix, g_swing[k].suffix);
        if (!ship_variant_made(c, suffix)) return 0;
        n++;
    }
    return n == 3; /* the three wing parts */
}
static int paint_classes_json(char* out, int n, int max, int first, int shack) {
    static char suffix[12];
    int p, k, wings;
    for (k = 0; k < PAINT_CLASSES; k++) { /* the worn paint (and Ship Shine), under the game's numbers */
        int c = g_json_paint && g_json_paint->copy[k] ? g_json_paint->copy[k] : PAINT_ORIG[k];
        if (g_json_ship && PAINT_ORIG[k] != 3512) continue; /* a ship: below */
        if (g_json_ship && g_pscale[k][0] && ship_variant_made(g_json_ship, "_wreck")) { /* 2.15.5: Tabora's wreck, hers */
            g_mesh_suffix = "_wreck";
            n = put_class(out, n, max, first, PAINT_ORIG[k], g_json_ship, k), first = 0;
            g_mesh_suffix = "";
            continue;
        }
        if (g_json_matte) c = matte_of(c);
        if (c != PAINT_ORIG[k]) n = put_class(out, n, max, first, PAINT_ORIG[k], c, k), first = 0;
    }
    if (g_json_bare) g_json_wings = 0;
    if (g_json_ship) { /* a ship worn: the hulls as it, the other parts as nothing (Tabora's wreck above) */
        static const int hulls[6] = {3412, 6031, 6032, 4305, 4306, 4307};
        wings = g_json_bare && g_json_worn && ship_wings_made(g_json_worn->code, g_json_ship);
        if (wings) g_json_wings = 1;
        for (k = 0; k < 6; k++) { /* "_bare" on the parked ship's own (3412, 6031, 6032), not the previews' 4305-4307 */
            g_mesh_suffix = g_json_open && ship_variant_made(g_json_ship, "_open") ? "_open" : wings && k < 3 ? "_bare" : "";
            n = put_class_scaled(out, n, max, first, hulls[k], g_json_ship, g_ship_scale), first = 0;
        }
        for (k = 0; k < g_empty_n; k++) {
            const swing_entry* w = wings ? swing_of(g_json_worn->code, g_empty_from[k]) : 0;
            if (w) { /* parked, a wing part: her plates on it */
                str_cat(suffix, str_cat(suffix, 0, (int)sizeof suffix, "_"), (int)sizeof suffix, w->suffix);
                g_mesh_suffix = suffix;
                n = put_class_scaled(out, n, max, first, g_empty_from[k], g_json_ship, w->scale), first = 0;
            } else {
                g_mesh_suffix = "";
                n = put_class_scaled(out, n, max, first, g_empty_from[k], g_empty_to[k], g_empty_scale[k]), first = 0;
            }
        }
        g_mesh_suffix = "";
    }
    /* the Ship Shack: every ship in its own colours (Browse Customs' ships show so) and the worn one in every paint (its
     * paints show on it); buying another ship writes this again and reads the level again (2.9.10: every ship in every
     * paint was 930 MiB of pictures read at each, since the paints' pictures are 1024 x 1024) */
    for (p = 0; shack && p < g_ship_count; p++) {
        for (k = 0; g_json_worn == &g_ships[p] && k < GAME_PAINTS; k++)
            if (g_ships[p].game[k]) n = put_class_scaled(out, n, max, first, g_ships[p].game[k], g_ships[p].game[k], g_ship_scale), first = 0;
        for (k = 0; g_json_worn == &g_ships[p] && k < g_ships[p].msf_count; k++)
            n = put_class_scaled(out, n, max, first, g_ships[p].msf_c[k], g_ships[p].msf_c[k], g_ship_scale), first = 0;
        if (g_ships[p].own) n = put_class_scaled(out, n, max, first, g_ships[p].own, g_ships[p].own, g_ship_scale), first = 0;
    }
    for (k = 0; shack && k < g_empty_n; k++) n = put_class_scaled(out, n, max, first, g_empty_to[k], g_empty_to[k], g_empty_scale[k]), first = 0;
    for (p = -1; shack && p < g_paint_count; p++) /* the Ship Shack: every copy, the plain ones too */
        for (k = 0; k < PAINT_CLASSES; k++) {
            const paint_entry* e = p < 0 ? &g_plain_paint : &g_paints[p];
            if (e->copy[k]) n = put_class(out, n, max, first, e->copy[k], e->copy[k], k), first = 0;
        }
    for (p = 0; shack && p < g_matte_n; p++) { /* and every copy without chrome */
        int k2 = paint_index(paint_orig(g_matte_from[p]));
        if (k2 >= 0) n = put_class(out, n, max, first, g_matte_to[p], g_matte_to[p], k2), first = 0;
    }
    return n;
}

/* OpenRAC reads a level's models again, classes.json included, when a mod first draws some moby as a class not
 * drawn so yet (moby_visuals, interface 1.22: a render-only class the level was read without; port world.cpp
 * use_level). The Ship Shack's parked ship then shows a paint, or Chrome Finish, changed there at once, still drawn
 * under the game's class numbers its scenes find it by. So a class not named so yet this session (8000-9999 down:
 * the copies' range; one there is the level's own already, one not is looked for and not found) is named for one
 * moby and the list cleared at once: nothing is drawn as it, and the game is untouched. */
static int g_reread_class = 9999;
static const paint_entry* g_shack_loaded; /* the paint the Ship Shack's models were last read with */
static int g_shack_loaded_matte, g_shack_loaded_ship, g_shack_loaded_wings;
static const ship_entry* g_shack_loaded_worn;
static void shack_models_off(void);
static void level_reread(void) {
    openrac_moby_visual v;
    if (g_reread_class < 8000) return;
    v.moby = moby_base() ? moby_base() : 0x100000u, v.oclass = g_reread_class--, v.height = 0.0f;
    if (g_api->moby_visuals(g_mod, &v, 1) != OPENRAC_HOOK_OK) return;
    g_api->moby_visuals(g_mod, 0, 0);
    shack_models_off();
    g_shack_loaded = g_json_paint, g_shack_loaded_matte = g_json_matte, g_shack_loaded_ship = g_json_ship;
    g_shack_loaded_worn = g_json_worn, g_shack_loaded_wings = g_json_wings;
    LOG("the level's models read again");
}

/* 2.13.8: a paint picked in the Ship Shack shows on the parked ship at once, without reading the level again: each
 * of the ship's game classes whose model the level was read with differs from the one classes.json now names is
 * drawn with that one (model_create, moby_model_class, interface 1.33: only that mesh and its pictures are read,
 * and they go with the level). Drawn rigid, in their resting pose. A ship changed (the Star Explorer and the
 * Aphelion) still reads the level again at once, as does a pick these can't show (a game class wanted back, past
 * the port's 64 models). */
#define SM_MAX 48
static int g_sm_cls[SM_MAX], g_sm_model[SM_MAX], g_sm_n, g_sm_on[PAINT_CLASSES];
static uint32_t g_sm_loads = 0xFFFFFFFFu;
/* The class classes.json names for the game's class `orig` with paint p, Chrome Finish off (matte) and ship class sc
 * (paint_classes_json's worn lines). */
static int json_class(int orig, const paint_entry* p, int matte, int sc) {
    static const int hulls[6] = {3412, 6031, 6032, 4305, 4306, 4307};
    int k, c;
    if (sc) {
        for (k = 0; k < 6; k++)
            if (hulls[k] == orig) return sc;
        if (empty_of(orig)) return empty_of(orig);
        if (orig != 3512) return orig;
    }
    k = paint_index(orig);
    if (k < 0) return orig;
    c = p && p->copy[k] ? p->copy[k] : orig;
    return matte ? matte_of(c) : c;
}
static void sm_matrix(openrac_moby_model* m, int model) {
    int i;
    m->size = sizeof *m, m->flags = 0, m->model = model;
    for (i = 0; i < 16; i++) m->matrix[i] = i % 5 == 0 ? 1.0f : 0.0f; /* the copies are in their class's own units */
}
static void shack_models_off(void) {
    openrac_moby_model m;
    int k;
    sm_matrix(&m, -1);
    for (k = 0; k < PAINT_CLASSES; k++)
        if (g_sm_on[k]) g_api->moby_model_class(g_mod, PAINT_ORIG[k], OPENRAC_MODEL_WORLD, &m), g_sm_on[k] = 0;
}
static int sm_model(int c) {
    char path[48];
    int i, n;
    for (i = 0; i < g_sm_n; i++)
        if (g_sm_cls[i] == c) return g_sm_model[i];
    if (g_sm_n >= SM_MAX) return -1;
    n = str_cat(path, 0, sizeof path, "imports/mobys/moby_");
    path[n++] = (char)('0' + c / 1000), path[n++] = (char)('0' + c / 100 % 10), path[n++] = (char)('0' + c / 10 % 10);
    path[n++] = (char)('0' + c % 10), path[n] = 0;
    str_cat(path, n, sizeof path, ".glb");
    i = g_api->model_create(g_mod, path);
    if (i < 0) return -1;
    g_sm_cls[g_sm_n] = c, g_sm_model[g_sm_n++] = i;
    return i;
}
/* A copy in the game's own paint (pclass|0, and without its chrome): its picture is the level's paint picture
 * (moby_1300), which OpenRAC chooses by the paint worn when it reads the level, so a mesh of it read alone has none
 * (2.13.31: the user's grey hull after Chrome Finish with a game paint). */
static int level_painted(int c) {
    int k;
    for (k = 0; k < PAINT_CLASSES; k++)
        if ((g_plain_paint.copy[k] && (c == g_plain_paint.copy[k] || c == matte_of(g_plain_paint.copy[k]))) ||
            (c != PAINT_ORIG[k] && c == matte_of(PAINT_ORIG[k])))
            return 1;
    return 0;
}
/* The parked ship drawn as classes.json names it now: 1, or 0 when the level must be read again. Its hull, class
 * 3412, is drawn by OpenRAC as its nose's class (6030 + the nose, the ship word's bits 0-1), so it takes that one's
 * copy (2.13.31: the Standard Nose's was drawn whatever the nose). Read with her wing plates on the wing parts
 * (2.14.2), a hull of another paint comes whole (its plates in it) and the parts draw nothing till boarding reads
 * the level again. */
static int shack_models_apply(void) {
    openrac_moby_model m;
    openrac_play_status ps;
    int k, i, n, want, had, model, orig, nose = (int)(ship_word() & 3u), here[PAINT_CLASSES] = {0};
    if (g_json_worn != g_shack_loaded_worn) return 0;
    n = list_mobys(); /* only the classes the level has a moby of (the parked ship's hull and parts) */
    for (i = 0; i < n; i++)
        if (!(g_list[i].flags & OPENRAC_MOBY_DEAD) && (k = paint_index(g_list[i].oclass)) >= 0) here[k] = 1;
    ps.size = sizeof ps;
    if (g_api->play_status(&ps) != OPENRAC_HOOK_OK) return 0;
    if (ps.loads != g_sm_loads) { /* a new level load: its models and overrides went with the last */
        g_sm_loads = ps.loads, g_sm_n = 0;
        for (k = 0; k < PAINT_CLASSES; k++) g_sm_on[k] = 0;
    }
    for (k = 0; k < PAINT_CLASSES; k++) {
        orig = PAINT_ORIG[k] == 3412 && nose ? 6030 + nose : PAINT_ORIG[k];
        want = json_class(orig, g_json_paint, g_json_matte, g_json_ship);
        had = json_class(orig, g_shack_loaded, g_shack_loaded_matte, g_shack_loaded_ship);
        if (g_shack_loaded_wings && g_shack_loaded_worn && swing_of(g_shack_loaded_worn->code, PAINT_ORIG[k]))
            had = g_json_ship == g_shack_loaded_ship ? want : -1; /* her plates, read in the paint worn then */
        if (want == had || !here[k]) {
            if (g_sm_on[k]) sm_matrix(&m, -1), g_api->moby_model_class(g_mod, PAINT_ORIG[k], OPENRAC_MODEL_WORLD, &m);
            g_sm_on[k] = 0;
            continue;
        }
        /* the game's own class, or a copy in the game's paint (the level's picture), or no room: read again */
        if (want < 8000 || level_painted(want) || (model = sm_model(want)) < 0) break;
        sm_matrix(&m, model);
        if (g_api->moby_model_class(g_mod, PAINT_ORIG[k], OPENRAC_MODEL_WORLD, &m) != OPENRAC_HOOK_OK) break;
        g_sm_on[k] = 1;
    }
    if (k < PAINT_CLASSES) {
        shack_models_off();
        return 0;
    }
    return 1;
}

/* 2.13.14: a paint picked in the Ship Shack is drawn rigid (shack_models_apply), so the ship's canopy can't open
 * and the take-off is broken. The moment Ratchet boards the ship (the game's ship scene starting: game mode 6), the
 * level's models are read again (level_reread: the game's own, as they move). Picking stays instant. */
static int g_board_mode = -1;
/* 2.13.29: the user: the read held the picture while the get-in scene's sound played on. So Triangle at the ship's
 * notice (with a pick drawn rigid) is held from the game (board_pad) while the models are read again: asked here at
 * the end of that tick, read as the next tick is captured (the port reads a level on the game's thread, the game
 * waiting), then pressed for the game in the tick after, which boards with the models ready: the scene's sound
 * starts with its picture. The read at the scene's start stays for a pad the mod doesn't see. */
static int g_board_hold; /* 1 the press held, read asked next; 2 read asked: held a tick more; 3 pressed for the game */
static int g_board_tri;  /* Triangle down in the last report */
static int shack_rigid(void) {
    int k;
    for (k = 0; k < PAINT_CLASSES; k++)
        if (g_sm_on[k]) return 1;
    return 0;
}
static void board_pad(uint8_t* report, int play) {
    int tri = !(report[1] & PAD_TRIANGLE), notice = g_frame - g_board_notice <= 3 || g_frame - g_ship_frame <= 3;
    if (!g_board_hold && play && tri && !g_board_tri && notice && in_shack() && shack_rigid()) g_board_hold = 1;
    g_board_tri = tri;
    if (g_board_hold == 1 || g_board_hold == 2) {
        report[1] |= PAD_TRIANGLE; /* the game sees no press yet */
    } else if (g_board_hold == 3) {
        if (play && notice && in_shack()) report[1] &= (uint8_t)~PAD_TRIANGLE; /* pressed: the game boards */
        g_board_hold = 0;
    }
}
static void shack_board_watch(void) {
    int mode = (int32_t)rd32(A_GAME_MODE);
    if (g_board_hold == 1) {
        LOG("Ship Shack: boarding the ship: its models read again first, then the game boards");
        level_reread();
        g_board_hold = 2;
    } else if (g_board_hold == 2) {
        g_board_hold = in_shack() ? 3 : 0; /* read as this tick was captured */
    }
    if (mode == 6 && g_board_mode != 6 && shack_rigid() && in_shack()) {
        LOG("Ship Shack: boarding the ship: its models read again for the take-off");
        level_reread();
    }
    g_board_mode = mode;
}

/* Each frame: a change of the paint worn (bought, a save loaded) rewrites the levels' classes.json; in the Ship
 * Shack the parked ship shows it at once (shack_models_apply), or its models are read again (level_reread). */
static void glass_frame(void);
static void thrust_frame(void);
static void customs_watch(void) {
    static int nose_was = -1;
    const paint_entry* p;
    const ship_entry* worn;
    int sc, nose = (int)(ship_word() & 3u);
    glass_frame();
    thrust_frame();
    shack_board_watch();
    prices_frame();
    /* a nose bought while a pick is drawn at once: the hull drawn as the new nose's copy */
    if (nose != nose_was && nose_was >= 0 && g_sm_on[0] && in_shack() && !shack_models_apply()) level_reread();
    nose_was = nose;
    if ((!g_paint_count && !g_matte_n && !ships_made()) || !g_files_ok) return;
    p = paint_of(ship_word());
    worn = ship_worn(ship_word());
    sc = ship_class(worn, ship_word());
    if (g_json_known && p == g_json_paint && g_json_matte == (g_shine_off && g_matte_n) && g_json_ship == sc) return;
    if (ships_made() && (!g_json_known || worn != g_json_worn))
        logf_(OPENRAC_LOG_INFO, worn ? "Ships: the Star Explorer drawn as " : "Ships: the Star Explorer drawn as itself",
              -9999, worn ? worn->name : "");
    g_json_worn = worn;
    g_json_paint = p;
    g_json_matte = g_shine_off && g_matte_n;
    g_json_ship = sc;
    g_json_known = 1;
    if (write_level_classes() == 0) {
        logf_(OPENRAC_LOG_INFO, p ? "Slim's Customs: the ship wears " : "Slim's Customs: the ship wears the game's paint",
              -9999, p ? p->name : "");
        if (in_shack()) {
            if (shack_models_apply()) LOG("Ship Shack: the parked ship drawn in it at once");
            else level_reread();
        }
    }
}

/* The Star Explorer's cockpit glass is not in its model: the game draws it each frame as 38 quads over a table of 43
 * points carried by the ship's joint 0 (render_environment_mapped_object; rac2-decomp 002ECB70-g8.c, port
 * ship_glass.c), for the parked ship, the flights' and scenes' ship and the Ship Shack's preview. While a ship is
 * shown its points are folded into one (no quad has any size: nothing drawn), and put back for the Star Explorer.
 *
 * The executable's tables MSF changes (the glass, the engines') are named by their address
 * in each version's executable (rac2-decomp's, and the v2.00 and PAL executables checked: 2.9.9) and always read
 * through relocate_data, in the copy the program loaded now uses. 2.9.1-2.9.8 found them in the executable's code in
 * game memory, where a level's own program sits once a level is loaded: they were found only when first looked for
 * outside a level. */
#define GLASS_POINTS 43
static const uint32_t GLASS_AT[3] = {0x2620A0u, 0x262080u, 0x261E20u}; /* the points; v1.01, v2.00, PAL */
static uint32_t g_glass_at;
static int g_glass_state; /* 0 not yet (or not readable yet), 1 ready */
static int g_glass_said;  /* its warning, once */
static uint32_t g_glass_folded_at; /* the copy last folded, for the log */
static uint8_t g_glass_kept[GLASS_POINTS * 16];
static void glass_find(void) { /* the game's own points, from the copy loaded now (untouched before) */
    uint32_t at = g_api->relocate_data(GLASS_AT[D - DISCS]);
    int k;
    if (!in_ram(at) || !in_ram(at + GLASS_POINTS * 16u - 1u)) return;
    for (k = 0; k < GLASS_POINTS && rd32(at + 16u * (uint32_t)k + 12) == 0x3F800000u; k++) {}
    if (k < GLASS_POINTS || (rd32(at) == 0 && rd32(at + 4) == 0 && rd32(at + 8) == 0)) {
        if (!g_glass_said) WARN("Ships: the Star Explorer's cockpit glass isn't where it should be in this game's version, "
                                "so it shows over the ships");
        g_glass_said = 1;
        return;
    }
    g_glass_at = GLASS_AT[D - DISCS];
    for (k = 0; k < GLASS_POINTS * 16; k++) g_glass_kept[k] = rd8(at + (uint32_t)k);
    g_glass_state = 1;
    logf_(OPENRAC_LOG_INFO, "Ships: the Star Explorer's cockpit glass found at ", (int)at, "");
}
/* Each frame: the glass folded while a ship is shown (the Ship Shack's menu: the one under the cursor; else the one
 * worn), its points as they were otherwise. In the copy of the table the code loaded now reads (2.9.3): each level's
 * program has its own copy of the executable's data (relocate_data); 2.9.1 folded only the executable's, which only
 * the flight between planets reads. A copy is folded when its first point is 0, 0, 0 (the game's never is). */
static void glass_frame(void) {
    uint32_t at;
    int fold, k, folded;
    if (!ships_made()) return;
    fold = (shack_menu() ? cursor_ship() : ship_worn(ship_word())) != 0;
    if (!g_glass_state) {
        if (!fold) return;
        glass_find();
    }
    if (g_glass_state <= 0) return;
    at = g_api->relocate_data(g_glass_at);
    if (!in_ram(at) || !in_ram(at + GLASS_POINTS * 16u - 1u)) return;
    folded = rd32(at) == 0 && rd32(at + 4) == 0 && rd32(at + 8) == 0;
    if (fold && !folded) {
        for (k = 0; k < GLASS_POINTS; k++) /* x, y, z 0; w stays 1 */
            wr32(at + 16u * (uint32_t)k, 0), wr32(at + 16u * (uint32_t)k + 4, 0), wr32(at + 16u * (uint32_t)k + 8, 0);
        if (at != g_glass_folded_at) logf_(OPENRAC_LOG_INFO, "Ships: the cockpit glass folded in the table at ", (int)at, "");
        g_glass_folded_at = at;
    } else if (!fold && folded)
        for (k = 0; k < GLASS_POINTS * 16; k++) wr8(at + (uint32_t)k, g_glass_kept[k]);
}

/* The ship's engines (2.9.2): three of the game's tables, data in the executable, put where the ship worn has its
 * exhausts while it is worn, and back as they were for the Star Explorer:
 * - the takeoff's glow (part_draw_glow_quads, rac2-decomp 002E7338-g8.c): quads at the rows of a table chosen by the
 *   thrusters bought (3 rows, then the counts and the two tables' addresses; 7 rows elsewhere), each row from the
 *   ship's bounding-sphere centre (+0x00, in 1/1024ths) along its rows (+0xC0): both tables pointed at the 7-row one;
 * - the flight's flame trails (ship_draw_engine_flames, 002E7018.c): 3 rows from its origin, the game drawing 1 or 3
 *   by the thrusters bought (its own code): the middle of all the ship's engines first, then each side's;
 * - the smoke puffs (ship_spawn_exhaust_puffs, 002E9110-g16.c): one point from its origin.
 * The tables (THR_AT) are checked by their own contents and written in the copy the code loaded now reads
 * (thrust_apply). The glow's rows are from the bounding-sphere centre:
 * the game's own tables give its place in the ship's frame (2.9.6): the glow's middle row (z 0 from the centre) and
 * the flight's middle flame (z 1.4 from the origin) sit on the same exhaust, as do the side glows (z 0.6-0.7) and side
 * flames (z 2.05); the Star Explorer's thruster's exhaust (part 4311, its rear face at x -3.09, z 1.45 from the
 * origin) puts the centre 0.79 ahead and 1.40 up. 2.9.2-2.9.5 measured it on the parked ship, and that ship's rows'
 * lengths, which put every effect too low. */
static const uint32_t THR_AT[3][4] = { /* glow (3 rows, counts, pointers), its 7-row table, flames, puffs */
    {0x1AC010u, 0x261E50u, 0x1AC090u, 0x1AC1A0u}, {0x1AC090u, 0x261E30u, 0x1AC110u, 0x1AC220u},
    {0x1AC100u, 0x261BD0u, 0x1AC180u, 0x1AC290u}}; /* v1.01, v2.00, PAL */
static uint32_t g_thr_a, g_thr_flame, g_thr_puff;
static int g_thr_state, g_thr_code, g_thr_said;
static const float g_thr_d[3] = {0.79f, 0.0f, 1.40f}; /* the bounding-sphere centre from the origin, in the ship's axes */
/* The middle flame of a ship with two exhausts while the Triple Boost is owned (the ship word's bit 4: the game draws
 * three flames, the middle one first, ship_draw_engine_flames): put far under the ship, out of sight, so the two
 * exhausts flame alone. Without it the game draws one flame, the middle one, between the two. */
static uint8_t g_thr_kept_b[THRUST_ROWS * 16], g_thr_kept_f[48], g_thr_kept_p[16];
static int words_at(uint32_t a, const uint32_t* w, int n) {
    int k;
    for (k = 0; k < n; k++)
        if (rd32(a + 4u * (uint32_t)k) != w[k]) return 0;
    return 1;
}
static void thrust_find(void) { /* the tables checked, the game's own rows kept, from the copy loaded now */
    static const uint32_t A[12] = {0xC07851ECu, 0, 0, 0x3F333333u, 0xC07851ECu, 0xBE4CCCCDu, 0, 0x3F333333u,
                                   0xC07851ECu, 0x3E4CCCCDu, 0, 0x3F333333u}; /* (-3.88, 0/-0.2/0.2, 0, 0.7) */
    static const uint32_t F[12] = {0xC0300000u, 0, 0x3FB33333u, 0x3F800000u, 0xC0300000u, 0x3F666666u, 0x40033333u,
                                   0x3ECCCCCDu, 0xC0300000u, 0xBF666666u, 0x40033333u, 0x3ECCCCCDu};
    static const uint32_t P[4] = {0xC0800000u, 0, 0x3F800000u, 0}; /* (-4, 0, 1) */
    const uint32_t* t = THR_AT[D - DISCS];
    uint32_t a = g_api->relocate_data(t[0]), f = g_api->relocate_data(t[2]), p = g_api->relocate_data(t[3]), b, k;
    if (!in_ram(a) || !in_ram(a + 0x3Fu) || !in_ram(f + 47u) || !in_ram(p + 15u)) return;
    b = rd32(a + 0x3C);
    if (!words_at(a, A, 12) || rd32(a + 0x30) != 3 || rd32(a + 0x34) != 7 || !in_ram(b) || !in_ram(b + THRUST_ROWS * 16u - 1u)
        || rd32(b) != 0xC0733333u || rd32(b + 12) != 0x3F4CCCCDu || !words_at(f, F, 12) || !words_at(p, P, 4)) {
        if (!g_thr_said) WARN("Ships: the engines' tables aren't where they should be in this game's version, so the "
                              "glow, flames and smoke stay where the Star Explorer's are");
        g_thr_said = 1;
        return;
    }
    g_thr_a = t[0], g_thr_flame = t[2], g_thr_puff = t[3];
    for (k = 0; k < THRUST_ROWS * 16; k++) g_thr_kept_b[k] = rd8(b + k);
    for (k = 0; k < 48; k++) g_thr_kept_f[k] = rd8(f + k);
    for (k = 0; k < 16; k++) g_thr_kept_p[k] = rd8(p + k);
    g_thr_state = 1;
    logf_(OPENRAC_LOG_INFO, "Ships: the engines' glow table found at ", (int)a, "");
}
/* Each copy's own 3-row table (its first table address as found), by the copy's counts' address: put back for the
 * Star Explorer. */
#define THRUST_COPIES 8
static uint32_t g_thr_copy_cnt[THRUST_COPIES], g_thr_copy_a[THRUST_COPIES];
static int g_thr_copy_next;
static uint32_t g_thr_logged; /* the copy last logged as written */
static uint32_t* thrust_copy(uint32_t cnt, int make) {
    int k;
    for (k = 0; k < THRUST_COPIES; k++)
        if (g_thr_copy_cnt[k] == cnt) return &g_thr_copy_a[k];
    if (!make) return 0;
    k = g_thr_copy_next++ % THRUST_COPIES;
    g_thr_copy_cnt[k] = cnt;
    return &g_thr_copy_a[k];
}
static void wrf_if(uint32_t a, float v, int* changed) {
    if (rdf(a) != v) wrf(a, v), *changed = 1;
}
/* The worn ship's engines (or the game's own for none) into the copy of the tables the code loaded now reads
 * (relocate_data: each level's program has its own copy; 2.9.2 wrote only the executable's). Written only where it
 * differs, so each frame costs a few reads. */
static void thrust_apply(const ship_entry* s) {
    uint32_t cnt = g_api->relocate_data(g_thr_a + 0x30u), ptr = g_api->relocate_data(g_thr_a + 0x38u), b, i, k;
    uint32_t* own;
    int changed = 0;
    if (!in_ram(cnt) || !in_ram(ptr)) return;
    b = rd32(ptr + 4); /* this copy's 7-row table (both point at it once written) */
    if (!in_ram(b) || !in_ram(b + THRUST_ROWS * 16u - 1u)) return;
    if (s) {
        /* 2.13.29: its middle engines' rows first (the user: the side engines dark until the Triple Boost is
         * bought): the game's count without it (part_draw_glow_quads' variant 0, the ship word's bit 4 clear) is
         * those alone, with it every row. */
        uint32_t order[THRUST_ROWS], mid = 0, n = 0;
        for (i = 0; i < (uint32_t)s->n_glow; i++)
            if (s->glow[i][1] > -0.3f && s->glow[i][1] < 0.3f) order[n++] = i;
        mid = n ? n : (uint32_t)s->n_glow;
        for (i = 0; i < (uint32_t)s->n_glow; i++)
            if (!(s->glow[i][1] > -0.3f && s->glow[i][1] < 0.3f) || !n) order[n++] = i;
        if (rd32(ptr) != b) *thrust_copy(cnt, 1) = rd32(ptr); /* the copy's own 3-row table, first time */
        for (i = 0; i < (uint32_t)s->n_glow; i++) {
            for (k = 0; k < 3; k++) wrf_if(b + 16u * i + 4u * k, s->glow[order[i]][k] - g_thr_d[k], &changed);
            wrf_if(b + 16u * i + 12u, s->glow[order[i]][3], &changed);
        }
        if (rd32(cnt) != mid || rd32(cnt + 4) != (uint32_t)s->n_glow || rd32(ptr) != b)
            wr32(cnt, mid), wr32(cnt + 4, (uint32_t)s->n_glow), wr32(ptr, b), changed = 1;
        if (g_thr_flame && s->n_flame) {
            uint32_t f = g_api->relocate_data(g_thr_flame);
            for (i = 0; in_ram(f) && i < 3; i++) {
                const float* r = s->flame[i < (uint32_t)s->n_flame ? i : 0];
                for (k = 0; k < 3; k++) wrf_if(f + 16u * i + 4u * k, r[k], &changed);
                wrf_if(f + 16u * i + 12u, r[3], &changed);
            }
        }
        if (g_thr_puff && s->n_puff) {
            uint32_t pf = g_api->relocate_data(g_thr_puff);
            for (k = 0; in_ram(pf) && k < 3; k++) wrf_if(pf + 4u * k, s->puff[k], &changed);
        }
        if (changed && cnt != g_thr_logged) logf_(OPENRAC_LOG_INFO, "Ships: the engines' tables written in the copy at ", (int)cnt, "");
        if (changed) g_thr_logged = cnt;
        return;
    }
    own = thrust_copy(cnt, 0);
    if (rd32(ptr) == b && own && *own) { /* ours: the game's own back */
        for (k = 0; k < THRUST_ROWS * 16; k++) wr8(b + k, g_thr_kept_b[k]);
        wr32(cnt, 3), wr32(cnt + 4, 7), wr32(ptr, *own);
        changed = 1;
    }
    if (g_thr_flame) {
        uint32_t f = g_api->relocate_data(g_thr_flame);
        for (k = 0; in_ram(f) && k < 48; k++)
            if (rd8(f + k) != g_thr_kept_f[k]) wr8(f + k, g_thr_kept_f[k]), changed = 1;
    }
    if (g_thr_puff) {
        uint32_t pf = g_api->relocate_data(g_thr_puff);
        for (k = 0; in_ram(pf) && k < 16; k++)
            if (rd8(pf + k) != g_thr_kept_p[k]) wr8(pf + k, g_thr_kept_p[k]), changed = 1;
    }
    if (changed) logf_(OPENRAC_LOG_INFO, "Ships: the engines' tables put back in the copy at ", (int)cnt, ""), g_thr_logged = 0;
}
/* Each frame: the worn ship's engines in the tables (the Star Explorer's own for none, or a catalogue older than
 * 2.9.2), the centre measured again in each level. 2.13.29: the Triple Boost bought in the Ship Shack while a ship is
 * worn (the ship word's bit 4 set there): the level's models read again, so the parked ship's thruster part is drawn
 * with all its engines at once (Import Looks gives the other parts the middle engines' fire alone). */
static uint32_t g_thr_word = 0xFFFFFFFFu;
static void thrust_frame(void) {
    const ship_entry* s;
    uint32_t w;
    if (!ships_made()) return;
    w = ship_word();
    if (g_thr_word != 0xFFFFFFFFu && (w & ~g_thr_word & 0x10u) && in_shack() && ship_worn(w)) {
        LOG("Ships: the Triple Boost bought: the parked ship read again with all its engines");
        level_reread();
    }
    g_thr_word = w;
    s = ship_worn(w);
    if (s && !s->n_glow) s = 0;
    if (!g_thr_state) {
        if (!s) return;
        thrust_find();
    }
    if (g_thr_state <= 0) return;
    thrust_apply(s);
    if ((s ? s->code : 0) != g_thr_code)
        logf_(OPENRAC_LOG_INFO, s ? "Ships: the engines' glow, flames and smoke at the exhausts of " :
              "Ships: the engines' glow, flames and smoke back at the Star Explorer's", -9999, s ? s->name : "");
    g_thr_code = s ? s->code : 0;
}

/* 2.13.30: the engine flames of the space fights (levels 5, 10, 15 and 25) at the worn ship's engines (the user: they
 * stayed at the Star Explorer's). The game draws them by a draw callback, DrawInterpolatedBeamLayers
 * (L05_004186D8-g8.c), on the ship's moby (class 4031, the holder of its parts: equipment_holder_update): flames at
 * three fixed points of its frame, (-0.135, +-0.045, 0.1) and (-0.135, 0, 0.07), the last alone without the Triple
 * Boost (its thruster part, the holder's pvars +0x4C, not class 4313), along its rows +0xC0 from +0x10; the rows are
 * unit long and the parts drawn at 0.05 (equipment_spawn_part_moby). Her points are her flight flames' (the sthrust f
 * rows: the sides' as they are, the middle one at her middle engine as the sides sit in theirs) times 0.05, and rows of
 * her own take the game's three points to them: row 0 kept (the flames' direction), rows 1 and 2 and the place moved
 * (space_warp). The holder wears those for its callback alone: moby_sync_equipment_parts (0x1D0 before the callback in
 * all twelve programs) goes in the callback's list before it, with a copy holding them and the holder as its one part,
 * and after it with x, so the flames stay the ship's and OpenRAC moves them with its body between ticks (owner_moves:
 * the holder at its parts' place when the tick's moby are read). That call also works out the holder's sphere
 * (func_002A10E8): done only where it reads nothing it can't, and the sphere, its cache and counter are put back after
 * the tick (space_flames_after). Elsewhere the callback is given the copy (the holder's pvars in it): her places,
 * without that smoothing.
 * 2.15.4: the ship moves after his update, in the camera's (cam_update_state runs camera 25's update,
 * UpdateTimedTransformState, L05_00441F30-g8.c: UpdateDrivenMobyTransform sets the holder's place and rows, syncs its
 * parts and fires its weapons). 2.13.33-2.15.2 put back the place and rows it had at his update, a tick old, after
 * each draw: her next collision sweep started two ticks back (the user: "unplayable in space"), and the flames were a
 * tick behind. Now the call after the flames copies x, a copy of the holder in one of its empty part slots, which the
 * game's own sync of its parts keeps to the tick's place and rows; her rows for the flames are those of the place it
 * will have, carried on from its last two ticks (none past a jump). */
static const uint32_t SPACE_FLAME[3][4] = {{0x4186D8u, 0x41A500u, 0x4216B0u, 0x4106D8u},  /* v1.01: levels 5, 10, 15, 25 */
                                           {0x419C78u, 0x41BAA0u, 0x422C58u, 0x411C78u},  /* v2.00 */
                                           {0x41D3D0u, 0x41F2B8u, 0x4265D8u, 0x415300u}}; /* PAL */
/* DRAW_LIST, the callback lists: stations.h */
#define HOLDER_CLASS 4031
#define SPACE_PARTS 0.05f /* the parts' size: their class's scale times this */
static uint32_t g_sf_mem;             /* game memory: the moved copy at +0, x at +0x100 (x is its own pvars, and the
                                       * copy's: +0x50 the holder, the other slots the call reads, up to +0x27C, zero.
                                       * 2.15.8: +0x50 is moby_copy_transform's slot, a plain copy; +0x40's,
                                       * equipment_copy_owner_transform, turns row 1 round when the part's pvars +4 is
                                       * set, and the holder's is in a fight: 2.15.4 handed those ticks the copy) */
static int g_sf_code = -1, g_sf_said, g_sf_level = -1;
static float g_sf_k[2][3], g_sf_d[3]; /* rows 1 and 2 and the place's move, in the ship's frame */
static uint32_t g_sf_last;            /* the holder last seen */
static uint32_t g_sf_holder;          /* the holder whose sphere, cache and counter go back after this tick */
static uint8_t g_sf_keep[35];
static uint32_t g_sf_slot;            /* the holder's pvars word holding x, 0 for none */
typedef struct { float t[3], r[3][3]; } sf_xf; /* a place and its rows */
static sf_xf g_sf_rec[2];             /* x after the last two ticks, [0] the last */
static uint32_t g_sf_rec_at[2], g_sf_recs, g_sf_tick;
static int g_sf_ticked;
static int space_warp(const ship_entry* s) {
    float m[3] = {0, 0, 0}, l[3], r[3], in = 0.0f, side;
    int i, k, n = 0;
    if (!s->n_glow || !s->n_flame) return 0;
    for (i = 0; i < s->n_glow; i++) in += s->glow[i][0];
    in = s->flame[0][0] - in / (float)s->n_glow; /* how far inside the exits the flames start (the middle one's place) */
    for (i = 0; i < s->n_glow; i++)
        if (s->glow[i][1] > -0.3f && s->glow[i][1] < 0.3f) { /* a middle engine (as thrust_apply tells them) */
            for (k = 0; k < 3; k++) m[k] += s->glow[i][k];
            n++;
        }
    for (k = 0; k < 3; k++) m[k] = n ? m[k] / (float)n + (k ? 0.0f : in) : s->flame[0][k];
    for (k = 0; k < 3; k++) l[k] = r[k] = m[k];
    for (i = 1; i < s->n_flame; i++)
        for (k = 0; k < 3; k++) (s->flame[i][1] > m[1] ? l : r)[k] = s->flame[i][k];
    for (k = 0; k < 3; k++) m[k] *= SPACE_PARTS, l[k] *= SPACE_PARTS, r[k] *= SPACE_PARTS;
    side = l[1] - r[1];
    for (k = 0; k < 3; k++) {
        if (side > 0.001f) {
            g_sf_k[0][k] = (l[k] - r[k]) / 0.09f;                    /* (+-0.045 y) to her sides */
            g_sf_k[1][k] = ((l[k] + r[k]) * 0.5f - m[k]) / 0.03f;  /* (0.03 z between them) to her middle */
        } else /* no sides: the game's frame, moved */
            g_sf_k[0][k] = k == 1, g_sf_k[1][k] = k == 2;
        g_sf_d[k] = m[k] + (k ? 0.0f : 0.135f) - 0.07f * g_sf_k[1][k]; /* (-0.135, 0, 0.07) to her middle */
    }
    return 1;
}
/* The game memory the copies take (the mod's own text copy, guest_text: written as the mod likes after). */
static uint32_t space_mem(void) {
    static char text[0x390];
    uint32_t a, k;
    if (g_sf_mem) return g_sf_mem;
    for (k = 0; k < sizeof text - 1; k++) text[k] = (char)('A' + k % 23); /* like no other text of the mod's */
    text[k] = 0;
    if (!(a = (uint32_t)g_api->guest_text(g_mod, text))) return 0;
    a = (a + 15u) & ~15u; /* the game reads its rows 16 bytes at a time */
    for (k = 0; k < 0x380u; k += 4) wr32(a + k, 0);
    return g_sf_mem = a;
}
/* The holder's place and rows at `to` (a moby to the game), moved to her engines' with `warp`; row 1 turned round with
 * `flip` (the call copying them onto the holder turns its row 1 round when its pvars' +4 is set: it comes out right). */
static void space_copy(uint32_t to, uint32_t h, int warp, int flip) {
    float r[3][3];
    uint32_t i, j;
    for (i = 0; i < 16; i += 4) wr32(to + 0x10u + i, rd32(h + 0x10u + i));
    for (i = 0; i < 48; i += 4) wr32(to + 0xC0u + i, rd32(h + 0xC0u + i));
    if (warp) {
        for (j = 0; j < 3; j++)
            for (i = 0; i < 3; i++) r[j][i] = rdf(h + 0xC0u + 16u * j + 4u * i);
        for (i = 0; i < 3; i++) {
            wrf(to + 0x10u + 4u * i, rdf(h + 0x10u + 4u * i) + g_sf_d[0] * r[0][i] + g_sf_d[1] * r[1][i] + g_sf_d[2] * r[2][i]);
            for (j = 0; j < 2; j++)
                wrf(to + 0xD0u + 16u * j + 4u * i, g_sf_k[j][0] * r[0][i] + g_sf_k[j][1] * r[1][i] + g_sf_k[j][2] * r[2][i]);
        }
    }
    if (flip)
        for (i = 0; i < 3; i++) wrf(to + 0xD0u + 4u * i, -rdf(to + 0xD0u + 4u * i));
}
static void sf_read(sf_xf* o, uint32_t m) {
    uint32_t i, j;
    for (i = 0; i < 3; i++) {
        o->t[i] = rdf(m + 0x10u + 4u * i);
        for (j = 0; j < 3; j++) o->r[j][i] = rdf(m + 0xC0u + 16u * j + 4u * i);
    }
}
static int sf_same(const sf_xf* a, const sf_xf* b) {
    const uint8_t *x = (const uint8_t*)a, *y = (const uint8_t*)b;
    size_t i;
    for (i = 0; i < sizeof *a; i++)
        if (x[i] != y[i]) return 0;
    return 1;
}
/* Where it will be a tick after b, b being a tick after a, moving on as it did: its rows (as a matrix, one row an axis)
 * turned by the tick's turn again, b a^T b, and its place by the tick's move turned with it (the camera's update moves
 * her along her own row 0: cam_update_chase_position). 0 for a jump: past 4 units or 25 degrees a tick. */
static int sf_ahead(sf_xf* c, const sf_xf* a, const sf_xf* b) {
    float q[3][3], e[3], far = 0.0f, tr = 0.0f;
    int i, j, k;
    for (i = 0; i < 3; i++) e[i] = b->t[i] - a->t[i], far += e[i] * e[i];
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) tr += a->r[i][j] * b->r[i][j]; /* 1 + 2 cos of the tick's turn */
    if (far > 16.0f || tr < 2.81f) return 0;
    for (i = 0; i < 3; i++)
        for (k = 0; k < 3; k++)
            for (q[i][k] = 0.0f, j = 0; j < 3; j++) q[i][k] += a->r[j][i] * b->r[j][k];
    for (k = 0; k < 3; k++)
        for (c->t[k] = b->t[k], j = 0; j < 3; j++) c->t[k] += e[j] * q[j][k];
    for (i = 0; i < 3; i++)
        for (k = 0; k < 3; k++)
            for (c->r[i][k] = 0.0f, j = 0; j < 3; j++) c->r[i][k] += b->r[i][j] * q[j][k];
    return 1;
}
/* s's place and rows at moby `to`, moved to her engines' (its other words left). */
static void sf_warp(uint32_t to, const sf_xf* s) {
    uint32_t i, j;
    for (i = 0; i < 3; i++) {
        wrf(to + 0x10u + 4u * i, s->t[i] + g_sf_d[0] * s->r[0][i] + g_sf_d[1] * s->r[1][i] + g_sf_d[2] * s->r[2][i]);
        wrf(to + 0xC0u + 4u * i, s->r[0][i]);
        for (j = 0; j < 2; j++)
            wrf(to + 0xD0u + 16u * j + 4u * i, g_sf_k[j][0] * s->r[0][i] + g_sf_k[j][1] * s->r[1][i] + g_sf_k[j][2] * s->r[2][i]);
    }
}
/* The holder's part slots made only with some upgrades (equipment_holder_update: the gun pair with table 3's entry,
 * classes 4322 and 4324 with tables 4 and 5); moby_sync_equipment_parts reads every slot that isn't 0. */
static const uint16_t SF_SLOTS[4] = {0x278u, 0x274u, 0x200u, 0x1FCu};
/* x in an empty part slot of the holder (pvars `vars`), so the game's sync of its parts keeps it to the holder's place
 * and rows: no row turned (x's pvars +4 zero), and func_002A10E8 does nothing for it (its state below 0). The slot's
 * word, 0 when all four are taken. */
static uint32_t sf_slot(uint32_t h, uint32_t vars, uint32_t x) {
    int k;
    if (g_sf_slot >= vars && g_sf_slot < vars + 0x280u && rd32(g_sf_slot) == x) return g_sf_slot;
    for (k = 0; k < 4; k++)
        if (!rd32(vars + SF_SLOTS[k])) {
            space_copy(x, h, 0, 0); /* its place and rows until the game's sync */
            wr8(x + 0x20, 0x80), wr32(x + 0x68, x), wr32(x + 0x40, 0), wr32(x + 0x50, h);
            wr32(vars + SF_SLOTS[k], x);
            g_sf_recs = 0;
            return g_sf_slot = vars + SF_SLOTS[k];
        }
    return g_sf_slot = 0;
}
/* x out of its slot again (the holder alive in this level), when her flames aren't drawn by it. */
static void sf_unslot(void) {
    if (g_sf_slot && in_ram(g_sf_slot) && rd32(g_sf_slot) == g_sf_mem + 0x100u) wr32(g_sf_slot, 0);
    g_sf_slot = 0;
}
/* Why moby_sync_equipment_parts may not take the holder as its part, 0 when it may: the call a function of the program
 * loaded, no mirror flag (+0x34 bit 15: func_002A10E8 turns row 1 round), the class's sphere tables it reads in memory.
 * 2.13.33: the holder in the grid (+0x98, as a placed moby is: 2.13.30 refused it, so the flames were never the ship's)
 * is moved in it as the game moves any moby there (func_002A0C68), only when the moved sphere's cells differ, and back
 * by the call after the flames. */
static const char* space_sync_refused(uint32_t h, uint32_t sync) {
    uint32_t cls = rd32(h + 0x24), at;
    int frame = rd8(h + 0x42), next = rd8(h + 0x43);
    if (!g_api->function_at(sync)) return "no call";
    if (rd16(h + 0x34) & 0x8000u) return "mirror flag";
    if ((int8_t)rd8(h + 0x20) < 0) return 0; /* it does nothing more */
    if (!in_ram(cls) || !in_ram(cls + 0x48u + 4u * 256u)) return "class";
    if (frame != next) {
        at = rd32(cls + 0x48u + 4u * (uint32_t)next);
        if (frame == 255 || !in_ram(at) || !in_ram(at + 15u)) return "sphere";
    } else if (frame == rd8(h + 0x61))
        return 0;
    at = rd32(cls + 0x48u + 4u * (uint32_t)frame);
    return in_ram(at) && in_ram(at + 15u) ? 0 : "sphere";
}
static void space_say(int how, const ship_entry* s, const char* why) { /* each way once a level */
    char line[160];
    int n;
    if (g_sf_said & how) return;
    g_sf_said |= how;
    n = str_cat(line, 0, sizeof line, how == 1 ? "Ships: the space fight's engine flames at the engines of " :
                "Ships: the space fight's engine flames at the engines (not moved with the ship between ticks: ");
    if (how != 1) n = str_cat(line, str_cat(line, n, sizeof line, why), sizeof line, ") of ");
    str_cat(line, n, sizeof line, s->name);
    LOG(line);
}
/* Each tick, after his update: the worn ship's flames, as above. */
static void space_flames_tick(void) {
    static const int LEVELS[4] = {5, 10, 15, 25};
    const ship_entry* s;
    uint32_t fn, sync, p, x, h = 0, vars, fns = 0, args = 0, cnt = 0, n = 0, f = 0, room = 0, lower, i;
    int lv = level_now(), slot, j;
    const char* why;
    sf_xf now, ahead;
    for (slot = 0; slot < 4 && LEVELS[slot] != lv; slot++) {}
    if (lv != g_sf_level) g_sf_level = lv, g_sf_said = 0, g_sf_last = 0, g_sf_slot = 0, g_sf_recs = 0; /* its moby gone */
    if (slot == 4) return;
    g_sf_tick++, g_sf_ticked = 1;
    if (!ships_made() || !(s = ship_worn(ship_word()))) {
        sf_unslot();
        return;
    }
    if (s->code != g_sf_code && !space_warp(s)) return;
    g_sf_code = s->code;
    if (!(p = space_mem())) {
        if (!(g_sf_said & 4)) g_sf_said |= 4, WARN("Ships: no game memory for the space fight's engine flames (the mod's text memory is full)");
        return;
    }
    x = p + 0x100u, fn = SPACE_FLAME[D - DISCS][slot], sync = fn - 0x1D0u, lower = D == &DISCS[1] ? 0x80u : 0u;
    for (j = 0; j < 5 && !h; j++) {
        fns = g_api->relocate_data(DRAW_LIST[j][0] - lower), args = g_api->relocate_data(DRAW_LIST[j][1] - lower);
        cnt = g_api->relocate_data(DRAW_LIST[j][2] - lower), room = DRAW_LIST[j][3];
        if (!in_ram(fns) || !in_ram(args) || !in_ram(cnt) || (n = rd32(cnt)) > room) continue;
        for (f = 0; f < n && !h; f++)
            if (rd32(fns + 4u * f) == fn) h = rd32(args + 4u * f);
    }
    if (!h) return; /* not drawn this tick */
    f--;
    if (h == p) h = g_sf_last; /* given the copy already this tick */
    if (!in_ram(h) || !in_ram(h + 0xFFu) || (int16_t)rd16(h + 0xAA) != HOLDER_CLASS) return;
    vars = rd32(h + 0x68);
    if (!in_ram(vars) || !in_ram(vars + 0x27Cu)) return;
    if (h != g_sf_last) g_sf_slot = 0, g_sf_recs = 0; /* the level's mobys made again */
    g_sf_last = h;
    if (f && rd32(fns + 4u * (f - 1u)) == sync && rd32(args + 4u * (f - 1u)) == p) return; /* in its list already */
    why = rd32(args + 4u * f) == p ? "given the copy" : n + 2u > room ? "no room" : space_sync_refused(h, sync);
    if (!why && !sf_slot(h, vars, x)) why = "no part slot free";
    if (!why) {
        /* her place this tick: the tick's move still to come (x as on_frame saw it), carried on from the last two; x
         * moved already (a mod's update moving her in his), as it is */
        sf_read(&now, x), sf_read(&ahead, h);
        if (!sf_same(&now, &ahead)) /* moved since without its parts' sync (none seen): x to it, nothing carried on */
            space_copy(x, h, 0, 0), g_sf_recs = 0, now = ahead;
        if (!(g_sf_recs >= 2 && g_sf_rec_at[0] + 1u == g_sf_tick && g_sf_rec_at[1] + 2u == g_sf_tick &&
              sf_same(&now, &g_sf_rec[0]) && sf_ahead(&ahead, &g_sf_rec[1], &g_sf_rec[0])))
            ahead = now;
        space_copy(p, h, 0, 0); /* its other words */
        sf_warp(p, &ahead);
        wr32(x + 0x40, 0), wr32(x + 0x50, h), wr32(p + 0x68, x); /* the holder a plain copy's part: no row turned */
        for (i = n - 1u; i > f; i--) /* the list's later ones two on */
            wr32(fns + 4u * (i + 2u), rd32(fns + 4u * i)), wr32(args + 4u * (i + 2u), rd32(args + 4u * i));
        wr32(fns + 4u * f, sync), wr32(args + 4u * f, p);         /* her rows on the holder */
        wr32(fns + 4u * (f + 1u), fn), wr32(args + 4u * (f + 1u), h); /* its flames */
        wr32(fns + 4u * (f + 2u), sync), wr32(args + 4u * (f + 2u), x); /* the tick's own back, from x */
        wr32(cnt, n + 2u);
        for (i = 0; i < 16; i++) g_sf_keep[i] = rd8(h + i), g_sf_keep[16 + i] = rd8(h + 0x80u + i);
        g_sf_keep[32] = rd8(h + 0x61), g_sf_keep[33] = rd8(h + 0xAC), g_sf_keep[34] = rd8(h + 0xAD);
        g_sf_holder = h;
        space_say(1, s, 0);
        return;
    }
    space_copy(p, h, 1, 0); /* the copy alone, the holder's pvars in it */
    wr32(p + 0x68, vars);
    wr32(args + 4u * f, p);
    space_say(2, s, why);
}
/* 2.13.36: the space fights' torpedoes from the tips of the Aphelion's wing guns (the user's pick: each torpedo from the
 * next of her four guns in turn, a Multi-Torpedo volley from three). UpdateShipWeapons (L05_00443D08, run at the end of
 * UpdateDrivenMobyTransform, in the camera's update) spawns them, class 0x1182 (projectile_spawn_with_target), at the
 * holder's place plus its rows times (0, 0, -0.2), and with the Multi-Torpedo two more at (0, +-0.275, 0); each then
 * flies straight on (UpdateProjectile: place plus its pvars +0 a tick), first in the next tick's moby updates. So after
 * the tick (on_frame, 2.15.4: from his update before, where they never were yet) a torpedo still on one of those
 * points, its owner (pvars +0x20) the holder, is new: it is moved to the next gun's tip (her muzzles' centres with her
 * wings open, flight frame; times 0.05, as her flames) before it moves. */
#define TORPEDO_CLASS 0x1182
static const float SE_TORPEDO[3][3] = {{0.0f, 0.0f, -0.2f}, {0.0f, -0.275f, 0.0f}, {0.0f, 0.275f, 0.0f}};
static const float APH_GUNS[4][3] = {{-0.464f, 4.380f, 2.877f}, {-0.464f, -3.496f, -0.625f}, {-0.464f, -4.285f, 2.877f},
                                     {-0.464f, 3.591f, -0.625f}}; /* upper +y, lower -y, upper -y, lower +y */
static int g_tp_next, g_tp_level = -1, g_tp_said;
static void space_torpedoes_tick(void) {
    const ship_entry* s;
    uint32_t base, h = 0, m, fresh[3][4];
    int lv = level_now(), n, i, k, j, nf[3] = {0, 0, 0};
    float hp[3], r[3][3], d, e;
    if (lv != 5 && lv != 10 && lv != 15 && lv != 25) return;
    if (lv != g_tp_level) g_tp_level = lv, g_tp_next = 0, g_tp_said = 0;
    if (!ships_made() || !(s = ship_worn(ship_word())) || s->code != APH_CODE || !in_ram(base = rd32(g_api->relocate_data(D->mobys))))
        return;
    n = list_mobys();
    for (i = 0; i < n && !h; i++)
        if (g_list[i].oclass == HOLDER_CLASS && !(g_list[i].flags & OPENRAC_MOBY_DEAD) && g_list[i].slot >= 0)
            h = base + 0x100u * (uint32_t)g_list[i].slot;
    if (!h || (int16_t)rd16(h + 0xAA) != HOLDER_CLASS) return;
    for (k = 0; k < 3; k++) {
        hp[k] = rdf(h + 0x10u + 4u * (uint32_t)k);
        for (j = 0; j < 3; j++) r[j][k] = rdf(h + 0xC0u + 16u * (uint32_t)j + 4u * (uint32_t)k);
    }
    for (i = 0; i < n; i++) {
        uint32_t vars;
        if (g_list[i].oclass != TORPEDO_CLASS || (g_list[i].flags & OPENRAC_MOBY_DEAD) || g_list[i].slot < 0) continue;
        m = base + 0x100u * (uint32_t)g_list[i].slot;
        vars = rd32(m + 0x68);
        if ((int16_t)rd16(m + 0xAA) != TORPEDO_CLASS || !in_ram(vars) || rd32(vars + 0x20) != h) continue;
        for (k = 0; k < 3; k++) { /* on a launch point: new */
            for (d = 0.0f, j = 0; j < 3; j++) {
                e = rdf(m + 0x10u + 4u * (uint32_t)j) -
                    (hp[j] + SE_TORPEDO[k][0] * r[0][j] + SE_TORPEDO[k][1] * r[1][j] + SE_TORPEDO[k][2] * r[2][j]);
                d += e * e;
            }
            if (d < 1e-6f && nf[k] < 4) {
                fresh[k][nf[k]++] = m;
                break;
            }
        }
    }
    for (k = 0; k < 3; k++) /* the middle one first, then each side's */
        for (i = 0; i < nf[k]; i++) {
            const float* g = APH_GUNS[g_tp_next];
            g_tp_next = (g_tp_next + 1) & 3;
            for (j = 0; j < 3; j++)
                wrf(fresh[k][i] + 0x10u + 4u * (uint32_t)j,
                    hp[j] + SPACE_PARTS * (g[0] * r[0][j] + g[1] * r[1][j] + g[2] * r[2][j]));
            if (!g_tp_said) g_tp_said = 1, LOG("Ships: the space fight's torpedoes leave the Aphelion's wing guns");
        }
}
/* After the tick (on_frame): x as the tick left it, for the next tick's place; the holder's sphere, its cache and
 * counter as they were before the calls; its place and rows from x if the copy's were left on it. */
static void space_flames_after(void) {
    uint32_t h = g_sf_holder, x = g_sf_mem + 0x100u, i, left = 1;
    if (g_sf_ticked && g_sf_slot && in_ram(g_sf_slot) && rd32(g_sf_slot) == x) {
        g_sf_rec[1] = g_sf_rec[0], g_sf_rec_at[1] = g_sf_rec_at[0];
        sf_read(&g_sf_rec[0], x), g_sf_rec_at[0] = g_sf_tick;
        if (g_sf_recs < 2) g_sf_recs++;
    }
    g_sf_ticked = 0;
    if (!h) return;
    g_sf_holder = 0;
    if (!in_ram(h) || (int16_t)rd16(h + 0xAA) != HOLDER_CLASS) return;
    for (i = 0; i < 16; i++) wr8(h + i, g_sf_keep[i]), wr8(h + 0x80u + i, g_sf_keep[16 + i]);
    wr8(h + 0x61, g_sf_keep[32]), wr8(h + 0xAC, g_sf_keep[33]), wr8(h + 0xAD, g_sf_keep[34]);
    for (i = 0; i < 16 && left; i += 4) left = rd32(h + 0x10u + i) == rd32(g_sf_mem + 0x10u + i);
    if (left) space_copy(h, x, 0, 0); /* the tick's own, as the call after the flames would have put them */
}

/* Sets moby record m's class number to class `want_of(orig)`. */
static void swap_to(uint32_t m, int want) {
    if (want != (int16_t)rd16(m + 0xAA)) wr16(m + 0xAA, (uint16_t)want);
}
/* The class drawing paint p on the game's class `orig` here: p's copy; for none, the game's own (its plain copy
 * where the class's number draws the worn paint). */
static int shack_class(const paint_entry* p, int orig, uint32_t w, int number_worn, const ship_entry* ship) {
    int c;
    if (ship) return is_hull(orig) ? ship_class_in(ship, p, (int)((w & SHIP_PAINT_MASK) >> 16)) : empty_of(orig) ? empty_of(orig) : orig;
    if (orig == HULL_KEY) orig = 4305 + (int)(w & 3u); /* back to the game's hull of the nose shown */
    c = paint_copy(p, orig, w);
    if (!p && number_worn) c = paint_copy(&g_plain_paint, orig, w);
    return g_shine_off ? matte_of(c) : c;
}
/* In the Ship Shack, each frame: the menu's preview models show the paint under the cursor. The parked ship
 * keeps the game's class numbers at all times: its scenes find and pose its pieces by them (2.2.3's and 2.3.1's
 * swaps made them jump about getting in and out, showed the game's paint in scenes and the standard nose on a
 * hull drawn by another class); a paint bought there, or Chrome Finish changed, shows on it as its models are read
 * again (level_reread). */
static int g_shack_level_was = -2;
static void customs_shack(void) {
    int i, held;
    if (g_level != g_shack_level_was) {
        g_shack_level_was = g_level;
        g_shack_loaded = g_json_paint, g_shack_loaded_matte = g_json_matte, g_shack_loaded_ship = g_json_ship;
        g_shack_loaded_worn = g_json_worn, g_shack_loaded_wings = g_json_wings;
    }
    if ((!g_paint_count && !g_matte_n && !ships_made()) || !in_shack()) return;
    held = g_shack_loaded != 0 || g_shack_loaded_matte || g_shack_loaded_ship; /* the game's numbers draw something else here */
    if (shack_menu()) {
        uint32_t ui = vendor_at(), objects = rd32(ui + V_OBJECTS), pw = rd32(ui + V_EQUIP);
        const paint_entry* shown = cursor_paint();
        const ship_entry* ship = cursor_ship();
        int count = (int32_t)rd32(ui + V_OBJECT_COUNT);
        for (i = 0; in_ram(objects) && i < count && i < 24; i++) {
            uint32_t m = objects + 0x100u * (uint32_t)i;
            int orig = paint_orig((int16_t)rd16(m + 0xAA));
            if (paint_index(orig) >= 0 || orig == HULL_KEY || empty_of(orig))
                swap_to(m, shack_class(shown, orig, pw, held, ship));
        }
    }
}

/* --- each frame ---------------------------------------------------------------------------------- */

static void customs_pad(uint8_t* report, int play) {
    board_pad(report, play);
    if (play && customs_any() && g_frame - g_shack_frame <= 3 && !(report[1] & PAD_SQUARE)) report[1] |= PAD_SQUARE;
}

/* In play: Square at the Ship Shack's notice opens its menu with the new paints. */
static void customs_play(int press_sq) {
    if (g_customs) {
        if (g_customs_wait > 0 && --g_customs_wait > 0) return; /* asked: waiting for the menu */
        g_customs = 0;
        g_customs_written = 0;
        icons_put_back();
        ship_icons_put_back();
    }
    if (press_sq && customs_any() && in_shack() && g_frame - g_shack_frame <= 3 && customs_for_sale() > 0) {
        request_fn request = (request_fn)level_fn(L_REQUEST);
        uint32_t at = 2; /* the Ship Shack's menu wherever no vendor of it is found */
        int i, n = list_mobys();
        for (i = 0; i < n; i++)
            if (g_list[i].oclass == SHACK_MOBY && !(g_list[i].flags & OPENRAC_MOBY_DEAD)) {
                at = moby_addr(g_list[i].slot);
                break;
            }
        g_customs = 1;
        g_customs_written = 0;
        g_customs_wait = 120;
        if (!request || request(5, 1, (int)at, 0, 0) != 0) {
            g_customs = 0;
            WARN("the Ship Shack's custom paints didn't open");
        } else
            LOG("Ship Shack: custom paints opened");
    }
}
/* In a vendor: the custom menu stays the mod's until it closes. */
static int g_chrome_sound; /* Chrome Finish turned: its sound once the level's models are read again (2 frames) */
static void customs_vendor(void) {
    if (g_customs) g_customs_wait = 0;
    if (g_chrome_sound && --g_chrome_sound == 0) vendor_buy_sound(); /* the picture back: done */
}

static void customs_load(void) {
    int k, n = 0;
    for (k = 0; k < g_paint_count * PAINT_CLASSES; k++) n += g_paints[k / PAINT_CLASSES].copy[k % PAINT_CLASSES] != 0;
    if (g_paint_count) logf_(OPENRAC_LOG_INFO, "Slim's Customs: ship paints ", g_paint_count, "");
    if (g_paint_count) logf_(OPENRAC_LOG_INFO, "Slim's Customs: ship paint models ", n, "");
    if (ships_made()) logf_(OPENRAC_LOG_INFO, "Ships: ", ships_made(), " for Browse Customs");
    ship_icons_read();
}

/* --- Chrome Finish: Cross on its entry --------------------------------------------------------------- */

static int g_chrome_held;
static void shine_pad(uint8_t* report) {
    int cross = !(report[1] & PAD_CROSS);
    if (!cross) { g_chrome_held = 0; return; }
    if (!g_chrome_held && !on_chrome()) return;
    if (!g_chrome_held) {
        uint32_t ui = vendor_at();
        g_shine_off ^= 1;
        g_chrome_sound = 2;
        wr32(ui + V_ENTRIES + ENTRY_BYTES * rd32(ui + V_CURSOR) + 20, chrome_name());
        LOG(g_shine_off ? "Chrome Finish: off" : "Chrome Finish: on");
    }
    g_chrome_held = 1;
    report[1] |= PAD_CROSS; /* held: the game never sees it */
}
