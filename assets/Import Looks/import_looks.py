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
import platform
import shutil
import subprocess
import sys
import struct
import tempfile
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import msf_parts as mp  # noqa: E402
import msf_colours as mc  # noqa: E402
import msf_ships as ms  # noqa: E402
FIXES = mc.read_fixes(HERE / "texture_fixes.bin")  # textures cleaned up by hand (msf_colours)

MOD_ID = "rac2-model-swap-framework"
# 3.0.0: OpenRAC draws looks past its own eight only where the mod lifts its look limit (x86-64 Windows and Linux).
# On ARM and Mac Ratchet's looks are left out, with a note; the ships, their paints and the rest come in as ever.
LOOKS_OFF = sys.platform == "darwin" or platform.machine().lower().startswith(("arm", "aarch"))
POOL = list(range(6009, 6020)) + list(range(6034, 6256))  # 6020-6032: wrench forms, ship hulls
COLOUR_POOL = list(range(6256, 8000))  # the armors' colour variants (no game class there)
PAINT_POOL = list(range(8000, 10000))  # Slim's Customs' ship paints (the levels' classes past 7999 are 100000 on)
# The classes wearing the ship's paint (customs.h PAINT_ORIG): hulls 0-2, Tabora's wreck, every part.
PAINT_CLASSES = [3412, 6031, 6032, 3512, 4305, 4306, 4307, 4308, 4309, 4310, 4311, 4312, 4313, 4314, 4315, 4316,
                 4317, 4318, 4319, 4320, 4321, 4322, 4324, 4325, 4742, 4743, 4744]
FOLDER = HERE / "msf-folder.txt"  # the player's folder for packs (and discs)
# Up Your Arsenal: (hero pack, name, flags, its own helmet, that helmet is part of its mesh)
UYA = [(0, "Alpha Combat Suit", "-armor", None, False), (1, "Magnaplate", "-armor", "magnaplate", False),
       (2, "Adamantine", "-armor", "adamantine", False), (3, "Aegis Mark V", "-armor", "aegis", False),
       (4, "Infernox", "-armor", "infernox", True), (5, "Old School Ratchet", "", None, False),
       (8, "Buginoid", "", None, False), (9, "Brainius", "", None, False), (10, "Constructobot", "", None, False),
       (11, "Robo Rooster", "", None, False), (12, "Trooper", "", None, False), (13, "Robo", "", None, False)]
# Ratchet: Deadlocked's armors (its armor file's packs 0-4): (pack, name). Each comes as two looks, its story
# colours and its co-op ones ("<name> Duo"), with its full helmet in both as Helmet choices dl<n> and dl<n>d.
# Their ticks are 100 + pack.
DEADLOCKED = [(0, "Marauder"), (1, "Avenger"), (2, "Crusader"), (3, "Vindicator"), (4, "Liberator")]
DL_TICK = 100
# 2.12.0 (the user's pick): the skins whose heads take a helmet over them (the Commando Helmet, Up Your Arsenal's);
# every other skin only the helmets that take its head's place (Carbonox, Infernox, Deadlocked's).
HAT_SKINS = {"uya5", "mp7800", "md252b"}  # Old School Ratchet, Beach Bunny, Alpha Clank (and its blue)
NINJA = (16, "Ninja Ratchet")  # 2.12.0: a skin only its armor file has (look dn16, 2.15.6: its own head); tick 116
# Up Your Arsenal's multiplayer skins, from OpenRAC's extracted Up Your Arsenal (its multiplayer maps): (class,
# name); the user's pick of its 22 (not Snow Man, Ratchet, Robo, Robo Rooster, Buginoid, Brainius, Trooper, Evil
# Clown). Each a look with its own head, cosmetic, there from the start; their ticks are 200 + place here.
MP_SKINS = [(6348, "Thug"), (6349, "Blarg"), (6351, "Tyhrranoid"), (6876, "Ninja"), (7419, "Gladiola"),
            (7420, "Bruiser"), (7687, "Hotbot"), (7757, "Bones"), (7781, "Skrunch"), (7784, "Gray"),
            (7785, "Dr. Nefarious"), (7800, "Beach Bunny"), (7802, "Constructobot (Multiplayer)"),
            (7811, "Dan Johnson")]
MP_TICK = 200
# Their skeleton is his with fewer joints in his face, each at the same place as one of his: its joint n is his
# MP_JOINTS[n] (checked joint by joint, parents too, in all 22).
MP_JOINTS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 18, 21, 22, 23, 24, 29, 30, 32, 41, 42, 43, 44, 45, 46, 49, 50] + \
    list(range(52, 111))
# Ratchet: Deadlocked's multiplayer skins, from its online file: (class, name), by name; every one but Renegade (the
# user's pick). Each two looks, in the red team's colours (md<class>) and the blue's (md<class>b, picked after it),
# with its own head; cosmetic, there from the start; ticks 300 + place here.
DL_MP = [(0x2525, "Ace Hardlight"), (0x252B, "Alpha Clank"), (0x251D, "Battle Bot"), (0x251E, "DreadBot"),
         (0x273C, "Eugene"), (0x251F, "Eviscerator"), (0x252F, "Jak"), (0x2527, "Kid Nova"), (0x2529, "King Claude"),
         (0x252D, "Landshark"), (0x2523, "Mr. Sunshine"), (0x2526, "Reaper"), (0x2520, "Shellshock"),
         (0x2521, "Squidzor"), (0x2528, "Starshield"), (0x2522, "The Muscle"), (0x252A, "Thriller"), (0x2524, "Venus"),
         (0x252E, "Vernon"), (0x252C, "W3RM")]
DL_MP_ADDED = {0x252B, 0x252F, 0x2527, 0x2529, 0x252D, 0x2521, 0x2528, 0x2522, 0x2524, 0x252E, 0x252C}  # in 2.11.0
DLMP_TICK = 300
DL_TEAMS = (("", 1), ("b", 0))  # (id's ending, team palette): red, blue
# Up Your Arsenal's Star Explorer paints that are new (its shop table, OpenRAC's Up Your Arsenal install): (paint
# number = its picture ship_paint_NN, name, skill points, icon colour BBGGRR). Its other 15 are Going Commando's own
# pictures (Bogon Blue, Supernova, ...): left out. Hooked On Onyx (16) is Going Commando's unused paint 17: its picture
# is taken from Going Commando's own (UYA_FROM_GC), in its own slot (116), with Up Your Arsenal's skill points.
UYA_PAINTS = [(23, "Amoeboid Green", 0, "4ea220"), (25, "Pulsing Purple", 0, "a0215e"),
              (24, "Obani Orange", 1, "007bbe"), (26, "Low Rider", 2, "99900a"), (27, "Black Hole", 3, "b8565d"),
              (28, "Sun Storm", 4, "1f60ac"), (16, "Hooked On Onyx", 8, "1f1fe3"), (20, "Qwark Green", 9, "229038"), (21, "Agent Orange", 10, "0429af"),
              (22, "Helga Hues", 11, "89461e"), (17, "Tyhrranoid Void", 13, "638035"),
              (18, "Zeldren Sunset", 14, "5e1d54"), (19, "Ghost Pirate Purple", 15, "94493c"),
              (29, "Sasha Scarlet", 17, "aacea8"), (30, "Florana Breeze", 18, "f3b067"), (31, "Ozzy Kamikaze", 19, "00bbd7")]
UYA_PAINT_SLOT = 100  # a UYA paint's pack slot: 100 + its number (a pack slot of 18 or more is a new paint)
UYA_FROM_GC = {16: 17}  # UYA paints whose picture is Going Commando's own: its paint number there
# Going Commando's paints by number (17: Showroom Silver, MSF's own picture, never the game's unused one)
GC_PAINTS = ["Blargian Red", "Orxon Green", "Bogon Blue", "Insomniac Special", "Dark Nebula", "Drek's Black Heart",
             "Space Storm", "Lunar Eclipse", "Plaidtastic", "Supernova", "Solar Wind", "Clowner", "Silent Strike",
             "Prepster", "Lombax Orange", "Neutron Star", "Star Traveller", "Showroom Silver"]
SHOWROOM_ID = "rac2-showroom-star-explorer"  # part of MSF since 2.13.0
CHOICES = "choices.json"  # imports/choices.json: this tool's answers of the last run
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
REMEMBERED_DL = HERE / "dl-iso.txt"  # Deadlocked's


def identify(iso):
    """The editor's idea of a disc image (its .game: rac3 for Up Your Arsenal), None for none it knows."""
    from disc import Disc
    import wads
    try:
        return wads.identify(Disc(iso))
    except Exception:  # not a disc the editor knows
        return None


ISOS_SEEN = []


def find_discs(folder=None):
    """Up Your Arsenal and Deadlocked discs in `folder` and every folder inside it (none: beside the tool), and
    the ones picked by older versions of the tool. None on LOOKS_OFF: they only give looks."""
    found = []
    isos = []
    global ISOS_SEEN
    if folder:
        for root, _, files in os.walk(folder):
            isos += [Path(root, n) for n in sorted(files) if n.lower().endswith(".iso")]
    else:
        isos = [i for p in (HERE, HERE.parent) for i in sorted(p.glob("*.iso"))]
    for remembered in (REMEMBERED, REMEMBERED_DL):
        try:
            isos.append(Path(remembered.read_text(encoding="utf-8").strip()))
        except OSError:
            pass
    ISOS_SEEN = isos  # the preview disc is looked for among them (msf_preview)
    for iso in isos:
        v = identify(iso) if iso.is_file() and not LOOKS_OFF else None
        if v is not None and all(iso != f for f, _ in found):
            found.append((iso, v))
    return found


