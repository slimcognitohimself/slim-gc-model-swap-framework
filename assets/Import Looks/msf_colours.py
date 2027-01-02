"""Model Swap Framework: colour variants of the armors, made from the textures on your own discs.

Every look texture is an 8-bit paletted PNG, as the game keeps them, so a variant is the same image with new
palette colours: the same size and the same pixels. A rule takes palette colours by hue, saturation and
brightness and moves them (another hue, saturation or brightness), keeping each colour's own shading.
Ratchet's face, fur and eyes share an armor's main texture: the pixels in those parts of it keep their
colours (an entry they share with moved pixels is split into a free palette entry). Pure Python: OpenRAC's
own Python runs it."""
import colorsys
import math
import struct
import zlib


def R(h=None, s=(0, 1), v=(0, 1), **to):
    """A rule: the colours it takes (h: degrees, from > to wraps round 0; s, v: 0-1) and what it does:
    hue (set), dh (shift), sat (set), sm / vm (times), va (plus), vg (brightness to this power)."""
    rule = {"s": s, "v": v, "to": to}
    if h:
        rule["h"] = h
    return rule


def _two(rule):
    return {0: [rule], 1: [rule]}


ALPHA = lambda **to: _two(R(h=(185, 240), s=(0.06, 1), **to))
TETRA = lambda **to: _two(R(h=(180, 232), s=(0.18, 1), **to))
MAGNA = lambda **to: _two(R(h=(195, 245), s=(0.12, 1), **to))
DURA = lambda **to: {0: [R(h=(340, 45), s=(0.4, 1), **to)], 1: [R(h=(340, 40), s=(0.15, 1), **to)]}
ADAM = lambda **to: {0: [R(h=(350, 50), s=(0.25, 1), **to)], 1: [R(h=(350, 50), s=(0.2, 1), **to)]}
ELEC = lambda **to: {0: [R(h=(335, 22), s=(0.35, 1), **to)]}
AEGIS = lambda **to: {0: [R(h=(60, 155), s=(0.15, 1), **to)], 1: [R(h=(55, 160), s=(0.1, 1), **to)]}


def INF(body, glow):
    rules = [R(h=(0, 70), s=(0.4, 1), v=(0.82, 1), **glow), R(h=(330, 65), s=(0.2, 1), **body)]
    return {0: rules, 1: rules}


GREY = (0, 0.18)
# Per look: its variants after the standard one, (name, {texture: rules}). A look's textures: Up Your
# Arsenal's in their order (msf_<class>_0000, _0001); Going Commando's as GC_TEXTURES lists them.
COLOURS = {
    "uya0": [("Copper", ALPHA(hue=21, sm=3.2, vm=1.2, vg=0.75)), ("Navy", ALPHA(hue=222, sm=1.7, vm=0.72))],
    "gc1": [("Gold", TETRA(hue=49, sm=1.25, vg=0.45)), ("Silver", TETRA(sat=0.03, vm=1.15))],
    "uya1": [("Gold", MAGNA(hue=48, sm=1.7, vg=0.38)), ("Silver", MAGNA(sat=0.03, vm=1.6))],
    "gc2": [("Cobalt", DURA(hue=212, sm=0.95)), ("Emerald", DURA(hue=115, sm=0.9, vm=0.85))],
    "uya2": [("Obsidian", ADAM(sat=0.05, vm=0.45)), ("Violet", ADAM(hue=272))],
    "gc3": [("Violet", ELEC(hue=278)), ("Obsidian", ELEC(sat=0.04, vm=0.42))],
    "uya3": [("Ember", AEGIS(hue=22)), ("Silver", AEGIS(sat=0.04, vm=1.2))],
    # Violet, Crimson and Obsidian: no chrome layer (no shine; the layer only repeats the body's triangles).
    "uya4": [("Carbonox", INF(dict(sat=0.05, vm=0.95), dict(hue=356, sat=0.97, vm=0.66))),
             ("Violet", dict(INF(dict(hue=268), dict(hue=322, sm=0.75)), nochrome=True))],
    # Crimson: all red (no silver), its light strips black.
    "gc4": [("Crimson", {0: [R(s=GREY, v=(0, 0.47), hue=0, sat=0.78, vm=0.95),
                             R(s=GREY, v=(0.47, 1), hue=0, sat=0.72, vm=0.62)],
                         "strips": True, "nochrome": True}),
            ("Obsidian", {0: [R(s=GREY, vm=0.38)], "nochrome": True})],
}
GC_TEXTURES = {"gc1": ["moby_1016.png", "moby_1018.png"], "gc2": ["moby_1032.png", "moby_1034.png"],
               "gc3": ["moby_1048.png"], "gc4": ["moby_1064.png"]}
