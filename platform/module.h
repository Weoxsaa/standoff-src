
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include <cstdint>
#include <string>

namespace platform {

struct Module {
    uintptr_t base = 0;     // load bias: RVA + base = address
    uint64_t extent = 0;    // highest PT_LOAD vaddr + memsz
    std::string path;       // as seen in /proc/self/maps
};

bool find_module(const char* file_name, Module& out);
bool readable(uintptr_t addr, size_t len);                 // process_vm_readv on ourselves: never faults
bool read_u64(uintptr_t addr, uint64_t& out);
bool read_bytes(uintptr_t addr, void* dst, size_t len);
// Identity check of the game build: image extent, SHA-256 of the file when it is a plain file, and prologues of every used function.
bool verify_build(const Module& m, std::string& why, bool tolerate_trampolines = false);

}  // namespace platform
