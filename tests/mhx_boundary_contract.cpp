// SPDX-License-Identifier: GPL-3.0-only
// Original reached Chill-start camera + eye/target/up are external fixtures.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
struct Frame {
    struct { bool widescreen=true; } selection;
    bool valid=true;
    double aspect=MhxWidescreen::NativeAspect;
};
int main(int argc,char **argv) {
    assert(argc==3);std::array<float,27> camera{};std::array<float,9> view{};
    std::ifstream c(argv[1],std::ios::binary),v(argv[2],std::ios::binary);
    assert(c && v);c.read(reinterpret_cast<char*>(camera.data()),sizeof(camera));
    v.read(reinterpret_cast<char*>(view.data()),sizeof(view));
    assert(c.gcount()==sizeof(camera) && v.gcount()==sizeof(view));
    const auto originalCamera=camera;
    const auto originalView=view;
    assert(camera[0]==80 && camera[16]==-10 && camera[18]==5000 && camera[26]==90);
    Frame frame;
    for(double aspect:{MhxWidescreen::NativeAspect,3440.0/1387,32.0/9}) {
        frame.aspect=aspect;view=originalView;
        assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3));
        assert(std::fabs(view[0]-(-10+90*aspect/MhxWidescreen::NativeAspect))<.0001);
        assert(view[0]==view[3]);
        for(unsigned i=1;i<9;++i) if(i!=3) assert(view[i]==originalView[i]);
        assert(camera==originalCamera);
    }
    // A shared shake offset is preserved; physical bounds are unchanged.
    view=originalView;view[0]+=2;view[3]+=2;
    assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3));
    assert(std::fabs(view[0]-(-8+90*frame.aspect/MhxWidescreen::NativeAspect))<.0001);
    // Midstage remains unchanged, and the opposite end anchors to the right.
    camera[0]=1000;view=originalView;view[0]=view[3]=1000;
    assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3) && view[0]==1000);
    camera[0]=4910;view[0]=view[3]=4910;
    assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3));
    assert(std::fabs(view[0]-(5000-90*frame.aspect/MhxWidescreen::NativeAspect))<.001); // float ULP at X=4800.
    camera=originalCamera;frame.selection.widescreen=false;view=originalView;
    assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3) && view==originalView);
    frame.selection.widescreen=true;camera[0]=0;view=originalView;
    assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3) && view==originalView);
    // Spark/Launch preserve the SAME native left-edge pixel margin, including
    // at the physical player limit. A farther background-camera clamp must
    // not push X out of view; their background layers are handled separately.
    const double visibleHalf=180*MhxWidescreen::NativeAspect/3.7320508075688772;
    for(float left:{-90.f,0.f}) for(double aspect:{MhxWidescreen::NativeAspect,2048.0/826,32.0/9}) {
        camera=originalCamera;camera[16]=left;camera[0]=left+90;
        view=originalView;view[0]=view[3]=camera[0];frame.aspect=aspect;
        const auto physical=camera;
        assert(MhxWidescreen::BoundaryView(frame,camera.data(),view.data(),view.data()+3,visibleHalf));
        const double originalLeft=physical[0]-visibleHalf;
        assert(std::fabs(view[0]-visibleHalf*aspect/MhxWidescreen::NativeAspect-originalLeft)<.00002);
        assert(camera==physical);
    }
}