# The helmet light of each variant on the dome helmets (the disc's is orange): a hue, "white" or "dim".
DOMES = {"uya1": ("magnaplate", [48, "white"]), "uya2": ("adamantine", ["dim", 272]),
         "uya3": ("aegis", [12, "white"])}
# Ratchet's face, fur and eyes on a look's main texture, in 16ths of its width and height (the same
# places in every Going Commando look and in the Up Your Arsenal armors; none on Infernox or Carbonox).
FACE = {
    "gc": [(3, 0, 7.6, 8.1), (10, 3.4, 16, 10.2), (8.5, 14.8, 12.2, 16), (6.4, 4.1, 7.4, 4.9), (10, 6.4, 11.1, 8.1)],
    "uya": [(0, 3.6, 7.4, 7.6), (4, 0, 7.4, 3.6), (0, 0, 1, 3.6), (7.4, 5.2, 8.7, 7.3), (10.4, 0, 16, 7.3),
            (6.4, 4.1, 7.35, 4.9)],
}
FACE_OF = {"gc1": "gc", "gc2": "gc", "gc3": "gc", "uya0": "gc", "uya1": "uya", "uya2": "uya", "uya3": "uya"}
# 3.9.1: his nose, mouth (its tongue), teeth and eyes, which keep every colour they have (none of them is his fur's, so
# FACE's fur-only rule let a recolour take them: Electrosteel Violet's purple nose and tongue). The Alpha Combat Suit's
# texture is laid out as Going Commando's (its fur too), but for its eye's white.
PARTS = {
    "gc": [(6.3, 4.0, 7.35, 5.0), (9.9, 6.5, 11.5, 8.3), (10.5, 8.35, 12.15, 9.85), (8.45, 13.7, 12.25, 15.15),
           (12.2, 13.7, 16, 16)],
    "uya0": [(6.3, 4.0, 7.35, 5.0), (9.9, 6.5, 11.5, 8.3), (5.0, 12.3, 6.7, 13.9), (8.45, 13.7, 12.35, 15.15),
             (12.3, 13.65, 16, 16)],
    "uya": [(6.3, 4.0, 7.35, 5.0), (7.2, 5.4, 8.9, 7.1), (12.5, 5.4, 14.3, 6.9), (7.2, 2.25, 11.2, 4.7),
            (7.2, 0, 11.2, 2.3), (3.95, 7.55, 7.0, 8.0)],  # ... and the fur under his chin, past FACE's
}
PARTS_OF = {"gc1": "gc", "gc2": "gc", "gc3": "gc", "uya0": "uya0", "uya1": "uya", "uya2": "uya", "uya3": "uya"}


