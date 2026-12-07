#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "json_min.h"
#include "redcon_engine.h"
#include "redcon_gids.h"

namespace {

// Lightweight Win32 SRWLOCK RAII guard (zero pthread/CRT static init overhead)
struct SrwGuard {
    SRWLOCK* lock;
    explicit SrwGuard(SRWLOCK* l) : lock(l) { AcquireSRWLockExclusive(lock); }
    ~SrwGuard() { ReleaseSRWLockExclusive(lock); }
};

// ---------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------
SRWLOCK g_log_lock = SRWLOCK_INIT;
std::ofstream g_log_file;

void log_open(const std::string& path) {
    SrwGuard lk(&g_log_lock);
    g_log_file.open(path, std::ios::out | std::ios::trunc);
}

void log_line(const std::string& msg) {
    SrwGuard lk(&g_log_lock);
    if (g_log_file.is_open()) {
        g_log_file << "[RedconModLoader] " << msg << "\n";
        g_log_file.flush();
    }
}

// ---------------------------------------------------------------------------
// Data Model for Custom Fort Overrides & New Player Forts
// ---------------------------------------------------------------------------
struct RoomOverride {
    int8_t   x = 0;
    int8_t   y = 0;
    uint16_t room_gid = 0;
    int16_t  level = 0;
    int16_t  flags = 0;
    int16_t  extra = 0;
};

struct TowerOverride {
    int16_t  slot = 0;
    uint16_t tower_gid = 0;
};

struct TurretMount {
    int16_t x = 0;
    int16_t y = 0;
};

struct SilhouettePiece {
    int16_t  rect = 16;
    int16_t  w = 128;
    int16_t  h = 128;
    float    x = 0.0f;
    float    y = 0.0f;
    float    sx = 1.0f;
    float    sy = 1.0f;
    float    rot = 0.0f; // degrees clockwise
    int32_t  z = -500;
    uint32_t color = 0xFFFFFFFFu; // 0xFFRRGGBB multiply tint (0xFFFFFFFF = no tint)
};

uint32_t parse_hex_color(const json::Value& v, uint32_t fallback = 0xFFFFFFFFu) {
    if (v.is_number()) {
        return 0xFF000000u | (static_cast<uint32_t>(v.as_int()) & 0xFFFFFFu);
    }
    if (v.is_string()) {
        std::string s = v.as_string();
        if (!s.empty() && s[0] == '#') s = s.substr(1);
        else if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s = s.substr(2);
        if (s.size() == 6) {
            char* end = nullptr;
            unsigned long val = std::strtoul(s.c_str(), &end, 16);
            if (end && *end == '\0') return 0xFF000000u | (static_cast<uint32_t>(val) & 0xFFFFFFu);
        }
    }
    return fallback;
}

int16_t default_family_icon(int32_t family) {
    // Base teal icon ID in figure0 for each of the 7 fort families (0..6) in v2.2.0 (-3 vs v1.3.0):
    // +0=Teal, +1=Orange, +2=Blue, +3=Purple
    static const int16_t kBase[7] = {45, 65, 61, 57, 41, 49, 53};
    if (family >= 0 && family < 7) return kBase[family];
    return 45; // Raptor Teal
}

struct FortOverride {
    std::string mod_name;
    std::string target_id;

    // If true, creates a brand-new selectable player fort in the Fortress Shop
    bool new_player_fort = false;
    int32_t parent_family = -1; // -1 = new standalone fort family; 0..6 = add variant to existing family (0=Raptor..6=Rubicon)
    int16_t price = 0;
    bool has_icon = false;
    int16_t icon_id = 48; // figure0.png emblem ID (e.g. 44..71)
    std::string description = "Custom Modded Layout";
    uint16_t assigned_gid = 0;

    // Optional: borrow visual Class 0x55 scene (walls/silhouette/flag) from any vanilla fort
    bool has_copy_scene_from = false;
    std::string copy_scene_from;

    // Optional: custom kitbash silhouette pieces from res/sprite0.png
    bool auto_silhouette = false;
    bool replace_silhouette = false;
    std::vector<SilhouettePiece> silhouette_pieces;

    bool has_name = false;
    std::string name;

    bool has_hp = false;
    int16_t max_hp = 0;

    bool has_soldiers = false;
    int16_t soldiers = 0;

    bool has_ammo = false;
    int16_t ammo = 0;

    bool has_power = false;
    int16_t power = 0;

    bool has_grid = false;
    int32_t grid_w = 0;
    int32_t grid_h = 0;
    std::vector<uint8_t> grid_cells;

    bool has_origin_x = false;
    int32_t origin_x = 0;
    bool has_origin_y = false;
    int32_t origin_y = 0;

    bool has_turret_mounts = false;
    std::vector<TurretMount> turret_mounts;

    bool has_rooms = false;
    std::vector<RoomOverride> rooms;

    bool has_towers = false;
    std::vector<TowerOverride> towers;

