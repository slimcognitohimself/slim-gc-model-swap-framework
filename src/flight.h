/* The flight between planets that a save loads into (MSF 2.5.19). The game's scene there is Ratchet, the ship and
 * its parts (00291758-g8.c: the scene's own list), with no helmet piece, so the mod draws its Ratchet as one class
 * of its own, imports/mobys/flight.gltf: the look worn and its helmet together. That file is a few lines of glTF
 * naming the look's .glb (its data where it is) and the helmet's flight_h<n>.bin, whose entries Import Looks wrote
 * as flight_h<n>.txt numbered from the look's (@A an accessor, @V a buffer view, @M a material, @T a texture,
 * @I an image, @H a mesh, @B the buffer). The flight levels' classes.json (95-98) name it as class 6000 +
 * flight|n. Included by model_swap.c. */

static int g_flight_slot;                    /* flight|n: its class less 6000, 0 none */
static int g_flight_draw = -1, g_flight_hk = -1; /* what flight.gltf holds now */
static int g_flight_listed;                  /* the flight levels' classes.json name it (3.4.0: every level's) */
static int g_flight_gen;                     /* 3.4.0: counts its writings (a level reads the one written before it) */

#define FLIGHT_FILE "imports/mobys/flight.gltf"

static char g_fl_in[262144], g_fl_out[327680], g_fl_txt[131072];

static uint32_t fl_u32(const char* p) {
    const unsigned char* b = (const unsigned char*)p;
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

/* One past the string starting at j[at] ('"'). */
static int fl_string_end(const char* j, int at, int n) {
    for (at++; at < n; at++) {
        if (j[at] == '\\') at++;
        else if (j[at] == '"') return at + 1;
    }
    return n;
}
static int fl_len(const char* s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}

/* The end of the JSON value starting at j[at] (one past it), within n. */
static int fl_value_end(const char* j, int at, int n) {
    int depth = 0, str = 0;
    for (; at < n; at++) {
        char ch = j[at];
        if (str) {
            if (ch == '\\') at++;
            else if (ch == '"') str = 0;
            continue;
        }
        if (ch == '"') str = 1;
        else if (ch == '[' || ch == '{') depth++;
        else if (ch == ']' || ch == '}') {
            if (depth == 0) return at;
            if (--depth == 0) return at + 1;
        } else if (ch == ',' && depth == 0) return at;
    }
    return n;
}

/* The entries of the list j[at, end) ('[' ... ']'). */
static int fl_entries(const char* j, int at, int end) {
    int k = at + 1, count = 0;
    while (k < end - 1) {
        count++;
        k = fl_value_end(j, k, end - 1);
        if (k < end - 1 && j[k] == ',') k++;
    }
    return count;
}

static int fl_put(char* out, int o, const char* s, int len) {
    while (len-- > 0 && o < (int)sizeof g_fl_out - 1) out[o++] = *s++;
    return o;
}
static int fl_num(char* out, int o, long v) {
    char d[16];
    int k = 0;
    if (v < 0) o = fl_put(out, o, "-", 1), v = -v;
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 15);
    while (k) o = fl_put(out, o, &d[--k], 1);
    return o;
}

