# REDCON Fort ModLoader

A mod loader for **REDCON** supporting **PC v1.3.0 (32-bit)**, **PC v2.2.0 (64-bit)**, and **Android v2.2.0** that lets you edit any vanilla player or enemy fortress, or add brand-new playable fortresses to the layouts menu.

The same fort JSON files work on all three versions. You can build a fort in the [PC editor](editor/README.md) or on your phone in [REDMOD Manager](android-v2.2.0/README.md). Neither requires unpacking the game files.

## What it can do

- **Edit any vanilla fort:** Change the layout, HP, soldiers, ammo, power, starting rooms, turrets, perks, or walls of any existing player or enemy fort.
- **Add new playable forts:** Put your own custom layouts straight into the in-game **Layouts** menu under any of the 7 fort families.
- **Expanded engine limits:** Supports up to **64 grid cells** (`width * height <= 64`).
- **Change how forts look:** Copy the outer walls from any vanilla fort, let the loader auto-fill concrete blocks behind your rooms, or build a custom fortress shape out of the game's wall/crane/antenna pieces.

## How to install

### REDCON v2.2.0 (64-bit PC)
1. Open your REDCON v2.2.0 game folder (where `Redcon.exe` is).
2. Download the **v2.2.0** release (or build `pc-v2.2.0`) and copy `d3d11.dll` and the `mods/` folder next to `Redcon.exe`.
3. Start the game normally.

To uninstall, simply delete `d3d11.dll`.

### REDCON v1.3.0 (32-bit PC)
1. Open your REDCON v1.3.0 game folder (where `Redcon.exe` is).
2. Find `CrashRpt1402.dll` and rename it to `CrashRpt1402.dll.bak` so you have a backup.
3. Download the **v1.3.0** release (or build `pc-v1.3.0`) and copy the new `CrashRpt1402.dll` and the `mods/` folder next to `Redcon.exe`.
4. Start the game normally.

To uninstall, delete the modded `CrashRpt1402.dll` and rename your backup back to `CrashRpt1402.dll`.

### REDCON v2.2.0 (Android)
1. With REDCON installed, open `redmod-manager.apk` on your phone and install it.
2. In the manager, tap **Use installed REDCON**, then **Create and install REDMOD**. Your original game stays installed.
3. Launch **REDMOD** once to load the vanilla templates. Then go back to **Manage mods** and choose **Import** for a ZIP, folder or JSON file, or **New fort** to build your own.
4. Restart REDMOD after changing your mods.

See the [Android guide](android-v2.2.0/README.md) for updates, backups and manual installation.

## Making your first fort

On Windows, drag your REDCON folder onto `editor/Launch_Fort_Editor.bat`. On Android, open **Manage mods** and tap **New fort**.

Try **Templates** to start with a fort you know. If you only want its background and walls, choose **Base Scene** to keep your current layout. Use **Walls** to move individual pieces.

To send a whole pack to a friend, save your changes first. Use **Share** in the PC editor or **Share ZIP** in the Android manager.

## Installing or disabling mods manually

Each mod lives in its own folder inside `mods/`. To install someone else's mod, drop their folder into `mods/` so it looks like this:

```text
mods/
  my_fort_pack/
    mod.json
    forts/
      my_custom_fort.json
      mission1_enemy.json
```

Every mod folder needs a `mod.json` file:

```json
{
  "name": "My Custom Fort Pack",
  "version": "1.0.0",
  "author": "YourName",
  "enabled": true
}
```

If you want to turn a mod off without deleting it, open its `mod.json` in Notepad and change `"enabled": true` to `"enabled": false`.

## Making your own fort mod

The easiest way to start is to copy the included `mods/example_fort_overhaul` folder, rename it, and edit the `.json` files inside with Notepad (or Notepad++ / VS Code).

A couple of quick tips if you haven't edited JSON files before:
- Watch your commas: every line inside `{ ... }` needs a comma at the end **except** the last line before a closing `}`.
- Lines starting with `//` are comments and get ignored by the game.
- When you save a file, restart REDCON to see your changes.