class Catalogue:
    """imports/catalogue.txt: what the mod draws. Classes stay with what they were made for between runs."""

    def __init__(self, path):
        self.path, self.old, self.lines, self.files, self.used = path, {}, [], [], set()
        self.old_paints, self.old_keys, self.keys_used = [], {}, set()
        try:
            for line in path.read_text(encoding="utf-8").splitlines():
                if line.startswith("class|"):
                    _, cls, key = line.split("|", 2)
                    self.old[key] = int(cls)
                elif line.startswith("akey|"):
                    _, k, look = line.split("|", 2)
                    self.old_keys[look] = int(k)
                elif line.startswith("paint|") and line.count("|") >= 7:
                    self.old_paints.append(line)
        except OSError:
            pass

    def cls(self, key, avoid, pool=POOL):
        c = self.old.get(key)
        if c is None or c in self.used or c in avoid or c not in pool:
            c = next(n for n in pool if n not in self.used and n not in avoid and n not in self.old.values())
        self.used.add(c)
        self.lines.append(f"class|{c}|{key}")
        return c

    def armor_key(self, look):
        """A pack armor's place in each save's data (16-79, MSF 2.13.34), kept for its look between runs (akey|n|look);
        None when all are taken."""
        k = self.old_keys.get(look)
        if k is None or k in self.keys_used:
            k = next((n for n in range(16, 80) if n not in self.keys_used and n not in self.old_keys.values()), None)
        if k is not None:
            self.keys_used.add(k)
            self.lines.append(f"akey|{k}|{look}")
        return k

    def write(self, level=()):
        """With layout|2 (MSF 2.4.0): the levels read the meshes where they are, in imports/; only the files in
        `level` (file|path|level) go in the levels' folders too. layout|3 (2.5.0): the helmets are meshes of their
        own (helmet|key|name|file|kind), drawn on the game's helmet piece, not made with every look. layout|4
        (2.5.1): each helmet a class on the game's helmet piece's skeleton (helmet|key|name|slot|kind)."""
        text = "# Model Swap Framework imports, written by Import Looks. Lines: kind|fields\nlayout|4\n"
        files = [f"file|{f}|level" if f in level else f"file|{f}" for f in self.files]
        self.path.write_text(text + "\n".join(self.lines + files) + "\n", encoding="utf-8")


def pick_folder():
    """A folder window: its path, or "" (closed, or no window here). Windows' own; on Linux and Steam Deck
    KDE's (kdialog) or GNOME's (zenity), whichever is there."""
    title = "Your Model Swap Framework folder (your game discs and Slim's Customs packs)"
    if os.name != "nt":
        for cmd in (["kdialog", "--title", title, "--getexistingdirectory", str(Path.home())],
                    ["zenity", "--file-selection", "--directory", "--title=" + title]):
            if shutil.which(cmd[0]):
                try:
                    return subprocess.run(cmd, capture_output=True, text=True, timeout=900).stdout.strip()
                except Exception:
                    return ""
        return ""
    ps = ("Add-Type -AssemblyName System.Windows.Forms;"
          "$o=New-Object System.Windows.Forms.Form -Property @{TopMost=$true};"
          "$d=New-Object System.Windows.Forms.FolderBrowserDialog;"
          "$d.Description='" + title.replace("'", "''") + "';"
          "if($d.ShowDialog($o) -eq 'OK'){[Console]::Out.Write($d.SelectedPath)}")
    try:
        return subprocess.run(["powershell", "-NoProfile", "-STA", "-Command", ps], capture_output=True,
                              text=True, timeout=900).stdout.strip()
    except Exception:
        return ""


def remembered_folder():
    try:
        path = Path(FOLDER.read_text(encoding="utf-8").strip())
        return path if str(path) and path.is_dir() else None
    except OSError:
        return None


def ask_folder():
    """The player's one folder: their disc images and Slim's Customs packs, picked in a window, or typed (dragged)
    into this one."""
    print("Your Model Swap Framework folder: where your Up Your Arsenal and Deadlocked disc images (.iso) and")
    print("Slim's Customs packs (.zip) are. Any folder inside it counts too. A window opens: choose the folder,")
    print("then click OK.")
    print("No window? Drag the folder onto this window instead, then press Enter.\n")
    while True:
        path = pick_folder()
        if not path:
            path = input("Your folder (or press Enter to go on without one): ").strip().strip('"').strip("'")
            path = path[7:] if path.startswith("file://") else path
            if not path:
                print("Going on without one: only Going Commando's own armors get their colours.\n")
                return None
        if Path(path).is_dir():
            try:
                FOLDER.write_text(path, encoding="utf-8")
            except OSError:
                pass
            return Path(path)
        print("That isn't a folder. Try again.\n")


def rar_files(path):
    """A .rar's files ({name: bytes}) by whichever reader this computer has (tar on Windows 10 and later, bsdtar,
    7-Zip, unrar), or None."""
    for tool in (["tar", "-xf"], ["bsdtar", "-xf"], ["7z", "x", "-y"], ["7za", "x", "-y"], ["unrar", "x", "-y"]):
        exe = shutil.which(tool[0]) or (shutil.which(r"C:\Program Files\7-Zip\7z.exe") if tool[0] == "7z" else None)
        if not exe:
            continue
        with tempfile.TemporaryDirectory() as tmp:
            args = [exe] + tool[1:] + ([str(path), "-C", tmp] if "tar" in tool[0] else [str(path), tmp + os.sep])
            if tool[0].startswith("7z"):
                args = [exe, "x", "-y", f"-o{tmp}", str(path)]
            try:
                if subprocess.run(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120).returncode:
                    continue
            except (OSError, subprocess.SubprocessError):
                continue
            got = {Path(f).relative_to(tmp).as_posix(): Path(f).read_bytes()
                   for f in glob.glob(os.path.join(tmp, "**", "*"), recursive=True) if Path(f).is_file()}
            if got:
                return got
    return None


def read_packs(folder, log):
    """Slim's Customs packs (.zip or .rar with a customs.json) in `folder` and every folder inside it."""
    packs = []
    if not folder:
        return packs
    for root, _, files in os.walk(folder):
        for name in sorted(files):
            low = name.lower()
            if not low.endswith((".zip", ".rar")):
                continue
            path = Path(root, name)
            try:
                if low.endswith(".zip"):
                    with zipfile.ZipFile(path) as z:
                        if "customs.json" not in z.namelist():
                            continue
                        files_in = {n: z.read(n) for n in z.namelist() if not n.endswith("/")}
                else:
                    files_in = rar_files(path)
                    if files_in is None:
                        log(f"{name}: a .rar this computer can't open (unpack it, or zip it, and run Import Looks again)")
                        continue
                    if "customs.json" not in files_in:
                        continue
                data = json.loads(files_in["customs.json"].decode("utf-8"))
                if data.get("slims_customs") != 1 or data.get("game", "rac2") != "rac2":
                    continue
                paints = [dict(p, png=files_in[p["texture"]]) for p in data.get("ship_paints", [])]
                aph = [dict(a, layers={t: files_in[f] for t, f in a.get("layers", {}).items() if f in files_in})
                       for a in data.get("aphelion_paints", [])]  # 2.13.27: the Aphelion's own, as layers
                looks = [dict(lk, pngs={t: files_in[f] for t, f in lk.get("textures", {}).items() if f in files_in})
                         for lk in data.get("looks", []) if isinstance(lk, dict) and not LOOKS_OFF]  # 2.13.34: built (pack_looks)
                packs.append({"file": path.relative_to(folder).as_posix(), "name": data.get("name", name),
                              "ship_paints": paints, "aphelion_paints": aph, "looks": looks})
            except (OSError, ValueError, KeyError, zipfile.BadZipFile) as e:
                log(f"{name}: not a pack Import Looks can read ({e})")
    return packs


def find_uya_paints(port):
    """The folder of OpenRAC's Up Your Arsenal pictures with its new Star Explorer paints, or None."""
    need = [f"ship_paint_{v:02d}.png" for v, *_ in UYA_PAINTS if v not in UYA_FROM_GC]
    places = [str(port.parents[4] / "rac3" / "data" / "port" / "*")] if port and len(port.parents) > 4 else []
    places.append(str(Path(os.path.expanduser("~")) / "OpenRAC" / "*" / "rac3" / "data" / "port" / "*"))
    for place in places:
        for root in sorted(glob.glob(place)):
            for level in sorted(glob.glob(str(Path(root) / "level_*"))):
                if all(Path(level, "textures", n).is_file() for n in need):
                    return Path(level, "textures")
    return None


def gc_picture(port, n):
    """Going Commando's own picture of its paint n (OpenRAC's extracted levels), or None."""
    for level in [port] + sorted(port.parent.glob("level_*")) if port else []:
        path = Path(level, "textures", f"ship_paint_{n:02d}.png")
        if path.is_file():
            return path
    return None


def uya_pack(pictures, picks, port=None, log=print):
    """Up Your Arsenal's new paints (UYA_PAINTS numbers in `picks`) as a pack: 5 Raritanium each, its skill points."""
    paints = []
    for v, name, skill, icon in UYA_PAINTS:
        if v not in picks:
            continue
        png = gc_picture(port, UYA_FROM_GC[v]) if v in UYA_FROM_GC else pictures / f"ship_paint_{v:02d}.png"
        if not png:
            log(f"{name}: Going Commando's picture of it (ship_paint_{UYA_FROM_GC[v]:02d}.png) not found, left out")
            continue
        paints.append({"slot": UYA_PAINT_SLOT + v, "name": name, "price": 5, "skill_points": skill,
                       "icon": "#" + icon[4:6] + icon[2:4] + icon[0:2], "png": png.read_bytes()})
    return {"file": "Up Your Arsenal", "name": "Up Your Arsenal", "ship_paints": paints, "looks": []}


def showroom_on(mod):
    """Showroom Star Explorer turned on in the launcher (it is part of MSF now; the two can't run together)."""
    if not mod:
        return False
    try:
        data = json.loads((mod.parent / "plugins.json").read_text(encoding="utf-8"))
        return any(m.get("id") == SHOWROOM_ID and m.get("enabled") for m in data.get("mods", []))
    except (OSError, ValueError, AttributeError):
        return (mod.parent / SHOWROOM_ID).is_dir()


def glb_with_texture(data, to):
    """A class's .glb with the ship's paint (moby_1300.png, ship_paint_NN.png) replaced by `to`."""
    length = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + length].decode("utf-8"))
    for image in doc.get("images", []):
        uri = image.get("uri", "")
        tail = uri.rsplit("/", 1)[-1]
        if tail == "moby_1300.png" or (tail.startswith("ship_paint_") and tail.endswith(".png")):
            image["uri"] = uri[:len(uri) - len(tail)] + to
    text = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    text += b" " * (-len(text) % 4)
    rest = data[20 + length:]
    out = struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + len(rest)) + struct.pack("<I4s", len(text), b"JSON")
    return out + text + rest