/* The fragment's line `key=...` (its text, its length), 0 when it has none. */
static const char* fl_line(const char* key, int* len) {
    const char* p = g_fl_txt;
    int k;
    while (*p) {
        for (k = 0; key[k] && p[k] == key[k]; k++) {}
        if (!key[k] && p[k] == '=') {
            const char* s = p + k + 1;
            for (*len = 0; s[*len] && s[*len] != '\n'; (*len)++) {}
            return s;
        }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    return 0;
}

/* The fragment's entries for `key`, their numbers from the look's counts (base[]: A V M T I H). */
static int fl_frag(char* out, int o, const char* key, const int* base) {
    static const char LETTERS[] = "AVMTIH";
    int len, i, k;
    const char* s = fl_line(key, &len);
    for (i = 0; s && i < len; i++) {
        if (s[i] != '@') {
            o = fl_put(out, o, &s[i], 1);
            continue;
        }
        if (i + 1 < len && s[i + 1] == 'B') {
            o = fl_put(out, o, "1", 1), i++;
            continue;
        }
        for (k = 0; LETTERS[k] && (i + 1 >= len || LETTERS[k] != s[i + 1]); k++) {}
        if (!LETTERS[k]) return -1;
        {
            long v = 0;
            i += 2;
            while (i < len && s[i] >= '0' && s[i] <= '9') v = v * 10 + (s[i++] - '0');
            i--;
            o = fl_num(out, o, base[k] + v);
        }
    }
    return o;
}

/* Writes flight.gltf: the look `draw` (its class less 6000) with helmet `hk` (its place in the catalogue's helmet
 * lines). 1 on success. */
static int flight_write(int draw, int hk) {
    static const char* const LISTS[] = {"accessors", "bufferViews", "materials", "textures", "images", "meshes",
                                        "nodes"};
    char rel[96], name[40], bin_name[24];
    const char* j;
    int got, jl, total, bin_start, nl, at, o = 0, have_img = 0, have_tex = 0, have_smp = 0, len, i, nodes, bin_size;
    int counts[7] = {0, 0, 0, 0, 0, 0, 0}, base[6];
    /* the look's .glb: an import's, or the game's own look in this tool's layout (flight_look_<n>.glb) */
    if (draw <= 8) {
        str_cat(name, 0, sizeof name, "flight_look_"); /* then its digit */
        name[12] = (char)('0' + draw), name[13] = 0;
        str_cat(name, 13, sizeof name, ".glb");
    } else {
        int c = 6000 + draw;
        nl = str_cat(name, 0, sizeof name, "moby_");
        name[nl++] = (char)('0' + c / 1000), name[nl++] = (char)('0' + c / 100 % 10);
        name[nl++] = (char)('0' + c / 10 % 10), name[nl++] = (char)('0' + c % 10), name[nl] = 0;
        str_cat(name, nl, sizeof name, ".glb");
    }
    str_cat(rel, str_cat(rel, 0, sizeof rel, "imports/mobys/"), sizeof rel, name);
    got = mf_read(rel, g_fl_in, sizeof g_fl_in);
    if (got < 28 || fl_u32(g_fl_in) != 0x46546C67u || fl_u32(g_fl_in + 16) != 0x4E4F534Au) return 0;
    jl = (int)fl_u32(g_fl_in + 12), total = (int)fl_u32(g_fl_in + 8), bin_start = 28 + jl;
    if (jl <= 2 || 20 + jl > got || total <= bin_start) return 0;
    j = g_fl_in + 20;
    while (jl > 0 && j[jl - 1] == ' ') jl--; /* the chunk's padding */
    /* the helmet's entries */
    nl = str_cat(bin_name, 0, sizeof bin_name, "flight_h");
    if (hk >= 10) bin_name[nl++] = (char)('0' + hk / 10 % 10);
    bin_name[nl++] = (char)('0' + hk % 10), bin_name[nl] = 0;
    str_cat(rel, str_cat(rel, str_cat(rel, 0, sizeof rel, "imports/mobys/"), sizeof rel, bin_name), sizeof rel, ".txt");
    got = mf_read(rel, g_fl_txt, sizeof g_fl_txt - 1);
    if (got <= 0) return 0;
    g_fl_txt[got] = 0;
    str_cat(bin_name, nl, sizeof bin_name, ".bin");
    {
        const char* s = fl_line("bin", &len);
        for (bin_size = 0, i = 0; s && i < len && s[i] >= '0' && s[i] <= '9'; i++) bin_size = bin_size * 10 + (s[i] - '0');
        s = fl_line("nodecount", &len);
        for (nodes = 0, i = 0; s && i < len && s[i] >= '0' && s[i] <= '9'; i++) nodes = nodes * 10 + (s[i] - '0');
        if (bin_size <= 0 || nodes <= 0 || !fl_line("meshes", &len)) return 0;
    }
    /* the look's counts: the helmet's numbers follow them */
    if (j[0] != '{') return 0;
    for (at = 1; at < jl - 1;) {
        int ks = at, ke, vs, ve, k;
        if (j[at] != '"') return 0;
        ke = fl_string_end(j, at, jl);
        if (j[ke] != ':') return 0;
        vs = ke + 1, ve = fl_value_end(j, vs, jl - 1);
        for (k = 0; k < 7; k++) {
            int n = 0;
            while (LISTS[k][n] && j[ks + 1 + n] == LISTS[k][n]) n++;
            if (!LISTS[k][n] && j[ks + 1 + n] == '"' && j[vs] == '[') counts[k] = fl_entries(j, vs, ve);
        }
        at = ve + 1;
    }
    for (i = 0; i < 6; i++) base[i] = counts[i]; /* A V M T I H */
    /* the file: the mod's note of what it holds, then the look's entries with the helmet's added */
    o = fl_put(g_fl_out, o, "{\"extras\":{\"msf_flight\":\"", 25);
    o = fl_num(g_fl_out, o, draw), o = fl_put(g_fl_out, o, " ", 1), o = fl_num(g_fl_out, o, hk);
    o = fl_put(g_fl_out, o, "\"}", 2);
    for (at = 1; at < jl - 1;) {
        int ks = at, ke, vs, ve, k, list = -1;
        ke = fl_string_end(j, at, jl);
        vs = ke + 1, ve = fl_value_end(j, vs, jl - 1);
        o = fl_put(g_fl_out, o, ",", 1);
        o = fl_put(g_fl_out, o, j + ks, vs - ks);
        for (k = 0; k < 7; k++) {
            int n = 0;
            while (LISTS[k][n] && j[ks + 1 + n] == LISTS[k][n]) n++;
            if (!LISTS[k][n] && j[ks + 1 + n] == '"') list = k;
        }
#define KEY_IS(s) (ke - ks == (int)sizeof(s) + 1 && j[ks + 1] == (s)[0] && j[ks + 2] == (s)[1] && j[ks + 3] == (s)[2] && \
                   j[ks + 4] == (s)[3])
        if (KEY_IS("buffers")) { /* the look's .glb whole (its data past the chunk heads), and the helmet's */
            o = fl_put(g_fl_out, o, "[{\"uri\":\"", 9);
            o = fl_put(g_fl_out, o, name, fl_len(name));
            o = fl_put(g_fl_out, o, "\",\"byteLength\":", 15), o = fl_num(g_fl_out, o, total);
            o = fl_put(g_fl_out, o, "},{\"uri\":\"", 10);
            o = fl_put(g_fl_out, o, bin_name, fl_len(bin_name));
            o = fl_put(g_fl_out, o, "\",\"byteLength\":", 15), o = fl_num(g_fl_out, o, bin_size);
            o = fl_put(g_fl_out, o, "}]", 2);
        } else if (KEY_IS("scenes")) { /* the helmet's nodes in the scene */
            int p = vs, q;
            while (p < ve - 9 && !(j[p] == '"' && j[p + 1] == 'n' && j[p + 2] == 'o' && j[p + 6] == '"' && j[p + 8] == '['))
                p++;
            if (p >= ve - 9) return 0;
            for (q = p + 9; q < ve && j[q] != ']'; q++) {}
            o = fl_put(g_fl_out, o, j + vs, q - vs);
            for (i = 0; i < nodes; i++) {
                if (i || q > p + 9) o = fl_put(g_fl_out, o, ",", 1);
                o = fl_num(g_fl_out, o, counts[6] + i);
            }
            o = fl_put(g_fl_out, o, j + q, ve - q);
        } else if (list >= 0 && j[vs] == '[') {
            int body = ve - 1; /* its ']' */
            if (list == 1) { /* bufferViews: their offsets into the .glb whole */
                int p = vs;
                while (p < body) {
                    if (j[p] == '"' && p + 13 < body && j[p + 1] == 'b' && j[p + 5] == 'O' && j[p + 11] == '"' &&
                        j[p + 12] == ':') {
                        long v = 0;
                        o = fl_put(g_fl_out, o, j + p, 13), p += 13;
                        while (p < body && j[p] >= '0' && j[p] <= '9') v = v * 10 + (j[p++] - '0');
                        o = fl_num(g_fl_out, o, v + bin_start);
                    } else
                        o = fl_put(g_fl_out, o, j + p++, 1);
                }
            } else
                o = fl_put(g_fl_out, o, j + vs, body - vs);
            if (fl_line(LISTS[list], &len)) {
                if (counts[list]) o = fl_put(g_fl_out, o, ",", 1);
                if ((o = fl_frag(g_fl_out, o, LISTS[list], base)) < 0) return 0;
            }
            o = fl_put(g_fl_out, o, "]", 1);
            if (list == 3) have_tex = 1;
            if (list == 4) have_img = 1;
        } else {
            if (KEY_IS("samplers")) have_smp = 1;
            o = fl_put(g_fl_out, o, j + vs, ve - vs);
        }
#undef KEY_IS
        at = ve + 1;
    }
    /* lists the look has none of */
    if (!have_img && fl_line("images", &len)) {
        o = fl_put(g_fl_out, o, ",\"images\":[", 11);
        if ((o = fl_frag(g_fl_out, o, "images", base)) < 0) return 0;
        o = fl_put(g_fl_out, o, "]", 1);
    }
    if (!have_tex && fl_line("textures", &len)) {
        o = fl_put(g_fl_out, o, ",\"textures\":[", 13);
        if ((o = fl_frag(g_fl_out, o, "textures", base)) < 0) return 0;
        o = fl_put(g_fl_out, o, "]", 1);
    }
    if (!have_smp && fl_line("textures", &len))
        o = fl_put(g_fl_out, o, ",\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":10497,\"wrapT\":10497}]",
                   78);
    o = fl_put(g_fl_out, o, "}\n", 2);
    if (o >= (int)sizeof g_fl_out - 2) return 0;
    if (!mf_write(FLIGHT_FILE, g_fl_out, (size_t)o)) return 0;
    g_flight_draw = draw, g_flight_hk = hk, g_flight_gen++;
    return 1;
}

