
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

#include "module_hide.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <limits>
#include <sys/mman.h>
#include <unistd.h>

#if defined(__ANDROID__) || defined(__linux__)
#include <elf.h>
#else
#ifndef PT_LOAD
#define PT_LOAD 1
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

#if defined(__ANDROID__)
#include <link.h>
#include <sys/prctl.h>
#endif

namespace platform {
namespace {

constexpr size_t kElfHeaderEraseBytes = 64;

uintptr_t align_down(uintptr_t v, size_t page) {
    return v & ~(uintptr_t(page) - 1);
}

uintptr_t align_up(uintptr_t v, size_t page) {
    const uintptr_t mask = uintptr_t(page) - 1;
    if (v > std::numeric_limits<uintptr_t>::max() - mask) return 0;
    return (v + mask) & ~mask;
}

int elf_flags_to_prot(uint32_t flags) {
    int prot = 0;
    if (flags & PF_R) prot |= PROT_READ;
    if (flags & PF_W) prot |= PROT_WRITE;
    if (flags & PF_X) prot |= PROT_EXEC;
    return prot;
}

}  // namespace

bool build_remap_plan(uintptr_t dlpi_addr,
                      const std::vector<PhdrSegmentInput>& phdrs,
                      size_t page_size,
                      RemapPlan& out,
                      std::string& why) {
    out = {};
    if (page_size == 0 || (page_size & (page_size - 1)) != 0) {
        why = "invalid page size";
        return false;
    }

    std::vector<RemapSegment> raw;
    for (const auto& ph : phdrs) {
        if (ph.type != PT_LOAD || ph.memsz == 0) continue;
        if (ph.vaddr > std::numeric_limits<uintptr_t>::max() - dlpi_addr) {
            why = "segment address overflow";
            return false;
        }
        const uintptr_t seg_raw_start = dlpi_addr + static_cast<uintptr_t>(ph.vaddr);
        if (ph.memsz > std::numeric_limits<uintptr_t>::max() - seg_raw_start) {
            why = "segment end overflow";
            return false;
        }
        const uintptr_t seg_start = align_down(seg_raw_start, page_size);
        const uintptr_t seg_end = align_up(seg_raw_start + static_cast<uintptr_t>(ph.memsz), page_size);
        if (seg_end <= seg_start) {
            why = "segment alignment overflow";
            return false;
        }
        raw.push_back({seg_start, static_cast<size_t>(seg_end - seg_start), elf_flags_to_prot(ph.flags), 0});
    }

    if (raw.empty()) {
        why = "no PT_LOAD segments";
        return false;
    }

    std::sort(raw.begin(), raw.end(), [](const RemapSegment& a, const RemapSegment& b) {
        return a.addr < b.addr;
    });

    // Merge overlapping page-aligned segments (preserving the union of permissions).
    std::vector<RemapSegment> merged;
    for (const auto& s : raw) {
        if (!merged.empty() && s.addr < merged.back().addr + merged.back().len) {
            auto& back = merged.back();
            const uintptr_t end = std::max(back.addr + back.len, s.addr + s.len);
            back.len = static_cast<size_t>(end - back.addr);
            back.prot |= s.prot;
        } else {
            merged.push_back(s);
        }
    }

    const uintptr_t span_start = merged.front().addr;
    const uintptr_t span_end = merged.back().addr + merged.back().len;
    if (span_end <= span_start) {
        why = "invalid span";
        return false;
    }

    out.module_base = dlpi_addr;
    out.span_start = span_start;
    out.span_size = static_cast<size_t>(span_end - span_start);
    out.segments = std::move(merged);

    // Build full mprotect coverage over [span_start, span_end), marking inter-segment gaps PROT_NONE.
    uintptr_t cursor = span_start;
    for (const auto& seg : out.segments) {
        if (seg.addr > cursor) {
            out.mprotect_ranges.push_back({cursor, static_cast<size_t>(seg.addr - cursor), PROT_NONE, 0});
        }
        out.mprotect_ranges.push_back(seg);
        cursor = seg.addr + seg.len;
    }

    if (dlpi_addr >= span_start && dlpi_addr + kElfHeaderEraseBytes <= span_end) {
        out.elf_header_erase_offset = static_cast<size_t>(dlpi_addr - span_start);
        out.elf_header_erase_size = kElfHeaderEraseBytes;
    }
    return true;
}

#if defined(__ANDROID__) && defined(__aarch64__)

namespace {

struct StubArgs {
    uintptr_t temp_buf;
    size_t span_size;
    uintptr_t span_start;
    const RemapSegment* segs;
    size_t seg_count;
};

static_assert(sizeof(RemapSegment) == 24, "Stub expects 24-byte RemapSegment");
static_assert(offsetof(RemapSegment, addr) == 0);
static_assert(offsetof(RemapSegment, len) == 8);
static_assert(offsetof(RemapSegment, prot) == 16);
static_assert(offsetof(StubArgs, temp_buf) == 0);
static_assert(offsetof(StubArgs, span_size) == 8);
static_assert(offsetof(StubArgs, span_start) == 16);
static_assert(offsetof(StubArgs, segs) == 24);
static_assert(offsetof(StubArgs, seg_count) == 32);

using StubFn = long (*)(const StubArgs* args);

// Position-independent AArch64 stub executed from an isolated anonymous RX page:
//   1. Flush D-cache (dc cvau) on [temp_buf, temp_buf + span_size)
//   2. mremap(temp_buf, span_size, span_size, MREMAP_MAYMOVE | MREMAP_FIXED, span_start)
//      On failure returns -errno (< 0) immediately.
//   3. Loop mprotect(segs[i].addr, segs[i].len, segs[i].prot), recording first error in x12.
//   4. Invalidate I-cache (ic ivau) ONLY on segments with PROT_READ | PROT_EXEC.
//   5. Return 0 on full success, or +errno (> 0) if any mprotect failed.
constexpr uint32_t kAarch64RemapStub[] = {
    0xaa0003e9u,  // mov x9, x0
    0xf940012au,  // ldr x10, [x9]
    0xf940052bu,  // ldr x11, [x9, #0x8]
    0x8b0b014bu,  // add x11, x10, x11
    0xeb0b015fu,  // cmp x10, x11
    0x54000082u,  // b.hs dc_done
    0xd50b7b2au,  // dc cvau, x10
    0x9100814au,  // add x10, x10, #0x20
    0x17fffffcu,  // b dc_loop
    0xd5033b9fu,  // dsb ish
    0xf9400120u,  // ldr x0, [x9]
    0xf9400521u,  // ldr x1, [x9, #0x8]
    0xaa0103e2u,  // mov x2, x1
    0x52800063u,  // mov w3, #3
    0xf9400924u,  // ldr x4, [x9, #0x10]
    0x52801b08u,  // mov w8, #216 (__NR_mremap)
    0xd4000001u,  // svc #0
    0xb13ffc1fu,  // cmn x0, #4095
    0x54000043u,  // b.lo mremap_ok
    0xd65f03c0u,  // ret (returns -errno < 0)
    0xd280000cu,  // mov x12, #0
    0xf9400d2au,  // ldr x10, [x9, #0x18]
    0xf940112bu,  // ldr x11, [x9, #0x20]
    0xb40001abu,  // cbz x11, mprot_done
    0xf9400140u,  // ldr x0, [x10]
    0xf9400541u,  // ldr x1, [x10, #0x8]
    0xb9401142u,  // ldr w2, [x10, #0x10]
    0x52801c48u,  // mov w8, #226 (__NR_mprotect)
    0xd4000001u,  // svc #0
    0xb13ffc1fu,  // cmn x0, #4095
    0x54000063u,  // b.lo mprot_next
    0xb500004cu,  // cbnz x12, mprot_next
    0xaa0003ecu,  // mov x12, x0
    0x9100614au,  // add x10, x10, #0x18
    0xf100056bu,  // subs x11, x11, #1
    0x54fffea1u,  // b.ne mprot_loop
    0xf9400d2au,  // ldr x10, [x9, #0x18]
    0xf940112bu,  // ldr x11, [x9, #0x20]
    0xb40001ebu,  // cbz x11, ic_done
    0xb9401142u,  // ldr w2, [x10, #0x10]
    0x36000142u,  // tbz w2, #0, ic_seg_next (PROT_READ)
    0x36100122u,  // tbz w2, #2, ic_seg_next (PROT_EXEC)
    0xf940014du,  // ldr x13, [x10]
    0xf940054eu,  // ldr x14, [x10, #0x8]
    0x8b0e01aeu,  // add x14, x13, x14
    0xeb0e01bfu,  // cmp x13, x14
    0x54000082u,  // b.hs ic_seg_next
    0xd50b752du,  // ic ivau, x13
    0x910081adu,  // add x13, x13, #0x20
    0x17fffffcu,  // b ic_line_loop
    0x9100614au,  // add x10, x10, #0x18
    0xf100056bu,  // subs x11, x11, #1
    0x54fffe61u,  // b.ne ic_seg_loop
    0xd5033b9fu,  // dsb ish
    0xd5033fdfu,  // isb
    0xcb0c03e0u,  // neg x0, x12 (0 on success, +errno > 0 on mprotect failure)
    0xd65f03c0u,  // ret
};

#ifndef PR_SET_VMA
#define PR_SET_VMA 0x53564d41
#endif
#ifndef PR_SET_VMA_ANON_NAME
#define PR_SET_VMA_ANON_NAME 0
#endif

}  // namespace

bool hide_self_mappings(std::string& why) {
    struct SelfCtx {
        uintptr_t target = 0;
        uintptr_t dlpi_addr = 0;
        std::vector<PhdrSegmentInput> phdrs;
        bool found = false;
    } ctx;
    ctx.target = reinterpret_cast<uintptr_t>(&hide_self_mappings);

    dl_iterate_phdr(
        [](dl_phdr_info* info, size_t, void* data) -> int {
            auto* c = static_cast<SelfCtx*>(data);
            for (int i = 0; i < info->dlpi_phnum; ++i) {
                const auto& ph = info->dlpi_phdr[i];
                if (ph.p_type != PT_LOAD) continue;
                const uintptr_t start = info->dlpi_addr + ph.p_vaddr;
                const uintptr_t end = start + ph.p_memsz;
                if (c->target >= start && c->target < end) {
                    c->dlpi_addr = info->dlpi_addr;
                    c->phdrs.reserve(static_cast<size_t>(info->dlpi_phnum));
                    for (int j = 0; j < info->dlpi_phnum; ++j) {
                        const auto& p = info->dlpi_phdr[j];
                        c->phdrs.push_back({p.p_type, p.p_flags, p.p_vaddr, p.p_memsz});
                    }
                    c->found = true;
                    return 1;
                }
            }
            return 0;
        },
        &ctx);

    if (!ctx.found) {
        why = "self module not found in dl_iterate_phdr";
        return false;
    }

    const long page_long = sysconf(_SC_PAGESIZE);
    if (page_long <= 0) {
        why = "sysconf(_SC_PAGESIZE) failed";
        return false;
    }
    const size_t page_size = static_cast<size_t>(page_long);

    RemapPlan plan;
    if (!build_remap_plan(ctx.dlpi_addr, ctx.phdrs, page_size, plan, why)) {
        return false;
    }

    void* temp_buf = mmap(nullptr, plan.span_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (temp_buf == MAP_FAILED) {
        why = std::string("mmap temp_buf failed: ") + std::strerror(errno);
        return false;
    }

    void* stub_page = mmap(nullptr, page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (stub_page == MAP_FAILED) {
        munmap(temp_buf, plan.span_size);
        why = std::string("mmap stub_page failed: ") + std::strerror(errno);
        return false;
    }

    // Copy only PT_LOAD segments into temp_buf so any PROT_NONE gaps stay zeroed and are never dereferenced.
    for (const auto& seg : plan.segments) {
        const size_t offset = static_cast<size_t>(seg.addr - plan.span_start);
        std::memcpy(static_cast<uint8_t*>(temp_buf) + offset,
                    reinterpret_cast<const void*>(seg.addr),
                    seg.len);
    }

    // Erase the ELF header magic (\x7fELF...) in the anonymous copy while preserving phdrs at +0x40.
    if (plan.elf_header_erase_size > 0) {
        std::memset(static_cast<uint8_t*>(temp_buf) + plan.elf_header_erase_offset, 0, plan.elf_header_erase_size);
    }

    std::memcpy(stub_page, kAarch64RemapStub, sizeof(kAarch64RemapStub));
    if (mprotect(stub_page, page_size, PROT_READ | PROT_EXEC) != 0) {
        munmap(stub_page, page_size);
        munmap(temp_buf, plan.span_size);
        why = std::string("mprotect stub_page failed: ") + std::strerror(errno);
        return false;
    }
    __builtin___clear_cache(static_cast<char*>(stub_page), static_cast<char*>(stub_page) + sizeof(kAarch64RemapStub));

    const StubArgs args{
        reinterpret_cast<uintptr_t>(temp_buf),
        plan.span_size,
        plan.span_start,
        plan.mprotect_ranges.data(),
        plan.mprotect_ranges.size(),
    };

    const auto stub = reinterpret_cast<StubFn>(stub_page);
    const long rc = stub(&args);
    munmap(stub_page, page_size);

    if (rc < 0) {
        munmap(temp_buf, plan.span_size);
        why = "mremap failed: errno=" + std::to_string(-rc);
        return false;
    }

    // Clear anonymous VMA name so /proc/self/maps does not expose any identifier.
    for (const auto& seg : plan.mprotect_ranges) {
        prctl(PR_SET_VMA, PR_SET_VMA_ANON_NAME, seg.addr, seg.len, 0);
    }

    if (rc > 0) {
        why = "mprotect failed after remap: errno=" + std::to_string(rc);
        return false;
    }
    return true;
}

#else

bool hide_self_mappings(std::string& why) {
    why = "hide_self_mappings is only implemented for Android AArch64";
    return false;
}

#endif

}  // namespace platform
