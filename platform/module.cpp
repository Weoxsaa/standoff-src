
// ================================================================================
// TG Bot: t.me/imguisource_bot
// Main Channel (ImGui Source): t.me/ImGui_Source_FIXNEY
// Reserve Channel (shit src 🧨): t.me/il2cpp_src
// ================================================================================

#include "module.h"
#include "memory_range.h"
#include <cerrno>

#include <elf.h>
#include <link.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <fstream>

#include "../build_config.h"
#include "log.h"
#include "sha256.h"

namespace platform {

bool find_module(const char* file_name, Module& out) {
    struct Ctx { const char* name; Module* m; bool found; } ctx{file_name, &out, false};
    dl_iterate_phdr(
        [](dl_phdr_info* info, size_t, void* p) -> int {
            auto* c = static_cast<Ctx*>(p);
            const char* n = info->dlpi_name;
            if (!n) return 0;
            const size_t ln = std::strlen(n), lf = std::strlen(c->name);
            if (ln < lf || std::strcmp(n + ln - lf, c->name) != 0) return 0;
            c->m->base = info->dlpi_addr;
            c->m->path = n;
            uint64_t ext = 0;
            for (int i = 0; i < info->dlpi_phnum; ++i)
                if (info->dlpi_phdr[i].p_type == PT_LOAD) ext = std::max<uint64_t>(ext, info->dlpi_phdr[i].p_vaddr + info->dlpi_phdr[i].p_memsz);
            c->m->extent = ext;
            c->found = true;
            return 1;
        },
        &ctx);
    return ctx.found;
}

bool read_bytes(uintptr_t addr,void* dst,size_t len) {
    if(!dst||!valid_memory_range(addr,len)||!valid_memory_range(reinterpret_cast<uintptr_t>(dst),len))return false;
    iovec local{dst,len},remote{reinterpret_cast<void*>(addr),len};
    ssize_t count;
    do{count=process_vm_readv(getpid(),&local,1,&remote,1,0);}while(count<0&&errno==EINTR);
    if(count==static_cast<ssize_t>(len))return true;
    // Never let a partial process read look like a valid field to its caller.
    std::memset(dst,0,len);return false;
}
bool readable(uintptr_t addr,size_t len) {
    if(!valid_memory_range(addr,len))return false;
    const long page=sysconf(_SC_PAGESIZE);if(page<=0)return false;
    uint8_t byte=0;if(!read_bytes(addr,&byte,1))return false;
    for(size_t offset=size_t(page)-(addr%size_t(page));offset<len;){
        if(!read_bytes(addr+offset,&byte,1))return false;
        if(len-offset<=size_t(page))break;
        offset+=size_t(page);
    }
    return read_bytes(addr+len-1,&byte,1);
}
bool read_u64(uintptr_t addr, uint64_t& out) { return read_bytes(addr, &out, 8); }

bool verify_build(const Module& m, std::string& why, bool tolerate_trampolines) {
    if (m.extent != build::kImageExtent) {
        char b[160];
        std::snprintf(b, sizeof b, "libunity.so image extent 0x%llx != expected 0x%llx", (unsigned long long)m.extent, (unsigned long long)build::kImageExtent);
        why = b;
        return false;
    }
    struct stat st{};
    if (m.path.find('!') == std::string::npos && ::stat(m.path.c_str(), &st) == 0) {
        if (static_cast<uint64_t>(st.st_size) != build::kModuleSize) { why = "libunity.so file size differs from the measured build"; return false; }
        std::ifstream f(m.path, std::ios::binary);
        Sha256 h;
        uint8_t buf[1 << 16];
        while (f.read(reinterpret_cast<char*>(buf), sizeof buf) || f.gcount()) h.update(buf, static_cast<size_t>(f.gcount()));
        const std::string got = h.hex();
        if (got != build::kModuleSha256) { why = "libunity.so SHA-256 differs: " + got; return false; }
    } else {
        LOGW("libunity.so is not a plain file (%s): SHA-256 check skipped, extent and prologues are still verified", m.path.c_str());
    }
    for (const auto& p : build::kPrologues) {
        uint8_t cur[16];
        if (!read_bytes(m.base + p.rva, cur, sizeof cur)) { why = "prologue unreadable"; return false; }
        if (std::memcmp(cur, p.bytes, sizeof cur) == 0) continue;
        // Observe-only runs next to a working Nuar: its trampoline (`adrp x17 / add x17 / br x17`, or `ldr x17,#8 / br x17`) replaces the first 12..16 bytes; accept exactly
        // that shape (a `br x17` in the patched head) and nothing else. The file SHA-256 and size above still identify the build.
        if (tolerate_trampolines) {
            uint32_t w[4];
            std::memcpy(w, cur, sizeof w);
            const bool br_x17 = w[1] == 0xd61f0220u || w[2] == 0xd61f0220u;
            if (br_x17 && std::memcmp(cur + 12, p.bytes + 12, 4) == 0) { LOGW("libunity+0x%llx carries a foreign trampoline (tolerated)", (unsigned long long)p.rva); continue; }
        }
        char b[120];
        std::snprintf(b, sizeof b, "prologue mismatch at libunity+0x%llx", (unsigned long long)p.rva);
        why = b;
        return false;
    }
    return true;
}

}  // namespace platform
