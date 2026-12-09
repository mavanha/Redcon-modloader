# REDCON v2.2.0 Android Patcher

A patcher for your own copy of **REDCON v2.2.0** on Android. You supply your apk and the patcher injects the mod loader into it.

Once installed, it runs side-by-side with your regular game as **REDMOD** (`net.hexage.redmod`), and uses the exact same `.json` mod files as the PC versions.

> **Important:** This patcher **only works on modified/unlocked/modded apk** of REDCON v2.2.0—it will **not** work on an unmodified, original one.

## What's included

- `classes2.dex`: The compiled `RedconModLoader` and `RedconGids` code.
- `patch_apk.py` / `patch.bat`: The universal patcher. It works on `.apk`/`.xapk`.
- `tools/SignApk.java`: Signs your patched apk with v1, v2, and v3 signatures so Android will let you install them.

## What you'll need (on your PC)

- **Python 3.10+**
- **Java JDK 17+** (make sure `java`, `javac`, and `keytool` are on your PATH)
- **`jadx-gui-*-all.jar`** placed inside the `tools/` folder (or pass its location using `--jadx-jar <path>`)

## Step 1: Prepare your REDCON apk

Pick whichever way is easiest for you to copy them over to your PC:

### Option A: AntiSplit-M
1. Install [AntiSplit-M](https://github.com/AbdurazaaqMohammed/AntiSplit-M).
2. Tap **Select from Installed Apps**, pick **REDCON**, and let it save a `REDCON.apk`.
3. Copy `REDCON.apk` to your PC.

### Option B: SAI (Split APKs Installer)
1. Open SAI, export **REDCON** as a bundle, and copy that file to your PC.

### Option C: Over USB using ADB
```powershell
adb shell pm path net.hexage.redcon
adb pull <path/to/base.apk>
adb pull <path/to/split_config.arm64_v8a.apk>
```

## Step 2: Patch the APK

- **On Windows:** Drag your `REDCON.apk` (or `.xapk`) straight onto `patch.bat`. If you pulled split APKs via ADB, select both `base.apk` and `split_config.arm64_v8a.apk` together and drag them onto `patch.bat`.
- **From the command line:**
  ```powershell
  # For a single .apk or .xapk:
  python patch_apk.py REDCON.apk

  # For split APKs:
  python patch_apk.py base.apk split_config.arm64_v8a.apk
  ```

## Step 3: Install and add mods

1. Copy the patched `*-modloader.apk` back to your phone and install it.
2. Open **REDMOD** once and close it. On first launch, it automatically sets up your mods folder at:
   ```text
   /storage/emulated/0/Android/media/net.hexage.redmod/mods/
   ```
3. Drop your PC-compatible mod folders (each with its `mod.json` and `forts/*.json` files) into that `mods/` directory and start the game again.

If a mod isn't showing up, open `mods/modloader.log` in any text editor to see what loaded and whether there were any typos in your JSON files. For details on how to build your own fort mods, check the main [README.md](../README.md).
````