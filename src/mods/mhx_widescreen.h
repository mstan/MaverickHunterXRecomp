// SPDX-License-Identifier: GPL-3.0-only
// MHX USA v1.01 view math. Original instruction sites live in the title producer.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace MhxWidescreen {
constexpr double NativeAspect = 480.0 / 272.0;
constexpr double MaximumAspect = 32.0 / 9.0;
constexpr std::uint32_t NativeAspectBits = 0x3fe1e1e2u;

inline float Float(std::uint32_t bits) {
    float result;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}
inline std::uint32_t Bits(float value) {
    std::uint32_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}
template<class Frame> inline bool Active(const Frame &frame) {
    // The core owns selection and the single per-frame drawable snapshot.
    // An invalid/minimized drawable keeps the native instruction's result.
    return frame.selection.widescreen && frame.valid;
}
template<class Frame> inline bool Aspect(const Frame &frame, double &aspect) {
    aspect = frame.aspect;
    return std::isfinite(aspect) && aspect >= NativeAspect && aspect <= MaximumAspect;
}

// Boss placement 04/80/00 starts an encounter, not just visible geometry.
// Its authored activation must use native planes in BOTH current/previous
// views. Early wide entry precedes resource publication and starts its script
// with the entrance camera. Ordinary placements retain expanded activation.
// Reconstruct only horizontal native planes from the actual consumed matrix;
// unchanged vertical planes supply focal/height, so resize epochs, camera pose
// and shake do not depend on the newly requested host aspect. The original
// normalizer copies plane W=1 unchanged (0892612C/34); subtract that bias before
// combining plane translations and restore it after normalization.
template<class Frame>
inline bool BossActivation(const Frame &frame, const std::uint8_t *placement,
                           float nativeWidth, const float *matrix, const float *point,
                           float radius, std::uint32_t &outside) {
    if (!Active(frame)) return true;
    if (!placement) return false;
    if (placement[12] != 4 || placement[13] != 0x80 || placement[14] != 0)
        return true;
    if (!matrix || !point || (nativeWidth != 480 && nativeWidth != 320) ||
            !std::isfinite(radius) || radius < 0 || point[3] != 1) return false;
    for (unsigned i = 0; i < 16; ++i) if (!std::isfinite(matrix[i])) return false;
    for (unsigned i = 0; i < 4; ++i) if (!std::isfinite(point[i])) return false;
    std::array<double, 4> x{}, y{}, z{}, wideZ{};
    for (unsigned i = 0; i < 4; ++i) {
        x[i] = double(matrix[i*4]) - matrix[i*4+1];
        y[i] = double(matrix[i*4+2]) - matrix[i*4+3];
        z[i] = double(matrix[i*4+2]) + matrix[i*4+3];
        wideZ[i] = double(matrix[i*4]) + matrix[i*4+1];
    }
    const auto length = [](const auto &v) { return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]); };
    const double nx=length(x), ny=length(y), nz=length(z), nwz=length(wideZ);
    if (nx <= 0 || ny <= 0 || nz <= 0 || nwz <= 0) return false;
    const double slope = double(nativeWidth)/272.0 * nz/ny;
    // Native or pending-native matrices preserve the original float predicate.
    if (std::fabs(nwz/nx-slope) <= 0.000001*(1+slope)) return true;
    double xy=0, xz=0, yz=0, zz=0;
    for (unsigned i=0;i<3;++i) {
        xy+=x[i]*y[i]/(nx*ny); xz+=x[i]*z[i]/(nx*nz);
        yz+=y[i]*z[i]/(ny*nz); zz+=wideZ[i]*z[i]/(nwz*nz);
    }
    if (std::fabs(xy)>0.00001 || std::fabs(xz)>0.00001 ||
            std::fabs(yz)>0.00001 || std::fabs(zz-1)>0.00001 || nwz/nx < slope)
        return false;
    z[3] -= 2;
    const double scale = 1/std::sqrt(1+slope*slope);
    std::uint32_t result = outside & ~0x30u;
    for (unsigned side=0;side<2;++side) {
        double distance = 1+radius;
        const double sign = side ? -1 : 1;
        for (unsigned i=0;i<4;++i)
            distance += (sign*x[i]/nx+slope*z[i]/nz)*scale*point[i];
        if (!std::isfinite(distance)) return false;
        if (distance < 0) result |= 0x10u << side;
    }
    outside = result;
    return true;
}

