
// ================================================================================
// Телеграм экосистема:
// - Бот: t.me/imguisource_bot
// - Канал 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
// - Канал 2: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace platform {

struct PhdrSegmentInput {
    uint32_t type = 0;
    uint32_t flags = 0;
    uint64_t vaddr = 0;
    uint64_t memsz = 0;
};

struct RemapSegment {
    uintptr_t addr = 0;
    size_t len = 0;
    int prot = 0;
    int pad = 0;
};

struct RemapPlan {
    uintptr_t module_base = 0;
    uintptr_t span_start = 0;
    size_t span_size = 0;
    size_t elf_header_erase_offset = 0;
    size_t elf_header_erase_size = 0;
    std::vector<RemapSegment> segments;         // PT_LOAD segments (copied via memcpy)
    std::vector<RemapSegment> mprotect_ranges;  // PT_LOAD segments + PROT_NONE gaps
};

// Computes a page-aligned anonymous-remap plan for PT_LOAD segments of an ELF module.
// Pure logic, testable on host without touching process memory.
bool build_remap_plan(uintptr_t dlpi_addr,
                      const std::vector<PhdrSegmentInput>& phdrs,
                      size_t page_size,
                      RemapPlan& out,
                      std::string& why);

// Remaps the caller module's own PT_LOAD segments from file-backed VMAs to anonymous
// memory at the exact same virtual addresses, erases the ELF header magic, and clears
// VMA names. Must be called before installing hooks or spawning worker threads.
bool hide_self_mappings(std::string& why);

}  // namespace platform
