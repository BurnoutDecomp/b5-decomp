// ============================================================================
// Bodies for BrnWorld::PropEntityInstance, reconstructed from BURNOUT_X360_ARTIST.XEX (the accessors, Construct and
// InitialiseFromData stand in the header, whose lines their asserts carry):
//   CalculateEaseInSpeedModulation @ 0x822A9D38
//   UpdateConstraints              @ 0x822A9A30
//   Update                         @ 0x822C5608
//
// Member names / offsets are the DecFIGS DWARF layout (BrnPropEntityInstance.h), each
// offset asm-verified for this TU. The X360 compiler folds the world-transform
// initialisation into a VMX cascade and de-inlines the range asserts into
// BeginAssert/FireAssert/EndAssert triples; those collapse to CGS_ASSERT with the
// original rodata message (file/line dropped per project convention).
//
// Authority for declaration shape is the DecFIGS DWARF; authority for control flow,
// offsets, assert strings and line numbers is the X360 pseudocode + disassembly.

#define CGS_ARTIST_UNITY_BRNPROPENTITYINSTANCE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/PropEntityModule/BrnPropEntityInstance.cpp"
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityInstance.h"

#include "SharedClasses/Physics/Props/BrnPhysicsPropInstanceData.h" // PropInstanceData (the serialised record)
#include "SharedClasses/Physics/Props/BrnPhysicsPropTypeData.h"   // PropTypeData (mCOMOffset / parts / IsLamppost)
#include "SharedClasses/Physics/Props/BrnPropEntityID.h"          // BrnWorld::PropEntityID (by-value param -- needs complete type)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                // CGS_ASSERT
#include "rw/math/fpu/trig.h"                                     // rw::math::fpu::ACos
#include "rw/math/vpu/vector3_operation.h"                        // rw::math::vpu::Dot (UpdateConstraints axis dots)
#include "rw/math/vpu/matrix44affine_operation.h"                  // rw::math::vpu::OrthoNormalize3x3 @0x82203B28 (Update)

#include <cmath>    // std::acos / std::fabs
#include <cstddef>  // offsetof (the host layout pins at the foot of this file)

namespace BrnWorld
{
    namespace vpu = rw::math::vpu;

    // BrnPropEntityInstance.cpp:28 / :29 / :30 -- the swing step's angular-speed constants.
    // KF_PROP_ANIM_SPEED_SCALE is the .data word 0x82CDB6AC (12.568, ~4*pi) that Update loads; its half is
    // filled at run time by the CRT initialiser 0x82C4C298 (`lfs 0x82CDB6AC ; lfs flt_820147FC (0.5) ; fmuls ;
    // stfs 0x82FAD61C`, table slot 0x82CD04C4) and is the bias Update subtracts. KF_ONE_OVER_64 is flt_82014AB0.
    // DWARF has `const float32_t` for all three; the XDK keeps a const float in .data, and computes its dependents at start-up, when its
    // initialiser names another constant. INFERRED operands: BrnPhysicsPropInstanceData.h:44/:45, whose difference is the word to the bit.
    const f32 KF_PROP_ANIM_SPEED_SCALE      = BrnPhysics::Props::KI_PROP_ANIM_MAXSPEED - BrnPhysics::Props::KI_PROP_ANIM_MINSPEED;
    const f32 KF_HALF_PROP_ANIM_SPEED_SCALE = KF_PROP_ANIM_SPEED_SCALE * 0.5f;
    const f32 KF_ONE_OVER_64                = 0.015625f;
    const f32 KF_ANIMATION_HYSTERESIS       = 3.0f;    // :31, no word of its own in ARTIST
    const f32 KF_MINIMUM_SPEED_FOR_EASE_IN  = 0.1f;    // :32, 0x82014AB4
    const f32 KF_EASE_IN_START_PLACE        = 0.75f;   // :33, 0x82014AB8


