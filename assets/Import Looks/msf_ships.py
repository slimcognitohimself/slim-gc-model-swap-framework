"""Model Swap Framework: whole ships for the Star Explorer, sold in Browse Customs at the Ship Shack.

Made on the player's computer from their own game, nothing of it shipped with the mod: the Aphelion from the
player's Tools of Destruction (PS3: its files, or a decrypted .iso). (2.12.0: Ratchet & Clank's four ships were set
aside for a later version.)

Each ship is put on the Star Explorer's hull skeleton (the install's class 3412, joints 0-3) by its left seat, the
pilot's, where Ratchet sits: the Aphelion by its seat at 3.6 times its own size (its seat and yoke then match the
Star Explorer's). Its canopy hangs on the Star
Explorer's canopy joint (3), its left yoke on the steering joint (2), the rest on the body (1), so the game moves
them as it moves its own.

Paints (2.9.2): a ship's own colours are a paint of their own (catalogue paint o, MSF's Original Colors); every
paint, the game's and Slim's Customs', is painted onto it the way the game paints the Star Explorer (see "the paints,
designed" below). One pixel image per picture serves every paint: a paint changes only the palette.

Files: imports/mobys/ship_<key>.bin (a ship's geometry, once), moby_<class>.glb for each paint (a glTF with no data
of its own: it names that .bin and the paint's textures), moby_<class>.glb stand-ins with nothing to draw for the
Star Explorer's other parts, imports/textures/ship_<key>_<paint>_<n>.png, imports/ship_icons.bin (each ship's
Browse Customs icon: its outline seen from above, the canopy drawn apart). Pure Python: OpenRAC's own Python runs
it."""
import hashlib
import json
import math
import os
import re
import struct
import zlib
from array import array
from pathlib import Path

import msf_colours as mc
import msf_decals as md

# code: the ship word's bits 21-23 (4 is left out: 2.8.0's Praetorian Nose was bit 23, read now as none).
# move: added after `scale` (the source's own units times scale), in the Star Explorer hull's model units.
# rules: which of its colours are hull (body: Lab hue and width), trim (accent), side panels (second), kept as they
# are (keep: lights, glass, emblems; keep_rect: a corner of its own picture, in 1/256ths; glow: anything brighter
# than L 80 not hull; lights: hull-coloured lamps); cmin/acmin: the least colourfulness of a hull/trim colour.
# engines: its exhausts as placed (hull model units): the exit's x, the centre's y and z, and the size of its
# takeoff glow; glow: the glow's rows where they differ (the game's table holds seven).
SHIPS = [
    dict(code=6, key="aphelion", name="Aphelion", tod="object/vehicle/player/aphelion", canopy=(51,),
         yoke=(48, 49, 50), scale=3.6, move=(4.3374, 0.1422, 3.254),
         recolour=("aphelion_ingame_body", "aphelion_ingame_wing", "aphelion_ingame_interior"),
         rules=dict(body=(30, 18), cmin=8, accent=[(65, 17)], acmin=30, lights=True),
         engines=[(-8.53, 0.14, 5.70, 1.0), (-7.52, 2.67, 5.39, 0.7), (-7.52, -2.39, 5.39, 0.7)],
         wings=dict(up=(20, 24, 25, 35, 39, 40), lo=(19, 22, 23, 34, 37, 38), hinge=((5.40, 5.07), (5.40, 4.56)),
                    turn=(35, 38))),
]
DECAL_FRAME = {6: (6.0, 0.14, 0.0)}  # by ship code, for the paints' pictures (msf_decals): where its wings start
# (model units out from its middle; None: no wings), its middle's y, degrees lower on the nose's sides (hand-set)
PRICE = 5
HULLS = (3412, 6031, 6032, 4305, 4306, 4307)  # drawn as the ship worn
PARTS = (4308, 4309, 4310, 4311, 4312, 4313, 4314, 4315, 4316, 4317, 4318, 4319, 4320, 4321, 4322, 4323, 4324,
         4325, 4742, 4743, 4744)  # drawn as nothing while one is worn (4323: the engines' glow)
