#!/usr/bin/env python3
"""
REDCON v2.2.0 Android Fort ModLoader Patcher (Universal)
Distributes zero copyrighted game files. Patches the user's own legally obtained APK(s):
  - Single / universal / AntiSplit-M merged .apk
  - Google Play split APKs (base.apk + split_config.*.apk)
  - .apks / .xapk / .zip split bundles
"""

import argparse
from manager_manifest import add_manager_access
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
import re

PATCHER_DIR = pathlib.Path(__file__).resolve().parent
CLASSES2_DEX = PATCHER_DIR / "classes2.dex"
SIGN_DIR = PATCHER_DIR / "tools"
DEFAULT_KEYSTORE = PATCHER_DIR / "modloader.keystore"

HOOK1_TARGET = (
    "    invoke-virtual {p1}, Lmojo/e0;->q()Ljava/lang/String;\n\n"
    "    invoke-virtual {p1}, Lmojo/e0;->q()Ljava/lang/String;"
)
HOOK1_REPL = (
    "    invoke-virtual {p1}, Lmojo/e0;->q()Ljava/lang/String;\n\n"
    "    move-result-object v0\n\n"
    "    invoke-static {p0, v0}, Lredcon/modloader/RedconModLoader;->onFortId(Lo3/z0;Ljava/lang/String;)V\n\n"
    "    invoke-virtual {p1}, Lmojo/e0;->q()Ljava/lang/String;"
)
HOOK2_TARGET = "    sput-object v4, Lmojo/f;->c:[Lmojo/f;\n"
HOOK2_REPL = (
    "    sput-object v4, Lmojo/f;->c:[Lmojo/f;\n\n"
    "    invoke-static {}, Lredcon/modloader/RedconModLoader;->onGameDataLoaded()V\n"
)
HOOK3_TARGET = (
    "    :cond_14d\n"
    "    invoke-virtual/range {p1 .. p1}, Lj3/b;->c()I\n\n"
    "    move-result v10\n\n"
    "    move v11, v2\n\n"
    "    :goto_152\n"
    "    if-ge v11, v10, :cond_27d\n"
)
HOOK3_REPL = (
    "    :cond_14d\n"
    "    move-object/from16 v10, p1\n\n"
    "    invoke-static {v9, v10}, Lredcon/modloader/RedconModLoader;->loadSavedForts([Lo3/j1;Lj3/b;)V\n\n"
    "    goto/16 :cond_27d\n\n"
    "    :goto_152\n"
    "    if-ge v11, v10, :cond_27d\n"
)


def run(cmd):
    res = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if res.returncode != 0:
        if res.stdout.strip():
            print(res.stdout.strip())
        if res.stderr.strip():
            print(res.stderr.strip())
        raise RuntimeError(f"Command failed ({res.returncode}): {' '.join(str(c) for c in cmd)}")
    return res.stdout


def find_jadx_jar(explicit: str | None) -> pathlib.Path:
    if explicit:
        p = pathlib.Path(explicit)
        if p.is_file():
            return p
        raise FileNotFoundError(f"--jadx-jar not found: {p}")

    # Search nearby folders (patcher dir, tools/, sibling jadx/lib/)
    search_roots = [
        PATCHER_DIR,
        PATCHER_DIR / "tools",
        PATCHER_DIR.parent / "jadx" / "lib",
        PATCHER_DIR.parent / "jadx",
    ]
    for root in search_roots:
        if root.is_dir():
            for jar in sorted(root.glob("jadx-gui-*-all.jar"), reverse=True):
                return jar
    raise FileNotFoundError(
        "Could not find jadx-gui-*-all.jar (provides baksmali/smali/apksigner). "
        "Place it in tools/ or pass --jadx-jar <path>."
    )


def ensure_keystore(ks_path: pathlib.Path):
    if ks_path.exists():
        return
    print(f"Generating local signing keystore: {ks_path}")
    run([
        "keytool", "-genkeypair", "-v",
        "-keystore", ks_path, "-storepass", "android",
        "-alias", "redconmod", "-keypass", "android",
        "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
        "-dname", "CN=RedconModLoader,O=Community,C=US",
    ])