### Example 1: Adding a new playable fort

Put this in `mods/your_mod/forts/my_fort.json`:

```json
{
  "new_player_fort": true,
  "id": "player#custom_siege_raptor",
  "name": "FORT RAPTOR (SIEGE MOD)",
  "description": "Custom 5x3 Siege Layout",
  "price": 0,
  "parent_family": 0,
  "copy_scene_from": "player#raptor_d",
  "auto_silhouette": true,
  "replace_silhouette": false,

  "hp": 1400,
  "soldiers": 6,
  "ammo": 40,
  "power": 30,

  "grid": [
    ".W.W.",
    "WYYYW",
    "UUYYU"
  ],

  "turret_mounts": [
    { "x": 96, "y": -8 },
    { "x": 288, "y": -8 }
  ],

  "perks": ["perk#onslaught_1"]
}
```

### Example 2: Editing an existing enemy fort

```json
{
  "target": "fort_setup#s1",
  "name": "HEAVY OUTPOST",
  "hp": 1200,
  "soldiers": 5,
  "ammo": 30,
  "power": 25,
  "grid": [
    "WW.",
    "UYW"
  ],
  "rooms": [
    { "x": 0, "y": 0, "room": "room#cannon_big", "level": 1 },
    { "x": 0, "y": 1, "room": "room#nuclear_gen", "level": 0 },
    { "x": 1, "y": 1, "room": "room#radar", "level": 0 },
    { "x": 2, "y": 1, "room": "room#cannon", "level": 1 }
  ],
  "turret_mounts": [
    { "x": 48, "y": -8 }
  ],
  "installed_turrets": [
    { "slot": 0, "tower": "tower#flak" }
  ]
}
```

### How the grid works

The `"grid"` draws your fort layout from top row to bottom row. Each letter is one room slot:

| Letter | What fits in it |
| :---: | :--- |
| `.` | Nothing (open air / no slot) |
| `U` | Utility rooms only |
| `W` | Weapon rooms only |
| `Y` | Any room (weapon or utility) |
| `S` | Structural block slot used by enemy forts |

**Important limit:** `width * height` can be up to **64 cells** total (from the vanilla 32-cell cap).

### All fort settings

| Setting | What it does |
| :--- | :--- |
| `new_player_fort` | Set to `true` to add a brand-new fort to the Layouts menu. Leave it out (or `false`) when editing an existing fort. |
| `id` / `target` | For a new fort, pick any unique `id` like `"player#my_fort"`. When editing an existing fort, use `target` with its vanilla ID (like `"fort_setup#s1"` or `"player#raptor_a"`). |
| `name` | The fort's name shown in-game and in the Layouts menu. |
| `description` | Short subtitle shown in the Layouts menu (only for `new_player_fort`). |
| `price` | How many credits it costs to buy (`0` = free). |
| `parent_family` | Which fort family tab (`0` to `6`) a new fort appears under. See the table below. |
| `copy_scene_from` | Copies the background walls, flag, and positioning from a vanilla fort (like `"player#raptor_d"`, `"player#spire_d"`, or `"fort_setup#s12"`). |
| `auto_silhouette` | Set to `true` to automatically draw solid concrete blocks behind all your rooms down to the ground. |
| `replace_silhouette` | Set to `true` to hide the copied vanilla fort's outer walls so only your `auto_silhouette` and/or custom `silhouette` pieces show up. |
| `silhouette` | Optional list of custom wall/roof/prop pieces to build your own fortress shape (explained below). |
| `hp`, `soldiers`, `ammo`, `power` | Base fort stats. |
| `grid` | The room grid (rows of `.`, `U`, `W`, `Y`, `S`). |
| `origin_x`, `origin_y` | Optional manual shift for where the fort sits on screen. Usually you can leave these out and let the loader line it up for you. |
| `rooms` | Pre-built rooms: `{ "x": 0, "y": 0, "room": "room#cannon", "level": 0 }`. Note: `x` and `y` count from `0` at the top-left of your grid, and `level` also starts at `0` (`0` = Lvl 1, `1` = Lvl 2, `2` = Lvl 3). |
| `turret_mounts` | Up to **8** active defense turret spots: `[{ "x": 48, "y": -8 }]`. Use `[]` to remove all default turret spots from the copied fort, or leave this line out to keep them. |
| `installed_turrets` | Pre-built turrets on those mounts: `[{ "slot": 0, "tower": "tower#flak" }]`. Valid types: `tower#flak`, `tower#laser`, `tower#turret`. |
| `perks` | Up to 4 perk IDs, like `["perk#autoloaders", "perk#superconcrete"]`. |

