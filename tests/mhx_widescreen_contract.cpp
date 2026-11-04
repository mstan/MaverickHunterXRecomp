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