def ship_picture(uri):
    """Whether a picture is the ship's paint (OpenRAC swaps it by its place in the level)."""
    tail = uri.rsplit("/", 1)[-1]
    return tail == "moby_1300.png" or (tail.startswith("ship_paint_") and tail.endswith(".png"))


def glb_pictures(path):
    """The picture names a .glb uses (its JSON chunk alone is read)."""
    with open(path, "rb") as f:
        head = f.read(20)
        doc = json.loads(f.read(struct.unpack_from("<I", head, 12)[0]).decode("utf-8"))
    return [image.get("uri", "") for image in doc.get("images", [])]


WRENCH_FORMS = (71, 6021, 6022)  # the Omniwrench 8000, 10000 and 12000 as OpenRAC exports them in every level


def wrench_files(out, port, cat):
    """MSF 2.12.0: the three Omniwrenches' models, for the ship's wrench menu's picture: copied as they are
    (imports/mobys/wrench_<n>.glb, catalogue wrench|n|path); their pictures come with the game's (level_files)."""
    for n, c in enumerate(WRENCH_FORMS):
        src = port / "mobys" / f"moby_{c}.glb"
        if src.is_file():
            shutil.copyfile(src, out / "mobys" / f"wrench_{n}.glb")
            cat.files.append(f"mobys/wrench_{n}.glb")
            cat.lines.append(f"wrench|{n}|imports/mobys/wrench_{n}.glb")


def level_files(out, port, cat):
    """MSF 2.4.0's layout: each level's classes.json names a mesh where it is, in imports/, so nothing is linked or
    copied into the levels' folders but the meshes wearing the ship's own paint picture (OpenRAC swaps that picture
    by its place in the level). The game's pictures the other meshes use from the levels (his fur, the chrome map:
    the same in every level) are copied into imports/textures once. Returns the files the levels keep."""
    level = set()
    for glb in sorted((out / "mobys").glob("*.glb")):
        uris = glb_pictures(glb)
        if any(ship_picture(u) for u in uris):
            level.add(f"mobys/{glb.name}")
            continue
        for uri in uris:
            name = uri.rsplit("/", 1)[-1]
            if uri.startswith("../textures/") and not (out / "textures" / name).exists() \
                    and (port / "textures" / name).is_file():
                shutil.copyfile(port / "textures" / name, out / "textures" / name)
    return level


def glb_matte(data):
    """A class's .glb without its chrome: the "_metal" node (the shine over the paint, the same triangles
    again) left without its mesh and skin. None when it has no such node."""
    length = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + length].decode("utf-8"))
    hit = False
    for node in doc.get("nodes", []):
        if str(node.get("name", "")).endswith("_metal") and "mesh" in node:
            node.pop("mesh", None), node.pop("skin", None)
            hit = True
    if not hit:
        return None
    text = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    text += b" " * (-len(text) % 4)
    rest = data[20 + length:]
    out = struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + len(rest)) + struct.pack("<I4s", len(text), b"JSON")
    return out + text + rest


def matte_copy(data, of, key, out, cat, avoid, scale):
    """Chrome Finish off: `of` (a game class or a paint's copy) without its chrome as a class of its own
    (catalogue pmatte|of|matte|scale). 0 when it has no chrome; None when no class is left."""
    m = glb_matte(data)
    if m is None:
        return 0
    try:
        copy = cat.cls(key, avoid, PAINT_POOL)
    except StopIteration:
        return None
    (out / "mobys" / f"moby_{copy}.glb").write_bytes(m)
    cat.files.append(f"mobys/moby_{copy}.glb")
    cat.lines.append(f"pmatte|{of}|{copy}|{float(scale)!r}")
    return copy


def ship_paints(port, out, cat, avoid, packs, log, aph_layers=None):
    """Each pack paint: its texture, and a copy of every class wearing the ship's paint with that texture
    (catalogue paint|n|slot|price|skill|icon|name|key and pclass|n|class|copy|scale). A paint keeps its number
    between runs (the ship word holds it in saves).
    2.13.27, a pack's Aphelion paint jobs (aphelion_paints, their layers into aph_layers by paint key): one in the
    slot of a Star Explorer job of the same pack is that paint's Aphelion version (m<n>); one alone in slot 0-17 is
    that game paint's Aphelion version (g<slot>); one alone in a new slot is a paint of the Aphelion's only
    (paint|...|key|a: no Star Explorer copies, Browse Customs lists it while she is worn)."""
    sources = {}  # class -> (its .glb, its scale), from whichever level has it
    for level in sorted(port.parent.glob("level_*")):
        try:
            scales = json.loads((level / "manifest.json").read_text(encoding="utf-8"))["classes"]["moby"]
        except (OSError, ValueError, KeyError):
            continue
        for c in PAINT_CLASSES:
            glb = level / "mobys" / f"moby_{c}.glb"
            if c not in sources and glb.is_file() and str(c) in scales:
                sources[c] = (glb, scales[str(c)].get("scale", 1.0))
    old = {line.split("|")[7]: int(line.split("|")[1]) for line in cat.old_paints}
    used, made = set(), 0
    # The game's own, copied as they are (pclass|0|...): the Ship Shack draws a game paint with them on a model
    # whose class number has the worn paint (or Chrome Finish off) there. Each also without its chrome (pmatte),
    # under the game's class and the plain copy alike (Chrome Finish, chosen in the Ship Shack's list).
    for c in PAINT_CLASSES:
        if c not in sources:
            continue
        try:
            copy = cat.cls(f"paint.plain.{c}", avoid, PAINT_POOL)
        except StopIteration:
            log("no free class left for the ship paints")
            return 0
        glb, scale = sources[c]
        data = glb.read_bytes()
        (out / "mobys" / f"moby_{copy}.glb").write_bytes(data)
        cat.files.append(f"mobys/moby_{copy}.glb")
        cat.lines.append(f"pclass|0|{c}|{copy}|{float(scale)!r}")
        m = matte_copy(data, c, f"paint.matte.{c}", out, cat, avoid, scale)
        if m is None:
            log("no free class left for the ship paints")
            return 0
        if m:
            cat.lines.append(f"pmatte|{copy}|{m}|{float(scale)!r}")
    for pack in packs:
        se_n = {}  # this pack's Star Explorer jobs: slot -> paint number
        for p in pack["ship_paints"]:
            key = f"{pack['file']}#{p.get('slot')}"
            slot = int(p.get("slot", 18))
            n = old.get(key)
            if not n or n in used or not 1 <= n <= 254:
                n = next((k for k in range(1, 255) if k not in used and k not in old.values()), None)  # 255: Original Colors
            if n is None:
                log("no paint number left: " + str(p.get("name")))
                continue
            used.add(n)
            se_n[slot] = n
            texture = f"msf_paint_{n}.png"
            (out / "textures" / texture).write_bytes(p["png"])
            cat.files.append("textures/" + texture)
            icon = str(p.get("icon", "#808080")).lstrip("#")
            icon = icon if len(icon) == 6 and all(ch in "0123456789abcdefABCDEF" for ch in icon) else "808080"
            name = "".join(ch for ch in str(p.get("name", "Custom paint")) if ch not in "|\r\n")[:39]
            price = max(0, min(100, int(p.get("price", 0)))) if slot >= 18 else 0
            skill = max(0, min(29, int(p.get("skill_points", 0)))) if slot >= 18 else 0
            cat.lines.append(f"paint|{n}|{slot}|{price}|{skill}|{icon[4:6]}{icon[2:4]}{icon[0:2]}|{name}|{key}")
            for c in PAINT_CLASSES:
                if c not in sources:
                    continue
                try:
                    copy = cat.cls(f"paint.{key}.{c}", avoid, PAINT_POOL)
                except StopIteration:
                    log("no free class left for the ship paints")
                    return made
                glb, scale = sources[c]
                data = glb_with_texture(glb.read_bytes(), texture)
                (out / "mobys" / f"moby_{copy}.glb").write_bytes(data)
                cat.files.append(f"mobys/moby_{copy}.glb")
                cat.lines.append(f"pclass|{n}|{c}|{copy}|{float(scale)!r}")
                if matte_copy(data, copy, f"paint.{key}.{c}.matte", out, cat, avoid, scale) is None:
                    log("no free class left for the ship paints")
                    return made
            made += 1
            log(f"Ship paint: {name}" + (f" (new, {price} raritanium" + (f", {skill} skill points" if skill else "")
                                          + ")" if slot >= 18 else f" (replaces paint {slot})"))
        for a in pack.get("aphelion_paints", ()):  # 2.13.27
            slot, name = int(a.get("slot", 18)), "".join(ch for ch in str(a.get("name", "Custom paint")) if ch not in "|\r\n")[:39]
            if not a.get("layers") or aph_layers is None:
                log(f"Aphelion paint {name}: no layers in the pack, left out")
                continue
            if slot in se_n:  # the Aphelion's version of the pack's own paint in that slot
                aph_layers[f"m{se_n[slot]}"] = a["layers"]
                log(f"Aphelion paint: {name} (the Aphelion's {GC_PAINTS[slot] if slot < 18 else 'paint ' + str(slot)} from this pack)")
                continue
            if slot < 18:  # the Aphelion's version of a game paint
                aph_layers[f"g{slot}"] = a["layers"]
                log(f"Aphelion paint: {name} (replaces the Aphelion's {GC_PAINTS[slot]})")
                continue
            key = f"{pack['file']}#{slot}"
            n = old.get(key)
            if not n or n in used or not 1 <= n <= 254:
                n = next((k for k in range(1, 255) if k not in used and k not in old.values()), None)
            if n is None:
                log("no paint number left: " + name)
                continue
            used.add(n)
            icon = str(a.get("icon", "#808080")).lstrip("#")
            icon = icon if len(icon) == 6 and all(ch in "0123456789abcdefABCDEF" for ch in icon) else "808080"
            price, skill = max(0, min(100, int(a.get("price", 0)))), max(0, min(29, int(a.get("skill_points", 0))))
            cat.lines.append(f"paint|{n}|{slot}|{price}|{skill}|{icon[4:6]}{icon[2:4]}{icon[0:2]}|{name}|{key}|a")
            aph_layers[f"m{n}"] = a["layers"]
            made += 1
            log(f"Aphelion paint: {name} (the Aphelion's only, new, {price} raritanium"
                + (f", {skill} skill points" if skill else "") + ")")
    return made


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
            if 6001 <= n <= 6004 or 6009 <= n <= 9999:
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


