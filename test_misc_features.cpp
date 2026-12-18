
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

#include "core/misc_features.h"

#include <cassert>
#include <cstdio>
#include <map>

using namespace misc;

int main() {
    // 1. Fake Name UTF-16 formatting (default, custom UTF-8 Cyrillic, color tag)
    {
        FakeNameConfig cfg;
        assert(format_fake_name_utf16(cfg).empty());
        cfg.enabled = true;
        cfg.text = "@NuarDLC";
        auto u16 = format_fake_name_utf16(cfg);
        assert(u16.size() == 8 && u16[0] == '@' && u16[7] == 'C');

        cfg.color_enabled = true;
        cfg.color = {1.0f, 0.0f, 0.5f, 1.0f};
        cfg.text = "Тест";
        auto colored = format_fake_name_utf16(cfg);
        // "<color=#FF0080>" (15) + "Тест" (4 Cyrillic BMP chars) + "</color>" (8) = 27
        assert(colored.size() == 27 && colored[0] == '<' && colored[8] == 'F' && colored[15] == 0x0422);
    }

    // 2. Fake Ping value computation + sub_2759084 list patching
    {
        FakePingConfig pcfg;
        pcfg.enabled = true; pcfg.mode = 0; pcfg.ms = 42;
        assert(compute_fake_ping(pcfg, 1) == 42);
        pcfg.ms = 999;
        assert(compute_fake_ping(pcfg, 1) == 500);
        pcfg.mode = 1; pcfg.ms = 50;
        for (uint64_t k = 0; k < 50; ++k) {
            const uint32_t v = compute_fake_ping(pcfg, k);
            assert(v >= 38 && v <= 62);
        }

        // FakePingState: 1-second xorshift64* sample hold + outbound/scoreboard sync (Nuar sub_2758F3C/sub_27585EC/sub_2758898)
        FakePingState ps;
        pcfg.mode = 0; pcfg.ms = 77;
        assert(ps.next_outbound(pcfg, 1000) == 77);
        assert(ps.scoreboard_ping(pcfg, 1005) == 77);
        pcfg.mode = 1; pcfg.ms = 50;
        const uint32_t s0 = ps.next_outbound(pcfg, 2000);
        assert(s0 >= 38 && s0 <= 62);
        assert(ps.next_outbound(pcfg, 2500) == s0);   // held within 1000 ms window
        assert(ps.scoreboard_ping(pcfg, 2999) == s0); // scoreboard matches outbound ClientPacket
        const uint32_t s1 = ps.next_outbound(pcfg, 3000);
        assert(s1 >= 38 && s1 <= 62);
        assert(ps.scoreboard_ping(pcfg, 3010) == s1);

        std::map<uint64_t, uint8_t> u8;
        std::map<uint64_t, uint32_t> u32;
        std::map<uint64_t, uint64_t> u64;
        auto r8 = [&](uint64_t a, uint8_t& o) { auto i = u8.find(a); if (i == u8.end()) return false; o = i->second; return true; };
        auto r32 = [&](uint64_t a, uint32_t& o) { auto i = u32.find(a); if (i == u32.end()) return false; o = i->second; return true; };
        auto r64 = [&](uint64_t a, uint64_t& o) { auto i = u64.find(a); if (i == u64.end()) return false; o = i->second; return true; };
        auto w32 = [&](uint64_t a, uint32_t v) { u32[a] = v; return true; };

        const uint64_t list = 0x500000100ull, items = 0x500000200ull;
        u64[list + kListItemsOffset] = items;
        u32[list + kListSizeOffset] = 3;
        u64[items + kArrayLengthOffset] = 4;
        for (uint32_t i = 0; i < 3; ++i) {
            const uint64_t e = items + kArrayFirstElemOffset + uint64_t(i) * kStatStride;
            u8[e + kStatIsLocalOffset] = (i == 1) ? 1 : 0;
            u32[e + kStatPingOffset] = 99;
        }
        assert(patch_player_stat_list(list, 15, r8, r32, r64, w32));
        assert(u32[items + kArrayFirstElemOffset + 0 * kStatStride + kStatPingOffset] == 99);
        assert(u32[items + kArrayFirstElemOffset + 1 * kStatStride + kStatPingOffset] == 15);
        assert(u32[items + kArrayFirstElemOffset + 2 * kStatStride + kStatPingOffset] == 99);

        // Two local players -> reject (exact sub_2759084 cbz x16 check)
        u8[items + kArrayFirstElemOffset + 2 * kStatStride + kStatIsLocalOffset] = 1;
        assert(!patch_player_stat_list(list, 7, r8, r32, r64, w32));
        assert(u32[items + kArrayFirstElemOffset + 1 * kStatStride + kStatPingOffset] == 15);

        // Invalid IsLocalPlayer > 1 -> reject
        u8[items + kArrayFirstElemOffset + 2 * kStatStride + kStatIsLocalOffset] = 2;
        assert(!patch_player_stat_list(list, 7, r8, r32, r64, w32));
    }

    // 3. Autoaccept controller (td+0x50 -> view+0xA0 -> Button.Press)
    {
        struct FakeAutoApi {
            std::map<uint64_t, uint64_t> u64;
            std::map<uint64_t, bool> dead;
            int presses = 0;
            uint64_t last_btn = 0;
            bool alive(uint64_t o) const { return o > 0x100000000ull && (o & 7) == 0 && !dead.count(o); }
            bool read_u64(uint64_t a, uint64_t& o) const { auto i = u64.find(a); if (i == u64.end()) return false; o = i->second; return true; }
            void press_button(uint64_t b) { ++presses; last_btn = b; }
        };
        FakeAutoApi api;
        const uint64_t td1 = 0x600000100ull, td2 = 0x600000180ull, view = 0x600000200ull, btn = 0x600000300ull;
        api.u64[td1 + kTdViewOffset] = view;
        api.u64[td2 + kTdViewOffset] = view;
        api.u64[view + kConfirmButtonOffset] = btn;

        AutoAcceptController<FakeAutoApi> aa;
        assert(!aa.on_popup(td1, false, api) && api.presses == 0);
        assert(aa.on_popup(td1, true, api) && api.presses == 1 && api.last_btn == btn);
        // Same popup instance -> does not double-press
        assert(!aa.on_popup(td1, true, api) && api.presses == 1);
        // New popup instance -> presses again
        assert(aa.on_popup(td2, true, api) && api.presses == 2);
        // Disable resets last_pressed; re-enabling allows pressing again
        assert(!aa.on_popup(td2, false, api));
        assert(aa.on_popup(td2, true, api) && api.presses == 3);
    }

    std::puts("misc features tests passed (fake_name UTF-16, fake_ping sub_2759084, autoaccept)");
    return 0;
}