GAME_PAINTS = ["moby_1300.png"] + [f"ship_paint_{n:02d}.png" for n in range(1, 18)]  # the game's paints 0-17
ICON_SIDE = 64
# The Star Explorer's thrusters show a ball of fire in each nozzle (the thruster parts' discs at their exits wear it,
# from every paint's picture, the same in all): its square in the picture (1/256ths: left, top, side). 2.12.0 puts
# it in the imported ships' exhausts (fire_discs), a disc just inside each.
FIRE_BOX = (129, 28, 18)
FIRE_SIDES = 16
# 2.13.29: where a fire disc reads the picture: its middle (u, v) and the radius of its rim. The picture is the
# Star Explorer's nozzle cut square, whose top rows and corners are its grey metal round the fire (the fire's circle
# sits low in it): the 2.13.2 rim (0.45 round the middle) read them at the disc's bottom, which faces the picture's top
# (the user: grey at the bottom, in two sections). This circle lies in the fire's orange throughout.
FIRE_UV = (0.5, 0.55, 0.38)
_SAMPLER = {"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}


# --- PNG (8-bit RGB/RGBA/paletted) -------------------------------------------------------------------------

def _unfilter(raw, w, h, bpp):
    """The rows of a PNG's inflated data, unfiltered: one bytearray."""
    stride = w * bpp
    out = bytearray(stride * h)
    prev = bytearray(stride)
    at = 0
    for y in range(h):
        f = raw[at]
        row = bytearray(raw[at + 1:at + 1 + stride])
        at += 1 + stride
        if f == 1:
            for x in range(bpp, stride):
                row[x] = (row[x] + row[x - bpp]) & 255
        elif f == 2:
            row = bytearray((a + b) & 255 for a, b in zip(row, prev))
        elif f == 3:
            for x in range(stride):
                row[x] = (row[x] + ((row[x - bpp] if x >= bpp else 0) + prev[x]) // 2) & 255
        elif f == 4:
            for x in range(stride):
                a = row[x - bpp] if x >= bpp else 0
                b, c = prev[x], (prev[x - bpp] if x >= bpp else 0)
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                row[x] = (row[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out[y * stride:(y + 1) * stride] = row
        prev = row
    return out


def png_colours(data, step=1):
    """{(r, g, b): count} of a PNG's opaque texels (alpha 250 up), every `step`-th row and column."""
    ihdr = data[16:29]
    w, h, depth, kind = struct.unpack(">IIBB", ihdr[:10])
    if depth != 8:
        raise ValueError("not an 8-bit PNG")
    if kind == 3:
        img = mc.Paletted(data)
        count = [0] * 256
        for y in range(0, img.h, step):
            for i in img.pixels[y * img.w:(y + 1) * img.w:step]:
                count[i] += 1
        out = {}
        for i, n in enumerate(count):
            if n and i < len(img.palette) and img.alpha[i] >= 250:
                out[img.palette[i]] = out.get(img.palette[i], 0) + n
        return out
    bpp = {2: 3, 6: 4}[kind]
    idat = b"".join(body for k, body in mc._chunks(data) if k == b"IDAT")
    px = _unfilter(zlib.decompress(idat), w, h, bpp)
    out = {}
    stride = w * bpp
    for y in range(0, h, step):
        row = px[y * stride:(y + 1) * stride]
        for x in range(0, w, step):
            o = x * bpp
            if bpp == 4 and row[o + 3] < 250:
                continue
            c = (row[o], row[o + 1], row[o + 2])
            out[c] = out.get(c, 0) + 1
    return out


# --- colour ------------------------------------------------------------------------------------------------

def _lin(c):
    c /= 255.0
    return ((c + 0.055) / 1.055) ** 2.4 if c > 0.04045 else c / 12.92


def _f(t):
    return t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116


def lab(rgb):
    r, g, b = (_lin(float(v)) for v in rgb)
    x = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047
    y = 0.2126 * r + 0.7152 * g + 0.0722 * b
    z = (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883
    fx, fy, fz = _f(x), _f(y), _f(z)
    return (116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz))


def rgb(L, a, b):
    fy = (L + 16) / 116
    fx, fz = fy + a / 500, fy - b / 200
    x, y, z = ((t ** 3 if t > 0.2069 else (t - 16 / 116) / 7.787) for t in (fx, fy, fz))
    x, z = x * 0.95047, z * 1.08883
    lin = (3.2406 * x - 1.5372 * y - 0.4986 * z, -0.9689 * x + 1.8758 * y + 0.0415 * z,
           0.0557 * x - 0.2040 * y + 1.0570 * z)
    out = []
    for c in lin:
        c = 1.055 * max(c, 0.0) ** (1 / 2.4) - 0.055 if c > 0.0031308 else 12.92 * c
        out.append(int(round(min(max(c, 0.0), 1.0) * 255)))
    return tuple(out)


def kmeans(points, weights, k, scale=(1.0, 1.0, 1.0), rounds=25):
    """Weighted k-means of Lab points: [(centre, share)], biggest share first."""
    pts = [tuple(p[i] * scale[i] for i in range(3)) for p in points]
    if not pts:
        return []
    k = min(k, len(pts))

    def d2(a, b):
        return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2
    cs = [pts[max(range(len(pts)), key=lambda i: weights[i])]]
    while len(cs) < k:
        cs.append(pts[max(range(len(pts)), key=lambda i: min(d2(pts[i], c) for c in cs) * weights[i])])
    for _ in range(rounds):
        sums = [[0.0, 0.0, 0.0, 0.0] for _ in cs]
        for p, w in zip(pts, weights):
            j = min(range(len(cs)), key=lambda j: d2(p, cs[j]))
            s = sums[j]
            s[0] += p[0] * w
            s[1] += p[1] * w
            s[2] += p[2] * w
            s[3] += w
        cs = [(s[0] / s[3], s[1] / s[3], s[2] / s[3]) if s[3] else c for s, c in zip(sums, cs)]
    share = [0.0] * len(cs)
    for p, w in zip(pts, weights):
        share[min(range(len(cs)), key=lambda j: d2(p, cs[j]))] += w
    total = sum(share) or 1.0
    out = [(tuple(c[i] / scale[i] for i in range(3)), s / total) for c, s in zip(cs, share)]
    return sorted(out, key=lambda cs_: -cs_[1])


def _binned(colours, size=8):
    """Colours with counts gathered in size-wide RGB bins: (Lab centres, counts)."""
    bins = {}
    for c, n in colours.items():
        key = (c[0] // size, c[1] // size, c[2] // size)
        s = bins.setdefault(key, [0, 0, 0, 0])
        s[0] += c[0] * n
        s[1] += c[1] * n
        s[2] += c[2] * n
        s[3] += n
    labs, counts = [], []
    for s in bins.values():
        labs.append(lab((s[0] / s[3], s[1] / s[3], s[2] / s[3])))
        counts.append(s[3])
    return labs, counts


# --- the paints, designed (2.9.2) ---------------------------------------------------------------------------
# A paint is read the way the game paints the Star Explorer. The game's paint pictures share one layout, and
# where its own paints differ from each other is what a paint repaints: the hull panels (body), the side panels
# (second: the layout's top-left quarter) and the trim (accent: what Orxon Green turns bright). Each part gives a
# ramp, dark to light, from that part's biggest colour group, so patterns, logos and stripes are left out of it.
# A colour standing out of a paint's hull in thin runs is its pinstripe (Drek's Black Heart's crimson); the hull's
# grey metal, where a paint changes it, a curve. A ship then takes each ramp by its own texels' order of
# lightness, part by part; lights, screens, glass, emblems and engine glows keep their colours.

GRID = 256
RAMP = 32
_LAB = {}


def lab_of(c):
    """lab(), remembered: the same few hundred colours come back again and again."""
    v = _LAB.get(c)
    if v is None:
        v = _LAB[c] = lab(c)
    return v


class Paint:
    """A paint's picture at its full size: w, h and its red, green and blue planes (bytes)."""

    def __init__(self, data=None):
        if data is None:
            return
        w, h, depth, kind = struct.unpack(">IIBB", data[16:26])
        if depth != 8:
            raise ValueError("not an 8-bit PNG")
        self.w, self.h = w, h
        if kind == 3:
            img = mc.Paletted(data)
            pal = [tuple(c) for c in img.palette] + [(0, 0, 0)] * (256 - len(img.palette))
            px = bytes(img.pixels)
            self.r, self.g, self.b = (px.translate(bytes(c[k] for c in pal)) for k in range(3))
        else:
            bpp = {2: 3, 6: 4}[kind]
            idat = b"".join(body for k, body in mc._chunks(data) if k == b"IDAT")
            px = _unfilter(zlib.decompress(idat), w, h, bpp)
            self.r, self.g, self.b = (bytes(px[k::bpp]) for k in range(3))

    def digest(self):
        """Its colours' hash (16 hex digits): the same picture in whatever PNG it comes."""
        return hashlib.sha256(struct.pack(">II", self.w, self.h) + self.r + self.g + self.b).hexdigest()[:16]

    def grid(self):
        """Its colours on a GRID x GRID grid (every w/GRID-th texel): [(r, g, b)], row by row."""
        sx, sy = max(1, self.w // GRID), max(1, self.h // GRID)
        out = []
        for y in range(GRID):
            o, e = y * sy * self.w, y * sy * self.w + GRID * sx
            out += zip(self.r[o:e:sx], self.g[o:e:sx], self.b[o:e:sx])
        return out

    def unseamed(self, base):
        """The picture without the Star Explorer's own panel lines and edges (2.13.9: they crossed its pictures,
        Insomniac Special's moons): where Blargian Red (base) lies more than 8 of 255 from the 5 x 5 median round
        it, this picture's texel is the median of its own others round it."""
        bw, bh = base.w, base.h
        seam = getattr(base, "_seam", None)
        if seam is None:
            lum = [0.299 * r + 0.587 * g + 0.114 * b for r, g, b in zip(base.r, base.g, base.b)]
            seam = base._seam = bytearray(bw * bh)
            for y in range(bh):
                rows = [yy * bw for yy in range(max(0, y - 2), min(bh, y + 3))]
                for x in range(bw):
                    v = sorted(lum[r + xx] for r in rows for xx in range(max(0, x - 2), min(bw, x + 3)))
                    if abs(v[len(v) // 2] - lum[y * bw + x]) > 8.0:
                        seam[y * bw + x] = 1
        w, h = self.w, self.h
        k = max(1, w // bw)
        on = bytes(seam[((i // w) * bh // h) * bw + (i % w) * bw // w] for i in range(w * h))
        planes = [bytearray(P) for P in (self.r, self.g, self.b)]
        r = 2 * k
        for i in range(w * h):
            if not on[i]:
                continue
            y, x = divmod(i, w)
            near = [yy * w + xx for yy in range(max(0, y - r), min(h, y + r + 1))
                    for xx in range(max(0, x - r), min(w, x + r + 1)) if not on[yy * w + xx]]
            if near:
                for P, Q in zip(planes, (self.r, self.g, self.b)):
                    v = sorted(Q[j] for j in near)
                    P[i] = v[len(v) // 2]
        out = Paint()
        out.w, out.h = w, h
        out.r, out.g, out.b = (bytes(P) for P in planes)
        return out

    def sharpened(self, amount=0.5):
        """The picture with its detail lifted (unsharp mask over a 3 x 3 blur): its pictures are drawn several times
        their size on an imported ship (2.13.9)."""
        w, h = self.w, self.h
        out = Paint()
        out.w, out.h = w, h
        planes = []
        for P in (self.r, self.g, self.b):
            o = bytearray(w * h)
            for y in range(h):
                ya, yb = (y - 1 if y else y) * w, (y + 1 if y < h - 1 else y) * w
                yc = y * w
                for x in range(w):
                    xa, xb = x - 1 if x else x, x + 1 if x < w - 1 else x
                    blur = (4 * P[yc + x] + 2 * (P[yc + xa] + P[yc + xb] + P[ya + x] + P[yb + x])
                            + P[ya + xa] + P[ya + xb] + P[yb + xa] + P[yb + xb]) / 16.0
                    v = P[yc + x] + amount * (P[yc + x] - blur)
                    o[yc + x] = 0 if v < 0 else 255 if v > 255 else int(v + 0.5)
            planes.append(bytes(o))
        out.r, out.g, out.b = planes
        return out

    def median3(self):
        """The picture with each texel the median of the 3 x 3 round it, channel by channel (thin panel lines out)."""
        out = Paint()
        out.w, out.h = w, h = self.w, self.h
        planes = []
        for P in (self.r, self.g, self.b):
            o = bytearray(w * h)
            for y in range(h):
                rows = [yy * w for yy in range(max(0, y - 1), min(h, y + 2))]
                for x in range(w):
                    v = sorted(P[r + xx] for r in rows for xx in range(max(0, x - 1), min(w, x + 2)))
                    o[y * w + x] = v[len(v) // 2]
            planes.append(bytes(o))
        out.r, out.g, out.b = planes
        return out


def paint_layout(base, orxon, bogon):
    """Each texel's part, from the game's paints 0-2: 1 hull, 2 side panel, 3 trim, 4 the hull side's grey metal."""
    out = bytearray(GRID * GRID)
    for i, (cb, co, cu) in enumerate(zip(base, orxon, bogon)):
        d = max(abs(co[0] - cb[0]), abs(co[1] - cb[1]), abs(co[2] - cb[2]),
                abs(cu[0] - cb[0]), abs(cu[1] - cb[1]), abs(cu[2] - cb[2]))
        y, x = divmod(i, GRID)
        if d > 12:
            out[i] = 3 if lab_of(co)[0] >= 45 else 2 if x < GRID // 2 and y < GRID // 2 else 1
        elif x >= GRID // 2:
            L, a, b = lab_of(cb)
            if math.hypot(a, b) < 10:
                out[i] = 4
    return out


def _resample(ramp, n=RAMP):
    """A ramp stretched or squeezed to n colours."""
    if len(ramp) == 1:
        return [ramp[0]] * n
    out = []
    for i in range(n):
        x = i * (len(ramp) - 1) / (n - 1)
        j = min(int(x), len(ramp) - 2)
        f = x - j
        out.append(tuple(ramp[j][k] * (1 - f) + ramp[j + 1][k] * f for k in range(3)))
    return out


def ramp_of(colours, n=RAMP):
    """{colour: count} -> (the ramp of its biggest colour group: n Lab colours dark to light, each an equal share's
    mean; that group's share)."""
    labs, counts = _binned(colours)
    groups = kmeans(labs, counts, 4, scale=(0.5, 1.0, 1.0), rounds=12)
    if not groups:
        return [(50.0, 0.0, 0.0)] * n, 0.0
    cs = [g for g, _ in groups]

    def near(p):
        return min(range(len(cs)), key=lambda j: 0.25 * (p[0] - cs[j][0]) ** 2 + (p[1] - cs[j][1]) ** 2
                   + (p[2] - cs[j][2]) ** 2)
    mine = sorted(((p, c) for p, c in zip(labs, counts) if near(p) == 0), key=lambda pc: pc[0][0])
    total = sum(c for _, c in mine)
    out, run, acc = [], 0.0, [0.0, 0.0, 0.0, 0.0]
    for p, c in mine:
        while c > 0:
            room = total * (len(out) + 1) / n - run
            take = min(c, room) if room > 0 else c
            for k in range(3):
                acc[k] += p[k] * take
            acc[3] += take
            run += take
            c -= take
            if run >= total * (len(out) + 1) / n - 1e-9 and len(out) < n:
                out.append(tuple(acc[k] / acc[3] for k in range(3)) if acc[3] else out[-1])
                acc = [0.0, 0.0, 0.0, 0.0]
    while len(out) < n:
        out.append(out[-1])
    return out, groups[0][1]


def _mean(ramp):
    return tuple(sum(c[k] for c in ramp) / len(ramp) for k in range(3))


def _de(a, b):
    return math.sqrt(sum((a[k] - b[k]) ** 2 for k in range(3)))


def paint_look(grid, layout, base):
    """A paint's ramps (body, second, accent), its pinstripe (Lab or None) and its grey metal's curve (or None),
    from its picture on the grid and the layout (base: paint 0 on the grid)."""
    parts = {1: {}, 2: {}, 3: {}}
    greys = []
    for c, part, b in zip(grid, layout, base):
        if part in parts:
            parts[part][c] = parts[part].get(c, 0) + 1
        elif part == 4:
            greys.append((lab_of(b)[0], c))
    look = {}
    for part, key in ((1, "body"), (2, "second"), (3, "accent")):
        look[key] = ramp_of(parts[part])[0]
    body = _mean(look["body"])
    hue = math.atan2(body[2], body[1])
    stripe, n, total = [0.0, 0.0, 0.0], 0, 0
    for c, k in parts[1].items():
        L, a, b = lab_of(c)
        total += k
        far = abs((math.atan2(b, a) - hue + math.pi) % (2 * math.pi) - math.pi) > math.radians(40)
        if math.hypot(a, b) > 40 and L > 35 and far:
            stripe = [stripe[0] + L * k, stripe[1] + a * k, stripe[2] + b * k]
            n += k
    look["stripe"] = tuple(v / n for v in stripe) if total and 0.01 < n / total < 0.08 else None
    if _de(_mean(look["accent"]), body) < 15:  # the trim painted over: the side panels' upper colours, else the
        second = look["second"]                 # hull's own lighter ones
        look["accent"] = _resample(second[len(second) // 3:]) if _de(_mean(second), body) >= 15 else \
            _resample(look["body"][2 * RAMP // 3:])
    look["grey"] = None
    if greys:
        greys.sort(key=lambda g: g[0])
        src, dst = [], []
        for j in range(16):
            part = greys[j * len(greys) // 16:(j + 1) * len(greys) // 16] or greys[-1:]
            src.append(sum(g[0] for g in part) / len(part))
            labs = [lab_of(g[1]) for g in part]
            dst.append(tuple(sum(v[k] for v in labs) / len(labs) for k in range(3)))
        moved = sum(abs(d[0] - s) for s, d in zip(src, dst)) / 16
        chroma = sum(math.hypot(d[1], d[2]) for d in dst) / 16
        if moved > 10 and chroma < 12:
            look["grey"] = (src, dst)
    return look


def read_ramp(ramp, t):
    """The ramp's colour at t (0 darkest, 1 lightest)."""
    x = min(max(t, 0.0), 1.0) * (len(ramp) - 1)
    j = min(int(x), len(ramp) - 2)
    f = x - j
    return tuple(ramp[j][k] * (1 - f) + ramp[j + 1][k] * f for k in range(3))


def _mix(a, b, f):
    return tuple(a[k] * (1 - f) + b[k] * f for k in range(3))


def _near(h, centre, tol):
    return abs((h - centre + 180) % 360 - 180) <= tol


class ShipPicture:
    """One of a ship's pictures, ready to repaint: each texel a pair (colour, kind), every colour of the source kept
    (full colour since 2.13.1), so one index image serves every paint and a paint is a colour per (pair, colour).
    Kinds: 0 as its part says, 1 kept (a ship's kept corner), 2 the hull's own dark detail (its mesh, dirt and seams,
    the emblems' discs: painted with the hull), 3 a speck of the hull's colour off the hull (kept), 4 shade of the
    hull's hue by it, left dark (its lightness kept, the paint's hue)."""
    BASE, KEEP, DARK, FLECK, SHADE = range(5)

    def __init__(self, img, rules, islands=None):
        self.img, self.rules, self.islands = img, rules, islands
        self.w, self.h = w, h = img.w, img.h
        unit = max(1, w // GRID)
        pal = [tuple(c) for c in img.palette]
        count = [0] * len(pal)
        for i in img.pixels:
            count[i] += 1
        role = []
        for c, a in zip(pal, img.alpha):
            L, A, B = lab_of(c)
            C = math.hypot(A, B)
            hd = math.degrees(math.atan2(B, A)) % 360
            chrom = C >= rules["cmin"]
            body = chrom and _near(hd, *rules["body"])
            acc = chrom and not body and C >= rules.get("acmin", 12) and any(_near(hd, *r) for r in rules["accent"])
            sec = chrom and not body and not acc and C >= 10 and any(_near(hd, *r) for r in rules.get("second", ()))
            keep = a < 96 or (chrom and not body and C >= 10 and any(_near(hd, *r) for r in rules.get("keep", ())))
            # (2.13.9: glass only below 96: the canopy's frame fading into it, 96-249, is painted, its alpha kept)
            keep = keep or (C > 45 and L > 55 and not body and not acc and not sec)
            keep = keep or (rules.get("glow") and L > 80 and not body)
            keep = keep or (rules.get("lights") and body and L > 55 and C > 40)
            role.append("k" if keep else "a" if acc else "s" if sec else "b" if body else "g")
        self.role, self.count = role, count
        kind = bytearray(w * h)
        for x0, y0, x1, y1 in rules.get("keep_rect", ()):
            for y in range(y0 * unit, min(h, y1 * unit)):
                for x in range(x0 * unit, min(w, x1 * unit)):
                    e = img.pixels[y * w + x]
                    L, A, B = lab_of(pal[e])
                    if (math.hypot(A, B) >= rules["cmin"] and role[e] != "b") or L > 60:
                        kind[y * w + x] = self.KEEP
        self._tidy(kind, pal, rules)
        self.kind = kind
        self._pairs(len(pal))
        self._measure()

    def _tidy(self, kind, pal, rules):
        """2.13.9: the hull's parts told by their surroundings, not texel by texel (the source's DXT blocks and dirt
        flecked them). Between the hull's own colours, a patch mostly of dark texels of the hull's hue, or a small one
        it closes round, is the hull's (its mesh, dirt, seams, the emblems' discs: DARK), and so is such a dark texel
        among the hull anywhere; the hull's colour on a piece of the model mostly of other parts (the thrusters' worn
        housings), or in specks off it, is kept (FLECK). self.trole: each texel's part after it (b, g or its own)."""
        img, w, h = self.img, self.w, self.h
        n = w * h
        px, role = img.pixels, self.role
        rgba = getattr(img, "rgba", None)
        own = [lab_of(tuple(rgba[4 * i:4 * i + 3])) for i in range(n)] if rgba else [lab_of(pal[e]) for e in px]
        hull, wall, dark = bytearray(n), bytearray(n), bytearray(n)
        for i, e in enumerate(px):
            r = role[e]
            L, A, B = own[i]  # the texel's own colour: its palette entry's can be another's
            if kind[i] == self.KEEP or r == "k" or L < 1.5 or (r == "g" and L >= 40):
                wall[i] = 1
            elif r in "bas":
                hull[i] = wall[i] = 1
            elif math.hypot(A, B) >= 3 and _near(math.degrees(math.atan2(B, A)) % 360, *rules["body"]):
                dark[i] = 1
            elif L < 12 and A > 0.8 and B > -1.0:  # near black with the hull's warmth: shade, if by the hull
                dark[i] = 2
        near = _box(hull, w, h, max(3, w // 100))
        seen, small = bytearray(n), n // 650
        for start in range(n):
            if wall[start] or seen[start]:
                continue
            seen[start] = 1
            patch, stack, darks, by_hull, by_other = [], [start], 0, 0, 0
            while stack:
                i = stack.pop()
                patch.append(i)
                darks += dark[i] == 1
                x = i % w
                for j in (i - 1 if x else -1, i + 1 if x < w - 1 else -1, i - w, i + w):
                    if 0 <= j < n:
                        if not wall[j]:
                            if not seen[j]:
                                seen[j] = 1
                                stack.append(j)
                        elif hull[j]:
                            by_hull += 1
                        else:
                            by_other += 1
            whole = darks >= 0.5 * len(patch) or (len(patch) <= small and by_hull >= 0.8 * (by_hull + by_other))
            for i in patch:
                if whole or (dark[i] == 1 and near[i] >= 0.3):
                    kind[i] = self.DARK
        wear = n // 1000
        worn = bytearray(n)  # a piece of the model mostly of other parts, its hull's colour only in small runs (the
        if self.islands is not None:  # thrusters' worn housings): none of it painted
            isl = self.islands
            painted = bytearray(1 if hull[i] or kind[i] == self.DARK else 0 for i in range(n))
            tot, got, big, seen = {}, {}, {}, bytearray(n)
            for start in range(n):
                g = isl[start]
                if g < 0 or own[start][0] < 1.5:  # its black gaps apart
                    continue
                tot[g] = tot.get(g, 0) + 1
                if not painted[start]:
                    continue
                got[g] = got.get(g, 0) + 1
                if seen[start]:
                    continue
                seen[start], stack, size = 1, [start], 0
                while stack:  # its run on this piece
                    i = stack.pop()
                    size += 1
                    y, x = divmod(i, w)
                    for yy in (y - 1, y, y + 1):
                        if 0 <= yy < h:
                            for xx in (x - 1, x, x + 1):
                                j = yy * w + xx
                                if 0 <= xx < w and painted[j] and not seen[j] and isl[j] == g:
                                    seen[j] = 1
                                    stack.append(j)
                big[g] = max(big.get(g, 0), size)
            for i in range(n):
                g = isl[i]
                if g in tot and got.get(g, 0) < 0.3 * tot[g] and big.get(g, 0) < wear:
                    worn[i] = 1
        # and, off such pieces, every dark texel of the hull's hue joined to it through others (a mesh fading into
        # shadow by the wing's spikes); the colourless machinery round them stops it
        todo = [i for i in range(n) if hull[i] or kind[i] == self.DARK]
        while todo:
            nxt = []
            for i in todo:
                y, x = divmod(i, w)
                for yy in (y - 1, y, y + 1):
                    if 0 <= yy < h:
                        for xx in (x - 1, x, x + 1):
                            j = yy * w + xx
                            if 0 <= xx < w and dark[j] == 1 and not worn[j] and kind[j] != self.DARK:
                                kind[j] = self.DARK
                                nxt.append(j)
            todo = nxt
        painted = bytearray(1 if hull[i] or kind[i] == self.DARK else 0 for i in range(n))
        share = _box(painted, w, h, max(2, w // 170))  # a dark texel mostly among painted ones is a fleck of shadow
        reach = _box(painted, w, h, max(4, w // 32))    # or dirt in them (its hue too dark to tell); one of the
        for i in range(n):                              # hull's hue by them is shade (SHADE)
            if not painted[i] and not wall[i] and not worn[i]:
                if share[i] >= 0.35:
                    kind[i] = self.DARK
                    painted[i] = 1
                elif dark[i] and reach[i] >= 0.1:
                    kind[i] = self.SHADE
        seen, speck = bytearray(n), max(12, n // 8000)
        for start in range(n):  # specks: the hull's colour in runs too small to be the hull
            if not painted[start] or seen[start]:
                continue
            seen[start] = 1
            comp, stack, on_worn = [], [start], 0
            while stack:
                i = stack.pop()
                comp.append(i)
                on_worn += worn[i]
                y, x = divmod(i, w)
                for yy in (y - 1, y, y + 1):
                    if 0 <= yy < h:
                        for xx in (x - 1, x, x + 1):
                            j = yy * w + xx
                            if 0 <= xx < w and painted[j] and not seen[j]:
                                seen[j] = 1
                                stack.append(j)
            if len(comp) < speck or (len(comp) < wear and on_worn * 2 > len(comp)):
                for i in comp:
                    painted[i] = 0
        for i in range(n):
            if not painted[i]:
                if kind[i] == self.DARK:
                    kind[i] = self.BASE
                elif hull[i]:
                    kind[i] = self.FLECK
        self.fixed = {}  # wear: a small colourless light speck on the painted hull (a scratch to bare metal) takes
        seen = bytearray(n)  # the colour of the hull round it and is painted with it; a bigger one is an emblem,
        emblem = bytearray(n)  # which the paint's pictures keep clear of (guard)
        for start in range(n):
            if seen[start] or painted[start] or kind[start] == self.KEEP or role[px[start]] != "g" or \
                    own[start][0] < 30 or math.hypot(*own[start][1:]) >= 12:
                continue
            seen[start] = 1
            comp, stack, by_paint, by_other = [], [start], 0, 0
            while stack:
                i = stack.pop()
                comp.append(i)
                x = i % w
                for j in (i - 1 if x else -1, i + 1 if x < w - 1 else -1, i - w, i + w):
                    if not 0 <= j < n or seen[j] or own[j][0] < 1.5:
                        continue
                    if painted[j]:
                        by_paint += 1
                    elif kind[j] != self.KEEP and role[px[j]] == "g" and own[j][0] >= 30 and \
                            math.hypot(*own[j][1:]) < 12:
                        seen[j] = 1
                        stack.append(j)
                    else:
                        by_other += 1
            if len(comp) >= 24 and by_paint >= 0.6 * (by_paint + by_other):
                for i in comp:
                    emblem[i] = 1
            if len(comp) >= 24 or by_paint < 0.8 * (by_paint + by_other) or not rgba:
                continue
            for i in comp:
                y, x = divmod(i, w)
                got = [j for yy in range(max(0, y - 3), min(h, y + 4)) for xx in range(max(0, x - 3), min(w, x + 4))
                       for j in (yy * w + xx,) if painted[j]]
                if got:
                    self.fixed[i] = bytes(sum(rgba[4 * j + c] for j in got) // len(got) for c in range(3))
                    kind[i] = self.DARK
        self.guard = bytearray(1 if v > 0.0 else 0 for v in _box(emblem, w, h, max(2, w // 64)))
        self.trole = bytearray(98 if k == self.DARK else 103 if k == self.FLECK else ord(role[e])
                               for e, k in zip(px, kind))

    def _pairs(self, n):
        """The pixel image of (entry, kind) pairs; entries merged (median cut, part by part) while over 256."""
        img = self.img
        merge = list(range(n))
        while True:
            keys = sorted(set(merge[e] * 8 + k for e, k in zip(img.pixels, self.kind)))
            if len(keys) <= 256:
                break
            merge = self._merged(n, max(8, len(set(merge[e] for e in set(img.pixels))) - (len(keys) - 240)))
        index = {key: j for j, key in enumerate(keys)}
        self.pairs = [(key // 8, key % 8) for key in keys]
        pair_px = bytearray(index[merge[e] * 8 + k] for e, k in zip(img.pixels, self.kind))
        # Full colour (2.13.1): a combo per (pair, the texel's own colour) in the index image, so every texel is
        # painted by its own colour and a colour the paint keeps stays exactly as it was.
        rgba = getattr(img, "rgba", None) or b"".join(bytes(img.palette[e]) + b"\xff" for e in img.pixels)
        if self.fixed:
            rgba = bytearray(rgba)
            for i, c in self.fixed.items():
                rgba[4 * i:4 * i + 3] = c
            rgba = bytes(rgba)
        combos, self.combo = {}, []
        px = array("H")
        for i, p in enumerate(pair_px):
            key = (p, rgba[4 * i:4 * i + 3])
            j = combos.get(key)
            if j is None:
                if len(self.combo) >= 65535:
                    raise ValueError("too many colours in one picture")
                j = combos[key] = len(self.combo)
                self.combo.append(key)
            px.append(j)
        self.pixels = px
        groups = {}
        for e in range(n):
            groups.setdefault(merge[e], []).append(e)
        self.colour, self.part, self.see = {}, {}, {}
        for m, es in groups.items():
            wts = [self.count[e] or 1e-6 for e in es]
            self.colour[m] = tuple(sum(img.palette[e][k] * wt for e, wt in zip(es, wts)) / sum(wts) for k in range(3))
            self.see[m] = int(round(sum(img.alpha[e] * wt for e, wt in zip(es, wts)) / sum(wts)))
            self.part[m] = self.role[es[0]]  # entries are merged only within a part

    def _merged(self, n, k):
        """Entries merged into about k groups, never across parts: median cut on each part's entries."""
        out = list(range(n))
        parts = {}
        for e in range(n):
            if self.count[e]:
                parts.setdefault(self.role[e], []).append(e)
        used = sum(len(v) for v in parts.values()) or 1
        for role, es in parts.items():
            want = max(1, round(k * len(es) / used))
            boxes = [es]
            while len(boxes) < want:
                bi = max(range(len(boxes)), key=lambda i: len(boxes[i]) and max(
                    max(self.img.palette[e][ch] for e in boxes[i]) - min(self.img.palette[e][ch] for e in boxes[i])
                    for ch in range(3)))
                box = boxes[bi]
                if len(box) < 2:
                    break
                ch = max(range(3), key=lambda c_: max(self.img.palette[e][c_] for e in box) -
                         min(self.img.palette[e][c_] for e in box))
                box = sorted(box, key=lambda e: self.img.palette[e][ch])
                total, run, cut = sum(self.count[e] for e in box), 0, 1
                for j, e in enumerate(box):
                    run += self.count[e]
                    if run * 2 >= total:
                        cut = min(max(j, 1), len(box) - 1)
                        break
                boxes[bi:bi + 1] = [box[:cut], box[cut:]]
            for box in boxes:
                for e in box:
                    out[e] = box[0]
        return out

    def _measure(self):
        """The hull's parts as the ship wears them, for palette(): each one's mean lightness and its chroma at each
        lightness (2 units a step), from its own texels; and each combo's Lab."""
        self.labs = [lab_of(tuple(own)) for _, own in self.combo]
        cnt = [0] * len(self.combo)
        for j in self.pixels:
            cnt[j] += 1
        acc = {q: [0.0, 0, [0.0] * 51, [0] * 51] for q in "bsa"}
        for (p, _), (L, A, B), c in zip(self.combo, self.labs, cnt):
            m, k = self.pairs[p]
            s = acc.get(self.part[m])
            if s is None or k != self.BASE:
                continue
            b = min(50, int(L / 2))
            s[0] += L * c
            s[1] += c
            s[2][b] += math.hypot(A, B) * c
            s[3][b] += c
        self.st = {}
        for q, (sl, n, sc, nc) in acc.items():
            if n < 50:
                continue
            got = [(b, sc[b] / nc[b]) for b in range(51) if nc[b] >= 10]
            table = []
            for b in range(51):  # filled between the steps it has, flat past its ends
                lo = max((g for g in got if g[0] <= b), default=got[0])
                hi = min((g for g in got if g[0] >= b), default=got[-1])
                f = (b - lo[0]) / (hi[0] - lo[0]) if hi[0] > lo[0] else 0.0
                table.append(lo[1] + (hi[1] - lo[1]) * f)
            self.st[q] = (sl / n, table)

    def _toward_trim(self, L, A, B):
        """How far a colour of the hull lies toward its trim's (0-1), by hue (between their hue ranges) and chroma:
        a trim line's soft edge part way."""
        C = math.hypot(A, B)
        if C < 15.0 or "a" not in self.st:
            return 0.0
        h = math.degrees(math.atan2(B, A)) % 360
        hb, tb = self.rules["body"]
        db = abs((h - hb + 180) % 360 - 180) - tb
        da = min(abs((h - c + 180) % 360 - 180) - t for c, t in self.rules["accent"])
        return _smooth((db - da + 8.0) / 16.0) * _smooth((C - 15.0) / 15.0)

    def _moved(self, L, A, B, q, ramp, rL):
        """A colour of the hull's part q in a paint's ramp (rL: its mean lightness): as far from the paint's lightness
        as it lies from the part's own, the paint's colour at that lightness, as much colour as the texel has against
        the part's own at its lightness."""
        mL, table = self.st[q]
        Lt = _soft(rL + L - mL)
        a, b = _ab_at(ramp, Lt)
        Cr = table[min(50, int(L / 2))]
        f = min(1.5, math.hypot(A, B) / Cr) if Cr > 1.0 else 1.0
        return Lt, a * f, b * f

    def palette(self, look):
        """This picture's colours in a paint (look: paint_look's), one per combo. 2.13.9: the hull's texels, its dark
        detail too, by one smooth rule of their own colour (_moved: its shading, dirt and seams kept as they are, never
        stretched), between the hull's colour and its trim's by hue; the hull's grey metal by the paint's grey curve;
        every other colour as it is."""
        per = self._pair_palette(look)
        ramps = {q: (look[key], _mean(look[key])[0]) for q, key in (("b", "body"), ("s", "second"), ("a", "accent"))
                 if look.get(key)}
        out = []
        for (p, own), lab_ in zip(self.combo, self.labs):
            m, k = self.pairs[p]
            part = self.part[m]
            if k in (self.KEEP, self.FLECK) or part == "k" or (part == "g" and k not in (self.DARK, self.SHADE)):
                if per[p] is None:
                    out.append(tuple(own))
                    continue
                mean = _round(self.colour[m])
                d = (0.299 * (own[0] - mean[0]) + 0.587 * (own[1] - mean[1]) + 0.114 * (own[2] - mean[2]))
                out.append(tuple(int(round(min(max(c + d, 0), 255))) for c in per[p]))
                continue
            main = "s" if part == "s" and "s" in self.st else "b"
            if main not in self.st or main not in ramps:
                out.append(tuple(own))
                continue
            if k == self.SHADE:  # its own lightness in the paint's hue
                L = lab_[0]
                a, b = _ab_at(ramps["b"][0], L)
                Cr = self.st["b"][1][min(50, int(L / 2))]
                f = min(1.0, math.hypot(lab_[1], lab_[2]) / Cr) if Cr > 1.0 else 1.0
                out.append(rgb(L, a * f, b * f))
                continue
            c = self._moved(*lab_, main, *ramps[main])
            t = self._toward_trim(*lab_) if main == "b" and "a" in ramps else 0.0
            if t > 0.0:
                c = _mix(c, self._moved(*lab_, "a", *ramps["a"]), t)
            out.append(rgb(*c))
        return out

    def _pair_palette(self, look):
        """The grey metal's colour per pair in a paint with a grey curve (dark and cold, half its own contrast
        kept); None for every other pair (its own colours)."""
        out = []
        for m, k in self.pairs:
            if self.part[m] != "g" or k != self.BASE or not look["grey"]:
                out.append(None)
                continue
            src, dst = look["grey"]
            L = lab_of(_round(self.colour[m]))[0]
            j = 0
            while j < len(src) - 2 and L > src[j + 1]:
                j += 1
            f = min(max((L - src[j]) / (src[j + 1] - src[j]), 0.0), 1.0) if src[j + 1] > src[j] else 0.0
            c = _mix(dst[j], dst[j + 1], f)
            out.append(rgb(0.55 * c[0] + 0.45 * L * 0.55, c[1], c[2]))
        return out

    def alpha(self):
        """Each combo's alpha: its pair's entries' own (the glass stays see-through)."""
        return [self.see[self.pairs[p][0]] for p, _ in self.combo]

    def body_colour(self):
        """Its hull's mean colour (0x00BBGGRR), for the Original Colors icon."""
        tot, acc = 0, [0.0, 0.0, 0.0]
        for e, c in enumerate(self.img.palette):
            if self.role[e] == "b":
                for k in range(3):
                    acc[k] += c[k] * self.count[e]
                tot += self.count[e]
        r, g, b = (int(v / tot) for v in acc) if tot else (128, 128, 128)
        return (b << 16) | (g << 8) | r


def _smooth(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3.0 - 2.0 * x)


def _soft(L):
    """A lightness kept in range without a hard clip: eased toward black below 6 and white above 92."""
    if L < 6.0:
        return 6.0 * math.exp((L - 6.0) / 6.0)
    if L > 92.0:
        return 100.0 - 8.0 * math.exp((92.0 - L) / 8.0)
    return L


def _ab_at(ramp, L):
    """A ramp's a, b where its lightness is L (its ends' beyond them)."""
    if L <= ramp[0][0]:
        return ramp[0][1], ramp[0][2]
    if L >= ramp[-1][0]:
        return ramp[-1][1], ramp[-1][2]
    lo, hi = 0, len(ramp) - 1
    while hi - lo > 1:
        mid = (lo + hi) // 2
        if ramp[mid][0] <= L:
            lo = mid
        else:
            hi = mid
    p, q = ramp[lo], ramp[hi]
    f = (L - p[0]) / (q[0] - p[0]) if q[0] > p[0] else 0.0
    return p[1] + (q[1] - p[1]) * f, p[2] + (q[2] - p[2]) * f


def uv_islands(prims, tex, w, h):
    """Each texel's piece of the model on picture tex (triangles joined where they share a corner on the
    picture), -1 where none is: an array of w x h."""
    tris = [(p["uv"], p["idx"][t:t + 3]) for p in prims if p.get("tex") == tex for t in range(0, len(p["idx"]) - 2, 3)]
    parent = list(range(len(tris)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    corner = {}
    for k, (uv, tri) in enumerate(tris):
        for v in tri:
            key = (round(uv[v][0] * 4096), round(uv[v][1] * 4096))
            j = corner.setdefault(key, k)
            if j != k:
                parent[find(k)] = find(j)
    out = array("i", [-1]) * (w * h)
    for k, (uv, tri) in enumerate(tris):
        g = find(k)
        q = [((uv[v][0] % 1.0) * w, (uv[v][1] % 1.0) * h) for v in tri]
        (x0, y0), (x1, y1), (x2, y2) = q
        d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(d) < 1e-9:
            continue
        for y in range(max(0, int(min(y0, y1, y2))), min(h - 1, int(max(y0, y1, y2))) + 1):
            gy = y + 0.5
            for x in range(max(0, int(min(x0, x1, x2))), min(w - 1, int(max(x0, x1, x2))) + 1):
                gx = x + 0.5
                a = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) / d
                b = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) / d
                if a >= -0.02 and b >= -0.02 and a + b <= 1.02:
                    out[y * w + x] = g
    return out


def _box(mask, w, h, r):
    """Each texel's share of mask (0/1) in the square of radius r round it (summed-area table)."""
    W = w + 1
    sat = [0] * (W * (h + 1))
    for y in range(h):
        run, row, up = 0, (y + 1) * W, y * W
        for x in range(w):
            run += mask[y * w + x]
            sat[row + x + 1] = sat[up + x + 1] + run
    out = [0.0] * (w * h)
    for y in range(h):
        y0, y1 = max(0, y - r), min(h, y + r + 1)
        a0, a1 = y0 * W, y1 * W
        for x in range(w):
            x0, x1 = max(0, x - r), min(w, x + r + 1)
            out[y * w + x] = (sat[a1 + x1] - sat[a0 + x1] - sat[a1 + x0] + sat[a0 + x0]) / ((y1 - y0) * (x1 - x0))
    return out


def _closed(mask, w, h, r):
    """mask (0/1) with its gaps up to 2r wide filled: grown by r, then shrunk by r."""
    grown = bytes(1 if v > 0.0 else 0 for v in _box(mask, w, h, r))
    return bytes(1 if v > 0.999 else 0 for v in _box(grown, w, h, r))


def _round(c):
    return tuple(int(round(min(max(v, 0), 255))) for v in c)


def quantised(w, h, rgba):
    """An RGBA picture as an 8-bit paletted one (median cut over its colours, alpha included)."""
    count = {}
    for i in range(0, len(rgba), 4):
        c = rgba[i:i + 4]
        count[c] = count.get(c, 0) + 1
    boxes = [list(count)]
    while len(boxes) < 256:
        best, bi, bc = -1, -1, 0
        for i, box in enumerate(boxes):
            if len(box) < 2:
                continue
            for ch in range(4):
                lo = min(c[ch] for c in box)
                hi = max(c[ch] for c in box)
                score = (hi - lo) * (1 if ch < 3 else 2)
                if score > best:
                    best, bi, bc = score, i, ch
        if bi < 0 or best <= 0:
            break
        box = sorted(boxes[bi], key=lambda c: c[bc])
        total = sum(count[c] for c in box)
        run, cut = 0, 1
        for n, c in enumerate(box):
            run += count[c]
            if run * 2 >= total:
                cut = min(max(n, 1), len(box) - 1)
                break
        boxes[bi:bi + 1] = [box[:cut], box[cut:]]
    index, palette, alpha = {}, [], []
    for i, box in enumerate(boxes):
        n = sum(count[c] for c in box)
        avg = [int(round(sum(c[ch] * count[c] for c in box) / n)) for ch in range(4)]
        palette.append(tuple(avg[:3]))
        alpha.append(avg[3])
        for c in box:
            index[c] = i
    img = mc.Paletted.__new__(mc.Paletted)
    img.w, img.h, img.extra = w, h, []
    img.palette, img.alpha = palette, alpha
    img.pixels = bytearray(index[rgba[i:i + 4]] for i in range(0, len(rgba), 4))
    return img


def _lut(pixels, table):
    """A plane: each texel's index looked up in table."""
    return bytes(map(table.__getitem__, pixels))


class Png:
    """An indexed picture written in full colour, a palette (a colour per index) each time."""

    def __init__(self, img):
        self.img = img

    def write(self, path, palette, alpha):
        img = self.img
        planes = [_lut(img.pixels, [c[k] for c in palette]) for k in range(3)]
        see = _lut(img.pixels, list(alpha)) if any(a < 255 for a in alpha) else None
        Path(path).write_bytes(mc.colour_png(img.w, img.h, planes, see))


# --- glTF read/write ---------------------------------------------------------------------------------------

_FMT = {5126: ("f", 4), 5125: ("I", 4), 5123: ("H", 2), 5121: ("B", 1), 5122: ("h", 2), 5120: ("b", 1)}
_N = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_glb(data):
    n = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + n])
    at = 20 + n
    binary = data[at + 8:at + 8 + struct.unpack_from("<I", data, at)[0]] if at < len(data) else b""
    return doc, binary


def accessor(doc, binary, i):
    """An accessor's values: a list of tuples (or of numbers for scalars), normalised ones as 0-1 floats."""
    a = doc["accessors"][i]
    v = doc["bufferViews"][a["bufferView"]]
    ch, size = _FMT[a["componentType"]]
    n = _N[a["type"]]
    stride = v.get("byteStride", size * n)
    at = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    norm = {5121: 255.0, 5123: 65535.0, 5120: 127.0, 5122: 32767.0}.get(a["componentType"]) if a.get("normalized") else None
    out = []
    for k in range(a["count"]):
        t = struct.unpack_from("<" + ch * n, binary, at + k * stride)
        if norm:
            t = tuple(x / norm for x in t)
        out.append(t if n > 1 else t[0])
    return out


class Bin:
    """The geometry file: accessors and buffer views into one buffer (`uri`)."""

    def __init__(self):
        self.data = bytearray()
        self.views, self.accessors = [], []

    def add(self, fmt, kind, comp, values, target=None, minmax=False, normalized=False):
        n = _N[kind]
        while len(self.data) % 4:
            self.data.append(0)
        flat = [x for v in values for x in (v if n > 1 else (v,))]
        raw = struct.pack("<" + fmt * len(flat), *flat)
        view = {"buffer": 0, "byteOffset": len(self.data), "byteLength": len(raw)}
        if target:
            view["target"] = target
        self.views.append(view)
        self.data += raw
        acc = {"bufferView": len(self.views) - 1, "componentType": comp, "count": len(values), "type": kind}
        if normalized:
            acc["normalized"] = True
        if minmax:
            acc["min"] = [min(v[i] for v in values) for i in range(n)]
            acc["max"] = [max(v[i] for v in values) for i in range(n)]
        self.accessors.append(acc)
        return len(self.accessors) - 1


def glb(doc, binary=None):
    text = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    text += b" " * (-len(text) % 4)
    out = struct.pack("<I4s", len(text), b"JSON") + text
    if binary is not None:
        b = bytes(binary) + b"\0" * (-len(binary) % 4)
        out += struct.pack("<I4s", len(b), b"BIN\0") + b
    return struct.pack("<4sII", b"glTF", 2, 12 + len(out)) + out


def empty_glb():
    """A model with nothing to draw (one triangle of no size)."""
    b = Bin()
    pos = b.add("f", "VEC3", 5126, [(0.0, 0.0, 0.0)] * 3, 34962, minmax=True)
    idx = b.add("H", "SCALAR", 5123, [0, 1, 2], 34963)
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
           "meshes": [{"primitives": [{"attributes": {"POSITION": pos}, "indices": idx}]}],
           "buffers": [{"byteLength": len(b.data) + (-len(b.data) % 4)}], "bufferViews": b.views,
           "accessors": b.accessors}
    return glb(doc, b.data)


# --- the Star Explorer's skeleton --------------------------------------------------------------------------

def hull_skeleton(hull_glb):
    """The hull's joint nodes (its four, as the install has them) and their inverse bind matrices."""
    doc, binary = read_glb(hull_glb)
    sk = doc["skins"][0]
    joints = sk["joints"]
    nodes = []
    for j in joints:
        n = {k: v for k, v in doc["nodes"][j].items() if k in ("name", "translation", "rotation", "scale", "children")}
        if "children" in n:
            n["children"] = [joints.index(c) for c in n["children"] if c in joints]
        nodes.append(n)
    ibm = accessor(doc, binary, sk["inverseBindMatrices"])
    return nodes, ibm


# --- Ratchet & Clank (OpenRAC's own) -----------------------------------------------------------------------

# --- Tools of Destruction (the player's PS3 files) ---------------------------------------------------------
# The Aphelion comes from the game's smallest level (its transitions): two files under USRDIR, found in the player's
# folder or any folder inside it (or RPCS3's own folder on Linux, Steam Deck and macOS), as the game's loose files (a
# disc's PS3_GAME/USRDIR, or the game installed in RPCS3: dev_hdd0/game/<its id>/USRDIR) or inside a decrypted disc
# image (.iso), read where it lies. An encrypted disc image or a PSN package (.pkg) isn't read: the player is told
# what to do with it (TOD_HELP).

TOD_LEVEL = "packed/levels/level_transitions/level_cached.psarc"
TOD_DEBUG = "built/levels/level_transitions/debug.dat"
TOD_HELP = ""  # why a copy of the game that was found can't be read (find_tod), for the player
RPCS3_GAMES = ("~/.config/rpcs3/dev_hdd0/game", "~/.var/app/net.rpcs3.RPCS3/config/rpcs3/dev_hdd0/game",
               "~/Library/Application Support/rpcs3/dev_hdd0/game", "~/Emulation/storage/rpcs3/dev_hdd0/game")


class _Window:
    """A file inside a disc image: a window on the image, read where it lies."""

    def __init__(self, path, start, size):
        self.f, self.start, self.size, self.pos = open(path, "rb"), start, size, 0

    def seek(self, o, whence=0):
        self.pos = o if whence == 0 else self.pos + o if whence == 1 else self.size + o
        return self.pos

    def tell(self):
        return self.pos

    def read(self, n=-1):
        n = self.size - self.pos if n is None or n < 0 else min(n, self.size - self.pos)
        if n <= 0:
            return b""
        self.f.seek(self.start + self.pos)
        d = self.f.read(n)
        self.pos += len(d)
        return d

    def close(self):
        self.f.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


class TodFolder:
    """The game's loose files: its USRDIR."""

    def __init__(self, usr):
        self.usr, self.name = Path(usr), str(usr)

    def open(self, rel):
        return open(self.usr / rel, "rb")

    def read(self, rel):
        return (self.usr / rel).read_bytes()


class TodIso:
    """The game's files inside a decrypted disc image ({rel: (offset, size)})."""

    def __init__(self, path, files):
        self.path, self.files, self.name = path, files, str(path)

    def open(self, rel):
        return _Window(self.path, *self.files[rel])

    def read(self, rel):
        with self.open(rel) as w:
            return w.read()


def _iso_dir(f, lba, size):
    """A directory's records in an ISO 9660 file system: (raw name, extent, size, is a directory)."""
    f.seek(lba * 2048)
    d, out, o = f.read(size), [], 0
    while o < len(d):
        ln = d[o]
        if ln == 0:
            o = (o // 2048 + 1) * 2048
            continue
        nl = d[o + 32]
        out.append((d[o + 33:o + 33 + nl], struct.unpack_from("<I", d, o + 2)[0], struct.unpack_from("<I", d, o + 10)[0],
                    bool(d[o + 25] & 2)))
        o += ln
    return out


def iso_files(path, wanted):
    """{rel: (offset, size)} of the `wanted` files under PS3_GAME/USRDIR in a disc image's ISO 9660 file system (by
    its Joliet names when it has them), or None if it isn't one or lacks any of them."""
    with open(path, "rb") as f:
        vds = []
        for sector in range(16, 32):
            f.seek(sector * 2048)
            v = f.read(2048)
            if len(v) < 2048 or v[1:6] != b"CD001" or v[0] == 255:
                break
            if v[0] in (1, 2):
                vds.append(v)
        joliet = [v for v in vds if v[0] == 2 and v[88:90] == b"%/" and v[90:91] in (b"@", b"C", b"E")]
        if not vds:
            return None
        v = joliet[0] if joliet else vds[0]
        enc = "utf-16-be" if joliet else "latin-1"
        out = {}
        for rel in wanted:
            lba, size, is_dir = struct.unpack_from("<I", v, 158)[0], struct.unpack_from("<I", v, 166)[0], True
            for part in ("PS3_GAME/USRDIR/" + rel).split("/"):
                if not is_dir:
                    return None
                hit = next(((l2, s2, d2) for raw, l2, s2, d2 in _iso_dir(f, lba, size)
                            if len(raw) > 1 and raw.decode(enc, "replace").split(";")[0].rstrip(".").lower() == part.lower()),
                           None)
                if hit is None:
                    return None
                lba, size, is_dir = hit
            out[rel] = (lba * 2048, size)
        return out


def find_tod(folder):
    """Tools of Destruction's files (TodFolder or TodIso) in `folder` or any folder inside it, else in RPCS3's own
    folder; None if none can be read (TOD_HELP then says why, when a copy was seen)."""
    global TOD_HELP
    TOD_HELP = ""
    isos, pkgs = [], []
    places = ([folder] if folder else []) + [os.path.expanduser(p) for p in RPCS3_GAMES]
    for place in places:
        if not os.path.isdir(place):
            continue
        for root, dirs, files in os.walk(place):
            if "USRDIR" in dirs:
                usr = Path(root) / "USRDIR"
                if (usr / TOD_LEVEL).is_file() and (usr / TOD_DEBUG).is_file():
                    return TodFolder(usr)
            if place == folder:
                for n in files:
                    low = n.lower()
                    if low.endswith(".iso"):
                        isos.append(Path(root) / n)
                    elif low.endswith(".pkg"):
                        pkgs.append(Path(root) / n)
        if place == folder:  # its disc images: read in place if decrypted
            for p in isos:
                try:
                    files = iso_files(p, (TOD_LEVEL, TOD_DEBUG))
                    if not files:
                        continue
                    with _Window(p, *files[TOD_LEVEL]) as w:
                        if w.read(4) == b"PSAR":
                            return TodIso(p, files)
                except (OSError, ValueError, struct.error, IndexError, UnicodeError):
                    continue
                TOD_HELP = (f"{p.name} is an encrypted disc image, which Import Looks can't read. Decrypt it first "
                            "(with its disc key, the way RPCS3 needs it too), or put the game's own files in your "
                            "folder: its PS3_GAME folder, or the game installed in RPCS3 (dev_hdd0/game/<its id>)")
    if not TOD_HELP:
        for p in pkgs:
            try:
                with open(p, "rb") as f:
                    if f.read(4) == b"\x7fPKG":
                        TOD_HELP = (f"{p.name} is a PSN package (.pkg), which Import Looks can't read as it is. If it "
                                    "is Tools of Destruction, install it in RPCS3 (File > Install Packages), then put "
                                    "the game's folder from RPCS3 (dev_hdd0/game/<its id>) in your folder")
                        break
            except OSError:
                continue
    return None


class _Lazy:
    """A PSARC entry inflated block by block as it is read (a slice inflates only the blocks under it)."""

    def __init__(self, f, zs, block, entry):
        self.f, self.zs, self.block = f, zs, block
        self.zi, self.size, self.off = entry
        self.at, n, o = [], (self.size + block - 1) // block, self.off  # each block's place in the file
        for k in range(n):
            self.at.append(o)
            o += zs[self.zi + k] or block
        self.cache = {}

    def __len__(self):
        return self.size

    def _blk(self, k):
        if k not in self.cache:
            z, want = self.zs[self.zi + k], min(self.block, self.size - k * self.block)
            self.f.seek(self.at[k])
            chunk = self.f.read(z or self.block)
            if z == 0 or z == want:
                data = chunk[:want]
            else:
                try:
                    data = zlib.decompress(chunk)
                except zlib.error:
                    data = chunk[:want]
            self.cache[k] = data
        return self.cache[k]

    def __getitem__(self, k):
        if isinstance(k, int):
            k = k + self.size if k < 0 else k
            return self._blk(k // self.block)[k % self.block]
        start, stop, _ = k.indices(self.size)
        out = bytearray()
        for b in range(start // self.block, (stop + self.block - 1) // self.block if stop > start else 0):
            d = self._blk(b)
            lo, hi = max(start - b * self.block, 0), min(stop - b * self.block, len(d))
            out += d[lo:hi]
        return bytes(out)

    def whole(self):
        return self[0:self.size]


def psarc_files(f, wanted, lazy=()):
    """{name: bytes} of the files of a PSARC (an open file) whose names end with one of `wanted`; those ending with
    one of `lazy` as _Lazy (read as they're used, while `f` stays open)."""
    f.seek(0)
    magic, _, comp, toc_len, entry, count, block, _ = struct.unpack(">4sI4sIIIII", f.read(32))
    if magic != b"PSAR":
        raise ValueError("not a PSARC")
    toc = f.read(toc_len - 32)
    entries = [(struct.unpack_from(">I", toc, i * entry + 16)[0], int.from_bytes(toc[i * entry + 20:i * entry + 25], "big"),
                int.from_bytes(toc[i * entry + 25:i * entry + 30], "big")) for i in range(count)]
    zb = 2 if block <= 0x10000 else 3 if block <= 0x1000000 else 4
    raw = toc[count * entry:]
    zs = [int.from_bytes(raw[i:i + zb], "big") for i in range(0, len(raw) - zb + 1, zb)]
    names = _Lazy(f, zs, block, entries[0]).whole().decode("utf-8", "replace").split("\n")
    out = {}
    for name, e in zip(names, entries[1:]):
        if any(name.endswith(w) for w in wanted):
            item = _Lazy(f, zs, block, e)
            out[name.rsplit("/", 1)[-1]] = item if any(name.endswith(w) for w in lazy) else item.whole()
    return out


def _sections(d):
    magic, kind = struct.unpack_from(">II", d, 0)
    if magic != 0x49474857:
        raise ValueError("not an IGHW file")
    count = struct.unpack_from(">I", d, 8)[0]
    at = 0x20 if kind == 0x00010001 else 0x10
    out = {}
    for i in range(count):
        sid, off, cnt, ln = struct.unpack_from(">IIII", d, at + 16 * i)
        out[sid] = (off, cnt & ~0x10000000, ln)
    return out


def _cstr(d, o):
    return d[o:d.index(b"\0", o)].decode("latin-1")


def _half(h):
    s, e, m = h >> 15, (h >> 10) & 31, h & 1023
    v = (m / 1024.0) * 2 ** -14 if e == 0 else float("inf") if e == 31 else (1 + m / 1024.0) * 2 ** (e - 15)
    return -v if s else v


def dxt(data, w, h, kind):
    """DXT1 (6), DXT3 (7) or DXT5 (8) blocks as RGBA bytes."""
    out = bytearray(w * h * 4)
    bw, bh = max(1, (w + 3) // 4), max(1, (h + 3) // 4)
    size = 8 if kind == 6 else 16
    at = 0
    for by in range(bh):
        for bx in range(bw):
            blk = data[at:at + size]
            at += size
            cb = blk[-8:]
            c0, c1, bits = struct.unpack_from("<HHI", cb, 0)
            pal = []
            for c in (c0, c1):
                pal.append(((c >> 11 & 31) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31))
            a, b = pal
            if c0 > c1 or kind != 6:
                pal += [tuple((2 * x + y) // 3 for x, y in zip(a, b)), tuple((x + 2 * y) // 3 for x, y in zip(a, b))]
            else:
                pal += [tuple((x + y) // 2 for x, y in zip(a, b)), (0, 0, 0)]
            if kind == 7:
                alpha = [((blk[k // 2] >> (4 * (k & 1))) & 15) * 17 for k in range(16)]
            elif kind == 8:
                a0, a1 = blk[0], blk[1]
                ab = int.from_bytes(blk[2:8], "little")
                ap = [a0, a1] + ([((7 - k) * a0 + k * a1) // 7 for k in range(1, 7)] if a0 > a1 else
                                 [((5 - k) * a0 + k * a1) // 5 for k in range(1, 5)] + [0, 255])
                alpha = [ap[(ab >> (3 * k)) & 7] for k in range(16)]
            else:
                alpha = [0 if (c0 <= c1 and (bits >> (2 * k)) & 3 == 3) else 255 for k in range(16)]
            for k in range(16):
                y, x = by * 4 + k // 4, bx * 4 + k % 4
                if y < h and x < w:
                    o = (y * w + x) * 4
                    out[o:o + 3] = bytes(pal[(bits >> (2 * k)) & 3])
                    out[o + 3] = alpha[k]
    return bytes(out)


def tod_ship(src, ship):
    """The Aphelion from Tools of Destruction's smallest level (its transitions; src: find_tod's): its primitives
    {pos, nrm, uv, joint, slot, idx, tex} (joint: the Star Explorer's), in the Star Explorer's frame (x forward, y
    left, z up: its z, x, y) at ship['scale'], and its textures {name: picture}. Only the parts of its 28 MB of pictures that it wears are inflated."""
    debug = src.read(TOD_DEBUG)
    with src.open(TOD_LEVEL) as f:
        files = psarc_files(f, ("/main.dat", "/vertices.dat", "/textures.dat"), lazy=("/textures.dat",))
        return _tod_ship(files["main.dat"], files["vertices.dat"], files["textures.dat"], debug, ship)


def _tod_ship(main, verts, texs, debug, ship):
    ms, vs, ds = _sections(main), _sections(verts), _sections(debug)
    names = ds[0x9480]
    index = next((i for i in range(names[1])
                  if _cstr(debug, struct.unpack_from(">I", debug, names[0] + 16 * i + 8)[0]) == ship["tod"]), None)
    if index is None:
        raise ValueError(ship["tod"] + " is not in its level")
    off = ms[0xD100][0] + 0xC0 * index
    nb = struct.unpack_from(">H", main, off + 0x18)[0]
    bptr = struct.unpack_from(">I", main, off + 0x28)[0]
    ioff, voff, unit = struct.unpack_from(">IIf", main, off + 0x34)

    def stream(o, sec):
        return (verts, vs[sec][0] + (o & 0x7FFFFFFF)) if o & 0x80000000 else (texs.whole(), o)
    vb, vbase = stream(voff, 0x9000)
    ib, ibase = stream(ioff, 0x9100)
    s, mv = ship["scale"], ship["move"]
    prims, textures, pictures = [], {}, {}
    mp, cnt = struct.unpack_from(">II", main, bptr)  # bangle 0: the ship as flown
    for k in range(cnt if nb else 0):
        e = mp + 0x40 * k
        ii, vo, shader, vc, bmc, vt = struct.unpack_from(">IIHHBB", main, e)
        ic = struct.unpack_from(">H", main, e + 0x12)[0]
        bonemap = struct.unpack_from(f">{bmc}H", main, struct.unpack_from(">I", main, e + 0x20)[0])
        stride = 0x1C if vt == 1 else 0x14
        uvo = 0x10 if vt == 1 else 0x08
        pos, uv, joint, bones = [], [], [], []
        for v in range(vc):
            o = vbase + vo + stride * v
            x, y, z = struct.unpack_from(">hhh", vb, o)
            pos.append((z * unit * s + mv[0], x * unit * s + mv[1], y * unit * s + mv[2]))
            uv.append(tuple(_half(h) for h in struct.unpack_from(">HH", vb, o + uvo)))
            slot = vb[o + 8] if vt == 1 else (abs(struct.unpack_from(">h", vb, o + 6)[0]) - 1) // 3
            bone = bonemap[slot] if slot < len(bonemap) else 0
            joint.append(3 if bone in ship["canopy"] else 2 if bone in ship["yoke"] else 1)
            bones.append(bone)
        idx = list(struct.unpack_from(f">{ic}H", ib, ibase + 2 * ii))
        # the shader's colour texture (main.dat 0x5000: 0x80 each, its first word the texture's record)
        so = ms[0x5000][0] + 0x80 * shader
        rec = struct.unpack_from(">I", main, so)[0]
        sname = _cstr(debug, struct.unpack_from(">I", debug, ds[0x5D00][0] + 0x30 * shader + 8)[0])
        if not rec:
            continue
        if rec not in pictures:
            t_off, _, bits = struct.unpack_from(">IHH", main, rec)
            w, h = struct.unpack_from(">HH", main, rec + 0x18)
            kind = (bits >> 8) & 15
            if kind not in (6, 7, 8):
                continue
            size = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * (8 if kind == 6 else 16)
            rgba = dxt(texs[t_off:t_off + size], w, h, kind)
            pictures[rec] = (sname, quantised(w, h, rgba))
            pictures[rec][1].rgba = rgba  # its own colours are written as they are
        name = "t" + format(rec, "x")
        textures[name] = pictures[rec][1]
        prims.append(dict(pos=pos, nrm=None, uv=uv, joint=joint, slot=[-1.0] * vc, idx=idx, tex=name,
                          shader=sname, bone=bones))
    paints = {p["tex"] for p in prims if p.get("shader") in ship.get("recolour", ())}
    return prims, textures, paints


def welded_normals(prims):
    """2.13.9: each vertex's normal shared with every vertex at its place across the ship's pieces (the model splits
    its vertices where its pictures' pieces meet, which lit a crease down the mirrored halves), except where the
    surfaces meet at more than 60 degrees (its hard edges kept)."""
    own = [normals(p["pos"], p["idx"]) if not p["nrm"] else p["nrm"] for p in prims]
    raw = []
    for p in prims:
        acc = [[0.0, 0.0, 0.0] for _ in p["pos"]]
        idx, pos = p["idx"], p["pos"]
        for t in range(0, len(idx) - 2, 3):
            a, b, c = pos[idx[t]], pos[idx[t + 1]], pos[idx[t + 2]]
            u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            v = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
            nn = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            for i in idx[t:t + 3]:
                acc[i][0] += nn[0]
                acc[i][1] += nn[1]
                acc[i][2] += nn[2]
        raw.append(acc)
    at = {}
    for k, p in enumerate(prims):
        if p["nrm"]:
            continue
        for i, q in enumerate(p["pos"]):
            at.setdefault((round(q[0], 4), round(q[1], 4), round(q[2], 4)), []).append((k, i))
    out = [list(n) for n in own]
    for group in at.values():
        if len(group) < 2:
            continue
        for k, i in group:
            n0 = own[k][i]
            s = [0.0, 0.0, 0.0]
            for k2, i2 in group:
                n1 = own[k2][i2]
                if n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2] > 0.5:
                    r = raw[k2][i2]
                    s[0] += r[0]
                    s[1] += r[1]
                    s[2] += r[2]
            ln = math.sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2])
            if ln > 1e-12:
                out[k][i] = (s[0] / ln, s[1] / ln, s[2] / ln)
    return out


def normals(pos, idx):
    """Each vertex's normal: its triangles' (by their winding, area-weighted), the way the model shares vertices."""
    acc = [[0.0, 0.0, 0.0] for _ in pos]
    for t in range(0, len(idx) - 2, 3):
        a, b, c = pos[idx[t]], pos[idx[t + 1]], pos[idx[t + 2]]
        u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
        v = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        for i in idx[t:t + 3]:
            s = acc[i]
            s[0] += n[0]
            s[1] += n[1]
            s[2] += n[2]
    out = []
    for s in acc:
        ln = math.sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2])
        out.append((s[0] / ln, s[1] / ln, s[2] / ln) if ln > 1e-12 else (0.0, 0.0, 1.0))
    return out


# --- the ship's files --------------------------------------------------------------------------------------

class _Picture:
    """An RGBA picture (its own colours, written as they are)."""

    def __init__(self, w, h, rgba):
        self.w, self.h, self.rgba = w, h, rgba


def fire_picture(paint_png):
    """The Star Explorer's nozzle fire, cut from a paint's picture (paletted), or None."""
    try:
        pic = mc.Paletted(paint_png)
    except (ValueError, zlib.error, struct.error):
        return None
    x0, y0, n = (round(v * pic.w / 256) for v in FIRE_BOX)
    rgba = bytearray()
    for y in range(y0, y0 + n):
        for x in range(x0, x0 + n):
            k = pic.pixels[y * pic.w + x]
            rgba += bytes(pic.palette[k]) + bytes([255])
    return _Picture(n, n, rgba)


def fire_discs(prims, ship, out=None):
    """A disc of the nozzle fire just inside each of the ship's exhausts, facing out of it: as wide as the opening
    (its narrowest ring of vertices round the exhaust's centre, near its exit), into out (2.13.2: the thruster parts'
    stand-ins, thruster_fire_glb) or else on the body. Glow vertices (light slot -2), as the Star Explorer's fire is:
    the game fades them through the thruster part's glow colour (+0x78): dark parked, lit getting in (002E9268)."""
    for ex, cy, cz, size in ship.get("engines", ()):
        ring = [math.hypot(y - cy, z - cz) for p in prims if p.get("tex") != "fire" for x, y, z in p["pos"]
                if abs(x - ex) < 0.6 and math.hypot(y - cy, z - cz) < 2.5 * size]
        r = 0.95 * min([v for v in ring if v > 0.3 * size] or [0.85 * size])
        x = ex + 0.12  # inside the nozzle (the ship faces +x)
        pos = [(x, cy, cz)] + [(x, cy + r * math.cos(2 * math.pi * k / FIRE_SIDES), cz + r * math.sin(2 * math.pi * k / FIRE_SIDES))
                               for k in range(FIRE_SIDES)]
        cu, cv, ru = FIRE_UV
        uv = [(cu, cv)] + [(cu + ru * math.cos(2 * math.pi * k / FIRE_SIDES), cv + ru * math.sin(2 * math.pi * k / FIRE_SIDES))
                           for k in range(FIRE_SIDES)]
        idx = []
        for k in range(FIRE_SIDES):  # wound to face -x, out of the nozzle
            idx += [0, 1 + (k + 1) % FIRE_SIDES, 1 + k]
        (prims if out is None else out).append(dict(pos=pos, nrm=[(-1.0, 0.0, 0.0)] * len(pos), uv=uv,
                                                     joint=[1] * len(pos), slot=[-2.0] * len(pos), idx=idx, tex="fire"))


# The cockpit screen (2.13.4): Going Commando's floating TV (class 4000, MOBY_CLASS_TV_SCREENS) round the picture the
# flight's cockpit scene draws Fizzwidget in, which sits on the Star Explorer's black dashboard panel (its outer ring:
# centre (0.5327, 0, 2.0199) in the hull's world units, its top 8.49 degrees forward). That panel is what the Star Explorer's bevel leaves of the picture's square: 0.388 wide, 0.298
# tall. The TV's opening (the dark of its screen, inside the grey lips, in class 4000's own units: centre
# (-0.02, 0.002, -0.01), 3.35 tall, 3.721 either side) is made that size, its bevel on the panel's edges: scaled to the height, and its middle
# narrowed (the sides, lights and bolts moved in whole). 0.01 behind the picture as the pilot sees it, facing him
# as the Star Explorer's screen does (its top leaning to the nose), on the body joint.
TV_CLASS, TV_CENTRE, TV_LEAN, TV_HEIGHT, TV_WIDTH, TV_GAP = 4000, (0.5327, 0.0, 2.0199), 8.49, 0.304, 0.338, 0.01
# 2.13.11: the opening on the picture Fizzwidget calls in from (measured on the user's screenshot in the opening's
# plane): it reaches 0.025 further to the pilot's right than the Star Explorer panel's middle and 0.003 lower
TV_SHIFT = (0.025, -0.003)
# 2.13.15: the TV's housing. OpenRAC draws the picture a little nearer the camera than it is (its effects' depth is
# moved 5 steps of the 24-bit depth buffer nearer: effect.vert), so from behind, a surface hides it only if it lies
# further behind it than ~1e-5 x the camera's distance squared (world units): the TV's own back (0.024 behind) lets
# it through from ~50 units away, as the 2.13.11 plate (0.014) did. The Star Explorer's dashboard is deep enough.
# So the TV's back is drawn on a housing reaching TV_DEEP behind its back (hiding it up to ~150 units away), its
# outline the back's, made TV_TAPER as wide at its end (its walls in the TV's side colour, its end the TV's back).
# 2.13.24 (user: the end's "weird triangular texture"; it should look like the regular back of the regular screen):
# the end was a fan over the outline taking each corner's picture point, which smeared the back's picture into a
# triangle. The end is now closed in the side colour, and on it sit the TV's own back faces (those facing away from
# the screen) with their own picture and relief, scaled to it, just outside it.
TV_DEEP, TV_TAPER, TV_SIDE_UV = 0.2, 0.7, (0.85, 0.32, 0.95, 0.37)
TV_OPENING = ((-0.02, 0.002, -0.01), 3.35, 3.721)


def tv_screen(prims, port, hull_scale):
    """Adds the TV round the cockpit screen to prims (tex "tv"); returns its picture, or None (no level has it)."""
    for lv in sorted(port.parent.glob("level_*")):
        path = lv / "mobys" / f"moby_{TV_CLASS}.glb"
        if not path.is_file():
            continue
        doc, binary = read_glb(path.read_bytes())
        uri = doc["images"][0]["uri"]
        picture = mc.Paletted((path.parent / uri).read_bytes())
        (ox, oy, oz), tall, half = TV_OPENING
        k = TV_HEIGHT / tall  # the TV's units to world units (its own scale undone): its opening TV_HEIGHT tall
        want = TV_WIDTH / 2 / k  # the opening's half width, in its units
        narrow = lambda y: y * want / half if abs(y) <= half else y - math.copysign(half - want, y)
        a = math.radians(TV_LEAN)
        n, side, up = (-math.cos(a), 0.0, math.sin(a)), (0.0, -1.0, 0.0), (math.sin(a), 0.0, math.cos(a))
        c = [TV_CENTRE[i] - TV_GAP * n[i] + TV_SHIFT[0] * side[i] + TV_SHIFT[1] * up[i] for i in range(3)]
        turn = lambda v: tuple(v[0] * n[i] + v[1] * side[i] + v[2] * up[i] for i in range(3))
        backs, faces = [], []  # its back's vertices: (y, z, u, v, x); its back's faces: three such each
        for prim in (pr for mesh in doc["meshes"] for pr in mesh["primitives"]):
            att = prim["attributes"]
            local = [((x - ox) * k, narrow(y - oy) * k, (z - oz) * k) for x, y, z in accessor(doc, binary, att["POSITION"])]
            uvs = [tuple(v) for v in accessor(doc, binary, att["TEXCOORD_0"])]
            own = [tuple(v) for v in accessor(doc, binary, att["NORMAL"])]
            vb = [(v[1], v[2], t[0], t[1], v[0]) for v, t in zip(local, uvs)]
            backs += vb
            ix = list(accessor(doc, binary, prim["indices"]))
            faces += [tuple(vb[j] for j in ix[t:t + 3]) for t in range(0, len(ix) - 2, 3)
                      if all(own[j][0] < -0.9 for j in ix[t:t + 3])]
            pos = [tuple((c[i] + w) / hull_scale for i, w in enumerate(turn(v))) for v in local]
            nrm = [turn(v) for v in own]
            slot = [v if isinstance(v, (int, float)) else v[0] for v in accessor(doc, binary, att["_LIGHT_SLOT"])] \
                if "_LIGHT_SLOT" in att else [-1.0] * len(pos)
            prims.append(dict(pos=pos, nrm=nrm, uv=uvs,
                              joint=[1] * len(pos), slot=slot, idx=list(accessor(doc, binary, prim["indices"])), tex="tv"))
        tv_housing(prims, backs, c, turn, hull_scale, faces)
        rgba = bytearray()
        for e in picture.pixels:
            rgba += bytes(picture.palette[e]) + bytes([picture.alpha[e]])
        return _Picture(picture.w, picture.h, bytes(rgba))
    return None


def tv_housing(prims, backs, c, turn, hull_scale, faces=()):
    """The TV's housing (2.13.15, TV_DEEP): from its back's outline (backs: its back's vertices (y, z, u, v, x), in
    its own frame) to TV_DEEP behind it, TV_TAPER as wide there, its end closed; on that the TV's own back (faces:
    its back's faces, three such vertices each), scaled to it (2.13.24)."""
    x0 = min(b[4] for b in backs)
    cap = [b for b in backs if b[4] < x0 + 0.004]
    pts = sorted(set((round(b[0], 5), round(b[1], 5)) for b in cap))
    hull = []  # the outline: convex hull, anticlockwise (y right, z up)
    for part in (pts, pts[::-1]):
        start = len(hull)
        for q in part:
            while len(hull) >= start + 2 and ((hull[-1][0] - hull[-2][0]) * (q[1] - hull[-2][1]) -
                                              (hull[-1][1] - hull[-2][1]) * (q[0] - hull[-2][0])) <= 0:
                hull.pop()
            hull.append(q)
        hull.pop()
    cy, cz = sum(q[0] for q in hull) / len(hull), sum(q[1] for q in hull) / len(hull)
    xf, xb = x0 + 0.003, x0 - TV_DEEP  # the walls start inside the TV, behind its back
    ring = [(xf, cy + (y - cy) * 0.97, cz + (z - cz) * 0.97) for y, z in hull]
    end = [(xb, cy + (y - cy) * TV_TAPER, cz + (z - cz) * TV_TAPER) for y, z in hull]
    world = lambda v: tuple((c[i] + w) / hull_scale for i, w in enumerate(turn(v)))
    pos, nrm, uv, idx = [], [], [], []
    u0, v0, u1, v1 = TV_SIDE_UV
    for i in range(len(hull)):
        a, b2, e, f = ring[i], ring[(i + 1) % len(hull)], end[(i + 1) % len(hull)], end[i]
        g, h = [b2[j] - a[j] for j in range(3)], [f[j] - a[j] for j in range(3)]
        n = (g[1] * h[2] - g[2] * h[1], g[2] * h[0] - g[0] * h[2], g[0] * h[1] - g[1] * h[0])
        ln = math.sqrt(sum(w * w for w in n)) or 1.0
        if n[1] * (a[1] - cy) + n[2] * (a[2] - cz) < 0:  # outward
            ln = -ln
        n = turn(tuple(w / ln for w in n))
        k = len(pos)
        pos += [world(a), world(b2), world(e), world(f)]
        nrm += [n] * 4
        uv += [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
        idx += [k, k + 2, k + 1, k, k + 3, k + 2]
    back = turn((-1.0, 0.0, 0.0))
    k = len(pos)  # the end, closed in the side colour
    for e in end:
        pos.append(world(e)), nrm.append(back), uv.append((u0, v0))
    for i in range(1, len(hull) - 1):
        idx += [k, k + i + 1, k + i]
    lift = 0.003 + max((b[4] - x0 for f in faces for b in f), default=0.0)  # all of the back just outside the end
    for f in faces:  # the TV's own back, as it is on the TV
        k = len(pos)
        for y, z, u, v, x in f:
            pos.append(world((xb - lift + x - x0, cy + (y - cy) * TV_TAPER, cz + (z - cz) * TV_TAPER))), nrm.append(back), uv.append((u, v))
        idx += [k, k + 1, k + 2]
    prims.append(dict(pos=pos, nrm=nrm, uv=uv, joint=[1] * len(pos), slot=[-1.0] * len(pos), idx=idx, tex="tv"))


# The yoke (2.13.6): Tools of Destruction's Ratchet holds it further back than Going Commando's cockpit scenes put his
# hands, so the Aphelion's yoke is moved onto the Star Explorer's (its grips' middle there: x 0.36, z 1.84 in world
# units, from 0.604, 1.878) and the arm holding it (body bone 3, y 0.46-0.62, z 1.64-1.89, from the console at
# x 0.87) stretched to meet it.
# 2.13.26 (user: "his hand is going entirely through the handle"): Ratchet's fists close round the Star Explorer's grip
# shafts, whose middles at fist height (z 1.78-1.94) lie 0.0285 further forward than the Aphelion's handles and 0.03
# nearer the yoke's middle on each side (handles 0.4879 apart, shafts 0.4281). So the yoke goes 0.0285 less far back
# and its width is scaled 0.8773 about y 0.5384 (world units), which puts both handles' middles on the shafts; and it
# sits 0.035 higher, so the white caps clear his index knuckles (the fists still on the ribbed grips).
YOKE_MOVE, YOKE_ARM = (-0.2155, 0.0, -0.003), (0.507, 0.87, 0.46, 0.62, 1.64, 1.89)
YOKE_WIDTH = (0.8773, 0.5384)  # its width's scale, about this y


def yoke_forward(prims, ship, hull_scale):
    """Moves the ship's yoke (its yoke bones) to the Star Explorer's, its handles onto its grips, and stretches its arm
    to it."""
    x0, x1, y0, y1, z0, z1 = (v / hull_scale for v in YOKE_ARM)
    d = [v / hull_scale for v in YOKE_MOVE]
    k, yc = YOKE_WIDTH[0], YOKE_WIDTH[1] / hull_scale
    for p in prims:
        for i, ((x, y, z), b) in enumerate(zip(p["pos"], p.get("bone", ()))):
            if b in ship["yoke"]:
                t = 1.0
            elif b == 3 and y0 < y < y1 and z0 < z < z1 and x < x1:
                t = min(1.0, (x1 - x) / (x1 - x0))
            else:
                continue
            p["pos"][i] = (x + t * d[0], yc + (y - yc) * (1.0 + t * (k - 1.0)) + t * d[1], z + t * d[2])


THRUSTERS = (4311, 4312, 4313)  # the Star Explorer's thruster parts (one worn at a time, by its engine)
TRIPLE_PART = 4313  # the Triple Boost Acceleration Engine's (the ship word's bit 4, as the game's flames and glow)


def middle_fire(fire_prims):
    """2.13.29: the fire discs of the ship's middle engines alone (those whose middle lies within a quarter of the
    widest one's distance from the ship's middle): a thruster part other than the Triple Boost's lights only them
    (the user: the side engines dark until the Triple Boost is bought)."""
    far = max((abs(p["pos"][0][1]) for p in fire_prims), default=0.0)
    mid = [p for p in fire_prims if abs(p["pos"][0][1]) <= 0.25 * far]
    return mid or fire_prims


def thruster_fire_glb(fire_prims, hull_scale, part_glb, part_scale, picture):
    """A thruster part's stand-in: only the ship's fire discs, where they sit on the ship, in the part's own units and
    on its own skeleton (the parts sit at the hull's origin, turned with its body joint: UpdateEquipmentPieces)."""
    b = Bin()
    nodes, ibm = hull_skeleton(part_glb)
    k = hull_scale / part_scale
    prims = []
    for p in fire_prims:
        att = {"POSITION": b.add("f", "VEC3", 5126, [(x * k, y * k, z * k) for x, y, z in p["pos"]], 34962, minmax=True),
               "NORMAL": b.add("f", "VEC3", 5126, p["nrm"], 34962),
               "TEXCOORD_0": b.add("f", "VEC2", 5126, p["uv"], 34962),
               "JOINTS_0": b.add("B", "VEC4", 5121, [(min(1, len(nodes) - 1), 0, 0, 0)] * len(p["pos"]), 34962),
               "WEIGHTS_0": b.add("f", "VEC4", 5126, [(1.0, 0.0, 0.0, 0.0)] * len(p["pos"]), 34962),
               "_LIGHT_SLOT": b.add("f", "SCALAR", 5126, [float(v) for v in p["slot"]], 34962)}
        prims.append({"attributes": att, "indices": b.add("H", "SCALAR", 5123, p["idx"], 34963), "material": 0})
    inv = b.add("f", "MAT4", 5126, ibm)
    doc = {"asset": {"version": "2.0", "generator": "Model Swap Framework"}, "scene": 0,
           "scenes": [{"nodes": [0, len(nodes)]}], "nodes": [dict(n) for n in nodes] + [{"name": "fire", "mesh": 0, "skin": 0}],
           "meshes": [{"name": "fire", "primitives": prims}],
           "skins": [{"inverseBindMatrices": inv, "joints": list(range(len(nodes)))}],
           "samplers": [_SAMPLER], "textures": [{"source": 0, "sampler": 0}], "images": [{"uri": "../textures/" + picture}],
           "materials": [{"name": "fire", "doubleSided": True, "pbrMetallicRoughness": {
               "baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}}],
           "buffers": [{"byteLength": len(b.data) + (-len(b.data) % 4)}], "bufferViews": b.views, "accessors": b.accessors}
    return glb(doc, b.data)


WING_PARTS = (4308, 4309, 4310)  # the Star Explorer's wings (one kind worn): two parts, the second drawn mirrored


def wing_split(prims, ship):
    """2.14.2: the ship's wing plates (ship['wings']: each with its hinge rods and gun) apart from the rest, for the
    levels the ship parks in (its take-off opens them): per primitive, the hull's triangles without the plates (None:
    all of them) and the left plates' (None: none). The game draws the Star Explorer's wings as a part it draws twice,
    the second mirrored; her right plates are her left ones mirrored about her middle, on the same texels. None for a
    ship without."""
    w = ship.get("wings")
    if not w:
        return None
    y0, plate = ship["move"][1], set(w["up"]) | set(w["lo"])
    bare, left = [], []
    for p in prims:
        bones, idx = p.get("bone"), p["idx"]
        keep, mine = [], []
        for t in range(0, len(idx) - 2, 3):
            tri = idx[t:t + 3]
            if bones and all(bones[i] in plate for i in tri):
                if all(p["pos"][i][1] >= y0 for i in tri):
                    mine += tri
            else:
                keep += tri
        bare.append(None if len(keep) == len(idx) else keep)
        left.append(mine or None)
    return bare, left, set(w["up"])


def write_bin(prims, ship, skeleton, opened=None, split=None, parts=()):
    """The ship's geometry (one buffer) and its glTF (without images), the joints the Star Explorer's; with `opened`
    (wings_open's), its places and normals as flown too, in the same buffer (the rest shared): its primitives then.
    With `split` (wing_split's, 2.14.2): its primitives without the wings' plates, and for each of `parts` (suffix,
    the hull's units in the part's, the part's skeleton) the left plates in that wing part's units, the upper on its
    joint 0 and the lower on its joint 1: {suffix: (primitives, inverse binds, joint nodes)}."""
    b = Bin()
    nodes, ibm = skeleton
    out_prims, out_open, out_bare = [], [], []
    welded = welded_normals(prims)
    welded_open = welded_normals(opened) if opened else welded
    for k, (p, nrm) in enumerate(zip(prims, welded)):
        if not p["idx"]:
            continue
        att = {"POSITION": b.add("f", "VEC3", 5126, p["pos"], 34962, minmax=True),
               "NORMAL": b.add("f", "VEC3", 5126, nrm, 34962),
               "TEXCOORD_0": b.add("f", "VEC2", 5126, p["uv"], 34962),
               "JOINTS_0": b.add("B", "VEC4", 5121, [(j, 0, 0, 0) for j in p["joint"]], 34962),
               "WEIGHTS_0": b.add("f", "VEC4", 5126, [(1.0, 0.0, 0.0, 0.0)] * len(p["joint"]), 34962),
               "_LIGHT_SLOT": b.add("f", "SCALAR", 5126, [float(v) for v in p["slot"]], 34962)}
        big = max(p["idx"]) > 65535
        ind = b.add("I" if big else "H", "SCALAR", 5125 if big else 5123, p["idx"], 34963)
        out_prims.append(({"attributes": att, "indices": ind}, p["tex"]))
        if opened:
            q = opened[k]
            moved = q["pos"] != p["pos"]
            att_open = dict(att, POSITION=b.add("f", "VEC3", 5126, q["pos"], 34962, minmax=True) if moved else att["POSITION"],
                            NORMAL=b.add("f", "VEC3", 5126, welded_open[k], 34962) if moved else att["NORMAL"])
            out_open.append(({"attributes": att_open, "indices": ind}, p["tex"]))
        keep = split[0][k] if split else None
        if keep:
            out_bare.append(({"attributes": att, "indices": b.add("I" if big else "H", "SCALAR", 5125 if big else 5123,
                                                                   keep, 34963)}, p["tex"]))
        elif split and keep is None:
            out_bare.append(({"attributes": att, "indices": ind}, p["tex"]))
    inv = b.add("f", "MAT4", 5126, ibm)
    wings, shared = {}, {}
    for suffix, k_units, (part_nodes, part_ibm) in (parts if split else ()):
        plates = []
        for k, p in enumerate(prims):
            tri = split[1][k]
            if not tri:
                continue
            vs = sorted(set(tri))
            if k not in shared:  # all but the places the same on every wing part: in the buffer once
                at = {v: i for i, v in enumerate(vs)}
                shared[k] = ({"NORMAL": b.add("f", "VEC3", 5126, [welded[k][v] for v in vs], 34962),
                              "TEXCOORD_0": b.add("f", "VEC2", 5126, [p["uv"][v] for v in vs], 34962),
                              "JOINTS_0": b.add("B", "VEC4", 5121, [(0 if p["bone"][v] in split[2] else 1, 0, 0, 0)
                                                                    for v in vs], 34962),
                              "WEIGHTS_0": b.add("f", "VEC4", 5126, [(1.0, 0.0, 0.0, 0.0)] * len(vs), 34962),
                              "_LIGHT_SLOT": b.add("f", "SCALAR", 5126, [float(p["slot"][v]) for v in vs], 34962)},
                             b.add("H", "SCALAR", 5123, [at[v] for v in tri], 34963))
            att, ind = shared[k]
            att = dict(att, POSITION=b.add("f", "VEC3", 5126, [tuple(c * k_units for c in p["pos"][v]) for v in vs],
                                           34962, minmax=True))
            plates.append(({"attributes": att, "indices": ind}, p["tex"]))
        wings[suffix] = (plates, b.add("f", "MAT4", 5126, part_ibm), part_nodes)
    return b, out_prims, inv, nodes, out_open or None, out_bare or None, wings


def wings_open(prims, ship):
    """2.13.15: the ship as flown, its wings opened into an X (ship['wings']: each plate, with its hinge rods and gun,
    turned about a hinge along the ship at its arm, `turn` degrees up and down, mirrored about the ship's middle,
    model units), from its primitives as built; None for a ship without."""
    w = ship.get("wings")
    if not w:
        return None
    y0, out = ship["move"][1], []
    for p in prims:
        bones = p.get("bone")
        if not bones:
            out.append(p)
            continue
        pos = list(p["pos"])
        for group, deg, (hy, hz) in ((w["up"], w["turn"][0], w["hinge"][0]), (w["lo"], -w["turn"][1], w["hinge"][1])):
            for i, b in enumerate(bones):
                if b not in group:
                    continue
                x, y, z = pos[i]
                side = 1.0 if y >= y0 else -1.0
                a = math.radians(deg * side)
                cy = y0 + side * hy
                pos[i] = (x, cy + (y - cy) * math.cos(a) - (z - hz) * math.sin(a), hz + (y - cy) * math.sin(a) + (z - hz) * math.cos(a))
        out.append(dict(p, pos=pos))
    return out


def model_doc(ship, b, out_prims, inv, nodes, bin_name, picture_of):
    """A ship's .glb for one paint: no data of its own, its buffer the ship's .bin, its pictures that paint's (2.15.5:
    only the accessors and views it uses, as plates_doc)."""
    return plates_doc(ship, b, out_prims, inv, nodes, bin_name, picture_of, None)


def plates_doc(ship, b, plates, inv, nodes, bin_name, picture_of, name="wing"):
    """2.14.2: a wing part's plates for one paint (write_bin's wings), on the part's own two joints: only the
    accessors and views of the ship's buffer they use. 2.15.5: her wreck too (on the wreck's joints), and her model
    (name None)."""
    used = sorted({a for prim, _ in plates for a in list(prim["attributes"].values()) + [prim["indices"]]} | {inv})
    acc = {a: i for i, a in enumerate(used)}
    views = sorted({b.accessors[a]["bufferView"] for a in used})
    view = {v: i for i, v in enumerate(views)}
    images, materials, prims = [], [], []
    for prim, tex in plates:
        uri = "../textures/" + picture_of(tex)
        if uri not in [i["uri"] for i in images]:
            images.append({"uri": uri})
            materials.append({"name": f"ship_{ship['key']}_{tex}", "doubleSided": True,
                              "pbrMetallicRoughness": {"baseColorTexture": {"index": len(images) - 1},
                                                       "metallicFactor": 0, "roughnessFactor": 1}})
        prims.append({"attributes": {n: acc[a] for n, a in prim["attributes"].items()}, "indices": acc[prim["indices"]],
                      "material": [i["uri"] for i in images].index(uri)})
    joint_nodes = [dict(n) for n in nodes]
    label = f"ship_{ship['key']}" + (f"_{name}" if name else "")
    doc = {"asset": {"version": "2.0", "generator": "Model Swap Framework"}, "scene": 0,
           "scenes": [{"nodes": [0, len(joint_nodes)]}],
           "nodes": joint_nodes + [{"name": label, "mesh": 0, "skin": 0}],
           "meshes": [{"name": label, "primitives": prims}],
           "skins": [{"inverseBindMatrices": acc[inv], "joints": list(range(len(joint_nodes)))}],
           "samplers": [_SAMPLER], "textures": [{"source": i, "sampler": 0} for i in range(len(images))],
           "images": images, "materials": materials,
           "buffers": [{"uri": bin_name, "byteLength": len(b.data)}], "bufferViews": [b.views[v] for v in views],
           "accessors": [dict(b.accessors[a], bufferView=view[b.accessors[a]["bufferView"]]) for a in used]}
    return glb(doc)


def wing_parts(hull, scale, log, ship):
    """2.14.2: the Star Explorer's wing parts as the install has them (each one's units and skeleton), grouped by
    their units: [(suffix, the hull's units in the part's, skeleton)] and [(part, suffix, its scale, its joint 1's
    place)]; empty when one isn't there (the ship then parks with her wings in her hull, as before)."""
    try:
        classes = json.loads((hull.parent.parent / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]
        groups, parts = {}, []
        for part in WING_PARTS:
            part_glb = hull.parent / f"moby_{part}.glb"
            if not part_glb.is_file() or str(part) not in classes:
                raise ValueError(f"wing part {part} not in the install")
            part_scale = float(classes[str(part)]["scale"])
            sk = hull_skeleton(part_glb.read_bytes())
            if len(sk[0]) != 2:
                raise ValueError(f"wing part {part} has {len(sk[0])} joints, not 2")
            if part_scale not in groups:
                groups[part_scale] = (f"wing{len(groups) + 1}", float(scale) / part_scale, sk)
            parts.append((part, groups[part_scale][0], part_scale, sk[0][1].get("translation", [0.0, 0.0, 0.0])))
        return list(groups.values()), parts
    except (OSError, ValueError, KeyError, IndexError, struct.error) as e:
        log(f"{ship['name']}: her wings stay shut at the take-off ({e})")
        return [], []


WRECK_CLASS = 3512  # Tabora's wreck: the Star Explorer in pieces (45 joints), still in the game's colours
WRECK_JOINTS = {"body": 5, "left": 14, "right": 16, "canopy": 5}  # the wreck's hull and its wings; her canopy on its hull
CANOPY_POP = (-35.0, 10.0)  # degrees: her canopy sprung open about its hinge (front up), then twisted (one side up)


def _mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def _mat_inv(m):
    """A 4x4's inverse (Gauss-Jordan; the wreck's joints are affine, one squashed)."""
    a = [list(r) + [1.0 if i == j else 0.0 for j in range(4)] for i, r in enumerate(m)]
    for c in range(4):
        p = max(range(c, 4), key=lambda r: abs(a[r][c]))
        a[c], a[p] = a[p], a[c]
        d = a[c][c]
        a[c] = [x / d for x in a[c]]
        for r in range(4):
            if r != c and a[r][c]:
                f = a[r][c]
                a[r] = [x - f * y for x, y in zip(a[r], a[c])]
    return [r[4:] for r in a]


def _of_ibm(m):
    """A glTF matrix (16, by columns) as rows."""
    return [[m[c * 4 + r] for c in range(4)] for r in range(4)]


def _apply(m, v):
    return tuple(m[r][0] * v[0] + m[r][1] * v[1] + m[r][2] * v[2] + m[r][3] for r in range(3))


def _centre(points):
    return [(min(p[i] for p in points) + max(p[i] for p in points)) / 2 for i in range(3)]


def _size(points):
    return [max(p[i] for p in points) - min(p[i] for p in points) for i in range(3)]


def _glb_points(path, keep=None):
    """A model's first mesh's places, with each one's first joint: [(x, y, z, joint)]."""
    doc, binary = read_glb(path.read_bytes())
    out = []
    for prim in doc["meshes"][0]["primitives"]:
        pos = accessor(doc, binary, prim["attributes"]["POSITION"])
        joints = accessor(doc, binary, prim["attributes"]["JOINTS_0"]) if "JOINTS_0" in prim["attributes"] else None
        weights = accessor(doc, binary, prim["attributes"]["WEIGHTS_0"]) if "WEIGHTS_0" in prim["attributes"] else None
        for i, v in enumerate(pos):
            j = joints[i][max(range(4), key=lambda k: weights[i][k])] if joints and weights else 0
            if keep is None or keep(j):
                out.append((v[0], v[1], v[2], j))
    return out


def wreck_frame(hull, log):
    """2.15.5: Tabora's wreck as the install has it, for her own (user, 23 Dec: Fizzwidget lands on the ship and
    breaks it; she showed there as the Star Explorer's wreck). The wreck's hull (joint 5) and wings (14, 16) are the
    Star Explorer's own hull and wing part, each moved where it lies, squashed as the wreck is: in its joint's frame
    each is found by its box against the hull's (its canopy left out) and the wing part's. Returns the wreck's joint
    nodes and inverse binds and the matrix (rows) taking a point of her model (the hull's units) to the wreck's for
    her body and each side's wing plates; None when the install has no wreck or not this one."""
    try:
        path = next((lv / "mobys" / f"moby_{WRECK_CLASS}.glb" for lv in sorted(hull.parent.parent.parent.glob("level_*"))
                     if (lv / "mobys" / f"moby_{WRECK_CLASS}.glb").is_file()), None)
        if path is None:
            return None
        classes = json.loads((path.parent.parent / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]
        ws, hs = float(classes[str(WRECK_CLASS)]["scale"]), float(classes["3412"]["scale"])
        wing = path.parent / "moby_4308.glb"
        ws_wing = float(classes["4308"]["scale"])
        nodes, ibm = hull_skeleton(path.read_bytes())
        if len(nodes) != 45:
            raise ValueError(f"{len(nodes)} joints, not 45")
        rest = {"translation": [0, 0, 0], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]}
        nodes = [{k: (v if k == "children" else [round(x, 6) for x in v]) for k, v in n.items()
                  if k != "name" and not (k in rest and all(abs(x - y) < 1e-6 for x, y in zip(v, rest[k])))} for n in nodes]
        wreck = _glb_points(path)
        k = hs / ws  # the hull's units in the wreck's
        intact = {"body": [tuple(c * k for c in v[:3]) for v in _glb_points(path.parent / "moby_3412.glb", lambda j: j != 3)],
                  "left": [tuple(c * ws_wing / ws for c in v[:3]) for v in _glb_points(wing)]}
        intact["right"] = [(x, -y, z) for x, y, z in intact["left"]]
        frame = {}
        for part in ("body", "left", "right"):
            j = WRECK_JOINTS[part]
            to_local = _of_ibm(ibm[j])
            local = [_apply(to_local, v) for v in wreck if v[3] == j]
            a, b = _size(local), _size(intact[part])
            if not local or any(abs(a[i] - b[i]) > 0.12 * b[i] for i in (0, 2)):  # not the pieces this was made for
                raise ValueError(f"joint {j}'s piece is {a[0]:.2f} x {a[2]:.2f}, not {b[0]:.2f} x {b[2]:.2f}")
            ca, cb = _centre(local), _centre(intact[part])
            place = [[k, 0.0, 0.0, ca[0] - cb[0]], [0.0, k, 0.0, ca[1] - cb[1]], [0.0, 0.0, k, ca[2] - cb[2]],
                     [0.0, 0.0, 0.0, 1.0]]
            frame[part] = _mat_mul(_mat_inv(to_local), place)
        return nodes, ibm, frame
    except (OSError, ValueError, KeyError, IndexError, ZeroDivisionError, StopIteration, struct.error) as e:
        log(f"Ships: Tabora's wreck left as the Star Explorer's ({e})")
        return None


def wreck_prims(b, prims, out_prims, ship, wreck):
    """2.15.5: her model broken as the wreck (wreck_frame's): each triangle's piece by its bones (her wing plates,
    each side by her middle) or joint (her canopy, 3), the rest her body; her places and normals moved with their
    piece onto its wreck joint, in the ship's buffer `b`; her pictures' places, light slots and triangles shared with
    her model's primitives (write_bin's `out_prims`; each vertex is in one piece). Its primitives as write_bin's, the
    wreck's inverse binds and joint nodes."""
    nodes, ibm, frame = wreck
    w = ship.get("wings") or {}
    y0, plate = ship["move"][1], set(w.get("up", ())) | set(w.get("lo", ()))
    lid = [v for p in prims for i, v in enumerate(p["pos"]) if p["joint"][i] == 3]  # her canopy: sprung open on the hull,
    frame = dict(frame, canopy=frame["body"])                                      # hinged at its back's foot
    if lid:
        hx = min(v[0] for v in lid)
        hz = min(v[2] for v in lid if v[0] <= hx + 0.1 * (max(u[0] for u in lid) - hx))
        p, r = (math.radians(a) for a in CANOPY_POP)
        turn = _mat_mul([[math.cos(p), 0.0, math.sin(p), 0.0], [0.0, 1.0, 0.0, 0.0], [-math.sin(p), 0.0, math.cos(p), 0.0],
                         [0.0, 0.0, 0.0, 1.0]],
                        [[1.0, 0.0, 0.0, 0.0], [0.0, math.cos(r), -math.sin(r), 0.0], [0.0, math.sin(r), math.cos(r), 0.0],
                         [0.0, 0.0, 0.0, 1.0]])
        pop = _mat_mul(_mat_mul([[1.0, 0.0, 0.0, hx], [0.0, 1.0, 0.0, y0], [0.0, 0.0, 1.0, hz], [0.0, 0.0, 0.0, 1.0]], turn),
                       [[1.0, 0.0, 0.0, -hx], [0.0, 1.0, 0.0, -y0], [0.0, 0.0, 1.0, -hz], [0.0, 0.0, 0.0, 1.0]])
        frame["canopy"] = _mat_mul(frame["body"], pop)
    normal_of = {}
    for part, m in frame.items():  # normals: the inverse transposed
        inv = _mat_inv(m)
        normal_of[part] = [[inv[c][r] for c in range(3)] for r in range(3)]
    welded = welded_normals(prims)
    out, weights = [], None
    most = max((len(p["pos"]) for p in prims if p["idx"]), default=0)
    mine = iter(out_prims)
    for k, p in enumerate(prims):
        if not p["idx"]:
            continue
        model, tex = next(mine)
        piece = ["body"] * len(p["pos"])
        bones, idx = p.get("bone"), p["idx"]
        for t in range(0, len(idx) - 2, 3):
            tri = idx[t:t + 3]
            if bones and plate and all(bones[i] in plate for i in tri):
                side = "left" if all(p["pos"][i][1] >= y0 for i in tri) else "right"
            elif all(p["joint"][i] == 3 for i in tri):
                side = "canopy"
            else:
                continue
            for i in tri:
                piece[i] = side
        pos = [_apply(frame[piece[i]], v) for i, v in enumerate(p["pos"])]
        nrm = []
        for i, n in enumerate(welded[k]):
            q = normal_of[piece[i]]
            x, y, z = (q[r][0] * n[0] + q[r][1] * n[1] + q[r][2] * n[2] for r in range(3))
            ln = math.sqrt(x * x + y * y + z * z) or 1.0
            nrm.append((x / ln, y / ln, z / ln))
        if weights is None:  # one, every vertex on one joint: shared (so its view says its stride)
            weights = b.add("f", "VEC4", 5126, [(1.0, 0.0, 0.0, 0.0)] * most, 34962)
            b.views[b.accessors[weights]["bufferView"]]["byteStride"] = 16
        b.accessors.append(dict(b.accessors[weights], count=len(pos)))
        wk = len(b.accessors) - 1
        att = dict(model["attributes"], POSITION=b.add("f", "VEC3", 5126, pos, 34962, minmax=True),
                   NORMAL=b.add("f", "VEC3", 5126, nrm, 34962),
                   JOINTS_0=b.add("B", "VEC4", 5121, [(WRECK_JOINTS[s], 0, 0, 0) for s in piece], 34962),
                   WEIGHTS_0=wk)
        out.append(({"attributes": att, "indices": model["indices"]}, tex))
    return out, b.add("f", "MAT4", 5126, ibm), nodes


def wing_lines(ship, parts, groups):
    """2.14.2: swing|code|part|suffix|part scale|joint 1's place|upper hinge|lower hinge|up|down|mirror shift: the
    places in the part's units (thousandths): its joint 1 (x, y, z), each hinge's y and z (along x), and how far her
    middle's mirror lies from the part's (twice her middle's y), for MSF's take-off (aphelion.h)."""
    w, y0 = ship["wings"], ship["move"][1]
    (hu, zu), (hl, zl) = w["hinge"]
    k_of = {g[0]: g[1] for g in groups}
    out = []
    for part, suffix, part_scale, j1 in parts:
        k = k_of[suffix]
        v = list(j1) + [(y0 + hu) * k, zu * k, (y0 + hl) * k, zl * k]
        out.append(f"swing|{ship['code']}|{part}|{suffix}|{part_scale!r}|" + "|".join(str(round(x * 1000)) for x in v)
                   + f"|{w['turn'][0]}|{w['turn'][1]}|{round(2 * y0 * k * 1000)}")
    return out


def icon(prims, side=ICON_SIDE, sub=2):
    """The ship seen from above (nose up), filled, its canopy parted from the rest by a thin gap: 4-bit opacity,
    two texels a byte, the left one high."""
    n = side * sub
    xs = [v[0] for p in prims for v in p["pos"]]
    ys = [v[1] for p in prims for v in p["pos"]]
    span = max(max(xs) - min(xs), max(ys) - min(ys)) or 1.0
    cx, cy = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2
    k = (n - 6 * sub) / span
    body, canopy = bytearray(n * n), bytearray(n * n)
    for p in prims:
        pts = [(n / 2 - (v[1] - cy) * k, n / 2 - (v[0] - cx) * k) for v in p["pos"]]
        for t in range(0, len(p["idx"]) - 2, 3):
            i0, i1, i2 = p["idx"][t:t + 3]
            target = canopy if p["joint"][i0] == 3 and p["joint"][i1] == 3 and p["joint"][i2] == 3 else body
            (x0, y0), (x1, y1), (x2, y2) = pts[i0], pts[i1], pts[i2]
            d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            if abs(d) < 1e-9:
                continue
            for py in range(max(0, int(min(y0, y1, y2))), min(n - 1, int(max(y0, y1, y2))) + 1):
                for px in range(max(0, int(min(x0, x1, x2))), min(n - 1, int(max(x0, x1, x2))) + 1):
                    qx, qy = px + 0.5, py + 0.5
                    w0 = ((y1 - y2) * (qx - x2) + (x2 - x1) * (qy - y2)) / d
                    w1 = ((y2 - y0) * (qx - x2) + (x0 - x2) * (qy - y2)) / d
                    if w0 >= 0 and w1 >= 0 and w0 + w1 <= 1:
                        target[py * n + px] = 1
    r = 2 * sub  # the gap round the canopy
    gap = bytearray(n * n)
    for y in range(n):
        for x in range(n):
            if canopy[y * n + x]:
                continue
            if any(canopy[yy * n + xx] for yy in range(max(0, y - r), min(n, y + r + 1))
                   for xx in range(max(0, x - r), min(n, x + r + 1))):
                gap[y * n + x] = 1
    out = bytearray(side * side // 2)
    for y in range(side):
        for x in range(side):
            s = 0
            for yy in range(y * sub, y * sub + sub):
                for xx in range(x * sub, x * sub + sub):
                    i = yy * n + xx
                    s += 1 if (body[i] or canopy[i]) and not gap[i] else 0
            a = (s * 15 + sub * sub // 2) // (sub * sub)
            i = y * side + x
            out[i >> 1] |= a << (0 if i & 1 else 4)
    return bytes(out)


def thrust_lines(ship, scale):
    """The ship's engines for MSF's thrust tables (world units from the hull's origin, in thousandths):
    sthrust|code|g|x|y|z|size (the takeoff glow, at each exhaust's exit), f (the flight's flame trails: first the
    middle of all its engines, then each side's; their strength), p (the smoke puffs' point)."""
    eng = ship["engines"]
    out = []

    def line(kind, x, y, z, w):
        out.append(f"sthrust|{ship['code']}|{kind}|{round(x * scale * 1000)}|{round(y * scale * 1000)}|"
                   f"{round(z * scale * 1000)}|{round(w * 1000)}")
    for x, y, z, w in ship.get("glow", eng)[:7]:
        line("g", x, y, z, w)
    cx, cy, cz = (sum(e[k] for e in eng) / len(eng) for k in range(3))
    line("f", cx + 0.8, cy, cz, 1.0)  # a little inside the exits, as the Star Explorer's own
    for side in (-1, 1):
        es = [e for e in eng if (e[1] - cy) * side > 0.1]
        if es:
            line("f", sum(e[0] for e in es) / len(es) + 0.8, sum(e[1] for e in es) / len(es),
                 sum(e[2] for e in es) / len(es), 0.7)
    line("p", cx - 1.52, cy, cz - 1.91, 0.0)  # where the Star Explorer's puffs sit from its exhaust
    return out


# --- the paints' pictures (msf_decals) ---------------------------------------------------------------------

def _paint_prims(data):
    """The primitives of a Star Explorer glb that wear the paint's picture (moby_1300): [{pos, uv, idx}]."""
    doc, binary = read_glb(data)
    out = []
    for m in doc["meshes"]:
        for p in m["primitives"]:
            mat = doc["materials"][p["material"]]
            tex = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
            if tex is None or not doc["images"][doc["textures"][tex["index"]]["source"]].get("uri", "").endswith(
                    "moby_1300.png"):
                continue
            out.append(dict(pos=accessor(doc, binary, p["attributes"]["POSITION"]),
                            uv=accessor(doc, binary, p["attributes"]["TEXCOORD_0"]),
                            idx=accessor(doc, binary, p["indices"])))
    return out


def star_explorer(hull, scale, layout):
    """The Star Explorer as sold, its hull and default parts (each at its own size; the paired ones twice, one
    mirrored), as places on the paint's picture (md.StarExplorer)."""
    classes = json.loads((hull.parent.parent / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]
    tris, base = [], 0
    for c, paired in md.SE_DEFAULT:
        prims = _paint_prims((hull.parent / f"moby_{c}.glb").read_bytes())
        k = 1.0 if c == 3412 else float(classes[str(c)]["scale"]) / float(scale)
        for mirror in ((False, True) if paired else (False,)):
            tris += md.triangles(prims, scale=k, mirror=mirror, prim_base=base)
            base += len(prims)
    return md.StarExplorer(tris, layout)


def ship_places(ship, prims, pictures):
    """The ship's paintable places (md.Ship): its repainted pictures' texels on it, their roles (its canopy and
    yoke kept as they are) and its own panel detail."""
    wing, yc, drop = DECAL_FRAME.get(ship["code"], (None, 0.0, 0.0))
    pics, tris = {}, {}
    for t, pic in pictures.items():
        w, h = pic.w, pic.h
        tris[t] = md.triangles(prims, tex=t)
        pl = md.Places(tris[t], w, h)
        moving = [dict(pos=p["pos"], uv=p["uv"], tex=t,
                       idx=[v for k in range(0, len(p["idx"]) - 2, 3) if any(p["joint"][v] != 1 for v in p["idx"][k:k + 3])
                            for v in p["idx"][k:k + 3]]) for p in prims if p.get("tex") == t]
        mv = md.Places(md.triangles(moving), w, h)
        role = [chr(c) for c in pic.trole]  # 2.13.9: after _tidy
        for i in range(w * h):
            if pic.kind[i] == pic.KEEP or mv.cnt[i]:
                role[i] = "k"
        L = [lab_of(tuple(pic.img.palette[e]))[0] for e in pic.img.pixels]
        r = max(2, w // 128)
        sat = [0.0] * ((w + 1) * (h + 1))
        for y in range(h):
            run = 0.0
            for x in range(w):
                run += L[y * w + x]
                sat[(y + 1) * (w + 1) + x + 1] = sat[y * (w + 1) + x + 1] + run
        detail = [0.0] * (w * h)
        for y in range(h):
            y0, y1 = max(0, y - r), min(h, y + r + 1)
            for x in range(w):
                x0, x1 = max(0, x - r), min(w, x + r + 1)
                s = sat[y1 * (w + 1) + x1] - sat[y0 * (w + 1) + x1] - sat[y1 * (w + 1) + x0] + sat[y0 * (w + 1) + x0]
                detail[y * w + x] = L[y * w + x] - s / ((y1 - y0) * (x1 - x0))
        pics[t] = (pl, role, detail)
    out = md.Ship(pics, wing, yc, drop)
    out.tris = tris
    out.guard = {t: pic.guard for t, pic in pictures.items()}  # 2.13.9: the emblems, kept clear of pictures
    return out


def _part_ramps(grid, layout):
    parts = {1: {}, 2: {}, 3: {}}
    for c, part in zip(grid, layout):
        if part in parts:
            parts[part][c] = parts[part].get(c, 0) + 1
    return {key: ramp_of(parts[part])[0] if parts[part] else None
            for part, key in ((1, "body"), (2, "second"), (3, "accent"))}


def _under(pixels, hull, w, h):
    """The picture with its hull's texels taking the colours of the parts round them: what an all-over pattern is
    drawn over, so its edge meets those parts and never a sliver of the hull's own colours."""
    out = pixels[:]
    todo = [i for i in range(w * h) if not hull[i]]
    seen = bytearray(0 if hull[i] else 1 for i in range(w * h))
    while todo:
        nxt = []
        for i in todo:
            x = i % w
            for j in ((i - 1) if x else -1, (i + 1) if x < w - 1 else -1, i - w, i + w):
                if 0 <= j < w * h and not seen[j]:
                    seen[j] = 1
                    out[j] = out[i]
                    nxt.append(j)
        todo = nxt
    return out


LAYERS = Path(__file__).parent / "layers"
# 2.13.28: MSF's layers for pack paints are each drawn for one picture, so a paint takes them only when it is that
# picture: Up Your Arsenal's by their place in Import Looks' own Up Your Arsenal pack (keys "Up Your Arsenal#<slot>";
# a pack's are "<its .zip or .rar>#<slot>"), the Slim's Customs 18 - 30 pack's by the picture itself (Paint.digest).
# Anyone's own paint keeps its own pictures moved onto the ship, whatever it is called.
UYA_KEY = "Up Your Arsenal#"
PACK_LAYERS = {
    "f4407c2e80495bcb": "tabora-parallax", "c8868a1f7d79e2db": "dobbo-prototype", "8010f26ae56b730b": "barlow-bulwark",
    "a83298807ac2dc6e": "oltanis-warp", "99479ffe8d20b173": "feltzin-vanguard", "f64553a4f65b9ef8": "smolg-responder",
    "13ffee47c7899c79": "praetorian-guard", "950683c5d5c52b89": "yeedil-razor", "41e97ab13cb363f0": "quartu-carbon",
    "4c804d29e85dccb7": "joba-coastline", "fe84252e35072595": "batalia-armor", "d6333d8df39bcfe6": "hrugis-vector",
    "7b53db10f278732d": "pokitaru-popart"}


def slug(name):
    """A paint's name as its layers' files name it: lower case, words joined by '-' (Hooked On Onyx: hooked-on-onyx)."""
    return "-".join("".join(c if c.isalnum() else " " for c in name.lower()).split())


def layer_path(key, tag, t):
    """2.13.10: a paint drawn anew on the ship's own body (layers/<ship>_<tag>_<picture>.png: the paint, and how much
    of each texel it covers, at twice the ship's picture size), or None. Game paints by number (g10), the others by
    name (hrugis-vector)."""
    path = LAYERS / f"{key}_{tag}_{t}.png"
    return path if tag and path.is_file() else None


def _up2(plane, w, h):
    """A w x h plane at twice the size, bilinear: each new texel 3/4 its old one and 1/4 the next one out."""
    def row2(r):
        out = bytearray(2 * w)
        out[0::2] = bytes((3 * a + b + 2) >> 2 for a, b in zip(r, r[:1] + r[:-1]))
        out[1::2] = bytes((3 * a + b + 2) >> 2 for a, b in zip(r, r[1:] + r[-1:]))
        return out
    rows = [row2(plane[y * w:(y + 1) * w]) for y in range(h)]
    out, ww = bytearray(4 * w * h), 2 * w
    for y in range(h):
        a, up, dn = rows[y], rows[y - 1] if y else rows[y], rows[y + 1] if y + 1 < h else rows[y]
        out[2 * y * ww:(2 * y + 1) * ww] = bytes((3 * p + q + 2) >> 2 for p, q in zip(a, up))
        out[(2 * y + 1) * ww:(2 * y + 2) * ww] = bytes((3 * p + q + 2) >> 2 for p, q in zip(a, dn))
    return out


def layered(img, data):
    """The ship's own picture (img, its own colours) at twice its size with a paint's layer (an RGBA PNG) laid over
    it: the layer where it covers a texel wholly, the two mixed where it covers part (its edges)."""
    w, h = img.w, img.h
    lw, lh, depth, kind = struct.unpack(">IIBB", data[16:26])
    if (lw, lh, depth, kind) != (2 * w, 2 * h, 8, 6):
        raise ValueError("a layer not twice the picture's size, 8-bit RGBA")
    px = _unfilter(zlib.decompress(b"".join(body for k, body in mc._chunks(data) if k == b"IDAT")), lw, lh, 4)
    lay, cover = [bytes(px[k::4]) for k in range(3)], bytes(px[3::4])
    rgba = getattr(img, "rgba", None) or b"".join(bytes(img.palette[e]) + bytes([img.alpha[e]]) for e in img.pixels)
    planes = [_up2(rgba[k::4], w, h) for k in range(3)]
    alpha = _up2(rgba[3::4], w, h)
    for m in re.finditer(rb"\xff+", cover):
        s, e = m.span()
        for P, L in zip(planes, lay):
            P[s:e] = L[s:e]
    for m in re.finditer(rb"[\x01-\xfe]", cover):
        i, a = m.start(), cover[m.start()]
        for P, L in zip(planes, lay):
            P[i] = (P[i] * (255 - a) + L[i] * a + 127) // 255
    return mc.colour_png(lw, lh, planes, alpha)


def _chamfer(mask, w, h, far=255):
    """Each texel's distance (in texels, x3: the 3-4 chamfer) to the nearest set texel of mask, capped at far."""
    d = [0 if m else far for m in mask]
    for y in range(h):
        o = y * w
        for x in range(w):
            i = o + x
            v = d[i]
            if v:
                if x:
                    v = min(v, d[i - 1] + 3)
                if y:
                    v = min(v, d[i - w] + 3, d[i - w - 1] + 4 if x else far, d[i - w + 1] + 4 if x + 1 < w else far)
                d[i] = v
    for y in range(h - 1, -1, -1):
        o = y * w
        for x in range(w - 1, -1, -1):
            i = o + x
            v = d[i]
            if v:
                if x + 1 < w:
                    v = min(v, d[i + 1] + 3)
                if y + 1 < h:
                    v = min(v, d[i + w] + 3, d[i + w + 1] + 4 if x + 1 < w else far, d[i + w - 1] + 4 if x else far)
                d[i] = v
    return d


def bordered_glyphs(img, border=3):
    """2.13.10: the Aphelion's glyph decals at twice the size, edges kept crisp, each glyph with a thin black border
    (border texels at the picture's own size) and nothing round it; made from the user's own picture."""
    w, h = img.w, img.h
    rgba = getattr(img, "rgba", None) or b"".join(bytes(img.palette[e]) + bytes([img.alpha[e]]) for e in img.pixels)
    a = rgba[3::4]
    d = _chamfer([v >= 128 for v in a], w, h)
    ring = bytes(max(0, min(255, int((border + 0.5 - v / 3) * 255))) for v in d)
    sharp = bytes(max(0, min(255, (v - 128) * 3 + 128)) for v in range(256))
    a2, ring2 = _up2(a, w, h).translate(sharp), _up2(ring, w, h).translate(sharp)
    planes = [_up2(rgba[k::4], w, h) for k in range(3)]
    for P in planes:
        P[:] = bytes(c * v // 255 for c, v in zip(P, a2))  # black wherever the glyph isn't
    return mc.colour_png(2 * w, 2 * h, planes, bytes(max(p, q) for p, q in zip(a2, ring2)))


def drawn(pic, palette, alpha, bd, paint, hi, art=None, pixels=None):
    """A ship's picture in a paint with the paint's pictures on (bd: an md.Hi band; art: md.apply()'s), drawn as hi
    (md.Hi) big: its own colours enlarged smoothly, the paint's picture sampled at its full size over them, the
    unused border round each piece filled from its edge (pixels: the picture drawn under it, if not its own): a
    full-colour PNG."""
    w, h = pic.w, pic.h
    f = md.factor(w, h)
    under = pic.pixels if pixels is None else pixels
    planes = [bytearray(md.enlarge(_lut(under, [c[k] for c in palette]), w, h, f)) for k in range(3)]
    md.apply(*planes, bd, paint, art)
    planes = [md.padded(pl, hi.fill) for pl in planes]
    see = None
    if any(a < 255 for a in alpha):
        see = md.enlarge(_lut(pic.pixels, list(alpha)), w, h, f)
        see = md.padded(see, hi.fill)
    return mc.colour_png(w * f, h * f, planes, see)


def preview(port, tod, out):
    """3.9.2: the Aphelion in her own colours with her wings open, for the installer's page before any import (the
    import's own steps for her Original Colors, build()'s): out/mobys/aphelion_open.glb (its buffer ship_aphelion.bin
    beside it) and its pictures in out/textures. tod: find_tod's. Its path, or None without the hull."""
    hull = next((lv / "mobys" / "moby_3412.glb" for lv in sorted(port.parent.glob("level_*"))
                 if (lv / "mobys" / "moby_3412.glb").is_file()), None)
    if hull is None or not tod:
        return None
    try:
        scale = json.loads((hull.parent.parent / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]["3412"]["scale"]
    except (OSError, ValueError, KeyError):
        scale = 0.3333333432674408
    ship = next(s for s in SHIPS if s["key"] == "aphelion")
    prims, textures, _ = tod_ship(tod, ship)
    yoke_forward(prims, ship, float(scale))
    tv = tv_screen(prims, port, float(scale))
    if tv:
        textures["tv"] = tv
    b, out_prims, inv, nodes, out_open, _, _ = write_bin(prims, ship, hull_skeleton(hull.read_bytes()),
                                                         wings_open(prims, ship))
    (out / "mobys").mkdir(parents=True, exist_ok=True)
    (out / "textures").mkdir(exist_ok=True)
    bin_name = f"ship_{ship['key']}.bin"
    (out / "mobys" / bin_name).write_bytes(bytes(b.data))
    for t, img in textures.items():
        path = out / "textures" / f"ship_{ship['key']}_o_{t}.png"
        if t == "t4c1e0":
            path.write_bytes(bordered_glyphs(img))
        elif getattr(img, "rgba", None):
            path.write_bytes(mc.colour_png(img.w, img.h, [img.rgba[k::4] for k in range(3)], img.rgba[3::4]))
        else:
            Png(img).write(path, img.palette, img.alpha)
    path = out / "mobys" / "aphelion_open.glb"
    path.write_bytes(model_doc(ship, b, out_open or out_prims, inv, nodes, bin_name,
                               lambda t: f"ship_{ship['key']}_o_{t}.png"))
    return path


def build(port, out, cat, avoid, pool, msf_paints, tod_folder, log, silver=None, skip=(), names=None, own_layers=None,
          keys=None):
    """Every ship whose source is found: its files and catalogue lines (ship|code|key|price|name,
    sclass|code|paint|class|scale with paint g0-g17, m<n> or o (its own colours: then its icon colour too),
    sempty|class|stand-in, sthrust|...). silver: Showroom Silver's picture, paint 17's (the game's own 17 is never
    read); skip: the paints left out (g<n>, m<n>); names: each paint's name, for the progress lines; own_layers
    (2.13.27): the Aphelion paint jobs of Slim's Customs packs, paint key -> {picture: layer PNG}, laid over her own
    pictures in place of MSF's layers or the moved pictures (a paint of hers only, m<n> with no Star Explorer
    picture, is built from them alone); keys (2.13.28): each pack paint's catalogue key (m<n> -> "<pack>#<slot>"), for
    MSF's own layers (UYA_KEY). A paint built from MSF's layers gets slayer|code|paint|tag (the page's list of them).
    Returns how many."""
    own_layers = {k: v for k, v in (own_layers or {}).items() if k not in skip}
    hull = next((lv / "mobys" / "moby_3412.glb" for lv in sorted(port.parent.glob("level_*"))
                 if (lv / "mobys" / "moby_3412.glb").is_file()), None)
    if hull is None:
        log("Ships: the Star Explorer's hull wasn't found")
        return 0
    try:
        scale = json.loads((hull.parent.parent / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]["3412"]["scale"]
    except (OSError, ValueError, KeyError):
        scale = 0.3333333432674408
    skeleton = hull_skeleton(hull.read_bytes())
    hull_path, fire_of = hull, {}
    wreck = wreck_frame(hull, log)
    log("\nWorking, do not close this window...")
    game_pictures = port.parent / "level_24" / "textures"
    looks, paint_grids, paints, grids, layout = {}, {}, {}, None, None
    try:
        for v, name in enumerate(GAME_PAINTS):
            path = Path(silver) if v == 17 and silver else None if v == 17 else game_pictures / name
            if v < 3 or (path and path.is_file()):
                paints[f"g{v}"] = Paint(path.read_bytes())
                paint_grids[f"g{v}"] = paints[f"g{v}"].grid()
        grids = [paint_grids[f"g{v}"] for v in range(3)]
        layout = paint_layout(*grids)
        for pk in paint_grids:
            if pk not in skip:  # paints 0-2 read for the layout all the same
                looks[pk] = paint_look(paint_grids[pk], layout, grids[0])
        for n, path in msf_paints:
            if f"m{n}" in skip:
                continue
            try:
                paints[f"m{n}"] = Paint(Path(path).read_bytes())
                paint_grids[f"m{n}"] = paints[f"m{n}"].grid()
                looks[f"m{n}"] = paint_look(paint_grids[f"m{n}"], layout, grids[0])
            except (OSError, ValueError, KeyError, IndexError, zlib.error) as e:
                log(f"Ships: paint {n} unread ({e}); the ships wear the game's paint under it")
    except (OSError, ValueError, KeyError, IndexError, zlib.error) as e:
        log(f"Ships: the game's paints unread ({e}); the ships wear their own colours in every paint")
    for look in looks.values():
        look["stripe"] = None  # a paint's own stripes come across as its pictures
    se = None
    if looks and layout:
        try:
            se = star_explorer(hull, scale, layout)
        except (OSError, ValueError, KeyError, IndexError, struct.error) as e:
            log(f"Ships: the Star Explorer's parts unread ({e}) - the ships wear the paints without their pictures")
    decal_cache, tables, medians = {}, {}, {}

    def layer_tag(pk):
        """The name of MSF's layers drawn for this paint (UYA_KEY, PACK_LAYERS), or None."""
        if pk.startswith("g"):
            return pk
        if (keys or {}).get(pk, "").startswith(UYA_KEY):
            return slug((names or {}).get(pk, ""))
        return PACK_LAYERS.get(paints[pk].digest()) if pk in paints else None

    def tables_of(var):
        """The Star Explorer's maps for an all-over pattern: shared by the Slim's Customs paints ("m"), a game
        paint's own (its stripes left out)."""
        if var not in tables:
            tables[var] = se.map.filled(md.usable(se, paint_grids.get(var), var != "m"))
        return tables[var]

    def paint_of(pk):
        """The paint's picture its pictures are sampled from, without the Star Explorer's panel lines (a game
        paint's all-over pattern: a 3 x 3 median; its pictures: unseamed(), sharpened())."""
        if pk.startswith("m"):
            return paints[pk]
        if pk not in medians:
            medians[pk] = paints[pk].median3() if pk in md.COAT else paints[pk].unseamed(paints["g0"]).sharpened()
        return medians[pk]

    def pictures_of(pk, generic):
        """The paint's pictures (md.Decal) and their texels (md.apply()'s art), or "coat" for an all-over pattern."""
        key = (pk, generic)
        if key not in decal_cache:
            if pk in md.COAT or pk.startswith("m"):
                decal_cache[key] = "coat"
            else:
                grid = paint_of(pk).grid()  # 2.13.9: the Star Explorer's seams out (they cut holes in the pictures)
                ramps = _part_ramps(grid, layout)
                art = md.artwork(grid, layout, grids[0], ramps)
                pcs = md.pieces(art, se.pl.isl, md.CUT.get(pk, ()), None if generic else md.ONLY.get(pk), grid,
                                grids[0])
                mask = bytearray(md.GRID * md.GRID)
                for piece in pcs:
                    for i in piece:
                        if layout[i] in (1, 2, 3):  # its painted texels: not the grey metal round it
                            mask[i] = 255
                decal_cache[key] = ([md.Decal(g, se.fr) for g in md.pictures(se, pcs)],
                                    md.paint_alpha(grid, layout, grids[0], ramps, mask))
        return decal_cache[key]
    tod = find_tod(tod_folder)
    if not tod and TOD_HELP:
        log("Ships: " + TOD_HELP + " - the Aphelion is left out")
    elif not tod and tod_folder:
        log("Ships: no Tools of Destruction files in your folder (its PS3_GAME folder, a decrypted .iso, or the game "
            "installed in RPCS3) - the Aphelion is left out")
    made, icons = 0, []
    fire = fire_picture((game_pictures / GAME_PAINTS[0]).read_bytes()) if (game_pictures / GAME_PAINTS[0]).is_file() else None
    for ship in SHIPS:
        try:
            if not tod:
                continue
            prims, textures, recolour = tod_ship(tod, ship)
            pictures = {t: ShipPicture(textures[t], ship["rules"], uv_islands(prims, t, textures[t].w, textures[t].h))
                        for t in sorted(recolour)}
            if fire:
                fire_of[ship["key"]] = []
                fire_discs(prims, ship, fire_of[ship["key"]])
                textures["fire"] = fire
            yoke_forward(prims, ship, float(scale))
            tv = tv_screen(prims, port, float(scale))
            if tv:
                textures["tv"] = tv
        except (OSError, ValueError, KeyError, IndexError, struct.error, zlib.error) as e:
            log(f"{ship['name']}: not made ({e})")
            continue
        places, his, bands, hull, open_, detail, under = None, {}, {}, {}, {}, {}, {}
        if se and pictures:
            try:
                places = ship_places(ship, prims, pictures)
                for t, pic in pictures.items():  # the unused border round each piece takes its edge's colours
                    pl, role, det = places.pics[t]
                    pm = list(range(pic.w * pic.h))
                    for i, j in md.pad_map(pl.cnt, pic.w, pic.h, 8):
                        pm[i] = j
                    pic.pixels = array("H", (pic.pixels[j] for j in pm))
                    hm = bytes(1 if role[j] == "b" else 0 for j in pm)
                    hull[t] = md.edge_field(hm, pic.w, pic.h)
                    under[t] = _under(pic.pixels, hm, pic.w, pic.h)
                    shut = _closed(bytes(1 if r in "bsa" else 0 for r in role), pic.w, pic.h, max(1, pic.w // 256))
                    open_[t] = bytes(255 if shut[j] else 0 for j in pm)  # a seam across a picture is under it
                    detail[t] = bytes(min(255, max(0, 128 + round(0.6 * det[j])))  # lightness to red, green, blue
                                      for j in pm)
            except (ValueError, KeyError, IndexError, ZeroDivisionError) as e:
                log(f"{ship['name']}: the paints' pictures left off ({e})")
                places = None
        split = wing_split(prims, ship)
        groups, wparts = wing_parts(hull_path, scale, log, ship) if split else ([], [])
        b, out_prims, inv, nodes, out_open, out_bare, wings = write_bin(prims, ship, skeleton, wings_open(prims, ship),
                                                                        split if groups else None, groups)
        out_wreck, wreck_inv, wreck_nodes = wreck_prims(b, prims, out_prims, ship, wreck) if wreck else (None, None, None)
        bin_name = f"ship_{ship['key']}.bin"
        (out / "mobys" / bin_name).write_bytes(bytes(b.data))
        cat.files.append("mobys/" + bin_name)
        own_pngs = {t: Png(img) for t, img in textures.items() if not getattr(img, "rgba", None)}
        paint_pngs = {t: Png(pic) for t, pic in pictures.items()}
        icon_colour = next(iter(pictures.values())).body_colour() if pictures else 0x808080
        for pk in ["o"] + list(looks) + [k for k in own_layers if k not in looks]:
            name = "Original Colors" if pk == "o" else (names or {}).get(pk, pk)
            log(f"Building: {name}")
            try:
                c = cat.cls(f"ship.{ship['key']}.{pk}", avoid, pool)
            except StopIteration:
                log("no free class left for the ships")
                return made
            look, over, var, art, hits = looks.get(pk), {}, None, None, {}
            tag = layer_tag(pk) if pk != "o" else None
            lays = {t: layer_path(ship["key"], tag, t) for t in pictures} if tag else {}
            if pk in own_layers and ship["key"] == "aphelion":  # 2.13.27: a pack's own (layer bytes)
                lays, tag = {t: own_layers[pk].get(t) for t in pictures}, None
            if places and pk in looks and not (lays and all(lays.values())):
                try:
                    ps = pictures_of(pk, pk == "g5")
                    if ps == "coat":
                        var = "m" if pk.startswith("m") else pk
                    else:
                        over, hits = md.stamp(ps[0], se, places)
                        art = ps[1]
                except (ValueError, KeyError, IndexError, ZeroDivisionError) as e:
                    log(f"{ship['name']}: paint {pk}'s pictures left off ({e})")
            for t, img in textures.items():
                if pk != "o" and t in pictures:
                    path = out / "textures" / f"ship_{ship['key']}_{pk}_{t}.png"
                    done = False
                    if lays.get(t):  # 2.13.10: the paint drawn anew on the ship's own body
                        try:
                            lay = lays[t] if isinstance(lays[t], (bytes, bytearray)) else lays[t].read_bytes()
                            path.write_bytes(layered(img, lay))
                            done = True
                        except (OSError, ValueError, zlib.error, struct.error) as e:
                            log(f"{ship['name']}: paint {pk}'s layer for {t} unread ({e})")
                    if done:
                        pass
                    elif pk not in looks:  # a paint of a pack's for her only, this picture without a layer: her own
                        if getattr(img, "rgba", None):
                            path.write_bytes(mc.colour_png(img.w, img.h, [img.rgba[k::4] for k in range(3)], img.rgba[3::4]))
                        else:
                            own_pngs[t].write(path, img.palette, img.alpha)
                    elif var or hits.get(t):
                        pic = pictures[t]
                        if t not in his:  # drawn big from its own triangles
                            his[t] = md.Hi(places.tris[t], pic.w, pic.h, md.factor(pic.w, pic.h))
                        bd = bands.get((var, t))
                        if bd is None and var:
                            bd = his[t].coat_band(se.map, tables_of(var), places.fr, hull[t], detail[t])
                            if var == "m":  # the same for every Slim's Customs paint
                                bands[(var, t)] = bd
                        elif bd is None:
                            bd = his[t].decal_band(over, hits[t], open_[t], detail[t])
                        path.write_bytes(drawn(pic, pic.palette(look), pic.alpha(), bd, paint_of(pk), his[t], art,
                                               under[t] if var else None))
                    else:
                        paint_pngs[t].write(path, pictures[t].palette(look), pictures[t].alpha())
                elif pk == "o" and ship["key"] == "aphelion" and t == "t4c1e0":  # 2.13.10: the glyphs, bordered
                    (out / "textures" / f"ship_{ship['key']}_o_{t}.png").write_bytes(bordered_glyphs(img))
                elif pk == "o" and getattr(img, "rgba", None):
                    (out / "textures" / f"ship_{ship['key']}_o_{t}.png").write_bytes(
                        mc.colour_png(img.w, img.h, [img.rgba[k::4] for k in range(3)], img.rgba[3::4]))
                elif pk == "o":
                    own_pngs[t].write(out / "textures" / f"ship_{ship['key']}_o_{t}.png", img.palette, img.alpha)
                else:
                    continue  # the same in every paint: written once, with its own colours
                cat.files.append(f"textures/ship_{ship['key']}_{pk}_{t}.png")
            picture_of = lambda t, pk=pk: f"ship_{ship['key']}_{pk if t in pictures else 'o'}_{t}.png"
            (out / "mobys" / f"moby_{c}.glb").write_bytes(model_doc(ship, b, out_prims, inv, nodes, bin_name, picture_of))
            cat.files.append(f"mobys/moby_{c}.glb")
            if out_open:  # 2.13.15: as flown (the flights' and space combat's levels), its wings open
                (out / "mobys" / f"moby_{c}_open.glb").write_bytes(model_doc(ship, b, out_open, inv, nodes, bin_name, picture_of))
                cat.files.append(f"mobys/moby_{c}_open.glb")
            if out_bare and wings:  # 2.14.2: parked, her wings on the wing parts (opened at the take-off)
                (out / "mobys" / f"moby_{c}_bare.glb").write_bytes(model_doc(ship, b, out_bare, inv, nodes, bin_name, picture_of))
                cat.files.append(f"mobys/moby_{c}_bare.glb")
                for suffix, (plates, pinv, pnodes) in wings.items():
                    (out / "mobys" / f"moby_{c}_{suffix}.glb").write_bytes(
                        plates_doc(ship, b, plates, pinv, pnodes, bin_name, picture_of))
                    cat.files.append(f"mobys/moby_{c}_{suffix}.glb")
            if out_wreck:  # 2.15.5: Tabora's wreck, her own
                (out / "mobys" / f"moby_{c}_wreck.glb").write_bytes(
                    plates_doc(ship, b, out_wreck, wreck_inv, wreck_nodes, bin_name, picture_of, "wreck"))
                cat.files.append(f"mobys/moby_{c}_wreck.glb")
            cat.lines.append(f"sclass|{ship['code']}|{pk}|{c}|{float(scale)!r}"
                             + (f"|{icon_colour:06x}" if pk == "o" else ""))
            if tag and lays and all(lays.values()):
                cat.lines.append(f"slayer|{ship['code']}|{pk}|{tag}")
            log(f"Built: {name}")
        cat.lines.append(f"ship|{ship['code']}|{ship['key']}|{PRICE}|{ship['name']}")
        cat.lines += thrust_lines(ship, float(scale))
        if out_bare and wings:
            cat.lines += wing_lines(ship, wparts, groups)
        icons.append(bytes([ship["code"]]) + icon([p for p in prims if p.get("tex") != "tv"]))
        made += 1
        log(f"Ship: {ship['name']} ({len(looks) + 1 + sum(k not in looks for k in own_layers)} paints)")
    if made:
        empty = empty_glb()
        key, fire_prims = next(((k, v) for k, v in fire_of.items() if v), (None, None))
        try:
            classes = json.loads((hull_path.parent.parent / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]
        except (OSError, ValueError, KeyError):
            classes = {}
        for part in PARTS:
            try:
                c = cat.cls(f"ship.none.{part}", avoid, pool)
            except StopIteration:
                log("no free class left for the ships")
                return made
            model, scale_word = empty, ""
            part_glb = hull_path.parent / f"moby_{part}.glb"
            if part in THRUSTERS and fire_prims and part_glb.is_file() and str(part) in classes:
                try:  # the thrusters: the ship's own fire, faded by the game as the Star Explorer's is
                    part_scale = float(classes[str(part)]["scale"])
                    model = thruster_fire_glb(fire_prims if part == TRIPLE_PART else middle_fire(fire_prims), float(scale),
                                              part_glb.read_bytes(), part_scale, f"ship_{key}_o_fire.png")
                    scale_word = f"|{part_scale!r}"
                except (OSError, ValueError, KeyError, IndexError) as e:
                    log(f"Ships: the thruster fire left off ({e})")
                    model, scale_word = empty, ""
            (out / "mobys" / f"moby_{c}.glb").write_bytes(model)
            cat.files.append(f"mobys/moby_{c}.glb")
            cat.lines.append(f"sempty|{part}|{c}{scale_word}")
        (out / "ship_icons.bin").write_bytes(b"MSFI" + bytes([len(icons), ICON_SIDE]) + b"".join(icons))
        cat.files.append("ship_icons.bin")
    return made
