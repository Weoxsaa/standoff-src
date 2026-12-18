
// ================================================================================
// Bot: @imguisource_bot
// Channel #1: @ImGui_Source_FIXNEY | ImGui Source
// Channel #2: @il2cpp_src | shit src 🧨
// ================================================================================

// WeaponId.Raw (u8) -> display name for the ESP. Ids come from data/skin_definitions.tsv (the `weapon_id` column of every skin definition of that weapon,
// 1333 rows checked against Nuar's whitelist, see docs/NUAR_SKINCHANGER.md); names are the asset prefixes of those definitions.
// Ids that no skin definition mentions (default knife 70 is confirmed on the phone: clip 0 / reserve 0; bomb, defuser, ...) are not in the table:
// nullptr = unknown, the caller shows nothing instead of a made-up name.
#pragma once
#include <cstdint>

namespace game {

inline const char* weapon_name(uint8_t id) {
    switch (id) {
        case 11: return "G22";        case 12: return "USP";        case 13: return "P350";       case 15: return "Deagle";
        case 16: return "Tec-9";      case 17: return "Five-SeveN"; case 18: return "Berettas";
        case 32: return "UMP45";      case 33: return "Akimbo Uzi"; case 34: return "MP7";       case 35: return "P90";
        case 36: return "MP5";        case 37: return "MAC-10";
        case 42: return "VAL";        case 43: return "M4A1";       case 44: return "AKR";       case 45: return "AKR12";
        case 46: return "M4";         case 47: return "M16";        case 48: return "FAMAS";     case 49: return "FN FAL";
        case 51: return "AWM";        case 52: return "M40";        case 53: return "M110";      case 54: return "Mallard";
        case 62: return "SM1014";     case 63: return "FabM";       case 64: return "M60";       case 65: return "SPAS";
        case 70: return "Knife";      case 71: return "Bayonet";    case 72: return "Karambit";  case 73: return "J-Kommando";
        case 75: return "Butterfly";  case 77: return "Flip Knife"; case 78: return "Kunai";     case 79: return "Scorpion";
        case 80: return "Tanto";      case 81: return "Dagger";     case 82: return "Kukri";     case 83: return "Stiletto";
        case 85: return "Mantis";     case 86: return "Fang";       case 88: return "Sting";     case 123: return "Knife";
        case 91: return "HE";         case 92: return "Smoke";      case 93: return "Flash";     case 94: return "Molotov";
        case 95: return "Thermite";
        default: return nullptr;
    }
}

inline bool is_knife_weapon(uint8_t id) {
    switch (id) {
        case 70: case 71: case 72: case 73: case 75: case 77: case 78: case 79:
        case 80: case 81: case 82: case 83: case 85: case 86: case 88: case 123:
            return true;
        default:
            return false;
    }
}

}  // namespace game
