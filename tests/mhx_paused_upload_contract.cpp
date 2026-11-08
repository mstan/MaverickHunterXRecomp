// SPDX-License-Identifier: GPL-3.0-only
// Exact frozen renderer/camera captured at original0897DB34 in candidate05.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>

struct Frame {
    struct { bool widescreen=true; } selection;
    bool valid=true;
    double aspect=MhxWidescreen::NativeAspect;
};
static std::vector<std::uint8_t> Read(const char *path) {
    std::ifstream f(path,std::ios::binary);assert(f);
    return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==3);
    const auto renderer=Read(argv[1]),rawCamera=Read(argv[2]);
    assert(renderer.size()==0x130 && rawCamera.size()==0xe4);
    std::array<float,16> view{},projection{};
    std::array<float,27> camera{};
    for(unsigned i=0;i<16;++i) {
        view[i]=Float(LE32(renderer.data()+i*4));
        projection[i]=Float(LE32(renderer.data()+0x80+i*4));
    }
    for(unsigned i=0;i<27;++i) camera[i]=Float(LE32(rawCamera.data()+i*4));
    assert(camera[0]==90 && camera[12]==180 && view[12]==-124.47122192382812f);
    const auto inputView=view,inputProjection=projection;const auto inputCamera=camera;
    const std::uint32_t vx=Bits(view[12]),px=Bits(projection[0]);
    Frame frame;
    // Each request is evaluated against the same frozen original data. Repeats
    // cannot accumulate translation, and returning to Fit restores its operand.
    for(double aspect: {1920./540,NativeAspect,2048./826,1920./540,NativeAspect}) {
        frame.aspect=aspect;auto x=vx,p=px;
        assert(PausedUpload(frame,4,5,2,camera.data(),view.data(),projection.data(),x,p));
        const double consumed=double(projection[5])/Float(p);
        assert(std::fabs(consumed-aspect)<0.000001*aspect);
        // Player at physicalX10 preserves its original native left pixel margin
        // per output height while all vertical/world and projection-Z terms stay.
        const double nativeLeft=NativeAspect*.5+(10.-90)*projection[5]/(2*180.);
        const double actualLeft=aspect*.5+(10.+Float(x))*projection[5]/(2*180.);
        assert(std::fabs(nativeLeft-actualLeft)<0.000002);
        auto x2=vx,p2=px;
        assert(PausedUpload(frame,4,5,2,camera.data(),view.data(),projection.data(),x2,p2));
        assert(x==x2 && p==p2);
        x2=vx;p2=px;
        assert(PausedUpload(frame,4,11,2,camera.data(),view.data(),projection.data(),x2,p2));
        assert(x==x2 && p==p2); // The visible Escape fade consumes the same view.
        assert(view==inputView && projection==inputProjection && camera==inputCamera);
    }
    frame.aspect=2048./826;auto x=vx,p=px;
    assert(PausedUpload(frame,4,5,2,camera.data(),view.data(),projection.data(),x,p) && x==vx && p==px);
    frame.aspect=MaximumAspect;
    for(auto scene: {0u,3u,8u,9u}) {
        x=vx;p=px;assert(PausedUpload(frame,4,scene,2,nullptr,nullptr,nullptr,x,p) && x==vx && p==px);
    }
    for(auto controller: {0u,4u}) {
        x=vx;p=px;assert(PausedUpload(frame,4,5,controller,nullptr,nullptr,nullptr,x,p) && x==vx && p==px);
    }
    frame.selection.widescreen=false;x=vx;p=px;
    assert(PausedUpload(frame,4,5,2,nullptr,nullptr,nullptr,x,p) && x==vx && p==px);
    frame.selection.widescreen=true;frame.valid=false;
    assert(PausedUpload(frame,4,5,2,nullptr,nullptr,nullptr,x,p) && x==vx && p==px);
    frame.valid=true;
    for(unsigned index: {0u,5u,11u,15u}) {
        auto bad=projection;bad[index]=0;x=vx;p=px;
        if(index==15) bad[index]=1;
        assert(!PausedUpload(frame,4,5,2,camera.data(),view.data(),bad.data(),x,p));
        assert(x==vx && p==px);
    }
    x=vx^1;p=px;
    assert(!PausedUpload(frame,4,5,2,camera.data(),view.data(),projection.data(),x,p) && x==(vx^1) && p==px);
    // Other valid camera poses retain their authored view and still get a true
    // FOV change. The helper never stretches rendered pixels or touches inputs.
    x=vx;p=px;
    assert(PausedUpload(frame,3,5,2,camera.data(),view.data(),projection.data(),x,p) && x==vx && p!=px);
    auto rotated=view;rotated[0]=0;rotated[2]=1;rotated[8]=-1;rotated[10]=0;
    x=vx;p=px;
    assert(PausedUpload(frame,4,5,2,camera.data(),rotated.data(),projection.data(),x,p) && x==vx && p!=px);
    // Scene11 persists after its world is destroyed. Loading/cleared/ortho
    // layouts are safe no-ops, while existing scene4..7 guards still reject.
    float cleared[16]={};x=vx;p=px;
    assert(PausedUpload(frame,4,11,2,camera.data(),view.data(),cleared,x,p) && x==vx && p==px);
    cleared[0]=cleared[5]=cleared[15]=1;
    assert(PausedUpload(frame,4,11,2,camera.data(),view.data(),cleared,x,p) && x==vx && p==px);
    assert(!PausedUpload(frame,4,5,2,camera.data(),view.data(),cleared,x,p) && x==vx && p==px);
    assert(PausedUpload(frame,4,11,2,nullptr,nullptr,nullptr,x,p) && x==vx && p==px);
    return 0;
}
