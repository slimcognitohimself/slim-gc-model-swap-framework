"""Model Swap Framework: looks taken apart and put back together, as .glb files of OpenRAC's port.

A look of Ratchet is one skinned mesh on his 111-joint skeleton (the same in Going Commando and Up
Your Arsenal). Its head is every triangle whose three vertices hang mostly on joint 8 or below it;
a helmet is a class of its own drawn as the game's helmet piece (class 1290), so a look is kept
whole, headless, or with another head. Pure Python: OpenRAC's own Python runs it."""
import json
import struct

HEAD_JOINT = 8
NECK_JOINT = 6        # where the game's helmet sits (its attach point 4), joint 8 turning it
NECK_DROP = 0.63      # a headless body keeps the head's triangles this far below joint 8: the neck
SCALE = 0.1458333283662796

_FMT = {5126: "f", 5125: "I", 5123: "H", 5121: "B", 5122: "h", 5120: "b"}
_COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def _pad(data, fill):
    return data + fill * (-len(data) % 4)


class Glb:
    """A .glb as the port writes it: one buffer, an accessor and a buffer view per attribute."""

    def __init__(self, data):
        n = struct.unpack_from("<I", data, 12)[0]
        self.doc = json.loads(data[20:20 + n])
        at = 20 + n
        self.bin = data[at + 8:at + 8 + struct.unpack_from("<I", data, at)[0]] if at < len(data) else b""

    @classmethod
    def read(cls, path):
        with open(path, "rb") as f:
            return cls(f.read())

    def accessor(self, i):
        """(values as tuples, componentType, type, normalized)."""
        a = self.doc["accessors"][i]
        view = self.doc["bufferViews"][a["bufferView"]]
        c, n = _FMT[a["componentType"]], _COUNT[a["type"]]
        size = struct.calcsize("<" + c) * n
        stride = view.get("byteStride", size)
        base = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        unpack = struct.Struct("<" + c * n).unpack_from
        values = [unpack(self.bin, base + k * stride) for k in range(a["count"])]
        return values, a["componentType"], a["type"], a.get("normalized", False)

    def skeleton_parents(self):
        """Parent of each skin joint (by its index in the skin), -1 for the root."""
        joints = self.doc["skins"][0]["joints"]
        index = {node: k for k, node in enumerate(joints)}
        parents = [-1] * len(joints)
        for node in joints:
            for child in self.doc["nodes"][node].get("children", []):
                if child in index:
                    parents[index[child]] = index[node]
        return parents

    def bind_position(self, joint):
        """The joint's place in the bind pose (the port's joints carry no rotation there)."""
        joints = self.doc["skins"][0]["joints"]
        parents = self.skeleton_parents()
        x = y = z = 0.0
        while joint >= 0:
            t = self.doc["nodes"][joints[joint]].get("translation", [0, 0, 0])
            x, y, z = x + t[0], y + t[1], z + t[2]
            joint = parents[joint]
        return x, y, z

    def prims(self):
        """Each primitive as a part: {"metal", "uri", "attrs": {name: accessor}, "tris"}."""
        out = []
        for node in self.doc["nodes"]:
            if "mesh" not in node:
                continue
            metal = node.get("name", "").endswith("_metal")
            for p in self.doc["meshes"][node["mesh"]]["primitives"]:
                material = self.doc["materials"][p["material"]]
                tex = material.get("pbrMetallicRoughness", {}).get("baseColorTexture", {}).get("index")
                uri = self.doc["images"][self.doc["textures"][tex]["source"]]["uri"] if tex is not None else None
                flat = [v[0] for v in self.accessor(p["indices"])[0]]
                out.append({"metal": metal, "uri": uri, "material": material,
                            "attrs": {k: self.accessor(v) for k, v in p["attributes"].items()},
                            "tris": [tuple(flat[k:k + 3]) for k in range(0, len(flat) - 2, 3)]})
        return out


def head_joints(glb):
    parents = glb.skeleton_parents()
    head = {HEAD_JOINT}
    grown = True
    while grown:
        grown = False
        for k, p in enumerate(parents):
            if p in head and k not in head:
                head.add(k)
                grown = True
    return head


def split(prims, head, neck=None):
    """(body, head) parts: a triangle is the head's when all three vertices hang mostly on it,
    unless all three are below `neck` (z): the neck, which a helmet's rim would leave open."""
    body_parts, head_parts = [], []
    for p in prims:
        joints, weights = p["attrs"]["JOINTS_0"][0], p["attrs"]["WEIGHTS_0"][0]
        z = [v[2] for v in p["attrs"]["POSITION"][0]]
        top = [j[max(range(4), key=lambda k: w[k])] for j, w in zip(joints, weights)]
        on = [all(top[v] in head for v in t) and not (neck is not None and all(z[v] < neck for v in t))
              for t in p["tris"]]
        for keep, dest in ((False, body_parts), (True, head_parts)):
            tris = [t for t, h in zip(p["tris"], on) if h == keep]
            if tris:
                dest.append(dict(p, tris=tris))
    return body_parts, head_parts


def compact(p):
    """The part with only the vertices its triangles use."""
    used = sorted({v for t in p["tris"] for v in t})
    where = {v: k for k, v in enumerate(used)}
    attrs = {name: ([a[0][v] for v in used],) + tuple(a[1:]) for name, a in p["attrs"].items()}
    return dict(p, attrs=attrs, tris=[tuple(where[v] for v in t) for t in p["tris"]])


def moved(p, dx, dy, dz, joint=None):
    """The part moved by (dx, dy, dz); with `joint`, every vertex hangs on it alone."""
    values = p["attrs"]["POSITION"][0]
    attrs = dict(p["attrs"], POSITION=([(x + dx, y + dy, z + dz) for x, y, z in values],) + tuple(p["attrs"]["POSITION"][1:]))
    if joint is not None:
        n = len(values)
        attrs["JOINTS_0"] = ([(joint, 0, 0, 0)] * n, 5121, "VEC4", False)
        attrs["WEIGHTS_0"] = ([(1.0, 0.0, 0.0, 0.0)] * n, 5126, "VEC4", False)
        attrs.pop("_LIGHT_SLOT", None)
    return dict(p, attrs=attrs)


def scaled(p, centre, k):
    """The part `k` times its size around `centre`."""
    values = p["attrs"]["POSITION"][0]
    pos = [tuple(centre[i] + (v[i] - centre[i]) * k for i in range(3)) for v in values]
    return dict(p, attrs=dict(p["attrs"], POSITION=(pos,) + tuple(p["attrs"]["POSITION"][1:])))


class _Writer:
    def __init__(self):
        self.bin = bytearray()
        self.accessors, self.views = [], []
        self.images, self.materials, self.textures = [], [], []

    def data(self, values, ctype, kind, normalized=False, target=None, bounds=False):
        c, n = _FMT[ctype], _COUNT[kind]
        pack = struct.Struct("<" + c * n).pack
        raw = b"".join(pack(*v) for v in values)
        self.bin += b"\0" * (-len(self.bin) % 4)
        view = {"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(raw)}
        if target:
            view["target"] = target
        self.views.append(view)
        self.bin += raw
        acc = {"bufferView": len(self.views) - 1, "componentType": ctype, "count": len(values), "type": kind}
        if normalized:
            acc["normalized"] = True
        if bounds and values:
            acc["min"] = [min(v[k] for v in values) for k in range(n)]
            acc["max"] = [max(v[k] for v in values) for k in range(n)]
        self.accessors.append(acc)
        return len(self.accessors) - 1

    def material(self, p):
        uri = p["uri"]
        for k, (u, m) in enumerate(self.materials):
            if u == uri and m.get("name") == p["material"].get("name"):
                return k
        m = json.loads(json.dumps(p["material"]))
        if uri is not None:
            if uri not in self.images:
                self.images.append(uri)
                self.textures.append({"source": len(self.images) - 1, "sampler": 0})
            m.setdefault("pbrMetallicRoughness", {})["baseColorTexture"] = {"index": self.images.index(uri)}
            m["name"] = uri.rsplit("/", 1)[-1][:-4]
        self.materials.append((uri, m))
        return len(self.materials) - 1

    def primitive(self, p, skinned):
        p = compact(p)
        attrs = {}
        for name, (values, ctype, kind, normalized) in p["attrs"].items():
            if not skinned and name in ("JOINTS_0", "WEIGHTS_0", "_LIGHT_SLOT"):
                continue
            attrs[name] = self.data(values, ctype, kind, normalized, 34962, name == "POSITION")
        n = len(p["attrs"]["POSITION"][0])
        flat = [(v,) for t in p["tris"] for v in t]
        indices = self.data(flat, 5125 if n > 65535 else 5123, "SCALAR", target=34963)
        return {"attributes": attrs, "indices": indices, "material": self.material(p), "mode": 4}

    def glb(self, doc):
        doc["asset"] = {"version": "2.0", "generator": "Model Swap Framework"}
        doc["accessors"], doc["bufferViews"] = self.accessors, self.views
        doc["buffers"] = [{"byteLength": len(self.bin)}]
        doc["images"] = [{"uri": u} for u in self.images]
        doc["textures"] = self.textures
        doc["materials"] = [m for _, m in self.materials]
        doc["samplers"] = [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}]
        for key in ("images", "textures", "samplers"):
            if not doc[key]:
                del doc[key]
        js = _pad(json.dumps(doc, separators=(",", ":")).encode(), b" ")
        bn = _pad(bytes(self.bin), b"\0")
        return (struct.pack("<III", 0x46546C67, 2, 28 + len(js) + len(bn)) + struct.pack("<II", len(js), 0x4E4F534A)
                + js + struct.pack("<II", len(bn), 0x004E4942) + bn)


