"""
Local server for REDCON Visual Fort Layout Editor.
Serves redcon_fort_editor.html and allows direct load/save to mods/<mod>/forts/*.json.
"""

import http.server
import json
import os
import re
import socketserver
import threading
import urllib.parse
import webbrowser

PORT = 8765
ROOT_DIR = os.path.dirname(os.path.abspath(__file__))
MODS_DIR = os.path.join(ROOT_DIR, "mods")


def strip_json_comments(text: str) -> str:
    return re.sub(r"^\s*//.*$", "", text, flags=re.MULTILINE)


def safe_name(name: str) -> str:
    return re.sub(r"[^a-zA-Z0-9_.-]", "_", name).strip("._")


class FortEditorHandler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT_DIR, **kwargs)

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
        print(f"REDCON Visual Fort Layout Editor running at {url}")
        print("Press Ctrl+C to stop.")
        threading.Timer(0.6, lambda: webbrowser.open(url)).start()
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass
