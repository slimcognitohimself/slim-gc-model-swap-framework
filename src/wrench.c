/* Model Swap Framework: the wrench (from Wrench Swap 0.2.1, by Slim Cognito).
 *
 * The "Omniwrench" setting switches between the wrenches you have found: 8000 (the start), 10000
 * (Tabora) and 12000 (Aranos Prison).
 *
 * A swap does what the game does when it gives you a new wrench (rac2-decomp: Tabora's
 * L08_003F6E18 and the prison's L14_003F4F98):
 *   menu_seek_chain_entry(10, n)        the wrench (item slot 10) to version n of its chain
 *   gfx_run_screen_update_steps(v)      its look: on Tabora and in the prison, the game's own
 * and elsewhere the same three steps that function takes:
 *   LoadPackSingleTexture(v)            the version's texture to VRAM, its model to the buffer
 *   gfx_send_gs_register_packet(v)      the texture registers (sets g_current_weapon_channel)
 *   load_copy_header_relocate_pointers  the hero class's header pointed at the new model
 * In challenge mode the chain's versions are 3 to 5 (Tabora gives 4, the prison 5), and all three
 * are offered from the start. A level load in challenge mode brings back the base wrench's model
 * (the record stays), so the one picked is remembered (with the save) and put back at the start
 * of each level.
 *
 * Wrench Cheat (chosen in Import Looks): a normal game is handled like challenge mode,
 * with the normal three wrenches: all offered from the start, the pick remembered and put back at
 * each level start. The cheat never counts as finding a wrench, so turned off, the mod is back to
 * the wrenches really found (a cheat pick above them goes back to the best one found).
 */
#include <stddef.h>
#include <stdint.h>

#ifndef OPENRAC_MOD_TARGET_MINOR /* the build sets it from the manifest's "api" */
#define OPENRAC_MOD_TARGET_MINOR 16
#endif
#include "openrac/openrac_mod.h"
#include "addrs.h"
#include "wrench.h"

/* The disc's addresses: its fixed ones (the same in every level program) and its tables of
 * per-level functions (addrs.h). PAL's were found by matching its code against NTSC-U's; v2.00's
 * are rac2-decomp's (usa-v2, us2). Each was checked against OpenRAC's own build for its disc. */
typedef struct disc_addrs {
    const char* key;          /* OpenRAC's disc id */
    uint32_t map;             /* s32 current level */
    uint32_t game_mode;       /* s32: 0 play, 2 scene, 3 pause, 6 loading (g_current_game_mode) */
    uint32_t hero_char;       /* u8: 0 Ratchet, 1 Clank */
    uint32_t hero_moby;       /* u32: the moby the player controls */
    uint32_t wrench_record;   /* u8: g_item_slot_to_record[10] */
    uint32_t challenge;       /* u8: set in challenge mode (flag_is_byte_set) */
    uint32_t weapon_channel;  /* s32: the wrench look loaded now */
    uint32_t weapon_table;    /* g_weaponTable (executable): rows of 0xE0, damage f32 at +0x70 / +0x74 */
    uint32_t planets;         /* u8 a level: on the ship's map (Planet_Unlock) */
    const uint32_t *seek, *loadpack, *gspacket, *refresh;
} disc_addrs;

static const disc_addrs DISC_NTSC = {
    "ntsc", 0x1A79F0u, 0x1A8BB0u, 0x18C0D4u, 0x18C0B0u, 0x139572u, 0x1A7A0Au, 0x1A72C0u, 0x1A7BC8u,
    0x239BA0u, ADDR_SEEK_NTSC, ADDR_LOADPACK_NTSC, ADDR_GSPACKET_NTSC, ADDR_REFRESH_NTSC};
static const disc_addrs DISC_PAL = {
    "pal", 0x1A7A78u, 0x1A8C60u, 0x18C154u, 0x18C130u, 0x1395F2u, 0x1A7A92u, 0x1A7340u, 0x1A7C50u,
    0x239BA0u, ADDR_SEEK_PAL, ADDR_LOADPACK_PAL, ADDR_GSPACKET_PAL, ADDR_REFRESH_PAL};
static const disc_addrs DISC_NTSC2 = {
    "ntsc2", 0x1A79F8u, 0x1A8BB0u, 0x18C0D4u, 0x18C0B0u, 0x139572u, 0x1A7A12u, 0x1A72C0u, 0x1A7BD0u,
    0x239B20u, ADDR_SEEK_NTSC2, ADDR_LOADPACK_NTSC2, ADDR_GSPACKET_NTSC2, ADDR_REFRESH_NTSC2};
