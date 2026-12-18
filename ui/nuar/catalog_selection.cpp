
// ================================================================================
// TG Bot: t.me/imguisource_bot
// Main Channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Reserve Channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "catalog_selection.h"
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace nuar {
LocalSlotKind local_slot_kind(const std::string& group) {
    if (group == "Knife") return LocalSlotKind::Knife;
    if (group == "Перчатки") return LocalSlotKind::Gloves;
    if (group == "Агент Т") return LocalSlotKind::AgentT;
    if (group == "Агент СТ") return LocalSlotKind::AgentCT;
    static const std::unordered_set<std::string> throwable = {"HE", "Smoke", "Flash", "Molotov", "Thermite"};
    if (throwable.count(group)) return LocalSlotKind::Throwable;
    // Explicit allowlist of displayed group names in the retained catalog.
    static const std::unordered_set<std::string> weapon = {
        "G22", "USP", "P350", "Desert Eagle", "TEC-9", "F/S", "Berettas", "UMP45", "Akimbo Uzi", "MP7", "P90", "MP5", "MAC10", "VAL", "M4A1", "AKR", "AKR12", "M4", "M16", "FAMAS", "FN FAL", "AWM", "M40", "M110", "Mallard", "SM1014", "FabM", "M60", "SPAS"
    };
    return weapon.count(group) ? LocalSlotKind::Weapon : LocalSlotKind::Unsupported;
}
bool LocalPreviewLoadout::set(const std::string& group, const PreviewChoice& choice) {
    if (!accepting_ || profile_.empty() || local_slot_kind(group) == LocalSlotKind::Unsupported || choice.name.empty()) return false;
    profiles_[profile_][group] = choice;
    return true;
}
const PreviewChoice* LocalPreviewLoadout::get(const std::string& group) const {
    const auto profile = profiles_.find(profile_);
    if (profile == profiles_.end()) return nullptr;
    const auto choice = profile->second.find(group);
    return choice == profile->second.end() ? nullptr : &choice->second;
}
PreviewResult apply_catalog_preview(const LocalCatalogSlot& slot, const WeaponEntry& group, float index,
                                    const std::unordered_set<uint32_t>& local_definitions, LocalPreviewLoadout* adapter) {
    const auto kind = local_slot_kind(group.name);
    if (kind == LocalSlotKind::Unsupported || slot.kind != kind || slot.group != group.name) return PreviewResult::IncompatibleSlot;
    if (index == -1.f) return PreviewResult::NoSelection;
    const auto* card = SkinData::selected(group,index);
    if (!card || card->name.empty()) return PreviewResult::InvalidChoice;
    // Local metadata presence is not ownership, authorization or a game slot mapping.
    if (!card->def_id) return PreviewResult::MissingDefinition;
    if (!local_definitions.count(card->def_id)) return PreviewResult::UnverifiedDefinition;
    if (!adapter) return PreviewResult::InterfaceUnavailable;
    return adapter->set(group.name, {card->name, card->st}) ? PreviewResult::AppliedInPreview : PreviewResult::Rejected;
}
CatalogChoiceStatus catalog_choice_status(const WeaponEntry& group, float index) {
    if (index == -1.f) return CatalogChoiceStatus::NoSelection;
    const auto* card = SkinData::selected(group, index);
    if (!card) return CatalogChoiceStatus::InvalidSelection;
    return card->def_id ? CatalogChoiceStatus::LocalOnly : CatalogChoiceStatus::MissingDefinition;
}
bool select_catalog_card(const WeaponEntry& group, Store& store, size_t original_index) {
    if (local_slot_kind(group.name) == LocalSlotKind::Unsupported || original_index >= group.skins.size() || group.skins[original_index].name.empty()) return false;
    auto* value = store.find("skin.sel." + group.name);
    if (!value) return false;
    value->v[0] = float(original_index);
    return true;
}

std::string dump_catalog_selection(const std::vector<WeaponEntry>& groups, const Store& store) {
    std::ostringstream out;
    for (const auto& group : groups) {
        const auto* value = store.find("skin.sel." + group.name);
        if (!value) continue;
        const auto* card = SkinData::selected(group, value->v[0]);
        out << "@skin " << std::quoted(group.name) << ' ' << (card ? 1 : 0);
        if (card) out << ' ' << std::quoted(card->name) << ' ' << int(card->st);
        out << '\n';
    }
    return out.str();
}

bool restore_catalog_selection(const std::vector<WeaponEntry>& groups, Store& store, const std::string& line) {
    std::istringstream in(line);
    std::string tag, group_name, card_name;
    int present = 0, st = 0;
    if (!(in >> tag >> std::quoted(group_name) >> present) || tag != "@skin" || (present != 0 && present != 1)) return false;
    if (present && (!(in >> std::quoted(card_name) >> st) || (st != 0 && st != 1))) return false;
    in >> std::ws;
    if (!in.eof()) return false;
    for (const auto& group : groups) {
        if (group.name != group_name) continue;
        if (local_slot_kind(group.name) == LocalSlotKind::Unsupported) return false;
        auto* value = store.find("skin.sel." + group.name);
        if (!value) return false;
        // Missing or ambiguous cards are unselected, never silently substituted.
        value->v[0] = -1.f;
        if (!present) return true;
        size_t match = group.skins.size();
        for (size_t i = 0; i < group.skins.size(); ++i) {
            if (group.skins[i].name != card_name || group.skins[i].st != bool(st)) continue;
            if (match != group.skins.size()) return false;
            match = i;
        }
        if (match == group.skins.size()) return false;
        value->v[0] = float(match);
        return true;
    }
    return false;
}

size_t restore_catalog_selections(const std::vector<WeaponEntry>& groups, Store& store, const std::vector<std::string>& lines) {
    for (const auto& group : groups) if (auto* value = store.find("skin.sel." + group.name)) value->v[0] = -1.f;
    std::unordered_set<std::string> seen;
    std::unordered_set<std::string> restored;
    for (const auto& line : lines) {
        std::istringstream in(line);
        std::string tag, group;
        if (!(in >> tag >> std::quoted(group)) || tag != "@skin") continue;
        if (!seen.insert(group).second) {
            if (auto* value = store.find("skin.sel." + group)) value->v[0] = -1.f;
            restored.erase(group);
            continue;
        }
        if (restore_catalog_selection(groups, store, line)) restored.insert(group);
    }
    return restored.size();
}
}
