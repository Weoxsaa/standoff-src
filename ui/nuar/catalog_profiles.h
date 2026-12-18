
// ================================================================================
// TG: @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#pragma once
#include <array>
#include <cstdint>
#include <unordered_map>
#include <string_view>
#include "catalog_selection.h"

namespace nuar {
// Local catalog browsing profiles, independent of game and Aim profiles.
// The only applied state is an in-memory image/catalog preview.
// A selected card that has a game weapon id: what the in-game hook should report for that weapon.
struct AppliedSkin { uint8_t weapon; uint32_t definition; };
struct AppliedCharacter { uint32_t gloves = 0, agent_t = 0, agent_ct = 0; };
class CatalogProfiles {
public:
    static constexpr size_t count = 3;
    size_t active() const { return active_; }
    bool load_metadata(std::string_view text);
    bool metadata_ready() const { return metadata_ready_; }
    void accept_preview_changes(bool yes) { accepting_ = yes; }
    void refresh(const std::vector<WeaponEntry>& groups, const Store& store);
    bool switch_to(size_t next, const std::vector<WeaponEntry>& groups, Store& store);
    PreviewResult choose(const std::vector<WeaponEntry>& groups, const WeaponEntry& group, size_t index, Store& store);
    PreviewResult status(const WeaponEntry& group, const Store& store) const;
    const PreviewChoice* preview(const std::string& group) const { return preview_.get(group); }
    // Weapon/knife choices that passed validation and whose definition has a weapon id in the metadata; one entry per weapon id
    // (the first group wins a conflict). `revision()` changes on every refresh, so a consumer can republish only when needed.
    const std::vector<AppliedSkin>& applied() const { return applied_; }
    const AppliedCharacter& applied_character() const { return character_; }
    uint64_t revision() const { return revision_; }
    std::string serialize(const std::vector<WeaponEntry>& groups, const Store& store) const;
    // Empty records mean a legacy document; keep its already-restored selection in profile 0.
    // Invalid version/header clears all local selections rather than falling back to ordinal IDs.
    bool restore(const std::vector<std::string>& records, const std::vector<WeaponEntry>& groups, Store& store);
    // Shared by the menu and standalone integration tests. Does not load unrelated settings.
    bool restore_document(const std::string& document, const std::vector<WeaponEntry>& groups, Store& store);
private:
    PreviewResult validate_choice(const WeaponEntry& group, float index) const;
    size_t active_ = 0;
    std::array<std::vector<std::string>, count> saved_{};
    std::unordered_set<uint32_t> definitions_;
    std::unordered_map<uint32_t, uint8_t> weapon_of_;   // definition id -> game weapon id (only where the metadata gives one in 1..255)
    std::vector<AppliedSkin> applied_;
    AppliedCharacter character_{};
    uint64_t revision_ = 0;
    bool metadata_ready_ = false;
    bool accepting_ = true;
    LocalPreviewLoadout preview_;
};
const char* catalog_preview_message(PreviewResult result);
}
