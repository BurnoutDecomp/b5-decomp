#include "GameSource/Physics/PhysicsUtilities/Spring1D.h"

// BrnPhysics::Spring1D -- the three ledger funcs (Construct/Prepare/Update). The X360 bodies
// are plain PPC FPU scalar arithmetic (no VMX); the reconstructions below are the de-asm'd
// equivalents written against the members BY NAME. Update's two terminal clamps use the PPC
// `fsel` instruction; fsel(a, b, c) == (a >= 0.0f ? b : c), so each clamp is reproduced with
// the exact same comparison sense the asm uses (NOT a generic std::clamp, which would differ at
// the -0.0/NaN boundary the fsel select produces).

namespace BrnPhysics
{
    // @0x8259CE48 -- zero all parameters except mfMass, which starts at 1.0 (asm: f0=0.0 stored
    // to offsets 0/4/0xC/0x10/0x18/0x20/0x1C/0x14; f13=1.0 stored to offset 8 == mfMass).
    void Spring1D::Construct()
    {
        // Statement order = ARTIST's store order (0x8259CE54..78; the XDK compiler keeps
        // independent stores in order, the 1.0 store trailing its load).
        mfDesiredLength     = 0.0f;
        mfCurrentLength     = 0.0f;
        mfMass              = 1.0f;
        mfVelocity          = 0.0f;
        mfStiffness         = 0.0f;
        mfDampeningConstant = 0.0f;
        mfMinStretch        = 0.0f;
        mfMaxStretch        = 0.0f;
        mfTotalForce        = 0.0f;
    }

    // @0x8259CE80 -- seed the spring; zero the running velocity (offset 0xC) and accumulated
    // force (offset 0x14). The asm threads the float args f1..f7 to offsets
    // 0/4/8/0x10/0x18/0x20/0x1C respectively, returning r3 = 1.
    bool Spring1D::Prepare(f32 lfDesiredLength, f32 lfCurrentLength, f32 lfMass, f32 lfStiffness,
                           f32 lfDampening, f32 lfMinStretch, f32 lfMaxStretch)
    {
        mfDesiredLength     = lfDesiredLength;   // f1 -> +0x00
        mfCurrentLength     = lfCurrentLength;   // f2 -> +0x04
        mfMass              = lfMass;            // f3 -> +0x08
        mfVelocity          = 0.0f;              //       +0x0C
        mfTotalForce        = 0.0f;              //       +0x14
        mfStiffness         = lfStiffness;       // f4 -> +0x10
        mfDampeningConstant = lfDampening;       // f5 -> +0x18
        mfMinStretch        = lfMinStretch;      // f6 -> +0x20
        mfMaxStretch        = lfMaxStretch;      // f7 -> +0x1C
        return true;
    }

    // Spring1D.cpp:101 (@0x8259CEB8): one integration step.
    void Spring1D::Update(f32 lfTimeStep)
    {
        f32 lfStretch = mfCurrentLength - mfDesiredLength;

        mfTotalForce += -mfStiffness * lfStretch;
        mfVelocity += mfTotalForce / mfMass * lfTimeStep;
        mfVelocity -= mfVelocity * mfDampeningConstant;
        mfCurrentLength += mfVelocity * lfTimeStep;
        mfTotalForce = 0.0f;

        mfCurrentLength = rw::math::vpu::Clamp(mfCurrentLength, mfMinStretch, mfMaxStretch);
    }
}
