/* aphelion.h (2.12.0): the Aphelion's own scenes: getting in, her canopy, her wings at the take-off, her cockpit.
 *
 * Getting in (2.13.32, the user's trial; a Debug setting until 3.0.0, now always: OpenRAC gives camera_view and
 * camera_set to Ratchet & Clank alone, so on Going Commando both refuse): getting into the Aphelion, the scene's
 * second shot is not cut to; the first shot's last view is held until the next cut, when the
 * camera is pulled behind the ship. The get-in scene (game mode 6, UpdatePlaybackScene,
 * 002E9268.c) places its camera each frame from a key of 32 bytes (scene +0x68, at streamFrame +0x38 x 32): a place in
 * the ship's turn from the ground under it, then turns and the field of view at +0x10; the keys come 96 frames a chunk
 * (80 on PAL), each chunk unpacked into the scene's buffer as it starts (chunk +0x3C). Each chunk's keys are read as
 * it comes, the cuts found in them (a jump of the place or the turn), and the second shot's keys are given the
 * first's last place and turns. A chunk's first key is used in the tick that unpacks it, before the mod sees it (2.13.32
 * showed that chunk's own view for that one frame, the user saw it): 2.13.33 unpacks a chunk that starts inside the held
 * shot after the tick before (the level's own load_select_segment_update_world, as the tick would, its count one on and
 * the scene's frame in it set to -1, which the tick steps to 0), so its keys are held before any is used. The scene is the one that
 * starts within a second of the ship's notice ("Enter ship." or the Ship Shack's own), while the Aphelion is worn.
 * (2.13.0: starting with the Aphelion is a Starting Ship setting, at New Game only: showroom.h.) */
/* APH_CODE (6): customs.h */
static int g_aph_scene;      /* 1: in the get-in scene of the Aphelion */
static int g_aph_mode_was;
static int g_aph_level;      /* the level the scene began in */
static int g_aph_shot;       /* the shot reached in the keys read so far (0 the first) */
static int g_aph_chunk;      /* the chunk whose keys were read last, -1 none */
static int g_aph_cut_at[2];  /* the scene frames the first two cuts are at, -1 not yet */
static uint8_t g_aph_held[32], g_aph_prev[32]; /* the first shot's last key; the last key read, as the game had it */
static int g_aph_have_prev, g_aph_flash, g_aph_early; /* the frame a chunk began inside the held shot: shown; unpacked early */
typedef void (*segment_fn)(int index);
static const uint32_t* const L_SEGMENT[3] = {L_SEGMENT_NTSC, L_SEGMENT_NTSC2, L_SEGMENT_PAL};

