/* Model Swap Framework: a native OpenRAC mod for Ratchet & Clank: Going Commando (NTSC-U v1.01,
 * NTSC-U v2.00 Greatest Hits and PAL), by Slim Cognito.
 *
 *   - Cosmetics Stations (stations.h): every look owned (the armors up to the best owned, their colours, the
 *     imports), free, then a protection owned, then a helmet owned; and the Omniwrench (wrench.c) and its
 *     damage at Ratchet's ship. Each save's choices are kept in the book of saves (by the save's clock).
 *     Looks, helmets and colours are classes Import Looks made (mod_files.h places their files; switched
 *     with no reload, Windows). Armor Progression, Wrench Cheat and class numbers: imports/settings.txt.
 *   - Armor Progression: nine armor tiers, the game's four among five imported suits, each put on sale at
 *     every armor vendor as its planet is reached; bought, an imported suit is in Style and every tier's
 *     protection is in Protection (PROG below). Standard Progression keeps the game's four as they are;
 *     Rebalanced Progression changes them too and keeps the last tiers for challenge mode.
 *   - Arena armor vendors: in the challenge menu of Maktar's and Joba's arenas, Circle opens the
 *     game's armor vendor ("armor Circle" is drawn between the menu's "prev" and "next"). It lists
 *     the armors as the game's own vendors do; the arenas are where Tetrafiber is first sold.
 *
 * How (rac2-decomp, and the levels' own code on the disc; level_addrs.h is read from the disc):
 *   Arena vendor: request_begin_slot(5, 1, 3, 0, 0) (the weapon vendor's Square uses arg 0). The
 *   game builds the list from the "for sale" bits (0x139645, bit n for armor n); the mod sets
 *   Tetrafiber's first. The stations call the vendor's preview through its hook point (Armor Overhaul
 *   0.2.x's crash calling it was the list written at a wrong address); with Armor Progression it writes the list at
 *   g_vendor_menu_state (relocate_data) as the vendor opens.
 *   Protection: AdjustPlayerHealth (the take_damage hook) scales a hit by the 5-float table at
 *   0x1A7F30, index min(armor, 4); the mod puts the wanted multiplier in that entry for the call.
 */
#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* dladdr (mod_files.h) */
#endif
#include <stddef.h>
#include <stdint.h>

#ifndef OPENRAC_MOD_TARGET_MINOR /* the build sets it from the manifest's "api" */
#define OPENRAC_MOD_TARGET_MINOR 16
#endif
#include "openrac/openrac_mod.h"
#include "openrac/games/rac2.h"
#include "level_addrs.h"
#include "mod_files.h"
#include "wrench.h"

OPENRAC_MOD_DEFINE("rac2-model-swap-framework", "2.1.29")
#define VERSION_LINE "Model Swap Framework 2.1.29 loaded"

/* Each disc's addresses (picked at load by api->version). Fixed: the same in every level. */
typedef struct {
    const char* name;
    uint32_t map;         /* s32 current level (g_playerProgress) */
    uint32_t game_mode;   /* s32: 0 play, 3 pause, 5 vendor, 6 loading (g_current_game_mode: the one the
                           * executable reads and sets; 0x1A8F00 is level data, something else on Oozla) */
    uint32_t armor;       /* s16 the game's armor (0-4) */
    uint32_t look;        /* s32 the look loaded; the port draws its hero class */
    uint32_t hero_char;   /* u8: 0 Ratchet, 1 Clank */
    uint32_t challenge;   /* u8: set in challenge mode */
    uint32_t available;   /* g_game_flag_table[0x8D]: bit n, armor n is sold */
    uint32_t pad_press;   /* g_pad_state + 0x1C4: buttons pressed this tick */
    uint32_t skins[4];    /* cheat skin flags (looks 5-8) */
    const uint32_t* loadpack; /* per level: tex_load_level_pack */
    const uint32_t* draw;     /* per level: text_draw_small */
    const uint32_t* request;  /* per level: request_begin_slot */
    uint32_t panel[2];        /* the arena menu panels' draw: Maktar (2), Joba (11) */
    uint32_t vendor;          /* g_vendor_menu_state, before relocate_data (mode +0x50, list +0x140) */
    int32_t text_none;        /* the armor preview's text for a row of armor 0 */
    int32_t text_about;       /* armor n's description is this + n (n 1-4) */
    int32_t name_none, name_first; /* the armor vendor's name of armor 0, and of armor 1 (n: + n - 1) */
    uint32_t planets;         /* u8 per level: on the ship's map (g_abLevelAvailableFlags) */
    uint32_t mobys;           /* the moby table's first moby (a pointer; 0x100 bytes each) */
    uint32_t clock;           /* the save's clock: 8 bytes the game stamps as it saves (Platinum Weapons' book) */
    uint32_t records;         /* u8 a item: its record (g_item_slot_to_record) */
    uint32_t exp;             /* s32 a item: its experience */
    int32_t armor_prompt;     /* the armor vendor's notice text, "Activate Armor Vendor" */
    const uint32_t* notice;   /* per level: TryClaimNotice */
    int32_t ship_prompt;      /* the ship's notice text, "Enter ship." */
    int32_t exit_prompt, buy_prompt; /* "Triangle Exit", "Cross Buy" */
} disc_addrs;

/* NTSC-U v1.01 from the disc; v2.00 and PAL from rac2-decomp's symbol tables (g_playerProgress,
 * The vendor state: PAL's is v1.01's 0x21F240 (24 references in its executable; 1.0.0 had v2.00's, as
 * Platinum Weapons 0.7.2 found). Text ids read from each disc's text table.
 * g_equippedArmor, g_loadedArmorVariant, g_bPlayerMode, g_miscExtras) and the shifts Wrench Swap
 * found, every one counted in OpenRAC's own build for that disc. */
static const disc_addrs DISCS[3] = {
    {"NTSC-U disc (v1.01)", 0x1A79F0u, 0x1A8BB0u, 0x1A7A18u, 0x1A7290u, 0x18C0D4u, 0x1A7A0Au, 0x139645u, 0x138344u,
     {0x1A7A4Au, 0x1A7A49u, 0x1A7A4Bu, 0x1A7A42u}, L_LOADPACK_NTSC, L_DRAW_NTSC, L_REQUEST_NTSC,
     {PANEL_MAKTAR_NTSC, PANEL_JOBA_NTSC}, 0x21F240u, 0x3188, 0x2FD1, 0xAB2, 0xAAD, 0x1A7BC8u, 0x1B1B5Cu,
     0x1A7360u, 0x139568u, 0x139868u, 0x27FE, L_NOTICE_NTSC, 0x2798, 0x2D4F, 0x1125},
    {"NTSC-U Greatest Hits disc (v2.00)", 0x1A79F8u, 0x1A8BB0u, 0x1A7A20u, 0x1A7290u, 0x18C0D4u, 0x1A7A12u, 0x139645u,
     0x138344u, {0x1A7A52u, 0x1A7A51u, 0x1A7A53u, 0x1A7A4Au}, L_LOADPACK_NTSC2, L_DRAW_NTSC2, L_REQUEST_NTSC2,
     {PANEL_MAKTAR_NTSC2, PANEL_JOBA_NTSC2}, 0x21F1C0u, 0x301E, 0x2E67, 0x331D, 0x3318, 0x1A7BD0u, 0x1B1ADCu,
     0x1A7360u, 0x139568u, 0x139868u, 0x1350, L_NOTICE_NTSC2, 0x12EA, 0x2BE5, 0x31B1},
    {"PAL disc (SCES_516.07)", 0x1A7A78u, 0x1A8C60u, 0x1A7AA0u, 0x1A7310u, 0x18C154u, 0x1A7A92u, 0x1396C5u, 0x1383C4u,
     {0x1A7AD2u, 0x1A7AD1u, 0x1A7AD3u, 0x1A7ACAu}, L_LOADPACK_PAL, L_DRAW_PAL, L_REQUEST_PAL,
     {PANEL_MAKTAR_PAL, PANEL_JOBA_PAL}, 0x21F240u, 0x109C, 0xEF5, 0xAB2, 0xAAD, 0x1A7C50u, 0x1B1B5Cu,
     0x1A73E0u, 0x1395E8u, 0x1398E8u, 0x1350, L_NOTICE_PAL, 0x12EA, 0xB60, 0x1125},
};
static const disc_addrs* D;

#define A_MAP       (D->map)
/* g_current_game_mode where the level loaded now keeps it (a level program moves its globals: Oozla's
 * isn't where most levels keep it). */
#define A_GAME_MODE (game_mode_at())
static const openrac_api* g_api;
static uint32_t game_mode_at(void) { /* the moved word when it holds a mode, else 2.0.2's (right on most levels) */
    uint32_t a = g_api->relocate_data(D->game_mode), old = D == &DISCS[2] ? 0x1A8F80u : 0x1A8F00u;
    return a && *(volatile uint32_t*)(g_api->memory + a) <= 16u ? a : old;
}
#define A_ARMOR     (D->armor)
#define A_LOOK      (D->look)
#define A_HERO_CHAR (D->hero_char)
#define A_CHALLENGE (D->challenge)
#define A_PAD_PRESS (D->pad_press)
#define A_SKIN_FLAGS (D->skins)
#define L_LOADPACK  (D->loadpack)
#define L_DRAW      (D->draw)
#define L_REQUEST   (D->request)

/* The damage table (5 floats, by min(armor, 4)) is level data: its address differs between discs,
 * so it is found by its values in the level's first data after each level load (NTSC-U 0x1A7F30). */
static const uint32_t DAMAGE_TABLE[5] = {0x3F800000u, 0x3F2B851Fu, 0x3EE147AEu, 0x3E99999Au, 0x3DCCCCCDu};
static uint32_t g_damage_at;

#define PAD_CIRCLE 0x20u
#define GLYPH_SQUARE 0x13
#define GLYPH_CIRCLE "\x11"

/* Vendor state fields. */
#define V_MODE    0x50u
#define V_SCROLL  0x6Cu
#define V_CURSOR  0x80u
#define V_ENTRIES 0x140u
#define V_COUNT   0x740u
#define MAX_ENTRIES 8

/* --- the armors, in tier order ------------------------------------------------------- */

typedef struct {
    int number;       /* the look (the game's armor number for 0-4) */
    float taken;      /* damage taken */
    int price;
} armor;

static const armor ARMORS[] = {
    {0, 1.00f, 0},          /* Commando Suit */
    {1, 0.67f, 25000},      /* Tetrafiber */
    {2, 0.44f, 100000},     /* Duraplate */
    {3, 0.30f, 250000},     /* Electrosteel */
    {4, 0.10f, 1000000},    /* Carbonox */
};
#define ARMOR_COUNT 5
static const char* ARMOR_NAMES[ARMOR_COUNT] = {"Commando Suit", "Tetrafiber",
                                               "Duraplate", "Electrosteel", "Carbonox"};

/* Tier of a look number, -1 for none. */
static int tier_of(int number) {
    int t;
    for (t = 0; t < ARMOR_COUNT; t++)
        if (ARMORS[t].number == number) return t;
    return -1;
}

/* --- Armor Progression (Import Looks' setting) ------------------------------------------------------
 * The armors in nine tiers past the Commando Suit: the game's four rebalanced among five imported suits
 * (each while Import Looks has made it). A tier goes on sale at every armor vendor when its level is first
 * visited (or, `at_vendor`, when Ratchet reaches that level's armor vendor, where its checkpoint is), in
 * the challenge mode given or later (the save's counter: 1 the first), until it or a better tier is owned.
 * A save that turns Armor Progression on catches up: the tiers of the levels on its map are on sale. Owning a tier owns those below it
 * (Armor, Style, Protection), as the game's own armors do. As an armor vendor opens the mod writes its
 * list (+0x140, rows {icon, price, armor}, the count at +0x740): an imported suit's row has the armor
 * worn now, so the game's purchase takes the bolts and keeps the armor, and the mod records the tier
 * (the game can't sell while Carbonox is worn: it is the last tier). Names, descriptions and the
 * purchase popup come through the Text_ById hook. */
typedef struct {
    const char* id;    /* the imported look in the catalogue; 0 for a game armor */
    int game;          /* the game's armor number, -1 for an import */
    float taken;       /* damage taken */
    int price;
    int level, at_vendor; /* on sale from a visit to that level (at_vendor: reaching its armor vendor) */
    int challenge;     /* in that challenge mode or later (0 any) */
    const char* about; /* an import's vendor description, '#' its percentage (a game armor's is the game's) */
    int key;           /* the armor's place in the save data (its Rebalanced tier), whichever table is on */
} prog_tier;
#define ABOUT_ALPHA "A basic modification to the standard Megacorp Commando-Matic body armor, the Alpha Combat Suit is " \
    "comfortable and durable. While it won't stop a laser blast, it is capable of reducing incoming damage by #%."