static const disc_addrs* g_disc = &DISC_NTSC;

#define A_MAP            (g_disc->map)
/* g_current_game_mode where the level loaded now keeps it (a level program moves its globals: Oozla's
 * isn't where most levels keep it). */
#define A_GAME_MODE (game_mode_at())
static const openrac_api* g_api;
static uint32_t game_mode_at(void) { /* the moved word when it holds a mode, else 2.0.2's (right on most levels) */
    uint32_t a = g_api->relocate_data(g_disc->game_mode), old = g_disc == &DISC_PAL ? 0x1A8F80u : 0x1A8F00u;
    return a && *(volatile uint32_t*)(g_api->memory + a) <= 16u ? a : old;
}
#define A_HERO_CHAR      (g_disc->hero_char)
#define A_HERO_MOBY      (g_disc->hero_moby)
#define A_WRENCH_RECORD  (g_disc->wrench_record)
#define A_CHALLENGE      (g_disc->challenge)
#define A_WEAPON_CHANNEL (g_disc->weapon_channel)
#define A_PLANETS        (g_disc->planets)
#define ADDR_SEEK        (g_disc->seek)
#define ADDR_LOADPACK    (g_disc->loadpack)
#define ADDR_GSPACKET    (g_disc->gspacket)
#define ADDR_REFRESH     (g_disc->refresh)

#define HERO_CLASS 0x47           /* g_class_slot_indices[0x47]: the class whose header is relocated */
#define MAX_CHAIN 8

static openrac_mod* g_mod;
static void (*g_save)(void);

static int g_rec_of_pos[MAX_CHAIN]; /* record index of each chain position, -1 unknown */
static int g_chain_len;             /* positions known (0: not probed yet) */
static int g_highest[2];            /* highest version unlocked: [0] normal, [1] challenge (0..2) */
static int g_pending = -1;          /* version asked for in the menu, not applied yet */
static int g_last_level = -2;
static int g_chosen[2] = {-1, -1};  /* picked in the menu, put back each level: [0] normal (Wrench
                                     * Cheat), [1] challenge; -1 none */
static int g_cheat;                 /* this save's Wrench Cheat */
static int g_restored_level = -2;   /* challenge mode: level whose start the pick was put back in */
static int g_restore_tries;         /* frames left to try putting it back this level */
static int g_restore_wait;          /* frames to wait in play before trying */
static int g_restore_backoff;       /* frames to wait after a failed try */
static int g_restore_forced;        /* the pick has been put back once this level */

/* Damage: the wrench hits with g_weaponTable[its row] +0x70 (+0x74 in one swing; wrench_update), its
 * row being the wrench's record. The Damage setting puts version d's two values into the held
 * version's row (the level's own copy of the table, found with relocate_data), keeping every row's
 * own values to put back. */
static int g_damage = -1;           /* the version whose damage the wrench deals; -1 the held one's */
static int g_damage_pending = -2;   /* chosen in the menu, applied when play resumes */
static int g_dmg_level = -2;        /* level whose rows are kept below */
static uint32_t g_dmg_keep[MAX_CHAIN][2];
static int g_dmg_row_written = -1;  /* the row holding another version's damage now */

#define RESTORE_WAIT 10   /* frames in play before putting the pick back */
#define RESTORE_TRIES 300 /* then watched for this many frames in play (5 s) */


/* --- small helpers ------------------------------------------------------------------- */

static uint8_t rd8(uint32_t a) { return *(volatile uint8_t*)(g_api->memory + a); }
static uint16_t rd16(uint32_t a) { return *(volatile uint16_t*)(g_api->memory + a); }
static uint32_t rd32(uint32_t a) { return *(volatile uint32_t*)(g_api->memory + a); }
static void wr8(uint32_t a, uint8_t v) { *(volatile uint8_t*)(g_api->memory + a) = v; }
static void wr32(uint32_t a, uint32_t v) { *(volatile uint32_t*)(g_api->memory + a) = v; }

static int in_ram(uint32_t a) { return a >= 0x100000u && a < 0x2000000u; }

