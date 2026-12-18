
// ================================================================================
// Source archive verified by @imguisource_bot
// Channels:
// - ImGui Source (t.me/ImGui_Source_FIXNEY)
// - shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#pragma once
#include "read_guard.hpp"
#include <vector>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <linux/futex.h>
#include <ucontext.h>
#include <cstdio>
#include <dirent.h>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <limits>
namespace internal_patch {
inline std::mutex commit_mutex;
inline std::atomic<bool> peers_paused{false};
using Address=uint64_t;
bool raw_read(Address,void*,size_t);
bool raw_write(Address,const void*,size_t);
struct Span {Address address;std::vector<unsigned char> bytes;bool code=false;};
struct Plan {
    std::vector<Span> reads,writes;
    std::vector<std::pair<Address,Address>> excluded;
    size_t bytes=0;bool valid=true;
    bool read(Address at,void* out,size_t n){
        if(!valid||!internal_guard::output_valid(out,n)||!internal_guard::source_valid(at,n)||bytes+n>64*1024*1024)return valid=false;
        Span before{at,std::vector<unsigned char>(n)};
        if(!raw_read(at,before.bytes.data(),n))return valid=false;
        for(const auto& previous:reads){
            const auto lo=std::max(at,previous.address),hi=std::min(at+n,previous.address+previous.bytes.size());
            if(hi>lo&&std::memcmp(before.bytes.data()+lo-at,previous.bytes.data()+lo-previous.address,hi-lo))return valid=false;
        }
        std::memcpy(out,before.bytes.data(),n);bytes+=n;reads.push_back(std::move(before));
        for(const auto& write:writes){
            const auto lo=std::max(at,write.address),hi=std::min(at+n,write.address+write.bytes.size());
            if(hi>lo)std::memcpy(static_cast<unsigned char*>(out)+lo-at,write.bytes.data()+lo-write.address,hi-lo);
        }
        return true;
    }
    bool write(Address at,const void* data,size_t n,bool code){
        if(!valid||!data||!at||!n||n>8*1024*1024||at+n<at)return valid=false;
        std::vector<unsigned char> previous(n);
        if(!read(at,previous.data(),n))return false;
        Span span{at,std::vector<unsigned char>(n),code};std::memcpy(span.bytes.data(),data,n);
        writes.push_back(std::move(span));return true;
    }
    bool commit();
};
inline thread_local Plan* current=nullptr;
inline bool read(Address at,void* p,size_t n){
    const bool ok=current?current->read(at,p,n):raw_read(at,p,n);
    if(!ok&&internal_guard::output_valid(p,n))std::memset(p,0,n);
    return ok;
}
inline bool write(Address at,const void* p,size_t n,bool code=false){return current?current->write(at,p,n,code):raw_write(at,p,n);}
inline void exclude(Address first,Address last){if(current&&last>first)current->excluded.emplace_back(first,last);}
int call_helper(int,char**);
}
namespace internal_patch {
inline uint64_t transaction_now_ms(){
    timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);
    return uint64_t(ts.tv_sec)*1000+uint64_t(ts.tv_nsec)/1000000;
}
inline bool raw_read(Address at,void* p,size_t n){
    return internal_guard::read(at,p,n,[&](Address address,void* out,size_t bytes)->std::ptrdiff_t{
        iovec local{out,bytes},remote{reinterpret_cast<void*>(address),bytes};
        long result;do{result=syscall(SYS_process_vm_readv,getpid(),&local,1,&remote,1,0);}while(result<0&&errno==EINTR);
        return result;
    },[](Address address,void* out,size_t bytes)->std::ptrdiff_t{
        // Peer threads may own libc/allocator locks. While parked use only the
        // direct process_vm syscall; a failed read aborts before any write.
        if(peers_paused)return -1;
        const int fd=open("/proc/self/mem",O_RDONLY|O_CLOEXEC);
        if(fd<0)return -1;
        ssize_t result;do{result=pread(fd,out,bytes,off_t(address));}while(result<0&&errno==EINTR);
        const int saved_errno=errno;
        close(fd);
        errno=saved_errno;
        return result;
    });
}
inline bool raw_write(Address at,const void* p,size_t n){
    int firstError=0;
    const bool ok=internal_guard::write(at,p,n,[&](Address address,const void* data,size_t bytes)->std::ptrdiff_t{
      iovec local{const_cast<void*>(data),bytes},remote{reinterpret_cast<void*>(address),bytes};
      ssize_t count;do{count=syscall(SYS_process_vm_writev,getpid(),&local,1,&remote,1,0);}while(count<0&&errno==EINTR);
      if(count!=ssize_t(bytes))firstError=count<0?errno:EIO;return count;
    },[](Address address,const void* data,size_t bytes)->std::ptrdiff_t{
      const int fd=open("/proc/self/mem",O_RDWR|O_CLOEXEC);if(fd<0)return -1;
      ssize_t count;do{count=pwrite(fd,data,bytes,off_t(address));}while(count<0&&errno==EINTR);
      const int saved_errno=errno;close(fd);errno=saved_errno;return count;
    });
    internal_guard::write_errno=ok?0:firstError;return ok;
}
static_assert(std::atomic<int>::is_always_lock_free&&std::atomic<uint64_t>::is_always_lock_free);
struct Slot {std::atomic<int> tid{0},parked{0};std::atomic<uint64_t> pc{0};};
inline Slot slots[512];
inline std::atomic<int> epoch{0},count{0};
inline int pause_signal=0;
inline void park(int,siginfo_t*,void* context){
    const int tid=int(syscall(SYS_gettid)),generation=epoch.load(std::memory_order_acquire);
    if(!(generation&1))return;
    for(int i=0;i<count.load(std::memory_order_acquire);++i)if(slots[i].tid.load()==tid){
        auto* state=static_cast<ucontext_t*>(context);
        slots[i].pc.store(state->uc_mcontext.pc,std::memory_order_relaxed);
        slots[i].parked.store(1,std::memory_order_release);
        while(epoch.load(std::memory_order_acquire)==generation)
            syscall(SYS_futex,reinterpret_cast<int*>(&epoch),FUTEX_WAIT_PRIVATE,generation,nullptr,nullptr,0);
        slots[i].parked.store(0,std::memory_order_release);return;
    }
}
inline bool install_signal(){
    uint64_t blocked=0;DIR* tasks=opendir("/proc/self/task");if(!tasks)return false;
    while(auto* entry=readdir(tasks)){
        char* end=nullptr;const long tid=std::strtol(entry->d_name,&end,10);if(!end||*end||tid<=0)continue;
        char path[128],line[512];std::snprintf(path,sizeof(path),"/proc/self/task/%ld/status",tid);
        FILE* file=fopen(path,"r");if(!file){closedir(tasks);return false;}
        bool found=false;while(fgets(line,sizeof(line),file)){unsigned long long mask=0;
            if(std::sscanf(line,"SigBlk: %llx",&mask)==1){blocked|=mask;found=true;break;}}
        fclose(file);if(!found){closedir(tasks);return false;}
    }
    closedir(tasks);
    for(int number=SIGRTMAX;number>=SIGRTMIN+4;--number){
        if(blocked&(uint64_t(1)<<(number-1)))continue;
        struct sigaction previous{};if(sigaction(number,nullptr,&previous))continue;
        if(previous.sa_sigaction==park){pause_signal=number;return true;}
        if(previous.sa_handler!=SIG_DFL)continue;
        struct sigaction action{};sigemptyset(&action.sa_mask);action.sa_sigaction=park;action.sa_flags=SA_SIGINFO|SA_RESTART;
        if(!sigaction(number,&action,nullptr)){pause_signal=number;return true;}
    }
    return false;
}
inline void resume(){
    if(epoch.load()&1)epoch.fetch_add(1,std::memory_order_release);
    syscall(SYS_futex,reinterpret_cast<int*>(&epoch),FUTEX_WAKE_PRIVATE,512,nullptr,nullptr,0);
    const auto deadline=transaction_now_ms()+100;
    for(;;){bool active=false;for(int i=0;i<count.load();++i)active|=slots[i].parked.load()!=0;
        if(!active||transaction_now_ms()>=deadline)break;
        timespec wait{0,100000};syscall(SYS_nanosleep,&wait,nullptr);
    }
}
struct Dirent {uint64_t ino;int64_t off;unsigned short size;unsigned char type;char name[];};
inline bool pause(){
    if(!install_signal())return false;
    for(int i=0;i<count.load();++i)if(slots[i].parked.load())return false;
    count=0;epoch.fetch_add(1,std::memory_order_release);
    const auto deadline=transaction_now_ms()+250;const int self=int(syscall(SYS_gettid));
    for(int pass=0;pass<4;++pass){
        const int fd=int(syscall(SYS_openat,AT_FDCWD,"/proc/self/task",O_RDONLY|O_DIRECTORY|O_CLOEXEC,0));
        if(fd<0){resume();return false;}
        bool added=false,failed=false;char buffer[16384];
        for(;;){const long n=syscall(SYS_getdents64,fd,buffer,sizeof(buffer));if(n<0){failed=true;break;}if(!n)break;
            for(long off=0;off<n;){auto* entry=reinterpret_cast<Dirent*>(buffer+off);if(!entry->size){failed=true;break;}
                off+=entry->size;int tid=0;bool numeric=entry->name[0]!=0;
                for(const char* c=entry->name;*c;++c){if(*c<'0'||*c>'9'){numeric=false;break;}tid=tid*10+(*c-'0');}
                if(!numeric||tid==self||tid<=0)continue;
                bool known=false;for(int i=0;i<count.load();++i)known|=slots[i].tid.load()==tid;if(known)continue;
                const int i=count.load();if(i>=512){failed=true;break;}
                slots[i].tid=tid;slots[i].parked=0;slots[i].pc=0;count.store(i+1,std::memory_order_release);added=true;
                const auto sent=syscall(SYS_tgkill,getpid(),tid,pause_signal);
                if(sent&&errno!=ESRCH){failed=true;break;}
                if(sent&&errno==ESRCH)slots[i].tid=0;
            }
            if(failed)break;
        }
        syscall(SYS_close,fd);if(failed){resume();return false;}
        for(int i=0;i<count.load();++i)while(slots[i].tid.load()&&!slots[i].parked.load()){
            if(syscall(SYS_tgkill,getpid(),slots[i].tid.load(),0)&&errno==ESRCH){slots[i].tid=0;break;}
            if(transaction_now_ms()>=deadline){resume();return false;}
            timespec wait{0,100000};syscall(SYS_nanosleep,&wait,nullptr);
        }
        if(!added)return true;
    }
    resume();return false;
}
struct Page {uintptr_t address;int protection;};
inline bool Plan::commit(){
    const std::lock_guard lock(commit_mutex);
    if(!valid)return false;if(writes.empty())return true;
    const long raw_page=sysconf(_SC_PAGESIZE);
    if(raw_page<=0||(raw_page&(raw_page-1)))return false;
    const auto page_size=size_t(raw_page);std::vector<Page> pages;
    std::vector<Span> backups;backups.reserve(writes.size());
    // All allocations, map parsing, stdio and lazy reads happen before pause.
    for(const auto& write:writes){
        Span backup{write.address,std::vector<unsigned char>(write.bytes.size()),write.code};
        if(!raw_read(backup.address,backup.bytes.data(),backup.bytes.size()))return false;
        backups.push_back(std::move(backup));
    }
    FILE* maps=fopen("/proc/self/maps","r");if(!maps)return false;
    char line[1024];while(fgets(line,sizeof(line),maps)){
        unsigned long lo=0,hi=0;char permissions[5]{};
        if(sscanf(line,"%lx-%lx %4s",&lo,&hi,permissions)!=3)continue;
        const int protection=(permissions[0]=='r'?PROT_READ:0)|(permissions[1]=='w'?PROT_WRITE:0)|(permissions[2]=='x'?PROT_EXEC:0);
        for(const auto& write:writes)for(uintptr_t at=write.address&~(page_size-1);at<write.address+write.bytes.size();at+=page_size)
            if(at>=lo&&at+page_size<=hi){bool known=false;for(const auto& p:pages)known|=p.address==at;if(!known)pages.push_back({at,protection});}
    }
    fclose(maps);
    for(const auto& write:writes)for(uintptr_t at=write.address&~(page_size-1);at<write.address+write.bytes.size();at+=page_size){
        bool found=false;for(const auto& p:pages)found|=p.address==at;if(!found)return false;
    }
    for(size_t i=0;i<writes.size();++i)for(size_t j=0;j<i;++j)
        if(writes[i].address<writes[j].address+writes[j].bytes.size()&&writes[j].address<writes[i].address+writes[i].bytes.size())return false;
    size_t largest=0;for(const auto& read:reads)largest=std::max(largest,read.bytes.size());
    for(const auto& write:writes)largest=std::max(largest,write.bytes.size());
    std::vector<unsigned char> scratch(largest);
    // Resolve the cache-maintenance helper before any peer can be parked
    // holding the dynamic loader lock.
    __builtin___clear_cache(reinterpret_cast<char*>(scratch.data()),reinterpret_cast<char*>(scratch.data()+scratch.size()));
    if(!pause())return false;
    peers_paused=true;
    // Below this point: no allocation, stdio or /proc fallback until resume.
    bool ok=true;
    for(int i=0;i<count.load();++i)if(slots[i].parked.load()){
        const auto pc=slots[i].pc.load();
        for(const auto& range:excluded)if(pc>=range.first&&pc<range.second)ok=false;
        for(const auto& write:writes)if(write.code&&pc>=write.address&&pc<write.address+write.bytes.size())ok=false;
    }
    for(const auto& read:reads)if(ok)ok=raw_read(read.address,scratch.data(),read.bytes.size())&&!std::memcmp(scratch.data(),read.bytes.data(),read.bytes.size());
    for(const auto& backup:backups)if(ok)ok=raw_read(backup.address,scratch.data(),backup.bytes.size())&&!std::memcmp(scratch.data(),backup.bytes.data(),backup.bytes.size());
    size_t protected_pages=0,applied=0;
    if(ok){
        for(;protected_pages<pages.size();++protected_pages){const auto& page=pages[protected_pages];
            if(syscall(SYS_mprotect,reinterpret_cast<void*>(page.address),page_size,page.protection|PROT_WRITE))break;
        }
        ok=protected_pages==pages.size();
    }
    if(ok)for(;applied<writes.size();++applied){const auto& write=writes[applied];
        std::memcpy(reinterpret_cast<void*>(write.address),write.bytes.data(),write.bytes.size());
        __builtin___clear_cache(reinterpret_cast<char*>(write.address),reinterpret_cast<char*>(write.address+write.bytes.size()));
    }
    // One-byte/word overlap follows staged-write order; check final composite
    // against an overlay assembled before pausing by read() at install sites.
    if(ok)for(const auto& write:writes){
        if(!raw_read(write.address,scratch.data(),write.bytes.size())){ok=false;break;}
        // Bypass profile spans do not overlap; generic overlapping plans refuse.
        if(std::memcmp(scratch.data(),write.bytes.data(),write.bytes.size())){ok=false;break;}
    }
    if(!ok&&applied)for(size_t i=applied;i>0;--i){const auto& b=backups[i-1];
        std::memcpy(reinterpret_cast<void*>(b.address),b.bytes.data(),b.bytes.size());
        __builtin___clear_cache(reinterpret_cast<char*>(b.address),reinterpret_cast<char*>(b.address+b.bytes.size()));
    }
    bool permissions_restored=true;
    for(size_t i=0;i<protected_pages;++i)permissions_restored&=syscall(SYS_mprotect,reinterpret_cast<void*>(pages[i].address),page_size,pages[i].protection)==0;
    resume();peers_paused=false;
    return ok&&permissions_restored&&applied==writes.size();
}
}