def dl_signature(t, step=4):
    """A picture's layout, whatever its colours: its brightness edges, every `step`th pixel, normalised."""
    cols = [0.299 * r + 0.587 * g + 0.114 * b for r, g, b, _ in t.colours]
    w, h, px = t.width, t.height, t.pixels
    lum = [[cols[px[y * w + x]] for x in range(0, w, step)] for y in range(0, h, step)]
    e = [abs(row[x + 1] - row[x]) + abs(lum[y + 1][x] - row[x]) for y, row in enumerate(lum[:-1]) for x in range(len(row) - 1)]
    mean = sum(e) / len(e)
    sd = (sum((v - mean) ** 2 for v in e) / len(e)) ** 0.5 or 1.0
    return [(v - mean) / sd for v in e]


def dl_cutscene_models(src, disc, log):
    """Deadlocked's finer armor models, in Dreadzone Station's (level 1) cutscene data: each a class on his
    107 joints at the cutscene's scale, followed by its story texture (256x256) and his face (128x128).
    [(class bytes, armor texture, face texture)], every one found."""
    import struct
    from formats import Texture
    from level import decoded
    entry = next((e for e in src.levels() if e["id"] == 1 and "level" in e), None)
    if entry is None:
        return []
    lba, sectors, step = entry["level"]["lba"], entry["level"]["sectors"], 16384  # the reader's limit: 64 MiB a read
    raw = b"".join(disc.sectors(lba + k, min(step, sectors - k)) for k in range(0, sectors, step))
    found, at = [], 0

    def pif(data, at):
        w, h = struct.unpack_from("<ii", data, at + 8)
        return Texture(w, h, data[at + 0x420:at + 0x420 + w * h], data[at + 0x20:at + 0x420])

    while True:
        at = raw.find(b"WAD", at)
        if at < 0:
            break
        size, = struct.unpack_from("<I", raw, at + 3)
        if not (0x20 < size <= len(raw) - at and raw[at + 7:at + 16] == b"\0" * 9):
            at += 3
            continue
        try:
            data = decoded(raw[at:at + size])
        except Exception:
            at += 3
            continue
        at += size
        for o in range(0, len(data) - 0x30, 16):
            if data[o + 8] != 107 or data[o + 4] < 60:
                continue
            table, = struct.unpack_from("<i", data, o)
            scale, = struct.unpack_from("<f", data, o + 0x24)
            if not (0x30 <= table < 0x20000 and 0.25 < scale < 0.35):
                continue
            pics, p = [], o
            while len(pics) < 2:
                p = data.find(b"2FIP", p + 4)
                if p < 0:
                    break
                w, h = struct.unpack_from("<ii", data, p + 8)
                if (w, h) == ((256, 256) if not pics else (128, 128)):
                    pics.append(pif(data, p))
            if len(pics) == 2:
                found.append((data[o:], pics[0], pics[1]))
    log(f"Deadlocked: {len(found)} cutscene armor models found")
    return found


def find_uya_port(port):
    """A level of OpenRAC's extracted Up Your Arsenal with the multiplayer skins: in the same OpenRAC folder as
    Going Commando's (port: .../rac2/data/port/<region>/level_NN), else in the usual OpenRAC folder."""
    need = [f"moby_{c}.glb" for c, _ in MP_SKINS]
    places = [str(port.parents[4] / "rac3" / "data" / "port" / "*")] if port and len(port.parents) > 4 else []
    places.append(str(Path(os.path.expanduser("~")) / "OpenRAC" / "*" / "rac3" / "data" / "port" / "*"))
    for place in places:
        for root in sorted(glob.glob(place)):
            for level in sorted(glob.glob(str(Path(root) / "level_*"))):
                if all(Path(level, "mobys", n).is_file() for n in need):
                    return Path(level)
    return None


def mp_bodies(level, picks, out, cat, avoid, sk, log):
    """Up Your Arsenal's ticked multiplayer skins on his skeleton (their joints his: MP_JOINTS), their own heads,
    their pictures copied under names of their own (the levels' moby_<n>.png are other pictures in his game)."""
    bodies = []
    keep = ("metal_chrome.png", "moby_untextured.png")  # every level's own
    for n, (c, name) in enumerate(MP_SKINS):
        if MP_TICK + n not in picks:
            continue
        try:
            prims = mp.Glb.read(level / "mobys" / f"moby_{c}.glb").prims()
        except Exception as e:
            log(f"{name}: could not be read ({e}), left out")
            continue
        names, parts = {}, []
        for q in prims:
            uri = q["uri"].rsplit("/", 1)[-1] if q["uri"] else ""
            if uri and uri not in keep and uri not in names:
                if (level / "textures" / uri).is_file():
                    names[uri] = f"msf_mp{c}_{len(names)}.png"
                    shutil.copyfile(level / "textures" / uri, out / "textures" / names[uri])
                    cat.files.append(f"textures/{names[uri]}")
                else:  # not this game's picture of that name
                    names[uri] = "moby_untextured.png"
            js = q["attrs"]["JOINTS_0"]
            attrs = dict(q["attrs"], JOINTS_0=([tuple(MP_JOINTS[j] for j in v) for v in js[0]],) + tuple(js[1:]))
            parts.append(dict(q, attrs=attrs, uri="../textures/" + names[uri] if uri in names else q["uri"]))
        key = f"mp{c}"
        try:
            slot = cat.cls(key, avoid) - 6000
        except StopIteration:
            log(f"no free class left: {name} left out")
            continue
        mp.write_class(out / "mobys" / f"moby_{slot + 6000}.glb", sk, parts, f"moby_{slot + 6000}")
        cat.files.append(f"mobys/moby_{slot + 6000}.glb")
        bodies.append({"id": key, "slot": slot, "prims": parts, "own": None, "name": name, "flags": "-mp",
                       "textures": []})
    if bodies:
        log(f"Up Your Arsenal multiplayer skins: {len(bodies)} made")
    return bodies


def dl_online(src, disc):
    """Deadlocked's multiplayer skins, in its online file (Wrench: globals/online_wad, online_data_wad): its header
    (0x68 bytes) in the table of contents; its data's +0x250 has 44 moby classes (class, core and pictures: offset
    and size each, compressed). {class: (core, [(width, height, pixels, [its palette in each team's colours])])}
    for DL_MP's, or None. A class's team palettes (Wrench: moby_low) sit before its +0x20 (gif usage), its +0xB
    (pictures << 4 | palettes a picture) of them, picture by picture."""
    import struct
    from level import decoded
    toc, at, want = src.toc, 0, [c for c, _ in DL_MP]
    while at + 16 <= len(toc):
        size, sector = struct.unpack_from("<ii", toc, at)
        if size < 8 or size > 0xFFFF:
            break
        first, count = struct.unpack_from("<ii", toc, at + 8)
        at += size
        if size != 0x68 or not 0 < count < 0x8000:
            continue
        data, found = disc.sectors(sector + first, count), {}
        for i in range(44):
            if 0x250 + 20 * i + 20 > len(data):
                break
            c, co, cs, to, ts = struct.unpack_from("<5i", data, 0x250 + 20 * i)
            if c in want and co >= 0 and cs > 0 and co + cs <= len(data) and to >= 0 and ts > 0 and to + ts <= len(data):
                found[c] = (co, cs, to, ts)
        if len(found) < len(want):
            continue
        out = {}
        try:
            for c, (co, cs, to, ts) in found.items():
                core, tl = decoded(data[co:co + cs]), decoded(data[to:to + ts])
                n, = struct.unpack_from("<i", tl, 0)
                per, many = core[0xB] & 15, core[0xB] >> 4
                gif, = struct.unpack_from("<i", core, 0x20)
                pictures = []
                for k, o in enumerate(struct.unpack_from(f"<{n}i", tl, 4)):
                    w, h = struct.unpack_from("<ii", tl, o + 8)
                    own = tl[o + 0x20:o + 0x420]
                    teams = [core[gif - (per * many - k * per - t) * 0x400:][:0x400] for t in range(per)] if k < many else []
                    pictures.append((w, h, tl[o + 0x420:o + 0x420 + w * h], teams or [own]))
                out[c] = (core, pictures)
        except Exception:
            continue
        return out
    return None


