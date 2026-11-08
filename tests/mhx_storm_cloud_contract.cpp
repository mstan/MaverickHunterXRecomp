// SPDX-License-Identifier: GPL-3.0-only
// Reached original 96-byte Storm cloud strip is supplied privately.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
struct Frame {
    struct {bool widescreen=true;} selection;
    bool valid=true;
    double aspect=MhxWidescreen::MaximumAspect;
};
constexpr int Stride=32,Position=20,UV=0;
static float value(const std::vector<std::uint8_t> &d,int i,int offset) {
    float f;std::memcpy(&f,d.data()+i*Stride+offset,4);return f;
}
static std::vector<std::uint8_t> decode(const std::vector<std::uint8_t> &raw,float scale,float uOffset) {
    std::vector<std::uint8_t> d(raw.size()/24*Stride,0xa5);
    for(unsigned i=0;i<raw.size()/24;++i) {
        for(int j=0;j<3;++j) {
            const float f=MhxWidescreen::Float(MhxWidescreen::LE32(raw.data()+i*24+12+j*4));
            std::memcpy(d.data()+i*Stride+Position+j*4,&f,4);
        }
        for(int j=0;j<2;++j) {
            const float f=MhxWidescreen::LE16(raw.data()+i*24+j*2)*(scale/32768.f)+(j?.619140625f:uOffset);
            std::memcpy(d.data()+i*Stride+UV+j*4,&f,4);
        }
    }
    return d;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2);std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::vector<std::uint8_t> raw(96);input.read(reinterpret_cast<char*>(raw.data()),96);
    assert(input.gcount()==96 && input.peek()==EOF && StormCloudQuad(raw.data()));
    const auto original=raw;Frame frame;
    DialogueMaterial material{true,4,0x807,128,1,0xff03,0,0x43ddf};
    float world[12]={1,0,0,0,1,0,0,0,1,3753.375f,900,0};
    float view[12]={1,0,0,0,1,0,0,0,1,-3753.0625f,-940,-180};
    float projection[16]={1.50518798828125f,0,0,0,0,3.73199462890625f,0,0,0,0,-1,-1,0,0,-20,0};
    auto apply=[&](std::vector<std::uint8_t> &d,double *consumed=nullptr,unsigned stage=0x203,
                   unsigned wrap=0,unsigned texgen=0) {
        return StormClouds(frame,stage,material,wrap,texgen,0x1da,24,raw.data(),int(raw.size()/24),
            d.data(),Stride,Position,UV,2,world,view,projection,consumed);
    };
    for(double aspect:{NativeAspect,16./9,2048./826,MaximumAspect})
        for(float scale:{256.f,512.f}) for(float phase:{0.f,.109375f,.99f}) for(float translation:{-12.5f,.3125f,8.f}) {
            world[9]=-view[9]+translation;projection[0]=float(projection[5]/aspect);
            frame.aspect=NativeAspect; // Actual consumed render epoch is authoritative.
            auto before=decode(raw,scale,phase),d=before;double consumed=-1;
            assert(apply(d,&consumed) && std::fabs(consumed-aspect)<.000001);
            if(aspect==NativeAspect) assert(d==before);
            else {
                const double left=value(d,2,Position),right=value(d,0,Position),depth=310;
                assert((left+translation)*projection[0]/depth<=-1.);
                assert((right+translation)*projection[0]/depth>=1.);
                // Independent display-space contract: existing center samples
                // and texture period are identical after extending the strip.
                for(double x:{-150.,0.,150.}) {
                    const double native=value(before,2,UV)+(x+180)/360*(value(before,0,UV)-value(before,2,UV));
                    const double extended=value(d,2,UV)+(x-left)/(right-left)*(value(d,0,UV)-value(d,2,UV));
                    assert(std::fabs(native-extended)<.000001);
                }
            }
            for(int i=0;i<4;++i) for(int j=0;j<Stride;++j)
                if(j>=4 && (j<Position || j>=Position+4)) assert(d[i*Stride+j]==before[i*Stride+j]);
            assert(raw==original);
        }
    projection[0]=1.50518798828125f;world[9]=3753.375f;frame.aspect=MaximumAspect;
    const auto before=decode(raw,256,.109375f);
    for(int control=0;control<8;++control) {
        raw=original;auto d=before;double consumed=-1;material.format=4;frame.selection.widescreen=true;
        if(control==0) raw[0]^=1;
        if(control==1) raw[6]^=1;
        if(control==2) raw[4]^=1;
        if(control==3) material.format=5;
        if(control==4) frame.selection.widescreen=false;
        assert(apply(d,&consumed,control==5?1:0x203,control==6?1:0,control==7?1:0));
        assert(d==before && consumed==-1);
    }
    raw=original;frame.selection.widescreen=true;material.format=4;
    auto d=before;d[Stride+UV]^=1;const auto bad=d;double consumed=-1;
    assert(!apply(d,&consumed) && d==bad && consumed==-1);
    // Normal draw batching can merge the strip with unrelated geometry.
    raw.insert(raw.end(),original.begin(),original.end());raw.insert(raw.end(),original.begin(),original.end());
    raw[96]^=1;d=decode(raw,256,.109375f);const auto batchBefore=d;
    assert(apply(d));
    for(int i=4;i<8;++i) for(int j=0;j<Stride;++j) assert(d[i*Stride+j]==batchBefore[i*Stride+j]);
    d=batchBefore;d[11*Stride+Position+4]^=1;const auto lateBad=d;consumed=-1;
    assert(!apply(d,&consumed) && d==lateBad && consumed==-1);
    std::cout<<"PASS Storm cloud coverage, preserved center/texture scale/scroll, native/off identity and atomic guards\n";
}
