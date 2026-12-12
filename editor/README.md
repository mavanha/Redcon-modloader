# REDCON Fort Editor

A visual editor for creating and editing **REDCON** fort mods (`.json`) for **PC v1.3.0**, **PC v2.2.0**, and **Android v2.2.0**.

## Requirements
- **Python 3**
- Any web browser (Chrome, Edge, Firefox)

## How to Launch

### Drag & Drop (Windows)
- **If `editor/` is inside your REDCON folder** just double-click `Launch_Fort_Editor.bat`.
- **PC v1.3.0 / v2.2.0:** drag and drop your **REDCON game folder** onto `Launch_Fort_Editor.bat`.
- **Android:** drag and drop any REDCON v2.2.0 **`.apk`**, **`.apks`**, or **`.xapk`** file onto `Launch_Fort_Editor.bat` (or place the `.apk` inside `editor/` and double-click `Launch_Fort_Editor.bat`).

### Command Line (Windows / Linux / macOS)
```bash
# Auto-detect REDCON folder (or .apk in editor/):
python fort_editor_server.py

# Or pass your REDCON folder or .apk:
python fort_editor_server.py "/path/to/REDCON"
python fort_editor_server.py "/path/to/REDCON.apk"
```

Your browser will open automatically at `http://127.0.0.1:8765/`.

## Features
- **Grid Editor:** Paint room slots (`.`, `U`, `W`, `Y`, `S`) up to **64 cells** (`width × height <= 64`) and place starting rooms (`room#*`).
- **Defense Turrets:** Place up to **8** `turret_mounts` on the grid and assign pre-built `installed_turrets`.
- **Custom Silhouettes:** Place, scale, flip, rotate, tint, and layer pieces from your game's sprite atlas.
- **Load Vanilla Forts:** After running REDCON once with the modloader installed, `fort_scenes_data.js` is exported to your game folder so you can load any vanilla fort as a starting template.
- **Direct Load & Save:** Open and save `.json` files directly inside `mods/<your_mod>/forts/` (auto-creates `mod.json` for new mods).

## Troubleshooting
- **Wall textures not showing:** Make sure you passed (or dragged & dropped) a valid REDCON folder containing `res/sprite0.png` (v1.3.0) or `media/tx.pk` (v2.2.0), or a REDCON v2.2.0 `.apk`/`.xapk`.
- **Port 8765 already in use:** Close any opened terminal window before relaunching.
- **Using mods on Android:** Mod `.json` files saved by the editor work identically on PC and Android. Just copy your `mods/<your_mod>/` folder to `/Android/media/net.hexage.redmod/mods/`.
