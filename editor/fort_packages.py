"""Read and write portable fortress ZIPs without extracting archive paths."""
import io
import json
from pathlib import Path
import struct
import zipfile
import zlib

LIMIT = 16 * 1024 * 1024


def preview(grid):
    if not grid or len(grid)>8 or not all(isinstance(row,str) and len(row)<=32 for row in grid):
        return None
    cols=max(map(len,grid))
    if not cols:
        return None
    def chunk(tag, data):
        return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))
    colors=dict(W="eb8255",U="43bc91",Y="f0c252",S="8191a4")
    bg=bytes.fromhex("202936")
    raw=bytearray()
    for row in grid:
        line=b"".join(bg+bytes.fromhex(colors.get(c,"202936"))*30+bg for c in row.ljust(cols))
        raw.extend((b"\x00"+bg*cols*32)+(b"\x00"+line)*30+(b"\x00"+bg*cols*32))
    return (b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",cols*32,len(grid)*32,8,2,0,0,0))
            +chunk(b"IDAT",zlib.compress(raw))+chunk(b"IEND",b""))


def pack(root, folder, strip):
    root=Path(root).resolve()
    base=(root/folder).resolve()
    if base.parent!=root or not base.is_dir():
        raise ValueError("Select an existing mod folder")
    files=[base/"mod.json"]
    for sub in ("forts","disabled-forts"):
        files.extend(sorted((base/sub).glob("*.json")))
    if len(files)<2 or len(files)>4095:
        raise ValueError("Choose a mod containing 1 to 4094 forts")
    out=io.BytesIO()
    size=0
    with zipfile.ZipFile(out,"w",zipfile.ZIP_DEFLATED) as z:
        for i,path in enumerate(files):
            if i == 0 and not path.exists():
                z.writestr("mod.json", json.dumps({"name": base.name, "enabled": True}))
                continue
            if not path.resolve().is_relative_to(base):
                raise ValueError("File outside mod folder")
            size+=path.stat().st_size
            if size>LIMIT:
                raise ValueError("Package exceeds 16 MiB")
            obj=json.loads(strip(path.read_text(encoding="utf-8-sig")))
            if not isinstance(obj,dict) or (i and not (obj.get("target") or obj.get("id"))):
                raise ValueError("Invalid mod file "+path.name)
            z.writestr(path.relative_to(base).as_posix(),json.dumps(obj,ensure_ascii=False))
            if i==1:
                png=preview(obj.get("grid"))
                if png:
                    z.writestr("preview.png",png)
    return out.getvalue()


def inspect_zip(data,strip):
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        if len(z.infolist())>4096 or sum(f.file_size for f in z.infolist())>LIMIT:
            raise ValueError("Archive exceeds 4096 files or 16 MiB")
        forts=[]
        manifests={}
        for f in z.infolist():
            parts=f.filename.replace(chr(92),"/").split("/")
            if not parts[-1].lower().endswith(".json") or "__MACOSX" in parts:
                continue
            obj=json.loads(strip(z.read(f).decode("utf-8-sig")))
            if parts[-1].lower()=="mod.json":
                manifests["/".join(parts[:-1])]=obj
            elif isinstance(obj,dict) and isinstance(obj.get("target") or obj.get("id"),str):
                if not isinstance(obj.get("grid",[]),list):
                    raise ValueError("Invalid layout")
                parent=parts[:-2] if len(parts)>1 and parts[-2] in ("forts","disabled-forts") else parts[:-1]
                forts.append(dict(group="/".join(parent),fort=obj))
        if not forts:
            raise ValueError("No fort JSON files found")
        return dict(forts=forts,manifests=manifests)