def write_flight_piece(path, parts, name):
    """A helmet's `parts` (on his skeleton) as glTF entries the mod adds to a look's own for the flight between planets
    (MSF 2.5.19): `path`.bin their data, `path`.txt their entries a line per list, numbered from the look's (@A an
    accessor, @V a buffer view, @M a material, @T a texture, @I an image, @H a mesh, @B the buffer; the look's skin)."""
    import re
    w = _Writer()
    meshes, nodes = [], []
    for metal in (False, True):
        prims = [w.primitive(p, True) for p in parts if p["metal"] == metal and p["tris"]]
        if prims:
            meshes.append({"primitives": prims})
            nodes.append({"name": name + ("_metal" if metal else ""), "mesh": "@H%d" % (len(meshes) - 1), "skin": 0})
    for a in w.accessors:
        a["bufferView"] = "@V%d" % a["bufferView"]
    for v in w.views:
        v["buffer"] = "@B"
    for m in meshes:
        for q in m["primitives"]:
            q["attributes"] = {k: "@A%d" % v for k, v in q["attributes"].items()}
            q["indices"], q["material"] = "@A%d" % q["indices"], "@M%d" % q["material"]
    mats = [m for _, m in w.materials]
    for m in mats:
        t = m.get("pbrMetallicRoughness", {}).get("baseColorTexture")
        if t:
            t["index"] = "@T%d" % t["index"]
    lists = {"accessors": w.accessors, "bufferViews": w.views, "materials": mats,
             "textures": [dict(t, source="@I%d" % t["source"]) for t in w.textures],
             "images": [{"uri": u} for u in w.images], "meshes": meshes, "nodes": nodes}
    unquote = re.compile(r'"(@[A-Z][0-9]*)"')
    text = "".join(k + "=" + unquote.sub(r"\1", json.dumps(v, separators=(",", ":"))[1:-1]) + "\n"
                   for k, v in lists.items() if v)
    bn = _pad(bytes(w.bin), b"\0")
    with open(str(path) + ".bin", "wb") as f:
        f.write(bn)
    with open(str(path) + ".txt", "w", encoding="ascii", newline="\n") as f:
        f.write(f"bin={len(bn)}\nnodecount={len(nodes)}\n" + text)


def write_class(path, skeleton, parts, name):
    """A look: `parts` on `skeleton`'s joints (a Glb of Ratchet), main mesh and metal mesh."""
    w = _Writer()
    nodes = [dict(n) for n in skeleton.doc["nodes"] if "mesh" not in n]
    if len(nodes) != len(skeleton.doc["skins"][0]["joints"]):
        raise ValueError("unexpected skeleton layout")
    ibm = w.data(*skeleton.accessor(skeleton.doc["skins"][0]["inverseBindMatrices"])[:3])
    meshes, scene = [], [0]
    for metal in (False, True):
        prims = [w.primitive(p, True) for p in parts if p["metal"] == metal and p["tris"]]
        if prims:
            meshes.append({"primitives": prims})
            nodes.append({"name": name + ("_metal" if metal else ""), "mesh": len(meshes) - 1, "skin": 0})
            scene.append(len(nodes) - 1)
    doc = {"scene": 0, "scenes": [{"nodes": scene}], "nodes": nodes, "meshes": meshes,
           "skins": [{"inverseBindMatrices": ibm, "joints": list(range(len(skeleton.doc["skins"][0]["joints"])))}]}
    with open(path, "wb") as f:
        f.write(w.glb(doc))
