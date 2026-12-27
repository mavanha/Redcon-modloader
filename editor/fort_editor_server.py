"""
Local server for REDCON Visual Fort Layout Editor.
Serves redcon_fort_editor.html and allows direct load/save to mods/<mod>/forts/*.json.
"""

import http.server
import io
import json
import os
import re
import socketserver
import struct
import sys
import threading
import urllib.parse
import webbrowser
import zipfile
import zlib

PORT = 8765
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))


def is_game_dir(path: str) -> bool:
    return bool(path) and (
        os.path.isfile(os.path.join(path, "res", "sprite0.png"))
        or os.path.isfile(os.path.join(path, "media", "tx.pk"))
        or os.path.isfile(os.path.join(path, "Redcon.exe"))
        or os.path.isfile(os.path.join(path, "REDCON.exe"))
    )


def detect_game_dir() -> str:
    # 1. Explicit CLI arg or REDCON_DIR env var (works from any separate folder)
    for cand in (sys.argv[1] if len(sys.argv) > 1 else "", os.environ.get("REDCON_DIR", "")):
        if cand and os.path.isdir(cand):
            return os.path.abspath(cand)
    # 2. Check script dir, parent dir (e.g. <REDCON>/editor/), and grandparent dir
    cur = SCRIPT_DIR
    for _ in range(3):
        if is_game_dir(cur):
            return cur
        parent = os.path.dirname(cur)
        if parent == cur:
            break
        cur = parent
    # 3. Fallback: check script dir or parent dir for a mods/ folder
    for cand in (SCRIPT_DIR, os.path.dirname(SCRIPT_DIR)):
        if os.path.isdir(os.path.join(cand, "mods")):
            return cand
    return SCRIPT_DIR


def is_apk_file(path: str) -> bool:
    return bool(path) and os.path.isfile(path) and path.lower().endswith((".apk", ".xapk"))


ARG_PATH = sys.argv[1] if len(sys.argv) > 1 else ""
EXPLICIT_APK = os.path.abspath(ARG_PATH) if is_apk_file(ARG_PATH) else ""

GAME_DIR = detect_game_dir()
MODS_DIR = os.path.join(GAME_DIR, "mods")


def load_v2_media_assets(game_dir: str):
    """
    REDCON v2.2.0 packs textures into media/tx.pk (WebP) and atlas metadata into
    media/rs.pk (zlib), indexed by media/mf (zlib). If res/sprite0.png is absent
    and media/ is present, extract sprite00.webp and its sprite rect UVs in memory.
    """
    if os.path.isfile(os.path.join(game_dir, "res", "sprite0.png")):
        return None, None
    mf_path = os.path.join(game_dir, "media", "mf")
    tx_path = os.path.join(game_dir, "media", "tx.pk")
    rs_path = os.path.join(game_dir, "media", "rs.pk")
    if not (os.path.isfile(mf_path) and os.path.isfile(tx_path) and os.path.isfile(rs_path)):
        return None, None

    try:
        with open(mf_path, "rb") as f:
            raw_mf = zlib.decompress(f.read()[8:])

        # Locate sprite00 in media/mf -> big-endian (offset: u32, size: u32) inside tx.pk
        sp_pos = raw_mf.find(b"\x00\x08sprite00")
        if sp_pos < 0:
            return None, None
        sp_off, sp_sz = struct.unpack_from(">II", raw_mf, sp_pos + 10)
        with open(tx_path, "rb") as f:
            f.seek(sp_off)
            webp_bytes = f.read(sp_sz)
        if not (webp_bytes[:4] == b"RIFF" and webp_bytes[8:12] == b"WEBP"):
            return None, None

        # Locate atlas.rsc in media/mf -> big-endian (offset: u32, size: u32) inside rs.pk
        at_pos = raw_mf.rfind(b"\x00\x05atlas\x00\x04.rsc")
        if at_pos < 0:
            return webp_bytes, None
        at_off, at_sz = struct.unpack_from(">II", raw_mf, at_pos + 13)
        with open(rs_path, "rb") as f:
            f.seek(at_off)
            atlas_chunk = f.read(at_sz)
        raw_atlas = zlib.decompress(atlas_chunk[8:])

        s_pos = raw_atlas.find(b"\x00\x06sprite")
        if s_pos < 0:
            return webp_bytes, None
        pos = s_pos + 8
        _fmt, _flg, npages = struct.unpack_from(">BBH", raw_atlas, pos)
        pos += 4 + npages * 4
        nrects = struct.unpack_from(">H", raw_atlas, pos)[0]
        pos += 2
        rects = [struct.unpack_from(">HHHHH", raw_atlas, pos + i * 10) for i in range(nrects)]
        return webp_bytes, rects
    except Exception as exc:
        print(f"[WARN] Failed to read v2.2.0 media/ pack: {exc}")
        return None, None


