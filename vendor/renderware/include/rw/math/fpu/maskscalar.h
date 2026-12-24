#pragma once

// rw::math::fpu::MaskScalarTemplate -- the FPU mask that Select tests (DecFIGS maskscalar.h:24..:88): one scalar, positive for
// true and negative for false, so that Select is a single fsel. ARTIST expands it in VehiclePhysics::ModifyControlsForDrift
// (0x825CFC80..0x825CFCA8: 1.0 / -1.0 by the comparison, then fsel).

namespace rw
{
namespace math
{
namespace fpu
{
    template <class T>
    class MaskScalarTemplate
    {
    public:
        MaskScalarTemplate() {}                                                          // :42
        MaskScalarTemplate(const MaskScalarTemplate& v) : mS(v.mS) {}                    // :46
        MaskScalarTemplate& operator=(const MaskScalarTemplate& v) { mS = v.mS; return *this; }   // :51
        explicit MaskScalarTemplate(T v) : mS(v) {}                                      // :62
        explicit MaskScalarTemplate(bool b) : mS(b ? T(1) : T(-1)) {}                    // :67
        bool GetBool() const { return mS >= T(0); }                                      // :72
        void SetTrue() { mS = T(1); }                                                    // :77
        void SetFalse() { mS = T(-1); }                                                  // :82

        T mS;                                                                            // :88
    };
}
}
}
