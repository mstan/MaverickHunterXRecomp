// SPDX-License-Identifier: GPL-3.0-only
// Actual10 YES, confirmed scene11, fade, and later StageSelect source draws.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
struct Frame {struct {bool widescreen=true;} selection;bool valid=true;double aspect=MhxWidescreen::NativeAspect;};
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);
    const std::vector<std::uint8_t> fixture{std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
    assert(fixture.size()>4);const unsigned count=LE32(fixture.data());assert(count==389);
    std::size_t at=4;unsigned yes=0,loading=0,dialogueRejections=0;
    constexpr int Stride=20,Position=4;
    Frame frame;float projection[16]={};projection[5]=3.732050657272339f;projection[11]=-1;
    for(unsigned draw=0;draw<count;++draw) {
        assert(at+40<=fixture.size());const unsigned kind=LE32(fixture.data()+at),n=LE32(fixture.data()+at+4);
        const DialogueMaterial material{bool(LE32(fixture.data()+at+8)),LE32(fixture.data()+at+12),LE32(fixture.data()+at+16),
            LE32(fixture.data()+at+20),LE32(fixture.data()+at+24),LE32(fixture.data()+at+28),
            LE32(fixture.data()+at+32),LE32(fixture.data()+at+36)};at+=40;
        assert(at+n*16<=fixture.size());const std::vector<std::uint8_t> raw(fixture.begin()+at,fixture.begin()+at+n*16);at+=n*16;
        std::vector<std::uint8_t> decoded(n*Stride,0xa5);
        for(unsigned i=0;i<n;++i) for(unsigned j=0;j<3;++j) {
            const float value=float(j==2?LE16(raw.data()+i*16+12):Signed16(raw.data()+i*16+8+j*2));
            std::memcpy(decoded.data()+i*Stride+Position+j*4,&value,4);
        }
        const bool hud=material.textured && material.format==4 && material.size==0x708 && material.bufferWidth==256 &&
            material.mode==1 && material.clut==0xff03;
        const auto render=[&](unsigned scene,auto &d,const float *p,double &consumed) {
            bool dialogue=false;
            assert(DialogueUI(frame,PausePresentation(scene,2),material,0x80011e,16,raw.data(),n,
                d.data(),Stride,Position,p,dialogue,&consumed));assert(!dialogue);
            return FrameUI(frame,scene,2,hud,true,true,0x80011e,16,raw.data(),n,d.data(),Stride,Position,p,&consumed,&material);
        };
        for(double aspect: {NativeAspect,2048./826,MaximumAspect}) {
            frame.aspect=aspect;projection[0]=projection[5]/float(aspect);
            auto before=decoded,exit=decoded;double beforeAspect=0,exitAspect=0;
            assert(render(5,before,projection,beforeAspect));assert(render(11,exit,projection,exitAspect));
            assert(before==exit && beforeAspect==exitAspect);
            if(kind<3) {
                assert(exitAspect>0);
                if(aspect==NativeAspect) assert(exit==decoded);
                const auto *v=raw.data();const bool highlight=LE16(v)==160 && LE16(v+2)==120 && LE16(v+12)==65526;
                if(highlight) {
                    ++yes;float x;std::memcpy(&x,exit.data()+Position,4);
                    assert(x==float(Signed16(v+8)/(aspect/NativeAspect)));
                }
            } else {++loading;assert(exitAspect==0 && exit==decoded);}
            // With no owned pause state, the old dialogue classifier really
            // does capture some of these YES/help glyphs (the observed bug).
            if(kind==1 && aspect!=NativeAspect) {
                auto old=decoded;bool handled=false;double consumed=0;
                assert(DialogueUI(frame,false,material,0x80011e,16,raw.data(),n,old.data(),Stride,Position,
                    projection,handled,&consumed));dialogueRejections+=handled;
            }
        }
        frame.aspect=MaximumAspect;projection[0]=projection[5]/float(NativeAspect);
        auto pending=decoded;double consumed=0;assert(render(11,pending,projection,consumed));
        assert(pending==decoded && (consumed==0 || consumed==NativeAspect)); // Actual native epoch stays native.
        float ortho[16]={};ortho[0]=ortho[5]=ortho[15]=1;
        auto teardown=decoded;consumed=0;assert(render(11,teardown,ortho,consumed));assert(teardown==decoded && consumed==0);
        if(kind<3) {auto invalid=decoded;consumed=0;assert(!FrameUI(frame,5,2,hud,true,true,0x80011e,16,
            raw.data(),n,invalid.data(),Stride,Position,ortho,&consumed,&material));assert(invalid==decoded);}
        frame.selection.widescreen=false;auto off=decoded;consumed=0;assert(render(11,off,nullptr,consumed));assert(off==decoded && consumed==0);
        frame.selection.widescreen=true;
    }
    assert(at==fixture.size() && yes==9 && loading>0 && dialogueRejections>0);
    assert(PausePresentation(11,2) && !PausePresentation(11,0) && !PausePresentation(11,1) && !PausePresentation(11,3));
    assert(!PausePresentation(8,2) && !PausePresentation(9,2));
    std::array<std::uint32_t,4> words{0x3405000b,0xa0850010,0x0e20836e,0x24847840};assert(EscapeOriginalCode(words));
    for(unsigned i=0;i<4;++i) {auto wrong=words;wrong[i]^=1;assert(!EscapeOriginalCode(wrong));}
    return 0;
}
