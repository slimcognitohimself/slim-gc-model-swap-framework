/* wrench.h: the wrench (from Wrench Swap 0.2.1, by Slim Cognito; its own file until 2.14.0, now part of model_swap.c's).
 *
 * The ship's wrench menu (stations.h) switches between the wrenches you have found: 8000 (the start), 10000
 * (Tabora) and 12000 (Aranos Prison).
 *
 * A swap does what the game does when it gives you a new wrench (rac2-decomp: Tabora's
 * L08_003F6E18 and the prison's L14_003F4F98):
 *   menu_seek_chain_entry(10, n)        the wrench (item slot 10) to version n of its chain
 *   gfx_send_gs_register_packet(v)      its look: g_current_weapon_channel, by which OpenRAC draws it
 * (2.13.29: the game's pack load, run as well before, read the pack into the level's load buffer
 * mid-level; see refresh_look).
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
#define WRENCH_SAVE_BYTES 5 /* a book record's wrench bytes (wrench_save_bytes) */
#define A_WRENCH_RECORD  (D->records + 10u) /* u8: g_item_slot_to_record[10] */
#define A_WEAPON_CHANNEL (D->weapon_channel)   /* s32: the wrench look loaded now */
#define A_PLANETS        (D->planets)          /* u8 a level: on the ship's map (Planet_Unlock) */
static const uint32_t* const L_SEEK[3] = {L_SEEK_NTSC, L_SEEK_NTSC2, L_SEEK_PAL};
static const uint32_t* const L_GSPACKET[3] = {L_GSPACKET_NTSC, L_GSPACKET_NTSC2, L_GSPACKET_PAL};

#define MAX_CHAIN 8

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
static uint32_t g_dmg_wrote[2];     /* the two words written there */
static int g_buff = 1;              /* 2.12.0: the damage times this (Gold 2, Platinum 4: wrench_set_buff) */
static int g_saber[2];              /* 3.5.0: Up Your Arsenal's lightsaber drawn over the Omniwrench held (saber.h; 3.8.0: any
                                     * of the three, the wrench menu's replacer 1): [0] a normal game, [1] challenge mode;
                                     * kept in the book as bit 7 of the highest wrench's bytes (bits 2-6 free for more) */

#define RESTORE_WAIT 10   /* frames in play before putting the pick back */
#define RESTORE_TRIES 300 /* then watched for this many frames in play (5 s) */

static int wr_challenge(void) { return rd8(A_CHALLENGE) != 0; }
static int base_pos(void) { return wr_challenge() ? 3 : 0; }

typedef int (*seek_fn)(int slot, int n);

static void* game_fn(const uint32_t* table, int level) {
    if (level < 0 || level >= LEVEL_COUNT || table[level] == 0) return 0;
    return g_api->function_at(table[level]);
}

/* --- the wrench's chain ---------------------------------------------------------------- */

/* Learns the record of each position by asking the game (menu_seek_chain_entry) and putting
 * the wrench back. Only the record byte changes, and it is restored before the game runs. */
