"""Model Swap Framework Installer 3.6.0: where the other games are, by Slim Cognito (MIT).

Found on their own first (the user's order): the copies of the discs OpenRAC keeps when it sets a game up
(<install>/rac3/data/iso_data/rac3/disc.iso for Up Your Arsenal, rac4 for Deadlocked), the paths picked last time, then
disc images in the usual places (Downloads, Documents, Desktop, Games, ROMs, EmuDeck's roms, a drive's Games folder),
Tools of Destruction in RPCS3's own folder. Then one page shows each as a path box, checked, with Browse (the system's
own file window), for the player to fill in what wasn't found. Pure Python."""
import glob
import os
import shutil
import subprocess
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
# each box: its key, its title, what it is for, a file (an .iso) or a folder, optional; and where it is remembered
_RETAIL = ("MSF needs a legal retail copy of the game to import assets from locally on your system. If you have this "
           "game installed via {}, this box might already be filled with a path, and you don't have to do anything. If "
           "not, please be sure to point MSF to your game files.")
BOXES = [  # 3.6.1: the user's wording
    ("uya", "Ratchet & Clank 3: Up Your Arsenal", _RETAIL.format("OpenRAC"), "file", "uya-iso.txt"),
    ("dl", "Ratchet: Deadlocked / Gladiator", _RETAIL.format("OpenRAC"), "file", "dl-iso.txt"),
    ("tod", "Ratchet & Clank: Tools of Destruction", _RETAIL.format("RPCS3"), "folder", "tod-path.txt"),
    ("preview", "Ratchet & Clank 2: Going Commando August 8 2003 Preview", "If you have a copy of this preview build of "
     "the game, MSF can import its textures for the Ammo Crate and Ammo Drop.", "file", "preview-iso.txt"),
    ("packs", "Slim's Customs Packs", "MSF can import custom ship paints for the Star Explorer and Aphelion, and even "
     "custom skins for Ratchet, all of which you can create via the workshops located in the Open button in Model Swap "
     "Framework's OpenRAC mod settings page. Any skins you create can be exported to package files for this installer to "
     "then inject into your game, and this is where you show the installer where you put those packages. You can also "
     "install the Slim's Customs Starter Pack from the OpenRAC Discord this way, if you don't want to make your own.",
     "folder", "msf-folder.txt"),
]
ISO_MIN = 100 << 20  # a disc image is bigger than this
ISO_PLACES = ["Downloads", "Documents", "Desktop", "Games", "ROMs", "roms", "ISOs", "Emulation/roms/ps2",
              "Emulation/roms/ps3"]
_ids = {}


def identify(iso):
    """The editor's idea of a disc image (its .game: rac3, rac4), None for none it knows. Cached."""
    key = str(iso)
    if key not in _ids:
        from disc import Disc
        import wads
        try:
            _ids[key] = wads.identify(Disc(Path(iso)))
        except Exception:  # not a disc the editor knows
            _ids[key] = None
    return _ids[key]


def openrac_roots(mod):
    """OpenRAC's install folders (each holding rac2/, rac3/, rac4/): the mod's own, then the usual ones."""
    roots = []
    if mod:
        try:
            roots.append(Path(mod).resolve().parents[3])  # <install>/rac2/data/plugins/<mod>
        except IndexError:
            pass
    roots += [Path(p) for p in sorted(glob.glob(str(Path.home() / "OpenRAC" / "*")))]
    out = []
    for r in roots:
        if r.is_dir() and r not in out:
            out.append(r)
    return out


def openrac_disc(roots, game):
    """OpenRAC's copy of a game's disc (rac3, rac4), or None."""
    for r in roots:
        p = r / game / "data" / "iso_data" / game / "disc.iso"
        if p.is_file():
            return p
    return None


def _places():
    home = Path.home()
    out = [home / p for p in ISO_PLACES]
    if os.name == "nt":
        for d in "CDEFGH":
            out += [Path(f"{d}:/Games"), Path(f"{d}:/ISOs"), Path(f"{d}:/ROMs"), Path(f"{d}:/Emulation/roms/ps2")]
    else:
        out += [Path(p) for p in glob.glob("/run/media/*/*/Emulation/roms/ps2") + glob.glob("/media/*/*/Emulation/roms/ps2")]
    return [p for p in out if p.is_dir()]


def usual_isos(most=3):
    """Disc images (.iso, over 100 MB) in the usual places, up to `most` folders deep."""
    found = []
    for place in _places():
        base = len(place.parts)
        for root, dirs, files in os.walk(place):
            if len(Path(root).parts) - base >= most:
                dirs[:] = []
            dirs[:] = [d for d in dirs if not d.startswith(".")]
            for n in files:
                if n.lower().endswith(".iso"):
                    p = Path(root, n)
                    try:
                        if p.stat().st_size > ISO_MIN and p not in found:
                            found.append(p)
                    except OSError:
                        pass
    return found


def remembered(name):
    try:
        p = (HERE / name).read_text(encoding="utf-8").strip()
        return p if p and Path(p).exists() else ""
    except OSError:
        return ""


def remember(values):
    for key, _, _, _, name in BOXES:
        v = (values.get(key) or "").strip()
        try:
            if v:
                (HERE / name).write_text(v, encoding="utf-8")
            elif (HERE / name).is_file():
                (HERE / name).write_text("", encoding="utf-8")
        except OSError:
            pass


def find(mod, log=lambda s: None):
    """Each box's path found on its own ("" none), and every disc image seen."""
    import msf_ships as ms
    import msf_preview
    roots = openrac_roots(mod)
    values = {key: remembered(name) for key, _, _, _, name in BOXES}
    isos = [Path(values[k]) for k in ("uya", "dl", "preview") if values[k]]
    for game, key in (("rac3", "uya"), ("rac4", "dl")):
        own = openrac_disc(roots, game)
        if own:  # OpenRAC's copy first
            values[key] = str(own)
            isos.insert(0, own)
    folder = values["packs"]
    if folder:  # the packs' folder, where older versions found everything
        for root, _, files in os.walk(folder):
            isos += [Path(root, n) for n in sorted(files) if n.lower().endswith(".iso")]
    isos += usual_isos()
    for key, game in (("uya", "rac3"), ("dl", "rac4")):
        if values[key] and getattr(identify(values[key]), "game", None) == game:
            continue
        values[key] = next((str(i) for i in isos if i.is_file() and getattr(identify(i), "game", None) == game), "")
    if not values["preview"]:
        p = msf_preview.find(isos)
        values["preview"] = str(p) if p else ""
    if not values["tod"]:
        tod = ms.find_tod(folder or None)
        if tod:
            values["tod"] = str(tod.usr.parent) if hasattr(tod, "usr") else str(Path(tod.path).parent)
    if not values["packs"]:
        dl = Path.home() / "Downloads"
        values["packs"] = str(dl) if dl.is_dir() and count_packs(dl, 1, 2) else ""
    return values, isos


_rar = {}  # rar_names' answers, by path, size and time


def rar_names(path):
    """The names of the files in a .rar, listed (not unpacked) by whichever reader this computer has (tar on Windows 10
    and later, bsdtar, 7-Zip, unrar), or None when none can. 3.6.1: listing first, so a big .rar that isn't a pack (a
    packs folder can be Downloads) costs a moment, not an unpacking."""
    try:
        st = os.stat(path)
    except OSError:
        return None
    key = (str(path), st.st_size, st.st_mtime)
    if key in _rar:
        return _rar[key]
    quiet = {"creationflags": 0x08000000} if os.name == "nt" else {}  # CREATE_NO_WINDOW
    got = None
    for tool, args in (("tar", ["-tf"]), ("bsdtar", ["-tf"]), ("7z", ["l", "-slt", "-ba"]), ("7za", ["l", "-slt", "-ba"]),
                       ("unrar", ["lb"])):
        exe = shutil.which(tool) or (shutil.which(r"C:\Program Files\7-Zip\7z.exe") if tool == "7z" else None)
        if not exe:
            continue
        try:
            r = subprocess.run([exe] + args + [str(path)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                               stdin=subprocess.DEVNULL, timeout=30, **quiet)
        except (OSError, subprocess.SubprocessError):
            continue
        if r.returncode:
            continue
        lines = r.stdout.decode("utf-8", "replace").splitlines()
        if tool.startswith("7z"):
            lines = [x[7:] for x in lines if x.startswith("Path = ")]
        got = [x.strip().replace("\\", "/") for x in lines if x.strip()]
        break
    _rar[key] = got
    return got


def count_packs(folder, most=None, deep=None):
    """How many Slim's Customs packs (a .zip or .rar with a customs.json) are in `folder`, `deep` folders down at most."""
    n, base = 0, len(Path(folder).parts)
    for root, dirs, files in os.walk(folder):
        if deep is not None and len(Path(root).parts) - base >= deep:
            dirs[:] = []
        for name in files:
            low = name.lower()
            if low.endswith(".zip"):
                try:
                    with zipfile.ZipFile(Path(root, name)) as z:
                        n += "customs.json" in z.namelist()
                except (OSError, zipfile.BadZipFile):
                    pass
            elif low.endswith(".rar"):
                n += "customs.json" in (rar_names(Path(root, name)) or ())
            if most and n >= most:
                return n
    return n


def check(key, value):
    """(ok, what it is) for a box's path: ok True when it is what the box wants, None when empty."""
    import msf_ships as ms
    import msf_preview
    value = (value or "").strip().strip('"')
    if not value:
        return None, "Not found: this game's content is left out." if key in ("uya", "dl") else "None: left out."
    p = Path(value)
    if not p.exists():
        return False, "There's nothing at this path."
    if key in ("uya", "dl"):
        if not p.is_file():
            return False, "Choose the disc image itself (.iso)."
        v = identify(p)
        want = {"uya": "rac3", "dl": "rac4"}[key]
        if getattr(v, "game", None) != want:
            return False, "Not " + ("an Up Your Arsenal" if key == "uya" else "a Deadlocked / Gladiator") + " disc image."
        return True, f"Found: {p.name} ({v.key.upper()})"
    if key == "preview":
        return (True, f"Found: {p.name}") if p.is_file() and msf_preview.is_preview(p) else \
            (False, "Not the preview disc of 8 August 2003.")
    if key == "tod":
        tod = ms.find_tod(str(p if p.is_dir() else p.parent))
        return (True, "Found: " + tod.name) if tod else (False, ms.TOD_HELP or "Tools of Destruction's files aren't in it.")
    if key == "packs":
        if not p.is_dir():
            return False, "Choose a folder."
        n = count_packs(p)
        return (True, f"{n} pack{'s' if n != 1 else ''} in it.") if n else (False, "No Slim's Customs packs in it.")
    return False, ""
