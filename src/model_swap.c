/* Model Swap Framework: a native OpenRAC mod for Ratchet & Clank: Going Commando (NTSC-U v1.01,
 * NTSC-U v2.00 Greatest Hits and PAL), by Slim Cognito.
 *
 *   - Cosmetics Stations (stations.h): every look owned (the armors up to the best owned, their colours, the
 *     imports), free, then a protection owned, then a helmet owned; and the Omniwrench (wrench.h) and its
 *     damage at Ratchet's ship. Each save's choices are kept in the book of saves (by the save's clock).
 *     Looks, helmets and colours are classes Import Looks made (mod_files.h places their files; switched
 *     with no reload, Windows). Armor Progression, Wrench Cheat, class numbers and the Up Your Arsenal
 *     Armor Vendor (pods.h: its pod in place of every station): imports/settings.txt.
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
#define OPENRAC_MOD_TARGET_MINOR 43
#endif
#include "openrac/openrac_mod.h"
#include "openrac/games/rac2.h"
#include "../include/msf_cosmetics.h" /* 3.7.0: the Cosmetics Station service other mods use */
#include "level_addrs.h"
#include "mod_files.h"

/* Where the mod lifts OpenRAC's look limit (lift_look_limit): x86-64 Windows and Linux. Elsewhere (Android, ARM
 * Linux, Mac) the imported looks stay off and the Cosmetics Stations say so (stations.h, LOOKS_OFF). */
#if (defined(__x86_64__) || defined(_M_X64)) && (defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)))
#define LOOK_LIMIT_LIFTS 1
#endif
static int g_limit_lifted; /* lift_look_limit: OpenRAC draws looks past 8 (on its own, or changed in memory) */

OPENRAC_MOD_DEFINE("rac2-model-swap-framework", "4.0.0")
#define VERSION_LINE "Model Swap Framework 4.0.0 loaded"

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
    uint32_t weapon_channel;  /* s32: the wrench look loaded now (wrench.h) */
    uint32_t weapon_table;    /* g_weaponTable (executable): rows of 0xE0, damage f32 at +0x70 / +0x74 (wrench.h) */
    int32_t cost_label;       /* the Ship Shack's price line, "Cost (Raritanium):" (its only use in level 24's code) */
} disc_addrs;

/* NTSC-U v1.01 from the disc; v2.00 and PAL from rac2-decomp's symbol tables (g_playerProgress,
 * The vendor state: PAL's is v1.01's 0x21F240 (24 references in its executable; 1.0.0 had v2.00's, as
 * Platinum Weapons 0.7.2 found). Text ids read from each disc's text table; the price line's also from each disc's
 * level 24 code (its one li a0 before the lookup, 2.14.1).
 * g_equippedArmor, g_loadedArmorVariant, g_bPlayerMode, g_miscExtras) and the shifts Wrench Swap
 * found, every one counted in OpenRAC's own build for that disc. */
static const disc_addrs DISCS[3] = {
    {"NTSC-U disc (v1.01)", 0x1A79F0u, 0x1A8BB0u, 0x1A7A18u, 0x1A7290u, 0x18C0D4u, 0x1A7A0Au, 0x138344u,
     {0x1A7A4Au, 0x1A7A49u, 0x1A7A4Bu, 0x1A7A42u}, L_LOADPACK_NTSC, L_DRAW_NTSC, L_REQUEST_NTSC,
     {PANEL_MAKTAR_NTSC, PANEL_JOBA_NTSC}, 0x21F240u, 0x3188, 0x2FD1, 0xAB2, 0xAAD, 0x1A7BC8u, 0x1B1B5Cu,
     0x1A7360u, 0x139568u, 0x139868u, 0x27FE, L_NOTICE_NTSC, 0x2798, 0x2D4F, 0x1125, 0x1A72C0u, 0x239BA0u, 0x318C},
    {"NTSC-U Greatest Hits disc (v2.00)", 0x1A79F8u, 0x1A8BB0u, 0x1A7A20u, 0x1A7290u, 0x18C0D4u, 0x1A7A12u,
     0x138344u, {0x1A7A52u, 0x1A7A51u, 0x1A7A53u, 0x1A7A4Au}, L_LOADPACK_NTSC2, L_DRAW_NTSC2, L_REQUEST_NTSC2,
     {PANEL_MAKTAR_NTSC2, PANEL_JOBA_NTSC2}, 0x21F1C0u, 0x301E, 0x2E67, 0x331D, 0x3318, 0x1A7BD0u, 0x1B1ADCu,
     0x1A7360u, 0x139568u, 0x139868u, 0x1350, L_NOTICE_NTSC2, 0x12EA, 0x2BE5, 0x31B1, 0x1A72C0u, 0x239B20u, 0x3022},
    {"PAL disc (SCES_516.07)", 0x1A7A78u, 0x1A8C60u, 0x1A7AA0u, 0x1A7310u, 0x18C154u, 0x1A7A92u, 0x1383C4u,
     {0x1A7AD2u, 0x1A7AD1u, 0x1A7AD3u, 0x1A7ACAu}, L_LOADPACK_PAL, L_DRAW_PAL, L_REQUEST_PAL,
     {PANEL_MAKTAR_PAL, PANEL_JOBA_PAL}, 0x21F240u, 0x109C, 0xEF5, 0xAB2, 0xAAD, 0x1A7C50u, 0x1B1B5Cu,
     0x1A73E0u, 0x1395E8u, 0x1398E8u, 0x1350, L_NOTICE_PAL, 0x12EA, 0xB60, 0x1125, 0x1A7340u, 0x239BA0u, 0x10A0},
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
/* 2.13.34: the table worn is built (prog_build): the one chosen in Import Looks, each armor a Slim's Customs pack
 * replaces given the pack's protection, price, vendor, playthrough and description, and the packs' new armors, all
 * in order of protection (buying one owns those below it, as the game's own do). Catalogue lines (Import Looks):
 * armor|look|key|level,at_vendor,challenge|percent|price|description ('#' the percentage; empty: the armor's own).
 * A pack armor's key is 16-79, kept between runs by Import Looks: its place in the save data. */
#define PROG_FIXED 10
#define PROG_MAX 80
#define KEY_FIRST_PACK 16
#define KEY_END 80
static prog_tier PROG[PROG_MAX];
static int PROG_COUNT = PROG_FIXED;
typedef struct {
    char id[8];
    int key, level, at_vendor, challenge, percent, price;
    const char* about; /* in g_cat; "" none */
} pack_armor;
static pack_armor g_pack_armor[KEY_END - KEY_FIRST_PACK + PROG_FIXED];
static int g_pack_armor_n;
#define PROTECT_PROG 100  /* g_protect for PROG[p] while Armor Progression is on: 100 + p */
#define ROW_ICON 0xEA92   /* the list's icons are 0xEA92 + armor */
#define GOT_POPUP 0x129A  /* the purchase popup of armor n (1-4) is this + n; armor 0's is text 0 */
#define ROWS_MAX 40
#define SLOT_ABOUT (OPENRAC_RAC2_TEXT_SLOT + 4)
#define SLOT_GOT (OPENRAC_RAC2_TEXT_SLOT + 5)
#define SLOT_NAME (OPENRAC_RAC2_TEXT_SLOT + 6)
static int g_standard;          /* Standard Progression (Import Looks' setting), else Rebalanced */
static int g_prog_bought;       /* the best imported tier bought (save data) */
static uint8_t g_sale[PROG_MAX]; /* every armor vendor sells PROG[p] (save data, by key) */
static uint8_t g_caught[KEY_END]; /* a pack armor's key caught up on this save (save data): its level reached sells it */
static int g_rows[ROWS_MAX];    /* the open armor vendor's rows: their tiers */
static int g_row_armor[ROWS_MAX]; /* and the armor number each row has (a game armor's own, or the one worn) */
static int g_row_count = -1;    /* -1: the open armor vendor's list not written yet */
static int32_t g_bolts_seen;    /* the bolts last frame, while an armor vendor is open */
static int g_row_was = -1;      /* the row under the vendor's cursor last frame */
static uint8_t g_colour[PROG_MAX]; /* Color: the variant chosen for each tier's armor (save data) */
static int protect_now(void);
static float taken_of(int v);
static int g_carbonox_packed; /* 2.15.0: a Slim's Customs pack's figures on Carbonox (prog_build) */
static int g_cx_on;            /* 3.4.0: Import Looks' Carbonox scaling (carbonox_scaling=1) */
static int carbonox_ignores(int v, float* want, int32_t amount);
static uint32_t vendor_text(int32_t id);
static uint32_t stations_text(int32_t id);
static uint32_t customs_text(int32_t id);
static uint32_t showroom_text(int32_t id); /* showroom.h */
static int g_sess; /* a Cosmetics Station's or the ship's list is open (stations.h) */
static int is_station(uint32_t moby); /* a Cosmetics Station (stations.h): not an armor vendor */
static int str_cat(char* out, int at, int max, const char* s);

/* The level's mobys, in slot order: one list for the whole mod (2.13.38; the armor vendor, the arenas and the
 * torpedoes kept 1024 each of their own). Each user reads it straight after list_mobys, running none of the game's
 * code in between, so no other user fills it under it. Whatever is spawned comes after every placed one: the ship's
 * hull, the wrench, a scene's actors. 2.13.37: up to 1024 left Grelbin's ship out (1326 placed; Endako 1267, Maktar
 * 1174, Boldan 1049), so the canopy turned about the Star Explorer's hinge there. Now up to the port's 4096 slots,
 * asked for as many as the level has had. */
#define LIST_MAX 4096
static openrac_moby g_list[LIST_MAX];
static int list_mobys(void) {
    static int room;
    int i, n;
    if (!room)
        for (room = 1024, i = 0; i < LIST_MAX; i++) g_list[i].size = sizeof(openrac_moby);
    while ((n = g_api->moby_list(g_list, room)) > room && room < LIST_MAX) room = n + 256 < LIST_MAX ? n + 256 : LIST_MAX;
    return n > room ? room : n < 0 ? 0 : n;
}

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
static int g_shine_off; /* Chrome Finish off, chosen at the Ship Shack (customs.h; book: flags bit 3) */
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

#include "wrench.h"

/* --- settings chosen in Import Looks (imports/settings.txt, name=0/1 a line) ---------------------------
 * Armor Progression, Wrench Cheat and the class numbers are the install's, not a save's: they are in the mod's
 * folder, so deleting or updating the mod takes them away with it. */
static int g_ship_ok;            /* this save has repaired the ship on Tabora (book) */
static int g_pod_wanted;         /* 3.2.0: uya_pod=1, the Up Your Arsenal Armor Vendor (stations.h, pods.h) */
static void prog_build(void);
static void read_install_settings(void) {
    static char buf[512];
    int n = mf_read("imports/settings.txt", buf, sizeof buf - 1), i = 0;
    int rebalanced = 0; /* no settings yet: Standard, the game's own armors */
    g_cheat_on = 0, g_slot_numbers = 0, g_pod_wanted = 0, g_cx_on = 0;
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
        else if (same_start(line, "uya_pod=")) g_pod_wanted = on;
        else if (same_start(line, "carbonox_scaling=")) g_cx_on = on; /* 3.4.0 */
    }
    g_standard = !rebalanced;
    prog_build();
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
 * 'M', 10, armor look, protection, Style, Helmet, imported tier bought, tiers for sale (2), colours (3),
 * flags (bit 0 caught up, 1 ship repaired, 2 foot items invisible, 3 Ship Shine off), the wrench's 5 bytes, then
 * (2.13.34, version 10) the pack armors' keys 16-79: for sale (8 bytes), caught up (8). A book of version 9 records
 * (18 bytes after the clock) is read into version 10's, the pack armors' bytes clear. */
#define REC_BYTES (13 + WRENCH_SAVE_BYTES + 16)
#define REC_PACK (13 + WRENCH_SAVE_BYTES) /* the pack armors' bytes in a record */
#define REC9_BYTES (13 + WRENCH_SAVE_BYTES)
#define BOOK_MAX 64
static uint8_t g_book[BOOK_MAX][8 + REC_BYTES];
static int g_book_n;
static uint8_t g_clock[8];
static int g_clock_seen, g_from_nothing = 1, g_carried, g_carry_on, g_carry_book;
static uint32_t g_game_starts; /* games started or loaded: the clock seen anew (aphelion.h) */
/* 2.12.0, the Gold and Platinum wrenches (rewards.h): the finish and the buff chosen at the ship (0 Standard / None,
 * 1 Gold, 2 Platinum; book flags bits 4-5 and 6-7), the rewards this save has (Slim's Endgame's file), and the
 * three wrenches' models for the menu's picture (catalogue wrench|n|path). */
static int g_wfinish, g_wbuff, g_wgold, g_wplat;
static char g_wrench_glb[3][40];
/* 3.5.0: Up Your Arsenal's lightsaber (saber.h): its three finishes' models (catalogue saber|f|path) and its blades, in
 * the wrench's model units (saber_blades|base x y z|direction x y z|length, blade A then B) */
static char g_saber_glb[3][40];
static float g_saber_bl[2][7];
static int g_saber_bl_ok;
static int g_play_draw = -1, g_carry_draw = -1; /* the look drawn in play with the choices in play (-1 not yet) */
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
static int tier_has_key(int k) {
    int p;
    for (p = 0; p < PROG_COUNT && PROG[p].key != k; p++) {}
    return p < PROG_COUNT;
}
static void state_bytes(uint8_t* d) {
    int p, k, sale = 0;
    int prot = g_protect >= PROTECT_PROG && g_protect < PROTECT_PROG + PROG_COUNT ? PROTECT_PROG + PROG[g_protect - PROTECT_PROG].key : g_protect;
    for (k = 0; k < 16; k++) d[REC_PACK + k] = 0;
    for (p = 0; p < PROG_COUNT; p++) {
        k = PROG[p].key;
        if (!g_sale[p]) continue;
        if (k < KEY_FIRST_PACK) sale |= 1 << k;
        else if (k < KEY_END) d[REC_PACK + (k - KEY_FIRST_PACK) / 8] |= (uint8_t)(1u << ((k - KEY_FIRST_PACK) % 8));
    }
    for (k = KEY_FIRST_PACK; k < KEY_END; k++)
        if (g_caught[k]) d[REC_PACK + 8 + (k - KEY_FIRST_PACK) / 8] |= (uint8_t)(1u << ((k - KEY_FIRST_PACK) % 8));
    d[0] = 'M', d[1] = 10, d[2] = (uint8_t)(g_pick >= 0 ? g_pick : 0xFF), d[3] = (uint8_t)(prot >= 0 ? prot : 0xFF);
    d[4] = (uint8_t)g_style, d[5] = (uint8_t)g_helmet, d[6] = (uint8_t)PROG[g_prog_bought].key;
    d[7] = (uint8_t)sale, d[8] = (uint8_t)(sale >> 8), d[9] = d[10] = d[11] = 0;
    for (p = 1; p < PROG_COUNT; p++)
        if ((k = PROG[p].key) >= 1 && k <= 12) d[9 + (k - 1) / 4] |= (uint8_t)((g_colour[p] & 3) << ((k - 1) % 4 * 2));
    d[12] = (uint8_t)((g_caught_up ? 1 : 0) | (g_ship_ok ? 2 : 0) | (g_feet_hide ? 4 : 0) | (g_shine_off ? 8 : 0) |
                      (g_wfinish & 3) << 4 | (g_wbuff & 3) << 6);
    wrench_save_bytes(d + 13);
}

/* The choices of a record (0: the defaults). */
static void state_from(const uint8_t* d) {
    int p, k, sale, ok = d && d[0] == 'M' && (d[1] == 9 || d[1] == 10), pack = ok && d[1] == 10;
    g_pick = ok && d[2] != 0xFF && tier_of(d[2]) >= 0 ? d[2] : -1;
    g_protect = ok && d[3] >= PROTECT_PROG && d[3] < PROTECT_PROG + KEY_END && tier_has_key(d[3] - PROTECT_PROG) ?
                PROTECT_PROG + tier_of_key(d[3] - PROTECT_PROG) : -1;
    g_style = ok ? d[4] : 0;
    g_helmet = ok ? d[5] : 0xFF;
    g_prog_bought = ok && d[6] < KEY_END ? tier_of_key(d[6]) : 0;
    sale = ok ? d[7] | d[8] << 8 : 0;
    for (p = 0; p < PROG_COUNT; p++) {
        k = PROG[p].key;
        g_sale[p] = (uint8_t)(k < KEY_FIRST_PACK ? (sale >> k) & 1 :
                              pack && k < KEY_END && (d[REC_PACK + (k - KEY_FIRST_PACK) / 8] >> ((k - KEY_FIRST_PACK) % 8) & 1));
        g_colour[p] = ok && k >= 1 && k <= 12 ? (uint8_t)((d[9 + (k - 1) / 4] >> ((k - 1) % 4 * 2)) & 3) : 0;
    }
    for (k = 0; k < KEY_END; k++)
        g_caught[k] = (uint8_t)(pack && k >= KEY_FIRST_PACK && (d[REC_PACK + 8 + (k - KEY_FIRST_PACK) / 8] >> ((k - KEY_FIRST_PACK) % 8) & 1));
    g_caught_up = ok && (d[12] & 1);
    g_ship_ok = ok && (d[12] & 2);
    g_feet_hide = ok && (d[12] & 4);
    g_shine_off = ok && (d[12] & 8);
    g_wfinish = ok ? d[12] >> 4 & 3 : 0;
    g_wbuff = ok ? d[12] >> 6 & 3 : 0;
    wrench_load_bytes(ok ? d + 13 : 0);
    wrench_set_cheat(g_cheat_on);
    g_last_owned = -1; /* the loaded save's armor is not a purchase */
    g_play_draw = -1;
    g_recheck = 1;
}

static void book_file(int write) {
    static uint8_t raw[BOOK_MAX * (8 + REC_BYTES)];
    int n, i, k, old;
    if (!g_book_path[0]) return;
    if (write) {
        mf_write(g_book_path, g_book, (size_t)g_book_n * sizeof g_book[0]);
        return;
    }
    n = mf_read(g_book_path, raw, sizeof raw);
    old = n >= 8 + REC9_BYTES && n % (8 + REC9_BYTES) == 0 && raw[8] == 'M' && raw[9] == 9; /* before 2.13.34 */
    g_book_n = n <= 0 ? 0 : old ? n / (8 + REC9_BYTES) : n / (int)sizeof g_book[0];
    if (g_book_n > BOOK_MAX) g_book_n = BOOK_MAX;
    for (i = 0; i < g_book_n; i++)
        for (k = 0; k < (int)sizeof g_book[0]; k++)
            g_book[i][k] = old ? (k < 8 + REC9_BYTES ? raw[i * (8 + REC9_BYTES) + k] : 0) : raw[i * (int)sizeof g_book[0] + k];
    if (old) logf_(OPENRAC_LOG_INFO, "book of saves: ", g_book_n, " saves read from the earlier layout");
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

static void worn_early(void);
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
        g_game_starts++;
        if (zero) {
            if (!g_from_nothing) { /* kept aside for challenge mode's next game */
                g_carried = 1, g_carry_book = 0;
                g_carry_draw = g_play_draw;
                state_bytes(g_carry);
                copy_mem(&g_carry_print, &now, sizeof now);
            }
            state_from(0);
            g_carry_on = 0;
            g_from_nothing = 1;
        } else if ((i = book_find(clock)) >= 0) {
            state_from(g_book[i] + 8);
            LOG("this save's choices taken from the book");
        } else if (!g_from_nothing) {
            if (changes >= 2) state_from(0); /* another save, never seen: the defaults */
        } else if (g_carried && challenge_count() > 0 && (g_carry_book || print_changes(&g_carry_print, &now) < 2)) {
            state_from(g_carry); /* challenge mode started from the last game */
            LOG("challenge mode: the last game's choices carried over");
        } else {
            state_from(0);
        }
        if (!zero) {
            g_from_nothing = 0;
            g_carried = 0, g_carry_book = 0;
            book_keep(clock);
            worn_early();
        }
    }
    /* No clock yet after a game: challenge mode's next game (its count set) wears the last game's choices from
     * its start (the flight and Aranos' scenes), not the defaults until its first save. */
    if (zero && g_carried && (challenge_count() > 0) != g_carry_on) {
        g_carry_on = !g_carry_on;
        state_from(g_carry_on ? g_carry : 0);
        if (g_carry_on) {
            g_play_draw = g_carry_draw;
            LOG(g_carry_book ? "challenge mode: the last save's choices worn from its start (the book's last)"
                             : "challenge mode: the last game's choices worn from its start");
        }
    }
    copy_mem(&g_print, &now, sizeof now);
    g_print_seen = 1;
}

