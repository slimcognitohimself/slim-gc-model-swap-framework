"""Model Swap Framework 3.5.0: Up Your Arsenal's double-edged lightsaber (the wrench its cheats menu gives) as a wrench
for Going Commando's Wrench Swap, in its Standard, Gold and Platinum finishes.

UYA spawns it on the wrench (wrench_update: class 7042 while wrench_attachment_enabled) and draws it in two parts
(rac3-decomp, bolt_shot_update.c): its model, which is the hilt alone, and the blades, drawn each frame with fx_beam
(wrench_blade_draw). So the hilt comes from the player's own Up Your Arsenal (OpenRAC's extraction), and the blades are
made here from UYA's numbers:
  - blade A toward the hilt's point 1 side, 2.0 world units long; blade B toward its point 3 side, 1.75
    (wrench_blade_update's lengths while not swinging). 3.5.2: in UYA each beam starts at the far end of the hilt and runs
    through it (the glow around the handle in the user's UYA screenshot, and its blade ends: 1.5 and 1.55 units showing,
    against 1.59 and 1.34 this way and 2.0 and 1.75 from the near ends), so here each blade is what shows: from the near
    end, its length less the hilt's (0.41), none of it over the handle (the user's choice);
  - a white core 0.035 wide (colour 0x6FFFFFFF) inside a glow 0.08 wide (0x7F96006B: RGB 6B 00 96), one picture of
    both beams across the blade, on three crossed planes (a beam always faces the camera; three planes look round);
  - Gold and Platinum: the glow in the finishes' colours (the Gold weapons' D9A122; Platinum C0D4FF) and the hilt's
    picture in the finish, as the menu's pictures (finish_colour in the mod).
The blades' vertices are glow vertices (_LIGHT_SLOT -2): the mod gives the wrench the glow mode with a neutral glow
colour (0x80808080), so the port draws them unlit, in the picture's own colours.
Sizes: moby_7042.glb's units x its class scale x 0.3 (the moby's scale, wrench_blade_update; wrench_blade_scale taken
as 1) are world units; Going Commando's wrench (class 71) draws its model x 0.2083. Pure Python."""
import glob
import math
import os
from pathlib import Path

import msf_colours as mc
import msf_parts as mp

CLASS = 7042
UYA_SCALE = 0.03352366387844086 * 0.3      # world units in a unit of moby_7042.glb
GC_SCALE = 0.2083333283662796               # world units in a unit of Going Commando's wrench model
F = UYA_SCALE / GC_SCALE
BLADES = ((0, 1, 2.0), (2, 3, 1.75))        # (near end, toward point, world length from the far end)
CORE, GLOW = 0.035, 0.08                    # the beams' widths, world units
CORE_A, GLOW_A = 0x6F / 128.0, 0x7F / 128.0
FINISH_GLOW = ((0x6B, 0x00, 0x96), (0xD9, 0xA1, 0x22), (0xC0, 0xD4, 0xFF))
TEX_W, TEX_H = 32, 16


def find_model(port):
    """moby_7042.glb in the player's extracted Up Your Arsenal: beside Going Commando's (port .../rac2/data/port/<disc>/
    level_NN), else in the usual OpenRAC folder. Its level folder, or None."""
    places = [str(port.parents[4] / "rac3" / "data" / "port" / "*")] if port and len(port.parents) > 4 else []
    places.append(str(Path(os.path.expanduser("~")) / "OpenRAC" / "*" / "rac3" / "data" / "port" / "*"))
    for place in places:
        for root in sorted(glob.glob(place)):
            for level in sorted(glob.glob(str(Path(root) / "level_*"))):
                if Path(level, "mobys", f"moby_{CLASS}.glb").is_file():
                    return Path(level)
    return None


def _qmul(q, v):
    x, y, z, w = q
    tx, ty, tz = 2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])
    return (v[0] + w * tx + y * tz - z * ty, v[1] + w * ty + z * tx - x * tz, v[2] + w * tz + x * ty - y * tx)


def joint_places(glb):
    """Each skin joint's place in the model (its nodes' translation, rotation and scale down from the root)."""
    nodes, joints = glb.doc["nodes"], glb.doc["skins"][0]["joints"]
    parent = {}
    for k, n in enumerate(nodes):
        for c in n.get("children", []):
            parent[c] = k

    def place(k, v):
        while k is not None:
            n = nodes[k]
            s = n.get("scale", [1, 1, 1])
            v = _qmul(n.get("rotation", [0, 0, 0, 1]), (v[0] * s[0], v[1] * s[1], v[2] * s[2]))
            t = n.get("translation", [0, 0, 0])
            v = (v[0] + t[0], v[1] + t[1], v[2] + t[2])
            k = parent.get(k)
        return v
    return [place(j, (0.0, 0.0, 0.0)) for j in joints]


def _unit(v):
    n = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / n for c in v)


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def blade_picture(glow):
    """The two beams across the blade (u: 0 and 1 its edges), fading out over its last eighth (v: 1 its tip)."""
    px = bytearray()
    for y in range(TEX_H):
        tip = min(1.0, (TEX_H - 0.5 - y) / 2.0)
        for x in range(TEX_W):
            d = abs((x + 0.5) / TEX_W - 0.5) * 2.0            # 0 the middle, 1 the edge
            ag = max(0.0, 1.0 - d) ** 1.6 * GLOW_A
            dc = d * GLOW / CORE
            ac = max(0.0, 1.0 - dc) ** 1.2 * CORE_A
            add = [min(1.0, glow[c] / 255.0 * ag + ac) for c in range(3)]  # the two beams added, as UYA draws them
            a = min(1.0, max(ag, ac))
            rgb = [int(min(255, round(255 * add[c] / a))) if a > 0 else 0 for c in range(3)]
            px += bytes(rgb) + bytes([int(round(255 * a * tip))])
    return mc.rgba_png(TEX_W, TEX_H, bytes(px))


