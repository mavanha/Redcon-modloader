#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <windows.h>

namespace redcon {

// RVAs for REDCON v2.2.0 (x64 Redcon.exe, image base 0x140000000)
namespace rva {
    constexpr uintptr_t kLoadGameData       = 0x00094EF0; // sub_140094EF0: __int64()
    constexpr uintptr_t kCompileFortLayout  = 0x00179370; // sub_140179370: void(FortSetup*)
    constexpr uintptr_t kRecalcFortTotals   = 0x00178FC0; // sub_140178FC0: void(FortSetup*)
    constexpr uintptr_t kShopCatalogLoad    = 0x00192CF0; // sub_140192CF0: __int64(ShopCatalog*, void*)
    constexpr uintptr_t kFortShopLoadSave   = 0x00194240; // sub_140194240: __int64(FortShopEntry*, RefObj**)
    constexpr uintptr_t kReadSaveBitmask    = 0x000FABF0; // sub_1400FABF0: uint32_t(RefObj*)
    constexpr uintptr_t kFortSetupLoadSave  = 0x001783E0; // sub_1401783E0: __int64(FortSetup*, RefObj**)
    constexpr uintptr_t kFortCtor           = 0x00173470; // sub_140173470: __int64(Fort*) (o3.s0::<init>)
    constexpr uintptr_t kFortHelperCtor     = 0x00176550; // sub_140176550: __int64(FortHelper*) (o3.u0::<init>)

    constexpr uintptr_t kFortSetupBaseCtor  = 0x0000A420; // sub_14000A420: FortSetup*(FortSetup*)
    constexpr uintptr_t kFortSetupInit      = 0x0017AE20; // sub_14017AE20: __int64(FortSetup*)
    constexpr uintptr_t kSceneBaseCtor      = 0x0000A880; // sub_14000A880: Scene*(Scene*)
    constexpr uintptr_t kSceneInit          = 0x00009150; // sub_140009150: Scene*(Scene*)

    constexpr uintptr_t kAllocByteArray     = 0x00004D80; // sub_140004D80: GameArray*(int32_t)
    constexpr uintptr_t kAllocInt16Array    = 0x000030C0; // sub_1400030C0: GameArray*(int32_t)
    constexpr uintptr_t kAllocUInt32Array   = 0x000038B0; // sub_1400038B0: GameArray*(int32_t)
    constexpr uintptr_t kAllocPtrArray      = 0x00003B90; // sub_140003B90: GameArray*(int32_t)
    constexpr uintptr_t kInitGameString     = 0x0008E3B0; // sub_14008E3B0: GameString*(GameString*, int32_t off, int32_t len, GameArray** chars)
    constexpr uintptr_t kOperatorNew        = 0x00052A58; // ??2@YAPEAX_K@Z: void*(size_t)

    constexpr uintptr_t kGameStringVtable   = 0x00251D48; // off_140251D48
    constexpr uintptr_t kFortSetupVtable    = 0x00254EE0; // off_140254EE0
    constexpr uintptr_t kSceneVtable        = 0x00256428; // off_140256428
    constexpr uintptr_t kSceneItemVtable    = 0x002558F8; // off_1402558F8
    constexpr uintptr_t kSceneNodeVtable    = 0x00257480; // off_140257480 (m3.n, 0x58 bytes)
    constexpr uintptr_t kSpriteDefVtable    = 0x00254588; // off_140254588 (g3.k, 0x80 bytes)
    constexpr uintptr_t kFortShopVtable     = 0x0025A7D8; // off_14025A7D8

