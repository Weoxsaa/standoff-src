
// ================================================================================
// ==================================================
//  Bot:     t.me/imguisource_bot
//  Channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
//  Channel: t.me/il2cpp_src (shit src 🧨)
// ==================================================
// ================================================================================

#include "bypass.h"
#include "transaction.hpp"
#include "profile.hpp"
#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <mutex>
namespace bypass {
namespace detail {
using namespace profile;
enum class State : int { pending, active, rejected, restart_required };
std::mutex install_mutex;
std::atomic<State> state{State::pending};
std::atomic<std::uintptr_t> mismatch{0};
std::uintptr_t installed_base = 0;
template<std::size_t N>
bool matches(internal_patch::Plan& plan, std::uintptr_t at,
             const unsigned char (&expected)[N]) {
    unsigned char actual[N]{};
    return plan.read(at, actual, N) && !std::memcmp(actual, expected, N);
}
bool patch_matches(std::uintptr_t base, const Patch& patch, bool changed) {
    std::array<std::uint32_t, 2> actual{};
    const auto bytes = patch.words * sizeof(std::uint32_t);
    return internal_patch::raw_read(base + patch.rva, actual.data(), bytes) &&
           !std::memcmp(actual.data(), (changed ? patch.after : patch.before).data(), bytes);
}
}
bool install(std::uintptr_t base,std::uint64_t extent) {
    using namespace detail;
    std::lock_guard<std::mutex> lock(install_mutex);
    const auto previous = state.load(std::memory_order_acquire);
    if (previous == State::rejected || previous == State::restart_required) return false;
    if(!base||extent<profile::minimum_extent||extent>std::numeric_limits<std::uintptr_t>::max()-base||internal_patch::current)return false;
    if (previous == State::active) {
        if (installed_base != base) return false;
        const auto applied=profile::check(base,extent,internal_patch::raw_read,true);
        if(!applied.compatible){
            mismatch.store(applied.mismatch);
            state.store(State::restart_required,std::memory_order_release);
            return false;
        }
        return true;
    }
    internal_patch::Plan plan;
    auto reject = [&](std::uintptr_t rva) {
        mismatch.store(rva);
        state.store(State::rejected, std::memory_order_release);
        return false;
    };
    const auto checked=profile::check(base,extent,internal_patch::raw_read);
    if(!checked.compatible)return reject(checked.mismatch);
    unsigned char architecture[2]{};
    if(!plan.read(base+18,architecture,2)||architecture[0]!=0xb7||architecture[1]!=0)return reject(18);
    if (!matches(plan, base, elf_identity)) return reject(0);
    if (!matches(plan, base + 0x270, build_note)) return reject(0x270);
    for (const auto& anchor : anchors) {
        std::array<std::uint32_t, 3> actual{};
        if (!plan.read(base + anchor.rva, actual.data(), sizeof(actual)) || actual != anchor.words)
            return reject(anchor.rva);
    }
    for (const auto& patch : patches) {
        std::array<std::uint32_t, 2> actual{};
        const auto bytes = patch.words * sizeof(std::uint32_t);
        if (!plan.read(base + patch.rva, actual.data(), bytes) ||
            std::memcmp(actual.data(), patch.before.data(), bytes)) return reject(patch.rva);
        if (!plan.write(base + patch.rva, patch.after.data(), bytes, true)) return reject(patch.rva);
    }
    if (!plan.commit()) {
        for (const auto& patch : patches) if (!patch_matches(base, patch, false)) {
            mismatch.store(patch.rva);
            state.store(State::restart_required, std::memory_order_release);
            return false;
        }
        return false;
    }
    for (const auto& patch : patches) if (!patch_matches(base, patch, true)) {
        mismatch.store(patch.rva);
        state.store(State::restart_required, std::memory_order_release);
        return false;
    }
    installed_base = base;
    state.store(State::active, std::memory_order_release);
    return true;
}
void report(std::FILE* output) {
    if (!output) return;
    const auto current = detail::state.load(std::memory_order_acquire);
    std::fprintf(output,"bypass_state=%d\nbypass_patches_active=%d\nbypass_mismatch_rva=0x%llx\nbypass_detection_verified=0\n",
                 int(current),current==detail::State::active?int(std::size(profile::patches)):0,
                 static_cast<unsigned long long>(detail::mismatch.load()));
}
}
