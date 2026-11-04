// SPDX-License-Identifier: GPL-3.0-only
// Actual five Chill sky strips and transforms are supplied privately.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <vector>
struct Frame {struct {bool widescreen=true;}selection;bool valid=true;double aspect=32.0/9;};
static std::vector<std::uint8_t> decode(const std::vector<std::uint8_t> &raw) {
    std::vector<std::uint8_t> d(raw.size()/24*32,0xa5);
    for(unsigned i=0;i<raw.size()/24;++i) std::memcpy(d.data()+i*32+16,raw.data()+i*24+12,12);
    return d;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2);std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::vector<std::uint8_t> raw(720);std::array<float,12> world{},view{};std::array<float,16> projection{};
    input.read(reinterpret_cast<char*>(raw.data()),720);assert(input.gcount()==720);
    input.read(reinterpret_cast<char*>(world.data()),48);input.read(reinterpret_cast<char*>(view.data()),48);
    input.read(reinterpret_cast<char*>(projection.data()),64);assert(input.gcount()==64 && input.peek()==EOF);
    for(int i=0;i<30;++i) assert(ChillSkyVertex(raw.data()+i*24));
    const auto original=raw;const auto before=decode(raw);Frame frame;
    DialogueMaterial material{true,5,0x707,128,1,0xff03,0,0x43ddf};
    for(double aspect:{NativeAspect,3440.0/1387,32.0/9}) {
        auto p=projection;p[0]=float(p[5]/aspect);
        auto v=view;
        // Render-only ground anchor from the actual boundary camera operands.
        v[9]=-float(-10+90*aspect/NativeAspect);
        auto decoded=before;double consumed=0;
        assert(ChillSky(frame,1,material,0x1da,24,raw.data(),30,decoded.data(),32,16,world.data(),v.data(),p.data(),&consumed));
        assert(consumed>=NativeAspect);
        if(aspect==NativeAspect) assert(decoded==before);
        else {
            float lo=1e9f,hi=-1e9f,bottom=1e9f;
            for(int i=0;i<30;++i) {
                float x;std::memcpy(&x,decoded.data()+i*32+16,4);lo=std::min(lo,x);hi=std::max(hi,x);
                float y;std::memcpy(&y,decoded.data()+i*32+20,4);bottom=std::min(bottom,y);
                for(int j=0;j<32;++j) if(j<16 || j>=24) assert(decoded[i*32+j]==before[i*32+j]);
                const auto sourceX=Float(LE32(raw.data()+i*24+12));
                if(sourceX==328.8711242675781f) assert(x==sourceX);
                const auto sourceY=Float(LE32(raw.data()+i*24+16));
                if(sourceY!=-9.930965423583984f) assert(y==sourceY);
            }
            const double depth=-v[11]+405.8313903808594;
            assert((lo+v[9])*p[0]/depth<=-1 && (hi+v[9])*p[0]/depth>=1);
            assert((bottom+v[10])*p[5]/depth<=-1);
        }
        assert(raw==original);
    }
    for(int control=0;control<4;++control) {
        auto m=material;auto decoded=before;double consumed=0;frame.selection.widescreen=true;
        if(control==0)m.size^=1;
        if(control==1)m.scissor2^=1;
        if(control==2)frame.selection.widescreen=false;
        assert(ChillSky(frame,control==3?2:1,m,0x1da,24,raw.data(),30,decoded.data(),32,16,world.data(),view.data(),projection.data(),&consumed));
        assert(decoded==before && consumed==0);
    }
    frame.selection.widescreen=true;auto near=raw;near[0]^=1;auto d=decode(near);const auto unchanged=d;
    assert(ChillSky(frame,1,material,0x1da,24,near.data(),1,d.data(),32,16,world.data(),view.data(),projection.data()) && d==unchanged);
    auto bad=before;bad[29*32+16]^=1;const auto invalid=bad;
    assert(!ChillSky(frame,1,material,0x1da,24,raw.data(),30,bad.data(),32,16,world.data(),view.data(),projection.data()) && bad==invalid);
}
