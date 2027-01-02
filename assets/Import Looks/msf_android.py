"""Model Swap Framework: an Android copy (3.4.0), by Slim Cognito (MIT).

Import Looks can't run on a phone (no Python there, and a mod's page can't read other discs or write mod folders),
so it runs here and this makes one .zip to take to the phone: Model Swap Framework's Android build (its release's
android-arm64 archive, of the same version as the mod installed here) with this computer's imported looks
(imports/) in it. On the phone, the OpenRAC Launcher installs it like any mod archive (Mods, Add a mod, File...).
The release archive is taken from your folder or Downloads if it is there, else from the mod's GitHub releases.
Nothing else is sent anywhere; the copy holds no paths of this computer.
"""
import json
import os
import urllib.request
import zipfile
from pathlib import Path

REPO = "slimcognitohimself/slim-gc-model-swap-framework"
MOD_ID = "rac2-model-swap-framework"
FIXED = (2026, 1, 1, 0, 0, 0)  # every entry's date: nothing of when or where it was made
LEFT_OUT = {"openrac-path.txt", "msf-folder.txt", "uya-iso.txt", "dl-iso.txt", "tod-path.txt", "preview-iso.txt"}  # this computer's own notes


def version_of(mod):
    return json.loads((mod / "openrac-mod.json").read_text(encoding="utf-8"))["version"]


def release_zip(version, folders, log):
    """The release's Android archive (or its whole one) for `version`: from `folders`, else downloaded."""
    names = [f"{MOD_ID}-{version}-android-arm64.zip", f"{MOD_ID}-{version}.zip"]
    for folder in folders:
        for name in names:
            p = Path(folder) / name
            if p.is_file():
                log(f"Found {name} in {p.parent.name}.\n")
                return p.read_bytes()
    log(f"Downloading Model Swap Framework {version} for Android from its GitHub releases...\n")
    head = {"User-Agent": "Model-Swap-Framework-Import-Looks", "Accept": "application/vnd.github+json"}
    with urllib.request.urlopen(urllib.request.Request(f"https://api.github.com/repos/{REPO}/releases?per_page=30",
                                                       headers=head), timeout=60) as r:
        releases = json.load(r)
    for rel in releases:
        for asset in rel.get("assets", []):
            if asset.get("name") == names[0]:
                with urllib.request.urlopen(urllib.request.Request(asset["browser_download_url"], headers={
                        "User-Agent": head["User-Agent"]}), timeout=600) as r:
                    return r.read()
    raise RuntimeError(f"Model Swap Framework {version}'s Android build isn't on its releases page yet. Put "
                       f"{names[0]} (from github.com/{REPO}/releases) in your folder and try again.")


def make(mod, out_folder, extra_folders, log):
    """The Android copy, written into out_folder; returns its path."""
    import io
    version = version_of(mod)
    data = release_zip(version, [d for d in [out_folder, *extra_folders] if d], log)
    src = zipfile.ZipFile(io.BytesIO(data))
    manifest = json.loads(src.read("openrac-mod.json"))
    if "android-arm64" not in (manifest.get("plugin") or {}):
        raise RuntimeError("That archive has no Android build in it.")
    out = Path(out_folder) / f"Model Swap Framework {version} for Android.zip"
    imports = mod / "imports"
    files = sorted(p for p in imports.rglob("*") if p.is_file() and p.name not in LEFT_OUT) if imports.is_dir() else []
    log(f"Writing {out.name}: the mod, and {len(files)} imported files...\n")
    tmp = out.with_suffix(".part")
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for info in src.infolist():
            if info.is_dir() or Path(info.filename).name in LEFT_OUT:
                continue
            e = zipfile.ZipInfo(info.filename, FIXED)
            e.compress_type, e.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16
            z.writestr(e, src.read(info))
        for n, p in enumerate(files):
            name = "imports/" + p.relative_to(imports).as_posix()
            e = zipfile.ZipInfo(name, FIXED)
            e.compress_type = zipfile.ZIP_STORED if p.suffix.lower() in (".png", ".glb", ".bin") else zipfile.ZIP_DEFLATED
            e.external_attr = 0o644 << 16
            z.writestr(e, p.read_bytes())
            if n % 200 == 199:
                log(f"  {n + 1} of {len(files)}\n")
    os.replace(tmp, out)
    log(f"\nDone: {out.name}, in {out.parent}\n\nCopy it to your phone. In the OpenRAC Launcher there: Mods, Add a mod, "
        f"File..., and choose it (it takes the place of the Model Swap Framework you have there). Your looks come with "
        f"it: to change them, run Import Looks here again and make a new copy.\n")
    return out