    bool has_perks = false;
    uint16_t perks[4] = {0, 0, 0, 0};
};

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------
redcon::EngineAPI g_engine;
std::unordered_map<std::string, FortOverride> g_fort_overrides;
std::vector<std::string> g_new_player_fort_ids; // keys into g_fort_overrides
std::unordered_set<void*> g_patched_setups;
bool g_new_forts_materialized = false;
SRWLOCK g_hook_lock = SRWLOCK_INIT;

uint8_t* g_trampoline_compile          = nullptr;
uint8_t* g_trampoline_shop             = nullptr;
uint8_t* g_trampoline_load             = nullptr;
uint8_t* g_trampoline_save             = nullptr;
uint8_t* g_trampoline_fort_ctor        = nullptr;
uint8_t* g_trampoline_fort_helper_ctor = nullptr;
std::unordered_map<uint64_t, int16_t> g_custom_sprite_def_cache;

// ---------------------------------------------------------------------------
// File Helpers
// ---------------------------------------------------------------------------
std::string get_exe_dir() {
    char buf[MAX_PATH] = {};
    DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string p(buf, n);
    size_t pos = p.find_last_of("\\/");
    return (pos != std::string::npos) ? p.substr(0, pos) : ".";
}

bool read_text_file(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    if (out.size() >= 3 &&
        static_cast<unsigned char>(out[0]) == 0xEF &&
        static_cast<unsigned char>(out[1]) == 0xBB &&
        static_cast<unsigned char>(out[2]) == 0xBF) {
        out.erase(0, 3);
    }
    return true;
}

std::vector<std::string> list_entries(const std::string& pattern, bool dirs_only) {
    std::vector<std::string> result;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return result;
    do {
        std::string name = fd.cFileName;
        if (name == "." || name == "..") continue;
        bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (dirs_only == is_dir) result.push_back(name);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(result.begin(), result.end());
    return result;
}

uint16_t parse_gid_field(const json::Value& v) {
    if (v.is_number()) return static_cast<uint16_t>(v.as_int());
    if (v.is_string()) {
        uint16_t g = redcon::resolve_gid(v.as_string());
        if (g != 0) return g;
        const std::string& s = v.as_string();
        if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            return static_cast<uint16_t>(std::strtoul(s.c_str(), nullptr, 16));
        }
    }
    return 0;
}

uint8_t char_to_cell_type(char c) {
    switch (c) {
        case 'U': case 'u': case '1': return 1; // Utility / Indoor (Green)
        case 'W': case 'w': case '2': return 2; // Weapon (Red)
        case 'Y': case 'y': case '3': return 3; // Universal / Any (Yellow)
        case 'S': case 's': case '4': return 4; // Special / Heavy (Blue)
        default: return 0;                      // Empty ('.', ' ', '0')
    }
}

// ---------------------------------------------------------------------------
// JSON Mod Parsing
// ---------------------------------------------------------------------------
bool load_fort_file(const std::string& mod_name, const std::string& filepath) {
    std::string raw;
    if (!read_text_file(filepath, raw)) {
        log_line("  [WARN] Could not read " + filepath);
        return false;
    }
    json::Value root;
    std::string err;
    if (!json::parse(raw, root, err) || !root.is_object()) {
        log_line("  [ERROR] JSON parse failed in " + filepath + ": " + err);
        return false;
    }

    FortOverride ov;
    ov.mod_name = mod_name;
    ov.new_player_fort = root.has("new_player_fort") && root.get("new_player_fort").as_bool(false);

    ov.target_id = root.has("target") ? root.get("target").as_string() : root.get("id").as_string();
    if (ov.target_id.empty()) {
        log_line("  [ERROR] Missing \"target\" or \"id\" field in " + filepath);
        return false;
    }

    if (root.has("parent_family") && root.get("parent_family").is_number()) {
        ov.parent_family = root.get("parent_family").as_int(-1);
    }
    if (root.has("price") && root.get("price").is_number()) {
        ov.price = static_cast<int16_t>(root.get("price").as_int(0));
    }
    if (root.has("icon") && root.get("icon").is_number()) {
        ov.has_icon = true;
        int32_t raw_icon = root.get("icon").as_int(48);
        // Fort emblem IDs (44..71 in v1.3.0 docs/editor) shifted by -3 in v2.2.0 (41..68)
        if (raw_icon >= 44 && raw_icon <= 71) raw_icon -= 3;
        ov.icon_id = static_cast<int16_t>(raw_icon);
    }
    if (root.has("description") && root.get("description").is_string()) {
        ov.description = root.get("description").as_string();
    }
    if (root.has("copy_scene_from") && root.get("copy_scene_from").is_string()) {
        ov.has_copy_scene_from = true;
        ov.copy_scene_from = root.get("copy_scene_from").as_string();
    } else if (root.has("swap_with") && root.get("swap_with").is_string()) {
        ov.has_copy_scene_from = true;
        ov.copy_scene_from = root.get("swap_with").as_string();
    }
    if (root.has("auto_silhouette") && root.get("auto_silhouette").is_bool()) {
        ov.auto_silhouette = root.get("auto_silhouette").as_bool(false);
    }
    if (root.has("replace_silhouette") && root.get("replace_silhouette").is_bool()) {
        ov.replace_silhouette = root.get("replace_silhouette").as_bool(false);
    }
    if (root.has("silhouette") && root.get("silhouette").is_array()) {
        for (const auto& sp : root.get("silhouette").aval) {
            if (!sp.is_object()) continue;
            SilhouettePiece p;
            p.rect = static_cast<int16_t>(sp.get("rect").as_int(16));
            p.w    = static_cast<int16_t>(sp.get("w").as_int(128));
            p.h    = static_cast<int16_t>(sp.get("h").as_int(128));
            p.x    = static_cast<float>(sp.get("x").is_number() ? sp.get("x").nval : 0.0);
            p.y    = static_cast<float>(sp.get("y").is_number() ? sp.get("y").nval : 0.0);
            p.sx   = static_cast<float>(sp.get("sx").is_number() ? sp.get("sx").nval : 1.0);
            p.sy   = static_cast<float>(sp.get("sy").is_number() ? sp.get("sy").nval : 1.0);
            p.rot  = static_cast<float>(sp.get("rot").is_number() ? sp.get("rot").nval : 0.0);
            p.z    = sp.get("z").as_int(-500);
            p.color = sp.has("color") ? parse_hex_color(sp.get("color"), 0xFFFFFFFFu) : 0xFFFFFFFFu;
            ov.silhouette_pieces.push_back(p);
        }
    }

    if (root.has("name") && root.get("name").is_string()) {
        ov.has_name = true;
        ov.name = root.get("name").as_string();
    }
    if (root.has("hp") && root.get("hp").is_number()) {
        ov.has_hp = true;
        ov.max_hp = static_cast<int16_t>(root.get("hp").as_int());
    }
    if (root.has("soldiers") && root.get("soldiers").is_number()) {
        ov.has_soldiers = true;
        ov.soldiers = static_cast<int16_t>(root.get("soldiers").as_int());
    }
    if (root.has("ammo") && root.get("ammo").is_number()) {
        ov.has_ammo = true;
        ov.ammo = static_cast<int16_t>(root.get("ammo").as_int());
    }
    if (root.has("power") && root.get("power").is_number()) {
        ov.has_power = true;
        ov.power = static_cast<int16_t>(root.get("power").as_int());
    }
    if (root.has("origin_x") && root.get("origin_x").is_number()) {
        ov.has_origin_x = true;
        ov.origin_x = root.get("origin_x").as_int();
    }
    if (root.has("origin_y") && root.get("origin_y").is_number()) {
        ov.has_origin_y = true;
        ov.origin_y = root.get("origin_y").as_int();
    }

    if (root.has("grid") && root.get("grid").is_array()) {
        const auto& rows = root.get("grid").aval;
        if (!rows.empty()) {
            int32_t h = static_cast<int32_t>(rows.size());
            int32_t w = 0;
            for (const auto& r : rows) {
                if (r.is_string()) {
                    w = std::max(w, static_cast<int32_t>(r.sval.size()));
                }
            }
            if (w > 0 && h > 0) {
                if (w * h > 64) {
                    log_line("  [ERROR] Grid " + std::to_string(w) + "x" + std::to_string(h) +
                             " (" + std::to_string(w * h) + " cells) exceeds expanded 64-cell cap in " + filepath);
                    return false;
                }
                ov.has_grid = true;
                ov.grid_w = w;
                ov.grid_h = h;
                ov.grid_cells.assign(static_cast<size_t>(w * h), 0);
                for (int32_t y = 0; y < h; ++y) {
                    const std::string& row_str = rows[y].sval;
                    for (int32_t x = 0; x < static_cast<int32_t>(row_str.size()); ++x) {
                        ov.grid_cells[static_cast<size_t>(y * w + x)] = char_to_cell_type(row_str[x]);
                    }
                }
            }
        }
    }

    if (root.has("turret_mounts") && root.get("turret_mounts").is_array()) {
        ov.has_turret_mounts = true;
        for (const auto& tm : root.get("turret_mounts").aval) {
            if (!tm.is_object()) continue;
            TurretMount m;
            m.x = static_cast<int16_t>(tm.get("x").as_int());
            m.y = static_cast<int16_t>(tm.get("y").as_int());
            ov.turret_mounts.push_back(m);
        }
        if (ov.turret_mounts.size() > 8) {
            log_line("  [WARN] Clamping turret_mounts to engine cap of 8 in " + filepath);
            ov.turret_mounts.resize(8);
        }
    }

    if (root.has("rooms") && root.get("rooms").is_array()) {
        ov.has_rooms = true;
        for (const auto& rm : root.get("rooms").aval) {
            if (!rm.is_object()) continue;
            uint16_t gid = parse_gid_field(rm.get("room"));
            if (gid == 0) {
                log_line("  [WARN] Unknown room ID \"" + rm.get("room").as_string() + "\" in " + filepath);
                continue;
            }
            RoomOverride ro;
            ro.x = static_cast<int8_t>(rm.get("x").as_int());
            ro.y = static_cast<int8_t>(rm.get("y").as_int());
            ro.room_gid = gid;
            ro.level = static_cast<int16_t>(rm.get("level").as_int(0));
            ro.flags = static_cast<int16_t>(rm.get("flags").as_int(0));
            ro.extra = static_cast<int16_t>(rm.get("extra").as_int(0));
            ov.rooms.push_back(ro);
        }
    }

    if (root.has("installed_turrets") && root.get("installed_turrets").is_array()) {
        ov.has_towers = true;
        for (const auto& tw : root.get("installed_turrets").aval) {
            if (!tw.is_object()) continue;
            uint16_t gid = parse_gid_field(tw.get("tower"));
            if (gid == 0) {
                log_line("  [WARN] Unknown tower ID \"" + tw.get("tower").as_string() + "\" in " + filepath);
                continue;
            }
            TowerOverride to;
            to.slot = static_cast<int16_t>(tw.get("slot").as_int(0));
            to.tower_gid = gid;
            ov.towers.push_back(to);
        }
    }

    if (root.has("perks") && root.get("perks").is_array()) {
        ov.has_perks = true;
        int idx = 0;
        for (const auto& pk : root.get("perks").aval) {
            if (idx >= 4) break;
            uint16_t gid = parse_gid_field(pk);
            if (gid == 0 && pk.is_string() && !pk.as_string().empty()) {
                log_line("  [WARN] Unknown perk ID \"" + pk.as_string() + "\" in " + filepath);
            }
            ov.perks[idx++] = gid;
        }
    }

    std::string key = ov.target_id;
    bool is_new = ov.new_player_fort;
    g_fort_overrides[key] = std::move(ov);
    if (is_new) {
        if (std::find(g_new_player_fort_ids.begin(), g_new_player_fort_ids.end(), key) == g_new_player_fort_ids.end()) {
            g_new_player_fort_ids.push_back(key);
        }
        log_line("  Registered NEW player fort \"" + key + "\" from " + filepath);
    } else {
        log_line("  Loaded fort override for \"" + key + "\" from " + filepath);
    }
    return true;
}

void scan_mods_directory(const std::string& exe_dir) {
    std::string mods_dir = exe_dir + "\\mods";
    CreateDirectoryA(mods_dir.c_str(), nullptr);
    log_open(mods_dir + "\\modloader.log");
    log_line("REDCON Community ModLoader v2.2.0-x64 initialized.");
    log_line("Game dir: " + exe_dir);

    auto mod_folders = list_entries(mods_dir + "\\*", true);
    log_line("Discovered " + std::to_string(mod_folders.size()) + " folder(s) in mods/");

    for (const auto& folder : mod_folders) {
        std::string mod_path = mods_dir + "\\" + folder;
        std::string manifest_path = mod_path + "\\mod.json";
        std::string raw;
        if (!read_text_file(manifest_path, raw)) continue;

        json::Value manifest;
        std::string err;
        if (!json::parse(raw, manifest, err) || !manifest.is_object()) {
            log_line("[ERROR] Failed to parse " + manifest_path + ": " + err);
            continue;
        }

        std::string mod_name = manifest.has("name") ? manifest.get("name").as_string(folder) : folder;
        std::string version  = manifest.has("version") ? manifest.get("version").as_string("1.0") : "1.0";
        bool enabled = manifest.has("enabled") ? manifest.get("enabled").as_bool(true) : true;

        if (!enabled) {
            log_line("Skipping disabled mod: " + mod_name + " (v" + version + ")");
            continue;
        }

        log_line("Loading mod: " + mod_name + " (v" + version + ")");
        std::string forts_dir = mod_path + "\\forts";
        auto fort_files = list_entries(forts_dir + "\\*.json", false);
        for (const auto& ff : fort_files) {
            load_fort_file(mod_name, forts_dir + "\\" + ff);
        }
    }

    log_line("Total active fort overrides: " + std::to_string(g_fort_overrides.size()) +
             " (new player forts: " + std::to_string(g_new_player_fort_ids.size()) + ")");
}

// Forward declarations
void apply_fort_override(redcon::FortSetup* setup, const FortOverride& ov);

// ---------------------------------------------------------------------------
// Materialize Brand-New Player Forts into GlobalObjectTable (after res/game load)
// ---------------------------------------------------------------------------
void materialize_new_player_forts_once() {
    if (g_new_forts_materialized || g_new_player_fort_ids.empty()) return;
    g_new_forts_materialized = true;

    redcon::GameArray*& tbl = g_engine.global_object_table();
    if (!tbl || !tbl->data || tbl->length < redcon::kVanillaGidCount) {
        log_line("[WARN] GlobalObjectTable not ready; skipping new player fort materialization.");
        return;
    }

    int32_t old_len = tbl->length;
    int32_t add_cnt = static_cast<int32_t>(g_new_player_fort_ids.size());
    redcon::GameArray* new_tbl = g_engine.new_ptr_array(old_len + add_cnt);
    auto** dst = static_cast<redcon::RefObj**>(new_tbl->data);
    auto** src = static_cast<redcon::RefObj**>(tbl->data);
    for (int32_t i = 0; i < old_len; ++i) {
        if (src[i]) redcon::EngineAPI::add_ref(src[i]);
        dst[i] = src[i];
    }

    redcon::FortSetup* fallback_fort = g_engine.find_fort_by_id("player#raptor_a");
    std::vector<std::pair<redcon::FortSetup*, FortOverride*>> created;

    for (int32_t i = 0; i < add_cnt; ++i) {
        const std::string& key = g_new_player_fort_ids[i];
        FortOverride& ov = g_fort_overrides[key];
        uint16_t gid = ov.assigned_gid;
        if (gid < old_len || gid >= old_len + add_cnt) continue;

        redcon::FortSetup* fs = g_engine.new_fort_setup();
        g_engine.assign_ref(fs->id, g_engine.new_string_utf8(ov.target_id));
        g_engine.assign_ref(fs->name, g_engine.new_string_utf8(ov.has_name ? ov.name : ov.target_id));

        redcon::FortSetup* donor = ov.has_copy_scene_from
            ? g_engine.find_fort_by_id(ov.copy_scene_from)
            : fallback_fort;
        if (!donor) donor = fallback_fort;
        if (donor && donor->scene) {
            g_engine.assign_ref(fs->scene, donor->scene);
            fs->max_hp = donor->max_hp;
            fs->soldiers = donor->soldiers;
            fs->ammo = donor->ammo;
            fs->power = donor->power;
            fs->default_flags = donor->default_flags;
        }

        g_engine.assign_ref(fs->rooms, g_engine.new_i16_array(0));
        g_engine.assign_ref(fs->towers, g_engine.new_i16_array(0));

        redcon::EngineAPI::add_ref(fs);
        dst[gid] = fs;
        created.push_back({fs, &ov});
        log_line("Materialized new FortSetup \"" + ov.target_id + "\" at GID " + std::to_string(gid));
    }

    g_engine.assign_ref(tbl, new_tbl);
    log_line("Expanded GlobalObjectTable from " + std::to_string(old_len) + " to " + std::to_string(old_len + add_cnt));

    // Pre-compile every new FortSetup immediately so grid_w/grid_h/grid_cells/turret_mounts
    // are 100% populated BEFORE the Layouts UI (sub_498B20 -> sub_4D5800) ever touches them!
    auto orig_compile = reinterpret_cast<redcon::FnCompileFortLayout>(g_trampoline_compile);
    for (auto& kv : created) {
        redcon::FortSetup* fs = kv.first;
        FortOverride* ov = kv.second;
        orig_compile(fs);
        g_patched_setups.insert(fs);
        apply_fort_override(fs, *ov);
    }
}

// ---------------------------------------------------------------------------
// One-time Vanilla Fort Scene Exporter for Visual Fort Editor (fort_scenes_data.js)
// ---------------------------------------------------------------------------
void dump_vanilla_fort_scenes_once() {
    std::string out_path = get_exe_dir() + "\\fort_scenes_data.js";
    {
        std::ifstream chk(out_path);
        std::string first_line;
        if (chk && std::getline(chk, first_line) && first_line.find("v2") != std::string::npos) {
            return; // already exported v2 (with full stats/grid/rooms/perks)
        }
    }

    redcon::GameArray* tbl = g_engine.global_object_table();
    if (!tbl || !tbl->data || tbl->length <= 0) return;

    auto orig_compile = reinterpret_cast<redcon::FnCompileFortLayout>(g_trampoline_compile);
    void* fort_vtbl = reinterpret_cast<void*>(g_engine.base + redcon::rva::kFortSetupVtable);
    auto** items = static_cast<redcon::RefObj**>(tbl->data);
    int32_t limit = std::min<int32_t>(tbl->length, redcon::kVanillaGidCount);

    FILE* f = std::fopen(out_path.c_str(), "wb");
    if (!f) return;

    auto write_escaped = [&](const std::string& s) {
        std::fputc('"', f);
        for (char c : s) {
            if (c == '"' || c == '\\') std::fputc('\\', f);
            else if (c == '\n' || c == '\r') continue;
            std::fputc(c, f);
        }
        std::fputc('"', f);
    };

    std::fputs("// v2 Auto-exported vanilla fort data (REDCON v2.2.0)\n", f);
    std::fputs("window.REDCON_SCENES = {\n", f);
    bool first_fort = true;
    int exported_cnt = 0;

    for (int32_t i = 0; i < limit; ++i) {
        redcon::RefObj* obj = items[i];
        if (!obj || obj->vtable != fort_vtbl) continue;
        auto* fs = static_cast<redcon::FortSetup*>(obj);
        std::string id = redcon::EngineAPI::read_string_utf8(fs->id);
        if (id.empty()) continue;

        if (fs->grid_w <= 0 && orig_compile) {
            orig_compile(fs);
        }

        if (!first_fort) std::fputs(",\n", f);
        first_fort = false;
        ++exported_cnt;

        std::string disp_name = redcon::EngineAPI::read_string_utf8(fs->name);
        std::fprintf(f, "  \"%s\": {\"name\":", id.c_str());
        write_escaped(disp_name);
        std::fprintf(f, ",\"hp\":%d,\"soldiers\":%d,\"ammo\":%d,\"power\":%d,\"ox\":%d,\"oy\":%d,\"gw\":%d,\"gh\":%d,\"grid\":[",
                     static_cast<int>(fs->max_hp), static_cast<int>(fs->soldiers),
                     static_cast<int>(fs->ammo), static_cast<int>(fs->power),
                     fs->origin_x, fs->origin_y, fs->grid_w, fs->grid_h);

        if (fs->grid_cells && fs->grid_cells->data && fs->grid_w > 0 && fs->grid_h > 0) {
            const auto* cells = static_cast<const uint8_t*>(fs->grid_cells->data);
            for (int32_t y = 0; y < fs->grid_h; ++y) {
                if (y > 0) std::fputc(',', f);
                std::fputc('"', f);
                for (int32_t x = 0; x < fs->grid_w; ++x) {
                    uint8_t v = cells[y * fs->grid_w + x];
                    char ch = '.';
                    if (v == 1) ch = 'U';
                    else if (v == 2) ch = 'W';
                    else if (v == 3) ch = 'Y';
                    else if (v == 4) ch = 'S';
                    std::fputc(ch, f);
                }
                std::fputc('"', f);
            }
        }

        std::fputs("],\"rooms\":[", f);
        if (fs->rooms && fs->rooms->data && fs->room_count > 0) {
            const auto* rd = static_cast<const int16_t*>(fs->rooms->data);
            bool first_rm = true;
            for (int32_t r = 0; r < fs->room_count; ++r) {
                uint16_t pxy = static_cast<uint16_t>(rd[5 * r + 0]);
                int rx = static_cast<int8_t>(pxy & 0xFFu);
                int ry = static_cast<int8_t>((pxy >> 8) & 0xFFu);
                int rlvl = static_cast<int>(rd[5 * r + 1]);
                uint16_t rgid = static_cast<uint16_t>(rd[5 * r + 2]);
                std::string rname = redcon::resolve_gid_name(rgid);
                if (rname.empty()) continue;
                if (!first_rm) std::fputc(',', f);
                first_rm = false;
                std::fprintf(f, "[%d,%d,\"%s\",%d]", rx, ry, rname.c_str(), rlvl);
            }
        }

        std::fputs("],\"towers\":[", f);
        if (fs->towers && fs->towers->data && fs->tower_count > 0) {
            const auto* td = static_cast<const int16_t*>(fs->towers->data);
            bool first_tw = true;
            for (int32_t t = 0; t < fs->tower_count; ++t) {
                int slot = static_cast<int>(td[2 * t + 0]);
                uint16_t tgid = static_cast<uint16_t>(td[2 * t + 1]);
                std::string tname = redcon::resolve_gid_name(tgid);
                if (tname.empty()) continue;
                if (!first_tw) std::fputc(',', f);
                first_tw = false;
                std::fprintf(f, "[%d,\"%s\"]", slot, tname.c_str());
            }
        }

        std::fputs("],\"perks\":[", f);
        if (fs->perks && fs->perks->data && fs->perks->length > 0) {
            const auto* pk = static_cast<const int16_t*>(fs->perks->data);
            bool first_pk = true;
            for (int32_t p = 0; p < fs->perks->length && p < 4; ++p) {
                uint16_t pgid = static_cast<uint16_t>(pk[p]);
                if (pgid == 0) continue;
                std::string pname = redcon::resolve_gid_name(pgid);
                if (pname.empty()) continue;
                if (!first_pk) std::fputc(',', f);
                first_pk = false;
                std::fprintf(f, "\"%s\"", pname.c_str());
            }
        }

        std::fputs("],\"turrets\":[", f);
        if (fs->turret_mounts && fs->turret_mounts->data && fs->turret_mounts->length > 0) {
            auto* tm = static_cast<const uint32_t*>(fs->turret_mounts->data);
            for (int32_t t = 0; t < fs->turret_mounts->length; ++t) {
                int16_t raw_x = static_cast<int16_t>(tm[t] & 0xFFFFu);
                int16_t raw_y = static_cast<int16_t>((tm[t] >> 16) & 0xFFFFu);
                int32_t gx = static_cast<int32_t>(raw_x) - fs->origin_x;
                int32_t gy = static_cast<int32_t>(raw_y) - fs->origin_y - 96;
                if (t > 0) std::fputc(',', f);
                std::fprintf(f, "[%d,%d]", gx, gy);
            }
        }

        std::fputs("],\"sprites\":[]}", f);
    }

    std::fputs("\n};\n", f);
    std::fclose(f);
    log_line("Exported " + std::to_string(exported_cnt) + " vanilla fort scenes to fort_scenes_data.js");
}

// ---------------------------------------------------------------------------
// Hook 0: loadGameData (sub_140094EF0) -> Expand GlobalObjectTable right after res/game loads
// ---------------------------------------------------------------------------
int64_t hook_load_game_data() {
    auto orig = reinterpret_cast<redcon::FnLoadGameData>(g_trampoline_load);
    int64_t ret = orig();
    SrwGuard lk(&g_hook_lock);
    log_line("GameData::load completed (GlobalObjectTable len=" +
             std::to_string(g_engine.global_object_table() ? g_engine.global_object_table()->length : 0) + ")");
    dump_vanilla_fort_scenes_once();
    materialize_new_player_forts_once();
    return ret;
}

// ---------------------------------------------------------------------------
// Hook 1: ShopCatalog::load (sub_140192CF0) -> Register New Player Forts in Shop
// ---------------------------------------------------------------------------
int32_t find_free_shop_id(redcon::ShopCatalog* catalog, int32_t start_from) {
    if (!catalog || !catalog->by_shop_id || !catalog->by_shop_id->data) return -1;
    auto** arr = static_cast<redcon::RefObj**>(catalog->by_shop_id->data);
    int32_t len = catalog->by_shop_id->length;
    for (int32_t id = start_from; id < len; ++id) {
        if (arr[id] == nullptr) return id;
    }
    return -1;
}

int64_t hook_shop_catalog_load(redcon::ShopCatalog* self, void* stream) {
    auto orig = reinterpret_cast<redcon::FnShopCatalogLoad>(g_trampoline_shop);
    int64_t ret = orig(self, stream);

    if (!self || g_new_player_fort_ids.empty()) return ret;
    if (!self->fort_families || !self->flat_items || !self->by_shop_id) return ret;

    SrwGuard lk(&g_hook_lock);
    uint16_t next_gid = static_cast<uint16_t>(redcon::kVanillaGidCount);
    int32_t next_shop_search = 350;

    for (const std::string& key : g_new_player_fort_ids) {
        FortOverride& ov = g_fort_overrides[key];
        int32_t shop_id = find_free_shop_id(self, next_shop_search);
        if (shop_id < 0) {
            log_line("[ERROR] No free shop_id slots in ShopCatalog for \"" + key + "\"");
            continue;
        }
        next_shop_search = shop_id + 1;
        ov.assigned_gid = next_gid++;

        redcon::FortShopEntry* entry = g_engine.new_fort_shop_entry();
        entry->shop_id = shop_id;
        entry->price = ov.price;
        entry->fort_setup_gid = static_cast<int16_t>(ov.assigned_gid);
        entry->base_fort_gid = ov.assigned_gid;
        g_engine.assign_ref(entry->description, g_engine.new_string_utf8(ov.description));

        // Add to flat_items (this[9]) so the Layouts UI resolves this entry directly
        int32_t flat_idx = self->flat_items->length;
        entry->flat_index = flat_idx;
        redcon::GameArray* new_flat = g_engine.append_ptr_array(self->flat_items, entry);
        g_engine.assign_ref(self->flat_items, new_flat);

        // Register in by_shop_id (this[10], 410 slots)
        auto** by_id = static_cast<redcon::RefObj**>(self->by_shop_id->data);
        redcon::EngineAPI::add_ref(entry);
        by_id[shop_id] = entry;

        // Attach as a new variant inside parent_family (0..6).
        // NOTE: REDCON hardcodes 7 fort families (0..6) in unlock & UI tables; family >= 7 is never
        // unlocked and overflows fixed 7-entry UI arrays, so clamp out-of-range values to family 0 (Raptor).
        int32_t fam_cnt = self->fort_families->length;
        auto** fams = static_cast<redcon::FortShopEntry**>(self->fort_families->data);
        int32_t target_fam = ov.parent_family;
        if (target_fam < 0 || target_fam >= fam_cnt) {
            log_line("  [INFO] Clamping parent_family=" + std::to_string(ov.parent_family) +
                     " to family 0 (Fort Raptor) for \"" + key + "\"");
            target_fam = 0;
        }
        redcon::FortShopEntry* head = fams[target_fam];
        redcon::FortShopEntry* tail = head;
        int16_t vidx = 1;
        while (tail->next_variant) {
            tail = tail->next_variant;
            ++vidx;
        }
        entry->family_index = static_cast<int16_t>(target_fam);
        entry->variant_index = vidx;
        entry->base_fort_gid = static_cast<uint16_t>(ov.assigned_gid) | (static_cast<int32_t>(vidx) << 16);
        g_engine.assign_ref(entry->head_entry, head);
        g_engine.assign_ref(tail->next_variant, entry);
        head->variant_count = vidx + 1;

        log_line("Added new player fort variant \"" + key + "\" to family " +
                 std::to_string(target_fam) + " (variant=" + std::to_string(vidx) +
                 ", gid=" + std::to_string(ov.assigned_gid) + ", shop_id=" + std::to_string(shop_id) + ")");
    }

    return ret;
}

// ---------------------------------------------------------------------------
// Custom & Auto-Generated Silhouette (v2.2.0 Class 0x5C + compact SceneNode)
// ---------------------------------------------------------------------------
void build_custom_silhouette(redcon::FortSetup* setup, const FortOverride& ov) {
    if (!setup || !setup->scene) return;
    if (!ov.auto_silhouette && !ov.replace_silhouette && ov.silhouette_pieces.empty()) return;

    auto* donor_scene = static_cast<redcon::Scene*>(setup->scene);
    if (!donor_scene->children || !donor_scene->children->data || donor_scene->children->length <= 0) return;

    // Find ANY type==87 ('W') visual sprite in donor_scene to borrow its Layer* and SpriteDef vtable
    redcon::SceneItem* sample_item = nullptr;
    auto** src_items = static_cast<redcon::SceneItem**>(donor_scene->children->data);
    int32_t src_cnt = donor_scene->children->length;
    for (int32_t i = 0; i < src_cnt; ++i) {
        redcon::SceneItem* it = src_items[i];
        if (it && it->type == redcon::kSceneItemTypeVisual && it->node && it->layer) {
            sample_item = it;
            break;
        }
    }
    if (!sample_item) {
        log_line("  [WARN] silhouette: no visual sprite item found in donor scene.");
        return;
    }

    // Build combined list of new silhouette pieces (auto concrete blocks + user kitbash pieces)
    std::vector<SilhouettePiece> pieces;
    if (ov.auto_silhouette && setup->grid_cells && setup->grid_cells->data && setup->grid_w > 0 && setup->grid_h > 0) {
        const uint8_t* cells = static_cast<const uint8_t*>(setup->grid_cells->data);
        for (int32_t x = 0; x < setup->grid_w; ++x) {
            int32_t top_y = -1;
            for (int32_t y = 0; y < setup->grid_h; ++y) {
                if (cells[y * setup->grid_w + x] != 0) {
                    top_y = y;
                    break;
                }
            }
            if (top_y < 0) continue;
            // Use exact sprite0.png rect_id=16 (128x128 solid rough concrete square) scaled to 108x108
            for (int32_t y = top_y; y <= setup->grid_h; ++y) {
                SilhouettePiece p;
                p.rect = 16;
                p.x = static_cast<float>(x * 96 + 48);
                p.y = static_cast<float>(y * 96 + 48);
                p.sx = 108.0f / 128.0f;
                p.sy = 108.0f / 128.0f;
                pieces.push_back(p);
            }
        }
    }
    for (const auto& up : ov.silhouette_pieces) {
        pieces.push_back(up);
    }

    // Collect kept items from donor scene (if replace_silhouette is true, skip donor type==87 visuals)
    std::vector<redcon::SceneItem*> kept;
    kept.reserve(static_cast<size_t>(src_cnt));
    for (int32_t i = 0; i < src_cnt; ++i) {
        redcon::SceneItem* it = src_items[i];
        if (!it) continue;
        if (ov.replace_silhouette && it->type == redcon::kSceneItemTypeVisual) continue;
        kept.push_back(it);
    }

    // Clone donor Scene so we never mutate the vanilla fort's scene
    redcon::Scene* new_scene = g_engine.new_scene();
    new_scene->scale = donor_scene->scale;
    g_engine.assign_ref(new_scene->layers, donor_scene->layers);

    int32_t total_children = static_cast<int32_t>(kept.size() + pieces.size());
    redcon::GameArray* new_children = g_engine.new_ptr_array(total_children);
    auto** dst_items = static_cast<redcon::RefObj**>(new_children->data);
    for (size_t i = 0; i < kept.size(); ++i) {
        redcon::EngineAPI::add_ref(kept[i]);
        dst_items[i] = kept[i];
    }

    redcon::GameArray* sp_tbl = g_engine.sprite_def_table();
    const redcon::SpriteDef* donor_def = nullptr;
    if (sp_tbl && sp_tbl->data && sample_item->node->sprite_id >= 0 &&
        sample_item->node->sprite_id < sp_tbl->length) {
        donor_def = static_cast<const redcon::SpriteDef*>(
            static_cast<redcon::RefObj**>(sp_tbl->data)[sample_item->node->sprite_id]);
    }
    if (!donor_def) {
        log_line("  [WARN] silhouette: donor SpriteDef not found in kSpriteDefTable.");
        return;
    }

    for (size_t i = 0; i < pieces.size(); ++i) {
        const auto& p = pieces[i];
        uint64_t cache_key = (static_cast<uint64_t>(static_cast<uint16_t>(p.rect)) << 32) |
                             (static_cast<uint64_t>(static_cast<uint16_t>(p.w)) << 16) |
                             static_cast<uint64_t>(static_cast<uint16_t>(p.h));
        int16_t def_id = -1;
        auto cit = g_custom_sprite_def_cache.find(cache_key);
        if (cit != g_custom_sprite_def_cache.end()) {
            def_id = cit->second;
        } else {
            def_id = g_engine.append_custom_sprite_def(donor_def, p.rect, p.w, p.h);
            g_custom_sprite_def_cache[cache_key] = def_id;
        }
        if (def_id < 0) continue;

        float px = static_cast<float>(setup->origin_x) + p.x;
        float py = static_cast<float>(setup->origin_y) + p.y;

        redcon::SceneNode* sn = g_engine.new_scene_node(99);
        sn->z_order = static_cast<int16_t>(p.z);
        sn->sx = p.sx;
        sn->sy = p.sy;
        sn->alpha = 1.0f;
        sn->rot = p.rot * 3.14159265358979323846f / 180.0f;
        sn->x = px;
        sn->y = py;
        sn->color = p.color;
        sn->sprite_id = def_id;
        sn->frame_index = 0;

        redcon::SceneItem* item = g_engine.new_scene_item(redcon::kSceneItemTypeVisual, sample_item->layer, sn);
        redcon::EngineAPI::add_ref(item);
        dst_items[kept.size() + i] = item;
    }

    g_engine.assign_ref(new_scene->children, new_children);
    g_engine.assign_ref(setup->scene, static_cast<redcon::RefObj*>(new_scene));
    log_line("  Applied custom silhouette (" + std::to_string(pieces.size()) +
             " pieces, replace=" + (ov.replace_silhouette ? "true" : "false") + ").");
}

// ---------------------------------------------------------------------------
// Hook 2: FortSetup::compileLayout (sub_140179370) -> Apply Scene Swap & Custom Layout
// ---------------------------------------------------------------------------
void apply_fort_override(redcon::FortSetup* setup, const FortOverride& ov) {
    log_line("Applying mod \"" + ov.mod_name + "\" to fort \"" + ov.target_id + "\"");

    // If copy_scene_from is set on an EXISTING fort, swap its Class 0x55 visual scene
    // and re-run original compileLayout so origin/flag/default turret mounts match the donor scene!
    if (ov.has_copy_scene_from && !ov.new_player_fort) {
        redcon::FortSetup* donor = g_engine.find_fort_by_id(ov.copy_scene_from);
        if (donor && donor->scene) {
            log_line("  Copying visual scene from \"" + ov.copy_scene_from + "\"");
            g_engine.assign_ref(setup->scene, donor->scene);
            setup->grid_w = 0; // force orig compileLayout to re-compile from donor scene
            auto orig = reinterpret_cast<redcon::FnCompileFortLayout>(g_trampoline_compile);
            orig(setup);
        } else {
            log_line("  [WARN] copy_scene_from \"" + ov.copy_scene_from + "\" not found!");
        }
    }

    if (ov.has_name) {
        redcon::GameString* s = g_engine.new_string_utf8(ov.name);
        g_engine.assign_ref(setup->name, s);
    }
    if (ov.has_icon) {
        setup->field_40 = ov.icon_id;
    } else if (ov.new_player_fort) {
        setup->field_40 = default_family_icon(ov.parent_family);
    }
    if (ov.has_hp) {
        setup->max_hp = ov.max_hp;
        setup->default_flags &= ~1u;
    }
    if (ov.has_soldiers) {
        setup->soldiers = ov.soldiers;
    }
    if (ov.has_ammo) {
        setup->ammo = ov.ammo;
        setup->default_flags &= ~2u;
    }
    if (ov.has_power) {
        setup->power = ov.power;
        setup->default_flags &= ~4u;
    }

    if (ov.has_grid) {
        int32_t old_h = setup->grid_h;
        int32_t count = ov.grid_w * ov.grid_h;
        redcon::GameArray* cells = g_engine.new_byte_array(count);
        if (cells && cells->data && count > 0) {
            std::memcpy(cells->data, ov.grid_cells.data(), static_cast<size_t>(count));
        }
        g_engine.assign_ref(setup->grid_cells, cells);
        setup->grid_w = ov.grid_w;
        setup->grid_h = ov.grid_h;

        if (!ov.has_origin_y && old_h > 0 && old_h != ov.grid_h) {
            setup->origin_y -= (ov.grid_h - old_h) * 96;
        }
    }

    if (ov.has_origin_x) setup->origin_x = ov.origin_x;
    if (ov.has_origin_y) setup->origin_y = ov.origin_y;

    if (ov.has_turret_mounts) {
        int32_t n = static_cast<int32_t>(ov.turret_mounts.size());
        redcon::GameArray* arr = g_engine.new_u32_array(n);
        if (arr && arr->data && n > 0) {
            auto* dst = static_cast<uint32_t*>(arr->data);
            for (int32_t i = 0; i < n; ++i) {
                // Convert grid-relative pixels (0,0 = top-left of grid) to scene-space pixels
                // (+96 on Y aligns the turret base/pin tip with the editor's grid-relative Y)
                int32_t sx = setup->origin_x + ov.turret_mounts[i].x;
                int32_t sy = setup->origin_y + ov.turret_mounts[i].y + 96;
                uint32_t px = static_cast<uint16_t>(static_cast<int16_t>(sx));
                uint32_t py = static_cast<uint16_t>(static_cast<int16_t>(sy));
                dst[i] = px | (py << 16);
            }
        }
        g_engine.assign_ref(setup->turret_mounts, arr);
    }

    if (ov.has_rooms) {
        int32_t n = static_cast<int32_t>(ov.rooms.size());
        redcon::GameArray* arr = g_engine.new_i16_array(5 * n);
        if (arr && arr->data && n > 0) {
            auto* dst = static_cast<int16_t*>(arr->data);
            for (int32_t i = 0; i < n; ++i) {
                const auto& r = ov.rooms[i];
                uint16_t packed_xy = static_cast<uint8_t>(r.x) | (static_cast<uint16_t>(static_cast<uint8_t>(r.y)) << 8);
                dst[5 * i + 0] = static_cast<int16_t>(packed_xy);
                dst[5 * i + 1] = r.level;
                dst[5 * i + 2] = static_cast<int16_t>(r.room_gid);
                dst[5 * i + 3] = r.flags;
                dst[5 * i + 4] = r.extra;
            }
        }
        g_engine.assign_ref(setup->rooms, arr);
        setup->room_count = n;
    }

    if (ov.has_towers) {
        int32_t n = static_cast<int32_t>(ov.towers.size());
        redcon::GameArray* arr = g_engine.new_i16_array(2 * n);
        if (arr && arr->data && n > 0) {
            auto* dst = static_cast<int16_t*>(arr->data);
            for (int32_t i = 0; i < n; ++i) {
                dst[2 * i + 0] = ov.towers[i].slot;
                dst[2 * i + 1] = static_cast<int16_t>(ov.towers[i].tower_gid);
            }
        }
        g_engine.assign_ref(setup->towers, arr);
        setup->tower_count = n;
    }

    if (ov.has_perks && setup->perks && setup->perks->data && setup->perks->length >= 4) {
        auto* dst = static_cast<uint16_t*>(setup->perks->data);
        for (int i = 0; i < 4; ++i) dst[i] = ov.perks[i];
    }

    if (ov.auto_silhouette || ov.replace_silhouette || !ov.silhouette_pieces.empty()) {
        build_custom_silhouette(setup, ov);
    }

    g_engine.fn<redcon::FnRecalcFortTotals>(redcon::rva::kRecalcFortTotals)(setup);
}

void hook_compile_fort_layout(redcon::FortSetup* self) {
    auto orig = reinterpret_cast<redcon::FnCompileFortLayout>(g_trampoline_compile);
    orig(self);

    if (!self) return;

    SrwGuard lk(&g_hook_lock);

    // Safe point after res/game has 100% finished loading: materialize new FortSetup objects into GlobalObjectTable
    materialize_new_player_forts_once();

    if (g_patched_setups.count(self)) return;
    g_patched_setups.insert(self);

    std::string id = redcon::EngineAPI::read_string_utf8(self->id);
    if (id.empty()) return;

    std::string nm = redcon::EngineAPI::read_string_utf8(self->name);
    log_line("Compiled fort: \"" + id + "\" (name=\"" + nm + "\", grid=" +
             std::to_string(self->grid_w) + "x" + std::to_string(self->grid_h) +
             ", hp=" + std::to_string(self->max_hp) + ")");

    auto it = g_fort_overrides.find(id);
    if (it != g_fort_overrides.end()) {
        apply_fort_override(self, it->second);
    }
}

// ---------------------------------------------------------------------------
// Hook 3: FortShopEntry::loadSave (sub_140194240) -> Safely sync save stream
// when modded variants are deleted/moved, and strip out-of-bounds rooms/turrets!
// ---------------------------------------------------------------------------
void sanitize_loaded_fort_save(redcon::FortSetup* fs) {
    if (!fs || fs->grid_w <= 0 || fs->grid_h <= 0) return;

    if (fs->rooms && fs->rooms->data && fs->room_count > 0) {
        auto* rd = static_cast<int16_t*>(fs->rooms->data);
        const auto* cells = (fs->grid_cells && fs->grid_cells->data)
            ? static_cast<const uint8_t*>(fs->grid_cells->data) : nullptr;
        redcon::GameArray* tbl = g_engine.global_object_table();
        int32_t keep = 0;
        int32_t dropped = 0;
        for (int32_t r = 0; r < fs->room_count; ++r) {
            uint16_t pxy = static_cast<uint16_t>(rd[5 * r + 0]);
            int rx = static_cast<int8_t>(pxy & 0xFFu);
            int ry = static_cast<int8_t>((pxy >> 8) & 0xFFu);
            uint16_t rgid = static_cast<uint16_t>(rd[5 * r + 2]);
            int rw = 1, rh = 1;
            if (tbl && tbl->data && rgid < static_cast<uint32_t>(tbl->length)) {
                auto* robj = reinterpret_cast<const uint8_t*>(static_cast<redcon::RefObj**>(tbl->data)[rgid]);
                if (robj) {
                    // Verified v2.2.0 x64 RoomSpec offsets from sub_140178FC0: w=+162 (0xA2), h=+164 (0xA4)
                    int16_t w = *reinterpret_cast<const int16_t*>(robj + 162);
                    int16_t h = *reinterpret_cast<const int16_t*>(robj + 164);
                    if (w >= 1 && w <= 4) rw = w;
                    if (h >= 1 && h <= 4) rh = h;
                }
            }
            bool valid = (rx >= 0 && ry >= 0 && rx + rw <= fs->grid_w && ry + rh <= fs->grid_h);
            if (valid && cells) {
                for (int dy = 0; dy < rh && valid; ++dy) {
                    for (int dx = 0; dx < rw && valid; ++dx) {
                        int idx = (ry + dy) * fs->grid_w + (rx + dx);
                        if (idx >= fs->grid_cells->length || cells[idx] == 0) valid = false;
                    }
                }
            }
            if (valid) {
                if (keep != r) {
                    std::memcpy(&rd[5 * keep], &rd[5 * r], 5 * sizeof(int16_t));
                }
                ++keep;
            } else {
                ++dropped;
            }
        }
        if (dropped > 0) {
            fs->room_count = keep;
            log_line("[WARN] Stripped " + std::to_string(dropped) +
                     " out-of-bounds saved room(s) from \"" +
                     redcon::EngineAPI::read_string_utf8(fs->id) + "\" (grid " +
                     std::to_string(fs->grid_w) + "x" + std::to_string(fs->grid_h) + ").");
        }
    }

    if (fs->towers && fs->towers->data && fs->tower_count > 0) {
        int32_t max_slots = (fs->turret_mounts) ? fs->turret_mounts->length : 0;
        auto* td = static_cast<int16_t*>(fs->towers->data);
        int32_t keep = 0;
        int32_t dropped = 0;
        for (int32_t t = 0; t < fs->tower_count; ++t) {
            int slot = static_cast<int>(td[2 * t + 0]);
            if (slot >= 0 && slot < max_slots) {
                if (keep != t) {
                    td[2 * keep + 0] = td[2 * t + 0];
                    td[2 * keep + 1] = td[2 * t + 1];
                }
                ++keep;
            } else {
                ++dropped;
            }
        }
        if (dropped > 0) {
            fs->tower_count = keep;
            log_line("[WARN] Stripped " + std::to_string(dropped) +
                     " out-of-bounds saved turret(s) from \"" +
                     redcon::EngineAPI::read_string_utf8(fs->id) + "\".");
        }
    }
}

void discard_one_saved_fort(redcon::RefObj* stream) {
    redcon::FortSetup* dummy = g_engine.new_fort_setup();
    redcon::EngineAPI::add_ref(dummy);
    g_engine.assign_ref(dummy->rooms,  g_engine.new_i16_array(0));
    g_engine.assign_ref(dummy->towers, g_engine.new_i16_array(0));
    g_engine.assign_ref(dummy->perks,  g_engine.new_i16_array(4));
    redcon::RefObj* stream_arg = stream;
    redcon::EngineAPI::add_ref(stream_arg);
    g_engine.fn<redcon::FnFortSetupLoadSave>(redcon::rva::kFortSetupLoadSave)(dummy, &stream_arg);
    g_engine.release(dummy);
}

int64_t hook_fort_shop_load_save(redcon::FortShopEntry* self, redcon::RefObj** stream_ptr) {
    if (!stream_ptr || !*stream_ptr) return 0;
    redcon::RefObj* stream = *stream_ptr;

    uint32_t mask = g_engine.fn<redcon::FnReadSaveBitmask>(redcon::rva::kReadSaveBitmask)(stream) & 0xFFu;
    uint32_t remaining = mask;

    redcon::GameArray* tbl = g_engine.global_object_table();
    redcon::FortShopEntry* cur = self ? self->head_entry : nullptr;
    while (cur) {
        int vidx = cur->variant_index;
        if (vidx >= 0 && vidx < 8 && (remaining & (1u << vidx)) != 0) {
            remaining &= ~(1u << vidx);
            uint16_t gid = static_cast<uint16_t>(cur->fort_setup_gid);
            if (tbl && tbl->data && gid < static_cast<uint32_t>(tbl->length)) {
                auto* fs = static_cast<redcon::FortSetup*>(static_cast<redcon::RefObj**>(tbl->data)[gid]);
                if (fs) {
                    redcon::RefObj* stream_arg = stream;
                    redcon::EngineAPI::add_ref(stream_arg);
                    g_engine.fn<redcon::FnFortSetupLoadSave>(redcon::rva::kFortSetupLoadSave)(fs, &stream_arg);
                    sanitize_loaded_fort_save(fs);
                } else {
                    discard_one_saved_fort(stream);
                }
            } else {
                discard_one_saved_fort(stream);
            }
        }
        cur = cur->next_variant;
    }

    if (remaining != 0) {
        log_line("[WARN] Save file had orphaned fort variant bitmask 0x" +
                 std::to_string(remaining) + " (moved/deleted mod fort) - safely skipping.");
        for (int bit = 0; bit < 8; ++bit) {
            if ((remaining & (1u << bit)) != 0) {
                discard_one_saved_fort(stream);
            }
        }
    }

    g_engine.release(stream);
    return reinterpret_cast<int64_t>(stream);
}

// ---------------------------------------------------------------------------
// 64-Cell Grid Bypass Hooks (Fort::Fort & FortHelper::FortHelper)
// ---------------------------------------------------------------------------
constexpr int32_t kExpandedMaxCells = 64;

void expand_static_scratch_arrays_to_64() {
    auto expand_static = [&](uintptr_t rva, bool is_u32, const char* name) {
        auto*& arr = *reinterpret_cast<redcon::GameArray**>(g_engine.base + rva);
        if (!arr || arr->length < kExpandedMaxCells) {
            g_engine.assign_ref(arr, is_u32 ? g_engine.new_u32_array(kExpandedMaxCells)
                                            : g_engine.new_ptr_array(kExpandedMaxCells));
            log_line(std::string("[64-Cell] Expanded ") + name + " to 64.");
        }
    };
    expand_static(redcon::rva::kStaticFortScratch, false, "o3.s0.s1 (static v1[32])");
    expand_static(redcon::rva::kStaticAiScratch,   true,  "n3.a.n (static int[32])");
    expand_static(redcon::rva::kStaticAiRooms,     false, "n3.c.q (static v1[32])");
}

void expand_fort_arrays_to_64(void* fort_ptr, const char* tag) {
    if (!fort_ptr) return;
    auto* base = static_cast<uint8_t*>(fort_ptr);
    bool expanded = false;

    // Fixed [32] arrays in Fort (o3.s0):
    //   +200 (0xC8): L (Room*[32])
    //   +208 (0xD0): M (byte[32])
    //   +240 (0xF0): R (Room*[32])
    auto*& arr_L = *reinterpret_cast<redcon::GameArray**>(base + 200);
    auto*& arr_M = *reinterpret_cast<redcon::GameArray**>(base + 208);
    auto*& arr_R = *reinterpret_cast<redcon::GameArray**>(base + 240);
    if (arr_L && arr_L->length < kExpandedMaxCells) { g_engine.assign_ref(arr_L, g_engine.new_ptr_array(kExpandedMaxCells)); expanded = true; }
    if (arr_M && arr_M->length < kExpandedMaxCells) { g_engine.assign_ref(arr_M, g_engine.new_byte_array(kExpandedMaxCells)); expanded = true; }
    if (arr_R && arr_R->length < kExpandedMaxCells) { g_engine.assign_ref(arr_R, g_engine.new_ptr_array(kExpandedMaxCells)); expanded = true; }

    // Five ArrayList(32) fields in Fort (o3.s0): S (+248), X (+288), d0 (+320), e0 (+328), l1 (+640)
    // Inside each ArrayList, the backing GameArray* is at +32 (0x20).
    static constexpr size_t kListOffsets[5] = { 248, 288, 320, 328, 640 };
    for (size_t off : kListOffsets) {
        auto* list_obj = *reinterpret_cast<uint8_t**>(base + off);
        if (!list_obj) continue;
        auto*& backing = *reinterpret_cast<redcon::GameArray**>(list_obj + 32);
        if (backing && backing->length < kExpandedMaxCells) {
            g_engine.assign_ref(backing, g_engine.new_ptr_array(kExpandedMaxCells));
            expanded = true;
        }
    }

    if (expanded && tag) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "[64-Cell] Expanded %s (0x%llX) arrays to 64.",
                      tag, static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(fort_ptr)));
        log_line(buf);
    }
}

