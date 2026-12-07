#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <windows.h>

namespace redcon {

// RVAs for REDCON v1.3.0-277 (Redcon.exe, image base 0x00400000)
namespace rva {
    constexpr uintptr_t kCompileFortLayout  = 0x000D4B90; // sub_4D4B90: void __thiscall(FortSetup*)
    constexpr uintptr_t kRecalcFortTotals   = 0x000D51C0; // sub_4D51C0: int* __thiscall(FortSetup*)
    constexpr uintptr_t kShopCatalogLoad    = 0x000FC570; // sub_4FC570: int __thiscall(ShopCatalog*, void* stream)
    constexpr uintptr_t kLoadGameData       = 0x00020F60; // sub_420F60: int __cdecl(int a1)
    constexpr uintptr_t kFortCtor           = 0x000C84B0; // sub_4C84B0: Fort* __thiscall(Fort*)
    constexpr uintptr_t kFortHelperCtor     = 0x000D1ED0; // sub_4D1ED0: FortHelper* __thiscall(void*)
    constexpr uintptr_t kFortShopLoadSave   = 0x000FEAA0; // sub_4FEAA0: int __thiscall(FortShopEntry*, Stream*)
    constexpr uintptr_t kReadSaveBitmask    = 0x0006E650; // sub_46E650: uint32 __thiscall(Stream*)
    constexpr uintptr_t kFortSetupLoadSave  = 0x000D5E30; // sub_4D5E30: int __thiscall(FortSetup*, Stream*)
    constexpr uintptr_t kFortSetupBaseCtor  = 0x000EEB70; // sub_4EEB70: FortSetup* __thiscall(FortSetup*)
    constexpr uintptr_t kFortSetupInit      = 0x000D41A0; // sub_4D41A0: int __thiscall(FortSetup*)
    constexpr uintptr_t kSceneBaseCtor      = 0x000EEBE0; // sub_4EEBE0: Scene* __thiscall(Scene*)
    constexpr uintptr_t kSpriteNodeInit     = 0x00118510; // sub_518510: int __thiscall(SpriteNode*)
    constexpr uintptr_t kAllocByteArray     = 0x00018BE0; // sub_418BE0: GameArray* __fastcall(int32_t size)
    constexpr uintptr_t kInitInt16Array     = 0x0000F670; // sub_40F670: GameArray* __thiscall(GameArray*, int32_t count)
    constexpr uintptr_t kInitUInt32Array    = 0x00018D50; // sub_418D50: GameArray* __thiscall(GameArray*, int32_t count)
    constexpr uintptr_t kInitPtrArray       = 0x00018C80; // sub_418C80: GameArray* __thiscall(GameArray*, int32_t count)
    constexpr uintptr_t kInitGameString     = 0x00010C70; // sub_410C70: GameString* __thiscall(GameString*, int32_t off, int32_t len, GameArray* chars)
    constexpr uintptr_t kOperatorNew        = 0x0015164E; // ??2@YAPAXI@Z: void* __cdecl(size_t)
    constexpr uintptr_t kGameStringVtable   = 0x001C3D28; // off_5C3D28
    constexpr uintptr_t kSpriteNodeVtable   = 0x001C616C; // off_5C616C
    constexpr uintptr_t kFortSetupVtable    = 0x001C8204; // off_5C8204
    constexpr uintptr_t kSceneItemVtable    = 0x001C82DC; // off_5C82DC
    constexpr uintptr_t kFortShopVtable     = 0x001C9148; // off_5C9148
    constexpr uintptr_t kWeakRefCleanupPtr  = 0x001FBD2C; // dword_5FBD2C
    constexpr uintptr_t kGlobalObjectTable  = 0x001FC10C; // dword_5FC10C (GameArray* of 3839 RefObj*)
    constexpr uintptr_t kStaticFortScratch  = 0x001FC5A4; // dword_5FC5A4 (o3.s0.f3481s1: static Room*[32])
    constexpr uintptr_t kStaticAiScratch    = 0x001FC6B0; // dword_5FC6B0 (n3.a.f2785n: static int[32])
}

struct RefObj {
    void**  vtable;   // +0x00
    int32_t refcount; // +0x04
    void*   weak;     // +0x08
};

struct GameArray : RefObj {
    void*   data;     // +0x0C
    int32_t length;   // +0x10
};
static_assert(sizeof(GameArray) == 0x14, "GameArray size mismatch");

struct GameString : RefObj {
    int32_t    length; // +0x0C
    int32_t    offset; // +0x10
    GameArray* chars;  // +0x14 (uint16_t[] UTF-16LE)
    int32_t    hash;   // +0x18
};
static_assert(sizeof(GameString) == 0x1C, "GameString size mismatch");

struct FortSetup : RefObj {
    uint32_t    field_0C;      // +0x0C
    uint32_t    field_10;      // +0x10
    GameString* id;            // +0x14 (20)
    GameString* name;          // +0x18 (24)
    GameString* subtitle;      // +0x1C (28)
    int16_t     field_20;      // +0x20 (32)
    int16_t     max_hp;        // +0x22 (34)
    int16_t     soldiers;      // +0x24 (36)
    int16_t     ammo;          // +0x26 (38)
    int16_t     power;         // +0x28 (40)
    uint16_t    default_flags; // +0x2A (42)
    int16_t     field_2C;      // +0x2C (44)
    int16_t     pad_2E;        // +0x2E (46)
    RefObj*     scene;         // +0x30 (48) Class 0x55
    int32_t     room_count;    // +0x34 (52)
    GameArray*  rooms;         // +0x38 (56) 5*room_count int16s
    int32_t     tower_count;   // +0x3C (60)
    GameArray*  towers;        // +0x40 (64) 2*tower_count int16s
    GameArray*  perks;         // +0x44 (68) 4 int16s
    int32_t     origin_x;      // +0x48 (72)
    int32_t     origin_y;      // +0x4C (76)
    int32_t     grid_w;        // +0x50 (80)
    int32_t     grid_h;        // +0x54 (84)
    GameArray*  grid_cells;    // +0x58 (88) grid_w*grid_h uint8s
    int32_t     flag_x;        // +0x5C (92)
    int32_t     flag_y;        // +0x60 (96)
    int32_t     flag_layer;    // +0x64 (100)
    GameArray*  turret_mounts; // +0x68 (104) uint32s: x | (y << 16)
    int32_t     total_cost;    // +0x6C (108)
    int32_t     total_cells;   // +0x70 (112)
    int32_t     weapon_cells;  // +0x74 (116)
};
static_assert(sizeof(FortSetup) == 0x78, "FortSetup size mismatch");

struct FortShopEntry : RefObj {
    int32_t        shop_id;        // +0x0C ([3])
    int16_t        field_10;       // +0x10
    int16_t        price;          // +0x12 (+18)
    int32_t        base_fort_gid;  // +0x14 ([5])
    int32_t        flat_index;     // +0x18 ([6])
    int16_t        fort_setup_gid; // +0x1C (+28)
    int16_t        variant_count;  // +0x1E (+30)
    GameString*    description;    // +0x20 ([8])
    int16_t        family_index;   // +0x24 (+36, word[18])
    int16_t        variant_index;  // +0x26 (+38, word[19])
    FortShopEntry* head_entry;     // +0x28 ([10])
    FortShopEntry* next_variant;   // +0x2C ([11])
};
static_assert(sizeof(FortShopEntry) == 0x30, "FortShopEntry size mismatch");

struct ShopCatalog : RefObj {
    GameArray* weapons;        // +0x0C ([3])
    GameArray* utility_rooms;  // +0x10 ([4])
    GameArray* towers;         // +0x14 ([5])
    GameArray* perks;          // +0x18 ([6])
    GameArray* fort_families;  // +0x1C ([7])
    int32_t    room_flat_end;  // +0x20 ([8])
    GameArray* flat_items;     // +0x24 ([9])
    GameArray* by_shop_id;     // +0x28 ([10]) 410 slots
};
static_assert(sizeof(ShopCatalog) == 0x2C, "ShopCatalog size mismatch");

struct TransformMatrix2D : RefObj {
    float a;  // +0x0C ([3]) scaleX
    float b;  // +0x10 ([4]) skewX
    float tx; // +0x14 ([5]) posX
    float c;  // +0x18 ([6]) skewY
    float d;  // +0x1C ([7]) scaleY
    float ty; // +0x20 ([8]) posY
};
static_assert(sizeof(TransformMatrix2D) == 0x24, "TransformMatrix2D size mismatch");

struct SpriteDef : RefObj {
    uint32_t   pad_0C[2]; // +0x0C..+0x13
    uint32_t   field_14;  // +0x14 ([5])
    uint8_t    field_18;  // +0x18 (+24)
    uint8_t    pad_19[3]; // +0x19..+0x1B
    GameArray* frames;    // +0x1C (+28, [7]) int16[6]: { pivotX, pivotY, rect_id, 0, 0, 0 }
};
static_assert(sizeof(SpriteDef) == 0x20, "SpriteDef size mismatch");

struct SpriteNode : RefObj {
    uint32_t           pad_0C[2];   // +0x0C..+0x13
    int32_t            z_order;     // +0x14 ([5])
    float              f_18[4];     // +0x18..+0x27
    float              x;           // +0x28 (+40)
    float              y;           // +0x2C (+44)
    uint32_t           color;       // +0x30 (+48)
    uint8_t            pad_34;      // +0x34 (+52)
    int8_t             alpha;       // +0x35 (+53)
    uint8_t            visible;     // +0x36 (+54)
    uint8_t            pad_37;      // +0x37 (+55)
    TransformMatrix2D* transform;   // +0x38 (+56, [14])
    uint32_t           pad_3C[4];   // +0x3C..+0x4B
    RefObj*            sprite_def;  // +0x4C (+76, [19])
    uint32_t           pad_50[4];   // +0x50..+0x5F
    int32_t            frame_index; // +0x60 (+96, [24])
    uint32_t           pad_64;      // +0x64
};
static_assert(sizeof(SpriteNode) == 0x68, "SpriteNode size mismatch");

struct SceneLayer : RefObj {
    uint32_t pad_0C[4]; // +0x0C..+0x1B
    float    sx;        // +0x1C (+28)
    float    sy;        // +0x20 (+32)
    float    tx;        // +0x24 (+36)
    float    ty;        // +0x28 (+40)
};

struct SceneItem : RefObj {
    uint32_t    pad_0C[2]; // +0x0C..+0x13
    uint8_t     type;      // +0x14 (+20): 87='W' visual, 88='X' emitter, 89='Y' marker, 90='Z' landmark
    uint8_t     pad_15[3]; // +0x15..+0x17
    RefObj*     layer;     // +0x18 (+24, [6])
    SpriteNode* node;      // +0x1C (+28, [7])
};
static_assert(sizeof(SceneItem) == 0x20, "SceneItem size mismatch");

struct Scene : RefObj {
    uint32_t   pad_0C[15]; // +0x0C..+0x47
    float      scale;      // +0x48 ([18])
    GameArray* layers;     // +0x4C ([19])
    GameArray* children;   // +0x50 ([20])
};
static_assert(sizeof(Scene) == 0x54, "Scene size mismatch");

// Engine function pointer types
using FnOperatorNew       = void*(__cdecl*)(size_t);
using FnAllocByteArray    = GameArray*(__fastcall*)(int32_t);
using FnInitInt16Array    = GameArray*(__thiscall*)(GameArray*, int32_t);
using FnInitUInt32Array   = GameArray*(__thiscall*)(GameArray*, int32_t);
using FnInitPtrArray      = GameArray*(__thiscall*)(GameArray*, int32_t);
using FnInitGameString    = GameString*(__thiscall*)(GameString*, int32_t, int32_t, GameArray*);
using FnFortSetupBaseCtor = FortSetup*(__thiscall*)(FortSetup*);
using FnFortSetupInit     = int32_t(__thiscall*)(FortSetup*);
using FnSceneBaseCtor     = Scene*(__thiscall*)(Scene*);
using FnSpriteNodeInit    = int32_t(__thiscall*)(SpriteNode*);
using FnCompileFortLayout = void(__thiscall*)(FortSetup*);
using FnRecalcFortTotals  = int32_t*(__thiscall*)(FortSetup*);
using FnShopCatalogLoad   = int32_t(__thiscall*)(ShopCatalog*, void*);
using FnFortShopLoadSave  = int32_t(__thiscall*)(FortShopEntry*, RefObj*);
using FnReadSaveBitmask   = uint32_t(__thiscall*)(RefObj*);
using FnFortSetupLoadSave = int32_t(__thiscall*)(FortSetup*, RefObj*);
using FnFortCtor          = int32_t(__thiscall*)(void*);
using FnFortHelperCtor    = int32_t(__thiscall*)(void*);
using FnLoadGameData      = int32_t(__cdecl*)(int32_t);
using FnWeakCleanup       = void(__cdecl*)(void*);
using FnScalarDelete      = void(__thiscall*)(RefObj*, int32_t);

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

