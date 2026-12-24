// ============================================================================
// GameSource/Director/BrnCrashAnalyser.cpp
//
// BrnDirector::CrashAnalyser::Update @0x82209290 (DWARF BrnCrashAnalyser.cpp:44), reconstructed from
// BURNOUT_X360_ARTIST.XEX. Its one caller is MainDirector::PreSceneQueryUpdate @0x8225BCDC.
//
// WHAT IT DOES. Once per pre-scene pass it snapshots last frame's verdict and re-derives this frame's
// from the director's GameState and the player's published crash record. The event word is only
// ever non-zero on the FIRST frame of a crash (the rising edge of GameState::mbCrashActive):
//     CrashStart                          every crash start
//     | WorldImpact | HardStop            the car hard-stopped against the world
//     | CarImpact   | HardStop            ... or against another car
// and, for a hard stop, which face of the car took it: the contact normal is flattened onto the
// car's ground plane, scaled into "box units" by the reciprocal half extents of the car's AABB
// (so a hit on the long side of a long car is not mistaken for a hit on its nose), normalised,
// and compared against the car's X and Z axes at cos(67.5 deg) -- the angle at which the two
// faces of the box overlap equally. Left / Right come from X, Front / Rear from Z, and the
// "suggest the left of the line of action" verdict is the side the summed face normals point away
// from. MomentHardStop (CrashStart gate, side pick) and the shot selector (event suitability) read
// the result through MainDirector::UpdateMoments' MomentSharedInfo::mpCrashAnalysis.
//
// ASM WALK (@0x82209290):
//   0x822092C4  r27 = lpInput + 0x78E0            -> GetPlayerCrashInfo()     (inlined, no lock test)
//   0x822092C8  bl sub_82207040                   -> GetRaceCarInfo()          (the VehicleInfo[8] base)
//   0x822092CC  mLastAnalysis = mAnalysis         (two word copies, +0/+4 -> +8/+0xC)
//   0x822092EC  mAnalysis.mxEventFlags = 0
//   0x822092F4  mAnalysis.mbIsPlayerCrashing = lpGameState->mbCrashActive   (lbz 0xF9)
//   0x822092F8  if (mbCrashActive && mAnalysis.mbIsPlayerCrashing && !mLastAnalysis.mbIsPlayerCrashing)
//   0x8220931C    flags = CrashStart; mbHardstopVsWall (+0x24) -> = 0x29; mbHardStopVsAI (+0x25) -> |= 0x11
//   0x82209350    if (flags & HardStop)
//                   the box-space face test below; mbSuggestLeftOfLineOfAction; IsZero(normal) -> Clear()
//
// Reciprocal and reciprocal-square-root use the console VMX estimates and two refinements.
// ============================================================================

#include "GameSource/Director/BrnCrashAnalyser.h"

#include <cmath>                                                        // std::cos / std::sqrt / std::fabs
#include "BrnCommonTypes.h"                                             // Vector3 / Matrix44Affine
#include "rw/math/vpu/vector3_operation.h"                              // Dot, operator-, operator*
#include "GameSource/AttribSys/Enums/CrashEvents.h"                     // AttribSys::Enums::CrashEvents
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"      // DirectorIO::InputBuffer
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"     // GameState::mbCrashActive
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"          // Camera::VehicleInfo / PlayerCrashInfo

