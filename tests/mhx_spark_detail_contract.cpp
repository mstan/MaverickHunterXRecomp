// SPDX-License-Identifier: GPL-3.0-only
// Actual three706/64 wall-detail strips; no texture artwork.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <vector>
struct Frame {struct{bool widescreen=true;}selection;bool valid=true;double aspect=MhxWidescreen::MaximumAspect;};
static float x(const std::vector<unsigned char>&d,unsigned i){float f;std::memcpy(&f,d.data()+i*32+16,4);return f;}
int main(int argc,char**argv){using namespace MhxWidescreen;assert(argc==2);std::ifstream in(argv[1],std::ios::binary);unsigned n;in.read((char*)&n,4);assert(n==3);Frame frame;
std::array<float,12>w{1,0,0,0,1,0,0,0,1,0,0,0},view=w;std::array<float,16>p{};p[5]=3.73199462890625f;p[11]=-1;
DialogueMaterial m{true,5,0x706,64,1,0xff03,0,0x43ddf};
while(n--){unsigned count;in.read((char*)&count,4);std::vector<unsigned char>raw(count*24);in.read((char*)raw.data(),raw.size());const auto original=raw;std::vector<unsigned char>before(count*32,0xa5);for(unsigned i=0;i<count;++i)std::memcpy(before.data()+i*32+16,raw.data()+i*24+12,12);
for(double a:{NativeAspect,2048.0/826,MaximumAspect}){p[0]=float(p[5]/a);view[9]=-float(180*NativeAspect/3.7320508075688772*(a/NativeAspect-1));view[10]=-30;view[11]=-180;auto d=before;double consumed=0;assert(SparkBackdrop(frame,8,m,0x1da,24,raw.data(),count,d.data(),32,16,w.data(),view.data(),p.data(),&consumed));const float shift=a==NativeAspect?0.f:float(std::min(0.,-double(view[9])-300/p[0]+150-.05));for(unsigned i=0;i<count;++i){assert(std::fabs(x(d,i)-x(before,i)-shift)<.0001);for(unsigned j=0;j<32;++j)if(j<16||j>=20)assert(d[i*32+j]==before[i*32+j]);}assert(raw==original);}
{auto wrong=m;wrong.bufferWidth=128;auto d=before;double consumed=0;assert(SparkBackdrop(frame,8,wrong,0x1da,24,raw.data(),count,d.data(),32,16,w.data(),view.data(),p.data(),&consumed)&&d==before&&consumed==0);}
for(unsigned i=0;i<count;++i){raw[i*24]^=1;}auto d=before;double consumed=0;assert(SparkBackdrop(frame,8,m,0x1da,24,raw.data(),count,d.data(),32,16,w.data(),view.data(),p.data(),&consumed)&&d==before&&consumed==0);}
assert(in.peek()==EOF);}
