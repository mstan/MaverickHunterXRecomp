// SPDX-License-Identifier: GPL-3.0-only
#include "PspllrDigest.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>

static std::string hex(const std::array<std::uint8_t,32> &d) {
    std::string s;for(auto v:d) {char p[3];std::snprintf(p,3,"%02x",unsigned(v));s+=p;}return s;
}
int main(int argc,char **argv) {
    for(bool native:{false,true}) {
        for(unsigned size:{0u,3u,63u,64u,65u,4097u,1000000u}) {
            std::vector<std::uint8_t> data(size,'a');
            if(size==3)data={'a','b','c'};
            PspllrDigest::Stream hash(native),reference(false);
            const bool admitted=hash.native();
#if defined(_WIN32) && !defined(PSPLLR_NO_SYSTEM_SHA)
            assert(admitted==native);
#else
            assert(!admitted);
#endif
            for(unsigned i=0;i<size;i+=17)assert(hash.update(data.data()+i,std::min(17u,size-i)));
            assert(reference.update(data.data(),size));
            std::array<std::uint8_t,32> actual{},expected{};
            assert(hash.finish(actual) && reference.finish(expected) && actual==expected);
            if(size==0)assert(hex(actual)=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
            if(size==3)assert(hex(actual)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        }
        if(argc==2) {
            std::ifstream file(argv[1],std::ios::binary);assert(file);
            auto start=std::chrono::steady_clock::now();PspllrDigest::Stream hash(native);
            const bool admitted=hash.native();std::array<std::uint8_t,65536> buffer{};
            std::uint64_t total=0;
            while(file) {
                file.read(reinterpret_cast<char*>(buffer.data()),buffer.size());auto count=file.gcount();
                assert(hash.update(buffer.data(),std::uint32_t(count)));total+=count;
            }
            assert(file.eof());std::array<std::uint8_t,32> digest{};assert(hash.finish(digest));
            assert(total==470515712 && hex(digest)=="da9d4b1a4af58a8e7b4fab325dcc95c44df7e2124f9b1edbf4284491bc69db27");
            std::printf("FULL_IMAGE_SHA256_PASS backend=%s seconds=%.6f bytes=%llu\n",admitted?"system":"portable",
                std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(),
                static_cast<unsigned long long>(total));
        }
    }
}
