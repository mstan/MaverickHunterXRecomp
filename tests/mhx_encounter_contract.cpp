// SPDX-License-Identifier: GPL-3.0-only
// Reached Launch gate blocker: native/wide original planes and radius70.
// Private fixture contains numeric operands only, not game artwork/code.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
struct Frame {struct{bool widescreen=true;}selection;bool valid=true;};
static std::uint32_t reference(const float*m,const float*p,float radius) {
    std::uint32_t mask=0;
    for(unsigned i=0;i<4;++i) if(m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2]+m[12+i]*p[3]+radius<0)mask|=0x10u<<i;
    return mask;
}
int main(int argc,char**argv) {
    using namespace MhxWidescreen;assert(argc==2);std::ifstream in(argv[1],std::ios::binary);assert(in);
    std::array<float,70>d{};in.read((char*)d.data(),sizeof(d));assert(in.gcount()==sizeof(d)&&in.peek()==EOF);const auto original=d;
    const float width=d[0],radius=d[1];const float*point=d.data()+2,*wide=point+4,*previous=wide+16,*native=previous+16,*nativePrevious=native+16;
    assert(width==480 && radius==70 && point[0]==3700 && point[1]==-535 && point[3]==1);
    const std::array<std::uint8_t,20>first{0x00,0x40,0x67,0x45,0x00,0xc0,0x05,0xc4,0,0,0,0,4,0x93,0,0,0,0x30,0,0};
    const std::array<std::uint8_t,20>second{0x00,0x20,0x7d,0x45,0x00,0x00,0x0c,0xc3,0,0,0,0,4,0x93,0,1,0,0x30,0,0};
    assert(NativeEncounterPlacement(4,first.data())&&NativeEncounterPlacement(4,second.data()));
    auto record=first;record[17]|=1;assert(NativeEncounterPlacement(4,record.data()));
    assert(NativeEncounterPlacement(0x104,record.data())); // same title stage, other room
    Frame frame;assert(reference(wide,point,radius)==0 && reference(native,point,radius)==0x20);
    for(unsigned view=0;view<2;++view) {
        const float*m=view?previous:wide,*n=view?nativePrevious:native;
        for(float dx:{-100.f,-30.f,0.f,30.f,100.f}) {
            std::array<float,4>p{point[0]+dx,point[1],point[2],point[3]};auto mask=reference(m,p.data(),radius);
            assert(BossActivation(frame,record.data(),width,m,p.data(),radius,mask,NativeEncounterPlacement(4,record.data())));
            assert(mask==reference(n,p.data(),radius));
        }
    }
    // Independent gates, ordinary enemies, unrelated stage/placement/argument
    // keep their original wide result. No source latch or physical data writes.
    for(int control=0;control<6;++control) {
        auto p=first;unsigned stage=4;
        if(control==0)stage=6;
        if(control==1)p[13]=0x17;
        if(control==2){p[12]=3;p[13]=0x0e;}
        if(control==3)p[14]=1;
        if(control==4)p[0]^=1;
        if(control==5)p[8]=1;
        assert(!NativeEncounterPlacement(stage,p.data()));auto mask=reference(wide,point,radius);const auto before=p;
        assert(BossActivation(frame,p.data(),width,wide,point,radius,mask,NativeEncounterPlacement(stage,p.data()))&&mask==0&&p==before);
    }
    assert(!NativeEncounterPlacement(4,nullptr));frame.selection.widescreen=false;std::uint32_t mask=0;
    assert(BossActivation(frame,first.data(),width,wide,point,radius,mask,true)&&mask==0);
    assert(d==original);
}
