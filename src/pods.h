/* Model Swap Framework: the Up Your Arsenal Armor Vendor (3.2.0, included by stations.h).
 *
 * Up Your Arsenal's armor vendor pod (class 7547, the Starship Phoenix's; phoenix_flythrough_station_update,
 * func_L03_003C81D0) in place of every Cosmetics Station, at the station's place (PLACES), when Import Looks made
 * imports/pod (msf_pod.py: the model with its four animations, the sounds, the triggers, the camera path relative to
 * the pod) and settings.txt says uya_pod=1. The pod is a prop of the mod's (prop_create, prop_animate), so it has no
 * collision, as the stations' vendors have none since 2.1.0 (Vendor Placement Tool). Its entrance (the model's -X:
 * its ramp; Ratchet faces its back, +X) faces the station's facing, so the pod's yaw is the station's plus pi.
 *
 * As the pod's update does: near it (squared distance across under 1.5, facing within 90 degrees of the pod's own
 * yaw), Triangle walks Ratchet to his place in it (hero_start_target_state: hero state 98, then 100, where he waits
 * while its mode, hero +0x18B0, is 0), the pod closes (sequence 1, then 2: at half speed) and the Cosmetics
 * Station's menu opens (as the ship's, request(5, 1, 3, 0, 0)). A look picked (apply_look): the pod's sounds 5 and 4
 * (its loop), the spark ring for 0xDC frames, its camera path (camera 5: SetCamera5Pose, then its place and turns each
 * tick, as the game's own scripted cameras do), faded in and out as Up Your Arsenal fades it; the pod opens (sequence
 * 3), then the camera comes back behind Ratchet (cam_set_mode_state(0)) and he is let go. Nothing picked: it opens.
 * While it holds him the pad is the mod's (nothing reaches the game) and hero +0x222 is kept at 3 (the game's own
 * holds). Frames are Up Your Arsenal's 60 a second, as time: Going Commando's PAL ticks are 50 a second.
 *
 * 3.2.2: three props a pod: the model without its walls, its walls (pod_walls.glb: shown only from its closing to the
 * end of its opening; open, they stand below the floor, which Maktar's glass shows), and its glow faces (pod_glow.glb:
 * the dome's, the terminal's and the floor's screens). The game draws glow faces in the moby's glow colour, which
 * Up Your Arsenal's update pulses (moby_colour_pulse: 0x7FA0A0A0 to 0x7F505050, sin(phase) / 2 + 1/2, the phase on
 * by 0.16755162 a frame); a prop has none, so OpenRAC draws them black. The glow prop is drawn added over them, its
 * colour past the light's clamp (Import Looks) and its tint the pulse: what the game's glow pass draws.
 * Its collision is the class's own (its base, ramp, floor, terminal, struts and the hood at the back, as it stands
 * open: Up Your Arsenal's are its bind pose's, and never move; the walls have none), in pieces (pod_coll.bin) on
 * hidden, driven Megacorp Vendors (class 11, which every station's level has) at the pod: each moby's collision blob
 * (+0x98) is the piece's in game memory, their scale such that their bounding sphere (the class's, moby +0x00/+0x0C)
 * holds the pod, then refresh_moby_spatial_bounds puts them in the collision grid (a driven moby's bounds are never
 * refreshed by the game). The game's queries (CollSphere, CollLine) then read it as any moby's: he stands on it,
 * shots and the camera stop at it. 3.2.3: their update (+0x64) is cleared at once and kept clear each frame, so the
 * vendor's own never runs (being driven alone wasn't enough: see pod_collider). 3.9.5: each frame a collider whose sphere
 * or grid cells the game changed is posed, driven and put in the grid again, and one gone (deleted, its slot another's)
 * is made again, so the floor is never walked through. The vendor menu opened without a vendor makes one by the camera
 * (OpenVendorMenu's portable vendor): it is hidden while the pod's menu is up (pods_vendor_hide). */

#define POD_FILE 1920
#define POD_REACH2 1.5f          /* dist2_xy(pod, hero) < 1.5 */
#define POD_ANIM 0.5f            /* the pod's anim_speed */
#define POD_WALK 0xFB            /* frames the walk may take */
#define POD_SPARKS 0xDC          /* frames of the spark ring before it opens (NTSC-U; PAL's 0xB7 at 50) */
#define POD_FADE 0.05f           /* the flythrough's fade, each frame */
#define POD_FADE_BACK 12.0f      /* frames of the fade back in (screen_fade_in_start(0, 12.0)) */
#define POD_AFTER_PICK 240       /* frames before it can be used again: after a look was picked, else */
#define POD_AFTER 120
#define POD_PI 3.14159265f
#define POD_PULSE 0.16755162f   /* the glow's phase, each 60 Hz frame */
#define POD_COLL_MAX 4           /* pieces of its collision (pod_coll.bin) */
#define POD_COLL_PIECE 1008      /* bytes of one: guest_text's 1,023 less the room to align it */
#define POD_COLL_CLASS 11        /* the hidden mobys': the Megacorp Vendor */
static const uint32_t POD_BOUNDS[3] = {0x002A0F48u, 0x002A1D80u, 0x002A1928u}; /* refresh_moby_spatial_bounds */

typedef struct { int32_t seq; float frame; int32_t sound; } pod_trig;
typedef struct { float near_d, far_d, vol_near, vol_far, mix; int32_t loop, rate, has; } pod_snd;
typedef struct {
    char magic[8];
    float scale, stand[3], look[3];
    int32_t look_mode, duration, fade_in, fade_out, path_n, look_n, trig_n, seq_frames[4];
    float seq_rate[4];
    pod_trig trig[8];
    pod_snd snd[6];
    float path[64][3], lpath[64][3];
} pod_data;
typedef char pod_size_check[sizeof(pod_data) == POD_FILE ? 1 : -1];

enum { POD_IDLE, POD_WALKING, POD_CLOSING, POD_MENU, POD_FLY, POD_OPENING };
typedef struct {
    float at[3], yaw;
    int prop, walls, glow, coll[POD_COLL_MAX];
    float csph[POD_COLL_MAX][4]; /* 3.9.5: each collider's bounding sphere and grid cells (+0xA4) as set */
    uint32_t creg[POD_COLL_MAX];
} pod_place;

