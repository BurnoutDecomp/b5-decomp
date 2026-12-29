#pragma once

// =====================================================================================
// rw::physics::Inertia -- the shared mass/inertia property block a RenderWare physics
// RigidBody points at. One Inertia can be shared by many bodies (it is a *description*,
// not per-body state): the local inverse inertia diagonal, the inverse mass, and the
// per-body velocity clamps and drag coefficients the integrator applies every tick.
//
// PROVENANCE
//   NAMES / TYPES / ORDER : DecFIGS DWARF --
//     references/DecFIGS/dwarfdump/SDKs/EATech/include/cmn/rw/physics/inertia.h:176..182.
//   OFFSETS + WHICH FIELD DOES WHAT : BURNOUT_X360_ARTIST.XEX
//     rw::physics::RigidBody::DynamicUpdate @0x82BC2B78, read this wave. It loads the
//     Inertia through RigidBody+0x5C and touches exactly five fields:
//       lfs  0x14(inertia)  -> the sleep-energy angular scale   (mSpherical)
//       lfs  0x18(inertia)  -> squared, the LINEAR speed clamp  (mMaxVelocity)
//       lfs  0x1C(inertia)  -> squared, the ANGULAR speed clamp (mMaxOmega)
//       lvlx +0x20          -> 1 - x, the LINEAR damping factor (mLinearDrag)
//       lvlx +0x24          -> 1 - x, the ANGULAR damping factor(mAngularDrag)
//     (0x82BC2E38 clamps the ANGULAR magnitude first, 0x82BC2EA4 the linear one second.)
//
// ⚠️ THE FIRST MEMBER IS A 16-BYTE REGISTER, NOT A PACKED 12-BYTE TRIPLE. A prior draft
//    (#124) read `Vector3 mInvTens` as 12 bytes and shifted every following field down by
//    4, which put the angular clamp on `mLinearDrag` and the linear damping on
//    `mMaxOmega` -- i.e. it would have compiled, linked, run and damped the wrong axis
//    with nothing asserting. The five X360 offsets above settle it: mInvTens occupies
//    +0x00..+0x0F and mInvMass starts at +0x10.
//
// LAYOUT NOTE (x64): the console block is 0x28 = 40 bytes. rw::math::vpu::Vector3 is
// `alignas(16)`, so the PC type rounds up to 48. Nothing embeds an Inertia by value in a
// serialised record (RigidBody holds a POINTER), so the tail padding is inert; parity here
// is by NAMED MEMBER, not by sizeof. The 48 IS however the X360-attested ARRAY STRIDE
// (CgsPhysics::RigidBodyData::GetInertia @0x8289D0C0 indexes maInertias at 48*(idx+50)),
// which is why _rw_physics_Inertia_AssertLayout below pins sizeof as well as the members.
//
// ⭐ SOLE OWNER OF THIS RECORD SINCE 2026-08-04 (task #141). `CgsPhysics::Inertia` used to
// be a SECOND, independent definition of these same seven fields, cast across at
// PhysicsSimulationModule::ProcessAddRigidBodyQueue. It is now a plain alias onto this
// class -- see the block at CgsPhysicsSimulationModule.h. ⛔ Do not re-introduce a local
// copy of this layout anywhere: `Inertia` appears in no mangled name that encodes its
// definition, so a body compiled against one copy links CLEANLY against a call site
// compiled against the other. The link succeeding is not evidence of anything.
// =====================================================================================

#include "types.hpp"             // f32
#include "rw/math/vpu/types.h"   // rw::math::vpu::Vector3
#include "rw/math/fpu/constants.h"  // rw::math::fpu::MAX_FLOAT -- the ctor's two velocity clamps
#include <cstddef>               // offsetof (the layout pin below)

namespace rw
{
namespace physics
{