def ensure_sign_helper(jadx_jar: pathlib.Path, work_dir: pathlib.Path) -> pathlib.Path:
    sign_cls_dir = work_dir / "sign_cls"
    sign_cls_dir.mkdir(parents=True, exist_ok=True)
    sign_java = SIGN_DIR / "SignApk.java"
    if not sign_java.exists():
        raise FileNotFoundError(f"Missing {sign_java}")
    run(["javac", "-cp", jadx_jar, "-d", sign_cls_dir, sign_java])
    return sign_cls_dir


def clear_required_split_types(axml: bytes) -> bytes:
    """Set android:requiredSplitTypes (0x0101064e) to the empty string index from
    android:splitTypes (0x0101064f) so base.apk + arm64 split installs without a DPI split."""
    rmap = axml.find(struct.pack("<H", 0x0180))
    idx_req = axml.find(struct.pack("<I", 0x0101064E))
    idx_spt = axml.find(struct.pack("<I", 0x0101064F))
    if rmap < 0 or idx_req < 0 or idx_spt < 0:
        return axml
    req_name = (idx_req - rmap - 8) // 4
    spt_name = (idx_spt - rmap - 8) // 4

    def find_attr(nidx):
        pat = struct.pack("<I", nidx)
        pos = rmap
        while True:
            i = axml.find(pat, pos)
            if i < 0:
                return None
            if i >= 4 and i + 16 <= len(axml):
                ns, nm, rawv, sz, r0, dt, val = struct.unpack_from("<IIIHBBI", axml, i - 4)
                if sz == 8 and dt == 3:
                    return (i - 4, rawv)
            pos = i + 4

    req_hit = find_attr(req_name)
    spt_hit = find_attr(spt_name)
    if not req_hit or not spt_hit:
        return axml
    req_off, _ = req_hit
    _, empty_str_idx = spt_hit
    buf = bytearray(axml)
    struct.pack_into("<I", buf, req_off + 8, empty_str_idx)
    struct.pack_into("<I", buf, req_off + 16, empty_str_idx)
    return bytes(buf)


def write_aligned_apk(in_apk: pathlib.Path, out_apk: pathlib.Path,
                      dex1: pathlib.Path | None = None, dex2: pathlib.Path | None = None):
    with zipfile.ZipFile(in_apk, "r") as zin, zipfile.ZipFile(out_apk, "w") as zout:
        def write_entry(name: str, data: bytes, compress_type: int):
            zi = zipfile.ZipInfo(name)
            zi.compress_type = compress_type
            zi.date_time = (2026, 1, 1, 0, 0, 0)
            zi.external_attr = 0o644 << 16
            if compress_type == zipfile.ZIP_STORED:
                align = 4096 if name.endswith(".so") else 4
                cur_offset = zout.fp.tell()
                data_start = cur_offset + 30 + len(name.encode("utf-8"))
                pad = (align - (data_start % align)) % align
                if pad:
                    zi.extra = b"\x00" * pad
            zout.writestr(zi, data)

        for info in zin.infolist():
            name = info.filename
            if name.startswith("META-INF/") and (
                name.endswith(".SF") or name.endswith(".RSA") or name.endswith(".DSA")
                or name.endswith(".EC") or name == "META-INF/MANIFEST.MF"
            ):
                continue
            if name == "classes.dex" and dex1 is not None:
                write_entry("classes.dex", dex1.read_bytes(), info.compress_type)
                continue
            if name == "classes2.dex" and dex2 is not None:
                continue
            data = zin.read(name)
            if name == "AndroidManifest.xml":
                old_pkg = "net.hexage.redcon".encode("utf-16le") + b"\x00\x00"
                new_pkg = "net.hexage.redmod".encode("utf-16le") + b"\x00\x00"
                if old_pkg in data:
                    data = data.replace(old_pkg, new_pkg, 1)
                if dex1 is not None:
                    data = add_manager_access(clear_required_split_types(data))
            elif name == "resources.arsc":
                old_lbl = b"\x06\x06REDCON\x00"
                new_lbl = b"\x06\x06REDMOD\x00"
                if old_lbl in data:
                    data = data.replace(old_lbl, new_lbl, 1)
            write_entry(name, data, info.compress_type)

        if dex2 is not None:
            write_entry("classes2.dex", dex2.read_bytes(), zipfile.ZIP_DEFLATED)