V2_SPRITE0_WEBP, V2_SPRITE_RECTS = load_v2_media_assets(GAME_DIR)

def parse_v2_media_bytes(mf_bytes: bytes, tx_bytes: bytes, rs_bytes: bytes):
    """Parse sprite00.webp and sprite atlas UVs from v2.2.0 mf / tx.pk / rs.pk bytes."""
    raw_mf = zlib.decompress(mf_bytes[8:])

    sp_pos = raw_mf.find(b"\x00\x08sprite00")
    if sp_pos < 0:
        return None, None
    sp_off, sp_sz = struct.unpack_from(">II", raw_mf, sp_pos + 10)
    webp_bytes = tx_bytes[sp_off:sp_off + sp_sz]
    if not (webp_bytes[:4] == b"RIFF" and webp_bytes[8:12] == b"WEBP"):
        return None, None

    at_pos = raw_mf.rfind(b"\x00\x05atlas\x00\x04.rsc")
    if at_pos < 0:
        return webp_bytes, None
    at_off, at_sz = struct.unpack_from(">II", raw_mf, at_pos + 13)
    atlas_chunk = rs_bytes[at_off:at_off + at_sz]
    raw_atlas = zlib.decompress(atlas_chunk[8:])

    s_pos = raw_atlas.find(b"\x00\x06sprite")
    if s_pos < 0:
        return webp_bytes, None
    pos = s_pos + 8
    _fmt, _flg, npages = struct.unpack_from(">BBH", raw_atlas, pos)
    pos += 4 + npages * 4
    nrects = struct.unpack_from(">H", raw_atlas, pos)[0]
    pos += 2
    rects = [struct.unpack_from(">HHHHH", raw_atlas, pos + i * 10) for i in range(nrects)]
    return webp_bytes, rects


def load_v2_assets_from_apk(apk_path: str):
    """Extract sprite00.webp and atlas UVs directly from an Android .apk / .xapk."""
    try:
        with zipfile.ZipFile(apk_path, "r") as zf:
            names = set(zf.namelist())
            if {"assets/mf", "assets/tx.pk", "assets/rs.pk"}.issubset(names):
                return parse_v2_media_bytes(
                    zf.read("assets/mf"), zf.read("assets/tx.pk"), zf.read("assets/rs.pk")
                )
            # Split-APK bundle check nested .apk entries
            for n in zf.namelist():
                if n.lower().endswith(".apk"):
                    with zipfile.ZipFile(io.BytesIO(zf.read(n)), "r") as inner:
                        inames = set(inner.namelist())
                        if {"assets/mf", "assets/tx.pk", "assets/rs.pk"}.issubset(inames):
                            return parse_v2_media_bytes(
                                inner.read("assets/mf"), inner.read("assets/tx.pk"), inner.read("assets/rs.pk")
                            )
    except Exception as exc:
        print(f"[WARN] Failed to read APK '{apk_path}': {exc}")
    return None, None


