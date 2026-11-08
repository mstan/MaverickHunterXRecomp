// SPDX-License-Identifier: GPL-3.0-only
// Reached native source geometry; includes every outdoor row and split top row.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
struct Frame {struct {bool widescreen=true;} selection;bool valid=true;double aspect=MhxWidescreen::NativeAspect;};
int main(int argc,char **argv) {
    using namespace MhxWidescreen;
    assert(argc>=2 && argc<=4);std::ifstream file(argv[1],std::ios::binary);assert(file);
    const std::vector<std::uint8_t> fixture{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
    assert(fixture.size()>4);const unsigned groups=LE32(fixture.data());assert(groups>=15);
    std::vector<std::vector<std::uint8_t>> draws;std::size_t at=4;
    for(unsigned i=0;i<groups;++i) {
        assert(at+4<=fixture.size());const unsigned n=LE32(fixture.data()+at);at+=4;assert(n==4 || n==6);
        assert(at+n*24<=fixture.size());draws.emplace_back(fixture.begin()+at,fixture.begin()+at+n*24);at+=n*24;
        if(!BoomerSkyGroup(draws.back().data(),n)) {
            std::fprintf(stderr,"Rejected fixture group%u count%u\n",i,n);
            for(unsigned j=0;j<n;++j) {const auto *v=draws.back().data()+j*24;
                std::fprintf(stderr,"u%u v%u xyz%g,%g,%g\n",LE16(v),LE16(v+2),Float(LE32(v+12)),Float(LE32(v+16)),Float(LE32(v+20)));}
            assert(false);
        }
    }
    assert(at==fixture.size());
    if(argc==4) {
        std::ifstream cityFile(argv[3],std::ios::binary);assert(cityFile);
        const std::vector<std::uint8_t> city{std::istreambuf_iterator<char>(cityFile),std::istreambuf_iterator<char>()};
        assert(city.size()>=4 && LE32(city.data())==4);std::size_t pos=4;
        for(unsigned i=0;i<4;++i) {
            assert(pos+4<=city.size());const unsigned n=LE32(city.data()+pos);pos+=4;assert(n==4 || n==8);
            assert(pos+n*24<=city.size());draws.emplace_back(city.begin()+pos,city.begin()+pos+n*24);pos+=n*24;
            assert(BoomerCityGroup(draws.back().data(),n));
        }
        assert(pos==city.size());
    }
    constexpr int Stride=20,Position=4;
    const DialogueMaterial material{true,5,0x707,128,1,0xff03,0,0x43ddf};
    const float world[12]={1,0,0,0,1,0,0,0,1,0,0,0};float view[12]={1,0,0,0,1,0,0,0,1,-1000,-2110,-180};
    Frame frame;float projection[16]={};projection[5]=3.732050657272339f;projection[11]=-1;
    const auto decode=[&](const auto &raw) {
        std::vector<std::uint8_t> d(raw.size()/24*Stride,0xa5);
        for(unsigned i=0;i<raw.size()/24;++i) std::memcpy(d.data()+i*Stride+Position,raw.data()+i*24+12,12);
        return d;
    };
    for(double aspect: {NativeAspect,2048./826,MaximumAspect}) {
        frame.aspect=aspect;projection[0]=projection[5]/float(aspect);
        for(const auto &raw:draws) {
            const auto original=raw;auto d=decode(raw),before=d;double consumed=0;
            assert(BoomerSky(frame,6,material,0x1da,24,raw.data(),int(raw.size()/24),d.data(),Stride,Position,
                world,view,projection,&consumed));assert(consumed==aspect || std::fabs(consumed-aspect)<1e-6);
            const double depth=180-Float(LE32(raw.data()+20));
            const float edge=float(std::max(1150.,1000.+depth/projection[0]+.05));
            for(unsigned i=0;i<raw.size()/24;++i) for(unsigned j=0;j<Stride;++j) {
                const bool change=aspect!=NativeAspect && Float(LE32(raw.data()+i*24+12))==1150 && j>=Position && j<Position+4;
                if(!change) assert(d[i*Stride+j]==before[i*Stride+j]);
            }
            if(aspect==NativeAspect) assert(d==before);
            else for(unsigned i=0;i<raw.size()/24;++i) if(Float(LE32(raw.data()+i*24+12))==1150) {
                float x;std::memcpy(&x,d.data()+i*Stride+Position,4);assert(x==edge);
                assert((double(x)-1000)*projection[0]/depth>=1);
            }
            assert(raw==original);
        }
    }
    // Real producer batching can merge unrelated primitives and alternating
    // strips. Validate the entire batch before any qualified write.
    std::vector<std::uint8_t> mixed(4*24,0);
    if(argc>=3) {
        std::ifstream control(argv[2],std::ios::binary);assert(control);
        mixed={std::istreambuf_iterator<char>(control),std::istreambuf_iterator<char>()};assert(mixed.size()==4*24);
        for(unsigned i=0;i<4;++i) assert(!BoomerSkyPotential(mixed.data()+i*24));
    }
    for(const auto &raw:draws) mixed.insert(mixed.end(),raw.begin(),raw.end());
    auto baseline=decode(mixed);frame.aspect=MaximumAspect;projection[0]=projection[5]/float(frame.aspect);
    const auto run=[&](const auto &raw,auto &decoded,const float *w,const float *v,const float *p,unsigned stage=6) {
        double consumed=0;assert(BoomerSky(frame,stage,material,0x1da,24,raw.data(),int(raw.size()/24),decoded.data(),
            Stride,Position,w,v,p,&consumed));return consumed;
    };
    auto d=baseline;assert(run(mixed,d,world,view,projection)>0 && d!=baseline);
    for(unsigned i=0;i<4*Stride;++i) assert(d[i]==baseline[i]);
    auto noOp=[&](const auto &raw,const float *w=nullptr,const float *v=nullptr,const float *p=nullptr,unsigned stage=6) {
        auto output=decode(raw),before=output;
        assert(run(raw,output,w?w:world,v?v:view,p?p:projection,stage)==0 && output==before);
    };
    noOp(mixed,world,view,projection,5);frame.selection.widescreen=false;noOp(mixed);frame.selection.widescreen=true;
    frame.valid=false;noOp(mixed);frame.valid=true;
    float moved[12];std::memcpy(moved,world,sizeof moved);moved[9]=1;noOp(mixed,moved);
    float rotated[12];std::memcpy(rotated,view,sizeof rotated);rotated[0]=0;rotated[2]=1;noOp(mixed,world,rotated);
    std::memcpy(rotated,view,sizeof rotated);rotated[9]=-1200;noOp(mixed,world,rotated);
    float invalid[16];std::memcpy(invalid,projection,sizeof invalid);invalid[11]=0;noOp(mixed,world,view,invalid);
    auto bad=mixed;bad[4*24+2]^=1;noOp(bad);
    bad=mixed;bad[bad.size()-24+2]^=1;noOp(bad);
    auto partial=draws[0];partial.resize(partial.size()-24);noOp(partial);
    d=baseline;d[d.size()-Stride+Position]^=1;const auto badDecoded=d;
    assert(run(mixed,d,world,view,projection)==0 && d==badDecoded);
    return 0;
}