def sign_apk(jadx_jar: pathlib.Path, sign_cls_dir: pathlib.Path,
             unsigned_apk: pathlib.Path, signed_apk: pathlib.Path,
             keystore: pathlib.Path, alias: str, password: str):
    sep = ";" if os.name == "nt" else ":"
    run([
        "java", "-cp", f"{jadx_jar}{sep}{sign_cls_dir}",
        "SignApk", unsigned_apk, signed_apk, keystore, password, alias, password,
    ])


def apk_has_dex(apk_path: pathlib.Path) -> bool:
    with zipfile.ZipFile(apk_path, "r") as z:
        return "classes.dex" in z.namelist()


def patch_base_apk(in_apk: pathlib.Path, out_apk: pathlib.Path,
                   jadx_jar: pathlib.Path, sign_cls_dir: pathlib.Path,
                   work_dir: pathlib.Path, keystore: pathlib.Path, alias: str, password: str):
    print(f"[PATCH] {in_apk.name} -> {out_apk.name}")
    smali_dir = work_dir / "smali"
    if smali_dir.exists():
        shutil.rmtree(smali_dir)

    print("  1/4 Disassembling classes.dex...")
    run(["java", "-cp", jadx_jar, "com.android.tools.smali.baksmali.Main", "d", in_apk, "-o", smali_dir])

    print("  2/4 Injecting modloader hooks (o3/z0.smali, m3/b.smali, q3/b.smali)...")
    z0 = smali_dir / "o3" / "z0.smali"
    m3b = smali_dir / "m3" / "b.smali"
    q3b = smali_dir / "q3" / "b.smali"
    if not z0.exists() or not m3b.exists() or not q3b.exists():
        raise RuntimeError("Target classes o3/z0.smali, m3/b.smali, or q3/b.smali not found — is this REDCON v2.2.0?")

    z0_txt = z0.read_text(encoding="utf-8")
    if "Lredcon/modloader/RedconModLoader;->onFortId" in z0_txt:
        print("      (Hook 1 already present)")
    elif HOOK1_TARGET in z0_txt:
        z0.write_text(z0_txt.replace(HOOK1_TARGET, HOOK1_REPL, 1), encoding="utf-8")
    else:
        raise RuntimeError("Hook 1 pattern not found in o3/z0.smali (unsupported REDCON version?)")

    m3b_txt = m3b.read_text(encoding="utf-8")
    if "Lredcon/modloader/RedconModLoader;->onGameDataLoaded" in m3b_txt:
        print("      (Hook 2 already present)")
    elif HOOK2_TARGET in m3b_txt:
        m3b.write_text(m3b_txt.replace(HOOK2_TARGET, HOOK2_REPL, 1), encoding="utf-8")
    else:
        raise RuntimeError("Hook 2 pattern not found in m3/b.smali (unsupported REDCON version?)")

    q3b_txt = q3b.read_text(encoding="utf-8")
    if "Lredcon/modloader/RedconModLoader;->loadSavedForts" in q3b_txt:
        print("      (Hook 3 already present)")
    elif HOOK3_TARGET in q3b_txt:
        q3b.write_text(q3b_txt.replace(HOOK3_TARGET, HOOK3_REPL, 1), encoding="utf-8")
    else:
        raise RuntimeError("Hook 3 pattern not found in q3/b.smali (unsupported REDCON version?)")

    print("      Applying 64-cell engine patches (o3/s0, o3/u0, n3/a, n3/q)...")
    cell64_patches = [
        (
            smali_dir / "o3" / "s0.smali",
            "    const/16 v0, 0x20\n\n    new-array v0, v0, [Lo3/v1;\n\n    sput-object v0, Lo3/s0;->s1:[Lo3/v1;",
            "    const/16 v0, 0x40\n\n    new-array v0, v0, [Lo3/v1;\n\n    sput-object v0, Lo3/s0;->s1:[Lo3/v1;",
            "o3/s0.smali static s1[64]",
        ),
        (
            smali_dir / "o3" / "s0.smali",
            "    const/16 v0, 0x20\n\n    new-array v1, v0, [Lo3/v1;\n\n    iput-object v1, p0, Lo3/s0;->L:[Lo3/v1;",
            "    const/16 v0, 0x40\n\n    new-array v1, v0, [Lo3/v1;\n\n    iput-object v1, p0, Lo3/s0;->L:[Lo3/v1;",
            "o3/s0.smali Fort ctor [64]",
        ),
        (
            smali_dir / "o3" / "u0.smali",
            "    const/16 v0, 0x20\n\n    new-array v1, v0, [Lo3/v1;\n\n    iput-object v1, p0, Lo3/u0;->y:[Lo3/v1;",
            "    const/16 v0, 0x40\n\n    new-array v1, v0, [Lo3/v1;\n\n    iput-object v1, p0, Lo3/u0;->y:[Lo3/v1;",
            "o3/u0.smali FortHelper ctor [64]",
        ),
        (
            smali_dir / "n3" / "a.smali",
            "    const/16 v0, 0x20\n\n    new-array v0, v0, [I\n\n    sput-object v0, Ln3/a;->n:[I",
            "    const/16 v0, 0x40\n\n    new-array v0, v0, [I\n\n    sput-object v0, Ln3/a;->n:[I",
            "n3/a.smali static n[64]",
        ),
        (
            smali_dir / "n3" / "q.smali",
            "    const/16 v2, 0x20\n\n    new-array v2, v2, [Lo3/v1;\n\n    sput-object v2, Ln3/c;->q:[Lo3/v1;",
            "    const/16 v2, 0x40\n\n    new-array v2, v2, [Lo3/v1;\n\n    sput-object v2, Ln3/c;->q:[Lo3/v1;",
            "n3/q.smali static n3/c;->q[64]",
        ),
    ]
    for path, old, new, label in cell64_patches:
        if not path.exists():
            raise RuntimeError(f"Missing {path} for 64-cell patch ({label})")
        txt = path.read_text(encoding="utf-8")
        if new in txt:
            continue
        if old not in txt:
            raise RuntimeError(f"64-cell patch pattern not found for {label}")
        path.write_text(txt.replace(old, new, 1), encoding="utf-8")

    tk = smali_dir / "mojo" / "Toolkit.smali"
    if tk.exists():
        pat = r'(const-string v2, "719ed6613f886cd052eb298dac3d80be"\s+sget-object v5, Lc1/a;->y:Ljava/lang/String;\s+invoke-virtual \{v2, v5\}, Ljava/lang/String;->equals\(Ljava/lang/Object;\)Z\s+move-result v2\s+)(?:if-nez v2, :cond_2e1\s+invoke-virtual \{v1\}, Landroid/app/Activity;->finish\(\)V\s+goto :goto_330|goto/16 :goto_330)'
        txt, n = re.subn(pat, r"\1goto/16 :goto_330", tk.read_text("utf-8"), 1)
        if not n:
            raise RuntimeError("unsupported REDCON version?")
        tk.write_text(txt, "utf-8")

    print("  3/4 Reassembling classes.dex & aligning APK...")
    patched_dex1 = work_dir / "classes.dex"
    run(["java", "-cp", jadx_jar, "com.android.tools.smali.smali.Main", "a", smali_dir, "-o", patched_dex1])

    unsigned = work_dir / f"unsigned_{in_apk.name}"
    write_aligned_apk(in_apk, unsigned, dex1=patched_dex1, dex2=CLASSES2_DEX)

    print("  4/4 Signing APK (v1+v2+v3)...")
    sign_apk(jadx_jar, sign_cls_dir, unsigned, out_apk, keystore, alias, password)