    constexpr uintptr_t kWeakRefCleanupPtr  = 0x002AD940; // qword_1402AD940
    constexpr uintptr_t kGlobalObjectTable  = 0x002AD9C8; // qword_1402AD9C8 (GameArray* of 3880 RefObj*)
    constexpr uintptr_t kSpriteDefTable     = 0x002AE118; // qword_1402AE118 (GameArray* of 43 SpriteDef*)
    constexpr uintptr_t kStaticAiScratch    = 0x002AE450; // qword_1402AE450 (n3.a.n: static int[32])
    constexpr uintptr_t kStaticAiRooms      = 0x002AE458; // qword_1402AE458 (n3.c.q: static v1[32])
    constexpr uintptr_t kStaticFortScratch  = 0x002AE598; // qword_1402AE598 (o3.s0.s1: static v1[32])
    constexpr uintptr_t kGlobalPlayerFort   = 0x002AE5B0; // qword_1402AE5B0 (BattleScene player Fort*)
    constexpr uintptr_t kGlobalEnemyFort    = 0x002AE5D8; // qword_1402AE5D8 (BattleScene enemy Fort*)
}

constexpr int32_t kVanillaGidCount = 3880;
constexpr uint8_t kSceneItemTypeVisual = 94; // 0x5E (visual sprite item in v2.2.0)

struct RefObj {
    void**        vtable;   // +0x00
    volatile LONG refcount; // +0x08
    int32_t       pad_0C;   // +0x0C
    void*         weak;     // +0x10
};
static_assert(sizeof(RefObj) == 0x18, "RefObj size mismatch");

struct GameArray : RefObj {
    void*   data;   // +0x18
    int32_t length; // +0x20
    int32_t pad_24; // +0x24
};
static_assert(sizeof(GameArray) == 0x28, "GameArray size mismatch");

struct GameString : RefObj {
    int32_t    length; // +0x18
    int32_t    offset; // +0x1C
    GameArray* chars;  // +0x20 (uint16_t[] UTF-16LE)
    int32_t    hash;   // +0x28
    int32_t    pad_2C; // +0x2C
};
static_assert(sizeof(GameString) == 0x30, "GameString size mismatch");

struct FortSetup : RefObj {
    void*       base_18;       // +0x18 (mojo.f base)
    void*       base_20;       // +0x20 (mojo.f base)
    GameString* id;            // +0x28 (40)
    GameString* name;          // +0x30 (48)
    GameString* subtitle;      // +0x38 (56)
    int16_t     field_40;      // +0x40 (64) icon / default 45
    int16_t     max_hp;        // +0x42 (66)
    int16_t     soldiers;      // +0x44 (68)
    int16_t     ammo;          // +0x46 (70)
    int16_t     power;         // +0x48 (72)
    uint16_t    default_flags; // +0x4A (74)
    int16_t     field_4C;      // +0x4C (76) default 200
    int16_t     pad_4E;        // +0x4E (78)
    RefObj*     scene;         // +0x50 (80) Class 0x5C (m3.i)
    int32_t     room_count;    // +0x58 (88)
    int32_t     pad_5C;        // +0x5C (92)
    GameArray*  rooms;         // +0x60 (96) 5*room_count int16s
    int32_t     tower_count;   // +0x68 (104)
    int32_t     pad_6C;        // +0x6C (108)
    GameArray*  towers;        // +0x70 (112) 2*tower_count int16s
    GameArray*  perks;         // +0x78 (120) 4 int16s
    int32_t     origin_x;      // +0x80 (128)
    int32_t     origin_y;      // +0x84 (132)
    int32_t     grid_w;        // +0x88 (136)
    int32_t     grid_h;        // +0x8C (140)
    GameArray*  grid_cells;    // +0x90 (144) grid_w*grid_h uint8s
    int32_t     flag_x;        // +0x98 (152)
    int32_t     flag_y;        // +0x9C (156)
    int32_t     flag_layer;    // +0xA0 (160)
    int32_t     pad_A4;        // +0xA4 (164)
    GameArray*  turret_mounts; // +0xA8 (168) uint32s: x | (y << 16)
    int32_t     total_cost;    // +0xB0 (176)
    int32_t     total_cells;   // +0xB4 (180)
    int32_t     weapon_cells;  // +0xB8 (184)
    int32_t     pad_BC;        // +0xBC (188)
};
static_assert(sizeof(FortSetup) == 0xC0, "FortSetup size mismatch");

struct FortShopEntry : RefObj {
    int32_t        shop_id;        // +0x18 (24)
    int16_t        field_1C;       // +0x1C (28)
    int16_t        price;          // +0x1E (30)
    int32_t        base_fort_gid;  // +0x20 (32)
    int32_t        flat_index;     // +0x24 (36)
    int16_t        fort_setup_gid; // +0x28 (40)
    int16_t        variant_count;  // +0x2A (42)
    int32_t        pad_2C;         // +0x2C (44)
    GameString*    description;    // +0x30 (48)
    int16_t        family_index;   // +0x38 (56)
    int16_t        variant_index;  // +0x3A (58)
    int32_t        pad_3C;         // +0x3C (60)
    FortShopEntry* head_entry;     // +0x40 (64)
    FortShopEntry* next_variant;   // +0x48 (72)
};
static_assert(sizeof(FortShopEntry) == 0x50, "FortShopEntry size mismatch");

struct ShopCatalog : RefObj {
    GameArray* weapons;        // +0x18 (24)
    GameArray* utility_rooms;  // +0x20 (32)
    GameArray* towers;         // +0x28 (40)
    GameArray* perks;          // +0x30 (48)
    GameArray* fort_families;  // +0x38 (56)
    int32_t    room_flat_end;  // +0x40 (64)
    int32_t    pad_44;         // +0x44 (68)
    GameArray* flat_items;     // +0x48 (72)
    GameArray* by_shop_id;     // +0x50 (80) 410 slots
};
static_assert(sizeof(ShopCatalog) == 0x58, "ShopCatalog size mismatch");

// v2.2.0 SpriteDef (g3.k, 0x80 bytes)
struct SpriteDef : RefObj {
    int32_t    id;           // +0x18 (24)
    int32_t    pad_1C;       // +0x1C
    GameArray* frames;       // +0x20 (32) int16[6]: { pivotX, pivotY, rect_id, 0, 0, 0 }
    uint8_t    rest_28[0x58];// +0x28..+0x7F
};
static_assert(sizeof(SpriteDef) == 0x80, "SpriteDef size mismatch");

// v2.2.0 Visual SceneNode (m3.n, 0x58 bytes)
struct SceneNode : RefObj {
    void*    base_18;     // +0x18
    void*    base_20;     // +0x20
    uint8_t  flag_28;     // +0x28 (40)
    uint8_t  visible;     // +0x29 (41) init 1
    int16_t  z_order;     // +0x2A (42)
    float    sx;          // +0x2C (44) init 1.0f
    float    sy;          // +0x30 (48) init 1.0f
    float    alpha;       // +0x34 (52) init 1.0f
    float    rot;         // +0x38 (56) radians
    float    x;           // +0x3C (60)
    float    y;           // +0x40 (64)
    uint32_t color;       // +0x44 (68) init 0xFFFFFFFF
    uint8_t  node_type;   // +0x48 (72) 99 for m3.n
    uint8_t  pad_49;      // +0x49
    int16_t  sprite_id;   // +0x4A (74) index into kSpriteDefTable
    uint32_t pad_4C;      // +0x4C
    int16_t  frame_index; // +0x50 (80)
    uint8_t  pad_52[6];   // +0x52..+0x57
};
static_assert(sizeof(SceneNode) == 0x58, "SceneNode size mismatch");

struct SceneItem : RefObj {
    void*      base_18; // +0x18
    void*      base_20; // +0x20
    uint8_t    type;    // +0x28 (40): 93..98 (0x5D..0x62)
    uint8_t    pad_29[7];
    RefObj*    layer;   // +0x30 (48)
    SceneNode* node;    // +0x38 (56)
};
static_assert(sizeof(SceneItem) == 0x40, "SceneItem size mismatch");

struct Scene : RefObj {
    uint8_t    pad_18[0x60]; // +0x18..+0x77
    float      scale;        // +0x78 (120)
    uint32_t   pad_7C;       // +0x7C (124)
    GameArray* layers;       // +0x80 (128)
    GameArray* children;     // +0x88 (136)
};
static_assert(sizeof(Scene) == 0x90, "Scene size mismatch");

// Engine x64 function pointer types
using FnOperatorNew       = void*(*)(size_t);
using FnAllocArray        = GameArray*(*)(int32_t);
using FnInitGameString    = GameString*(*)(GameString*, int32_t, int32_t, GameArray**);
using FnFortSetupBaseCtor = FortSetup*(*)(FortSetup*);
using FnFortSetupInit     = int64_t(*)(FortSetup*);
using FnSceneBaseCtor     = Scene*(*)(Scene*);
using FnSceneInit         = Scene*(*)(Scene*);
using FnCompileFortLayout = void(*)(FortSetup*);
using FnRecalcFortTotals  = void(*)(FortSetup*);
using FnShopCatalogLoad   = int64_t(*)(ShopCatalog*, void*);
using FnFortShopLoadSave  = int64_t(*)(FortShopEntry*, RefObj**);
using FnReadSaveBitmask   = uint32_t(*)(RefObj*);
using FnFortSetupLoadSave = int64_t(*)(FortSetup*, RefObj**);
using FnFortCtor          = int64_t(*)(void*);
using FnFortHelperCtor    = int64_t(*)(void*);
using FnLoadGameData      = int64_t(*)();
using FnWeakCleanup       = void(*)(void*);
using FnScalarDelete      = void(*)(RefObj*, int64_t);

struct EngineAPI {
    uintptr_t base = 0;