### Fort families (`parent_family`)

REDCON has 7 built-in fort families in the campaign. If you put a number outside `0` to `6`, it falls back to `0`.

| Number | Fort Family |
| :---: | :--- |
| `0` | Fort Raptor *(unlocked from Mission 1, safest choice)* |
| `1` | Fort Sycamore |
| `2` | The Spire |
| `3` | Fortress Scarabeus |
| `4` | Falcon Fortress |
| `5` | Fortress Resolution |
| `6` | Fortress Rubicon |

## Placing turrets (`turret_mounts`)

Each cell in your room grid is **96 pixels wide by 96 pixels tall**.

- `(0, 0)` is the **top-left corner** of the very first cell in your grid.
- Going right increases `x`.
- Going down increases `y`. Going **up above the roof** uses negative `y`.

The `(x, y)` you put in `turret_mounts` is where the bottom of the turret sits:
- `{ "x": 48, "y": -6 }` puts a turret right on the roof above the middle of column 1 (since half of 96 is 48).
- `{ "x": 480, "y": 144 }` puts a turret on the right outer wall of a 5-column fort (`5 * 96 = 480`), halfway down the second row (`1.5 * 96 = 144`).

## Custom fort shapes (`silhouette`)

If you just want your fort to look decent without doing any pixel math, set `"copy_scene_from"` to a similar-sized vanilla fort and turn on `"auto_silhouette": true`. You can skip this whole section.

If you want to build a completely custom outer shape by hand: REDCON doesn't use single full-fortress pictures. Every fort in the game is stitched together from black cutout pieces stored in `res/sprite0.png`. You can arrange these pieces in the editor's **Walls** mode or enter their coordinates in JSON.

It uses the exact same **96x96 per grid cell** coordinate system as `turret_mounts`:
- Top-left of your grid is `(0, 0)`.
- Roofline is `y = 0` (negative `y` sits above the top row).
- Bottom of the grid is `y = number_of_rows * 96`.

### Piece format

Each piece is centered at `(x, y)`:

```json
{
  "rect": 17,
  "w": 128,
  "h": 128,
  "x": 48,
  "y": 48,
  "sx": 0.85,
  "sy": 0.85,
  "rot": 0,
  "z": -900
}
```

- `rect`: Which piece to use from `res/sprite0.png` (see the list below).
- `w`, `h`: The piece's original pixel width and height from the table below (needed so it centers properly).
- `x`, `y`: Where to put the center of the piece.
- `sx`, `sy`: Size multiplier (`1` = normal size, `0.5` = half size). Use a negative number to flip it (`sx: -1` flips left-to-right, `sy: -1` flips upside down).
- `rot`: Clockwise rotation in degrees (`0`, `90`, `-90`, `180`, or any angle). Optional, defaults to `0`.
- `z`: Layer order. Smaller numbers draw behind bigger numbers (for example, `-1000` for back walls, `-800` for roof cranes and antennas).

Tip: A `128x128` concrete block (`rect` 16, 17, 18, or 65) with `sx: 0.844, sy: 0.844` scales down to `108x108` pixels, which wraps a `96x96` room slot with a neat 6-pixel concrete border.

### Useful piece IDs (`res/sprite0.png`)

