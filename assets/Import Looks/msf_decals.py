"""Model Swap Framework: the Star Explorer's paint pictures on the other ships (Import Looks, used by msf_ships).

A game paint is a coat (each part's colours over the Star Explorer's shading) with pictures on it: moons, flowers,
dots, flames. The ships get the coat as designed (msf_ships) and the pictures moved whole, from where they sit on
the Star Explorer to the same place on each ship:

- Places: every texel of a picture as a place on its model (where it is, which way it faces, how big it is), found by
  drawing the model's triangles into the picture (up to two places a texel: one picture often serves both sides).
- Maps: each model has a hull map (along: 0 tail .. 1 nose; round: the angle about its long axis, 0 left side, 90
  top, -90 belly) and a wing map (along the chord, out along the span). Places with the same map coordinates on two
  models are the same place on them ("slot to slot").
- Pictures: the texels a paint changes over the plain coat (more than dE 30 from the coat its part would have there),
  in pieces (joined blobs, cut where the Star Explorer's panels meet, their insides filled), pieces near each other
  on the Star Explorer kept together as one picture, laid flat in its own place's (along, round) plane.
- Each picture goes to the same map place on the ship, upright, at the ship's size; tried at nearby places and
  smaller sizes until all of it lands on paintable texels without covering another; mirrored onto the other side.
- All-over patterns (camo, spots, grime, stripes, and every Slim's Customs paint) are copied as a coat instead: each
  hull texel of the ship takes the place on the paint's picture at the same map place on the Star Explorer (read
  from the Star Explorer's own triangle there; where it has no paint, its painted surface mirrored across the
  edge).
- Either way the ship's picture is drawn OUT big from its own triangles, each texel of that size with its own place
  on the model and on the paint's picture: its own art enlarged smoothly, the paint's picture read at its full size,
  a picture's edge where its colours leave the coat, the ship's panel lines showing through; the unused border round
  every piece filled from its edge (so no other colours creep in at a seam), and written in full colour.

Hand-set, from the player's notes: Supernova's mouth and eye stay on the Star Explorer; Drek's Black Heart is black
with only its two red streaks (its Aphelion as 2.9.2 made it). Plain Python only (no libraries), as the rest of Import Looks: whole pictures are summed
as big numbers where texel by texel would be slow."""

import math

GRID = 256
COAT = {"g6", "g7", "g12", "g14"}   # Space Storm, Lunar Eclipse, Silent Strike, Lombax Orange: all-over patterns
CUT = {"g9": [(70, 92, 130, 190)]}  # rows, columns of pictures kept to the Star Explorer: Supernova's mouth and eye
ONLY = {"g5": (76, 84, 126, 162)}   # Drek's Black Heart: only its two red streaks on the nose's sides
SE_WING = 5.75                      # the Star Explorer's wings start this far out (its model's units)
SE_DEFAULT = ((3412, 0), (4308, 1), (4311, 0), (4314, 1), (4318, 1), (4325, 1))  # as sold: (class, paired)


# --- vectors -----------------------------------------------------------------------------------------------

def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _unit(a):
    n = math.sqrt(_dot(a, a))
    return (a[0] / n, a[1] / n, a[2] / n) if n > 1e-12 else (0.0, 0.0, 0.0)


