
// ================================================================================
// TG: @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

// Weapon skin swap through the game's WeaponMeta registry (the mechanism Nuar uses, see docs/NUAR_SKINCHANGER.md).
//
// Game-side layout (IL2CPP dump + disassembly of the exact libunity.so in build_config.h):
//   ubg.vhzb(this, eqf): eqf+0x58 -> List<WeaponSnapshot>; every snapshot is 16 bytes: Id u8 @0, MetaId u16 @2.
//   this+0x48 -> registry (weu): +0x10 -> List<WeaponMetaData>; WeaponMetaData is 56 bytes: OwnerId u8 @0, SkinId i32 @4.
//   List<T>: _items @+0x10, _size @+0x18; T[]: length @+0x18, first element @+0x20.
//   WeaponMetaId is the INDEX into that list. The registry's Add (weu.ukxb) appends and returns the old size; it never deduplicates.
//
// Swap: for a snapshot of the owner's weapon that has a wanted skin, append a copy of its WeaponMetaData with SkinId replaced (cached, so the
// registry grows once per distinct change, not per call), point the snapshot at the new id, let the game run, then put the old id back.
//
// Everything here is independent of Android and of the process: memory access is a template parameter, so tests run it on a fake heap.
#pragma once
#include <algorithm>
#include <type_traits>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "skin_override.h"