#define ABOUT_MAGNA "A full-body personal armor system reinforced with an energy-absorbing alloy called Magnaplate. Megacorp " \
    "guarantees their new Magnaplate armor system will reduce damage from enemy fire by a full #%."
#define ABOUT_ADAM "Adamantine is one of the hardest substances in the galaxy. Megacorp scientists claim that their brand new " \
    "and nearly indestructible Adamantine armor suit will absorb at least #% of the energy of any incoming " \
    "projectile or energy blast."
#define ABOUT_AEGIS "Aegis Mark V combines Adamantine plates with a web of integrated forcefields and a sophisticated AI that " \
    "responds automatically to any attack, redistributing power and angling the armor plates to absorb up to " \
    "#% of incoming damage."
#define ABOUT_INFERNOX "The Infernox suit combines Carbonox alloys, a nanotech control system, and an onboard Quantum Hellfire " \
    "generator to create a blazing barrier of total protection. Test results indicate that the Infernox system " \
    "reduces damage by an unbelievable #%!"
/* Rebalanced Progression: the game's armors changed too, the last tiers in challenge mode. */
static const prog_tier REBALANCED[] = {
    {0, 0, 1.00f, 0, 0, 0, 0, 0, 0},
    {"uya0", -1, 0.90f, 15000, 2, 0, 0, ABOUT_ALPHA, 1},
    {0, 1, 0.80f, 30000, 9, 0, 0, 0, 2},
    {"uya1", -1, 0.70f, 55000, 11, 0, 0, ABOUT_MAGNA, 3},
    {0, 2, 0.60f, 80000, 13, 1, 0, 0, 4},
    {"uya2", -1, 0.50f, 150000, 16, 1, 0, ABOUT_ADAM, 5},
    {0, 3, 0.40f, 300000, 2, 0, 1, 0, 6},
    {"uya3", -1, 0.30f, 500000, 11, 0, 1, ABOUT_AEGIS, 7},
    {"uya4", -1, 0.15f, 1000000, 13, 0, 2, ABOUT_INFERNOX, 8},
    {0, 4, 0.05f, 5000000, 19, 1, 2, 0, 9},
};
/* Standard Progression: the game's armors as the game has them (protection, price, vendor), the imported
 * suits among them; none in challenge mode only. */
static const prog_tier STANDARD[] = {
    {0, 0, 1.00f, 0, 0, 0, 0, 0, 0},
    {"uya0", -1, 0.85f, 20000, 2, 0, 0, ABOUT_ALPHA, 1},
    {0, 1, 0.67f, 25000, 9, 0, 0, 0, 2},
    {"uya1", -1, 0.60f, 40000, 9, 0, 0, ABOUT_MAGNA, 3},
    {"uya2", -1, 0.52f, 80000, 11, 0, 0, ABOUT_ADAM, 5},
    {0, 2, 0.44f, 100000, 13, 1, 0, 0, 4},
    {0, 3, 0.30f, 250000, 16, 1, 0, 0, 6},
    {"uya3", -1, 0.25f, 300000, 16, 1, 0, ABOUT_AEGIS, 7},
    {"uya4", -1, 0.20f, 500000, 19, 1, 0, ABOUT_INFERNOX, 8},
    {0, 4, 0.10f, 1000000, 19, 1, 0, 0, 9},
};
static const prog_tier* PROG = REBALANCED; /* the table chosen in Import Looks */
#define PROG_COUNT 10
#define PROG_CARBONOX 9
#define IGNORE_PERCENT 3  /* Carbonox (Rebalanced Progression): hits that do no damage */
#define PROTECT_PROG 100  /* g_protect for PROG[p] while Armor Progression is on: 100 + p */
#define ROW_ICON 0xEA92   /* the list's icons are 0xEA92 + armor */
#define GOT_POPUP 0x129A  /* the purchase popup of armor n (1-4) is this + n; armor 0's is text 0 */
#define ROWS_MAX 16
#define SLOT_ABOUT (OPENRAC_RAC2_TEXT_SLOT + 4)
#define SLOT_GOT (OPENRAC_RAC2_TEXT_SLOT + 5)
#define SLOT_NAME (OPENRAC_RAC2_TEXT_SLOT + 6)
#define OFF_GUEST_TEXT 1392u /* guest_text's place in the interface (1.22), as Platinum Weapons reads it */
static int g_standard;          /* Standard Progression (Import Looks' setting), else Rebalanced */
static int g_prog_bought;       /* the best imported tier bought (save data) */
static int g_for_sale;          /* bit p: every armor vendor sells PROG[p] (save data) */
static int g_rows[ROWS_MAX];    /* the open armor vendor's rows: their tiers */
static int g_row_count = -1;    /* -1: the open armor vendor's list not written yet */
static int32_t g_bolts_seen;    /* the bolts last frame, while an armor vendor is open */
static int g_row_was = -1;      /* the row under the vendor's cursor last frame */
static uint32_t g_rand = 0x2545F491u;
static uint8_t g_colour[PROG_COUNT]; /* Color: the variant chosen for each tier's armor (save data) */
static int protect_now(void);
static float taken_of(int v);
static uint32_t vendor_text(int32_t id);
static uint32_t stations_text(int32_t id);
static int g_sess; /* a Cosmetics Station's or the ship's list is open (stations.h) */
static int is_station(uint32_t moby); /* a Cosmetics Station (stations.h): not an armor vendor */
static int str_cat(char* out, int at, int max, const char* s);

/* --- the arenas ------------------------------------------------------------------------ */

typedef struct {
    int level;
    int controller_class;
    int panel; /* index in disc_addrs.panel */
} arena;

static const arena ARENAS[2] = {
    {2, 2905, 0},  /* Maktar */
    {11, 3466, 1}, /* Joba */
};
/* "prev"'s colour in both arena panels (level data, 0x90FFFFFF on the NTSC-U disc). */
#define PREV_COLOUR 0x90FFFFFFu
/* The panels' y scale (1.0, or 14/13 with a display option): read through the first
 * lui/lwc1 pair in the panel's draw (NTSC-U 0x1B3E04), found once per arena level. */
static uint32_t g_scale_at;

#define MENU_STATE 7
/* The port's text slots are shared: a text is printed as soon as it is looked up, so a slot is
 * free again after. Slots 0 and 1 are NG++'s weapon vendor's, never on screen with these. */
#define SLOT_A (OPENRAC_RAC2_TEXT_SLOT + 0)
#define SLOT_B (OPENRAC_RAC2_TEXT_SLOT + 1)
#define PROMPT "armor " GLYPH_CIRCLE
#define PROMPT_X 218
#define PROMPT_Y 213 /* "prev"'s 208 plus 5: below the frame's notch (your 0.1.5 test) */

/* --- state ----------------------------------------------------------------------------- */

static openrac_mod* g_mod;
static openrac_rac2_Text_ById g_text_original;
static openrac_rac2_Text_ById g_text_named; /* the game's lookup by name (the port's, with the mods' text slots):
                                            * the original past the hook knows no slots, and gave addresses
                                            * in the game's own data (Oozla: the boss bar's timer) */
static openrac_rac2_Hero_TakeDamage g_damage_original;

static int g_level = -1;         /* the level playing, -1 none */
static const arena* g_arena;     /* the arena level playing, or null */
static int g_menu_active;        /* an arena's challenge menu is up */
static uint32_t g_frame, g_prompt_frame; /* the prompt is drawn once a frame */
static int g_wait;               /* frames left waiting for the arena vendor asked for */
static int g_from_arena;         /* the armor vendor open now was the arena's */
static int g_vendor_done;        /* the open armor vendor's list is the mod's */

static int g_pick = -1;          /* Armor: the look worn, -1 the best owned's */
static int g_protect = -1;       /* the armor whose protection is taken; -1: the best owned */
static int g_last_owned = -1;    /* the best armor last seen (a change is a purchase) */
static int g_look_backoff;       /* frames before trying to load the look again */
static int g_files_ok;           /* the mod's folder was found */
static int g_draw_ready;         /* the levels' classes.json are written and the look limit lifted */
static int g_style;              /* Style: the look slot drawn (0 the armor's own, 9+ an import) */
static int g_helmet = 0xFF;      /* Helmet: its menu index (0 the first helmet, 1 none, 2+ the others), 0xFF the look's own */
static int g_feet_hide; /* Foot Items (the Cosmetics Station's last step): 1 invisible (book: flags bit 2) */
static int g_speed_hooked;       /* Hero_Update hooked (stations.h): Carbonox keeps the game's foot pieces */
static int g_imports_ready;      /* the imports' classes are in every level */
static int g_slot_numbers = 1;   /* Slot numbers (save data) */
static int g_cheat_on;           /* Wrench Cheat (save data) */
static int g_caught_up;          /* Armor Progression has caught this save up (save data) */
static int g_recheck = 1;        /* a save loaded: the level's and the map's tiers are looked at again */
static int g_under = -1;         /* the look the game has loaded while A_LOOK names a drawn class */

typedef int (*request_fn)(int index, int mode, int arg_a, int arg_b, int flag);
typedef void (*void_fn)(void);
typedef void (*int_fn)(int value);
typedef void (*draw_fn)(int x, int y, uint64_t colour, uint32_t text, int length);

/* --- small helpers ------------------------------------------------------------------- */

static uint8_t rd8(uint32_t a) { return *(volatile uint8_t*)(g_api->memory + a); }
static uint32_t rd32(uint32_t a) { return *(volatile uint32_t*)(g_api->memory + a); }
static void wr8(uint32_t a, uint8_t v) { *(volatile uint8_t*)(g_api->memory + a) = v; }
static void wr32(uint32_t a, uint32_t v) { *(volatile uint32_t*)(g_api->memory + a) = v; }
static uint16_t rd16(uint32_t a) { return *(volatile uint16_t*)(g_api->memory + a); }
static void wr16(uint32_t a, uint16_t v) { *(volatile uint16_t*)(g_api->memory + a) = v; }
static float rdf(uint32_t a) { return *(volatile float*)(g_api->memory + a); }
static void wrf(uint32_t a, float v) { *(volatile float*)(g_api->memory + a) = v; }
static int in_ram(uint32_t a) { return a >= 0x100000u && a < 0x2000000u; }
/* The game's armor number as it reads it now (in Ratchet's update it can be the stand-in for his foot
 * pieces: stations.h approach_speed), and the player's own (the one saved, owned and worn). The game can
 * run frames of its own (a death's fade) inside his update, so the mod's other code (and on_frame) can run
 * while the stand-in is there: it asks game_armor, never the number itself. */
static int g_armor_real = -1;
static int armor_live(void) { return (int16_t)(rd32(A_ARMOR) & 0xFFFF); }
static int game_armor(void) { return g_armor_real >= 0 ? g_armor_real : armor_live(); }
static void copy_mem(void* to, const void* from, uint32_t n) {
    volatile uint8_t* t = (volatile uint8_t*)to;
    const uint8_t* f = (const uint8_t*)from;
    while (n--) *t++ = *f++;
}
static int same_start(const char* s, const char* start) {
    while (*start && *s == *start) s++, start++;
    return !*start;
}
static int challenge_count(void);
/* An interface entry the running OpenRAC has (its table is at least that long). */
#define HAS(field) (g_api->size >= offsetof(openrac_api, field) + sizeof(void*))

/* The best armor owned (the game's). */
static int owned(void) {
    int a = game_armor();
    return a < 0 ? 0 : a > 4 ? 4 : a;
}