static float aph_sqrt(float v) {
    float r = v > 1.0f ? v : 1.0f;
    int k;
    if (v <= 0.0f) return 0.0f;
    for (k = 0; k < 24; k++) r = 0.5f * (r + v / r);
    return r;
}
static uint32_t scene_record(void);
static float aph_f(const uint8_t* p) { /* a float kept as its bytes */
    union { uint32_t u; float f; } v;
    v.u = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    return v.f;
}
static void aph_copy(uint8_t* to, const uint8_t* from) {
    int k;
    for (k = 0; k < 32; k++) to[k] = from[k];
}
/* A cut between two keys: the place jumps more than a unit and a half, or a turn more than a fifth of a half turn. */
static int aph_cut(const uint8_t* a, const uint8_t* b) {
    float d = 0.0f, t;
    int k;
    for (k = 0; k < 3; k++) d += (aph_f(a + 4 * k) - aph_f(b + 4 * k)) * (aph_f(a + 4 * k) - aph_f(b + 4 * k));
    if (d > 2.25f) return 1;
    for (k = 0; k < 3; k++) {
        t = aph_f(a + 0x10 + 4 * k) - aph_f(b + 0x10 + 4 * k);
        while (t > 3.14159265f) t -= 6.2831853f;
        while (t < -3.14159265f) t += 6.2831853f;
        if (t > 0.63f || t < -0.63f) return 1;
    }
    return 0;
}
static void aphelion_get_in_frame(int mode) {
    const ship_entry* s = ships_made() ? ship_worn(ship_word()) : 0;
    uint32_t rec, keys, key;
    int chunk, len = D == &DISCS[2] ? 80 : 96, first, end, i, k, f, pass;
    uint8_t cur[32];
    segment_fn seg;
    if (mode != 0 && g_aph_mode_was == 0 && (g_frame - g_ship_frame < 60u || g_frame - g_board_notice < 60u) && s &&
        s->code == APH_CODE) {
        g_aph_scene = 1, g_aph_level = g_level, g_aph_shot = 0, g_aph_chunk = -1, g_aph_have_prev = 0, g_aph_flash = -1;
        g_aph_early = -1;
        g_aph_cut_at[0] = g_aph_cut_at[1] = -1;
    }
    g_aph_mode_was = mode;
    if (mode == 0 || (g_level >= 0 && g_level != g_aph_level) || !s || s->code != APH_CODE) {
        if (g_aph_scene && g_aph_cut_at[0] >= 0)
            logf_(OPENRAC_LOG_INFO, "Aphelion: getting in, the first shot's view held from frame ", g_aph_cut_at[0],
                  g_aph_cut_at[1] >= 0 ? "" : " to the end");
        if (g_aph_scene && g_aph_cut_at[1] >= 0) logf_(OPENRAC_LOG_INFO, "Aphelion: getting in, to frame ", g_aph_cut_at[1], "");
        if (g_aph_scene && g_aph_flash >= 0)
            logf_(OPENRAC_LOG_INFO, "Aphelion: getting in, a chunk began inside the held shot: its own view at frame ", g_aph_flash, "");
        if (g_aph_scene && g_aph_early >= 0)
            logf_(OPENRAC_LOG_INFO, "Aphelion: getting in, a chunk beginning inside the held shot unpacked a tick early: held from its first frame, ",
                  g_aph_early, "");
        g_aph_scene = 0;
        return;
    }
    if (!g_aph_scene || mode != 6 || !(rec = scene_record())) return;
    for (pass = 0; pass < 2; pass++) { /* the chunk unpacked now; then the next, if unpacked here */
        keys = rd32(rec + 0x68), chunk = (int32_t)rd32(rec + 0x3C), end = (int16_t)rd16(rec + 0x40);
        if (chunk < 0 || chunk > 64 || !in_ram(keys)) return;
        first = chunk * len;
        if (chunk != g_aph_chunk) {
            g_aph_chunk = chunk;
            for (i = 0; i < len && first + i <= end && in_ram(keys + 32u * (uint32_t)i + 31u); i++) {
                key = keys + 32u * (uint32_t)i;
                for (k = 0; k < 32; k++) cur[k] = rd8(key + (uint32_t)k);
                f = first + i;
                if (g_aph_have_prev && g_aph_shot < 2 && aph_cut(g_aph_prev, cur)) {
                    if (g_aph_shot == 0) aph_copy(g_aph_held, g_aph_prev);
                    g_aph_cut_at[g_aph_shot++] = f;
                }
                aph_copy(g_aph_prev, cur), g_aph_have_prev = 1;
                if (g_aph_shot != 1) continue;
                if (i == 0 && !pass && g_aph_flash < 0) g_aph_flash = f; /* used already, in the tick that unpacked it */
                for (k = 0; k < 12; k++) wr8(key + (uint32_t)k, g_aph_held[k]);      /* the place */
                for (k = 0x10; k < 0x20; k++) wr8(key + (uint32_t)k, g_aph_held[k]); /* the turns and the field of view */
            }
        }
        /* The next tick would unpack the next chunk (this one's last frame shown, the scene going on) inside the held
         * shot: unpacked now instead, as that tick would. */
        if (pass || g_aph_shot != 1 || (int32_t)rd32(rec + 0x38) != len - 1 || (int32_t)rd32(rec + 0x34) + 1 >= end)
            return;
        seg = (segment_fn)level_fn(L_SEGMENT[D - DISCS]);
        if (!seg || !in_ram(rd32(rec + 0x74u + 4u * (uint32_t)(chunk + 1)))) return;
        wr32(rec + 0x3C, (uint32_t)(chunk + 1));
        seg(chunk + 1);
        wr32(rec + 0x38, 0xFFFFFFFFu); /* the tick steps it to 0: the new chunk's first key, no unpacking */
        if (g_aph_early < 0) g_aph_early = first + len;
    }
}

