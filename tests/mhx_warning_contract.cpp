// SPDX-License-Identifier: GPL-3.0-only
// Actual red-flash-on operands are supplied as a private geometry fixture.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <vector>
struct Frame {struct {bool widescreen=true;} selection;bool valid=true;double aspect=32.0/9;};
static std::vector<std::uint8_t> decode(const std::array<std::uint8_t,96> &raw) {
    std::vector<std::uint8_t> d(128,0xa5);
    for(int i=0;i<4;++i) std::memcpy(d.data()+i*32+16,raw.data()+i*24+12,12);
    return d;
}
static float x(const std::vector<std::uint8_t> &d,int i) {
    float f;std::memcpy(&f,d.data()+i*32+16,4);return f;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2);std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::array<std::uint8_t,96> raw{};std::array<float,12> world{},view{};std::array<float,16> projection{};
    input.read(reinterpret_cast<char*>(raw.data()),96);
    input.read(reinterpret_cast<char*>(world.data()),48);input.read(reinterpret_cast<char*>(view.data()),48);
    input.read(reinterpret_cast<char*>(projection.data()),64);assert(input.gcount()==64 && input.peek()==EOF);
    const auto original=raw;const auto decodedOriginal=decode(raw);
    DialogueMaterial material{true,4,0x505,32,1,0xff03,0,0x43ddf};Frame frame;
    auto decoded=decodedOriginal;double consumed=0;
    assert(WarningFlash(frame,material,0x19f,24,raw.data(),4,decoded.data(),32,16,world.data(),view.data(),projection.data(),&consumed));
    assert(consumed>NativeAspect && x(decoded,0)<x(decodedOriginal,0) && x(decoded,1)>x(decodedOriginal,1));
    for(double aspect:{NativeAspect,16.0/9,21.0/9,32.0/9}) {
        auto p=projection;p[0]=float(p[5]/aspect);decoded=decodedOriginal;
        assert(WarningFlash(frame,material,0x19f,24,raw.data(),4,decoded.data(),32,16,world.data(),view.data(),p.data(),&consumed));
        if(aspect==NativeAspect) assert(decoded==decodedOriginal);
        else {
            // Both actual view-space clip edges are beyond the full viewport.
            const double left=(x(decoded,0)+view[9])*p[0]/100;
            const double right=(x(decoded,1)+view[9])*p[0]/100;
            assert(left<=-1 && right>=1);
        }
        for(int i=0;i<4;++i) for(int j=0;j<32;++j)
            if(j<16 || j>=20) assert(decoded[i*32+j]==decodedOriginal[i*32+j]);
        assert(raw==original);
    }
    for(int control=0;control<6;++control) {
        auto m=material;raw=original;decoded=decodedOriginal;consumed=0;frame.selection.widescreen=true;
        if(control==0)m.size=0x907; // Actual separate WARNING artwork atlas.
        if(control==1)raw[8]^=1;
        if(control==2)raw[0]=1;
        if(control==3)m.scissor2^=1;
        if(control==4)frame.selection.widescreen=false;
        if(control==5)raw[12]^=128; // Near geometry must not become a fill.
        assert(WarningFlash(frame,m,0x19f,24,raw.data(),4,decoded.data(),32,16,world.data(),view.data(),projection.data(),&consumed));
        assert(decoded==decodedOriginal && consumed==0);
    }
    frame.selection.widescreen=true;raw=original;decoded=decodedOriginal;decoded[16]^=1;
    const auto malformed=decoded;
    assert(!WarningFlash(frame,material,0x19f,24,raw.data(),4,decoded.data(),32,16,world.data(),view.data(),projection.data()) && decoded==malformed);
}
