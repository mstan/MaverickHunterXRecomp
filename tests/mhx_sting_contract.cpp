// SPDX-License-Identifier: GPL-3.0-only
// Actual Sting entry camera/view and six connected outer backdrop primitives.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <vector>
struct Frame {struct{bool widescreen=true;}selection;bool valid=true;double aspect=MhxWidescreen::NativeAspect;};
static std::vector<std::uint8_t> read(const char *p) {std::ifstream f(p,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),{}};}
static float value(const std::vector<std::uint8_t>&b,int i,int off) {float f;std::memcpy(&f,b.data()+i*32+off,4);return f;}
static std::vector<std::uint8_t> decode(const std::vector<std::uint8_t>&b,float scale,float offset) {
    std::vector<std::uint8_t>d(b.size()/24*32,0xa5);
    for(unsigned i=0;i<b.size()/24;++i){float uv[2]={MhxWidescreen::LE16(b.data()+i*24)*scale+offset,MhxWidescreen::LE16(b.data()+i*24+2)/512.f};std::memcpy(d.data()+i*32,uv,8);std::memcpy(d.data()+i*32+16,b.data()+i*24+12,12);}
    return d;
}
int main(int argc,char**argv) {
    using namespace MhxWidescreen;assert(argc==4);
    const auto raw=read(argv[1]),c=read(argv[2]),v=read(argv[3]);assert(raw.size()==648&&c.size()==108&&v.size()==36);
    float camera[27],originalView[9];std::memcpy(camera,c.data(),108);std::memcpy(originalView,v.data(),36);
    assert(camera[0]==-90 && camera[16]==-180 && camera[18]==2000 && camera[12]==180 && camera[13]==30 && camera[26]==90);
    const auto originalRaw=raw;Frame f;float world[12]={1,0,0,0,1,0,0,0,1,0,0,0};
    DialogueMaterial m{};m.textured=true;m.format=5;m.size=0x707;m.bufferWidth=128;m.mode=1;m.clut=0xff03;m.scissor2=0x43ddf;
    const double nativeHalf=180*NativeAspect/3.7320508075688772;
    for(double aspect:{NativeAspect,2048./826,MaximumAspect}) for(float scale:{1.f/128,1.f/512}) for(float offset:{0.f,.125f}) {
        f.aspect=aspect;float eye[9];std::memcpy(eye,originalView,sizeof eye);const auto originalCamera=std::vector<float>(camera,camera+27);
        assert(BoundaryView(f,camera,eye,eye+3,nativeHalf));
        assert(std::fabs((eye[0]-nativeHalf*aspect/NativeAspect)-(-90-nativeHalf))<.00002);
        assert(std::equal(camera,camera+27,originalCamera.begin()));
        float view[12]={1,0,0,0,1,0,0,0,1,-eye[0],-40,-180},proj[16]{};
        proj[0]=float(3.7320508075688772/aspect);proj[5]=float(3.7320508075688772);proj[11]=-1;
        auto d=decode(raw,scale,offset);const auto before=d;double consumed=-1;
        assert(StingBackdrop(f,2,m,0,0,0x1da,24,raw.data(),int(raw.size()/24),d.data(),32,16,0,2,world,view,proj,&consumed));
        assert(consumed>0);unsigned edges=0;
        for(int i=0;i<int(raw.size()/24);++i) {
            const bool edge=StingBackdropLeft(raw.data()+i*24);edges+=edge;
            if(!edge || aspect==NativeAspect) for(int j=0;j<32;++j)assert(d[i*32+j]==before[i*32+j]);
            else {
                const float x=value(d,i,16),oldX=value(before,i,16),z=value(d,i,24);
                const double depth=-z-view[11],ndc=(x+view[9])*proj[0]/depth;
                assert(x<=oldX && ndc<=-1+.000001);
                const double slope=z==-1100?128./916.66668701171875:(z==-742.5?63.:-63.)/137.5;
                assert(std::fabs((value(d,i,0)-value(before,i,0))-(x-oldX)*slope*scale)<.00001);
                for(int j=0;j<32;++j)if(j>=4&&j<16||j>=20)assert(d[i*32+j]==before[i*32+j]);
            }
        }
        assert(edges==11 && raw==originalRaw);
        // Native recording separates these six primitives; the renderer may
        // also merge them. Both paths must produce exactly the same operands.
        int first=0;
        for(int n:{6,4,4,3,6,4}) {
            std::vector<std::uint8_t>part(raw.begin()+first*24,raw.begin()+(first+n)*24);
            auto out=decode(part,scale,offset);double seen=-1;
            assert(StingBackdrop(f,2,m,0,0,0x1da,24,part.data(),n,out.data(),32,16,0,2,world,view,proj,&seen));
            assert(std::equal(out.begin(),out.end(),d.begin()+first*32));first+=n;
        }
        assert(first==27);
        // Current paused rendering uses exactly the same qualified entry anchor.
        float storedView[16]={1,0,0,0,0,1,0,0,0,0,1,0,90,-40,-180,1},storedProj[16]{};
        storedProj[0]=float(3.7320508075688772/NativeAspect);storedProj[5]=float(3.7320508075688772);storedProj[11]=-1;
        auto x=Bits(90),p=Bits(storedProj[0]);assert(PausedUpload(f,2,5,2,camera,storedView,storedProj,x,p));
        assert(std::fabs(Float(x)+eye[0])<.00002);
        for(int control=0;control<5;++control) {
            auto material=m;auto out=before;consumed=-1;unsigned stage=2,wrap=0,fmt=2;
            if(control==0)stage=7;if(control==1)material.format=4;if(control==2)wrap=1;
            if(control==3)f.selection.widescreen=false;
            if(control==4)f.valid=false;
            assert(StingBackdrop(f,stage,material,wrap,0,0x1da,24,raw.data(),27,out.data(),32,16,0,fmt,world,view,proj,&consumed)&&out==before&&consumed==-1);
            f.selection.widescreen=true;f.valid=true;
        }
        auto out=before;out[25*32+24]^=1;const auto invalid=out;consumed=-1;
        // Penultimate vertex is the last qualified edge: failure is atomic.
        assert(!StingBackdrop(f,2,m,0,0,0x1da,24,raw.data(),27,out.data(),32,16,0,2,world,view,proj,&consumed)&&out==invalid&&consumed==-1);
        auto variant=raw;variant[25*24]^=1;out=before;consumed=-1;
        assert(StingBackdrop(f,2,m,0,0,0x1da,24,variant.data(),27,out.data(),32,16,0,2,world,view,proj,&consumed)&&out==before&&consumed==-1);
        auto turned=before;float rotated[12];std::memcpy(rotated,view,sizeof rotated);rotated[0]=.99f;consumed=-1;
        assert(StingBackdrop(f,2,m,0,0,0x1da,24,raw.data(),27,turned.data(),32,16,0,2,world,rotated,proj,&consumed)&&turned==before&&consumed==-1);
    }
}
