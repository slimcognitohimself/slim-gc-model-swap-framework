"""Model Swap Framework: Up Your Arsenal's armor vendor pod (class 7547, the Starship Phoenix), by Slim Cognito (MIT).

Import Looks asks for it after Armor Progression. Everything comes from the player's own Up Your Arsenal: the
model with its four animations (OpenRAC's extracted copy), and from the disc image the pod's sounds, the sound
triggers of its closing and opening, where Ratchet stands in it and its camera path, written relative to the pod
(so the camera circles every Cosmetics Station's pod as it circles the Phoenix's). Into imports/pod:

    pod.glb          the model, as OpenRAC extracted it, but its walls (joint 1) and its pictures beside it (OpenRAC's
                     point at its level's)
    pod_walls.glb    its walls alone (the mod shows them only while it closes, holds him and opens)
    pod_glow.glb     its glow faces alone (its three screens), drawn by the mod in the pod's pulsing glow colour: the
                     game draws them in the moby's glow colour, which a mod's model hasn't (OpenRAC draws them black)
    moby_*.png ...   its pictures: the terminal's screen in Going Commando's HUD blues, Megacorp's emblem (from Going
                     Commando's Megacorp crates) in place of Gadgetron's G
    pod_1.wav ...    the class's sounds the pod plays (1-5), as 16-bit PCM WAV
    pod_coll.bin     the class's own collision (its triangles, as the game reads a moby's), in pieces the mod gives
                     to hidden mobys at each pod (COLL_FORMAT below)
    pod.bin          the rest (POD_FORMAT below), read by the mod (src/pods.h)
"""
import colorsys
import glob
import math
import os
import shutil
import struct
from array import array
from pathlib import Path

POD_CLASS = 7547          # the armor vendor pod (phoenix_flythrough_station_update)
POD_LEVEL = 3             # the Starship Phoenix
POD_SCALE = 1.65          # its update's moby->scale = class scale * 1.65
WALL_JOINT = 1            # its walls, which rise around Ratchet (below the floor while it is open)
STAND_AT = {"pal": 0x1DEEA0, "ntsc": 0x1DEEE0}  # phoenix_station_stand_offset in the level's program
SOUNDS = (1, 2, 3, 4, 5)  # the class sounds the pod plays (0 never is)
PATH_MAX, TRIG_MAX = 64, 8
OUTPUT_RATE = 48000       # the console's sound rate
SCREEN = (0, 84, 33, 128)  # the terminal's orange screen in the pod's 128-pixel picture (x0, y0, x1, y1)
HUD_DARK, HUD_BLUE, HUD_WHITE = (0, 45, 68), (112, 192, 240), (240, 240, 240)  # the HUD's fill, frame and white
LOGO = (0, 70, 78, 118)  # Megacorp's emblem in Going Commando's Megacorp crates' 128-pixel picture (x0, y0, x1, y1)

# pod.bin, little-endian, 1920 bytes: magic, scale, stand[3], look[3], look_mode, duration (60 Hz frames), fade_in,
# fade_out, path_n, look_n, trig_n, seq_frames[4], seq_rate[4], trig[8] {seq, frame, sound}, sound[6] {near, far,
# vol_near, vol_far, mix, loop, rate, has}, path[64][3], lpath[64][3].
POD_MAGIC = b"MSFPOD3"     # 2 (3.2.1): the pictures beside the model; 3 (3.2.2): walls, glow and collision
POD_HEAD = struct.Struct("<8s7f7i4i4f")
POD_TRIG = struct.Struct("<ifi")
POD_SOUND = struct.Struct("<5f3i")
POD_SIZE = 1920
# pod_coll.bin: COLL_MAGIC, a u32 count, then each piece: a u32 size and the piece, a moby collision blob (0x10 bytes:
# two u16 joint counts 0, s32 primitive bytes 0, s32 face bytes, s32 vertex bytes; then the vertices, s16 x, y, z, 0
# in 1/1024 of the pod's scaled units, an even count; then the faces, u8 v0, v1, v2, type) of at most COLL_PIECE bytes:
# the most the mod's game memory holds in one piece.
COLL_MAGIC = b"MSFCOL1\0"
COLL_PIECE = 1008
COLL_PIECES = 4
GLOW_NUDGE = 0.1   # the glow faces' copy, this far out along their normals (the model's units): drawn over the faces
GLOW_COLOUR = 8.0  # its vertex colour: past the light's clamp everywhere, so it is evenly lit, as glow is