/* The canopy's hinge (2.13.15). Every hull class (3412, 6031, 6032, 4305-4307: the same skeleton) turns its canopy,
 * joint 3, about the Star Explorer's hinge: its canopy's back top, (-5.276, 0, 9.013) in model units. The Aphelion's
 * canopy ends 2.2 further forward (its back top at (-3.071, 0, 8.559)), so it swung away from her body. Each frame,
 * for each such moby, joint 3 is moved by (I - R) d (moby_set_joints: in joint 1's frame, model units), R its turn
 * from joint 1 this frame and d from the Star Explorer's hinge to hers: it turns about her own. R is read as the port
 * poses the moby (scene/moby_pose.cpp): Going Commando's animation fields at +0x40, key A at +0x58, key B at +0x5C,
 * blend +0x44; a key is a frame (16-byte header, then a quaternion a joint: x, y, z, w in 1.15, the conjugate of the
 * turn). At rest R is I and nothing is set. */
static const float CANOPY_D[3] = {2.2051f, 0.0f, -0.4538f};
#define CANOPY_SLOTS 16
static int g_cn_slot[CANOPY_SLOTS], g_cn_n; /* the mobys given an offset (still set) */
static int key_quat(uint32_t f, int j, float q[4]) { /* joint j's quaternion in the frame at f; 0: not a frame */
    uint32_t qb, to, tc, k;
    if (!in_ram(f) || !in_ram(f + 0x10u + 8u * (uint32_t)(j + 1))) return 0;
    qb = rd16(f + 8), to = rd16(f + 12), tc = rd16(f + 14);
    if (qb % 8u || qb < 8u * (uint32_t)(j + 1) || qb > 0x400u || to < qb || (to - qb) % 8u ||
        (to - qb) / 8u != rd16(f + 10) || rd16(f + 6) != (to + 8u * tc + 15u) >> 4) return 0;
    for (k = 0; k < 4; k++) q[k] = (float)(int16_t)rd16(f + 0x10u + 8u * (uint32_t)j + 2u * k) / 32768.0f;
    return 1;
}
static int canopy_turn(uint32_t m, float r[9]) { /* joint 3's turn from joint 1 now (column form: r[3i+j]) */
    float qa[4], qb[4], q[4], t = rdf(m + 0x44), d = 0.0f, n, x, y, z, w;
    int k;
    if (!key_quat(rd32(m + 0x58), 3, qa)) return 0;
    if (!(t > 0.0f && t <= 1.0f) || !key_quat(rd32(m + 0x5C), 3, qb)) t = 0.0f;
    for (k = 0; k < 4; k++) d += qa[k] * (t > 0.0f ? qb[k] : qa[k]);
    for (k = 0; k < 4; k++) q[k] = qa[k] * (1.0f - t) + (t > 0.0f ? (d < 0.0f ? -qb[k] : qb[k]) * t : 0.0f);
    n = aph_sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n < 1e-6f) return 0;
    x = -q[0] / n, y = -q[1] / n, z = -q[2] / n, w = q[3] / n;
    r[0] = 1 - 2 * (y * y + z * z), r[1] = 2 * (x * y - z * w), r[2] = 2 * (x * z + y * w);
    r[3] = 2 * (x * y + z * w), r[4] = 1 - 2 * (x * x + z * z), r[5] = 2 * (y * z - x * w);
    r[6] = 2 * (x * z - y * w), r[7] = 2 * (y * z + x * w), r[8] = 1 - 2 * (x * x + y * y);
    return 1;
}
static void aphelion_canopy_frame(void) {
    const ship_entry* s = ships_made() ? ship_worn(ship_word()) : 0;
    int i, n, k, c, was, seen[CANOPY_SLOTS] = {0};
    openrac_joint_offset off;
    static int level = -9;
    if (g_api->loaded_level() != level) g_cn_n = 0, level = g_api->loaded_level(); /* offsets go with the level */
    if (!s || s->code != APH_CODE || level < 0) return;
    off.joint = 3;
    off.rotation[0] = off.rotation[1] = off.rotation[2] = 0.0f, off.rotation[3] = 1.0f;
    n = list_mobys();
    for (i = 0; i < n; i++) {
        float r[9], move = 0.0f;
        c = g_list[i].oclass;
        if (g_list[i].flags & OPENRAC_MOBY_DEAD) continue;
        if (c != 3412 && c != 6031 && c != 6032 && (c < 4305 || c > 4307)) continue;
        if (!canopy_turn(moby_addr(g_list[i].slot), r)) continue;
        for (k = 0; k < 3; k++) {
            off.translation[k] = CANOPY_D[k] - (r[3 * k] * CANOPY_D[0] + r[3 * k + 1] * CANOPY_D[1] + r[3 * k + 2] * CANOPY_D[2]);
            move += off.translation[k] * off.translation[k];
        }
        for (was = 0; was < g_cn_n && g_cn_slot[was] != g_list[i].slot; was++) {}
        if (move < 1e-6f) continue; /* at rest: taken off below, if it was set */
        if (g_api->moby_set_joints(g_mod, g_list[i].slot, &off, 1) != OPENRAC_HOOK_OK) continue;
        if (was == g_cn_n && g_cn_n < CANOPY_SLOTS) {
            g_cn_slot[g_cn_n++] = g_list[i].slot;
            logf_(OPENRAC_LOG_INFO, "Aphelion: the canopy turns about her own hinge (moby ", g_list[i].slot, ")");
        }
        if (was < g_cn_n) seen[was] = 1;
    }
    /* A moby given an offset that rests now, died or was replaced: its offset taken off (the port keeps offsets by
     * the moby's place for the level, so a moby made there later would have it). Tried again till it goes. */
    for (i = g_cn_n - 1; i >= 0; i--)
        if (!seen[i] && g_api->moby_set_joints(g_mod, g_cn_slot[i], &off, 0) == OPENRAC_HOOK_OK)
            g_cn_slot[i] = g_cn_slot[--g_cn_n], seen[i] = seen[g_cn_n];
}