// After the original mtc1 a0,f24. This operand is later used only in the
// horizontal projection divisor; the original vertical FOV is unchanged.
template<class Frame> inline bool ProjectionAspect(const Frame &frame, std::uint32_t &f24) {
    if (!Active(frame)) return true;
    double aspect;
    if (f24 != NativeAspectBits || !Aspect(frame, aspect)) return false;
    f24 = Bits(static_cast<float>(aspect));
    return true;
}

// Camera+0x38 is converted by the ORIGINAL trunc.w.s/mfc1 argument sequence.
// The two authored setup branches supply exactly 480 or 320. Only the by-value
// width for the four normalized cull planes is extended; stored camera/player
// bounds, height=272 and the vertical focal distance are untouched. Round out
// at this integer API boundary so rounding never excludes the new view's edge.
template<class Frame> inline bool FrustumWidth(const Frame &frame, std::uint32_t &width) {
    if (!Active(frame)) return true;
    double aspect;
    if ((width != 480u && width != 320u) || !Aspect(frame, aspect)) return false;
    const double ratio = aspect / NativeAspect;
    if (ratio == 1.0) return true;
    const double expanded = std::ceil(static_cast<double>(width) * ratio);
    if (!std::isfinite(expanded) || expanded > std::numeric_limits<std::uint32_t>::max()) return false;
    width = static_cast<std::uint32_t>(expanded);
    return true;
}

// At the original look-at call, offset its stack-local eye/target together.
// Camera+00 is the physical center, +40/+48 the authored horizontal bounds,
// and +68 the native view half width. Never write the camera/player structure.
// Only the normal parallel side view with its original clamp in force qualifies;
// scripted views outside that clamp retain the original camera.
template<class Frame> inline bool BoundaryView(const Frame &frame, const float *camera,
        float *eye, float *target) {
    if (!Active(frame)) return true;
    double aspect;
    if (!camera || !eye || !target || !Aspect(frame,aspect)) return false;
    if (aspect==NativeAspect) return true;
    for(unsigned i: {0u,12u,14u,16u,18u,26u})
        if(!std::isfinite(camera[i])) return false;
    for(unsigned i=0;i<3;++i)
        if(!std::isfinite(eye[i]) || !std::isfinite(target[i])) return false;
    const double center=camera[0],left=camera[16],right=camera[18],half=camera[26];
    if ((camera[14]!=480 && camera[14]!=320) || half<=0 || right-left<2*half ||
            center<left+half-.001 || center>right-half+.001 ||
            eye[0]!=target[0] || eye[1]!=target[1] || eye[2]-target[2]!=camera[12])
        return true;
    const double wideHalf=half*aspect/NativeAspect;
    const double anchor=right-left<2*wideHalf ? (left+right)*.5 :
        std::clamp(center,left+wideHalf,right-wideHalf);
    const float e=float(double(eye[0])+anchor-center),t=float(double(target[0])+anchor-center);
    if(!std::isfinite(e) || !std::isfinite(t)) return false;
    eye[0]=e;target[0]=t;
    return true;
}

// Authored highway backdrop, identified in the actual ULUS10068 GE frame.
// These are source-geometry facts, not RAM addresses. Twenty original quads
// join ten adjacent columns in two vertical rows. Their UVs/art stay intact.
inline constexpr std::array<std::uint32_t, 11> BackgroundX = {
    0xc4899174,0xc3cd45d1,0x438bba2f,0x44725d17,0x44cf6e8c,0x4512d746,
    0x453df746,0x45691746,0x458a1ba3,0x459faba3,0x45b6aba3,
};
inline constexpr std::array<std::uint32_t, 3> BackgroundY = {0x442191ec,0x42a93333,0xc4440ccd};
inline constexpr std::array<std::uint32_t, 3> BackgroundZ = {0xc4f9f666,0xc4f9899a,0xc4f6499a};
inline std::uint16_t LE16(const std::uint8_t *p) { return p[0] | (std::uint16_t(p[1]) << 8); }
inline std::uint32_t LE32(const std::uint8_t *p) {
    return p[0] | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}