static int probe_chain(int level) {
    seek_fn seek = (seek_fn)game_fn(L_SEEK[D - DISCS], level);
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

/* Its bytes of a book record (model_swap.c): highest normal, highest challenge, challenge pick, normal cheat pick,
 * damage (a pick 0xFF: none). */
static uint8_t pick_byte(int v) { return (uint8_t)(v >= 0 ? v : 0xFF); }

static void wrench_save_bytes(uint8_t out[WRENCH_SAVE_BYTES]) {
    out[0] = (uint8_t)(g_highest[0] | (g_saber[0] ? 0x80 : 0));
    out[1] = (uint8_t)(g_highest[1] | (g_saber[1] ? 0x80 : 0));
    out[2] = pick_byte(g_chosen[1]);
    out[3] = pick_byte(g_chosen[0]);
    out[4] = pick_byte(g_damage);
}

static void wrench_load_bytes(const uint8_t* in) { /* in: a record's, 0 none */
    g_highest[0] = g_highest[1] = 0;
    g_pending = -1;
    g_chosen[0] = g_chosen[1] = -1;
    g_restored_level = -2;
    g_damage = -1;
    g_damage_pending = -2;
    g_saber[0] = g_saber[1] = 0;
    if (in) {
        g_highest[0] = (in[0] & 0x7F) <= 2 ? in[0] & 0x7F : 2;
        g_highest[1] = (in[1] & 0x7F) <= 2 ? in[1] & 0x7F : 2;
        g_saber[0] = in[0] >> 7, g_saber[1] = in[1] >> 7;
        if (in[2] <= 2) g_chosen[1] = in[2];
        if (in[3] <= 2) g_chosen[0] = in[3];
        if (in[4] <= 2) g_damage = in[4];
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
    if (mode) LOG("challenge mode: all three challenge wrenches available");
    else logf_(OPENRAC_LOG_INFO, "unlocked Omniwrench ", v == 1 ? 10000 : 12000, "");
}

/* What the menu offers now: Wrench Cheat gives a normal game all three. */
static int wrench_available(void) {
    if (wr_challenge()) return g_highest[1];
    return g_cheat ? 2 : g_highest[0];
}

/* What counts as unlocked, checked every tick. In challenge mode, all three of its wrenches
 * from the start. In a normal game: the wrench the game holds, and the story so far: Dobbo on
 * the map means Tabora's 10000 was found, Gorn the prison's 12000. */
static void track_unlocks(void) {
    int pos, b;
    if (wr_challenge()) {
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

/* 2.13.29: OpenRAC draws the wrench (class 71) from its own files, as the class of the pack the weapon channel names
 * (port game/rac2/profile.cpp: wrench_form, 0x1A72C0 on v1.01; 6020 + the pack's form), so naming the version there is
 * all its look needs: gfx_send_gs_register_packet(v) sets that word (and points the wrench's render groups at the
 * packet, as before). The pack load the game runs at level loads (and Tabora's and the prison's own steps when they
 * give a wrench) reads the version's pack from the disc into the level's load buffer; run in the middle of a level it
 * wrote over what the level keeps there, suspected for the text boxes' edges vanishing across the game after a swap
 * (the user, 23 Dec). The game's own load at the next level load puts the version's model in place as it always did
 * (the channel against the record's pack) loads another only where they differ; the model the game keeps in memory
 * is never drawn by OpenRAC. */
static int refresh_look(int level, int v) {
    int_fn gspacket = (int_fn)game_fn(L_GSPACKET[D - DISCS], level);
    if (!gspacket) {
        WARN("could not refresh the wrench's look here; it changes on the next level load");
        return 0;
    }
    gspacket(v);
    return 1;
}

/* --- swapping --------------------------------------------------------------------------- */

/* The wrench is version v with v's look loaded. */
static int wr_holding(int v) {
    return current_pos() == base_pos() + v && (int32_t)rd32(A_WEAPON_CHANNEL) == v;
}

/* 1: holding version v with its look, 0: not (yet). `force` redoes it even when it looks done. */
static int apply_swap(int level, int v, int force) {
    seek_fn seek = (seek_fn)game_fn(L_SEEK[D - DISCS], level);
    int pos = base_pos() + v;
    if (!seek || pos >= g_chain_len) {
        WARN("cannot swap the wrench in this level");
        return 0;
    }
    if (!force && wr_holding(v)) return 1;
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
    int mode = wr_challenge(), pick = g_chosen[mode];
    if (!mode && !g_cheat) {
        /* Wrench Cheat turned off: a cheat pick above what was found goes back to the best found. */
        if (g_chosen[0] >= 0 && playing) {
            int pos = current_pos();
            if (g_restore_backoff > 0) {
                g_restore_backoff--;
            } else if (pos < 0 || pos <= g_highest[0] || apply_swap(level, g_highest[0], 0)) {
                g_chosen[0] = -1;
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
    if (g_restore_forced && wr_holding(pick)) return;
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
    return (uint32_t)g_api->relocate_data(D->weapon_table) + (uint32_t)row * 0xE0u;
}

static void apply_damage(int level) {
    int n, held = current_pos(), want, keep_row;
    if (level != g_dmg_level) { /* a new level's table: keep its own values */
        int ours = -1;
        g_dmg_level = level;
        for (n = 0; n < g_chain_len && n < MAX_CHAIN; n++) {
            uint32_t a, b;
            if (g_rec_of_pos[n] < 0) continue;
            a = rd32(row_at(g_rec_of_pos[n]) + 0x70), b = rd32(row_at(g_rec_of_pos[n]) + 0x74);
            /* 2.14.0: a row still holding what was written is the same table (a scene of game mode 6 in the same level,
             * getting in and out of the ship: no level load): its own values stay the ones kept, never the written */
            if (n == g_dmg_row_written && a == g_dmg_wrote[0] && b == g_dmg_wrote[1]) {
                ours = n;
                continue;
            }
            g_dmg_keep[n][0] = a, g_dmg_keep[n][1] = b;
        }
        g_dmg_row_written = ours;
    }
    want = g_damage >= 0 && g_damage <= wrench_available() ? base_pos() + g_damage : -1;
    if (want >= g_chain_len || held < 0) want = -1;
    if (want < 0 && held >= 0 && g_buff > 1) want = held; /* its own damage, buffed */
    keep_row = want >= 0 && (want != held || g_buff > 1) ? held : -1;
    if (g_dmg_row_written >= 0 && g_dmg_row_written != keep_row) { /* put the old row back */
        wr32(row_at(g_rec_of_pos[g_dmg_row_written]) + 0x70, g_dmg_keep[g_dmg_row_written][0]);
        wr32(row_at(g_rec_of_pos[g_dmg_row_written]) + 0x74, g_dmg_keep[g_dmg_row_written][1]);
        g_dmg_row_written = -1;
    }
    if (keep_row >= 0) {
        union { uint32_t u; float f; } a, b;
        a.u = g_dmg_keep[want][0], b.u = g_dmg_keep[want][1];
        a.f *= (float)g_buff, b.f *= (float)g_buff;
        wr32(row_at(g_rec_of_pos[held]) + 0x70, a.u);
        wr32(row_at(g_rec_of_pos[held]) + 0x74, b.u);
        g_dmg_row_written = held, g_dmg_wrote[0] = a.u, g_dmg_wrote[1] = b.u;
    }
}

static void wrench_set_buff(int times) { g_buff = times == 2 || times == 4 ? times : 1; }

static void wrench_frame(void) {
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
            int mode = wr_challenge();
            if (mode || g_cheat) g_chosen[mode] = v; /* remembered even if this swap fails, so the next level gets it */
            apply_swap(level, v, 0);
        }
    }
    restore_pick(level);
    if (g_damage_pending != -2 && (int32_t)rd32(A_GAME_MODE) == 0) {
        g_damage = g_damage_pending;
        g_damage_pending = -2;
        if (g_damage < 0) LOG("wrench damage: the held wrench's");
        else logf_(OPENRAC_LOG_INFO, "wrench damage: the Omniwrench ", g_damage == 0 ? 8000 : g_damage == 1 ? 10000 : 12000, "'s");
    }
    apply_damage(level);
}

/* --- what the ship's menu shows and picks (stations.h) --------------------------------------- */

static int wrench_shown(void) {
    int v = g_pending >= 0 ? g_pending : current_pos() - base_pos();
    int hi = wrench_available();
    if (v < 0) v = 0;
    return v > hi ? hi : v;
}

static int wrench_damage_shown(void) {
    int d = g_damage_pending != -2 ? g_damage_pending : g_damage;
    int hi = wrench_available();
    if (d < 0) d = wrench_shown();
    return d > hi ? hi : d;
}

static void wrench_damage_choose(int v) {
    if (v < 0 || v > wrench_available()) return;
    /* the held (or picked) wrench's own damage is the default */
    g_damage_pending = v == wrench_shown() ? -1 : v;
}

static void wrench_choose(int v) {
    if (v >= 0 && v <= wrench_available()) g_pending = v;
}

static void wrench_set_cheat(int on) {
    if ((on != 0) != g_cheat) {
        g_cheat = on != 0;
        LOG(g_cheat ? "Wrench Cheat on" : "Wrench Cheat off");
    }
}
