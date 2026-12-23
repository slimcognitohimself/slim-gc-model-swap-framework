"""Model Swap Framework: Ratchet: Deadlocked's armors on Going Commando's Ratchet. Pure Python.

Deadlocked keeps each armor as a whole model on a skeleton of its own (107 joints, the same in all of them):
the armor file's (multiplayer and co-op colours, with the full helmets as extra parts) and, in the cutscene
data, a finer model of each with the single-player texture. Its joints are Going Commando's in another order
and other proportions, with no tail, so a model is moved onto his 111-joint skeleton joint by joint: each of
its joints has a place on his (MAIN below, the joints between them following their own), and each vertex
keeps its distance from the joints it hangs on, at his size, there. Both games' bind poses are positions
only (no turns), so that is all a joint carries."""
import math

import msf_parts as mp

# Deadlocked joint -> Going Commando joint, for the joints the shape follows (spine, neck, head, arms,
# fingers, legs). Every other joint hangs on its nearest listed ancestor there.
MAIN = {4: 1, 7: 3, 8: 4, 9: 5, 10: 6, 11: 7, 12: 8,
        51: 72, 52: 73, 54: 74, 55: 75, 56: 76, 58: 77, 59: 78, 60: 79, 61: 80, 62: 81, 63: 82,
        64: 83, 65: 84, 66: 85, 67: 86, 68: 87, 69: 88, 70: 89, 71: 90,
        73: 52, 74: 53, 76: 54, 77: 55, 78: 56, 80: 57, 81: 58, 82: 59, 83: 60, 84: 61, 85: 62,
        86: 63, 87: 64, 88: 65, 89: 66, 90: 67, 91: 68, 92: 69, 93: 70,
        97: 98, 98: 99, 99: 100, 100: 101, 101: 102, 102: 92, 103: 93, 104: 94, 105: 95, 106: 96}
# Joints on another chain than their parent's in Deadlocked: the shoulder pads (on the chest there) move
# with his collarbones.
EXTRA = {95: 51, 96: 73}
DL_HEAD = 12       # Deadlocked's head joint: every joint below it is his face (left out: his own head goes on)
DL_JOINTS = 107


def joints_of(glb):
    """(parents, bind positions) of a .glb's skeleton."""
    parents = glb.skeleton_parents()
    return parents, [glb.bind_position(j) for j in range(len(parents))]


# Each Deadlocked arm: (shoulder, joints along it, wrist). Its upper arm and elbow joints sit about half a unit in
# front of the arm (the same in every armor), so they go onto the line from the shoulder to the wrist, moved by
# ARM_OFFSET (x, z) to the middle of the arm. The offset is Marauder's arm's own (the middle of its arm pieces),
# used for every armor: the skeleton is the same in all, and an armor's own middle (Avenger's raised by its
# forearm plates, 0.26 against Marauder's 0.13) put its forearm out of line with its wrist.
ARMS = ((52, (53, 54, 55), 56), (74, (75, 76, 77), 78))
ARM_OFFSET = (-0.095, 0.134)


def straightened(dl_pos, prims=()):
    """Deadlocked's bind positions with each arm's joints, shoulder to elbow, on the line from the shoulder to the
    wrist, moved by ARM_OFFSET (its wrist and hand as they are). `prims` is no longer read."""
    pos = [tuple(p) for p in dl_pos]
    for top, mid, end in ARMS:
        if end >= len(pos):
            continue
        a, b = pos[top], pos[end]
        line = lambda y: (a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]), a[2] + (b[2] - a[2]) * (y - a[1]) / (b[1] - a[1]))
        for j in (top,) + mid:
            x, z = line(pos[j][1])
            pos[j] = (x + ARM_OFFSET[0], pos[j][1], z + ARM_OFFSET[1])
    return pos


def size_ratio(dl_pos, gc_pos):
    """How many of his units one of Deadlocked's is: hips to head."""
    return (gc_pos[8][2] - gc_pos[1][2]) / (dl_pos[DL_HEAD][2] - dl_pos[4][2])


