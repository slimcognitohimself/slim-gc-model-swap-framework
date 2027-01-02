/* rewards.h (2.12.0): the Gold and Platinum wrenches, Slim's Endgame's rewards: Gold for finishing the first
 * playthrough in Hardcore Mode, Platinum for doing it without dying. Chosen at the ship (Wrench Swap: the wrench,
 * then Standard, Gold or Platinum, its damage, then the buff None, Gold or Platinum; stations.h).
 *
 * What the save has comes from Slim's Endgame: in its data folder, beside this mod's, wrench_rewards.txt holds a
 * line a save: its clock (the 8 bytes at D->clock in memory order, as 16 lower-case hex digits), a space, then y or
 * n for Gold and y or n for Platinum ("0011223344556677 yn"). 2.14.0 (the user's rule, 23 Dec; Slim's Endgame 0.0.84):
 * a last line "card yn" says what the memory card's four slots hold, and while it is there it counts for every game,
 * a new one included, the clocks' lines aside; with none (an older Slim's Endgame) the clock's line counts. Read when
 * a game is started or loaded, at each level load and as the wrench menu opens. With no card line, a challenge mode
 * run, its clock still zero, keeps the last save's. A finish or buff chosen and no longer owned is not worn
 * (finish_worn, buff_worn) and comes back if the reward does.
 *
 * Look: every wrench (class 71: the port draws its 10000 and 12000 forms from it) drawn as Slim's Endgame draws its
 * Gold weapons (paint, the Gold Devastator's gold, a low rim glow) or its Platinum ones, while the finish is chosen
 * and owned: the class's material (moby_material_class), set again as the finish or the level load changes (2.14.0;
 * before, each frame on every class-71 moby listed). Buff: the wrench's damage x2 (Gold) or x4 (Platinum), wrench.h. */
#define REWARD_GOLD_RGB 0x00D9A122u
#define REWARD_MAT_PAINT_RIM (5u | 3u << 8)
#define REWARD_MAT_PLATINUM 2u
#define REWARD_NO_TINT 0xFFFFFFu
#define WRENCH_CLASS 71
static uint32_t g_rw_starts = 0xFFFFFFFFu; /* g_game_starts when last read */
static int g_rw_level = -3;
static int g_rw_finish = -1;               /* the finish on the class now, -1 none set */
static uint32_t g_rw_loads = 0xFFFFFFFFu;  /* the level load it was set in */

static uint32_t reward_material(int finish) { return finish == 2 ? REWARD_MAT_PLATINUM : REWARD_MAT_PAINT_RIM; }
static uint32_t reward_rgb(int finish) { return finish == 2 ? REWARD_NO_TINT : REWARD_GOLD_RGB; }
/* The finish and buff that count now: chosen and owned. */
static int finish_worn(void) { return g_wfinish == 2 && g_wplat ? 2 : g_wfinish == 1 && g_wgold ? 1 : 0; }
static int buff_worn(void) { return g_wbuff == 2 && g_wplat ? 2 : g_wbuff == 1 && g_wgold ? 1 : 0; }

static void rewards_read(void) {
    static char buf[16384];
    char path[MF_PATH_MAX], hex[17];
    const char* dir = g_api->data_dir(g_mod);
    int n = 0, cut = -1, k, zero = 1, got, card = -1, own = -1;
    const char* t = "rac2-slims-endgame/wrench_rewards.txt";
    for (k = 0; k < 8; k++) {
        uint8_t b = rd8(D->clock + (uint32_t)k);
        zero &= b == 0;
        hex[2 * k] = "0123456789abcdef"[b >> 4], hex[2 * k + 1] = "0123456789abcdef"[b & 15];
    }
    hex[16] = 0;
    for (; dir && dir[n] && n < MF_PATH_MAX - 48; n++) {
        path[n] = dir[n];
        if (dir[n] == '/' || dir[n] == '\\') cut = dir[n + 1] ? n : cut;
    }
    got = 0;
    if (cut >= 0) {
        for (n = cut + 1; *t; ) path[n++] = *t++;
        path[n] = 0;
        got = mf_read(path, buf, sizeof buf - 1);
    }
    if (got < 0) got = 0;
    buf[got] = 0;
    for (n = 0; n + 7 <= got; ) { /* a line: "card yn", or a clock's "0011223344556677 yn" (bits: 1 Gold, 2 Platinum) */
        if (same_start(buf + n, "card ")) card = (buf[n + 5] == 'y') | (buf[n + 6] == 'y') << 1;
        else if (!zero && n + 19 <= got && own < 0) {
            for (k = 0; k < 16 && buf[n + k] == hex[k]; k++) {}
            if (k == 16 && buf[n + 16] == ' ') own = (buf[n + 17] == 'y') | (buf[n + 18] == 'y') << 1;
        }
        while (n < got && buf[n] != '\n') n++;
        n++;
    }
    if (card < 0 && zero) return; /* a run begun, no clock yet: the last save's */
    k = card >= 0 ? card : own;
    g_wgold = k > 0 && (k & 1), g_wplat = k > 0 && (k & 2);
    if (k >= 0)
        logf_(OPENRAC_LOG_INFO, card >= 0 ? "rewards (the memory card's): " : "rewards (this save's): ", -9999,
              g_wplat ? (g_wgold ? "the Gold and Platinum wrenches" : "the Platinum wrenches")
                      : g_wgold ? "the Gold wrenches" : "neither wrench reward");
}

/* Each frame: the rewards read when due, the buff set, and the wrench's class drawn in the finish worn. */
static void rewards_frame(int level) {
    openrac_play_status ps;
    int f;
    if (g_rw_starts != g_game_starts || g_rw_level != level) {
        g_rw_starts = g_game_starts, g_rw_level = level;
        rewards_read();
    }
    wrench_set_buff(buff_worn() == 2 ? 4 : buff_worn() == 1 ? 2 : 1);
    f = saber_active() ? 0 : finish_worn(); /* 3.5.0: the lightsaber's model is made in its finish */
    ps.size = sizeof ps;
    if (level < 0 || g_api->play_status(&ps) != OPENRAC_HOOK_OK || (f == g_rw_finish && ps.loads == g_rw_loads)) return;
    if (g_api->moby_material_class(g_mod, WRENCH_CLASS, OPENRAC_MODEL_WORLD, f ? reward_material(f) : OPENRAC_MOBY_MATERIAL_NONE,
                                   f ? reward_rgb(f) : REWARD_NO_TINT) == OPENRAC_HOOK_OK)
        g_rw_finish = f, g_rw_loads = ps.loads;
}
