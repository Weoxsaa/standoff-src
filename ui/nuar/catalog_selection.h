
// ================================================================================
// Do not re-upload without credits:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include <string>
#include <map>
#include <unordered_set>
#include <vector>
#include "skin_data.h"
#include "store.h"

namespace nuar {
// A catalog choice is not an equipped item. No application backend is present.
enum class CatalogChoiceStatus { NoSelection, InvalidSelection, MissingDefinition, LocalOnly };
CatalogChoiceStatus catalog_choice_status(const WeaponEntry& group, float index);
bool select_catalog_card(const WeaponEntry& group, Store& store, size_t original_index);
// These are catalog display categories, NOT Standoff 2 inventory slots.
enum class LocalSlotKind { Unsupported, Weapon, Knife, Throwable, Gloves, AgentT, AgentCT };
LocalSlotKind local_slot_kind(const std::string& group);
struct LocalCatalogSlot { LocalSlotKind kind; std::string group; };
struct PreviewChoice { std::string name; bool stattrak = false; };
enum class PreviewResult { AppliedInPreview, NoSelection, InvalidChoice, IncompatibleSlot, MissingDefinition, UnverifiedDefinition, InterfaceUnavailable, Rejected };
// In-memory test/demo adapter. Never receives a game handle or calls an external interface.
class LocalPreviewLoadout {
public:
    void switch_profile(std::string name) { profile_ = std::move(name); }
    void accept_changes(bool yes) { accepting_ = yes; }
    bool set(const std::string& group, const PreviewChoice& choice);
    const PreviewChoice* get(const std::string& group) const;
private:
    std::string profile_ = "default";
    bool accepting_ = true;
    std::map<std::string, std::map<std::string, PreviewChoice>> profiles_;
};
PreviewResult apply_catalog_preview(const LocalCatalogSlot& slot, const WeaponEntry& group, float index,
                                    const std::unordered_set<uint32_t>& local_definitions, LocalPreviewLoadout* adapter);
// Persistent local catalog selection. Identity is independent of card ordering.
std::string dump_catalog_selection(const std::vector<WeaponEntry>& groups, const Store& store);
bool restore_catalog_selection(const std::vector<WeaponEntry>& groups, Store& store, const std::string& line);
// Identity-aware documents must not fall back to ordinal values when records are missing.
size_t restore_catalog_selections(const std::vector<WeaponEntry>& groups, Store& store, const std::vector<std::string>& lines);
}