/* The scenes' record (g_scene_playback_state: v1.01 0x1B8840, found by its contents as 2.13.1 did, v2.00 and PAL keep
 * it elsewhere: scene frame +0x34, end frame s16 +0x40, count s16 +0x44, actors +0x18C), a scene with the ship. */
static uint32_t g_scene_at;
static int scene_ok(uint32_t a) {
    int n = (int16_t)rd16(a + 0x44), i, ship = 0;
    if (n < 1 || n > 17 || (int16_t)rd16(a + 0x40) <= 0 || rd32(a + 0x34) > 100000u) return 0;
    if (n < 17 && rd32(a + 0x18C + 4u * (uint32_t)n)) return 0;
    for (i = 0; i < n; i++) {
        uint32_t m = rd32(a + 0x18C + 4u * (uint32_t)i);
        if (!in_ram(m) || (m & 0xF) || !in_ram(m + 0xFF)) return 0;
        if ((int16_t)rd16(m + 0xAA) == 3412) ship = 1;
    }
    return ship;
}
static uint32_t scene_record(void) { /* g_scene_at, found again if it no longer holds the scene */
    uint32_t a, from;
    if (g_scene_at && scene_ok(g_scene_at)) return g_scene_at;
    from = g_api->relocate_data(0x1B8840u);
    g_scene_at = in_ram(from) && scene_ok(from) ? from : 0;
    for (a = 0x1B7000u; !g_scene_at && a < 0x1BE000u; a += 16) /* to 0x1BE000: v2.00's level copies (level 0 0x1BCA40) */
        if (scene_ok(a)) g_scene_at = a;
    return g_scene_at;
}
/* 2.14.2: her wings open at the take-off (the user, 22 Dec: from the first frame the ship moves, fully open when she
 * stops in the air; shut parked, open flown). Leaving by the galactic map is g_exitSceneMode 1 (rac2-decomp
 * UpdatePlaybackScene, 002E9268.c / PAL 002EA0B0-flags.c, mode 1; its record 0x152C00, PAL 0x152C80: the ship +0x00,
 * the mode +0x20, the frame +0x22, the path +0x40): she rises from +0x90 to +0xA0, eased over 90 frames (PAL 75), waits
 * there till frame 120 (PAL 100), then flies the level's path. Her plates ride the Star Explorer's wing parts
 * (customs.h, swing_entry), which the game keeps with her (UpdateEquipmentPieces) in every mode: each frame of the
 * take-off their joints are set (moby_set_joint_poses), the upper plate's (joint 0) and the lower's (joint 1) turned
 * about their hinges by as much of the turn as she has risen; the mirrored part (+0x34 bit 0x8000) is also moved by
 * twice her middle's y, parked too (customs.h g_json_wings: the levels' classes.json put them there). The Ship Shack
 * too: Browse Customs' previews draw copies of the parts, never the parked ship's own (customs_shack). Not where she
 * flies (her model as flown, wings open). */
