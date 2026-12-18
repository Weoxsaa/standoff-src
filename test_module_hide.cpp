
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "platform/module_hide.h"

#include <cassert>
#include <cstdio>
#include <sys/mman.h>

#if defined(__ANDROID__) || defined(__linux__)
#include <elf.h>
#else
#ifndef PT_PHDR
#define PT_PHDR 6
#endif
#ifndef PT_LOAD
#define PT_LOAD 1
#endif
#ifndef PT_DYNAMIC
#define PT_DYNAMIC 2
#endif
#ifndef PF_X
#define PF_X 1
#endif
#ifndef PF_W
#define PF_W 2
#endif
#ifndef PF_R
#define PF_R 4
#endif
#endif

int main() {
    using platform::PhdrSegmentInput;
    using platform::RemapPlan;

    // 1. Standard 4KB-aligned ELF with R, RX, RW segments and a gap.
    {
        const uintptr_t base = 0x7000000000ULL;
        const std::vector<PhdrSegmentInput> phdrs = {
            {PT_PHDR, PF_R, 0x40, 0x180},
            {PT_LOAD, PF_R, 0x0, 0x1200},
            {PT_LOAD, PF_R | PF_X, 0x2000, 0x3500},
            {PT_LOAD, PF_R | PF_W, 0x7000, 0x800},
            {PT_DYNAMIC, PF_R | PF_W, 0x7100, 0x200},
        };
        RemapPlan plan;
        std::string why;
        assert(platform::build_remap_plan(base, phdrs, 4096, plan, why));
        assert(plan.module_base == base);
        assert(plan.span_start == base);
        assert(plan.span_size == 0x8000);
        assert(plan.elf_header_erase_offset == 0);
        assert(plan.elf_header_erase_size == 64);
        assert(plan.segments.size() == 3);
        assert(plan.segments[0].addr == base + 0x0000 && plan.segments[0].len == 0x2000 && plan.segments[0].prot == PROT_READ);
        assert(plan.segments[1].addr == base + 0x2000 && plan.segments[1].len == 0x4000 && plan.segments[1].prot == (PROT_READ | PROT_EXEC));
        assert(plan.segments[2].addr == base + 0x7000 && plan.segments[2].len == 0x1000 && plan.segments[2].prot == (PROT_READ | PROT_WRITE));
        assert(plan.mprotect_ranges.size() == 4);
        assert(plan.mprotect_ranges[2].addr == base + 0x6000 && plan.mprotect_ranges[2].len == 0x1000 && plan.mprotect_ranges[2].prot == PROT_NONE);
        assert(plan.mprotect_ranges[3].addr == base + 0x7000 && plan.mprotect_ranges[3].len == 0x1000 && plan.mprotect_ranges[3].prot == (PROT_READ | PROT_WRITE));
    }

    // 2. 16KB page size (Android 15/16 devices) merging adjacent/overlapping segments.
    {
        const uintptr_t base = 0x7100000000ULL;
        const std::vector<PhdrSegmentInput> phdrs = {
            {PT_LOAD, PF_R, 0x0, 0x1000},
            {PT_LOAD, PF_R | PF_X, 0x1000, 0x2000},
            {PT_LOAD, PF_R | PF_W, 0x8000, 0x1000},
        };
        RemapPlan plan;
        std::string why;
        assert(platform::build_remap_plan(base, phdrs, 16384, plan, why));
        assert(plan.segments.size() == 2);
        assert(plan.segments[0].addr == base && plan.segments[0].len == 16384);
        assert(plan.segments[0].prot == (PROT_READ | PROT_EXEC));
        assert(plan.segments[1].addr == base + 32768 && plan.segments[1].len == 16384);
        assert(plan.segments[1].prot == (PROT_READ | PROT_WRITE));
        assert(plan.mprotect_ranges.size() == 3);
        assert(plan.mprotect_ranges[1].addr == base + 16384 && plan.mprotect_ranges[1].len == 16384 && plan.mprotect_ranges[1].prot == PROT_NONE);
    }

    // 3. Invalid page sizes and empty/overflowing phdrs are rejected cleanly.
    {
        RemapPlan plan;
        std::string why;
        assert(!platform::build_remap_plan(0x1000, {}, 0, plan, why));
        assert(!platform::build_remap_plan(0x1000, {}, 4095, plan, why));
        assert(!platform::build_remap_plan(0x1000, {}, 4096, plan, why));
        assert(!platform::build_remap_plan(0xFFFFFFFFFFFFF000ULL, {{PT_LOAD, PF_R, 0x2000, 0x1000}}, 4096, plan, why));
    }

    std::printf("module_hide tests passed\n");
    return 0;
}