def dark_strips(img, disc):
    """The look's light strips (long thin runs of glowing red on the disc's texture `disc`) made black in
    `img`; round lights stay."""
    red = [False] * 256
    for i, c in enumerate(disc.palette):
        h, s, v = colorsys.rgb_to_hsv(c[0] / 255.0, c[1] / 255.0, c[2] / 255.0)
        red[i] = s > 0.75 and v > 0.2 and (h * 360 < 20 or h * 360 > 340)
    glow = [False] * 256
    for i, c in enumerate(disc.palette):
        h, s, v = colorsys.rgb_to_hsv(c[0] / 255.0, c[1] / 255.0, c[2] / 255.0)
        glow[i] = v > 0.08 and (s < 0.75 or h * 360 < 30 or h * 360 > 330)  # its rim: not the dark body
    black = min(range(len(img.palette)), key=lambda i: sum(img.palette[i]))
    w, h = img.w, img.h
    seen = bytearray(w * h)
    for k in range(w * h):
        if seen[k] or not red[disc.pixels[k]]:
            continue
        stack, run = [k], []
        seen[k] = 1
        while stack:
            q = stack.pop()
            run.append(q)
            x, y = q % w, q // w
            for n in ((q + 1) if x + 1 < w else -1, (q - 1) if x else -1, q + w if y + 1 < h else -1, q - w):
                if 0 <= n < w * h and not seen[n] and red[disc.pixels[n]]:
                    seen[n] = 1
                    stack.append(n)
        xs, ys = [q % w for q in run], [q // w for q in run]
        a, b = max(xs) - min(xs) + 1, max(ys) - min(ys) + 1
        if max(a, b) >= 2 * min(a, b):  # a strip, not a round light: it and its glowing rim
            rim = set(run)
            for _ in range(2):  # two pixels out
                for q in list(rim):
                    x, y = q % w, q // w
                    for n in (q + 1 if x + 1 < w else -1, q - 1 if x else -1, q + w if y + 1 < h else -1, q - w):
                        if 0 <= n < w * h and glow[disc.pixels[n]]:
                            rim.add(n)
            for q in rim:
                img.pixels[q] = black
    return img


def _match(rule, h, s, v):
    h0, h1 = rule.get("h", (0, 360))
    hin = (h0 <= h <= h1) if h0 <= h1 else (h >= h0 or h <= h1)
    return hin and rule["s"][0] <= s <= rule["s"][1] and rule["v"][0] <= v <= rule["v"][1]


def apply(rgb, rules):
    """The colour after the first rule that takes it (itself when none does)."""
    h, s, v = colorsys.rgb_to_hsv(rgb[0] / 255.0, rgb[1] / 255.0, rgb[2] / 255.0)
    hd = h * 360.0
    for rule in rules:
        if not _match(rule, hd, s, v):
            continue
        t = rule["to"]
        if "hue" in t:
            hd = t["hue"]
        if "dh" in t:
            hd = (hd + t["dh"]) % 360
        if "sm" in t:
            s *= t["sm"]
        if "sat" in t:
            s = t["sat"]
        if "vm" in t:
            v *= t["vm"]
        if "va" in t:
            v += t["va"]
        if "vg" in t:
            v = v ** t["vg"]
        s, v = min(max(s, 0.0), 1.0), min(max(v, 0.0), 1.0)
        r, g, b = colorsys.hsv_to_rgb((hd % 360) / 360.0, s, v)
        return int(round(r * 255)), int(round(g * 255)), int(round(b * 255))
    return tuple(rgb)


def light(rgb, target):
    """A dome helmet's light colour moved to a variant's: a hue, "white" or "dim"."""
    h, s, v = colorsys.rgb_to_hsv(rgb[0] / 255.0, rgb[1] / 255.0, rgb[2] / 255.0)
    if target == "white":
        s, v = s * 0.08, min(1.0, v * 1.1 + 0.1)
    elif target == "dim":
        s, v = s * 0.05, v * 0.5
    else:
        h = target / 360.0
    r, g, b = colorsys.hsv_to_rgb(h, s, v)
    return int(round(r * 255)), int(round(g * 255)), int(round(b * 255))


# --- paletted PNGs -----------------------------------------------------------------------------------

def _chunks(data):
    at = 8
    while at < len(data):
        n, kind = struct.unpack_from(">I4s", data, at)
        yield kind, data[at + 8:at + 8 + n]
        at += 12 + n


def _unfilter(raw, w, h):
    out = bytearray(w * h)
    prev = bytearray(w)
    at = 0
    for y in range(h):
        f = raw[at]
        row = bytearray(raw[at + 1:at + 1 + w])
        at += 1 + w
        if f == 1:
            for x in range(1, w):
                row[x] = (row[x] + row[x - 1]) & 255
        elif f == 2:
            for x in range(w):
                row[x] = (row[x] + prev[x]) & 255
        elif f == 3:
            for x in range(w):
                row[x] = (row[x] + ((row[x - 1] if x else 0) + prev[x]) // 2) & 255
        elif f == 4:
            for x in range(w):
                a = row[x - 1] if x else 0
                b, c = prev[x], (prev[x - 1] if x else 0)
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                row[x] = (row[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out[y * w:(y + 1) * w] = row
        prev = row
    return out


class Paletted:
    """An 8-bit paletted PNG: size, palette (RGB), alpha per entry, pixels (indices), other chunks."""

    def __init__(self, data):
        self.extra, idat, trns = [], b"", b""
        for kind, body in _chunks(data):
            if kind == b"IHDR":
                self.w, self.h, depth, colour = struct.unpack(">IIBB", body[:10])
                if depth != 8 or colour != 3 or body[12] != 0:
                    raise ValueError("not an 8-bit paletted PNG")
            elif kind == b"PLTE":
                self.palette = [tuple(body[i:i + 3]) for i in range(0, len(body) - 2, 3)]
            elif kind == b"tRNS":
                trns = body
            elif kind == b"IDAT":
                idat += body
            elif kind != b"IEND":
                self.extra.append((kind, body))
        self.alpha = list(trns[:len(self.palette)]) + [255] * (len(self.palette) - len(trns))
        self.pixels = _unfilter(zlib.decompress(idat), self.w, self.h)

    @classmethod
    def read(cls, path):
        with open(path, "rb") as f:
            return cls(f.read())

    def png(self):
        def chunk(kind, body):
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
        rows = b"".join(b"\0" + bytes(self.pixels[y * self.w:(y + 1) * self.w]) for y in range(self.h))
        out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", self.w, self.h, 8, 3, 0, 0, 0))
        out += chunk(b"PLTE", b"".join(bytes(c) for c in self.palette))
        out += chunk(b"tRNS", bytes(self.alpha))
        for kind, body in self.extra:
            out += chunk(kind, body)
        return out + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def rgba_png(w, h, rgba):
    """An RGBA PNG of these pixels."""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = b"".join(b"\0" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def _bytes_minus(a, b, n):
    """a - b in every byte of two n-byte numbers, with no borrow from one byte into the next."""
    high = int.from_bytes(b"\x80" * n, "little")
    return ((a | high) - (b & (high >> 7) * 0x7F)) ^ ((a ^ ~b) & high)


def colour_png(w, h, planes, alpha=None):
    """A full-colour PNG (red, green, blue planes; alpha too when given, unless wholly opaque), each row stored as its
    difference from the row above (packs about as small as the best choice row by row, and quickly)."""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    if alpha is not None and bytes(alpha).count(255) == len(alpha):  # wholly opaque
        alpha = None
    bpp = 4 if alpha is not None else 3
    raw = bytearray(w * h * bpp)
    for k, pl in enumerate(list(planes) + ([alpha] if alpha is not None else [])):
        raw[k::bpp] = pl
    n, rb = len(raw), w * bpp
    a = int.from_bytes(raw, "little")
    whole = (1 << (8 * n)) - 1
    d = (_bytes_minus(a, (a << (8 * rb)) & whole, n) & whole).to_bytes(n, "little")
    best = zlib.compress(b"".join(b"\x02" + d[y * rb:(y + 1) * rb] for y in range(h)), 6)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if alpha is not None else 2, 0, 0, 0))
            + chunk(b"IDAT", best) + chunk(b"IEND", b""))


# --- hand-made fixes ---------------------------------------------------------------------------------
# texture_fixes.bin: textures cleaned up by hand, each kept as its difference (XOR of the RGBA pixels) from
# the texture this tool makes, so the file holds no picture of its own: "MSFX", then per texture its name
# (a length byte), the CRC-32 of the PNG this tool makes for it, width, height, and the zlib'd difference.

def read_fixes(path):
    """{texture name: (crc, w, h, difference)}; none when the file is missing."""
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError:
        return {}
    out, at = {}, 4
    if data[:4] != b"MSFX":
        return out
    while at < len(data):
        n = data[at]
        name = data[at + 1:at + 1 + n].decode()
        crc, w, h, size = struct.unpack_from("<IHHI", data, at + 1 + n)
        at += 13 + n
        out[name] = (crc, w, h, data[at:at + size])
        at += size
    return out


def fixed(png, img, fix, keep=None):
    """The fixed texture's PNG for `img` (this tool's, `png` its bytes), or None when it isn't the one
    the fix was made on (another disc's texture). `keep` (3.9.1): (the disc's texture, a mask) whose pixels take
    the disc's colours again after the fix."""
    crc, w, h, diff = fix
    if zlib.crc32(png) != crc or (img.w, img.h) != (w, h):
        return None
    base = b"".join(bytes(img.palette[i]) + bytes([img.alpha[i]]) for i in img.pixels)
    diff = zlib.decompress(diff)
    if len(diff) != len(base):
        return None
    new = bytearray((int.from_bytes(base, "big") ^ int.from_bytes(diff, "big")).to_bytes(len(base), "big"))
    if keep:
        disc, mask = keep
        for k, i in enumerate(disc.pixels):
            if mask[k]:
                new[4 * k:4 * k + 4] = bytes(disc.palette[i]) + bytes([disc.alpha[i]])
    return rgba_png(w, h, bytes(new))


def face_mask(w, h, family, boxes=None):
    """1 for the pixels of Ratchet's face, fur and eyes on a main texture of that family (or in `boxes`)."""
    m = bytearray(w * h)
    for x0, y0, x1, y1 in boxes or FACE[family]:
        for y in range(int(y0 * h / 16), min(h, int(math.ceil(y1 * h / 16)))):
            for x in range(int(x0 * w / 16), min(w, int(math.ceil(x1 * w / 16)))):
                m[y * w + x] = 1
    return m


def _fur(rgb):
    """His fur, skin and eyes: yellow to orange-brown, or the eyes' green."""
    h, s, v = colorsys.rgb_to_hsv(rgb[0] / 255.0, rgb[1] / 255.0, rgb[2] / 255.0)
    return s > 0.25 and (12 <= h * 360 <= 65 or 75 <= h * 360 <= 160)


def variant(img, rules, protect=None):
    """A copy of `img` with its palette moved by `rules`; pixels in `protect` keep their colours."""
    out = Paletted.__new__(Paletted)
    out.w, out.h, out.extra = img.w, img.h, list(img.extra)
    out.palette, out.alpha, out.pixels = list(img.palette), list(img.alpha), bytearray(img.pixels)
    while len(out.palette) < 256:
        out.palette.append((0, 0, 0))
        out.alpha.append(255)
    moved = {}
    for i, c in enumerate(img.palette):
        n = apply(c, rules)
        if n != tuple(c):
            moved[i] = n
    if not moved:
        return out
    if protect is not None:  # only his fur and eyes in those places: armor there moves too
        fur = [_fur(c) for c in img.palette] + [False] * (256 - len(img.palette))
        protect = bytearray(1 if protect[k] and fur[i] else 0 for k, i in enumerate(img.pixels))
    count, kept = [0] * 256, [0] * 256
    for k, i in enumerate(img.pixels):
        count[i] += 1
        if protect is not None and protect[k]:
            kept[i] += 1
    free = [i for i in range(256) if count[i] == 0 and i not in moved]
    split = {}
    for i, c in moved.items():
        if kept[i] == 0:
            out.palette[i] = c
        elif kept[i] < count[i]:
            if free:
                j = free.pop()
                out.palette[j], out.alpha[j] = c, out.alpha[i]
                split[i] = j
            else:  # no free entry: the nearest colour already in the palette
                split[i] = min((j for j in range(256) if count[j] and j not in moved),
                               key=lambda j: sum((a - b) ** 2 for a, b in zip(out.palette[j], c)), default=i)
    if split:
        for k, i in enumerate(img.pixels):
            if i in split and not protect[k]:
                out.pixels[k] = split[i]
    return out


def with_parts(img, disc, mask):
    """3.9.1: `img` (a variant of `disc`) with the pixels in `mask` in the disc's colours again (his nose, mouth, teeth
    and eyes), still paletted: its colours are the variant's and the disc's there; past 256 the two nearest (of one
    alpha) become the more used, until 256 are left (a few, a few levels apart)."""
    px = [(tuple(disc.palette[disc.pixels[k]]), disc.alpha[disc.pixels[k]]) if mask[k] else (tuple(img.palette[i]), img.alpha[i])
          for k, i in enumerate(img.pixels)]
    count = {}
    for c in px:
        count[c] = count.get(c, 0) + 1
    into = {c: c for c in count}
    live = len(count)
    if live > 256:
        cs = list(count)
        pairs = sorted((sum((x - y) ** 2 for x, y in zip(cs[a][0], cs[b][0])), a, b)
                       for a in range(len(cs)) for b in range(a + 1, len(cs)) if cs[a][1] == cs[b][1])
        for _, a, b in pairs:
            ca, cb = cs[a], cs[b]
            if into[ca] != ca or into[cb] != cb:
                continue
            keep, lose = (ca, cb) if count[ca] >= count[cb] else (cb, ca)
            into[lose] = keep
            live -= 1
            if live <= 256:
                break
    out = Paletted.__new__(Paletted)
    out.w, out.h, out.extra = img.w, img.h, list(img.extra)
    index, out.palette, out.alpha = {}, [], []
    for c in count:
        c = into[c]
        while into[c] != c:
            c = into[c]
        if c not in index:
            index[c] = len(out.palette)
            out.palette.append(c[0])
            out.alpha.append(c[1])
    def root(c):
        while into[c] != c:
            c = into[c]
        return c
    out.pixels = bytearray(index[root(c)] for c in px)
    if len(out.palette) > 256:
        raise ValueError("more than 256 colours")
    return out