def hilt_picture(src, finish):
    """The hilt's picture (8-bit paletted) in a finish: Gold, its lightness in gold; Platinum, grey and lighter."""
    png = mc.Paletted.read(src)
    if finish:
        pal = []
        for r, g, b in png.palette:
            l = (r * 3 + g * 6 + b) // 10
            if finish == 1:
                c = (l * 0xD9 // 160, l * 0xA1 // 160, l * 0x22 // 160)
            else:
                c = (60 + l * 3 // 4,) * 3
            pal.append(tuple(min(255, v) for v in c))
        png.palette = pal
    return png.png()


def blade_parts(points, uri):
    """Each blade's three crossed planes (in Going Commando's wrench units), as one part; and the blades for the mod's
    trails: (base, direction, length) each."""
    pos, nrm, uv, slot, tris, info = [], [], [], [], [], []
    h = GLOW / GC_SCALE / 2.0
    hilt = math.sqrt(sum((points[2][k] - points[0][k]) ** 2 for k in range(3))) * UYA_SCALE  # world units between its ends
    for a, b, length in BLADES:
        base = tuple(c * F for c in points[a])
        d = _unit(tuple(points[b][k] - points[a][k] for k in range(3)))
        L = (length - hilt) / GC_SCALE
        tip = tuple(base[k] + d[k] * L for k in range(3))
        e1 = _unit(_cross(d, (0.0, 0.0, 1.0) if abs(d[2]) < 0.9 else (1.0, 0.0, 0.0)))
        e2 = _cross(d, e1)
        for k in range(3):
            t = math.pi * k / 3.0
            w = tuple(math.cos(t) * e1[i] + math.sin(t) * e2[i] for i in range(3))
            n = _cross(d, w)
            at = len(pos)
            for p, u, v in ((base, -1, 0.0), (base, 1, 0.0), (tip, -1, 1.0), (tip, 1, 1.0)):
                pos.append(tuple(p[i] + u * h * w[i] for i in range(3)))
                nrm.append(n)
                uv.append(((u + 1) / 2.0, v))
                slot.append((-2.0,))
            tris += [(at, at + 1, at + 2), (at + 2, at + 1, at + 3)]
        info.append(base + d + (L,))
    material = {"name": "saber_blade", "alphaMode": "BLEND", "doubleSided": True,
                "pbrMetallicRoughness": {"metallicFactor": 0, "roughnessFactor": 1}}
    part = {"metal": False, "uri": uri, "material": material, "tris": tris,
            "attrs": {"POSITION": (pos, 5126, "VEC3", False), "NORMAL": (nrm, 5126, "VEC3", False),
                      "TEXCOORD_0": (uv, 5126, "VEC2", False), "_LIGHT_SLOT": (slot, 5126, "SCALAR", False)}}
    return part, info


def build(port, out, cat, log):
    """imports/mobys/saber_<finish>.glb with its pictures, and the catalogue's saber lines. False when the player's Up Your
    Arsenal (or its lightsaber) isn't there."""
    level = find_model(port)
    if not level:
        log("Lightsaber: Up Your Arsenal's extracted levels (or its lightsaber, class 7042) not found: left out")
        return False
    glb = mp.Glb.read(level / "mobys" / f"moby_{CLASS}.glb")
    hilt = glb.prims()
    if len(hilt) != 1 or not hilt[0]["uri"] or not (level / "textures" / hilt[0]["uri"].rsplit("/", 1)[-1]).is_file():
        log("Lightsaber: its model isn't as expected: left out")
        return False
    src = level / "textures" / hilt[0]["uri"].rsplit("/", 1)[-1]
    points = joint_places(glb)
    if len(points) < 4:
        log("Lightsaber: its model has no blade points: left out")
        return False
    h = hilt[0]
    values = h["attrs"]["POSITION"][0]
    h = dict(h, attrs=dict(h["attrs"], POSITION=([tuple(c * F for c in v) for v in values],) + tuple(h["attrs"]["POSITION"][1:])))
    info = None
    for f in range(3):
        (out / "textures" / f"saber_hilt_{f}.png").write_bytes(hilt_picture(src, f))
        (out / "textures" / f"saber_blade_{f}.png").write_bytes(blade_picture(FINISH_GLOW[f]))
        blades, info = blade_parts(points, f"../textures/saber_blade_{f}.png")
        w = mp._Writer()
        prims = [w.primitive(dict(h, uri=f"../textures/saber_hilt_{f}.png",
                                  material=dict(h["material"], name=f"saber_hilt_{f}")), False),
                 w.primitive(blades, True)]
        doc = {"scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": f"saber_{f}", "mesh": 0}],
               "meshes": [{"primitives": prims}]}
        (out / "mobys" / f"saber_{f}.glb").write_bytes(w.glb(doc))
        cat.files += [f"mobys/saber_{f}.glb", f"textures/saber_hilt_{f}.png", f"textures/saber_blade_{f}.png"]
        cat.lines.append(f"saber|{f}|imports/mobys/saber_{f}.glb")
    cat.lines.append("saber_blades|" + "|".join("%.4f" % v for b in info for v in b))
    log("Lightsaber: made from Up Your Arsenal's (Standard, Gold, Platinum)")
    return True
