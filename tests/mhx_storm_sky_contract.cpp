// SPDX-License-Identifier: GPL-3.0-only
// Actual constant-UV Storm gradient vertices supplied privately.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
struct Frame {
    struct {bool widescreen=true;} selection;
    bool valid=true;
    double aspect=MhxWidescreen::NativeAspect;
};
constexpr int Stride=32,Position=20;
static float x(const std::vector<std::uint8_t> &d,int i) {
    float f;std::memcpy(&f,d.data()+i*Stride+Position,4);return f;
}
static std::vector<std::uint8_t> decode(const std::vector<std::uint8_t> &raw) {
    std::vector<std::uint8_t> d(raw.size()/24*Stride,0xa5);
    for(unsigned i=0;i<raw.size()/24;++i) std::memcpy(d.data()+i*Stride+Position,raw.data()+i*24+12,12);
    return d;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2);std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::vector<std::uint8_t> raw((std::istreambuf_iterator<char>(input)),{});
    assert(raw.size()==86*24);const auto original=raw,before=decode(raw);Frame frame;
    DialogueMaterial material{true,4,0x707,128,1,0xff03,0,0x43ddf};
    float world[12]={1,0,0,0,1,0,0,0,1,3753.375f,940,0};
    float view[12]={1,0,0,0,1,0,0,0,1,-3753.0625f,-940,-180};
    float projection[16]={1.04962158203125f,0,0,0,0,3.73199462890625f,0,0,0,0,-1,-1,0,0,-20,0};
    auto apply=[&](std::vector<std::uint8_t> &d,double *consumed=nullptr,unsigned stage=0x203,unsigned texgen=0) {
        return StormSky(frame,stage,material,texgen,0x1da,24,raw.data(),int(raw.size()/24),
            d.data(),Stride,Position,world,view,projection,consumed);
    };
    // Original32:9 rejection: the visibleY=94.95 outer row ends inside the
    // viewport, about90 pixels from the left edge of a1920-wide output.
    const double oldLeft=1.04962158203125*(-1077.5648193359375+.3125)/(180+1066.8826904296875);
    assert((oldLeft+1)*960>80 && (oldLeft+1)*960<100);
    for(double aspect:{NativeAspect,2048./826,MaximumAspect}) for(float translation:{-12.5f,.3125f,8.f}) {
        projection[0]=float(projection[5]/aspect);world[9]=-view[9]+translation;
        auto d=before;double consumed=-1;assert(apply(d,&consumed) && std::fabs(consumed-aspect)<.000001);
        if(aspect==NativeAspect) assert(d==before);
        for(unsigned i=0;i<raw.size()/24;++i) {
            const int side=StormSkySide(raw.data()+i*24);
            if(side && aspect!=NativeAspect) {
                const double depth=180.-Float(LE32(raw.data()+i*24+20));
                const double clip=(x(d,i)+translation)*projection[0]/depth;
                assert(side<0?clip<=-1.:clip>=1.);
            } else assert(x(d,i)==x(before,i));
            for(int j=0;j<Stride;++j)
                if(!side || j<Position || j>=Position+4) assert(d[i*Stride+j]==before[i*Stride+j]);
        }
        assert(raw==original);
    }
    for(int control=0;control<4;++control) {
        auto d=before;double consumed=-1;frame.selection.widescreen=control!=0;material.format=control==1?5:4;
        assert(apply(d,&consumed,control==2?1:0x203,control==3?1:0) && d==before && consumed==-1);
    }
    frame.selection.widescreen=true;material.format=4;
    int last=-1;for(unsigned i=0;i<raw.size()/24;++i) if(StormSkySide(raw.data()+i*24)) last=int(i);
    assert(last>0);auto d=before;d[last*Stride+Position+4]^=1;const auto bad=d;double consumed=-1;
    assert(!apply(d,&consumed) && d==bad && consumed==-1);
}
