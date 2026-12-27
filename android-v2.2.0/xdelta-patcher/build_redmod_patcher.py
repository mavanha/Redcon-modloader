#!/usr/bin/env python3
"""
Builds redmod-patcher.apk xdelta3 patcher that transforms REDCON v2.2.0 into REDMOD.

Requires:
  - JDK 11+ (javac, java)
  - Android SDK (platforms/android-35/android.jar + build-tools/35.0.0/{aapt2,d8,zipalign,apksigner})
  - xdelta3 3.2.0 executable
  - MIT-licensed redcon-multiplayer patcher source & libredconpatch.so
  - base.apk + split_config.arm64_v8a.apk and patched/signed REDMOD target apk.
"""

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import struct
import subprocess
import zipfile

MANIFEST_SIGNER_JAVA = r"""
import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.security.cert.Certificate;
import java.security.spec.*;

public class ManifestSigner {
    public static void main(String[] args) throws Exception {
        String cmd = args[0];
        if ("certsha256".equals(cmd)) {
            KeyStore ks = KeyStore.getInstance(KeyStore.getDefaultType());
            try (FileInputStream fis = new FileInputStream(args[1])) {
                ks.load(fis, args[2].toCharArray());
            }
            Certificate cert = ks.getCertificate(args[3]);
            byte[] dig = MessageDigest.getInstance("SHA-256").digest(cert.getEncoded());
            StringBuilder sb = new StringBuilder();
            for (byte b : dig) sb.append(String.format("%02x", b));
            System.out.println(sb.toString());
        } else if ("sign".equals(cmd)) {
            Path keyPath = Paths.get(args[1]);
            Path pubPath = Paths.get(args[2]);
            Path inPath  = Paths.get(args[3]);
            Path sigPath = Paths.get(args[4]);
            PrivateKey priv;
            PublicKey pub;
            if (Files.exists(keyPath) && Files.exists(pubPath)) {
                KeyFactory kf = KeyFactory.getInstance("EC");
                priv = kf.generatePrivate(new PKCS8EncodedKeySpec(Files.readAllBytes(keyPath)));
                pub  = kf.generatePublic(new X509EncodedKeySpec(Files.readAllBytes(pubPath)));
            } else {
                KeyPairGenerator kpg = KeyPairGenerator.getInstance("EC");
                kpg.initialize(new ECGenParameterSpec("secp256r1"));
                KeyPair kp = kpg.generateKeyPair();
                priv = kp.getPrivate();
                pub  = kp.getPublic();
                Files.createDirectories(keyPath.getParent());
                Files.write(keyPath, priv.getEncoded());
                Files.write(pubPath, pub.getEncoded());
            }
            byte[] data = Files.readAllBytes(inPath);
            Signature sig = Signature.getInstance("SHA256withECDSA");
            sig.initSign(priv);
            sig.update(data);
            byte[] signature = sig.sign();
            Signature ver = Signature.getInstance("SHA256withECDSA");
            ver.initVerify(pub);
            ver.update(data);
            if (!ver.verify(signature)) throw new SecurityException("Self-verify failed");
            Files.write(sigPath, signature);
            System.out.println("Signed manifest (" + signature.length + " bytes)");
        }
    }
}
"""


def run(cmd):
    print(">>", cmd[0])
    res = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if res.stdout.strip():
        print(res.stdout.strip())
    if res.stderr.strip():
        print(res.stderr.strip())
    if res.returncode != 0:
        raise RuntimeError(f"Failed ({res.returncode}): {cmd[0]}")
    return res.stdout.strip()