#define WING_SLOTS 4
#define DEG_RAD 0.017453292f
static int g_wg_slot[WING_SLOTS], g_wg_n, g_wg_said;
static float g_wg_risen; /* how far she has risen in this take-off, 0 to 1, kept */
static float wsin(float x) { float q = x * x; return x * (1.0f - q / 6.0f * (1.0f - q / 20.0f * (1.0f - q / 42.0f))); }
static float wcos(float x) { float q = x * x; return 1.0f - q / 2.0f * (1.0f - q / 12.0f * (1.0f - q / 30.0f * (1.0f - q / 56.0f))); }
static float takeoff_risen(int mode) {
    uint32_t b = g_api->relocate_data(D == &DISCS[2] ? 0x152C80u : 0x152C00u), ship;
    float t = 0.0f, dd = 0.0f, d;
    int k;
    if (mode != 6 || !in_ram(b) || !in_ram(b + 0xAF) || (int16_t)rd16(b + 0x20) != 1 || (int32_t)rd32(b + 0x40) < 0)
        return g_wg_risen = 0.0f;
    ship = rd32(b);
    if (!in_ram(ship) || !in_ram(ship + 0x1F)) return g_wg_risen;
    for (k = 0; k < 3; k++) {
        float from = rdf(b + 0x90u + 4u * (uint32_t)k);
        d = rdf(b + 0xA0u + 4u * (uint32_t)k) - from;
        dd += d * d, t += (rdf(ship + 0x10u + 4u * (uint32_t)k) - from) * d;
    }
    t = dd > 1e-6f ? t / dd : 1.0f;
    if ((int16_t)rd16(b + 0x22) >= (D == &DISCS[2] ? 75 : 90)) t = 1.0f; /* risen: open on the path too */
    if (t > g_wg_risen) g_wg_risen = t > 1.0f ? 1.0f : t;
    return g_wg_risen;
}
/* A wing part's joints with her plates turned by p of their turns: joint 0 (the upper plate, the model its parent)
 * about the upper hinge, joint 1 (the lower) about the lower one, in joint 0's frame; turns as the game stores them
 * (glTF's with x, y and z negated). count: 1 at rest (joint 0 alone, for the mirror's move), else 2. */
