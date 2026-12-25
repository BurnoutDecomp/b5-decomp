#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3, Vector3Plus
#include "rw/math/vpu/vector3_operation.h"
#include "SharedClasses/Physics/Deformation/BrnIKDrivenPointSpec.h"      // IKDrivenPointSpec (committed minimal home)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnTagPoint.h"  // TagPoint

// BrnPhysics::Deformation::IKDrivenPoint — a deformation point whose position is solved by
// a two-bone inverse-kinematics constraint: it is pulled to lie a desired distance from each
// of two tag points (A and B). Reconstructed from BURNOUT_X360_ARTIST.XEX (offset authority)
// with member names/types from the DecFIGS DWARF (BrnIKDrivenPoint.h:47).
//
// Layout (DWARF BrnIKDrivenPoint.h:93-98; console offsets the X360 asm uses noted per member,
// 32-bit-pointer offsets that need not reproduce byte-for-byte on the 64-bit host — every
// access here is BY MEMBER NAME, so the host recomputes the addresses and semantic parity is
// exact):
//
//   +0x00 Vector3Plus            mPositionPlusDistanceToA   (xyz = current position; w = desired distance to A)
//   +0x10 Vector3Plus            mDirectionPlusDistanceToB  (xyz = constraint direction; w = desired distance to B)
//   +0x20 const IKDrivenPointSpec* mpSpec                   (the streamed spec)
//   +0x24 const TagPoint*        mpTagPointA                (endpoint A; base + 32*specIndexA)
//   +0x28 const TagPoint*        mpTagPointB                (endpoint B; base + 32*specIndexB)
//   +0x2C f32                    mfScratchAmount            (blended scratch/damage weight)

namespace BrnPhysics
{
namespace Deformation
{
    struct IKDrivenPoint
    {
    public:
        // X360 0x82615468. Cache the spec + the two tag-point endpoints (selected from the
        // tag-point array base by the spec's two indices, stride sizeof(TagPoint)), seed the
        // position/direction lanes and the per-endpoint desired distances, then run one Update
        // to solve the constraint into mPositionPlusDistanceToA.
        void Construct(const IKDrivenPointSpec* lpSpec, const TagPoint* lpTagPointArrayBase);

        // X360 0x825E7608. Re-solve the two-bone IK constraint from the current tag-point
        // positions: project the driven point onto each endpoint's desired-distance sphere
        // (constraint direction = normalized A->B), then recompute the blended scratch amount.
        void Update();

        // ---- remaining authored API (DWARF lines 55-104; declared only, bodied elsewhere) --
        void           Destruct();
        bool           Prepare();
        bool           Release();
        // ⭐ HEADER-INLINE (2026-08-14, deformation-mount wave): no export on either console
        // (console-inline); the mount's trial link surfaced the reference (IKBodyPart::
        // UpdateSkinningOffsetsWithinBox). The leading Vector3 view of the packed position lane
        // (the GetMaxSensorImpulse reinterpret precedent).
        const Vector3& GetPosition() const
        {
            return mPositionPlusDistanceToA.GetVector3();
        }
        const Vector3& GetDirection() const
        {
            return mDirectionPlusDistanceToB.GetVector3();
        }
        const TagPoint* GetTagPointA() const { return mpTagPointA; }
        const TagPoint* GetTagPointB() const { return mpTagPointB; }

        // X360 OnPointPositionChange (0x825B98F8) writes a new xyz position into a driven
        // point but PRESERVES the existing w lane (the desired distance-to-A the IK solver
        // stores in mPositionPlusDistanceToA.w). The console does this with a single
        // `vrlimi128 v0, vExisting, 1, 0` (insert lane 3 of the existing vector into the new
        // one). Modelled by name here: overwrite xyz, keep w. The incoming vector's own w is
        // ignored, exactly as the asm (it loads the slider xyz with w==0 then re-inserts the
        // stored w). Inline so the debug component can rely on the lane-preserving semantics.
        void SetPosition(Vector3 lvNewPosition)
        {
            mPositionPlusDistanceToA.SetVector3(lvNewPosition);
        }