    // @ 0x822A9D38. Speed-modulation ease curve for an animated prop swinging between its
    // min/max angle limits. Returns a [0.1 .. 1.0] multiplier applied to the base rotation
    // speed: full speed (1.0) across the central band of travel, easing down toward the
    // limits so the prop slows as it approaches either end.
    //
    // Store-for-store from the X360 asm. When the min limit is numerically above the max
    // (the range wraps through 360 deg), the true/max angles are lifted by +360 so the
    // comparisons run on an unwrapped scale (rodata flt_82004928 == 360.0).
    f32 PropEntityInstance::CalculateEaseInSpeedModulation(f32 lTrueAngle, f32 lMinAngle, f32 lMaxAngle)
    {
        f32 lMidPoint;
        f32 lRange;
        f32 lOffset;
        f32 lAttenuation;
        f32 lNormalisedPos;

        // Unwrap a range that crosses the 360->0 seam.
        if (lMinAngle > lMaxAngle)
        {
            if (lTrueAngle < lMinAngle)
            {
                lTrueAngle += 360.0f;
            }
            lMaxAngle += 360.0f;
        }

        lRange = lMaxAngle - lMinAngle;
        lMidPoint = lMinAngle + lRange * 0.5f;
        lOffset = lTrueAngle - lMidPoint;
        lNormalisedPos = (lOffset * 2.0f) / lRange;

        if (lNormalisedPos > -KF_EASE_IN_START_PLACE && lNormalisedPos < KF_EASE_IN_START_PLACE)
        {
            return 1.0f;
        }

        lAttenuation = rw::math::fpu::Abs(1.0f - (rw::math::fpu::Abs(lNormalisedPos) - KF_EASE_IN_START_PLACE) * 4.0f);

        if (lAttenuation < KF_MINIMUM_SPEED_FOR_EASE_IN)
        {
            lAttenuation = KF_MINIMUM_SPEED_FOR_EASE_IN;
        }
        else if (lAttenuation > 1.0f)
        {
            lAttenuation = 1.0f;
        }

        return lAttenuation;
    }

