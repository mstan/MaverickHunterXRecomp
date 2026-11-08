// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>

namespace MhxLoading {
inline constexpr bool Native=true;
inline std::uint64_t jobs=0,bytes=0,instructions=0;
// Original LZSS match loop 08929e84..08929ebc. At most18 output bytes;
// forward overlapping ring copies are intentional. No compressed input, stream
// ownership, file callbacks, scheduler state or decoder globals are replaced.
template<class Read8, class Write8>
inline void CopyMatch(std::uint32_t *r, std::uint32_t offset,
        std::uint32_t position, Read8 read, Write8 write) {
    r[4]=offset;r[5]=position;
    do {
        r[6]=read(r[17]+((r[4]+r[8])&4095u));
        r[9]=r[5]+r[17];
        write(r[16],r[6]);
        r[5]+=1;
        write(r[9],r[6]);
        r[8]+=1;r[16]+=1;
        r[9]=std::int32_t(r[7])<std::int32_t(r[8])?1u:0u;
        r[5]&=4095u;
    } while(r[9]==0);
}
}
