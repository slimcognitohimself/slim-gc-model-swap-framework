"""Model Swap Framework: Import Looks' window (3.4.0), by Slim Cognito (MIT).

Import Looks' questions as pages in your web browser, one at a time, in place of the console: read each one, then
Next (or swipe, or the arrow keys, or a controller) and Back. The page is served by this tool on this computer only
(127.0.0.1, a random port and key); nothing leaves it. The questions are import_looks.py's own: each of its prompts
(yes_no, tick_list, the folder) waits here for the page's answer, and what it printed before it is the page's text.
Back goes through the questions again with the answers so far, one fewer. While the page is open, the Ship Shack's
music plays, read from your own Going Commando disc (the copy OpenRAC keeps, or the one in your folder).
"""
import http.server
import json
import re
import secrets
import socketserver
import struct
import sys
import threading
import time
import webbrowser
from pathlib import Path

HERE = Path(__file__).resolve().parent


class Back(Exception):
    """The page asked for the question before."""


class Ui:
    def __init__(self):
        self.cond = threading.Condition()
        self.page = {"kind": "wait", "title": "Model Swap Framework", "text": ""}
        self.serial = 0
        self.answer = None
        self.back = False
        self.answers = []   # the answers of this pass, in order
        self.replay = []    # the answers to give again (after Back)
        self.text = []      # what was printed since the last question
        self.title = ""
        self.log = []       # the import's lines (the working page)
        self.state = "questions"  # then "working", "done"
        self.seen = time.time()
        self.roots_lock = threading.Lock()  # 3.9.2: set_model from the previews made in the background too
        self.music = {}     # "intro", "loop": WAV bytes
        self.extra = None   # the done page's own button (an Android copy), set by import_looks
        self.previews = {}  # 3.6.0: option previews by id: {"kind": "model", "models": [urls]} (set_model)
        self.roots = {"ui": str(HERE.parent / "Installer")}  # folders the page may read files of, by token

    def set_model(self, pid, root, rels, title=None):
        """Option `pid` previewed as the models `rels` (.glb files under the folder `root`, whose pictures they name
        beside them); none found: the placeholder. 3.6.1: a model can be {"rel": file, ...}, how the page draws it:
        "scale", "at" [x, y, z] (the game's units, z up), "glow" {"rgb", "pulse": [base, amount, radians a second],
        "div"} (its glow faces' colour: rgb times the pulse over div), "add" (drawn added, all of it in that colour),
        "spin" {joint: radians a second} (each joint and the ones below it turning about z). 3.9.2: "mirror" (drawn
        mirrored across y: a pair's twin), "swap" {picture: picture} (a picture it names drawn as another beside it).
        An option whose preview is being made: previews[pid] = {"kind": "wait"} until it is set."""
        specs = [r if isinstance(r, dict) else {"rel": r} for r in rels]
        if not root or not specs or not (Path(root) / specs[0]["rel"]).is_file():  # the first is the model itself
            self.previews[pid] = {"kind": "none", "title": title}
            return
        specs = [r for r in specs if (Path(root) / r["rel"]).is_file()]
        with self.roots_lock:
            tok = next((k for k, v in self.roots.items() if v == str(root)), None)
            if tok is None:
                tok = "r%d" % len(self.roots)
                self.roots[tok] = str(root)
        self.previews[pid] = {"kind": "model", "title": title,
                              "models": [dict({k: v for k, v in r.items() if k != "rel"}, url=f"/asset/{tok}/{r['rel']}")
                                         for r in specs]}

    # --- what import_looks prints and asks -------------------------------------------------------------------
    def write(self, s):
        with self.cond:
            if self.state == "questions":
                self.text.append(s)
            else:
                self.log.append(s)
                self.cond.notify_all()
        return len(s)

    def flush(self):
        pass

    def heading(self, title):
        with self.cond:
            if self.state == "questions":
                self.title, self.text = title, []

    def _ask(self, kind, **data):
        with self.cond:
            if self.replay:
                ans = self.replay.pop(0)
                self.answers.append(ans)
                self.text, self.title = [], ""
                return ans
            text = "".join(self.text).strip("\n")
            self.serial += 1
            self.page = dict(kind=kind, id=self.serial, title=self.title, text=text, step=len(self.answers) + 1,
                             can_back=bool(self.answers), **data)
            self.text, self.title = [], ""
            self.answer, self.back = None, False
            self.cond.notify_all()
            while self.answer is None and not self.back:
                self.cond.wait()
            if self.back:
                raise Back()
            ans, self.answer = self.answer, None
            self.answers.append(ans)
            return ans

    def yes_no(self, question, default, previews=None, labels=None):
        """Yes or No; `previews` (yes's id, no's id) shows each answer's preview beside them (3.6.0); `labels` (3.6.1)
        the answers' own names, the first marked the default."""
        return bool(self._ask("yes_no", question=question, default=bool(default),
                              previews=list(previews) if previews else None, labels=list(labels) if labels else None))

    def ticks(self, entries, ticks, previews=None):
        """A tick list; `previews` {tick: preview id} gives each row the preview beside the list (3.6.0)."""
        previews = previews or {}
        got = self._ask("ticks", entries=[[str(t), line.strip(), previews.get(t)] for t, line in entries],
                        ticked=[str(t) for t, _ in entries if t in ticks], preview=bool(previews))
        keys = {str(t): t for t, _ in entries}
        return {keys[k] for k in got if k in keys}

    def info(self, title):
        """A page to read, then Next."""
        with self.cond:
            self.title = title
        return self._ask("info")

    def folder(self, about):
        return self._ask("folder", about=about) or ""

    def sources(self, boxes, values):
        """3.6.0: the games' path boxes (msf_sources.BOXES), filled with what was found; each checked as it changes
        (/check), with Browse (3.9.1: a folder list in the page, /ls). Returns {key: path}."""
        got = self._ask("sources", boxes=[{"key": k, "title": t, "about": a, "kind": kind} for k, t, a, kind, _ in boxes],
                        values=values)
        return got if isinstance(got, dict) else values

    def preview(self, pid):
        """3.6.0: what the page shows for an option (set by import_looks: self.previews[pid])."""
        return getattr(self, "previews", {}).get(pid)

    def message(self, text, button="Close"):
        """A last page (an error, a box): its button closes the tool."""
        with self.cond:
            self.serial += 1
            self.page = dict(kind="message", id=self.serial, title=self.title or "Model Swap Framework",
                             text=("".join(self.text) + "\n" + text).strip("\n"), button=button)
            self.state = "done"
            self.cond.notify_all()

    def working(self):
        with self.cond:
            self.state, self.log = "working", ["".join(self.text)] if "".join(self.text).strip() else []
            self.serial += 1
            self.page = dict(kind="working", id=self.serial, title="Importing", text="")
            self.cond.notify_all()

    def done(self, notes):
        with self.cond:
            self.state = "done"
            self.serial += 1
            self.page = dict(kind="done", id=self.serial, title="Done", text=notes.strip("\n"),
                             extra=self.extra[0] if self.extra else None)
            self.cond.notify_all()