def find_glb(port):
    """OpenRAC's extracted pod (mobys/moby_7547.glb of Up Your Arsenal's level 3 or 6), beside Going Commando's
    (port: .../rac2/data/port/<region>/level_NN), else in the usual OpenRAC folder."""
    places = [str(port.parents[4] / "rac3" / "data" / "port" / "*")] if port and len(port.parents) > 4 else []
    places.append(str(Path(os.path.expanduser("~")) / "OpenRAC" / "*" / "rac3" / "data" / "port" / "*"))
    for place in places:
        for root in sorted(glob.glob(place)):
            for level in ("level_03", "level_06"):
                f = Path(root, level, "mobys", f"moby_{POD_CLASS}.glb")
                if f.is_file():
                    return f
    return None


def u32(b, at):
    return struct.unpack_from("<I", b, at)[0]


def i32(b, at):
    return struct.unpack_from("<i", b, at)[0]


def tone_rate(note, fine):
    """A tone's rate at note 60 (the port's tone_pitch): a negative centre is a sample at the console's rate."""
    n = abs(note) * 128 - fine
    return OUTPUT_RATE * 2.0 ** ((60 * 128 - n) / 1536.0) * (1.0 if note < 0 else 44100 / 48000)


def adpcm(frames):
    """The console's sound ADPCM as 16-bit samples (the port's adpcm.cpp)."""
    k0, k1 = (0, 60, 115, 98, 122), (0, 0, -52, -55, -60)
    out = array("h")
    h1 = h2 = 0
    for at in range(0, len(frames) - 15, 16):
        shift, f = frames[at] & 0x0F, min(frames[at] >> 4, 4)
        for byte in frames[at + 2:at + 16]:
            for nib in (byte & 0x0F, byte >> 4):
                s = (((nib - 16 if nib >= 8 else nib) << 12) >> shift) + ((k0[f] * h1 + k1[f] * h2 + 32) >> 6)
                s = max(-32768, min(32767, s))
                h2, h1 = h1, s
                out.append(s)
    if out.itemsize == 2 and struct.pack("=h", 1) != struct.pack("<h", 1):
        out.byteswap()
    return out.tobytes()


def wav(rate, pcm):
    return (b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt " +
            struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16) + b"data" + struct.pack("<I", len(pcm)) + pcm)


