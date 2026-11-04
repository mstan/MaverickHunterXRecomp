// SPDX-License-Identifier: GPL-3.0-only
// Actual title helper; explicit FLOAT_3 layout double of donor
// Step_PosS16Through (signed X/Y, unsigned Z). This does not test the GPU JIT.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <iostream>
#include <vector>

struct Frame {
    struct { bool widescreen = true; } selection;
    bool valid = true;
    double aspect = MhxWidescreen::MaximumAspect;
};
constexpr int Stride = 32, Position = 16;
static void Word(std::uint8_t *p, unsigned value) { p[0] = value & 255; p[1] = (value >> 8) & 255; }
static void Pair(std::vector<std::uint8_t> &raw, int pair, int x, int y, int width, int height, int z) {
    for (int j = 0; j < 2; ++j) {
        auto *v = raw.data() + (pair*2+j)*16;
        Word(v, j ? width : 0); Word(v+2, j ? height : 0);
        Word(v+8, x + j*width); Word(v+10, y + j*height); Word(v+12, z);
    }
}
static std::vector<std::uint8_t> DecodeLayoutDouble(const std::vector<std::uint8_t> &raw) {
    using namespace MhxWidescreen;
    std::vector<std::uint8_t> d((raw.size()/16)*Stride, 0xa5);
    for (std::size_t i = 0; i < raw.size()/16; ++i) for (int j = 0; j < 3; ++j) {
        const auto *v = raw.data()+i*16;
        const float value = float(j == 2 ? int(LE16(v+12)) : Signed16(v+8+j*2));
        std::memcpy(d.data()+i*Stride+Position+j*4, &value, 4);
    }
    return d;
}
static float X(const std::vector<std::uint8_t> &d, int i) {
    float x; std::memcpy(&x,d.data()+i*Stride+Position,4); return x;
}
int main() {
    using namespace MhxWidescreen;
    const std::array<std::uint32_t, 5> originalWords{
        0xa2050010u,0x0e20a761u,0x90850000u,0xa6240008u,0xa6240018u,
    };
    assert(PauseOriginalCode(originalWords));
    for (int i = 0; i < 5; ++i) {
        auto wrong = originalWords; wrong[i] ^= 1;
        assert(!PauseOriginalCode(wrong));
    }
    const std::array<std::uint32_t, 4> hudWords{
        0x0e24964au,0xa6240008u,0x340bfff7u,0xa6240018u,
    };
    assert(HudOriginalCode(hudWords));
    for (int i = 0; i < 4; ++i) {
        auto wrong = hudWords; wrong[i] ^= 1;
        assert(!HudOriginalCode(wrong));
    }
    std::vector<std::uint8_t> raw(6*16, 0x5a);
    Pair(raw,0,0,2,12,16,-9);       // Captured HUD depth: must remain untouched.
    Pair(raw,1,299,56,168,24,-10);   // Captured pause icon bounds/depth.
    Pair(raw,2,16,235,16,16,-2);     // Captured pause glyph bounds/depth.
    const auto sourceBefore = raw;
    const auto before = DecodeLayoutDouble(raw);
    Frame frame;
    float projection[16] = {1.04962158203125f,0,0,0,0,3.73199462890625f,0,0,0,0,-1,-1,0,0,-20,0};
    auto apply = [&](std::vector<std::uint8_t> &d, unsigned scene=5, unsigned controller=2, bool code=true) {
        return FrameUI(frame,scene,controller,false,false,code,0x80011e,16,raw.data(),6,d.data(),Stride,Position,projection);
    };
    for (double aspect : {16.0/9.0,21.0/9.0,MaximumAspect}) {
        projection[0] = float(double(projection[5])/aspect);
        auto decoded = before;
        assert(apply(decoded));
        const double outputHeight = 540, outputWidth = outputHeight*aspect;
        for (int i = 2; i < 6; ++i) {
            // Independent display-space contract: original 16:9 UI pixel size,
            // centered in the wider output, rather than stretched with world.
            const double nativeX = Signed16(raw.data()+i*16+8);
            const double expected = (outputWidth-outputHeight*NativeAspect)/2 + nativeX*outputHeight/272;
            assert(std::fabs(X(decoded,i)*outputWidth/480 - expected) < 0.001);
        }
        for (int i = 0; i < 6; ++i) for (int j = 0; j < Stride; ++j) {
            const bool changedX = i >= 2 && j >= Position && j < Position+4;
            if (!changedX) assert(decoded[i*Stride+j] == before[i*Stride+j]);
        }
        assert(raw == sourceBefore);
    }
    projection[0] = 1.04962158203125f;
    // Actual render projection controls pending epochs in both resize directions.
    frame.aspect = NativeAspect;
    auto decoded = before;
    assert(apply(decoded) && decoded != before);
    frame.aspect = MaximumAspect;
    projection[0] = 2.11480712890625f; // Same actual native ratio as FitEpoch01.
    decoded = before;
    assert(apply(decoded) && decoded == before);
    projection[0] = 1.04962158203125f;
    for (unsigned scene : {0u,3u,8u}) { decoded = before; assert(apply(decoded,scene) && decoded == before); }
    for (unsigned state : {0u,4u}) { decoded = before; assert(apply(decoded,5,state) && decoded == before); }
    decoded = before; assert(!apply(decoded,5,2,false) && decoded == before);
    frame.selection.widescreen = false;
    assert(apply(decoded,5,2,false) && decoded == before);
    frame.selection.widescreen = true; frame.valid = false;
    assert(apply(decoded) && decoded == before); frame.valid = true;
    // A later glyph mismatch must not partially transform the earlier icon.
    decoded = before; decoded[5*Stride+Position+4] ^= 1;
    const auto bad = decoded;
    assert(!apply(decoded) && decoded == bad);
    decoded = before;
    assert(!FrameUI(frame,5,2,false,false,true,0x80011e,16,raw.data(),5,decoded.data(),Stride,Position,projection));
    assert(decoded == before);
    Word(raw.data()+5*16+12,-9);
    assert(!apply(decoded) && decoded == before); raw = sourceBefore;
    assert(FrameUI(frame,5,2,false,false,true,0x11e,16,raw.data(),6,decoded.data(),Stride,Position,projection));
    assert(decoded == before); // World-space layout is never admitted.
    assert(FrameUI(frame,5,2,false,false,true,0x80011e,16,raw.data(),2,decoded.data(),Stride,Position,projection));
    assert(decoded == before); // HUD-only batch is never admitted.
    projection[0] = 0.5f;
    assert(!apply(decoded) && decoded == before);
    // Same pass now handles original, unmodified HUD source bytes. Left/right
    // edge distance AND width are checked independently in output pixels.
    std::vector<std::uint8_t> hud(6*16,0x5a);
    Pair(hud,0,20,2,24,16,-9);
    Pair(hud,1,466,2,8,16,-9);
    Pair(hud,2,232,2,24,16,-9); // Crosses center: BOTH vertices keep left anchor.
    const auto hudSource = hud, hudBefore = DecodeLayoutDouble(hud);
    auto hudApply = [&](std::vector<std::uint8_t> &d) {
        return FrameUI(frame,3,0,true,true,false,0x80011e,16,hud.data(),6,d.data(),Stride,Position,projection);
    };
    for (double aspect : {16.0/9.0,21.0/9.0,MaximumAspect}) {
        projection[0] = float(double(projection[5])/aspect);
        frame.aspect = NativeAspect; // Requested Native, actual GE still wide.
        auto d = hudBefore; assert(hudApply(d));
        const double h=540, w=h*aspect;
        for (int i = 0; i < 6; ++i) {
            const int originalX=Signed16(hud.data()+i*16+8);
            const double expected = i/2 == 1 ? w-(480-originalX)*h/272 : originalX*h/272;
            assert(std::fabs(X(d,i)*w/480-expected) < 0.001);
            for (int j = 0; j < Stride; ++j)
                if (j < Position || j >= Position+4) assert(d[i*Stride+j] == hudBefore[i*Stride+j]);
        }
        assert(hud == hudSource);
    }
    frame.aspect = MaximumAspect; projection[0] = 2.11480712890625f;
    auto d = hudBefore; assert(hudApply(d) && d == hudBefore); // GE native, request wide.
    projection[0] = 1.04962158203125f;
    frame.selection.widescreen = false; assert(hudApply(d) && d == hudBefore);
    frame.selection.widescreen = true;
    assert(FrameUI(frame,3,0,false,true,false,0x80011e,16,hud.data(),6,d.data(),Stride,Position,projection));
    assert(d == hudBefore); // No live player: no HUD-domain adoption.
    // HUD+pause combined batch is one transaction, never double-transformed.
    decoded = before;
    assert(FrameUI(frame,5,2,true,true,true,0x80011e,16,raw.data(),6,decoded.data(),Stride,Position,projection));
    assert(X(decoded,1) < X(before,1) && X(decoded,2) != X(before,2) && X(decoded,4) != X(before,4));
    decoded = bad;
    assert(!FrameUI(frame,5,2,true,true,true,0x80011e,16,raw.data(),6,decoded.data(),Stride,Position,projection));
    assert(decoded == bad);
    decoded = before;
    assert(!FrameUI(frame,5,2,true,false,true,0x80011e,16,raw.data(),6,decoded.data(),Stride,Position,projection));
    assert(decoded == before);
    std::cout << "PASS HUD+pause: edge/center proportionality, original-source/native/off identity, epochs and atomic guards\n";
}
