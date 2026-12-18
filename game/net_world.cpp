
// ================================================================================
// Эксклюзив от @imguisource_bot
// Канал: @ImGui_Source_FIXNEY (ImGui Source)
// Резерв: @il2cpp_src (shit src 🧨)
// ================================================================================

#include "net_world.h"

#include <set>

namespace game::net {

static bool plausible(uint64_t p) { return p >= 0x10000 && (p & 7) == 0 && p < 0x0000800000000000ull; }

std::string utf16_to_utf8(const uint16_t* s, size_t n) {
    std::string o;
    for (size_t i = 0; i < n; ++i) {
        uint32_t c = s[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + (uint32_t(s[i + 1]) - 0xDC00);
            ++i;
        } else if (c >= 0xD800 && c < 0xE000) {
            c = '?';
        }
        if (c < 0x80) o += char(c);
        else if (c < 0x800) { o += char(0xC0 | (c >> 6)); o += char(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { o += char(0xE0 | (c >> 12)); o += char(0x80 | ((c >> 6) & 0x3F)); o += char(0x80 | (c & 0x3F)); }
        else { o += char(0xF0 | (c >> 18)); o += char(0x80 | ((c >> 12) & 0x3F)); o += char(0x80 | ((c >> 6) & 0x3F)); o += char(0x80 | (c & 0x3F)); }
    }
    return o;
}

bool NetReader::read_ptr(uintptr_t a, uintptr_t& v) const {
    uint64_t x = 0;
    if (!rd_(a, &x, 8) || !plausible(x)) return false;
    v = uintptr_t(x);
    return true;
}

bool NetReader::read_cstr(uintptr_t a, std::string& s, size_t max) const {
    s.clear();
    char buf[64];
    if (max > sizeof buf) max = sizeof buf;
    if (!rd_(a, buf, max)) {
        // the string may end right before an unmapped page: byte-wise fallback
        for (size_t i = 0; i < max; ++i) {
            char c;
            if (!rd_(a + i, &c, 1)) return false;
            if (c == 0) return !s.empty();
            s += c;
        }
        return false;
    }
    for (size_t i = 0; i < max; ++i) {
        if (buf[i] == 0) return !s.empty();
        const unsigned char u = static_cast<unsigned char>(buf[i]);
        if (u < 0x20 || u > 0x7E) return false;   // class names of this build are plain ASCII
        s += buf[i];
    }
    return false;  // unterminated within max: not a class name
}

bool NetReader::class_name(uintptr_t obj, std::string& out) const {
    uintptr_t klass = 0;
    uint64_t name = 0;
    // the name is a pointer to a C string: any alignment
    if (!read_ptr(obj, klass) || !rd_(klass + L_.klass_name, &name, 8) || name < 0x10000 || name >= 0x0000800000000000ull) return false;
    return read_cstr(uintptr_t(name), out);
}

bool NetReader::read_string(uintptr_t str_obj, std::string& out, size_t max_chars) const {
    out.clear();
    int32_t len = 0;
    if (!plausible(str_obj) || !read_i32(str_obj + L_.string_length, len) || len < 0 || len > 4096) return false;
    const size_t n = size_t(len) < max_chars ? size_t(len) : max_chars;
    std::vector<uint16_t> ch(n);
    if (n && !rd_(str_obj + L_.string_chars, ch.data(), n * 2)) return false;
    out = utf16_to_utf8(ch.data(), n);
    return true;
}

bool NetReader::all_objects(uintptr_t world, std::vector<uintptr_t>& out, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    out.clear();
    std::string wc;
    if (!class_name(world, wc)) return fail("world class name unreadable");
    uintptr_t mgr = 0, reg = 0, list = 0, arr = 0;
    const uint32_t moff = wc == "zvf" ? L_.zvf_manager : L_.rxc_manager;
    if (!read_ptr(world + moff, mgr)) return fail("world->manager (ymu)");
    if (!read_ptr(mgr + L_.ymu_registry, reg)) return fail("ymu->registry (pgg)");
    if (!read_ptr(reg + L_.pgg_objects, list)) return fail("pgg->objects (gkb)");
    int32_t count = 0;
    uint64_t alen = 0;
    if (!read_ptr(list + L_.gkb_array, arr) || !read_i32(list + L_.gkb_count, count)) return fail("gkb array/count");
    if (!rd_(arr + L_.array_length, &alen, 8)) return fail("gkb array length");
    if (count < 0 || uint64_t(count) > alen || count > int32_t(Layout::kMaxObjects)) return fail("gkb count implausible");
    std::vector<uint64_t> el(static_cast<size_t>(count));
    if (count && !rd_(arr + L_.array_data, el.data(), size_t(count) * 8)) return fail("gkb elements");
    for (uint64_t p : el) if (plausible(p)) out.push_back(uintptr_t(p));
    return true;
}

bool NetReader::net_id(uintptr_t afd, NetId& id) const {
    uint8_t b[8];
    if (!rd_(afd + L_.afd_id, b, 8)) return false;
    id.raw = uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
    id.owner = b[4]; id.type = b[5]; id.instance = uint16_t(b[6] | b[7] << 8);
    return true;
}

bool NetReader::net_object(uintptr_t afd, NetObject& out) const {
    out = NetObject{};
    out.obj = afd;
    if (!net_id(afd, out.id)) return false;
    uintptr_t store = 0, list = 0, items = 0;
    int32_t size = 0;
    uint64_t alen = 0;
    if (!read_ptr(afd + L_.afd_components, store) || !read_ptr(store + L_.kuc_list, list)) return false;
    if (!read_ptr(list + L_.list_items, items) || !read_i32(list + L_.list_size, size)) return false;
    if (size < 0 || size > int32_t(Layout::kMaxComponents)) return false;
    if (!rd_(items + L_.array_length, &alen, 8) || uint64_t(size) > alen) return false;
    std::vector<uint64_t> el(static_cast<size_t>(size));
    if (size && !rd_(items + L_.array_data, el.data(), size_t(size) * 8)) return false;
    for (uint64_t p : el) {
        Component c;
        if (!plausible(p) || !class_name(uintptr_t(p), c.cls)) continue;
        c.obj = uintptr_t(p);
        out.comps.push_back(std::move(c));
    }
    return true;
}

bool NetReader::latest_actors(uintptr_t world, std::vector<uintptr_t>& kvus, uint32_t* tick, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    kvus.clear();
    uintptr_t foc = 0, ring = 0, arr = 0;
    uint64_t alen = 0;
    if (!read_ptr(world + L_.rxc_history, foc) || !read_ptr(foc + L_.foc_ring, ring) || !read_ptr(ring + L_.cwk_array, arr)) return fail("world->history->ring");
    if (!rd_(arr + L_.array_length, &alen, 8) || alen == 0 || alen > 256) return fail("ring array length");
    std::vector<uint64_t> el(static_cast<size_t>(alen));
    if (!rd_(arr + L_.array_data, el.data(), size_t(alen) * 8)) return fail("ring elements");
    uintptr_t best = 0;
    uint32_t best_tick = 0;
    for (uint64_t p : el) {
        uint32_t t = 0;
        if (!plausible(p) || !rd_(uintptr_t(p) + L_.wst_tick, &t, 4)) continue;
        if (!best || int32_t(t - best_tick) > 0) { best = uintptr_t(p); best_tick = t; }
    }
    if (!best) return fail("no snapshot in the ring");
    uintptr_t zit = 0, items = 0;
    int32_t count = 0;
    if (!read_ptr(best + L_.wst_actors, zit) || !read_ptr(zit + L_.zit_array, items) || !read_i32(zit + L_.zit_count, count)) return fail("snapshot->actors");
    if (!rd_(items + L_.array_length, &alen, 8) || count < 0 || uint64_t(count) > alen || count > 64) return fail("actor count implausible");
    std::vector<uint64_t> ac(static_cast<size_t>(count));
    if (count && !rd_(items + L_.array_data, ac.data(), size_t(count) * 8)) return fail("actor elements");
    for (uint64_t p : ac) if (plausible(p)) kvus.push_back(uintptr_t(p));
    if (tick) *tick = best_tick;
    return true;
}

uintptr_t NetReader::actor_prop(uintptr_t kvu, const char* cls) const {
    uintptr_t list = 0, items = 0;
    int32_t size = 0;
    uint64_t alen = 0;
    if (!read_ptr(kvu + L_.kvu_props, list) || !read_ptr(list + L_.list_items, items) || !read_i32(list + L_.list_size, size)) return 0;
    if (size <= 0 || size > 16 || !rd_(items + L_.array_length, &alen, 8) || uint64_t(size) > alen) return 0;
    for (int32_t i = 0; i < size; ++i) {
        uint64_t p = 0;
        std::string n;
        if (!rd_(items + L_.array_data + 8 * i, &p, 8) || !plausible(p) || !class_name(uintptr_t(p), n)) continue;
        if (n == cls) return uintptr_t(p);
    }
    return 0;
}

std::vector<NetReader::PathHit> NetReader::find_class(uintptr_t root, const char* cls, int max_depth, size_t max_nodes, size_t max_hits) const {
    struct Node { uintptr_t obj; std::vector<uint32_t> path; std::string via; };
    std::vector<PathHit> hits;
    std::set<uintptr_t> seen{root};
    std::vector<Node> level{{root, {}, {}}};
    size_t nodes = 0;
    for (int depth = 0; depth <= max_depth && !level.empty() && hits.size() < max_hits; ++depth) {
        std::vector<Node> next;
        for (const Node& n : level) {
            if (++nodes > max_nodes || hits.size() >= max_hits) return hits;
            std::string name;
            if (!class_name(n.obj, name)) continue;
            if (name == cls) { hits.push_back({n.path, n.obj, n.via}); continue; }
            const bool is_array = name.size() > 2 && name.compare(name.size() - 2, 2, "[]") == 0;
            uint64_t buf[32];   // 0x100 bytes
            uint32_t base = 0x10, count = 30;
            uint64_t alen = 0;
            std::vector<uint64_t> big;
            const uint64_t* q = nullptr;
            if (is_array) {
                if (!rd_(n.obj + L_.array_length, &alen, 8) || alen == 0 || alen > 4096) continue;
                const size_t k = alen < 64 ? size_t(alen) : 64;
                big.resize(k);
                if (!rd_(n.obj + L_.array_data, big.data(), k * 8)) continue;
                q = big.data(); count = uint32_t(k); base = L_.array_data;
            } else {
                // object sizes vary and the last bytes may be unmapped: 0x100, then 0x80, 0x40, 0x20 bytes
                size_t got = 0;
                for (size_t sz : {sizeof buf, size_t(0x80), size_t(0x40), size_t(0x20)}) if (rd_(n.obj, buf, sz)) { got = sz; break; }
                if (got < 0x20) continue;
                q = buf + 2; count = uint32_t(got / 8 - 2);   // skip klass + monitor
            }
            for (uint32_t i = 0; i < count; ++i) {
                const uint64_t p = q[i];
                if (!plausible(p) || seen.count(uintptr_t(p))) continue;
                std::string cn;
                if (!class_name(uintptr_t(p), cn)) continue;
                seen.insert(uintptr_t(p));
                Node m{uintptr_t(p), n.path, n.via + (n.via.empty() ? "" : " > ") + name};
                m.path.push_back(is_array ? base + 8 * i : 0x10 + 8 * i);
                next.push_back(std::move(m));
            }
        }
        level = std::move(next);
    }
    return hits;
}

}  // namespace game::net
