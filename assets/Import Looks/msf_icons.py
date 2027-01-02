"""MSF 3.8.0 (the user's): the icons for the Cosmetics Stations, the ship's wrench menu and the Armor Vendors, for
what Going Commando has no icon of (imports/icons.bin, read by MSF's src/icons.h):

- Up Your Arsenal's and Deadlocked's own armor icons, from their HUDs on the player's discs (OpenRAC's readers):
  Up Your Arsenal's 0xEA92, 0xEA93, 0xEA95, 0xEA96 (the Alpha Combat Suit, Magnaplate, Aegis Mark V, Infernox; 3.9.5:
  its Adamantine's, 0xEA94, is Infernox's picture, which Up Your Arsenal tells apart only by its tint, so Adamantine's
  is made as below),
  Deadlocked's 0x759D, 0x759E, 0x75A1, 0x75A0, 0x75A2 (Marauder, Avenger, Crusader, Vindicator, Liberator);
- every other imported look: its head seen face on (3.9.5: an armor's helmet worn apart, its helmet), filled, its
  darkest parts (eyes, a visor, a mouth) cut out, as Going Commando draws its armors' icons; the helmets Going Commando
  has no icon for (Carbonox, Infernox, Deadlocked's) the same way, the helmet alone (4.0.0: a helmet's parts cut out
  wherever clearly darker than round them, so a helmet dark all over, as Deadlocked's, keeps its lines);
- the three Omniwrenches' heads, upright, and the lightsaber's handle, across corner to corner.

Each icon is 4-bit opacity, MSF_SIDE square (two texels a byte, the left one high, rows top first): MSF paints it over
a game picture in the icon's own colour. icons.bin: b"MSFJ", count (u16), side, 0, then per icon its name (16 bytes,
NUL padded: a look's id, h:<helmet>, w<wrench>) and its texels. Pure Python."""

import math
import struct

SIDE = 64
SUB = 2  # drawn at twice the size, then averaged
UYA_HUD = {0xEA92: "uya0", 0xEA93: "uya1", 0xEA95: "uya3", 0xEA96: "uya4"}
DL_HUD = {0x759D: "dl0", 0x759E: "dl1", 0x75A1: "dl2", 0x75A0: "dl3", 0x75A2: "dl4"}
GC_HELMETS = {"commando", "magnaplate", "adamantine", "aegis"}  # Going Commando's Megacorp Helmet icon stands for them


