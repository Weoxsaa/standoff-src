
// ================================================================================
// Package distributed via @imguisource_bot
// Channel ImGui Source: @ImGui_Source_FIXNEY
// Channel shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include <string_view>
#include "skin_data.h"

namespace nuar {
enum class CatalogGroup { All, Weapons, Gloves, Agents };
enum class CatalogVariant { All, Normal, StatTrak };
bool group_matches(const WeaponEntry& group, CatalogGroup filter);
bool card_matches(const SkinEntry& card, std::string_view query, CatalogVariant filter);
}