| `rect` | Piece | `w` × `h` | Good for |
| :---: | :--- | :---: | :--- |
| `16` | Solid concrete square | `128` × `128` | Main walls and foundation fill |
| `17` | Slanted concrete block | `128` × `128` | Sloped roofs and angled corners (flip with `sx: -1` or rotate) |
| `18` | Rounded concrete block | `128` × `127` | Rounded bunker corners |
| `65` | Stepped concrete bunker | `128` × `128` | Heavy bunker walls |
| `64` | Concrete corner block | `120` × `122` | Corner caps |
| `127` | Heavy platform deck | `194` × `52` | Overhanging turret deck |
| `79` | Battlement ledge | `250` × `23` | Roof crenellations / parapet |
| `96` | Steel bridge span | `261` × `26` | Horizontal roof truss |
| `125` | Steel girder beam | `250` × `27` | Heavy horizontal support beam |
| `10` | Truss bridge | `169` × `34` | Medium truss span |
| `53` | Arch girder | `200` × `28` | Arched support under decks |
| `126` | Tall vertical truss | `45` × `342` | Side scaffolding / elevator shaft |
| `151` | Steel tower truss | `118` × `115` | Compact tower leg / pylon |
| `145` | Angled support strut | `84` × `75` | Diagonal under-deck brace |
| `150` | Support bracket | `101` × `60` | Wall bracket for side turrets |
| `6` | Industrial crane | `126` × `122` | Rooftop detail |
| `152` | Radio tower | `66` × `165` | Comms tower on roof |
| `92` | Tall antenna spire | `39` × `235` | Tall spire |
| `147` | Roof canopy | `124` × `73` | Rooftop shed / shelter |
| `19` | Camo netting (triangle) | `114` × `48` | Draped rooftop camo net |
| `148` | Camo netting (banner) | `94` × `77` | Hanging camo netting |
| `78` | Hanging chain | `174` × `47` | Suspended chain / cable |
| `57` | Cable curve | `76` × `241` | Guy wire / power cable |
| `100` | Jagged mountain hill | `303` × `187` | Base terrain hill |
| `101` | Rocky ridge | `300` × `169` | Base rocky cliff |
| `102` | Boulder | `148` × `148` | Ground boulder |
| `51` | Bush / foliage | `211` × `124` | Overgrown roof/ground bushes |
| `113` | Dead tree | `154` × `159` | Wasteland tree beside fort |

## IDs

For the full list of room IDs (`room#*`), perk IDs (`perk#*`) and turret IDs (`tower#*`), check [pc-v2.2.0/redcon_gids.h](pc-v2.2.0/redcon_gids.h) or [pc-v1.3.0/redcon_gids.h](pc-v1.3.0/redcon_gids.h). Always use string IDs (e.g. `"room#omega"`, `"tower#flak"`) so your mods stay compatible across all REDCON versions.

## Limits & troubleshooting

- **Max 64 grid cells:** `width * height` must be 64 or less.
- **Max 8 turret mounts:** Up to 8 active defense turret spots per fort.
- **Shrinking a fort on an existing save:** The loader automatically strips out-of-bounds rooms/turrets and skips orphaned mod fort variants when loading saves.
- **Mod didn't load / game didn't change:** Check `mods/modloader.log`. Most of the time it's a missing comma or extra comma in a `.json` file, or `"enabled"` is set to `false` in `mod.json`.

## Building from source

Only needed if you want to compile yourself.

### PC v2.2.0 (`d3d11.dll`, 64-bit)
Requires 64-bit MinGW-w64 (MSYS2 UCRT64: `pacman -S mingw-w64-ucrt-x86_64-gcc`):

```bat
cd pc-v2.2.0
build.bat
```

This builds `d3d11.dll` in the repo root.

### PC v1.3.0 (`CrashRpt1402.dll`, 32-bit)
Requires 32-bit MinGW-w64 (MSYS2 MINGW32: `pacman -S mingw-w64-i686-gcc`):

```bat
cd pc-v1.3.0
build.bat
```

This builds `CrashRpt1402.dll` in the repo root (32-bit, statically linked, only imports `KERNEL32.dll` and `msvcrt.dll`).

## License

MIT License. See [LICENSE](LICENSE).
