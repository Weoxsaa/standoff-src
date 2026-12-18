
// ================================================================================
// TG: @imguisource_bot | @ImGui_Source_FIXNEY | @il2cpp_src
// ================================================================================

#pragma once

#include "build_config.h"
#include "net_world.h"

namespace game {

struct SmokeService {
    enum Kind { Unavailable, VolumeQuery, Clear } kind = Unavailable;
    uintptr_t object = 0;
};

// Static derivation from this build's afd/dsu/lrc/ylh declarations. No heap scan
// or assumed class addresses. Missing, foreign or incomplete systems fail closed.
inline SmokeService find_smoke_service(const net::NetReader& memory, uintptr_t pawn) {
    uintptr_t store = 0, array = 0;
    uint64_t count = 0;
    std::string name;
    if (!memory.read_ptr(pawn + build::kAfd_SystemStore,store)
        || !memory.class_name(store,name) || name != "hoe"
        || !memory.read_ptr(store + build::kDsu_SystemsArray,array)
        || !memory.read_u64(array + memory.layout().array_length,count)
        || count > 256) return {};
    std::vector<uint64_t> systems(static_cast<size_t>(count));
    if (count && !memory.read_bytes(array + memory.layout().array_data,systems.data(),systems.size()*8)) return {};
    for (uintptr_t system : systems) {
        if (!memory.class_name(system,name)) continue;
        uint32_t field = 0;
        if (name == "tfk") field = build::kLrc_SmokeService;
        else if (name == "opd") field = build::kYlh_SmokeService;
        else continue;
        uintptr_t owner = 0, service = 0, query = 0;
        if (!memory.read_ptr(system + build::kAim_SystemPawn,owner) || owner != pawn
            || !memory.read_ptr(system + field,service) || !memory.class_name(service,name)) continue;
        // dmw.omta is literally MOV w0,wzr; RET (game RVA 0xA488CE4).
        if (name == "dmw") return {SmokeService::Clear,service};
        if (name == "syz" && memory.read_ptr(service + build::kSim_SmokeQuery,query))
            return {SmokeService::VolumeQuery,service};
    }
    return {};
}

}  // namespace game