void expand_existing_battle_forts_to_64() {
    void* player_fort = *reinterpret_cast<void**>(g_engine.base + redcon::rva::kGlobalPlayerFort);
    void* enemy_fort  = *reinterpret_cast<void**>(g_engine.base + redcon::rva::kGlobalEnemyFort);
    expand_fort_arrays_to_64(player_fort, "GlobalPlayerFort");
    expand_fort_arrays_to_64(enemy_fort,  "GlobalEnemyFort");
    expand_static_scratch_arrays_to_64();
}

int64_t hook_fort_ctor(void* self) {
    auto orig = reinterpret_cast<redcon::FnFortCtor>(g_trampoline_fort_ctor);
    int64_t res = orig(self);
    if (!self) return res;

    SrwGuard lk(&g_hook_lock);
    expand_fort_arrays_to_64(self, "Fort::Fort");
    expand_static_scratch_arrays_to_64();
    return res;
}

int64_t hook_fort_helper_ctor(void* self) {
    auto orig = reinterpret_cast<redcon::FnFortHelperCtor>(g_trampoline_fort_helper_ctor);
    int64_t res = orig(self);
    if (!self) return res;

    SrwGuard lk(&g_hook_lock);
    auto* base = static_cast<uint8_t*>(self);

    // Fixed [32] arrays in FortHelper (o3.u0):
    //   +152 (0x98): y (Room*[32])
    //   +160 (0xA0): z (int[32])
    //   +168 (0xA8): A (byte[32])
    auto*& arr_y = *reinterpret_cast<redcon::GameArray**>(base + 152);
    auto*& arr_z = *reinterpret_cast<redcon::GameArray**>(base + 160);
    auto*& arr_A = *reinterpret_cast<redcon::GameArray**>(base + 168);
    if (arr_y && arr_y->length < kExpandedMaxCells) g_engine.assign_ref(arr_y, g_engine.new_ptr_array(kExpandedMaxCells));
    if (arr_z && arr_z->length < kExpandedMaxCells) g_engine.assign_ref(arr_z, g_engine.new_u32_array(kExpandedMaxCells));
    if (arr_A && arr_A->length < kExpandedMaxCells) g_engine.assign_ref(arr_A, g_engine.new_byte_array(kExpandedMaxCells));
    return res;
}