namespace game::wm {

inline constexpr size_t kMetaSize = 184;
inline constexpr uint32_t kSnapshotListField = 0x58;   // eqf.cjvt
inline constexpr uint32_t kRegistryListField = 0x10;   // weu.vrka
inline constexpr uint32_t kSystemRegistryField = 0x48; // ubg.cjyb
inline constexpr size_t kRecordSize = 16;
inline constexpr size_t kMaxRecords = 64;              // Nuar caps its own bookkeeping at 64 changed weapons
inline constexpr uint32_t kMaxRegistry = 0xFFF0;       // WeaponMetaId is a ushort

struct Meta {
    uint8_t b[kMetaSize] = {};
    uint8_t owner() const { return b[0]; }
    int32_t skin() const { int32_t v; std::memcpy(&v, b + 4, 4); return v; }
    void set_skin(int32_t v) { std::memcpy(b + 4, &v, 4); }
    bool operator==(const Meta& o) const { return std::memcmp(b, o.b, kMetaSize) == 0; }
};

struct ListView {
    uintptr_t list = 0, items = 0;
    int32_t size = 0, capacity = 0;
    uintptr_t data() const { return items + 0x20; }
};

inline bool plausible_ref(uint64_t p) { return p > 0x100000000ull && (p & 7) == 0; }

// `holder + field` holds a reference to a List<T>. Rejects anything that does not look like one.
template <class Mem>
bool load_list(Mem& m, uintptr_t holder, uint32_t field, ListView& v) {
    uint64_t list = 0, items = 0;
    int32_t size = 0, cap = 0;
    if (!plausible_ref(holder) || !m.read(holder + field, &list, 8) || !plausible_ref(list)) return false;
    if (!m.read(list + 0x10, &items, 8) || !m.read(list + 0x18, &size, 4) || !plausible_ref(items)) return false;
    if (!m.read(items + 0x18, &cap, 4) || size < 0 || cap < size || cap > 0x100000) return false;
    v = {static_cast<uintptr_t>(list), static_cast<uintptr_t>(items), size, cap};
    return true;
}

template <class Mem>
bool read_meta(Mem& m, const ListView& reg, uint32_t id, Meta& out) {
    if (id >= static_cast<uint32_t>(reg.size)) return false;
    return m.read(reg.data() + uintptr_t(id) * kMetaSize, out.b, kMetaSize);
}

// The local player's OwnerId, read from the game instead of being configured. Every system object (afo) keeps its NetObject (interface wgh, class afd) at +0x18
// (afo.iidh() is `ldr x0,[x0,#0x18]`). afd holds a NetObjectId inline at +0x10 (afd.ouyc() is `ldr x0,[x0,#0x10]`), laid out by NetObjectId..ctor as
// _id u32 @0 = OwnerId<<24 | TypeId<<16 | InstanceId, OwnerId u8 @4, TypeId u8 @5, InstanceId u16 @6.
// `apr` is the local player's object (the hooked apr.ouni fires only for the local player, measured). The packed id and the separate bytes must agree,
// and an empty id is refused, so a wrong object is rejected instead of yielding a plausible byte. Returns -1 when anything does not fit.
// That WeaponMetaData.OwnerId equals NetObjectId.OwnerId is inferred from Nuar's own comparison, not measured on a device.
inline constexpr uint32_t kNetObjectField = 0x18;
inline constexpr uint32_t kNetObjectIdField = 0x10;
template <class Mem>
int local_owner(Mem& m, uintptr_t apr) {
    uint64_t obj = 0;
    uint32_t packed = 0;
    uint8_t b[4] = {};
    if (!plausible_ref(apr) || !m.read(apr + kNetObjectField, &obj, 8) || !plausible_ref(obj)) return -1;
    if (!m.read(obj + kNetObjectIdField, &packed, 4) || !m.read(obj + kNetObjectIdField + 4, b, 4)) return -1;
    const uint8_t owner = b[0], type = b[1];
    const uint16_t instance = uint16_t(b[2] | (b[3] << 8));
    if (packed == 0 || packed != ((uint32_t(owner) << 24) | (uint32_t(type) << 16) | instance)) return -1;
    return owner;
}

struct Change {
    uintptr_t record;uint16_t original,swapped;
    uintptr_t holder=0,list=0,items=0;
    uint8_t weapon=0;
};

struct NoObserver {   // debug hook: called for every record, with its registry entry when it could be read
    static constexpr bool enabled = false;
    void operator()(uint8_t, uint16_t, const Meta*) {}
};

// Which snapshot records apply() may swap.
//   RegistryOwner: only records whose registry entry has OwnerId == `owner` (the original rule; measured to miss default weapons, whose records
//                  point at registry entry 0 with OwnerId 0 while the local player's id is 1).
//   CallerDecides: every record that has a wanted skin; the caller has already decided that this snapshot list is the local player's
//                  (e.g. the ubg system object belongs to the local player), or is deliberately swapping everything (diagnostics).
enum class Match { RegistryOwner, CallerDecides };

class SkinSwapper {
public:
    // Growth limit: the registry may be at most this many entries larger than the smallest size seen. Measured on the phone: the game rebuilds the
    // registry between calls, so our appended entry disappears and is appended again on the next call (hundreds of appends, no growth). Counting
    // appends (the first version) switched the hook off after 64 calls; only real growth of the list is a reason to stop.
    static constexpr int32_t kMaxGrowth = 64;
    struct Stats { uint32_t calls = 0, swapped = 0, appended = 0, reused = 0, stale = 0, bad_lists = 0, add_rejected = 0, wanted_seen = 0, skip_no_entry = 0, skip_same = 0, from_lhp = 0, rolled_back = 0, nxww_restored = 0; int32_t reg_base = 0, reg_now = 0; bool disabled = false; };
    const Stats& stats() const { return stats_; }
    bool has_pending_rollback() const { return modified_count_ > 0; }
    void set_match(Match m) { match_ = m; }
    // Finds the weapon object (lhp) of a weapon id in the game's own container; returns its address or 0. Used when a snapshot record points outside the registry:
    // measured, after a swap the record keeps our (now vanished) MetaId and lhp.jadi (+0x50) equals it, so the base data is the copy the weapon object holds (+0x18),
    // exactly as real Nuar does (its pre-phase takes the weapon object's copy when `lhp.MetaId == record MetaId`).
    using LookupFn = uintptr_t (*)(void* ctx, uint8_t weapon);
    void set_lookup(LookupFn f, void* ctx) { lookup_ = f; lookup_ctx_ = ctx; }

