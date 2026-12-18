
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

// Fake process memory laid out like the IL2CPP objects the readers expect (shared by the net_world and player_reader tests).
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct Fake {
    std::map<uintptr_t, std::vector<uint8_t>> seg;   // base -> bytes
    uintptr_t next = 0x100000;
    uintptr_t alloc(size_t n) { uintptr_t a = next; next += (n + 0xFF) & ~size_t(0xF); seg[a] = std::vector<uint8_t>(n, 0); return a; }
    bool rd(uintptr_t a, void* d, size_t n) const {
        auto it = seg.upper_bound(a);
        if (it == seg.begin()) return false;
        --it;
        if (a < it->first || a + n > it->first + it->second.size()) return false;
        std::memcpy(d, it->second.data() + (a - it->first), n);
        return true;
    }
    template <class T> void put(uintptr_t a, T v) {
        auto it = seg.upper_bound(a); --it;
        std::memcpy(it->second.data() + (a - it->first), &v, sizeof v);
    }
    uintptr_t klass(const char* name) {
        uintptr_t nm = alloc(strlen(name) + 1);
        std::memcpy(seg[nm].data(), name, strlen(name) + 1);
        uintptr_t k = alloc(0x40);
        put<uint64_t>(k + 0x28, nm);
        return k;
    }
    uintptr_t object(uintptr_t k, size_t size) { uintptr_t o = alloc(size); put<uint64_t>(o, k); return o; }
    uintptr_t arr_klass = 0, plain_klass = 0;
    uintptr_t array_of(const std::vector<uintptr_t>& v) {
        if (!arr_klass) arr_klass = klass("Object[]");
        uintptr_t a = alloc(0x20 + v.size() * 8);
        put<uint64_t>(a, arr_klass);
        put<uint64_t>(a + 0x18, v.size());
        for (size_t i = 0; i < v.size(); ++i) put<uint64_t>(a + 0x20 + i * 8, v[i]);
        return a;
    }
    uintptr_t net_object(uintptr_t afd_klass, uint8_t owner, uint8_t type, uint16_t inst, const std::vector<uintptr_t>& comps) {
        uintptr_t o = object(afd_klass, 0x60);
        put<uint32_t>(o + 0x10, 0xA1B2C3D4); put<uint8_t>(o + 0x14, owner); put<uint8_t>(o + 0x15, type); put<uint16_t>(o + 0x16, inst);
        if (!plain_klass) plain_klass = klass("Plain");
        uintptr_t kuc = object(plain_klass, 0x30), list = object(plain_klass, 0x30);
        put<uint64_t>(list + 0x10, array_of(comps)); put<int32_t>(list + 0x18, int32_t(comps.size()));
        put<uint64_t>(kuc + 0x10, list); put<uint64_t>(o + 0x28, kuc);
        return o;
    }
    uintptr_t string(const char16_t* s, size_t n) {
        uintptr_t o = alloc(0x14 + n * 2);
        put<int32_t>(o + 0x10, int32_t(n));
        std::memcpy(seg[o].data() + 0x14, s, n * 2);
        return o;
    }
};