def bank_sound(bank, number, looped):
    """(rate, pcm, tone volume / 127) of bank sound `number`'s first tone (each of the pod's has one), from a
    989snd bank file (version 1 or Up Your Arsenal's 3: the port's sound_bank.cpp). A loop is its looping part."""
    kind, chunks, b_at, b_size, s_at, s_size = struct.unpack_from("<6I", bank, 0)
    block, samples = bank[b_at:b_at + b_size], bank[s_at:s_at + s_size]
    if kind != 3 or chunks != 2 or block[:4] != b"SBlk":
        raise ValueError("not a 989snd bank")
    version, count = u32(block, 4), struct.unpack_from("<h", block, 0x16)[0]
    first_sound, first_grain = u32(block, 0x1C), u32(block, 0x20)
    data = u32(block, 0x34) if version >= 2 else 0
    if not 0 <= number < count:
        raise ValueError(f"sound {number} not in the bank")
    vol, _, _, grains, _, _, offset = struct.unpack_from("<bbhBbHI", block, first_sound + 12 * number)
    for k in range(grains):
        if version >= 2:
            op = u32(block, first_grain + offset + 8 * k)
            kind, rec = op >> 24, data + (op & 0xFFFFFF)
        else:
            kind, rec = u32(block, first_grain + offset + 0x28 * k), first_grain + offset + 0x28 * k + 8
        if kind not in (1, 9):
            continue
        _, tvol, note, fine = struct.unpack_from("<bbbb", block, rec)
        at = u32(block, rec + 16)
        end = at
        while end + 16 <= len(samples) and not samples[end + 1] & 1:
            end += 16
        frames = samples[at:end + 16]
        pcm = adpcm(frames)
        if looped:  # from its loop start (flag 4) to its end, decoded with the history before it
            starts = [i for i in range(0, len(frames), 16) if frames[i + 1] & 4]
            if starts:
                pcm = pcm[starts[0] // 16 * 56:]
        return round(tone_rate(note, fine)), pcm, max(vol, 0) / 127.0 * max(tvol, 0) / 127.0
    raise ValueError(f"sound {number} has no tone")


def lerp(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def hud_screen(w, h, rgba):
    """The terminal's screen (the orange in SCREEN) in the HUD's blues: its shade from the dark fill to the frame's blue."""
    px = bytearray(rgba)
    x0, y0, x1, y1 = (round(c * w / 128) for c in SCREEN)
    for y in range(y0, min(y1, h)):
        for x in range(x0, min(x1, w)):
            i = (y * w + x) * 4
            hue, sat, val = colorsys.rgb_to_hsv(px[i] / 255, px[i + 1] / 255, px[i + 2] / 255)
            if not 20 / 360 <= hue <= 65 / 360 or sat < 0.3:
                continue
            t = (val - 0.25) / 0.55
            px[i:i + 3] = bytes(lerp(HUD_DARK, HUD_BLUE, min(max(t, 0.0), 1.0)) if t <= 1.0 else
                                lerp(HUD_BLUE, HUD_WHITE, min((t - 1.0) * 2.0, 1.0)))
    return bytes(px)


def megacorp(w, h, rgba, lw, lh, logo):
    """Gadgetron's G (on its flat blue, the picture's corner) made Megacorp's emblem: Going Commando's own, from its
    Megacorp crates' picture (LOGO there: its blue frame, the dark inside it), in the frame's place a steel frame and in
    the inside's a dark slate, fitted to 56 of the 64 pixels across, sampled smoothly (4 x 4 samples a pixel)."""
    x0, y0, x1, y1 = (round(c * lw / 128) for c in LOGO)
    cw, ch = x1 - x0, y1 - y0
    edge = [[0.0] * cw for _ in range(ch)]  # how much each pixel is the frame
    for y in range(ch):
        for x in range(cw):
            i = ((y0 + y) * lw + x0 + x) * 4
            hue, sat, val = colorsys.rgb_to_hsv(logo[i] / 255, logo[i + 1] / 255, logo[i + 2] / 255)
            if 0.48 < hue < 0.64:
                edge[y][x] = min(max((sat - 0.2) / 0.3, 0.0), 1.0) * min(max((val - 0.12) / 0.2, 0.0), 1.0)
    inside = [[True] * cw for _ in range(ch)]
    todo = [(x, y) for x in range(cw) for y in (0, ch - 1)] + [(x, y) for y in range(ch) for x in (0, cw - 1)]
    while todo:  # outside: what the crop's edge reaches without crossing the frame
        x, y = todo.pop()
        if 0 <= x < cw and 0 <= y < ch and inside[y][x] and edge[y][x] < 0.5:
            inside[y][x] = False
            todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    frame = [(x, y) for y in range(ch) for x in range(cw) if edge[y][x] >= 0.5]
    if len(frame) < 200:
        raise ValueError("no Megacorp emblem where it should be")
    fx0, fx1 = min(x for x, _ in frame), max(x for x, _ in frame) + 1
    fy0, fy1 = min(y for _, y in frame), max(y for _, y in frame) + 1
    fw, fh = fx1 - fx0, fy1 - fy0
    scale = w * 56 / 64 / fw
    ox, oy = (w - fw * scale) / 2, (h - fh * scale) / 2
    back, slate = tuple(rgba[0:3]), (48, 53, 63)

    def at(u, v, steel):  # the emblem's colour at a crop pixel, outside it the blue
        if not (0 <= u < cw and 0 <= v < ch):
            return back
        e = edge[v][u]
        under = slate if inside[v][u] and e < 0.5 else back
        return lerp(under, steel, e)

    out = bytearray(rgba)
    for y in range(h):
        steel = lerp((218, 226, 236), (150, 164, 182), min(max((y - oy) / (fh * scale), 0.0), 1.0))
        for x in range(w):
            c = [0.0, 0.0, 0.0]
            for sy in range(4):
                for sx in range(4):
                    u = fx0 + (x + (sx + 0.5) / 4 - ox) / scale - 0.5
                    v = fy0 + (y + (sy + 0.5) / 4 - oy) / scale - 0.5
                    iu, iv = math.floor(u), math.floor(v)
                    fu, fv = u - iu, v - iv
                    top = lerp(at(iu, iv, steel), at(iu + 1, iv, steel), fu)
                    bot = lerp(at(iu, iv + 1, steel), at(iu + 1, iv + 1, steel), fu)
                    for k, val in enumerate(lerp(top, bot, fv)):
                        c[k] += val / 16
            out[(y * w + x) * 4:(y * w + x) * 4 + 4] = bytes(round(v) for v in c) + b"\xff"
    return bytes(out)


def logo_picture(gc_port):
    """Going Commando's Megacorp crates' picture (its classes 108176-108185 as OpenRAC extracts them, in most of its
    levels), as OpenRAC extracted it."""
    import json
    if not gc_port:
        return None
    for cls in range(108176, 108186):
        for f in sorted(Path(gc_port).parent.glob(f"level_*/mobys/moby_{cls}.glb")):
            d = f.read_bytes()
            j = json.loads(d[20:20 + u32(d, 12)])
            uri = (j.get("images") or [{}])[0].get("uri", "")
            if uri and (f.parent / uri).is_file():
                return f.parent / uri
    return None


_CT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
_NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def glb_read(data):
    """A .glb's JSON and binary chunk."""
    import json
    n = u32(data, 12)
    return json.loads(data[20:20 + n]), data[20 + n + 8:20 + n + 8 + u32(data, 20 + n)]


def acc_rows(j, b, i):
    """Accessor i's elements, each a tuple of its components."""
    a = j["accessors"][i]
    v = j["bufferViews"][a["bufferView"]]
    ct, nc = _CT[a["componentType"]], _NC[a["type"]]
    size = struct.calcsize("<" + ct * nc)
    stride, at = v.get("byteStride") or size, v.get("byteOffset", 0) + a.get("byteOffset", 0)
    return [struct.unpack_from("<" + ct * nc, b, at + k * stride) for k in range(a["count"])]


def glb_part(j, b, take, glow=False):
    """The model with only the triangles `take(prim, (i0, i1, i2))` keeps, its accessors packed again (its other
    vertices left out); None when it keeps none. `glow`: no light slots, a colour past the light's clamp, the corners
    moved out along their normals (pod_glow.glb)."""
    import copy
    import json
    out = copy.deepcopy(j)
    blob, accs, views = bytearray(), [], []

    def add(rows, ctype, kind, normalized=False, bounds=False):
        ct, nc = _CT[ctype], _NC[kind]
        blob.extend(b"\0" * (-len(blob) % 4))
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(rows) * struct.calcsize("<" + ct * nc)})
        blob.extend(b"".join(struct.pack("<" + ct * nc, *r) for r in rows))
        a = {"bufferView": len(views) - 1, "componentType": ctype, "count": len(rows), "type": kind}
        if normalized:
            a["normalized"] = True
        if bounds:
            a["min"] = [min(r[c] for r in rows) for c in range(nc)]
            a["max"] = [max(r[c] for r in rows) for c in range(nc)]
        accs.append(a)
        return len(accs) - 1

    def again(i):
        a = j["accessors"][i]
        return add(acc_rows(j, b, i), a["componentType"], a["type"], a.get("normalized", False))

    meshes, mesh_new = [], {}
    for mi, m in enumerate(j["meshes"]):
        prims = []
        for p in m["primitives"]:
            idx = [r[0] for r in acc_rows(j, b, p["indices"])]
            tris = [t for t in (tuple(idx[k:k + 3]) for k in range(0, len(idx) - 2, 3)) if take(p, t)]
            if not tris:
                continue
            used = sorted({v for t in tris for v in t})
            where = {v: k for k, v in enumerate(used)}
            q = {k: v for k, v in p.items() if k not in ("attributes", "indices")}
            q["attributes"] = {}
            normals = acc_rows(j, b, p["attributes"]["NORMAL"]) if glow and "NORMAL" in p["attributes"] else None
            for name, ai in p["attributes"].items():
                if glow and name == "_LIGHT_SLOT":
                    continue
                a = j["accessors"][ai]
                rows = acc_rows(j, b, ai)
                rows = [rows[v] for v in used]
                if glow and name == "POSITION" and normals:
                    rows = [tuple(c + GLOW_NUDGE * n for c, n in zip(rows[k], normals[v])) for k, v in enumerate(used)]
                q["attributes"][name] = add(rows, a["componentType"], a["type"], a.get("normalized", False),
                                            name == "POSITION")
            if glow:
                q["attributes"]["COLOR_0"] = add([(GLOW_COLOUR, GLOW_COLOUR, GLOW_COLOUR, 1.0)] * len(used), 5126, "VEC4")
            q["indices"] = add([(where[v],) for t in tris for v in t], 5125 if len(used) > 65535 else 5123, "SCALAR")
            prims.append(q)
        if prims:
            mesh_new[mi] = len(meshes)
            meshes.append(dict(m, primitives=prims))
    if not meshes:
        return None
    out["meshes"] = meshes
    for nd in out["nodes"]:
        if "mesh" in nd:
            if nd["mesh"] in mesh_new:
                nd["mesh"] = mesh_new[nd["mesh"]]
            else:
                del nd["mesh"]
                nd.pop("skin", None)
    for sk in out.get("skins", []):
        if "inverseBindMatrices" in sk:
            sk["inverseBindMatrices"] = again(sk["inverseBindMatrices"])
    for an in out.get("animations", []):
        for sm in an["samplers"]:
            sm["input"], sm["output"] = again(sm["input"]), again(sm["output"])
    out["accessors"], out["bufferViews"] = accs, views
    blob.extend(b"\0" * (-len(blob) % 4))
    out["buffers"] = [{"byteLength": len(blob)}]
    body = json.dumps(out, separators=(",", ":")).encode()
    body += b" " * (-len(body) % 4)
    return (b"glTF" + struct.pack("<II", 2, 12 + 8 + len(body) + 8 + len(blob)) + struct.pack("<I", len(body)) +
            b"JSON" + body + struct.pack("<I", len(blob)) + b"BIN\0" + bytes(blob))