def packed(grid, n):
    """An n x n grid of opacities (0-1) as SIDE x SIDE 4-bit texels (averaged n // SIDE at a time)."""
    k = n // SIDE
    out = bytearray(SIDE * SIDE // 2)
    for y in range(SIDE):
        for x in range(SIDE):
            s = sum(grid[(y * k + j) * n + x * k + i] for j in range(k) for i in range(k)) / (k * k)
            a = max(0, min(15, int(s * 15 + 0.5)))
            i = y * SIDE + x
            out[i >> 1] |= a << (0 if i & 1 else 4)
    return bytes(out)


def hud_icon(texture):
    """A game's HUD picture (OpenRAC's Texture) as opacities: its alpha, darker texels less (as the games shade them),
    centred on a SIDE square at its own size, doubled."""
    w, h = texture.width, texture.height
    cols = texture.colours
    lum = [(0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]) for c in cols]
    used = [texture.pixels[i] for i in range(w * h) if cols[texture.pixels[i]][3] > 0]
    top = max((lum[v] for v in used), default=1.0) or 1.0
    k = max(1, min(SIDE // w, SIDE // h))
    grid = [0.0] * (SIDE * SIDE)
    ox, oy = (SIDE - w * k) // 2, (SIDE - h * k) // 2
    for y in range(h * k):
        for x in range(w * k):
            v = texture.pixels[(y // k) * w + x // k]
            grid[(oy + y) * SIDE + ox + x] = cols[v][3] / 255.0 * min(1.0, lum[v] / top)
    return packed(grid, SIDE)


def hud_icons(iso, keys, log):
    """{key: Texture} of the HUD icons `keys` on a disc (Up Your Arsenal's, Deadlocked's): the HUD is one set, the same in
    every level (OpenRAC's pictures.hud_pictures), read from its first level that has it."""
    import wads
    from disc import Disc
    from level import decoded, load_wad_level
    from pictures import hud_icons as icons_of
    disc = Disc(iso)
    src = wads.WadDisc(disc, wads.identify(disc))
    for e in src.levels():
        if "level" not in e:
            continue
        try:
            lvl = load_wad_level(src, src.level(e["id"]))
            header = lvl.stored.get("hud_header")
            if not header:
                continue
            banks = [decoded(b) if b[:3] == b"WAD" else b for b in (lvl.stored[f"hud_bank_{i}"] for i in range(5))]
            found = {}
            for number, t in icons_of(header, banks):
                if number & 0xFFFF in keys:
                    found[number & 0xFFFF] = t
            return found
        except Exception as ex:  # a level it can't read: the next
            log(f"Icons: a level of {iso.name} not read ({ex})")
    return {}


class _Pictures:
    """The parts' pictures, read once each (RGBA texels)."""

    def __init__(self, dirs):
        self.dirs, self.cache = dirs, {}

    def get(self, uri):
        import pngio
        if not uri:
            return None
        name = uri.rsplit("/", 1)[-1]
        f = next((d / name for d in self.dirs if (d / name).is_file()), None)
        if f is None:
            return None
        if f not in self.cache:
            try:
                self.cache[f] = pngio.read(f.read_bytes())
            except Exception:  # a picture it can't read: the part drawn solid
                self.cache[f] = None
        return self.cache[f]


def _raster(tris, n, pictures):
    """Triangles ((sx, sy, depth, u, v) x 3, picture) drawn nearest first onto n x n: per texel its depth and its
    picture's lightness there (1 where it has none), None where nothing is."""
    depth = [None] * (n * n)
    light = [0.0] * (n * n)
    for pts, pic in tris:
        (x0, y0, z0, u0, v0), (x1, y1, z1, u1, v1), (x2, y2, z2, u2, v2) = pts
        d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(d) < 1e-9:
            continue
        for py in range(max(0, int(min(y0, y1, y2))), min(n - 1, int(max(y0, y1, y2))) + 1):
            for px in range(max(0, int(min(x0, x1, x2))), min(n - 1, int(max(x0, x1, x2))) + 1):
                qx, qy = px + 0.5, py + 0.5
                a = ((y1 - y2) * (qx - x2) + (x2 - x1) * (qy - y2)) / d
                b = ((y2 - y0) * (qx - x2) + (x0 - x2) * (qy - y2)) / d
                c = 1.0 - a - b
                if a < -1e-6 or b < -1e-6 or c < -1e-6:
                    continue
                z = a * z0 + b * z1 + c * z2
                i = py * n + px
                if depth[i] is not None and depth[i] >= z:
                    continue
                if pic:  # its picture clear there (glass): what is behind it shows
                    w, h, px_ = pic
                    u, v = (a * u0 + b * u1 + c * u2) % 1.0, (a * v0 + b * v1 + c * v2) % 1.0
                    k = (min(h - 1, int(v * h)) * w + min(w - 1, int(u * w))) * 4
                    if px_[k + 3] < 64:
                        continue
                    light[i] = (0.3 * px_[k] + 0.59 * px_[k + 1] + 0.11 * px_[k + 2]) / 255.0
                else:
                    light[i] = 1.0
                depth[i] = z
    return depth, light


def _count(parts):
    return sum(len(p["tris"]) for p in parts)


def head_of(prims, head, neck_z):
    """A look's head: the triangles on his head's joints; where that is little of what is above his neck (a skin that
    hangs its head on his neck's joint, 6), those on either above his neck and no farther out than it is tall (not the
    shoulders, nor arms held out)."""
    import msf_parts as mp
    _, face = mp.split(prims, head)
    out = []
    for p in prims:
        joints, weights = p["attrs"]["JOINTS_0"][0], p["attrs"]["WEIGHTS_0"][0]
        pos = p["attrs"]["POSITION"][0]
        on = [j[max(range(4), key=lambda k: w[k])] in head or j[max(range(4), key=lambda k: w[k])] == 6 for j, w in zip(joints, weights)]
        tris = [t for t in p["tris"] if all(on[i] and pos[i][2] >= neck_z for i in t)]
        if tris:
            out.append(dict(p, tris=tris))
    if face and _count(face) >= _count(out) // 2:
        return face
    if not out:
        return face
    top = max(p["attrs"]["POSITION"][0][i][2] for p in out for t in p["tris"] for i in t)
    wide = max(1.0, top - neck_z)
    near = []
    for p in out:
        pos = p["attrs"]["POSITION"][0]
        tris = [t for t in p["tris"] if all(abs(pos[i][1]) <= wide for i in t)]
        if tris:
            near.append(dict(p, tris=tris))
    return near or out


def _span(values):
    """Their range with the farthest half percent each side left out (a stray vertex, an antenna's tip)."""
    v = sorted(values)
    n = len(v)
    return v[min(n - 1, n // 200)], v[max(0, n - 1 - n // 200)]


def model_icon(prims, pictures, view, keep=None, turn=0.0, helmet=False):
    """The parts seen along a view (view(x, y, z) -> (across, up, toward the eye)), fitted to the icon (turned `turn`
    radians first): filled, its dark parts much darker than round them cut out (4.0.0: a helmet's, every part clearly
    darker than round it, so one dark all over, as Deadlocked's, keeps its lines: the user's pick). None when empty."""
    n = SIDE * SUB
    pts3 = []
    for p in prims:
        pos = p["attrs"]["POSITION"][0]
        uv = p["attrs"]["TEXCOORD_0"][0] if "TEXCOORD_0" in p["attrs"] else None
        pic = pictures.get(p["uri"]) if uv and not p.get("metal") else None
        for t in p["tris"]:
            if keep and not all(keep(pos[i]) for i in t):
                continue
            tri = []
            for i in t:
                a, u, z = view(*pos[i])
                if turn:
                    a, u = a * math.cos(turn) - u * math.sin(turn), a * math.sin(turn) + u * math.cos(turn)
                tri.append((a, u, z, uv[i][0] if uv else 0.0, uv[i][1] if uv else 0.0))
            pts3.append((tri, pic))
    if not pts3:
        return None
    x0, x1 = _span([q[0] for tri, _ in pts3 for q in tri])
    y0, y1 = _span([q[1] for tri, _ in pts3 for q in tri])
    span = max(x1 - x0, y1 - y0) or 1.0
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    for fit in range(2):  # fitted to all of it, then to its body (what is left thinned by 3 texels: no antennae, no stalks)
        k = (n - 4 * SUB) / span
        tris = [([(n / 2 + (a - cx) * k, n / 2 - (u - cy) * k, z, s, t) for a, u, z, s, t in tri], pic) for tri, pic in pts3]
        depth, light = _raster(tris, n, pictures)
        if all(d is None for d in depth):
            return None
        if fit:
            break
        r = 3 * SUB // 2
        body = [(x, y) for y in range(r, n - r) for x in range(r, n - r)
                if all(depth[(y + j) * n + x + i] is not None for j in (-r, 0, r) for i in (-r, 0, r))]
        if not body:
            break
        bx0, bx1 = min(p[0] for p in body) - r, max(p[0] for p in body) + r + 1
        by0, by1 = min(p[1] for p in body) - r, max(p[1] for p in body) + r + 1
        if (bx1 - bx0) > 0.9 * (n - 4 * SUB) and (by1 - by0) > 0.9 * (n - 4 * SUB):
            break  # it is all body
        cx, cy = cx + ((bx0 + bx1) / 2 - n / 2) / k, cy - ((by0 + by1) / 2 - n / 2) / k
        span = max(bx1 - bx0, by1 - by0) / k
    # a hole where it is dark and much darker than what is round it (eyes, a visor, a mouth; not a dark head all over)
    r = 3 * SUB
    sl = [0.0] * ((n + 1) * (n + 1))
    sc = [0] * ((n + 1) * (n + 1))
    for y in range(n):
        for x in range(n):
            i, o = y * n + x, (y + 1) * (n + 1) + x + 1
            on = depth[i] is not None
            sl[o] = (light[i] if on else 0.0) + sl[o - 1] + sl[o - n - 1] - sl[o - n - 2]
            sc[o] = (1 if on else 0) + sc[o - 1] + sc[o - n - 1] - sc[o - n - 2]
    grid = [0.0] * (n * n)
    for y in range(n):
        for x in range(n):
            i = y * n + x
            if depth[i] is None:
                continue
            a, b = max(0, x - r), max(0, y - r)
            c, d = min(n, x + r + 1), min(n, y + r + 1)
            cnt = sc[d * (n + 1) + c] - sc[b * (n + 1) + c] - sc[d * (n + 1) + a] + sc[b * (n + 1) + a]
            tot = sl[d * (n + 1) + c] - sl[b * (n + 1) + c] - sl[d * (n + 1) + a] + sl[b * (n + 1) + a]
            mean = tot / max(1, cnt)
            grid[i] = 0.0 if (light[i] < 0.7 * mean if helmet else light[i] < 0.22 and light[i] < 0.5 * mean) else 1.0
    return packed(grid, n)


def face_on(x, y, z):
    """Going Commando's hero faces +x, up +z: seen from in front, his left on the right."""
    return y, z, x


def wrench_view(x, y, z):
    """A wrench's model: its length along x (up), its hook's side y, its flat face toward +z."""
    return y, x, z


def _name(s):
    return s.encode("ascii", "replace")[:15].ljust(16, b"\0")


def build(target, cat, bodies, head, neck_z, helmets, dirs, uya_iso, dl_iso, log):
    """imports/icons.bin: the icons above, for the looks and helmets built and the wrenches copied. Returns the count."""
    import msf_parts as mp
    pictures = _Pictures(dirs)
    icons = {}
    for iso, keys in ((uya_iso, UYA_HUD), (dl_iso, DL_HUD)):
        if not iso:
            continue
        try:
            for key, t in hud_icons(iso, set(keys), log).items():
                icons[keys[key]] = hud_icon(t)
        except Exception as ex:  # the outlines instead
            log(f"Icons: {iso.name}'s armor icons not read ({ex}): outlines in their place")
    for b in bodies:
        i = b["id"]
        if i.startswith("gc") or i in icons or (i.startswith("dl") and i.endswith("d")) or \
                (i.startswith("md") and len(i) == 7):  # the game's, one read, a Duo's or a blue's (its look's)
            continue
        dome = helmets.get(b.get("dome") or "")  # 3.9.5: an armor whose helmet is worn apart (Adamantine): its helmet
        try:
            art = model_icon(dome["prims"] if dome else head_of(b["prims"], head, neck_z) or b["prims"], pictures, face_on,
                             helmet=bool(dome))
        except Exception as ex:
            log(f"Icons: {b['name'] or i} left without one ({ex})")
            continue
        if art:
            icons[i] = art
    for key, h in helmets.items():
        if "~" in key or key in GC_HELMETS or (key.startswith("dl") and key.endswith("d")):
            continue  # a colour of one (the helmet's own), the Megacorp Helmet's icon, a Duo's
        try:
            art = model_icon(h["prims"], pictures, face_on, helmet=True)
        except Exception as ex:
            log(f"Icons: the {h['name']} helmet left without one ({ex})")
            continue
        if art:
            icons["h:" + key] = art
    for n in range(3):  # the Omniwrenches: their heads, upright
        f = target / "mobys" / f"wrench_{n}.glb"
        if not f.is_file():
            continue
        try:
            prims = mp.Glb.read(f).prims()
            xs = [v[0] for p in prims for v in p["attrs"]["POSITION"][0]]
            lo, hi = min(xs), max(xs)

            def spread(a, b):
                ys = [v[1] for p in prims for v in p["attrs"]["POSITION"][0] if a <= v[0] <= b]
                return max(ys) - min(ys) if ys else 0.0
            cut = (hi - lo) * 0.45
            top = spread(hi - cut, hi) >= spread(lo, lo + cut)  # the head: the wider end
            keep = (lambda v: v[0] >= hi - cut) if top else (lambda v: v[0] <= lo + cut)
            view = wrench_view if top else (lambda x, y, z: (-y, -x, z))
            art = model_icon(prims, pictures, view, keep)
            if art:
                icons[f"w{n}"] = art
        except Exception as ex:
            log(f"Icons: Omniwrench {n}'s left out ({ex})")
    saber = next((line.split("|")[2] for line in cat.lines if line.startswith("saber|0|")), None)
    if saber and (target.parent / saber).is_file():
        try:  # the lightsaber: its handle alone, across corner to corner
            prims = [p for p in mp.Glb.read(target.parent / saber).prims()
                     if not p["material"].get("name", "").startswith("saber_blade")]
            art = model_icon(prims, pictures, wrench_view, turn=-math.pi / 4)
            if art:
                icons["w3"] = art
        except Exception as ex:
            log(f"Icons: the lightsaber's left out ({ex})")
    names = sorted(icons)
    (target / "icons.bin").write_bytes(b"MSFJ" + struct.pack("<HBB", len(names), SIDE, 0) +
                                       b"".join(_name(k) + icons[k] for k in names))
    cat.files.append("icons.bin")
    log(f"Icons: {len(names)} made (the imported looks', helmets', wrenches')")
    return len(names)