def _median(v):
    s = sorted(v)
    return s[len(s) // 2] if s else 0.0


def _pct(s, p):  # s sorted
    return s[min(len(s) - 1, max(0, int(round(p / 100.0 * (len(s) - 1)))))] if s else 0.0


# --- places: a picture's texels on its model ---------------------------------------------------------------

class Places:
    """A picture's texels as places on a model: for texel i (row-major), up to two places (instance s: 2i + s) with
    a position, a normal, its area and half its diagonal (model units); the UV island it lies in."""

    def __init__(self, tris, w, h):
        """tris: [(pa, pb, pc, ua, ub, uc, prim)]: corner positions and UVs (glTF: v down) and a prim id."""
        n = w * h
        self.w, self.h = w, h
        self.cnt = bytearray(n)
        self.isl = [-1] * n
        self.P, self.N = [None] * (2 * n), [None] * (2 * n)
        self.A, self.E = [0.0] * (2 * n), [0.0] * (2 * n)
        parent = list(range(len(tris)))

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        edges = {}
        for k, t in enumerate(tris):
            keys = [(round(u[0], 4), round(u[1], 4)) for u in t[3:6]]
            for a, b in ((0, 1), (1, 2), (2, 0)):
                e = (t[6],) + tuple(sorted((keys[a], keys[b])))
                if e in edges:
                    parent[find(k)] = find(edges[e])
                else:
                    edges[e] = k
        for k, (a, b, c, ua, ub, uc, _) in enumerate(tris):
            nrm = _cross(_sub(b, a), _sub(c, a))
            if _dot(nrm, nrm) < 1e-24:
                continue
            nrm = _unit(nrm)
            q = [[ua[0] * w, ua[1] * h], [ub[0] * w, ub[1] * h], [uc[0] * w, uc[1] * h]]
            for ax, size in ((0, w), (1, h)):  # whole tiles off
                off = math.floor(min(p[ax] for p in q) / size) * size
                for p in q:
                    p[ax] -= off
            d = (q[1][1] - q[2][1]) * (q[0][0] - q[2][0]) + (q[2][0] - q[1][0]) * (q[0][1] - q[2][1])
            if abs(d) < 1e-9:
                continue
            # J: texel offset -> model offset, [b-a, c-a] = J [qb-qa, qc-qa]
            q1x, q1y, q2x, q2y = q[1][0] - q[0][0], q[1][1] - q[0][1], q[2][0] - q[0][0], q[2][1] - q[0][1]
            det = q1x * q2y - q2x * q1y
            if abs(det) < 1e-12:
                continue
            e1, e2 = _sub(b, a), _sub(c, a)
            j0 = tuple((e1[i] * q2y - e2[i] * q1y) / det for i in range(3))  # d/dx
            j1 = tuple((e2[i] * q1x - e1[i] * q2x) / det for i in range(3))  # d/dy
            area = math.sqrt(_dot(_cross(j0, j1), _cross(j0, j1)))
            half = 0.55 * math.sqrt(_dot(j0, j0) + _dot(j1, j1))
            x0, x1 = max(0, int(math.floor(min(p[0] for p in q)))), min(w - 1, int(math.ceil(max(p[0] for p in q))))
            y0, y1 = max(0, int(math.floor(min(p[1] for p in q)))), min(h - 1, int(math.ceil(max(p[1] for p in q))))
            isl = find(k)
            for y in range(y0, y1 + 1):
                gy = y + 0.5
                for x in range(x0, x1 + 1):
                    gx = x + 0.5
                    w0 = ((q[1][1] - q[2][1]) * (gx - q[2][0]) + (q[2][0] - q[1][0]) * (gy - q[2][1])) / d
                    w1 = ((q[2][1] - q[0][1]) * (gx - q[2][0]) + (q[0][0] - q[2][0]) * (gy - q[2][1])) / d
                    w2 = 1 - w0 - w1
                    if w0 < -0.03 or w1 < -0.03 or w2 < -0.03:
                        continue
                    i = y * w + x
                    s = self.cnt[i]
                    if s >= 2:
                        continue
                    pos = (w0 * a[0] + w1 * b[0] + w2 * c[0], w0 * a[1] + w1 * b[1] + w2 * c[1],
                           w0 * a[2] + w1 * b[2] + w2 * c[2])
                    if s == 1:
                        p0 = self.P[2 * i]
                        if abs(p0[0] - pos[0]) + abs(p0[1] - pos[1]) + abs(p0[2] - pos[2]) < 0.08:
                            continue
                    self.P[2 * i + s], self.N[2 * i + s] = pos, nrm
                    self.A[2 * i + s], self.E[2 * i + s] = area, half
                    if s == 0:
                        self.isl[i] = isl
                    self.cnt[i] = s + 1


def triangles(prims, tex=None, move=(0.0, 0.0, 0.0), mirror=False, scale=1.0, prim_base=0):
    """[(pa, pb, pc, ua, ub, uc, prim)] of msf_ships prims (those on picture `tex`, or all)."""
    out = []
    for pi, p in enumerate(prims):
        if tex is not None and p.get("tex") != tex:
            continue
        pos = [(x * scale + move[0], (-y if mirror else y) * scale + move[1], z * scale + move[2]) for x, y, z in p["pos"]]
        uv, idx = p["uv"], p["idx"]
        for t in range(0, len(idx) - 2, 3):
            a, b, c = idx[t], idx[t + 1], idx[t + 2]
            if mirror:
                a, c = c, a
            out.append((pos[a], pos[b], pos[c], uv[a], uv[b], uv[c], prim_base + pi))
    return out


# --- maps --------------------------------------------------------------------------------------------------

class Frame:
    """A model's hull map and wing map, from places on its painted surface."""

    def __init__(self, pts, wing_from, yc):
        self.yc, self.wing_from = yc, wing_from
        hull = [p for p in pts if wing_from is None or abs(p[1] - yc) <= wing_from]
        xs = sorted(p[0] for p in hull)
        self.x0, self.x1 = _pct(xs, 1), _pct(xs, 99)
        self.length = max(self.x1 - self.x0, 1e-6)
        bins = [[] for _ in range(12)]
        for p in hull:
            k = int((p[0] - self.x0) / self.length * 12)
            if 0 <= k < 12:
                bins[k].append(p[2])
        self.zx, self.zz = [], []
        for k, b in enumerate(bins):
            if len(b) > 5:
                self.zx.append(self.x0 + (k + 0.5) * self.length / 12)
                self.zz.append(_median(b))
        self.radius = _median([math.hypot(p[1] - yc, p[2] - self.zc(p[0])) for p in hull]) or 1.0
        wing = [p for p in pts if wing_from is not None and abs(p[1] - yc) > wing_from]
        self.wx0 = None
        if len(wing) > 20:
            wx = sorted(p[0] for p in wing)
            sp = sorted(abs(p[1] - yc) for p in wing)
            self.wx0, self.wx1 = _pct(wx, 2), _pct(wx, 98)
            self.ws0, self.ws1 = wing_from, _pct(sp, 98)

    def zc(self, x):
        zx, zz = self.zx, self.zz
        if not zx:
            return 0.0
        if x <= zx[0]:
            return zz[0]
        for k in range(1, len(zx)):
            if x <= zx[k]:
                f = (x - zx[k - 1]) / (zx[k] - zx[k - 1])
                return zz[k - 1] + f * (zz[k] - zz[k - 1])
        return zz[-1]

    def coords(self, p, n):
        """(region: 0 hull, 1 wing top, 2 wing bottom; a; b): hull a along, b the angle; wing a along the chord, b out
        along the span (+ left, - right)."""
        if self.wing_from is not None and self.wx0 is not None and abs(p[1] - self.yc) > self.wing_from:
            return self.coords_as(1 if n[2] >= 0 else 2, p)
        return self.coords_as(0, p)

    def coords_as(self, reg, p):
        """coords() in the region given."""
        if reg:
            span = (abs(p[1] - self.yc) - self.ws0) / max(self.ws1 - self.ws0, 1e-6)
            return reg, (p[0] - self.wx0) / max(self.wx1 - self.wx0, 1e-6), span if p[1] >= self.yc else -span
        return 0, (p[0] - self.x0) / self.length, math.degrees(math.atan2(p[2] - self.zc(p[0]), p[1] - self.yc))

    def axes(self, p, n, reg):
        """The place's forward and across directions in its tangent plane (across: round the hull, out a wing)."""
        f = _unit((1.0 - n[0] * n[0], -n[0] * n[1], -n[0] * n[2]))
        if reg == 0:
            return f, _cross(f, n)
        o = (0.0, 1.0 if p[1] >= self.yc else -1.0, 0.0)
        o = _sub(o, tuple(n[i] * _dot(o, n) for i in range(3)))
        o = _sub(o, tuple(f[i] * _dot(o, f) for i in range(3)))
        return f, _unit(o)

    def feature(self, reg, a, b):
        if reg == 0:
            t = math.radians(b)
            return (a * self.length, self.radius * math.cos(t), self.radius * math.sin(t))
        return (a * (self.wx1 - self.wx0), b * (self.ws1 - self.ws0), 0.0)


class _Grid:
    """Points bucketed in cubes, for the ones near a point."""

    def __init__(self, cell):
        self.cell, self.cells = cell, {}

    def add(self, p, v):
        k = (int(math.floor(p[0] / self.cell)), int(math.floor(p[1] / self.cell)), int(math.floor(p[2] / self.cell)))
        self.cells.setdefault(k, []).append(v)

    def near(self, p, r):
        c = self.cell
        out = []
        for i in range(int(math.floor((p[0] - r) / c)), int(math.floor((p[0] + r) / c)) + 1):
            for j in range(int(math.floor((p[1] - r) / c)), int(math.floor((p[1] + r) / c)) + 1):
                for k in range(int(math.floor((p[2] - r) / c)), int(math.floor((p[2] + r) / c)) + 1):
                    v = self.cells.get((i, j, k))
                    if v:
                        out += v
        return out


# --- the Star Explorer: its places and each paint's pictures ----------------------------------------------

class StarExplorer:
    """The Star Explorer as sold (its hull and default parts, paired ones mirrored) on the paint's picture."""

    def __init__(self, tris, layout):
        self.pl = pl = Places(tris, GRID, GRID)
        self.layout = layout
        pts = [pl.P[2 * i] for i in range(GRID * GRID) if pl.cnt[i] and layout[i] in (1, 2, 3)]
        self.fr = Frame(pts, SE_WING, 0.0)
        self.map = SeMap(tris, self.fr)


SEAM = 0.02  # places on a picture (0-1) further apart than this lie across a seam: never blended


class SeMap:
    """The Star Explorer's surface on its maps: for each region (0 hull, 1 wing top, 2 wing bottom) a table over the
    map, each cell the place (u, v: 0-1) on the paint's picture there; the outermost surface where several lie."""
    SIZE = ((512, 512), (256, 256), (256, 256))  # cells along a, along b
    SPAN = ((-0.02, 1.02, -180.0, 180.0), (-0.05, 1.05, -1.1, 1.1), (-0.05, 1.05, -1.1, 1.1))

    def __init__(self, tris, fr):
        self.u, self.v = [], []
        self.tri = [[], [], []]  # by region: corners on the map (cells), their depth and place on the picture
        self.index = [{}, {}, {}]  # by region: cell -> the triangles over it
        depth = []
        for na, nb in self.SIZE:
            self.u.append([None] * (na * nb))
            self.v.append([None] * (na * nb))
            depth.append([-1e30] * (na * nb))
        for pa, pb, pc, ua, ub, uc, _ in tris:
            nrm = _cross(_sub(pb, pa), _sub(pc, pa))
            if _dot(nrm, nrm) < 1e-24:
                continue
            nrm = _unit(nrm)
            mid = tuple((pa[k] + pb[k] + pc[k]) / 3 for k in range(3))
            reg, _, bm = fr.coords(mid, nrm)
            ab, dep = [], []
            for p in (pa, pb, pc):
                _, a, b = fr.coords_as(reg, p)
                if reg == 0:
                    r = math.hypot(p[1] - fr.yc, p[2] - fr.zc(p[0]))
                    if r < 0.05 * fr.radius:  # on the axis (the nose's tip): no angle of its own
                        b = bm
                    dep.append(r)
                else:
                    dep.append(p[2] if reg == 1 else -p[2])
                ab.append([a, b])
            if reg == 0 and max(q[1] for q in ab) - min(q[1] for q in ab) > 180:
                for q in ab:
                    q[1] += 360 if q[1] < 0 else 0
            uv = [[ua[0], ua[1]], [ub[0], ub[1]], [uc[0], uc[1]]]
            for ax in (0, 1):  # whole tiles off
                off = math.floor(min(q[ax] for q in uv))
                for q in uv:
                    q[ax] -= off
            na, nb = self.SIZE[reg]
            a0, a1, b0, b1 = self.SPAN[reg]
            X = [(q[0] - a0) / (a1 - a0) * na - 0.5 for q in ab]
            Y = [(q[1] - b0) / (b1 - b0) * nb - 0.5 for q in ab]
            d = (Y[1] - Y[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Y[0] - Y[2])
            if abs(d) < 1e-12:
                continue
            U, V, D = self.u[reg], self.v[reg], depth[reg]
            t = len(self.tri[reg])
            self.tri[reg].append((X[0], Y[0], X[1], Y[1], X[2], Y[2], dep[0], dep[1], dep[2], uv[0][0], uv[0][1],
                                  uv[1][0], uv[1][1], uv[2][0], uv[2][1], d))
            idx = self.index[reg]
            for y in range(math.floor(min(Y)) - 1, math.ceil(max(Y)) + 2):
                yy = y % nb if reg == 0 else y
                if 0 <= yy < nb:
                    for x in range(max(0, math.floor(min(X)) - 1), min(na - 1, math.ceil(max(X)) + 1) + 1):
                        idx.setdefault(yy * na + x, []).append(t)
            for y in range(math.ceil(min(Y) - 0.02), math.floor(max(Y) + 0.02) + 1):
                yy = y % nb if reg == 0 else y
                if not 0 <= yy < nb:
                    continue
                for x in range(max(0, math.ceil(min(X) - 0.02)), min(na - 1, math.floor(max(X) + 0.02)) + 1):
                    w0 = ((Y[1] - Y[2]) * (x - X[2]) + (X[2] - X[1]) * (y - Y[2])) / d
                    w1 = ((Y[2] - Y[0]) * (x - X[2]) + (X[0] - X[2]) * (y - Y[2])) / d
                    w2 = 1 - w0 - w1
                    if w0 < -0.02 or w1 < -0.02 or w2 < -0.02:
                        continue
                    k = yy * na + x
                    z = w0 * dep[0] + w1 * dep[1] + w2 * dep[2]
                    if z > D[k]:
                        D[k] = z
                        U[k] = (w0 * uv[0][0] + w1 * uv[1][0] + w2 * uv[2][0]) % 1.0
                        V[k] = (w0 * uv[0][1] + w1 * uv[1][1] + w2 * uv[2][1]) % 1.0

    def filled(self, usable):
        """For an all-over pattern (usable: a GRID x GRID mask of the picture's texels it is copied from): by region,
        None or (usable, each cell's place on the picture where usable (None elsewhere), each cell's nearest usable
        cell and its distance in cells, whether a place on the picture is usable, the mask) - at() reads it."""
        def ok(u, v):  # the mask read smoothly: its edge runs round, not in the texels' steps
            x, y = min(max(u * GRID - 0.5, 0.0), GRID - 1.001), min(max(v * GRID - 0.5, 0.0), GRID - 1.001)
            x0, y0 = int(x), int(y)
            fx, fy = x - x0, y - y0
            i = y0 * GRID + x0
            return ((usable[i] * (1 - fx) + usable[i + 1] * fx) * (1 - fy)
                    + (usable[i + GRID] * (1 - fx) + usable[i + GRID + 1] * fx) * fy) >= 0.5
        from array import array
        out = []
        for reg, (na, nb) in enumerate(self.SIZE):
            U, V = list(self.u[reg]), list(self.v[reg])
            n = na * nb
            held = bytearray(1 if U[k] is not None and ok(U[k], V[k]) else 0 for k in range(n))
            for k in range(n):
                if not held[k]:
                    U[k] = V[k] = None
            near = array("i", (k if held[k] else -1 for k in range(n)))
            todo = [k for k in range(n) if held[k]]
            if not todo:
                out.append(None)
                continue
            dist = array("f", bytes(4 * n))

            def d2(k, m):
                y, x = divmod(k, na)
                my, mx = divmod(m, na)
                dy = my - y
                if reg == 0:
                    dy = (dy + nb // 2) % nb - nb // 2
                return (mx - x) * (mx - x) + dy * dy
            while todo:  # outwards from the usable cells, each keeping the nearest usable cell found
                nxt = []
                for k in todo:
                    y, x = divmod(k, na)
                    src = near[k]
                    for dy, dx in ((0, -1), (0, 1), (-1, 0), (1, 0), (-1, -1), (-1, 1), (1, -1), (1, 1)):
                        xx, yy = x + dx, y + dy
                        if not 0 <= xx < na:
                            continue
                        if reg == 0:
                            yy %= nb
                        elif not 0 <= yy < nb:
                            continue
                        m = yy * na + xx
                        if held[m]:
                            continue
                        if near[m] < 0 or d2(m, src) < d2(m, near[m]):
                            near[m] = src
                            nxt.append(m)
                todo = nxt
            for k in range(n):
                if not held[k]:
                    dist[k] = math.sqrt(d2(k, near[k]))
            out.append((held, U, V, near, dist, ok, usable))
        return out

    def exact(self, reg, x, y):
        """The place on the picture (u, v) at map cell place (x, y) of region reg, from the outermost triangle there
        (None where none is)."""
        na, nb = self.SIZE[reg]
        cy = int(round(y)) % nb if reg == 0 else int(round(y))
        cx = int(round(x))
        if not (0 <= cx < na and 0 <= cy < nb):
            return None
        best, bz = None, -1e30
        tri = self.tri[reg]
        for t in self.index[reg].get(cy * na + cx, ()):
            X0, Y0, X1, Y1, X2, Y2, d0, d1, d2, u0, v0, u1, v1, u2, v2, det = tri[t]
            for yy in ((y, y + nb, y - nb) if reg == 0 else (y,)):
                w0 = ((Y1 - Y2) * (x - X2) + (X2 - X1) * (yy - Y2)) / det
                w1 = ((Y2 - Y0) * (x - X2) + (X0 - X2) * (yy - Y2)) / det
                w2 = 1.0 - w0 - w1
                if w0 < -1e-4 or w1 < -1e-4 or w2 < -1e-4:
                    continue
                z = w0 * d0 + w1 * d1 + w2 * d2
                if z > bz:
                    bz = z
                    best = ((w0 * u0 + w1 * u1 + w2 * u2) % 1.0, (w0 * v0 + w1 * v1 + w2 * v2) % 1.0)
                break
        return best

    def cell_of(self, reg, a, b):
        """Map place (a, b) of region reg in cells (x along, y across: a cell's middle at whole numbers)."""
        na, nb = self.SIZE[reg]
        a0, a1, b0, b1 = self.SPAN[reg]
        x = min(max((a - a0) / (a1 - a0) * na - 0.5, 0.0), na - 1.001)
        y = (b - b0) / (b1 - b0) * nb - 0.5
        if reg:
            y = min(max(y, 0.0), nb - 1.001)
        return x, y

    def at(self, tab, reg, x, y, own=None):
        """The place on the picture (u, v) at map cell place (x, y) of region reg for a filled() table (own: exact()
        there): the Star Explorer's own place where usable; elsewhere the usable surface's mirror image across its
        edge (the pattern goes on, not one texel smeared)."""
        held, U, V, near, dist, ok, _ = tab
        if own is not None and ok(*own):
            return own
        na, nb = self.SIZE[reg]
        x0, y0 = int(x), math.floor(y)
        fx, fy = x - x0, y - y0
        ya, yb = (y0 % nb) * na, ((y0 + 1) % nb) * na
        cs = (ya + x0, ya + x0 + 1, yb + x0, yb + x0 + 1)
        D = [dist[c] for c in cs]
        dd = (D[0] * (1 - fx) + D[1] * fx) * (1 - fy) + (D[2] * (1 - fx) + D[3] * fx) * fy
        gx = (D[1] - D[0]) * (1 - fy) + (D[3] - D[2]) * fy
        gy = (D[2] - D[0]) * (1 - fx) + (D[3] - D[1]) * fx
        g = math.hypot(gx, gy)
        if g > 1e-6:
            for k in (2.0 * max(dd - 0.5, 0.0) + 0.5, dd):  # its mirror image across the edge; else the edge itself
                q = self.exact(reg, x - k * gx / g, y - k * gy / g)
                if q is not None and ok(*q):
                    return q
        src = [c if held[c] else near[c] for c in cs]  # else the usable surface's nearest places, blended
        us, vs = [U[c] for c in src], [V[c] for c in src]
        if max(us) - min(us) > SEAM or max(vs) - min(vs) > SEAM:
            j = (1 if fx >= 0.5 else 0) + (2 if fy >= 0.5 else 0)
            return us[j], vs[j]
        return ((us[0] * (1 - fx) + us[1] * fx) * (1 - fy) + (us[2] * (1 - fx) + us[3] * fx) * fy,
                (vs[0] * (1 - fx) + vs[1] * fx) * (1 - fy) + (vs[2] * (1 - fx) + vs[3] * fx) * fy)


def usable(se, grid, strict):
    """The Star Explorer's texels an all-over pattern is copied from: its hull's and trim's (and its side panels', for
    a Slim's Customs paint); strict (a game paint): not where the paint puts trim colours on them (its stripes)."""
    import msf_ships as ms
    out = bytearray(GRID * GRID)
    if not strict:
        for i in range(GRID * GRID):
            out[i] = 1 if se.layout[i] in (1, 2, 3) else 0
        return out
    body = [ms.lab_of(grid[i]) for i in range(GRID * GRID)]
    hull = [i for i in range(GRID * GRID) if se.layout[i] == 1]
    ab = (_median([body[i][1] for i in hull]), _median([body[i][2] for i in hull]))
    h0 = math.degrees(math.atan2(ab[1], ab[0]))
    for i in range(GRID * GRID):
        if se.layout[i] in (1, 3):
            L, a, b = body[i]
            C = math.hypot(a, b)
            trim = C > max(25.0, 2 * math.hypot(*ab)) and abs((math.degrees(math.atan2(b, a)) - h0 + 180) % 360 - 180) > 40
            out[i] = 0 if trim else 1
    return out


def _dilate(mask, w, h, square=False):
    out = bytearray(mask)
    for y in range(h):
        for x in range(w):
            if mask[y * w + x]:
                continue
            hit = False
            for dy in (-1, 0, 1):
                yy = y + dy
                if not 0 <= yy < h:
                    continue
                for dx in (-1, 0, 1):
                    if (dx or dy) and (square or not (dx and dy)):
                        xx = x + dx
                        if 0 <= xx < w and mask[yy * w + xx]:
                            hit = True
                            break
                if hit:
                    break
            if hit:
                out[y * w + x] = 1
    return out


def _erode(mask, w, h, square=False):
    inv = bytearray(0 if v else 1 for v in mask)
    grown = _dilate(inv, w, h, square)
    return bytearray(0 if v else 1 for v in grown)


def _labels(mask, w, h):
    """8-connected blobs: a label per texel (0 none)."""
    lab = [0] * (w * h)
    n = 0
    for i in range(w * h):
        if not mask[i] or lab[i]:
            continue
        n += 1
        lab[i] = n
        todo = [i]
        while todo:
            j = todo.pop()
            y, x = divmod(j, w)
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    yy, xx = y + dy, x + dx
                    if 0 <= yy < h and 0 <= xx < w:
                        k = yy * w + xx
                        if mask[k] and not lab[k]:
                            lab[k] = n
                            todo.append(k)
    return lab, n


def _fill_holes(mask, w, h):
    """The mask with what it encloses (not reachable from the border through clear texels)."""
    seen = bytearray(w * h)
    todo = [i for i in range(w * h) if not mask[i] and (i < w or i >= w * (h - 1) or i % w in (0, w - 1))]
    for i in todo:
        seen[i] = 1
    while todo:
        j = todo.pop()
        y, x = divmod(j, w)
        for k in ((j - w) if y else -1, (j + w) if y < h - 1 else -1, (j - 1) if x else -1, (j + 1) if x < w - 1 else -1):
            if k >= 0 and not mask[k] and not seen[k]:
                seen[k] = 1
                todo.append(k)
    return bytearray(0 if seen[i] else 1 for i in range(w * h))


def artwork(grid, layout, base, ramps):
    """The texels a paint adds over its plain coat: more than dE 30 from the colour its part's ramp gives at the place
    the Star Explorer's own shading (Blargian Red's lightness, ranked in the part) puts it; thin bits dropped."""
    import msf_ships as ms
    art = bytearray(GRID * GRID)
    for part, ramp in ((1, ramps["body"]), (2, ramps["second"]), (3, ramps["accent"])):
        idx = [i for i in range(GRID * GRID) if layout[i] == part]
        if not idx or not ramp:
            continue
        idx.sort(key=lambda i: ms.lab_of(base[i])[0])
        n = len(idx)
        for r, i in enumerate(idx):
            p = ramp[min(len(ramp) - 1, int(round(r / max(1, n - 1) * (len(ramp) - 1))))]
            c = ms.lab_of(grid[i])
            if (c[0] - p[0]) ** 2 + (c[1] - p[1]) ** 2 + (c[2] - p[2]) ** 2 > 900:
                art[i] = 1
    # 2.13.9: grey, white or black plates are the Star Explorer's own two-tone metal in that paint (Insomniac
    # Special's silver nose cone, Solar Wind's grey cowl), not pictures: a solid patch of colourless texels (20 or
    # more, each with 80% of the 5 x 5 round it so) is left out; a pattern's black or white bits (checks, petals) stay
    grey = bytearray(1 if art[i] and math.hypot(*ms.lab_of(grid[i])[1:]) < 12 else 0 for i in range(GRID * GRID))
    body = ms._mean(ramps["body"]) if ramps.get("body") else (0.0, 0.0, 0.0)
    if math.hypot(body[1], body[2]) < 8:  # a colourless paint's pictures are its colours (Neutron Star's red): its
        for i in range(GRID * GRID):      # greys and blacks are its own shading and metal
            if grey[i]:
                art[i] = 0
    solid = ms._box(grey, GRID, GRID, 2)
    plate = bytearray(1 if grey[i] and solid[i] >= 0.8 else 0 for i in range(GRID * GRID))
    lab, n = _labels(plate, GRID, GRID)
    size = [0] * (n + 1)
    for v in lab:
        size[v] += 1
    big = bytearray(1 if lab[i] and size[lab[i]] >= 20 else 0 for i in range(GRID * GRID))
    reach = ms._box(big, GRID, GRID, 2)  # and its colourless edge
    for i in range(GRID * GRID):
        if grey[i] and reach[i] > 0:
            art[i] = 0
    out = bytearray(GRID * GRID)  # opened with a 2x2 square: a texel stays in a 2x2 block wholly in
    for y in range(GRID - 1):
        for x in range(GRID - 1):
            i = y * GRID + x
            if art[i] and art[i + 1] and art[i + GRID] and art[i + GRID + 1]:
                out[i] = out[i + 1] = out[i + GRID] = out[i + GRID + 1] = 1
    return out


def pieces(art, isl, cut=(), only=None, grid=None, base=None):
    """The pictures' pieces: blobs of the artwork (joined across a texel), cut at the Star Explorer's panel seams,
    each closed (2 texels) and filled inside its panel: [set of texels]."""
    w = h = GRID
    if only is not None:  # a rectangle's strongly coloured texels and the edge round them
        import msf_ships as ms
        y0, y1, x0, x1 = only
        m = bytearray(w * h)
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                L, a, b = ms.lab_of(grid[y * w + x])
                hue = math.degrees(math.atan2(b, a)) % 360
                if math.hypot(a, b) > 30 and (hue < 45 or hue > 330):
                    m[y * w + x] = 1
        m = _dilate(m, w, h)
        return [{i for i in range(w * h) if m[i] and y0 <= i // w <= y1 and x0 <= i % w <= x1}]
    grown = _dilate(art, w, h)
    lab, n = _labels(grown, w, h)
    near = _dilate(art, w, h)
    blobs = {}
    for i in range(w * h):
        if lab[i] and near[i]:
            blobs.setdefault(lab[i], []).append(i)
    out = []
    for texels in blobs.values():
        if len(texels) < 12:
            continue
        ys = [i // w for i in texels]
        xs = [i % w for i in texels]
        if any(not (max(ys) < cy0 or min(ys) > cy1 or max(xs) < cx0 or min(xs) > cx1) for cy0, cy1, cx0, cx1 in cut):
            continue
        by_isl = {}
        for i in texels:
            if isl[i] >= 0:
                by_isl.setdefault(isl[i], []).append(i)
        for k, part in by_isl.items():
            if len(part) < 12:
                continue
            ys = [i // w for i in part]
            xs = [i % w for i in part]
            bx0, by0 = max(0, min(xs) - 3), max(0, min(ys) - 3)
            bw, bh = min(w, max(xs) + 4) - bx0, min(h, max(ys) + 4) - by0
            m = bytearray(bw * bh)
            for i in part:
                m[(i // w - by0) * bw + i % w - bx0] = 1
            c = _dilate(_dilate(m, bw, bh, True), bw, bh, True)
            c = _erode(_erode(c, bw, bh, True), bw, bh, True)
            c = _fill_holes(bytearray(a | b for a, b in zip(c, m)), bw, bh)
            got = set()
            for j in range(bw * bh):
                if c[j]:
                    i = (j // bw + by0) * w + j % bw + bx0
                    if isl[i] == k:
                        got.add(i)
            if grid is not None:  # 2.13.9: not a light or bolt of the Star Explorer's: a small colourless piece (one
                import msf_ships as ms  # that paint changed), or one as Blargian Red (base) has it there
                drawn = [i for i in got if art[i]]
                if len(got) < 64 and 2 * sum(1 for i in drawn if math.hypot(*ms.lab_of(grid[i])[1:]) < 12) >= len(drawn):
                    continue
                if base is not None and drawn and sum(ms._de(ms.lab_of(grid[i]), ms.lab_of(base[i]))
                                                      for i in drawn) < 12 * len(drawn):
                    continue
            out.append(got)
    return out


def pictures(se, pcs):
    """The pieces as places on the Star Explorer (on its left side), pieces within 3 texels of each other there kept
    together: [dict(P, N, A, E, tex, centre)]."""
    pl, fr = se.pl, se.fr
    clouds = []
    for texels in pcs:
        ts = [i for i in texels if pl.cnt[i] and se.layout[i] in (1, 2, 3)]
        if not ts:
            continue
        two = sum(1 for i in ts if pl.cnt[i] >= 2) / len(ts)
        if two >= 0.5:  # drawn once, worn on both sides: the left one
            js = [2 * i + (1 if pl.cnt[i] >= 2 and pl.P[2 * i + 1][1] > pl.P[2 * i][1] else 0) for i in ts]
            centre = False
        else:
            js = [2 * i for i in ts]
            dy = [pl.P[j][1] - fr.yc for j in js]
            centre = min(dy) < -0.05 * fr.radius and max(dy) > 0.05 * fr.radius
        P, N = [pl.P[j] for j in js], [pl.N[j] for j in js]
        if not centre:  # on the left side
            N = [(n[0], -n[1], n[2]) if p[1] < fr.yc else n for p, n in zip(P, N)]
            P = [(p[0], 2 * fr.yc - p[1], p[2]) if p[1] < fr.yc else p for p in P]
        clouds.append(dict(P=P, N=N, A=[pl.A[2 * i] for i in ts], E=[pl.E[2 * i] for i in ts], tex=ts,
                           centre=centre))
    if not clouds:
        return []
    h = math.sqrt(_median([a for c in clouds for a in c["A"]]) or 1e-6)
    gap = 3 * h
    g = _Grid(gap)
    for k, c in enumerate(clouds):
        for p in c["P"]:
            g.add(p, (p, k))
    parent = list(range(len(clouds)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for k, c in enumerate(clouds):
        for p in c["P"][::2]:
            for q, m in g.near(p, gap):
                if m != k and clouds[m]["centre"] == c["centre"] and find(m) != find(k):
                    d = _sub(p, q)
                    if _dot(d, d) < gap * gap:
                        parent[find(m)] = find(k)
    groups = {}
    for k in range(len(clouds)):
        groups.setdefault(find(k), []).append(k)
    out = []
    for members in groups.values():
        out.append({key: [v for m in members for v in clouds[m][key]] for key in ("P", "N", "A", "E", "tex")})
        out[-1]["centre"] = clouds[members[0]]["centre"]
    return out


class Decal:
    """A picture laid flat in its place's (along, across) plane, with a lookup from a flat point to its colour."""

    def __init__(self, g, fr):
        P, N = g["P"], g["N"]
        m = tuple(sum(p[k] for p in P) / len(P) for k in range(3))
        C = min(P, key=lambda p: _dot(_sub(p, m), _sub(p, m)))
        n = _unit(tuple(sum(v[k] for v in N) for k in range(3)))
        self.reg, self.a, self.b = fr.coords(C, n)
        f, c = fr.axes(C, n, self.reg)
        self.C = C
        self.uv = [(_dot(_sub(p, C), f), _dot(_sub(p, C), c)) for p in P]
        self.E, self.A, self.tex = g["E"], g["A"], g["tex"]
        self.total = sum(self.A)
        self.h = math.sqrt(_median(self.A) or 1e-6)
        self.R0 = max(math.hypot(u, v) for u, v in self.uv) + self.h
        self.box = (min(u for u, _ in self.uv) - self.h, max(u for u, _ in self.uv) + self.h,
                    min(v for _, v in self.uv) - self.h, max(v for _, v in self.uv) + self.h)
        self.centre = g["centre"]
        self.cell = cell = self.h * 0.5
        self.look = {}  # cell -> (squared distance, point)
        for k, (u, v) in enumerate(self.uv):
            e = self.E[k]
            r = int(math.ceil(e / cell))
            cu, cv = int(math.floor(u / cell)), int(math.floor(v / cell))
            for i in range(cu - r, cu + r + 1):
                for j in range(cv - r, cv + r + 1):
                    du, dv = (i + 0.5) * cell - u, (j + 0.5) * cell - v
                    d2 = du * du + dv * dv
                    if d2 <= e * e:
                        old = self.look.get((i, j))
                        if old is None or d2 < old[0]:
                            self.look[(i, j)] = (d2, k)
        step = max(1, len(self.uv) // 400)
        self.probe = list(range(0, len(self.uv), step))  # the points checked for landing
        self.probe_total = sum(self.A[k] for k in self.probe)
        # each point's way back from the flat plane to its picture: texels per flat unit, from its neighbours
        at = {t: k for k, t in enumerate(self.tex)}
        J = [None] * len(self.tex)
        for k, t in enumerate(self.tex):
            y, x = divmod(t, GRID)
            ex, sx = (at.get(t + 1) if x + 1 < GRID else None), 1
            if ex is None and x:
                ex, sx = at.get(t - 1), -1
            ey, sy = (at.get(t + GRID) if y + 1 < GRID else None), 1
            if ey is None and y:
                ey, sy = at.get(t - GRID), -1
            if ex is None or ey is None:
                continue
            u0, v0 = self.uv[k]
            ax, bx = (self.uv[ex][0] - u0) * sx, (self.uv[ex][1] - v0) * sx
            ay, by = (self.uv[ey][0] - u0) * sy, (self.uv[ey][1] - v0) * sy
            det = ax * by - ay * bx
            if max(abs(ax), abs(bx), abs(ay), abs(by)) > 3 * self.h or abs(det) < 1e-12:
                continue
            J[k] = (by / det, -ay / det, -bx / det, ax / det)
        have = [j for j in J if j]
        mid = tuple(_median([j[q] for j in have]) for q in range(4)) if have else (0.0, 0.0, 0.0, 0.0)
        self.J = [j or mid for j in J]

    def corners(self):
        """Its place on the paint's picture at the corners of its flat cells round its points: each a blend of the
        points' own ways back within a point's spacing, so it changes smoothly from point to point (drawn between
        corners, a picture keeps its lines)."""
        if getattr(self, "_corners", None) is None:
            cell, R = self.cell, self.h * 1.05
            acc = {}
            for k, (u, v) in enumerate(self.uv):
                y, x = divmod(self.tex[k], GRID)
                j = self.J[k]
                for i in range(int(math.ceil((u - R) / cell)), int(math.floor((u + R) / cell)) + 1):
                    du = i * cell - u
                    for jj in range(int(math.ceil((v - R) / cell)), int(math.floor((v + R) / cell)) + 1):
                        dv = jj * cell - v
                        q = 1.0 - (du * du + dv * dv) / (R * R)
                        if q <= 0:
                            continue
                        wt = q * q
                        a = acc.get((i, jj))
                        if a is None:
                            a = acc[(i, jj)] = [0.0, 0.0, 0.0]
                        a[0] += wt
                        a[1] += wt * (x + 0.5 + min(1.5, max(-1.5, j[0] * du + j[1] * dv)))
                        a[2] += wt * (y + 0.5 + min(1.5, max(-1.5, j[2] * du + j[3] * dv)))
            self._corners = {c: (a[1] / (a[0] * GRID), a[2] / (a[0] * GRID)) for c, a in acc.items()}
        return self._corners

    def se_uv(self, k, u, v):
        """Where flat point (u, v), by picture point k, lies on the paint's picture (0-1)."""
        y, x = divmod(self.tex[k], GRID)
        du, dv = u - self.uv[k][0], v - self.uv[k][1]
        j = self.J[k]
        return ((x + 0.5 + min(1.0, max(-1.0, j[0] * du + j[1] * dv))) / GRID,
                (y + 0.5 + min(1.0, max(-1.0, j[2] * du + j[3] * dv))) / GRID)


# --- the ships --------------------------------------------------------------------------------------------

class Ship:
    """A ship's paintable places over all its pictures: pics {name: (Places, roles per texel, detail per texel)}
    (roles: b hull, s side, a trim, g grey metal, k kept; detail: its own lightness over its neighbourhood's)."""

    def __init__(self, pics, wing_from, yc, nose_drop):
        self.names = list(pics)
        self.pics = pics
        self.nose_drop = nose_drop
        self.inst = []  # (picture k, texel i, instance j)
        pts = []
        for k, name in enumerate(self.names):
            pl, role, _ = pics[name]
            for i in range(pl.w * pl.h):
                for s in range(pl.cnt[i]):
                    self.inst.append((k, i, 2 * i + s))
                    if s == 0 and role[i] in "bsa":
                        pts.append(pl.P[2 * i])
        self.fr = fr = Frame(pts, wing_from, yc)
        self.step = max(1, max(pics[nm][0].w for nm in self.names) // GRID)
        self.grid = _Grid(1.5)
        self.coarse = _Grid(1.5) if self.step > 1 else self.grid  # every step-th texel each way: the search's
        self.cand = {}
        self.px, self.py, self.pz, self.nx, self.ny, self.nz, self.ar = [], [], [], [], [], [], []
        self.kind = bytearray(len(self.inst))  # 0 kept, 1 paintable over (grey bits), 2 paintable
        for n, (k, i, j) in enumerate(self.inst):
            pl, role, _ = pics[self.names[k]]
            P, N = pl.P[j], pl.N[j]
            self.px.append(P[0]), self.py.append(P[1]), self.pz.append(P[2])
            self.nx.append(N[0]), self.ny.append(N[1]), self.nz.append(N[2]), self.ar.append(pl.A[j])
            self.kind[n] = 0 if role[i] == "k" else 2 if role[i] in "bsa" else 1
            self.grid.add(P, n)
            if self.step > 1 and i % self.step == 0 and (i // pl.w) % self.step == 0:
                self.coarse.add(P, n)
            if role[i] in "bsa" and (i % 4 == 0 and (i // pl.w) % 4 == 0):
                r, a, b = fr.coords(P, N)
                self.cand.setdefault(r, []).append((fr.feature(r, a, b), n))
        self.has_wing = fr.wx0 is not None and len(self.cand.get(1, ())) >= 10

    def place(self, n):
        k, i, j = self.inst[n]
        pl = self.pics[self.names[k]][0]
        return pl.P[j], pl.N[j]


def stamp(decals, se, ship):
    """Each picture onto the ship: its placements [(Decal, T, fT, cT, size, flip)] and the texels each took
    {picture name: [(texel, its place 0 or 1, placement)]} (Hi.decal_band draws them)."""
    fs, fh = se.fr, ship.fr
    out, placed = {name: [] for name in ship.names}, []
    guard = getattr(ship, "guard", {})  # (as if taken already: the ship's emblems)
    taken = {name: bytearray(guard.get(name) or ship.pics[name][0].w * ship.pics[name][0].h) for name in ship.names}
    k_hull = math.sqrt((fh.length / fs.length) * (fh.radius / fs.radius))
    k_wing = math.sqrt(((fh.wx1 - fh.wx0) / (fs.wx1 - fs.wx0)) * ((fh.ws1 - fh.ws0) / (fs.ws1 - fs.ws0))) \
        if ship.has_wing and fs.wx0 is not None else None
    for d in sorted(decals, key=lambda d: -d.total):
        reg, a, b = d.reg, d.a, d.b
        if reg > 0 and k_wing is None:  # a wing's picture on a ship without wings: its upper side
            a, b, reg = (d.C[0] - fs.x0) / fs.length, 35.0, 0
        k = k_wing if reg > 0 else k_hull
        if reg == 0 and a > 0.55 and abs(b) < 70:
            b -= ship.nose_drop
        places = [(reg, a, b, 1.0)]
        if not d.centre:
            places.append((reg, a, (180 - b if b > 0 else -180 - b) if reg == 0 else -b, -1.0 if reg == 0 else 1.0))
        mine = set()
        for side, (r, pa, pb, flip) in enumerate(places):
            cands = ship.cand.get(r)
            if not cands or len(cands) < 10:
                continue
            want = fh.feature(r, pa, pb)
            near = sorted(cands, key=lambda c: (c[0][0] - want[0]) ** 2 + (c[0][1] - want[1]) ** 2 +
                          (c[0][2] - want[2]) ** 2)[:60:3]
            best = None
            for need, scales in ((0.93, (1.0, 0.85, 0.7, 0.55, 0.45)), (0.8, (1.0, 0.85, 0.7, 0.55))):
                for scale in scales:
                    s = scale * k
                    R = d.R0 * s
                    for _, n in near:
                        got = _try(d, ship, n, s, R, flip, need, taken, mine if side else None)
                        if got is not None:
                            best, at = got, (n, s)
                            break
                    if best is not None:
                        break
                if best is not None:
                    break
            if best is None or best == "shared":
                continue
            T, nT = ship.place(at[0])
            fT, cT = fh.axes(T, nT, fh.coords(T, nT)[0])
            placed.append((d, T, fT, cT, at[1], flip, nT, 0.6 * d.R0 * at[1] + 0.05))
            for name, i, src, u, v, inst in best:
                out[name].append((i, inst, len(placed) - 1))
                taken[name][i] = 1
                mine.add((name, i))
    return placed, out


def _hits(d, ship, grid, T, nT, s, R, flip):
    """The ship's places in grid (Ship.grid or .coarse) the picture centred on place T at size s covers: [(place,
    picture point, its flat place u, v)], and their flat places by cell of 2 picture texels."""
    reg, _, _ = ship.fr.coords(T, nT)
    fT, cT = ship.fr.axes(T, nT, reg)
    deep = 0.6 * R + 0.05
    hits, cover = [], {}
    rr = R * 1.05
    rr2 = rr * rr
    tx, ty, tz = T
    ax, ay, az = nT
    fx, fy, fz = fT[0] / s, fT[1] / s, fT[2] / s
    cx, cy, cz = flip * cT[0] / s, flip * cT[1] / s, flip * cT[2] / s
    u0, u1, v0, v1 = d.box
    look, cell, c2 = d.look, d.cell, 2 * d.h
    px, py, pz, nx, ny, nz, kind = ship.px, ship.py, ship.pz, ship.nx, ship.ny, ship.nz, ship.kind
    for m in grid.near(T, rr):
        if not kind[m]:
            continue
        dx, dy, dz = px[m] - tx, py[m] - ty, pz[m] - tz
        if dx * dx + dy * dy + dz * dz > rr2:
            continue
        if nx[m] * ax + ny[m] * ay + nz[m] * az <= 0.35:
            continue
        if abs(dx * ax + dy * ay + dz * az) >= deep:
            continue
        u = dx * fx + dy * fy + dz * fz
        if u < u0 or u > u1:
            continue
        v = dx * cx + dy * cy + dz * cz
        if v < v0 or v > v1:
            continue
        hit = look.get((int(u // cell), int(v // cell)))
        if hit is None:
            continue
        hits.append((m, hit[1], u, v))
        cover.setdefault((int(u // c2), int(v // c2)), []).append((u, v))
    return hits, cover


def _try(d, ship, n, s, R, flip, need, taken, mine):
    """The picture at ship place n, at size s: its texels [(picture, texel, picture point, its flat place u, v)] if it
    lands whole enough, 'shared' if the other side's copy is already there (one picture worn on both sides), else
    None. Searched on the ship's coarse places; the texels of a picture that lands, from all of them."""
    T, nT = ship.place(n)
    hits, cover = _hits(d, ship, ship.coarse, T, nT, s, R, flip)
    if len(hits) < 3:
        return None
    c2 = 2 * d.h
    reach0 = math.sqrt(_median([ship.ar[h[0]] for h in hits])) * ship.step * 0.75 / s
    landed = 0.0
    for p in d.probe:
        u, v = d.uv[p]
        reach = d.E[p] + reach0
        r2 = reach * reach
        cu, cv = int(u // c2), int(v // c2)
        span = int(math.ceil(reach / c2))
        ok = False
        for i in range(cu - span, cu + span + 1):
            for j in range(cv - span, cv + span + 1):
                for qu, qv in cover.get((i, j), ()):
                    if (qu - u) * (qu - u) + (qv - v) * (qv - v) < r2:
                        ok = True
                        break
                if ok:
                    break
            if ok:
                break
        if ok:
            landed += d.A[p]
    if landed < need * d.probe_total:
        return None
    keep = _keep(ship, hits, ship.step)
    if len(keep) < 3:
        return None
    if mine is not None and sum(1 for name, i, *_ in keep if (name, i) in mine) > 0.3 * len(keep):
        return "shared"
    if sum(1 for name, i, *_ in keep if taken[name][i]) > 0.1 * len(keep):
        return None
    return keep if ship.coarse is ship.grid else _keep(ship, _hits(d, ship, ship.grid, T, nT, s, R, flip)[0], 1)


def _keep(ship, hits, st):
    """The texels _hits() found that take the picture: [(picture, texel, picture point, u, v)]: the paintable ones,
    and the others (panel lines, grey bits) wherever they lie between painted ones (st texels apart: hits from the
    coarse places are)."""
    kind = ship.kind
    paint = set()
    for m, *_ in hits:
        if kind[m] == 2:
            k, i, _j = ship.inst[m]
            paint.add((k, i))
    keep = []
    for m, src, u, v in hits:
        k, i, j = ship.inst[m]
        if kind[m] != 2:
            pl = ship.pics[ship.names[k]][0]
            y, x = divmod(i, pl.w)
            nb = sum(1 for yy, xx in ((y - st, x), (y + st, x), (y, x - st), (y, x + st))
                     if 0 <= yy < pl.h and 0 <= xx < pl.w and (k, yy * pl.w + xx) in paint)
            if nb < 3:
                continue
        keep.append((ship.names[k], i, src, u, v, j - 2 * i))
    return keep


# --- the ship's pictures drawn big --------------------------------------------------------------------------
# Plain Python is slow texel by texel, so whole planes are summed as one big number, a 16-bit lane a texel.

OUT = 1024  # a ship's picture wearing a paint's pictures is drawn this big: the Slim's Customs paints' own size


def factor(w, h):
    """How many times bigger a w x h picture is drawn."""
    return max(1, OUT // max(w, h))


def _lanes(b):
    buf = bytearray(2 * len(b))
    buf[0::2] = b
    return int.from_bytes(buf, "little")


def _rep(v, n):
    return int.from_bytes(v.to_bytes(2, "little") * n, "little")


def _subs(f):
    """For the f texels drawn across one: the texel they blend from (-1 the one before, 0 itself), and how much of
    the next one they take."""
    return [(-1 if s < 0 else 0, s - math.floor(s)) for s in ((d + 0.5) / f - 0.5 for d in range(f))]


def enlarge(plane, w, h, f):
    """A w x h plane f times bigger, blended between texel centres (as the game's own filtering shows it)."""
    if f == 1:
        return bytes(plane)
    D = 2 * f
    subs = [(o, int(round(t * D))) for o, t in _subs(f)]
    S = bytes(plane)
    L = bytearray(S[:1] + S[:-1])
    L[0::w] = S[0::w]
    R = bytearray(S[1:] + S[-1:])
    R[w - 1::w] = S[w - 1::w]
    lS, lL, lR = _lanes(S), _lanes(L), _lanes(R)
    n = w * h
    Hb = bytearray(2 * n * f)
    for d, (o, t) in enumerate(subs):
        v = ((D - t) * lL + t * lS if o else (D - t) * lS + t * lR).to_bytes(2 * n, "little")
        Hb[2 * d::2 * f] = v[0::2]
        Hb[2 * d + 1::2 * f] = v[1::2]
    fw, m = w * f, n * f
    row = 2 * fw
    lH = int.from_bytes(Hb, "little")
    lU = int.from_bytes(Hb[:row] + Hb[:-row], "little")
    lD = int.from_bytes(Hb[row:] + Hb[-row:], "little")
    half, mask, shift = _rep(D * D // 2, m), _rep(255, m), (D * D).bit_length() - 1
    V = [(((((D - t) * lU + t * lH) if o else ((D - t) * lH + t * lD)) + half) >> shift & mask).to_bytes(2 * m, "little")[0::2]
         for o, t in subs]
    return b"".join(V[d][y * fw:(y + 1) * fw] for y in range(h) for d in range(f))


def edge_field(mask, w, h, reach=4):
    """How far inside mask (non-zero) each texel lies, in texels (outside: less than 0), as 128 + 32 x that (0-255):
    enlarged smoothly, its edge runs between the texels with round corners, never in the texels' steps."""
    n = w * h
    out = bytearray(n)
    for inside in (True, False):
        near = [-1] * n  # the nearest texel on the other side, found outwards from the edge
        todo = []
        for i in range(n):
            if bool(mask[i]) != inside:
                continue
            x = i % w
            for j in ((i - 1) if x else -1, (i + 1) if x < w - 1 else -1, i - w, i + w):
                if 0 <= j < n and bool(mask[j]) != inside:
                    near[i] = j
                    todo.append(i)
                    break
        for _ in range(reach):
            nxt = []
            for i in todo:
                x = i % w
                yi, xi = divmod(near[i], w)
                for j in ((i - 1) if x else -1, (i + 1) if x < w - 1 else -1, i - w, i + w,
                          (i - w - 1) if x else -1, (i - w + 1) if x < w - 1 else -1,
                          (i + w - 1) if x else -1, (i + w + 1) if x < w - 1 else -1):
                    if 0 <= j < n and bool(mask[j]) == inside:
                        yj, xj = divmod(j, w)
                        d = (xj - xi) * (xj - xi) + (yj - yi) * (yj - yi)
                        if near[j] < 0:
                            near[j] = near[i]
                            nxt.append(j)
                        else:
                            yo, xo = divmod(near[j], w)
                            if d < (xj - xo) * (xj - xo) + (yj - yo) * (yj - yo):
                                near[j] = near[i]
            todo = nxt
        for i in range(n):
            if bool(mask[i]) == inside:
                if near[i] >= 0:
                    yi, xi = divmod(i, w)
                    yj, xj = divmod(near[i], w)
                    d = math.sqrt((xi - xj) * (xi - xj) + (yi - yj) * (yi - yj)) - 0.5
                else:
                    d = reach + 0.5
                out[i] = min(255, max(0, int(round(128 + 32 * (d if inside else -d)))))
    return bytes(out)


def pad_map(cov, w, h, depth):
    """The unused border round each piece of a picture (cov: non-zero where a triangle covers a texel), out to depth
    texels, as [(texel, the covered texel nearest it)]: filled from its edge, filtering and mipmaps never bring
    another piece's colours in at a seam."""
    seen = bytearray(1 if c else 0 for c in cov)
    todo = [i for i in range(w * h) if seen[i]]
    src = list(range(w * h))
    out = []
    for _ in range(depth):
        nxt = []
        for i in todo:
            x = i % w
            for n in ((i - 1) if x else -1, (i + 1) if x < w - 1 else -1, i - w, i + w):
                if 0 <= n < w * h and not seen[n]:
                    seen[n] = 1
                    src[n] = src[i]
                    out.append((n, src[i]))
                    nxt.append(n)
        todo = nxt
    return out


def padded(plane, fill):
    """plane (bytes) with its border filled (pad_map's)."""
    out = bytearray(plane)
    for i, j in fill:
        out[i] = out[j]
    return out


def paint_alpha(grid, layout, base, ramps, mask):
    """How much of each texel of a paint's pictures (mask: their texels, non-zero) is picture and not the coat round
    it (0-1): by how far its colour lies from the coat's (artwork()'s measure), so a picture's own soft edge and the
    coat showing through it are drawn as the ship's own colours, never cut."""
    from array import array
    import msf_ships as ms
    out = array("f", bytes(4 * GRID * GRID))
    for part, ramp in ((1, ramps["body"]), (2, ramps["second"]), (3, ramps["accent"])):
        idx = [i for i in range(GRID * GRID) if layout[i] == part]
        if not idx or not ramp:
            continue
        idx.sort(key=lambda i: ms.lab_of(base[i])[0])
        n = len(idx)
        for r, i in enumerate(idx):
            if not mask[i]:
                continue
            p = ramp[min(len(ramp) - 1, int(round(r / max(1, n - 1) * (len(ramp) - 1))))]
            c = ms.lab_of(grid[i])
            e = math.sqrt((c[0] - p[0]) ** 2 + (c[1] - p[1]) ** 2 + (c[2] - p[2]) ** 2)
            out[i] = min(1.0, max(0.0, (e - 10.0) / 20.0))
    # 2.13.9: and how much of each texel the picture covers: its alpha closed over gaps of up to 2 texels (a seam or
    # dark line the paint drew across it), where the picture's colour is taken from its texels round them
    G = GRID
    grown = array("f", out)
    for y in range(G):
        for x in range(G):
            grown[y * G + x] = max(out[yy * G + xx] for yy in range(max(0, y - 1), min(G, y + 2))
                                   for xx in range(max(0, x - 1), min(G, x + 2)))
    cover = array("f", out)
    for y in range(G):
        for x in range(G):
            i = y * G + x
            if grown[i] > out[i]:
                cover[i] = max(out[i], min(grown[yy * G + xx] for yy in range(max(0, y - 1), min(G, y + 2))
                                           for xx in range(max(0, x - 1), min(G, x + 2))))
    return out, fine_cover(cover)


FINE = 4  # the pictures' outlines are drawn from their cover this many times finer than their texels


def fine_cover(cover):
    """cover (GRID x GRID, 0-1) FINE times finer, as bytes 0-255: smooth (Catmull-Rom) where the pictures are, so
    their outlines enlarged come out round, not in steps of their texels (2.13.9)."""
    G, s = GRID, FINE
    S = G * s
    out = bytearray(S * S)
    wt = []
    for k in range(s):  # each fine row or column inside a texel: the texels it draws from and their weights
        p = (k + 0.5) / s - 0.5
        b = math.floor(p)
        t = p - b
        t2, t3 = t * t, t * t * t
        wt.append((b, ((-t3 + 2 * t2 - t) / 2, (3 * t3 - 5 * t2 + 2) / 2, (-3 * t3 + 4 * t2 + t) / 2, (t3 - t2) / 2)))
    live = bytearray(G * G)
    for i in range(G * G):
        if cover[i] > 0.0:
            y, x = divmod(i, G)
            for yy in range(y - 2, y + 3):
                for xx in range(x - 2, x + 3):
                    live[(yy % G) * G + xx % G] = 1
    for c in range(G * G):
        if not live[c]:
            continue
        cy, cx = divmod(c, G)
        for ky, (by, wy) in enumerate(wt):
            rows = [((cy + by + j) % G) * G for j in range(-1, 3)]
            for kx, (bx, wx) in enumerate(wt):
                cols = [(cx + bx + j) % G for j in range(-1, 3)]
                v = 0.0
                for r, a in zip(rows, wy):
                    v += a * (wx[0] * cover[r + cols[0]] + wx[1] * cover[r + cols[1]] +
                              wx[2] * cover[r + cols[2]] + wx[3] * cover[r + cols[3]])
                out[(cy * s + ky) * S + cx * s + kx] = 0 if v <= 0.0 else 255 if v >= 1.0 else int(v * 255 + 0.5)
    return out


class Hi:
    """A ship's picture drawn f times bigger, from its own triangles: each covered texel's own place on the model
    (the first triangle over it; a second at another place, a mirrored side, kept apart) and fill (pad_map's)."""

    def __init__(self, tris, w, h, f):
        from array import array
        W, H = w * f, h * f
        n = W * H
        self.w, self.h, self.f, self.W, self.H = w, h, f, W, H
        self.cov = cov = bytearray(n)
        zero = bytes(4 * n)
        P = self.P = [array("f", zero) for _ in range(12)]  # x, y, z, nx, ny, nz; then the second place's
        for a, b, c, ua, ub, uc, _ in tris:
            nrm = _cross(_sub(b, a), _sub(c, a))
            if _dot(nrm, nrm) < 1e-24:
                continue
            nrm = _unit(nrm)
            q = [[ua[0] * W, ua[1] * H], [ub[0] * W, ub[1] * H], [uc[0] * W, uc[1] * H]]
            for ax, size in ((0, W), (1, H)):  # whole tiles off
                off = math.floor(min(p[ax] for p in q) / size) * size
                for p in q:
                    p[ax] -= off
            (q0x, q0y), (q1x, q1y), (q2x, q2y) = q
            d = (q1y - q2y) * (q0x - q2x) + (q2x - q1x) * (q0y - q2y)
            if abs(d) < 1e-9:
                continue
            # the corners' weights at a texel centre (gx, gy): w = A gx + B gy + C
            A0, B0 = (q1y - q2y) / d, (q2x - q1x) / d
            A1, B1 = (q2y - q0y) / d, (q0x - q2x) / d
            C0, C1 = -(A0 * q2x + B0 * q2y), -(A1 * q2x + B1 * q2y)
            ws = ((A0, B0, C0), (A1, B1, C1), (-A0 - A1, -B0 - B1, 1.0 - C0 - C1))
            xl, xh = max(0, int(min(q0x, q1x, q2x))), min(W - 1, int(max(q0x, q1x, q2x)))
            for y in range(max(0, int(min(q0y, q1y, q2y))), min(H - 1, int(max(q0y, q1y, q2y))) + 1):
                gy = y + 0.5
                lo, hi = xl + 0.5, xh + 0.5
                for A, B, C in ws:  # each weight >= 0 bounds the row's run
                    k = B * gy + C
                    if A > 1e-12:
                        lo = max(lo, (-1e-6 - k) / A)
                    elif A < -1e-12:
                        hi = min(hi, (-1e-6 - k) / A)
                    elif k < -1e-6:
                        hi = lo - 1
                xs, xe = max(xl, math.ceil(lo - 0.5)), min(xh, math.floor(hi - 0.5))
                if xs > xe:
                    continue
                w0 = A0 * (xs + 0.5) + B0 * gy + C0
                w1 = A1 * (xs + 0.5) + B1 * gy + C1
                row = y * W
                for x in range(xs, xe + 1):
                    w2 = 1.0 - w0 - w1
                    X = w0 * a[0] + w1 * b[0] + w2 * c[0]
                    Y = w0 * a[1] + w1 * b[1] + w2 * c[1]
                    Z = w0 * a[2] + w1 * b[2] + w2 * c[2]
                    i = row + x
                    if not cov[i]:
                        cov[i] = 1
                        P[0][i], P[1][i], P[2][i], P[3][i], P[4][i], P[5][i] = X, Y, Z, nrm[0], nrm[1], nrm[2]
                    elif cov[i] == 1 and abs(P[0][i] - X) + abs(P[1][i] - Y) + abs(P[2][i] - Z) >= 0.08:
                        cov[i] = 2
                        P[6][i], P[7][i], P[8][i], P[9][i], P[10][i], P[11][i] = X, Y, Z, nrm[0], nrm[1], nrm[2]
                    w0 += A0
                    w1 += A1
        self.fill = pad_map(cov, W, H, 8)
        self._spots = None

    def _big(self, plane):
        return enlarge(plane, self.w, self.h, self.f)

    def coat_band(self, sm, tables, fh, hull, dd):
        """band() of an all-over pattern (tables: SeMap.filled()'s): the covered texels where the ship's hull is
        (hull: edge_field() of the ship's own picture's hull texels, its unused border filled; dd: its panel detail,
        128 + red-green-blue offset), each with its place on the paint's picture from its own place on the model."""
        from array import array
        if self._spots is None:  # where they are on the maps, the same for every pattern: per region, the texel,
            mb, db = self._big(hull), self._big(dd)  # its map place, the Star Explorer's own place there, coverage,
            P, cov, f = self.P, self.cov, self.f  # detail
            spots = {}
            for o in range(self.W * self.H):
                m = 0.5 + (mb[o] - 128) / 32.0 * f  # the hull's edge drawn over one texel of this size
                if not cov[o] or m <= 0.0:
                    continue
                X = (P[0][o], P[1][o], P[2][o])
                r, a, b = fh.coords(X, (P[3][o], P[4][o], P[5][o]))
                # a wing also on its hull's upper side: for a Star Explorer map with no wing on it
                for alt, r, a, b in ((0, r, a, b), (r, 0, (X[0] - fh.x0) / fh.length, 35.0 if b > 0 else 145.0)) \
                        if r else ((0, r, a, b),):
                    x, y = sm.cell_of(r, a, b)
                    t = spots.setdefault((r, alt), (array("i"), array("f"), array("f"), [], array("f"), array("f"),
                                                    array("i"), array("f"), array("f")))
                    own = sm.exact(r, x, y)
                    t[0].append(o), t[1].append(x), t[2].append(y), t[3].append(own)
                    t[4].append(min(m, 1.0)), t[5].append(db[o] - 128.0)
                    if own is None:  # where its place lies on a usable-texel mask: read for each pattern
                        t[6].append(-1), t[7].append(0.0), t[8].append(0.0)
                    else:
                        mx = min(max(own[0] * GRID - 0.5, 0.0), GRID - 1.001)
                        my = min(max(own[1] * GRID - 0.5, 0.0), GRID - 1.001)
                        t[6].append(int(my) * GRID + int(mx)), t[7].append(mx - int(mx)), t[8].append(my - int(my))
            self._spots = spots
        got = {}
        for (r, alt), (O, X, Y, OWN, MM, DL, MI, MX, MY) in sorted(self._spots.items()):
            if tables[r] is None or (alt and tables[alt] is not None):
                continue
            tab, at = tables[r], sm.at
            us = tab[6]
            for k in range(len(O)):
                i = MI[k]
                if i >= 0:  # its own place, where usable
                    fx, fy = MX[k], MY[k]
                    if (us[i] * (1 - fx) + us[i + 1] * fx) * (1 - fy) + \
                            (us[i + GRID] * (1 - fx) + us[i + GRID + 1] * fx) * fy >= 0.5:
                        u, v = OWN[k]
                        got[O[k]] = (u, v, MM[k], DL[k])
                        continue
                u, v = at(tab, r, X[k], Y[k])
                got[O[k]] = (u, v, MM[k], DL[k])
        out = array("i"), array("f"), array("f"), array("f"), array("f")
        for o in sorted(got):
            u, v, m, d = got[o]
            out[0].append(o), out[1].append(u), out[2].append(v), out[3].append(m), out[4].append(d)
        return out

    def decal_band(self, placements, hits, open_, dd):
        """band() of a paint's pictures (placements: (Decal, T, fT, cT, size, flip, normal, depth reach); hits:
        (texel of the ship's own picture, its place 0 or 1, placement) it took; open_: per texel, 255 where a picture
        may go, its unused border filled; dd: as coat_band's): the covered texels each picture reaches, at this size,
        each with its place on the paint's picture between its corners()."""
        from array import array
        f, w, h, W, P, cov = self.f, self.w, self.h, self.W, self.P, self.cov
        todo = {}
        for i, inst, pid in hits:
            todo[i] = (inst, pid)
        db, ob = self._big(dd), self._big(open_)  # 2.13.9: only where a picture may go (seams are, kept parts not)
        for i, (inst, pid) in list(todo.items()):  # and the texels round: their parts inside the outline
            y, x = divmod(i, w)
            for n in (i - 1 if x else -1, i + 1 if x < w - 1 else -1, i - w if y else -1, i + w if y < h - 1 else -1,
                      i - w - 1 if x and y else -1, i - w + 1 if x < w - 1 and y else -1,
                      i + w - 1 if x and y < h - 1 else -1, i + w + 1 if x < w - 1 and y < h - 1 else -1):
                if n >= 0 and n not in todo and open_[n]:
                    todo[n] = (inst, pid)
        got = {}
        for i, (inst, pid) in todo.items():
            d, T, fT, cT, s, flip, nT, deep = placements[pid]
            fx, fy, fz = fT[0] / s, fT[1] / s, fT[2] / s
            cx, cy, cz = flip * cT[0] / s, flip * cT[1] / s, flip * cT[2] / s
            ax, ay, az = nT
            cn, cell = d.corners(), d.cell
            y, x = divmod(i, w)
            for oy in range(y * f, y * f + f):
                for o in range(oy * W + x * f, oy * W + x * f + f):
                    if not cov[o] or not ob[o]:
                        continue
                    for j in ((6, 0) if inst else (0, 6)) if cov[o] == 2 else (0,):  # 2.13.9: whichever of its
                        dx, dy, dz = P[j][o] - T[0], P[j + 1][o] - T[1], P[j + 2][o] - T[2]  # places is under it
                        if P[j + 3][o] * ax + P[j + 4][o] * ay + P[j + 5][o] * az > 0.15 and \
                                abs(dx * ax + dy * ay + dz * az) < deep:  # (not facing away, nor another surface)
                            break
                    else:
                        continue
                    gu = (dx * fx + dy * fy + dz * fz) / cell
                    gv = (dx * cx + dy * cy + dz * cz) / cell
                    cu, cv = math.floor(gu), math.floor(gv)
                    tu, tv = gu - cu, gv - cv
                    mass = su = sv = 0.0
                    pts = []
                    for c, wt in (((cu, cv), (1 - tu) * (1 - tv)), ((cu + 1, cv), tu * (1 - tv)),
                                  ((cu, cv + 1), (1 - tu) * tv), ((cu + 1, cv + 1), tu * tv)):
                        q = cn.get(c)
                        if q is not None:
                            mass += wt
                            su += q[0] * wt
                            sv += q[1] * wt
                            pts.append((wt, q))
                    if mass < 1e-6:
                        continue
                    us = [q[0] for _, q in pts]
                    vs = [q[1] for _, q in pts]
                    if max(us) - min(us) > SEAM or max(vs) - min(vs) > SEAM:
                        got[o] = max(pts)[1]
                    else:
                        got[o] = (su / mass, sv / mass)
        for _ in range(4):  # 2.13.9: a crease of the hull turned from a picture (up to 7 texels) takes it across
            add = {}
            for o, (u0, v0) in got.items():
                for step in (1, -1, W, -W):
                    n = o + step
                    if n in got or n in add or not 0 <= n < len(cov) or not cov[n] or not ob[n] or \
                            (step in (1, -1) and n // W != o // W):
                        continue
                    for j in (2, 3, 4, 5, 6, 7, 8):
                        q = got.get(o + step * j)
                        if q is not None:
                            if abs(q[0] - u0) + abs(q[1] - v0) < 0.03:
                                add[n] = (u0 + (q[0] - u0) / j, v0 + (q[1] - v0) / j)
                            break
            if not add:
                break
            got.update(add)
        out = array("i"), array("f"), array("f"), array("f"), array("f")
        for o in sorted(got):
            out[0].append(o), out[1].append(got[o][0]), out[2].append(got[o][1]), out[3].append(ob[o] / 255.0)
            out[4].append(db[o] - 128.0)
        return out


_CLAMP = bytes(min(255, max(0, v - 256)) for v in range(1024))


def apply(R, G, B, bd, paint, art=None):
    """The paint's picture (w, h, r, g, b planes) sampled smoothly onto planes R, G, B (bytearrays) where an Hi band
    bd reaches, with the ship's panel detail; its edges blended into what is there. art: paint_alpha() of the
    paint's pictures, sampled as smoothly."""
    pw, ph, PR, PG, PB = paint.w, paint.h, paint.r, paint.g, paint.b
    CL = _CLAMP
    art, cover = art if art is not None else (None, None)
    SF = GRID * FINE
    keep = 0.35 if art is not None else 0.7  # 2.13.9: the hull's panel detail under a picture softened (its dark
    for p, su, sv, m, d in zip(*bd):         # mesh and seams broke the pictures up)
        d *= keep
        if art is not None:  # its cover, from the fine one
            x, y = (su * GRID + GRID) * FINE - 0.5, (sv * GRID + GRID) * FINE - 0.5
            x0, y0 = int(x), int(y)
            fx, fy = x - x0, y - y0
            x0 %= SF
            y0 %= SF
            x1 = x0 + 1 if x0 + 1 < SF else 0
            r0, r1 = y0 * SF, (y0 + 1 if y0 + 1 < SF else 0) * SF
            t = ((cover[r0 + x0] * (1 - fx) + cover[r0 + x1] * fx) * (1 - fy) +
                 (cover[r1 + x0] * (1 - fx) + cover[r1 + x1] * fx) * fy) / 255.0
            t = min(max((t - 0.3) / 0.4, 0.0), 1.0)  # 2.13.9: a crisp edge where the picture's own (four times
            m *= t * t * (3.0 - 2.0 * t)              # smaller, enlarged) was a blur
            if m < 0.004:
                continue
        x, y = su * pw + pw - 0.5, sv * ph + ph - 0.5
        x0, y0 = int(x), int(y)
        fx, fy = x - x0, y - y0
        x0 %= pw
        y0 %= ph
        x1 = x0 + 1 if x0 + 1 < pw else 0
        y1 = y0 + 1 if y0 + 1 < ph else 0
        r0, r1 = y0 * pw, y1 * pw
        a, b, c, e = r0 + x0, r0 + x1, r1 + x0, r1 + x1
        w3 = fx * fy
        w1, w2 = fx - w3, fy - w3
        w0 = 1.0 - fx - fy + w3
        if art is not None:  # 2.13.9: the picture's own texels only (its colour to its edge, not the coat's)
            g0, g1 = y0 * GRID // ph * GRID, y1 * GRID // ph * GRID
            k0, k1 = x0 * GRID // pw, x1 * GRID // pw
            a0, a1, a2, a3 = w0 * art[g0 + k0], w1 * art[g0 + k1], w2 * art[g1 + k0], w3 * art[g1 + k1]
            s = a0 + a1 + a2 + a3
            if s > 1e-4:
                w0, w1, w2, w3 = a0 / s, a1 / s, a2 / s, a3 / s
        r = PR[a] * w0 + PR[b] * w1 + PR[c] * w2 + PR[e] * w3 + d
        g = PG[a] * w0 + PG[b] * w1 + PG[c] * w2 + PG[e] * w3 + d
        bl = PB[a] * w0 + PB[b] * w1 + PB[c] * w2 + PB[e] * w3 + d
        if m < 0.999:
            q = R[p]
            r = q + (r - q) * m
            q = G[p]
            g = q + (g - q) * m
            q = B[p]
            bl = q + (bl - q) * m
        R[p] = CL[int(r + 256.5)]
        G[p] = CL[int(g + 256.5)]
        B[p] = CL[int(bl + 256.5)]