def dl_bodies(iso, picks, out, cat, avoid, sk, gc_head, log):
    """Deadlocked's ticked armors: each its finer cutscene model on his skeleton with his own head, in its story
    texture (dl<n>) and its co-op one (dl<n>d), and its full helmet from the armor file in both. Then its ticked
    multiplayer skins (DL_MP), each in red and blue."""
    import games
    import wads
    import msf_deadlocked as md
    from disc import Disc
    from formats import unpack
    from level import hero_textures, load_wad_level
    from moby_class import bangles, moby_class
    from port import PortLevelWriter
    disc = Disc(iso)
    src = wads.WadDisc(disc, wads.identify(disc))
    fmt = games.FORMATS["rac4"]
    toc, at, armor = src.toc, 0, None
    while at + 8 < len(toc):  # the global files' headers: the armor file's is 0x228 bytes (0x248: Japan, Korea)
        size, = unpack("<i", toc, at)
        if size < 8 or size > 0xFFFF:
            break
        if size in (0x228, 0x248):
            armor = at
        at += size
    if armor is None:
        raise RuntimeError("Deadlocked's armor file was not found on " + iso.name)
    base, = unpack("<i", toc, armor + 4)
    lvl = load_wad_level(src, src.level(next(e["id"] for e in src.levels() if "level" in e and e["id"] > 0)))
    tmp = Path(tempfile.mkdtemp())
    writer = PortLevelWriter(tmp, lvl)
    writer.dir = tmp
    gc_pos = [sk.bind_position(j) for j in range(len(sk.skeleton_parents()))]
    cutscene = dl_cutscene_models(src, disc, log)
    signatures = [dl_signature(t) for _, t, _ in cutscene]
    bodies, helmets = [], {}

    def glb(model, name):
        writer.textures.clear()
        writer.moby_glb(f"mobys/{name}.glb", model)
        return mp.Glb.read(tmp / "mobys" / f"{name}.glb")

    def retextured(prims, names):
        """Parts with their pictures (the writer's moby_<number>.png) renamed."""
        return [dict(p, uri="../textures/" + names[p["uri"].rsplit("/", 1)[-1]])
                if p["uri"] and p["uri"].rsplit("/", 1)[-1] in names else p for p in prims]

    def armor_file(pack):
        """A pack's armor file model and co-op pictures, and its cutscene model (model, story, face) or None."""
        m_sec, m_n, t_sec, t_n = unpack("<4i", toc, armor + 8 + pack * 16)
        mesh, coop = disc.sectors(base + m_sec, m_n), hero_textures(disc.sectors(base + t_sec, t_n))
        duo = dl_signature(coop[0])
        best = max(range(len(cutscene)), key=lambda k: sum(a * b for a, b in zip(signatures[k], duo)),
                   default=None) if cutscene else None
        if best is None or sum(a * b for a, b in zip(signatures[best], duo)) / len(duo) < 0.8:
            return mesh, coop, None
        return mesh, coop, cutscene[best]

    # Marauder's cutscene model: every armor's arms bend as its do (msf_deadlocked.arms_like)
    marauder = None
    try:
        found = armor_file(0)[2]
        if found:
            lvl.textures[("moby", 7000)], lvl.textures[("moby", 7001)] = found[1], found[2]
            marauder = glb(moby_class(found[0], [7000, 7001], "moby_dlarms", fmt=fmt, sequences=[]), "dlarms")
    except Exception as e:
        log(f"Marauder's arms could not be read ({e}): each armor's own are used")
    for pack, name in DEADLOCKED:
        if DL_TICK + pack not in picks:
            continue
        mesh, coop, found = armor_file(pack)
        if found is None:
            log(f"{name}: its cutscene model was not found, left out")
            continue
        model, story, face = found
        story_n, face_n, coop_n = 7000 + pack * 4, 7001 + pack * 4, 7002 + pack * 4
        lvl.textures[("moby", story_n)], lvl.textures[("moby", face_n)] = story, face
        lvl.textures[("moby", coop_n)] = coop[0]
        try:
            body = glb(moby_class(model, [story_n, face_n], f"moby_dl{pack}", fmt=fmt, sequences=[]), f"dl{pack}")
            last = [b for b in bangles(mesh) if b[1]][-1]  # the armor file's model: its last part, the helmet
            hat = glb(moby_class(mesh, [coop_n, face_n], f"moby_dl{pack}h", fmt=fmt, sequences=[], packet_range=last),
                      f"dl{pack}h")
        except Exception as e:
            log(f"{name}: could not be read ({e}), left out")
            continue
        files = {f"moby_{story_n}.png": (f"msf_dl{pack}_0.png", story), f"moby_{face_n}.png": (f"msf_dl{pack}_1.png", face)}
        story_prims = retextured(md.body(body, gc_pos, gc_head, marauder), {k: v[0] for k, v in files.items()})
        fit = md.head_ratio(body, gc_pos, gc_head)
        hat_prims = retextured(md.helmet(hat, hat.prims(), gc_pos, fit),  # the fur neck under it is the body's
                               {f"moby_{face_n}.png": f"msf_dl{pack}_1.png"})  # (run: dl_neck)
        used = {p["uri"].rsplit("/", 1)[-1] for p in story_prims + hat_prims if p["uri"]}
        for tname, picture in files.values():
            if tname in used:
                (out / "textures" / tname).write_bytes(picture.png())
                cat.files.append(f"textures/{tname}")
        coop_name = f"msf_dl{pack}d_0.png"
        (out / "textures" / coop_name).write_bytes(coop[0].png())
        cat.files.append(f"textures/{coop_name}")
        for suffix, title, armor_tex, prims in (("", name, f"msf_dl{pack}_0.png", story_prims),
                                                 ("d", name + " Duo", coop_name,
                                                  retextured(story_prims, {f"msf_dl{pack}_0.png": coop_name}))):
            key = f"dl{pack}{suffix}"
            c = cat.cls(key, avoid)
            mp.write_class(out / "mobys" / f"moby_{c}.glb", sk, prims, f"moby_{c}")
            cat.files.append(f"mobys/moby_{c}.glb")
            bodies.append({"id": key, "slot": c - 6000, "prims": prims, "own": None, "dome": key, "name": title,
                           "flags": "-dl", "textures": []})
            helmets[key] = {"name": title, "over": False,
                            "prims": retextured(hat_prims, {f"moby_{coop_n}.png": armor_tex})}
        log(f"{name}: classes {bodies[-2]['slot'] + 6000} and {bodies[-1]['slot'] + 6000} (Duo)")
    if DL_TICK + NINJA[0] in picks:  # Ninja Ratchet: the armor file's model alone, its own head on it
        pack, name = NINJA
        try:
            mesh, coop, _ = armor_file(pack)
            n0, n1 = 7000 + pack * 4, 7001 + pack * 4
            lvl.textures[("moby", n0)], lvl.textures[("moby", n1)] = coop[0], coop[1]
            whole = glb(moby_class(mesh, [n0, n1], f"moby_dn{pack}", fmt=fmt, sequences=[]), f"dn{pack}")
            names = {f"moby_{n0}.png": f"msf_dn{pack}_0.png", f"moby_{n1}.png": f"msf_dn{pack}_1.png"}
            pngs = {f"moby_{n0}.png": coop[0].png(), f"moby_{n1}.png": coop[1].png()}
            body_parts = md.file_skin(whole, gc_pos)
        except Exception as e:
            log(f"{name}: could not be read ({e}), left out")
        else:
            for k, v in pngs.items():
                (out / "textures" / names[k]).write_bytes(v)
                cat.files.append(f"textures/{names[k]}")
            key = f"dn{pack}"
            c = cat.cls(key, avoid)
            prims = retextured(body_parts, names)
            mp.write_class(out / "mobys" / f"moby_{c}.glb", sk, prims, f"moby_{c}")
            cat.files.append(f"mobys/moby_{c}.glb")
            bodies.append({"id": key, "slot": c - 6000, "prims": prims, "own": None, "name": name, "flags": "-dl",
                           "textures": []})
            log(f"{name}: class {c}")
    if any(t >= DLMP_TICK for t in picks):
        from formats import Texture
        online, made = dl_online(src, disc), 0
        if online is None:
            log("Deadlocked multiplayer skins: its online file was not found on " + iso.name)
        for n, (c, name) in enumerate(DL_MP):
            if online is None or DLMP_TICK + n not in picks:
                continue
            core, pictures = online[c]
            try:
                for k, (w, h, pixels, teams) in enumerate(pictures):
                    lvl.textures[("moby", 7900 + k)] = Texture(w, h, pixels, teams[0])
                skin = glb(moby_class(core, [7900 + k for k in range(len(pictures))], f"moby_md{c:04x}", fmt=fmt,
                                      sequences=[]), f"md{c:04x}")
                prims = md.mp_skin(skin, gc_pos)
            except Exception as e:
                log(f"{name}: could not be read ({e}), left out")
                continue
            for end, team in DL_TEAMS:
                names = {}
                for k, (w, h, pixels, teams) in enumerate(pictures):
                    tname = f"msf_md{c:04x}_{k}{end}.png"
                    (out / "textures" / tname).write_bytes(Texture(w, h, pixels, teams[min(team, len(teams) - 1)]).png())
                    cat.files.append(f"textures/{tname}")
                    names[f"moby_{7900 + k}.png"] = tname
                key = f"md{c:04x}{end}"
                try:
                    slot = cat.cls(key, avoid) - 6000
                except StopIteration:
                    log(f"no free class left: {name} left out")
                    continue
                parts = retextured(prims, names)
                mp.write_class(out / "mobys" / f"moby_{slot + 6000}.glb", sk, parts, f"moby_{slot + 6000}")
                cat.files.append(f"mobys/moby_{slot + 6000}.glb")
                bodies.append({"id": key, "slot": slot, "prims": parts, "own": None, "flags": "-mp", "textures": [],
                               "name": name + (" (Blue)" if end else "")})
                made += 1
        if made:
            log(f"Deadlocked multiplayer skins: {made // 2} made, red and blue")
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


# 2.13.34: Slim's Customs packs' looks as armors. Where one goes on sale: (level, at its armor vendor (else on landing),
# its name in Import Looks). Maktar's and Joba's armor vendors are their arenas' menus.
ARMOR_VENDORS = {"oozla": (1, 1, "Oozla's armor vendor"), "maktar": (2, 0, "Maktar Arena"),
                 "dobbo": (9, 1, "Dobbo's armor vendor"), "joba": (11, 0, "Joba Arena"),
                 "boldan": (13, 1, "Boldan's armor vendor"), "snivelak": (16, 1, "Snivelak's armor vendor"),
                 "grelbin": (19, 1, "Grelbin's armor vendor")}
ARMOR_LOOKS = ("uya0", "gc1", "uya1", "gc2", "uya2", "gc3", "uya3", "uya4", "gc4")  # Armor Progression's own armors
PACK_ABOUT = "A suit of armor made in Slim's Customs. It reduces damage from enemy fire by #%."


def pack_text(text, most):
    """Text the game's font can show: printable ASCII on one line, no '|' (the catalogue's divider)."""
    t = "".join(c if " " <= c <= "~" and c != "|" else " " for c in str(text or ""))
    return " ".join(t.split())[:most]


def pack_armor(look):
    """A pack look's armor settings, checked: (vendor key, playthrough, protection %, price, description), or None."""
    a = look.get("armor")
    try:
        if not isinstance(a, dict) or a.get("vendor") not in ARMOR_VENDORS:
            return None
        cm, pct, price = int(a.get("playthrough", 0)), int(a.get("protection", 0)), int(a.get("price", 0))
    except (TypeError, ValueError):
        return None
    if not (0 <= cm <= 10 and 1 <= pct <= 99 and 1 <= price <= 9999999):
        return None
    return a["vendor"], cm, pct, price, pack_text(a.get("description"), 300)