static void logf_(int level, const char* a, int n, const char* b) {
    char buf[200];
    int i = 0;
    for (; a && *a && i < 150; a++) buf[i++] = *a;
    if (n != -9999) {
        char d[12];
        int k = 0, neg = n < 0;
        unsigned u = neg ? (unsigned)(-n) : (unsigned)n;
        do { d[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 11);
        if (neg) buf[i++] = '-';
        while (k) buf[i++] = d[--k];
    }
    for (; b && *b && i < 198; b++) buf[i++] = *b;
    buf[i] = 0;
    g_api->log(g_mod, level, buf);
}
#define LOG(s) logf_(OPENRAC_LOG_INFO, (s), -9999, 0)
#define WARN(s) logf_(OPENRAC_LOG_WARN, (s), -9999, 0)

static int level_now(void) {
    int32_t l = (int32_t)rd32(A_MAP);
    if (l < 0 || l >= LEVEL_COUNT || g_api->loaded_level() != l || L_LOADPACK[l] == 0) return -1;
    return l;
}

static void* level_fn(const uint32_t* table) {
    if (g_level < 0 || table[g_level] == 0) return 0;
    return g_api->function_at(table[g_level]);
}

/* A text of the mod's in one of the port's slots; returns its game address, 0 when there is none. */
static uint32_t slot_text(int slot_id, const char* text, int* length) {
    uint32_t slot = g_text_named ? (uint32_t)g_text_named(slot_id) : 0;
    int n;
    if (slot < 0xE0000000u || slot >= 0xE0800000u) return 0; /* the port's slots are in its own memory */
    for (n = 0; text[n] && n < OPENRAC_RAC2_TEXT_SLOT_BYTES - 1; n++) wr8(slot + (uint32_t)n, (uint8_t)text[n]);
    wr8(slot + (uint32_t)n, 0);
    if (length) *length = n;
    return slot;
}


/* --- settings chosen in Import Looks (imports/settings.txt, name=0/1 a line) ---------------------------
 * Armor Progression, Wrench Cheat and the class numbers are the install's, not a save's: they are in the mod's
 * folder, so deleting or updating the mod takes them away with it. */
static int g_ship_ok;            /* this save has repaired the ship on Tabora (book) */
static void read_install_settings(void) {
    static char buf[512];
    int n = mf_read("imports/settings.txt", buf, sizeof buf - 1), i = 0;
    int rebalanced = 0; /* no settings yet: Standard, the game's own armors */
    g_cheat_on = 0, g_slot_numbers = 0;
    if (n <= 0) n = 0;
    buf[n] = 0;
    while (i < n) {
        const char* line = buf + i;
        int on;
        while (i < n && buf[i] != '\n') i++;
        on = i > 0 && buf[i - (buf[i - 1] == '\r' ? 2 : 1)] == '1';
        i++;
        if (same_start(line, "progression=")) rebalanced = on;
        else if (same_start(line, "wrench_cheat=")) g_cheat_on = on;
        else if (same_start(line, "class_numbers=")) g_slot_numbers = on;
    }
    g_standard = !rebalanced;
    PROG = g_standard ? STANDARD : REBALANCED;
    logf_(OPENRAC_LOG_INFO, g_standard ? "Standard Progression" : "Rebalanced Progression", -9999,
          g_cheat_on ? ", Wrench Cheat on" : ", Wrench Cheat off");
}

/* --- each save's choices: the book of saves ----------------------------------------------------------
 * As Platinum Weapons keeps its bits (NG++'s save_book way): OpenRAC's per-save data never comes back on
 * a load (Platinum Weapons 0.3.6; 1.0.0's log: "wrench save data: none"), so the choices are kept in the
 * mod's data folder (saves.bin), by the save's clock, the 8 bytes the game stamps as it saves (an autosave
 * too). A clock the book has brings its choices back (a save loaded); one it hasn't keeps the choices in
 * play when the save's data hardly changed that tick (the same game saved), else the defaults (another
 * save); zeros (the title, a new game) are the defaults, the last game's kept aside for challenge mode's
 * next game. Nothing is written to the memory card. A record: the clock, then
 * 'M', 9, armor look, protection, Style, Helmet, imported tier bought, tiers for sale (2), colours (3),
 * flags (bit 0 caught up, 1 ship repaired, 2 foot items invisible), the wrench's 5 bytes. */
#define REC_BYTES (13 + WRENCH_SAVE_BYTES)
#define BOOK_MAX 64
static uint8_t g_book[BOOK_MAX][8 + REC_BYTES];
static int g_book_n;
static uint8_t g_clock[8];
static int g_clock_seen, g_from_nothing = 1, g_carried;
static uint8_t g_carry[REC_BYTES];
typedef struct {
    int32_t bolts, armor, exp[56];
    uint8_t rec[56];
} save_print;
static save_print g_print, g_carry_print;
static int g_print_seen;
static char g_book_path[MF_PATH_MAX];

/* The tier of a key (the save data's armor numbering, PROG[p].key), 0 none. */
static int tier_of_key(int k) {
    int p;
    for (p = 0; p < PROG_COUNT; p++)
        if (PROG[p].key == k) return p;
    return 0;
}
static void state_bytes(uint8_t* d) {
    int p, k, sale = 0;
    int prot = g_protect >= PROTECT_PROG && g_protect < PROTECT_PROG + PROG_COUNT ? PROTECT_PROG + PROG[g_protect - PROTECT_PROG].key : g_protect;
    for (p = 0; p < PROG_COUNT; p++)
        if ((g_for_sale >> p) & 1) sale |= 1 << PROG[p].key;
    d[0] = 'M', d[1] = 9, d[2] = (uint8_t)(g_pick >= 0 ? g_pick : 0xFF), d[3] = (uint8_t)(prot >= 0 ? prot : 0xFF);
    d[4] = (uint8_t)g_style, d[5] = (uint8_t)g_helmet, d[6] = (uint8_t)PROG[g_prog_bought].key;
    d[7] = (uint8_t)sale, d[8] = (uint8_t)(sale >> 8), d[9] = d[10] = d[11] = 0;
    for (p = 1; p < PROG_COUNT; p++)
        k = PROG[p].key, d[9 + (k - 1) / 4] |= (uint8_t)((g_colour[p] & 3) << ((k - 1) % 4 * 2));
    d[12] = (uint8_t)((g_caught_up ? 1 : 0) | (g_ship_ok ? 2 : 0) | (g_feet_hide ? 4 : 0));
    wrench_save_bytes(d + 13);
}

/* The choices of a record (0: the defaults). */
static void state_from(const uint8_t* d) {
    int p, k, sale, ok = d && d[0] == 'M' && d[1] == 9;
    g_pick = ok && d[2] != 0xFF && tier_of(d[2]) >= 0 ? d[2] : -1;
    g_protect = ok && d[3] >= PROTECT_PROG && d[3] < PROTECT_PROG + PROG_COUNT ? PROTECT_PROG + tier_of_key(d[3] - PROTECT_PROG) : -1;
    g_style = ok ? d[4] : 0;
    g_helmet = ok ? d[5] : 0xFF;
    g_prog_bought = ok && d[6] < PROG_COUNT ? tier_of_key(d[6]) : 0;
    sale = ok ? d[7] | d[8] << 8 : 0;
    g_for_sale = 0;
    for (p = 0; p < PROG_COUNT; p++) {
        k = PROG[p].key;
        if ((sale >> k) & 1) g_for_sale |= 1 << p;
        g_colour[p] = ok && k ? (uint8_t)((d[9 + (k - 1) / 4] >> ((k - 1) % 4 * 2)) & 3) : 0;
    }
    g_caught_up = ok && (d[12] & 1);
    g_ship_ok = ok && (d[12] & 2);
    g_feet_hide = ok && (d[12] & 4);
    wrench_load_bytes(ok ? d + 13 : 0, ok ? 2 : 0);
    wrench_set_cheat(g_cheat_on);
    g_last_owned = -1; /* the loaded save's armor is not a purchase */
    g_recheck = 1;
}

static void book_file(int write) {
    if (!g_book_path[0]) return;
    if (write) mf_write(g_book_path, g_book, (size_t)g_book_n * sizeof g_book[0]);
    else {
        int n = mf_read(g_book_path, g_book, sizeof g_book);
        g_book_n = n > 0 ? n / (int)sizeof g_book[0] : 0;
    }
}

static int book_find(const uint8_t* clock) {
    int i, k;
    for (i = g_book_n - 1; i >= 0; i--) {
        for (k = 0; k < 8 && g_book[i][k] == clock[k]; k++) {}
        if (k == 8) return i;
    }
    return -1;
}

/* The choices in play kept under `clock` (written only when they differ from the record's). */
static void book_keep(const uint8_t* clock) {
    uint8_t d[REC_BYTES];
    int i = book_find(clock), k;
    state_bytes(d);
    if (i >= 0) {
        for (k = 0; k < REC_BYTES && g_book[i][8 + k] == d[k]; k++) {}
        if (k == REC_BYTES) return;
    } else {
        if (g_book_n == BOOK_MAX) {
            for (k = 1; k < BOOK_MAX; k++) copy_mem(g_book[k - 1], g_book[k], sizeof g_book[0]);
            g_book_n--;
        }
        i = g_book_n++;
    }
    copy_mem(g_book[i], clock, 8);
    copy_mem(g_book[i] + 8, d, REC_BYTES);
    book_file(1);
}

static void read_print(save_print* p) {
    int i;
    p->bolts = (int32_t)rd32(A_MAP + 8u);
    p->armor = game_armor();
    for (i = 0; i < 56; i++) {
        p->exp[i] = (int32_t)rd32(D->exp + 4u * (uint32_t)i);
        p->rec[i] = rd8(D->records + (uint32_t)i);
    }
}
static int print_changes(const save_print* a, const save_print* b) {
    int i, n = (a->bolts != b->bolts) + (a->armor != b->armor);
    for (i = 0; i < 56; i++) n += a->exp[i] != b->exp[i] || a->rec[i] != b->rec[i];
    return n;
}

/* Each tick, at the title too. */
static void watch_clock(void) {
    uint8_t clock[8];
    save_print now;
    int k, zero = 1, i, changes;
    for (k = 0; k < 8; k++) zero &= (clock[k] = rd8(D->clock + (uint32_t)k)) == 0;
    read_print(&now);
    for (k = 0; k < 8 && g_clock_seen && clock[k] == g_clock[k]; k++) {}
    if (k < 8 || !g_clock_seen) {
        changes = g_print_seen ? print_changes(&g_print, &now) : 999;
        g_clock_seen = 1;
        copy_mem(g_clock, clock, 8);
        if (zero) {
            if (!g_from_nothing) { /* kept aside for challenge mode's next game */
                g_carried = 1;
                state_bytes(g_carry);
                copy_mem(&g_carry_print, &now, sizeof now);
            }
            state_from(0);
            g_from_nothing = 1;
        } else if ((i = book_find(clock)) >= 0) {
            state_from(g_book[i] + 8);
            LOG("this save's choices taken from the book");
        } else if (!g_from_nothing) {
            if (changes >= 2) state_from(0); /* another save, never seen: the defaults */
        } else if (g_carried && challenge_count() > 0 && print_changes(&g_carry_print, &now) < 2) {
            state_from(g_carry); /* challenge mode started from the last game */
            LOG("challenge mode: the last game's choices carried over");
        } else {
            state_from(0);
        }
        if (!zero) {
            g_from_nothing = 0;
            g_carried = 0;
            book_keep(clock);
        }
    }
    copy_mem(&g_print, &now, sizeof now);
    g_print_seen = 1;
}

/* A choice made: kept with the game's next save (its clock moving), as the game keeps its own. */
static void save_settings(void) {}

static void book_init(void) {
    const char* dir = g_api->data_dir && HAS(data_dir) ? g_api->data_dir(g_mod) : 0;
    int n = 0, ascii = 1;
    const char* c;
    for (c = dir; c && *c; c++) ascii &= (unsigned char)*c < 0x80;
    if (dir && ascii) { /* the mod's data folder (kept through updates), else the mod's own folder */
        while (*dir && n < MF_PATH_MAX - 16) g_book_path[n++] = *dir++;
        for (c = "/saves.bin"; *c; c++) g_book_path[n++] = *c;
        g_book_path[n] = 0;
    } else {
        for (c = "saves.bin"; *c; c++) g_book_path[n++] = *c;
        g_book_path[n] = 0;
    }
    book_file(0);
    logf_(OPENRAC_LOG_INFO, "book of saves: ", g_book_n, " saves known");
}

/* --- level data found at runtime -------------------------------------------------------- */

static uint32_t find_damage_table(void) {
    uint32_t a, base = A_MAP & ~0xFFu; /* the levels' data start near here on every disc */
    for (a = base; a < base + 0x8000u; a += 4) {
        int k;
        for (k = 0; k < 5 && rd32(a + 4u * (uint32_t)k) == DAMAGE_TABLE[k]; k++) {}
        if (k == 5) return a;
    }
    return 0;
}

/* The first lui/lwc1 pair in the arena panel's draw reads the y scale. */
static uint32_t find_scale(const arena* a) {
    uint32_t f = D->panel[a->panel], hi[32];
    int k, set[32] = {0};
    if (!in_ram(f)) return 0;
    for (k = 0; k < 400; k++) {
        uint32_t w = rd32(f + 4u * (uint32_t)k), op = w >> 26, rs = (w >> 21) & 31, rt = (w >> 16) & 31;
        if (op == 0x0F) { hi[rt] = (w & 0xFFFFu) << 16; set[rt] = 1; }
        if (op == 0x31 && set[rs]) return hi[rs] + (uint32_t)(int32_t)(int16_t)(w & 0xFFFFu);
    }
    return 0;
}

/* --- protection ------------------------------------------------------------------------ */

/* The hit's multiplier goes into the table entry the game reads for its armor, for this call
 * only; the original (and any other mod's) does the rest. */
static void take_damage(int32_t amount) {
    int game = armor_live(), index; /* the entry the game reads now */
    uint32_t at;
    float keep, want;
    index = game < 0 ? 0 : game > 4 ? 4 : game;
    at = g_damage_at + 4u * (uint32_t)index;
    if (amount <= 0 || !g_damage_at) {
        g_damage_original(amount);
        return;
    }
    if (!g_standard && protect_now() == PROTECT_PROG + PROG_CARBONOX) { /* Rebalanced Carbonox: some hits do nothing */
        g_rand = (g_rand ^ g_frame) * 1103515245u + 12345u;
        if ((g_rand >> 16) % 100u < IGNORE_PERCENT) return;
    }
    want = taken_of(protect_now());
    keep = rdf(at);
    if (keep == want) {
        g_damage_original(amount);
        return;
    }
    wrf(at, want);
    g_damage_original(amount);
    wrf(at, keep);
}

/* --- texts ----------------------------------------------------------------------------- */

/* Draws "armor Circle" between an arena panel's "prev" and "next", as the panel draws them. */
static void draw_prompt(void) {
    draw_fn draw = (draw_fn)level_fn(L_DRAW);
    uint32_t text;
    union { uint32_t u; float f; } bits;
    float scale;
    int n = 0, y;
    if (!g_arena || !draw) return;
    text = slot_text(SLOT_A, PROMPT, &n);
    if (!text) return;
    bits.u = g_scale_at ? rd32(g_scale_at) : 0x3F800000u;
    scale = bits.f;
    if (!(scale > 0.1f && scale < 10.0f)) scale = 1.0f;
    y = (int)((float)PROMPT_Y * scale + 0.5f);
    draw(PROMPT_X, y, (uint64_t)(int64_t)(int32_t)PREV_COLOUR, text, n);
}

static int32_t text_by_id(int32_t id) {
    uint32_t at;
    int n, square = 0;

    at = stations_text(id);
    if (!at) at = vendor_text(id);
    if (at) return (int32_t)at;

    /* The panel's hint lines are the texts it looks up while the menu is up; the one with the
     * Square button (the vendor hint) marks the panel being drawn (no text ids: PAL numbers its
     * texts differently). Once a frame. */
    if (!g_menu_active || g_prompt_frame == g_frame) return g_text_original(id);
    at = (uint32_t)g_text_original(id);
    if (!in_ram(at)) return (int32_t)at;
    for (n = 0; n < 95 && rd8(at + (uint32_t)n); n++)
        if (rd8(at + (uint32_t)n) == GLYPH_SQUARE) square = 1;
    if (square) { /* the panel is being drawn: add the line, keep the game's text */
        g_prompt_frame = g_frame;
        draw_prompt();
    }
    return (int32_t)at;
}

/* --- vendors --------------------------------------------------------------------------- */

/* --- the look --------------------------------------------------------------------------- */

static int skin_on(void) {
    int i;
    for (i = 0; i < 4; i++)
        if (rd8(A_SKIN_FLAGS[i])) return 1;
    return 0;
}

/* Loads the game's look n (0-4) if it isn't the one loaded; 1 when it is now. */
static int load_look(int n) {
    int_fn load;
    if ((int32_t)rd32(A_LOOK) == n) return 1;
    load = (int_fn)level_fn(L_LOADPACK);
    if (!load) return 0;
    load(n);
    return (int32_t)rd32(A_LOOK) == n;
}

/* In play as Ratchet: the look worn is the pick's (or the best owned's), drawn as the Style and Helmet
 * chosen: the port draws Ratchet as class 6000 + the value at A_LOOK, for looks 1-8 unless the limit is
 * lifted (lift_look_limit); each level's classes.json adds the imports' classes. The game keeps the
 * armor's look loaded underneath; A_LOOK names an import only in play and the pause menu (the game
 * reads it at level loads and in the vendor's preview, so it is put back while a vendor is open).
 * Classes the game uses above 6000: 6001-6008, 6021, 6022, 6031, 6032. */
/* --- imports (Import Looks writes imports/catalogue.txt; lines kind|fields) ----------------------
 * helmet|key|name                 a Helmet choice (the first: the Commando Helmet; <key>~<n>: that helmet
 *                                 in its armor's colour n)
 * look|id|slot|own|flags|name     a look (gc0-gc4: the game's; uya<pack>: a Style),
 *                                 its look slot (class - 6000) and the helmet it wears itself
 * combo|id|key|slot               that look with that helmet (or none), its own class
 * colour|id|n|name                its colour variant n (1-3; Import Looks' recolours of its textures)
 * ccombo|id|n|key|slot            variant n with that helmet (- the look as it is)
 * class|n|key, file|path          the classes made, the files the levels take (linked from imports/) */
#define MAX_HELMETS 24
#define MAX_LOOKS 48
#define MAX_FILES 2000
#define MAX_COLOURS 4
#define NONE_AT MAX_HELMETS
typedef struct {
    char id[8], name[48];
    int slot, own, armor;          /* own: helmet index, -1 none */
    int combo[MAX_HELMETS + 1];    /* the slot with each helmet, [NONE_AT] with none; 0 not made */
    int colours;                   /* its colour variants + 1 (0 or 1: none) */
    char cname[MAX_COLOURS][16];   /* variant n's name */
    int cwhole[MAX_COLOURS];       /* variant n of the look as it is */
    int ccombo[MAX_COLOURS][MAX_HELMETS + 1]; /* variant n with each helmet */
} look_entry;
static char g_helmet_keys[MAX_HELMETS][16], g_helmet_text[MAX_HELMETS][32];
static int g_helmet_count;
static look_entry g_looks[MAX_LOOKS];
static int g_look_count;
static char g_files[MAX_FILES][44];
static int g_file_count;
static int g_classes[MAX_FILES];
static int g_class_count;
/* Looks drawn with his regular boots on while the game thinks he wears Carbonox (it makes no shoes then):
 * class -> its twin with the boots (Import Looks: the Commando Suit's, Tetrafiber's, Duraplate's). */
#define MAX_BOOTED 600
static int g_boot_from[MAX_BOOTED], g_boot_to[MAX_BOOTED], g_boot_count;
static char g_cat[262144];
static look_entry g_plain[5]; /* the game's looks with no catalogue */

static int num(const char* s) {
    int n = 0;
    while (*s >= '0' && *s <= '9') n = n * 10 + (*s++ - '0');
    return n;
}
static int same(const char* a, const char* b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}
static void copy_to(char* out, int max, const char* s) {
    int i = 0;
    while (s[i] && i < max - 1) out[i] = s[i], i++;
    out[i] = 0;
}
static int helmet_index(const char* key) {
    int k;
    for (k = 0; k < g_helmet_count; k++)
        if (same(g_helmet_keys[k], key)) return k;
    return same(key, "none") ? NONE_AT : -1;
}
static look_entry* look_id(const char* id) {
    int k;
    for (k = 0; k < g_look_count; k++)
        if (same(g_looks[k].id, id)) return &g_looks[k];
    return 0;
}

/* Reads imports/catalogue.txt. Returns 1 when it has looks. */
static int read_catalogue(void) {
    char* f[8];
    int n = mf_read("imports/catalogue.txt", g_cat, sizeof g_cat - 1), i = 0, k;
    for (k = 0; k < 5; k++) g_plain[k].slot = k, g_plain[k].own = k == 4 ? -2 : -1;
    if (n <= 0) return 0;
    g_cat[n] = 0;
    while (i < n) {
        int c = 0;
        f[c++] = g_cat + i;
        while (i < n && g_cat[i] != '\n') {
            if (g_cat[i] == '|' && c < 8) {
                g_cat[i] = 0;
                f[c++] = g_cat + i + 1;
            } else if (g_cat[i] == '\r') g_cat[i] = 0;
            i++;
        }
        g_cat[i++] = 0;
        if (c >= 3 && same(f[0], "helmet") && g_helmet_count < MAX_HELMETS) {
            copy_to(g_helmet_keys[g_helmet_count], 16, f[1]);
            copy_to(g_helmet_text[g_helmet_count++], 32, f[2]);
        } else if (c >= 6 && same(f[0], "look") && g_look_count < MAX_LOOKS) {
            look_entry* l = &g_looks[g_look_count++];
            copy_to(l->id, sizeof l->id, f[1]);
            l->slot = num(f[2]);
            l->own = helmet_index(f[3]);
            l->armor = f[4][0] == '-' && f[4][1] == 'a';
            copy_to(l->name, sizeof l->name, f[5]);
        } else if (c >= 4 && same(f[0], "combo")) {
            look_entry* l = look_id(f[1]);
            k = helmet_index(f[2]);
            if (l && k >= 0) l->combo[k] = num(f[3]);
        } else if (c >= 4 && same(f[0], "colour")) {
            look_entry* l = look_id(f[1]);
            k = num(f[2]);
            if (l && k >= 1 && k < MAX_COLOURS) {
                copy_to(l->cname[k], sizeof l->cname[k], f[3]);
                if (k + 1 > l->colours) l->colours = k + 1;
            }
        } else if (c >= 5 && same(f[0], "ccombo")) {
            look_entry* l = look_id(f[1]);
            int v = num(f[2]);
            if (l && v >= 1 && v < MAX_COLOURS) {
                if (same(f[3], "-")) l->cwhole[v] = num(f[4]);
                else if ((k = helmet_index(f[3])) >= 0) l->ccombo[v][k] = num(f[4]);
            }
        } else if (c >= 3 && same(f[0], "class") && g_class_count < MAX_FILES) {
            k = num(f[1]);
            if ((k >= 6001 && k <= 6004) || (k >= 6009 && k <= 7999)) g_classes[g_class_count++] = k; /* 6001-6004:
                                                  * the game's looks, for the flights (OpenRAC has them only on planets) */
        } else if (c >= 3 && same(f[0], "boots") && g_boot_count < MAX_BOOTED) {
            g_boot_from[g_boot_count] = num(f[1]);
            g_boot_to[g_boot_count++] = num(f[2]);
        } else if (c >= 2 && same(f[0], "file") && g_file_count < MAX_FILES) {
            copy_to(g_files[g_file_count++], sizeof g_files[0], f[1]);
        }
    }
    return g_look_count > 0;
}

static int is_import(const look_entry* l) { return l->id[0] == 'u'; }

/* Armor Progression's tier of a look, -1 none. */
static int tier_of_look(const look_entry* l) {
    int p;
    for (p = 0; p < PROG_COUNT; p++)
        if (PROG[p].id && same(l->id, PROG[p].id)) return p;
    return -1;
}
static int prog_of_game(int n) {
    int p;
    for (p = 0; p < PROG_COUNT; p++)
        if (PROG[p].game == n) return p;
    return 0;
}
/* A tier there is: a game armor, or a suit Import Looks made that Style can draw. */
static int prog_there(int p) {
    return p >= 0 && p < PROG_COUNT &&
           (PROG[p].game >= 0 || (g_imports_ready && g_draw_ready && look_id(PROG[p].id)));
}
/* The best tier owned: the game's armor's, or the best suit bought. */
static int prog_best(void) {
    int p = prog_of_game(owned());
    return g_prog_bought > p && g_prog_bought < PROG_COUNT ? g_prog_bought : p;
}
static const char* prog_name(int p) {
    const look_entry* l = PROG[p].id ? look_id(PROG[p].id) : 0;
    return l ? l->name : ARMOR_NAMES[PROG[p].game > 0 ? PROG[p].game : 0];
}
/* Out of Style until its tier is owned (Armor Progression). */
static int locked(const look_entry* l) {
    return tier_of_look(l) > prog_best();
}
/* Colours: the variant chosen per Armor Progression tier (g_colour, save data), whatever the setting. */
static int look_tier(const look_entry* l) {
    return l->id[0] == 'g' ? prog_of_game(l->id[2] - '0') : tier_of_look(l);
}
/* The look's variant chosen (0 standard). */
static int colour_of(const look_entry* l) {
    int p = look_tier(l);
    return p > 0 && g_colour[p] < l->colours ? g_colour[p] : 0;
}
/* The look slot drawn for the look with helmet h (NONE_AT none) in variant c. */
static int draw_of(const look_entry* l, int h, int c) {
    if (c > 0 && c < l->colours && l->cwhole[c]) return l->ccombo[c][h] ? l->ccombo[c][h] : l->cwhole[c];
    return l->combo[h] ? l->combo[h] : l->slot;
}

/* The game's armors whose looks are owned: up to this one (with Armor Progression, those of the tiers
 * up to the best owned). */
static int best_game_look(void) {
    int p;
    for (p = prog_best(); p > 0 && PROG[p].game < 0; p--) {}
    return PROG[p].game;
}
static float taken_of(int v) {
    int t = tier_of(v);
    if (v >= PROTECT_PROG && v < PROTECT_PROG + PROG_COUNT) return PROG[v - PROTECT_PROG].taken;
    return ARMORS[t < 0 ? 0 : t].taken;
}
/* The protection taken now: the pick's, a tier up to the best owned (PROTECT_PROG + p), else the best
 * owned's. */
static int protect_now(void) {
    int p = g_protect - PROTECT_PROG;
    if (p >= 0 && p <= prog_best() && prog_there(p)) return g_protect;
    for (p = prog_best(); p > 0 && !prog_there(p); p--) {}
    return PROTECT_PROG + p;
}

/* The look drawn for armor `want` with the Style chosen. */
static const look_entry* entry_of(int want, int style) {
    char id[8] = {'g', 'c', (char)('0' + want), 0};
    const look_entry* e;
    int k;
    if (g_imports_ready && style)
        for (k = 0; k < g_look_count; k++)
            if (is_import(&g_looks[k]) && g_looks[k].slot == style && !locked(&g_looks[k])) return &g_looks[k];
    e = g_imports_ready ? look_id(id) : 0;
    return e ? e : &g_plain[want];
}

/* The Helmet menu: 0 the first helmet, 1 None, 2+ the others. Its helmet index (NONE_AT none). */
/* The look's own helmet (NONE_AT none); in colour c, that helmet in colour c when Import Looks made it. */
static int own_helmet(const look_entry* e, int c) {
    char key[20];
    int n, k;
    if (e->own < 0 || e->own >= g_helmet_count) return NONE_AT;
    if (c <= 0) return e->own;
    n = str_cat(key, 0, sizeof key, g_helmet_keys[e->own]);
    key[n] = '~', key[n + 1] = (char)('0' + c), key[n + 2] = 0;
    k = helmet_index(key);
    return k >= 0 && k != NONE_AT ? k : e->own;
}

static int tier_of_look(const look_entry* l);
/* A look's own helmet as its Helmet menu value: an armor's own helmet (the game's Commando Helmet when it
 * has none), None for the skins (not armors). */
static int default_menu(const look_entry* e, int c) {
    int own;
    if (!g_imports_ready || !g_helmet_count || !e->id[0]) return 0xFF;
    if (e->id[0] == 'u' && tier_of_look(e) < 0) return 1;
    own = own_helmet(e, c);
    return own == NONE_AT ? 0 : own == 0 ? 0 : own + 1;
}
static int helmet_for(const look_entry* e, int menu, int c) {
    if (menu == 0xFF || !g_imports_ready || !g_helmet_count) return own_helmet(e, c);
    if (menu == 1) return NONE_AT;
    return menu == 0 ? 0 : menu - 1 < g_helmet_count ? menu - 1 : own_helmet(e, c);
}

/* The game's own helmet (the Commando Helmet): hero item slot 2 (hero +0x12C0), class 1290, made
 * by the game unless Carbonox is worn. The mod shows or hides it through its scale (moby +0x2C,
 * checked against what OpenRAC lists for it), which the game sets once when it makes it. */
#define HERO_STATE (D == &DISCS[2] ? 0x189EA0u : 0x189E20u)
static float g_helmet_scale;
static int g_helmet_told;
/* The helmet Ratchet's record names: a class 1290 moby whose scale (+0x2C) is 0 (hidden) or a helmet's.
 * Checked on its own: the level's moby list stops at 1024, and on big levels (Maktar, Boldan) the
 * helmet is past it (2.1.24 found it there never, and left the helmet alone all session). */
static uint32_t helmet_moby(void) {
    uint32_t p = rd32(HERO_STATE + 0x12C0u);
    float sc;
    if (!in_ram(p) || rd16(p + 0xAA) != 1290) return 0;
    sc = rdf(p + 0x2C);
    if (sc != 0.0f && !(sc >= 0.05f && sc <= 0.5f)) return 0;
    if (!g_helmet_told) {
        g_helmet_told = 1;
        LOG("the game's helmet found: Helmet controls it");
    }
    return p;
}

/* --- tiers going on sale (Armor Progression) ----------------------------------------------------- */

static int challenge_count(void) { return (int16_t)rd16(A_CHALLENGE); }

/* Puts tier p on sale (every armor vendor's); 1 when it wasn't. */
static int put_on_sale(int p, const char* why) {
    if (p <= 0 || p >= PROG_COUNT || ((g_for_sale >> p) & 1) || !prog_there(p)) return 0;
    g_for_sale |= 1 << p;
    logf_(OPENRAC_LOG_INFO, "Armor Progression: on sale, tier ", p, why);
    return 1;
}

/* A save with Armor Progression on, not caught up: the tiers of every level on its map, in the challenge
 * modes it has reached (a tier reached at its armor vendor not where Ratchet is now: that one waits for
 * the vendor). */
static void catch_up(void) {
    int p, n = 0, cm = challenge_count();
    for (p = 1; p < PROG_COUNT; p++)
        if (rd8(D->planets + (uint32_t)PROG[p].level) && cm >= PROG[p].challenge &&
            !(PROG[p].at_vendor && PROG[p].level == g_level))
            n += put_on_sale(p, " (the save had reached its level)");
    g_caught_up = 1;
    save_settings();
    logf_(OPENRAC_LOG_INFO, "Armor Progression: caught this save up (", n, " tiers put on sale)");
}

/* Ratchet in a level: its tiers that go on sale with a visit (at_vendor 0) or at its armor vendor (1). */
static void level_tiers(int at_vendor) {
    int p, n = 0, cm = challenge_count();
    for (p = 1; p < PROG_COUNT; p++)
        if (PROG[p].level == g_level && PROG[p].at_vendor == at_vendor && cm >= PROG[p].challenge)
            n += put_on_sale(p, at_vendor ? " (its armor vendor reached)" : " (its level visited)");
    if (n) save_settings();
}

/* The tiers waiting for this level's armor vendor (none: 0). */
static int vendor_tiers_waiting(void) {
    int p, cm = challenge_count();
    for (p = 1; p < PROG_COUNT; p++)
        if (PROG[p].level == g_level && PROG[p].at_vendor && cm >= PROG[p].challenge && prog_there(p) &&
            !((g_for_sale >> p) & 1))
            return 1;
    return 0;
}

/* This level's armor vendor (a Megacorp Vendor, class 11, whose pvars +0x94 is 2: OpenVendorMenu), found
 * once a level; Ratchet within VENDOR_REACH of it puts the waiting tiers on sale. */
#define VENDOR_REACH 12.0f
static float g_vendor_at[3];
static int g_vendor_found, g_vendor_look_wait;
static void armor_vendor_reached(void) {
    uint32_t hero = (D == &DISCS[2] ? 0x189EA0u : 0x189E20u) + 0x80u;
    float dx, dy, dz;
    if (!g_vendor_found) {
        static openrac_moby list[1024];
        uint32_t base;
        int i, n;
        if (g_vendor_look_wait > 0) {
            g_vendor_look_wait--;
            return;
        }
        g_vendor_look_wait = 60;
        base = rd32(g_api->relocate_data(D->mobys));
        if (!in_ram(base)) return;
        for (i = 0; i < 1024; i++) list[i].size = sizeof(openrac_moby);
        n = g_api->moby_list(list, 1024);
        for (i = 0; i < n && i < 1024; i++) {
            uint32_t m = base + 0x100u * (uint32_t)list[i].slot, pv;
            if (list[i].oclass != 11 || list[i].slot < 0 || rd16(m + 0xAA) != 11 || is_station(m)) continue;
            pv = rd32(m + 0x68);
            if (!in_ram(pv) || rd32(pv + 0x94) != 2) continue;
            g_vendor_at[0] = list[i].position[0];
            g_vendor_at[1] = list[i].position[1];
            g_vendor_at[2] = list[i].position[2];
            g_vendor_found = 1;
            LOG("Armor Progression: this level's armor vendor found");
            break;
        }
        if (!g_vendor_found) return;
    }
    dx = rdf(hero) - g_vendor_at[0];
    dy = rdf(hero + 4) - g_vendor_at[1];
    dz = rdf(hero + 8) - g_vendor_at[2];
    if (dx * dx + dy * dy + dz * dz < VENDOR_REACH * VENDOR_REACH) level_tiers(1);
}

/* --- the armor vendors (Armor Progression) ------------------------------------------------------ */

static uint32_t vendor_at(void) { return g_api->relocate_data(D->vendor); }
static int armor_vendor(void) {
    return g_level >= 0 && (int32_t)rd32(A_GAME_MODE) == 5 && rd32(vendor_at() + V_MODE) == 3;
}
static int32_t bolts(void) { return (int32_t)rd32(A_MAP + 8u); }

/* The mod's row under the vendor's cursor, -1 none. */
static int cursor_row(void) {
    uint32_t v = vendor_at();
    int c = (int32_t)rd32(v + V_CURSOR);
    if (g_row_count <= 0 || c < 0 || c >= g_row_count || (int32_t)rd32(v + V_COUNT) != g_row_count) return -1;
    if ((int32_t)rd32(v + V_ENTRIES + 12u * (uint32_t)c + 4) != PROG[g_rows[c]].price) return -1;
    return c;
}

/* An armor vendor opens: its list is the tiers for sale above the best owned, in order; the cursor and scroll as the game sets them (OpenVendorMenu). */
static void vendor_list(void) {
    uint32_t v = vendor_at(), e;
    int old = (int32_t)rd32(v + V_COUNT), worn = owned(), best = prog_best();
    int p, n = 0, i, visible;
    for (p = best + 1; p < PROG_COUNT && n < ROWS_MAX; p++) {
        int a = PROG[p].game >= 0 ? PROG[p].game : worn; /* an import's: the armor worn, kept */
        if (!((g_for_sale >> p) & 1) || !prog_there(p)) continue;
        e = v + V_ENTRIES + 12u * (uint32_t)n;
        wr32(e + 0, (uint32_t)(ROW_ICON + a));
        wr32(e + 4, (uint32_t)PROG[p].price);
        wr32(e + 8, (uint32_t)a);
        g_rows[n++] = p;
    }
    for (i = n; i < (old > 0 ? old : 1) && i < 128; i++) { /* the game's rows past the mod's: none to buy */
        e = v + V_ENTRIES + 12u * (uint32_t)i;
        wr32(e + 0, 0);
        wr32(e + 4, 0);
        wr32(e + 8, 0);
    }
    wr32(v + V_COUNT, (uint32_t)n);
    visible = n < 3 ? 1 : n / 2;
    wr32(v + V_CURSOR, (uint32_t)(n / 2));
    wr32(v + V_SCROLL, (uint32_t)((visible - n / 2) * 40));
    g_row_count = n;
    g_row_was = -1;
    g_bolts_seen = bolts();
    logf_(OPENRAC_LOG_INFO, "armor vendor: ", n, " armors listed (Armor Progression)");
}

/* A tier bought here. A game armor's the game wears (track_owned); an imported suit's the mod. */
static void prog_bought(int p) {
    const look_entry* l = PROG[p].id ? look_id(PROG[p].id) : 0;
    logf_(OPENRAC_LOG_INFO, "Armor Progression: bought tier ", p, "");
    if (!l) return;
    if (p > g_prog_bought) g_prog_bought = p;
    g_style = l->slot; /* worn, as the game's purchases are */
    g_pick = -1;
    g_protect = -1; /* the best owned */
    save_settings();
}

/* The preview: the port draws the look in A_LOOK. An imported suit's row shows the suit as Style would
 * with the Helmet chosen; the game's own preview helmet (class 1290) hidden under another helmet. */
static void vendor_look(void) {
    uint32_t v = vendor_at(), objects, m;
    int r = cursor_row(), p, draw, h, i, count, hide = 0;
    const look_entry* l;
    if (r < 0) {
        if ((int32_t)rd32(A_LOOK) > 8) wr32(A_LOOK, (uint32_t)owned());
        return;
    }
    p = g_rows[r];
    l = PROG[p].id ? look_id(PROG[p].id) : 0;
    if (!l) {
        char id[4] = {'g', 'c', (char)('0' + PROG[p].game), 0};
        const look_entry* g = g_imports_ready ? look_id(id) : 0;
        draw = g && colour_of(g) ? g->cwhole[colour_of(g)] : PROG[p].game; /* in the colour chosen */
    } else {
        h = helmet_for(l, g_helmet, colour_of(l));
        if (h == 0 || (h == NONE_AT && g_helmet == 0xFF)) {
            draw = draw_of(l, NONE_AT, colour_of(l)); /* under the game's Commando Helmet */
        } else {
            draw = draw_of(l, h, colour_of(l));
            hide = 1;
        }
    }
    if ((int32_t)rd32(A_LOOK) != draw) wr32(A_LOOK, (uint32_t)draw);
    objects = rd32(v + 0x2C);
    count = (int32_t)rd32(v + 0x34);
    if (!l || !in_ram(objects) || count <= 0 || count > 8) return;
    for (i = 0; i < count; i++) { /* flags +0x34, bit 0 hidden (the game's own preview sets it so for Carbonox) */
        uint16_t f;
        m = objects + 0x100u * (uint32_t)i;
        if (rd16(m + 0xAA) != 1290) continue;
        f = rd16(m + 0x34);
        if ((f & 1) != (uint16_t)hide) wr16(m + 0x34, (uint16_t)(hide ? f | 1 : f & ~1u));
    }
}

/* Each frame an armor vendor is open: a purchase (the bolts down by a row's price while it was under
 * the cursor), and the preview's look. */
static void vendor_frame(void) {
    int r = cursor_row(), now = bolts();
    if (g_row_was >= 0 && g_row_was < g_row_count && g_bolts_seen - now == PROG[g_rows[g_row_was]].price) {
        prog_bought(g_rows[g_row_was]);
        g_row_count = 0; /* the purchase closes the list */
        r = -1;
    }
    g_bolts_seen = now;
    g_row_was = r;
    if (g_row_count > 0) vendor_look();
}

/* A text of any length in game memory (OpenRAC's guest_text, interface 1.22), or cut to a text slot. */
typedef openrac_gaddr (*guest_text_fn)(openrac_mod*, const char*);
static guest_text_fn g_guest_text;
static uint32_t long_text(const char* text, int slot) {
    uint32_t t = g_guest_text ? (uint32_t)g_guest_text(g_mod, text) : 0;
    return t ? t : slot_text(slot, text, 0);
}

/* A tier's protection, in percent. */
static int tier_percent(int p) { return (int)((1.0f - PROG[p].taken) * 100.0f + 0.5f); }
/* An imported suit's description, its '#' the tier's percentage. */
static uint32_t import_about(int p) {
    static char buf[400];
    const char* t = PROG[p].about;
    int n = 0, pct = tier_percent(p);
    for (; *t && n < (int)sizeof buf - 4; t++) {
        if (*t != '#') { buf[n++] = *t; continue; }
        if (pct >= 10) buf[n++] = (char)('0' + pct / 10);
        buf[n++] = (char)('0' + pct % 10);
    }
    buf[n] = 0;
    return long_text(buf, SLOT_ABOUT);
}
/* A tier's vendor description: an import's own; a game armor's the game's, in its language, with the
 * number before its percent sign or word (percent, Prozent, pour cent, por ciento) the tier's. */
static uint32_t about_text(int p) {
    static char buf[640];
    uint32_t src;
    int n = 0, i = 0, done = 0, pct = tier_percent(p);
    if (PROG[p].about) return import_about(p);
    src = (uint32_t)g_text_original(D->text_about + PROG[p].game);
    if (!in_ram(src)) return 0;
    while (n < (int)sizeof buf - 8 && rd8(src + (uint32_t)i)) {
        uint8_t ch = rd8(src + (uint32_t)i);
        if (ch >= '0' && ch <= '9' && !done) {
            int j = i, k;
            uint8_t next;
            while (rd8(src + (uint32_t)j) >= '0' && rd8(src + (uint32_t)j) <= '9') j++;
            k = rd8(src + (uint32_t)j) == ' ' ? j + 1 : j;
            next = rd8(src + (uint32_t)k);
            if (next == '%' || next == 'p' || next == 'P') {
                if (pct >= 10) buf[n++] = (char)('0' + pct / 10);
                buf[n++] = (char)('0' + pct % 10);
                done = 1;
            } else {
                for (k = i; k < j && n < (int)sizeof buf - 8; k++) buf[n++] = (char)rd8(src + (uint32_t)k);
            }
            i = j;
            continue;
        }
        buf[n++] = (char)ch;
        i++;
    }
    buf[n] = 0;
    return long_text(buf, SLOT_ABOUT);
}

/* Texts while an armor vendor is open with Armor Progression: each row's description, an imported
 * suit's name and purchase popup, in the texts the game asks for the row's armor (armor 0's: the
 * "none" description, and text 0 for the popup). The list is written at the first text asked if the
 * game asks before the mod's frame: then the text asked is the preview's of the game's row. 0: the
 * game's own. */
static uint32_t vendor_text(int32_t id) {
    static char got[96];
    uint32_t e;
    int r, p, a, n;
    if (!armor_vendor() || g_sess) return 0;
    if (g_row_count < 0) {
        vendor_list();
        vendor_look();
        r = cursor_row();
        if (r >= 0 && (id == D->text_none || (id > D->text_about && id <= D->text_about + 4)))
            return about_text(g_rows[r]);
        return 0;
    }
    r = cursor_row();
    if (r < 0) return 0;
    p = g_rows[r];
    e = vendor_at() + V_ENTRIES + 12u * (uint32_t)r;
    a = (int32_t)rd32(e + 8);
    if (a < 0 || a > 4) return 0;
    if (id == (a == 0 ? D->text_none : D->text_about + a)) return about_text(p);
    if (PROG[p].game >= 0) return 0;
    if (id == (a == 0 ? D->name_none : D->name_first + a - 1)) return slot_text(SLOT_NAME, prog_name(p), 0);
    if (id == (a == 0 ? 0 : GOT_POPUP + a) && g_bolts_seen - bolts() == PROG[p].price) {
        n = str_cat(got, 0, sizeof got, "You got the \x0C");
        n = str_cat(got, n, sizeof got, prog_name(p));
        str_cat(got, n, sizeof got, "\x08!");
        return slot_text(SLOT_GOT, got, 0);
    }
    return 0;
}

/* What keep_look decided last for the game's helmet (1 hidden, 0 shown, -1 left alone): kept through the
 * game's scenes (a landing), which make the helmet again. */
static int g_helmet_hide = -1;

static void keep_helmet(int hide) {
    uint32_t helmet = helmet_moby();
    float sc;
    if (hide < 0 || !helmet) return; /* left alone, or none */
    sc = rdf(helmet + 0x2C);
    if (sc > 0.05f && sc < 0.5f) g_helmet_scale = sc;
    if (!hide && sc == 0.0f && g_helmet_scale > 0.0f) wrf(helmet + 0x2C, g_helmet_scale);
    if (hide && sc != 0.0f) wrf(helmet + 0x2C, 0.0f);
}

/* Ratchet's foot pieces (the game's: his regular boots, class 2675, or the foot item's). While they exist
 * the game draws none of his own feet (the look's), so a look shows its own feet only with none made. The
 * game makes them in his update (SpawnHeroItemMobies) unless its armor is 4 (Carbonox), when it deletes
 * them, and its helmet. The mod sets that number for his update only (stations.h approach_speed:
 * g_feet_armor 4 for none, 3 to have them, 0 to leave it), the game's own everywhere else. The user's rule
 * (14 Dec): the Commando Suit, Tetrafiber, Duraplate and the Alpha Combat Suit (bare feet) wear the
 * regular boots, every other look its own feet; a foot item shows on every look, unless the Cosmetics
 * Station's Foot Items are Invisible (g_feet_hide): then each look as with none, a bare look's boots
 * from its twin. */
static int g_feet_armor;
#define FOOT_CHOICE (D == &DISCS[2] ? 0x1A741Cu : 0x1A739Cu) /* g_menu_choice_table[1]: the foot item, 0 none */

static int foot_item_chosen(void) {
    int32_t id = (int32_t)rd32(FOOT_CHOICE);
    return id != 0 && id != 52;
}

/* The twin with his regular boots on of the look drawn as `draw`, 0 for a look with none (feet or boots of
 * its own). */
static int boot_twin(int draw) {
    int k, cls = draw ? 6000 + draw : 0;
    for (k = 0; k < g_boot_count; k++)
        if (g_boot_from[k] == cls) return g_boot_to[k] - 6000;
    return 0;
}

/* The looks with bare feet under the regular boots: the Commando Suit, Tetrafiber, Duraplate (the game's
 * 0-2, every colour) and the Alpha Combat Suit (uya0). */
static int look_bare(const look_entry* e) {
    if (!e) return 0;
    if (e >= g_plain && e < g_plain + 5) return e - g_plain <= 2;
    if (e->id[0] == 'g' && e->id[1] == 'c') return e->id[2] >= '0' && e->id[2] <= '2' && !e->id[3];
    return e->id[0] == 'u' && e->id[1] == 'y' && e->id[2] == 'a' && e->id[3] == '0' && !e->id[4];
}

/* The game's scenes (getting in or out of the ship, landings, cutscenes: game modes 2 and 6) make his items
 * without his update, by the save's own armor number (level_update_glow_objects calls SpawnHeroItemMobies
 * while he has no helmet, hero +0x12C0, and makes the helmet with them, so once). keep_feet makes them as
 * his update does (g_feet_armor):
 * - 4, none wanted: the pieces the scene made (his regular boots) go, as the game deletes them (slot 1,
 *   hero +0x1270 and +0x1274), only when they are his: no update of their own (+0x64) and his spawn frame
 *   (+0x38), as the game makes them. The helmet stays, so the scene makes no more.
 * - 3, wanted while Carbonox is owned (a foot item shown, or a bare look's boots): with none made yet, the
 *   game's own SpawnHeroItemMobies with 3 for that call only (as approach_speed), so he has them and his
 *   helmet and the scene makes no more. */
static const uint32_t* const L_SPAWN[3] = {L_SPAWN_NTSC, L_SPAWN_NTSC2, L_SPAWN_PAL};
static int g_scene_feet; /* logged in this scene: 1 removed, 2 made */

static int hero_piece(uint32_t p, uint32_t hero) {
    return in_ram(p) && rd32(p + 0x64) == 0 && rd32(p + 0x38) == rd32(hero + 0x38) &&
           rd32(p + 0x3C) == rd32(hero + 0x3C);
}

static void keep_feet(void) {
    int mode = (int32_t)rd32(A_GAME_MODE), k, slot;
    uint32_t hero = rd32(HERO_STATE + 0x2290u);
    if (mode != 2 && mode != 6) {
        if (mode == 0) g_scene_feet = 0;
        return;
    }
    if (!in_ram(hero) || rd8(A_HERO_CHAR) != 0) return;
    if (g_feet_armor == 4 && HAS(moby_slot_of)) {
        for (k = 0; k < 2; k++) {
            uint32_t at = HERO_STATE + 0x1270u + 4u * (uint32_t)k, p = rd32(at);
            if (!hero_piece(p, hero) || (slot = g_api->moby_slot_of(p)) < 0) continue;
            if (g_api->moby_kill(g_mod, slot) != OPENRAC_HOOK_OK) continue;
            wr32(at, 0);
            if (g_scene_feet != 1) logf_(OPENRAC_LOG_INFO, "scene: his regular boots removed (class ", rd16(p + 0xAA), ")");
            g_scene_feet = 1;
        }
    } else if (g_feet_armor == 3 && armor_live() == 4 && g_armor_real < 0 && !rd32(HERO_STATE + 0x12C0u) &&
               !rd32(HERO_STATE + 0x1270u) && rd32(HERO_STATE + 0x1220u) && rd32(HERO_STATE + 0x1310u)) {
        /* the scene has made his hand's item and pack (slots 0 and 3) itself: it is running */
        typedef void (*spawn_fn)(void);
        spawn_fn spawn = (spawn_fn)level_fn(L_SPAWN[D - DISCS]);
        if (!spawn) return;
        g_armor_real = 4;
        wr16(A_ARMOR, 3);
        spawn();
        wr16(A_ARMOR, 4);
        g_armor_real = -1;
        if (g_scene_feet != 2) LOG("scene: his foot pieces made (Carbonox owned)");
        g_scene_feet = 2;
    }
}

static void keep_items(void) {
    keep_helmet(g_helmet_hide);
    keep_feet();
}

static void keep_look(void) {
    int mode = (int32_t)rd32(A_GAME_MODE), want, look, draw, ok, h, hm, bare, none;
    const look_entry* e;
    if (skin_on()) return;
    look = (int32_t)rd32(A_LOOK);
    if (look > 8 && mode == 5) { /* the vendor reads it: the look the game has loaded */
        wr32(A_LOOK, (uint32_t)(g_under >= 0 ? g_under : 0));
        return;
    }
    if (rd8(A_HERO_CHAR) != 0) return;
    if (mode != 0) { /* a scene (a landing): the helmet as in play */
        if (mode != 5) keep_items();
        return;
    }
    if (g_look_backoff > 0) {
        g_look_backoff--;
        return;
    }
    want = g_pick >= 0 ? g_pick : owned();
    if (tier_of(want) < 0) return;
    if (look > 8) look = g_under >= 0 ? g_under : 0; /* what the game has loaded */
    if (look != want) {
        ok = load_look(want);
        if (!ok) {
            g_look_backoff = 60;
            logf_(OPENRAC_LOG_WARN, "could not load the look of armor ", want, "");
            return;
        }
        logf_(OPENRAC_LOG_INFO, "wearing the look of armor ", want, "");
    }
    g_under = want;
    e = entry_of(want, g_style);
    hm = g_helmet != 0xFF ? g_helmet : default_menu(e, colour_of(e)); /* none chosen: the look's own */
    h = helmet_for(e, hm, colour_of(e));
    draw = draw_of(e, h, colour_of(e)); /* its own helmet, or none for a look without one */
    bare = look_bare(e);
    if (g_speed_hooked && g_imports_ready) {
        int foot = foot_item_chosen(), pieces = (foot && !g_feet_hide) || (bare && !foot);
        g_feet_armor = pieces ? (game_armor() == 4 ? 3 : 0) : 4;
    } else
        g_feet_armor = 0;
    none = g_feet_armor ? g_feet_armor == 4 : game_armor() == 4; /* no foot pieces, no game helmet */
    g_helmet_hide = -1;
    if (hm != 0xFF && g_imports_ready) {
        int carbonox = none; /* the game's helmet gone: the look's own with it */
        if (h == 0 && !carbonox) draw = draw_of(e, NONE_AT, colour_of(e)); /* the Commando Helmet: the game's own */
        g_helmet_hide = h != 0 || carbonox; /* none, or another helmet: the game's hidden */
    }
    if (none && bare) { /* no foot pieces on a bare look: the twin with his regular boots on */
        int twin = boot_twin(draw);
        if (twin) draw = twin;
    }
    if (draw > 8 && !g_draw_ready) draw = want; /* the look limit stays: only the game's looks */
    keep_items();
    if ((int32_t)rd32(A_LOOK) != draw) {
        wr32(A_LOOK, (uint32_t)draw);
        logf_(OPENRAC_LOG_INFO, "drawing look ", draw, "");
    }
}

/* A purchase (the best armor changing while playing) makes the new armor the one worn. */
static void track_owned(void) {
    int now = owned();
    if (g_last_owned == -1) {
        g_last_owned = now;
        if (g_pick >= 0 && tier_of(g_pick) > tier_of(best_game_look())) g_pick = -1; /* above the owned */
        if (g_protect >= 0 && tier_of(g_protect) > tier_of(now)) g_protect = -1;
        return;
    }
    if (now != g_last_owned) {
        logf_(OPENRAC_LOG_INFO, "best armor now ", now, "");
        if (now > g_last_owned && g_style) { /* the armor bought is worn */
            g_style = 0;
            save_settings();
        }
        g_last_owned = now;
        if (g_pick >= 0 || g_protect >= 0) {
            g_pick = -1;
            g_protect = -1;
            save_settings();
        }
    }
}

/* The protections owned: the tiers up to the best owned. */
static const char* g_prot_names[PROG_COUNT];
static int g_prot_vals[PROG_COUNT]; /* an armor number, or PROTECT_PROG + p */
static int protect_list(void) {
    int n = 0, p;
    for (p = 0; p <= prog_best() && p < PROG_COUNT; p++)
        if (prog_there(p)) {
            g_prot_vals[n] = PROTECT_PROG + p;
            g_prot_names[n++] = prog_name(p);
        }
    return n;
}

#include "stations.h"

/* --- the arena menu ------------------------------------------------------------------- */

static int controller_state(int oclass) {
    static openrac_moby list[1024];
    int n, i;
    for (i = 0; i < 1024; i++) list[i].size = sizeof(openrac_moby);
    n = g_api->moby_list(list, 1024);
    if (n > 1024) n = 1024;
    for (i = 0; i < n; i++)
        if (list[i].oclass == oclass && !(list[i].flags & OPENRAC_MOBY_DEAD)) return (int)list[i].state;
    return -1;
}

static void arena_menu(int mode) {
    g_menu_active = 0;
    if (!g_arena || g_wait > 0) return;
    g_menu_active = controller_state(g_arena->controller_class) == MENU_STATE && mode != 3 && mode != 5 && mode != 6;
    if (g_menu_active && (rd32(A_PAD_PRESS) & PAD_CIRCLE)) {
        request_fn request = (request_fn)level_fn(L_REQUEST);
        int r;
        if (!request) return;
        r = request(5, 1, 3, 0, 0);
        logf_(OPENRAC_LOG_INFO, "Circle: asked for the armor vendor (", r, r == 0 ? ", accepted)" : ", refused)");
        if (r == 0) {
            g_wait = 120;
            g_from_arena = 1;
        }
    }
}

/* --- each frame -------------------------------------------------------------------------- */

static void on_frame(void* user) {
    int level = level_now(), mode, i;
    (void)user;
    g_frame++;
    watch_clock();
    wrench_frame();
    if (level != g_level) {
        g_level = level;
        g_arena = 0;
        for (i = 0; i < 2; i++)
            if (ARENAS[i].level == level) g_arena = &ARENAS[i];
        g_wait = 0;
        g_menu_active = 0;
        g_vendor_done = 0;
        g_from_arena = 0;
        g_damage_at = 0;
        g_scale_at = 0;
        g_vendor_found = 0;
        g_vendor_look_wait = 0;
        g_recheck = 1;
        if (g_arena) {
            g_scale_at = find_scale(g_arena);
            if (!in_ram(g_scale_at)) {
                g_scale_at = 0;
                WARN("arena panel scale not found: the prompt is placed for scale 1");
            }
        }
    }
    if (level < 0) { /* between levels: the helmet as chosen */
        if (rd8(A_HERO_CHAR) == 0) keep_items();
        return;
    }
    if (!g_damage_at && (g_damage_at = find_damage_table()) != 0)
        logf_(OPENRAC_LOG_INFO, "damage table found in this level (+", (int)(g_damage_at - (A_MAP & ~0xFFu)), ")");
    mode = (int32_t)rd32(A_GAME_MODE);
    if (mode == 6) { /* loading, and a landing's scene: the game makes its helmet again, kept as chosen */
        if (rd8(A_HERO_CHAR) == 0) keep_items();
        return;
    }
    if (g_recheck && mode == 0) { /* a level or save loaded: its tiers */
        g_recheck = 0;
        if (!g_caught_up) catch_up();
        level_tiers(0);
    }
    if (mode == 0 && rd8(A_HERO_CHAR) == 0 && vendor_tiers_waiting()) armor_vendor_reached();

    if (mode == 5 && stations_vendor_frame()) return; /* a Cosmetics Station or the ship's wrench menu */
    if (mode == 5) { /* a vendor is open */
        if (!g_vendor_done) {
            g_vendor_done = 1;
            if (g_wait > 0) LOG("arena armor vendor open");
            g_wait = 0;
        }
        if (armor_vendor()) {
            if (g_row_count < 0) vendor_list();
            else vendor_frame();
        }
        g_menu_active = 0;
        return;
    }
    if (mode != 5) {
        g_vendor_done = 0;
        g_row_count = -1;
        g_row_was = -1;
        if (g_wait == 0) g_from_arena = 0;
    }
    if (g_wait > 0 && --g_wait == 0) {
        logf_(OPENRAC_LOG_WARN, "the armor vendor didn't open (game mode ", mode, ")");
        g_from_arena = 0;
    }

    track_owned();
    stations_play_frame(mode);
    keep_look();
    arena_menu(mode);
}

/* --- OpenRAC's look limit -------------------------------------------------------------------
 * OpenRAC's hero-class function returns 6000 + look only for looks 1-8 (profile.cpp hero_class:
 * `look > 0 && look <= 8`). Its compiled form changes from build to build (1.2.0: `lea ecx,[rax-1]; add
 * eax,6000; cmp ecx,8; mov edx,-1; cmovb edx,eax`; 9258f9a7 the same in r9d/edi/esi), so the mod looks for
 * its meaning, not its bytes: the 6000 (70 17 00 00, in an add, lea or mov; never an `or`, which is right
 * only for looks up to 8) and, at most 24 bytes either
 * side, the nearest `cmp r32,8` read by an unsigned below/above-or-equal (cmovb, cmovae, jb, jae) or a `cmp r32,7`
 * read by above/below-or-equal (cmova, cmovbe, ja, jbe), within 12 bytes after it. Found exactly once in
 * the running program's code, its 8 becomes -1 (7: -2): every look past 0, and 0 still none. In memory
 * only, never the file. Windows and Linux on x86-64 (Steam Deck); elsewhere, or found other than once,
 * nothing is changed and Style is off (OpenRAC's own hero looks change, PR #1142, lifts it everywhere). */
static int g_limit_lifted;
#if defined(__x86_64__) || defined(_M_X64)
#define LOOK_LIMIT_X64 1
#endif
#ifdef _WIN32
__declspec(dllimport) void* __stdcall GetModuleHandleW(const mf_char* name);
__declspec(dllimport) int __stdcall VirtualProtect(void* at, size_t size, unsigned long protect, unsigned long* old);
__declspec(dllimport) int __stdcall FlushInstructionCache(void* process, const void* at, size_t size);
__declspec(dllimport) void* __stdcall GetCurrentProcess(void);
#elif defined(__linux__) && defined(LOOK_LIMIT_X64)
#include <link.h>
#include <sys/mman.h>
#include <unistd.h>
static int text_of_program(struct dl_phdr_info* info, size_t size, void* data) {
    const uint8_t** out = (const uint8_t**)data;
    int k;
    (void)size;
    if (out[0]) return 1;
    for (k = 0; k < info->dlpi_phnum; k++) /* the program's own: the first object listed */
        if (info->dlpi_phdr[k].p_type == PT_LOAD && (info->dlpi_phdr[k].p_flags & PF_X)) {
            out[0] = (const uint8_t*)(info->dlpi_addr + info->dlpi_phdr[k].p_vaddr);
            out[1] = out[0] + info->dlpi_phdr[k].p_memsz;
            return 1;
        }
    return 1;
}
#define LOOK_LIMIT_LINUX 1
#endif

/* The patched immediate for a compare at c (83 /7 ib), 0 when c is no such compare of the look check. */
static int look_cmp(const uint8_t* c, const uint8_t* end) {
    const uint8_t* t;
    int imm, k;
    if (c + 3 > end || c[0] != 0x83 || c[1] < 0xF8) return 0;
    imm = c[2];
    if (imm != 7 && imm != 8 && imm != 0xFE && imm != 0xFF) return 0;
    for (t = c + 3; t < c + 15 && t + 2 <= end; t++) {
        int below = 0, above = 0;
        if (t[0] == 0x0F && (t[1] == 0x42 || t[1] == 0x43 || t[1] == 0x82 || t[1] == 0x83)) below = 1;
        else if (t[0] == 0x0F && (t[1] == 0x47 || t[1] == 0x46 || t[1] == 0x87 || t[1] == 0x86)) above = 1;
        else if (t[0] == 0x72 || t[0] == 0x73) below = 1;
        else if (t[0] == 0x77 || t[0] == 0x76) above = 1;
        else continue;
        k = (imm == 8 || imm == 0xFF) ? below : above;
        return k ? (below ? 0xFF : 0xFE) : 0;
    }
    return 0;
}

static void lift_look_limit(void) {
#if defined(LOOK_LIMIT_X64) && (defined(_WIN32) || defined(LOOK_LIMIT_LINUX))
    const uint8_t *text = 0, *end, *found = 0, *c;
    uint32_t count = 0;
    int to = 0, imm;
#ifdef _WIN32
    const uint8_t* base = (const uint8_t*)GetModuleHandleW(0);
    uint32_t pe, i, size = 0;
    uint16_t sections, opt;
    unsigned long old;
    if (base) {
        pe = *(const uint32_t*)(base + 0x3C);
        sections = *(const uint16_t*)(base + pe + 6);
        opt = *(const uint16_t*)(base + pe + 20);
        for (i = 0; i < sections; i++) {
            const uint8_t* sh = base + pe + 24 + opt + 40 * i;
            if (sh[0] == '.' && sh[1] == 't' && sh[2] == 'e' && sh[3] == 'x' && sh[4] == 't' && sh[5] == 0) {
                size = *(const uint32_t*)(sh + 8);
                text = base + *(const uint32_t*)(sh + 12);
            }
        }
    }
    end = text + size;
#else
    const uint8_t* range[2] = {0, 0};
    dl_iterate_phdr(text_of_program, range);
    text = range[0], end = range[1];
#endif
    if (!text || end < text + 64) {
        WARN("look limit: OpenRAC's code not found");
        return;
    }
    for (c = text + 2; c + 4 <= end && count < 2; c++) {
        const uint8_t *a, *hit = 0;
        long best = 99, d;
        int hit_to = 0;
        if (c[0] != 0x70 || c[1] != 0x17 || c[2] || c[3]) continue; /* the 6000 */
        if (c[-1] == 0x0D || (c[-2] == 0x81 && (c[-1] & 0x38) == 0x08)) continue; /* `or r,6000`: only right up to 8 */
        for (a = c - 24 < text ? text : c - 24; a < c + 28 && a < end; a++) { /* the compare nearest it */
            if ((imm = look_cmp(a, end)) == 0) continue;
            d = a > c ? (long)(a - c) : (long)(c - a);
            if (d < best) best = d, hit = a + 2, hit_to = imm;
        }
        if (!hit || hit == found) continue;
        found = hit, to = hit_to;
        count++;
    }
    if (count != 1) {
        logf_(OPENRAC_LOG_WARN, "look limit: its code was found ", (int)count, " times (needs 1): left as it is");
        return;
    }
    if (found[0] != to) {
#ifdef _WIN32
        if (!VirtualProtect((void*)found, 1, 0x40 /* PAGE_EXECUTE_READWRITE */, &old)) {
            WARN("look limit: the code could not be changed");
            return;
        }
        *(volatile uint8_t*)found = (uint8_t)to;
        VirtualProtect((void*)found, 1, old, &old);
        FlushInstructionCache(GetCurrentProcess(), found, 1);
#else
        {
            long page = sysconf(_SC_PAGESIZE);
            uint8_t* at = (uint8_t*)((uintptr_t)found & ~(uintptr_t)(page - 1));
            if (page <= 0 || mprotect(at, (size_t)page, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
                WARN("look limit: the code could not be changed");
                return;
            }
            *(volatile uint8_t*)found = (uint8_t)to;
            mprotect(at, (size_t)page, PROT_READ | PROT_EXEC);
            __builtin___clear_cache((char*)found, (char*)found + 1);
        }
#endif
    }
    g_limit_lifted = 1;
    LOG("look limit: OpenRAC draws every look past 0 (changed in memory only)");
#else
    LOG("look limit: left as it is on this platform (looks 1-8): Style is off");
#endif
}

/* --- imported looks (files in the mod's own folder) -------------------------------------------
 * OpenRAC reads a mod's assets/level_NN/ before the extracted level when a level loads. Import Looks
 * keeps each imported class once in imports/; the mod hard-links them into every level's folder and
 * writes each level's classes.json at start. Then Style and Helmet switch with no reload (keep_look).
 * Only the mod's own assets folder is written; assets/README.txt says what is there. */

#if defined(_WIN32)
#define PLATFORM_NAME "Windows"
#elif defined(__ANDROID__)
#define PLATFORM_NAME "Android"
#elif defined(__APPLE__)
#define PLATFORM_NAME "macOS"
#else
#define PLATFORM_NAME "Linux"
#endif

static const char* const ALT_LEVELS[] = {"00", "01", "02", "03", "04", "05", "06", "07", "08", "09", "10",
    "11", "12", "13", "14", "15", "16", "17", "18", "19", "20", "22", "23", "24", "25", "26", "30", "95", "96",
    "97", "98"};
#define ALT_LEVEL_COUNT 31
/* Files of earlier versions in the levels' folders, removed: 0.1.0-0.1.1's look slot 5 (so that cheat
 * skin is the game's again) and 0.1.2-0.3.3's Alpha Combat Suit recolour (class 6033). */
#define OLD_COUNT 10
static const char* const OLD_FILES[OLD_COUNT] = {"mobys/moby_6005.glb", "textures/moby_1080.png",
    "textures/moby_1081.png", "textures/moby_1082.png", "textures/moby_1083.png", "mobys/moby_6033.glb",
    "textures/msf_alpha_0.png", "textures/msf_alpha_1.png", "textures/msf_alpha_2.png", "textures/msf_alpha_3.png"};
/* Written by 0.1.1-0.3.4 (a README of what was placed), removed. */
#define WORKSPACE "Model Swap Framework Workspace"

static int str_cat(char* out, int at, int max, const char* s) {
    while (*s && at < max - 1) out[at++] = *s++;
    out[at] = 0;
    return at;
}

/* "assets/level_<level>[/<sub>]" */
static void level_path(char* out, const char* level, const char* sub) {
    int n = str_cat(out, 0, 128, "assets/level_");
    n = str_cat(out, n, 128, level);
    if (sub) {
        n = str_cat(out, n, 128, "/");
        str_cat(out, n, 128, sub);
    }
}

/* classes.json of a level: the imports' classes. */
static int classes_json(char* out, int max) {
    static const char* const tail = ".glb\", \"scale\": 0.1458333283662796}";
    int n = str_cat(out, 0, max, "{\"moby\": {");
    int k;
    char d[8];
    for (k = 0; k < g_class_count && g_imports_ready; k++) {
        d[0] = (char)('0' + g_classes[k] / 1000), d[1] = (char)('0' + g_classes[k] / 100 % 10);
        d[2] = (char)('0' + g_classes[k] / 10 % 10), d[3] = (char)('0' + g_classes[k] % 10), d[4] = 0;
        n = str_cat(out, n, max, k ? ", \"" : "\"");
        n = str_cat(out, n, max, d);
        n = str_cat(out, n, max, "\": {\"mesh\": \"mobys/moby_");
        n = str_cat(out, n, max, d);
        n = str_cat(out, n, max, tail);
    }
    return str_cat(out, n, max, "}}\n");
}

/* Puts the imports' files (hard links to imports/) in every level's folder where missing, and each
 * level's classes.json; removes earlier versions' files. Sets g_draw_ready and g_imports_ready. */
static void alt_install(void) {
    static char json[262144];
    char dir[128], dst[128], src[128];
    int l, k, fails = 0, linked = 0, import_fails = 0, old = 0, size;
    if (!g_files_ok) return;
    g_imports_ready = read_catalogue() && g_limit_lifted;
    if (g_imports_ready)
        logf_(OPENRAC_LOG_INFO, "imports: ", g_look_count, " looks in the catalogue");
    mf_mkdir("assets");
    for (l = 0; l < ALT_LEVEL_COUNT; l++) {
        level_path(dir, ALT_LEVELS[l], 0);
        mf_mkdir(dir);
        level_path(dir, ALT_LEVELS[l], "mobys");
        mf_mkdir(dir);
        level_path(dir, ALT_LEVELS[l], "textures");
        mf_mkdir(dir);
        for (k = 0; k < OLD_COUNT; k++) {
            level_path(dst, ALT_LEVELS[l], OLD_FILES[k]);
            if (mf_exists(dst) && mf_delete(dst)) old++;
        }
        for (k = 0; k < g_file_count && g_imports_ready; k++) {
            level_path(dst, ALT_LEVELS[l], g_files[k]);
            if (mf_exists(dst)) continue;
            str_cat(src, str_cat(src, 0, sizeof src, "imports/"), sizeof src, g_files[k]);
            if (mf_link(src, dst)) linked++;
            else import_fails++;
        }
    }
    if (import_fails) g_imports_ready = 0;
    size = classes_json(json, sizeof json);
    for (l = 0; l < ALT_LEVEL_COUNT; l++) {
        level_path(dst, ALT_LEVELS[l], "classes.json");
        if (!mf_write(dst, json, (size_t)size)) fails++;
    }
    g_draw_ready = fails == 0 && g_limit_lifted;
    if (old) logf_(OPENRAC_LOG_INFO, "removed ", old, " files of earlier versions from the levels' folders");
    if (!g_limit_lifted) WARN("Style is off: OpenRAC's look limit could not be lifted here");
    if (linked) logf_(OPENRAC_LOG_INFO, "imports: ", linked, " files linked into the levels");
    if (import_fails) logf_(OPENRAC_LOG_WARN, "imports: ", import_fails, " files could not be placed: imports are off");
    if (fails) logf_(OPENRAC_LOG_WARN, "classes.json: ", fails, " levels could not be written: Style is off");
    if (mf_exists(WORKSPACE "/README.txt")) mf_delete(WORKSPACE "/README.txt");
    if (mf_exists(WORKSPACE)) mf_rmdir(WORKSPACE);
}


/* --- loading ----------------------------------------------------------------------------- */

OPENRAC_MOD_EXPORT int openrac_mod_load(const openrac_api* api, openrac_mod* mod) {
    g_api = api;
    g_mod = mod;
    if (api->api_major != 1 || api->api_minor < 16) {
        api->fail(mod, "needs OpenRAC's mod interface 1.16 or newer");
        return 1;
    }
    if (!api->game || api->game[0] != 'r' || api->game[3] != '2' || !api->version) {
        api->fail(mod, "only for Going Commando");
        return 1;
    }
    {
        const char* v = api->version;
        if (v[0] == 'n' && v[1] == 't' && v[2] == 's' && v[3] == 'c' && v[4] == 0) D = &DISCS[0];
        else if (v[0] == 'n' && v[1] == 't' && v[2] == 's' && v[3] == 'c' && v[4] == '2' && v[5] == 0) D = &DISCS[1];
        else if (v[0] == 'p' && v[1] == 'a' && v[2] == 'l' && v[3] == 0) D = &DISCS[2];
        if (!D) {
            api->fail(mod, "unknown Going Commando disc (needs ntsc, ntsc2 or pal)");
            return 1;
        }
    }
    if (OPENRAC_RAC2_HOOK(api, mod, Text_ById, text_by_id, &g_text_original) != OPENRAC_HOOK_OK) {
        api->fail(mod, "no Text_ById hook point");
        return 1;
    }
    {
        static const char* const NAMED[3] = {"func_00288FB8", "func_002899F8", "func_002898E8"};
        g_text_named = (openrac_rac2_Text_ById)api->function("Text_ById");
        if (!g_text_named) g_text_named = (openrac_rac2_Text_ById)api->function(NAMED[D - DISCS]);
        if (!g_text_named) WARN("no text slots: the mod's own texts left out");
    }
    if (OPENRAC_RAC2_HOOK(api, mod, Hero_TakeDamage, take_damage, &g_damage_original) != OPENRAC_HOOK_OK) {
        api->fail(mod, "no Hero_TakeDamage hook point");
        return 1;
    }
    g_speed_hooked = OPENRAC_RAC2_HOOK(api, mod, Hero_Update, approach_speed, &g_speed_original) == OPENRAC_HOOK_OK;

    api->log(mod, OPENRAC_LOG_INFO, VERSION_LINE);
    if (!g_speed_hooked) api->log(mod, OPENRAC_LOG_WARN, "no Hero_Update hook point: Cosmetics Stations without their beam");
    api->log(mod, OPENRAC_LOG_INFO, D->name);
    wrench_init(api, mod, (int)(D - DISCS), save_settings);
    api->on_frame(mod, on_frame, 0);
    if (api->api_minor >= 22 && api->size >= OFF_GUEST_TEXT + sizeof(void*)) /* past SDK 1.20's table */
        g_guest_text = *(guest_text_fn const*)((const uint8_t*)api + OFF_GUEST_TEXT);
    stations_load(api, mod);
    lift_look_limit();
    g_files_ok = mf_init();
    read_install_settings();
    book_init();
    state_from(0);
    if (!g_files_ok) {
        api->log(mod, OPENRAC_LOG_WARN, "the mod's folder was not found: Style is off");
    } else {
        api->log(mod, OPENRAC_LOG_INFO, PLATFORM_NAME ": the mod's folder found");
        alt_install();
        /* Import Looks runs OpenRAC's own Python: the OpenRAC folder running this game is noted for it. */
        mf_note_openrac("assets/Import Looks/openrac-path.txt");
        /* No imports yet: Import Looks opens on its own (assets/Import Looks: the assets folder is what a
         * release carries besides the library); its last words ask the player to restart the game. */
        if (!mf_exists("imports/catalogue.txt") &&
#ifdef _WIN32
            mf_open_tool("assets/Import Looks", "assets/Import Looks/Import Looks.bat", " --from-game"))
#else
            mf_open_tool("assets/Import Looks", "assets/Import Looks/Import Looks.sh", " --from-game"))
#endif
            api->log(mod, OPENRAC_LOG_INFO, "no imports yet: Import Looks opened");
    }
    return 0;
}

OPENRAC_MOD_EXPORT void openrac_mod_unload(void) {
}

/* Only for a build without the C runtime (clang -ffreestanding, lld-link /noentry /nodefaultlib);
 * the SDK's CMake build links the runtime, which has its own. */
#ifdef OPENRAC_FREESTANDING
int _fltused = 0;
int __stdcall _DllMainCRTStartup(void* h, unsigned reason, void* p) {
    (void)h; (void)reason; (void)p;
    return 1;
}
#endif
