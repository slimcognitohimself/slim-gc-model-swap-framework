/* saber.h (3.5.0): Up Your Arsenal's double-edged lightsaber as the Omniwrench 12000's look (the ship's wrench menu; 3.8.0:
 * a replacer of its own there, drawn over whichever Omniwrench is held, its damage that one's).
 *
 * UYA draws it in two parts (rac3-decomp bolt_shot_update.c): a moby on the wrench's place and axes (wrench_blade_update
 * copies the wrench moby's position and rows +0xC0..+0xE0, scale its class's x 0.3), whose model is the hilt; and the
 * blades, beams drawn each frame from its points (wrench_blade_draw), with a trail behind blade B's tip
 * (wrench_blade_record_trail, fx_trail). Here Import Looks makes the hilt and both blades one model in the wrench's model
 * units (msf_saber.py), drawn for the wrench's class (71) in the world while the lightsaber is picked:
 *   - the blades' vertices are glow vertices (light slot -2): with the wrench's mode bit 0x10 and its glow word (+0x78)
 *     0x80808080, the port draws them unlit in their picture's colours (MobyProc's glow list; mesh.vert);
 *   - the trail: blade B's tip each tick, with a point between it and the last turned about Ratchet (as UYA records it),
 *     drawn on the overlay as light added (OPENRAC_OVERLAY_BLEND_ADD), from UYA's head colour (0x4096006B: RGB 6B 00 96,
 *     half alpha) to its tail (0x00450030, none), across from the tip past it to back down the blade (UYA's +0.75 and
 *     -2.75 on its 3.5 swinging blade, as shares of this one), in the finish's colour for Gold and Platinum.
 * The model is in the finish worn (its pictures made in it), so the wrench's material (rewards.h) is left off. */

#define SB_CLASS 71
#define SB_RING 16                              /* trail points: a tick's tip and the point before it, 8 ticks */
static const uint8_t SB_GLOW[3][3] = {{0x6B, 0x00, 0x96}, {0xD9, 0xA1, 0x22}, {0xC0, 0xD4, 0xFF}};
static int g_sb_model[3] = {-1, -1, -1}, g_sb_drawn = -1, g_sb_image, g_sb_n, g_sb_head;
static uint32_t g_sb_loads = 0xFFFFFFFFu, g_sb_moby, g_sb_keep_glow;
static uint16_t g_sb_keep_bit;
static float g_sb_ring[SB_RING][3], g_sb_u[3], g_sb_len; /* world points; blade B's way and length in the world now */

static int saber_wanted(void) { return g_saber[wr_challenge() ? 1 : 0] && g_saber_glb[0][0] && g_saber_bl_ok; }
static int saber_active(void) { return saber_wanted() && g_chain_len > 0 && (unsigned)(current_pos() - base_pos()) <= 2u; }

/* The wrench moby (class 71): its address, 0 none. */
static uint32_t sb_wrench(void) {
    int n = list_mobys(), i;
    for (i = 0; i < n; i++)
        if (g_list[i].oclass == SB_CLASS && g_list[i].slot >= 0) return moby_addr(g_list[i].slot);
    return 0;
}

/* A point of the wrench's model in the world: its position + its scale x its rows (the model's axes), as the port places
 * it (profile.cpp scaled_axes). */
static void sb_world(uint32_t m, const float l[3], float out[3]) {
    float s = rdf(m + 0x2C);
    int k;
    for (k = 0; k < 3; k++)
        out[k] = rdf(m + 0x10 + 4u * (uint32_t)k) +
                 s * (l[0] * rdf(m + 0xC0 + 4u * (uint32_t)k) + l[1] * rdf(m + 0xD0 + 4u * (uint32_t)k) + l[2] * rdf(m + 0xE0 + 4u * (uint32_t)k));
}

static void sb_glow_off(void) { /* the wrench's mode bit and glow word as they were */
    if (g_sb_moby && in_ram(g_sb_moby) && rd16(g_sb_moby + 0xAA) == SB_CLASS) {
        wr16(g_sb_moby + 0x34, (uint16_t)((rd16(g_sb_moby + 0x34) & ~0x10u) | g_sb_keep_bit));
        wr32(g_sb_moby + 0x78, g_sb_keep_glow);
    }
    g_sb_moby = 0;
}

static void saber_off(void) {
    openrac_moby_model m;
    int i;
    sb_glow_off();
    g_sb_n = 0;
    if (g_sb_drawn < 0) return;
    m.size = sizeof m, m.flags = 0, m.model = -1;
    for (i = 0; i < 16; i++) m.matrix[i] = i % 5 == 0 ? 1.0f : 0.0f;
    g_api->moby_model_class(g_mod, SB_CLASS, OPENRAC_MODEL_WORLD, &m);
    g_sb_drawn = -1;
    LOG("lightsaber: off");
}