    class Inertia
    {
    public:
        // DWARF inertia.h:80. NO STANDALONE X360 SYMBOL -- the console inlines it, and the
        // one place it is inlined is also where its constants were read:
        // CgsPhysics::RigidBodyData::RigidBodyData @0x827DB728 (0x70 bytes), a 200-pass
        // loop at stride 0x30 over &maInertias[0]. The three float pool constants were read
        // out of the image as raw bytes, not inferred from role:
        //   flt_82001C98 = 3f800000 = 1.0f    (f0)
        //   flt_820CD79C = 7f7fffff = FLT_MAX (f12)
        //   flt_82001CC0 = 00000000 = 0.0f    (f13)
        // The 16-byte stack vector the loop lvx128/stvx128's into mInvTens is built from
        // three `stfs f0` plus one `stw 0`, i.e. {1.0f, 1.0f, 1.0f, 0.0f} -- lane 3 is the
        // Vector3 pad and the console does write it.
        //
        // ⚠️ WHY THERE IS NO `SetSphericalInertia`: the DWARF declares SEVEN getters and only
        // SIX setters; mSpherical is the one with no setter because it is a DERIVED value. A
        // previous note claimed the de-fork "needs SetSphericalInertia added" -- it does not,
        // and adding it would have been a fabricated SDK entry point.
        // ⚠️ AMENDED 2026-08-05: this note used to close with "mSpherical is written HERE and
        // nothing else in the tree ever writes it". That grep result EXPIRED the moment the
        // ChangeRigidBodyInertia drain was decoded -- the console recomputes mSpherical
        // whenever the diagonal changes, INSIDE SetInverseInertia (see its banner below).
        // Written here at construction and there on every diagonal change; still no
        // independent setter anywhere.
        Inertia()
            : mInvTens(1.0f, 1.0f, 1.0f)
            , mInvMass(1.0f)
            , mSpherical(1.0f)
            , mMaxVelocity(::rw::math::fpu::MAX_FLOAT)   // rwpcore.h:162: the rwmath constant (flt_820CD79C is its slot in the unit's table)
            , mMaxOmega(::rw::math::fpu::MAX_FLOAT)
            , mLinearDrag(0.0f)
            , mAngularDrag(0.0f)
        {

        }

        // DWARF accessors (inertia.h:110..134). All of these are inlined away on the
        // console -- no standalone X360 symbol exists for any of them.
        // DecFIGS inertia.h:110 returns the diagonal by value.
        rw::math::vpu::Vector3 GetInverseInertia() const          { return mInvTens; }
        const f32& GetInverseMass() const                         { return mInvMass; }
        const f32& GetSphericalInertia() const                    { return mSpherical; }
        const f32& GetMaxLinearVelocity() const                   { return mMaxVelocity; }
        const f32& GetMaxAngularVelocity() const                  { return mMaxOmega; }
        const f32& GetLinearDrag() const                          { return mLinearDrag; }
        const f32& GetAngularDrag() const                         { return mAngularDrag; }

