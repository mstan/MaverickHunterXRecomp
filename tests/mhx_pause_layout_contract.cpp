// SPDX-License-Identifier: GPL-3.0-only
// Reached weapons/subtanks/options/confirmation/control-config operands are
// supplied privately. No artwork or guest executable is part of this fixture.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
struct Frame {
    struct {bool widescreen=true;} selection;
    bool valid=true;
    double aspect=MhxWidescreen::NativeAspect;
};
struct Record {MhxWidescreen::DialogueMaterial material;std::array<std::uint8_t,32> raw;};
static std::array<std::uint8_t,64> decode(const std::array<std::uint8_t,32> &raw) {
    using namespace MhxWidescreen;std::array<std::uint8_t,64> d;d.fill(0xa5);
    for(int i=0;i<2;++i) for(int j=0;j<3;++j) {
        const float v=float(j==2?LE16(raw.data()+i*16+12):Signed16(raw.data()+i*16+8+j*2));
        std::memcpy(d.data()+i*32+16+j*4,&v,4);
    }
    return d;
}
static float x(const std::array<std::uint8_t,64> &d,int i) {
    float value;std::memcpy(&value,d.data()+i*32+16,4);return value;
}
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2);std::ifstream input(argv[1],std::ios::binary);assert(input);
    char magic[8];input.read(magic,8);assert(std::memcmp(magic,"MHXPAUS1",8)==0);
    std::uint32_t n;input.read(reinterpret_cast<char*>(&n),4);assert(n>200 && n<1000);
    std::vector<Record> records;
    for(unsigned i=0;i<n;++i) {
        std::array<std::uint32_t,8> m;Record r;
        input.read(reinterpret_cast<char*>(m.data()),32);assert(input.gcount()==32);
        r.material={bool(m[0]),m[1],m[2],m[3],m[4],m[5],m[6],m[7]};
        input.read(reinterpret_cast<char*>(r.raw.data()),32);assert(input.gcount()==32);records.push_back(r);
    }
    assert(input.peek()==EOF);
    Frame frame;float projection[16]={};projection[5]=3.73199462890625f;projection[11]=-1;
    unsigned left=0,right=0,tabs=0,bridges=0,choices=0;
    for(double aspect:{16.0/9,2048.0/826,MaximumAspect}) {
        projection[0]=float(projection[5]/aspect);
        const double height=540,width=height*aspect;
        for(const auto &r:records) {
            const auto &raw=r.raw;const auto captured=raw;auto d=decode(raw);const auto before=d;
            const int u=LE16(raw.data()),v=LE16(raw.data()+2),u1=LE16(raw.data()+16),v1=LE16(raw.data()+18);
            const int sx=Signed16(raw.data()+8),sy=Signed16(raw.data()+10),depth=LE16(raw.data()+12);
            auto apply=[&](auto &out,const DialogueMaterial *m,unsigned scene=5) {
                return FrameUI(frame,scene,2,false,false,true,0x80011e,16,raw.data(),2,
                    out.data(),32,16,projection,nullptr,m);
            };
            assert(apply(d,&r.material));
            const bool help=depth==65534 && (sy==215 || sy==217 || sy==235 || sy==237) && sx<=264;
            const bool choice=depth==65526 && u==160 && v==120 && u1==224 && v1==144 && sy==234;
            const bool rightContent=depth==65526 && sy>=54 && sx>=272;
            const bool tab=depth==65526 && (sy==21 || sy==25);
            const bool bridge=depth==65526 && sy==0 && ((u==0 && v==0 && u1==176 && v1==24) ||
                (u==0 && v==232 && u1==168 && v1==256));
            if(help || choice) {
                ++left;choices+=choice;
                for(int i=0;i<2;++i) assert(std::fabs(x(d,i)*width/480-Signed16(raw.data()+i*16+8)*height/272)<.001);
                assert(x(d,0)<240+(sx-240)*NativeAspect/aspect);
            }
            if(rightContent) {
                ++right;
                for(int i=0;i<2;++i) assert(std::fabs((480-x(d,i))*width/480-(480-Signed16(raw.data()+i*16+8))*height/272)<.001);
            }
            if(tab) {++tabs;assert(aspect<2 || x(d,1)<=480);}
            if(bridge) {
                ++bridges;
                if(v==0) {
                    assert(std::fabs(x(d,0)*width/480-112*height/272)<.001);
                    assert(std::fabs(x(d,1)*width/480-(width-192*height/272))<.001);
                    // The actual line ends at atlas U88, halfway across this
                    // 176px sprite. Its visible endpoint, not the transparent
                    // rectangle edge, must meet the second bridge at X200.
                    assert(std::fabs((x(d,0)+x(d,1))*.5*width/480-(width/2-40*height/272))<.001);
                } else {
                    assert(std::fabs(x(d,0)*width/480-(width/2-40*height/272))<.001);
                    assert(std::fabs(x(d,1)*width/480-(width-112*height/272))<.001);
                }
            }
            else assert(std::fabs((x(d,1)-x(d,0))*width/480-(u1-u)*height/272)<.001);
            for(int i=0;i<2;++i) for(int j=0;j<32;++j)
                if(j<16 || j>=20) assert(d[i*32+j]==before[i*32+j]);
            assert(raw==captured);
            // Foreign material preserves the existing centered layout.
            auto centered=before;assert(apply(centered,nullptr));
            auto foreign=r.material;foreign.clut^=1;auto other=before;
            assert(apply(other,&foreign) && other==centered);
            // Off/native identity and validated current render epoch.
            frame.selection.widescreen=false;other=before;assert(apply(other,&r.material) && other==before);
            frame.selection.widescreen=true;const float actual=projection[0];
            projection[0]=float(projection[5]/NativeAspect);other=before;
            assert(apply(other,&r.material) && other==before);projection[0]=actual;
            auto bad=before;bad[52]^=1;const auto invalid=bad;assert(!apply(bad,&r.material) && bad==invalid);
            // Entry/exit phase gates share exactly the same layout contract.
            for(unsigned scene:{4u,6u,7u}) {other=before;assert(apply(other,&r.material,scene) && other==d);}
            if(help || choice || rightContent) {
                // Reached opening/closing translations are +/-300 native
                // pixels. Reflow must preserve the entire component's motion,
                // including each letter's spacing and the YES/NO highlight.
                auto moving=raw;const int offset=rightContent?300:-300;
                for(int i=0;i<2;++i) {
                    const unsigned value=std::uint16_t(Signed16(raw.data()+i*16+8)+offset);
                    moving[i*16+8]=value&255;moving[i*16+9]=value>>8;
                }
                auto moved=decode(moving);
                assert(FrameUI(frame,5,2,false,false,true,0x80011e,16,moving.data(),2,
                    moved.data(),32,16,projection,nullptr,&r.material));
                for(int i=0;i<2;++i)
                    assert(std::fabs((x(moved,i)-x(d,i))*width/480-offset*height/272)<.001);
            }
        }
    }
    assert(left>100 && right>100 && tabs>=60 && bridges==30 && choices==3);
    std::cout<<"PASS reached pause tabs, help/confirmation, content, bridges, proportional cells, native/off/material/atomic controls\n";
}