def coll_pieces(blob):
    """The class's collision blob (its triangles; joints' and primitives' shapes, which none of the pod's has, left
    out) in pieces of at most COLL_PIECE bytes: pod_coll.bin; None for none."""
    _, _, prims, face_bytes, vert_bytes = struct.unpack_from("<HHiii", blob, 0)
    if face_bytes <= 0 or vert_bytes <= 0:
        return None
    at = 0x10 + prims
    verts = [struct.unpack_from("<hhh", blob, at + 8 * k) for k in range(vert_bytes // 8)]
    faces = [struct.unpack_from("<4B", blob, at + vert_bytes + 4 * k) for k in range(face_bytes // 4)]
    pieces, cur, used = [], [], {}

    def size(nv, nf):
        return 0x10 + 8 * (nv + nv % 2) + 4 * nf

    def flush():
        vs = sorted(used, key=used.get)
        vs += vs[-1:] * (len(vs) % 2)
        data = struct.pack("<HHiii", 0, 0, 0, 4 * len(cur), 8 * len(vs))
        data += b"".join(struct.pack("<hhhh", *verts[v], 0) for v in vs)
        data += b"".join(struct.pack("<4B", used[f[0]], used[f[1]], used[f[2]], f[3]) for f in cur)
        pieces.append(data)

    for f in faces:
        if max(f[:3]) >= len(verts):
            continue
        new = {v for v in f[:3] if v not in used}
        if cur and size(len(used) + len(new), len(cur) + 1) > COLL_PIECE:
            flush()
            cur, used, new = [], {}, set(f[:3])
        for v in f[:3]:
            used.setdefault(v, len(used))
        cur.append(f)
    if cur:
        flush()
    if len(pieces) > COLL_PIECES:
        raise ValueError(f"its collision needs {len(pieces)} pieces (the mod takes {COLL_PIECES})")
    return COLL_MAGIC + struct.pack("<I", len(pieces)) + b"".join(struct.pack("<I", len(x)) + x for x in pieces)


def pod_model(glb, target, gc_port, log):
    """pod.glb (without its walls), pod_walls.glb and pod_glow.glb with their pictures beside them: OpenRAC's model
    points at its level's pictures (../textures/), which here would be the imports' own. The 128-pixel one has the
    terminal's screen in the HUD's blues, the 64-pixel one (the G) Megacorp's emblem."""
    import json
    import msf_colours
    import pngio
    d = glb.read_bytes()
    n = u32(d, 12)
    j = json.loads(d[20:20 + n])
    logo = logo_picture(gc_port)
    for im in j.get("images", []):
        uri = im.get("uri", "")
        name = Path(uri).name
        src = glb.parent / uri
        if not uri or not src.is_file():
            raise ValueError(f"the pod's picture {name} is missing")
        data = src.read_bytes()
        w, h, rgba = pngio.read(data)
        if "chrome" not in name and w == 128:
            data = msf_colours.rgba_png(w, h, hud_screen(w, h, rgba))
        elif "chrome" not in name and w == 64:
            try:
                if not logo:
                    raise ValueError("no Megacorp crate in OpenRAC's Going Commando")
                lw, lh, lp = pngio.read(logo.read_bytes())
                data = msf_colours.rgba_png(w, h, megacorp(w, h, rgba, lw, lh, lp))
            except ValueError as e:
                log(f"Up Your Arsenal Armor Vendor: {e}: Gadgetron's G stays")
        (target / name).write_bytes(data)
        im["uri"] = name
    b = glb_read(d)[1]
    dom = {}  # each primitive's vertices' strongest joint, and light slots

    def info(p):
        key = id(p)
        if key not in dom:
            js, ws = acc_rows(j, b, p["attributes"]["JOINTS_0"]), acc_rows(j, b, p["attributes"]["WEIGHTS_0"])
            slots = acc_rows(j, b, p["attributes"]["_LIGHT_SLOT"]) if "_LIGHT_SLOT" in p["attributes"] else None
            dom[key] = ([jv[max(range(4), key=lambda c: wv[c])] for jv, wv in zip(js, ws)],
                        [x[0] for x in slots] if slots else None)
        return dom[key]

    def walls(p, t):
        return all(info(p)[0][v] == WALL_JOINT for v in t)

    def glows(p, t):
        slots = info(p)[1]
        return slots is not None and all(slots[v] < -1.5 for v in t)

    parts = {"pod.glb": glb_part(j, b, lambda p, t: not walls(p, t)), "pod_walls.glb": glb_part(j, b, walls),
             "pod_glow.glb": glb_part(j, b, glows, glow=True)}
    for name, data in parts.items():
        if data is None:
            raise ValueError(f"the pod's model has nothing for {name}")
        (target / name).write_bytes(data)


def pod_import(iso, glb, out, log=print, gc_port=None):
    """imports/pod from the disc image `iso` and OpenRAC's extracted pod `glb` (Going Commando's port folder
    `gc_port` for Megacorp's emblem); True when written."""
    import games
    import mobys
    import wads
    from disc import Disc
    from formats import overlay_sections, unpack
    from level import decoded, load_wad_level

    disc = Disc(Path(iso))
    version = wads.identify(disc)
    src = wads.WadDisc(disc, version)
    entry = src.level(POD_LEVEL)
    lv = load_wad_level(src, entry)
    g, core, index = lv.gameplay, lv.core, lv.index

    # The pod: its record, its pvars (four camera numbers: the same path on every disc seen), its class.
    pods = [m for m in mobys.moby_instances(g, games.RAC3) if m["class_id"] == POD_CLASS]
    if not pods:
        raise ValueError("the pod is not on the Starship Phoenix of this disc")
    pod = pods[0]
    origin, yaw = pod["matrix"][12:15], pod["rotation"][2]
    table, pvars = u32(g, 0x5C), u32(g, 0x60)

    def blob(k):
        off, size = struct.unpack_from("<ii", g, table + 8 * k)
        return g[pvars + off:pvars + off + size]

    cameras = blob(pod["fields"]["pvar_index"])
    cam_table = u32(g, 0x08)
    cam = i32(cameras, 0)
    if not 0 <= cam < i32(g, cam_table):
        raise ValueError("the pod's camera is missing")
    rec = blob(i32(g, cam_table + 0x10 + 32 * cam + 28))
    path_i, look_i, moby_i = i32(rec, 0x20), i32(rec, 0x24), i32(rec, 0x28)
    look = struct.unpack_from("<3f", rec, 0x2C)
    duration = struct.unpack_from("<h", rec, 0x3A)[0]
    fade_in, fade_out = int(rec[0x54] == 0), int(rec[0x55] == 0)

    paths = u32(g, 0x78)
    count, data_at = i32(g, paths), paths + i32(g, paths + 4)

    def path(i):
        """Path i's points, relative to the pod: its place taken off, turned back by its yaw."""
        if not 0 <= i < count:
            return []
        at = data_at + i32(g, paths + 0x10 + 4 * i)
        c, s = math.cos(-yaw), math.sin(-yaw)
        pts = []
        for k in range(min(i32(g, at), PATH_MAX)):
            x, y, z = (struct.unpack_from("<f", g, at + 0x10 + 16 * k + 4 * n)[0] - origin[n] for n in range(3))
            pts.append((c * x - s * y, s * x + c * y, z))
        return pts

    pts = path(path_i)
    if len(pts) < 2:
        raise ValueError("the pod's camera path is missing")
    look_pts = path(look_i) if moby_i != pod["index"] else []
    look_mode = 1 if look_pts else 0

    # Where Ratchet stands in it (its level's program data), else the value every disc seen has.
    stand = (-0.25, 0.0, 0.0)
    try:
        ov = overlay_sections(lv.program)
        want = STAND_AT.get(version.key, STAND_AT["ntsc"])
        for sec in ov["sections"]:
            if sec["address"] <= want < sec["address"] + sec["bytes"]:
                v = struct.unpack_from("<3f", lv.program, sec["offset"] + want - sec["address"])
                if all(abs(c) < 2.0 for c in v) and any(v):
                    stand = v
    except Exception:  # the default stands
        pass

    # Its class: scale, sounds (each a level-bank sound once the core index's remap gives its number), sequences.
    row = next(((m, unpack("<i", e)[0]) for m, e in enumerate(lv.table(0x18, 32)) if unpack("<ii", e)[1] == POD_CLASS),
               None)
    if row is None:
        raise ValueError("the pod's class is not on the Starship Phoenix of this disc")
    m, at = row
    head = core[at:at + 0x60]
    scale = struct.unpack_from("<f", head, 0x24)[0] * POD_SCALE
    defs, ndefs = u32(head, 0x28), head[0x0D]
    remap = u32(index, 0x70)
    r_off, r_n = struct.unpack_from("<hh", index, remap + 8 + 4 * m)
    bank_word = i32(index, remap + r_off)
    ids = [struct.unpack_from("<H", index, remap + r_off + 4 + 4 * k)[0] for k in range(max(0, min(r_n - 1, ndefs)))]
    s, c = unpack("<ii", entry["level"]["header"], 0x18)
    bank = decoded(disc.sectors(entry["level"]["lba"] + s, c)) if c > 0 and bank_word == -1 else None

    target = out / "pod"
    if target.exists():
        shutil.rmtree(target)
    target.mkdir(parents=True)
    sounds = []
    for k in range(6):
        if k not in SOUNDS or k >= len(ids) or bank is None:
            sounds.append((0, 0, 0, 0, 0, 0, 0, 0))
            continue
        d = core[at + defs + 32 * k:at + defs + 32 * k + 32]
        near, far = struct.unpack_from("<2f", d, 0)
        v_far, v_near = struct.unpack_from("<2i", d, 8)
        loop = d[0x18]
        try:
            rate, pcm, mix = bank_sound(bank, ids[k], loop)
        except ValueError as e:
            log(f"Up Your Arsenal Armor Vendor: sound {k} left out ({e})")
            sounds.append((0, 0, 0, 0, 0, 0, 0, 0))
            continue
        (target / f"pod_{k}.wav").write_bytes(wav(rate, pcm))
        sounds.append((near, far, v_near / 1024.0, v_far / 1024.0, mix, int(bool(loop)), rate, 1))

    seq_frames, seq_rate, trigs = [0] * 4, [0.0] * 4, []
    seqs = core[at + 0x0C] if at + 0x0C < len(core) else 0
    for q in range(min(seqs, 4)):
        so = i32(core, at + 0x48 + 4 * q)
        if so <= 0:
            continue
        o = at + so
        frames, _, ntrig = core[o + 0x10], core[o + 0x11], core[o + 0x12]
        rate = struct.unpack_from("<f", core, o + 0x18)[0]
        if not rate > 0.0 and frames:
            rate = struct.unpack_from("<f", core, at + (u32(core, o + 0x1C) & 0x0FFFFFFF))[0]
        seq_frames[q], seq_rate[q] = frames, rate
        for t in range(ntrig):
            snd, frame = struct.unpack_from("<hH", core, o + 0x1C + 4 * frames + 4 * t)
            if 0 <= snd < 6 and len(trigs) < TRIG_MAX:
                trigs.append((q, frame / 16.0, snd))

    look_fill = look_pts + [(0.0, 0.0, 0.0)] * (PATH_MAX - len(look_pts))
    pts_fill = pts + [(0.0, 0.0, 0.0)] * (PATH_MAX - len(pts))
    trig_fill = trigs + [(0, 0.0, 0)] * (TRIG_MAX - len(trigs))
    blob_out = POD_HEAD.pack(POD_MAGIC, scale, *stand, *look, look_mode, duration, fade_in, fade_out, len(pts),
                             len(look_pts), len(trigs), *seq_frames, *seq_rate)
    blob_out += b"".join(POD_TRIG.pack(*t) for t in trig_fill)
    blob_out += b"".join(POD_SOUND.pack(*s) for s in sounds)
    blob_out += b"".join(struct.pack("<3f", *p) for p in pts_fill)
    blob_out += b"".join(struct.pack("<3f", *p) for p in look_fill)
    assert len(blob_out) == POD_SIZE
    pod_model(Path(glb), target, gc_port, log)
    # Its collision (the class's: its base, ramp, floor, terminal, struts and the hood standing at the back, as it
    # stands open; the walls have none), for the mod's hidden mobys at each pod.
    coll = u32(head, 0x10)
    pieces = None
    if coll and at + coll + 0x10 <= len(core):
        _, _, prims, face_bytes, vert_bytes = struct.unpack_from("<HHiii", core, at + coll)
        pieces = coll_pieces(core[at + coll:at + coll + 0x10 + max(prims, 0) + max(face_bytes, 0) +
                                  max(vert_bytes, 0)])
    if pieces is None:
        raise ValueError("the pod's class has no collision on this disc")
    (target / "pod_coll.bin").write_bytes(pieces)
    (target / "pod.bin").write_bytes(blob_out)  # last: without it the mod keeps the Cosmetics Stations
    log(f"Up Your Arsenal Armor Vendor: the pod, {sum(1 for x in sounds if x[7])} sounds, a camera path of "
        f"{len(pts)} points, its collision in {u32(pieces, 8)} pieces")
    return True
