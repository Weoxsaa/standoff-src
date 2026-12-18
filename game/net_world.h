
// ================================================================================
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// Telegram Bot: t.me/imguisource_bot
// ImGui Source: t.me/ImGui_Source_FIXNEY
// shit src 🧨: t.me/il2cpp_src
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// ================================================================================

// Reads the game's network-object world straight from memory (no managed calls, no heap scan).
//
// Chain, every offset from the IL2CPP dump of this build (docs/NUAR_ESP_DATA.md has the evidence):
//   apr (afo) +0x20  erh world            -> rxc (client world)
//   rxc       +0x40  ymu  object manager
//   ymu       +0x30  pgg  registry
//   pgg       +0x18  gkb<wgh> : sorted list of ALL network objects   (array @+0x10, count @+0x18: generic type, offsets taken from the field order,
//                                                                       validated at run time: count <= array length)
//   afd (network object) +0x10 NetObjectId {u32 _id @0, u8 OwnerId @4, u8 TypeId @5, u16 InstanceId @6}
//   afd       +0x28  kuc  component store -> +0x10 List<uxw> (items @+0x10, size @+0x18)
// A component is identified by the IL2CPP class name (Il2CppClass+0x28, measured) -- the obfuscated name of THIS build ("lcn", "efo", ...).
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace game::net {

// Memory access is injected so that the parser is host-testable.
using ReadFn = std::function<bool(uintptr_t addr, void* dst, size_t len)>;

struct Layout {
    // field offsets (bytes from the object pointer)
    uint32_t apr_world = 0x20;       // afo.dduf
    uint32_t rxc_manager = 0x40;     // rxc.dhub (ymu)
    uint32_t zvf_manager = 0x50;     // zvf.dhjh (ymu) -- server-side world, used when the match is hosted locally
    uint32_t ymu_registry = 0x30;    // ymu.wucy (pgg)
    uint32_t pgg_objects = 0x18;     // pgg.dhnd (gkb<wgh>)
    uint32_t gkb_array = 0x10, gkb_count = 0x18;
    uint32_t afd_id = 0x10;          // NetObjectId: _id u32 @0, OwnerId @4, TypeId @5, InstanceId @6 (u16)
    uint32_t afd_components = 0x28;  // kuc
    uint32_t kuc_list = 0x10;        // List<uxw>
    uint32_t list_items = 0x10, list_size = 0x18;
    uint32_t array_length = 0x18, array_data = 0x20;
    // actors: rxc+0x30 foc (snapshot history) -> +0x10 cwk<wst> ring -> +0x18 wst[]; wst: tick u32 @0x18, actors zit<hgw> @0x28 (array @+0x10, count @+0x18);
    // kvu (actor): id u8 @0x13, account id string @0x18, props List<kun> @0x28 holding the lcn  [paths: measured by walking the live world; field offsets: dump]
    uint32_t rxc_history = 0x30, foc_ring = 0x10, cwk_array = 0x18;
    uint32_t wst_tick = 0x18, wst_actors = 0x28, zit_array = 0x10, zit_count = 0x18;
    uint32_t kvu_id = 0x13, kvu_account = 0x18, kvu_props = 0x28;
    uint32_t klass_name = 0x28;      // Il2CppClass.name (const char*)  [measured on the phone: klass+0x28 -> "rxc" for the world object]
    uint32_t string_length = 0x10, string_chars = 0x14;
    static constexpr size_t kMaxObjects = 4096, kMaxComponents = 64;
};

struct NetId {
    uint32_t raw = 0;
    uint8_t owner = 0, type = 0;
    uint16_t instance = 0;
    bool consistent() const {
        return raw != 0 && raw == ((uint32_t(owner)<<24)|(uint32_t(type)<<16)|instance);
    }
};

struct Component {
    uintptr_t obj = 0;
    std::string cls;   // IL2CPP class name
};

struct NetObject {
    uintptr_t obj = 0;
    NetId id;
    std::vector<Component> comps;
    const Component* find(const char* cls) const {
        for (const auto& c : comps) if (c.cls == cls) return &c;
        return nullptr;
    }
};

class NetReader {
public:
    explicit NetReader(ReadFn rd, Layout l = Layout{}) : rd_(std::move(rd)), L_(l) {}
    const Layout& layout() const { return L_; }

    bool read_u64(uintptr_t a, uint64_t& v) const { return rd_(a, &v, 8); }
    bool read_ptr(uintptr_t a, uintptr_t& v) const;                 // plausible user-space pointer, 8-aligned
    bool read_bytes(uintptr_t a, void* d, size_t n) const { return rd_(a, d, n); }
    bool read_u8(uintptr_t a, uint8_t& v) const { return rd_(a, &v, 1); }
    bool read_u16(uintptr_t a, uint16_t& v) const { return rd_(a, &v, 2); }
    bool read_i32(uintptr_t a, int32_t& v) const { return rd_(a, &v, 4); }
    bool read_f32(uintptr_t a, float& v) const { return rd_(a, &v, 4); }
    bool read_cstr(uintptr_t a, std::string& s, size_t max = 40) const;
    // Managed `string` -> UTF-8 (at most max_chars UTF-16 units).
    bool read_string(uintptr_t str_obj, std::string& out, size_t max_chars = 48) const;
    // IL2CPP class name of a managed object.
    bool class_name(uintptr_t obj, std::string& out) const;

    // world pointer -> manager (ymu) -> registry -> all network objects. `why` gets the first failing step.
    bool all_objects(uintptr_t world, std::vector<uintptr_t>& out, std::string* why = nullptr) const;
    bool net_object(uintptr_t afd, NetObject& out) const;           // id + component list of one network object
    bool net_id(uintptr_t afd, NetId& id) const;

    // Actors of the newest world snapshot (the ring holds several; the one with the highest tick wins). Each kvu pointer is a plain managed object.
    bool latest_actors(uintptr_t world, std::vector<uintptr_t>& kvus, uint32_t* tick = nullptr, std::string* why = nullptr) const;
    // First element of the actor's property list whose class is `cls` (0 when absent).
    uintptr_t actor_prop(uintptr_t kvu, const char* cls) const;

    // Discovery helper: breadth-first walk over the pointer fields of `root` (each object: 0x100 bytes, arrays: first 64 elements) looking for
    // objects of the IL2CPP class `cls`. Every hit is reported with the chain of field offsets that leads to it (array elements as 0x20+8*i).
    struct PathHit { std::vector<uint32_t> offs; uintptr_t obj = 0; std::string via; };
    std::vector<PathHit> find_class(uintptr_t root, const char* cls, int max_depth, size_t max_nodes, size_t max_hits) const;

private:
    ReadFn rd_;
    Layout L_;
};

// UTF-16 -> UTF-8, replaces unpaired surrogates with '?'. Exposed for the test.
std::string utf16_to_utf8(const uint16_t* s, size_t n);

}  // namespace game::net
