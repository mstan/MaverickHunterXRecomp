// SPDX-License-Identifier: GPL-3.0-only
// Original far-sky GE geometry facts are a private fixture; no atlas artwork.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <array>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
struct Frame {
    struct {bool widescreen=true;} selection;
    bool valid=true;
    double aspect=MhxWidescreen::NativeAspect;
};
static std::vector<std::uint8_t> decode(const std::vector<std::uint8_t> &raw) {
    std::vector<std::uint8_t> d(raw.size()/24*32,0xa5);
    for(unsigned i=0;i<raw.size()/24;++i) std::memcpy(d.data()+i*32+16,raw.data()+i*24+12,12);
    return d;
}
static float pos(const std::vector<std::uint8_t> &d,int i,int j) {
    float result;std::memcpy(&result,d.data()+i*32+16+j*4,4);return result;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::uint32_t n;input.read(reinterpret_cast<char*>(&n),4);assert(n==19);
    std::vector<std::vector<std::uint8_t>> batches;
    for(unsigned i=0;i<n;++i) {
        std::uint32_t count;input.read(reinterpret_cast<char*>(&count),4);assert(count>=3 && count<=10);
        std::vector<std::uint8_t> raw(count*24);input.read(reinterpret_cast<char*>(raw.data()),raw.size());assert(input.gcount()==std::streamsize(raw.size()));
        batches.push_back(raw);
    }
    assert(input.peek()==EOF);
    std::vector<std::uint8_t> merged;
    for(const auto &raw:batches) merged.insert(merged.end(),raw.begin(),raw.end());
    Frame frame;const DialogueMaterial m{true,5,0x707,128,1,0xff03,0,0x43ddf};
    float world[12]={1,0,0,0,1,0,0,0,1,0,0,0},view[12]={1,0,0,0,1,0,0,0,1,-90,-20,-180};
    float projection[16]={};projection[5]=3.73199462890625f;projection[11]=-1;
    for(double aspect:{NativeAspect,16.0/9,2048.0/826,MaximumAspect}) for(float eyeX:{90.f,124.5f,176.4f,400.f,1010.f}) {
        projection[0]=float(projection[5]/aspect);view[9]=-eyeX;
        double left=1e9,right=-1e9,measuredScale=0;
        std::map<std::array<std::uint32_t,3>,std::array<float,3>> sharedPositions;
        for(const auto &raw:batches) {
            const auto source=raw;auto d=decode(raw);const auto before=d;double consumed=-1;
            auto apply=[&](auto &out,const DialogueMaterial &material,unsigned stage=4) {
                return LaunchSky(frame,stage,material,0x1da,24,raw.data(),int(raw.size()/24),
                    out.data(),32,16,world,view,projection,&consumed);
            };
            assert(apply(d,m) && std::fabs(consumed-aspect)<.000001);
            for(unsigned i=0;i<raw.size()/24;++i) {
                assert(LaunchSkyVertex(raw.data()+i*24));
                for(int at=0;at<24;++at) {auto bad=raw;bad[i*24+at]^=1;assert(!LaunchSkyVertex(bad.data()+i*24));}
                // Geometry is only translated and uniformly zoomed: relative
                // cloud X/Y distances have the SAME scale, never a wide stretch.
                const double y0=pos(before,i,1),y1=pos(d,i,1),horizon=-10.303187370300293;
                const double scale=std::fabs(y0-horizon)<.001?0:(y1-horizon)/(y0-horizon);
                if(scale) {
                    if(measuredScale) assert(std::fabs(scale-measuredScale)<.00001);
                    else measuredScale=scale;
                } else assert(y1==y0);
                if(i) assert(std::fabs((pos(d,i,0)-pos(d,0,0))-
                    (pos(before,i,0)-pos(before,0,0))*measuredScale)<.001);
                std::array<std::uint32_t,3> key;
                for(int j=0;j<3;++j) key[j]=LE32(raw.data()+i*24+12+j*4);
                const std::array<float,3> output{pos(d,i,0),pos(d,i,1),pos(d,i,2)};
                const auto inserted=sharedPositions.emplace(key,output);
                // The old13-strip domain independently panned one side of a
                // shared edge and skipped the adjacent mixed batch.
                assert(inserted.second || inserted.first->second==output);
                const double depth=-view[11]-pos(d,i,2),ndc=(pos(d,i,0)+view[9])*projection[0]/depth;
                left=std::min(left,ndc);right=std::max(right,ndc);
                for(int j=0;j<32;++j) if(j<16 || j>=24) assert(d[i*32+j]==before[i*32+j]);
            }
            assert(raw==source);
            if(aspect==NativeAspect) assert(d==before);
            if(eyeX==1010) assert(d==before); // Water entry needs no left-edge fill.
            auto bad=before;bad[16]^=1;const auto invalid=bad;consumed=-1;
            assert(!apply(bad,m) && bad==invalid && consumed==-1);
            for(int control=0;control<5;++control) {
                auto material=m;auto out=before;consumed=-1;frame.selection.widescreen=true;
                if(control==0)material.format=4;
                if(control==1)material.scissor2^=1;
                if(control==2)frame.selection.widescreen=false;
                if(control==3)frame.valid=false;
                assert(apply(out,material,control==4?0x304:4) && out==before && consumed==-1);
                frame.selection.widescreen=true;frame.valid=true;
            }
        }
        assert(measuredScale>=.99999);
        if(aspect>NativeAspect) assert(left<=-1+.000001 && right>=1-.000001);
        if(aspect<2.5) assert(std::fabs(measuredScale-1)<.000001); // Fit only pans.
        // Normal GPU execution can coalesce adjacent PRIMs into one decode;
        // GE recording instead emits the19 individual packets above.
        auto d=decode(merged);const auto before=d;double consumed=-1;
        assert(LaunchSky(frame,4,m,0x1da,24,merged.data(),int(merged.size()/24),d.data(),32,16,world,view,projection,&consumed));
        assert(std::fabs(consumed-aspect)<.000001);
        if(aspect==NativeAspect || eyeX==1010) assert(d==before);
        auto mixed=merged;mixed.resize(mixed.size()+24,0);auto out=decode(mixed);const auto original=out;consumed=-1;
        assert(LaunchSky(frame,4,m,0x1da,24,mixed.data(),int(mixed.size()/24),out.data(),32,16,world,view,projection,&consumed));
        assert(out==original && consumed==-1); // Unqualified authored data stays atomic.
    }
    // Later authored source/pose variants are atomic no-ops, not host errors.
    auto altered=batches[0];altered[0]^=1;auto d=decode(altered);const auto before=d;
    double consumed=-1;
    assert(LaunchSky(frame,4,m,0x1da,24,altered.data(),int(altered.size()/24),d.data(),32,16,world,view,projection,&consumed) && d==before && consumed==-1);
    const auto &raw=batches[0];
    for(int control=0;control<3;++control) {
        auto out=decode(raw);const auto original=out;consumed=-1;
        float shiftedWorld[12],turnedView[12];std::memcpy(shiftedWorld,world,sizeof(world));std::memcpy(turnedView,view,sizeof(view));
        if(control==0)shiftedWorld[9]=30;
        if(control==1)turnedView[0]=.999f;
        if(control==2)shiftedWorld[10]=5;
        assert(LaunchSky(frame,4,m,0x1da,24,raw.data(),int(raw.size()/24),out.data(),32,16,shiftedWorld,turnedView,projection,&consumed) && out==original && consumed==-1);
    }
    std::cout<<"PASS 19 reached sky strips: shared-edge continuity, no later right pan, full horizontal coverage, uniform cloud proportions, fixed horizon, UV/source preservation, guards\n";
}
