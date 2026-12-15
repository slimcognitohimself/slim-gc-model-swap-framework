"""Model Swap Framework: Import Looks, by Slim Cognito (MIT).

Run "Import Looks.bat" (Windows) or "Import Looks.sh" (Linux, Steam Deck), in the installed mod's folder or anywhere. It asks for your own Ratchet & Clank 3 /
Up Your Arsenal disc image (.iso, NTSC or PAL) once, reads Ratchet's looks from it with OpenRAC's own editor,
lets you tick the ones you want, and writes them into the installed Model Swap Framework (its imports folder)
with every helmet of its Helmet option and the armors' colours. Nothing is sent anywhere.

    python import_looks.py --openrac <OpenRAC's openrac folder> [--all] [--mod <folder>] [--port <folder>]
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import msf_parts as mp  # noqa: E402
import msf_colours as mc  # noqa: E402
FIXES = mc.read_fixes(HERE / "texture_fixes.bin")  # textures cleaned up by hand (msf_colours)

MOD_ID = "rac2-model-swap-framework"
POOL = list(range(6009, 6020)) + list(range(6034, 6256))  # 6020-6032: wrench forms, ship hulls
COLOUR_POOL = list(range(6256, 8000))  # the armors' colour variants (no game class there)
# Up Your Arsenal: (hero pack, name, flags, its own helmet, that helmet is part of its mesh)
UYA = [(0, "Alpha Combat Suit", "-armor", None, False), (1, "Magnaplate", "-armor", "magnaplate", False),
       (2, "Adamantine", "-armor", "adamantine", False), (3, "Aegis Mark V", "-armor", "aegis", False),
       (4, "Infernox", "-armor", "infernox", True), (5, "Old School Ratchet", "", None, False),
       (8, "Buginoid", "", None, False), (9, "Brainius", "", None, False), (10, "Constructobot", "", None, False),
       (11, "Robo Rooster", "", None, False), (12, "Trooper", "", None, False), (13, "Robo", "", None, False)]
HELMETS = [("commando", "Commando Helmet"), ("carbonox", "Carbonox"), ("infernox", "Infernox"),
           ("magnaplate", "Magnaplate"), ("adamantine", "Adamantine"), ("aegis", "Aegis Mark V")]
GC_LOOKS = ["moby_0", "moby_6001", "moby_6002", "moby_6003", "moby_6004"]
# The size of the helmets made from the game's helmet model (class 1290: Magnaplate's, Adamantine's and
# the Commando Helmet worn over Carbonox) on his head, around his ear roots (so the ear holes stay on
# his ears): 1 is the model's own size.
HELMET_SIZE = 1.0
EAR_JOINT = 41
# How far those helmets are raised above where the game puts its own, in his model's units (his height is
# about 9.7): more moves them up.
HELMET_RAISE = 0.3


def find_mod(given):
    """The installed mod's folder: given, the one this tool is in, the launcher's plugins.json, its plugins."""
    def ours(p):
        try:
            return json.loads((Path(p) / "openrac-mod.json").read_text(encoding="utf-8")).get("id") == MOD_ID
        except (OSError, ValueError):
            return False
    if given:
        return Path(given) if ours(given) else None
    for p in (HERE.parent.parent, HERE.parent):
        if ours(p):
            return p
    home = Path(os.path.expanduser("~"))
    for plugins in glob.glob(str(home / "OpenRAC" / "*" / "rac2" / "data" / "plugins")):
        try:
            found = []
            def walk(o):
                if isinstance(o, dict):
                    for v in o.values():
                        walk(v)
                elif isinstance(o, list):
                    for v in o:
                        walk(v)
                elif isinstance(o, str) and MOD_ID in o:
                    found.append(o)
            walk(json.loads(Path(plugins, "plugins.json").read_text(encoding="utf-8")))
            for s in found:
                for p in (Path(s), Path(s).parent, Path(s).parent.parent, Path(s).parent.parent.parent):
                    if ours(p):
                        return p
        except (OSError, ValueError):
            pass
        if ours(Path(plugins, MOD_ID)):
            return Path(plugins, MOD_ID)
    return None


def find_port(given, mod=None):
    """A level folder of the port's extracted Going Commando with Ratchet's looks and his helmet: given,
    beside the mod (its data folder's port/, wherever OpenRAC is set up), else in the usual OpenRAC folder."""
    need = GC_LOOKS + ["moby_1290"]
    places = [str(mod.parent.parent / "port" / "*")] if mod else []
    places.append(str(Path(os.path.expanduser("~")) / "OpenRAC" / "*" / "rac2" / "data" / "port" / "*"))
    roots = [Path(given)] if given else [Path(p) for place in places for p in sorted(glob.glob(place))]
    for root in roots:
        for level in sorted(glob.glob(str(root / "level_*"))):
            if all(Path(level, "mobys", n + ".glb").is_file() for n in need):
                return Path(level)
    return None


REMEMBERED = HERE / "uya-iso.txt"  # the disc image picked last time


def identify(iso):
    """The editor's idea of a disc image (its .game: rac3 for Up Your Arsenal), None for none it knows."""
    from disc import Disc
    import wads
    try:
        return wads.identify(Disc(iso))
    except Exception:  # not a disc the editor knows
        return None


def find_discs(folder=None):
    """Up Your Arsenal and Deadlocked discs beside the tool (or in `folder`), and the one picked last time."""
    found = []
    places = [Path(folder)] if folder else [HERE, HERE.parent]
    isos = [i for p in places for i in sorted(p.glob("*.iso"))]
    try:
        isos.append(Path(REMEMBERED.read_text(encoding="utf-8").strip()))
    except OSError:
        pass
    for iso in isos:
        v = identify(iso) if iso.is_file() else None
        if v is not None and all(iso != f for f, _ in found):
            found.append((iso, v))
    return found


def pick_file():
    """A file window for the disc image: its path, or "" (closed, or no window here). Windows' own; on Linux
    and Steam Deck KDE's (kdialog) or GNOME's (zenity), whichever is there."""
    if os.name != "nt":
        title = "Your Ratchet & Clank 3 / Up Your Arsenal disc image (.iso)"
        for cmd in (["kdialog", "--title", title, "--getopenfilename", str(Path.home()), "*.iso *.ISO|Disc images"],
                    ["zenity", "--file-selection", "--title=" + title, "--file-filter=Disc images | *.iso *.ISO"]):
            if shutil.which(cmd[0]):
                try:
                    return subprocess.run(cmd, capture_output=True, text=True, timeout=900).stdout.strip()
                except Exception:
                    return ""
        return ""
    ps = ("Add-Type -AssemblyName System.Windows.Forms;"
          "$o=New-Object System.Windows.Forms.Form -Property @{TopMost=$true};"
          "$d=New-Object System.Windows.Forms.OpenFileDialog;"
          "$d.Title='Your Ratchet & Clank 3 / Up Your Arsenal disc image (.iso)';"
          "$d.Filter='Disc images (*.iso)|*.iso|All files (*.*)|*.*';"
          "if($d.ShowDialog($o) -eq 'OK'){[Console]::Out.Write($d.FileName)}")
    try:
        return subprocess.run(["powershell", "-NoProfile", "-STA", "-Command", ps], capture_output=True,
                              text=True, timeout=900).stdout.strip()
    except Exception:
        return ""


def ask_for_disc():
    """The player's Up Your Arsenal disc image: picked in a window, or dragged onto this one."""
    print("Import Looks needs your own Ratchet & Clank 3 / Up Your Arsenal disc image (a .iso file).")
    print("A window opens: find your .iso file, click it, then click Open.")
    print("No window? Drag the .iso file onto this window instead, then press Enter.\n")
    while True:
        path = pick_file()
        if not path:
            path = input("Your .iso (or press Enter to go on without it): ").strip().strip('"').strip("'")
            path = path[7:] if path.startswith("file://") else path
            if not path:
                print("Going on without it: only Going Commando's own armors get their colours.\n")
                return None
        v = identify(Path(path)) if Path(path).is_file() else None
        if v is not None and v.game == "rac3":
            try:
                REMEMBERED.write_text(path, encoding="utf-8")
            except OSError:
                pass
            return Path(path), v
        print("That file isn't a Ratchet & Clank 3 / Up Your Arsenal disc image. Try again.\n")


class Catalogue:
    """imports/catalogue.txt: what the mod draws. Classes stay with what they were made for between runs."""

    def __init__(self, path):
        self.path, self.old, self.lines, self.files, self.used = path, {}, [], [], set()
        try:
            for line in path.read_text(encoding="utf-8").splitlines():
                if line.startswith("class|"):
                    _, cls, key = line.split("|", 2)
                    self.old[key] = int(cls)
        except OSError:
            pass

    def cls(self, key, avoid, pool=POOL):
        c = self.old.get(key)
        if c is None or c in self.used or c in avoid or c not in pool:
            c = next(n for n in pool if n not in self.used and n not in avoid and n not in self.old.values())
        self.used.add(c)
        self.lines.append(f"class|{c}|{key}")
        return c

    def write(self):
        text = "# Model Swap Framework imports, written by Import Looks. Lines: kind|fields\n"
        self.path.write_text(text + "\n".join(self.lines + [f"file|{f}" for f in self.files]) + "\n", encoding="utf-8")


def taken_classes(port_level):
    """Classes the port's levels already use, kept out of the pool."""
    taken = set()
    for manifest in glob.glob(str(port_level.parent / "level_*" / "manifest.json")):
        try:
            taken |= {int(k) for k in json.loads(Path(manifest).read_text(encoding="utf-8"))
                      .get("classes", {}).get("moby", {})}
        except (OSError, ValueError):
            pass
    return taken


def clean_levels(mod):
    """The level folders' copies of earlier imports (the mod links them again when the game starts)."""
    for level in glob.glob(str(mod / "assets" / "level_*")):
        for f in glob.glob(os.path.join(level, "mobys", "moby_*.glb")):
            n = int(Path(f).stem[5:]) if Path(f).stem[5:].isdigit() else 0
            if 6001 <= n <= 6004 or 6009 <= n <= 7999:
                remove(f)
        for pattern in ("msf_*.png", "moby_1*.png", "metal_*.png", "moby_untextured.png"):  # ours (2.1.14's too)
            for f in glob.glob(os.path.join(level, "textures", pattern)):
                remove(f)


def remove(path):
    """A file of an earlier import; one the running game holds open stays (the mod replaces it at the next start)."""
    try:
        os.remove(path)
    except OSError:
        pass


def gc_bodies(port, out):
    """Going Commando's own looks (the port's extracted classes), its two helmets."""
    sk = mp.Glb.read(port / "mobys" / "moby_0.glb")
    head = mp.head_joints(sk)
    j6, j8 = sk.bind_position(mp.NECK_JOINT), sk.bind_position(mp.HEAD_JOINT)
    pivot = (j8[0], j8[1], sk.bind_position(EAR_JOINT)[2])  # his ear roots' height
    bodies = []
    for n, name in enumerate(GC_LOOKS):
        bodies.append({"id": f"gc{n}", "slot": n, "prims": mp.Glb.read(port / "mobys" / (name + ".glb")).prims(),
                       "own": "carbonox" if n == 4 else None, "name": "", "flags": "",
                       "textures": [(t, port / "textures" / t) for t in mc.GC_TEXTURES.get(f"gc{n}", [])]})
    helmets = {"carbonox": {"name": "Carbonox", "prims": mp.split(bodies[4]["prims"], head)[1], "over": False}}
    # The game's own helmet (class 1290) where the game puts it: on joint 6's place, turning with his head.
    name = "msf_helmet_commando"
    prims = []
    for p in mp.Glb.read(port / "mobys" / "moby_1290.glb").prims():
        if p["uri"] and not p["metal"]:
            shutil.copyfile(port / "textures" / p["uri"].rsplit("/", 1)[-1], out / "textures" / (name + ".png"))
            p = dict(p, uri=f"../textures/{name}.png")
        prims.append(mp.scaled(mp.moved(p, j6[0], j6[1], j6[2] + HELMET_RAISE, joint=mp.HEAD_JOINT),
                               (pivot[0], pivot[1], pivot[2] + HELMET_RAISE), HELMET_SIZE))
    helmets["commando"] = {"name": "Commando Helmet", "prims": prims, "over": True}
    return sk, head, j6, j8, bodies, helmets


def uya_bodies(iso, picks, out, cat, avoid, j6, pivot, log):
    """The ticked Up Your Arsenal looks (each written whole: a Style), their helmets."""
    import games
    import wads
    from disc import Disc
    from formats import Texture, unpack
    from level import HERO_TEXTURES, hero_look_texture, load_wad_level
    from moby_class import GREY, UNTEXTURED, lenient
    from port import PortLevelWriter
    disc = Disc(iso)
    src = wads.WadDisc(disc, wads.identify(disc))
    lvl = entries = None
    for e in src.levels():
        if "level" in e and e["id"] > 0:
            lvl = load_wad_level(src, src.level(e["id"]))
            entries = {unpack("<ii", x)[1]: x for x in lvl.table(0x18, 32)}
            if 0 in entries and 1290 in entries and lvl.hero_looks:
                break
    else:
        raise RuntimeError("Ratchet's looks were not found on " + iso.name)
    fmt = games.of(lvl)
    starts = {c: unpack("<ii", x)[0] for c, x in entries.items()}
    meshes = dict([(0, lvl.hero_mesh)] + list(lvl.hero_looks))
    tmp = Path(tempfile.mkdtemp())
    writer = PortLevelWriter(tmp, lvl)
    writer.dir = tmp
    bodies, helmets = [], {}

    def own_keys(mesh, group):
        """The mesh's faces on textures of its own, named msf_<class>_NNNN (GREY for untextured)."""
        order, faces = [], {}
        for key, tris in mesh.faces.items():
            if key == UNTEXTURED or (isinstance(key, tuple) and key[0] == "moby"):
                image = key if key == UNTEXTURED else key[:2]
                if image not in order:
                    order.append(image)
                new = (group, order.index(image)) + (tuple(key[2:]) if key != UNTEXTURED else ())
                lvl.textures[(group, order.index(image))] = GREY if key == UNTEXTURED else lvl.texture(*image)
                faces.setdefault(new, []).extend(tris)
            else:
                faces.setdefault(key, []).extend(tris)
        mesh.faces = faces

    for pack, name, flags, helmet, in_mesh in UYA:
        if pack not in picks:
            continue
        c = cat.cls(f"uya{pack}", avoid)
        remap = [HERO_TEXTURES + i for i in range(16)] if pack == 0 else [hero_look_texture(pack, i) for i in range(16)]
        m = lenient(lvl, lvl.block(starts[0]), remap, c, fmt, meshes[pack])
        if m is None or m.mesh is None or m.skeleton is None or len(m.skeleton.joints) != 111:
            log(f"{name}: could not be read, left out")
            continue
        group = f"msf_{c}"
        own_keys(m.mesh, group)
        writer.textures.clear()
        writer.moby_glb(f"mobys/moby_{c}.glb", m)
        own = []
        for tname, t in sorted(writer.textures.items()):
            if tname.startswith(group):
                (out / "textures" / f"{tname}.png").write_bytes(t.png())
                cat.files.append(f"textures/{tname}.png")
                own.append((f"{tname}.png", out / "textures" / f"{tname}.png"))
        shutil.move(str(tmp / "mobys" / f"moby_{c}.glb"), out / "mobys" / f"moby_{c}.glb")
        cat.files.append(f"mobys/moby_{c}.glb")
        prims = mp.Glb.read(out / "mobys" / f"moby_{c}.glb").prims()
        bodies.append({"id": f"uya{pack}", "slot": c - 6000, "prims": prims, "own": helmet if in_mesh else None,
                       "dome": helmet if helmet and not in_mesh else None, "name": name, "flags": flags,
                       "textures": own})
        if helmet and not in_mesh:
            helmets[helmet] = dome(lvl, fmt, starts[1290], entries[1290], helmet, out, j6, pivot, lenient, Texture)
        log(f"{name}: class {c}")
    shutil.rmtree(tmp, ignore_errors=True)
    return bodies, helmets


def dome(lvl, fmt, start, entry, key, out, j6, pivot, lenient, Texture):
    """Up Your Arsenal's helmet (class 1290) on his head joint where the game's sits; Magnaplate's light blue."""
    h = lenient(lvl, lvl.block(start), entry[16:32], 1290, fmt)
    pos = [tuple(pivot[k] + ((x, y, z)[k] + j6[k] - pivot[k]) * HELMET_SIZE + (HELMET_RAISE if k == 2 else 0.0)
                 for k in range(3)) for x, y, z in h.mesh.positions]
    n = len(pos)
    prims = []
    for i, (tkey, tris) in enumerate(h.mesh.faces.items()):
        if not isinstance(tkey, tuple) or tkey[0] != "moby":
            continue
        t = lvl.texture(*tkey[:2])
        if key in ("magnaplate", "aegis"):  # the orange light blue (red and blue swapped) or green (red and green)
            pal = bytearray(t.palette)
            for k in range(0, 1024, 4):
                r, g, b = pal[k:k + 3]
                if r >= 150 and r - b >= 90 and g < r:
                    if key == "magnaplate":
                        pal[k], pal[k + 2] = b, r
                    else:
                        pal[k], pal[k + 1] = g, r
            t = Texture(t.width, t.height, t.pixels, bytes(pal))
        name = f"msf_helmet_{key}_{i}"
        (out / "textures" / f"{name}.png").write_bytes(t.png())
        lights = [d[1] for d in mc.DOMES.values() if d[0] == key]
        for vn, target in enumerate(lights[0] if lights else [], 1):  # its armor's colour variants' lights
            disc = lvl.texture(*tkey[:2])
            pal = bytearray(disc.palette)
            for k in range(0, 1024, 4):
                if pal[k] >= 150 and pal[k] - pal[k + 2] >= 90 and pal[k + 1] < pal[k]:
                    pal[k:k + 3] = bytes(mc.light(tuple(pal[k:k + 3]), target))
            (out / "textures" / f"{name}_c{vn}.png").write_bytes(Texture(disc.width, disc.height, disc.pixels,
                                                                             bytes(pal)).png())
        prims.append({"metal": False, "uri": f"../textures/{name}.png",
                      "material": {"name": name, "doubleSided": True,
                                   "pbrMetallicRoughness": {"metallicFactor": 0.0, "roughnessFactor": 1.0}},
                      "attrs": {"POSITION": (pos, 5126, "VEC3", False),
                                "NORMAL": (list(h.mesh.normals) if h.mesh.normals else [(0.0, 0.0, 1.0)] * n,
                                           5126, "VEC3", False),
                                "TEXCOORD_0": (list(h.mesh.uvs), 5126, "VEC2", False),
                                "JOINTS_0": ([(mp.HEAD_JOINT, 0, 0, 0)] * n, 5121, "VEC4", False),
                                "WEIGHTS_0": ([(1.0, 0.0, 0.0, 0.0)] * n, 5126, "VEC4", False)},
                      "tris": list(tris)})
    return {"name": dict(HELMETS)[key], "prims": prims, "over": True}


def colour_textures(b, target):
    """The armor's colour variants' textures (msf_colours: new palettes, his face and fur kept):
    [(n, name, {texture: its variant})], none for a look without variants."""
    recipes = mc.COLOURS.get(b["id"])
    textures = [(name, path) for name, path in b.get("textures", []) if Path(path).is_file()]
    if not recipes or not textures:
        return []
    family = mc.FACE_OF.get(b["id"])
    out = []
    for n, (cname, rules) in enumerate(recipes, 1):
        remap = {}
        for k, (name, path) in enumerate(textures):
            if k not in rules:
                continue
            img = mc.Paletted.read(path)
            protect = mc.face_mask(img.w, img.h, family) if family and k == 0 else None
            new = f"msf_{b['id']}_c{n}_{k}.png"
            new_img = mc.variant(img, rules[k], protect)
            if rules.get("strips") and k == 0:
                new_img = mc.dark_strips(new_img, img)
            img = new_img
            data = img.png()
            if new in FIXES:  # cleaned up by hand, on the texture of the discs it was made on
                fix = mc.fixed(data, img, FIXES[new])
                if fix:
                    data = fix
                else:
                    print(f"  {new}: your disc's texture differs, its hand-made fix left out")
            (target / "textures" / new).write_bytes(data)
            remap[name] = new
        if rules.get("nochrome"):  # its chrome layer (a copy of body triangles drawn shiny) left out
            remap["*nochrome"] = True
        out.append((n, cname, remap))
    return out


def recoloured(parts, remap):
    """The parts on the variant's textures."""
    out = []
    for p in parts:
        base = p["uri"].rsplit("/", 1)[-1] if p["uri"] else None
        if p["metal"] and "*nochrome" in remap:
            continue
        out.append(dict(p, uri="../textures/" + remap[base]) if base in remap else p)
    return out


# The armor progressions shown before the Armor Progression question: (armor, import tick or None for a
# game armor, protection, price, where, playthrough)
STANDARD_PROGRESSION = [("Alpha Combat Suit", 0, 15, 20000, "Maktar Arena", 0),
                        ("Tetrafiber", None, 33, 25000, "Dobbo", 0),
                        ("Magnaplate", 1, 40, 40000, "Dobbo", 0),
                        ("Adamantine", 2, 48, 80000, "Joba Arena", 0),
                        ("Duraplate", None, 56, 100000, "Boldan", 0),
                        ("Electrosteel", None, 70, 250000, "Snivelak", 0),
                        ("Aegis Mark V", 3, 75, 300000, "Snivelak", 0),
                        ("Infernox", 4, 80, 500000, "Grelbin", 0),
                        ("Carbonox", None, 90, 1000000, "Grelbin", 0)]
REBALANCED_PROGRESSION = [("Alpha Combat Suit", 0, 10, 15000, "Maktar Arena", 0),
                   ("Tetrafiber", None, 20, 30000, "Dobbo", 0),
                   ("Magnaplate", 1, 30, 55000, "Joba Arena", 0),
                   ("Duraplate", None, 40, 80000, "Boldan", 0),
                   ("Adamantine", 2, 50, 150000, "Snivelak", 0),
                   ("Electrosteel", None, 60, 300000, "Maktar Arena", 1),
                   ("Aegis Mark V", 3, 70, 500000, "Joba Arena", 1),
                   ("Infernox", 4, 85, 1000000, "Boldan", 2),
                   ("Carbonox", None, 95, 5000000, "Grelbin", 2)]
SETTINGS = ("progression", "wrench_cheat", "class_numbers")


def read_settings(folder):
    """imports/settings.txt (name=0/1 a line): the choices of the last run, or None."""
    try:
        lines = (folder / "settings.txt").read_text(encoding="utf-8").splitlines()
    except OSError:
        return None
    got = {}
    for line in lines:
        k, _, v = line.partition("=")
        if k.strip() in SETTINGS:
            got[k.strip()] = v.strip() == "1"
    return got


def write_settings(folder, settings):
    text = "# Model Swap Framework settings, chosen in Import Looks (deleted with the mod's folder)\n"
    text += "".join(f"{k}={1 if settings.get(k) else 0}\n" for k in SETTINGS)
    (folder / "settings.txt").write_text(text, encoding="utf-8")


def yes_no(question, default):
    while True:
        a = input(f"{question} (Y/N, Enter for {'Y' if default else 'N'}): ").strip().lower()
        if not a:
            return default
        if a in ("y", "yes", "n", "no"):
            return a[0] == "y"


def ask_settings(ticks, last):
    """The three settings, each explained; `last` the choices of the last run (defaults otherwise)."""
    last = last or {"progression": True, "wrench_cheat": False, "class_numbers": False}
    out = {}
    print("\n--- Armor Progression ---------------------------------------------------------------")
    for title, table in (("Standard Progression", STANDARD_PROGRESSION),
                         ("\nRebalanced Progression", REBALANCED_PROGRESSION)):
        print(title + ":")
        shown = [t for t in table if t[1] is None or t[1] in ticks]
        for cm in (0, 1, 2):
            rows = [t for t in shown if t[5] == cm]
            if not rows:
                continue
            if cm:
                print(f"  Challenge Mode {'I' * cm} and above only:")
            for name, _, pct, price, where, _ in rows:
                print(f"  {name:<18} {pct:>2}% damage reduction  {price:>9,} bolts  {where} armor vendor")
                if name == "Carbonox" and table is REBALANCED_PROGRESSION:
                    print(f"  {'':<18} and a 3% chance to ignore all damage taken")
    print("\nBuying an armor also gives you every armor below it that you don't own yet, and all of")
    print("their looks, at Cosmetics Stations: buy Duraplate first and you can still pick the protection")
    print("and looks of every armor below it.")
    out["progression"] = yes_no("Use Rebalanced Progression instead of Standard?", last.get("progression", True))
    print("\n--- Wrench Cheat --------------------------------------------------------------------")
    print("All three Omniwrenches (8000, 10000, 12000) from the start, swapped at Ratchet's ship.")
    out["wrench_cheat"] = yes_no("Use Wrench Cheat?", last.get("wrench_cheat", False))
    print("\n--- Class numbers -------------------------------------------------------------------")
    print("For modders: Show the class number of each Ratchet cosmetic that is installed by Model Swap")
    print("Framework beside its name in-game so that you can keep track of which slots are and are not")
    print("free. This option is not necessary for normal gameplay and does not affect anything else.")
    out["class_numbers"] = yes_no("Show class numbers?", last.get("class_numbers", False))
    return out


# His regular boots (the shoes the game puts on him with no foot item: class 2675) on his feet, for the looks
# whose feet are bare under them: the Commando Suit's, Tetrafiber's, Duraplate's and the Alpha Combat Suit's.
# The mod draws a "with boots" twin of them where the game's boots are not there (a foot item made Invisible
# at a Cosmetics Station, or Carbonox on an OpenRAC with no Hero_Update hook point). The boot's skeleton is
# his foot's: its joints 1-4 sit where his 94-97 (right) and 100-103 (left) do, 1.82 lower.
BOOTED = ("gc0", "gc1", "gc2", "uya0")
BOOT_JOINTS = ((93, 94, 95, 96, 97), (99, 100, 101, 102, 103))
FEET = {j for side in BOOT_JOINTS for j in side[1:]}  # his bare feet (ankle to toe), left off under the boots


def boot_parts(port, sk, out):
    """Both boots as parts on his skeleton (their texture copied as msf_boot.png), or [] without the class."""
    path = port / "mobys" / "moby_2675.glb"
    if not path.is_file():
        return []
    boot = mp.Glb.read(path)
    parts = []
    for side in BOOT_JOINTS:
        b1, h1 = boot.bind_position(1), sk.bind_position(side[1])
        dx, dy, dz = h1[0] - b1[0], h1[1] - b1[1], h1[2] - b1[2]
        for p in boot.prims():
            if p["uri"] and not p["metal"]:
                t = p["uri"].rsplit("/", 1)[-1]
                if (port / "textures" / t).is_file() and not (out / "textures" / "msf_boot.png").exists():
                    shutil.copyfile(port / "textures" / t, out / "textures" / "msf_boot.png")
                p = dict(p, uri="../textures/msf_boot.png")
            q = mp.moved(p, dx, dy, dz)
            joints = q["attrs"]["JOINTS_0"]
            q["attrs"]["JOINTS_0"] = ([tuple(side[j] if j < len(side) else side[1] for j in v) for v in joints[0]],)\
                + tuple(joints[1:])
            parts.append(q)
    return parts


def game_looks(port, out, cat):
    """Going Commando's own looks 1-4 (classes 6001-6004) and their textures, copied as they are. OpenRAC
    exports them for the planets but not for the flights between them (levels 95-98), where Ratchet in
    another armor was drawn in the Commando Suit; the mod puts these in every level's folder."""
    for name in GC_LOOKS[1:]:
        shutil.copyfile(port / "mobys" / (name + ".glb"), out / "mobys" / (name + ".glb"))
        cat.files.append(f"mobys/{name}.glb")
        cat.lines.append(f"class|{name[5:]}|game look")
        for p in mp.Glb.read(port / "mobys" / (name + ".glb")).prims():
            t = p["uri"].rsplit("/", 1)[-1] if p["uri"] else None
            if p["metal"] or not t or not t.startswith("moby_1"):
                continue  # the level's own chrome map and the untextured one: every level has its own
            if (port / "textures" / t).is_file() and not (out / "textures" / t).exists():
                shutil.copyfile(port / "textures" / t, out / "textures" / t)


def run(args, picks, log):
    mod = find_mod(args.mod)
    port = find_port(args.port, mod)
    if port is None:
        raise RuntimeError("OpenRAC's extracted Going Commando was not found (play it once with OpenRAC first).")
    target = (mod / "imports") if mod else (HERE / "Model Swap Imports" / "imports")
    cat = Catalogue(target / "catalogue.txt")  # the classes of the last run, kept
    if target.exists():
        shutil.rmtree(target)
    (target / "mobys").mkdir(parents=True)
    (target / "textures").mkdir()
    avoid = taken_classes(port) | {6033}
    if mod:
        clean_levels(mod)
    sk, head, j6, j8, bodies, helmets = gc_bodies(port, target)
    game_looks(port, target, cat)
    pivot = (j8[0], j8[1], sk.bind_position(EAR_JOINT)[2])  # his ear roots' height
    gc_head = mp.split(bodies[0]["prims"], head)[1]
    discs = [d for d in args.discs if d[1].game == "rac3"]
    if picks and discs:
        more, domes = uya_bodies(discs[0][0], picks, target, cat, avoid, j6, pivot, log)
        bodies += more
        helmets.update(domes)
        for b in more:
            if b["own"] == "infernox":
                helmets["infernox"] = {"name": "Infernox", "prims": mp.split(b["prims"], head)[1], "over": False}
    keys = [k for k, _ in HELMETS if k in helmets]
    neck = j8[2] - mp.NECK_DROP
    # The armors' colours, and their helmets in those colours (helmet key <helmet>~<n>), each a Helmet
    # choice of its own after the standard ones.
    colours = {b["id"]: colour_textures(b, target) for b in bodies}
    variant_keys = []
    for key in keys:
        for b in bodies:
            dome = mc.DOMES.get(b["id"], (None,))[0]
            if key not in (dome, b["own"]):
                continue
            for n, cname, remap in colours[b["id"]]:
                vkey = f"{key}~{n}"
                if dome == key:
                    prims = [dict(p, uri=p["uri"].replace(".png", f"_c{n}.png")) for p in helmets[key]["prims"]]
                else:
                    prims = mp.split(recoloured(b["prims"], remap), head)[1]
                helmets[vkey] = {"name": f"{helmets[key]['name']} ({cname})", "prims": prims,
                                 "over": helmets[key]["over"]}
                variant_keys.append(vkey)
    all_keys = keys + variant_keys
    made = coloured = 0
    boots = boot_parts(port, sk, target)
    if not boots:
        log("his regular boots (class 2675) not found: no boots for Carbonox saves")

    def booted(b, c, parts):
        """Class c's twin with his regular boots on (drawn where the game's boots are not there)."""
        if not boots or b["id"] not in BOOTED:
            return
        try:
            t = cat.cls(f"boots.{c}", avoid, COLOUR_POOL)
        except StopIteration:
            log(f"no free class left: class {c} has no twin with boots")
            return
        mp.write_class(target / "mobys" / f"moby_{t}.glb", sk, mp.split(parts, FEET)[0] + boots, f"moby_{t}")
        cat.files.append(f"mobys/moby_{t}.glb")
        cat.lines.append(f"boots|{c}|{t}")

    for b in bodies:
        booted(b, b["slot"] and 6000 + b["slot"], b["prims"])  # the game's own look (class 0, 6001, 6002)
    for b in bodies:
        own = b["own"] or b.get("dome")
        body, _ = mp.split(b["prims"], head)
        headless, _ = mp.split(b["prims"], head, neck)
        with_head = body + gc_head if b["own"] else b["prims"]  # his own head, in place of a built-in helmet
        cat.lines.append(f"look|{b['id']}|{b['slot']}|{own or '-'}|{b['flags']}|{b['name']}")
        looks = [(0, None, {})] + colours[b["id"]]
        for n, cname, remap in looks:
            if n:
                cat.lines.append(f"colour|{b['id']}|{n}|{cname}")
            for key in (["-"] if n else []) + all_keys + ["none"]:
                if key in (b["own"], f"{b['own']}~{n}") or (key == "none" and not b["own"]):
                    if not (n and key == b["own"]):
                        continue  # the whole look is that already
                if key == "-":
                    parts = recoloured(b["prims"], remap)
                elif key == "none":
                    parts = recoloured(with_head, remap)
                elif helmets[key]["over"]:
                    parts = recoloured(with_head, remap) + helmets[key]["prims"]
                else:
                    parts = recoloured(headless, remap) + helmets[key]["prims"]
                base = not n and "~" not in key
                try:
                    c = cat.cls(f"{b['id']}~{n}.{key}" if n else f"{b['id']}.{key}", avoid,
                                POOL if base else COLOUR_POOL)
                except StopIteration:
                    log(f"no free class left: {b['id']} with {key} left out")
                    continue
                mp.write_class(target / "mobys" / f"moby_{c}.glb", sk, parts, f"moby_{c}")
                cat.files.append(f"mobys/moby_{c}.glb")
                booted(b, c, parts)
                cat.lines.append(f"ccombo|{b['id']}|{n}|{key}|{c - 6000}" if n else f"combo|{b['id']}|{key}|{c - 6000}")
                made += 1 if base else 0
                coloured += 0 if base else 1
        log(f"{b['name'] or 'Going Commando armor ' + b['id'][2:]}: done"
            + (f" ({len(colours[b['id']])} colours)" if colours[b["id"]] else ""))
    for f in glob.glob(str(target / "textures" / "*.png")):
        cat.files.append("textures/" + Path(f).name)
    cat.files = sorted(set(cat.files))
    cat.lines[:0] = [f"helmet|{k}|{helmets[k]['name']}" for k in all_keys]
    cat.write()
    log(f"{made + coloured} looks made ({made} with the standard helmets, {coloured} with colours)")
    return mod, target


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--openrac", required=True)
    ap.add_argument("--mod")
    ap.add_argument("--port")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--iso-folder")
    ap.add_argument("--from-game", action="store_true")  # opened by the mod as the game started
    args = ap.parse_args()
    # OpenRAC's disc readers: extractor/ (older builds: editor/; an update can leave an old editor/ behind)
    editor = next((Path(args.openrac) / d for d in ("extractor", "editor")
                   if (Path(args.openrac) / d / "level.py").is_file()), Path(args.openrac) / "editor")
    sys.path.insert(0, str(editor))
    os.chdir(editor)
    args.discs = find_discs(args.iso_folder)
    uya = [d for d in args.discs if d[1].game == "rac3"]
    other = [d for d in args.discs if d[1].game == "rac4"]
    if args.all:
        found = find_mod(args.mod)
        last = read_settings(found / "imports") if found else None
        mod, target = run(args, {p for p, *_ in UYA} if uya else set(), print)
        write_settings(target, last or {"progression": True})
        print("Written to", target)
        return
    mod = find_mod(args.mod)
    last_settings = read_settings(mod / "imports") if mod else None
    print("Slim Cognito's; The only inspections we pass are yours.\n")
    print("Model Swap Framework: Import Looks\n")
    print("Mod:", mod if mod else "not found (files go beside this tool; move imports into the mod's folder)")
    if not uya:
        picked = ask_for_disc()
        if picked:
            args.discs.append(picked)
            uya = [picked]
    print("Ratchet & Clank 3 / Up Your Arsenal:",
          f"{uya[0][0].name} ({uya[0][1].key.upper()})" if uya else "none")
    if other:
        print("Deadlocked: found, not supported yet.")
    ticks = {p for p, *_ in UYA}  # the first time: all of them; after: what was imported last time
    if mod:
        try:
            last = (mod / "imports" / "catalogue.txt").read_text(encoding="utf-8").splitlines()
            ticks = {int(line.split("|")[2][3:]) for line in last
                     if line.startswith("class|uya") and "." not in line.split("|")[2] and "~" not in line.split("|")[2]}
        except OSError:
            pass
    while uya:
        print()
        for n, (pack, name, *_) in enumerate(UYA, 1):
            print(f"  {n:2}. [{'x' if pack in ticks else ' '}] {name}{'   (armor)' if n <= 5 else ''}")
        answer = input("\nNumbers to tick/untick (e.g. 1 3 7), A all, N none, Enter to import: ").strip().lower()
        if not answer:
            break
        if answer == "a":
            ticks = {p for p, *_ in UYA}
        elif answer == "n":
            ticks = set()
        else:
            for word in answer.replace(",", " ").split():
                if word.isdigit() and 1 <= int(word) <= len(UYA):
                    ticks ^= {UYA[int(word) - 1][0]}
    settings = ask_settings(ticks if uya else set(), last_settings)
    print("\nWorking (under a minute)...")
    try:
        mod_found, target = run(args, ticks, print)
        write_settings(target, settings)
    except RuntimeError as e:
        print("\n" + str(e))
        if args.from_game:
            print("Import Looks opens again the next time you start the game.")
        input("\nPress Enter to close.")
        return
    print("\nDone. Written to", target)
    if not mod_found:
        print("Move the imports folder into the Model Swap Framework mod's folder.")
    elif args.from_game:
        print("\nNow RESTART YOUR GAME to use them: close it, start it again, then visit a Cosmetics Station"
              " (beside the weapon vendors).")
    else:
        print("\nStart your game (or restart it, if it's running) to use them at a Cosmetics Station"
              " (beside the weapon vendors).")
    print("\nPleasure doin' business with ya.")
    input("\nPress Enter to close.")


if __name__ == "__main__":
    main()
