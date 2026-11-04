// SPDX-License-Identifier: GPL-3.0-only
// Uses reached X/Alia GE operands supplied privately, without texture artwork.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <vector>
struct Frame {
    struct {bool widescreen=true;} selection;
    bool valid=true;
    double aspect=32.0/9;
};
static std::vector<std::uint8_t> decode(const std::vector<std::uint8_t> &raw) {
    std::vector<std::uint8_t> d(raw.size()/16*32,0xa5);
    for(unsigned i=0;i<raw.size()/16;++i) for(int j=0;j<3;++j) {
        float f=float(j==2?MhxWidescreen::LE16(raw.data()+i*16+12):MhxWidescreen::Signed16(raw.data()+i*16+8+j*2));
        std::memcpy(d.data()+i*32+16+j*4,&f,4);
    }
    return d;
}
static float xpos(const std::vector<std::uint8_t> &d,int i) {
    float f;std::memcpy(&f,d.data()+i*32+16,4);return f;
}
int main(int argc,char **argv) {
    assert(argc==2);std::ifstream input(argv[1],std::ios::binary);assert(input);
    Frame frame;using namespace MhxWidescreen;
    for(int who=0;who<2;++who) {
        std::array<float,16> projection{};input.read(reinterpret_cast<char*>(projection.data()),64);assert(input.gcount()==64);
        for(int kind=0;kind<2;++kind) {
            const int count=kind?2:4;std::vector<std::uint8_t> raw(count*16);
            input.read(reinterpret_cast<char*>(raw.data()),raw.size());assert(input.gcount()==raw.size());
            const auto captured=raw;auto decoded=decode(raw);const auto before=decoded;
            DialogueMaterial material{true,kind?4u:5u,kind?0x808u:0x908u,256,1,0xff03,0,0x43ddf};
            bool handled=false;double aspect=0;
            assert(DialogueUI(frame,false,material,0x80011e,16,raw.data(),count,decoded.data(),32,16,projection.data(),handled,&aspect));
            assert(handled && aspect>NativeAspect);
            const double ratio=aspect/NativeAspect,anchor=kind?240:(who?480:0);
            for(int i=0;i<count;++i) {
                assert(std::fabs(xpos(decoded,i)-(anchor+(Signed16(raw.data()+i*16+8)-anchor)/ratio))<.0001);
                for(int j=0;j<32;++j) if(j<16 || j>=20) assert(decoded[i*32+j]==before[i*32+j]);
            }
            if(!kind) {
                const auto a=xpos(decoded,0),b=xpos(decoded,1);
                assert(who?std::max(a,b)==480:std::min(a,b)==0);
            }
            assert(raw==captured);
            if(kind) {
                // Reached "Sigma's" apostrophe: atlas (112,0)..(128,16),
                // first-line Y=223. Compare its spacing with a baseline cell;
                // the raised glyph must receive the SAME horizontal layout.
                auto raised=captured;
                auto word=[&](int at,unsigned value) {raised[at]=value&255;raised[at+1]=value>>8;};
                word(0,112);word(2,0);word(16,128);word(18,16);
                word(10,223);word(26,239);
                auto d=decode(raised);const auto original=d;
                assert(DialogueUI(frame,false,material,0x80011e,16,raised.data(),2,d.data(),32,16,
                    projection.data(),handled) && handled);
                for(int i=0;i<2;++i) {
                    assert(std::fabs(xpos(d,i)-xpos(decoded,i))<.0001);
                    for(int j=0;j<32;++j) if(j<16 || j>=20) assert(d[i*32+j]==original[i*32+j]);
                }
            }
            // Reached Alia briefing: scene9 has no player/live 3D scene.
            // Its freshly redrawn through-mode art must not inherit the last
            // gameplay projection when the selected aspect changes.
            decoded=before;
            assert(DialogueUI(frame,false,material,0x80011e,16,raw.data(),count,decoded.data(),32,16,
                projection.data(),handled,&aspect,true) && handled && aspect==frame.aspect);
            for(int i=0;i<count;++i)
                assert(std::fabs(xpos(decoded,i)-(anchor+(Signed16(raw.data()+i*16+8)-anchor)*NativeAspect/frame.aspect))<.0001);
            // Actual native/pending-native render epochs preserve all bytes.
            auto native=projection;native[0]=float(native[5]/NativeAspect);decoded=before;
            assert(DialogueUI(frame,false,material,0x80011e,16,raw.data(),count,decoded.data(),32,16,native.data(),handled) && handled && decoded==before);
            // Material, UV, scene and off controls stay completely untouched.
            for(int control=0;control<5;++control) {
                auto m=material;raw=captured;decoded=before;handled=true;frame.selection.widescreen=true;
                if(control==0)m.format=7;
                if(control==1)m.scissor2^=1;
                if(control==2)raw[0]^=1;
                if(control==3)frame.selection.widescreen=false;
                assert(DialogueUI(frame,control==4,m,0x80011e,16,raw.data(),count,decoded.data(),32,16,projection.data(),handled));
                assert(!handled && decoded==before);
            }
            frame.selection.widescreen=true;raw=captured;decoded=before;decoded[16]^=1;const auto invalid=decoded;handled=false;
            assert(!DialogueUI(frame,false,material,0x80011e,16,raw.data(),count,decoded.data(),32,16,projection.data(),handled) && !handled && decoded==invalid);
        }
    }
    assert(input.peek()==EOF);
}
