// SPDX-License-Identifier: GPL-3.0-only
// Original native entry snapshots are external private inputs, not save-state
// compatibility fixtures. Check the actual readiness transition, not a timer.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(int argc,char **argv) {
    using namespace MhxWidescreen;assert(argc==3);
    std::array<std::uint8_t,0x600> entering{},ready{};
    std::ifstream a(argv[1],std::ios::binary),b(argv[2],std::ios::binary);assert(a && b);
    a.read(reinterpret_cast<char*>(entering.data()),entering.size());assert(a.gcount()==entering.size());
    b.read(reinterpret_cast<char*>(ready.data()),ready.size());assert(b.gcount()==ready.size());
    assert(entering[0x24]==1 && entering[0x25]==0 && entering[0x26]==2);
    assert(ready[0x24]==1 && ready[0x25]==1 && ready[0x26]==1);
    assert(LE16(entering.data()+0x314)==16 && LE16(ready.data()+0x314)==16);
    // Actual scene3 is insufficient: both frames use it. Their original player
    // mode selects exactly when anchoring/expanded placement may start.
    assert(NativeEntry(4,3,true,entering[0x24],entering[0x25]));
    assert(!NativeEntry(4,3,true,ready[0x24],ready[0x25]));
    assert(!NativeEntry(4,3,true,1,0,0x089cb3a4u)); // An unqualified character's state0 is not X's entry.
    assert(NativeEntry(4,2,true,1,0,0x089cb3a4u)); // Preserve pre-init handling for scene<=2.
    for(unsigned scene:{0u,1u,2u}) assert(NativeEntry(4,scene,false,0,0));
    assert(NativeEntry(4,3,false,0,0));
    assert(NativeEntry(4,3,true,0,0));
    for(unsigned scene:{4u,5u,7u,9u}) assert(!NativeEntry(4,scene,true,1,0));
    for(unsigned stage:{0u,1u,8u,0x304u}) assert(!NativeEntry(stage,3,true,1,0));
    for(unsigned mode=1;mode<256;++mode) assert(!NativeEntry(4,3,true,1,mode));
    for(unsigned primary=2;primary<256;++primary) assert(!NativeEntry(4,3,true,primary,0));
    // Actual Sting32 entry also receives mode0->hurt15 before the authored
    // mode0->1 handoff. It uses the same qualified X vtable/code, without a timer.
    assert(NativeEntry(2,3,true,entering[0x24],entering[0x25]));
    assert(!NativeEntry(2,3,true,ready[0x24],ready[0x25]));
    assert(!NativeEntry(2,3,true,1,15)); // valid later combat retains wide activation
    assert(!NativeEntry(2,3,true,1,0,0x089cb3a4u));
    assert(!NativeEntry(2,9,true,1,0));
    for(unsigned scene:{0u,1u,2u})assert(NativeEntry(2,scene,false,0,0));
    for(unsigned stage:{3u,7u,0x102u})assert(!NativeEntry(stage,3,true,1,0));
    const std::array<std::uint32_t,4> code{0x908500db,0xa2040025,0xa2000026,0xa2040025};
    assert(EntryOriginalCode(code));
    for(int i=0;i<4;++i) {auto changed=code;changed[i]^=1;assert(!EntryOriginalCode(changed));}
    std::cout<<"PASS original scene3 entry-to-control handoff, native view/placement gate scope and live code guards\n";
}