static void saber_frame(int level) {
    openrac_play_status ps;
    openrac_moby_model mm;
    uint32_t m;
    int f, i, k;
    float tip[3], base[3], lt[3], lb[3], d;
    ps.size = sizeof ps;
    if (level < 0 || !saber_active() || g_api->play_status(&ps) != OPENRAC_HOOK_OK) {
        saber_off();
        return;
    }
    if (ps.loads != g_sb_loads) { /* a new level: its models, overrides and mobys are new */
        for (g_sb_loads = ps.loads, i = 0; i < 3; i++) g_sb_model[i] = -1;
        g_sb_drawn = -1, g_sb_moby = 0, g_sb_n = 0;
    }
    f = finish_worn();
    if (!g_saber_glb[f][0]) f = 0;
    if (g_sb_drawn != f) {
        if (g_sb_model[f] == -1 && (g_sb_model[f] = g_api->model_create(g_mod, g_saber_glb[f])) < 0) {
            g_sb_model[f] = -2; /* not tried again this level */
            LOG("lightsaber: its model could not be read (run the Model Swap Framework Installer again)");
        }
        if (g_sb_model[f] < 0) return;
        mm.size = sizeof mm, mm.flags = 0, mm.model = g_sb_model[f];
        for (i = 0; i < 16; i++) mm.matrix[i] = i % 5 == 0 ? 1.0f : 0.0f; /* made in the wrench's model units */
        if (g_api->moby_model_class(g_mod, SB_CLASS, OPENRAC_MODEL_WORLD, &mm) != OPENRAC_HOOK_OK) return;
        if (g_sb_drawn < 0) LOG("lightsaber: drawn as the wrench");
        g_sb_drawn = f;
    }
    m = g_sb_moby && rd16(g_sb_moby + 0xAA) == SB_CLASS && rd8(g_sb_moby + 0x20) < 0x80 ? g_sb_moby : sb_wrench();
    if (m != g_sb_moby) { /* its glow: kept to put back */
        sb_glow_off();
        if (m) g_sb_moby = m, g_sb_keep_bit = (uint16_t)(rd16(m + 0x34) & 0x10u), g_sb_keep_glow = rd32(m + 0x78);
        g_sb_n = 0;
    }
    if (!m) return;
    if (!(rd16(m + 0x34) & 0x10u)) wr16(m + 0x34, (uint16_t)(rd16(m + 0x34) | 0x10u));
    if (rd32(m + 0x78) != 0x80808080u) wr32(m + 0x78, 0x80808080u);
    /* blade B's tip this tick, its way and length */
    for (k = 0; k < 3; k++) lb[k] = g_saber_bl[1][k], lt[k] = g_saber_bl[1][k] + g_saber_bl[1][3 + k] * g_saber_bl[1][6];
    sb_world(m, lb, base), sb_world(m, lt, tip);
    for (d = 0.0f, k = 0; k < 3; k++) g_sb_u[k] = tip[k] - base[k], d += g_sb_u[k] * g_sb_u[k];
    d = pod_sqrt(d);
    if (d < 1e-4f || (rd16(m + 0x34) & 1u)) { /* hidden: no trail */
        g_sb_n = 0;
        return;
    }
    for (g_sb_len = d, k = 0; k < 3; k++) g_sb_u[k] /= d;
    if (g_sb_n) { /* a jump (a new place): the trail begun again */
        float* p = g_sb_ring[g_sb_head];
        float j = (tip[0] - p[0]) * (tip[0] - p[0]) + (tip[1] - p[1]) * (tip[1] - p[1]) + (tip[2] - p[2]) * (tip[2] - p[2]);
        if (j > 16.0f * d * d) g_sb_n = 0;
    }
    if (g_sb_n) { /* the point between, turned about Ratchet halfway (wrench_blade_record_trail) */
        float h[3], face, a[3], b[3], la = 0.0f, lb = 0.0f, mid[3], lm = 0.0f;
        float* p = g_sb_ring[g_sb_head];
        if (hero_pose(h, &face)) {
            for (k = 0; k < 3; k++) a[k] = p[k] - h[k], b[k] = tip[k] - h[k], la += a[k] * a[k], lb += b[k] * b[k];
            la = pod_sqrt(la), lb = pod_sqrt(lb);
            if (la > 1e-3f && lb > 1e-3f) {
                for (k = 0; k < 3; k++) mid[k] = a[k] / la + b[k] / lb, lm += mid[k] * mid[k];
                lm = pod_sqrt(lm);
                if (lm > 1e-3f) {
                    g_sb_head = (g_sb_head + 1) % SB_RING;
                    for (k = 0; k < 3; k++) g_sb_ring[g_sb_head][k] = h[k] + mid[k] / lm * (la + lb) * 0.5f;
                    if (g_sb_n < SB_RING) g_sb_n++;
                }
            }
        }
    }
    g_sb_head = (g_sb_head + 1) % SB_RING;
    for (k = 0; k < 3; k++) g_sb_ring[g_sb_head][k] = tip[k];
    if (g_sb_n < SB_RING) g_sb_n++;
}