    void release(RefObj* obj) const {
        if (!obj) return;
        if (--obj->refcount == 0) {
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
        if (next) ++next->refcount;
        T* old = slot;
        slot = next;
        if (old) release(old);
    }

    GameArray* new_byte_array(int32_t count) const {
        return fn<FnAllocByteArray>(rva::kAllocByteArray)(count);
    }

    GameArray* new_i16_array(int32_t count) const {
        auto* mem = static_cast<GameArray*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(GameArray)));
        return fn<FnInitInt16Array>(rva::kInitInt16Array)(mem, count);
    }

    GameArray* new_u32_array(int32_t count) const {
        auto* mem = static_cast<GameArray*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(GameArray)));
        return fn<FnInitUInt32Array>(rva::kInitUInt32Array)(mem, count);
    }

    GameArray* new_ptr_array(int32_t count) const {
        auto* mem = static_cast<GameArray*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(GameArray)));
        return fn<FnInitPtrArray>(rva::kInitPtrArray)(mem, count);
    }

    FortSetup* new_fort_setup() const {
        auto* mem = static_cast<FortSetup*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(FortSetup)));
        std::memset(mem, 0, sizeof(FortSetup));
        fn<FnFortSetupBaseCtor>(rva::kFortSetupBaseCtor)(mem);
        fn<FnFortSetupInit>(rva::kFortSetupInit)(mem);
        mem->field_20 = 48;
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
        return fn<FnSceneBaseCtor>(rva::kSceneBaseCtor)(mem);
    }

    SpriteNode* new_sprite_node() const {
        auto* mem = static_cast<SpriteNode*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(SpriteNode)));
        std::memset(mem, 0, sizeof(SpriteNode));
        mem->vtable = reinterpret_cast<void**>(base + rva::kSpriteNodeVtable);
        fn<FnSpriteNodeInit>(rva::kSpriteNodeInit)(mem);
        mem->frame_index = 0;
        return mem;
    }

    SceneItem* new_scene_item(uint8_t type, RefObj* layer, SpriteNode* node) const {
        auto* mem = static_cast<SceneItem*>(fn<FnOperatorNew>(rva::kOperatorNew)(sizeof(SceneItem)));
        std::memset(mem, 0, sizeof(SceneItem));
        mem->vtable = reinterpret_cast<void**>(base + rva::kSceneItemVtable);
        mem->type = type;
        assign_ref(mem->layer, layer);
        assign_ref(mem->node, node);
        return mem;
    }

    SpriteDef* new_sprite_def_from_donor(const RefObj* donor_def, int16_t rect_id, int16_t w, int16_t h) const {
        // Over-allocate slightly (0x40 zeroed) so any trailing SpriteDef fields stay safely zeroed
        auto* mem = static_cast<SpriteDef*>(fn<FnOperatorNew>(rva::kOperatorNew)(0x40));
        std::memset(mem, 0, 0x40);
        std::memcpy(mem, donor_def, 28);
        mem->refcount = 1; // keep alive for process lifetime to avoid freeing borrowed donor pointers
        mem->weak = nullptr;
        mem->frames = nullptr;
        GameArray* fr = new_i16_array(6);
        if (fr && fr->data) {
            auto* f = static_cast<int16_t*>(fr->data);
            // sub_516B70 draws quad [f[0], f[0]+w] x [f[1], f[1]+h], so negative half-size centers it at (0,0)
            f[0] = static_cast<int16_t>(-(w / 2));
            f[1] = static_cast<int16_t>(-(h / 2));
            f[2] = rect_id;
            f[3] = 0;
            f[4] = 0;
            f[5] = 0;
        }
        assign_ref(mem->frames, fr);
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
        ++chars->refcount; // kInitGameString balances an incoming ref
        fn<FnInitGameString>(rva::kInitGameString)(str, 0, wlen, chars);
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
                if (src[i]) ++src[i]->refcount;
                dst[i] = src[i];
            }
        }
        if (item) ++item->refcount;
        dst[old_len] = item;
        return next;
    }
};

} // namespace redcon
