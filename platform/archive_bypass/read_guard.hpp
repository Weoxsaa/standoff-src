
// ================================================================================
// Watermark:
// t.me/imguisource_bot
// t.me/ImGui_Source_FIXNEY (ImGui Source)
// t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
namespace internal_guard {
inline std::atomic<uint64_t> read_failures{0},read_recoveries{0};
inline std::atomic<uint64_t> write_failures{0},write_recoveries{0};
inline std::atomic<int> write_errno{0};
inline std::atomic<bool> self_write_ok{false};
inline constexpr size_t max_read=32u*1024u*1024u;
inline bool output_valid(void* output,size_t bytes){
    const auto address=reinterpret_cast<uintptr_t>(output);
    return output&&bytes&&bytes<=max_read&&bytes<=std::numeric_limits<uintptr_t>::max()-address;
}
inline bool source_valid(uint64_t address,size_t bytes){
    return address>=0x1000&&address<=std::numeric_limits<uintptr_t>::max()&&
        bytes<=std::numeric_limits<uintptr_t>::max()-address;
}
template<class Primary,class Fallback>
bool write(uint64_t address,const void* input,size_t bytes,Primary&& primary,Fallback&& fallback){
    if(!output_valid(const_cast<void*>(input),bytes)||!source_valid(address,bytes)){++write_failures;return false;}
    if(primary(address,input,bytes)==static_cast<std::ptrdiff_t>(bytes))return true;
    if(fallback(address,input,bytes)==static_cast<std::ptrdiff_t>(bytes)){++write_recoveries;return true;}
    ++write_failures;return false;
}
template<class Primary,class Fallback>
bool read(uint64_t address,void* output,size_t bytes,Primary&& primary,Fallback&& fallback){
    if(!output_valid(output,bytes)){++read_failures;return false;}
    if(!source_valid(address,bytes)){std::memset(output,0,bytes);++read_failures;return false;}
    if(primary(address,output,bytes)==static_cast<std::ptrdiff_t>(bytes))return true;
    std::memset(output,0,bytes);
    if(fallback(address,output,bytes)==static_cast<std::ptrdiff_t>(bytes)){++read_recoveries;return true;}
    std::memset(output,0,bytes);++read_failures;return false;
}
}