    void init(uintptr_t module_base) { base = module_base; }

    template <typename T>
    T fn(uintptr_t r) const {
        return reinterpret_cast<T>(base + r);
    }

    GameArray*& global_object_table() const {
        return *reinterpret_cast<GameArray**>(base + rva::kGlobalObjectTable);
    }

    GameArray*& sprite_def_table() const {
        return *reinterpret_cast<GameArray**>(base + rva::kSpriteDefTable);
    }

    static void add_ref(RefObj* obj) {
        if (obj) InterlockedIncrement(&obj->refcount);
    }

    void release(RefObj* obj) const {
        if (!obj) return;
        if (InterlockedExchangeAdd(&obj->refcount, -1) == 1) {
            if (obj->weak) {
                auto cleanup = *reinterpret_cast<FnWeakCleanup*>(base + rva::kWeakRefCleanupPtr);
                if (cleanup) cleanup(obj->weak);
            }
            auto dtor = reinterpret_cast<FnScalarDelete>(obj->vtable[0]);
            dtor(obj, 1);
        }
    }

    template <typename T>
    void assign_ref(T*& slot, T* next) const {
        if (next) add_ref(next);
        T* old = slot;
        slot = next;
        if (old) release(old);
    }

    GameArray* new_byte_array(int32_t count) const {
        return fn<FnAllocArray>(rva::kAllocByteArray)(count);
    }

