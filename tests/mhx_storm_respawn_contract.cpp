// SPDX-License-Identifier: GPL-3.0-only
// Actual Sigma2 checkpoint1 planes: wide starts an unavailable preceding-room
// encounter, while the original native predicate rejects it. Numeric fixture
// is private; no game code, artwork, player save or snapshot is embedded.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
struct Frame {struct{bool widescreen=true;}selection;bool valid=true;};
static unsigned original(const float*m,const float*p,float radius) {
    unsigned mask=0;
    for(unsigned i=0;i<4;++i)
        if(m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2]+m[12+i]*p[3]+radius<0)mask|=0x10u<<i;
    return mask;
}
int main(int argc,char**argv) {
    using namespace MhxWidescreen;assert(argc==3);
    std::array<float,32>planes{};std::ifstream in(argv[1],std::ios::binary);assert(in);
    in.read(reinterpret_cast<char*>(planes.data()),sizeof(planes));assert(in.gcount()==sizeof(planes)&&in.peek()==EOF);
    const auto source=planes;
    const std::array<std::uint8_t,20>record{0,0x40,0xc4,0x44,0,0,0x48,0xc3,0,0,0,0,4,0x84,0,0,0,0,0,0};
    const float point[4]{1570,-200,0,1};Frame frame;
    assert(NativeEncounterPlacement(10,record.data()));
    assert(NativeEncounterPlacement(0x10a,record.data()));
    auto active=record;active[17]=0x31;assert(NativeEncounterPlacement(0x10a,active.data()));
    unsigned wideMasks[2]{},nativeMasks[2]{};
    for(unsigned previous=0;previous<2;++previous) {
        const float*m=planes.data()+16*previous;
        wideMasks[previous]=original(m,point,20);nativeMasks[previous]=wideMasks[previous];
        assert(BossActivation(frame,record.data(),480,m,point,20,nativeMasks[previous],NativeEncounterPlacement(0x10a,record.data())));
        assert(wideMasks[previous]==(previous?0x50u:0u));
        assert(nativeMasks[previous]==(previous?0x50u:0x10u));
        frame.selection.widescreen=false;auto off=wideMasks[previous];
        assert(BossActivation(frame,record.data(),480,m,point,20,off,true)&&off==wideMasks[previous]);
        frame.selection.widescreen=true;
    }
    assert(wideMasks[0]==0 && wideMasks[1]!=0); // rejected build constructs
    assert(!(nativeMasks[0]==0 && nativeMasks[1]!=0)); // fixed build preserves original admission
    // Independently captured original native planes at the same checkpoint.
    // Moving the camera toward the authored encounter must still admit it at
    // exactly the original native boundary; this is not a blanket spawn veto.
    std::array<float,16>native{};std::ifstream baseline(argv[2],std::ios::binary);assert(baseline);
    baseline.read(reinterpret_cast<char*>(native.data()),sizeof(native));assert(baseline.gcount()==sizeof(native)&&baseline.peek()==EOF);
    bool admitted=false;
    for(float shift:{0.f,-30.f,-80.f,-120.f,-200.f,200.f}) {
        std::array<float,16>wide{};std::copy_n(planes.begin(),16,wide.begin());auto expected=native;
        for(unsigned i=0;i<4;++i){wide[12+i]-=shift*wide[i];expected[12+i]-=shift*expected[i];}
        auto mask=original(wide.data(),point,20);
        assert(BossActivation(frame,record.data(),480,wide.data(),point,20,mask,NativeEncounterPlacement(10,record.data())));
        assert(mask==original(expected.data(),point,20));admitted|=mask==0;
    }
    assert(admitted);
    for(unsigned control=0;control<7;++control) {
        auto p=record;unsigned stage=0x10a;
        if(control==0)stage=9;
        if(control==1)p[13]=0x85;
        if(control==2)p[14]=1;
        if(control==3)p[15]=1;
        if(control==4)p[0]^=1;
        if(control==5)p[8]=1;
        if(control==6){p[12]=3;p[13]=0x0e;}
        assert(!NativeEncounterPlacement(stage,p.data()));
        auto mask=wideMasks[0];const auto before=p;
        assert(BossActivation(frame,p.data(),480,planes.data(),point,20,mask,NativeEncounterPlacement(stage,p.data())));
        assert(mask==wideMasks[0]&&p==before);
    }
    assert(planes==source);
}
