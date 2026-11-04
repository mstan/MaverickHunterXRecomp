// SPDX-License-Identifier: GPL-3.0-only
// Differentially execute reached original Allegrex words, supplied privately.
#include "../src/mods/mhx_loading.h"
#include <array>
#include <cassert>
#include <cstring>
#include <fstream>
#include <random>
#include <vector>
using U=std::uint32_t;
int main(int argc,char **argv) {
    assert(argc==2);std::ifstream file(argv[1],std::ios::binary);assert(file);
    std::array<U,15> code{};file.read(reinterpret_cast<char*>(code.data()),60);
    assert(file.gcount()==60 && file.peek()==EOF);
    std::mt19937 random(0x8929e84);
    for(unsigned sample=0;sample<6000;++sample) {
        std::array<U,32> r{},expected{};for(auto &v:r)v=random();r[0]=0;
        r[7]=2+sample%16;r[8]=0;r[16]=0x3000;r[17]=0x1000;r[20]=0x5000;r[22]=0x5000;
        U offset=random()&4095,position=random()&4095;
        if(sample%3==0)offset=position; // Same slot and overlapping recurrence.
        if(sample%3==1)offset=(position-1)&4095;
        std::vector<std::uint8_t> memory(0xb000);for(auto &v:memory)v=std::uint8_t(random());
        std::memcpy(memory.data()+0xa244,&offset,4);std::memcpy(memory.data()+0xa250,&position,4);
        expected=r;auto reference=memory;
        // Independent instruction decoder, including original branch delay.
        U pc=0x08929e84,next=0;bool pending=false;unsigned steps=0;
        while(pc!=0x08929ec0) {
            assert(pc>=0x08929e84 && pc<0x08929ec0 && ++steps<300);
            U op=code[(pc-0x08929e84)/4],rs=(op>>21)&31,rt=(op>>16)&31,rd=(op>>11)&31;
            U address=expected[rs]+U(std::int16_t(op));bool oldPending=pending;U target=next;
            switch(op>>26) {
            case 0:if((op&63)==0x21)expected[rd]=expected[rs]+expected[rt];
                else {assert((op&63)==0x2a);expected[rd]=std::int32_t(expected[rs])<std::int32_t(expected[rt]);}break;
            case 0x23:assert(address+4<=reference.size());std::memcpy(&expected[rt],reference.data()+address,4);break;
            case 0x24:assert(address<reference.size());expected[rt]=reference[address];break;
            case 0x28:assert(address<reference.size());reference[address]=std::uint8_t(expected[rt]);break;
            case 9:expected[rt]=address;break;
            case 12:expected[rt]=expected[rs]&(op&65535);break;
            case 4:assert(!oldPending);if(expected[rs]==expected[rt]) {pending=true;next=pc+4+U(std::int32_t(std::int16_t(op))*4);}break;
            default:assert(false);
            }
            pc=oldPending?target:pc+4;if(oldPending)pending=false;
        }
        MhxLoading::CopyMatch(r.data(),offset,position,[&](U a){assert(a<memory.size());return memory[a];},
            [&](U a,U b){assert(a<memory.size());memory[a]=std::uint8_t(b);});
        assert(r==expected && memory==reference && steps==13*(r[7]+1)+2);
    }
}