def sha256_file(p: pathlib.Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def normalize_apk_sig_block(src: pathlib.Path, dst: pathlib.Path) -> pathlib.Path:
    """Copy APK to dst with the APK Signing Block zeroed out so Google Play's
    per-download Frosting metadata does not break xdelta3 or SHA-256 matching."""
    data = bytearray(src.read_bytes())
    eocd = data.rfind(b"PK\x05\x06")
    if eocd >= 0 and eocd + 20 <= len(data):
        cd_off = struct.unpack_from("<I", data, eocd + 16)[0]
        if cd_off >= 24 and data[cd_off - 16:cd_off] == b"APK Sig Block 42":
            blk_size = struct.unpack_from("<Q", data, cd_off - 24)[0]
            blk_start = cd_off - blk_size - 8
            if 0 <= blk_start < cd_off:
                data[blk_start:cd_off] = b"\x00" * (cd_off - blk_start)
    dst.write_bytes(data)
    return dst


HASHING_NORMALIZE_METHODS = r"""
    static long[] findApkSigBlock(File file) throws IOException {
        long len = file.length();
        if (len < 22) return null;
        int tailLen = (int) Math.min(len, 65557L);
        byte[] tail = new byte[tailLen];
        try (RandomAccessFile raf = new RandomAccessFile(file, "r")) {
            raf.seek(len - tailLen);
            raf.readFully(tail);
            int eocd = -1;
            for (int i = tailLen - 22; i >= 0; i--) {
                if (tail[i] == 0x50 && tail[i + 1] == 0x4b && tail[i + 2] == 0x05 && tail[i + 3] == 0x06) {
                    eocd = i;
                    break;
                }
            }
            if (eocd < 0 || eocd + 20 > tailLen) return null;
            long cdOff = ((tail[eocd + 16] & 0xFFL))
                | ((tail[eocd + 17] & 0xFFL) << 8)
                | ((tail[eocd + 18] & 0xFFL) << 16)
                | ((tail[eocd + 19] & 0xFFL) << 24);
            if (cdOff < 24 || cdOff > len) return null;
            byte[] footer = new byte[24];
            raf.seek(cdOff - 24);
            raf.readFully(footer);
            byte[] magic = "APK Sig Block 42".getBytes(java.nio.charset.StandardCharsets.US_ASCII);
            for (int i = 0; i < 16; i++) if (footer[8 + i] != magic[i]) return null;
            long blkSize = 0;
            for (int i = 0; i < 8; i++) blkSize |= (footer[i] & 0xFFL) << (i * 8);
            long blkStart = cdOff - blkSize - 8;
            if (blkStart < 0 || blkStart >= cdOff) return null;
            return new long[]{blkStart, cdOff};
        }
    }

    static String sha256Normalized(File file) throws Exception {
        long[] span = findApkSigBlock(file);
        if (span == null) return sha256(file);
        long zStart = span[0], zEnd = span[1];
        MessageDigest digest = MessageDigest.getInstance("SHA-256");
        byte[] buffer = new byte[1024 * 1024];
        long pos = 0;
        try (InputStream in = new BufferedInputStream(new FileInputStream(file))) {
            for (int count; (count = in.read(buffer)) >= 0;) {
                if (count == 0) continue;
                long end = pos + count;
                if (end > zStart && pos < zEnd) {
                    int lo = (int) Math.max(0, zStart - pos);
                    int hi = (int) Math.min(count, zEnd - pos);
                    java.util.Arrays.fill(buffer, lo, hi, (byte) 0);
                }
                digest.update(buffer, 0, count);
                pos = end;
            }
        }
        StringBuilder text = new StringBuilder(64);
        for (byte value : digest.digest()) text.append(String.format(Locale.ROOT, "%02x", value & 255));
        return text.toString();
    }

    static File writeNormalizedCopy(File src, File dst) throws IOException {
        long[] span = findApkSigBlock(src);
        long zStart = span == null ? -1 : span[0];
        long zEnd = span == null ? -1 : span[1];
        byte[] buffer = new byte[1024 * 1024];
        long pos = 0;
        try (InputStream in = new BufferedInputStream(new FileInputStream(src));
             OutputStream out = new BufferedOutputStream(new FileOutputStream(dst))) {
            for (int count; (count = in.read(buffer)) >= 0;) {
                if (count == 0) continue;
                long end = pos + count;
                if (zStart >= 0 && end > zStart && pos < zEnd) {
                    int lo = (int) Math.max(0, zStart - pos);
                    int hi = (int) Math.min(count, zEnd - pos);
                    java.util.Arrays.fill(buffer, lo, hi, (byte) 0);
                }
                out.write(buffer, 0, count);
                pos = end;
            }
        }
        return dst;
    }
"""


def main():
    ap = argparse.ArgumentParser(description="Build standalone REDMOD on-device xdelta3 patcher APK")
    ap.add_argument("--orig-base", type=pathlib.Path, required=True, help="Official REDCON v2.2.0 base.apk")
    ap.add_argument("--orig-arm64", type=pathlib.Path, required=True, help="Official REDCON v2.2.0 split_config.arm64_v8a.apk")
    ap.add_argument("--target-base", type=pathlib.Path, required=True, help="Signed REDMOD base-modloader.apk")
    ap.add_argument("--target-arm64", type=pathlib.Path, required=True, help="Signed REDMOD split_config.arm64_v8a-modloader.apk")
    ap.add_argument("--keystore", type=pathlib.Path, required=True, help="Signing keystore used for target APKs and patcher APK")
    ap.add_argument("--alias", default="redconmod", help="Keystore alias")
    ap.add_argument("--password", default="android", help="Keystore/key password")
    ap.add_argument("--xdelta", type=pathlib.Path, required=True, help="Path to xdelta3 executable")
    ap.add_argument("--mp-repo", type=pathlib.Path, required=True, help="Path to redcon-multiplayer repo (MIT patcher UI + libredconpatch.so)")
    ap.add_argument("--android-sdk", type=pathlib.Path, default=pathlib.Path(os.environ.get("ANDROID_HOME", "")), help="Android SDK root")
    ap.add_argument("--work-dir", type=pathlib.Path, default=pathlib.Path("work"), help="Temporary build directory")
    ap.add_argument("--private-dir", type=pathlib.Path, default=pathlib.Path("private"), help="Directory for EC manifest signing key")
    ap.add_argument("--out", type=pathlib.Path, default=pathlib.Path("redmod-patcher.apk"), help="Output patcher APK path")
    args = ap.parse_args()

    sdk = args.android_sdk.resolve()
    android_jar = sdk / "platforms" / "android-35" / "android.jar"
    bt = sdk / "build-tools" / "35.0.0"
    ext = ".bat" if os.name == "nt" else ""
    exe = ".exe" if os.name == "nt" else ""

    work = args.work_dir.resolve()
    private_dir = args.private_dir.resolve()
    mp_root = args.mp_repo.resolve()
    work.mkdir(parents=True, exist_ok=True)
    private_dir.mkdir(parents=True, exist_ok=True)

    # 1. Compile helper
    helper_dir = work / "helper"
    helper_dir.mkdir(parents=True, exist_ok=True)
    (helper_dir / "ManifestSigner.java").write_text(MANIFEST_SIGNER_JAVA, encoding="utf-8")
    run(["javac", "-d", helper_dir, helper_dir / "ManifestSigner.java"])

    # 2. Get output signing cert
    out_cert_sha = run(["java", "-cp", helper_dir, "ManifestSigner", "certsha256", args.keystore, args.password, args.alias])
    print("Output cert SHA-256:", out_cert_sha)

    # 3. Generate n verify patches
    bundle_dir = work / "bundle"
    if bundle_dir.exists():
        shutil.rmtree(bundle_dir)
    bundle_dir.mkdir(parents=True)

    pairs = [
        ("base.apk", args.orig_base.resolve(), args.target_base.resolve(), "base.vcdiff"),
        ("split_config.arm64_v8a.apk", args.orig_arm64.resolve(), args.target_arm64.resolve(), "split_config.arm64_v8a.vcdiff"),
    ]
    in_specs, out_specs, patch_specs = [], [], []
    verify_dir = work / "xdelta_verify"
    verify_dir.mkdir(parents=True, exist_ok=True)
    norm_dir = work / "norm_inputs"
    norm_dir.mkdir(parents=True, exist_ok=True)

    for name, src, dst, vcdiff_name in pairs:
        norm_src = normalize_apk_sig_block(src, norm_dir / name)
        patch_path = bundle_dir / vcdiff_name
        run([
            args.xdelta, "-9", "-a", "-A", "-S", "djw",
            "-B", "16777216", "-W", "1048576", "-P", "1048576", "-I", "1048576",
            "-e", "-f", "-s", norm_src, dst, patch_path,
        ])
        recon = verify_dir / name
        run([
            args.xdelta, "-a", "-B", "16777216", "-W", "1048576", "-I", "1048576",
            "-d", "-f", "-s", norm_src, patch_path, recon,
        ])
        if sha256_file(recon) != sha256_file(dst):
            raise RuntimeError(f"Round-trip xdelta3 verification failed for {name}")
        print(f"Verified {vcdiff_name}: {patch_path.stat().st_size:,} bytes")
        in_specs.append({"name": name, "size": norm_src.stat().st_size, "sha256": sha256_file(norm_src)})
        out_specs.append({"name": name, "size": dst.stat().st_size, "sha256": sha256_file(dst)})
        patch_specs.append({
            "format": "vcdiff-rfc3284-xdelta3-3.2.0",
            "name": vcdiff_name,
            "size": patch_path.stat().st_size,
            "sha256": sha256_file(patch_path),
            "source": name,
            "target": name,
        })

    # 4. Write n sign manifest.json
    manifest = {
        "formatVersion": 1,
        "minimumPatcherVersion": 1,
        "build": {"modBuild": "redmod-v2.2.0-4", "protocol": 1},
        "supported": {"minSdk": 29, "abis": ["arm64-v8a"]},
        "limits": {
            "maxInputBytes": 67108864,
            "maxPatchBytes": 12582912,
            "maxOutputBytes": 67108864,
            "minFreeSpaceBytes": 134217728,
            "sourceWindowBytes": 16777216,
            "inputWindowBytes": 1048576,
        },
        "entries": [{
            "id": "redcon-2.2.0-arm64-v8a",
            "input": {
                "packageName": "net.hexage.redcon",
                "versionCode": 12020003,
                "versionName": "2.2.0",
                "certificateSha256": "7f11ac55a9fa65667ea2674677f510ea8532ad19a5059e064d47ffd740e3d1aa",
                "files": in_specs,
            },
            "output": {
                "packageName": "net.hexage.redmod",
                "versionCode": 12020003,
                "versionName": "2.2.0",
                "certificateSha256": out_cert_sha,
                "files": out_specs,
            },
            "patches": patch_specs,
        }],
    }
    manifest_path = bundle_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")

    priv_key = private_dir / "manifest-ec-private.pkcs8"
    pub_key = bundle_dir / "manifest-public-key.der"
    sig_path = bundle_dir / "manifest.sig"
    run(["java", "-cp", helper_dir, "ManifestSigner", "sign", priv_key, pub_key, manifest_path, sig_path])

    shutil.copy2(mp_root / "THIRD-PARTY-NOTICES.txt", bundle_dir / "THIRD-PARTY-NOTICES.txt")

    # 5. Adapt MIT-licensed patcher sources https://github.com/IndexProselyte/redcon-multiplayer
    src_dir = work / "java_src" / "com" / "bytes14" / "redconpvp" / "patcher"
    if src_dir.exists():
        shutil.rmtree(src_dir)
    src_dir.mkdir(parents=True)
    mp_java = mp_root / "patcher" / "android" / "app" / "src" / "main" / "java" / "org" / "redconpvp" / "patcher"
    for f in mp_java.glob("*.java"):
        txt = f.read_text(encoding="utf-8")
        if f.name == "MainActivity.java":
            anchor = "root.addView(cancelButton, full(dp(54)));"
            if anchor not in txt:
                raise RuntimeError("Manager button insertion point missing")
            txt = txt.replace(anchor, anchor + '\n        root.addView(button("Manage mods", v -> startActivity(new android.content.Intent(this, FortManager.class))), full(dp(54)));')
            txt = txt.replace('"REDCON PvP Patcher"', '"REDMOD Manager"')
            txt = txt.replace('"Create and install PvP"', '"Create and install REDMOD"')
            txt = txt.replace(
                '"Patching stays on this phone. The result installs as a separate unofficial app; the official game and its saves are not changed."',
                '"Patching stays on this phone. REDMOD installs side-by-side (net.hexage.redmod); your official REDCON app and saves are untouched.\\n\\nDrop mods into: Android/media/net.hexage.redmod/mods/"'
            )
            txt = txt.replace("REDCON PvP", "REDMOD").replace(" PvP ", " REDMOD ")
            txt = txt.replace("Drop mods into: Android/media/net.hexage.redmod/mods/",
                              "For vanilla templates, update REDMOD once, launch it, then open Manage mods.")
        elif f.name == "InstallResultReceiver.java":
            txt = txt.replace("com.bytes14.redconpvp.patcher.INSTALL_RESULT", "com.redcon.modloader.patcher.INSTALL_RESULT")
            txt = txt.replace("REDCON PvP installed successfully.", "REDMOD installed! Launch REDMOD once to create Android/media/net.hexage.redmod/mods/")
            txt = txt.replace("REDCON PvP installed", "REDMOD installed")
        elif f.name == "Hashing.java":
            txt = txt.replace("    private Hashing() { }", HASHING_NORMALIZE_METHODS + "\n    private Hashing() { }")
        elif f.name == "PatchManifest.java":
            txt = txt.replace("input.sha256.equals(Hashing.sha256(file))", "input.sha256.equals(Hashing.sha256Normalized(file))")
        elif f.name == "PatchEngine.java":
            txt = txt.replace("String hash = Hashing.sha256(file);", "String hash = Hashing.sha256Normalized(file);")
            txt = txt.replace(
                "int result = decode(inputs.get(patchSpec.source).getCanonicalPath(), patch.getCanonicalPath(),",
                "File normSrc = Hashing.writeNormalizedCopy(inputs.get(patchSpec.source), new File(root, patchSpec.source + \".norm\"));\n"
                "            int result = decode(normSrc.getCanonicalPath(), patch.getCanonicalPath(),"
            )
            txt = txt.replace(
                "if (result != 0) throw new IOException",
                "normSrc.delete();\n            if (result != 0) throw new IOException"
            )
        (src_dir / f.name).write_text(txt, encoding="utf-8")

    # 6. Compile Java -> classes.dex
    here = pathlib.Path(__file__).resolve().parent
    for source in [here.parent / "shared" / "FortStore.java", *(here / "manager").glob("*.java")]:
        shutil.copyfile(source, src_dir / source.name)

    # Adapt the same public HTML used by the desktop editor at build time.
    editor = here.parent.parent / "editor"
    assets = bundle_dir / "editor"
    assets.mkdir()
    shutil.copyfile(here / "manager/mobile.js", assets / "mobile.js")
    shutil.copyfile(editor / "fort_tools.js", assets / "fort_tools.js")
    shutil.copyfile(editor / "fort_editor_data.js", assets / "fort_editor_data.js")
    html = (editor / "redcon_fort_editor.html").read_text(encoding="utf-8")
    html = html.replace(" (run game once to load vanilla walls)", "")
    html = html.replace("Math.max(0.5, Math.min(2.0,", "Math.max(0.3, Math.min(2.0,")
    start = html.index('<script src="fort_scenes_data.js"')
    end = html.index("</script>", start) + len("</script>")
    html = html[:start] + """<script>
    window.REDCON_SCENES=JSON.parse(Library.scenes());
    const knownForts=new Set(window.REDCON_DATA.forts.map(f=>f.id));
    for(const [id,scene] of Object.entries(window.REDCON_SCENES)){
        if(!knownForts.has(id))window.REDCON_DATA.forts.push({id,name:scene.name||id});
    }
    const mobileRects=JSON.parse(Library.rects());
    for(const sp of window.REDCON_DATA.sprites){
        const r=mobileRects[sp.rect];
        if(r)[sp.x,sp.y,sp.w,sp.h]=r;
    }
    </script>""" + html[end:]
    html = html.replace("checkLocalServer();\n</script>", "</script>\n<script src=\"mobile.js\"></script>")
    if 'src="mobile.js"' not in html:
        raise ValueError("Desktop editor bootstrap changed")
    (assets / "index.html").write_text(html, encoding="utf-8")

    cls_dir = work / "java_classes"
    if cls_dir.exists():
        shutil.rmtree(cls_dir)
    cls_dir.mkdir(parents=True)
    run(["javac", "--release", "11", "-cp", android_jar, "-d", cls_dir, *sorted(src_dir.glob("*.java"))])
    dex_dir = work / "dex"
    if dex_dir.exists():
        shutil.rmtree(dex_dir)
    dex_dir.mkdir(parents=True)
    run([bt / f"d8{ext}", "--min-api", "29", "--lib", android_jar, "--output", dex_dir, *sorted(cls_dir.rglob("*.class"))])

    # 7. Compile with aapt2
    res_src = work / "res_src"
    if res_src.exists():
        shutil.rmtree(res_src)
    shutil.copytree(mp_root / "patcher" / "android" / "app" / "src" / "main" / "res", res_src)
    (res_src / "drawable" / "patcher_icon.xml").write_text("""<?xml version="1.0" encoding="utf-8"?>
<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">
    <size android:width="108dp" android:height="108dp" />
    <corners android:radius="18dp" />
    <solid android:color="#2A8C82" />
</shape>
""", encoding="utf-8")
    res_flat = work / "res_flat"
    if res_flat.exists():
        shutil.rmtree(res_flat)
    res_flat.mkdir(parents=True)
    run([bt / f"aapt2{exe}", "compile", "--dir", res_src, "-o", res_flat])

    manifest_xml = work / "AndroidManifest.xml"
    manifest_xml.write_text("""<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
    package="com.redcon.modloader.patcher"
    android:versionCode="10"
    android:versionName="1.7.0">
    <uses-sdk android:minSdkVersion="29" android:targetSdkVersion="35" />
    <permission android:name="com.redcon.modloader.patcher.READ_FORTS" android:protectionLevel="signature" />
    <uses-permission android:name="android.permission.REQUEST_INSTALL_PACKAGES" />
    <queries>
        <package android:name="net.hexage.redcon" />
        <package android:name="net.hexage.redmod" />
    </queries>
    <application
        android:allowBackup="false"
        android:extractNativeLibs="false"
        android:icon="@drawable/patcher_icon"
        android:label="REDMOD Manager"
        android:supportsRtl="true"
        android:theme="@style/AppTheme">
        <provider android:name="com.bytes14.redconpvp.patcher.FortProvider"
            android:authorities="com.redcon.modloader.patcher.forts"
            android:permission="com.redcon.modloader.patcher.READ_FORTS"
            android:exported="true" android:grantUriPermissions="false" />
        <activity android:name="com.bytes14.redconpvp.patcher.FortEditor" android:exported="false"
            android:screenOrientation="sensorLandscape" android:windowSoftInputMode="adjustResize"
            android:configChanges="orientation|screenSize|keyboardHidden" />
        <provider android:name="com.bytes14.redconpvp.patcher.ZipShare"
            android:authorities="com.redcon.modloader.patcher.exports"
            android:exported="false" android:grantUriPermissions="true" />
        <activity android:name="com.bytes14.redconpvp.patcher.FortManager" android:exported="false" android:configChanges="orientation|screenSize|keyboardHidden" />
        <activity
            android:name="com.bytes14.redconpvp.patcher.MainActivity"
            android:exported="true"
            android:screenOrientation="portrait">
            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity>
        <receiver
            android:name="com.bytes14.redconpvp.patcher.InstallResultReceiver"
            android:exported="false" />
    </application>
</manifest>
""", encoding="utf-8")

    linked_apk = work / "linked.apk"
    run([bt / f"aapt2{exe}", "link", "-I", android_jar, "--manifest", manifest_xml, "-A", bundle_dir, "-o", linked_apk, *sorted(res_flat.glob("*.flat"))])

    # 8. Add classes.dex + lib/arm64-v8a/libredconpatch.so
    unaligned_apk = work / "unaligned.apk"
    with zipfile.ZipFile(mp_root / "redcon-pvp-patcher.apk", "r") as zmp:
        lib_so = zmp.read("lib/arm64-v8a/libredconpatch.so")

    with zipfile.ZipFile(linked_apk, "r") as zin, zipfile.ZipFile(unaligned_apk, "w") as zout:
        for info in zin.infolist():
            zout.writestr(info, zin.read(info.filename))
        zi_dex = zipfile.ZipInfo("classes.dex")
        zi_dex.compress_type = zipfile.ZIP_STORED
        zout.writestr(zi_dex, (dex_dir / "classes.dex").read_bytes())
        zi_so = zipfile.ZipInfo("lib/arm64-v8a/libredconpatch.so")
        zi_so.compress_type = zipfile.ZIP_STORED
        zout.writestr(zi_so, lib_so)

    # 9. Sign (v2+v3)
    aligned_apk = work / "aligned.apk"
    run([bt / f"zipalign{exe}", "-f", "-P", "16", "4", unaligned_apk, aligned_apk])
    out_apk = args.out.resolve()
    run([
        bt / f"apksigner{ext}", "sign",
        "--v1-signing-enabled", "false",
        "--v2-signing-enabled", "true",
        "--v3-signing-enabled", "true",
        "--ks", args.keystore, "--ks-key-alias", args.alias,
        "--ks-pass", f"pass:{args.password}", "--key-pass", f"pass:{args.password}",
        "--out", out_apk, aligned_apk,
    ])
    run([bt / f"apksigner{ext}", "verify", "--verbose", out_apk])
    print(f"\nDONE! Built {out_apk} ({out_apk.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