        // ⭐ HEADER-INLINE x3 (2026-08-14, deformation-mount wave): no exports on either console
        // (console-inline); references surfaced by the mount's trial link (IKBodyPart::
        // UpdateSkinningOffsets/WithinBox). Same shapes as the TagPoint siblings: original/rest
        // position from the spec (IKDrivenPointSpec::GetInitialPos), offset = current - rest per
        // lane, scratch is the member.
        Vector3 GetOffsetFromInitialPosition() const
        {
            return rw::math::vpu::Subtract(mPositionPlusDistanceToA.GetVector3(), mpSpec->GetInitialPos());
        }
        f32     GetScratchAmount() const  { return mfScratchAmount; }
        Vector3 GetOriginalPosition() const { return mpSpec->GetInitialPos(); }

    private:
        Vector3                  ResolveConstraint(Vector3, Vector3, VecFloat);

        Vector3Plus              mPositionPlusDistanceToA;   // +0x00
        Vector3Plus              mDirectionPlusDistanceToB;  // +0x10
        const IKDrivenPointSpec* mpSpec;                     // +0x20
        const TagPoint*          mpTagPointA;                // +0x24
        const TagPoint*          mpTagPointB;                // +0x28
        f32                      mfScratchAmount;            // +0x2C
    };
}
}

#ifndef CGS_ARTIST_BRNIKDRIVENPOINT_H_FILE
#define CGS_ARTIST_BRNIKDRIVENPOINT_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnIKDrivenPoint.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Deformation {
// DWARF BrnIKDrivenPoint.h:52 (ARTIST 0x82615468), locals h:114..:135; PS3 h:119..:145 gives the statements.
inline void IKDrivenPoint::Construct(const IKDrivenPointSpec* lpData, const TagPoint* lpaTagPoints)
{
    Vector3 lvDirectionToB;
    Vector3 lTagPointAInitialPosition;
    Vector3 lTagPointBInitialPosition;
    VecFloat lvfProjectedDistFromA;

    mpSpec = lpData;
    mpTagPointA = &lpaTagPoints[lpData->GetTagPointAIndex()];
    mpTagPointB = &lpaTagPoints[lpData->GetTagPointBIndex()];
    mPositionPlusDistanceToA.SetVector3(lpData->GetInitialPos());
    mPositionPlusDistanceToA.SetPlus(lpData->GetDesiredDistanceFromTagPointA());

    lTagPointAInitialPosition = mpTagPointA->GetInitialPosition();
    lTagPointBInitialPosition = mpTagPointB->GetInitialPosition();
    lvDirectionToB = lTagPointBInitialPosition - lTagPointAInitialPosition;
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(rw::math::vpu::MagnitudeSquared(lvDirectionToB) - rw::math::vpu::GetVecFloat_One()),
               "!IsZero( RwMathVPU::MagnitudeSquared( lvDirectionToB ) - RwMathVPU::GetVecFloat_One() )", CGS_ARTIST_BRNIKDRIVENPOINT_H_FILE, 130);
    lvDirectionToB = rw::math::vpu::Normalize(lvDirectionToB);
    lvfProjectedDistFromA = rw::math::vpu::Dot(GetPosition() - lTagPointAInitialPosition, lvDirectionToB);

    Vector3 lDirection = GetPosition() - (lTagPointAInitialPosition + lvDirectionToB * lvfProjectedDistFromA);
    if (!rw::math::vpu::IsZero(lDirection))
    {
        lDirection = rw::math::vpu::Normalize(lDirection);
    }

    mDirectionPlusDistanceToB.SetVector3(lDirection);
    mDirectionPlusDistanceToB.SetPlus(mpSpec->GetDesiredDistanceFromTagPointB());

    Update();
}
}}