static void book_init(void) {
    const char* dir = g_api->data_dir(g_mod);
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
    /* A challenge mode started at the title (a finished game's save loaded) shows no clock of its own: its choices
     * are the last save's written, the book's last (as within one session, the game played before it). */
    if (g_book_n > 0) {
        copy_mem(g_carry, g_book[g_book_n - 1] + 8, REC_BYTES);
        g_carried = 1, g_carry_book = 1, g_carry_draw = -1;
    }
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
 * only; the original (and any other mod's) does the rest. Carbonox's own hits as carbonox_ignores says. */
static void take_damage(int32_t amount) {
    int game = armor_live(), index, v; /* the entry the game reads now */
    uint32_t at;
    float keep, want;
    index = game < 0 ? 0 : game > 4 ? 4 : game;
    at = g_damage_at + 4u * (uint32_t)index;
    if (amount <= 0) {
        g_damage_original(amount);
        return;
    }
    want = taken_of(v = protect_now());
    if (carbonox_ignores(v, &want, amount)) return; /* the hit's points never taken */
    if (!g_damage_at) {
        g_damage_original(amount);
        return;
    }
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
    if (!at) at = showroom_text(id);
    if (!at) at = customs_text(id);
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

/* The game's own tex_load_level_pack in its executable (rac2-decomp func_002923C0, us2 func_US2_00292C70, pal
 * func_PAL_00292CD0; what the vendor's preview calls), there in every level: used only where a level has none of
 * the mod's code (98, the ship's scenes) and a game look not loaded is the one to draw. */
static int load_look_anywhere(int n) {
    static const uint32_t AT[3] = {0x002923C0u, 0x00292C70u, 0x00292CD0u}; /* v1.01, v2.00, PAL */
    int_fn load;
    if ((int32_t)rd32(A_LOOK) == n) return 1;
    load = (int_fn)g_api->function_at(AT[D - DISCS]);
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
 * helmet|key|name|slot|kind       a Helmet choice (the first: the Commando Helmet; <key>~<n>: that helmet
 *                                 in its armor's colour n); from layout 4 its class (slot = class - 6000) on
 *                                 the game's helmet piece's skeleton, drawn as that piece (- the piece as it
 *                                 is) and what it needs under it: o his head, c no head (his neck kept), d no
 *                                 head nor neck (Deadlocked's)
 * look|id|slot|own|flags|name     a look (gc0-gc4: the game's; uya<pack>: a Style; dl<n>, dl<n>d: Deadlocked's
 *                                 armor n, story and co-op colours, cosmetic; mp<class>: Up Your Arsenal's
 *                                 multiplayer skin, md<class>, md<class>b: Deadlocked's, red and blue, cosmetic),
 *                                 its look slot (class - 6000) and the helmet it wears itself
 * combo|id|key|slot               that look with that helmet (or none), its own class (layout 4: none only)
 * base|id|n|kind|slot             (layout 4) variant n (0 standard) as a helmet of that kind needs it
 * builtin|id                      (layout 4) its own helmet is part of it, not drawn apart
 * nohats|id                       (2.12.0) a skin whose head isn't his: no helmet over its head (kind o)
 * colour|id|n|name                its colour variant n (1-3; Import Looks' recolours of its textures)
 * ccombo|id|n|key|slot            variant n with that helmet (- the look as it is)
 * swatch|id|n|RRGGBB|RRGGBB       (3.3.0) variant n's two main colours, for the Cosmetics Stations' version grid
 * class|n|key, file|path          the classes made, the files the levels take (linked from imports/)
 * layout|2                        (2.4.0) the levels' classes.json name the imports' meshes where they are
 *                                 (imports/), and only files marked file|path|level go in the levels'
 *                                 folders (those wearing the ship's own paint picture, which OpenRAC
 *                                 swaps by its place in the level); without it every file is linked
 * layout|4                        (2.5.1) helmets apart: no look is made with every helmet (2.5.0's layout 3
 *                                 drew helmets as meshes in the piece's place: not used) */
#define MAX_HELMETS 32
#define MAX_LOOKS 192 /* 2.13.34: room for Slim's Customs packs' looks beside every import (about 82) */
#define MAX_FILES 4000
#define MAX_COLOURS 4
#define NONE_AT MAX_HELMETS
typedef struct {
    char id[8], name[48];
    char fam[8];                   /* 2.13.34: the look whose model it is (family|id|base: a Slim's Customs pack's; its id) */
    int pack;                      /* a Slim's Customs pack's look (family line) */
    int slot, own, armor;          /* own: helmet index, -1 none */
    int builtin;                   /* its own helmet is part of the look (layout 3) */
    int nohats;                    /* 2.12.0: its head isn't his: only helmets in place of it (kinds c, d) */
    int bare[MAX_COLOURS], body[MAX_COLOURS]; /* variant n with no head (neck kept), with no head nor neck */
    int combo[MAX_HELMETS + 1];    /* the slot with each helmet, [NONE_AT] with none; 0 not made */
    int colours;                   /* its colour variants + 1 (0 or 1: none) */
    char cname[MAX_COLOURS][16];   /* variant n's name */
    int cwhole[MAX_COLOURS];       /* variant n of the look as it is */
    int ccombo[MAX_COLOURS][MAX_HELMETS + 1]; /* variant n with each helmet */
    uint32_t swatch[MAX_COLOURS][2]; /* 3.3.0: variant n's two main colours (0xRRGGBB), 0x1000000 set when known */
} look_entry;
static char g_helmet_keys[MAX_HELMETS][16], g_helmet_text[MAX_HELMETS][32];
static int g_helmet_count;
/* 2.5.1: helmets apart (layout 4): each a class on the game's helmet piece's skeleton (its slot, class - 6000; 0 the
 * piece as it is), and what it needs under it (o, c, d: catalogue above). */
static int g_helmet_slot[MAX_HELMETS];
static char g_helmet_kind[MAX_HELMETS];
static look_entry g_looks[MAX_LOOKS];
static int g_look_count;
static char g_files[MAX_FILES][44];
static int g_file_count;
static int g_classes[MAX_FILES];
static int g_class_count;
static int g_layout;                       /* the catalogue's layout|n (0: before 2.4.0) */
static unsigned char g_heavy[(10000 - 6000) / 8]; /* layout 4: looks made with a helmet whose parts move on his
                                                   * joints (Carbonox's, Infernox's ear covers): the worn look's only */
static int g_heavy_n;
static unsigned char g_file_level[MAX_FILES]; /* file|path|level: in the levels' folders in layout 2 too */
static unsigned char g_local[(10000 - 6000) / 8]; /* classes 6000-9999 whose mesh is in the levels' folders */
static char g_root_json[512];              /* the mod's folder for classes.json ('/', ending in one), or "" */
static int g_root_json_len;
/* Looks drawn with his regular boots on while the game thinks he wears Carbonox (it makes no shoes then):
 * class -> its twin with the boots (Import Looks: the Commando Suit's, Tetrafiber's, Duraplate's). */
#define MAX_BOOTED 600
static int g_boot_from[MAX_BOOTED], g_boot_to[MAX_BOOTED], g_boot_count;
static char g_cat[524288];
static look_entry g_plain[5]; /* the game's looks with no catalogue */

static int num(const char* s) {
    int n = 0;
    while (*s >= '0' && *s <= '9') n = n * 10 + (*s++ - '0');
    return n;
}
static float fnum(const char* s) { /* "-12.3456" */
    float v = 0.0f, k = 0.1f;
    int neg = *s == '-';
    if (neg) s++;
    while (*s >= '0' && *s <= '9') v = v * 10.0f + (float)(*s++ - '0');
    if (*s == '.')
        for (s++; *s >= '0' && *s <= '9'; k *= 0.1f) v += k * (float)(*s++ - '0');
    return neg ? -v : v;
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

static void set_local(const char* file) { /* "mobys/moby_NNNN.glb" */
    int c;
    if (!(file[0] == 'm' && file[5] == '/' && file[6] == 'm' && file[10] == '_')) return;
    c = num(file + 11);
    if (c >= 6000 && c < 10000) g_local[(c - 6000) >> 3] |= (unsigned char)(1u << ((c - 6000) & 7));
}
static int is_local(int c) {
    return g_layout < 2 || !g_root_json_len ||
           (c >= 6000 && c < 10000 && (g_local[(c - 6000) >> 3] >> ((c - 6000) & 7) & 1));
}
/* A class's mesh in classes.json: the levels' folder's ("mobys/..."), or, from 2.4.0's layout, where Import Looks
 * put it (OpenRAC reads a path outside the level's and the mods' folders as it is: port level.cpp override_of). */
/* A ship's model other than its own, moby_NNNN<suffix>.glb: "_open" as flown (2.13.15, the flown levels), "_bare"
 * parked without its wings' plates and "_wing<n>" those plates on the Star Explorer's wing parts (2.14.2). */
static const char* g_mesh_suffix = "";
static int put_mesh(char* out, int n, int max, int c) {
    char d[8];
    d[0] = (char)('0' + c / 1000), d[1] = (char)('0' + c / 100 % 10), d[2] = (char)('0' + c / 10 % 10);
    d[3] = (char)('0' + c % 10), d[4] = 0;
    if (!is_local(c)) {
        n = str_cat(out, n, max, g_root_json);
        n = str_cat(out, n, max, "imports/");
    }
    n = str_cat(out, n, max, "mobys/moby_");
    n = str_cat(out, n, max, d);
    n = str_cat(out, n, max, g_mesh_suffix);
    return str_cat(out, n, max, ".glb");
}

static void heavy_mark(int c) {
    if (c < 6000 || c >= 10000) return;
    g_heavy[(c - 6000) >> 3] |= (unsigned char)(1u << ((c - 6000) & 7));
    g_heavy_n++;
}
/* A look made with a moving helmet, or its twin with his regular boots on. */
static int heavy_class(int c) {
    int k;
    if (!g_heavy_n || c < 6000 || c >= 10000) return 0;
    if (g_heavy[(c - 6000) >> 3] >> ((c - 6000) & 7) & 1) return 1;
    for (k = 0; k < g_boot_count; k++)
        if (g_boot_to[k] == c) return heavy_class(g_boot_from[k]);
    return 0;
}

/* Slim's Customs' ship paints (customs.h). */
static int g_paint_count, g_matte_n; /* the ship paints; the classes without chrome (Ship Shine) */
static void paint_line(char** f, int c);
static int paint_classes_json(char* out, int n, int max, int first, int shack);

/* Reads imports/catalogue.txt. Returns 1 when it has looks. */
#include "flight.h"

static int read_catalogue(void) {
    char* f[16]; /* 2.15.2: 16 (was 8, which dropped 2.14.2's swing lines, 15 fields, and a paint line's 9th) */
    int n = mf_read("imports/catalogue.txt", g_cat, sizeof g_cat - 1), i = 0, k;
    for (k = 0; k < 5; k++) g_plain[k].slot = k, g_plain[k].own = k == 4 ? -2 : -1;
    if (n <= 0) return 0;
    g_cat[n] = 0;
    while (i < n) {
        int c = 0;
        f[c++] = g_cat + i;
        while (i < n && g_cat[i] != '\n') {
            if (g_cat[i] == '|' && c < 16) {
                g_cat[i] = 0;
                f[c++] = g_cat + i + 1;
            } else if (g_cat[i] == '\r') g_cat[i] = 0;
            i++;
        }
        g_cat[i++] = 0;
        if (c >= 3 && same(f[0], "helmet") && g_helmet_count < MAX_HELMETS) {
            k = c >= 5 && f[3][0] >= '0' && f[3][0] <= '9' ? num(f[3]) : 0;
            g_helmet_slot[g_helmet_count] = k >= 9 && k < 2000 ? k : 0;
            g_helmet_kind[g_helmet_count] = c >= 5 ? f[4][0] : 0;
            copy_to(g_helmet_keys[g_helmet_count], 16, f[1]);
            copy_to(g_helmet_text[g_helmet_count++], 32, f[2]);
        } else if (c >= 6 && same(f[0], "look") && g_look_count < MAX_LOOKS) {
            look_entry* l = &g_looks[g_look_count++];
            copy_to(l->id, sizeof l->id, f[1]);
            copy_to(l->fam, sizeof l->fam, f[1]);
            l->slot = num(f[2]);
            l->own = helmet_index(f[3]);
            l->armor = f[4][0] == '-' && f[4][1] == 'a';
            copy_to(l->name, sizeof l->name, f[5]);
        } else if (c >= 4 && same(f[0], "combo")) {
            look_entry* l = look_id(f[1]);
            k = helmet_index(f[2]);
            if (l && k >= 0) l->combo[k] = num(f[3]);
            if (l && k >= 0 && k != NONE_AT && g_layout >= 4) heavy_mark(6000 + num(f[3]));
        } else if (c >= 4 && same(f[0], "colour")) {
            look_entry* l = look_id(f[1]);
            k = num(f[2]);
            if (l && k >= 1 && k < MAX_COLOURS) {
                copy_to(l->cname[k], sizeof l->cname[k], f[3]);
                if (k + 1 > l->colours) l->colours = k + 1;
            }
        } else if (c >= 5 && same(f[0], "swatch")) {
            look_entry* l = look_id(f[1]);
            int v = num(f[2]), n;
            for (n = 0; l && v >= 0 && v < MAX_COLOURS && n < 2; n++) {
                uint32_t x = 0;
                const char* h = f[3 + n];
                int d;
                for (d = 0; d < 6 && h[d]; d++)
                    x = x << 4 | (uint32_t)(h[d] <= '9' ? h[d] - '0' : (h[d] | 0x20) - 'a' + 10);
                if (d == 6) l->swatch[v][n] = (x & 0xFFFFFFu) | 0x1000000u;
            }
        } else if (c >= 5 && same(f[0], "ccombo")) {
            look_entry* l = look_id(f[1]);
            int v = num(f[2]);
            if (l && v >= 1 && v < MAX_COLOURS) {
                if (same(f[3], "-")) l->cwhole[v] = num(f[4]);
                else if ((k = helmet_index(f[3])) >= 0) l->ccombo[v][k] = num(f[4]);
                if (k >= 0 && k != NONE_AT && !same(f[3], "-") && g_layout >= 4) heavy_mark(6000 + num(f[4]));
            }
        } else if (c >= 3 && same(f[0], "class") && g_class_count < MAX_FILES) {
            k = num(f[1]);
            if ((k >= 6001 && k <= 6004) || (k >= 6009 && k <= 7999)) g_classes[g_class_count++] = k; /* 6001-6004:
                                                  * the game's looks, for the flights (OpenRAC has them only on planets) */
        } else if (c >= 3 && same(f[0], "boots") && g_boot_count < MAX_BOOTED) {
            g_boot_from[g_boot_count] = num(f[1]);
            g_boot_to[g_boot_count++] = num(f[2]);
        } else if (c >= 2 && same(f[0], "file") && g_file_count < MAX_FILES) {
            int level = c >= 3 && same(f[2], "level");
            g_file_level[g_file_count] = (unsigned char)level;
            copy_to(g_files[g_file_count++], sizeof g_files[0], f[1]);
            if (level) set_local(f[1]);
        } else if (c >= 2 && same(f[0], "layout")) {
            g_layout = num(f[1]);
        } else if (c >= 5 && same(f[0], "base")) {
            look_entry* l = look_id(f[1]);
            int v = num(f[2]);
            if (l && v >= 0 && v < MAX_COLOURS) {
                if (f[3][0] == 'c') l->bare[v] = num(f[4]);
                else if (f[3][0] == 'd') l->body[v] = num(f[4]);
            }
        } else if (c >= 2 && same(f[0], "builtin")) {
            look_entry* l = look_id(f[1]);
            if (l) l->builtin = 1;
        } else if (c >= 2 && same(f[0], "nohats")) {
            look_entry* l = look_id(f[1]);
            if (l) l->nohats = 1;
        } else if (c >= 3 && same(f[0], "family")) { /* family|id|base: a pack's look, on base's model */
            look_entry* l = look_id(f[1]);
            if (l) copy_to(l->fam, sizeof l->fam, f[2]), l->pack = 1;
        } else if (c >= 6 && same(f[0], "armor") && g_pack_armor_n < (int)(sizeof g_pack_armor / sizeof g_pack_armor[0])) {
            pack_armor* a = &g_pack_armor[g_pack_armor_n];
            const char* u = f[3];
            copy_to(a->id, sizeof a->id, f[1]);
            a->key = num(f[2]);
            a->level = num(u);
            while (*u && *u != ',') u++;
            a->at_vendor = *u ? num(++u) : 0;
            while (*u && *u != ',') u++;
            a->challenge = *u ? num(++u) : 0;
            a->percent = num(f[4]), a->price = num(f[5]);
            a->about = c >= 7 ? f[6] : "";
            if (a->percent >= 1 && a->percent <= 99 && a->price > 0 && a->level > 0 && a->level < LEVEL_COUNT)
                g_pack_armor_n++;
        } else if (c >= 2 && same(f[0], "flight")) {
            k = num(f[1]);
            g_flight_slot = k >= 9 && k < 2000 ? k : 0;
        } else if (c >= 3 && same(f[0], "wrench") && num(f[1]) < 3) {
            copy_to(g_wrench_glb[num(f[1])], sizeof g_wrench_glb[0], f[2]);
        } else if (c >= 3 && same(f[0], "saber") && num(f[1]) < 3) {
            copy_to(g_saber_glb[num(f[1])], sizeof g_saber_glb[0], f[2]);
        } else if (c >= 15 && same(f[0], "saber_blades")) {
            for (k = 0; k < 14; k++) g_saber_bl[k / 7][k % 7] = fnum(f[1 + k]);
            g_saber_bl_ok = g_saber_bl[0][6] > 0.0f && g_saber_bl[1][6] > 0.0f;
        } else
            paint_line(f, c);
    }
    prog_build();
    return g_look_count > 0;
}

/* The table worn (2.13.34): Import Looks' choice, the packs' armors on it, in order of protection (less first). An armor
 * line names a tier's own look (uya<n>, gc<n>: that armor, its key kept) or another look, a new tier with the line's
 * key; never the Commando Suit nor Deadlocked's armors. */
#define ABOUT_PACK "A suit of armor made in Slim's Customs. It reduces damage from enemy fire by #%."
static void prog_build(void) {
    const prog_tier* base = g_standard ? STANDARD : REBALANCED;
    int n = PROG_FIXED, i, j, k;
    prog_tier t;
    for (i = 0; i < PROG_FIXED; i++) PROG[i] = base[i];
    g_carbonox_packed = 0;
    for (k = 0; k < g_pack_armor_n; k++) {
        const pack_armor* a = &g_pack_armor[k];
        prog_tier* to = 0;
        int game = a->id[0] == 'g' && a->id[1] == 'c' && a->id[2] >= '0' && a->id[2] <= '4' && !a->id[3] ? a->id[2] - '0' : -1;
        for (i = 1; i < PROG_FIXED && !to; i++)
            if (PROG[i].id ? same(PROG[i].id, a->id) : game == PROG[i].game) to = &PROG[i];
        if (!to) {
            if (n >= PROG_MAX || a->key < KEY_FIRST_PACK || a->key >= KEY_END || (a->id[0] == 'g' && a->id[1] == 'c') ||
                (a->id[0] == 'd' && a->id[1] == 'l'))
                continue;
            for (i = PROG_FIXED; i < n && PROG[i].key != a->key; i++) {}
            if (i < n) continue; /* a key twice: the first kept */
            to = &PROG[n++];
            to->id = a->id, to->game = -1, to->key = a->key, to->about = ABOUT_PACK;
        }
        if (to->key == 9) g_carbonox_packed = 1;
        to->taken = 1.0f - (float)a->percent / 100.0f;
        to->price = a->price, to->level = a->level, to->at_vendor = a->at_vendor, to->challenge = a->challenge;
        if (a->about[0]) to->about = a->about;
    }
    for (i = 2; i < n; i++) /* by protection, the table's own order kept between equals (then by key) */
        for (j = i; j > 1 && (PROG[j - 1].taken < PROG[j].taken ||
                              (PROG[j - 1].taken == PROG[j].taken && PROG[j - 1].key > PROG[j].key)); j--)
            t = PROG[j], PROG[j] = PROG[j - 1], PROG[j - 1] = t;
    PROG_COUNT = n;
    if (g_pack_armor_n) logf_(OPENRAC_LOG_INFO, "Armor Progression: ", g_pack_armor_n, " armors from Slim's Customs packs");
}

/* Import Looks' looks: Up Your Arsenal's (uya<pack>), Deadlocked's (dl<n>), Up Your Arsenal's and Deadlocked's
 * multiplayer skins (mp<class>, md<class> red and md<class>b blue: cosmetic, there from the start, their own heads). */
static int is_import(const look_entry* l) { return l->id[0] == 'u' || l->id[0] == 'd' || l->id[0] == 'm' || l->id[0] == 'p'; }
/* Deadlocked's armors (dl<n>, its Duo dl<n>d): cosmetic only, never on Armor Progression. */
static int is_dl(const look_entry* l) { return l->id[0] == 'd' && l->id[1] == 'l'; }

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
/* The game's armor n's look in the catalogue (0 none). A Slim's Customs pack replacing it names it (2.13.34). */
static const look_entry* game_look(int n) {
    char id[4] = {'g', 'c', (char)('0' + n), 0};
    return g_imports_ready && n >= 0 && n <= 4 ? look_id(id) : 0;
}
static int game_renamed(int n) {
    const look_entry* g = game_look(n);
    return g && g->name[0];
}
static const char* prog_name(int p) {
    const look_entry* l = PROG[p].id ? look_id(PROG[p].id) : game_look(PROG[p].game);
    return l && l->name[0] ? l->name : ARMOR_NAMES[PROG[p].game > 0 ? PROG[p].game : 0];
}
/* Deadlocked's armor n owned: the Marauder from the start; the others once one of these armors is (bought, or
 * below one bought): the Avenger with the Alpha Combat Suit, Tetrafiber or Magnaplate; the Crusader with Duraplate
 * or Adamantine; the Vindicator with Electrosteel or the Aegis Mark V; the Liberator with Infernox or Carbonox. */
static int dl_owned(int n) {
    static const char* const BY[5][3] = {{0, 0, 0}, {"uya0", "gc1", "uya1"}, {"gc2", "uya2", 0}, {"gc3", "uya3", 0},
                                         {"uya4", "gc4", 0}};
    int i, p;
    if (n == 0) return 1;
    for (i = 0; n > 0 && n < 5 && i < 3 && BY[n][i]; i++) {
        if (BY[n][i][0] == 'g') p = prog_of_game(BY[n][i][2] - '0');
        else
            for (p = 0; p < PROG_COUNT && !(PROG[p].id && same(PROG[p].id, BY[n][i])); p++) {}
        if (p < PROG_COUNT && p <= prog_best()) return 1;
    }
    return 0;
}
/* Out of Style until its tier is owned (Armor Progression); Deadlocked's until its armors are. */
static int locked(const look_entry* l) {
    if (is_dl(l)) return !dl_owned(l->id[2] - '0');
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
 * has none), None for the skins (not armors; 2.15.6: Ninja Ratchet, dn16, too, now with its own head). */
static int default_menu(const look_entry* e, int c) {
    const look_entry* f;
    int own;
    if (!g_imports_ready || !g_helmet_count || !e->id[0]) return 0xFF;
    f = e->pack ? look_id(e->fam) : e; /* a pack's look: as the look it is painted on */
    if (f && (f->id[0] == 'u' || f->id[0] == 'm' || (f->id[0] == 'd' && f->id[1] == 'n')) && tier_of_look(f) < 0 &&
        tier_of_look(e) < 0)
        return 1; /* the skins: their own heads */
    own = own_helmet(e, c);
    return own == NONE_AT ? 0 : own == 0 ? 0 : own + 1;
}
static int helmet_for(const look_entry* e, int menu, int c) {
    if (menu == 0xFF || !g_imports_ready || !g_helmet_count) return own_helmet(e, c);
    if (menu == 1) return NONE_AT;
    return menu == 0 ? 0 : menu - 1 < g_helmet_count ? menu - 1 : own_helmet(e, c);
}

/* --- helmets apart (2.5.1) ---------------------------------------------------------------------------
 * Import Looks' layout 4 makes each helmet a class of its own, not a copy of every look with it: a mesh on the
 * skeleton of the game's own helmet piece (class 1290). The game puts that piece on his head and poses it from his
 * head each frame (update_hero_item_mobys: PackPose of his pose, the item 47 "special" case), in play, in its scenes
 * and in the vendors' pictures; the mod draws it as the helmet chosen (its class number, +0xAA: the game finds it by
 * its pointer, hero +0x12C0, and poses it by its class record, +0x24, both left alone). So a helmet moves, squashes
 * and is lit as the game's own does. While his foot pieces are off (armor 4 for his update, g_feet_armor), the game
 * deletes that piece with them: the mod keeps it (approach_speed, helmet_kept). Needs the hero's update hook. */
static int apart_ready(void) { return g_layout >= 4 && g_imports_ready && g_draw_ready; }
static int g_world_piece = 1290; /* the class the game's helmet piece on him is drawn as */
static int g_piece_wanted;       /* a helmet on the game's piece (one apart, or its own Commando Helmet): kept */
static int is_piece_class(int c) {
    int k;
    if (c == 1290) return 1;
    for (k = 0; k < g_helmet_count; k++)
        if (g_helmet_slot[k] && c == 6000 + g_helmet_slot[k]) return 1;
    return 0;
}

/* The helmet drawn apart, on the game's piece, for look l with helmet h in colour c: h, or -1 (none; the game's own
 * Commando Helmet; baked into the look by an older catalogue; a look's own that is part of it). */
static int level_has(int c);
static int helmet_apart(const look_entry* l, int h, int c, int listed_only) {
    int v = c > 0 && c < l->colours && l->cwhole[c] ? c : 0, made;
    if (!apart_ready() || h < 0 || h >= g_helmet_count || !g_helmet_slot[h]) return -1;
    made = v ? l->ccombo[v][h] : l->combo[h];
    if (made && (!listed_only || level_has(6000 + made))) return -1; /* made into the look (a picture: if read) */
    if (l->builtin && h == own_helmet(l, c)) return -1;
    return h;
}
/* The look slot drawn under helmet k (helmet_apart): the look in colour c with his head, with none (his neck
 * kept), or with neither, as the helmet needs. */
static int base_of(const look_entry* l, int k, int c) {
    int v = c > 0 && c < l->colours && l->cwhole[c] ? c : 0, s = 0;
    if (g_helmet_kind[k] == 'c') s = l->bare[v];
    else if (g_helmet_kind[k] == 'd') s = l->body[v];
    if (!s) s = v ? l->ccombo[v][NONE_AT] : l->combo[NONE_AT];
    if (!s) s = v ? l->cwhole[v] : l->slot;
    return s;
}
/* The slot drawn for look l with helmet h in colour c, and in *k the helmet drawn apart (-1 none). listed_only: for
 * a picture, a look made with the helmet only when this level has read it (else the helmet apart). */
static int look_with(const look_entry* l, int h, int c, int* k, int listed_only) {
    *k = helmet_apart(l, h, c, listed_only);
    return *k >= 0 ? base_of(l, *k, c) : draw_of(l, h, c);
}

/* The game's own helmet (the Commando Helmet): hero item slot 2 (hero +0x12C0), class 1290, made
 * by the game unless Carbonox is worn. The mod shows or hides it through its scale (moby +0x2C,
 * checked against what OpenRAC lists for it), which the game sets once when it makes it. */
#define HERO_STATE (D == &DISCS[2] ? 0x189EA0u : 0x189E20u)
static float g_helmet_scale = 0.1458333283662796f; /* the class's (every level's export), until one is seen */
static int g_helmet_told;
/* The helmet Ratchet's record names: a class 1290 moby whose scale (+0x2C) is 0 (hidden) or a helmet's.
 * Checked on its own: the level's moby list stopped at 1024 until 2.13.37, and on big levels (Maktar,
 * Boldan) the helmet was past it (2.1.24 found it there never, and left the helmet alone all session). */
static uint32_t helmet_moby(void) {
    uint32_t p = rd32(HERO_STATE + 0x12C0u);
    float sc;
    if (!in_ram(p) || !is_piece_class(rd16(p + 0xAA))) return 0;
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

/* --- Carbonox's hidden protection (2.15.0; the user, 23 Dec 12:35; 3.4.0: the Slim's Endgame chat's handoff, 1 Jan) ---
 * Rebalanced's own Carbonox (key 9, no pack over it) still shows 95% everywhere, but takes every hit as Infernox does
 * (the key 8 tier's figure); Standard's keeps its own 90% (2.15.1).
 * 3.4.0: its hit ignore is Import Looks' "Carbonox scaling" (carbonox_scaling=1; off unless chosen), from Challenge Mode
 * 3: an enemy's hit of `most` points or less is never taken (no health lost, the hit's reaction kept: the caller's).
 *  - With Slim's Endgame or NG++ raising the hits (their take_damage before this one: they load after MSF, the mod
 *    loaded last running first), `most` is judged against the points that reach here: 34 + 56 x (CM - 3) / 5 (whole
 *    numbers) for CM3 to CM7, 90 from CM8 on (the hits Slim's Endgame's Casual would make of the game's 19 to 30).
 *  - Without them (or loaded before MSF, so their raise comes after this), the game's own hits: 19, 22, 24, 26, 28 for
 *    CM3 to CM7, 30 from CM8 on (the hits Casual's cover is made of).
 *  - Never in a run Slim's Endgame holds at the game's difficulty (its service rac2-slims-endgame/difficulty).
 * An enemy's hit: one Ratchet read this frame (Moby_GetHitMessage) whose sender (+0x20) is another moby; falls and
 * lava aren't. Not in space combat, the Giant Clank levels or out of Ratchet's own mode (hero +0x22B4: the game's armor
 * counts only there). */
static uint32_t g_hit_frame = 0xFFFFFFFFu; /* the frame Ratchet read an enemy's hit */
static int g_cx_said = -1;                   /* the level the first ignored hit was logged in */
static int g_cx_raised;                      /* Slim's Endgame or NG++ loaded after MSF: the hits here are raised */
typedef struct se_difficulty {               /* Slim's Endgame 1.0.30's service rac2-slims-endgame/difficulty, v1 */
    uint32_t size;
    int (*vanilla_damage)(void); /* 1 while the loaded save's run is held at the game's difficulty */
} se_difficulty;
static const se_difficulty* g_se_difficulty;
static openrac_rac2_Moby_GetHitMessage g_get_hit_original;
static uint32_t get_hit(uint32_t moby, uint32_t mask, int32_t keep) {
    uint32_t hit = g_get_hit_original(moby, mask, keep), from;
    if (hit && D && in_ram(hit) && moby == rd32(HERO_STATE + 0x2290u) && in_ram(from = rd32(hit + 0x20)) && from != moby)
        g_hit_frame = g_frame;
    return hit;
}
/* The most points of an enemy's hit Carbonox ignores in Challenge Mode `cm`, 0 none. */
static int carbonox_most(int cm, int raised) {
    static const int GAME[5] = {19, 22, 24, 26, 28};
    if (cm < 3) return 0;
    if (cm >= 8) return raised ? 90 : 30;
    return raised ? 34 + 56 * (cm - 3) / 5 : GAME[cm - 3];
}
static int carbonox_ignores(int v, float* want, int32_t amount) {
    int own = tier_of_key(9), infernox = tier_of_key(8), enemy = g_hit_frame == g_frame, cm, lv = g_level, most;
    g_hit_frame = 0xFFFFFFFFu; /* a hit's points are taken once: more damage this frame is something else's */
    if (g_carbonox_packed || own <= 0 || v != PROTECT_PROG + own) return 0;
    if (!g_standard && infernox > 0) *want = PROG[infernox].taken;
    cm = challenge_count();
    most = g_cx_on ? carbonox_most(cm, g_cx_raised) : 0;
    if (!enemy || !most || rd8(HERO_STATE + 0x22B4u) || lv == 5 || lv == 10 || lv == 15 || lv == 25 || lv == 22 ||
        lv == 23 || amount > most || (g_se_difficulty && g_se_difficulty->vanilla_damage && g_se_difficulty->vanilla_damage()))
        return 0;
    if (g_cx_said != lv) {
        g_cx_said = lv;
        logf_(OPENRAC_LOG_INFO, "Carbonox: an enemy's hit ignored (this run ignores hits of ", most,
              g_cx_raised ? " or less, as Slim's Endgame or NG++ raise them)" : " or less, the game's own)");
    }
    return 1;
}
/* After every mod has loaded: Slim's Endgame and NG++ (and whether they come after MSF), Slim's Endgame's service. */
static void mods_loaded(void* user) {
    openrac_mod_entry e;
    int n = g_api->mod_count ? g_api->mod_count() : 0, i, self = -1, raise = 0, early = 0;
    (void)user;
    for (i = 0; i < n; i++) {
        e.size = sizeof e;
        if (g_api->mod_entry(i, &e) != OPENRAC_OK || !e.id) continue;
        if (same(e.id, "rac2-model-swap-framework")) self = i;
        else if (same(e.id, "rac2-slims-endgame") || same(e.id, "ng-plus-plus")) {
            if (self < 0) early = 1; /* before MSF: its raise comes after MSF's take_damage */
            else raise = 1;
        }
    }
    g_cx_raised = raise && !early;
    if (g_api->service_find) {
        openrac_service found;
        found.size = sizeof found;
        if (g_api->service_find(g_mod, "rac2-slims-endgame/difficulty", 1, &found) == OPENRAC_OK && found.table &&
            found.table_size >= sizeof(se_difficulty))
            g_se_difficulty = (const se_difficulty*)found.table;
    }
    if (g_cx_on)
        logf_(early ? OPENRAC_LOG_WARN : OPENRAC_LOG_INFO,
              early ? "Carbonox scaling: Slim's Endgame or NG++ loads before MSF, so the game's own hits are judged (move MSF above them)"
                    : g_cx_raised ? "Carbonox scaling: judged on Slim's Endgame's or NG++'s hits" : "Carbonox scaling: judged on the game's own hits",
              -9999, g_se_difficulty ? " (Slim's Endgame's held runs left alone)" : "");
}

/* Puts tier p on sale (every armor vendor's); 1 when it wasn't. */
static int put_on_sale(int p, const char* why) {
    if (p <= 0 || p >= PROG_COUNT || g_sale[p] || !prog_there(p)) return 0;
    g_sale[p] = 1;
    logf_(OPENRAC_LOG_INFO, "Armor Progression: on sale, tier ", p, why);
    return 1;
}

/* A save with Armor Progression on, not caught up: the tiers of every level on its map, in the challenge
 * modes it has reached (a tier reached at its armor vendor not where Ratchet is now: that one waits for
 * the vendor). */
static void catch_up(void) {
    int p, n = 0, cm = challenge_count(), all = !g_caught_up, k;
    for (p = 1; p < PROG_COUNT; p++) {
        k = PROG[p].key;
        if (k >= KEY_FIRST_PACK ? g_caught[k] : !all) continue; /* 2.13.34: each pack armor once, as it first comes */
        if (rd8(D->planets + (uint32_t)PROG[p].level) && cm >= PROG[p].challenge &&
            !(PROG[p].at_vendor && PROG[p].level == g_level))
            n += put_on_sale(p, " (the save had reached its level)");
        if (k >= KEY_FIRST_PACK && prog_there(p)) g_caught[k] = 1;
    }
    g_caught_up = 1;
    if (all || n) logf_(OPENRAC_LOG_INFO, "Armor Progression: caught this save up (", n, " tiers put on sale)");
}
/* A pack armor this save hasn't caught up on. */
static int pack_waiting(void) {
    int p;
    for (p = 1; p < PROG_COUNT; p++)
        if (PROG[p].key >= KEY_FIRST_PACK && !g_caught[PROG[p].key] && prog_there(p)) return 1;
    return 0;
}

/* Ratchet in a level: its tiers that go on sale with a visit (at_vendor 0) or at its armor vendor (1). */
static void level_tiers(int at_vendor) {
    int p, cm = challenge_count();
    for (p = 1; p < PROG_COUNT; p++)
        if (PROG[p].level == g_level && PROG[p].at_vendor == at_vendor && cm >= PROG[p].challenge)
            put_on_sale(p, at_vendor ? " (its armor vendor reached)" : " (its level visited)");
}

/* The tiers waiting for this level's armor vendor (none: 0). */
static int vendor_tiers_waiting(void) {
    int p, cm = challenge_count();
    for (p = 1; p < PROG_COUNT; p++)
        if (PROG[p].level == g_level && PROG[p].at_vendor && cm >= PROG[p].challenge && prog_there(p) && !g_sale[p])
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
        uint32_t base;
        int i, n;
        if (g_vendor_look_wait > 0) {
            g_vendor_look_wait--;
            return;
        }
        g_vendor_look_wait = 60;
        base = rd32(g_api->relocate_data(D->mobys));
        if (!in_ram(base)) return;
        n = list_mobys();
        for (i = 0; i < n; i++) {
            uint32_t m = base + 0x100u * (uint32_t)g_list[i].slot, pv;
            if (g_list[i].oclass != 11 || g_list[i].slot < 0 || rd16(m + 0xAA) != 11 || is_station(m)) continue;
            pv = rd32(m + 0x68);
            if (!in_ram(pv) || rd32(pv + 0x94) != 2) continue;
            g_vendor_at[0] = g_list[i].position[0];
            g_vendor_at[1] = g_list[i].position[1];
            g_vendor_at[2] = g_list[i].position[2];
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
/* A choice setting holding `value` (no libc: the DLL is freestanding). */
static int setting_is(const char* key, const char* value) {
    const char* v = g_api->setting_string(g_mod, key);
    int k;
    if (!v) return 0;
    for (k = 0; value[k] && v[k] == value[k]; k++) {}
    return !value[k] && !v[k];
}

/* The mod's row under the vendor's cursor, -1 none. */
static int cursor_row(void) {
    uint32_t v = vendor_at();
    int c = (int32_t)rd32(v + V_CURSOR);
    if (g_row_count <= 0 || c < 0 || c >= g_row_count || (int32_t)rd32(v + V_COUNT) != g_row_count) return -1;
    if ((int32_t)rd32(v + V_ENTRIES + 12u * (uint32_t)c + 4) != PROG[g_rows[c]].price) return -1;
    return c;
}

static void mi_begin(void); /* 3.8.0: icons.h */
static uint32_t look_icon_or(const look_entry* e, uint32_t fallback);
/* An armor vendor opens: its list is the tiers for sale above the best owned, in order; the cursor and scroll as the game sets them (OpenVendorMenu).
 * 3.8.0: an imported suit's row its own icon (icons.h). */
static void vendor_list(void) {
    uint32_t v = vendor_at(), e;
    int old = (int32_t)rd32(v + V_COUNT), worn = owned(), best = prog_best();
    int p, n = 0, i, visible;
    mi_begin();
    for (p = best + 1; p < PROG_COUNT && n < ROWS_MAX; p++) {
        /* an import's: the armor worn, kept; so too a game armor below the one worn (a pack's protection can put it
         * above), which the game's own purchase would take off him */
        int a = PROG[p].game >= worn ? PROG[p].game : worn;
        const look_entry* l;
        if (!g_sale[p] || !prog_there(p)) continue;
        e = v + V_ENTRIES + 12u * (uint32_t)n;
        l = PROG[p].game < 0 && PROG[p].id ? look_id(PROG[p].id) : 0;
        wr32(e + 0, l ? look_icon_or(l, (uint32_t)(ROW_ICON + a)) : (uint32_t)(ROW_ICON + a));
        wr32(e + 4, (uint32_t)PROG[p].price);
        wr32(e + 8, (uint32_t)a);
        g_row_armor[n] = a;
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

/* A tier bought here (row r). A game armor's the game wears (track_owned); an imported suit's the mod, and a game
 * armor sold on the row of the armor worn (its look picked). */
static void prog_bought(int p, int r) {
    const look_entry* l = PROG[p].id ? look_id(PROG[p].id) : 0;
    logf_(OPENRAC_LOG_INFO, "Armor Progression: bought tier ", p, "");
    if (!l && (PROG[p].game < 0 || g_row_armor[r] == PROG[p].game)) return;
    if (p > g_prog_bought) g_prog_bought = p;
    g_style = l ? l->slot : 0; /* worn, as the game's purchases are */
    g_pick = l ? -1 : PROG[p].game;
    g_protect = -1; /* the best owned */
}

/* The vendor's picture's helmet piece (its objects of class 1290, or drawn as a helmet's): hidden (flags +0x34 bit
 * 0, as the game's own preview hides it for Carbonox) or shown (-1: as the game left it), drawn as class `cls`
 * (1290 the game's own). */
static void preview_piece(int hide, int cls) {
    uint32_t v = vendor_at(), objects = rd32(v + 0x2C), m;
    int count = (int32_t)rd32(v + 0x34), i;
    uint16_t f;
    if (!in_ram(objects) || count <= 0 || count > 8) return;
    for (i = 0; i < count; i++) {
        m = objects + 0x100u * (uint32_t)i;
        if (!is_piece_class(rd16(m + 0xAA))) continue;
        f = rd16(m + 0x34);
        if (hide >= 0 && (f & 1) != (uint16_t)hide) wr16(m + 0x34, (uint16_t)(hide ? f | 1 : f & ~1u));
        if (rd16(m + 0xAA) != (uint16_t)cls) wr16(m + 0xAA, (uint16_t)cls);
    }
}

/* The preview: the port draws the look in A_LOOK. An imported suit's row shows the suit as Style would
 * with the Helmet chosen; the game's own preview helmet (class 1290) hidden under another helmet. */
static void vendor_look(void) {
    int r = cursor_row(), p, draw, h, hide = 0, k = -1;
    const look_entry* l;
    if (r < 0) {
        if ((int32_t)rd32(A_LOOK) > 8) wr32(A_LOOK, (uint32_t)owned());
        return;
    }
    p = g_rows[r];
    l = PROG[p].id ? look_id(PROG[p].id) : 0;
    if (!l) {
        const look_entry* g = game_look(PROG[p].game);
        draw = !g ? PROG[p].game : colour_of(g) ? g->cwhole[colour_of(g)] : g->slot; /* in the colour chosen; a pack's */
    } else {
        h = helmet_for(l, g_helmet, colour_of(l));
        draw = look_with(l, h, colour_of(l), &k, 1);
        if (k >= 0)
            ; /* on the preview's helmet piece */
        else if (h == 0 || (h == NONE_AT && g_helmet == 0xFF))
            draw = draw_of(l, NONE_AT, colour_of(l)); /* under the game's Commando Helmet */
        else
            hide = 1;
    }
    if ((int32_t)rd32(A_LOOK) != draw) wr32(A_LOOK, (uint32_t)draw);
    preview_piece(l ? hide : -1, k >= 0 ? 6000 + g_helmet_slot[k] : 1290); /* a helmet apart: the piece drawn as it */
}

/* Each frame an armor vendor is open: a purchase (the bolts down by a row's price while it was under
 * the cursor), and the preview's look. */
static void vendor_frame(void) {
    int r = cursor_row(), now = bolts();
    if (g_row_was >= 0 && g_row_was < g_row_count && g_bolts_seen - now == PROG[g_rows[g_row_was]].price) {
        prog_bought(g_rows[g_row_was], g_row_was);
        g_row_count = 0; /* the purchase closes the list */
        r = -1;
    }
    g_bolts_seen = now;
    g_row_was = r;
    if (g_row_count > 0) vendor_look();
}

/* A text of any length in game memory (OpenRAC's guest_text, interface 1.22), or cut to a text slot. */
static uint32_t long_text(const char* text, int slot) {
    uint32_t t = (uint32_t)g_api->guest_text(g_mod, text);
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
    if (PROG[p].game >= 0 && a == PROG[p].game && !game_renamed(PROG[p].game)) return 0; /* the game's own */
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
 * game's scenes (a landing), which make the helmet again. Shown, it is drawn as g_world_piece's class. */
static int g_helmet_hide = -1;

static int put_dec(char* out, int n, int max, int v) { /* v in decimal at out + n (max: out's size); the new end */
    char d[12];
    int k = 0;
    unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;
    if (n < 0 || n + 13 > max) return n; /* no room: the number left out */
    if (v < 0) out[n++] = '-';
    do d[k++] = (char)('0' + u % 10), u /= 10; while (u && k < 11);
    while (k) out[n++] = d[--k];
    return n;
}
/* Once a level and at each change of class: the helmet piece on him as the mod leaves it (for the log). */
static int g_piece_told_class = -1, g_piece_told_level = -2;
static void piece_told(uint32_t helmet) {
    char buf[160];
    int n, cls = rd16(helmet + 0xAA);
    if (cls == g_piece_told_class && g_level == g_piece_told_level) return;
    g_piece_told_class = cls, g_piece_told_level = g_level;
    n = str_cat(buf, 0, sizeof buf, "helmet piece: class ");
    n = put_dec(buf, n, (int)sizeof buf, cls);
    n = str_cat(buf, n, sizeof buf, ", bangles ");
    n = put_dec(buf, n, (int)sizeof buf, (int16_t)rd16(helmet + 0x7C));
    n = str_cat(buf, n, sizeof buf, ", flags ");
    n = put_dec(buf, n, (int)sizeof buf, rd16(helmet + 0x34));
    n = str_cat(buf, n, sizeof buf, ", slot state ");
    n = put_dec(buf, n, (int)sizeof buf, (int32_t)rd32(HERO_STATE + 0x12E4u));
    n = str_cat(buf, n, sizeof buf, g_piece_wanted ? ", kept by the mod" : ", the game's");
    buf[n] = 0;
    LOG(buf);
}
static void keep_helmet(int hide) {
    uint32_t helmet = helmet_moby();
    float sc;
    if (hide < 0 || !helmet) return; /* left alone, or none */
    sc = rdf(helmet + 0x2C);
    if (sc > 0.05f && sc < 0.5f) g_helmet_scale = sc;
    if (!hide && sc == 0.0f && g_helmet_scale > 0.0f) wrf(helmet + 0x2C, g_helmet_scale);
    if (hide && sc != 0.0f) wrf(helmet + 0x2C, 0.0f);
    if (!hide && rd16(helmet + 0xAA) != (uint16_t)g_world_piece) wr16(helmet + 0xAA, (uint16_t)g_world_piece);
    if (!hide) piece_told(helmet);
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
    if (e->fam[0] == 'g' && e->fam[1] == 'c') return e->fam[2] >= '0' && e->fam[2] <= '2' && !e->fam[3];
    return e->fam[0] == 'u' && e->fam[1] == 'y' && e->fam[2] == 'a' && e->fam[3] == '0' && !e->fam[4];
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
static const uint32_t* const L_PLACE[3] = {L_PLACE_NTSC, L_PLACE_NTSC2, L_PLACE_PAL};
static int g_scene_feet; /* logged in this scene: 1 removed, 2 made */
static int g_scene_merged; /* 3.4.0: Ratchet drawn as the look with its helmet in one (scene_merge): the piece hidden */

/* His helmet piece alone, made by the game if he has none (SpawnHeroItemMobies with armor 3, so it makes one, and his
 * foot slot reading taken, so it makes no foot pieces; his hand's and pack's are there already). 1 when he has one. */
static int helmet_made(uint32_t hero) {
    typedef void (*spawn_fn)(void);
    spawn_fn spawn;
    int was = armor_live();
    if (rd32(HERO_STATE + 0x12C0u)) return 1;
    if (!(spawn = (spawn_fn)level_fn(L_SPAWN[D - DISCS])) || !rd32(HERO_STATE + 0x1220u) || !rd32(HERO_STATE + 0x1310u) ||
        rd32(HERO_STATE + 0x1270u) || rd32(HERO_STATE + 0x1274u) || g_armor_real >= 0)
        return 0;
    g_armor_real = was;
    wr16(A_ARMOR, 3);
    wr32(HERO_STATE + 0x1270u, hero); /* read only as "taken" */
    spawn();
    wr32(HERO_STATE + 0x1270u, 0);
    wr16(A_ARMOR, (uint16_t)was);
    g_armor_real = -1;
    return rd32(HERO_STATE + 0x12C0u) != 0;
}

/* The helmet piece's bangle word (+0x7C), as his update's ApplyHeroEquipmentRequest(2) sets it each frame: 1 (its
 * bangle 0, the visor, with the mesh) while he swims, dives or is in space, else 0 (the mesh alone). The piece made
 * or kept by the mod gets it the same way (left as CreateMoby left it, the mesh may not be drawn). */
static void piece_bangles(uint32_t piece) {
    int32_t move = (int32_t)rd32(HERO_STATE + 0x2294u), state = (int32_t)rd32(HERO_STATE + 0x229Cu);
    int water = state == 0x11 || move == 0x73 || move == 0x67 || move == 0x7F || rd8(HERO_STATE + 0x24F0u);
    if (in_ram(piece) && rd16(piece + 0x7C) != (uint16_t)water) wr16(piece + 0x7C, (uint16_t)water);
}

/* 2.13.29: in the game's scenes his update still hides or shows everything he carries (hero_l00_update_frame_2, modes
 * 2 and 6: hero_hide_mobys when hero +0x22B5 is set, else hero_clear_objects_flag_bit; rac2-decomp
 * hero_update_frame_2.c, hero_set_objects_flag_bit.c), the kept helmet's slot hidden from it: the same is done to it here,
 * by his main object (hero +0xC18, hidden or shown first by both). Left alone in mode 6 while g_exitSceneMode (v1.01 and
 * v2.00 0x152C20, PAL 0x152CA0: OpenRAC's data moves, PAL +0x80 there) is 0 or 3, as the game leaves it then.
 * 3.1.3 (the user, 30 Dec: helmets still left behind taking off and at teleporters): no longer only in a ship's scene
 * (scene_record) and never while he drives (+0x22B4): the game hides him and his items each frame in a vehicle
 * (hero_update_moby_from_hero: the ship he takes off in), and in a scene without a ship. A scene with a Ratchet of its
 * own (a class 0 actor) places and shows the helmet on him after his update (cutscene_update_frame:
 * scene_update_hero_items), as the game's own, so it isn't left out there either. Also from on_frame (keep_feet): in the
 * flight a take-off goes into (UpdatePlaybackScene) his update doesn't run. */
static void helmet_scene_flag(int mode, uint32_t piece) {
    uint32_t body = rd32(HERO_STATE + 0xC18u);
    uint16_t f;
    int g;
    if (!in_ram(piece) || !in_ram(body)) return;
    f = rd16(piece + 0x34);
    if (rd16(body + 0x34) & 1u) {
        if (mode == 6) {
            g = (int16_t)rd16(g_api->relocate_data(D == &DISCS[2] ? 0x152CA0u : 0x152C20u));
            if (g == 0 || g == 3) return;
        }
        if (!(f & 1u)) wr16(piece + 0x34, (uint16_t)(f | 1u));
    } else if (f & 1u)
        wr16(piece + 0x34, (uint16_t)(f & ~1u));
}

/* His update ran with armor 4 (no foot pieces) and his helmet piece hidden from it (its slot, hero +0x12C0, read
 * empty, so the game neither deleted nor placed it): the slot's record goes back as it was (`rec`, 0x50 bytes, and
 * the slot's equipment request `req`, hero +0x22D0, which an empty helmet slot sets to ask for a helmet), or a
 * piece is made, and it is placed and posed from his head as his update does (update_hero_item_mobys with every
 * other piece hidden from it, so it places the helmet alone). */
static void helmet_kept(const uint32_t* rec, uint32_t req) {
    typedef void (*place_fn)(uint32_t);
    place_fn place = (place_fn)level_fn(L_PLACE[D - DISCS]);
    uint32_t hero = rd32(HERO_STATE + 0x2290u), body = rd32(HERO_STATE + 0xC18u), saved[7][3], piece;
    int i, j, mode = (int32_t)rd32(A_GAME_MODE);
    if (rec[0] && !rd32(HERO_STATE + 0x12C0u))
        for (i = 0; i < 20; i++) wr32(HERO_STATE + 0x12C0u + 4u * (uint32_t)i, rec[i]);
    wr32(HERO_STATE + 0x22D0u, req);
    if (g_level < 0 || level_now() != g_level) return; /* a level just loaded: its functions once on_frame has seen it */
    /* 2.7.1: in the game's scenes and loads (modes 2, 6) his update places no items: the scene's own code
     * (level_update_glow_objects) places and shows the helmet, from the scene's Ratchet, before his update. Placed
     * again here from him (hidden there), it stayed where he stood: taking off in the ship (the user, 18 Dec). */
    if (mode == 2 || mode == 6) {
        helmet_scene_flag(mode, rd32(HERO_STATE + 0x12C0u));
        return;
    }
    if (!place || !in_ram(hero) || !helmet_made(hero)) return;
    piece_bangles(rd32(HERO_STATE + 0x12C0u));
    for (i = 0; i < 7; i++)
        for (j = 0; j < 3; j++) {
            uint32_t at = HERO_STATE + 0x1220u + 80u * (uint32_t)i + 4u * (uint32_t)j;
            saved[i][j] = rd32(at);
            if (i != 2 || j != 0) wr32(at, 0);
        }
    place(hero);
    for (i = 0; i < 7; i++)
        for (j = 0; j < 3; j++)
            if (i != 2 || j != 0) wr32(HERO_STATE + 0x1220u + 80u * (uint32_t)i + 4u * (uint32_t)j, saved[i][j]);
    /* 2.7.1: hidden when he is, as his update hides or shows every item he carries with him (bit 0 of +0x34: not
     * drawn; hero_set_objects_flag_bit / hero_clear_objects_flag_bit, from his main object, hero +0xC18), which
     * missed the helmet while its slot was hidden from his update: a teleporter hid him and left it showing. */
    piece = rd32(HERO_STATE + 0x12C0u);
    if (in_ram(body) && in_ram(piece) && ((rd16(piece + 0x34) ^ rd16(body + 0x34)) & 1u))
        wr16(piece + 0x34, (uint16_t)((rd16(piece + 0x34) & ~1u) | (rd16(body + 0x34) & 1u)));
    keep_helmet(g_helmet_hide); /* drawn as the helmet chosen, before the picture */
}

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
    if (g_feet_armor == 4) {
        if (g_piece_wanted && armor_live() == 4 && g_armor_real < 0 && helmet_made(hero)) /* Carbonox: the scene made none */
            piece_bangles(rd32(HERO_STATE + 0x12C0u));
        if (g_piece_wanted) helmet_scene_flag(mode, rd32(HERO_STATE + 0x12C0u)); /* 3.1.3: frames without his update */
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
    keep_helmet(g_scene_merged ? 1 : g_helmet_hide); /* 3.4.0: in a scene drawn with the look, the piece hidden */
    keep_feet();
}

/* The look family the lean levels' classes.json list, what the level playing was read with (1: every look), and
 * the worn look's family kept there (2.4.0, worn_family). */
static const look_entry* g_lean_family;
static const look_entry* g_read_family = (const look_entry*)1;
static int station_level(int level); /* stations.h */
static int lean_level(int level);
static void worn_family(const look_entry* e, int draw);
/* As Giant Clank (hero char 2): Ratchet rides on his back as class 0, which the port draws as the look in A_LOOK,
 * in play and in its scenes. No hero items there: the worn look with the helmet only when it is part of the look
 * (its own, or made into it), else without one, and the bare looks with their boots on. Nothing loaded. */
static void rider_look(int mode) {
    int want = g_pick >= 0 ? g_pick : owned(), look = (int32_t)rd32(A_LOOK), c, hm, h, k, draw, twin;
    const look_entry* e;
    if (mode == 5 || mode == 6 || tier_of(want) < 0 || !(e = entry_of(want, g_style))) return;
    if (look >= 0 && look <= 8) g_under = look; /* what the game has loaded */
    c = colour_of(e);
    hm = g_helmet != 0xFF ? g_helmet : default_menu(e, c);
    h = helmet_for(e, hm, c);
    draw = look_with(e, h, c, &k, 0);
    if (k >= 0 || (h == 0 && hm != 0xFF)) draw = draw_of(e, NONE_AT, c); /* drawn on a piece: none here */
    if (look_bare(e) && (twin = boot_twin(draw)) != 0) draw = twin;
    if (draw > 8 && !g_draw_ready) draw = want;
    if (draw < 0) return;
    if (draw > 8) worn_family(e, draw);
    if (look != draw) {
        wr32(A_LOOK, (uint32_t)draw);
        logf_(OPENRAC_LOG_INFO, "Giant Clank: Ratchet on his back drawn as look ", draw, "");
    }
}

/* 3.4.0 (the user, 1 Jan: Deadlocked helmets gone at scenes' ends and in them): in the game's scenes on a planet
 * (cutscenes, game mode 2; loads, take-offs and landings, mode 6) Ratchet is drawn as the flight's class, the look worn
 * with its helmet in one (flight.h, every level's classes.json lists it), and the helmet piece hidden: the helmet
 * goes where his head goes, whatever the scene does with the piece. Only when this level read that class as it is now
 * (written before the level loaded) and it holds the look and helmet worn; else the piece, as before. */
static int g_play_fk = -1;    /* the helmet the look worn in play goes with on the flight's class (-1 none) */
static int g_level_fgen = -1; /* the flight class's writing this level read, -1 none */
static int scene_merge(void) {
    int ok = g_flight_slot && g_flight_listed && g_play_fk >= 0 && g_play_draw > 0 && g_flight_draw == g_play_draw &&
             g_flight_hk == g_play_fk && g_level_fgen == g_flight_gen && g_draw_ready && rd8(A_HERO_CHAR) == 0;
    if (ok && (int32_t)rd32(A_LOOK) != g_flight_slot) {
        wr32(A_LOOK, (uint32_t)g_flight_slot);
        if (!g_scene_merged) logf_(OPENRAC_LOG_INFO, "scene: Ratchet drawn as look ", g_play_draw, " with its helmet");
    }
    g_scene_merged = ok;
    return ok;
}

/* flight: the flight between planets (levels 95-98, the executable's program): a scene to the mod, whatever
 * the game's mode says. */
static int g_flight_on, g_flight_seen; /* this flight's Ratchet drawn as the flight's class (flight.h); worked out */
static void keep_look_as(int flight) {
    int mode = (int32_t)rd32(A_GAME_MODE), want, look, draw, ok, h, hm, bare, none, gone, keep, c, k, scene = 0, fk = -1;
    const look_entry* e;
    if (skin_on()) return;
    if (flight && mode != 5) mode = -1;
    look = (int32_t)rd32(A_LOOK);
    if (look > 8 && mode == 5) { /* the vendor reads it: the look the game has loaded */
        wr32(A_LOOK, (uint32_t)(g_under >= 0 ? g_under : 0));
        return;
    }
    if (rd8(A_HERO_CHAR) == 2) {
        rider_look(mode);
        return;
    }
    if (rd8(A_HERO_CHAR) != 0) return;
    if (mode != 0 && mode != 5 && (g_play_draw < 0 || (flight && !g_flight_seen)) && g_draw_ready)
        scene = 1, g_flight_seen |= flight; /* a scene before any play with these choices (a save loaded into one), a
                                             * flight's first frame: worked out as in play */
    else if (mode != 0) { /* a scene (a landing): the helmet and look as in play */
        if (flight && g_flight_on) { /* the flight's Ratchet as its class, the look with its helmet */
            if (look != g_flight_slot) wr32(A_LOOK, (uint32_t)g_flight_slot);
            return;
        }
        if (mode != 5) {
            if (mode == 2 && g_level >= 0 && scene_merge()) {
                keep_items();
                return;
            }
            keep_items();
            /* the game put a look of its own back (a new game: challenge mode's start): the one drawn in play */
            if (g_play_draw > 8 && look >= 0 && look <= 8 && g_draw_ready && level_has(6000 + g_play_draw)) {
                g_under = look;
                wr32(A_LOOK, (uint32_t)g_play_draw);
                logf_(OPENRAC_LOG_INFO, "scene: drawing look ", g_play_draw, " (the game's own was put back)");
            }
        }
        return;
    }
    if (g_look_backoff > 0 && !scene) {
        g_look_backoff--;
        return;
    }
    want = g_pick >= 0 ? g_pick : owned();
    if (tier_of(want) < 0) return;
    if (look > 8) look = g_under >= 0 ? g_under : 0; /* what the game has loaded */
    if (scene) { /* the save's armor look loaded here, as the vendor's preview does, so the scene shows it */
        g_under = look;
        if (look != want && load_look(want)) {
            g_under = want;
            logf_(OPENRAC_LOG_INFO, "scene: wearing the look of armor ", want, " (this save's)");
        }
    } else if (look != want) {
        ok = load_look(want);
        if (!ok) {
            g_look_backoff = 60;
            logf_(OPENRAC_LOG_WARN, "could not load the look of armor ", want, "");
            return;
        }
        logf_(OPENRAC_LOG_INFO, "wearing the look of armor ", want, "");
    }
    if (!scene) g_under = want;
    g_scene_merged = 0;
    e = entry_of(want, g_style);
    c = colour_of(e);
    hm = g_helmet != 0xFF ? g_helmet : default_menu(e, c); /* none chosen: the look's own */
    h = helmet_for(e, hm, c);
    bare = look_bare(e);
    if (g_imports_ready) {
        int foot = foot_item_chosen(), pieces = (foot && !g_feet_hide) || (bare && !foot);
        g_feet_armor = pieces ? (game_armor() == 4 ? 3 : 0) : 4;
    } else
        g_feet_armor = 0;
    none = g_feet_armor ? g_feet_armor == 4 : game_armor() == 4; /* no foot pieces, and the game makes no helmet */
    draw = look_with(e, h, c, &k, 0); /* its own helmet, or none for a look without one; a helmet apart's look under it */
    /* the game's helmet piece: kept under armor 4 when a helmet goes on it (approach_speed), else gone with them */
    keep = apart_ready() && hm != 0xFF && (k >= 0 || h == 0) &&
           (g_level < 0 || (level_fn(L_PLACE[D - DISCS]) && level_fn(L_SPAWN[D - DISCS]))); /* no code: as it was */
    gone = none && !keep;
    if (k >= 0 && gone) draw = draw_of(e, NONE_AT, c), k = -1; /* no piece to draw it on */
    g_helmet_hide = -1;
    g_world_piece = 1290;
    g_piece_wanted = keep && g_feet_armor == 4;
    if (hm != 0xFF && g_imports_ready) {
        if (k >= 0) {
            g_helmet_hide = 0, g_world_piece = 6000 + g_helmet_slot[k]; /* drawn as the game's helmet piece */
        } else {
            if (h == 0 && !gone) draw = draw_of(e, NONE_AT, c); /* the Commando Helmet: the game's own */
            g_helmet_hide = h != 0 || gone; /* none, the look's own, or the game's helmet gone: the game's hidden */
        }
        fk = k >= 0 ? k : h == 0 && !gone ? 0 : -1; /* a helmet on the game's piece: the flight's class needs it */
    }
    if (none && bare) { /* no foot pieces on a bare look: the twin with his regular boots on */
        int twin = boot_twin(draw);
        if (twin) draw = twin;
    }
    if (draw > 8 && !g_draw_ready) draw = want; /* the look limit stays: only the game's looks */
    if (draw > 8) worn_family(e, draw);
    keep_items();
    g_play_draw = draw, g_play_fk = fk;
    if (fk >= 0 && g_draw_ready) { /* the flight's class kept as the look worn with its helmet (flight.h) */
        int r = flight_prepare(draw, fk);
        if (flight && r >= 0) {
            if (r == 1) level_reread(); /* the flight's world read again with it */
            g_flight_on = 1;
            wr32(A_LOOK, (uint32_t)g_flight_slot);
            logf_(OPENRAC_LOG_INFO, "flight: Ratchet drawn as look ", draw, " with its helmet");
            return;
        }
    }
    if (scene && draw <= 8 && draw != g_under) { /* a game look not loaded: only if the level has no code of ours */
        if (g_level >= 0 || draw != want || !load_look_anywhere(want)) return;
        g_under = want;
        logf_(OPENRAC_LOG_INFO, "scene: wearing the look of armor ", want, " (this save's, the game's own loader)");
    }
    if ((int32_t)rd32(A_LOOK) != draw) {
        wr32(A_LOOK, (uint32_t)draw);
        logf_(OPENRAC_LOG_INFO, "drawing look ", draw, "");
    }
}

static void keep_look(void) {
    keep_look_as(0);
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
        if (now > g_last_owned && g_style) g_style = 0; /* the armor bought is worn */
        g_last_owned = now;
        g_pick = -1;
        g_protect = -1;
    }
}

/* The protections owned: the tiers up to the best owned. */
static const char* g_prot_names[PROG_MAX];
static int g_prot_vals[PROG_MAX]; /* an armor number, or PROTECT_PROG + p */
static int protect_list(void) {
    int n = 0, p;
    for (p = 0; p <= prog_best() && p < PROG_COUNT; p++)
        if (prog_there(p)) {
            g_prot_vals[n] = PROTECT_PROG + p;
            g_prot_names[n++] = prog_name(p);
        }
    return n;
}

static void customs_pad(uint8_t* report, int play);
static void customs_play(int press_sq);
static void customs_preview_before(void);
static void customs_preview_after(void);
static int saber_wanted(void); /* 3.5.0: saber.h */
static int saber_active(void);
#include "hud_paint.h" /* 3.8.0: from ship_icons.h, for icons.h too */
#include "stations.h"
#include "customs.h"
#include "aphelion.h"
#include "showroom.h"
#include "rewards.h"
#include "saber.h" /* 3.5.0 */
#include "scene_wrench.h" /* 3.9.0 */
#include "cosmetics_service.h" /* 3.7.0 */

/* --- the arena menu ------------------------------------------------------------------- */

static int controller_state(int oclass) {
    int n = list_mobys(), i;
    for (i = 0; i < n; i++)
        if (g_list[i].oclass == oclass && !(g_list[i].flags & OPENRAC_MOBY_DEAD)) return (int)g_list[i].state;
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

/* The overlay, in menus (the ship menu's wrench pictures) and in play (3.2.0: the pods' fades). */
static void msf_overlay(void* user, const openrac_overlay* o) {
    wrench_icon_draw(user, o);
    pods_overlay(o);
    pk_fit_overlay(o); /* 3.3.0: the picker's preview placed from the picture */
    saber_overlay(o);  /* 3.5.0: the lightsaber's trails */
}

/* --- each frame -------------------------------------------------------------------------- */

static void on_frame(void* user) {
    int level = level_now(), mode, i;
    (void)user;
    g_frame++;
    mi_guard(level); /* 3.8.0: the pictures painted with the menus' icons back once the vendor is gone */
    pk_guard(); /* 3.3.0: the picker's slot let go of when it isn't up */
    space_flames_after(); /* the tick's space flames done: the ship's moby as it was */
    space_torpedoes_tick(); /* the tick's new torpedoes (fired in the camera's update): from the Aphelion's wing guns */
    stations_beam_after(); /* the stations' beams drawn: their grow back */
    watch_clock();
    customs_watch();
    customs_shack();
    wrench_frame();
    aphelion_frame((int32_t)rd32(A_GAME_MODE)); /* the canopy, wings, cockpit, then the getting-in hold */
    showroom_frame();
    rewards_frame(level);
    saber_frame(level);
    scene_wrench_frame(level); /* 3.9.0: the scenes' wrench */
    if (level != g_level) {
        g_level = level;
        g_read_family = g_lean_family ? g_lean_family : (const look_entry*)1; /* as its classes.json was written */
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
        g_flight_on = 0, g_flight_seen = 0;
        g_level_fgen = g_flight_listed ? g_flight_gen : -1; /* 3.4.0: the flight class this level reads */
        if (g_arena) {
            g_scale_at = find_scale(g_arena);
            if (!in_ram(g_scale_at)) {
                g_scale_at = 0;
                WARN("arena panel scale not found: the prompt is placed for scale 1");
            }
        }
    }
    if (level < 0) { /* between levels, or a level without the mod's code (98, the ship's scenes): the helmet */
        static int32_t told = -1;
        int32_t map = (int32_t)rd32(A_MAP);
        /* the flight between planets (OpenRAC's levels 95-98): the executable's program in game mode 6 (as
         * OpenRAC's world_to_draw), A_MAP already the next level's; a save loads into it */
        int flight = g_api->loaded_level() < 0 && (int32_t)rd32(A_GAME_MODE) == 6;
        if (flight) { /* not the title (left from a flight) */
            openrac_play_status ps;
            ps.size = sizeof ps;
            if (g_api->play_status(&ps) != OPENRAC_HOOK_OK || ps.phase == OPENRAC_PLAY_FRONT_END) flight = 0;
        }
        if (flight && map != told) {
            told = map;
            logf_(OPENRAC_LOG_INFO, "flight to level ", map, ": the look worn as in play");
        }
        if (!flight) told = -1, g_flight_on = 0, g_flight_seen = 0;
        if (rd8(A_HERO_CHAR) == 0) {
            keep_items();
            /* its scene (a save loaded into it): the look as in play. Its cast is the scene's own list (Ratchet,
             * the ship and its parts: 00291758-g8.c), no helmet piece, as without the mod. */
            if (flight) keep_look_as(1);
        }
        return;
    }
    if (!g_damage_at && (g_damage_at = find_damage_table()) != 0)
        logf_(OPENRAC_LOG_INFO, "damage table found in this level (+", (int)(g_damage_at - (A_MAP & ~0xFFu)), ")");
    mode = (int32_t)rd32(A_GAME_MODE);
    if (mode == 5) customs_vendor();
    if (mode == 6) { /* loading, and a landing's scene: the game makes its helmet again, kept as chosen */
        if (rd8(A_HERO_CHAR) == 0) {
            scene_merge(); /* 3.4.0: the look with its helmet in one */
            keep_items();
        }
        return;
    }
    if (g_recheck && mode == 0) { /* a level or save loaded: its tiers */
        g_recheck = 0;
        if (!g_caught_up || pack_waiting()) catch_up();
        level_tiers(0);
    }
    if (mode == 0 && rd8(A_HERO_CHAR) == 0 && vendor_tiers_waiting()) armor_vendor_reached();

    if (mode == 5) pods_vendor_hide(); /* 3.2.2: the vendor the pod's menu makes by the camera, hidden */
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
#ifdef _WIN32
__declspec(dllimport) void* __stdcall GetModuleHandleW(const mf_char* name);
__declspec(dllimport) int __stdcall VirtualProtect(void* at, size_t size, unsigned long protect, unsigned long* old);
__declspec(dllimport) int __stdcall FlushInstructionCache(void* process, const void* at, size_t size);
__declspec(dllimport) void* __stdcall GetCurrentProcess(void);
#elif defined(LOOK_LIMIT_LIFTS)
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
#endif

#ifdef LOOK_LIMIT_LIFTS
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
#endif

/* 3.1.0: OpenRAC draws looks 9-1999 itself since 27 Dec 2026 (PR #1142, develop 962debaf; the interface still 1.43), on
 * every platform. Its table tells such a port apart: the change after it on develop (#1217, the ship paints) put
 * vendor_paint_color_set and vendor_row_add at 2000 and 2008 (openrac_api.lock), so a table of 2016 bytes or more is from
 * after #1142 on every 64-bit build (24 Dec's release: 1904). Then nothing is changed, and the search below (which finds
 * nothing in such a port) isn't run. */
#define PORT_LOOKS_SIZE 2016u
static void lift_look_limit(void) {
    if (g_api->size >= PORT_LOOKS_SIZE) {
        g_limit_lifted = 1;
        LOG("look limit: OpenRAC draws looks 9-1999 itself (nothing changed)");
        return;
    }
#ifdef LOOK_LIMIT_LIFTS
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
 * OpenRAC reads a mod's assets/level_NN/classes.json when a level loads. Import Looks keeps each imported
 * class once in imports/; the mod writes each level's classes.json at start. From 2.4.0 (catalogue
 * layout|2) a classes.json names each mesh where it is, in imports/ (a path outside the level's and the mods'
 * folders is read as it is), and only the meshes wearing the ship's own paint picture are hard-linked into the
 * levels' folders; before, every file was, in all 31. A level with a Cosmetics Station lists every look, so
 * Style and Helmet switch with no reload (keep_look); the others list the look worn (lean_level).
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

/* The look family a lean level's classes.json lists (2.4.0): a level without a Cosmetics Station (the Ship Shack,
 * the flights between planets, space and the arenas) reads only the look worn, in every helmet (or form under a
 * helmet apart), colour and boots of it, and the game's own looks 1-4: Ratchet's look changes only at a station or a vendor. A level with a
 * station reads every look. 0: not known yet (every look). */
static int lean_level(int level) { return g_imports_ready && !station_level(level); }
static int in_family_slot(const look_entry* e, int slot) {
    int h, v;
    if (slot == e->slot) return 1;
    for (h = 0; h <= NONE_AT; h++)
        if (e->combo[h] == slot) return 1;
    for (v = 0; v < MAX_COLOURS; v++) /* under helmets apart (layout 3) */
        if ((e->bare[v] && e->bare[v] == slot) || (e->body[v] && e->body[v] == slot)) return 1;
    for (v = 1; v < e->colours && v < MAX_COLOURS; v++) {
        if (e->cwhole[v] == slot) return 1;
        for (h = 0; h <= NONE_AT; h++)
            if (e->ccombo[v][h] == slot) return 1;
    }
    return 0;
}
/* Whether a level's classes.json written with family `e` lists class c: a lean level the family's (every look for
 * e = 0 or 1), a station level every look; a look made with a moving helmet only the family's (none unknown). */
static int in_family(const look_entry* e, int c);
static int level_lists(const look_entry* e, int lean, int c) {
    int known = e != 0 && e != (const look_entry*)1;
    if (heavy_class(c)) return known && in_family(e, c);
    return !lean || in_family(e, c);
}
static int level_has(int c) { return level_lists(g_read_family, lean_level(g_level), c); }
/* Whether a lean level read with family `e` has class c (1 for every look: e = 0 or 1). */
static int in_family(const look_entry* e, int c) {
    int k;
    if (e == 0 || e == (const look_entry*)1 || (c >= 6001 && c <= 6004) || is_piece_class(c)) return 1; /* helmets: all */
    if (in_family_slot(e, c - 6000)) return 1;
    for (k = 0; k < g_boot_count; k++)
        if (g_boot_to[k] == c && in_family_slot(e, g_boot_from[k] - 6000)) return 1;
    return 0;
}

/* classes.json of a level: the imports' classes (a lean level's: the look worn's, lean_level). */
static int classes_json(char* out, int max, int shack, const look_entry* family, int lean, int flight) {
    static const char* const tail = "\", \"scale\": 0.1458333283662796}";
    int n = str_cat(out, 0, max, "{\"moby\": {");
    int k, first = 1;
    char d[8];
    (void)flight; /* 3.4.0: every level's (its scenes' Ratchet too, keep_look_as) */
    if (g_flight_listed && g_flight_slot && g_imports_ready && g_layout >= 4 && g_root_json_len) {
        int c = 6000 + g_flight_slot; /* the flight's Ratchet: the look worn with its helmet (flight.h) */
        d[0] = (char)('0' + c / 1000), d[1] = (char)('0' + c / 100 % 10), d[2] = (char)('0' + c / 10 % 10);
        d[3] = (char)('0' + c % 10), d[4] = 0;
        n = str_cat(out, n, max, "\"");
        n = str_cat(out, n, max, d);
        n = str_cat(out, n, max, "\": {\"mesh\": \"");
        n = str_cat(out, n, max, g_root_json);
        n = str_cat(out, n, max, FLIGHT_FILE);
        n = str_cat(out, n, max, tail);
        first = 0;
    }
    for (k = 0; k < g_class_count && g_imports_ready; k++) {
        if (!level_lists(family, lean, g_classes[k])) continue;
        d[0] = (char)('0' + g_classes[k] / 1000), d[1] = (char)('0' + g_classes[k] / 100 % 10);
        d[2] = (char)('0' + g_classes[k] / 10 % 10), d[3] = (char)('0' + g_classes[k] % 10), d[4] = 0;
        n = str_cat(out, n, max, first ? "\"" : ", \"");
        n = str_cat(out, n, max, d);
        n = str_cat(out, n, max, "\": {\"mesh\": \"");
        n = put_mesh(out, n, max, g_classes[k]);
        n = str_cat(out, n, max, tail);
        first = 0;
    }
    n = paint_classes_json(out, n, max, first, shack);
    return str_cat(out, n, max, "}}\n");
}

/* Levels' classes.json (the imports', the ship paint worn): every level's, or with `lean_only` only the lean
 * levels' (the look worn changed). Returns how many could not be written. */
static int write_classes(int lean_only) {
    static char full[2097152], lean[1048576];
    char dst[128];
    int l, fails = 0, full_size = -1, lean_size = -1, flight_size = -1, size;
    for (l = 0; l < ALT_LEVEL_COUNT; l++) {
        int level = num(ALT_LEVELS[l]), is_shack = level == 24, is_lean = lean_level(level);
        const char* json;
        if (lean_only && !is_lean) continue;
        if (is_shack) { /* its own: every ship paint copy; parked there too (2.14.2) */
            static char shack[1048576 + 524288];
            g_json_bare = 1;
            size = classes_json(shack, sizeof shack, 1, g_lean_family, is_lean, 0), json = shack;
            g_json_bare = 0;
        } else if (level >= 95) { /* the flights between planets: the flight's own class too (flight.h) */
            static char flight[1048576];
            g_json_open = 1;
            if (flight_size < 0) flight_size = classes_json(flight, sizeof flight, 0, g_lean_family, is_lean, 1);
            g_json_open = 0;
            size = flight_size, json = flight;
        } else if (flown_level(level)) { /* space combat: flown too (2.13.15; Wupash 2.14.2); Aranos 1, where she is only
                                           * seen flying (2.13.25) */
            static char combat[1048576];
            g_json_open = 1;
            size = classes_json(combat, sizeof combat, 0, g_lean_family, is_lean, 0), json = combat;
            g_json_open = 0;
        } else if (is_lean) { /* where she parks: her wings on the wing parts (2.14.2) */
            g_json_bare = 1;
            if (lean_size < 0) lean_size = classes_json(lean, sizeof lean, 0, g_lean_family, 1, 0);
            g_json_bare = 0;
            size = lean_size, json = lean;
        } else {
            g_json_bare = 1;
            if (full_size < 0) full_size = classes_json(full, sizeof full, 0, g_lean_family, 0, 0);
            g_json_bare = 0;
            size = full_size, json = full;
        }
        level_path(dst, ALT_LEVELS[l], "classes.json");
        if (!mf_write(dst, json, (size_t)size)) fails++;
    }
    return fails;
}
static int write_level_classes(void) { return write_classes(0); }

/* In play as Ratchet, the look worn (keep_look): a new one goes into the lean levels' classes.json; in a lean level
 * read without it, the level's models are read again (level_reread: a moment's pause, once). */
static void level_reread(void);
static void worn_family(const look_entry* e, int draw) {
    if (!g_imports_ready || !e) return;
    if (e != g_lean_family) {
        g_lean_family = e;
        /* every level's when looks made with a moving helmet are listed by the look worn (station levels too) */
        if (write_classes(!g_heavy_n)) WARN("classes.json: a level's could not be written");
    }
    if (!level_lists(g_read_family, lean_level(g_level), 6000 + draw)) {
        g_read_family = e;
        level_reread();
    }
}

/* A save's choices known (watch_clock, before its first level reads its models): the look it wears is the family
 * every level's classes.json lists the looks made with a moving helmet of, so that level reads them at once. */
static void worn_early(void) {
    const look_entry* e;
    int want;
    if (!g_heavy_n || !g_imports_ready || !g_draw_ready || skin_on()) return;
    want = g_pick >= 0 ? g_pick : owned();
    if (tier_of(want) < 0 || !(e = entry_of(want, g_style)) || e == g_lean_family) return;
    g_lean_family = e;
    if (write_classes(0)) WARN("classes.json: a level's could not be written");
}

/* Puts the imports' files (hard links to imports/) in every level's folder where missing, and each
 * level's classes.json; removes earlier versions' files. Sets g_draw_ready and g_imports_ready. */
static void alt_install(void) {
    char dir[128], dst[128], src[128];
    int l, k, fails = 0, linked = 0, import_fails = 0, old = 0, have, silver_fails = 0;
    if (!g_files_ok) return;
    have = read_catalogue();
    g_imports_ready = have && g_limit_lifted; /* the looks; the ship paints need no look limit */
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
        level_path(dst, ALT_LEVELS[l], "textures/ship_paint_17.png"); /* Showroom Silver (showroom.h), always */
        if (!mf_exists(dst) && !mf_link("assets/showroom_silver.png", dst)) silver_fails++;
        for (k = 0; k < g_file_count && (g_imports_ready || g_paint_count || g_matte_n); k++) {
            if (!g_file_level[k] && g_layout >= 2 && g_root_json_len) continue; /* named where it is */
            level_path(dst, ALT_LEVELS[l], g_files[k]);
            if (mf_exists(dst)) continue;
            str_cat(src, str_cat(src, 0, sizeof src, "imports/"), sizeof src, g_files[k]);
            if (mf_link(src, dst)) linked++;
            else import_fails++;
        }
    }
    if (import_fails) g_imports_ready = 0, g_paint_count = 0, g_matte_n = 0;
    flight_known();
    fails = write_level_classes();
    g_json_known = 1; /* the game's paint until a save says otherwise */
    g_draw_ready = fails == 0 && g_limit_lifted;
    if (old) logf_(OPENRAC_LOG_INFO, "removed ", old, " files of earlier versions from the levels' folders");
    if (silver_fails) logf_(OPENRAC_LOG_WARN, "Showroom Silver: ", silver_fails, " levels could not have its picture");
    if (!g_limit_lifted) WARN("Style is off: OpenRAC's look limit could not be lifted here");
    if (linked) logf_(OPENRAC_LOG_INFO, "imports: ", linked, " files linked into the levels");
    if (import_fails) logf_(OPENRAC_LOG_WARN, "imports: ", import_fails, " files could not be placed: imports are off");
    if (fails) logf_(OPENRAC_LOG_WARN, "classes.json: ", fails, " levels could not be written: Style is off");
    if (mf_exists(WORKSPACE "/README.txt")) mf_delete(WORKSPACE "/README.txt");
    if (mf_exists(WORKSPACE)) mf_rmdir(WORKSPACE);
}


/* --- loading ----------------------------------------------------------------------------- */

/* 3.6.0 (the user's): the first setting, Run Model Swap Framework Installer, a switch (the launcher has no button):
 * on at the start, or flipped on while the game runs (on_settings, about a second later), it opens the installer and
 * turns itself back off. */
#if defined(__ANDROID__)
#define PLATFORM_LOG_INSTALLER() ((void)0)
#else
#define PLATFORM_LOG_INSTALLER() WARN("the installer's launcher couldn't be placed at the top of the mod's folder")
#endif
static int run_installer_asked(void) {
    if (!g_api->setting_bool || !g_api->setting_bool(g_mod, "run_installer")) return 0;
    if (g_api->setting_set_bool) g_api->setting_set_bool(g_mod, "run_installer", 0);
    return 1;
}
static void installer_open(const char* why) {
#ifdef __ANDROID__
    logf_(OPENRAC_LOG_WARN, "the installer runs on a computer, not here: ", -9999, why);
#else
    if (mf_open_installer(" --from-game")) logf_(OPENRAC_LOG_INFO, "the installer opened: ", -9999, why);
    else logf_(OPENRAC_LOG_WARN, "the installer couldn't be opened: ", -9999, why);
#endif
}
static void settings_changed(void* user) {
    (void)user;
    if (g_files_ok && run_installer_asked()) installer_open("asked for (Run Model Swap Framework Installer)");
}

OPENRAC_MOD_EXPORT int openrac_mod_load(const openrac_api* api, openrac_mod* mod) {
    g_api = api;
    g_mod = mod;
    if (api->api_major != 1 || api->api_minor < 43) {
        api->fail(mod, "needs a newer OpenRAC (mod interface 1.43, 22 Dec 2026 or later)");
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
    if (OPENRAC_RAC2_HOOK(api, mod, Text_ById, text_by_id, &g_text_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, Hero_TakeDamage, take_damage, &g_damage_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, Hero_Update, approach_speed, &g_speed_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, ArmorVendor_BuildList, build_list, &g_build_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, ArmorVendor_Buy, armor_buy, &g_buy_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, Vendor_Preview, vendor_preview, &g_preview_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, ShipVendor_Buy, ship_buy, &g_ship_buy_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, Save_NewGame, new_game, &g_new_game_original) != OPENRAC_HOOK_OK ||
        OPENRAC_RAC2_HOOK(api, mod, Moby_GetHitMessage, get_hit, &g_get_hit_original) != OPENRAC_HOOK_OK) {
        api->fail(mod, "a hook point it needs is missing (update OpenRAC)");
        return 1;
    }
    g_pk_hooked = OPENRAC_RAC2_HOOK(api, mod, Menu_Extras, menu_extras, &g_extras_original) == OPENRAC_HOOK_OK;
    if (!g_pk_hooked) WARN("no Menu_Extras hook point: the Cosmetics Stations show the vendor's own screen");
    {
        static const char* const NAMED[3] = {"func_00288FB8", "func_002899F8", "func_002898E8"};
        g_text_named = (openrac_rac2_Text_ById)api->function("Text_ById");
        if (!g_text_named) g_text_named = (openrac_rac2_Text_ById)api->function(NAMED[D - DISCS]);
        if (!g_text_named) WARN("no text slots: the mod's own texts left out");
    }
    api->log(mod, OPENRAC_LOG_INFO, VERSION_LINE);
    api->log(mod, OPENRAC_LOG_INFO, D->name);
    api->on_frame(mod, on_frame, 0);
    api->on_pad(mod, pad, 0);
    if (api->on_mods_loaded) api->on_mods_loaded(mod, mods_loaded, 0); /* 3.4.0: Carbonox scaling's partners */
    if (api->on_overlay_phases(mod, msf_overlay, 0, OPENRAC_OVERLAY_MENU | OPENRAC_OVERLAY_PLAYING) != OPENRAC_HOOK_OK)
        WARN("no overlay: the ship menu shows no wrench pictures, the pods' camera path no fades");
    lift_look_limit();
    g_files_ok = mf_init();
    g_root_json_len = g_files_ok ? mf_root_json(g_root_json, sizeof g_root_json) : 0;
    read_install_settings();
    pods_init(g_pod_wanted && g_files_ok);
    book_init();
    state_from(0);
    if (!g_files_ok) {
        api->log(mod, OPENRAC_LOG_WARN, "the mod's folder was not found: Style is off");
    } else {
        api->log(mod, OPENRAC_LOG_INFO, PLATFORM_NAME ": the mod's folder found");
        alt_install();
        if (g_layout == 3)
            WARN("imports made by MSF 2.5.0: run the Model Swap Framework Installer again for the helmets (only the Commando Helmet and the "
                 "looks' own until then)");
        else if (g_layout >= 4 && g_helmet_count)
            api->log(mod, apart_ready() ? OPENRAC_LOG_INFO : OPENRAC_LOG_WARN,
                     apart_ready() ? "helmets drawn as the game's helmet piece"
                                   : "helmets need OpenRAC's hero update hook: only the Commando Helmet and the "
                                     "looks' own");
        customs_load();
        icons_read(); /* 3.8.0 */
        /* The installer runs OpenRAC's own Python: the OpenRAC folder running this game is noted for it. */
        mf_note_openrac(MF_TOOL_DIR "/openrac-path.txt");
        /* 3.6.0: its launchers at the top of the mod's folder (a release carries only the manifest, the library, the
         * assets and README/LICENSE: they are placed from assets/Installer) */
        if (!mf_place_installer()) PLATFORM_LOG_INSTALLER();
        /* No imports yet, or the player asked for it (Run Model Swap Framework Installer, the first setting): the
         * installer opens on its own; its last words ask the player to restart the game. */
        {
            int asked = run_installer_asked(); /* turned back off in any case */
            if (asked || !mf_exists("imports/catalogue.txt"))
                installer_open(asked ? "asked for (Run Model Swap Framework Installer)" : "no imports yet");
        }
    }
    if (api->on_settings) api->on_settings(mod, settings_changed, 0); /* 3.6.0: the switch flipped while the game runs */
    /* 3.7.0 (the user's): the Cosmetics Station service, for mods that draw the picker themselves (include/msf_cosmetics.h) */
    if (api->service_provide && api->service_provide(mod, MSF_COSMETICS_SERVICE, MSF_COSMETICS_VERSION, &g_svc, sizeof g_svc) != OPENRAC_OK)
        g_api->log(mod, OPENRAC_LOG_WARN, "the Cosmetics Station service couldn't be offered");
    return 0;
}

OPENRAC_MOD_EXPORT void openrac_mod_unload(void) {
    if (g_api && g_pk_swap_t) pk_art_swap(0); /* the vendor's own pictures back (3.4.2) */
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
