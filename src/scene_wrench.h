/* scene_wrench.h (3.9.0): the wrench Ratchet holds in a scene drawn as the one he holds (the wrench menu's pick).
 *
 * A scene's wrench is an actor of its own, one of three prop classes made for the scenes: 4469 the Omniwrench 8000,
 * 4841 the 10000, 4848 the 12000 (their meshes the in-play wrench's, 71, 6021 and 6022, cut into parts on 10 to 12
 * joints). Each disc's scenes (the same on all three) have them in Barlow's (the hoverbike's owner), Siberius's,
 * Tabora's (he holds the 8000 and finds the 10000), Boldan's, Aranos Prison's (he holds the 10000 and finds the 12000)
 * and Smolg's (the snapper). With two, the lower is the one he holds and the other the one he finds, which is left as
 * it is; with one, he holds it.
 *
 * In a scene (game mode 2) the held one, when the wrench worn is another (the menu's Omniwrench, or the lightsaber), is
 * drawn with that one's model (wm_handle: the same the menu shows) in place of its own (moby_model_at), on its handle:
 * joint 1, which carries most of it. The scene moves it by its joints (cutscene_update_frame sets its frame, not its
 * turn), and a mod's mesh is drawn rigid, so each frame the matrix is that joint's pose times its inverse bind, in
 * model units: the pose is the game's own chain evaluator's (moby_anim_eval_chain, func_002A4078: in the port the
 * renderer's, into the scratchpad, which is put back after), at the next tick's blend (its t + 0.5: the scene's frame
 * is its tick / 2, t its tick's half), as the matrix is drawn from the next tick. A Gold or Platinum finish is drawn
 * with the rewards' material (moby_material); the lightsaber's model is made in it, with its blades' glow as saber.h
 * gives it. The same wrench in another finish keeps its own mesh and takes the material alone. */

#define SW_MAX 4
static const uint32_t SW_CHAIN[3] = {0x002A4078u, 0x002A4EC8u, 0x002A4A70u}; /* moby_anim_eval_chain */
typedef int32_t (*sw_chain_fn)(uint32_t moby, uint32_t marks);
typedef struct {
    uint32_t at;   /* the prop moby, 0 none */
    uint16_t cls;
    uint8_t model; /* its model set */
    uint8_t glow;  /* the lightsaber's glow set: its mode bit and word kept below */
    uint16_t keep_bit;
    uint32_t keep_glow;
} sw_prop;
static sw_prop g_sw[SW_MAX];
static uint32_t g_sw_loads = 0xFFFFFFFFu;

static int sw_version(int cls) { return cls == 4469 ? 0 : cls == 4841 ? 1 : cls == 4848 ? 2 : -1; }

static void sw_clear(sw_prop* s) {
    openrac_moby_model m;
    int i;
    if (!s->at) return;
    if (in_ram(s->at) && rd16(s->at + 0xAA) == s->cls) {
        if (s->model) {
            m.size = sizeof m, m.flags = 0, m.model = -1;
            for (i = 0; i < 16; i++) m.matrix[i] = i % 5 == 0 ? 1.0f : 0.0f;
            g_api->moby_model_at(g_mod, s->at, &m);
        }
        if (s->glow) wr16(s->at + 0x34, (uint16_t)((rd16(s->at + 0x34) & ~0x10u) | s->keep_bit)), wr32(s->at + 0x78, s->keep_glow);
        g_api->moby_material(g_mod, s->at, OPENRAC_MOBY_MATERIAL_NONE, 0xFFFFFFu);
    }
    s->at = 0, s->model = 0, s->glow = 0;
}