    struct NoWrite {
        static constexpr bool enabled = false;
        void operator()(uintptr_t, uint16_t, const Meta*) const {}
    };
    struct NoExists {
        static constexpr bool enabled = false;
        bool operator()(uintptr_t, uint16_t) const { return true; }
    };

    // Swaps the records of `owner`'s weapons for which `table` has a wanted skin. `add(registry_object, const Meta*) -> index` is the game's Add.
    // Returns the number of entries written to `out` (at most kMaxRecords); pass them to restore() after the game call.
    template <class Mem, class Add, class Obs = NoObserver, class Write = NoWrite, class Exists = NoExists>
    size_t apply(Mem& m, uintptr_t registry_object, uintptr_t eqf, const game::SkinOverride& table, int owner, Add&& add, Change* out, Obs&& obs = Obs{}, Write&& write = Write{}, Exists&& exists = Exists{}) {
        const auto selected=table.snapshot();
        return apply(m,registry_object,eqf,*selected,owner,std::forward<Add>(add),out,std::forward<Obs>(obs),std::forward<Write>(write),std::forward<Exists>(exists));
    }
    template <class Mem, class Add, class Obs = NoObserver, class Write = NoWrite, class Exists = NoExists>
    size_t apply(Mem& m, uintptr_t registry_object, uintptr_t eqf, const game::SkinOverride::Snapshot& table, int owner, Add&& add, Change* out, Obs&& obs = Obs{}, Write&& write = Write{}, Exists&& exists = Exists{}) {
        ++stats_.calls;
        if (owner < 0 || owner > 255) return 0;
        ListView snap, reg;
        if (!load_list(m, eqf, kSnapshotListField, snap) || snap.size <= 0 || snap.size > int32_t(kMaxRecords) ||
            !load_list(m, registry_object, kRegistryListField, reg)) { ++stats_.bad_lists; return 0; }
        if (reg.list != reg_list_) {
            reg_list_ = reg.list;
            base_ = reg.size;
            cache_.clear();
            orig_valid_.fill(false);
            modified_.fill(false);
            history_count_.fill(0);
            modified_count_ = 0;
            stats_.disabled = false;
        }
        if (reg.size < base_) base_ = reg.size;   // a rebuilt registry is small again
        stats_.reg_base = base_; stats_.reg_now = reg.size;
        uint8_t rec[kMaxRecords * kRecordSize];
        if (!m.read(snap.data(), rec, size_t(snap.size) * kRecordSize)) { ++stats_.bad_lists; return 0; }
        size_t n = 0;
        for (int32_t k = 0; k < snap.size; ++k) {
            const uint8_t* r = rec + size_t(k) * kRecordSize;
            const uint8_t weapon = r[0];
            const uint16_t meta_id = uint16_t(r[2] | (r[3] << 8));
            const uint32_t want = table.desired(weapon);
            const bool need_rollback = (want == 0 && modified_[weapon] && orig_valid_[weapon]);
            Meta cur;
            bool have = (want != 0 || need_rollback || Obs::enabled) && read_meta(m, reg, meta_id, cur);
            if constexpr (Obs::enabled) obs(weapon, meta_id, have ? &cur : nullptr);
            bool from_lhp = false;
            if ((want != 0 || need_rollback) && !have && lookup_) {
                const uintptr_t o = lookup_(lookup_ctx_, weapon);
                uint16_t jadi = 0;
                if (o && m.read(o + 0xD0, &jadi, 2) && jadi == meta_id && m.read(o + 0x18, cur.b, kMetaSize)) { have = true; from_lhp = true; ++stats_.from_lhp; }
            }
            if (want != 0) {
                ++stats_.wanted_seen;
                if (!have) ++stats_.skip_no_entry;
                else if (!from_lhp && cur.skin() == int32_t(want)) ++stats_.skip_same;
            }
            if (stats_.disabled) continue;
            if (need_rollback) {
                // Mirror Nuar sub_274CBB4 / sub_274EB70: restore up to 8 modified registry entries in-place via nxww when unchanged by the game
                // and not actively shared by another weapon's history.
                if constexpr (!std::is_same_v<std::decay_t<Write>, NoWrite>) {
                    const uint8_t hcount = history_count_[weapon];
                    for (uint8_t hi = 0; hi < hcount; ++hi) {
                        const HistoryEntry& he = history_[weapon][hi];
                        if (shared_with_other_weapon(weapon, he.id)) continue;
                        if (!exists(registry_object, he.id)) continue;
                        Meta live;
                        if (read_meta(m, reg, he.id, live) && live == he.after) {
                            write(registry_object, he.id, &he.before);
                            Meta verify;
                            if (read_meta(m, reg, he.id, verify) && verify == he.before) {
                                ++stats_.nxww_restored;
                            }
                        }
                    }
                    history_count_[weapon] = 0;
                    cache_.erase(std::remove_if(cache_.begin(), cache_.end(),
                                                [weapon](const Entry& e) { return e.weapon == weapon; }),
                                 cache_.end());
                    // Re-read current registry entry after in-place restore.
                    have = read_meta(m, reg, meta_id, cur);
                }
                if (have && !from_lhp && cur == orig_meta_[weapon]) {
                    modified_[weapon] = false;
                    if (modified_count_ > 0) --modified_count_;
                    ++stats_.rolled_back;
                    continue;
                }
                const Meta& orig = orig_meta_[weapon];
                uint16_t id = 0;
                if (!obtain(m, registry_object, reg, weapon, meta_id, uint32_t(orig.skin()), orig, add, write, exists, id)) continue;
                const uintptr_t addr = snap.data() + uintptr_t(k) * kRecordSize + 2;
                if (!m.write(addr, &id, 2)) continue;
                out[n++] = {addr, meta_id, id, eqf, snap.list, snap.items, weapon};
                modified_[weapon] = false;
                if (modified_count_ > 0) --modified_count_;
                ++stats_.rolled_back;
                continue;
            }
            if (want == 0 || !have || (match_ == Match::RegistryOwner && cur.owner() != owner) || (!from_lhp && cur.skin() == int32_t(want))) continue;
            if (!orig_valid_[weapon] && !from_lhp) {
                orig_meta_[weapon] = cur;
                orig_valid_[weapon] = true;
            }
            Meta mod = cur;
            mod.set_skin(int32_t(want));
            uint16_t id = 0;
            if (!obtain(m, registry_object, reg, weapon, meta_id, want, mod, add, write, exists, id)) continue;
            record_history(weapon, id, orig_valid_[weapon] ? orig_meta_[weapon] : cur, mod);
            const uintptr_t addr = snap.data() + uintptr_t(k) * kRecordSize + 2;
            if (!m.write(addr, &id, 2)) continue;
            out[n++] = {addr, meta_id, id,eqf,snap.list,snap.items,weapon};
            if (!modified_[weapon]) { modified_[weapon] = true; ++modified_count_; }
            ++stats_.swapped;
        }
        return n;
    }