    // @ 0x822A9A30. Re-evaluate an animated prop's swing limits for this frame and decide
    // which way it should turn. Reads the prop's current true angle back out of its world
    // transform (acos of a diagonal element, disambiguated by a second axis dot), converts
    // the packed min/max limit bytes to degrees, and flips the animated-direction flag
    // (mu8Flags bit KU_ANIMATED_DIRECTION_BIT) when the prop reaches an end stop. Returns the
    // (possibly negated) angular speed to drive the prop with this frame.
    //
    // The probe-vector + Dot form mirrors the X360 vmsum3fp cascade exactly: each branch
    // builds a unit axis vector on the stack and dots it against the transform rows, which
    // reduces to a single matrix element per dot. The rotation-axis selector is the top two
    // bits of PropEntityRotationParams::mnRotSpeed.
    f32 PropEntityInstance::UpdateConstraints(f32 lAngularSpeed,
                                              f32* lpTrueAngle,
                                              f32* lpMinAngle,
                                              f32* lpMaxAngle,
                                              const PropEntityRotationParams* lpRotationParams)
    {
        f32 lrCosAngle;
        f32 lrSecondaryAngle;
        f32 lrMinAngleToTest;
        f32 lrMaxAngleToTest;
        f32 lrTrueAngleToTest;

        CGS_ASSERT_AT(lpTrueAngle != 0, "lpTrueAngle", CGS_ARTIST_UNITY_BRNPROPENTITYINSTANCE_CPP_FILE, 65);
        CGS_ASSERT_AT(lpMinAngle  != 0, "lpMinAngle", CGS_ARTIST_UNITY_BRNPROPENTITYINSTANCE_CPP_FILE, 66);
        CGS_ASSERT_AT(lpMaxAngle  != 0, "lpMaxAngle", CGS_ARTIST_UNITY_BRNPROPENTITYINSTANCE_CPP_FILE, 67);

        if ((lpRotationParams->mnRotSpeed & BrnPhysics::Props::knAngularRotationBits) == BrnPhysics::Props::knYAngularRotation)
        {
            lrCosAngle       = vpu::Dot(Vector3(0.0f, 0.0f, 1.0f), mWorldTransform.zAxis);
            lrSecondaryAngle = vpu::Dot(Vector3(0.0f, 0.0f, 1.0f), mWorldTransform.xAxis);
        }
        else if ((lpRotationParams->mnRotSpeed & BrnPhysics::Props::knAngularRotationBits) == BrnPhysics::Props::knXAngularRotation)
        {
            lrCosAngle       = vpu::Dot(Vector3(0.0f, 1.0f, 0.0f), mWorldTransform.yAxis);
            lrSecondaryAngle = vpu::Dot(Vector3(0.0f, 1.0f, 0.0f), mWorldTransform.zAxis);
        }
        else
        {
            lrCosAngle       = vpu::Dot(Vector3(0.0f, 1.0f, 0.0f), mWorldTransform.yAxis);
            lrSecondaryAngle = vpu::Dot(Vector3(0.0f, 1.0f, 0.0f), mWorldTransform.xAxis);
        }

        *lpTrueAngle = rw::math::fpu::ACos(lrCosAngle) * 57.288353f;   // 0x82017B38
        if (lrSecondaryAngle > 0.0f)
        {
            *lpTrueAngle = 360.0f - *lpTrueAngle;
        }

        // The packed limit bytes in degrees: 360 / 255.
        *lpMinAngle = lpRotationParams->muMinAngle * 1.4117647f;   // 0x82017B34
        *lpMaxAngle = lpRotationParams->muMaxAngle * 1.4117647f;

        if (*lpMinAngle > *lpMaxAngle)
        {
            const f32 lrMidPoint = *lpMaxAngle + (*lpMinAngle - *lpMaxAngle) * 0.5f;

            lrMinAngleToTest = *lpMinAngle;
            lrMaxAngleToTest = *lpMaxAngle + 360.0f;
            if (*lpTrueAngle < lrMidPoint)
            {
                lrTrueAngleToTest = *lpTrueAngle + 360.0f;
            }
            else
            {
                lrTrueAngleToTest = *lpTrueAngle;
            }
        }
        else
        {
            lrMinAngleToTest  = *lpMinAngle;
            lrMaxAngleToTest  = *lpMaxAngle;
            lrTrueAngleToTest = *lpTrueAngle;
        }

        if ((mu8Flags & KU_ANIMATED_DIRECTION_BIT) != 0)
        {
            if (lrTrueAngleToTest > lrMaxAngleToTest)
            {
                mu8Flags &= ~KU_ANIMATED_DIRECTION_BIT;
                lAngularSpeed = -lAngularSpeed;
            }
        }
        else
        {
            lAngularSpeed = -lAngularSpeed;
            if (lrTrueAngleToTest < lrMinAngleToTest)
            {
                mu8Flags |= KU_ANIMATED_DIRECTION_BIT;
                lAngularSpeed = -lAngularSpeed;
            }
        }

        return lAngularSpeed;
    }

    // @ 0x822C5608. The swing step of one animated prop: the packed speed byte gives this frame's angle, the swing
    // limits (when the two differ) clamp and ease it, and the prop turns about the axis the top two bits select.
    // DWARF BrnPropEntityInstance.cpp:245, locals :247..:267.
    void PropEntityInstance::Update( f32 lrTimestep, const PropEntityRotationParams* lpRotationParams )
    {
        Vector3        lRotation;
        f32            lAngularSpeed;
        Matrix44Affine lRotationMatrix;
        Vector3        lTempPosition;

        CGS_ASSERT_AT( IsAnimated(), "IsAnimated()", CGS_ARTIST_UNITY_BRNPROPENTITYINSTANCE_CPP_FILE, 254);

        // 0x822C5658..0x822C56A0; the speed byte is read unsigned, and scaled by the 64th first (0x822C5694).
        lAngularSpeed  = ((static_cast<u8>(lpRotationParams->mnRotSpeed) & ~BrnPhysics::Props::knAngularRotationBits) * KF_ONE_OVER_64)
                         * KF_PROP_ANIM_SPEED_SCALE - KF_HALF_PROP_ANIM_SPEED_SCALE;
        lAngularSpeed *= lrTimestep;

        if (lpRotationParams->muMinAngle != lpRotationParams->muMaxAngle)
        {
            f32 lTrueAngle;
            f32 lMinAngle;
            f32 lMaxAngle;

            if (lAngularSpeed < 0.0f)
            {
                lAngularSpeed = -lAngularSpeed;
            }

            lAngularSpeed = UpdateConstraints(lAngularSpeed, &lTrueAngle, &lMinAngle, &lMaxAngle, lpRotationParams);
            lAngularSpeed *= CalculateEaseInSpeedModulation(lTrueAngle, lMinAngle, lMaxAngle);
        }

        // The turn is about the prop's own position, put back after the orthonormalise (0x822C5C28).
        lTempPosition = mWorldTransform.wAxis;

        if ((lpRotationParams->mnRotSpeed & BrnPhysics::Props::knAngularRotationBits) == BrnPhysics::Props::knXAngularRotation)
        {
            mWorldTransform = vpu::RotateAroundXAxis(mWorldTransform, lAngularSpeed);
        }
        else if ((lpRotationParams->mnRotSpeed & BrnPhysics::Props::knAngularRotationBits) == BrnPhysics::Props::knYAngularRotation)
        {
            mWorldTransform = vpu::RotateAroundYAxis(mWorldTransform, lAngularSpeed);
        }
        else
        {
            mWorldTransform = vpu::RotateAroundZAxis(mWorldTransform, lAngularSpeed);
        }

        mWorldTransform = vpu::OrthoNormalize3x3(mWorldTransform);
        mWorldTransform.SetW(lTempPosition);
    }

