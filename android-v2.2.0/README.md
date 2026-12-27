# REDCON v2.2.0 Android Patcher

A patcher for your own copy of **REDCON v2.2.0** on Android. You supply your apk and the patcher injects the mod loader into it.

Once installed, it runs side-by-side with your regular game as **REDMOD** (`net.hexage.redmod`), and uses the exact same `.json` mod files as the PC versions.

## REDMOD Manager

For a fresh install, follow the [phone setup steps](../README.md#redcon-v220-android). If you're already using Manager 1.4 or newer, installing the new manager over your current one is enough. If you still use the old standalone patcher, patch REDMOD again so the game can read your managed mods. If Android reports a signing mismatch, keep your current installation and back up your mods before uninstalling anything.

### Editing on your phone

Open **Manage mods** and tap **New fort**. To change one you already have, open its group with **Manage** and tap **Edit**.

- If **Templates** is empty, launch REDMOD, let the game finish loading and reopen the editor. The game sends its vanilla layouts to the manager on startup. The editor reads the artwork from your installed game.
- Choose **New fortress** before loading a template if you want a separate copy. In override mode, the template you pick also determines which fort you replace.
- Pick a brush or part under **Tools**. Pinch to zoom and slide two fingers to pan. **View** has grid and snapping settings. **Preview** hides the editing overlays.
- To move several walls together, choose **Walls**, switch **Edit** to **Multi** and tap each piece. Switch back to **Edit** and drag any selected piece. Open **Properties** to duplicate, mirror or align the group.
- Use the arrows to undo or redo up to 60 changes. **View** also has **Check** to catch layout problems before you save.
- If you need to stop, press Back and choose **Keep draft**. Open the same fort to pick up where you left off. Saving clears its draft. Backups skip temporary drafts.

### Installing and updating packs

Tap **Import** and choose a ZIP, a folder or individual JSON files. You can preview a layout and compare versions before importing. Compatibility notes come from the author. Loose files go into the selected group or **My forts**. Use **Manage** and **Move** to reorganize them.

The manager matches packs by the ID in `mod.json`, falling back to name and author. Choose **Add new** to keep your edits to existing forts. **Add and replace** updates matching forts and pack details, keeping your switches and unrelated forts. If a pack repeats an ID, the first copy wins. Imports allow up to 4,096 entries and 16 MiB unpacked.

If the wrong fort shows up, open **Conflicts**. Use the arrows to move your preferred copy above the others. The first enabled copy wins. Files you put in `Android/media/net.hexage.redmod/mods/` manually take priority over the manager. Restart REDMOD after making changes.

### Sharing and backups

- To send one pack, open its group and tap **Share ZIP**. **Export** saves a ZIP on your phone. Disabled forts go in `disabled-forts/`. The manager only keeps fort data and pack details, so save any extra files separately.
- To share a picture of your layout, go to **View** and tap **Save grid PNG**. It shows the grid without game artwork.
- Before clearing app storage, use **Backup** to save all managed groups, switches and priority order in one JSON file (up to 16 MiB). **Restore** replaces your managed library. Your game saves and manual mods stay separate.

### Building both components

The manager and game use a signature-protected provider. The active fort data must fit within 4 MiB. If you sign the game separately, use the manual mods folder.

Run `python build_loader.py <Android-SDK-root>` with JDK 17+ on PATH, Android platform 35 and Build Tools 35.0.0. This refreshes `classes2.dex`. Rebuild the target base APK with the updated patcher so its manifest includes the manager package query and READ_FORTS permission. Use the same signing key for the target APKs and manager. Run `python xdelta-patcher/build_redmod_patcher.py --help` for the manager build inputs. Regenerate the deltas after every loader or game manifest change.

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
