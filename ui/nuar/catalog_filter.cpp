
// ================================================================================
// [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
// ================================================================================

#include "catalog_filter.h"
#include <string>

namespace nuar {
namespace {
// Case folding for the Latin and Cyrillic names in the local catalog.
std::string fold(std::string_view s) {
    std::string result;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char a = s[i];
        if (a >= 'A' && a <= 'Z') { result += char(a + 32); continue; }
        if (a == 0xd0 && i + 1 < s.size()) {
            unsigned char b = s[i+1];
            if (b >= 0x90 && b <= 0x9f) { result += char(0xd0); result += char(b+0x20); ++i; continue; }
            if (b >= 0xa0 && b <= 0xaf) { result += char(0xd1); result += char(b-0x20); ++i; continue; }
            if (b == 0x81) { result += char(0xd1); result += char(0x91); ++i; continue; }
        }
        result += char(a);
    }
    return result;
}
}
bool group_matches(const WeaponEntry& group, CatalogGroup filter) {
    const bool glove = group.name == "Перчатки";
    const bool agent = group.name == "Агент Т" || group.name == "Агент СТ";
    switch (filter) {
        case CatalogGroup::All: return true;
        case CatalogGroup::Weapons: return !glove && !agent;
        case CatalogGroup::Gloves: return glove;
        case CatalogGroup::Agents: return agent;
    }
    return false;
}
bool card_matches(const SkinEntry& card, std::string_view query, CatalogVariant filter) {
    if (filter == CatalogVariant::Normal && card.st) return false;
    if (filter == CatalogVariant::StatTrak && !card.st) return false;
    return query.empty() || fold(card.name).find(fold(query)) != std::string::npos;
}
}
