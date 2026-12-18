
// ================================================================================
// Проверенные сурсы в боте @imguisource_bot
// Официальный канал: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Второй канал: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
namespace bypass::profile {
struct Patch {
    std::uintptr_t rva;
    std::array<std::uint32_t, 2> before, after;
    std::size_t words;
};
// Huawei mapping: metadata + direct ARM64 call edges; see artifacts/bypass-review/20261206/huawei/.
inline constexpr Patch patches[] = {
    {0xbdf5dbc, {0xa9bf7bfd, 0x910003fd}, {0xd2800000, 0xd65f03c0}, 2}, // Warden._Unwind_GetA native dispatch
    {0xbdf5de8, {0xd10083ff, 0xa9017bfd}, {0xd2800000, 0xd65f03c0}, 2}, // Warden._Unwind_GetRR native dispatch
    {0xa1809b8, {0x39406000, 0x0}, {0x52800000, 0x0}, 1}, // AppVerification.get_IsRooted
    {0xa18568c, {0x39006001, 0x0}, {0x3900601f, 0x0}, 1}, // AppVerification.set_IsRooted
    {0xa182e80, {0x39406268, 0x0}, {0x52800008, 0x0}, 1}, // AppVerification.CalculateSize root field
    {0xa1817f0, {0x39406288, 0x0}, {0x52800008, 0x0}, 1}, // AppVerification.InternalWriteTo root gate
    {0xa181808, {0x39406281, 0x0}, {0x52800001, 0x0}, 1}, // AppVerification.InternalWriteTo bool value
};
struct Anchor {
    std::uintptr_t rva;
    std::array<std::uint32_t, 3> words;
};
inline constexpr Anchor anchors[] = {
    {0xab5c8fc, {0xd101c3ff, 0xa90557fe, 0xa9064ff4}}, // managed GetFull
    {0xab5cac0, {0x144a64bf, 0xd10243ff, 0xa9065ffe}}, // GetA managed tail branch
    {0xab5be78, {0xa9be57fe, 0xa9014ff4, 0xaa0103f3}}, // GetRR marshal wrapper
    {0xab5be98, {0xaa1403e0, 0xaa1303e1, 0x944a67d2}}, // GetRR callsite
    {0xab5bec8, {0xd10143ff, 0xf90013fe, 0xa90357f6}}, // GetFull async MoveNext
    {0xab5c370, {0xd10143ff, 0xa9025ffe, 0xa90357f6}}, // Get async MoveNext
    {0xa182e24, {0xa9bd5ffe, 0xa90157f6, 0xa9024ff4}}, // protobuf CalculateSize
    {0xa1817a4, {0xf81d0ffe, 0xa90157f6, 0xa9024ff4}}, // protobuf InternalWriteTo
    {0xa1809bc, {0xd65f03c0, 0xf81e0ffe, 0xa9014ff4}}, // root getter return
    {0xa185690, {0xd65f03c0, 0xf81e0ffe, 0xa9014ff4}}, // root setter return
    {0xbdf5dc4, {0xd284e600, 0xf2b062a0, 0xf2cb39c0}}, // GetA dispatch body
    {0xbdf5df0, {0x910043fd, 0xf90007e0, 0xaa0103e2}}, // GetRR dispatch body
};
inline constexpr unsigned char elf_identity[] = {0x7f, 'E', 'L', 'F', 2, 1, 1};
inline constexpr unsigned char build_note[] = {0x4, 0x0, 0x0, 0x0, 0x8, 0x0, 0x0, 0x0, 0x3, 0x0, 0x0, 0x0, 0x47, 0x4e, 0x55, 0x0, 0xc8, 0x3, 0x47, 0x6d, 0xb1, 0x2c, 0x30, 0xdb};
inline constexpr std::uintptr_t minimum_extent=0xbdf5e20;
struct Result {bool compatible=false;std::uintptr_t mismatch=0;};
template<class Read>Result check(std::uintptr_t base,std::uint64_t extent,Read&& read,bool applied=false) {
    
    if(!base||extent<minimum_extent||extent>std::numeric_limits<std::uintptr_t>::max()-base)return {};
    unsigned char header[20]{};
    if(!read(base,header,sizeof header)||std::memcmp(header,elf_identity,sizeof elf_identity)
        ||header[18]!=0xb7||header[19]!=0)return {};
    unsigned char note[sizeof build_note]{};
    if(!read(base+0x270,note,sizeof note)||std::memcmp(note,build_note,sizeof note))return {false,0x270};
    for(const auto& anchor:anchors){
        std::array<std::uint32_t,3> actual{};
        if(!read(base+anchor.rva,actual.data(),sizeof actual)||actual!=anchor.words)return {false,anchor.rva};
    }
    for(const auto& patch:patches){
        std::array<std::uint32_t,2> actual{};const auto n=patch.words*sizeof(std::uint32_t);
        if(!read(base+patch.rva,actual.data(),n)||std::memcmp(actual.data(),(applied?patch.after:patch.before).data(),n))return {false,patch.rva};
    }
    return {true,0};
}
}
