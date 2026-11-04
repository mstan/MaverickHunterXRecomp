// SPDX-License-Identifier: GPL-3.0-only
// Actual title helper with an external, owned 96-byte GE/RAM quad fixture.
// The decoded-layout copy below is explicit; this is not a GPU decoder test.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>

struct Frame {
    struct { bool widescreen = true; } selection;
    bool valid = true;
    double aspect = MhxWidescreen::MaximumAspect;
};
using Quad = std::array<std::uint8_t, 96>;
using Decoded = std::array<std::uint8_t, 128>;
constexpr int Stride = 32, Position = 16;
static Decoded DecodeLayoutDouble(const Quad &quad) {
    Decoded decoded; decoded.fill(0xa5);
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 3; ++j) {
        const float value = MhxWidescreen::Float(MhxWidescreen::LE32(quad.data()+i*24+12+j*4));
        std::memcpy(decoded.data()+i*Stride+Position+j*4, &value, 4);
    }
    return decoded;
}
static float X(const Decoded &d, int i) {
    float result; std::memcpy(&result, d.data()+i*Stride+Position, 4); return result;
}
int main(int argc, char **argv) {
    using namespace MhxWidescreen;
    assert(argc == 2 || argc == 3);
    Quad raw{};
    std::ifstream input(argv[1], std::ios::binary);
    assert(input.read(reinterpret_cast<char *>(raw.data()), raw.size()));
    assert(input.peek() == std::char_traits<char>::eof());
    const auto sourceBefore = raw;
    assert(BackgroundQuad(raw.data()));
    Frame frame;
    const float world[12] = {1,0,0,0,1,0,0,0,1,0,0,0};
    // Actual matrices from the single retained highway GE frame.
    float view[12] = {1,0,-0.0f,-0.0f,1,-0.0f,0,0,1,-88.349609375f,-20,-180};
    float projection[16] = {1.04962158203125f,0,0,0,0,3.73199462890625f,0,0,0,0,-1,-1,0,0,-20,0};
    auto apply = [&](Decoded &d) {
        return Background(frame, 0x1da, 24, raw.data(), 4, d.data(), Stride, Position, world, view, projection);
    };
    auto before = DecodeLayoutDouble(raw), decoded = before;
    assert(apply(decoded));
    const double shift = double(X(decoded, 0)) - X(before, 0);
    assert(shift < 0); // Actual left-edge deficiency is repaired by translation.
    const double eyeX = 88.349609375, depth = 180.0 - Float(BackgroundZ.front());
    // Independent screen-space coverage check using the actual captured camera
    // and projection. The whole original art span must cover both output edges.
    auto screenX = [&](double x) { return (1.0 + projection[0]*(x-eyeX)/depth)*960.0; };
    assert(screenX(-1100.54541015625 + shift) <= 0.001);
    assert(screenX(5845.45458984375 + shift) >= 1919.999);
    for (int i = 0; i < 4; ++i) {
        assert(std::fabs((double(X(decoded,i))-X(before,i))-shift) < 0.001);
        for (int j = 0; j < Stride; ++j)
            if (j < Position || j >= Position+4) assert(decoded[i*Stride+j] == before[i*Stride+j]);
    }
    assert(raw == sourceBefore); // No guest input or native art writes.

    frame.selection.widescreen = false; decoded = before;
    assert(apply(decoded) && decoded == before);
    frame.selection.widescreen = true;
    // A queued wide projection is still consumed after the host narrows.
    frame.aspect = NativeAspect; decoded = before;
    double consumed = 0;
    assert(Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Position,
                      world,view,projection,&consumed));
    assert(consumed == MaximumAspect && std::fabs((double(X(decoded,0))-X(before,0))-shift) < 0.001);
    // This float24 pair reproduces the actual FitEpoch01 native ratio
    // 1.7646973938641808 (diagnostic printed 1.764697), below exact native.
    projection[0] = 2.11480712890625f;
    for (double requested : {NativeAspect, MaximumAspect}) {
        frame.aspect = requested; decoded = before; consumed = 0;
        assert(Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Position,
                          world,view,projection,&consumed));
        assert(consumed == NativeAspect && decoded == before);
    }
    // Disabled remains an exact no-op with no publication, even with a
    // pending wide matrix; an invalid request never admits a matched batch.
    projection[0] = 1.04962158203125f;
    frame.selection.widescreen = false; decoded = before; consumed = 0;
    assert(Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Position,
                      world,view,projection,&consumed));
    assert(decoded == before && consumed == 0);
    frame.selection.widescreen = true;
    frame.aspect = MaximumAspect + 1; decoded = before;
    assert(!Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Position,
                       world,view,projection,&consumed));
    assert(decoded == before && consumed == 0);
    frame.aspect = MaximumAspect;
    for (float unsupportedX : {0.5f, 3.0f}) {
        projection[0] = unsupportedX; decoded = before; consumed = 0;
        assert(!Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Position,
                           world,view,projection,&consumed));
        assert(decoded == before && consumed == 0);
    }
    projection[0] = 1.04962158203125f;
    // With adequate art on both sides, retain the original parallax exactly.
    view[9] = -2500; decoded = before;
    assert(apply(decoded) && decoded == before);
    // The opposite finite edge translates the same art the other way.
    view[9] = -5800; decoded = before;
    assert(apply(decoded) && X(decoded,0) > X(before,0));
    view[9] = -88.349609375f;

    // Insufficient original art must reject transactionally, never stretch/fill.
    projection[0] = 0.25f; projection[5] = float(0.25*frame.aspect); decoded = before;
    assert(!apply(decoded) && decoded == before);
    projection[0] = 1.04962158203125f; projection[5] = 3.73199462890625f;
    // A different vertex/UV contract remains an ordinary unmodified draw.
    raw[0] ^= 1; decoded = before;
    assert(apply(decoded) && decoded == before); raw = sourceBefore;
    assert(Background(frame, 0x1db,24,raw.data(),4,decoded.data(),Stride,Position,world,view,projection));
    assert(decoded == before);
    // Decoded position/stride contracts fail before a partial modification.
    decoded[Position+4] ^= 1; const auto badPosition = decoded;
    assert(!apply(decoded) && decoded == badPosition);
    decoded = before;
    assert(!Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Stride-8,world,view,projection));
    assert(decoded == before);
    float nonIdentity[12]; std::memcpy(nonIdentity, world, sizeof(world)); nonIdentity[9] = 1;
    assert(!Background(frame,0x1da,24,raw.data(),4,decoded.data(),Stride,Position,nonIdentity,view,projection));
    assert(decoded == before);
    if (argc == 3) {
        Quad second{};
        std::ifstream other(argv[2], std::ios::binary);
        assert(other.read(reinterpret_cast<char *>(second.data()), second.size()));
        assert(other.peek() == std::char_traits<char>::eof());
        assert(BackgroundQuad(second.data()));
        // Actual two quad payloads embedded among unrelated prefix/middle/tail
        // vertices. Count is deliberately not four or a multiple of four.
        constexpr int mergedCount = 11;
        std::vector<std::uint8_t> mergedRaw(mergedCount*24, 0);
        std::memcpy(mergedRaw.data()+24, sourceBefore.data(), 96);
        std::memcpy(mergedRaw.data()+6*24, second.data(), 96);
        std::vector<std::uint8_t> merged(mergedCount*Stride, 0xa5);
        for (int i = 0; i < mergedCount; ++i) for (int j = 0; j < 3; ++j) {
            const float value = Float(LE32(mergedRaw.data()+i*24+12+j*4));
            std::memcpy(merged.data()+i*Stride+Position+j*4, &value, 4);
        }
        const auto mergedBefore = merged, rawBefore = mergedRaw;
        auto mergedApply = [&]() {
            return Background(frame,0x1da,24,mergedRaw.data(),mergedCount,merged.data(),Stride,Position,world,view,projection);
        };
        assert(mergedApply());
        for (int i = 0; i < mergedCount; ++i) for (int j = 0; j < Stride; ++j) {
            const bool changedX = ((i >= 1 && i < 5) || (i >= 6 && i < 10)) && j >= Position && j < Position+4;
            if (!changedX) assert(merged[i*Stride+j] == mergedBefore[i*Stride+j]);
        }
        for (int i : {1,2,3,4,6,7,8,9}) {
            float oldX, newX;
            std::memcpy(&oldX, mergedBefore.data()+i*Stride+Position, 4);
            std::memcpy(&newX, merged.data()+i*Stride+Position, 4);
            assert(std::fabs((double(newX)-oldX)-shift) < 0.001);
        }
        assert(mergedRaw == rawBefore);
        merged = mergedBefore;
        merged[6*Stride+Position+4] ^= 1;
        const auto lateMismatch = merged;
        assert(!mergedApply() && merged == lateMismatch);
        // Aspect publication is also transactional. A malformed later quad
        // cannot publish a render aspect, even in the native identity epoch.
        consumed = 0;
        assert(!Background(frame,0x1da,24,mergedRaw.data(),mergedCount,merged.data(),Stride,Position,
                           world,view,projection,&consumed));
        assert(merged == lateMismatch && consumed == 0);
        projection[0] = 2.11480712890625f;
        assert(!Background(frame,0x1da,24,mergedRaw.data(),mergedCount,merged.data(),Stride,Position,
                           world,view,projection,&consumed));
        assert(merged == lateMismatch && consumed == 0);
        merged = mergedBefore; consumed = 0;
        assert(Background(frame,0x1da,24,mergedRaw.data(),mergedCount,merged.data(),Stride,Position,
                          world,view,projection,&consumed));
        assert(merged == mergedBefore && consumed == NativeAspect);
        projection[0] = 1.04962158203125f;
        frame.aspect = NativeAspect; merged = mergedBefore; consumed = 0;
        assert(Background(frame,0x1da,24,mergedRaw.data(),mergedCount,merged.data(),Stride,Position,
                          world,view,projection,&consumed));
        assert(merged != mergedBefore && consumed == MaximumAspect);
        frame.aspect = MaximumAspect;
        merged = mergedBefore; frame.selection.widescreen = false;
        assert(mergedApply() && merged == mergedBefore);
        frame.selection.widescreen = true;
    }
    std::cout << "PASS actual backdrop fixture: coverage, translation, preservation, identity and rejection\n";
    return 0;
}
