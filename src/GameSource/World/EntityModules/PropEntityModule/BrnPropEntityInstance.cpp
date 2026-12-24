// ============================================================================
// Bodies for BrnWorld::PropEntityInstance, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct          @ 0x822A1A98
//   InitialiseFromData @ 0x822B80E8
//   IsSmashed          @ 0x822B82C8
//   IsPhysical         @ 0x822B8338
//   SetState           @ 0x822A1BC0
//   SetPhysicsIndex    @ 0x822A1C20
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

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World\\EntityModules\\PropEntityModule\\BrnPropEntityInstance.h"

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


    // @ 0x822A1A98. Default-construct a loaded prop slot: identity world transform, and
    // every scalar field cleared (rotation-params index defaults to -1 == "none"). Note the
    // X360 body leaves muInstanceID (+64) and mu16PartsIndex (+72) untouched -- they are
    // filled by InitialiseFromData / the zone loader afterwards.
    void PropEntityInstance::Construct()
    {
        // Identity Matrix44Affine (rodata flt_82001C98 == 1.0f diagonal lanes,
        // flt_82001CC0 == 0.0f off-diagonal + wAxis) stored to +0/+16/+32/+48.
        // Matrix44Affine::SetIdentity() (vendor rw math home) produces exactly this
        // rodata-attested pattern (1.0-diagonal upper-3x3, all-zero wAxis).
        // Store order from 0x822A1B0C..0x822A1B58.
        mu8NextState           = E_NON_PHYSICAL;
        muTypeId               = 0;
        mu16ZoneIndex          = 0;
        mWorldTransform = vpu::GetMatrix44Affine_Identity();
        mu8Flags               = 0;
        mu8State               = E_NON_PHYSICAL;
        mi8RotationParamsIndex = -1;
        mu8PhysicsIndex        = 0;
    }

    // @ 0x822B80E8. Populate this prop instance from its loaded PropInstanceData record and
    // the shared PropTypeData descriptor. Sets the zone index, seeds mu8Flags from the
    // instance-data flags (physics / smashable / lamppost), composes the world transform
    // about the type's centre of mass, copies the instance id / type id, and range-checks
    // the rotation-params index.
    //
    // The PropEntityID argument is passed for the caller's entity-id bookkeeping; the X360
    // body derives the stored instance/type ids from the PropInstanceData record instead and
    // never reads liEntityID, so it is intentionally unused here.
    //
    // Every read below goes through a named member of the real serialised record
    // (BrnPhysicsPropInstanceData.h) -- the earlier raw `(const u8*)lpInstanceData + 0x40`
    // pokes are gone, and so are the two PropTypeData ones (+0x10 / +0x5D).
    void PropEntityInstance::InitialiseFromData(const BrnPhysics::Props::PropInstanceData* lpInstanceData,
                                                const BrnPhysics::Props::PropTypeData*     lpTypeData,
                                                PropEntityID                               /*liEntityID*/,
                                                u16                                        lu16ZoneIndex,
                                                s32                                        liRotationParamsIndex)
    {
        mu16ZoneIndex = lu16ZoneIndex;
        muTypeId = static_cast<u16>(lpInstanceData->GetTypeID());
        mu8Flags = 0;
        if ((lpInstanceData->GetFlags() & BrnPhysics::Props::KI_PROP_FLAG_DISABLEPHYSICS) == 0)
        {
            EnablePhysics();
        }

        // The translation moves to the type's centre of mass (0x822B8134..0x822B8198).
        mWorldTransform = lpInstanceData->GetWorldTransform();
        mWorldTransform.Pos() += vpu::TransformVector(lpTypeData->mCOMOffset, mWorldTransform);

        muInstanceID = lpInstanceData->GetInstanceID();

        if (lpTypeData->IsSmashable())
        {
            SetSmashableTrue();
        }

        if (lpTypeData->IsLamppost())
        {
            SetIsLamppostTrue();
        }

        mu8State = E_NON_PHYSICAL;

        CGS_ASSERT_AT(liRotationParamsIndex >= -1, "liRotationParamsIndex >= -1", CGS_ARTIST_FILE, 369);
        CGS_ASSERT_AT(liRotationParamsIndex < 127, "liRotationParamsIndex < 127", CGS_ARTIST_FILE, 370);
        CGS_ASSERT_AT(liRotationParamsIndex < 100,
                   "liRotationParamsIndex < static_cast< int32_t > ( BrnPhysics::Props::KU_MAX_PROPS_TO_UPDATE )", CGS_ARTIST_FILE, 371);

        // ARTIST tests the member before it is assigned (0x822B825C; the store is at 0x822B82B8).
        CGS_ASSERT_AT((mi8RotationParamsIndex == -1) || lpInstanceData->IsAnimated(),
                   "(mi8RotationParamsIndex == -1) || lpInstanceData->IsAnimated()", CGS_ARTIST_FILE, 372);

        mi8RotationParamsIndex = static_cast<s8>(liRotationParamsIndex);
        mu8NextState           = E_NON_PHYSICAL;
    }

    // @ 0x822B82C8. True once the prop has broken up (state >= E_SMASHED). branchless in the
    // X360 (subfc/subfe carry trick) -> a plain unsigned compare here.
    bool PropEntityInstance::IsSmashed() const
    {
        CGS_ASSERT_AT(mu8State < E_STATE_COUNT,
            "mu8State < E_STATE_COUNT", CGS_ARTIST_FILE, 653 /* ARTIST 0x822B82F0 */);

        return mu8State >= E_SMASHED;
    }

    // @ 0x822B8338. True when the prop is in the plain physical state (state == E_PHYSICAL).
    bool PropEntityInstance::IsPhysical() const
    {
        CGS_ASSERT_AT(mu8State < E_STATE_COUNT,
            "mu8State < E_STATE_COUNT", CGS_ARTIST_FILE, 653 /* ARTIST 0x822B8360 */);

        return mu8State == E_PHYSICAL;
    }

    // ========================================================================
    // The small field accessors (link-closure pass, 2026-08-12).
    // ------------------------------------------------------------------------
    // Only GetState was emitted OUT OF LINE by the X360 (@0x822A1B68, below); the other
    // four are header inlines there, so each is attested by the load the console folds
    // into its call sites rather than by a body of its own:
    //
    //   GetZone()          -> mu16ZoneIndex (+70/0x46)
    //        GenerateDispatchLists @0x822FB868: `lhz r28, 0x46(r29)` on the pointer
    //        GetProp(id) @0x822CDA28 just returned -- the very first thing that TU does
    //        with a prop, and the value it then bounds-checks against -1.
    //   GetTypeId()        -> muTypeId (+68/0x44)
    //        same site, next instruction: `lhz r30, 0x44(r29)`, then `cmplwi r30, 0x1F4`
    //        (== KU_MAX_PROP_TYPES 500) before it indexes the type table.
    //        (Contrast the PART record, whose muTypeId is at +64/0x40 -- `lhz r28,
    //        0x40(r31)` after GetPart @0x822FBAE8. Different struct, different offset.)
    //   GetInstanceID()    -> muInstanceID (+64/0x40)
    //        the field InitialiseFromData writes with `stw ... 0x40(r31)` @0x822B80E8.
    //   GetWorldTransform()-> mWorldTransform (+0)
    //        every consumer passes the instance pointer itself where a Matrix44Affine* is
    //        wanted (e.g. RenderPropAndCoronas), and the four `lvx128`/`stvx128` pairs in
    //        AddPropPartsToScene @0x822E090C address prop+0/+0x10/+0x20/+0x30.
    //
    // ⚠️ These read named members; the console displacements above are documentation only
    // (PropEntityInstance is host-laid-out -- see the pins at the foot of this file).
    u16 PropEntityInstance::GetZone() const
    {
        return mu16ZoneIndex;
    }

    u32 PropEntityInstance::GetTypeId() const
    {
        return muTypeId;
    }

    u32 PropEntityInstance::GetInstanceID() const
    {
        return muInstanceID;
    }

    u16 PropEntityInstance::GetFirstPartIndex() const
    {
        return mu16PartsIndex;
    }

    const Matrix44Affine& PropEntityInstance::GetWorldTransform() const
    {
        return mWorldTransform;
    }

    Matrix44Affine& PropEntityInstance::GetWorldTransform()
    {
        return mWorldTransform;
    }

    // @ 0x822A1B68. The one accessor the X360 kept out of line -- because of the range
    // tripwire (asm: `lbz r11,0x4D(r3); cmplwi r11,7; blt ...` then the
    // BeginAssert/FireAssert("mu8State < E_STATE_COUNT", BrnPropEntityInstance.h, 653)/
    // EndAssert triple), after which it returns the same byte.
    EPropState PropEntityInstance::GetState() const
    {
        CGS_ASSERT_AT(mu8State < E_STATE_COUNT,
            "mu8State < E_STATE_COUNT", CGS_ARTIST_FILE, 653 /* ARTIST 0x822A1B90 */);

        return static_cast<EPropState>(mu8State);
    }

    // @ 0x822A1BC0. Set the prop's simulation state (range-checked against E_STATE_COUNT).
    void PropEntityInstance::SetState(EPropState leState)
    {
        CGS_ASSERT_AT(leState < E_STATE_COUNT,
            "leState < E_STATE_COUNT", CGS_ARTIST_FILE, 666 /* ARTIST 0x822A1BEC */);

        mu8State = static_cast<u8>(leState);   // +77
    }

    // ------------------------------------------------------------------------------------
    // ⭐ BODIED 2026-08-18 (wave Q round 2). GetNextState / SetNextState were DECLARED at
    // BrnPropEntityInstance.h:115/116 and defined NOWHERE in the tree, while
    // PropEntityModule_wQ_05.cpp calls them four times (lines 250/259/396/400) -- a link break
    // `cl /c` cannot see and coverage_check cannot see either (neither accessor has a ledger
    // entry, so no other TU owner would ever have bodied them).
    //
    // Neither has an out-of-line X360 symbol (the whole PropEntityInstance symbol set in the
    // image is Construct / GetState / SetState / SetPhysicsIndex / UpdateConstraints /
    // CalculateEaseInSpeedModulation / InitialiseFromData / IsSmashed / IsPhysical / Update),
    // so both are fold-only -- exactly like GetZone/GetTypeId/GetInstanceID above, which is why
    // they are homed here rather than as header inlines.
    //
    // Both folds MEASURED twice each, in ProcessPotentialContacts @0x822FA538 and in
    // ProcessPotentialContactWithProp @0x822DB038, identical in shape:
    //   GetNextState  0x822FA714 / 0x822DB2B8:
    //       lbz r11, 0x4E(prop)  ; mu8NextState
    //       cmplwi r11, 7 ; blt  ; UNSIGNED compare against E_STATE_COUNT
    //       FireAssert("mu8NextState < E_STATE_COUNT", …, 0x2A5 == 677)
    //       lbz r11, 0x4E(prop)  ; re-read, the return value
    //   SetNextState  0x822FA84C / 0x822DB340:
    //       cmpwi r31, 7 ; blt   ; SIGNED compare -- the parameter is an EPropState (int),
    //                            ; not the u8 member, which is why the polarity differs
    //       FireAssert("leState < E_STATE_COUNT", …, 0x2B2 == 690)
    //       stb r31, 0x4E(prop)
    // The two assert message pointers are pinned at 0x822FA6E4 (r24 == "leState < …") and
    // 0x822FA6F8 (r25 == "mu8NextState < …"), so the pairing is measured, not assumed.
    // Same shape as the GetState/SetState pair above; only the member and the message differ.
    // ------------------------------------------------------------------------------------
    EPropState PropEntityInstance::GetNextState() const
    {
        CGS_ASSERT_AT(mu8NextState < E_STATE_COUNT, "mu8NextState < E_STATE_COUNT", CGS_ARTIST_FILE, 677);
        return static_cast<EPropState>(mu8NextState);
    }

    void PropEntityInstance::SetNextState(EPropState leState)
    {
        CGS_ASSERT_AT(leState < E_STATE_COUNT, "leState < E_STATE_COUNT", CGS_ARTIST_FILE, 690);
        mu8NextState = static_cast<u8>(leState);   // +78
    }

    // ------------------------------------------------------------------------------------
    // ⭐ BODIED 2026-08-18 (wave Q round 2). Declared at BrnPropEntityInstance.h:126 and
    // defined nowhere; DWARF BrnPropEntityInstance.h:324 `int32_t GetPhysicsIndex() const`.
    // Fold-only (no X360 symbol). MEASURED at ChangePropState 0x822EF818 and 0x822EF828, both
    // a bare `lbz r5/r6, 0x4C(prop)` feeding PropInputInterface::RemovePropInstance /
    // ::AddPropInstance -- a plain zero-extending byte read with NO tripwire, unlike its
    // SetPhysicsIndex twin below (which carries two). Nothing is inferred beyond the fold.
    // ------------------------------------------------------------------------------------
    s32 PropEntityInstance::GetPhysicsIndex() const
    {
        return static_cast<s32>(mu8PhysicsIndex);   // +76
    }

    // ------------------------------------------------------------------------------------
    // ⭐ BODIED 2026-08-18 (wave Q round 3, fix pass). Declared at BrnPropEntityInstance.h:125
    // and defined NOWHERE in the tree -- reported by the round-2 contacts lander, which had to
    // open-code the mask at its one call site rather than add an unresolved external.
    // DWARF BrnPropEntityInstance.h:151 `bool IsAddedToContactGen() const;`.
    //
    // Fold-only: the whole PropEntityInstance out-of-line symbol set in the ledger is
    // Construct / InitialiseFromData / GetState / SetState / SetPhysicsIndex / IsPhysical /
    // IsSmashed / Update / UpdateConstraints / CalculateEaseInSpeedModulation -- there is no
    // IsAddedToContactGen symbol, so it is homed here beside the other fold-only accessors
    // (GetNextState / SetNextState / GetPhysicsIndex above) rather than as a header inline.
    //
    // MEASURED at ProcessContacts 0x822FAAF8:
    //       lbz    r11, 0x4A(r30)          ; 0x4A == 74 == mu8Flags
    //       rlwinm r11, r11, 0,29,29       ; keep bit 29 (MSB-numbered) == 0x04
    //       cmplwi cr6, r11, 0 ; bne       ; the assert's "!= 0" test
    // i.e. the bare mask, with no tripwire of its own. Four committed sibling sites spell the
    // same fold open-coded (BrnPropCellManager.cpp:534/580/607/685).
    //
    // ⚠️ Deliberately NOT propagated to those five call sites: each of them reproduces a
    // console fold that is already committed and gate-green, and rewriting them is the owning
    // lane's call, not this header's.
    // ------------------------------------------------------------------------------------
    bool PropEntityInstance::IsAddedToContactGen() const
    {
        return (mu8Flags & KU_ADDED_TO_CONTACT_GEN_BIT) != 0;   // +74
    }

    // @ 0x822A1C20. Assign the prop's slot in the physics pool (0 .. KU_MAX_PHYSICAL_PROPS-1).
    void PropEntityInstance::SetPhysicsIndex(s32 liPhysicsIndex)
    {
        CGS_ASSERT_AT(liPhysicsIndex >= 0,
            "liPhysicsIndex >= 0", CGS_ARTIST_FILE, 725 /* ARTIST 0x822A1C4C */);
        CGS_ASSERT_AT(liPhysicsIndex < 15,
            "liPhysicsIndex < static_cast< int32_t > ( BrnPhysics::Props::KU_MAX_PHYSICAL_PROPS )",
                CGS_ARTIST_FILE, 726 /* ARTIST 0x822A1C70 */);

        mu8PhysicsIndex = static_cast<u8>(liPhysicsIndex);   // +76
    }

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

        if (lNormalisedPos > -0.75f && lNormalisedPos < 0.75f)
        {
            return 1.0f;
        }

        lAttenuation = rw::math::fpu::Abs(1.0f - (rw::math::fpu::Abs(lNormalisedPos) - 0.75f) * 4.0f);

        if (lAttenuation < 0.1f)
        {
            lAttenuation = 0.1f;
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

    // ========================================================================
    // PropEntityInstance::Update @ 0x822C5608 (398 insns) -- ONE animated prop's swing step
    // ------------------------------------------------------------------------
    // The console inlines an entire VMX sin/cos kernel into this function, which is where
    // most of those 398 instructions go. The kernel is the SAME one four other reconstructed
    // subsystems already identified (range-reduce by 2*pi via vrfin, then a 12-term Taylor
    // pair); its coefficient rows were re-dumped for this body out of the shipped image and
    // agree value-for-value with the bank already committed in
    // GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.cpp.
    // It is de-SIMD'd here TU-locally for the same reason it is there: the committed
    // rw::math::vpu tree flags SinCos as not-committed.
    // ========================================================================

    // Re-dumped 2026-08-18 from BURNOUT_X360_ARTIST.XEX (headless IDA on a DB copy):
    //   0x82000BD0 = { 1, -1/3!, 1/5!, -1/7! }        0x82000C00 = { 1, -1/2!, 1/4!, -1/6! }
    //   0x82000BE0 = { 1/9! .. -1/15! }               0x82000C10 = { 1/8! .. -1/14! }
    //   0x82000BF0 = { 1/17! .. -1/23! }              0x82000C20 = { 1/16! .. -1/22! }
    //   0x82000C60 = { pi, 2pi, 1/pi, 1/(2pi) }  (lanes 1 and 3 are the ones this uses)
    // Which lane feeds which accumulator is MEASURED, not assumed: the odd-power chain seeded
    // by `x + BD0[1]*x^3` (0x822C5784) is SIN and the chain seeded by `1 + C00[1]*x^2`
    // (0x822C57F4, whose seed 1.0f comes from the vspltisw/vupkd3d128 pair) is COS.
    static const f32 KAF_PEI_SIN_COEFFS[12] =
    {
        1.0f,            -1.66666672e-1f,  8.33333377e-3f,  -1.98412701e-4f,
        2.75573188e-6f,  -2.50521080e-8f,  1.60590438e-10f, -7.64716373e-13f,
        // ⚠️ 2026-08-18: this first entry was 2.81145725e-15f, which encodes 0x274A963B --
        // ONE ULP BELOW the shipped image. The image word at 0x82000BF0 is 0x274A963C, and
        // that is also the correct round-to-nearest float32 of 1/17!
        // (1/17! == 2.8114572543455206e-15 -> 0x274A963C, checked by round-trip, and the
        // image byte was dumped independently with headless IDA). Corrected. The same wrong
        // word is still the committed value in the sibling bank at
        // GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.cpp:571,
        // which is NOT this lane's file -- reported to the conductor.
        2.8114573e-15f,  -8.22063525e-18f, 1.95729411e-20f, -3.86817017e-23f
    };
    static const f32 KAF_PEI_COS_COEFFS[12] =
    {
        1.0f,            -5.0e-1f,         4.16666679e-2f,  -1.38888892e-3f,
        2.48015876e-5f,  -2.75573188e-7f,  2.08767570e-9f,  -1.14707456e-11f,
        4.77947733e-14f, -1.56192070e-16f, 4.11031762e-19f, -8.89679139e-22f
    };
    static const f32 KF_PEI_TWO_PI     = 6.28318548f;   // 0x40C90FDB @0x82000C64 (lane 1)
    static const f32 KF_PEI_INV_TWO_PI = 0.159154937f;  // 0x3E22F983 @0x82000C6C (lane 3)

    // r = angle - 2pi*round(angle/2pi) (the console's vrfin round-to-nearest; floor(x+0.5)
    // here differs only at an exact .5 tie on an already-inexact angle), then the two 12-term
    // series over r^2.
    //
    // ⚠️ ROUNDING, STATED HONESTLY (round-1 wording was too strong): the console does NOT
    // evaluate a Horner form. It materialises the explicit odd/even powers r^3, r^5 ... r^23
    // through the vmulfp128 lattice at 0x822C5774..0x822C57CC and accumulates c_k*r^(2k+1)
    // with a chain of FUSED vmaddfp -- one rounding per term. The Horner recurrence below is
    // the SAME TERMS but a DIFFERENT rounding sequence (unfused multiply-add over r^2), so it
    // is a deliberate de-optimisation that differs by a few ULP in the tail terms, not a
    // "float-rounding-equivalent order". The same unfused-vs-fused delta applies to the
    // range reduction (the console uses `vnmsubfp v8, v13, v12, v0` at 0x822C5934) and to the
    // three per-arm row combines (e.g. `vmaddfp` at 0x822C58B4), alongside the fmsubs note
    // already recorded elsewhere in this file.
    static void PeiSinCos( f32 lfAngle, f32& lrfSin, f32& lrfCos )
    {
        const f32 lfR  = lfAngle - KF_PEI_TWO_PI * std::floor( lfAngle * KF_PEI_INV_TWO_PI + 0.5f );
        const f32 lfR2 = lfR * lfR;

        f32 lfSinPoly = KAF_PEI_SIN_COEFFS[11];
        f32 lfCosPoly = KAF_PEI_COS_COEFFS[11];
        for ( s32 li = 10; li >= 0; --li )
        {
            lfSinPoly = lfSinPoly * lfR2 + KAF_PEI_SIN_COEFFS[li];
            lfCosPoly = lfCosPoly * lfR2 + KAF_PEI_COS_COEFFS[li];
        }
        lrfSin = lfR * lfSinPoly;
        lrfCos = lfCosPoly;
    }

    // ------------------------------------------------------------------------
    // The per-frame swing step for ONE animated prop (a gate, a barrier arm, a swinging
    // sign). Its only caller is PropZoneManager::UpdateAnimation @0x822DF4E8, which sets
    // r3 / f1 / r5 only -- r4 is dead, being the float's consumed GPR slot (gotcha 3).
    //
    // ⭐ THE ANGULAR-SPEED CONSTANTS -- and a CORRECTION to the wave spec.
    // 0x822C5658..0x822C56A0 computes, exactly:
    //     speed6 = (u8)mnRotSpeed & ~0xC0        (`lbz` + `rlwinm ...,0,26,23`, mask
    //                                             0xFFFFFF3F; the `lbz` proves the field is
    //                                             read UNSIGNED before the mask -- a signed
    //                                             read would not fold to `& 0x3F`)
    //     rate   = fmsubs( (f32)speed6 * flt_82014AB0, flt_82CDB6AC, flt_82FAD61C )
    //     angle  = rate * lfTimeStep
    //   flt_82014AB0 = 0.015625f == 1/64   (rodata, dumped)
    //   flt_82CDB6AC = 12.568f             (dumped; ~4*pi, a hand-typed constant)
    //   flt_82FAD61C -- the spec records this as 0.0f. That is the value in the STATIC
    //     image, and it is WRONG for the running game: the address has a dynamic
    //     initialiser at 0x82C4C298 (`lfs flt_82CDB6AC ; lfs flt_820147FC ; fmuls ; stfs
    //     flt_82FAD61C`), i.e. it is filled at run time with 12.568f * 0.5f == 6.284f.
    //     flt_820147FC == 0.5f was read out of rodata alongside. This is the same
    //     dynamic-initialiser class of constant the spec itself recovered for
    //     KF_SPEED_LIMIT_FOR_EXTRA_COM_OFFSET (80.0f) and KVF_PROP_FLOOR (-1000.0f); the
    //     bias was simply read statically and missed. WITH the bias the 6-bit field is a
    //     SIGNED speed spanning about +-1 revolution/second and 32 means "stopped"; without
    //     it every animated prop in the game would spin one way only, at up to 2 rev/s.
    //
    // ⚠️ `fmsubs` is a FUSED multiply-subtract (one rounding). The host expression below is
    // two roundings unless the compiler contracts it -- a sub-ULP difference on a value that
    // is immediately scaled by a timestep, recorded rather than papered over.
    void PropEntityInstance::Update( f32 lfTimeStep, const PropEntityRotationParams* lpRotationParams )
    {
        // 0x822C562C: `lbz r11, 0x4B(r31) ; cmplwi r11, 0xFF` -- the byte form of
        // IsAnimated(), i.e. mi8RotationParamsIndex != -1. BrnPropEntityInstance.cpp:254.
        CGS_ASSERT_AT( mi8RotationParamsIndex != -1, "IsAnimated()" , CGS_ARTIST_UNITY_BRNPROPENTITYINSTANCE_CPP_FILE, 254);

        // KF_ONE_OVER_64 / KF_PROP_ANIM_SPEED_SCALE / KF_HALF_PROP_ANIM_SPEED_SCALE: file-scope, DWARF BrnPropEntityInstance.cpp:30 / :28 / :29.

        // mnRotSpeed packs { axis selector : 2 } into the top bits and { rate : 6 } below.
        const u8  lu8RotSpeed  = static_cast<u8>( lpRotationParams->mnRotSpeed );
        const u32 luRotAxis    = lu8RotSpeed & 0xC0u;
        const u32 luRotSpeed6  = lu8RotSpeed & 0x3Fu;

        const f32 lfAngularSpeed =
            static_cast<f32>( luRotSpeed6 ) * KF_ONE_OVER_64 * KF_PROP_ANIM_SPEED_SCALE
            - KF_HALF_PROP_ANIM_SPEED_SCALE;

        f32 lfRotationAngle = lfAngularSpeed * lfTimeStep;

        // A prop whose two limit bytes are equal has no end stops: it free-runs, and the
        // constraint / ease-in pair is skipped entirely (`beq` at 0x822C56A8).
        if ( lpRotationParams->muMinAngle != lpRotationParams->muMaxAngle )
        {
            // 0x822C56B4: `fcmpu ; bge` past the `fneg`. bge after fcmpu is `bc 4,LT`, which
            // is TAKEN when the compare is unordered -- so this is the NEGATED ORDERED
            // predicate and `x < 0.0f` is the NaN-correct spelling (gotcha 4). Written as the
            // compare rather than as std::fabs on purpose: fabs would clear a NaN's sign bit
            // where the console leaves it alone.
            f32 lfConstraintInput = lfRotationAngle;
            if ( lfConstraintInput < 0.0f )
            {
                lfConstraintInput = -lfConstraintInput;
            }

            // The three out-params come back through r5/r6/r7 (the console reuses the
            // rotation angle's own stack slot for lfMaxAngle, which is why the asm looks like
            // it aliases them). The two calls are strictly sequenced: UpdateConstraints fills
            // the three floats, THEN CalculateEaseInSpeedModulation reads them, and only then
            // are the two results multiplied (`fmuls f0, f1, f11` at 0x822C56F0).
            f32 lfTrueAngle = 0.0f;
            f32 lfMinAngle  = 0.0f;
            f32 lfMaxAngle  = 0.0f;

            const f32 lfConstrainedSpeed = UpdateConstraints( lfConstraintInput,
                                                              &lfTrueAngle,
                                                              &lfMinAngle,
                                                              &lfMaxAngle,
                                                              lpRotationParams );
            const f32 lfEaseIn = CalculateEaseInSpeedModulation( lfTrueAngle,
                                                                 lfMinAngle,
                                                                 lfMaxAngle );
            lfRotationAngle = lfConstrainedSpeed * lfEaseIn;
        }

        // 0x822C570C: the translation row is captured BEFORE anything else touches the
        // matrix, and restored as the very last store of the function (0x822C5C28), after
        // the orthonormalise has written all four rows back.
        const Vector3 lSavedTranslation = mWorldTransform.wAxis;

        f32 lfSin;
        f32 lfCos;
        PeiSinCos( lfRotationAngle, lfSin, lfCos );

        // Rotate the 3x3 about the local axis mnRotSpeed selects. Each arm loads BOTH source
        // rows before storing either (the console holds them in vector registers), and the
        // untouched row is the rotation axis itself. The sign convention is measured, not
        // assumed -- in every arm the FIRST row written is `u*cos + v*sin` and the second is
        // `v*cos - u*sin`, with (u,v) the two rows following the axis cyclically:
        //   axis 0x00 (X): 0x822C58B4 `v0 = row2*sin + row1*cos` -> +0x10,
        //                  0x822C58B8 `v13 = row2*cos - row1*sin` -> +0x20
        //   axis 0x40 (Y): 0x822C5A70 -> +0x20,  0x822C5A74 -> +0x00
        //   axis 0x80/0xC0 (Z): 0x822C5BE0 -> +0x00, 0x822C5BE4 -> +0x10
        const Vector3 lXAxis = mWorldTransform.xAxis;
        const Vector3 lYAxis = mWorldTransform.yAxis;
        const Vector3 lZAxis = mWorldTransform.zAxis;

        if ( luRotAxis == 0x00u )
        {
            mWorldTransform.yAxis = lYAxis * lfCos + lZAxis * lfSin;
            mWorldTransform.zAxis = lZAxis * lfCos - lYAxis * lfSin;
        }
        else if ( luRotAxis == 0x40u )
        {
            mWorldTransform.zAxis = lZAxis * lfCos + lXAxis * lfSin;
            mWorldTransform.xAxis = lXAxis * lfCos - lZAxis * lfSin;
        }
        else
        {
            mWorldTransform.xAxis = lXAxis * lfCos + lYAxis * lfSin;
            mWorldTransform.yAxis = lYAxis * lfCos - lXAxis * lfSin;
        }

        // 0x822C5BF8: `bl rw__math__vpu__OrthoNormalize3x3(&temp, this)`, then four
        // lvx128/stvx128 pairs copying temp's rows 0/0x10/0x20/0x30 back over this. The
        // committed OrthoNormalize3x3 already passes wAxis through untouched, so the explicit
        // restore below is a no-op in the port -- it is kept because the console performs it
        // and because it pins the intent (the swing must never translate the prop).
        mWorldTransform = vpu::OrthoNormalize3x3( mWorldTransform );
        mWorldTransform.wAxis = lSavedTranslation;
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

#undef CGS_ARTIST_FILE