        // ⭐ CORRECTED 2026-08-05 (the rigid-body drain group): SetInverseInertia MAINTAINS
        // mSpherical. Witness: ProcessChangeRigidBodyInertiaQueue @0x828A4BF8..0x828A4C34
        // (its `mu32Flags & 2` leg -- the only leg that touches mInvTens) emits, immediately
        // after the 16-byte `stvx128` into +0x00, exactly this pair of +0x14 stores:
        //     `fcmpu/blt/fmr` min(x,y) -> `stfs 0x14`     (the intermediate store)
        //     min(that, z)   -> `fdivs f0, f31(=1.0f), f0` -> `stfs 0x14`
        // with 1.0f read from flt_82001C98 (byte-verified via x360rd). So mSpherical =
        // 1 / min(diagonal) = the LARGEST principal inertia, a DERIVED value -- which is
        // (a) why the DWARF has no SetSphericalInertia (the ctor note below stands), and
        // (b) consistent with the ctor: 1/min(1,1,1) == the 1.0f it seeds.
        // ⚠️ Only this one console emission of SetInverseInertia is in scope; if a future
        // site sets mInvTens WITHOUT the +0x14 pair, that site is NOT this method inlined,
        // and this body must not be "simplified" to explain it.
        void SetInverseInertia(const rw::math::vpu::Vector3& lrV)
        {
            mInvTens   = lrV;                                            // stvx128 -> +0x00
            // One statement per line of the PS3 line table (inertia.h:480..482). ARTIST keeps the first store (0x828A4C20) and
            // divides the smallest lane at the end (0x825CB250). The lanes are read through X() / Y() / Z(): DWARF's call list of
            // ProcessCreateEvents names VecFloatRef<VectorAxisX / Y / Z>::operator float twice over, the PS3 lines vec_float_type_inline.h:232.
            mSpherical = (static_cast<f32>(lrV.X()) < static_cast<f32>(lrV.Y())) ? static_cast<f32>(lrV.X()) : static_cast<f32>(lrV.Y());
            mSpherical = (mSpherical < static_cast<f32>(lrV.Z())) ? mSpherical : static_cast<f32>(lrV.Z());
            mSpherical = 1.0f / mSpherical;
        }
        void SetInverseMass(f32 lfV)                              { mInvMass = lfV; }
        void SetMaxLinearVelocity(f32 lfV)                        { mMaxVelocity = lfV; }
        void SetMaxAngularVelocity(f32 lfV)                       { mMaxOmega = lfV; }
        void SetLinearDrag(f32 lfV)                               { mLinearDrag = lfV; }
        void SetAngularDrag(f32 lfV)                              { mAngularDrag = lfV; }

    private:
        // Never-called layout pin, so any drift in a member offset is a compile error.
        // (The `friend` is what lets offsetof reach these private members from outside --
        // the CHistogram.h / CArrayLookahead.h / CSeqDissolveDetector.h precedent.)
        friend void _rw_physics_Inertia_AssertLayout();

        rw::math::vpu::Vector3 mInvTens;      // :176  +0x00  local inverse inertia diagonal
        f32                    mInvMass;      // :177  +0x10
        f32                    mSpherical;    // :178  +0x14  sleep-energy angular scale
        f32                    mMaxVelocity;  // :179  +0x18  linear speed clamp
        f32                    mMaxOmega;     // :180  +0x1C  angular speed clamp
        f32                    mLinearDrag;   // :181  +0x20
        f32                    mAngularDrag;  // :182  +0x24
    };

    // ⭐ ADDED 2026-08-27 (detach-2 wave). The DECLARATION for rw::physics::ComputeFatBoxInertia
    // @0x82BC6C80, whose body has been committed (and unmounted) since the rw::physics landing at
    // src/vendor/renderware/physics/FatBoxInertia.cpp. It had no header anywhere in the tree, so
    // the first real caller (PhysicalBodyPart::AddToSim) had nothing to include; the body is
    // unchanged, only its declaration is new. Fills *lpOut with the per-unit-mass diagonal inertia
    // (Ixx,Iyy,Izz,0) of a box with the given HALF-extents grown by `lfMargin`, and returns the
    // fat box's volume (the value the console leaves live in f1 at `blr`; AddToSim ignores it).
    f32 ComputeFatBoxInertia(f32 lfHalfX, f32 lfHalfY, f32 lfHalfZ, f32 lfMargin,
                             rw::math::vpu::Vector3& lrOut);