def pack_looks(bodies, packs, out, cat, avoid, sk, log):
    """The looks of the Slim's Customs packs ticked: each painted on a look imported here (its "base": the base's
    model, the pack's pictures in place of those it painted), new (pk<slot>, a class of its own, in the Cosmetics
    Stations' Custom Looks) or in place of another ("replaces": that look's place in the lists, its helmets and its
    armor; a game armor's look drawn as a class of its own). With "armor", an armor on Armor Progression (catalogue
    armor|look|key|level,at_vendor,challenge|percent|price|description), in place of the armor it replaces. Pack bodies
    carry "family" (the base: its feet, its helmets) and "pack". Returns the bodies made or changed."""
    first = {b["id"]: dict(b) for b in bodies}  # as imported, before any pack's
    by_id = {b["id"]: b for b in bodies}
    replaced, done = set(), []
    for pack in packs:
        for look in pack.get("looks", []):
            name = pack_text(look.get("name"), 40) or "Custom look"
            base = first.get(look.get("base"))
            if base is None:
                log(f"{pack['file']}: {name} is painted on {look.get('base_name') or look.get('base')}, "
                    f"which isn't imported here: left out")
                continue
            into = look.get("replaces")
            if into and (into not in by_id or into in replaced):
                log(f"{pack['file']}: {name} replaces {look.get('replaces_name') or into}, "
                    + ("which isn't imported here" if into not in by_id else "already replaced by another pack's look")
                    + ": left out")
                continue
            key = pack_text(f"pack.{pack['file']}#{name}", 200)
            try:
                if into:
                    c = cat.cls(f"pack.{into}", avoid) if into.startswith("gc") else 6000 + by_id[into]["slot"]
                else:
                    c = cat.cls(key, avoid)
            except StopIteration:
                log(f"no free class left: {name} left out")
                continue
            lid = into or f"pk{c - 6000}"
            # its pictures: by name, or a UYA look's by its place (msf_<its class>_NNNN: the class differs between installs)
            names = sorted({p["uri"].rsplit("/", 1)[-1] for p in base["prims"] if p["uri"]})
            remap = {}
            for k, (t, data) in enumerate(sorted(look.get("pngs", {}).items())):
                hit = t if t in names else next((u for u in names if u[:4] == "msf_" and t[:4] == "msf_" and
                                                 u.rsplit("_", 1)[-1] == t.rsplit("_", 1)[-1]), None)
                if hit is None or data[:8] != b"\x89PNG\r\n\x1a\n":
                    log(f"{pack['file']}: {name}: its picture {t} isn't one of {base.get('name') or base['id']}'s: left out")
                    continue
                remap[hit] = f"msf_{lid}_p{k}.png"
                (out / "textures" / remap[hit]).write_bytes(data)
            prims = recoloured(base["prims"], remap)
            mp.write_class(out / "mobys" / f"moby_{c}.glb", sk, prims, f"moby_{c}")
            cat.files.append(f"mobys/moby_{c}.glb")
            body = {"id": lid, "slot": c - 6000, "prims": prims, "own": base["own"], "dome": base.get("dome"),
                    "name": name, "flags": base["flags"], "textures": [], "family": base.get("family", base["id"]),
                    "pack": True}
            if into:
                replaced.add(into)
                by_id[into].clear()
                by_id[into].update(body)
                body = by_id[into]
            else:
                bodies.append(body)
                by_id[lid] = body
            done.append(body)
            armor = pack_armor(look)
            if armor and (lid == "gc0" or lid.startswith("dl")):
                log(f"{pack['file']}: {name}: the Commando Suit and Deadlocked's armors can't be sold: a look only")
                armor = None
            if armor:
                vendor, cm, pct, price, about = armor
                akey = ARMOR_LOOKS.index(lid) + 1 if lid in ARMOR_LOOKS else cat.armor_key(lid)
                if akey is None:
                    log(f"{pack['file']}: {name}: no room for another armor (64 at most): a look only")
                else:
                    level, at_vendor, where = ARMOR_VENDORS[vendor]
                    about = about or ("" if lid in ARMOR_LOOKS else PACK_ABOUT)
                    cat.lines.append(f"armor|{lid}|{akey}|{level},{at_vendor},{cm}|{pct}|{price}|{about}")
                    body["armor"] = (pct, price, where, cm)
            log(f"{pack['file']}: {name}: " + (f"in place of {look.get('replaces_name') or first[into].get('name') or into}"
                                               if into else "a new look")
                + (f", an armor ({body['armor'][0]}%)" if body.get("armor") else ""))
    return done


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


def ask_progression(ticks, last, out):
    """Armor Progression, explained; `last` the choices of the last run (defaults otherwise)."""
    last = last or {"progression": True}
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
    print("\nBuying an armor also gives you every armor below it that you don't own yet, and all of")
    print("their looks, at Cosmetics Stations: buy Duraplate first and you can still pick the protection")
    print("and looks of every armor below it.")
    out["progression"] = yes_no("Use Rebalanced Progression instead of Standard?", last.get("progression", True))


def ask_wrench_numbers(last, out):
    """Wrench Cheat and Class numbers, each explained."""
    last = last or {"wrench_cheat": False, "class_numbers": False}
    print("\n--- Wrench Cheat --------------------------------------------------------------------")
    print("All three Omniwrenches (8000, 10000, 12000) from the start, swapped at Ratchet's ship.")
    out["wrench_cheat"] = yes_no("Use Wrench Cheat?", last.get("wrench_cheat", False))
    print("\n--- Class numbers -------------------------------------------------------------------")
    print("For modders: Show the class number of each Ratchet cosmetic that is installed by Model Swap")
    print("Framework beside its name in-game so that you can keep track of which slots are and are not")
    print("free. This option is not necessary for normal gameplay and does not affect anything else.")
    out["class_numbers"] = yes_no("Show class numbers?", last.get("class_numbers", False))


def tick_list(entries, ticks):
    """Shows `entries` ((tick, line)) with their boxes until Enter; returns the ticks kept."""
    ticks = set(ticks)
    while entries:
        print()
        for n, (tick, line) in enumerate(entries, 1):
            print(f"  {n:2}. [{'x' if tick in ticks else ' '}] {line}")
        answer = input("\nNumbers to tick/untick (e.g. 1 3 7), A all, N none, Enter to go on: ").strip().lower()
        if not answer:
            break
        if answer == "a":
            ticks = {t for t, _ in entries}
        elif answer == "n":
            ticks = set()
        else:
            for word in answer.replace(",", " ").split():
                if word.isdigit() and 1 <= int(word) <= len(entries):
                    ticks ^= {entries[int(word) - 1][0]}
    return ticks & {t for t, _ in entries}


def heading(title):
    print(f"\n--- {title} " + "-" * max(3, 84 - len(title)))