namespace BrnDirector
{
// The equal-overlap angle is 67.5 * 0.017453292f folded in double precision (dbl_820065E8, the argument of the `cos` call at
// 0x82209414): 67.5 degrees, where the car box's two faces overlap equally.
// @0x82209290
void CrashAnalyser::Update(const DirectorIO::InputBuffer* lpInput, const GameState* lpGameState,
                           EActiveRaceCarIndex lePlayerCarIndex)
{
    using namespace AttribSys::Enums;   // DWARF cpp:46

    const Camera::PlayerCrashInfo* lpPlayerCrashInfo = lpInput->GetPlayerCrashInfo();             // cpp:47
    const Camera::VehicleInfo* lpPlayerVehicleInfo = &lpInput->GetRaceCarInfo()[lePlayerCarIndex];   // cpp:48

    mLastAnalysis = mAnalysis;
    mAnalysis.mbIsPlayerCrashing = lpGameState->mbCrashActive;
    mAnalysis.mxEventFlags       = CrashEvents::None;

    if (lpGameState->mbCrashActive && mAnalysis.mbIsPlayerCrashing && !mLastAnalysis.mbIsPlayerCrashing)
    {
        mAnalysis.mxEventFlags = CrashEvents::CrashStart;
        if (lpPlayerCrashInfo->mbHardstopVsWall)
            mAnalysis.mxEventFlags = CrashEvents::CrashStart | CrashEvents::WorldImpact | CrashEvents::HardStop;
        if (lpPlayerCrashInfo->mbHardStopVsAI)
            mAnalysis.mxEventFlags |= CrashEvents::CarImpact | CrashEvents::HardStop;

        if ((mAnalysis.mxEventFlags & CrashEvents::HardStop) != 0)
        {
            Vector3 lHalfExtents = (lpPlayerVehicleInfo->mAABB.mMax - lpPlayerVehicleInfo->mAABB.mMin) * rw::math::vpu::GetVecFloat_Half();
            Vector3 lReciprocalHalfExtents = rw::math::vpu::GetVector3_One() / lHalfExtents;

            // The contact normal without its part along the car's up axis, then in box units.
            Vector3 lCurrentCollisionNormalNoY =
                lpPlayerCrashInfo->mvCollisionNormal -
                lpPlayerVehicleInfo->mRaceCarState.mTransform.GetY() *
                    rw::math::vpu::Dot(lpPlayerCrashInfo->mvCollisionNormal, lpPlayerVehicleInfo->mRaceCarState.mTransform.GetY());
            Vector3 lCurrentNormalisedAdjustedCollisionNormal =
                rw::math::vpu::Normalize(rw::math::vpu::Mult(lCurrentCollisionNormalNoY, lReciprocalHalfExtents));

            VecFloat lXAngle = rw::math::vpu::Dot(lCurrentNormalisedAdjustedCollisionNormal, lpPlayerVehicleInfo->mRaceCarState.mTransform.GetX());
            VecFloat lZAngle = rw::math::vpu::Dot(lCurrentNormalisedAdjustedCollisionNormal, lpPlayerVehicleInfo->mRaceCarState.mTransform.GetZ());
            VecFloat lCosAngleForEqualOverlap(static_cast<f32>(std::cos(1.178097235970199 /* 0x820065E8, 67.5 degrees */)));

            Vector3 lCarSpaceLeftOfActionLine;
            lCarSpaceLeftOfActionLine.SetZero();

            if (lXAngle > lCosAngleForEqualOverlap)
            {
                mAnalysis.mxEventFlags |= CrashEvents::LeftImpact;
                lCarSpaceLeftOfActionLine += rw::math::vpu::GetVector3_ZAxis();
            }
            if (lXAngle < -lCosAngleForEqualOverlap)
            {
                mAnalysis.mxEventFlags |= CrashEvents::RightImpact;
                lCarSpaceLeftOfActionLine -= rw::math::vpu::GetVector3_ZAxis();
            }
            if (lZAngle > lCosAngleForEqualOverlap)
            {
                mAnalysis.mxEventFlags |= CrashEvents::FrontImpact;
                lCarSpaceLeftOfActionLine -= rw::math::vpu::GetVector3_XAxis();
            }
            if (lZAngle < -lCosAngleForEqualOverlap)
            {
                mAnalysis.mxEventFlags |= CrashEvents::RearImpact;
                lCarSpaceLeftOfActionLine += rw::math::vpu::GetVector3_XAxis();
            }

            if (rw::math::vpu::Dot(lCarSpaceLeftOfActionLine, lCurrentNormalisedAdjustedCollisionNormal) > rw::math::vpu::GetVecFloat_Zero())
            {
                mAnalysis.mbSuggestLeftOfLineOfAction = false;
            }
            else
            {
                mAnalysis.mbSuggestLeftOfLineOfAction = true;
            }

            if (rw::math::vpu::IsZero(lpPlayerCrashInfo->mvCollisionNormal))
            {
                mAnalysis.Clear();
            }
        }
    }
}

} // namespace BrnDirector
