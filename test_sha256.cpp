
// ================================================================================
// ##################################################
// # Bot: t.me/imguisource_bot
// # Main: t.me/ImGui_Source_FIXNEY (ImGui Source)
// # Two: t.me/il2cpp_src (shit src 🧨)
// ##################################################
// ================================================================================

#include <cassert>
#include <cstdio>
#include "../src/platform/sha256.h"
int main() {
    { Sha256 s; assert(s.hex() == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"); }
    { Sha256 s; const char* m = "abc"; s.update((const uint8_t*)m, 3); assert(s.hex() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"); }
    { Sha256 s; std::string m(1000, 'a'); s.update((const uint8_t*)m.data(), 1000); assert(s.hex() == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3"); }
    std::puts("sha256 tests passed");
}