def warning_box(lines):
    width = max(len(line) for line in lines) + 4
    print("\n+" + "=" * width + "+")
    for line in lines:
        print("|  " + line.ljust(width - 4) + "  |")
    print("+" + "=" * width + "+")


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
    if LOOKS_OFF:
        picks = set()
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
    dl_keys = []  # Deadlocked's helmets: after every other, so saved Helmet choices keep their meaning
    dls = [d for d in args.discs if d[1].game == "rac4"]
    if dls and any(DL_TICK <= t < MP_TICK or t >= DLMP_TICK for t in picks):
        more, hats = dl_bodies(dls[0][0], picks, target, cat, avoid, sk, gc_head, log)
        bodies += more
        helmets.update(hats)
        dl_keys = list(hats)
    if any(MP_TICK <= t < DLMP_TICK for t in picks):
        uya_port = find_uya_port(port)
        if uya_port:
            bodies += mp_bodies(uya_port, picks, target, cat, avoid, sk, log)
        else:
            log("Up Your Arsenal multiplayer skins: OpenRAC's Up Your Arsenal not found (play it once with OpenRAC)")
    bodies.sort(key=lambda b: b["id"][:2] == "md")  # the stations' skins list: Deadlocked's last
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
    all_keys = keys + variant_keys + dl_keys
    for b in pack_looks(bodies, getattr(args, "packs", []), target, cat, avoid, sk, log):
        colours[b["id"]] = []  # the pack's pictures, no colours (the helmets keep theirs, made above)
    made = coloured = 0
    boots = boot_parts(port, sk, target)
    if not boots:
        log("his regular boots (class 2675) not found: no boots for Carbonox saves")

    def booted(b, c, parts):
        """Class c's twin with his regular boots on (drawn where the game's boots are not there)."""
        if not boots or b.get("family", b["id"]) not in BOOTED:
            return
        try:
            t = cat.cls(f"boots.{c}", avoid, COLOUR_POOL)
        except StopIteration:
            log(f"no free class left: class {c} has no twin with boots")
            return
        mp.write_class(target / "mobys" / f"moby_{t}.glb", sk, mp.split(parts, FEET)[0] + boots, f"moby_{t}")
        cat.files.append(f"mobys/moby_{t}.glb")
        cat.lines.append(f"boots|{c}|{t}")

    # MSF 2.5.1: each helmet a class of its own on the game's helmet piece's skeleton (class 1290: two joints, every
    # vertex on joint 1). The mod draws the game's piece as it (its class number), so the game poses it as its own
    # helmet, from his head, in play, its scenes and the vendors' and stations' pictures. The piece's joint 1 sits on
    # his head joint, so its origin is at `at` on him; a helmet is its parts as they sit on his head, less `at`.
    piece = mp.Glb.read(port / "mobys" / "moby_1290.glb")
    j1 = piece.bind_position(1)
    at = tuple(j8[k] - j1[k] for k in range(3))
    kinds = {}
    for key in all_keys:
        kind = "o" if helmets[key]["over"] else "d" if key.startswith("dl") else "c"  # over his head; closed; no neck
        if key == "commando":
            kinds[key] = ("-", kind)  # the game's own piece, as it is
            continue
        try:
            c = cat.cls(f"helmet.{key}", avoid, COLOUR_POOL)
        except StopIteration:
            log(f"no free class left: helmet {key} left out")
            continue
        parts = [mp.moved(p, -at[0], -at[1], -at[2], joint=1) for p in helmets[key]["prims"]]
        mp.write_class(target / "mobys" / f"moby_{c}.glb", piece, parts, f"moby_{c}")
        cat.files.append(f"mobys/moby_{c}.glb")
        kinds[key] = (str(c - 6000), kind)
    # MSF 2.5.19: the flight between planets that a save loads into has no helmet piece (the game's scene is Ratchet,
    # the ship and its parts), so the mod draws there one class, the look worn with its helmet, written by the mod from
    # the look's .glb and these: each helmet's parts on his skeleton (flight_h<n>, n its place in the catalogue's
    # helmet lines), and the game's own looks in this tool's layout (flight_look_<n>.glb; theirs are the levels').
    flight_keys = [k for k in all_keys if k in kinds]
    for n, key in enumerate(flight_keys):
        mp.write_flight_piece(target / "mobys" / f"flight_h{n}", helmets[key]["prims"], f"flight_h{n}")
    for b in bodies[:4]:
        mp.write_class(target / "mobys" / f"flight_look_{b['slot']}.glb", sk, b["prims"], f"flight_look_{b['slot']}")
    free = [c for c in COLOUR_POOL if c not in cat.used and c not in avoid and c not in cat.old.values()]
    if free:  # the mod's own file (imports/mobys/flight.gltf), so no class| line
        cat.used.add(free[-1])
        cat.lines.append(f"flight|{free[-1] - 6000}")
    else:
        log("no free class left: the flight between planets shows no helmet")
    # Every look as it is, and once under each kind of helmet: with his head (a helmet over it), headless (a closed
    # helmet; his neck kept) and with no head (Deadlocked's, with a fur neck that turns with his head into it).
    closed = any(k[1] == "c" for k in kinds.values())
    no_head = any(k[1] == "d" for k in kinds.values())
    # Helmets with parts that move on his joints of their own (Carbonox's and Infernox's ear covers, on his ears):
    # the game's piece moves only with his head, so these are also made into each look (MSF 2.5.4: drawn when
    # worn, the piece's copy in the stations' and vendors' pictures).
    def moving(prims):
        for p in prims:
            joints, weights = p["attrs"]["JOINTS_0"][0], p["attrs"]["WEIGHTS_0"][0]
            if any(j[k] != mp.HEAD_JOINT and w[k] > 0.01 for j, w in zip(joints, weights) for k in range(4)):
                return True
        return False
    moving_keys = [k for k in all_keys if k != "commando" and moving(helmets[k]["prims"])]
    if moving_keys:
        log("helmets made into each look (their parts move on his joints): " + ", ".join(moving_keys))
    dl_neck = []
    if no_head:
        import msf_deadlocked as md
        dl_neck = md.neck([sk.bind_position(j) for j in range(len(sk.skeleton_parents()))], gc_head)

    for b in bodies:
        booted(b, b["slot"] and 6000 + b["slot"], b["prims"])  # the game's own look (class 0, 6001, 6002)
    for b in bodies:
        own = b["own"] or b.get("dome")
        body, _ = mp.split(b["prims"], head)
        headless, _ = mp.split(b["prims"], head, neck)
        with_head = body + gc_head if b["own"] else b["prims"]  # his own head, in place of a built-in helmet
        cat.lines.append(f"look|{b['id']}|{b['slot']}|{own or '-'}|{b['flags']}|{b['name']}")
        fam = b.get("family", b["id"])  # a pack's look: the look whose model it is
        if b.get("pack"):
            cat.lines.append(f"family|{b['id']}|{fam}")
        if b["own"]:
            cat.lines.append(f"builtin|{b['id']}")  # its own helmet is part of it (not drawn apart)
        if (fam[:2] in ("mp", "md", "dn") or (fam.startswith("uya") and "armor" not in b["flags"])) \
                and (fam[:6] if fam.startswith("md") else fam) not in HAT_SKINS:
            cat.lines.append(f"nohats|{b['id']}")  # a helmet over its head would float: only those in place of it
        looks = [(0, None, {})] + colours[b["id"]]
        for n, cname, remap in looks:
            if n:
                cat.lines.append(f"colour|{b['id']}|{n}|{cname}")
            forms = [("-", b["prims"])] if n else []
            if b["own"]:
                forms.append(("none", with_head))
            if closed:
                forms.append(("~bare", headless))
            if no_head:
                forms.append(("~body", body))
            for key in moving_keys:
                if key in (b["own"], f"{b['own']}~{n}") and not (n and key == b["own"]):
                    continue  # the whole look is that already
                kind = kinds[key][1]
                forms.append((key, (with_head if kind == "o" else body if kind == "d" else headless)))
            for key, parts in forms:
                parts = recoloured(parts, remap) + (dl_neck if key == "~body" else [])
                if key in moving_keys:
                    parts = parts + (dl_neck if kinds[key][1] == "d" else []) + helmets[key]["prims"]
                # a look's own class goes below 6256 (the save keeps its slot in a byte); the others above
                base = not n and key == "none" and not b["id"].startswith("dl")
                try:
                    c = cat.cls(f"{b['id']}~{n}.{key}" if n else f"{b['id']}.{key}", avoid,
                                POOL if base else COLOUR_POOL)
                except StopIteration:
                    log(f"no free class left: {b['id']} {key} left out")
                    continue
                mp.write_class(target / "mobys" / f"moby_{c}.glb", sk, parts, f"moby_{c}")
                cat.files.append(f"mobys/moby_{c}.glb")
                booted(b, c, parts)
                if key.startswith("~"):
                    cat.lines.append(f"base|{b['id']}|{n}|{'c' if key == '~bare' else 'd'}|{c - 6000}")
                else:
                    cat.lines.append(f"ccombo|{b['id']}|{n}|{key}|{c - 6000}" if n else f"combo|{b['id']}|{key}|{c - 6000}")
                made += 1 if base else 0
                coloured += 0 if base else 1
        log(f"{b['name'] or 'Going Commando armor ' + b['id'][2:]}: done"
            + (f" ({len(colours[b['id']])} colours)" if colours[b["id"]] else ""))
    packs = list(args.packs)
    uya_pictures = find_uya_paints(port) if getattr(args, "uya_paints", None) else None
    if uya_pictures:
        packs.insert(0, uya_pack(uya_pictures, args.uya_paints, port, log))
    aph_layers = {}  # a pack's Aphelion paint jobs: paint key -> {picture: layer PNG}
    if ship_paints(port, target, cat, avoid, packs, log, aph_layers):
        log("Ship paints: buy the new ones at the Ship Shack (Square, Browse Customs)")
    # Whole ships for the Star Explorer, in every paint (msf_ships): sold in Browse Customs too. The paints left out
    # (aph_skip: g<n> for a game paint, the pack key for another) are not built on them.
    rows = [line.split("|") for line in cat.lines if line.startswith("paint|")]
    skip_keys = set(getattr(args, "aph_skip", ()))
    painted = [(int(f[1]), target / "textures" / f"msf_paint_{f[1]}.png") for f in rows if f[8:9] != ["a"]]
    names = {**{f"g{v}": name for v, name in enumerate(GC_PAINTS)}, **{f"m{f[1]}": f[6] for f in rows}}
    skip = {k for k in skip_keys if k.startswith("g")} | {f"m{f[1]}" for f in rows if f[7] in skip_keys}
    silver = (mod / "assets" / "showroom_silver.png") if mod else HERE.parent / "showroom_silver.png"
    if ms.build(port, target, cat, avoid, PAINT_POOL, painted, getattr(args, "folder_path", None), log,
                silver=silver if silver.is_file() else None, skip=skip, names=names, own_layers=aph_layers,
                keys={f"m{f[1]}": f[7] for f in rows}):
        log("Ships: buy them at the Ship Shack (Square, Browse Customs)")
    wrench_files(target, port, cat)
    level = level_files(target, port, cat)
    for f in glob.glob(str(target / "textures" / "*.png")):
        cat.files.append("textures/" + Path(f).name)
    cat.files = sorted(set(cat.files))
    cat.lines[:0] = [f"helmet|{k}|{helmets[k]['name']}|{kinds[k][0]}|{kinds[k][1]}" for k in all_keys if k in kinds]
    cat.write(level)
    log(f"{made + coloured} looks made ({coloured} of them colours and forms under helmets), "
        f"{len([k for k in kinds.values() if k[0] != '-'])} helmets on the game's helmet piece")
    return mod, target


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--openrac", required=True)
    ap.add_argument("--mod")
    ap.add_argument("--port")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--iso-folder")
    ap.add_argument("--from-game", action="store_true")  # opened by the mod as the game started
    ap.add_argument("--folder")  # the player's folder for Slim's Customs packs
    args = ap.parse_args()
    # OpenRAC's disc readers: extractor/ (older builds: editor/; an update can leave an old editor/ behind)
    editor = next((Path(args.openrac) / d for d in ("extractor", "editor")
                   if (Path(args.openrac) / d / "level.py").is_file()), Path(args.openrac) / "editor")
    sys.path.insert(0, str(editor))
    os.chdir(editor)
    ap_folder = args.folder or (str(remembered_folder()) if remembered_folder() else None)
    args.folder_path = ap_folder  # Tools of Destruction's files are looked for in it too (msf_ships)
    args.discs = find_discs(args.iso_folder or ap_folder)
    uya = [d for d in args.discs if d[1].game == "rac3"]
    dl = [d for d in args.discs if d[1].game == "rac4"]
    if args.all:
        args.packs = read_packs(Path(ap_folder) if ap_folder else None, print)
        args.uya_paints = {v for v, *_ in UYA_PAINTS}
        args.aph_skip = set()
        found = find_mod(args.mod)
        last = read_settings(found / "imports") if found else None
        mod, target = run(args, ({p for p, *_ in UYA} if uya else set()) |
                          ({DL_TICK + p for p, _ in DEADLOCKED + [NINJA]} if dl else set()) |
                          ({DLMP_TICK + n for n in range(len(DL_MP))} if dl else set()) |
                          {MP_TICK + n for n in range(len(MP_SKINS))}, print)
        write_settings(target, last or {"progression": True})
        print("Written to", target)
        return
    mod = find_mod(args.mod)
    print("Slim Cognito's; The only inspections we pass are yours.\n")
    print("Model Swap Framework: Import Looks\n")
    if showroom_on(mod):
        warning_box(["Showroom Star Explorer is turned on.",
                     "It is part of Model Swap Framework now, and the two can't run together.",
                     "Turn Showroom Star Explorer off in the launcher (Mods tab) to use",
                     "Model Swap Framework, then run Import Looks again."])
        input("\nPress Enter to close.")
        return
    if LOOKS_OFF:
        warning_box(["OpenRAC on this device does not have the capacity for more Ratchet looks yet.",
                     "It will support them in a future update. Ratchet's looks are left out here;",
                     "the ships, their paints and the rest come in as ever."])
    last_settings = read_settings(mod / "imports") if mod else None
    try:
        last = json.loads((mod / "imports" / CHOICES).read_text(encoding="utf-8")) if mod else {}
    except (OSError, ValueError):
        last = {}
    print("Mod:", mod if mod else "not found (files go beside this tool; move imports into the mod's folder)")
    if not ap_folder:  # the one question (the discs and packs are found in it): asked until a folder is chosen
        print()
        picked = ask_folder()
        if picked:
            ap_folder = str(picked)
            args.folder_path = ap_folder
            args.discs = find_discs(args.iso_folder or ap_folder)
            uya = [d for d in args.discs if d[1].game == "rac3"]
            dl = [d for d in args.discs if d[1].game == "rac4"]
    print("Your folder:", ap_folder or "none")
    port = find_port(args.port, mod)
    mp_found = not LOOKS_OFF and find_uya_port(port) is not None
    uya_pictures = find_uya_paints(port)
    tod = ms.find_tod(ap_folder)
    missing = []
    # The catalogue of the last run: what was imported then is ticked now (the first time: everything)
    keys = []
    if mod:
        try:
            keys = [line.split("|")[2] for line in (mod / "imports" / "catalogue.txt").read_text(
                encoding="utf-8").splitlines() if line.startswith("class|")]
        except OSError:
            pass
    settings = {}
    picks = set()

    # Up Your Arsenal: its looks (the disc), its multiplayer skins and ship paints (OpenRAC's Up Your Arsenal)
    args.uya_paints = set()
    if uya or mp_found or uya_pictures:
        heading("Up Your Arsenal")
        print("Found:", ", ".join(x for x in (f"{uya[0][0].name} ({uya[0][1].key.upper()})" if uya else "",
                                              "OpenRAC's Up Your Arsenal" if mp_found or uya_pictures else "") if x))
        want_uya = yes_no("Install Up Your Arsenal content?", last.get("uya", True))
    else:
        want_uya = False
        missing.append("Up Your Arsenal")
    if (mp_found or uya_pictures) and not uya and not LOOKS_OFF:
        missing.append("Up Your Arsenal's disc image (its armors and skins)")
    if want_uya:
        entries = ([(pack, name + ("   (armor)" if n < 5 else "")) for n, (pack, name, *_) in enumerate(UYA)] if uya else []) + \
                  ([(MP_TICK + n, f"{name}   (multiplayer skin)") for n, (_, name) in enumerate(MP_SKINS)] if mp_found else [])
        ticks = {t for t, _ in entries}
        if any(k[:3] == "uya" for k in keys):
            ticks = {int(k[3:]) for k in keys if k[:3] == "uya" and k[3:].isdigit()} | {t for t in ticks if t >= MP_TICK}
        if any(k[:2] == "mp" for k in keys):
            ticks = {t for t in ticks if t < MP_TICK} | {MP_TICK + n for n, (c, _) in enumerate(MP_SKINS) if f"mp{c}" in keys}
        if entries:
            heading("Up Your Arsenal Looks")
            picks |= tick_list(entries, ticks)
    ask_progression(picks, last_settings, settings)
    if want_uya and uya_pictures:
        heading("Up Your Arsenal Ship Paints")
        print("New paints for the Star Explorer (and the Aphelion), bought at the Ship Shack (Square, Browse Customs).")
        print("Up Your Arsenal's other paints are Going Commando's own, so they are left out.")
        # ticked: those picked last time, and any paint added since (uya_known; before it, all but Hooked On Onyx)
        known = set(last.get("uya_known", [v for v, *_ in UYA_PAINTS if v not in UYA_FROM_GC]))
        args.uya_paints = tick_list([(v, name + ("   (Going Commando's unused paint)" if v in UYA_FROM_GC else ""))
                                     for v, name, *_ in UYA_PAINTS],
                                    set(last.get("uya_paints", [v for v, *_ in UYA_PAINTS])) |
                                    {v for v, *_ in UYA_PAINTS if v not in known})
        last["uya_known"] = [v for v, *_ in UYA_PAINTS]

    # Deadlocked / Gladiator: its armors, Ninja Ratchet, its multiplayer skins (the disc)
    if dl:
        heading("Ratchet: Deadlocked / Gladiator")
        print("Found:", f"{dl[0][0].name} ({dl[0][1].key.upper()})")
        if yes_no("Install Deadlocked / Gladiator content?", last.get("dl", True)):
            entries = [(DL_TICK + pack, f"{name} and {name} Duo   (armor)") for pack, name in DEADLOCKED] + \
                      [(DL_TICK + NINJA[0], f"{NINJA[1]}   (skin, with its own head)")] + \
                      [(DLMP_TICK + n, f"{name}   (multiplayer skin, red and blue)") for n, (_, name) in enumerate(DL_MP)]
            ticks = {t for t, _ in entries}
            if any(k[:2] == "dl" for k in keys):  # imported before: as then (newer additions ticked the first time)
                ticks = {DL_TICK + int(k[2:]) for k in keys if k[:2] in ("dl", "dn") and k[2:].isdigit()}
                ticks |= {DLMP_TICK + n for n, (c, _) in enumerate(DL_MP) if f"md{c:04x}" in keys}
                if f"dn{NINJA[0]}" not in keys:
                    ticks.add(DL_TICK + NINJA[0])
                if not any(k[:2] == "md" for k in keys):
                    ticks |= {t for t, _ in entries if t >= DLMP_TICK}
                elif not any(f"md{c:04x}" in keys for c in DL_MP_ADDED):
                    ticks |= {DLMP_TICK + n for n, (c, _) in enumerate(DL_MP) if c in DL_MP_ADDED}
            picks |= tick_list(entries, ticks)
            last["dl"] = True
        else:
            last["dl"] = False
    elif not LOOKS_OFF:
        missing.append("Ratchet: Deadlocked / Gladiator")

    # Tools of Destruction: the Aphelion, in each paint it can be built in
    args.aph_skip = set()
    if tod:
        heading("Tools of Destruction: the Aphelion")
        print(f"Found: {tod.name}. The Aphelion comes in its Original Colors and in each paint ticked here")
        print("(paints from your .zip and .rar packs are chosen further on).")
        aph = [(f"g{v}", name) for v, name in enumerate(GC_PAINTS) if v != 17 or (
            (mod / "assets" / "showroom_silver.png").is_file() if mod else False)] + \
              [(f"Up Your Arsenal#{UYA_PAINT_SLOT + v}", f"{name}   (Up Your Arsenal)") for v, name, *_ in UYA_PAINTS
               if v in args.uya_paints]
        skipped = set(last.get("aph_skip", []))
        kept = tick_list(aph, {k for k, _ in aph if k not in skipped})
        args.aph_skip = {k for k, _ in aph if k not in kept} | (skipped - {k for k, _ in aph})
    else:
        missing.append("Tools of Destruction")
        if ms.TOD_HELP:
            print("\nTools of Destruction: " + ms.TOD_HELP)

    # Going Commando's preview disc (8 Aug 2003): its ammo crate and ammo drop, by texture pack
    import msf_preview
    preview, want_preview = msf_preview.find(ISOS_SEEN), None
    if preview:
        heading(msf_preview.NAME)
        print(f"Found: {preview.name}. Its ammo crate and ammo drop replace the game's own.")
        want_preview = yes_no("Install the preview's Ammo Crate and Ammo Drop?", last.get("preview", True))
        last["preview"] = want_preview
    else:
        missing.append(msf_preview.NAME)

    ask_wrench_numbers(last_settings, settings)

    # Slim's Customs packs (.zip, .rar) in the folder: each can be left out
    packs = read_packs(Path(ap_folder) if ap_folder else None, print)
    if packs:
        heading("Packs of ship paints and looks")
        off = set(last.get("packs_off", []))
        kept = tick_list([(p["file"], f"{p['file']}   ({len(p['ship_paints'])} ship paints"
                           + (f", {len(p['aphelion_paints'])} Aphelion paints" if p.get("aphelion_paints") else "")
                           + (f", {len(p['looks'])} looks" if p["looks"] else "")
                           + (f" ({n} of them armors)" if (n := sum(1 for lk in p["looks"] if pack_armor(lk))) else "")
                           + ")") for p in packs],
                         {p["file"] for p in packs if p["file"] not in off})
        args.packs = [p for p in packs if p["file"] in kept]
        armors = [(lk, pack_armor(lk)) for p in args.packs for lk in p["looks"] if pack_armor(lk)]
        if armors:  # 2.13.34: on Armor Progression with the armors above, in order of protection
            print("\nArmors from your packs (each joins Armor Progression by its protection):")
            for lk, (vendor, cm, pct, price, _) in sorted(armors, key=lambda a: a[1][2]):
                into = f"   (in place of {lk.get('replaces_name') or lk['replaces']})" if lk.get("replaces") else ""
                print(f"  {pack_text(lk.get('name'), 40):<18} {pct:>2}% damage reduction  {price:>9,} bolts  "
                      f"{ARMOR_VENDORS[vendor][2]}" + (f", Challenge Mode {cm} and above" if cm else "") + into)
        last["packs_off"] = sorted((off - {p["file"] for p in packs}) | {p["file"] for p in packs if p["file"] not in kept})
    else:
        args.packs = []

    last.update(uya=want_uya, uya_paints=sorted(args.uya_paints) if want_uya else last.get("uya_paints", []),
                aph_skip=sorted(args.aph_skip))
    print("\nWorking...")
    try:
        mod_found, target = run(args, picks, print)
        write_settings(target, settings)
        (target / CHOICES).write_text(json.dumps(last, indent=1), encoding="utf-8")
    except RuntimeError as e:
        print("\n" + str(e))
        if args.from_game:
            print("Import Looks opens again the next time you start the game.")
        input("\nPress Enter to close.")
        return
    if preview and port:
        try:
            msf_preview.install(preview, port, print, remove=not want_preview)
        except Exception as e:  # its own; the looks are done
            print(f"{msf_preview.NAME}: not installed ({e})")
    print("\nDone. Written to", target)
    if not mod_found:
        print("Move the imports folder into the Model Swap Framework mod's folder.")
    elif args.from_game:
        print("\nNow RESTART YOUR GAME to use them: close it, start it again" +
              ("." if LOOKS_OFF else ", then visit a Cosmetics Station (beside the weapon vendors)."))
    else:
        print("\nStart your game (or restart it, if it's running) to use them" +
              ("." if LOOKS_OFF else " at a Cosmetics Station (beside the weapon vendors)."))
    if missing:
        print()
    for game in missing:
        print(f"Note: {game} not found, add files to directory and re-run Import Looks to import from this game.")
    print("\nPleasure doin' business with ya.")
    input("\nPress Enter to close.")


if __name__ == "__main__":
    main()