static pod_data g_pod;
static int g_pods_on;                    /* uya_pod=1 and imports/pod read */
static int g_pod_snd[6] = {-1, -1, -1, -1, -1, -1};
static pod_place g_pp[STATIONS_A_LEVEL];
static int g_pp_n;
static int g_pod_k = -1, g_pod_st, g_pod_ticks, g_pod_wait, g_pod_picked, g_pod_anim, g_pod_trig_done;
static int g_pod_sparks, g_pod_fly, g_pod_cam_ok, g_pod_hold, g_pod_released;
static float g_pod_fade, g_pod_s, g_pod_len, g_pod_seg[64], g_pod_lseg_len, g_pod_lseg[64];
static uint32_t g_pod_loop, g_pod_gv, g_pod_rand = 0x2545F491u;
static float g_pod_phase;                /* the glow's pulse */
static float g_pod_cscale;               /* 3.9.5: the colliders' scale this level (0 none yet, below 0 none here) */
static int g_pod_remake;                 /* 3.9.5: frames before a collider is tried again */
static unsigned char g_pod_cfile[12 + POD_COLL_MAX * (4 + POD_COLL_PIECE)];
static int g_pod_cn, g_pod_coff[POD_COLL_MAX], g_pod_clen[POD_COLL_MAX];
static uint32_t g_pod_cat[POD_COLL_MAX]; /* the pieces in game memory */

static float pod_hz(void) { return D == &DISCS[2] ? 50.0f : 60.0f; }
static float pod_frames(void) { return (float)g_pod_ticks * 60.0f / pod_hz(); } /* 60 Hz frames in this state */
static float pod_wrap(float a) {
    while (a > POD_PI) a -= 2.0f * POD_PI;
    while (a < -POD_PI) a += 2.0f * POD_PI;
    return a;
}
static float pod_sin(float x) {
    float q;
    x = pod_wrap(x);
    if (x > POD_PI * 0.5f) x = POD_PI - x;
    else if (x < -POD_PI * 0.5f) x = -POD_PI - x;
    q = x * x;
    return x * (1.0f - q / 6.0f * (1.0f - q / 20.0f * (1.0f - q / 42.0f * (1.0f - q / 72.0f))));
}
static float pod_cos(float x) { return pod_sin(x + POD_PI * 0.5f); }
static float pod_atan2(float y, float x) {
    float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, a, s, r;
    if (ax == 0.0f && ay == 0.0f) return 0.0f;
    a = ax < ay ? ax / ay : ay / ax;
    s = a * a;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = POD_PI * 0.5f - r;
    if (x < 0) r = POD_PI - r;
    return y < 0 ? -r : r;
}
static float pod_sqrt(float v) {
    float r = v > 1.0f ? v : 1.0f;
    int k;
    if (v <= 0.0f) return 0.0f;
    for (k = 0; k < 20; k++) r = 0.5f * (r + v / r);
    return r;
}
static float pod_rand(float lo, float hi) {
    g_pod_rand = g_pod_rand * 1664525u + 1013904223u;
    return lo + (hi - lo) * (float)(g_pod_rand >> 8) * (1.0f / 16777216.0f);
}