def load_v2_media_assets(game_dir: str):
    """
    Load v2.2.0 WebP sprite sheet + atlas UVs from either:
      1. A dragged-and-dropped / CLI .apk / .xapk file
      2. A PC v2.2.0 media/ folder (media/mf, media/tx.pk, media/rs.pk)
      3. An .apk file placed in the editor/ or repo folder (when no PC game dir is present)
    """
    if EXPLICIT_APK:
        webp, rects = load_v2_assets_from_apk(EXPLICIT_APK)
        if webp is not None:
            return webp, rects, f"APK ({os.path.basename(EXPLICIT_APK)})"

    if os.path.isfile(os.path.join(game_dir, "res", "sprite0.png")):
        return None, None, "v1.3.0 res/sprite0.png"

    mf_path = os.path.join(game_dir, "media", "mf")
    tx_path = os.path.join(game_dir, "media", "tx.pk")
    rs_path = os.path.join(game_dir, "media", "rs.pk")
    if os.path.isfile(mf_path) and os.path.isfile(tx_path) and os.path.isfile(rs_path):
        try:
            with open(mf_path, "rb") as f1, open(tx_path, "rb") as f2, open(rs_path, "rb") as f3:
                webp, rects = parse_v2_media_bytes(f1.read(), f2.read(), f3.read())
            if webp is not None:
                return webp, rects, "v2.2.0 media/tx.pk"
        except Exception as exc:
            print(f"[WARN] Failed to read v2.2.0 media/ pack: {exc}")

    # Fallback: check for any .apk placed next to the editor or in its parent folder
    for folder in (SCRIPT_DIR, os.path.dirname(SCRIPT_DIR)):
        if not os.path.isdir(folder):
            continue
        for fn in sorted(os.listdir(folder)):
            cand = os.path.join(folder, fn)
            if is_apk_file(cand):
                webp, rects = load_v2_assets_from_apk(cand)
                if webp is not None:
                    return webp, rects, f"APK ({fn})"

    return None, None, ""


V2_SPRITE0_WEBP, V2_SPRITE_RECTS, ASSET_SOURCE = load_v2_media_assets(GAME_DIR)


def strip_json_comments(text: str) -> str:
    return re.sub(r"^\s*//.*$", "", text, flags=re.MULTILINE)


def safe_name(name: str) -> str:
    return re.sub(r"[^a-zA-Z0-9_.-]", "_", name).strip("._")