def resign_split_apk(in_apk: pathlib.Path, out_apk: pathlib.Path,
                     jadx_jar: pathlib.Path, sign_cls_dir: pathlib.Path,
                     work_dir: pathlib.Path, keystore: pathlib.Path, alias: str, password: str):
    print(f"[RESIGN SPLIT] {in_apk.name} -> {out_apk.name}")
    unsigned = work_dir / f"unsigned_{in_apk.name}"
    write_aligned_apk(in_apk, unsigned)
    sign_apk(jadx_jar, sign_cls_dir, unsigned, out_apk, keystore, alias, password)


def main():
    ap = argparse.ArgumentParser(description="REDCON v2.2.0 Universal Android ModLoader Patcher")
    ap.add_argument("inputs", nargs="+", help="Input .apk file(s) (single APK, split APKs, or .apks/.xapk bundle)")
    ap.add_argument("-o", "--out-dir", default=None, help="Output directory (default: next to input)")
    ap.add_argument("--jadx-jar", default=None, help="Path to jadx-gui-*-all.jar")
    ap.add_argument("--keystore", default=str(DEFAULT_KEYSTORE), help="Signing keystore path")
    ap.add_argument("--alias", default="redconmod", help="Keystore alias")
    ap.add_argument("--password", default="android", help="Keystore/key password")
    args = ap.parse_args()

    if not CLASSES2_DEX.exists():
        raise FileNotFoundError(f"Missing modloader DEX: {CLASSES2_DEX}")

    jadx_jar = find_jadx_jar(args.jadx_jar)
    keystore = pathlib.Path(args.keystore)
    ensure_keystore(keystore)

    with tempfile.TemporaryDirectory(prefix="redcon_patch_") as tmp:
        work_dir = pathlib.Path(tmp)
        sign_cls_dir = ensure_sign_helper(jadx_jar, work_dir)

        apk_files: list[pathlib.Path] = []
        is_bundle = False
        first_input = pathlib.Path(args.inputs[0]).resolve()
        out_dir = pathlib.Path(args.out_dir).resolve() if args.out_dir else first_input.parent
        out_dir.mkdir(parents=True, exist_ok=True)

        for raw in args.inputs:
            p = pathlib.Path(raw).resolve()
            if not p.exists():
                raise FileNotFoundError(p)
            if p.suffix.lower() in (".apks", ".xapk", ".zip"):
                is_bundle = True
                ext_dir = work_dir / "bundle_in"
                ext_dir.mkdir(exist_ok=True)
                with zipfile.ZipFile(p, "r") as z:
                    for name in z.namelist():
                        if name.lower().endswith(".apk"):
                            target = ext_dir / pathlib.Path(name).name
                            target.write_bytes(z.read(name))
                            apk_files.append(target)
            elif p.suffix.lower() == ".apk":
                apk_files.append(p)

        if not apk_files:
            raise RuntimeError("No .apk files found in input.")

        patched_outputs: list[pathlib.Path] = []
        patched_base = False
        for apk in apk_files:
            out_name = f"{apk.stem}-modloader.apk"
            out_apk = (work_dir / "bundle_out" / apk.name) if is_bundle else (out_dir / out_name)
            out_apk.parent.mkdir(parents=True, exist_ok=True)
            if apk_has_dex(apk):
                patch_base_apk(apk, out_apk, jadx_jar, sign_cls_dir, work_dir, keystore, args.alias, args.password)
                patched_base = True
            else:
                resign_split_apk(apk, out_apk, jadx_jar, sign_cls_dir, work_dir, keystore, args.alias, args.password)
            patched_outputs.append(out_apk)

        if not patched_base:
            raise RuntimeError("None of the input APKs contained classes.dex (did you forget base.apk?).")

        if is_bundle:
            out_bundle = out_dir / f"{first_input.stem}-modloader.apks"
            with zipfile.ZipFile(out_bundle, "w", compression=zipfile.ZIP_STORED) as zb:
                for p in patched_outputs:
                    zb.write(p, p.name)
            print(f"\nSUCCESS! Patched split bundle: {out_bundle}")
            print("Install on Android with SAI (Split APKs Installer) or: adb install-multiple <extracted apks>")
        elif len(patched_outputs) == 1:
            print(f"\nSUCCESS! Patched APK: {patched_outputs[0]}")
            print(f"Install via: adb install -r \"{patched_outputs[0]}\" (or transfer to phone and tap to install)")
        else:
            print("\nSUCCESS! Patched split APKs:")
            for p in patched_outputs:
                print(f"  - {p}")
            quoted = " ".join(f'"{p}"' for p in patched_outputs)
            print(f"Install via: adb install-multiple {quoted}")


if __name__ == "__main__":
    main()
