// SPDX-License-Identifier: GPL-3.0-only
// Matched original native/wide matrices are supplied as a private raw fixture.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <vector>
struct Frame { struct { bool widescreen = true; } selection; bool valid = true; };
static std::uint32_t reference(const float *m,const float *p,float radius) {
    std::uint32_t mask=0;
    for(unsigned i=0;i<4;++i) {
        const float d=m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2]+m[12+i]*p[3]+radius;
        if(d<0) mask|=0x10u<<i;
    }
    return mask;
}
int main(int argc,char **argv) {
    assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::array<float,70> data{};
    input.read(reinterpret_cast<char *>(data.data()),sizeof(data));
    assert(input.gcount()==sizeof(data) && input.peek()==EOF);
    const auto original=data;
    const float width=data[0],radius=data[1];
    const auto *point=data.data()+2,*wide=data.data()+6,*previous=wide+16;
    const auto *native=previous+16,*nativePrevious=native+16;
    Frame frame;std::array<std::uint8_t,20> placement{};
    placement[12]=4;placement[13]=0x80;
    auto mask=reference(wide,point,radius);
    assert(mask==0 && reference(native,point,radius)==0x20);
    assert(MhxWidescreen::BossActivation(frame,placement.data(),width,wide,point,radius,mask) && mask==0x20);
    mask=reference(previous,point,radius);
    assert(MhxWidescreen::BossActivation(frame,placement.data(),width,previous,point,radius,mask));
    assert(mask==reference(nativePrevious,point,radius));
    for(float dx:{-300.f,-180.f,-90.f,-40.f,0.f,40.f,90.f,180.f,300.f}) {
        std::array<float,4> p{point[0]+dx,point[1],point[2],point[3]};
        mask=reference(wide,p.data(),radius);
        assert(MhxWidescreen::BossActivation(frame,placement.data(),width,wide,p.data(),radius,mask));
        assert(mask==reference(native,p.data(),radius));
    }
    mask=0x80;
    assert(MhxWidescreen::BossActivation(frame,placement.data(),width,wide,point,radius,mask) && mask==0xa0);
    // Already-native matrices preserve the original float predicate exactly.
    mask=0x10;
    assert(MhxWidescreen::BossActivation(frame,placement.data(),width,native,point,radius,mask) && mask==0x10);
    frame.selection.widescreen=false;mask=0x40;
    assert(MhxWidescreen::BossActivation(frame,nullptr,0,nullptr,nullptr,0,mask) && mask==0x40);
    frame.selection.widescreen=true;placement[13]=0x81;
    assert(MhxWidescreen::BossActivation(frame,placement.data(),0,nullptr,nullptr,0,mask) && mask==0x40);
    // Ordinary actors keep wide activation in play, but entry uses the same
    // authored native predicate as the boss. No success/activation flag changes.
    placement[13]=0x17;mask=reference(wide,point,radius);
    assert(MhxWidescreen::BossActivation(frame,placement.data(),width,wide,point,radius,mask) && mask==0);
    assert(MhxWidescreen::BossActivation(frame,placement.data(),width,wide,point,radius,mask,true));
    assert(mask==reference(native,point,radius));
    mask=0x40;
    placement[13]=0x80;std::array<float,16> invalid{};
    assert(!MhxWidescreen::BossActivation(frame,placement.data(),width,invalid.data(),point,radius,mask) && mask==0x40);
    assert(!MhxWidescreen::BossActivation(frame,placement.data(),123,wide,point,radius,mask) && mask==0x40);
    assert(data==original);
}