static void logf_(int level, const char* a, int n, const char* b) {
    char buf[160];
    int i = 0;
    for (; a && *a && i < 120; a++) buf[i++] = *a;
    if (n != -9999) {
        char d[12];
        int k = 0, neg = n < 0;
        unsigned u = neg ? (unsigned)(-n) : (unsigned)n;
        do { d[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 11);
        if (neg) buf[i++] = '-';
        while (k) buf[i++] = d[--k];
    }
    for (; b && *b && i < 158; b++) buf[i++] = *b;
    buf[i] = 0;
    g_api->log(g_mod, level, buf);
}
#define LOG(s) logf_(OPENRAC_LOG_INFO, (s), -9999, 0)
#define WARN(s) logf_(OPENRAC_LOG_WARN, (s), -9999, 0)

/* The level whose program is loaded and playing: -1 while loading or outside a level. */
static int level_now(void) {
    int32_t l = (int32_t)rd32(A_MAP);
    if (l < 0 || l >= LEVEL_COUNT || g_api->loaded_level() != l) return -1;
    return l;
}

static int challenge(void) { return rd8(A_CHALLENGE) != 0; }
static int base_pos(void) { return challenge() ? 3 : 0; }

typedef int (*seek_fn)(int slot, int n);
typedef void (*int_fn)(int value);

static void* game_fn(const uint32_t* table, int level) {
    if (level < 0 || level >= LEVEL_COUNT || table[level] == 0) return 0;
    return g_api->function_at(table[level]);
}

/* --- the wrench's chain ---------------------------------------------------------------- */

/* Learns the record of each position by asking the game (menu_seek_chain_entry) and putting
 * the wrench back. Only the record byte changes, and it is restored before the game runs. */
static int probe_chain(int level) {
    seek_fn seek = (seek_fn)game_fn(ADDR_SEEK, level);
    uint8_t keep;
    int n;
    if (!seek) return 0;
    keep = rd8(A_WRENCH_RECORD);
    for (n = 0; n < MAX_CHAIN; n++) g_rec_of_pos[n] = -1;
    g_chain_len = 0;
    for (n = 0; n < MAX_CHAIN; n++) {
        if (!seek(10, n)) break;
        g_rec_of_pos[n] = rd8(A_WRENCH_RECORD);
        g_chain_len = n + 1;
    }
    wr8(A_WRENCH_RECORD, keep);
    logf_(OPENRAC_LOG_INFO, "wrench chain has ", g_chain_len, " versions");
    return g_chain_len > 0;
}

static int current_pos(void) {
    int r = rd8(A_WRENCH_RECORD), n;
    for (n = 0; n < g_chain_len; n++)
        if (g_rec_of_pos[n] == r) return n;
    return -1;
}

/* Save data (in the framework's): highest normal, highest challenge, challenge pick, normal cheat
 * pick (a pick 0xFF: none). */
static uint8_t pick_byte(int v) { return (uint8_t)(v >= 0 ? v : 0xFF); }

static void save_progress(void) {
    if (g_save) g_save();
}

void wrench_save_bytes(uint8_t out[WRENCH_SAVE_BYTES]) {
    out[0] = (uint8_t)g_highest[0];
    out[1] = (uint8_t)g_highest[1];
    out[2] = pick_byte(g_chosen[1]);
    out[3] = pick_byte(g_chosen[0]);
    out[4] = pick_byte(g_damage);
}

void wrench_load_bytes(const uint8_t* in, int have) {
    g_highest[0] = g_highest[1] = 0;
    g_pending = -1;
    g_chosen[0] = g_chosen[1] = -1;
    g_restored_level = -2;
    g_damage = -1;
    g_damage_pending = -2;
    if (have) {
        g_highest[0] = in[0] <= 2 ? in[0] : 2;
        g_highest[1] = in[1] <= 2 ? in[1] : 2;
        if (in[2] <= 2) g_chosen[1] = in[2];
        if (in[3] <= 2) g_chosen[0] = in[3];
        if (have > 1 && in[4] <= 2) g_damage = in[4];
        logf_(OPENRAC_LOG_INFO, "wrench save data: normal pick ", g_chosen[0], "");
        logf_(OPENRAC_LOG_INFO, "wrench save data: challenge pick ", g_chosen[1], "");
    } else {
        LOG("wrench save data: none");
    }
}

/* Planets on the ship's map (Planet_Unlock's bytes, one a level). */
#define LEVEL_DOBBO 9
#define LEVEL_GORN 15

static void unlock(int mode, int v) {
    if (v <= g_highest[mode]) return;
    g_highest[mode] = v;
    save_progress();
    if (mode) LOG("challenge mode: all three challenge wrenches available");
    else logf_(OPENRAC_LOG_INFO, "unlocked Omniwrench ", v == 1 ? 10000 : 12000, "");
}

/* What the menu offers now: Wrench Cheat gives a normal game all three. */
int wrench_available(void) {
    if (challenge()) return g_highest[1];
    return g_cheat ? 2 : g_highest[0];
}

/* What counts as unlocked, checked every tick. In challenge mode, all three of its wrenches
 * from the start. In a normal game: the wrench the game holds, and the story so far: Dobbo on
 * the map means Tabora's 10000 was found, Gorn the prison's 12000. */
static void track_unlocks(void) {
    int pos, b;
    if (challenge()) {
        unlock(1, 2);
        return;
    }
    pos = current_pos();
    b = base_pos();
    /* The wrench held counts as found, unless Wrench Cheat is on or put it there. */
    if (!g_cheat && g_chosen[0] < 0 && pos >= 0 && pos - b >= 0 && pos - b <= 2) unlock(0, pos - b);
    if (rd8(A_PLANETS + LEVEL_GORN)) unlock(0, 2);
    else if (rd8(A_PLANETS + LEVEL_DOBBO)) unlock(0, 1);
}

/* --- the look -------------------------------------------------------------------------- */

/* The hero class's header (the `dest` of load_copy_header_relocate_pointers): the class
 * pointer (+0x24) of the class-0x47 moby, which the level loader relocated. */
static uint32_t find_hero_class(void) {
    uint32_t hero = rd32(A_HERO_MOBY), p;
    int i;
    if (!in_ram(hero)) return 0;
    if (rd16(hero + 0xAA) == HERO_CLASS && in_ram(rd32(hero + 0x24))) return rd32(hero + 0x24);
    for (i = 1; i < 2048; i++) { /* the moby array around the hero's, 0x100 bytes a moby */
        p = hero - (uint32_t)i * 0x100u;
        if (in_ram(p) && rd16(p + 0xAA) == HERO_CLASS && rd8(p + 0x20) < 0x80 && in_ram(rd32(p + 0x24)))
            return rd32(p + 0x24);
        p = hero + (uint32_t)i * 0x100u;
        if (in_ram(p) && rd16(p + 0xAA) == HERO_CLASS && rd8(p + 0x20) < 0x80 && in_ram(rd32(p + 0x24)))
            return rd32(p + 0x24);
    }
    return 0;
}

/* The buffer the header came from (`src`): dest+0 = src + src[4], dest+0x20 = src + src[8],
 * dest[4..7] = src[0..3]. Searched back from dest+0 until all three agree. */
static uint32_t find_model_buffer(uint32_t dest) {
    uint32_t d0 = rd32(dest), d20 = rd32(dest + 0x20), k, src;
    if (!in_ram(d0) || !in_ram(d20)) return 0;
    for (k = 0; k <= 0x200000u && k <= d0 - 0x100000u; k += 4) {
        src = d0 - k;
        if (rd32(src + 4) != k) continue;
        if (src + rd32(src + 8) != d20) continue;
        if (rd8(dest + 4) != rd8(src) || rd8(dest + 5) != rd8(src + 1) ||
            rd8(dest + 6) != rd8(src + 2) || rd8(dest + 7) != rd8(src + 3))
            continue;
        return src;
    }
    return 0;
}

static int refresh_look(int level, int v) {
    int_fn steps, loadpack, gspacket;
    uint32_t dest, src;

    /* Tabora and the prison have the game's own function for it. */
    steps = (int_fn)game_fn(ADDR_REFRESH, level);
    if (steps) {
        steps(v);
        return 1;
    }
    dest = find_hero_class();
    src = dest ? find_model_buffer(dest) : 0;
    loadpack = (int_fn)game_fn(ADDR_LOADPACK, level);
    gspacket = (int_fn)game_fn(ADDR_GSPACKET, level);
    if (!dest || !src || !loadpack || !gspacket) {
        logf_(OPENRAC_LOG_WARN, "could not refresh the wrench's look here (step ",
              !dest ? 1 : !src ? 2 : 3, "); it changes on the next level load");
        return 0;
    }
    loadpack(v);
    gspacket(v);
    /* load_copy_header_relocate_pointers(dest, src) */
    wr8(dest + 4, rd8(src + 0));
    wr8(dest + 5, rd8(src + 1));
    wr8(dest + 6, rd8(src + 2));
    wr8(dest + 7, rd8(src + 3));
    wr32(dest + 0x00, src + rd32(src + 4));
    wr32(dest + 0x20, src + rd32(src + 8));
    return 1;
}

/* --- swapping --------------------------------------------------------------------------- */

/* The wrench is version v with v's look loaded. */
static int holding(int v) {
    return current_pos() == base_pos() + v && (int32_t)rd32(A_WEAPON_CHANNEL) == v;
}

/* 1: holding version v with its look, 0: not (yet). `force` redoes it even when it looks done. */
static int apply_swap(int level, int v, int force) {
    seek_fn seek = (seek_fn)game_fn(ADDR_SEEK, level);
    int pos = base_pos() + v;
    if (!seek || pos >= g_chain_len) {
        WARN("cannot swap the wrench in this level");
        return 0;
    }
    if (!force && holding(v)) return 1;
    seek(10, pos);
    if (!refresh_look(level, v)) return 0;
    logf_(OPENRAC_LOG_INFO, "now holding the Omniwrench ", v == 0 ? 8000 : v == 1 ? 10000 : 12000, "");
    return 1;
}

/* Challenge mode (and a normal game with Wrench Cheat on): a level load keeps the wrench's record but loads the base wrench's model, so
 * the one picked in the menu is put back once a level, a few frames after play starts (Ratchet in
 * control): always once (the record alone can't tell), then whenever record or look stop matching
 * during a short watch. The rest of the level is left alone, so a wrench the game gives later
 * (Tabora, the prison) stays. */
static void restore_pick(int level) {
    int playing = (int32_t)rd32(A_GAME_MODE) == 0 && rd8(A_HERO_CHAR) == 0;
    int mode = challenge(), pick = g_chosen[mode];
    if (!mode && !g_cheat) {
        /* Wrench Cheat turned off: a cheat pick above what was found goes back to the best found. */
        if (g_chosen[0] >= 0 && playing) {
            int pos = current_pos();
            if (g_restore_backoff > 0) {
                g_restore_backoff--;
            } else if (pos < 0 || pos <= g_highest[0] || apply_swap(level, g_highest[0], 0)) {
                g_chosen[0] = -1;
                save_progress();
                LOG("Wrench Cheat off: back to the wrenches found");
            } else {
                g_restore_backoff = 60; /* couldn't swap here yet: try again in a second */
            }
        }
        return;
    }
    if (pick < 0) {
        /* No pick in the mod's data (a save written before the pick, or by an older version): the
         * game's own save still has the wrench held, so that one is kept. */
        int held = current_pos() - base_pos();
        if (held < 0 || held > 2 || held > wrench_available()) return;
        pick = g_chosen[mode] = held;
        save_progress();
        logf_(OPENRAC_LOG_INFO, "no pick saved: keeping the wrench held, version ", held, "");
    }
    if (pick > wrench_available()) return;
    if (level != g_restored_level) {
        g_restored_level = level;
        g_restore_wait = RESTORE_WAIT;
        g_restore_tries = RESTORE_TRIES;
        g_restore_backoff = 0;
        g_restore_forced = 0;
    }
    if (g_restore_tries <= 0 || !playing) return;
    if (g_restore_wait > 0) {
        g_restore_wait--;
        return;
    }
    /* Watched for the whole window, not just once, in case the game sets it a little late. */
    g_restore_tries--;
    if (g_restore_forced && holding(pick)) return;
    if (g_restore_backoff > 0) { /* after a failed try, wait before the next (keeps the log short) */
        g_restore_backoff--;
        return;
    }
    if (apply_swap(level, pick, 1)) {
        if (!g_restore_forced) LOG("put the picked wrench back after the level load");
        g_restore_forced = 1;
    } else
        g_restore_backoff = 60;
}

static uint32_t row_at(int row) {
    return (uint32_t)g_api->relocate_data(g_disc->weapon_table) + (uint32_t)row * 0xE0u;
}

static void apply_damage(int level) {
    int n, held = current_pos(), want, keep_row;
    if (level != g_dmg_level) { /* a new level's table: keep its own values */
        g_dmg_level = level;
        g_dmg_row_written = -1;
        for (n = 0; n < g_chain_len && n < MAX_CHAIN; n++) {
            if (g_rec_of_pos[n] < 0) continue;
            g_dmg_keep[n][0] = rd32(row_at(g_rec_of_pos[n]) + 0x70);
            g_dmg_keep[n][1] = rd32(row_at(g_rec_of_pos[n]) + 0x74);
        }
    }
    want = g_damage >= 0 && g_damage <= wrench_available() ? base_pos() + g_damage : -1;
    if (want >= g_chain_len || held < 0) want = -1;
    keep_row = want >= 0 && want != held ? held : -1;
    if (g_dmg_row_written >= 0 && g_dmg_row_written != keep_row) { /* put the old row back */
        wr32(row_at(g_rec_of_pos[g_dmg_row_written]) + 0x70, g_dmg_keep[g_dmg_row_written][0]);
        wr32(row_at(g_rec_of_pos[g_dmg_row_written]) + 0x74, g_dmg_keep[g_dmg_row_written][1]);
        g_dmg_row_written = -1;
    }
    if (keep_row >= 0) {
        wr32(row_at(g_rec_of_pos[held]) + 0x70, g_dmg_keep[want][0]);
        wr32(row_at(g_rec_of_pos[held]) + 0x74, g_dmg_keep[want][1]);
        g_dmg_row_written = held;
    }
}

void wrench_frame(void) {
    int level = level_now();
    if (level < 0 || (int32_t)rd32(A_GAME_MODE) == 6) {
        g_dmg_level = -2; /* the next level's table is fresh */
        g_restored_level = -2; /* a load: the next level start (even of the same level) counts */
        return;
    }
    if (g_chain_len == 0 && level != g_last_level) {
        g_last_level = level; /* one try a level */
        probe_chain(level);
    }
    if (g_chain_len == 0) return;
    track_unlocks();
    if (g_pending >= 0 && (int32_t)rd32(A_GAME_MODE) == 0 && rd8(A_HERO_CHAR) == 0) {
        int v = g_pending;
        g_pending = -1;
        if (v <= wrench_available()) {
            int mode = challenge();
            if ((mode || g_cheat) && v != g_chosen[mode]) {
                g_chosen[mode] = v; /* remembered even if this swap fails, so the next level gets it */
                save_progress();
            }
            apply_swap(level, v, 0);
        }
    }
    restore_pick(level);
    if (g_damage_pending != -2 && (int32_t)rd32(A_GAME_MODE) == 0) {
        g_damage = g_damage_pending;
        g_damage_pending = -2;
        save_progress();
        if (g_damage < 0) LOG("wrench damage: the held wrench's");
        else logf_(OPENRAC_LOG_INFO, "wrench damage: the Omniwrench ", g_damage == 0 ? 8000 : g_damage == 1 ? 10000 : 12000, "'s");
    }
    apply_damage(level);
}

int wrench_damage_shown(void) {
    int d = g_damage_pending != -2 ? g_damage_pending : g_damage;
    int hi = wrench_available();
    if (d < 0) d = wrench_shown();
    return d > hi ? hi : d;
}

void wrench_damage_choose(int v) {
    if (v < 0 || v > wrench_available()) return;
    /* the held (or picked) wrench's own damage is the default */
    g_damage_pending = v == wrench_shown() ? -1 : v;
}

/* --- the framework's calls --------------------------------------------------------------- */

int wrench_shown(void) {
    int v = g_pending >= 0 ? g_pending : current_pos() - base_pos();
    int hi = wrench_available();
    if (v < 0) v = 0;
    return v > hi ? hi : v;
}

void wrench_choose(int v) {
    if (v >= 0 && v <= wrench_available()) g_pending = v;
}

void wrench_set_cheat(int on) {
    if ((on != 0) != g_cheat) {
        g_cheat = on != 0;
        LOG(g_cheat ? "Wrench Cheat on" : "Wrench Cheat off");
    }
}

void wrench_init(const openrac_api* api, openrac_mod* mod, int disc, void (*save)(void)) {
    int n;
    g_api = api;
    g_mod = mod;
    g_save = save;
    g_disc = disc == 2 ? &DISC_PAL : disc == 1 ? &DISC_NTSC2 : &DISC_NTSC;
    for (n = 0; n < MAX_CHAIN; n++) g_rec_of_pos[n] = -1;
}