/* The trail's picture: white, fading across the ribbon to its edges, and along it from full (u 0) to none (u 1); each
 * piece is drawn twice, the ramp each way, in its two ends' colours: added, they blend along it. */
static int sb_picture(void) {
    static uint8_t px[16 * 8 * 4];
    openrac_overlay_image im;
    int x, y;
    if (g_sb_image) return g_sb_image;
    for (y = 0; y < 8; y++)
        for (x = 0; x < 16; x++) {
            float v = ((float)y + 0.5f) / 8.0f, across = 1.0f - (2.0f * v - 1.0f) * (2.0f * v - 1.0f);
            float along = 1.0f - ((float)x + 0.5f) / 16.0f;
            uint8_t* p = px + 4 * (y * 16 + x);
            p[0] = p[1] = p[2] = 255, p[3] = (uint8_t)(255.0f * across * along + 0.5f);
        }
    im.size = sizeof im, im.width = 16, im.height = 8, im.rgba = px, im.flags = OPENRAC_OVERLAY_IMAGE_SMOOTH;
    g_sb_image = g_api->overlay_image_create(g_mod, &im);
    if (g_sb_image < 0) g_sb_image = 0;
    return g_sb_image;
}

static uint32_t sb_rgba(int f, float t) { /* along the trail, t 0 its head to 1 its tail */
    float k = 1.0f - t * (1.0f - 0.46f), a = 0.5f * (1.0f - t);
    return (uint32_t)(SB_GLOW[f][0] * k) << 24 | (uint32_t)(SB_GLOW[f][1] * k) << 16 | (uint32_t)(SB_GLOW[f][2] * k) << 8 |
           (uint32_t)(255.0f * a);
}

static void saber_overlay(const openrac_overlay* o) {
    static const float UV[2][8] = {{0, 0, 1, 0, 0, 1, 1, 1}, {1, 0, 0, 0, 1, 1, 0, 1}};
    float out = g_sb_len * (0.75f / 3.5f), in = g_sb_len * (2.75f / 3.5f), xy[2][4], q[8];
    int i, k, f = g_sb_drawn, ok[2], img;
    if (g_sb_n < 2 || f < 0 || !g_sb_moby || o->size < offsetof(openrac_overlay, aspect) + sizeof o->aspect || !o->image_quad ||
        !o->set_blend || o->phase != OPENRAC_OVERLAY_PLAYING || o->layer != OPENRAC_OVERLAY_LAYER_TOP)
        return;
    if (!(img = sb_picture()) || !o->set_blend(o->context, OPENRAC_OVERLAY_BLEND_ADD)) return;
    for (i = 0; i < g_sb_n; i++) { /* from the head back */
        const float* p = g_sb_ring[(g_sb_head - i + SB_RING) % SB_RING];
        float a[3], b[3];
        for (k = 0; k < 3; k++) a[k] = p[k] + g_sb_u[k] * out, b[k] = p[k] - g_sb_u[k] * in;
        ok[i & 1] = o->project(o->context, a, &xy[i & 1][0], &xy[i & 1][1]) && o->project(o->context, b, &xy[i & 1][2], &xy[i & 1][3]);
        if (i == 0 || !ok[0] || !ok[1]) continue;
        /* the piece from point i - 1 (nearer the head) to i: its outer edge on top */
        q[0] = xy[(i - 1) & 1][0], q[1] = xy[(i - 1) & 1][1], q[2] = xy[i & 1][0], q[3] = xy[i & 1][1];
        q[4] = xy[(i - 1) & 1][2], q[5] = xy[(i - 1) & 1][3], q[6] = xy[i & 1][2], q[7] = xy[i & 1][3];
        o->image_quad(o->context, img, q, UV[0], sb_rgba(f, (float)(i - 1) / (float)(SB_RING - 1)));
        o->image_quad(o->context, img, q, UV[1], sb_rgba(f, (float)i / (float)(SB_RING - 1)));
    }
    o->set_blend(o->context, OPENRAC_OVERLAY_BLEND_ALPHA);
}
