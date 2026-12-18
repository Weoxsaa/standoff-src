
// ================================================================================
// Оригинал опубликован в @imguisource_bot
// TG: ImGui Source - @ImGui_Source_FIXNEY
// TG: shit src 🧨 - @il2cpp_src
// ================================================================================

#include "misc_features.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <mutex>
#include <sys/uio.h>
#include <unistd.h>

#include <shadowhook.h>

#include "../build_config.h"
#include "../core/misc_features.h"
#include "../platform/log.h"
#include "../platform/module.h"

namespace game {
namespace {

struct PublishedMisc {
    bool autoaccept = false;
    misc::FakePingConfig ping{};
    misc::FakeNameConfig name{};
};

std::shared_ptr<const PublishedMisc> g_cfg;
std::mutex g_ping_mu;
misc::FakePingState g_ping_state;
thread_local bool t_in_fake_name = false;
thread_local bool t_in_fake_ping = false;
thread_local bool t_in_fake_ping_packet = false;

using FakePingPacketFn = void (*)(void* self, void* stream, void* resolver, void* client_packet, const void* method);
using FakePingFn = void (*)(void* self, void* list, uint8_t team, uint8_t flag, const void* method);
using FakeNameFn = void* (*)(void* conn_data, const void* method);
using FastAllocStrFn = void* (*)(int32_t length, const void* method);
using MatchConfirmFn = void (*)(void* self, void* state, const void* method);
using ButtonPressFn = void (*)(void* button, const void* method);

FakePingPacketFn orig_fake_ping_packet = nullptr;
FakePingFn orig_fake_ping = nullptr;
FakeNameFn orig_fake_name = nullptr;
FastAllocStrFn fast_alloc_str = nullptr;
MatchConfirmFn orig_confirm_start = nullptr;
MatchConfirmFn orig_confirm_update = nullptr;
ButtonPressFn button_press = nullptr;

void* stub_fake_ping_packet = nullptr;
void* stub_fake_ping = nullptr;
void* stub_fake_name = nullptr;
void* stub_confirm_start = nullptr;
void* stub_confirm_update = nullptr;

uint64_t monotonic_ms() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

bool write_u32_safe(uint64_t address, uint32_t value) {
    iovec local{&value, sizeof value};
    iovec remote{reinterpret_cast<void*>(static_cast<uintptr_t>(address)), sizeof value};
    return process_vm_writev(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(sizeof value);
}

// Mirrors Nuar sub_27585EC (registry 21, qnv.Write): copies 40-byte ClientPacket onto stack, replaces Ping (+4), calls orig.
void hk_fake_ping_packet(void* self, void* stream, void* resolver, void* client_packet, const void* method) {
    const auto cfg = std::atomic_load(&g_cfg);
    if (!cfg || !cfg->ping.enabled || !client_packet || t_in_fake_ping_packet) {
        orig_fake_ping_packet(self, stream, resolver, client_packet, method);
        return;
    }
    t_in_fake_ping_packet = true;
    alignas(16) uint8_t packet_copy[build::kClientPacketSize] = {};
    if (platform::read_bytes(reinterpret_cast<uintptr_t>(client_packet), packet_copy, sizeof packet_copy)) {
        uint32_t ping = 0;
        {
            std::lock_guard<std::mutex> lock(g_ping_mu);
            ping = g_ping_state.next_outbound(cfg->ping, monotonic_ms());
        }
        std::memcpy(packet_copy + build::kClientPacketPing, &ping, sizeof ping);
        orig_fake_ping_packet(self, stream, resolver, packet_copy, method);
    } else {
        orig_fake_ping_packet(self, stream, resolver, client_packet, method);
    }
    t_in_fake_ping_packet = false;
}

// Mirrors Nuar sub_2758898 (registry 22, pje.gvez): calls orig first, then patches local PlayerStatisticData.Ping (+8).
void hk_fake_ping(void* self, void* list, uint8_t team, uint8_t flag, const void* method) {
    const auto cfg = std::atomic_load(&g_cfg);
    if (!cfg || !cfg->ping.enabled || t_in_fake_ping) {
        orig_fake_ping(self, list, team, flag, method);
        return;
    }
    t_in_fake_ping = true;
    orig_fake_ping(self, list, team, flag, method);
    if (list) {
        uint32_t ping = 0;
        {
            std::lock_guard<std::mutex> lock(g_ping_mu);
            ping = g_ping_state.scoreboard_ping(cfg->ping, monotonic_ms());
        }
        misc::patch_player_stat_list(
            reinterpret_cast<uint64_t>(list), ping,
            [](uint64_t a, uint8_t& o) { return platform::read_bytes(static_cast<uintptr_t>(a), &o, 1); },
            [](uint64_t a, uint32_t& o) { return platform::read_bytes(static_cast<uintptr_t>(a), &o, 4); },
            [](uint64_t a, uint64_t& o) { return platform::read_u64(static_cast<uintptr_t>(a), o); },
            write_u32_safe);
    }
    t_in_fake_ping = false;
}

void* hk_fake_name(void* conn_data, const void* method) {
    const auto cfg = std::atomic_load(&g_cfg);
    if (!cfg || !cfg->name.enabled || !conn_data || !fast_alloc_str || t_in_fake_name) {
        return orig_fake_name(conn_data, method);
    }
    t_in_fake_name = true;
    void* result = nullptr;
    const auto utf16 = misc::format_fake_name_utf16(cfg->name);
    if (!utf16.empty()) {
        void* managed_str = fast_alloc_str(static_cast<int32_t>(utf16.size()), nullptr);
        if (view::managed_pointer(reinterpret_cast<uint64_t>(managed_str))) {
            std::memcpy(reinterpret_cast<uint8_t*>(managed_str) + 20, utf16.data(), utf16.size() * sizeof(uint16_t));
            // Copy 32-byte ConnectionUserData onto stack and swap NickName (+0) without mutating caller's struct.
            uint64_t copy[4] = {};
            if (platform::read_bytes(reinterpret_cast<uintptr_t>(conn_data), copy, sizeof copy)) {
                copy[0] = reinterpret_cast<uint64_t>(managed_str);
                result = orig_fake_name(copy, method);
                t_in_fake_name = false;
                return result;
            }
        }
    }
    result = orig_fake_name(conn_data, method);
    t_in_fake_name = false;
    return result;
}

struct AutoAcceptApi {
    bool alive(uint64_t o) const {
        return view::unity_alive(o, [](uint64_t a, uint64_t& out) { return platform::read_u64(static_cast<uintptr_t>(a), out); });
    }
    bool read_u64(uint64_t a, uint64_t& o) const { return platform::read_u64(static_cast<uintptr_t>(a), o); }
    void press_button(uint64_t btn) const {
        if (button_press) button_press(reinterpret_cast<void*>(btn), nullptr);
    }
};

misc::AutoAcceptController<AutoAcceptApi> g_autoaccept;

void maybe_autoaccept(void* self) {
    const auto cfg = std::atomic_load(&g_cfg);
    AutoAcceptApi api;
    g_autoaccept.on_popup(reinterpret_cast<uint64_t>(self), cfg && cfg->autoaccept, api);
}

void hk_confirm_start(void* self, void* state, const void* method) {
    orig_confirm_start(self, state, method);
    maybe_autoaccept(self);
}

void hk_confirm_update(void* self, void* state, const void* method) {
    orig_confirm_update(self, state, method);
    maybe_autoaccept(self);
}

void* hook(uintptr_t base, uint64_t rva, void* handler, void** original, const char* name) {
    void* stub = shadowhook_hook_func_addr(reinterpret_cast<void*>(base + rva), handler, original);
    if (!stub) LOGE("misc features: %s hook failed: %s", name, shadowhook_to_errmsg(shadowhook_get_errno()));
    return stub;
}

}  // namespace

bool install_misc_features(uintptr_t base) {
    if (!base) return false;
    if (stub_fake_ping_packet || stub_fake_ping || stub_fake_name || stub_confirm_start) return true;
    fast_alloc_str = reinterpret_cast<FastAllocStrFn>(base + build::kString_FastAllocate);
    button_press = reinterpret_cast<ButtonPressFn>(base + build::kButton_Press);
    stub_fake_ping_packet = hook(base, build::kHookFakePingPacket, reinterpret_cast<void*>(hk_fake_ping_packet), reinterpret_cast<void**>(&orig_fake_ping_packet), "qnv.Write");
    stub_fake_ping = hook(base, build::kHookFakePing, reinterpret_cast<void*>(hk_fake_ping), reinterpret_cast<void**>(&orig_fake_ping), "pje.gvez");
    stub_fake_name = hook(base, build::kHookFakeName, reinterpret_cast<void*>(hk_fake_name), reinterpret_cast<void**>(&orig_fake_name), "tbs.vfkd");
    stub_confirm_start = hook(base, build::kHookMatchConfirmStart, reinterpret_cast<void*>(hk_confirm_start), reinterpret_cast<void**>(&orig_confirm_start), "td.OnStart");
    stub_confirm_update = hook(base, build::kHookMatchConfirmUpdate, reinterpret_cast<void*>(hk_confirm_update), reinterpret_cast<void**>(&orig_confirm_update), "td.kwu");
    LOGI("misc features installed: fake_ping=%p/%p fake_name=%p autoaccept=%p/%p",
         stub_fake_ping_packet, stub_fake_ping, stub_fake_name, stub_confirm_start, stub_confirm_update);
    return stub_fake_ping_packet || stub_fake_ping || stub_fake_name || stub_confirm_start || stub_confirm_update;
}

void publish_misc_features(const MiscFeaturesConfig& c) {
    auto next = std::make_shared<PublishedMisc>();
    next->autoaccept = c.autoaccept;
    next->ping = {c.fake_ping_enabled, c.fake_ping_mode, c.fake_ping_ms};
    next->name = {c.fake_name_enabled, c.fake_name_color_on, c.fake_name_color, c.fake_name_text};
    std::atomic_store(&g_cfg, std::shared_ptr<const PublishedMisc>(std::move(next)));
}

}  // namespace game
