# REDCON Fort Editor

A visual editor for creating and editing **REDCON** fort mods (`.json`) for **PC v1.3.0**, **PC v2.2.0**, and **Android v2.2.0**.

## Requirements
- **Python 3.10+**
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
- **Templates:** After running REDCON once with the modloader installed, `fort_scenes_data.js` is exported to your game folder so you can load any vanilla fort as a starting template.
- **Direct Load & Save:** Open and save `.json` files directly inside `mods/<your_mod>/forts/` (auto-creates `mod.json` for new mods).

## Editing tips

- **Templates** replaces your layout. Search by name or ID. If you want to keep your rooms and stats and just change the scene, use **Base Scene** instead.
- In **Walls**, Ctrl-click or Shift-click several pieces, or hold Shift and drag a box around them. Drag one to move the group. Press **Ctrl+D** to duplicate it. You can also mirror the pieces or line them up in the inspector.
- Use **Ctrl+Z** to undo and **Ctrl+Y** or **Ctrl+Shift+Z** to redo. You can go back up to 60 changes per session.
- Run **Check** before saving to spot misplaced rooms, odd stats or problems with wall pieces. You can still save if you meant to do something unusual.
- If you close the tab by accident, reopen the same editor address in the same browser profile. There's only one recovery draft per address, so stick to one tab at a time.

## Sharing forts

Start the editor with the launcher above. Save your changes, open **Share** and pick the mod folder you want to export. The ZIP includes `mod.json`, the JSON files in `forts/` and `disabled-forts/`, and a grid preview when available. If your folder has no `mod.json`, the editor creates one inside the ZIP. Keep any extra files separately.

You can also open a ZIP in **Share**, search for one fort and load it without unpacking the whole mod. Save it when you're ready to keep a copy.

For a quick picture, choose **Save grid PNG**. It captures the current grid, including unsaved edits, without game artwork.