    // RELOCATED HERE 2026-08-04 (task #141) from CgsPhysicsSimulationModule.cpp:225..231,
    // where they pinned the now-retired `CgsPhysics::Inertia` copy. They belong next to the
    // definition they describe: pins that live in a different TU from the layout they gate
    // are pins that stop gating the moment someone edits the other copy.
    //
    // Every offset is X360-attested TWICE over, by two functions that never see each other:
    //   * the stores in CgsPhysics::RigidBodyData::RigidBodyData @0x827DB728 (the ctor above)
    //   * the loads in rw::physics::RigidBody::DynamicUpdate  @0x82BC2B78 (see the header
    //     comment: 0x14/0x18/0x1C scalar, 0x20/0x24 via lvlx)
    // The 0x00 and 0x10 seats come from the ctor's `stvx128 v0,r0,r11` + `stfs f0,0x10(r11)`.
    //
    // ⚠️ ADJACENCY, NOT JUST A TOTAL SIZE. The last two pins gate mAngularDrag against
    // `mLinearDrag + sizeof(f32)`, because a total-`sizeof` assert on this type is absorbed
    // by the 8 bytes of tail padding the leading alignas(16) Vector3 forces -- i.e. a total
    // check would sit there GREEN through a 2-field defect. Tamper-tested: moving any single
    // member fails at least one pin.
    inline void _rw_physics_Inertia_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(Inertia, mInvTens)     == 0x00), "mInvTens @+0x00 (ctor stvx128 v0,r0,r11)");
        CGS_STATIC_ASSERT((offsetof(Inertia, mInvMass)     == 0x10), "mInvMass @+0x10 (ctor stfs f0(1.0f),0x10(r11))");
        CGS_STATIC_ASSERT((offsetof(Inertia, mSpherical)   == 0x14), "mSpherical @+0x14 (ctor stfs f0(1.0f),0x14; DynamicUpdate lfs 0x14)");
        CGS_STATIC_ASSERT((offsetof(Inertia, mMaxVelocity) == 0x18), "mMaxVelocity @+0x18 (ctor stfs f12(FLT_MAX); DynamicUpdate lfs 0x18)");
        CGS_STATIC_ASSERT((offsetof(Inertia, mMaxOmega)    == 0x1C), "mMaxOmega @+0x1C (ctor stfs f12(FLT_MAX); DynamicUpdate lfs 0x1C)");
        CGS_STATIC_ASSERT((offsetof(Inertia, mLinearDrag)  == 0x20), "mLinearDrag @+0x20 (ctor stfs f13(0.0f); DynamicUpdate lvlx +0x20)");
        CGS_STATIC_ASSERT((offsetof(Inertia, mAngularDrag) == 0x24), "mAngularDrag @+0x24 (ctor stfs f13(0.0f); DynamicUpdate lvlx +0x24)");

        // Adjacency form of the same six scalars -- survives a member WIDENING, which the
        // absolute offsets above would too, but which a total-size check would not.
        CGS_STATIC_ASSERT((offsetof(Inertia, mInvMass)     == offsetof(Inertia, mInvTens)     + sizeof(rw::math::vpu::Vector3)), "mInvMass follows mInvTens");
        CGS_STATIC_ASSERT((offsetof(Inertia, mSpherical)   == offsetof(Inertia, mInvMass)     + sizeof(f32)), "mSpherical follows mInvMass");
        CGS_STATIC_ASSERT((offsetof(Inertia, mMaxVelocity) == offsetof(Inertia, mSpherical)   + sizeof(f32)), "mMaxVelocity follows mSpherical");
        CGS_STATIC_ASSERT((offsetof(Inertia, mMaxOmega)    == offsetof(Inertia, mMaxVelocity) + sizeof(f32)), "mMaxOmega follows mMaxVelocity");
        CGS_STATIC_ASSERT((offsetof(Inertia, mLinearDrag)  == offsetof(Inertia, mMaxOmega)    + sizeof(f32)), "mLinearDrag follows mMaxOmega");
        CGS_STATIC_ASSERT((offsetof(Inertia, mAngularDrag) == offsetof(Inertia, mLinearDrag)  + sizeof(f32)), "mAngularDrag follows mLinearDrag");

        // The X360-attested ARRAY STRIDE (GetInertia @0x8289D0C0: 48*(idx+50)). This one IS
        // a total size, and it is legitimate here because it is a stride claim about
        // CgsPhysics::RigidBodyData::maInertias[200], not a field-coverage claim.
        CGS_STATIC_ASSERT((sizeof(Inertia) == 48), "Inertia array stride 48 (GetInertia 48*(idx+50))");
    }

} // namespace physics
} // namespace rw
