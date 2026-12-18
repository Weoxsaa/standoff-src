
// ================================================================================
// t.me/imguisource_bot | t.me/ImGui_Source_FIXNEY (ImGui Source) | t.me/il2cpp_src (shit src 🧨)
// ================================================================================

// Skin catalog for the Skins page: weapons -> skins (name, rarity colour, StatTrak flag, icon). Read from `espfull_skins.pak`, built by
// tools/build_skin_pack.py from screenshots of the original menu (names and rarity colours are read off the original's catalog; icons are crops of it).
#pragma once
#include <GLES3/gl3.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace nuar {

struct SkinEntry {
    std::string name;
    bool st = false;
    uint8_t bar[3] = {0, 0, 0}, bg[3] = {21, 21, 23};
    uint32_t jpg_off = 0, jpg_len = 0;
    uint32_t def_id = 0;      // catalog metadata; zero does not establish a definition
};
struct WeaponEntry {
    std::string name;
    uint32_t icon_off = 0, icon_len = 0;
    std::vector<SkinEntry> skins;
};

class SkinData {
public:
    bool load(const std::string& path);
    bool loaded() const { return !weapons_.empty(); }
    const std::vector<WeaponEntry>& weapons() const { return weapons_; }
    // Local catalog selection only. Invalid indexes do not select another card.
    static const SkinEntry* selected(const WeaponEntry& group, float index);
    void begin_frame(uint64_t now_ms) { now_ = now_ms; }
    // Texture for an image inside the pack (decoded on first use, evicted when unused for a while). 0 if it cannot be decoded.
    GLuint texture(uint32_t off, uint32_t len, int* w = nullptr, int* h = nullptr);
    void frame_end(uint64_t now_ms);   // evicts textures not used for ~4 s
    void drop_textures();              // GL context was recreated
private:
    struct Tex { GLuint id = 0; int w = 0, h = 0; uint64_t last_ms = 0; };
    std::vector<uint8_t> blob_;
    std::vector<WeaponEntry> weapons_;
    std::unordered_map<uint32_t, Tex> tex_;
    uint64_t now_ = 0;
};

}  // namespace nuar
