
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

#include "platform/archive_bypass/profile.hpp"
#include "platform/archive_bypass/bypass.h"
#include "platform/memory_range.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <vector>
#include <fstream>
#include <iterator>
using namespace bypass;
int main(int argc,char** argv){
    if(argc==2){
        std::ifstream input(argv[1],std::ios::binary);assert(input);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
        assert(bytes.size()>=64);uint64_t phoff=0;uint16_t size=0,count=0;
        std::memcpy(&phoff,bytes.data()+32,8);std::memcpy(&size,bytes.data()+54,2);std::memcpy(&count,bytes.data()+56,2);
        assert(size>=56&&count<4096&&phoff+size*count<=bytes.size());
        constexpr uintptr_t image=0x1000000000;uint64_t extent=0;
        for(unsigned i=0;i<count;++i){const auto* p=bytes.data()+phoff+size*i;uint32_t type=0;uint64_t at=0,length=0;
            std::memcpy(&type,p,4);std::memcpy(&at,p+16,8);std::memcpy(&length,p+40,8);if(type==1)extent=std::max(extent,at+length);}
        auto read=[&](uintptr_t address,void* out,size_t n){
            if(address<image)return false;const uint64_t rva=address-image;
            for(unsigned i=0;i<count;++i){const auto* p=bytes.data()+phoff+size*i;uint32_t type=0;uint64_t offset=0,at=0,length=0;
                std::memcpy(&type,p,4);std::memcpy(&offset,p+8,8);std::memcpy(&at,p+16,8);std::memcpy(&length,p+32,8);
                if(type==1&&rva>=at&&rva-at<=length&&n<=length-(rva-at)&&offset+rva-at+n<=bytes.size()){
                    std::memcpy(out,bytes.data()+offset+rva-at,n);return true;}
            }return false;
        };
        const auto result=profile::check(image,extent,read);
        assert(result.compatible&&result.mismatch==0);
        std::puts("Huawei production profile matched current ELF including every anchor and patch; no code writes");return 0;
    }
    constexpr uintptr_t base=0x1000000000;constexpr uint64_t extent=0xd400000;
    std::map<uintptr_t,std::vector<unsigned char>> memory;
    auto put=[&](uintptr_t at,const void* bytes,size_t size){memory[base+at]=std::vector<unsigned char>(static_cast<const unsigned char*>(bytes),static_cast<const unsigned char*>(bytes)+size);};
    unsigned char elf[20]{};std::memcpy(elf,profile::elf_identity,sizeof profile::elf_identity);elf[18]=0xb7;
    put(0,elf,sizeof elf);put(0x270,profile::build_note,sizeof profile::build_note);
    for(const auto& a:profile::anchors)put(a.rva,a.words.data(),sizeof a.words);
    for(const auto& p:profile::patches)put(p.rva,p.before.data(),p.words*4);
    auto read=[&](uintptr_t at,void* out,size_t n){auto it=memory.find(at);if(it==memory.end()||n>it->second.size())return false;std::memcpy(out,it->second.data(),n);return true;};
    assert(profile::check(base,extent,read).compatible);
    for(const auto& anchor:profile::anchors){
        auto unreadable=[&](uintptr_t address,void* out,size_t n){return address!=base+anchor.rva&&read(address,out,n);};
        const auto result=profile::check(base,extent,unreadable);assert(!result.compatible&&result.mismatch==anchor.rva);
    }
    memory[base+0x270][16]^=1;auto wrong=profile::check(base,extent,read);assert(!wrong.compatible&&wrong.mismatch==0x270);memory[base+0x270][16]^=1;
    for(const auto& a:profile::anchors){memory[base+a.rva][0]^=1;auto r=profile::check(base,extent,read);assert(!r.compatible&&r.mismatch==a.rva);memory[base+a.rva][0]^=1;}
    for(const auto& p:profile::patches){memory[base+p.rva][0]^=1;auto r=profile::check(base,extent,read);assert(!r.compatible&&r.mismatch==p.rva);memory[base+p.rva][0]^=1;}
    for(const auto& p:profile::patches)put(p.rva,p.after.data(),p.words*4);
    assert(!profile::check(base,extent,read).compatible);assert(profile::check(base,extent,read,true).compatible);
    const auto anchor=profile::anchors[0].rva;memory[base+anchor][0]^=1;
    assert(!profile::check(base,extent,read,true).compatible);memory[base+anchor][0]^=1;
    memory[base+profile::patches[0].rva][0]^=1;assert(!profile::check(base,extent,read,true).compatible);
    for(const auto& p:profile::patches)put(p.rva,p.before.data(),p.words*4);
    assert(!profile::check(base,1024,read).compatible);assert(!profile::check(UINTPTR_MAX-8,extent,read).compatible);
    memory[base][18]=0x3e;assert(!profile::check(base,extent,read).compatible);
    DelayGate gate;assert(!gate.observe(0,base));assert(!gate.observe(4999,base));assert(gate.observe(5000,base));
    assert(!gate.observe(1,base));assert(!gate.observe(5001,base+0x1000));assert(!gate.observe(10000,base+0x1000));assert(gate.observe(10001,base+0x1000));
    assert(!gate.observe(-1,base));assert(!gate.observe(1,0));
    assert(!platform::valid_memory_range(0x1000,0));assert(!platform::valid_memory_range(UINTPTR_MAX-2,4));
    assert(platform::valid_memory_range(0x1000,1));assert(!platform::valid_memory_range(0,1));
    std::puts("bypass profile: ELF/ARM64/build note, every anchor/patch mismatch, delay resets and memory bounds passed");
}