    // Puts the original ids back, but only into records that still hold what apply() wrote and that are still inside the same list.
    template <class Mem>
    void restore(Mem& m, uintptr_t eqf, const Change* ch, size_t n) {
        ListView snap;
        if (n == 0 || !load_list(m, eqf, kSnapshotListField, snap)) return;
        for (size_t i = 0; i < n; ++i) {
            if(ch[i].holder!=eqf||ch[i].list!=snap.list||ch[i].items!=snap.items)continue;
            const uintptr_t first = snap.data(), last = first + uintptr_t(snap.size) * kRecordSize;
            if (ch[i].record < first + 2 || ch[i].record + 2 > last) continue;
            uint8_t weapon=0;
            if(!m.read(ch[i].record-2,&weapon,1)||weapon!=ch[i].weapon)continue;
            uint16_t now = 0;
            if (m.read(ch[i].record, &now, 2) && now == ch[i].swapped) m.write(ch[i].record, &ch[i].original, 2);
        }
    }

private:
    static constexpr size_t kMaxHistory = 8;  // Nuar qword_623BAC8 + 132 holds up to 8 modified entries per weapon
    struct Entry { uint8_t weapon; uint16_t orig; uint32_t want; uint16_t id; Meta expected; };
    struct HistoryEntry { uint16_t id = 0; Meta before; Meta after; };