static int wing_poses(const swing_entry* w, float p, int mirrored, openrac_joint_offset j[2]) {
    float a = w->turn_up * p * DEG_RAD, b = -w->turn_lo * p * DEG_RAD;
    float ca = wcos(a), sa = wsin(a), cb = wcos(b), sb = wsin(b), y, z, dy, dz;
    j[0].joint = 0, j[1].joint = 1;
    j[0].rotation[0] = -wsin(0.5f * a), j[0].rotation[1] = j[0].rotation[2] = 0.0f, j[0].rotation[3] = wcos(0.5f * a);
    j[0].translation[0] = 0.0f;
    j[0].translation[1] = w->up[0] - (w->up[0] * ca - w->up[1] * sa);
    j[0].translation[2] = w->up[1] - (w->up[0] * sa + w->up[1] * ca);
    y = w->lo[0] + (w->j1[1] - w->lo[0]) * cb - (w->j1[2] - w->lo[1]) * sb;
    z = w->lo[1] + (w->j1[1] - w->lo[0]) * sb + (w->j1[2] - w->lo[1]) * cb;
    dy = y - j[0].translation[1], dz = z - j[0].translation[2];
    j[1].rotation[0] = -wsin(0.5f * (b - a)), j[1].rotation[1] = j[1].rotation[2] = 0.0f, j[1].rotation[3] = wcos(0.5f * (b - a));
    j[1].translation[0] = w->j1[0];
    j[1].translation[1] = dy * ca + dz * sa;
    j[1].translation[2] = dz * ca - dy * sa;
    if (mirrored) j[0].translation[1] -= w->mirror;
    return p > 0.0f ? 2 : 1;
}
static void aphelion_wings_frame(int mode) {
    static int level_was = -9;
    const ship_entry* s = ships_made() ? ship_worn(ship_word()) : 0;
    int level = g_api->loaded_level(), i, n, was, count, posed = 0, seen[WING_SLOTS] = {0};
    openrac_joint_offset j[2];
    float p;
    if (level != level_was) g_wg_n = 0, level_was = level; /* the port's go with the level */
    if (mode != 0 && mode != 2 && mode != 6) return; /* the menus (the pause menu's own mobys) left as they are */
    p = takeoff_risen(mode);
    if (s && g_json_wings && level >= 0 && !flown_level(level)) {
        n = list_mobys();
        for (i = 0; i < n; i++) {
            const swing_entry* w = swing_of(s->code, g_list[i].oclass);
            uint32_t m;
            int mirrored;
            if (!w || g_list[i].slot < 0 || (g_list[i].flags & OPENRAC_MOBY_DEAD)) continue;
            m = moby_addr(g_list[i].slot);
            if (!in_ram(m) || !in_ram(m + 0xFF) || (int16_t)rd16(m + 0xAA) != w->part) continue;
            mirrored = (rd16(m + 0x34) & 0x8000u) != 0;
            if (!mirrored && p <= 0.0f) continue; /* the left one at rest: its own (taken off below, if set) */
            count = wing_poses(w, p, mirrored, j);
            if (g_api->moby_set_joint_poses(g_mod, g_list[i].slot, j, count) != OPENRAC_HOOK_OK) continue;
            posed += count == 2;
            for (was = 0; was < g_wg_n && g_wg_slot[was] != g_list[i].slot; was++) {}
            if (was == g_wg_n && g_wg_n < WING_SLOTS) g_wg_slot[g_wg_n++] = g_list[i].slot;
            if (was < g_wg_n) seen[was] = 1;
        }
        if (p > 0.0f && !g_wg_said) {
            logf_(posed == 2 ? OPENRAC_LOG_INFO : OPENRAC_LOG_WARN, "Aphelion: wing parts opened at the take-off: ", posed,
                  posed == 2 ? "" : " (2 expected)");
            g_wg_said = 1;
        }
    }
    if (p <= 0.0f) g_wg_said = 0;
    for (i = g_wg_n - 1; i >= 0; i--) /* a part posed that rests, went or was replaced: its poses taken off */
        if (!seen[i] && g_api->moby_set_joint_poses(g_mod, g_wg_slot[i], j, 0) == OPENRAC_HOOK_OK)
            g_wg_slot[i] = g_wg_slot[--g_wg_n], seen[i] = seen[g_wg_n];
}

/* 2.13.25, the opening of Aranos 1 (level 0's scene 0: "Ratchet reporting..."), while the Aphelion is worn.
 *
 * The cockpit screen's picture: the scene's object preview (Fizzwidget drawn into a texture, shown on a world quad by
 * gfx_render_object_preview_to_texture: the capture at g_scene_playback_state +0x50, its quad's corners at +0x20, 16
 * bytes each). OpenRAC draws it a little nearer the camera than it is (2.13.15), so from behind it showed round the
 * screen (user: "invisible unless the front of the screen is in frame"). In any cutscene with one (game mode 2, the
 * only mode the game draws it in; a scene the port's scene_playing names counts too), it is drawn
 * only while the camera is on the pilot's side of its plane (the pilot: the scene's actor of class 0): behind it, its
 * four corners are put on their middle (nothing drawn) and put back when the camera comes round, the capture changes
 * or the scene ends. The scene's ship stands still, so the corners are expected to stay as written; if the game
 * writes them again, that is logged once and they are left alone.
 *
 * Ratchet's hands in the first shot (ticks 0-220, the camera ahead of the ship): his scene animation moves them about
 * where the Star Explorer's dashboard hides them (user: "have ratchet reach for the floating screen to push buttons
 * before bringing his hands back"). From tick 30 to 156 his right hand leaves its grip, presses the screen's near
 * buttons (the middle one twice, the lower one once) and goes back; the left stays on its grip (aphelion_reach.h,
 * moby_set_joint_poses, 1.35). The scene is told by its cast (Ratchet, Fizzwidget, the ship) and length (NTSC 524
 * ticks; scene 3, the same cast, is 1108). PAL's has fewer ticks for the same time: its ticks are scaled by 524 over
 * its own last (+0x40). */