// ---------------------------------------------------------------------------
// Generic Verified 14-Byte x64 Absolute Indirect Jump Trampoline Installer
// ---------------------------------------------------------------------------
void emit_abs_jmp(uint8_t* dst, uint64_t target_addr) {
    // FF 25 00 00 00 00 <uint64_t target_addr> (jmp qword ptr [rip+0])
    dst[0] = 0xFF;
    dst[1] = 0x25;
    dst[2] = 0x00;
    dst[3] = 0x00;
    dst[4] = 0x00;
    dst[5] = 0x00;
    std::memcpy(dst + 6, &target_addr, 8);
}

bool install_x64_hook(
    uintptr_t base,
    uintptr_t rva,
    const uint8_t* expected,
    size_t stolen_len,
    int rip_mov_rax_off, // offset of `48 8B 05 <disp32>` to relocate, or -1 if none
    void* hook_fn,
    uint8_t*& out_trampoline,
    const char* label)
{
    uint8_t* target = reinterpret_cast<uint8_t*>(base + rva);
    if (std::memcmp(target, expected, stolen_len) != 0) {
        char buf[200];
        std::snprintf(buf, sizeof(buf),
                      "[ERROR] %s prologue mismatch at RVA 0x%llX: %02X %02X %02X %02X %02X %02X",
                      label, static_cast<unsigned long long>(rva),
                      target[0], target[1], target[2], target[3], target[4], target[5]);
        log_line(buf);
        return false;
    }

    uint8_t* tramp = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!tramp) {
        log_line(std::string("[ERROR] VirtualAlloc failed for ") + label);
        return false;
    }

    size_t pos = 0;
    if (rip_mov_rax_off >= 0) {
        size_t pre = static_cast<size_t>(rip_mov_rax_off);
        std::memcpy(tramp + pos, target, pre);
        pos += pre;

        // Relocate `48 8B 05 <disp32>` -> `48 B8 <abs64>; 48 8B 00`
        int32_t disp = 0;
        std::memcpy(&disp, target + pre + 3, 4);
        uint64_t abs_addr = reinterpret_cast<uint64_t>(target + pre + 7) + static_cast<int64_t>(disp);
        tramp[pos++] = 0x48;
        tramp[pos++] = 0xB8;
        std::memcpy(tramp + pos, &abs_addr, 8);
        pos += 8;
        tramp[pos++] = 0x48;
        tramp[pos++] = 0x8B;
        tramp[pos++] = 0x00;

        size_t rem_start = pre + 7;
        if (stolen_len > rem_start) {
            std::memcpy(tramp + pos, target + rem_start, stolen_len - rem_start);
            pos += (stolen_len - rem_start);
        }
    } else {
        std::memcpy(tramp, target, stolen_len);
        pos = stolen_len;
    }

    emit_abs_jmp(tramp + pos, reinterpret_cast<uint64_t>(target + stolen_len));

    DWORD old_prot = 0;
    if (!VirtualProtect(target, stolen_len, PAGE_EXECUTE_READWRITE, &old_prot)) {
        log_line(std::string("[ERROR] VirtualProtect failed for ") + label);
        return false;
    }
    emit_abs_jmp(target, reinterpret_cast<uint64_t>(hook_fn));
    for (size_t i = 14; i < stolen_len; ++i) {
        target[i] = 0x90;
    }
    VirtualProtect(target, stolen_len, old_prot, &old_prot);
    FlushInstructionCache(GetCurrentProcess(), target, stolen_len);

    out_trampoline = tramp;
    char buf[160];
    std::snprintf(buf, sizeof(buf), "Hooked %s at 0x%llX (base=0x%llX)",
                  label,
                  static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(target)),
                  static_cast<unsigned long long>(base));
    log_line(buf);
    return true;
}