class _Writer:
    """sys.stdout while the page is up: to the page, and to the console if there is one."""

    def __init__(self, ui, also):
        self.ui, self.also = ui, also

    def write(self, s):
        if self.also:
            try:
                self.also.write(s)
            except Exception:
                pass
        return self.ui.write(s)

    def flush(self):
        if self.also:
            try:
                self.also.flush()
            except Exception:
                pass


# --- the Ship Shack's music, from the disc --------------------------------------------------------------------
# Going Commando's disc table (sector 1001): its levels' three tables at 0x4FF8, 24 bytes a level (files, sounds,
# scenes: sector and size). Level 24's sound table (size, base, then {sector from base, bytes} a sound) holds the Ship
# Shack's music as four VAG files: its intro (7.7 s) and its loop (69.1 s), each as a left and a right channel.
def _adpcm(data):
    """The console's 4-bit ADPCM (VAG) as 16-bit samples."""
    try:  # OpenRAC's own reader, if this OpenRAC has it
        import audio
        return audio.decode_adpcm(data)
    except Exception:
        pass
    from array import array
    pos, neg = (0, 60, 115, 98, 122), (0, 0, -52, -55, -60)
    out = array("h", bytes((len(data) // 16) * 56))
    h1 = h2 = at = 0
    for start in range(0, len(data) - 15, 16):
        shift, f = data[start] & 15, min(data[start] >> 4, 4)
        k0, k1 = pos[f], neg[f]
        for byte in data[start + 2:start + 16]:
            for n in (byte & 15, byte >> 4):
                s = (((n - 16) if n >= 8 else n) * 4096 >> shift) + ((k0 * h1 + k1 * h2 + 32) >> 6)
                s = 32767 if s > 32767 else -32768 if s < -32768 else s
                h2, h1 = h1, s
                out[at] = s
                at += 1
    if sys.byteorder == "big":
        out.byteswap()
    return out.tobytes()


def _wav(left, right, rate):
    from array import array
    a, b = array("h"), array("h")
    a.frombytes(left)
    b.frombytes(right[:len(left)] + bytes(max(0, len(left) - len(right))))
    both = array("h", bytes(len(a) * 4))
    both[0::2], both[1::2] = a, b
    pcm = both.tobytes()
    return b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 2, rate, rate * 4, 4, 16) + \
        b"data" + struct.pack("<I", len(pcm)) + pcm


def shack_music(iso, ui):
    """The intro, then the loop, into ui.music (each as soon as it is ready)."""
    try:
        with open(iso, "rb") as f:
            f.seek(1001 * 2048)
            table = f.read(0x5400)
            sounds = struct.unpack_from("<i", table, 0x4FF8 + 24 * 24 + 8)[0]
            f.seek(sounds * 2048)
            head = f.read(8 + 8 * 4)
            base = struct.unpack_from("<i", head, 4)[0]
            vags = []
            for k in range(4):
                sector = struct.unpack_from("<i", head, 8 + 8 * k)[0]
                f.seek((base + sector) * 2048)
                h = f.read(0x30)
                size, rate = struct.unpack_from(">II", h, 12)
                if h[:4] != b"VAGp" or not 0 < size < 8 << 20:
                    return
                vags.append((f.read(size), rate))
        for name, (l, r) in (("intro", (0, 1)), ("loop", (2, 3))):
            ui.music[name] = _wav(_adpcm(vags[l][0]), _adpcm(vags[r][0]), vags[l][1])
    except Exception:
        return


def find_gc_disc(mod, discs):
    """Going Commando's disc: the copy OpenRAC keeps beside its extracted game, else one in the player's folder."""
    if mod:
        for p in (mod.parent.parent / "iso_data" / "rac2" / "disc.iso",):
            if p.is_file():
                return p
    for path, info in discs or []:
        if getattr(info, "game", "") == "rac2":
            return path
    return None


# --- Browse (3.9.1) -------------------------------------------------------------------------------------------
def roots():
    """Where Browse can start: the home folder, then each drive (Windows) or / and the usual places disks appear."""
    import os
    out = [str(Path.home())]
    if os.name == "nt":
        try:  # the drives' letters, without touching the drives (an empty card reader can't ask for a disk)
            import ctypes
            mask = ctypes.windll.kernel32.GetLogicalDrives()
            out += [f"{chr(65 + k)}:\\" for k in range(26) if mask >> k & 1]
        except (AttributeError, OSError):
            pass
    else:
        out.append("/")
        for place in ("/Volumes", "/run/media", "/media", "/mnt"):
            if Path(place).is_dir():
                out.append(place)
    return out


def listing(where, files):
    """A folder's subfolders (and, with `files`, its disc images) for Browse: the folder itself, or the nearest one
    above it that is there (the home folder for none)."""
    import os
    p = Path(where).expanduser() if where.strip() else Path.home()
    while not p.is_dir() and p != p.parent:
        p = p.parent
    if not p.is_dir():
        p = Path.home()
    dirs, isos = [], []
    try:
        for e in sorted(os.scandir(p), key=lambda e: e.name.lower()):
            if e.name.startswith(".") or e.name.startswith("$"):
                continue
            try:
                if e.is_dir():
                    dirs.append(e.name)
                elif files and e.name.lower().endswith(".iso"):
                    isos.append(e.name)
            except OSError:
                continue
    except OSError:
        pass
    up = p.parent
    return {"path": str(p), "up": str(up) if up != p else "", "dirs": dirs, "files": isos, "roots": roots()}


# --- the page's server ----------------------------------------------------------------------------------------
def serve(ui, flow, title="Model Swap Framework Installer"):
    """Serves the page, opens it, and runs `flow(ui)` (again from the start after each Back) until it ends."""
    key = secrets.token_urlsafe(16)
    page = (HERE / "msf_ui.html").read_text(encoding="utf-8").replace("@KEY@", key).replace("@TITLE@", title)
    stop = threading.Event()

    def run_flow():
        while True:
            ui.answers = []
            try:
                flow(ui)
            except Back:
                with ui.cond:
                    ui.replay = list(ui.answers[:-1])
                continue
            except SystemExit:
                pass
            except BaseException as e:  # its error on the page, not lost
                import traceback
                with ui.cond:
                    ui.title = "Something went wrong"
                ui.message("".join(traceback.format_exception_only(type(e), e)).strip() +
                           "\n\nRun the Model Swap Framework Installer again. If it happens again, send this page's text to Slim Cognito.")
            break
        with ui.cond:
            if ui.state != "done":
                ui.state = "done"
            ui.cond.notify_all()

    class H(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _send(self, code, body, kind="application/json"):
            if isinstance(body, str):
                body = body.encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            ui.seen = time.time()
            path = self.path.split("?")[0]
            if path in ("/", "/" + key):
                return self._send(200, page, "text/html; charset=utf-8")
            if self.headers.get("X-Key") != key and ("k=" + key) not in self.path:  # a picture's <img> sends it as ?k=
                return self._send(403, "{}")
            if path == "/page":
                since = int(re.sub(r"\D", "", self.path.split("log=")[-1]) or 0) if "log=" in self.path else 0
                with ui.cond:
                    body = dict(ui.page, state=ui.state, log=ui.log[since:], log_at=len(ui.log),
                                music=sorted(ui.music))
                return self._send(200, json.dumps(body))
            if path.startswith("/music/") and path[7:] in ui.music:
                return self._send(200, ui.music[path[7:]], "audio/wav")
            if path == "/preview":  # 3.6.0: an option's preview (a model, a picture, or none: the placeholder)
                pid = self.path.split("id=")[-1] if "id=" in self.path else ""
                from urllib.parse import unquote
                return self._send(200, json.dumps(ui.preview(unquote(pid)) or {"kind": "none"}))
            if path.startswith("/asset/"):  # a file under a folder the previews named (ui.roots), never outside it
                from urllib.parse import unquote
                tok, _, rest = unquote(path[7:]).partition("/")
                root = getattr(ui, "roots", {}).get(tok)
                parts = [x for x in rest.replace("\\", "/").split("/") if x]
                if root and parts and not any(x in (".", "..") or ":" in x for x in parts):
                    f = Path(root).joinpath(*parts)
                    if f.suffix.lower() in (".glb", ".png", ".jpg", ".bin") and f.is_file():
                        kind = {".png": "image/png", ".jpg": "image/jpeg"}.get(f.suffix.lower(), "application/octet-stream")
                        return self._send(200, f.read_bytes(), kind)
                return self._send(404, "{}")
            return self._send(404, "{}")

        def do_POST(self):
            ui.seen = time.time()
            if self.headers.get("X-Key") != key:
                return self._send(403, "{}")
            n = int(self.headers.get("Content-Length") or 0)
            try:
                data = json.loads(self.rfile.read(n) or b"{}")
            except ValueError:
                data = {}
            path = self.path.split("?")[0]
            if path == "/answer":
                with ui.cond:
                    if data.get("id") == ui.page.get("id") and ui.state == "questions" and ui.page.get("kind") != "wait":
                        if data.get("back"):
                            ui.back = True
                        else:
                            ui.answer = data.get("answer")
                            if ui.answer is None:
                                ui.answer = ""
                        # 3.6.1: answered: the page waits (its bar, no buttons) until the next one is ready
                        ui.page = {"kind": "wait", "id": ui.page["id"], "title": ui.page.get("title", ""), "text": "",
                                   "step": ui.page.get("step")}
                        ui.cond.notify_all()
                return self._send(200, "{}")
            if path == "/ls":  # 3.9.1: Browse, in the page itself (the system's window didn't open for everyone)
                return self._send(200, json.dumps(listing(str(data.get("path", "")), data.get("kind") == "file")))
            if path == "/check":
                import msf_sources
                try:
                    ok, note = msf_sources.check(str(data.get("key", "")), str(data.get("value", "")))
                except Exception as e:  # a reader's own error: shown, not lost
                    ok, note = False, f"Can't be read ({e})"
                return self._send(200, json.dumps({"ok": ok, "note": note}))
            if path == "/extra" and ui.extra:
                threading.Thread(target=ui.extra[1], daemon=True).start()
                return self._send(200, "{}")
            if path == "/quit":
                self._send(200, "{}")
                stop.set()
                return
            return self._send(404, "{}")

    class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
        daemon_threads = True
        allow_reuse_address = True

    server = Server(("127.0.0.1", 0), H)
    url = f"http://127.0.0.1:{server.server_address[1]}/{key}"
    threading.Thread(target=server.serve_forever, daemon=True).start()
    worker = threading.Thread(target=run_flow, daemon=True)
    worker.start()
    try:
        webbrowser.open(url)
    except Exception:
        pass
    print("The Model Swap Framework Installer is open in your web browser:", url, file=sys.__stdout__ or sys.stderr)
    # Until Close, or the page gone for a while (closed, its tab shut) when nothing is being imported.
    while not stop.wait(1.0):
        idle = time.time() - ui.seen
        if ui.state != "working" and idle > (90 if ui.state == "done" else 900):
            break
    server.shutdown()