    GameArray* new_i16_array(int32_t count) const {
        return fn<FnAllocArray>(rva::kAllocInt16Array)(count);
    }

    GameArray* new_u32_array(int32_t count) const {
        return fn<FnAllocArray>(rva::kAllocUInt32Array)(count);
    }

    GameArray* new_ptr_array(int32_t count) const {
        return fn<FnAllocArray>(rva::kAllocPtrArray)(count);
    }

    FortSetup* new_fort_setup() const {
        auto* mem = static_cast<FortSetup*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(FortSetup)));
        std::memset(mem, 0, sizeof(FortSetup));
        fn<FnFortSetupBaseCtor>(rva::kFortSetupBaseCtor)(mem);
        fn<FnFortSetupInit>(rva::kFortSetupInit)(mem);
        mem->field_40 = 45;
        mem->default_flags = 7;
        return mem;
    }

    FortShopEntry* new_fort_shop_entry() const {
        auto* mem = static_cast<FortShopEntry*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(FortShopEntry)));
        std::memset(mem, 0, sizeof(FortShopEntry));
        mem->vtable = reinterpret_cast<void**>(base + rva::kFortShopVtable);
        return mem;
    }

    Scene* new_scene() const {
        auto* mem = static_cast<Scene*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(Scene)));
        std::memset(mem, 0, sizeof(Scene));
        fn<FnSceneBaseCtor>(rva::kSceneBaseCtor)(mem);
        fn<FnSceneInit>(rva::kSceneInit)(mem);
        return mem;
    }

    SceneNode* new_scene_node(uint8_t node_type = 99) const {
        auto* mem = static_cast<SceneNode*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(SceneNode)));
        std::memset(mem, 0, sizeof(SceneNode));
        mem->vtable = reinterpret_cast<void**>(base + rva::kSceneNodeVtable);
        mem->visible = 1;
        mem->sx = 1.0f;
        mem->sy = 1.0f;
        mem->alpha = 1.0f;
        mem->rot = 0.0f;
        mem->color = 0xFFFFFFFFu;
        mem->node_type = node_type;
        mem->frame_index = 0;
        return mem;
    }

    int16_t append_custom_sprite_def(const SpriteDef* donor_def, int16_t rect_id, int16_t w, int16_t h) const {
        GameArray*& tbl = sprite_def_table();
        if (!tbl || !tbl->data || !donor_def) return -1;
        int32_t new_id = tbl->length;
        auto* mem = static_cast<SpriteDef*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(SpriteDef)));
        std::memcpy(mem, donor_def, sizeof(SpriteDef));
        mem->refcount = 1; // keep alive for process lifetime (borrows donor atlas refs)
        mem->weak = nullptr;
        mem->id = new_id;
        mem->frames = nullptr;
        GameArray* fr = new_i16_array(6);
        if (fr && fr->data) {
            auto* f = static_cast<int16_t*>(fr->data);
            f[0] = static_cast<int16_t>(-(w / 2));
            f[1] = static_cast<int16_t>(-(h / 2));
            f[2] = rect_id;
            f[3] = 0;
            f[4] = 0;
            f[5] = 0;
        }
        assign_ref(mem->frames, fr);
        GameArray* next = append_ptr_array(tbl, mem);
        assign_ref(tbl, next);
        return static_cast<int16_t>(new_id);
    }

    SceneItem* new_scene_item(uint8_t type, RefObj* layer, SceneNode* node) const {
        auto* mem = static_cast<SceneItem*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(SceneItem)));
        std::memset(mem, 0, sizeof(SceneItem));
        mem->vtable = reinterpret_cast<void**>(base + rva::kSceneItemVtable);
        mem->type = type;
        assign_ref(mem->layer, layer);
        assign_ref(mem->node, node);
        return mem;
    }

    GameString* new_string_utf8(const std::string& utf8) const {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        GameArray* chars = new_i16_array(wlen);
        if (wlen > 0 && chars->data) {
            MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()),
                                reinterpret_cast<wchar_t*>(chars->data), wlen);
        }
        auto* str = static_cast<GameString*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(GameString)));
        std::memset(str, 0, sizeof(GameString));
        str->vtable = reinterpret_cast<void**>(base + rva::kGameStringVtable);
        // kInitGameString takes GameArray** and releases one ref on *a4 at the end
        add_ref(chars);
        GameArray* chars_arg = chars;
        fn<FnInitGameString>(rva::kInitGameString)(str, 0, wlen, &chars_arg);
        return str;
    }

    static std::string read_string_utf8(const GameString* s) {
        if (!s || !s->chars || !s->chars->data || s->length <= 0) return {};
        const wchar_t* wptr = reinterpret_cast<const wchar_t*>(s->chars->data) + s->offset;
        int n = WideCharToMultiByte(CP_UTF8, 0, wptr, s->length, nullptr, 0, nullptr, nullptr);
        if (n <= 0) return {};
        std::string out(static_cast<size_t>(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wptr, s->length, &out[0], n, nullptr, nullptr);
        return out;
    }

    // Find any FortSetup* in GlobalObjectTable by its internal ID (e.g. "fort_setup#x104" or "player#raptor_a")
    FortSetup* find_fort_by_id(const std::string& target_id) const {
        GameArray* tbl = global_object_table();
        if (!tbl || !tbl->data || tbl->length <= 0) return nullptr;
        void** fort_vt = reinterpret_cast<void**>(base + rva::kFortSetupVtable);
        auto** objs = static_cast<RefObj**>(tbl->data);
        for (int32_t i = 0; i < tbl->length; ++i) {
            RefObj* obj = objs[i];
            if (!obj || obj->vtable != fort_vt) continue;
            auto* fs = static_cast<FortSetup*>(obj);
            if (read_string_utf8(fs->id) == target_id) return fs;
        }
        return nullptr;
    }

    // Grow a RefObj* GameArray by appending one RefObj* (refcount-safe)
    GameArray* append_ptr_array(GameArray* old_arr, RefObj* item) const {
        int32_t old_len = (old_arr && old_arr->data) ? old_arr->length : 0;
        GameArray* next = new_ptr_array(old_len + 1);
        auto** dst = static_cast<RefObj**>(next->data);
        if (old_len > 0) {
            auto** src = static_cast<RefObj**>(old_arr->data);
            for (int32_t i = 0; i < old_len; ++i) {
                if (src[i]) add_ref(src[i]);
                dst[i] = src[i];
            }
        }
        if (item) add_ref(item);
        dst[old_len] = item;
        return next;
    }
};

} // namespace redcon