    // ========================================================================
    // Host layout tripwires (never called; namespace scope because every member the
    // accessors above read is public).
    // ------------------------------------------------------------------------
    // These two records are POINTER-FREE, so -- unusually for this project -- the console
    // displacements and the host offsets DO coincide, and pinning them is worth doing:
    // the accessors above are one-line member reads whose only way of being wrong is
    // returning the wrong field, and these asserts are what makes "wrong field" a
    // compile error rather than a silent corruption. Anyone who inserts a member (or
    // widens one) will fail here instead of shipping a prop that renders at the wrong
    // type/zone.
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mWorldTransform)        ==  0), "prop mWorldTransform @+0  (lvx128 prop+0/0x10/0x20/0x30)");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, muInstanceID)           == 64), "prop muInstanceID @+64/0x40 (stw 0x40 in InitialiseFromData)");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, muTypeId)               == 68), "prop muTypeId @+68/0x44 (lhz 0x44 @0x822FB86C)");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mu16ZoneIndex)          == 70), "prop mu16ZoneIndex @+70/0x46 (lhz 0x46 @0x822FB868)");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mu16PartsIndex)         == 72), "prop mu16PartsIndex @+72/0x48 (lhz 0x9C8 in GetPart @0x822CDC74)");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mu8Flags)               == 74), "prop mu8Flags @+74/0x4A");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mi8RotationParamsIndex) == 75), "prop mi8RotationParamsIndex @+75/0x4B");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mu8PhysicsIndex)        == 76), "prop mu8PhysicsIndex @+76/0x4C");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mu8State)               == 77), "prop mu8State @+77/0x4D (lbz 0x4D in GetState @0x822A1B68)");
    CGS_STATIC_ASSERT((offsetof(PropEntityInstance, mu8NextState)           == 78), "prop mu8NextState @+78/0x4E");

    // The PART record's type id sits at +64, NOT +68 -- the two structs are deliberately
    // different, and confusing them is exactly the bug this pin exists to catch
    // (GenerateDispatchLists reads `lhz 0x40` / `lhz 0x42` off a part @0x822FBAE8).
    CGS_STATIC_ASSERT((offsetof(PropPartEntityInstance, mWorldTransform) ==  0), "part mWorldTransform @+0");
    CGS_STATIC_ASSERT((offsetof(PropPartEntityInstance, muTypeId)        == 64), "part muTypeId @+64/0x40");
    CGS_STATIC_ASSERT((offsetof(PropPartEntityInstance, muPartId)        == 66), "part muPartId @+66/0x42");
    CGS_STATIC_ASSERT((offsetof(PropPartEntityInstance, mu16ZoneIndex)   == 68), "part mu16ZoneIndex @+68/0x44");
}