inline int Signed16(const std::uint8_t *p) {
    const int value = LE16(p);
    return value >= 32768 ? value - 65536 : value;
}
inline bool RenderAspect(const float *projection, double &aspect) {
    if (!projection) return false;
    for (int i = 0; i < 16; ++i) if (!std::isfinite(projection[i])) return false;
    if (projection[0] <= 0 || projection[5] <= 0 || projection[11] != -1 || projection[15] != 0)
        return false;
    aspect = double(projection[5])/projection[0];
    if (std::fabs(aspect - NativeAspect) <= NativeAspect/16384.0) aspect = NativeAspect;
    else if (std::fabs(aspect - MaximumAspect) <= MaximumAspect/16384.0) aspect = MaximumAspect;
    return std::isfinite(aspect) && aspect >= NativeAspect && aspect <= MaximumAspect;
}

// The original pause panel AND glyph lists use THROUGH UV16/color8888/S16
// sprites, not an orthographic matrix. Source depth65526 (-10) is the pause
// panel/icons; 65534 (-2) is its text. The ordinary HUD is65527 (-9).
// Scene4..7 is the original pause entry/active/exit flow; controller1..3 is its
// actual active byte. Live original words are admitted by the title producer.
inline bool PauseOriginalCode(const std::array<std::uint32_t, 5> &words) {
    return words == std::array<std::uint32_t, 5>{
        0xa2050010u,0x0e20a761u,0x90850000u,0xa6240008u,0xa6240018u,
    };
}
inline bool HudOriginalCode(const std::array<std::uint32_t, 4> &words) {
    return words == std::array<std::uint32_t, 4>{
        0x0e24964au,0xa6240008u,0x340bfff7u,0xa6240018u,
    };
}
struct DialogueMaterial {
    bool textured;
    unsigned format, size, bufferWidth, mode, clut, scissor1, scissor2;
};
inline bool ChillSkyVertex(const std::uint8_t *v) {
    const float x=Float(LE32(v+12)),y=Float(LE32(v+16));
    if((x!=-260.f && x!=328.8711242675781f && x!=793.9464111328125f) ||
            Float(LE32(v+20))!=-405.8313903808594f || LE16(v)!=1 ||
            LE16(v+6)!=0 || LE16(v+8)!=0 || LE16(v+10)!=32767) return false;
    const auto uv=LE16(v+2),color=LE16(v+4);
    return (y==333.f && uv==461 && color==0xfee6) ||
        (y==160.24000549316406f && (uv==450 || uv==461) && color==0xfff7) ||
        (y==99.16500091552734f && uv==476 && color==0xfffc) ||
        (y==76.91500091552734f && uv==479 && color==0xffed) ||
        (y==53.915000915527344f && uv==482 && (color==0xffed || color==0xfffd)) ||
        (y==-9.930965423583984f && uv==511 && color==0xfccc);
}
// The reached Chill sky gradient consists of five strips/30 source vertices.
// Every vertex samples the SAME horizontal texture coordinate U=1. Extend
// its outer edges behind the exposed margins; keep UVs, original gradient
// colors, depth and every other scene object. A farther camera anchor would
// put X off screen at32:9. The bottom edge also covers the small wedge left
// between the original gradient and the receding snow surface at that width.
template<class Frame> inline bool ChillSky(const Frame &frame, unsigned stage, const DialogueMaterial &m,
        std::uint32_t vertexType, int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset,
        const float *world, const float *view, const float *projection, double *consumedAspect=nullptr) {
    if(!Active(frame) || stage!=1 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 || count<1 || !source ||
            !m.textured || m.format!=5 || m.size!=0x707 || m.bufferWidth!=128 || m.mode!=1 ||
            m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf || !world || !view) return true;
    if(count>65536) return false;
    bool found=false;for(int i=0;i<count;++i) found|=ChillSkyVertex(source+i*24);
    if(!found) return true;
    for(unsigned i=0;i<12;++i) {
        const float identity=i==0 || i==4 || i==8?1.f:0.f;
        if(world[i]!=identity || (i<9 && view[i]!=identity) || !std::isfinite(view[i])) return false;
    }
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !decoded || stride<12 ||
            positionOffset<0 || positionOffset>stride-12) return false;
    const double depth=-double(view[11])+405.8313903808594;
    if(depth<=0) return false;
    const double half=depth/projection[0];
    const float left=float(std::min(-260.,-double(view[9])-half-.05));
    const float right=float(std::max(793.9464111328125,-double(view[9])+half+.05));
    const float bottom=float(std::min(-9.930965423583984,-double(view[10])-depth/projection[5]-.05));
    for(int i=0;i<count;++i) if(ChillSkyVertex(source+i*24)) for(int j=0;j<3;++j) {
        float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
        if(actual!=Float(LE32(source+i*24+12+j*4))) return false;
    }
    if(aspect!=NativeAspect) for(int i=0;i<count;++i) if(ChillSkyVertex(source+i*24)) {
        const float x=Float(LE32(source+i*24+12));
        const float output=x==-260?left:x==793.9464111328125f?right:x;
        std::memcpy(decoded+i*stride+positionOffset,&output,4);
        if(Float(LE32(source+i*24+16))==-9.930965423583984f)
            std::memcpy(decoded+i*stride+positionOffset+4,&bottom,4);
    }
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
// Reached WARNING flash: UV-float/color8888/XYZ-float triangle strip. It
// samples one texel of the 32x32 CLUT4 texture, with uniform RGB0060FF and
// animated alpha. The original 110x60 quad sits100 units in front of the
// parallel camera. The separate WARNING atlas/artwork is not this family.
template<class Frame> inline bool WarningFlash(const Frame &frame, const DialogueMaterial &m,
        std::uint32_t vertexType, int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset,
        const float *world, const float *view, const float *projection, double *consumedAspect=nullptr) {
    if(!Active(frame) || (vertexType&0xffffffu)!=0x19fu || sourceStride!=24 || count!=4 || !source ||
            !m.textured || m.format!=4 || m.size!=0x505 || m.bufferWidth!=32 || m.mode!=1 ||
            m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf || !world || !view) return true;
    for(unsigned i=0;i<12;++i) {
        const float identity=i==0 || i==4 || i==8?1.f:0.f;
        if(world[i]!=identity || (i<9 && view[i]!=identity) || !std::isfinite(view[i])) return true;
    }
    float xyz[4][3];
    const auto color=LE32(source+8);
    if((color&0xffffffu)!=0x0060ffu) return true;
    for(int i=0;i<4;++i) {
        const auto *v=source+i*24;
        if(LE32(v)!=0 || LE32(v+4)!=0 || LE32(v+8)!=color) return true;
        for(int j=0;j<3;++j) {
            std::memcpy(&xyz[i][j],v+12+j*4,4);
            if(!std::isfinite(xyz[i][j])) return true;
        }
    }
    const double center=(double(xyz[0][0])+xyz[1][0])*.5;
    // GE stores the view translation as float24. Its quantization step at
    // the current coordinate bounds its difference from the original float32.
    const double quantum=view[9]==0?.00001:std::ldexp(1.0,std::ilogb(std::fabs(view[9]))-15);
    if(std::fabs(center+view[9])>quantum+.001 || xyz[1][0]-xyz[0][0]!=110 ||
            xyz[2][0]!=xyz[0][0] || xyz[3][0]!=xyz[1][0]) return true;
    for(int i=0;i<4;++i)
        if(std::fabs(double(xyz[i][1])+view[10]-(i/2?30:-30))>.001 ||
                std::fabs(double(xyz[i][2])+view[11]+100)>.001) return true;
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !decoded || stride<12 ||
            positionOffset<0 || positionOffset>stride-12) return false;
    for(int i=0;i<4;++i) for(int j=0;j<3;++j) {
        float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
        if(actual!=xyz[i][j]) return false;
    }
    if(aspect!=NativeAspect) for(int i=0;i<4;++i) {
        const float x=float(center+(xyz[i][0]-center)*aspect/NativeAspect);
        std::memcpy(decoded+i*stride+positionOffset,&x,4);
    }
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
// Actual X/Alia operands: CLUT8 256x512 portrait, full 256x272 UV quad.
// X is mirrored: its FIRST X is256, although its cropped edge is LEFT at0.
// Classifying individual pairs as HUD sprites anchors it to the wrong side.
// Bottom dialogue glyphs use the distinct CLUT4 256x256 atlas/16px cells.
template<class Frame> inline bool DialogueUI(const Frame &frame, bool paused,
        const DialogueMaterial &m, std::uint32_t vertexType, int sourceStride,
        const std::uint8_t *source, int count, std::uint8_t *decoded, int stride,
        int positionOffset, const float *projection, bool &handled, double *consumedAspect=nullptr,
        bool staticBriefing=false) {
    handled=false;
    if(!Active(frame) || paused || (vertexType&0xffffffu)!=0x80011eu || sourceStride!=16 || !source ||
            !m.textured || m.bufferWidth!=256 || m.mode!=1 || m.clut!=0xff03 ||
            m.scissor1!=0 || m.scissor2!=0x43ddf) return true;
    bool portrait=false,glyph=false;double anchor=240;
    if(count==4 && m.format==5 && m.size==0x908) {
        portrait=true;
        const int x0=Signed16(source+8),x1=Signed16(source+24);
        if(x0-x1==256 && x0>=-256 && x0<=736 && x1>=-256 && x1<=736) anchor=0;
        else if(x1-x0==256 && x0>=-256 && x0<=736 && x1>=-256 && x1<=736) anchor=480;
        else portrait=false;
        for(int i=0;i<4 && portrait;++i) {
            const auto *v=source+i*16;
            portrait=LE16(v)==(i%2?256:0) && LE16(v+2)==(i/2?272:0) &&
                (LE32(v+4)&0xffffffu)==0xffffffu && LE32(v+4)==LE32(source+4) && Signed16(v+8)==(i%2?x1:x0) &&
                Signed16(v+10)==(i/2?272:0) && LE16(v+12)==65527;
        }
    }
    if(count==2 && m.format==4 && m.size==0x808) {
        const int x=Signed16(source+8),y=Signed16(source+10);
        glyph=LE16(source+12)==65534 && LE16(source+28)==65534 &&
            LE16(source)<=240 && LE16(source+2)<=240 && LE16(source)%16==0 && LE16(source+2)%16==0 &&
            LE16(source+16)==LE16(source)+16 && LE16(source+18)==LE16(source+2)+16 &&
            x>=0 && x<=464 && y>=224 && y<=246 &&
            Signed16(source+24)==x+16 && Signed16(source+26)==y+16 && (LE32(source+20)&0xffffffu)==0xffffffu;
    }
    if(!portrait && !glyph) return true;
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !decoded || stride<12 ||
            positionOffset<0 || positionOffset>stride-12) return false;
    // The briefing has no live 3D scene/player. Its through-mode city plate
    // and dialogue are redrawn, while the last gameplay projection persists.
    // Only this independently qualified 2D domain uses the current selection.
    if(staticBriefing) aspect=requested;
    for(int i=0;i<count;++i) for(int j=0;j<3;++j) {
        float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
        const float expected=float(j==2?LE16(source+i*16+12):Signed16(source+i*16+8+j*2));
        if(actual!=expected) return false;
    }
    if(aspect!=NativeAspect) for(int i=0;i<count;++i) {
        const float x=float(anchor+(Signed16(source+i*16+8)-anchor)*NativeAspect/aspect);
        std::memcpy(decoded+i*stride+positionOffset,&x,4);
    }
    handled=true;
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
// The original pause veil is a 6x4 grid of 88-pixel sprites. Its atlas patch
// has horizontal-uniform alternating scanlines, unlike panel/icon artwork.
// Keep this exact family across the full rendered view; centering/shrinking
// it with the native-sized menu would leave the extended margins uncovered.
inline bool PauseVeilPair(const std::uint8_t *source) {
    const auto *last = source + 16;
    const int x = Signed16(source + 8), y = Signed16(source + 10);
    return LE16(source) == 168 && LE16(source + 2) == 0 &&
        LE16(last) == 256 && LE16(last + 2) == 88 &&
        x >= 0 && x <= 440 && x % 88 == 0 && y >= 0 && y <= 264 && y % 88 == 0 &&
        Signed16(last + 8) == x + 88 && Signed16(last + 10) == y + 88 &&
        LE16(source + 12) == 65526 && LE16(last + 12) == 65526 &&
        LE32(last + 4) == 0xffffffffu;
}
template<class Frame> inline bool FrameUI(const Frame &frame, unsigned sceneState,
        unsigned controllerState, bool activePlayer, bool hudCode, bool pauseCode, std::uint32_t vertexType,
        int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset, const float *projection,
        double *consumedAspect = nullptr) {
    const bool hud = activePlayer && sceneState <= 12;
    const bool pause = sceneState >= 4 && sceneState <= 7 && controllerState >= 1 && controllerState <= 3;
    if (!Active(frame) || (!hud && !pause) || (vertexType & 0x00ffffffu) != 0x80011eu ||
            sourceStride != 16 || count < 2 || !source)
        return true;
    if (count > 65536) return false;
    auto kind = [&](unsigned depth) {
        if (hud && depth == 65527u) return 1;
        if (pause && (depth == 65526u || depth == 65534u)) return 2;
        return 0;
    };
    bool foundHud = false, foundPause = false;
    for (int i = 0; i + 1 < count; i += 2) {
        const auto a = LE16(source + i*16 + 12), b = LE16(source + (i+1)*16 + 12);
        if (!kind(a) && !kind(b)) continue;
        if (a != b || !kind(a)) return false;
        if (kind(a) == 1) foundHud = true;
        else foundPause = true;
    }
    if (!foundHud && !foundPause) return true;
    double requested, aspect;
    if (!Aspect(frame, requested) || !RenderAspect(projection, aspect)) return false;
    if ((foundHud && !hudCode) || (foundPause && !pauseCode) || (count & 1) || !decoded || stride < 12 || positionOffset < 0 ||
            positionOffset > stride - 12) return false;
    const double ratio = aspect / NativeAspect;
    // Validate every matching pair before any write. The donor's actual
    // Step_PosS16Through decodes X/Y signed, but depth UNSIGNED into FLOAT_3.
    for (int i = 0; i < count; ++i) {
        const auto *v = source + i*16;
        if (!kind(LE16(v+12))) continue;
        for (int j = 0; j < 3; ++j) {
            float actual;
            std::memcpy(&actual, decoded + i*stride + positionOffset + j*4, 4);
            const float expected = float(j == 2 ? int(LE16(v+12)) : Signed16(v+8+j*2));
            if (actual != expected) return false;
        }
    }
    // A recognized native render epoch also publishes its validated aspect,
    // while retaining exact decoded/source bytes. Unrelated or rejected draws
    // never publish, even if their projection alone looks supported.
    if (aspect == NativeAspect) {
        if (consumedAspect) *consumedAspect = aspect;
        return true;
    }
    for (int begin = 0; begin < count; begin += 2) {
        const auto *first = source + begin*16;
        const int type = kind(LE16(first+12));
        if (!type) continue;
        // All matching decoded XYZ were validated above. Original X already
        // spans the whole output; UV/Y/color/depth and every source byte stay
        // untouched. Only the exact veil family bypasses proportional framing.
        if (type == 2 && PauseVeilPair(first)) continue;
        // Classify BOTH HUD vertices from the original first X. A rectangle
        // can cross the midpoint; its second vertex must keep the same edge.
        const double anchor = type == 1 ? (Signed16(first+8) >= 240 ? 480.0 : 0.0) : 240.0;
        for (int i = begin; i < begin+2; ++i) {
            const float x = float(anchor + (Signed16(source+i*16+8) - anchor) / ratio);
            std::memcpy(decoded + i*stride + positionOffset, &x, 4);
        }
    }
    if (consumedAspect) *consumedAspect = aspect;
    return true;
}
inline bool BackgroundQuad(const std::uint8_t *source) {
    int family = -1, minColumn = 11, maxColumn = -1;
    std::array<int, 4> columns{}, rows{};
    for (int i = 0; i < 4; ++i) {
        const auto *v = source + i * 24;
        const auto x = LE32(v + 12), y = LE32(v + 16), z = LE32(v + 20);
        auto col = std::find(BackgroundX.begin(), BackgroundX.end(), x);
        if (col == BackgroundX.end()) return false;
        columns[i] = int(col - BackgroundX.begin());
        minColumn = std::min(minColumn, columns[i]); maxColumn = std::max(maxColumn, columns[i]);
        const int rowFamily = LE16(v + 8) == 198 && LE16(v + 10) == 32767 ? 0 :
            (LE16(v + 8) == 980 && LE16(v + 10) == 32753 ? 1 : -1);
        if (rowFamily < 0 || LE16(v + 6) != 0 || (family >= 0 && family != rowFamily)) return false;
        family = rowFamily;
        if (y == BackgroundY[family] && z == BackgroundZ[family] && LE16(v + 2) == 385) rows[i] = 0;
        else if (y == BackgroundY[family + 1] && z == BackgroundZ[family + 1] && LE16(v + 2) == 511) rows[i] = 1;
        else return false;
    }
    if (maxColumn != minColumn + 1) return false;
    unsigned combinations = 0;
    for (int i = 0; i < 4; ++i) {
        const int side = columns[i] - minColumn;
        if (LE16(source + i*24) != (side ? 127 : 1)) return false;
        const unsigned bit = 1u << (side*2 + rows[i]);
        if (combinations & bit) return false;
        combinations |= bit;
    }
    return combinations == 15;
}

