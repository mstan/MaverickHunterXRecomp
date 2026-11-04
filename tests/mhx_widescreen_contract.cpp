// SPDX-License-Identifier: GPL-3.0-only
// Executes the actual title math; the only double is the core frame selection.
#include "../src/mods/mhx_widescreen.h"
#include <cassert>
#include <initializer_list>
#include <limits>

struct Frame {
    struct { bool widescreen = false; } selection;
    bool valid = true;
    double aspect = MhxWidescreen::NativeAspect;
};
int main() {
    using namespace MhxWidescreen;
    Frame frame;
    std::uint32_t projection = 0x7fc00001u;
    assert(ProjectionAspect(frame, projection) && projection == 0x7fc00001u);
    frame.selection.widescreen = true;
    // Original boss-reveal origin camera, reached at08806108. Its finite
    // effect remains native, including the actual projection: merely keeping
    // a native final copy would compress an inherited wide projection.
    std::array<float,27> reveal{};
    reveal[12]=180;reveal[13]=30;reveal[14]=480;reveal[15]=10;
    for(unsigned i=16;i<24;++i) reveal[i]=i%4<2?-30000.f:30000.f;
    assert(NativeRevealCamera(9,reveal.data()));
    // Actual second update occurs9guest-microseconds later with+3C=0.
    // Rejecting this variant would overwrite the first native projection.
    reveal[15]=0;assert(NativeRevealCamera(9,reveal.data()));reveal[15]=10;
    for(unsigned state=0;state<=12;++state)
        if(state!=9) assert(!NativeRevealCamera(state,reveal.data()));
    for(unsigned index: {0u,1u,2u,3u,4u,5u,6u,12u,13u,14u,15u,16u,17u,18u,19u,20u,21u,22u,23u}) {
        auto other=reveal;other[index]+=1;
        assert(!NativeRevealCamera(9,other.data()));
    }
    assert(!NativeRevealCamera(9,nullptr));
    for(double aspect: {NativeAspect,2048.0/826,MaximumAspect}) {
        frame.aspect=aspect;projection=NativeAspectBits;
        assert(ProjectionAspect(frame,projection,true) && projection==NativeAspectBits);
    }
    projection=Bits(4.f);
    assert(!ProjectionAspect(frame,projection,true) && projection==Bits(4.f));
    for (double aspect : {NativeAspect, 16.0/9.0, 21.0/9.0, 32.0/9.0}) {
        frame.aspect = aspect; projection = NativeAspectBits;
        assert(ProjectionAspect(frame, projection));
        assert(Float(projection) == static_cast<float>(aspect));
        // Real projection contract: horizontal coefficient decreases with the
        // wider aspect while the independent vertical coefficient is untouched.
        const float vertical = 3.7320508f;
        const float horizontal = vertical / Float(projection);
        assert(std::fabs(horizontal * Float(projection) - vertical) < 0.000002f);
        for (std::uint32_t nativeWidth : {480u, 320u}) {
            auto width = nativeWidth;
            assert(FrustumWidth(frame, width));
            if (aspect == NativeAspect) assert(width == nativeWidth);
            // Check the mathematical bounds using the exact rational native
            // dimensions and a wider accumulator, independently of the
            // helper's operation ordering. At native aspect, 320*aspect /
            // NativeAspect can round just ABOVE 320 before ceil; identity is
            // an exact contract, not an extra pixel demanded by that error.
            const long double ideal = (static_cast<long double>(nativeWidth) * 272.0L / 480.0L) * aspect;
            const long double tolerance = 16.0L * std::numeric_limits<double>::epsilon() * nativeWidth * MaximumAspect;
            assert(static_cast<long double>(width) + tolerance >= ideal);
            assert(static_cast<long double>(width) < ideal + 1.0L + tolerance);
            // Actual plane construction uses (+/- focal,0,-width/2), then
            // positive normalization (which does not change inclusion signs).
            // Both edges extend symmetrically; vertical equations are unchanged.
            const double focal = 500.0, z = -200.0;
            const double wideEdge = width * (-z) / (2.0*focal);
            assert(std::fabs(focal*wideEdge + width*0.5*z) < 0.00000001);
            assert(std::fabs(-focal*(-wideEdge) + width*0.5*z) < 0.00000001);
            if (width > nativeWidth) {
                const double x = (nativeWidth + width) * (-z) / (4.0*focal);
                assert(-focal*x - nativeWidth*0.5*z < 0.0); // Native outside.
                assert(-focal*x - width*0.5*z > 0.0);       // Expanded inside.
            }
        }
    }
    projection = Bits(4.0f); assert(!ProjectionAspect(frame, projection) && projection == Bits(4.0f));
    for (double invalid : {1.0, 4.0, std::numeric_limits<double>::quiet_NaN()}) {
        frame.aspect = invalid; projection = NativeAspectBits;
        assert(!ProjectionAspect(frame, projection) && projection == NativeAspectBits);
    }
    frame.aspect = MaximumAspect;
    frame.valid = false; projection = NativeAspectBits;
    assert(ProjectionAspect(frame, projection) && projection == NativeAspectBits);
    frame.valid = true; frame.selection.widescreen = false;
    assert(ProjectionAspect(frame, projection) && projection == NativeAspectBits);
    std::uint32_t unexpectedWidth = 1234;
    assert(FrustumWidth(frame, unexpectedWidth) && unexpectedWidth == 1234);
    frame.selection.widescreen = true;
    assert(!FrustumWidth(frame, unexpectedWidth) && unexpectedWidth == 1234);
    // HUD/pause epoch and coordinate controls are in mhx_pause_contract.cpp;
    // no guest HUD store transformation remains in the actual producer.
    return 0;
}