def placement(dl_parents, dl_pos, gc_pos, k):
    """Each Deadlocked joint's place on his skeleton and the joint of his it hangs on."""
    where, joint = {}, {}

    def place(j):
        if j in where:
            return
        if j in MAIN:
            where[j], joint[j] = gc_pos[MAIN[j]], MAIN[j]
            return
        a = EXTRA.get(j, dl_parents[j])
        if a < 0:
            where[j], joint[j] = (0.0, 0.0, 0.0), 0
            return
        place(a)
        where[j] = tuple(where[a][i] + (dl_pos[j][i] - dl_pos[a][i]) * k for i in range(3))
        joint[j] = joint[a]

    for j in range(len(dl_parents)):
        place(j)
    return where, joint


def below(parents, top):
    """A joint and every joint under it."""
    out, grown = {top}, True
    while grown:
        grown = False
        for j, p in enumerate(parents):
            if p in out and j not in out:
                out.add(j)
                grown = True
    return out


def moved_on(prims, dl_parents, dl_pos, gc_pos, k=None):
    """Deadlocked parts on his skeleton: each vertex at the weighted sum of its joints' places plus its own
    distance from each, at his size; its weights on his joints (up to four, as the port draws)."""
    dl_pos = straightened(dl_pos, prims)
    k = k or size_ratio(dl_pos, gc_pos)
    where, joint = placement(dl_parents, dl_pos, gc_pos, k)
    out = []
    for p in prims:
        pos, joints, weights = p["attrs"]["POSITION"][0], p["attrs"]["JOINTS_0"][0], p["attrs"]["WEIGHTS_0"][0]
        new_pos, new_j, new_w = [], [], []
        for v, js, ws in zip(pos, joints, weights):
            total = sum(ws) or 1.0
            x = [0.0, 0.0, 0.0]
            on = {}
            for j, w in zip(js, ws):
                if w <= 0:
                    continue
                w /= total
                for i in range(3):
                    x[i] += w * (where[j][i] + (v[i] - dl_pos[j][i]) * k)
                on[joint[j]] = on.get(joint[j], 0.0) + w
            if not on:
                on = {joint[js[0]]: 1.0}
            top = sorted(on.items(), key=lambda t: -t[1])[:4]
            s = sum(w for _, w in top)
            top = [(j, w / s) for j, w in top] + [(0, 0.0)] * (4 - len(top))
            new_pos.append(tuple(x))
            new_j.append(tuple(j for j, _ in top))
            new_w.append(tuple(w for _, w in top))
        attrs = dict(p["attrs"])
        attrs["POSITION"] = (new_pos,) + tuple(p["attrs"]["POSITION"][1:])
        attrs["JOINTS_0"] = (new_j, 5121, "VEC4", False)
        attrs["WEIGHTS_0"] = (new_w, 5126, "VEC4", False)
        attrs.pop("_LIGHT_SLOT", None)
        out.append(dict(p, attrs=attrs))
    return out


ARM_JOINTS = (range(51, 73), range(73, 95))  # Deadlocked's arms (left, right): collarbone to fingertips


def arms_like(prims, like, cell=0.25):
    """Parts whose arms bend as Marauder's do (`like`, Marauder's cutscene model, on the same skeleton): each arm
    vertex takes Deadlocked's own weights of Marauder's nearest arm vertex on the same arm. The armors share one
    skeleton but each weights its own arm pieces, and only Marauder's lined his forearm up with his wrist in
    Going Commando's poses (Avenger's elbow plate, on the elbow joint up past the elbow, folded into his arm)."""
    top = lambda js, ws: js[max(range(4), key=lambda k: ws[k])]
    side = lambda j: next((n for n, r in enumerate(ARM_JOINTS) if j in r), -1)
    at = lambda v: tuple(math.floor(c / cell) for c in v)
    grid = {}
    for p in like:
        P, J, W = p["attrs"]["POSITION"][0], p["attrs"]["JOINTS_0"][0], p["attrs"]["WEIGHTS_0"][0]
        for i in {i for t in p["tris"] for i in t}:
            s = side(top(J[i], W[i]))
            if s >= 0:
                grid.setdefault((s,) + at(P[i]), []).append((P[i], tuple(J[i]), tuple(W[i])))
    out = []
    for p in prims:
        P, J, W = p["attrs"]["POSITION"][0], p["attrs"]["JOINTS_0"][0], p["attrs"]["WEIGHTS_0"][0]
        new_j, new_w = list(J), list(W)
        for i, v in enumerate(P):
            s = side(top(J[i], W[i]))
            if s < 0:
                continue
            (x, y, z), found, ring = at(v), [], 0
            while ring < 24 and (not found or ring < 2):
                for a in range(x - ring, x + ring + 1):
                    for b in range(y - ring, y + ring + 1):
                        for c in range(z - ring, z + ring + 1):
                            if max(abs(a - x), abs(b - y), abs(c - z)) == ring:
                                found += grid.get((s, a, b, c), ())
                ring += 1
            if found:
                q = min(found, key=lambda f: sum((f[0][k] - v[k]) ** 2 for k in range(3)))
                new_j[i], new_w[i] = q[1], q[2]
        out.append(dict(p, attrs=dict(p["attrs"], JOINTS_0=(new_j,) + tuple(p["attrs"]["JOINTS_0"][1:]),
                                      WEIGHTS_0=(new_w,) + tuple(p["attrs"]["WEIGHTS_0"][1:]))))
    return out