#include "aphelion_reach.h"
static int g_cp_slot = -1;          /* Ratchet's actor while his arms are the mod's */
static uint32_t g_pic_at;           /* the capture seen last */
static float g_pic_keep[12], g_pic_mid[3];
static int g_pic_held, g_pic_off, g_pic_said;
static int pic_ours(uint32_t p) { /* its corners are still on the middle the mod put them on */
    int i, k;
    for (i = 0; i < 4; i++)
        for (k = 0; k < 3; k++)
            if (rdf(p + 0x20 + 16u * (uint32_t)i + 4u * (uint32_t)k) != g_pic_mid[k]) return 0;
    return 1;
}
static void pic_put(uint32_t p, const float* v, int each) { /* the corners: v's four (each) or v for all */
    int i, k;
    for (i = 0; i < 4; i++)
        for (k = 0; k < 3; k++) wrf(p + 0x20 + 16u * (uint32_t)i + 4u * (uint32_t)k, v[each ? 3 * i + k : k]);
}
static void pic_back(void) {
    if (g_pic_held && in_ram(g_pic_at) && pic_ours(g_pic_at)) pic_put(g_pic_at, g_pic_keep, 1);
    g_pic_held = 0;
}
static void cockpit_picture(uint32_t scene, const float* pilot) {
    uint32_t p = scene ? rd32(scene + 0x50) : 0;
    float v[12], c[3], e[3], f[3], n[3], cam[3], s = 0.0f, t = 0.0f;
    int i, k;
    if (p != g_pic_at) pic_back(), g_pic_at = p, g_pic_off = 0;
    if (!pilot || !in_ram(p) || !in_ram(p + 0x6Fu) || g_pic_off) return;
    if (g_pic_held && !pic_ours(p)) { /* the game wrote them again */
        g_pic_held = 0, g_pic_off = 1;
        if (!(g_pic_said & 2)) g_pic_said |= 2, LOG("Aphelion: the game writes the cockpit screen picture's corners each frame; left as it is");
        return;
    }
    for (i = 0; i < 12; i++) v[i] = g_pic_held ? g_pic_keep[i] : rdf(p + 0x20 + 16u * (uint32_t)(i / 3) + 4u * (uint32_t)(i % 3));
    for (k = 0; k < 3; k++) c[k] = 0.25f * (v[k] + v[3 + k] + v[6 + k] + v[9 + k]), e[k] = v[3 + k] - v[k], f[k] = v[6 + k] - v[k];
    n[0] = e[1] * f[2] - e[2] * f[1], n[1] = e[2] * f[0] - e[0] * f[2], n[2] = e[0] * f[1] - e[1] * f[0];
    if (g_api->camera_position(cam) != OPENRAC_HOOK_OK) return;
    for (k = 0; k < 3; k++) s += n[k] * (pilot[k] - c[k]), t += n[k] * (cam[k] - c[k]);
    if (s * t < 0.0f && !g_pic_held) { /* the camera on the other side from the pilot: behind the screen */
        for (i = 0; i < 12; i++) g_pic_keep[i] = v[i];
        for (k = 0; k < 3; k++) g_pic_mid[k] = c[k];
        pic_put(p, c, 0), g_pic_held = 1;
        if (!(g_pic_said & 1)) g_pic_said |= 1, LOG("Aphelion: the cockpit screen's picture hidden while the camera is behind the screen");
    } else if (s * t > 0.0f && g_pic_held) pic_back();
}
static void reach_off(void) {
    openrac_joint_offset none = {0};
    if (g_cp_slot >= 0) g_api->moby_set_joint_poses(g_mod, g_cp_slot, &none, 0);
    g_cp_slot = -1;
}
static void reach_pose(int slot, float t) { /* t: the scene's NTSC tick */
    static const int8_t moved[REACH_JOINTS] = {0, -1, -1, -1, -1, -1, 1, -1, 2};
    openrac_joint_offset j[REACH_JOINTS];
    float u = (t - (float)REACH_T0) * 0.5f, w, q[4], len;
    int a, b, i, k;
    if (u < 0.0f) u = 0.0f;
    if (u > (float)(REACH_FRAMES - 1)) u = (float)(REACH_FRAMES - 1);
    a = (int)u, b = a + 1 < REACH_FRAMES ? a + 1 : a, w = u - (float)a;
    for (i = 0; i < REACH_JOINTS; i++) {
        float qa[4], qb[4];
        for (k = 0; k < 3; k++) qa[k] = REACH_Q[a][i][k] / 32767.0f, qb[k] = REACH_Q[b][i][k] / 32767.0f;
        qa[3] = 1.0f - qa[0] * qa[0] - qa[1] * qa[1] - qa[2] * qa[2], qb[3] = 1.0f - qb[0] * qb[0] - qb[1] * qb[1] - qb[2] * qb[2];
        qa[3] = qa[3] > 0.0f ? aph_sqrt(qa[3]) : 0.0f, qb[3] = qb[3] > 0.0f ? aph_sqrt(qb[3]) : 0.0f;
        for (k = 0, len = 0.0f; k < 4; k++) q[k] = qa[k] + (qb[k] - qa[k]) * w, len += q[k] * q[k];
        len = aph_sqrt(len);
        j[i].joint = REACH_JOINT[i];
        for (k = 0; k < 4; k++) j[i].rotation[k] = len > 1e-6f ? q[k] / len : (k == 3 ? 1.0f : 0.0f);
        for (k = 0; k < 3; k++)
            j[i].translation[k] = moved[i] < 0 ? REACH_REST[i][k]
                : (REACH_T[a][moved[i]][k] + (REACH_T[b][moved[i]][k] - REACH_T[a][moved[i]][k]) * w) / 1024.0f;
    }
    if (g_api->moby_set_joint_poses(g_mod, slot, j, REACH_JOINTS) == OPENRAC_HOOK_OK) {
        if (g_cp_slot < 0) LOG("Aphelion: Ratchet reaches for the cockpit screen (Aranos 1's opening)");
        g_cp_slot = slot;
    }
}
static int opening(uint32_t rec) { /* level 0's opening: Ratchet, Fizzwidget (2714) and the ship, 524 ticks (PAL fewer) */
    int i, end = (int16_t)rd16(rec + 0x40), fizz = 0;
    if ((int16_t)rd16(rec + 0x44) != 3 || end < 300 || end > 800) return 0;
    for (i = 0; i < 3; i++) fizz |= (int16_t)rd16(rd32(rec + 0x18C + 4u * (uint32_t)i) + 0xAA) == 2714;
    return fizz;
}
static void aphelion_cockpit_frame(int mode) {
    static int level_was = -9;
    const ship_entry* s = ships_made() ? ship_worn(ship_word()) : 0;
    int level = g_api->loaded_level(), frame = 0, i, n, pilot = -1, in_scene = 0;
    uint32_t rec;
    if (level != level_was) g_cp_slot = -1, g_pic_held = 0, g_pic_at = 0, level_was = level; /* the port's go with the level */
    if (s && s->code == APH_CODE && level >= 0) /* a cutscene (game mode 2, where the game draws the picture) */
        in_scene = mode == 2 || g_api->scene_playing(&frame) >= 0;
    rec = in_scene ? scene_record() : 0;
    if (!rec) {
        pic_back(), g_pic_at = 0;
        if (g_cp_slot >= 0) reach_off();
        return;
    }
    n = list_mobys();
    for (i = 0; i < n && pilot < 0; i++)
        if (g_list[i].oclass == 0 && (g_list[i].flags & OPENRAC_MOBY_SCENE) && !(g_list[i].flags & OPENRAC_MOBY_DEAD)) pilot = i;
    cockpit_picture(rec, pilot >= 0 ? g_list[pilot].position : 0);
    if (level == 0 && opening(rec) && pilot >= 0) {
        float t = (float)((int32_t)rd32(rec + 0x34) + 1) * 524.0f / (float)(int16_t)rd16(rec + 0x40);
        if (t >= (float)REACH_T0 && t <= (float)(REACH_T0 + 2 * (REACH_FRAMES - 1))) {
            reach_pose(g_list[pilot].slot, t);
            return;
        }
    }
    if (g_cp_slot >= 0) reach_off();
}

/* 2.15.6: each frame's Aphelion work, the getting-in hold last: it may unpack the scene's next chunk (2.13.33) into the
 * buffer the cast's animation keys point into, till the next tick sets them again. Her canopy's turn is read before
 * that: 2.13.33-2.15.5 read it after, so the frame after an early unpack turned her canopy by a frame of the new
 * chunk's (the user's one-frame canopy glitch in the held view). */
static void aphelion_frame(int mode) {
    aphelion_canopy_frame();
    aphelion_wings_frame(mode);
    aphelion_cockpit_frame(mode);
    aphelion_get_in_frame(mode);
}