class FortEditorHandler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=SCRIPT_DIR, **kwargs)

    def end_headers(self):
        self.send_header("Cache-Control", "no-store, no-cache, must-revalidate")
        self.send_header("Pragma", "no-cache")
        super().end_headers()

    def translate_path(self, path):
        # Serve editor files (HTML/data JS) from SCRIPT_DIR; fall back to GAME_DIR for res/sprite0.png & fort_scenes_data.js
        local_path = super().translate_path(path)
        if os.path.exists(local_path):
            return local_path
        rel = urllib.parse.unquote(urllib.parse.urlparse(path).path).lstrip("/")
        game_path = os.path.normpath(os.path.join(GAME_DIR, rel))
        if game_path.startswith(os.path.normpath(GAME_DIR)) and os.path.exists(game_path):
            return game_path
        return local_path

    def _send_json(self, code: int, payload: dict):
        body = json.dumps(payload).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/":
            self.path = "/redcon_fort_editor.html"
            return super().do_GET()

        if parsed.path == "/res/sprite0.png" and V2_SPRITE0_WEBP is not None:
            self.send_response(200)
            self.send_header("Content-Type", "image/webp")
            self.send_header("Content-Length", str(len(V2_SPRITE0_WEBP)))
            self.send_header("Cache-Control", "no-cache")
            self.end_headers()
            self.wfile.write(V2_SPRITE0_WEBP)
            return

        if parsed.path == "/fort_editor_data.js" and V2_SPRITE_RECTS is not None:
            data_path = os.path.join(SCRIPT_DIR, "fort_editor_data.js")
            if os.path.isfile(data_path):
                with open(data_path, "r", encoding="utf-8") as f:
                    raw_js = f.read()
                payload = json.loads(raw_js.split("=", 1)[1].rstrip(";\r\n "))
                for sp in payload.get("sprites", []):
                    r = sp.get("rect", -1)
                    if 0 <= r < len(V2_SPRITE_RECTS):
                        _page, x, y, w, h = V2_SPRITE_RECTS[r]
                        sp["x"] = x
                        sp["y"] = y
                        sp["w"] = w
                        sp["h"] = h
                out_js = ("window.REDCON_DATA = " + json.dumps(payload, separators=(",", ":")) + ";\n").encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "application/javascript; charset=utf-8")
                self.send_header("Content-Length", str(len(out_js)))
                self.send_header("Cache-Control", "no-cache")
                self.end_headers()
                self.wfile.write(out_js)
                return

        if parsed.path == "/api/list":
            files = []
            if os.path.isdir(MODS_DIR):
                for mod in sorted(os.listdir(MODS_DIR)):
                    fdir = os.path.join(MODS_DIR, mod, "forts")
                    if not os.path.isdir(fdir):
                        continue
                    for fn in sorted(os.listdir(fdir)):
                        if fn.lower().endswith(".json"):
                            files.append({"mod": mod, "file": fn})
            return self._send_json(200, {"ok": True, "files": files})

        if parsed.path == "/api/load":
            qs = urllib.parse.parse_qs(parsed.query)
            mod = safe_name(qs.get("mod", [""])[0])
            fn = safe_name(qs.get("file", [""])[0])
            fpath = os.path.join(MODS_DIR, mod, "forts", fn)
            if not os.path.isfile(fpath):
                return self._send_json(404, {"ok": False, "error": "File not found"})
            with open(fpath, "r", encoding="utf-8-sig") as f:
                raw = strip_json_comments(f.read())
            return self._send_json(200, {"ok": True, "content": json.loads(raw)})

        return super().do_GET()

    def do_POST(self):
        import fort_packages
        request = urllib.parse.urlparse(self.path)
        if request.path in ("/api/pack", "/api/inspect-zip"):
            try:
                if request.path == "/api/inspect-zip":
                    size = int(self.headers.get("Content-Length", "0"))
                    if not 0 < size <= fort_packages.LIMIT + 1024*1024:
                        raise ValueError("Invalid ZIP size")
                    result = fort_packages.inspect_zip(self.rfile.read(size), strip_json_comments)
                    return self._send_json(200, result)
                folder = urllib.parse.parse_qs(request.query).get("mod", [""])[0]
                data = fort_packages.pack(MODS_DIR, folder, strip_json_comments)
            except Exception as exc:
                return self._send_json(400, {"error": str(exc)})
            self.send_response(200)
            self.send_header("Content-Type","application/zip")
            self.send_header("Content-Length",str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/api/save":
            length = int(self.headers.get("Content-Length", "0"))
            data = json.loads(self.rfile.read(length).decode("utf-8"))
            mod = safe_name(data.get("mod", "my_custom_fort")) or "my_custom_fort"
            fn = safe_name(data.get("file", "custom_fort.json")) or "custom_fort.json"
            if not fn.lower().endswith(".json"):
                fn += ".json"
            content = data.get("content", {})

            mod_dir = os.path.join(MODS_DIR, mod)
            forts_dir = os.path.join(mod_dir, "forts")
            os.makedirs(forts_dir, exist_ok=True)

            manifest_path = os.path.join(mod_dir, "mod.json")
            if not os.path.exists(manifest_path):
                manifest = {
                    "name": mod.replace("_", " ").title(),
                    "author": "Community",
                    "version": "1.0.0",
                    "enabled": True,
                }
                with open(manifest_path, "w", encoding="utf-8") as mf:
                    json.dump(manifest, mf, indent=2)

            out_path = os.path.join(forts_dir, fn)
            with open(out_path, "w", encoding="utf-8") as out:
                json.dump(content, out, indent=2)
                out.write("\n")

            return self._send_json(200, {"ok": True, "path": out_path})

        return self._send_json(404, {"ok": False, "error": "Unknown endpoint"})


if __name__ == "__main__":
    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer(("127.0.0.1", PORT), FortEditorHandler) as httpd:
        url = f"http://127.0.0.1:{PORT}/"
        print(f"REDCON Fort Editor running at {url}")
        print(f"Editor dir: {SCRIPT_DIR}")
        print(f"Game dir:   {GAME_DIR}")
        print(f"Mods dir:   {MODS_DIR}")
        if V2_SPRITE0_WEBP is not None:
            print(f"Assets:     {ASSET_SOURCE} (sprite00.webp, {len(V2_SPRITE_RECTS or [])} sprite rects)")
        elif ASSET_SOURCE:
            print(f"Assets:     {ASSET_SOURCE}")
        else:
            print("[WARN] No REDCON textures found (res/sprite0.png, media/tx.pk, or .apk)!")
            print('       Drag-and-drop a REDCON folder or .apk onto Launch_Fort_Editor.bat,')
            print('       or run: python fort_editor_server.py "/path/to/REDCON_or_apk"')
        print("Press Ctrl+C to stop.")
        threading.Timer(0.6, lambda: webbrowser.open(url)).start()
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass
