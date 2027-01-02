"""Ratchet & Clank 2's preview disc (8 August 2003): its ammo crate and ammo drop pictures, put in OpenRAC's texture
pack folders so they replace the game's own (by the game's texture hashes, read once from the three release discs).
Uses OpenRAC's own disc readers (extractor/), as Import Looks does."""
import dataclasses
import hashlib
import struct
from pathlib import Path

NAME = "Ratchet & Clank 2 Preview (8 Aug 2003)"
SECTOR = 2048
# class: (pack folder, preview level read, width, sha256 of its RGBA, the release discs' hashes of its pictures)
PICTURES = {
    511: ("Planets/Prototype Ammo Crate", 0, 128, "7f8ad98c1a44b9e1053d9fec45c6a80dd1e6baf93a18a196f26071392d745eda",
          "0bbbb389156ddff6 1a1d7a855969c294 1adf451298948156 1bb2bd7bc54c94e7 1c039f3a7b0c1bbd 351b4d3ff544d515 "
          "3b70fccec95f0afa 7131b85f58e1e1d6 73b740f3b576cb18 74ee4ab931e9d226 9446e724fee73e6d addadab92b566499 "
          "aefc9518ac77a580 d98ea273681a6efb e624d02f2fbd3813 e95b22716a2dfab5 f46883a5fdc2823b fa0d568fee0bdf10"),
    3291: ("Planets/Prototype Ammo Drops", 26, 64, "b180f6e42d2d98a8c75e989d8731ee62bbf671a1c69c71ed944b33104f929893",
           "25c948d8f24bc703 26acdadfbf879892 2cc922a554c2ec36 39a906734d9bbe26 45671f480ede2d29 602081a06239dd18 "
           "6b44c26b672b746b 6d53f45943bb7e50 713ae9146cc58b38 71f42951dab63cca 8b88b319f8b6c4ce 9039187420701e1a "
           "9421d505e143374a a87afe1520ad41cf bd5568128040452c e6bccf003be2f839 eeef5b47af40a519 fe4dfdf21909821a"),
}


def _level_wad(disc, n):
    """LEVELn.WAD's (sector, size) in the disc's G folder, or None."""
    import wads
    from openrac_common import iso9660
    g = next(((lba, size) for path, lba, size in wads.walk(disc) if path == "G/"), None)
    if g is None:
        return None
    return next(((e, z) for raw, e, z, _ in disc.records(*g) if iso9660.plain_name(raw) == f"LEVEL{n}.WAD"), None)


def is_preview(iso):
    """Whether iso is the preview disc: its levels' headers are 0x68 bytes (the release's 0x60)."""
    try:
        from disc import Disc
        disc = Disc(Path(iso))
        w = _level_wad(disc, 0)
        return w is not None and struct.unpack("<i", disc.read(w[0] * SECTOR, 4))[0] == 0x68
    except Exception:
        return False


def find(isos):
    """The preview disc among the .iso files given, or None."""
    return next((Path(i) for i in isos if Path(i).is_file() and is_preview(i)), None)


def _picture(disc, version, n, cls):
    """(width, height, RGBA) of class cls's texture on preview level n, as OpenRAC exports it."""
    import level
    lba, _ = _level_wad(disc, n)
    w = list(struct.unpack("<26i", disc.read(lba * SECTOR, 0x68)))
    w[1] = lba  # the 0x68 header as the release's 0x60 (one gameplay pair, the reverb word moved)
    header = struct.pack("<24i", 0x60, w[1], w[2], w[19], *w[3:9], w[11], w[12], *w[13:19], *w[20:26])

    class Source:
        pass
    src = Source()
    src.disc, src.version = disc, version
    lv = level.load_wad_level(src, {"id": w[2], "slot": n, "level": {"lba": lba, "header": header}})
    return _class_picture(lv, cls, f"preview level {n}")


def _class_picture(lv, cls, where):
    """(width, height, RGBA) of class cls's first texture on a loaded level."""
    for entry in lv.table(0x18, 32):
        if struct.unpack("<ii", entry[:8])[1] == cls:
            t = lv.textures[("moby", next(s for s in entry[16:32] if s != 255))]
            pal = t.palette
            rgba = bytearray()
            for i in t.pixels:  # the palette's index bits 3 and 4 swapped (CSM1), alpha 0..128 to 0..255
                k = 4 * ((i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1))
                rgba += bytes((pal[k], pal[k + 1], pal[k + 2], min(255, pal[k + 3] * 255 // 128)))
            return t.width, t.height, bytes(rgba)
    raise ValueError(f"class {cls} not on {where}")


def pictures(preview_iso, release_iso):
    """3.9.1, for the installer's page: {(class, "preview" or "release"): PNG} of the ammo crate and ammo drop, the
    preview disc's and a release disc's (its first level with them: the pictures are the same in every level)."""
    import wads
    import level
    from disc import Disc
    disc = Disc(Path(preview_iso))
    version = dataclasses.replace(wads.RAC2_PAL, hero_packs=0, item_banks=0, flights=0, flight_count=0)
    out = {}
    for cls, (_, n, _, _, _) in PICTURES.items():
        out[(cls, "preview")] = _png(*_picture(disc, version, n, cls))
    if release_iso:
        disc = Disc(Path(release_iso))
        src = wads.WadDisc(disc, wads.identify(disc))
        for e in src.levels():
            if len(out) == 4:
                break
            if "level" not in e:
                continue
            try:
                lv = level.load_wad_level(src, src.level(e["id"]))
                for cls in PICTURES:
                    if (cls, "release") not in out:
                        out[(cls, "release")] = _png(*_class_picture(lv, cls, "a level"))
            except (ValueError, KeyError, StopIteration):
                continue
    return out


def _png(w, h, rgba):
    import msf_colours as mc
    return mc.colour_png(w, h, [rgba[k::4] for k in range(3)], rgba[3::4])


def pack_folders(port):
    """OpenRAC's texture pack folders for Going Commando (one per disc version installed), from the port's folder."""
    data = next((p.parent for p in Path(port).resolve().parents if p.name == "port"), None)
    if data is None:
        return []
    return [data / "texture_packs" / f"rac2-{v.name}" for v in sorted((data / "port").iterdir()) if v.is_dir()]


def install(iso, port, log, remove=False):
    """Writes (or, remove: takes away) the preview's two pictures under every hash, in every pack folder."""
    import wads
    from disc import Disc
    disc = Disc(Path(iso))
    version = dataclasses.replace(wads.RAC2_PAL, hero_packs=0, item_banks=0, flights=0, flight_count=0)
    folders = pack_folders(port)
    for cls, (folder, n, side, sha, hashes) in PICTURES.items():
        what = "Ammo Crate" if cls == 511 else "Ammo Drop"
        log(f"Building: Preview {what}")
        w, h, rgba = _picture(disc, version, n, cls)
        if w != side or (sha and hashlib.sha256(rgba).hexdigest() != sha):
            raise ValueError(f"the preview's {what} picture isn't the one expected")
        png = _png(w, h, rgba)
        for pack in folders:
            out = pack.joinpath(*folder.split("/"))
            for name in hashes.split():
                f = out / f"{name}.png"
                if remove:
                    if f.is_file() and f.read_bytes() == png:
                        f.unlink()
                    continue
                out.mkdir(parents=True, exist_ok=True)
                if not (f.is_file() and f.read_bytes() == png):
                    f.write_bytes(png)
            if remove and out.is_dir() and not any(out.iterdir()):
                out.rmdir()
        log(f"{'Removed' if remove else 'Built'}: Preview {what}")