/* Joint 1's pose times its inverse bind, at the next tick's blend, into m (column-major, model units); 0 none. */
static int sw_matrix(uint32_t moby, float* m) {
    sw_chain_fn chain = (sw_chain_fn)g_api->function_at(SW_CHAIN[D - DISCS]);
    uint32_t cls = rd32(moby + 0x24), sk, marks, spr = 0x70000040u, keep[16];
    openrac_gaddr saved = 0;
    float t = rdf(moby + 0x44), p[16], s[16];
    int i, r, k, ok = 1;
    if (!chain || !in_ram(cls) || rd8(cls + 8) < 2 || !in_ram(sk = rd32(cls + 0x14))) return 0;
    for (i = 0; i < 16; i++) s[i] = rdf(sk + 0x40u + 4u * (uint32_t)i), keep[i] = rd32(spr + 4u * (uint32_t)i), wr32(spr + 4u * (uint32_t)i, 0xFFFFFFFFu);
    marks = g_api->stack_push(128, &saved);
    for (i = 0; i < 128; i++) wr8(marks + (uint32_t)i, 0);
    wr8(marks + 1, 1), wr8(marks + 0x7F, 2); /* joint 1, of 2 */
    wrf(moby + 0x44, t + 0.5f < 1.0f ? t + 0.5f : 1.0f);
    chain(moby, marks);
    wrf(moby + 0x44, t);
    g_api->stack_pop(saved);
    for (i = 0; i < 16; i++) p[i] = rdf(spr + 4u * (uint32_t)i), wr32(spr + 4u * (uint32_t)i, keep[i]);
    /* rows: the pose's axes then its place (packed: 1024 a model unit); the palette's row r is the bind's row r through
     * the pose (moby_animation.cpp joint_palette), its place row with the pose's place added */
    for (r = 0; r < 4; r++)
        for (k = 0; k < 3; k++) {
            float v = r == 3 ? p[12 + k] : 0.0f;
            for (i = 0; i < 3; i++) v += s[4 * r + i] * p[4 * i + k];
            if (r == 3) v *= 1.0f / 1024.0f;
            ok &= v == v && v > -1e6f && v < 1e6f;
            m[4 * r + k] = v;
        }
    m[3] = m[7] = m[11] = 0.0f, m[15] = 1.0f;
    return ok;
}

static void scene_wrench_frame(int level) {
    openrac_play_status ps;
    int n = 0, i, j, held = 3, saber, f, v, k, live[SW_MAX];
    ps.size = sizeof ps;
    if (g_api->play_status(&ps) == OPENRAC_HOOK_OK && ps.loads != g_sw_loads) /* a new level: its mobys and overrides new */
        for (g_sw_loads = ps.loads, j = 0; j < SW_MAX; j++) g_sw[j].at = 0;
    if (level >= 0 && (int32_t)rd32(A_GAME_MODE) == 2) n = list_mobys();
    for (i = 0; i < n; i++) /* the lowest version of the scene's wrench props: the one he holds */
        if (g_list[i].slot >= 0 && sw_version(g_list[i].oclass) >= 0 && sw_version(g_list[i].oclass) < held) held = sw_version(g_list[i].oclass);
    saber = saber_wanted(), f = finish_worn();
    v = g_chain_len > 0 && current_pos() >= base_pos() ? wrench_shown() : held; /* the wrench not known yet: his own */
    k = saber ? 3 + (g_saber_glb[f][0] ? f : 0) : v;
    for (j = 0; j < SW_MAX; j++) live[j] = 0;
    for (i = 0; i < n && held < 3 && (saber || v != held || f); i++) {
        uint32_t at;
        sw_prop* s = 0;
        openrac_moby_model m;
        if (g_list[i].slot < 0 || sw_version(g_list[i].oclass) != held) continue;
        at = moby_addr(g_list[i].slot);
        for (j = 0; j < SW_MAX && !s; j++)
            if (g_sw[j].at == at && g_sw[j].cls == (uint16_t)g_list[i].oclass) s = &g_sw[j], live[j] = 1;
        for (j = 0; j < SW_MAX && !s; j++)
            if (!g_sw[j].at) s = &g_sw[j], live[j] = 1, s->at = at, s->cls = (uint16_t)g_list[i].oclass, s->model = 0, s->glow = 0;
        if (!s) break;
        if ((saber || v != held) && wm_handle(k) >= 0 && sw_matrix(at, m.matrix)) { /* its model, on its handle */
            m.size = sizeof m, m.flags = 0, m.model = wm_handle(k);
            s->model = g_api->moby_model_at(g_mod, at, &m) == OPENRAC_HOOK_OK;
        }
        if (saber && s->model && !s->glow) /* the blades' glow (saber.h) */
            s->glow = 1, s->keep_bit = (uint16_t)(rd16(at + 0x34) & 0x10u), s->keep_glow = rd32(at + 0x78),
            wr16(at + 0x34, (uint16_t)(rd16(at + 0x34) | 0x10u)), wr32(at + 0x78, 0x80808080u);
        if (!saber) g_api->moby_material(g_mod, at, f ? reward_material(f) : OPENRAC_MOBY_MATERIAL_NONE, f ? reward_rgb(f) : 0xFFFFFFu);
    }
    for (j = 0; j < SW_MAX; j++)
        if (!live[j]) sw_clear(&g_sw[j]);
}