def body(dl_glb, gc_pos, gc_head, like=None):
    """A cutscene armor on his skeleton: its body without Deadlocked's head, with his head (gc_head). Its own
    weights, on his joints (MAIN): each piece bends where Deadlocked bends it, the shoulder pads stay on his
    collarbones (EXTRA); its arms as Marauder's (`like`, Marauder's cutscene model: arms_like). Any of the
    armor's own pieces on Deadlocked's head joints (Avenger's collar piece) stay, on his neck."""
    parents, pos = joints_of(dl_glb)
    face = below(parents, DL_HEAD)
    kept, head = mp.split(dl_glb.prims(), face)
    own = head_picture(head)
    collar = [dict(p, attrs=dict(p["attrs"], JOINTS_0=([(11, 0, 0, 0)] * len(p["attrs"]["POSITION"][0]), 5121, "VEC4", False),
                                 WEIGHTS_0=([(1.0, 0.0, 0.0, 0.0)] * len(p["attrs"]["POSITION"][0]), 5126, "VEC4", False)))
              for p in head if p["uri"] != own]
    if like is not None and like is not dl_glb:
        kept = arms_like(kept, like.prims())
    return moved_on(kept + collar, parents, pos, gc_pos) + list(gc_head)



def file_skin(dl_glb, gc_pos):
    """A skin only in the armor file (Ninja Ratchet: one model) on his skeleton, its own head and all (2.15.6, the
    user: its own unique head, as Deadlocked has it; 2.12.0-2.15.5 put his head under its hood and mask, which his
    muzzle came through): its own weights, on his joints (MAIN), at the body's size."""
    parents, pos = joints_of(dl_glb)
    return moved_on(dl_glb.prims(), parents, pos, gc_pos)

# Deadlocked's multiplayer skins (its online file: Import Looks' DL_MP) share one skeleton of 69 joints: its own
# without the face (joints 13-50). MP_TO_DL[n] is skin joint n's there, at the same place under the same parent
# (checked in all 21), but for the head joint, MP_HEAD_DROP lower.
MP_TO_DL = list(range(DL_HEAD + 1)) + list(range(51, DL_JOINTS))
MP_HEAD_DROP = 0.118


def mp_skin(glb, gc_pos):
    """A multiplayer skin on his skeleton as the armors are (body: arms straightened, each joint placed on his),
    with its own weights (Marauder's arms, arms_like, stretched their rigid pieces: Shellshock's gauntlets) and its
    own head, on his head joint; at the armors' size (the story skeleton's head height)."""
    mparents, mpos = joints_of(glb)
    parents, pos = [DL_HEAD] * DL_JOINTS, [tuple(mpos[DL_HEAD])] * DL_JOINTS  # the face's joints (none used)
    for n, j in enumerate(MP_TO_DL):
        parents[j] = MP_TO_DL[mparents[n]] if mparents[n] >= 0 else -1
        pos[j] = tuple(mpos[n])
    prims = []
    for p in glb.prims():
        js = p["attrs"]["JOINTS_0"]
        prims.append(dict(p, attrs=dict(p["attrs"], JOINTS_0=([tuple(MP_TO_DL[j] for j in v) for v in js[0]],)
                                        + tuple(js[1:]))))
    story = list(pos)
    story[DL_HEAD] = (pos[DL_HEAD][0], pos[DL_HEAD][1], pos[DL_HEAD][2] + MP_HEAD_DROP)
    return moved_on(prims, parents, pos, gc_pos, size_ratio(story, gc_pos))


