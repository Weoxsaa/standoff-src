
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

// Pure host-testable core logic for Nuar Misc features:
//   - Fake Name (tbs.vfkd, sub_275476C / sub_2754918, named.c:2887233)
//   - Fake Ping (pje.gvez, sub_27581E8 / sub_2758898 / sub_2759084, named.c:2890670..2891250)
//   - Autoaccept (td.OnStart / td.kwu -> MatchConfirmationPopupView._confirmButton.Press, sub_27500A0 / sub_2751ACC, named.c:2883781..2885120)
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "view_effects.h"

namespace misc {

// ---- Fake Name --------------------------------------------------------------------------------------------------------------------------
struct FakeNameConfig {
    bool enabled = false;
    bool color_enabled = false;
    std::array<float, 4> color{0.8f, 0.2f, 1.0f, 1.0f};
    std::string text = "@NuarDLC";
    bool operator==(const FakeNameConfig&) const = default;
};

// Formats the fake name as UTF-16 code units suitable for IL2CPP System.String (+20 bytes payload).
inline std::vector<uint16_t> format_fake_name_utf16(const FakeNameConfig& cfg) {
    if (!cfg.enabled) return {};
    const std::string& raw = cfg.text.empty() ? std::string("@NuarDLC") : cfg.text;
    std::string formatted;
    if (cfg.color_enabled) {
        auto byte = [](float v) -> unsigned {
            if (!std::isfinite(v)) return 255u;
            const float c = std::clamp(v, 0.0f, 1.0f);
            return static_cast<unsigned>(std::lround(c * 255.0f));
        };
        char hdr[32];
        std::snprintf(hdr, sizeof hdr, "<color=#%02X%02X%02X>", byte(cfg.color[0]), byte(cfg.color[1]), byte(cfg.color[2]));
        formatted = std::string(hdr) + raw + "</color>";
    } else {
        formatted = raw;
    }
    // Decode UTF-8 into UTF-16LE (BMP + surrogate pairs; capped at 128 code units).
    std::vector<uint16_t> out;
    out.reserve(formatted.size());
    size_t i = 0;
    while (i < formatted.size() && out.size() < 128) {
        const uint8_t c = static_cast<uint8_t>(formatted[i]);
        uint32_t cp = 0;
        if (c < 0x80) {
            cp = c; i += 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < formatted.size()) {
            cp = ((c & 0x1Fu) << 6) | (static_cast<uint8_t>(formatted[i + 1]) & 0x3Fu);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < formatted.size()) {
            cp = ((c & 0x0Fu) << 12) | ((static_cast<uint8_t>(formatted[i + 1]) & 0x3Fu) << 6)
                | (static_cast<uint8_t>(formatted[i + 2]) & 0x3Fu);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < formatted.size()) {
            cp = ((c & 0x07u) << 18) | ((static_cast<uint8_t>(formatted[i + 1]) & 0x3Fu) << 12)
                | ((static_cast<uint8_t>(formatted[i + 2]) & 0x3Fu) << 6)
                | (static_cast<uint8_t>(formatted[i + 3]) & 0x3Fu);
            i += 4;
        } else {
            i += 1;
            continue;
        }
        if (cp <= 0xFFFFu) {
            out.push_back(static_cast<uint16_t>(cp));
        } else if (cp <= 0x10FFFFu && out.size() + 2 <= 128) {
            cp -= 0x10000u;
            out.push_back(static_cast<uint16_t>(0xD800u + (cp >> 10)));
            out.push_back(static_cast<uint16_t>(0xDC00u + (cp & 0x3FFu)));
        }
    }
    return out;
}

// ---- Fake Ping (Nuar sub_2759084, stride 0x30, IsLocalPlayer +4, Ping +8) ---------------------------------------------------------------
inline constexpr uint64_t kListItemsOffset = 0x10;
inline constexpr uint64_t kListSizeOffset = 0x18;
inline constexpr uint64_t kArrayLengthOffset = 0x18;
inline constexpr uint64_t kArrayFirstElemOffset = 0x20;
inline constexpr uint64_t kStatStride = 0x30;
inline constexpr uint64_t kStatIsLocalOffset = 0x04;
inline constexpr uint64_t kStatPingOffset = 0x08;

struct FakePingConfig {
    bool enabled = false;
    int mode = 0;         // 0 = fixed, 1 = random jitter around ms
    uint32_t ms = 0;      // 0..500
    bool operator==(const FakePingConfig&) const = default;
};

inline uint32_t compute_fake_ping(const FakePingConfig& cfg, uint64_t counter) {
    const uint32_t base = cfg.ms > 500u ? 500u : cfg.ms;
    if (cfg.mode != 1) return base;
    // Smooth deterministic jitter in [max(0, base-12), min(500, base+12)] (or [1, 50] if base == 0).
    uint64_t z = (counter * 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    const uint32_t r = static_cast<uint32_t>((z >> 32) & 0xFFFFFFFFu);
    if (base == 0) return 1u + (r % 50u);
    const int32_t delta = static_cast<int32_t>(r % 25u) - 12;
    const int32_t v = std::clamp(static_cast<int32_t>(base) + delta, 0, 500);
    return static_cast<uint32_t>(v);
}

// Mirrors Nuar sub_2758F3C / sub_27585EC / sub_2758898:
// - Fixed mode returns clamp(ms, 0, 500).
// - Random mode updates once every 1000 ms (0x3E8) using xorshift64* (0x2545F4914F6CDD1D).
// - Outbound qnv.Write caches the exact sent ping so local pje.gvez displays the same value.
class FakePingState {
public:
    uint32_t next_outbound(const FakePingConfig& cfg, uint64_t now_ms) {
        const uint32_t base = cfg.ms > 500u ? 500u : cfg.ms;
        uint32_t value = base;
        if (cfg.mode == 1) {
            if (!has_sample_ || now_ms >= next_refresh_ms_ || last_base_ != base || last_mode_ != cfg.mode) {
                if (rng_ == 0) rng_ = (now_ms & ~uint64_t(1)) ^ 0x9E3779B97F4A7C15ULL;
                if (rng_ == 0) rng_ = 1;
                rng_ ^= rng_ >> 12;
                rng_ ^= rng_ << 25;
                rng_ ^= rng_ >> 27;
                const uint64_t prod = rng_ * 0x2545F4914F6CDD1DULL;
                const uint32_t lo = base == 0 ? 1u : (base > 12u ? base - 12u : 0u);
                const uint32_t hi = base == 0 ? 50u : (base + 12u > 500u ? 500u : base + 12u);
                const uint64_t span = uint64_t(hi - lo) + 1u;
                sampled_ = lo + static_cast<uint32_t>(prod % span);
                next_refresh_ms_ = now_ms + 1000u;
                has_sample_ = true;
            }
            value = sampled_;
        }
        last_base_ = base;
        last_mode_ = cfg.mode;
        last_sent_ = value;
        has_sent_ = true;
        return value;
    }

    // Scoreboard display ping: reuses the exact ping last written to ClientPacket when fresh, else generates one.
    uint32_t scoreboard_ping(const FakePingConfig& cfg, uint64_t now_ms) {
        const uint32_t base = cfg.ms > 500u ? 500u : cfg.ms;
        if (has_sent_ && last_base_ == base && last_mode_ == cfg.mode) return last_sent_;
        return next_outbound(cfg, now_ms);
    }

    void reset() {
        has_sample_ = false;
        has_sent_ = false;
        next_refresh_ms_ = 0;
    }

private:
    uint64_t rng_ = 0;
    uint64_t next_refresh_ms_ = 0;
    uint32_t sampled_ = 0;
    uint32_t last_sent_ = 0;
    uint32_t last_base_ = 0;
    int last_mode_ = -1;
    bool has_sample_ = false;
    bool has_sent_ = false;
};

// Exact port of Nuar sub_2759084 (ARM64 0x2759084..0x275914C):
// Walks List<PlayerStatisticData>, validates count in [1..256], array_len >= count, every IsLocalPlayer in {0, 1},
// requires a UNIQUE local player entry, and writes fake_ping (u32) to entry + 0x08.
template <class ReadU8, class ReadU32, class ReadU64, class WriteU32>
bool patch_player_stat_list(uint64_t list_ptr, uint32_t fake_ping,
                            ReadU8&& read_u8, ReadU32&& read_u32, ReadU64&& read_u64, WriteU32&& write_u32) {
    if (!view::managed_pointer(list_ptr)) return false;
    uint64_t items = 0, arr_len = 0;
    uint32_t count = 0;
    if (!read_u64(list_ptr + kListItemsOffset, items) || !view::managed_pointer(items)
        || !read_u32(list_ptr + kListSizeOffset, count) || count == 0 || count > 256u
        || !read_u64(items + kArrayLengthOffset, arr_len) || arr_len < count) {
        return false;
    }
    uint64_t local_entry = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t entry = items + kArrayFirstElemOffset + uint64_t(i) * kStatStride;
        uint8_t is_local = 0;
        if (!read_u8(entry + kStatIsLocalOffset, is_local) || is_local > 1u) return false;
        if (is_local == 1u) {
            if (local_entry != 0) return false;  // sub_2759084: cbz x16 -> abort if multiple local entries
            local_entry = entry;
        }
    }
    if (!local_entry) return false;
    return write_u32(local_entry + kStatPingOffset, fake_ping);
}

// ---- Autoaccept (Nuar sub_27500A0 / sub_2751ACC: td+0x50 -> MatchConfirmationPopupView+0xA0 -> Button.Press) -------------------------
inline constexpr uint64_t kTdViewOffset = 0x50;
inline constexpr uint64_t kConfirmButtonOffset = 0xA0;

template <class Api>
class AutoAcceptController {
public:
    // Called after td.OnStart or td.kwu. Presses _confirmButton once per popup instance when enabled.
    bool on_popup(uint64_t td_ptr, bool enabled, Api& api) {
        if (!enabled || !view::managed_pointer(td_ptr)) {
            if (!enabled) last_pressed_td_ = 0;
            return false;
        }
        if (td_ptr == last_pressed_td_) return false;
        uint64_t view_ptr = 0, button = 0;
        if (!api.read_u64(td_ptr + kTdViewOffset, view_ptr) || !view::managed_pointer(view_ptr)
            || !api.read_u64(view_ptr + kConfirmButtonOffset, button) || !api.alive(button)) {
            return false;
        }
        last_pressed_td_ = td_ptr;
        api.press_button(button);
        return true;
    }

    void reset() { last_pressed_td_ = 0; }
    uint64_t last_pressed() const { return last_pressed_td_; }
private:
    uint64_t last_pressed_td_ = 0;
};

}  // namespace misc
