
// ================================================================================
// Телеграм экосистема:
// - Бот: t.me/imguisource_bot
// - Канал 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// - Канал 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "skin_data.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <cmath>
#include <unordered_set>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "../../../vendor/stb/stb_image.h"
#include "platform/log.h"

namespace nuar {

namespace {
struct Reader {
    const uint8_t* p; size_t n, i = 0;
    bool ok = true;
    uint32_t u8() { if (i + 1 > n) { ok = false; return 0; } return p[i++]; }
    uint32_t u16() { uint32_t a = u8(); return a | (u8() << 8); }
    uint32_t u32() { uint32_t a = u16(); return a | (u16() << 16); }
    std::string str() { const uint32_t l = u8(); if (i + l > n) { ok = false; return {}; } std::string s(reinterpret_cast<const char*>(p + i), l); i += l; return s; }
    bool skip(size_t bytes) { if (!ok || i > n || bytes > n - i) { ok = false; return false; } i += bytes; return true; }
};
}  // namespace

bool SkinData::load(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    if (std::fseek(f, 0, SEEK_END) != 0) { std::fclose(f); return false; }
    const long n = std::ftell(f);
    constexpr long kMaxPack = 64L * 1024 * 1024;
    if (n < 8 || n > kMaxPack || std::fseek(f, 0, SEEK_SET) != 0) { std::fclose(f); return false; }
    std::vector<uint8_t> blob(static_cast<size_t>(n));
    const size_t got = std::fread(blob.data(), 1, blob.size(), f);
    std::fclose(f);
    if (got != blob.size() || (std::memcmp(blob.data(), "SKN1", 4) != 0 && std::memcmp(blob.data(), "SKN2", 4) != 0)) return false;
    const bool v2 = std::memcmp(blob.data(), "SKN2", 4) == 0;
    Reader r{blob.data(), blob.size(), 4};
    std::vector<WeaponEntry> weapons;
    std::unordered_set<std::string> groups;
    const uint32_t nw = r.u32();
    if (!nw || nw > 1024) return false;
    for (uint32_t w = 0; w < nw && r.ok; ++w) {
        WeaponEntry we;
        we.name = r.str();
        if (we.name.empty() || !groups.insert(we.name).second) return false;
        if (v2 && !r.skip(4)) return false; // obsolete SKN2 field, deliberately discarded
        we.icon_len = r.u32(); we.icon_off = uint32_t(r.i); if (!r.skip(we.icon_len)) return false;
        const uint32_t ns = r.u16();
        std::unordered_set<std::string> normal_names, stattrak_names;
        for (uint32_t s = 0; s < ns && r.ok; ++s) {
            SkinEntry se;
            se.name = r.str();
            se.st = r.u8() != 0;
            auto& names = se.st ? stattrak_names : normal_names;
            if (se.name.empty() || !names.insert(se.name).second) return false;
            if (v2) se.def_id = r.u32();
            for (int k = 0; k < 3; ++k) se.bar[k] = uint8_t(r.u8());
            for (int k = 0; k < 3; ++k) se.bg[k] = uint8_t(r.u8());
            se.jpg_len = r.u32(); se.jpg_off = uint32_t(r.i); if (!r.skip(se.jpg_len)) return false;
            we.skins.push_back(std::move(se));
        }
        weapons.push_back(std::move(we));
    }
    if (!r.ok || r.i != blob.size()) return false;
    for (auto& entry : tex_) if (entry.second.id) glDeleteTextures(1, &entry.second.id);
    tex_.clear();
    blob_ = std::move(blob);
    weapons_ = std::move(weapons);
    LOGI("skins: %zu weapons loaded from %s", weapons_.size(), path.c_str());
    return true;
}

const SkinEntry* SkinData::selected(const WeaponEntry& group, float index) {
    if (!std::isfinite(index) || index < 0.f || index != std::floor(index) || double(index) >= double(group.skins.size())) return nullptr;
    return &group.skins[size_t(index)];
}

GLuint SkinData::texture(uint32_t off, uint32_t len, int* w, int* h) {
    if (w) *w = 0;
    if (h) *h = 0;
    if (!len || off > blob_.size() || len > blob_.size() - off || len > static_cast<uint32_t>(std::numeric_limits<int>::max())) return 0;
    Tex& t = tex_[off];
    t.last_ms = now_;
    if (t.w < 0) return 0;
    if (!t.id) {
        int x = 0, y = 0, c = 0;
        if (!stbi_info_from_memory(blob_.data() + off, int(len), &x, &y, &c) || x <= 0 || y <= 0 || x > 4096 || y > 4096) { t.w = t.h = -1; return 0; }
        unsigned char* px = stbi_load_from_memory(blob_.data() + off, int(len), &x, &y, &c, 4);
        if (!px) { t.id = 0; t.w = t.h = -1; return 0; }
        GLint prev_tex = 0, prev_align = 4;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_align);
        glGenTextures(1, &t.id);
        if (!t.id) { stbi_image_free(px); return 0; }
        glBindTexture(GL_TEXTURE_2D, t.id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        stbi_image_free(px);
        glBindTexture(GL_TEXTURE_2D, GLuint(prev_tex));
        glPixelStorei(GL_UNPACK_ALIGNMENT, prev_align);
        t.w = x; t.h = y;
    }
    if (w) *w = t.w;
    if (h) *h = t.h;
    return t.id;
}

void SkinData::frame_end(uint64_t now_ms) {
    now_ = now_ms;
    for (auto it = tex_.begin(); it != tex_.end();) {
        if (it->second.id && now_ms >= it->second.last_ms && now_ms - it->second.last_ms > 4000) { glDeleteTextures(1, &it->second.id); it = tex_.erase(it); }
        else ++it;
    }
}

void SkinData::drop_textures() { tex_.clear(); }   // the GL context is gone, the names are invalid

}  // namespace nuar