INIT_ONCE g_init_once = INIT_ONCE_STATIC_INIT;

BOOL CALLBACK init_modloader_cb(PINIT_ONCE, PVOID, PVOID*) {
    std::string exe_dir = get_exe_dir();
    scan_mods_directory(exe_dir);
    uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    g_engine.init(base);

    // kLoadGameData (0x94EF0): 11B pushes/sub + 7B `mov rax, [rip+0x218AA6]` = 18B
    static const uint8_t kLoadPrologue[18] = {
        0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40,
        0x48, 0x8B, 0x05, 0xA6, 0x8A, 0x21, 0x00
    };
    // kCompileFortLayout (0x179370): 15B mov/pushes (zero RIP-relative)
    static const uint8_t kCompilePrologue[15] = {
        0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56
    };
    // kShopCatalogLoad (0x192CF0): 14B mov/pushes (zero RIP-relative)
    static const uint8_t kShopPrologue[14] = {
        0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57
    };
    // kFortShopLoadSave (0x194240): 17B mov/pushes/sub (zero RIP-relative)
    static const uint8_t kSavePrologue[17] = {
        0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x38
    };
    // kFortCtor (0x173470): 14B pushes + mov rbp, rsp (zero RIP-relative)
    static const uint8_t kFortCtorPrologue[14] = {
        0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8B, 0xEC
    };
    // kFortHelperCtor (0x176550): 15B mov/pushes/sub/mov (zero RIP-relative)
    static const uint8_t kFortHelperCtorPrologue[15] = {
        0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9
    };

    install_x64_hook(base, redcon::rva::kLoadGameData, kLoadPrologue, sizeof(kLoadPrologue), 11,
                     reinterpret_cast<void*>(&hook_load_game_data), g_trampoline_load, "GameData::load");
    install_x64_hook(base, redcon::rva::kCompileFortLayout, kCompilePrologue, sizeof(kCompilePrologue), -1,
                     reinterpret_cast<void*>(&hook_compile_fort_layout), g_trampoline_compile, "FortSetup::compileLayout");
    install_x64_hook(base, redcon::rva::kShopCatalogLoad, kShopPrologue, sizeof(kShopPrologue), -1,
                     reinterpret_cast<void*>(&hook_shop_catalog_load), g_trampoline_shop, "ShopCatalog::load");
    install_x64_hook(base, redcon::rva::kFortShopLoadSave, kSavePrologue, sizeof(kSavePrologue), -1,
                     reinterpret_cast<void*>(&hook_fort_shop_load_save), g_trampoline_save, "FortShopEntry::loadSave");
    install_x64_hook(base, redcon::rva::kFortCtor, kFortCtorPrologue, sizeof(kFortCtorPrologue), -1,
                     reinterpret_cast<void*>(&hook_fort_ctor), g_trampoline_fort_ctor, "Fort::Fort");
    install_x64_hook(base, redcon::rva::kFortHelperCtor, kFortHelperCtorPrologue, sizeof(kFortHelperCtorPrologue), -1,
                     reinterpret_cast<void*>(&hook_fort_helper_ctor), g_trampoline_fort_helper_ctor, "FortHelper::FortHelper");

    // BattleScene's player & enemy Forts (qword_1402AE5B0 / qword_1402AE5D8) may already
    // have been constructed before D3D11CreateDevice initialized the modloader.
    {
        SrwGuard lk(&g_hook_lock);
        expand_existing_battle_forts_to_64();
    }
    return TRUE;
}

} // namespace

void init_modloader_once() {
    InitOnceExecuteOnce(&g_init_once, init_modloader_cb, nullptr, nullptr);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID /*reserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
    }
    return TRUE;
}