def head_picture(head):
    """The picture most of Deadlocked's head is drawn with (his face's)."""
    count = {}
    for p in head:
        count[p["uri"]] = count.get(p["uri"], 0) + len(p["tris"])
    return max(count, key=count.get) if count else None


NECK_SIDES, NECK_RADIUS = 12, 0.45  # the neck under a Deadlocked helmet: a tube of his fur, from his neck joint
NECK_FROM, NECK_TO = -0.35, 0.55    # (7) to inside the helmet, below and above joint 7 (his units)


def neck(gc_pos, gc_head):
    """His neck under a Deadlocked helmet (whose rim is higher at the back than his collar): a tube of his fur
    around his neck joint, its bottom on joint 7 and its top on his head joint (8), so it turns with the helmet.
    Its picture: the lowest point's of his head's main part (the fur under his jaw)."""
    fur = max((p for p in gc_head if p["uri"] and "TEXCOORD_0" in p["attrs"]), key=lambda p: len(p["tris"]), default=None)
    if fur is None:
        return []
    P = fur["attrs"]["POSITION"][0]
    i = min({i for t in fur["tris"] for i in t}, key=lambda i: P[i][2])
    low = (P[i][2], fur, fur["attrs"]["TEXCOORD_0"][0][i])
    _, part, uv = low
    cx, cy, cz = gc_pos[7]
    pos, nrm, joints = [], [], []
    for ring, (dz, j) in enumerate(((NECK_FROM, 7), (NECK_TO, mp.HEAD_JOINT))):
        for k in range(NECK_SIDES):
            a = 2 * math.pi * k / NECK_SIDES
            pos.append((cx + NECK_RADIUS * math.cos(a), cy + NECK_RADIUS * math.sin(a), cz + dz))
            nrm.append((math.cos(a), math.sin(a), 0.0))
            joints.append((j, 0, 0, 0))
    tris = []
    for k in range(NECK_SIDES):
        a, b = k, (k + 1) % NECK_SIDES
        tris += [(a, b, NECK_SIDES + b), (a, NECK_SIDES + b, NECK_SIDES + a)]
    n = len(pos)
    attrs = {"POSITION": (pos,) + tuple(part["attrs"]["POSITION"][1:]),
             "NORMAL": (nrm,) + tuple(part["attrs"]["NORMAL"][1:]) if "NORMAL" in part["attrs"] else None,
             "TEXCOORD_0": ([uv] * n,) + tuple(part["attrs"]["TEXCOORD_0"][1:]),
             "JOINTS_0": (joints, 5121, "VEC4", False), "WEIGHTS_0": ([(1.0, 0.0, 0.0, 0.0)] * n, 5126, "VEC4", False)}
    return [dict(part, attrs={k: v for k, v in attrs.items() if v is not None}, tris=tris)]


def head_ratio(cut_glb, gc_pos, gc_head):
    """How much bigger his head is than Deadlocked's, beside their bodies (front to back and top to bottom)."""
    parents, pos = joints_of(cut_glb)
    face = below(parents, DL_HEAD)
    drawn = lambda parts: [p["attrs"]["POSITION"][0][i] for p in parts for t in p["tris"] for i in t]
    dl, gc = drawn(mp.split(cut_glb.prims(), face)[1]), drawn(gc_head)
    if not dl or not gc:
        return 1.0
    size = lambda vs, i: max(v[i] for v in vs) - min(v[i] for v in vs)
    return sum(size(gc, i) / size(dl, i) for i in (0, 2)) / 2 / size_ratio(pos, gc_pos)


def helmet(dl_glb, prims, gc_pos, fit=1.0):
    """An armor file's full helmet (its own extra part) on his head joint, at his size; fit: head_ratio, so it
    covers his head as it covers Deadlocked's."""
    parents, pos = joints_of(dl_glb)
    k = size_ratio(pos, gc_pos) * fit
    out = []
    for p in moved_on(prims, parents, pos, gc_pos, k):
        n = len(p["attrs"]["POSITION"][0])
        attrs = dict(p["attrs"], JOINTS_0=([(mp.HEAD_JOINT, 0, 0, 0)] * n, 5121, "VEC4", False),
                     WEIGHTS_0=([(1.0, 0.0, 0.0, 0.0)] * n, 5126, "VEC4", False))
        out.append(dict(p, attrs=attrs))
    return out
