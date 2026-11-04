// SPDX-License-Identifier: GPL-3.0-only
// Reached Spark far-background batches supplied privately, without artwork.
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
static float x(const std::vector<std::uint8_t> &d,int i) {
    float f;std::memcpy(&f,d.data()+i*32+16,4);return f;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2 || argc==3);std::ifstream input(argv[1],std::ios::binary);assert(input);
    std::uint32_t batches;input.read(reinterpret_cast<char*>(&batches),4);assert(batches>20 && batches<1000);
    Frame frame;DialogueMaterial material{true,5,0x707,128,1,0xff03,0,0x43ddf};
    std::array<float,12> world{1,0,0,0,1,0,0,0,1,0,0,0},view=world;
    std::array<float,16> projection{};projection[5]=3.73199462890625f;projection[11]=-1;
    unsigned outer=0;
    for(unsigned batch=0;batch<batches;++batch) {
        std::uint32_t n;input.read(reinterpret_cast<char*>(&n),4);assert(n>=3 && n<=32);
        std::vector<std::uint8_t> raw(n*24);input.read(reinterpret_cast<char*>(raw.data()),raw.size());assert(input.gcount()==raw.size());
        const auto original=raw,before=decode(raw);
        for(double aspect:{NativeAspect,2048.0/826,MaximumAspect}) {
            projection[0]=float(projection[5]/aspect);
            view[9]=-float(180*NativeAspect/3.7320508075688772*(aspect/NativeAspect-1));view[10]=-30;view[11]=-180;
            auto d=before;double consumed=0;
            assert(SparkBackdrop(frame,8,material,0x1da,24,raw.data(),n,d.data(),32,16,
                world.data(),view.data(),projection.data(),&consumed));
            assert(consumed>=NativeAspect);
            if(aspect==NativeAspect) assert(d==before);
            for(unsigned i=0;i<n;++i) {
                // One rigid translation preserves the art, proportions and
                // every local distance. Only decoded X changes.
                assert(std::fabs((x(d,i)-x(d,0))-(x(before,i)-x(before,0)))<.0001);
                for(int j=0;j<32;++j) if(j<16 || j>=20) assert(d[i*32+j]==before[i*32+j]);
                if(Float(LE32(raw.data()+i*24+12))==-150 && Float(LE32(raw.data()+i*24+20))==-120) {
                    ++outer;assert((x(d,i)+view[9])*projection[0]/300<=-1);
                }
            }
            assert(raw==original);
            // Actual runtime batches can contain foreground vertices after
            // these wall strips. Merging must not change the wall's result
            // or move any foreground coordinates.
            auto mixed=raw;
            for(unsigned i=0;i<3;++i) {
                auto v=std::vector<std::uint8_t>(raw.begin(),raw.begin()+24);
                const float foreground=0;std::memcpy(v.data()+20,&foreground,4);
                mixed.insert(mixed.end(),v.begin(),v.end());
            }
            auto merged=decode(mixed);const auto mergedBefore=merged;
            assert(SparkBackdrop(frame,8,material,0x1da,24,mixed.data(),n+3,merged.data(),32,16,
                world.data(),view.data(),projection.data()));
            assert(std::equal(d.begin(),d.end(),merged.begin()));
            assert(std::equal(merged.begin()+n*32,merged.end(),mergedBefore.begin()+n*32));
        }
        for(int control=0;control<4;++control) {
            auto m=material;auto d=before;double consumed=0;frame.selection.widescreen=true;
            if(control==0)m.size^=1;
            if(control==1)m.scissor2^=1;
            if(control==2)frame.selection.widescreen=false;
            assert(SparkBackdrop(frame,control==3?9:8,m,0x1da,24,raw.data(),n,d.data(),32,16,
                world.data(),view.data(),projection.data(),&consumed) && d==before && consumed==0);
        }
        frame.selection.widescreen=true;auto bad=before;bad[(n-1)*32+16]^=1;const auto invalid=bad;
        assert(!SparkBackdrop(frame,8,material,0x1da,24,raw.data(),n,bad.data(),32,16,
            world.data(),view.data(),projection.data()) && bad==invalid);
        auto near=raw;const float foreground=0;
        for(unsigned i=0;i<n;++i) std::memcpy(near.data()+i*24+20,&foreground,4);
        auto d=decode(near);const auto untouched=d;double consumed=0;
        assert(SparkBackdrop(frame,8,material,0x1da,24,near.data(),n,d.data(),32,16,
            world.data(),view.data(),projection.data(),&consumed) && d==untouched && consumed==0);
    }
    assert(outer>20 && input.peek()==EOF);
    // Actual adjacent foreground pipe and mechanical primitives share this
    // atlas page and some Z=-15 vertices. They must remain wholly untouched.
    if(argc==3) {
        std::ifstream controls(argv[2],std::ios::binary);assert(controls);
        std::uint32_t count;controls.read(reinterpret_cast<char*>(&count),4);assert(count==7);
        for(unsigned c=0;c<count;++c) {
            std::uint32_t n;controls.read(reinterpret_cast<char*>(&n),4);assert(n>=3 && n<32);
            std::vector<std::uint8_t> raw(n*24);
            controls.read(reinterpret_cast<char*>(raw.data()),raw.size());assert(controls.gcount()==raw.size());
            const auto original=raw,before=decode(raw);auto d=before;double consumed=0;
            assert(SparkBackdrop(frame,8,material,0x1da,24,raw.data(),n,d.data(),32,16,
                world.data(),view.data(),projection.data(),&consumed) && d==before && consumed==0);
            assert(raw==original);
        }
        assert(controls.peek()==EOF);
    }
}