/* What flight.gltf holds, from its note (at the mod's start). */
static void flight_known(void) {
    static char head[64];
    int got, i, d = 0, k = 0;
    if (!g_flight_slot || !mf_exists(FLIGHT_FILE)) return;
    got = mf_read(FLIGHT_FILE, head, sizeof head - 1);
    if (got < 30) return;
    head[got] = 0;
    for (i = 0; head[i] && head[i] != ':'; i++) {}
    for (i++; head[i] && head[i] != ':'; i++) {}
    if (head[i] != ':' || head[i + 1] != '"') return;
    for (i += 2; head[i] >= '0' && head[i] <= '9'; i++) d = d * 10 + (head[i] - '0');
    if (head[i++] != ' ') return;
    for (; head[i] >= '0' && head[i] <= '9'; i++) k = k * 10 + (head[i] - '0');
    if (head[i] != '"') return;
    g_flight_draw = d, g_flight_hk = k, g_flight_listed = 1;
}

static int write_classes(int lean_only);
static void level_reread(void);
/* The flight's class made for the look drawn and helmet hk: 0 it holds them already, 1 written now, -1 not made. */
static int flight_prepare(int draw, int hk) {
    static int failed_draw = -1, failed_hk = -1;
    if (!g_flight_slot || hk < 0 || draw < 0) return -1;
    if (g_flight_listed && draw == g_flight_draw && hk == g_flight_hk) return 0;
    if (draw == failed_draw && hk == failed_hk) return -1; /* tried: not again each frame */
    if (!flight_write(draw, hk)) {
        failed_draw = draw, failed_hk = hk;
        logf_(OPENRAC_LOG_WARN, "flight: its look with the helmet could not be written (look ", draw, ")");
        return -1;
    }
    failed_draw = failed_hk = -1;
    logf_(OPENRAC_LOG_INFO, "flight: look ", draw, " with its helmet written for the flight between planets");
    if (!g_flight_listed) {
        g_flight_listed = 1;
        if (write_classes(0)) WARN("classes.json: a level's could not be written"); /* 3.4.0: every level's */
    }
    return 1;
}