static uint32_t pod_u32(const unsigned char* b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

/* imports/pod/pod_coll.bin (msf_pod.py's COLL_FORMAT): each piece a moby collision blob with no joints and no
 * primitives, its sizes, vertex count (even) and faces' corners checked; none read leaves the pods without collision. */
static void pod_coll_read(void) {
    int n = mf_read("imports/pod/pod_coll.bin", g_pod_cfile, sizeof g_pod_cfile), k, at = 12, i;
    g_pod_cn = 0;
    if (n < 12 || !same_start((const char*)g_pod_cfile, "MSFCOL1") || pod_u32(g_pod_cfile + 8) < 1 ||
        pod_u32(g_pod_cfile + 8) > POD_COLL_MAX) {
        WARN("Up Your Arsenal Armor Vendor: imports/pod/pod_coll.bin is missing or not this version's: the pods have "
             "no collision");
        return;
    }
    for (k = 0; k < (int)pod_u32(g_pod_cfile + 8); k++) {
        const unsigned char* b;
        uint32_t len, faces, verts;
        if (at + 4 > n) break;
        len = pod_u32(g_pod_cfile + at), b = g_pod_cfile + at + 4;
        if (len < 0x10 || len > POD_COLL_PIECE || (len & 3) || at + 4 + (int)len > n) break;
        faces = pod_u32(b + 8), verts = pod_u32(b + 12);
        if (pod_u32(b) || pod_u32(b + 4) || !faces || !verts || (faces & 3) || (verts & 15) || 0x10 + faces + verts != len)
            break;
        for (i = 0; i < (int)faces; i += 4)
            if (b[0x10 + verts + i] >= verts / 8 || b[0x11 + verts + i] >= verts / 8 || b[0x12 + verts + i] >= verts / 8)
                break;
        if (i < (int)faces) break;
        g_pod_coff[k] = at + 4, g_pod_clen[k] = (int)len;
        at += 4 + (int)len;
    }
    if (k != (int)pod_u32(g_pod_cfile + 8)) {
        WARN("Up Your Arsenal Armor Vendor: imports/pod/pod_coll.bin is damaged (run the Model Swap Framework Installer again): the pods have no "
             "collision");
        return;
    }
    g_pod_cn = k;
}

/* The files (once, at load): imports/pod/pod.bin and the sounds; the setting read before. */
static void pods_init(int wanted) {
    int k, n;
    g_pods_on = 0;
    if (!wanted) return;
    n = mf_read("imports/pod/pod.bin", (char*)&g_pod, POD_FILE);
    if (n != POD_FILE || !same_start(g_pod.magic, "MSFPOD3") || g_pod.path_n < 2 || g_pod.path_n > 64 ||
        g_pod.look_n < 0 || g_pod.look_n > 64 || g_pod.trig_n < 0 || g_pod.trig_n > 8 || !(g_pod.scale > 0.0f) ||
        g_pod.duration <= 0) {
        WARN("Up Your Arsenal Armor Vendor: imports/pod is missing or not this version's (run the Model Swap Framework Installer again): the "
             "Cosmetics Stations stay");
        return;
    }
    if (g_api->size < offsetof(openrac_api, prop_animate) + sizeof(void*) || !g_api->prop_create || !g_api->prop_animate) {
        WARN("Up Your Arsenal Armor Vendor: this OpenRAC draws no animated props (update it): the Cosmetics Stations stay");
        return;
    }
    for (k = 0; k < 6; k++) {
        static const char* const FILES[6] = {"imports/pod/pod_0.wav", "imports/pod/pod_1.wav", "imports/pod/pod_2.wav",
                                             "imports/pod/pod_3.wav", "imports/pod/pod_4.wav", "imports/pod/pod_5.wav"};
        g_pod_snd[k] = g_pod.snd[k].has && g_api->sound_load ? g_api->sound_load(g_mod, FILES[k]) : -1;
    }
    for (k = 0, g_pod_len = 0.0f; k + 1 < g_pod.path_n; k++) { /* each part of the path, and the whole */
        float dx = g_pod.path[k + 1][0] - g_pod.path[k][0], dy = g_pod.path[k + 1][1] - g_pod.path[k][1],
              dz = g_pod.path[k + 1][2] - g_pod.path[k][2];
        g_pod_len += g_pod_seg[k] = pod_sqrt(dx * dx + dy * dy + dz * dz);
    }
    for (k = 0, g_pod_lseg_len = 0.0f; k + 1 < g_pod.look_n; k++) {
        float dx = g_pod.lpath[k + 1][0] - g_pod.lpath[k][0], dy = g_pod.lpath[k + 1][1] - g_pod.lpath[k][1],
              dz = g_pod.lpath[k + 1][2] - g_pod.lpath[k][2];
        g_pod_lseg_len += g_pod_lseg[k] = pod_sqrt(dx * dx + dy * dy + dz * dz);
    }
    pod_coll_read();
    g_pods_on = 1;
    logf_(OPENRAC_LOG_INFO, "Up Your Arsenal Armor Vendor: on, a camera path of ", g_pod.path_n, " points");
}

/* Game memory for the vectors the game's functions take (16-aligned, qcopied): goal +0, place +0x10, turns +0x20. */
static uint32_t pod_vectors(void) {
    static char text[96];
    uint32_t a, k;
    for (k = 0; k < sizeof text - 1; k++) text[k] = (char)('A' + k % 23); /* like no other text of the mod's */
    text[k] = 0;
    a = g_api->guest_text ? (uint32_t)g_api->guest_text(g_mod, text) : 0;
    return g_pod_gv = a ? (a + 15u) & ~15u : 0;
}
static void pod_vec(uint32_t at, float x, float y, float z) { wrf(at, x), wrf(at + 4, y), wrf(at + 8, z), wrf(at + 12, 0.0f); }

/* A point of the pod's own (its model's axes, the level's units) in the level. */
static void pod_world(const pod_place* p, const float v[3], float out[3]) {
    float c = pod_cos(p->yaw), s = pod_sin(p->yaw);
    out[0] = p->at[0] + c * v[0] - s * v[1];
    out[1] = p->at[1] + s * v[0] + c * v[1];
    out[2] = p->at[2] + v[2];
}

/* Its three props at the sequence's time; the walls shown only out of sequence 0 (open, they stand below the floor). */
static void pod_animate(const pod_place* p, int anim, float t) {
    if (p->prop >= 0) g_api->prop_animate(g_mod, p->prop, anim, t, 0);
    if (p->glow >= 0) g_api->prop_animate(g_mod, p->glow, anim, t, 0);
    if (p->walls >= 0) {
        g_api->prop_animate(g_mod, p->walls, anim, t, 0);
        g_api->prop_hide(g_mod, p->walls, anim == 0);
    }
}

/* The pod's place, turned by its yaw and scaled, as a prop's pose (the glow's: added, tinted by the pulse). */
static void pod_pose(const pod_place* p, int id, int glow) {
    openrac_prop_pose pose;
    float c = pod_cos(p->yaw), s = pod_sin(p->yaw), sc = g_pod.scale;
    int i;
    if (id < 0) return;
    for (i = 0; i < (int)(sizeof pose / 4); i++) ((uint32_t*)&pose)[i] = 0;
    pose.size = sizeof pose;
    pose.flags = OPENRAC_PROP_MATRIX;
    pose.matrix[0] = c * sc, pose.matrix[1] = s * sc, pose.matrix[4] = -s * sc, pose.matrix[5] = c * sc;
    pose.matrix[10] = sc, pose.matrix[15] = 1.0f;
    pose.matrix[12] = p->at[0], pose.matrix[13] = p->at[1], pose.matrix[14] = p->at[2];
    if (glow) { /* moby_colour_pulse's grey (0xA0 to 0x50) over 128, as the glow pass draws, over the clamp's 255/128 */
        float g = (160.0f - 80.0f * (pod_sin(g_pod_phase) * 0.5f + 0.5f)) / 255.0f;
        pose.flags |= OPENRAC_PROP_TINT;
        pose.tint[0] = pose.tint[1] = pose.tint[2] = g, pose.tint[3] = 1.0f;
        pose.blend = OPENRAC_PROP_ADD;
    }
    g_api->prop_pose(g_mod, id, &pose);
}

typedef void (*pod_bounds_fn)(uint32_t moby);

/* The level's pieces of its collision in game memory (guest_text: a text like no other of the mod's, as long as the
 * piece and 15 to align it, then written over), its vertices from the pod's scale to `scale`. */
static int pod_coll_write(float scale) {
    float f = g_pod.scale / scale;
    int k, i;
    for (k = 0; k < g_pod_cn; k++) {
        static char text[POD_COLL_PIECE + 16];
        const unsigned char* b = g_pod_cfile + g_pod_coff[k];
        uint32_t a, verts = pod_u32(b + 12), len = (uint32_t)g_pod_clen[k];
        for (i = 0; i < (int)len + 15; i++) text[i] = (char)('a' + (i * 7 + k * 11 + 5) % 26);
        text[i] = 0;
        a = g_api->guest_text ? (uint32_t)g_api->guest_text(g_mod, text) : 0;
        if (!a) return 0; /* (the port's string region, past the game's RAM: the game reads it as its own) */
        g_pod_cat[k] = a = (a + 15u) & ~15u;
        for (i = 0; i < 0x10; i += 4) wr32(a + (uint32_t)i, pod_u32(b + i));
        for (i = 0; i < (int)verts; i += 8) { /* s16 x, y, z, 0 */
            int n;
            for (n = 0; n < 3; n++) {
                float v = (float)(int16_t)(b[0x10 + i + 2 * n] | b[0x11 + i + 2 * n] << 8) * f;
                wr16(a + 0x10u + (uint32_t)(i + 2 * n), (uint16_t)(int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f));
            }
            wr16(a + 0x16u + (uint32_t)i, 0);
        }
        for (i = 0x10 + (int)verts; i < (int)len; i += 4) wr32(a + (uint32_t)i, pod_u32(b + i));
    }
    return 1;
}

/* Whether a bounding sphere (centre c and radius r for a scale of 1, the pod's axes) at `scale` holds every vertex. */
static int pod_coll_held(const float c[3], float r, float scale) {
    int k, i;
    for (k = 0; k < g_pod_cn; k++) {
        const unsigned char* b = g_pod_cfile + g_pod_coff[k];
        uint32_t verts = pod_u32(b + 12);
        for (i = 0; i < (int)verts; i += 8) {
            float d2 = 0.0f;
            int n;
            for (n = 0; n < 3; n++) {
                float v = (float)(int16_t)(b[0x10 + i + 2 * n] | b[0x11 + i + 2 * n] << 8) * g_pod.scale / 1024.0f - c[n] * scale;
                d2 += v * v;
            }
            if (d2 > r * scale * r * scale * 0.95f) return 0;
        }
    }
    return 1;
}

/* 3.9.5: its bounding sphere and grid cells as set, kept to tell when they change. */
static void pod_coll_mark(pod_place* p, int k, uint32_t m) {
    int n;
    for (n = 0; n < 4; n++) p->csph[k][n] = rdf(m + 4u * (uint32_t)n);
    p->creg[k] = rd32(m + 0xA4);
}
static int pod_coll_same(const pod_place* p, int k, uint32_t m) {
    int n;
    for (n = 0; n < 4; n++)
        if (rdf(m + 4u * (uint32_t)n) != p->csph[k][n]) return 0;
    return rd32(m + 0xA4) == p->creg[k];
}

/* A hidden, driven Megacorp Vendor at the pod with piece k of its collision; its slot, or -1. */
static int pod_collider(pod_place* p, int k, float scale) {
    openrac_moby pose;
    uint32_t m;
    int i, slot;
    pod_bounds_fn bounds = (pod_bounds_fn)g_api->function_at(POD_BOUNDS[D - DISCS]);
    if (!bounds) return -1;
    for (i = 0; i < (int)(sizeof pose / 4); i++) ((uint32_t*)&pose)[i] = 0;
    pose.size = sizeof pose;
    pose.position[0] = p->at[0], pose.position[1] = p->at[1], pose.position[2] = p->at[2];
    pose.rotation[2] = p->yaw;
    pose.scale = scale;
    slot = g_api->moby_spawn(g_mod, POD_COLL_CLASS, &pose);
    if (slot < 0) return -1;
    m = moby_addr(slot);
    wr32(m + 0x64, 0); /* 3.2.3: no update ever (the game runs none for 0): driven alone, a pod made before the level's
                        * load counter moves on loses its drive, and the vendor's own update ran (its beam, logo, prompt
                        * and menu; on Oozla its camera) */
    g_api->moby_hide(g_mod, slot, 1);
    wr32(m + 0x98, g_pod_cat[k]); /* its collision */
    if ((int32_t)rd32(m + 0x9C) < 0) wr32(m + 0x9C, 0); /* its primitives' mask: triangles only when not negative */
    bounds(m); /* its rows, bounding sphere and collision grid cells, at its place and scale */
    pod_coll_mark(p, k, m);
    return slot;
}

/* 3.9.5: a collider of the pod's posed and put in the grid again (the game moved its sphere or cells: its walk-through
 * floor), driven again (a drive set before the level's load counter moved on lapses). */
static void pod_coll_fix(pod_place* p, int k, float scale) {
    openrac_moby pose;
    uint32_t m = moby_addr(p->coll[k]);
    int i;
    pod_bounds_fn bounds = (pod_bounds_fn)g_api->function_at(POD_BOUNDS[D - DISCS]);
    if (!bounds) return;
    for (i = 0; i < (int)(sizeof pose / 4); i++) ((uint32_t*)&pose)[i] = 0;
    pose.size = sizeof pose;
    pose.position[0] = p->at[0], pose.position[1] = p->at[1], pose.position[2] = p->at[2];
    pose.rotation[2] = p->yaw, pose.scale = scale;
    if (g_api->moby_drive) g_api->moby_drive(g_mod, p->coll[k], 1);
    g_api->moby_pose(g_mod, p->coll[k], &pose);
    if ((int32_t)rd32(m + 0x9C) < 0) wr32(m + 0x9C, 0);
    bounds(m);
    pod_coll_mark(p, k, m);
}

/* The pod's collision on its hidden vendors; the scale the first finds for them all (`scale` 0: find it). */
static float pod_colliders(pod_place* p, float scale) {
    int k;
    for (k = 0; k < POD_COLL_MAX; k++) p->coll[k] = -1;
    if (!g_pod_cn || !g_api->moby_spawn || !g_api->moby_hide || !g_api->function_at) return scale;
    if (!(scale > 0.0f)) { /* the class's bounding sphere (frame 0x42 of class +0x48's table), for a scale of 1 */
        int slot = pod_collider(p, 0, g_pod.scale);
        uint32_t m, cls, tb;
        float c[3] = {0.0f, 0.0f, 0.0f}, r = 0.0f;
        int frame, n;
        if (slot < 0) {
            WARN("Up Your Arsenal Armor Vendor: no hidden vendor for its collision here (no Megacorp Vendor class or no "
                 "room): the pods have no collision");
            return -1.0f;
        }
        m = moby_addr(slot), cls = rd32(m + 0x24), frame = rd8(m + 0x42);
        tb = in_ram(cls) ? rd32(cls + 0x48 + 4u * (uint32_t)(frame == 255 ? 0 : frame)) : 0;
        if (in_ram(tb)) for (n = 0; n < 3; n++) c[n] = rdf(tb + 4u * (uint32_t)n) / 1024.0f;
        if (in_ram(tb)) r = rdf(tb + 12) / 1024.0f;
        scale = g_pod.scale;
        for (n = 0; n < 80 && r > 0.0f && !pod_coll_held(c, r, scale); n++) scale *= 1.1f;
        if (!(r > 0.0f) || n == 80) WARN("Up Your Arsenal Armor Vendor: the hidden vendors' bounds don't hold the pod: "
                                         "some of its collision may not be found");
        if (!pod_coll_write(scale)) {
            WARN("Up Your Arsenal Armor Vendor: no game memory for its collision (the mod's text memory is full)");
            g_api->moby_kill(g_mod, slot);
            return -1.0f;
        }
        m = moby_addr(slot);
        if (scale != g_pod.scale) {
            openrac_moby pose;
            int i;
            for (i = 0; i < (int)(sizeof pose / 4); i++) ((uint32_t*)&pose)[i] = 0;
            pose.size = sizeof pose;
            pose.position[0] = p->at[0], pose.position[1] = p->at[1], pose.position[2] = p->at[2];
            pose.rotation[2] = p->yaw, pose.scale = scale;
            g_api->moby_pose(g_mod, slot, &pose);
        }
        wr32(m + 0x98, g_pod_cat[0]);
        ((pod_bounds_fn)g_api->function_at(POD_BOUNDS[D - DISCS]))(m);
        pod_coll_mark(p, 0, m);
        p->coll[0] = slot;
        for (k = 1; k < g_pod_cn; k++) p->coll[k] = pod_collider(p, k, scale);
        logf_(OPENRAC_LOG_INFO, "Up Your Arsenal Armor Vendor: its collision on hidden vendors, ", g_pod_cn, " a pod");
        return scale;
    }
    if (scale < 0.0f) return scale;
    for (k = 0; k < g_pod_cn; k++) p->coll[k] = pod_collider(p, k, scale);
    return scale;
}

/* The level's pods, at the stations' places; 0 while a place facing as the level's vendor waits for it, unless
 * `anyway`. */
static int pods_make(int anyway) {
    int i, k, n = list_mobys();
    float vface = 0.0f, cscale = 0.0f;
    int have = 0, wants = 0;
    for (i = 0; i < n && !have; i++)
        if (g_list[i].oclass == 11 && (g_list[i].flags & OPENRAC_MOBY_PLACED) && !(g_list[i].flags & OPENRAC_MOBY_DEAD))
            vface = g_list[i].rotation[2], have = 1;
    for (k = 0; k < PLACES_N; k++)
        if (PLACES[k].level == g_level && PLACES[k].face >= FACE_VENDOR - 1.0f) wants = 1;
    if (wants && !have && !anyway) return 0;
    g_pp_n = 0, g_pod_cscale = 0.0f, g_pod_remake = 0;
    if (!pod_vectors()) {
        WARN("Up Your Arsenal Armor Vendor: no game memory for it here (the mod's text memory is full)");
        return 1;
    }
    for (k = 0; k < PLACES_N && g_pp_n < STATIONS_A_LEVEL; k++) {
        pod_place* p = &g_pp[g_pp_n];
        float face;
        if (PLACES[k].level != g_level) continue;
        face = PLACES[k].face >= FACE_VENDOR - 1.0f ? vface + (PLACES[k].face - FACE_VENDOR) : PLACES[k].face;
        p->at[0] = PLACES[k].at[0], p->at[1] = PLACES[k].at[1], p->at[2] = PLACES[k].at[2];
        p->yaw = pod_wrap(face + POD_PI);
        p->prop = g_api->prop_create(g_mod, "imports/pod/pod.glb");
        if (p->prop < 0) {
            WARN("Up Your Arsenal Armor Vendor: its model could not be made here");
            continue;
        }
        p->walls = g_api->prop_create(g_mod, "imports/pod/pod_walls.glb");
        p->glow = g_api->prop_create(g_mod, "imports/pod/pod_glow.glb");
        if (p->walls < 0 || p->glow < 0) WARN("Up Your Arsenal Armor Vendor: its walls or screens could not be made here");
        pod_pose(p, p->prop, 0), pod_pose(p, p->walls, 0), pod_pose(p, p->glow, 1);
        pod_animate(p, 0, 0.0f);
        cscale = pod_colliders(p, cscale);
        g_pp_n++;
    }
    g_pod_cscale = cscale;
    if (g_pp_n) logf_(OPENRAC_LOG_INFO, "Up Your Arsenal Armor Vendors here: ", g_pp_n, "");
    return 1;
}

/* A sound of the pod's, as loud as Up Your Arsenal plays it at the camera's distance from the pod. */
static float pod_volume(int k) {
    const pod_snd* s = &g_pod.snd[k];
    float cam[3], d = 0.0f, f, v;
    if (g_pod_k >= 0 && g_api->camera_position && g_api->camera_position(cam) == OPENRAC_HOOK_OK) {
        float dx = cam[0] - g_pp[g_pod_k].at[0], dy = cam[1] - g_pp[g_pod_k].at[1], dz = cam[2] - g_pp[g_pod_k].at[2];
        d = pod_sqrt(dx * dx + dy * dy + dz * dz);
    }
    f = s->far_d > s->near_d ? (s->far_d - d) / (s->far_d - s->near_d) : 1.0f;
    f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
    v = s->vol_far + (s->vol_near - s->vol_far) * f;
    return (v > 1.0f ? 1.0f : v < 0.0f ? 0.0f : v) * s->mix;
}
static uint32_t pod_play(int k, int loop) {
    if (k < 0 || k > 5 || g_pod_snd[k] < 0) return 0;
    return g_api->sound_play(g_mod, g_pod_snd[k], pod_volume(k), 1.0f, loop);
}

/* A sequence of the pod's from its start: its sounds at their frames, its pose; 1 once it has played (the
 * looping sequences 1 and 3 end where they would go round again). */
static int pod_sequence(int anim, int start) {
    int k, frames = g_pod.seq_frames[anim & 3];
    float rate = g_pod.seq_rate[anim & 3] > 0.0f ? g_pod.seq_rate[anim & 3] : 0.5f, step = rate * POD_ANIM;
    float t = pod_frames() / 60.0f, frame = pod_frames() * step, last;
    if (start) g_pod_anim = anim, g_pod_trig_done = 0;
    for (k = 0; k < g_pod.trig_n && k < 8; k++)
        if (g_pod.trig[k].seq == anim && !(g_pod_trig_done & 1 << k) && frame >= g_pod.trig[k].frame) {
            g_pod_trig_done |= 1 << k;
            pod_play(g_pod.trig[k].sound, 0);
        }
    last = frames > 1 ? (float)(frames - 1) / rate / 60.0f : 0.0f; /* its last frame, in the model's time */
    pod_animate(&g_pp[g_pod_k], anim, t * POD_ANIM < last ? t * POD_ANIM : last);
    return frame >= (float)frames;
}

/* He is let go: in state 100 the mode makes him stand again; walking, his goal becomes where he is. */
static void pod_release(void) {
    uint32_t h = HERO_STATE;
    int32_t s = (int32_t)rd32(h + 0x2294);
    if (g_pod_released) return;
    g_pod_released = 1, g_pod_hold = 0;
    if (s == 98 || s == 99) wr32(h + 0x18A0, rd32(h + 0x80)), wr32(h + 0x18A4, rd32(h + 0x84)), wr32(h + 0x18A8, rd32(h + 0x88));
    if (s >= 98 && s <= 100) wr32(h + 0x18B0, 1);
}

static void pod_state(int s) {
    g_pod_st = s, g_pod_ticks = 0;
}

/* Back to waiting, `frames` before it can be used again. */
static void pod_done(int frames) {
    if (g_pod_loop) g_api->sound_stop(g_mod, g_pod_loop), g_pod_loop = 0;
    if (g_pod_k >= 0) pod_animate(&g_pp[g_pod_k], 0, 0.0f);
    pod_release();
    g_pod_k = -1, g_pod_fade = 0.0f, g_pod_fly = 0, g_pod_sparks = 0;
    g_pod_wait = (int)((float)frames * pod_hz() / 60.0f);
    pod_state(POD_IDLE);
}

/* Everything gone with its level (a level load, a death): nothing to let go of, the level made again. */
static void pods_reset(void) {
    if (g_pod_loop) g_api->sound_stop(g_mod, g_pod_loop), g_pod_loop = 0;
    g_pp_n = 0, g_pod_k = -1, g_pod_fade = 0.0f, g_pod_hold = 0, g_pod_wait = 0, g_pod_fly = 0, g_pod_sparks = 0;
    g_pod_cscale = 0.0f, g_pod_remake = 0;
    pod_state(POD_IDLE);
}

/* The camera on the path, d along it: its place and the point it looks at, in the level. */
static void pod_camera(float d, float pos[3], float look[3]) {
    const pod_place* p = &g_pp[g_pod_k];
    float v[3];
    int k = 0;
    float s = d;
    while (k + 2 < g_pod.path_n && s > g_pod_seg[k]) s -= g_pod_seg[k++];
    {
        float f = g_pod_seg[k] > 0.0f ? s / g_pod_seg[k] : 0.0f;
        int n;
        f = f > 1.0f ? 1.0f : f < 0.0f ? 0.0f : f;
        for (n = 0; n < 3; n++) v[n] = g_pod.path[k][n] + (g_pod.path[k + 1][n] - g_pod.path[k][n]) * f;
    }
    pod_world(p, v, pos);
    if (g_pod.look_mode == 1 && g_pod.look_n >= 2) { /* the look path, as far along it as the camera is along its own */
        float l = g_pod_len > 0.0f ? d / g_pod_len * g_pod_lseg_len : 0.0f, f;
        int n;
        k = 0;
        while (k + 2 < g_pod.look_n && l > g_pod_lseg[k]) l -= g_pod_lseg[k++];
        f = g_pod_lseg[k] > 0.0f ? l / g_pod_lseg[k] : 0.0f;
        f = f > 1.0f ? 1.0f : f < 0.0f ? 0.0f : f;
        for (n = 0; n < 3; n++) v[n] = g_pod.lpath[k][n] + (g_pod.lpath[k + 1][n] - g_pod.lpath[k][n]) * f;
        pod_world(p, v, look);
    } else
        pod_world(p, g_pod.look, look);
}

typedef void (*pod_target_fn)(uint32_t goal, int32_t mode, float yaw);
typedef void (*pod_cam5_fn)(uint32_t place, uint32_t turns, int32_t mode, int32_t duration, int32_t flags);
typedef void (*pod_vec_fn)(uint32_t v);
typedef void (*pod_mode_fn)(int32_t mode);
static const uint32_t* const L_TARGET[3] = {L_TARGET_NTSC, L_TARGET_NTSC2, L_TARGET_PAL};
static const uint32_t* const L_CAM5[3] = {L_CAM5_NTSC, L_CAM5_NTSC2, L_CAM5_PAL};
static const uint32_t* const L_CAMPOS[3] = {L_CAMPOS_NTSC, L_CAMPOS_NTSC2, L_CAMPOS_PAL};
static const uint32_t* const L_CAMROT[3] = {L_CAMROT_NTSC, L_CAMROT_NTSC2, L_CAMROT_PAL};
static const uint32_t* const L_CAMMODE[3] = {L_CAMMODE_NTSC, L_CAMMODE_NTSC2, L_CAMMODE_PAL};

/* Camera 5 at the path's point d: its place and its turns (no roll, pitch down positive, yaw), as the game's own
 * scripted cameras aim (Endako's lock: rot[1] = -atan2(dz, across), rot[2] = atan2(dy, dx)). `cut` puts the game on
 * camera 5 there. */
static int pod_aim(float d, int cut) {
    float pos[3], look[3], dx, dy, dz;
    pod_cam5_fn cam5 = (pod_cam5_fn)level_fn(L_CAM5[D - DISCS]);
    pod_vec_fn place = (pod_vec_fn)level_fn(L_CAMPOS[D - DISCS]), turn = (pod_vec_fn)level_fn(L_CAMROT[D - DISCS]);
    if (!g_pod_gv || !cam5 || !place || !turn) return 0;
    pod_camera(d, pos, look);
    dx = look[0] - pos[0], dy = look[1] - pos[1], dz = look[2] - pos[2];
    pod_vec(g_pod_gv + 0x10, pos[0], pos[1], pos[2]);
    pod_vec(g_pod_gv + 0x20, 0.0f, -pod_atan2(dz, pod_sqrt(dx * dx + dy * dy)), pod_atan2(dy, dx));
    if (cut) cam5(g_pod_gv + 0x10, g_pod_gv + 0x20, 1, 0, 0);
    place(g_pod_gv + 0x10);
    turn(g_pod_gv + 0x20);
    return 1;
}

/* The smoke ring (phoenix_station_ring_particles, func_L03_003C8918; 3.9.0: drawn, as the game's own particles). Up
 * Your Arsenal makes, at a quarter of 16 points 1.05 round the pod each frame, a puff rising (NTSC-U: a random way
 * 0.0033 to 0.0067 a frame, up 0.0217 to 0.0267 more), 0.1 to 0.25 across, living 15 to 30 frames, turning -8 to 8 (of
 * 256) a frame, white, fading in to alpha 0x60 over half its life and out over the rest (particle_spawn_spin). Going
 * Commando has that puff: part_spawn_smoke makes one of its smoke pictures, and it is made a fading puff
 * (PARTICLE_FADING_PUFF, fading in to max_alpha over fade_in_time, then out over the rest: part_update_fading_puff's
 * state 3), with those values. Before, it asked for OpenRAC's smoke (particle_spawn_ex), which Going Commando hasn't.
 * PAL's frames are 50 a second: each moves 1.2 times as far, and lives 5/6 as many. */
#define POD_PUFF_TYPE 23 /* PARTICLE_FADING_PUFF */
static const uint32_t POD_SMOKE[3] = {0x002C0CC0u, 0x002C1BE0u, 0x002C19C0u}; /* part_spawn_smoke */
typedef uint32_t (*pod_smoke_fn)(uint32_t position, uint32_t velocity, uint8_t flags, uint32_t owner);
static void pod_ring(void) {
    const pod_place* p = &g_pp[g_pod_k];
    pod_smoke_fn smoke = (pod_smoke_fn)g_api->function_at(POD_SMOKE[D - DISCS]);
    float k = 60.0f / pod_hz();
    openrac_gaddr saved = 0, at;
    int i, n;
    if (!smoke) return;
    at = g_api->stack_push(32, &saved); /* its place, then its way */
    for (i = 0; i < 16; i++) {
        float a = (float)i * 2.0f * POD_PI / 16.0f, dir = pod_rand(-POD_PI, POD_PI), up = pod_rand(-1.0f, 1.0f),
              len = pod_rand(0.0033333f, 0.0066667f), across = pod_sqrt(1.0f - up * up), v[3];
        int life = (int)pod_rand(15.0f, 31.0f);
        uint32_t q;
        if ((g_pod_ticks & 3) != (i & 3)) continue;
        if (life > 30) life = 30;
        if (k > 1.1f) life = (life * 5 + 2) / 6; /* PAL, as Up Your Arsenal's PAL disc */
        v[0] = pod_cos(dir) * across * len * k, v[1] = pod_sin(dir) * across * len * k;
        v[2] = (up * len + pod_rand(0.0216667f, 0.0266667f)) * k;
        wrf(at, p->at[0] + pod_cos(a) * 1.05f), wrf(at + 4, p->at[1] + pod_sin(a) * 1.05f), wrf(at + 8, p->at[2]), wrf(at + 12, 0.0f);
        for (n = 0; n < 4; n++) wrf(at + 16u + 4u * (uint32_t)n, n < 3 ? v[n] : 0.0f);
        q = smoke(at, at + 16, 5, 0);
        if (!in_ram(q)) break; /* none free */
        wr8(q, POD_PUFF_TYPE);           /* the smoke's picture, facing and blend kept (0x44: by its alpha) */
        wr32(q + 4, 0x00FFFFFFu);        /* white, none yet */
        wr16(q + 0xA, (uint16_t)life);
        wrf(q + 0xC, pod_rand(0.1f, 0.25f) * 210000.0f);
        wr32(q + 0x20, 0x00FFFFFFu);     /* its colour */
        wr32(q + 0x24, 3);               /* fades in to max_alpha */
        wr8(q + 0x28, (uint8_t)((int)pod_rand(0.0f, 17.0f) - 8)), wr8(q + 0x29, 0);
        wr8(q + 0x2A, 0x60), wr8(q + 0x2B, (uint8_t)life);
        wrf(q + 0x2C, 1.0f);             /* its size kept */
        for (n = 0; n < 3; n++) wrf(q + 0x30u + 4u * (uint32_t)n, v[n]);
        wrf(q + 0x3C, (float)life * 0.5f);
    }
    g_api->stack_pop(saved);
}

/* The flythrough's camera, a tick: 0 fading to black, 1 on the path (fading in), 2 fading to black at its end,
 * 3 behind Ratchet again (fading in), 4 done. */
static void pod_fly_tick(void) {
    float step = POD_FADE * 60.0f / pod_hz();
    if (g_pod_fly == 0) {
        if (g_pod.fade_in && (g_pod_fade += step) < 1.0f) return;
        g_pod_fade = g_pod.fade_in ? 1.0f : 0.0f;
        g_pod_s = 0.0f;
        g_pod_cam_ok = pod_aim(0.0f, 1);
        if (!g_pod_cam_ok) WARN("Up Your Arsenal Armor Vendor: the game's camera functions aren't in this level: no camera path");
        g_pod_fly = 1;
        return;
    }
    if (g_pod_fly == 1) {
        if (g_pod.fade_in && (g_pod_fade -= step) < 0.0f) g_pod_fade = 0.0f;
        g_pod_s += g_pod_len * 60.0f / ((float)g_pod.duration * pod_hz());
        if (g_pod_cam_ok) pod_aim(g_pod_s < g_pod_len ? g_pod_s : g_pod_len, 0);
        if (g_pod_s >= g_pod_len) g_pod_fly = 2;
        return;
    }
    if (g_pod_fly == 2) {
        if (g_pod.fade_out && (g_pod_fade += step) < 1.0f) return;
        g_pod_fade = g_pod.fade_out ? 1.0f : 0.0f;
        if (g_pod_cam_ok) {
            pod_mode_fn back = (pod_mode_fn)level_fn(L_CAMMODE[D - DISCS]);
            if (back) back(0);
        }
        pod_release(); /* the flythrough's end lets him go (hero_change_state(0, 1)) */
        g_pod_fly = 3;
        return;
    }
    if (g_pod_fly == 3 && (g_pod_fade -= 60.0f / (POD_FADE_BACK * pod_hz())) <= 0.0f) g_pod_fade = 0.0f, g_pod_fly = 4;
}

/* The vendor menu (game mode 5) opened from a pod: the vendor OpenVendorMenu makes for it by the camera (a portable
 * one: no vendor was given, g_vendor_menu_state +0x60; the vendor +0x28) hidden from drawing, each frame, as the game
 * hides one; its sounds stay its own. It goes with the menu. */
static void pods_vendor_hide(void) {
    uint32_t v, m;
    int slot;
    if (!g_pods_on || g_pod_st != POD_MENU || !g_api->moby_hide || !g_api->moby_slot_of) return;
    v = vendor_at();
    if (!in_ram(v) || !rd32(v + 0x60) || !in_ram(m = rd32(v + 0x28)) || rd16(m + 0xAA) != 11) return;
    if ((slot = g_api->moby_slot_of(m)) >= 0 && !(rd16(m + 0x34) & 1)) g_api->moby_hide(g_mod, slot, 1);
}

/* While it holds him: true for the pad (nothing of it reaches the game). */
static int pods_holding(void) { return g_pods_on && g_pod_hold && g_pod_st != POD_MENU; }

/* The pad, while it holds him: every button let go, both sticks centred, no pressure. */
static void pods_pad(uint8_t* report, int size) {
    int k;
    if (!pods_holding() || (int32_t)rd32(A_GAME_MODE) != 0) return;
    report[0] = report[1] = 0xFF;
    for (k = 2; k < size && k < 6; k++) report[k] = 0x80;
    for (k = 6; k < size && k < 18; k++) report[k] = 0;
}

/* The screen's black over the picture (the flythrough's fades). */
static void pods_overlay(const openrac_overlay* o) {
    uint32_t a;
    if (!g_pods_on || g_pod_fade <= 0.0f) return;
    if (o->size >= offsetof(openrac_overlay, phase) + sizeof o->phase && o->phase != OPENRAC_OVERLAY_PLAYING) return;
    a = (uint32_t)(g_pod_fade * 255.0f + 0.5f);
    o->rect(o->context, -1024.0f, -448.0f, 2560.0f, 1344.0f, a > 255u ? 255u : a);
}

/* In play: the pods made, the one in use run, the prompt of the one he is in. */
static void pods_frame(int mode, int press) {
    int k, playing = 1;
    float at[3], face;
    {
        openrac_play_status ps;
        ps.size = sizeof ps;
        if (g_api->play_status(&ps) == OPENRAC_HOOK_OK && ps.phase != OPENRAC_PLAY_PLAYING) playing = 0;
    }
    g_near = -1;
    if (!g_pp_n && g_st_wait > 0 && pods_make(--g_st_wait == 0)) g_st_wait = 0;
    if (!g_pp_n) return;
    if (g_pod_remake > 0) g_pod_remake--;
    for (k = 0; k < g_pp_n; k++) { /* 3.2.3: its hidden vendors kept without an update and hidden, while still its */
        int c;
        for (c = 0; c < g_pod_cn && c < POD_COLL_MAX; c++) {
            uint32_t m;
            if (g_pp[k].coll[c] >= 0) {
                m = moby_addr(g_pp[k].coll[c]);
                if (rd16(m + 0xAA) == POD_COLL_CLASS && rd32(m + 0x98) == g_pod_cat[c] && rd8(m + 0x20) < 0x80) {
                    if (rd32(m + 0x64)) wr32(m + 0x64, 0);
                    if (!(rd16(m + 0x34) & 1)) g_api->moby_hide(g_mod, g_pp[k].coll[c], 1);
                    if (!pod_coll_same(&g_pp[k], c, m)) pod_coll_fix(&g_pp[k], c, g_pod_cscale); /* 3.9.5 */
                    continue;
                }
                g_pp[k].coll[c] = -1; /* 3.9.5: gone (deleted, or its slot another moby's now): made again */
            }
            if (g_pod_cscale > 0.0f && !g_pod_remake && (g_pp[k].coll[c] = pod_collider(&g_pp[k], c, g_pod_cscale)) < 0)
                g_pod_remake = 60; /* no room now: tried again in a second */
        }
    }
    if (playing) { /* the screens' pulse */
        g_pod_phase = pod_wrap(g_pod_phase + POD_PULSE * 60.0f / pod_hz());
        for (k = 0; k < g_pp_n; k++) pod_pose(&g_pp[k], g_pp[k].glow, 1);
    }
    if (g_pod_hold) wr16(HERO_STATE + 0x222, 3);
    if (g_pod_st != POD_IDLE && mode == 0 && playing) g_pod_ticks++;
    switch (g_pod_st) {
    case POD_IDLE:
        if (g_pod_wait > 0 && playing) g_pod_wait--;
        if (!playing || mode != 0 || g_pod_wait > 0 || g_sess || rd8(A_HERO_CHAR) != 0 || !hero_pose(at, &face)) return;
        for (k = 0; k < g_pp_n; k++) {
            float dx = g_pp[k].at[0] - at[0], dy = g_pp[k].at[1] - at[1], dz = g_pp[k].at[2] - at[2], t;
            if (dx * dx + dy * dy >= POD_REACH2 || dz > 2.0f || dz < -2.0f) continue;
            t = pod_wrap(face - g_pp[k].yaw);
            if (t <= -POD_PI * 0.5f || t >= POD_PI * 0.5f) continue;
            {
                notice_fn notice = (notice_fn)level_fn(D->notice);
                g_near = k;
                if (notice && notice(1, D->armor_prompt, 1) && press) { /* Triangle: he walks in */
                    pod_target_fn walk = (pod_target_fn)level_fn(L_TARGET[D - DISCS]);
                    float goal[3];
                    g_pod_k = k, g_pod_hold = 1, g_pod_released = 0, g_pod_picked = 0;
                    pod_world(&g_pp[k], g_pod.stand, goal);
                    if (walk && g_pod_gv) {
                        pod_vec(g_pod_gv, goal[0], goal[1], goal[2]);
                        walk(g_pod_gv, 0, g_pp[k].yaw);
                        pod_state(POD_WALKING);
                    } else
                        pod_state(POD_CLOSING), pod_sequence(1, 1);
                    LOG("Up Your Arsenal Armor Vendor: in");
                }
            }
            return;
        }
        return;
    case POD_WALKING: {
        int32_t s = (int32_t)rd32(HERO_STATE + 0x2294);
        uint32_t body = rd32(HERO_STATE + 0x2290);
        if (s == 100 && in_ram(body) && rd8(body + 0x42) == rd8(body + 0x43)) { /* there, his turn settled */
            pod_state(POD_CLOSING);
            pod_sequence(1, 1);
        } else if (pod_frames() >= (float)POD_WALK || (g_pod_ticks > 2 && (s < 98 || s > 100)))
            pod_done(POD_AFTER); /* he didn't get there (or was moved off) */
        return;
    }
    case POD_CLOSING:
        if (mode != 0 || !playing || !pod_sequence(1, 0)) return;
        pod_state(POD_MENU);
        pod_sequence(2, 1);
        {
            request_fn request = (request_fn)level_fn(L_REQUEST);
            g_sess = SESS_LOOK;
            g_sess_written = 0;
            g_sess_wait = 120;
            if (!request || request(5, 1, 3, 0, 0) != 0) {
                g_sess = SESS_NONE;
                WARN("Up Your Arsenal Armor Vendor: the menu didn't open");
            }
        }
        return;
    case POD_MENU:
        if (g_sess || mode != 0) return; /* the menu up, or still to close */
        if (g_pod_picked) { /* the look on him, inside: the sounds, the ring, the camera */
            pod_state(POD_FLY);
            g_pod_fly = 0, g_pod_sparks = 1;
            pod_play(5, 0);
            g_pod_loop = pod_play(4, 1);
        } else {
            pod_state(POD_OPENING);
            pod_sequence(3, 1);
        }
        return;
    case POD_FLY:
        if (mode != 0 || !playing) return;
        if (g_pod_sparks) {
            pod_ring();
            if (g_pod_loop) g_api->sound_set(g_mod, g_pod_loop, pod_volume(4), 1.0f);
            if (pod_frames() >= (float)POD_SPARKS) { /* it opens */
                g_pod_sparks = 0;
                if (g_pod_loop) g_api->sound_stop(g_mod, g_pod_loop), g_pod_loop = 0;
                g_pod_ticks = 0;
                pod_sequence(3, 1);
            }
        } else if (g_pod_anim == 3 && pod_sequence(3, 0)) {
            g_pod_anim = 0;
            pod_animate(&g_pp[g_pod_k], 0, 0.0f);
        }
        pod_fly_tick();
        if (g_pod_fly == 4 && !g_pod_sparks && g_pod_anim == 0) pod_done(POD_AFTER_PICK);
        return;
    case POD_OPENING:
        if (mode != 0 || !playing || !pod_sequence(3, 0)) return;
        pod_done(POD_AFTER);
        return;
    }
}
