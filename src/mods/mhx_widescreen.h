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

// Escape YES calls08820DB8 from0882B7C8: scene5 becomes11 without closing
// controller2. Its last menu/HUD remains visible through the original fade.
inline bool PausePresentation(unsigned scene,unsigned controller) {
    return (scene>=4 && scene<=7 && controller>=1 && controller<=3) || (scene==11 && controller==2);
}

// Launch/Sting scene3 begins while the original player is still in entry mode0.
// The original dispatcher (08838AD0) waits for its animation before setting
// mode1 at08838AF8. Early contact replaces mode0 with hurt mode15 and strands
// that entry. Preserve the original view/activation until this authored handoff.
inline bool NativeEntry(unsigned stage, unsigned scene, bool playerPresent, unsigned primary, unsigned mode,
        std::uint32_t vtable=0x089cb3a0u) {
    return (stage==4 || stage==2) && scene<=3 && (scene<=2 || !playerPresent ||
        (vtable==0x089cb3a0u && (primary==0 || (primary==1 && mode==0))));
}
inline bool EntryOriginalCode(const std::array<std::uint32_t,4> &words) {
    return words==std::array<std::uint32_t,4>{0x908500dbu,0xa2040025u,0xa2000026u,0xa2040025u};
}

// Boss placement 04/80/00 and the qualified Launch04/93 controllers start
// encounters, not just visible geometry. Their native activation also prevents
// closing an entrance before the player has physically crossed its gate.
// The qualified Launch entry also retains native activation until READY ends:
// its X=200 walker otherwise reaches and interrupts X's teleport-in script.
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
                           float radius, std::uint32_t &outside, bool nativePlacement=false) {
    if (!Active(frame)) return true;
    if (!placement) return false;
    if (!nativePlacement && (placement[12] != 4 || placement[13] != 0x80 || placement[14] != 0))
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
// The boss-reveal effect initializes this same camera, but its finite radial
// meshes have no stage behind them. Its presentation stays native. Qualify the
// reached unclamped origin camera, rather than broadening every scene9 caller.
inline bool NativeRevealCamera(unsigned sceneState, const float *camera) {
    if (sceneState != 9 || !camera) return false;
    for (unsigned i=0;i<7;++i) if (camera[i] != 0) return false;
    // The reveal performs two immediate updates: camera+3C is10, then0.
    // The projection's actual near plane is a separate hardcoded10 operand.
    if (camera[12] != 180 || camera[13] != 30 || camera[14] != 480 ||
            (camera[15] != 10 && camera[15] != 0))
        return false;
    for (unsigned i=16;i<24;++i)
        if (camera[i] != (i%4<2 ? -30000.f : 30000.f)) return false;
    return true;
}
template<class Frame> inline bool ProjectionAspect(const Frame &frame, std::uint32_t &f24,
        bool nativePresentation=false) {
    if (!Active(frame)) return true;
    double aspect;
    if (f24 != NativeAspectBits || !Aspect(frame, aspect)) return false;
    if (!nativePresentation) f24 = Bits(static_cast<float>(aspect));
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
        float *eye, float *target, double nativeViewHalf=0) {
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
    if(nativeViewHalf==0) nativeViewHalf=half;
    if(!std::isfinite(nativeViewHalf) || nativeViewHalf<=0) return false;
    // The authored physical clamp is90, while the normal30-degree projection
    // sees ~85.11 units. New stage anchors use that visible half-width so a
    // player at the physical left limit retains the native pixel margin.
    const double margin=nativeViewHalf*(aspect/NativeAspect-1);
    const double low=left+half+margin,high=right-half-margin;
    const double anchor=low>high ? (left+right)*.5 : std::clamp(center,low,high);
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

// The original Launch miniboss constructor0899F058 closes its room entrance.
// Admit the two authored04/93 placements, while leaving ordinary visible actors
// and independent03/0E gate objects on their normal wide path. Byte15 contains
// authored variants; byte17 includes a mutable activation latch and is not an
// identity field. This predicate only reads original placement bytes.
// Sigma2's Storm refight04/84 at1570,-200 also starts an encounter. Its model
// is absent at checkpoint1; wide admission behind the respawn point otherwise
// constructs it before its original resource can be used. Keep both original
// activation views native for this exact authored controller/variant.
inline bool NativeEncounterPlacement(unsigned stage, const std::uint8_t *p) {
    if(!p || p[12]!=4 || p[14]!=0) return false;
    if(p[13]==0x80) return true;
    if((stage&255u)==10 && p[13]==0x84 && p[15]==0 && LE32(p+8)==0)
        return LE32(p)==Bits(1570.f) && LE32(p+4)==Bits(-200.f);
    if((stage&255u)!=4 || p[13]!=0x93 || LE32(p+8)!=0) return false;
    return (LE32(p)==Bits(3700.f) && LE32(p+4)==Bits(-535.f)) ||
           (LE32(p)==Bits(4050.f) && LE32(p+4)==Bits(-140.f));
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

// Scene4..7 skips the camera UPDATE while its pause controller animates/draws.
// Refresh only the two by-value operands emitted by the original display-list
// builder (0897DB34 view X, 0897DB7C projection X). Never rewrite its stored
// matrices: those also supply original placement/camera history after resume.
template<class Frame> inline bool PausedUpload(const Frame &frame, unsigned stage,
        unsigned scene, unsigned controller, const float *camera, const float *view,
        const float *projection, std::uint32_t &viewX, std::uint32_t &projectionX) {
    if (!Active(frame) || !PausePresentation(scene,controller)) return true;
    // Scene11 also spans teardown/loading. Cleared or non-perspective matrices
    // there are authored transitions, not a new camera-layout failure.
    const bool teardown=scene==11;
    double requested, previous;
    if (!camera || !view || !Aspect(frame,requested) || !RenderAspect(projection,previous)) return teardown;
    for(unsigned i=0;i<16;++i) if(!std::isfinite(view[i])) return teardown;
    for(unsigned i: {0u,12u,13u,14u,16u,18u,26u}) if(!std::isfinite(camera[i])) return teardown;
    if(viewX!=Bits(view[12]) || projectionX!=Bits(projection[0])) return teardown;
    // Keep an unchanged epoch bit-identical, including original float rounding.
    if(std::fabs(requested-previous)<=0.000001*requested) return true;
    const float horizontal=(1.0f/static_cast<float>(requested))*projection[5];
    if(!std::isfinite(horizontal) || horizontal<=0) return teardown;
    float translation=view[12];
    bool parallel=true;
    for(unsigned i=0;i<16;++i) if(i!=12 && i!=13 && i!=14)
        parallel &= view[i]==(i==0 || i==5 || i==10 || i==15 ? 1.f : 0.f);
    const bool leftBounds=((stage==1 && camera[16]==-10) || (stage==8 && camera[16]==-90)) && camera[18]==5000 ||
        (stage==4 && camera[16]==0 || stage==2 && camera[16]==-180) && camera[18]==2000;
    if(parallel && leftBounds && camera[12]==180 && camera[13]==30 && camera[26]==90 &&
            (camera[14]==480 || camera[14]==320) &&
            camera[0]>=camera[16]+camera[26]-.001 && camera[0]<=camera[18]-camera[26]+.001) {
        // Match the existing qualified left-camera policy. The actual original
        // vertical projection determines the 30-degree view half-width; Chill
        // retains its already-qualified authored half-width90.
        const double half=stage==1 ? 90.0 : double(camera[12])*NativeAspect/projection[5];
        const auto shift=[&](double aspect) {
            return std::max(0.0,double(camera[16])+camera[26]+half*(aspect/NativeAspect-1)-camera[0]);
        };
        translation=static_cast<float>(double(translation)+shift(previous)-shift(requested));
        if(!std::isfinite(translation)) return teardown;
    }
    viewX=Bits(translation);projectionX=Bits(horizontal);
    return true;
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
inline bool EscapeOriginalCode(const std::array<std::uint32_t,4> &words) {
    return words==std::array<std::uint32_t,4>{0x3405000bu,0xa0850010u,0x0e20836eu,0x24847840u};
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
// Spark's far wall has a finite left edge X=-150 at Z=-120. Ground camera
// anchoring keeps X visible even at the physical left limit. Re-anchor only
// the original far-background sheet when its extra parallax exposes that edge;
// translating the whole sheet preserves its artwork and every local distance.
inline bool SparkBackdropVertex(const std::uint8_t *v) {
    const float x=Float(LE32(v+12)),y=Float(LE32(v+16)),z=Float(LE32(v+20));
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
        x>=-150 && x<=5000 && y>=-55 && y<=205 &&
        ((z>=-120 && z<=-92) || (y==205 && z==-15)) &&
        LE16(v)>=1 && LE16(v)<=127 && LE16(v+2)>=385 && LE16(v+2)<=511;
}
// Separate original wall-detail strips, in front of the connected sheet.
// Their twelve distinct UV/position tuples span two 27-unit rows. The 706
// atlas also contains unrelated geometry, so qualify this exact small family.
inline bool SparkBackdropDetailVertex(const std::uint8_t *v) {
    const float x=Float(LE32(v+12)),y=Float(LE32(v+16));
    if(Float(LE32(v+20))!=-109 || LE16(v+6)!=0 || LE16(v+8)!=0 || LE16(v+10)!=32767)
        return false;
    const auto u=LE16(v),t=LE16(v+2);
    const bool upper=(y==102 && t==427) || (y==75 && t==459);
    const bool lower=(y==75 && t==427) || (y==48 && t==459);
    if(!upper && !lower) return false;
    if(x==6.3f) return u==(upper?2u:28u) && LE16(v+4)==0xfdddu;
    if(x==-5) return u==(upper?34u:60u) && LE16(v+4)==0xffffu;
    if(x==-16) return u==(upper?66u:92u) && LE16(v+4)==0xfdddu;
    return false;
}
template<class Frame> inline bool SparkBackdrop(const Frame &frame, unsigned stage, const DialogueMaterial &m,
        std::uint32_t vertexType, int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset,
        const float *world, const float *view, const float *projection, double *consumedAspect=nullptr) {
    if(!Active(frame) || stage!=8 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 || count<3 || !source ||
            !m.textured || m.format!=5 || !((m.size==0x707 && m.bufferWidth==128) ||
            (m.size==0x706 && m.bufferWidth==64)) || m.mode!=1 ||
            m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf || !world || !view) return true;
    if(count>65536) return false;
    // The runtime merges wall and foreground draws into one decoded batch;
    // GE recordings split them. Treat the qualified vertices individually so
    // every neighboring wall piece receives the same rigid translation.
    const auto matches=[&](const std::uint8_t *v) {
        return m.size==0x707 ? SparkBackdropVertex(v) : SparkBackdropDetailVertex(v);
    };
    bool found=false;for(int i=0;i<count;++i) found|=matches(source+i*24);
    if(!found) return true;
    for(unsigned i=0;i<12;++i) {
        const float identity=i==0 || i==4 || i==8?1.f:0.f;
        if(world[i]!=identity || (i<9 && view[i]!=identity) || !std::isfinite(view[i])) return true;
    }
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !decoded || stride<12 ||
            positionOffset<0 || positionOffset>stride-12) return false;
    const double depth=-double(view[11])+120;
    if(depth<=0) return false;
    const float shift=aspect==NativeAspect ? 0.f : float(std::min(0.,-double(view[9])-depth/projection[0]+150-.05));
    for(int i=0;i<count;++i) if(matches(source+i*24)) for(int j=0;j<3;++j) {
        float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
        if(actual!=Float(LE32(source+i*24+12+j*4))) return false;
    }
    if(shift!=0) for(int i=0;i<count;++i) if(matches(source+i*24)) {
        const float x=Float(LE32(source+i*24+12))+shift;
        std::memcpy(decoded+i*stride+positionOffset,&x,4);
    }
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
// Kuwanger's complete outdoor far sheet: fifteen100-unit rows, all atZ-136.
// The source alternates strip direction and splits its last row into two quads.
// These per-row UV/left-column facts distinguish it from the same atlas's city
// and mechanical meshes. Only the right outer column is extended; the owner
// permits stretching its outer cloud art. Inner/left/UV/Y/Z stay original.
inline bool BoomerSkyPotential(const std::uint8_t *v) {
    const float x=Float(LE32(v+12));
    return LE16(v+4)==0xffff && LE16(v+6)==0 && LE16(v+8)==0 && LE16(v+10)==32767 &&
        Float(LE32(v+20))==-136 && (x==860 || x==870 || x==880 || x==1010 || x==1150);
}
inline bool BoomerSkyGroup(const std::uint8_t *source,int count) {
    if(!source || (count!=4 && count!=6)) return false;
    if(count==4) {
        // Last row uses two ROW-major quads, with U1/64 on each half.
        // Its fixed V427 samples a flat row; retain that original mapping.
        const float firstX=Float(LE32(source+12));
        if(firstX!=1150 && firstX!=1010) return false;
        const float secondX=firstX==1150?1010.f:860.f;
        for(int i=0;i<4;++i) {
            const auto *v=source+i*24;
            if(!BoomerSkyPotential(v) || LE16(v)!=(i%2?64:1) || LE16(v+2)!=427 ||
                    Float(LE32(v+12))!=(i%2?secondX:firstX) ||
                    Float(LE32(v+16))!=(i<2?3560.f:3460.f)) return false;
        }
        return true;
    }
    const float a=Float(LE32(source+16)),b=Float(LE32(source+24+16));
    const float bottom=std::min(a,b);
    if(std::fabs(a-b)!=100 || bottom<2060 || bottom>3460 || std::fmod(bottom-2060,100)!=0) return false;
    const unsigned row=unsigned((bottom-2060)/100);
    constexpr unsigned facts[15][4]={
        {463,427,880,880},{427,427,880,880},{511,465,880,870},
        {427,427,870,870},{511,465,870,870},{511,465,870,870},
        {427,427,870,870},{511,465,870,870},{511,465,870,870},
        {427,427,870,870},{511,465,870,860},{511,465,860,860},
        {427,463,860,860},{463,427,860,860},{427,427,860,860},
    };
    if(row==14) return false;
    const int first=LE16(source),last=LE16(source+(count-2)*24);
    if(count==6 && !((first==1 && last==127) || (first==127 && last==1))) return false;
    const int step=last>first?63:-63;
    for(int i=0;i<count;++i) {
        const auto *v=source+i*24;const bool lower=Float(LE32(v+16))==bottom;
        const unsigned u=unsigned(first+(i/2)*step);
        const float x=u==1?float(facts[row][lower?2:3]):u==64?1010.f:1150.f;
        if(!BoomerSkyPotential(v) || LE16(v)!=u || LE16(v+2)!=facts[row][lower?0:1] ||
                Float(LE32(v+12))!=x || Float(LE32(v+16))!=(i%2==0?a:b)) return false;
    }
    return true;
}
inline bool BoomerCityPotential(const std::uint8_t *v) {
    const float x=Float(LE32(v+12));
    return LE16(v+4)==0xffff && LE16(v+6)==0 && LE16(v+8)==0 && LE16(v+10)==32767 &&
        Float(LE32(v+20))==-125 && (x==880 || x==967.6666870117188f || x==1010 || x==1150);
}
// The lower city/fog component has four connected primitives atZ-125.
// Its native right edge exposes the far sheet's bottom in a wide view; extend
// the same outer X column at its own depth, keeping every authored UV/Y/Z.
inline bool BoomerCityGroup(const std::uint8_t *source,int count) {
    if(!source || (count!=4 && count!=8)) return false;
    struct Vertex {unsigned u,v;float x,y;};
    constexpr Vertex lower[]={
        {121,511,1150,1972},{121,447,1150,2060},{1,511,1010,1972},{1,447,1010,2060},
        {42,511,967.6666870117188f,1972},{42,447,967.6666870117188f,2060},{121,511,880,1972},{121,447,880,2060},
    };
    constexpr Vertex left[]={
        {121,385,880,2132},{121,447,880,2060},{42,385,967.6666870117188f,2132},{42,447,967.6666870117188f,2060},
    };
    constexpr Vertex right[]={
        {1,385,1010,2132},{121,385,1150,2132},{1,447,1010,2060},{121,447,1150,2060},
    };
    constexpr Vertex middle[]={
        {65,425,967.6666870117188f,2132},{65,385,1010,2132},{127,425,967.6666870117188f,2060},{127,385,1010,2060},
    };
    const auto matches=[&](const Vertex *expected) {
        for(int i=0;i<count;++i) {
            const auto *v=source+i*24;const auto &e=expected[i];
            if(!BoomerCityPotential(v) || LE16(v)!=e.u || LE16(v+2)!=e.v ||
                    Float(LE32(v+12))!=e.x || Float(LE32(v+16))!=e.y) return false;
        }
        return true;
    };
    return count==8?matches(lower):matches(left) || matches(right) || matches(middle);
}
template<class Frame> inline bool BoomerSky(const Frame &frame,unsigned stage,const DialogueMaterial &m,
        std::uint32_t vertexType,int sourceStride,const std::uint8_t *source,int count,
        std::uint8_t *decoded,int stride,int positionOffset,const float *world,const float *view,
        const float *projection,double *consumedAspect=nullptr) {
    if(!Active(frame) || stage!=6 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 || count<1 ||
            count>65536 || !source || !m.textured || m.format!=5 || m.size!=0x707 || m.bufferWidth!=128 ||
            m.mode!=1 || m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf) return true;
    const auto group=[&](int i) {return i<=count-8 && BoomerCityGroup(source+i*24,8)?8:
        i<=count-6 && BoomerSkyGroup(source+i*24,6)?6:
        i<=count-4 && (BoomerSkyGroup(source+i*24,4) || BoomerCityGroup(source+i*24,4))?4:0;};
    bool found=false;
    for(int i=0;i<count;) {
        if(const int n=group(i)) {found=true;i+=n;}
        else {if(BoomerSkyPotential(source+i*24) || BoomerCityPotential(source+i*24)) return true;++i;}
    }
    double requested,aspect;
    if(!found || !world || !view || !Aspect(frame,requested) || !RenderAspect(projection,aspect) ||
            !decoded || stride<12 || positionOffset<0 || positionOffset>stride-12) return true;
    for(unsigned i=0;i<12;++i) {
        const float identity=i==0 || i==4 || i==8?1.f:0.f;
        if(world[i]!=identity || (i<9 && view[i]!=identity) || !std::isfinite(view[i])) return true;
    }
    const double depth=-double(view[11])+136,cityDepth=-double(view[11])+125;
    if(depth<=0 || cityDepth<=0 || -view[9]<860 || -view[9]>1150) return true;
    const float right=float(std::max(1150.,-double(view[9])+depth/projection[0]+.05));
    const float cityRight=float(std::max(1150.,-double(view[9])+cityDepth/projection[0]+.05));
    if(!std::isfinite(right) || !std::isfinite(cityRight)) return true;
    // Validate every qualified primitive before touching any decoded storage.
    // Unknown poses, partial primitives or decoder output are successful no-ops.
    for(int i=0;i<count;) {
        if(const int n=group(i)) {
            for(int j=i;j<i+n;++j) for(int k=0;k<3;++k) {
                float actual;std::memcpy(&actual,decoded+j*stride+positionOffset+k*4,4);
                if(actual!=Float(LE32(source+j*24+12+k*4))) return true;
            }
            i+=n;
        } else ++i;
    }
    if(aspect!=NativeAspect) for(int i=0;i<count;) {
        if(const int n=group(i)) {
            const float edge=Float(LE32(source+i*24+20))==-125?cityRight:right;
            for(int j=i;j<i+n;++j) if(Float(LE32(source+j*24+12))==1150)
                std::memcpy(decoded+j*stride+positionOffset,&edge,4);
            i+=n;
        } else ++i;
    }
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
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
// Original Launch Octopus far-sky first two panels: 19 strips, 74 source facts.
// Preserve their shared edges. The atlas also has mechanical sprites: no wrap.
// Fill only the authored left border; the next panel supplies later right-side
// content. Uniform initial ultrawide zoom recedes as that neighbor comes in.
inline bool LaunchSkyVertex(const std::uint8_t *v) {
    const float z=Float(LE32(v+20));
    if(LE16(v+4)!=0xfffd || !(z>=-655 && z<=-633)) return false;
    constexpr std::uint32_t vertices[][6]={
        {0x01a10001u,0x0000fffdu,0x7fff0000u,0x43218776u,0x431b835eu,0xc4238493u},
        {0x01a10001u,0x0000fffdu,0x7fff0000u,0x43c4498au,0x431b835eu,0xc4238493u},
        {0x01a10001u,0xfff5fffdu,0x7fff0000u,0x43c4498au,0x431b835eu,0xc4238493u},
        {0x01c10001u,0x0000fffdu,0x7f7a0b8fu,0x43c4498au,0xc124d9dbu,0xc4238493u},
        {0x01c10001u,0x0000fffdu,0x7fb408abu,0x43218776u,0xc124d9dbu,0xc4238493u},
        {0x01c10001u,0xfff5fffdu,0x7f7a0b8fu,0x43c4498au,0xc124d9dbu,0xc4238493u},
        {0x01cb0001u,0x0000fffdu,0x7ed1115bu,0x43218776u,0xc23cb9edu,0xc422428eu},
        {0x01cb0001u,0x0000fffdu,0x7ed0115fu,0x43c4498au,0xc23cb9edu,0xc422428eu},
        {0x01cb0001u,0x0000fffdu,0x7ecf1168u,0x43218776u,0xc31f73bfu,0xc41e6835u},
        {0x01cb0001u,0x0000fffdu,0x7ecf1168u,0x43c4498au,0xc31f73bfu,0xc41e6835u},
        {0x01cb0001u,0xfff5fffdu,0x7ed1115bu,0x43c4498au,0xc23cb9edu,0xc422428eu},
        {0x01cb0001u,0xfff5fffdu,0x7ecf1168u,0x43c4498au,0xc31f73bfu,0xc41e6835u},
        {0x01a10023u,0x0000fffdu,0x7fff0000u,0xc39b5e7du,0x431b835eu,0xc4238493u},
        {0x01a10023u,0xfff4fffdu,0x7fff0000u,0x43ffb0d7u,0x431b835eu,0xc42381e6u},
        {0x01a10023u,0xfffafffdu,0x7fff0000u,0x441b28ccu,0x431b835eu,0xc4237f38u},
        {0x01c10023u,0x0000fffdu,0x7fde05c7u,0xc39b5e7du,0xc124d9dbu,0xc4238493u},
        {0x01c10023u,0xfff4fffdu,0x7fb408abu,0x43ffb0d7u,0xc124d9dbu,0xc42381e6u},
        {0x01c10023u,0xfffbfffdu,0x7fcf06efu,0x441b28ccu,0xc124d9dbu,0xc4237f38u},
        {0x01cb0023u,0x0000fffdu,0x7ed1115bu,0xc39b5e7du,0xc23cb9edu,0xc422428eu},
        {0x01cb0023u,0x0000fffdu,0x7ecf1168u,0xc39b5e7du,0xc31f73bfu,0xc41e6835u},
        {0x01cb0023u,0xfff4fffdu,0x7ecf1168u,0x43ffb0d7u,0xc31f73bfu,0xc41e6587u},
        {0x01cb0023u,0xfff5fffdu,0x7ed1115bu,0x43ffb0d7u,0xc23cb9edu,0xc4223fe0u},
        {0x01cb0023u,0xfffafffdu,0x7ed1115bu,0x441b28ccu,0xc23cb9edu,0xc4223d33u},
        {0x01cb0023u,0xfffafffdu,0x7ecf1168u,0x441b28ccu,0xc31f73bfu,0xc41e62d9u},
        {0x01810048u,0x0000fffdu,0x7fff0000u,0x4448dc34u,0x43939992u,0xc4237f38u},
        {0x01a10048u,0x0000fffdu,0x7fff0000u,0x4448ddf3u,0x431b835eu,0xc4237f38u},
        {0x0181004au,0x0000fffdu,0x7fff0000u,0xc2de4a53u,0x43939992u,0xc4238493u},
        {0x01a1004bu,0x0000fffdu,0x7fff0000u,0xc2d7e48eu,0x431b835eu,0xc4238493u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0x4448dc34u,0x43939992u,0xc4237f38u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0xc2de4a53u,0x43939992u,0xc4238493u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0x43218776u,0x43939992u,0xc4238493u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0xc39b5e7du,0x43939992u,0xc4238493u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0x43c4498au,0x43939992u,0xc4238493u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0x44862898u,0x43939992u,0xc4237f38u},
        {0x0181007fu,0xfff4fffdu,0x7fff0000u,0x43ffb0d7u,0x43939992u,0xc42381e6u},
        {0x0181007fu,0xfff5fffdu,0x7fff0000u,0x43c4498au,0x43939992u,0xc4238493u},
        {0x0181007fu,0xfffcfffdu,0x7fff0000u,0x441b28ccu,0x43939992u,0xc4237f38u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0x43218776u,0x431b835eu,0xc4238493u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0xc39b5e7du,0x431b835eu,0xc4238493u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0x43c4498au,0x431b835eu,0xc4238493u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0xc2d7e48eu,0x431b835eu,0xc4238493u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0x44862898u,0x431b835eu,0xc4237f38u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0x4448ddf3u,0x431b835eu,0xc4237f38u},
        {0x01a1007fu,0xfff4fffdu,0x7fff0000u,0x43ffb0d7u,0x431b835eu,0xc42381e6u},
        {0x01a1007fu,0xfff5fffdu,0x7fff0000u,0x43c4498au,0x431b835eu,0xc4238493u},
        {0x01a1007fu,0xfffafffdu,0x7fff0000u,0x441b28ccu,0x431b835eu,0xc4237f38u},
        {0x01c1007fu,0x0000fffdu,0x7fb408abu,0x43218776u,0xc124d9dbu,0xc4238493u},
        {0x01c1007fu,0x0000fffdu,0x7fb408abu,0x44862898u,0xc124d9dbu,0xc4237f38u},
        {0x01cb007fu,0x0000fffdu,0x7ed1115bu,0x43218776u,0xc23cb9edu,0xc422428eu},
        {0x01cb007fu,0x0000fffdu,0x7ed1115bu,0x44862898u,0xc23cb9edu,0xc4223d33u},
        {0x01cb007fu,0x0000fffdu,0x7ecf1168u,0x43218776u,0xc31f73bfu,0xc41e6835u},
        {0x01cb007fu,0x0000fffdu,0x7ecf1168u,0x44862898u,0xc31f73bfu,0xc41e62d9u},
        {0x0181007fu,0xffecfffdu,0x7fff0000u,0x44f1b7d6u,0x43939992u,0xc4237033u},
        {0x01a1007fu,0xffecfffdu,0x7fff0000u,0x44f1b7d6u,0x431b835eu,0xc4237033u},
        {0x0181007fu,0xfff3fffdu,0x7fff0000u,0x44c3267cu,0x43939992u,0xc4237f38u},
        {0x01a1007fu,0xfff6fffdu,0x7fff0000u,0x44c3267cu,0x431b835eu,0xc4237f38u},
        {0x0181007fu,0x0000fffdu,0x7fff0000u,0x44a428d2u,0x43939992u,0xc4237f38u},
        {0x01a1007fu,0x0000fffdu,0x7fff0000u,0x44a428d2u,0x431b835eu,0xc4237f38u},
        {0x01a10001u,0xffecfffdu,0x7fff0000u,0x44f1b7d6u,0x431b835eu,0xc4237033u},
        {0x01c10001u,0xffecfffdu,0x7fb408abu,0x44f1b7d6u,0xc124d9dbu,0xc4237033u},
        {0x01a10001u,0xfff6fffdu,0x7fff0000u,0x44c3267cu,0x431b835eu,0xc4237f38u},
        {0x01c10001u,0xfff6fffdu,0x7fb408abu,0x44c3267cu,0xc124d9dbu,0xc4237f38u},
        {0x01a10001u,0x0000fffdu,0x7fff0000u,0x44a428d2u,0x431b835eu,0xc4237f38u},
        {0x01c10001u,0x0000fffdu,0x7fb408abu,0x44a428d2u,0xc124d9dbu,0xc4237f38u},
        {0x01c10001u,0x0000fffdu,0x7fb408abu,0x44862898u,0xc124d9dbu,0xc4237f38u},
        {0x01cb0001u,0x0000fffdu,0x7ed1115bu,0x44a428d2u,0xc23cb9edu,0xc4223d33u},
        {0x01cb0001u,0x0000fffdu,0x7ed1115bu,0x44862898u,0xc23cb9edu,0xc4223d33u},
        {0x01cb0001u,0x0000fffdu,0x7ecf1168u,0x44862898u,0xc31f73bfu,0xc41e62d9u},
        {0x01cb0001u,0x0000fffdu,0x7ecf1168u,0x44a428d2u,0xc31f73bfu,0xc41e62d9u},
        {0x01cb0001u,0xfffafffdu,0x7ecf1168u,0x44c3267cu,0xc31f73bfu,0xc41e62d9u},
        {0x01cb0001u,0xfff6fffdu,0x7ed1115bu,0x44c3267cu,0xc23cb9edu,0xc4223d33u},
        {0x01cb0001u,0xffecfffdu,0x7ecf1168u,0x44f1b7d6u,0xc31f73bfu,0xc41e53d5u},
        {0x01cb0001u,0xffecfffdu,0x7ed1115bu,0x44f1b7d6u,0xc23cb9edu,0xc4222e2eu},
        {0x01a10001u,0x0000fffdu,0x7fff0000u,0x44862898u,0x431b835eu,0xc4237f38u},
    };
    for(const auto &original:vertices) {
        bool same=true;
        for(int j=0;j<6;++j) same&=LE32(v+j*4)==original[j];
        if(same) return true;
    }
    return false;
}
template<class Frame> inline bool LaunchSky(const Frame &frame, unsigned stage, const DialogueMaterial &m,
        std::uint32_t vertexType, int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset,
        const float *world, const float *view, const float *projection, double *consumedAspect=nullptr) {
    if(!Active(frame) || stage!=4 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 || count<1 || !source ||
            !m.textured || m.format!=5 || m.size!=0x707 || m.bufferWidth!=128 || m.mode!=1 ||
            m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf) return true;
    if(count>65536) return false;
    int matching=0;for(int i=0;i<count;++i) matching+=LaunchSkyVertex(source+i*24);
    if(!matching) return true;
    // This optional layer adjustment owns only complete captured sky batches
    // in the qualified parallel pose. A valid later authored draw may merge
    // another strip or use another world/view pose; retain it atomically.
    if(matching!=count) return true;
    if(!world || !view) return false;
    bool supportedPose=true;
    for(unsigned i=0;i<12;++i) {
        if(!std::isfinite(world[i]) || !std::isfinite(view[i])) return false;
        const float identity=i==0 || i==4 || i==8?1.f:0.f;
        supportedPose &= world[i]==identity && (i>=9 || view[i]==identity);
    }
    if(!supportedPose) return true;
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !decoded || stride<12 ||
            positionOffset<0 || positionOffset>stride-12) return false;
    constexpr double left=-310.7381896972656,firstRight=1073.2685546875;
    constexpr double knownRight=1933.744873046875,farZ=-654.0714721679688;
    // Keep the authored lower-cloud row fixed relative to the separate sea.
    constexpr double horizon=-10.303187370300293;
    const double depth=-double(view[11])-farZ;
    if(depth<=0) return false;
    const double half=depth/projection[0];
    const double eyeX=-double(view[9]);
    const double firstWidth=firstRight-left;
    const double missingLeft=std::max(0.,left-(eyeX-half));
    // Before the adjacent panel enters the original draw range, retain the
    // uniform ultrawide zoom that lets the first panel cover both edges.
    // Reduce it continuously as that authored neighbor supplies the right;
    // once the left border is outside the view, retain all authored geometry.
    const double scale=1+std::min(missingLeft,std::max(0.,2*half-firstWidth))/firstWidth;
    // Later authored panels already supply the right side. Never pan the
    // first panel right to impersonate the complete stage backdrop: shared
    // edges would diverge from adjacent batches. Only fill the original left
    // boundary, with one transform across every captured neighboring strip.
    const double scaledLeft=eyeX+(left-eyeX)*scale;
    const double shift=std::min(0.,eyeX-half-scaledLeft);
    if(!std::isfinite(float(scaledLeft+shift)) || !std::isfinite(float(eyeX+(knownRight-eyeX)*scale+shift)) ||
            !std::isfinite(float(horizon+(-159.45213317871094-horizon)*scale)) ||
            !std::isfinite(float(horizon+(295.19976806640625-horizon)*scale))) return false;
    for(int i=0;i<count;++i) for(int j=0;j<3;++j) {
        float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
        if(actual!=Float(LE32(source+i*24+12+j*4))) return false;
    }
    if(aspect!=NativeAspect) for(int i=0;i<count;++i) {
        const float x=float(eyeX+(double(Float(LE32(source+i*24+12)))-eyeX)*scale+shift);
        const float y=float(horizon+(double(Float(LE32(source+i*24+16)))-horizon)*scale);
        std::memcpy(decoded+i*stride+positionOffset,&x,4);
        std::memcpy(decoded+i*stride+positionOffset+4,&y,4);
    }
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
// Sting's three far forest/sky sheets end at the original left border.
// Their neighboring source tiles repeat the same atlas bands. Extend only
// captured outer vertices in X/U together, retaining native texel scale and
// phase. The foreground camera retains X's original physical-left margin.
inline bool StingBackdropLeft(const std::uint8_t *v) {
    static constexpr std::uint32_t facts[][6]={
        {0x01a50001u,0x0000f555u,0x7fff0000u,0xc4115000u,0x4386e000u,0xc439a000u},
        {0x01ff0001u,0x0000f999u,0x7fff0000u,0xc4115000u,0xc2ad0000u,0xc439a000u},
        {0x01920001u,0x0000f7fdu,0x7fff0000u,0xc4115000u,0x43b2e000u,0xc439a000u},
        {0x01ff0000u,0x0000ffffu,0x7fff0000u,0xc4960000u,0xc2bc2000u,0xc4898000u},
        {0x01810000u,0x0000ffffu,0x7fff0000u,0xc4960000u,0x446a4c00u,0xc4898000u},
        {0x01a1007fu,0x00008555u,0x7fff0000u,0xc4115000u,0x43912000u,0xc47a0000u},
        {0x01ff007fu,0x00008999u,0x7fff0000u,0xc4115000u,0xc2918000u,0xc47a0000u},
        {0x01a10040u,0x00008555u,0x7fff0000u,0xc4115000u,0x43912000u,0xc47a0000u},
        {0x01920040u,0x00008fffu,0x7fff0000u,0xc4115000u,0x43b64000u,0xc47a0000u},
    };
    for(const auto &fact:facts) {
        bool same=true;for(unsigned j=0;j<6;++j)same &= LE32(v+j*4)==fact[j];
        if(same)return true;
    }
    return false;
}
inline bool StingBackdropPotential(const std::uint8_t *v) {
    const float x=Float(LE32(v+12)),z=Float(LE32(v+20));
    return (x==-581.25f && (z==-742.5f || z==-1000.f)) || (x==-1200.f && z==-1100.f);
}
template<class Frame> inline bool StingBackdrop(const Frame &frame,unsigned stage,const DialogueMaterial &m,
        unsigned wrap,unsigned texgen,std::uint32_t vertexType,int sourceStride,const std::uint8_t *source,int count,
        std::uint8_t *decoded,int stride,int positionOffset,int uvOffset,unsigned uvFormat,
        const float *world,const float *view,const float *projection,double *consumedAspect=nullptr) {
    if(!Active(frame) || (stage&255u)!=2 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 ||
            !source || count<2 || !m.textured || m.format!=5 || m.size!=0x707 || m.bufferWidth!=128 ||
            m.mode!=1 || m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf || wrap!=0 || texgen!=0)return true;
    if(count>65536)return false;
    int first=-1;
    for(int i=0;i<count;++i)if(StingBackdropPotential(source+i*24)) {
        if(!StingBackdropLeft(source+i*24))return true; // unknown authored variant: atomic no-op
        if(first<0)first=i;
    }
    if(first<0)return true;
    if(!world || !view || !decoded || stride<20 || positionOffset<0 || positionOffset>stride-12 ||
            uvOffset<0 || uvOffset>stride-8 || uvFormat!=2 ||
            !(uvOffset+8<=positionOffset || positionOffset+12<=uvOffset))return false;
    bool parallel=true;
    for(unsigned i=0;i<12;++i) {
        if(!std::isfinite(world[i]) || !std::isfinite(view[i]))return false;
        if(i<9)parallel &= world[i]==(i==0 || i==4 || i==8?1.f:0.f) && world[i]==view[i];
    }
    if(!parallel)return true;
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect))return false;
    float u0;std::memcpy(&u0,decoded+first*stride+uvOffset,4);
    if(!std::isfinite(u0))return false;
    const unsigned rawU0=LE16(source+first*24);double uScale=0;bool haveScale=false;
    for(int i=0;i<count;++i)if(LE16(source+i*24)!=rawU0) {
        float u;std::memcpy(&u,decoded+i*stride+uvOffset,4);
        if(!std::isfinite(u))continue;
        uScale=(double(u)-u0)/(int(LE16(source+i*24))-int(rawU0));haveScale=true;break;
    }
    if(!haveScale)return true;
    const double center=double(world[9])+view[9],cameraZ=double(world[11])+view[11];
    const auto outputs=[&](int i,float &x,float &u) {
        const auto *v=source+i*24;const float oldX=Float(LE32(v+12)),z=Float(LE32(v+20));
        const double depth=-double(z)-cameraZ;
        if(depth<=0)return false;
        x=float(std::min(double(oldX),-center-depth/projection[0]-.05));
        float oldU;std::memcpy(&oldU,decoded+i*stride+uvOffset,4);
        const double slope=z==-1100.f?128.0/(double(Float(0xc38daaaau))-(-1200.0)):
            (z==-742.5f?63.0:-63.0)/137.5;
        u=float(double(oldU)+(double(x)-oldX)*slope*uScale);
        return std::isfinite(x) && std::isfinite(u);
    };
    // Validate all admitted edges before any write, including merged batches.
    for(int i=0;i<count;++i)if(StingBackdropLeft(source+i*24)) {
        float uv[2];std::memcpy(uv,decoded+i*stride+uvOffset,8);
        if(!std::isfinite(uv[0]) || !std::isfinite(uv[1]))return false;
        const double expected=u0+(int(LE16(source+i*24))-int(rawU0))*uScale;
        if(std::fabs(double(uv[0])-expected)>0.000001*(1+std::fabs(expected)))return true;
        for(unsigned j=0;j<3;++j) {
            float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
            if(actual!=Float(LE32(source+i*24+12+j*4)))return false;
        }
        float x,u;if(!outputs(i,x,u))return false;
    }
    if(aspect!=NativeAspect)for(int i=0;i<count;++i)if(StingBackdropLeft(source+i*24)) {
        float x,u;outputs(i,x,u);std::memcpy(decoded+i*stride+positionOffset,&x,4);
        std::memcpy(decoded+i*stride+uvOffset,&u,4);
    }
    if(consumedAspect)*consumedAspect=aspect;
    return true;
}

// The reached Storm sky gradient samples one fixed texel (70,440). Its
// authored outer columns also need to span32:9; retain all inner geometry,
// UVs, colors, normals and vertical/depth coordinates.
inline int StormSkySide(const std::uint8_t *v) {
    if(LE16(v)!=70 || LE16(v+2)!=440) return 0;
    static constexpr std::uint32_t edges[][3] = {
        {0xc486b213u,0x44258b28u,0xc4855c3fu},{0x4487c9f7u,0x44258b28u,0xc4855c3fu},
        {0xc486b213u,0x42bde6d4u,0xc4855c3fu},{0x4487c9f7u,0x42bde6d4u,0xc4855c3fu},
        {0xc486b213u,0xc23f3c88u,0xc4855c3fu},{0x4487c9f7u,0xc23f3c88u,0xc4855c3fu},
        {0xc486b213u,0xc34e2844u,0xc4855c3fu},{0x4487c9f7u,0xc34e2844u,0xc4855c3fu},
        {0xc4615824u,0xc36af6acu,0xc45d33f5u},{0x44638f5fu,0xc36af6acu,0xc45d33f5u},
        {0xc41f65ebu,0xc385edc2u,0xc416cc2bu},{0x44221d68u,0xc385edc2u,0xc416cc2bu},
        {0xc34f0d83u,0xc38fa7c9u,0xc3d29349u},{0x435b133au,0xc38fa7c9u,0xc3d29349u},
    };
    for(unsigned i=0;i<14;++i)
        if(LE32(v+12)==edges[i][0] && LE32(v+16)==edges[i][1] && LE32(v+20)==edges[i][2]) return i%2?1:-1;
    return 0;
}
template<class Frame> inline bool StormSky(const Frame &frame, unsigned stage, const DialogueMaterial &m,
        unsigned texgen, std::uint32_t vertexType, int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset, const float *world, const float *view,
        const float *projection, double *consumedAspect=nullptr) {
    if(!Active(frame) || (stage&255u)!=3 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 ||
            !source || count<1 || !m.textured || m.format!=4 || m.size!=0x707 || m.bufferWidth!=128 ||
            m.mode!=1 || m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf || texgen!=0) return true;
    if(count>65536) return false;
    bool found=false;for(int i=0;i<count;++i) found|=StormSkySide(source+i*24)!=0;
    if(!found) return true;
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !world || !view || !decoded ||
            stride<12 || positionOffset<0 || positionOffset>stride-12) return false;
    for(int i=0;i<12;++i) {
        if(!std::isfinite(world[i]) || !std::isfinite(view[i])) return false;
        if(i<9 && (world[i]!=(i==0 || i==4 || i==8?1.f:0.f) || world[i]!=view[i])) return false;
    }
    const double center=double(world[9])+view[9],cameraZ=double(world[11])+view[11];
    auto outputX=[&](const std::uint8_t *v,int side) {
        const double depth=-double(Float(LE32(v+20)))-cameraZ;
        if(depth<=0) return std::numeric_limits<float>::quiet_NaN();
        const double edge=-center+side*(depth/projection[0]+.05),x=Float(LE32(v+12));
        return float(side<0?std::min(x,edge):std::max(x,edge));
    };
    for(int i=0;i<count;++i) if(const int side=StormSkySide(source+i*24)) {
        if(!std::isfinite(outputX(source+i*24,side))) return false;
        for(int j=0;j<3;++j) {
            float actual;std::memcpy(&actual,decoded+i*stride+positionOffset+j*4,4);
            if(actual!=Float(LE32(source+i*24+12+j*4))) return false;
        }
    }
    if(aspect!=NativeAspect) for(int i=0;i<count;++i) if(const int side=StormSkySide(source+i*24)) {
        const float x=outputX(source+i*24,side);
        std::memcpy(decoded+i*stride+positionOffset,&x,4);
    }
    if(consumedAspect) *consumedAspect=aspect;
    return true;
}
// The Storm boss sky's scrolling cloud plate is a single native-width strip.
// Its atlas repeats horizontally. Extend geometry AND decoded U by the same
// amount, retaining the original cloud size, scroll offset and center pixels.
inline bool StormCloudQuad(const std::uint8_t *source) {
    for(int i=0;i<4;++i) {
        const auto *v=source+i*24;
        if(LE16(v)!=(i<2?128:0) || LE16(v+2)!=(i%2?469:512) ||
                LE16(v+4)!=0xffff || LE16(v+6)!=0 || LE32(v+8)!=0x7fff0000u ||
                Float(LE32(v+12))!=(i<2?180.f:-180.f) ||
                Float(LE32(v+16))!=(i%2?150.f:-110.f) || Float(LE32(v+20))!=-130.f) return false;
    }
    return true;
}
template<class Frame> inline bool StormClouds(const Frame &frame, unsigned stage,
        const DialogueMaterial &m, unsigned wrap, unsigned texgen,
        std::uint32_t vertexType, int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset, int uvOffset, unsigned uvFormat,
        const float *world, const float *view, const float *projection, double *consumedAspect=nullptr) {
    if(!Active(frame) || (stage&255u)!=3 || (vertexType&0xffffffu)!=0x1dau || sourceStride!=24 ||
            !source || count<4 || !m.textured || m.format!=4 || m.size!=0x807 || m.bufferWidth!=128 ||
            m.mode!=1 || m.clut!=0xff03 || m.scissor1!=0 || m.scissor2!=0x43ddf || wrap!=0 || texgen!=0) return true;
    if(count>65536) return false;
    int first=0;while(first<=count-4 && !StormCloudQuad(source+first*24)) ++first;
    if(first>count-4) return true;
    double requested,aspect;
    if(!Aspect(frame,requested) || !RenderAspect(projection,aspect) || !decoded || !world || !view ||
            stride<20 || positionOffset<0 || positionOffset>stride-12 || uvOffset<0 || uvOffset>stride-8 ||
            uvFormat!=2 || !(uvOffset+8<=positionOffset || positionOffset+12<=uvOffset)) return false;
    for(int i=0;i<12;++i) {
        if(!std::isfinite(world[i]) || !std::isfinite(view[i])) return false;
        if(i<9 && (world[i]!=(i==0 || i==4 || i==8?1.f:0.f) || world[i]!=view[i])) return false;
    }
    const double depth=130.-double(world[11])-view[11],center=double(world[9])+view[9];
    if(depth<=0) return false;
    const float left=float(std::min(-180.,-center-depth/projection[0]-.05));
    const float right=float(std::max(180.,-center+depth/projection[0]+.05));
    if(!std::isfinite(left) || !std::isfinite(right)) return false;
    // Validate every matching quad before changing any decoded byte. UVs are
    // actual FLOAT_2 decoder output, so prescale/remaster/scroll epochs do not
    // require an assumed U scale or a read of newly requested guest state.
    for(int begin=first;begin<=count-4;) {
        if(!StormCloudQuad(source+begin*24)) {++begin;continue;}
        float uv[4][2];
        for(int i=0;i<4;++i) {
            std::memcpy(uv[i],decoded+(begin+i)*stride+uvOffset,8);
            if(!std::isfinite(uv[i][0]) || !std::isfinite(uv[i][1])) return false;
            for(int j=0;j<3;++j) {
                float actual;std::memcpy(&actual,decoded+(begin+i)*stride+positionOffset+j*4,4);
                if(actual!=Float(LE32(source+(begin+i)*24+12+j*4))) return false;
            }
        }
        if(uv[0][0]!=uv[1][0] || uv[2][0]!=uv[3][0] || uv[0][0]<=uv[2][0] ||
                uv[0][1]!=uv[2][1] || uv[1][1]!=uv[3][1] || uv[0][1]==uv[1][1]) return false;
        const double slope=(double(uv[0][0])-uv[2][0])/360.;
        if(!std::isfinite(float(uv[0][0]+(right-180.)*slope)) ||
                !std::isfinite(float(uv[2][0]+(left+180.)*slope))) return false;
        begin+=4;
    }
    if(aspect!=NativeAspect) for(int begin=first;begin<=count-4;) {
        if(!StormCloudQuad(source+begin*24)) {++begin;continue;}
        float uRight,uLeft;
        std::memcpy(&uRight,decoded+begin*stride+uvOffset,4);
        std::memcpy(&uLeft,decoded+(begin+2)*stride+uvOffset,4);
        const double slope=(double(uRight)-uLeft)/360.;
        for(int i=0;i<4;++i) {
            const float x=i<2?right:left;
            const float u=float((i<2?uRight:uLeft)+(x-(i<2?180.:-180.))*slope);
            std::memcpy(decoded+(begin+i)*stride+positionOffset,&x,4);
            std::memcpy(decoded+(begin+i)*stride+uvOffset,&u,4);
        }
        begin+=4;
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
            // The original apostrophe cell (112,0) is raised one pixel above
            // the first line's Y=224 baseline. It belongs to the same layout.
            x>=0 && x<=464 && y>=223 && y<=246 &&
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
// Its last-vertex alpha animates during entry/exit; RGB and atlas stay fixed.
inline bool PauseVeilPair(const std::uint8_t *source) {
    const auto *last = source + 16;
    const int x = Signed16(source + 8), y = Signed16(source + 10);
    return LE16(source) == 168 && LE16(source + 2) == 0 &&
        LE16(last) == 256 && LE16(last + 2) == 88 &&
        x >= 0 && x <= 440 && x % 88 == 0 && y >= 0 && y <= 264 && y % 88 == 0 &&
        Signed16(last + 8) == x + 88 && Signed16(last + 10) == y + 88 &&
        LE16(source + 12) == 65526 && LE16(last + 12) == 65526 &&
        (LE32(last + 4) & 0xffffffu) == 0xffffffu;
}
// Reached pause-atlas roles, shared by weapons, subtanks and options. Keep
// the help panel at the left and the content column at the right, with their
// original pixel sizes. Only two decorative top bridges span the extra space.
// Unknown/modal drawings retain the existing centered proportional framing.
inline std::array<double,2> PauseAnchors(const std::uint8_t *source, const DialogueMaterial *m) {
    std::array<double,2> anchor{240,240};
    if(!source || !m || !m->textured || m->format!=4 || m->mode!=1 || m->clut!=0xff03 ||
            m->scissor1!=0 || m->scissor2!=0x43ddf) return anchor;
    const auto *last=source+16;
    const int x=Signed16(source+8),y=Signed16(source+10),width=Signed16(last+8)-x,height=Signed16(last+10)-y;
    const int u=LE16(source),v=LE16(source+2),u1=LE16(last),v1=LE16(last+2);
    const auto depth=LE16(source+12);
    if(depth!=LE16(last+12)) return anchor;
    if(m->size==0x808 && m->bufferWidth==256) {
        if(depth==65534 && x>=-512 && x<=264 && (y==215 || y==217 || y==235 || y==237) &&
                width==16 && height==16 && u<=240 && v<=240 && u%16==0 && v%16==0 && u1==u+16 && v1==v+16)
            return {0,0};
        if(depth!=65526) return anchor;
        if(u==160 && v==120 && u1==224 && v1==144 && width==64 && height==24 &&
                y==234 && x>=-512 && x<=264) return {0,0}; // Help-box YES/NO selection.
        // u,v,u1,v1, authored x,y, first/last anchors. Entry/exit animation
        // translates each original piece; admit that offset without changing it.
        constexpr int frame[][8]={
            {0,24,112,72,0,0,0,0}, {0,0,176,24,112,0,0,480},
            {64,200,128,232,16,48,0,0}, {0,200,64,232,0,80,0,0},
            {160,24,208,120,0,112,0,0}, {208,24,256,56,16,208,0,0},
            {0,136,112,168,0,240,0,0}, {0,232,168,256,200,0,240,480},
            {0,72,112,136,368,0,480,480}, {112,24,160,168,432,64,480,480},
            {208,56,256,88,416,208,480,480}, {0,168,112,200,368,240,480,480},
            {0,144,24,200,0,205,0,0}, {0,200,256,256,24,205,0,0},
        };
        for(const auto &piece:frame)
            if(u==piece[0] && v==piece[1] && u1==piece[2] && v1==piece[3] &&
                    width==u1-u && height==v1-v && y==piece[5] && std::abs(x-piece[4])<=480)
                return {double(piece[6]),double(piece[7])};
        const bool tab=(u==112 && v==168 && u1==152 && v1==200 && y==21 && width==40 && height==32) ||
            (((u==176 && v==0 && u1==208 && v1==24) || (u==208 && v==0 && u1==240 && v1==24) ||
              (u==168 && v==232 && u1==200 && v1==256)) && y==25 && width==32 && height==24);
        // The native tab carousel peeks outside the right edge. Its selected
        // center stays at X391 as extra width reveals the neighboring tabs.
        if(tab && x>=240 && x<=1040) return {391,391};
        if(x>=272 && x<=1040 && y>=54 && y<=264 && width>0 && width<=176 && height>0 && height<=64 &&
                width==u1-u && height==v1-v) return {480,480};
    } else if(m->size==0x708 && m->bufferWidth==256 && depth==65526 &&
            x>=272 && x<=1040 && y>=54 && y<=264 && width==16 && height==16 && u1==u+16 && v1==v+16) {
        return {480,480}; // Original weapon icons use the separate 256x128 atlas.
    }
    return anchor;
}
template<class Frame> inline bool FrameUI(const Frame &frame, unsigned sceneState,
        unsigned controllerState, bool activePlayer, bool hudCode, bool pauseCode, std::uint32_t vertexType,
        int sourceStride, const std::uint8_t *source, int count,
        std::uint8_t *decoded, int stride, int positionOffset, const float *projection,
        double *consumedAspect = nullptr, const DialogueMaterial *pauseMaterial = nullptr) {
    const bool hud = activePlayer && sceneState <= 12;
    const bool pause = PausePresentation(sceneState,controllerState);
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
    if (!Aspect(frame, requested) || !RenderAspect(projection, aspect)) return sceneState==11 && controllerState==2;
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
        const double hudAnchor = Signed16(first+8) >= 240 ? 480.0 : 0.0;
        const auto anchors = type == 1 ? std::array<double,2>{hudAnchor,hudAnchor} : PauseAnchors(first,pauseMaterial);
        for (int i = begin; i < begin+2; ++i) {
            const double anchor = anchors[i-begin];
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