    void record_history(uint8_t weapon, uint16_t id, const Meta& before, const Meta& after) {
        auto& arr = history_[weapon];
        uint8_t& count = history_count_[weapon];
        for (uint8_t i = 0; i < count; ++i) {
            if (arr[i].id == id) { arr[i].after = after; return; }
        }
        if (count >= kMaxHistory) {
            for (size_t i = 1; i < kMaxHistory; ++i) arr[i - 1] = arr[i];
            count = kMaxHistory - 1;
        }
        arr[count++] = {id, before, after};
    }

    bool shared_with_other_weapon(uint8_t weapon, uint16_t id) const {
        for (size_t w = 0; w < 256; ++w) {
            if (w == weapon || !modified_[w]) continue;
            for (uint8_t i = 0; i < history_count_[w]; ++i) {
                if (history_[w][i].id == id) return true;
            }
        }
        return false;
    }

    template <class Mem, class Add, class Write, class Exists>
    bool obtain(Mem& m, uintptr_t registry_object, ListView& reg, uint8_t weapon, uint16_t orig, uint32_t want, const Meta& mod, Add& add, Write& write, Exists& exists, uint16_t& id) {
        for (Entry& e : cache_) {
            if (e.weapon != weapon || e.orig != orig || e.want != want) continue;
            Meta now;
            if (e.expected == mod && exists(registry_object, e.id) && read_meta(m, reg, e.id, now) && now == mod) { id = e.id; ++stats_.reused; return true; }
            cache_.erase(cache_.begin() + (&e - cache_.data()));   // stale: the registry no longer holds what we wrote
            ++stats_.stale;
            break;
        }
        if (reg.size - base_ >= kMaxGrowth || reg.size >= int32_t(kMaxRegistry)) { stats_.disabled = true; return false; }
        const int32_t before = reg.size;
        const uint32_t idx = add(registry_object, &mod);
        if constexpr (!std::is_same_v<std::decay_t<Write>, NoWrite>) {
            if (idx == uint32_t(before) && idx < kMaxRegistry) write(registry_object, uint16_t(idx), &mod);
        }
        ListView after;
        Meta check;
        if (!load_list(m, registry_object, kRegistryListField, after) || idx != uint32_t(before) || after.size != before + 1 ||
            !exists(registry_object, uint16_t(idx)) || !read_meta(m, after, idx, check) || !(check == mod)) {
            ++stats_.add_rejected;
            stats_.disabled = true;   // the registry is not behaving as measured: never touch it again until it is a different object
            return false;
        }
        reg = after;
        ++stats_.appended;
        id = uint16_t(idx);
        cache_.push_back({weapon, orig, want, id, mod});
        return true;
    }

    Match match_ = Match::RegistryOwner;
    LookupFn lookup_ = nullptr;
    void* lookup_ctx_ = nullptr;
    uintptr_t reg_list_ = 0;
    int32_t base_ = 0;   // smallest registry size seen for reg_list_
    std::vector<Entry> cache_;
    std::array<Meta, 256> orig_meta_{};
    std::array<bool, 256> orig_valid_{};
    std::array<bool, 256> modified_{};
    std::array<std::array<HistoryEntry, kMaxHistory>, 256> history_{};
    std::array<uint8_t, 256> history_count_{};
    size_t modified_count_ = 0;
    Stats stats_;
};

}  // namespace game::wm