// Apply only to the draw engine's freshly decoded FLOAT_3 positions. D3D11
// decodes on both HW and SW flush paths; no pointer is retained, guest bytes
// are never written, and UV/color/normal/Y/Z in the decoded buffer are untouched.
// false means this recognized original backdrop cannot safely cover the view.
template<class Frame> inline bool Background(const Frame &frame, std::uint32_t vertexType,
        int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset,
        const float *world, const float *view, const float *projection,
        double *consumedAspect = nullptr) {
    if (!Active(frame) ||
            (vertexType & 0x00ffffffu) != 0x1dau || sourceStride != 24 || count < 4) return true;
    // The normal GPU fast loop merges consecutive non-indexed PRIMs into one
    // DeferredVerts range. GE recording disables that loop, so its four-vertex
    // packets do not establish the normal DecodeVerts count. Preserve unrelated
    // vertices and admit only complete matching quads within the bounded range.
    if (count > 65536) return false; // Actual DrawEngineCommon VERTEX_BUFFER_MAX.
    if (!source) return true;
    int first = 0;
    while (first <= count-4 && !BackgroundQuad(source + first*24)) ++first;
    if (first > count-4) return true;
    double requestedAspect;
    if (!Aspect(frame, requestedAspect) || !decoded || !world || !view || !projection ||
            stride < 12 || positionOffset < 0 || positionOffset > stride - 12) return false;
    constexpr float identity[12] = {1,0,0,0,1,0,0,0,1,0,0,0};
    for (int i = 0; i < 12; ++i)
        if (world[i] != identity[i] || !std::isfinite(view[i])) return false;
    // A queued guest display list can retain its previous projection across a
    // host Fit resize. Consume THAT validated render aspect, not the newly
    // requested frame aspect. GE submission removes eight low float bits;
    // normalize only the supported endpoints within the existing tolerance.
    double aspect;
    if (!RenderAspect(projection, aspect)) return false;
    auto validateDecoded = [&](float shift) {
        for (int begin = first; begin <= count-4;) {
            if (!BackgroundQuad(source + begin*24)) { ++begin; continue; }
            for (int i = begin; i < begin+4; ++i) {
                for (int j = 0; j < 3; ++j) {
                    std::uint32_t actual;
                    std::memcpy(&actual, decoded + i*stride + positionOffset + j*4, 4);
                    if (actual != LE32(source + i*24 + 12 + j*4)) return false;
                }
                if (!std::isfinite(Float(LE32(source + i*24 + 12)) + shift)) return false;
            }
            begin += 4;
        }
        return true;
    };
    // Pending native projection is byte-identical, including on a wider host.
    // Publish its aspect only after the whole recognized batch validates.
    if (aspect == NativeAspect) {
        if (!validateDecoded(0)) return false;
        if (consumedAspect) *consumedAspect = aspect;
        return true;
    }
    // Intersect the linear clip-space constraints for one X translation of
    // the WHOLE strip. All three authored rows must span both horizontal
    // edges; top/bottom must span the vertical edges. This handles a finite
    // actual view matrix (including shake), without a guessed far-plane depth.
    double low = -std::numeric_limits<double>::infinity();
    double high = std::numeric_limits<double>::infinity();
    auto constrain = [&](double slope, double constant) {
        if (!std::isfinite(slope) || !std::isfinite(constant)) return false;
        if (slope > 0) low = std::max(low, -constant/slope);
        else if (slope < 0) high = std::min(high, -constant/slope);
        else if (constant < 0) return false;
        return low <= high;
    };
    // Outward guard only for float position-add rounding, below 0.001 pixel
    // at the qualified output; no extra texture, stretching or invented fill.
    constexpr double edge = 1.0 + 8.0*std::numeric_limits<float>::epsilon();
    for (int side = 0; side < 2; ++side) for (int row = 0; row < 3; ++row) {
        const double x = Float(side ? BackgroundX.back() : BackgroundX.front());
        const double y = Float(BackgroundY[row]), z = Float(BackgroundZ[row]);
        double v[4] = {}, direction[4] = {};
        for (int j = 0; j < 3; ++j) {
            v[j] = view[j]*x + view[3+j]*y + view[6+j]*z + view[9+j];
            direction[j] = view[j];
        }
        v[3] = 1;
        double clip[4] = {}, delta[4] = {};
        for (int j = 0; j < 4; ++j) for (int k = 0; k < 4; ++k) {
            clip[j] += projection[k*4+j]*v[k];
            delta[j] += projection[k*4+j]*direction[k];
        }
        if (!constrain(delta[3], clip[3] - std::numeric_limits<float>::min())) return false;
        const double sign = side ? 1.0 : -1.0;
        if (!constrain(sign*delta[0] - edge*delta[3], sign*clip[0] - edge*clip[3])) return false;
        if (row != 1) {
            const double verticalSign = row == 0 ? 1.0 : -1.0;
            if (!constrain(verticalSign*delta[1] - edge*delta[3], verticalSign*clip[1] - edge*clip[3])) return false;
        }
    }
    const double desired = std::max(low, std::min(high, 0.0));
    if (!std::isfinite(desired) || std::fabs(desired) > std::numeric_limits<float>::max()) return false;
    float shift = static_cast<float>(desired);
    if (shift < low) shift = std::nextafter(shift, std::numeric_limits<float>::infinity());
    if (shift > high) shift = std::nextafter(shift, -std::numeric_limits<float>::infinity());
    if (shift < low || shift > high) return false;
    // Validate the ENTIRE merged batch before publishing any changed X, even
    // when a later matching quad has an unexpected decoded position/layout.
    if (!validateDecoded(shift)) return false;
    if (consumedAspect) *consumedAspect = aspect;
    if (shift == 0) return true;
    for (int begin = first; begin <= count-4;) {
        if (!BackgroundQuad(source + begin*24)) { ++begin; continue; }
        for (int i = begin; i < begin+4; ++i) {
            const float output = Float(LE32(source + i*24 + 12)) + shift;
            std::memcpy(decoded + i*stride + positionOffset, &output, 4);
        }
        begin += 4;
    }
    return true;
}
}  // namespace MhxWidescreen
