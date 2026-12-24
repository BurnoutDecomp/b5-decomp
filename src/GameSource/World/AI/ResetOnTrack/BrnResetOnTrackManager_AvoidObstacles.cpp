
// =================================================================================================
// BrnResetOnTrackManager_AvoidObstacles.cpp -- the post-placement obstacle sweep and its three
// tests (aiwave A11, 2026-09-03).
//
//   BrnAI::ResetOnTrackManager::AvoidObstacles    @0x827941E0   (DWARF :227)
//   BrnAI::ResetOnTrackManager::TestSectionHNG    @0x82785F90   (DWARF :344)
//   BrnAI::ResetOnTrackManager::TestRecentResets  @0x82778130   (DWARF :350)
//   BrnAI::ResetOnTrackManager::TestCarHNG        @0x82790BD8   (DWARF :341)
//
// ⭐ AvoidObstacles IS NOT OPTIONAL POLISH -- IT IS ON THE RETURN PATH OF SIX OF THE SEVEN RESET
// TYPES. ComputeResetOnTrack @0x82797F70..0x82797F94 ends with
//     `if (!found) return false; return (type == 5) ? true : AvoidObstacles(request, out);`
// so whatever this function returns IS ComputeResetOnTrack's answer for reset types 1,2,3,4,6,7.
// It also carries a GATE that has nothing to do with obstacles: @0x82794300..0x82794324 it returns
// FALSE outright when the requesting car's AICar is neither IN_RANGE nor OUT_OF_RANGE, i.e. when
// the AI is not modelling that car at all. Reproducing the sweep but dropping that gate would let
// a pose through for a car the AI has never seen. (TestCarHNG runs its two hard-no-go legs since
// 2026-09-22 and its two traffic legs since 2026-09-23 -- see its banner.)
//
// ⚠️ THE OPERAND-ORDER TRAP. IDA prints the PowerPC A-form multiply-add family in ENCODING order
// (vD, vA, vB, vC), not mnemonic order (vD, vA, vC, vB). The lateral vector this whole function is
// built around comes out of 0x8279428C..0x827942C0 (raw words checked with tools/re/ppcdis.py):
//     v7  = dir                              (0x82794288 `vor v7,v10,v10`, before the shuffle)
//     v10 = dir.yzxw                         (0x8279428C 194352D0 vpermwi128 v10,v10,0x63)
//     v11 = {0,1,0,0}                        (unk_82181510, the world Y axis -- x360rd)
//     v8  = v11.yzxw = {1,0,0,0}             (0x82794294 19035AD0)
//     v11 = v11 * v10 = (0, dir.z, 0, 0)     (0x827942A8 156B5090 vmulfp128 v11,v11,v10)
//     vnmsubfp v11, v8, v11, v7              (0x827942BC 116859EF, raw fields D=11 A=8 B=11 C=7:
//                                             vD = vB - vA*vC = v11 - v8*v7 = (-dir.x, dir.z, 0, 0))
//     v124 = v11.yzxw = (dir.z, 0, -dir.x, 0) (0x827942C0 1B835ADC vpermwi128 v124,v11,0x63)
// The single-shuffle form `(a.yzx*b - a*b.yzx).yzx` with a == the reset direction and b == world up
// evaluates to Cross(b, a), NOT Cross(a, b): v124 == Cross(worldUp, dir) == (dir.z, 0, -dir.x).
// ⛔ CORRECTED 2026-09-22 (crash parity, G08-D1): this banner used to call it "the road's right
// vector (-dir.z, 0, dir.x)" -- the NEGATION of v124 -- and the body carried that sign, so the sweep
// tried the console's side 1 first and the fallback shove went the opposite way. Read the operands
// in mnemonic order instead and the same block "computes" the direction itself, so the sweep would
// nudge the car FORWARD along the road instead of sideways off the obstacle. The value below is
// written as the cross product it is, not transcribed, and not named left or right.
// =================================================================================================

#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackManager.h"
#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackDebugComponent.h"

#include "GameSource/World/AI/BrnAICar.h"                    // AICar (state + driver)
#include "GameSource/World/AI/BrnAIDriver.h"                 // AIDriver::GetNearbyVehicles (TestCarHNG's set)
#include "GameSource/World/AI/BrnAIPortal.h"                 // BrnAI::Portal (GetLinkSectionIndex)
#include "GameSource/World/AI/BrnHNGTest.h"                  // BrnAI::LineTestSectionHNG / LineTestTrafficHNG
#include "GameSource/World/AI/BrnAISharedConstants.h"        // EAICarState / EResetType
#include "GameSource/Math/BrnMathUtils.h"                    // BrnMath::Flatten (XZ)
#include "SharedClasses/AI/AISectionsResourceType.h"         // AISection / AISectionsData
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"

#include <math.h>     // sqrtf
#define CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/ResetOnTrack/BrnResetOnTrackManager.cpp"

namespace BrnAI
{

// =================================================================================================
// AvoidObstacles @0x827941E0 (DWARF :227)
//
//   0x82794208  assert(lpRequest != NULL)                                        (:549)
//   0x82794238  lpAICar = GetAICar(lpRequest->GetGlobalRaceCarIndex())
//   0x8279427C  lPosition2D  = Flatten(lpResetData->mPosition)                    (v126)
//   0x827942FC  lDirection2D = Normalise(Flatten(lpResetData->mDirection))        (v125)
//   0x827942C0  lLateral     = Cross(worldUp, lpResetData->mDirection)            (v124) -- see banner
//   0x827942A8  lbIsNotRaceStart = (lpRequest->GetResetType() != 6)               (r19)
//   0x82794318  if (!lpAICar->IsActive()) return false                            ⭐ THE GATE
//   0x82794330  laNearbyVehicles = (carState == IN_RANGE) ? lpAICar->mpDriver : 0
//   0x82794334  ...and it is FORCED to 0 for reset type 5
//   0x82794368  if (TestCarHNG(section, nearby, pos2D, dir2D, resetSpeed))   goto SWEEP
//   0x82794380  if (!TestRecentResets(lpResetData->mPosition))               return true
//   0x82794394  if (!lbIsNotRaceStart)                                       return true
//   SWEEP (0x8279439C):
//     lafSideBlocked[2] = {0,0}; lateral[0] = -lLateral; lateral[1] = +lLateral
//     for (liAttempt = 1; liAttempt <= 3; ++liAttempt)
//       for (liSide = 0; liSide < 2; ++liSide)
//         if (lafSideBlocked[liSide] != 0.0) continue
//         lOffset = lateral[liSide] * (f32)liAttempt * 2.0
//         if (TestSectionHNG(section, pos2D, pos2D + Flatten(lOffset)))
//              lafSideBlocked[liSide] = 1.0 ; continue          -- that side is walled off
//         if (lbIsNotRaceStart && TestRecentResets(mPosition + lOffset)) continue
//         if (!TestCarHNG(section, nearby, pos2D + Flatten(lOffset), dir2D, resetSpeed))
//              mPosition += lOffset ; return true
//   0x8279450C  swept out: reset type 1 accepts the pose unchanged; every other type takes the
//               deterministic ((miResetCount % 8) - 4) * 3.0 * 2.0 lateral shove and accepts.
//
// ⭐ THE SIDE-BLOCKED LATCH IS A FLOAT ARRAY, NOT A BOOL ARRAY, and it is compared against 0.0
// (`lfs f0, 0(r24) ; fcmpu f0, f31`), which is why it is written as 1.0f rather than `true`.
// Once a side reports a hard-no-go line, no LONGER offset on that side is tried -- the sweep does
// not walk through a wall to find clear road on the far side.
//
// ⚠️ THE THREE ARGUMENTS THAT ARE NOT THE OBVIOUS ONES: the AICar is the REQUESTING car's (so the
// gate and the nearby-vehicle set belong to the car being placed), while every geometry input comes
// from lpResetData (the pose just computed) and lfSpeed from the REQUEST, not from the car.
// =================================================================================================
bool ResetOnTrackManager::AvoidObstacles(const AIModuleIO::ResetOnTrackRequest* lpRequest, ResetData* lpResetData)
{
    CGS_ASSERT_AT(lpRequest != 0, "lpRequest != NULL", CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_CPP, 549);

    const AICar* lpAICar = GetAICar(lpRequest->GetGlobalRaceCarIndex());
    const AIDriver* lpAIDriver = 0;
    const NearbyVehicles* lpNearbyVehicles = 0;
    const Vector2 lPosition2D(lpResetData->mPosition.X(), lpResetData->mPosition.Z());
    Vector2 lDirection2D(lpResetData->mDirection.X(), lpResetData->mDirection.Z());
    const Vector3 lSweepDirection = rw::math::vpu::Cross(rw::math::vpu::GetVector3_YAxis(), lpResetData->mDirection);
    lDirection2D = rw::math::vpu::Normalize(lDirection2D);
    const bool lbTestRecentResets = lpRequest->GetResetType() != E_RESET_TYPE_BEHIND_PLAYER_RACE_START;

    if (!lpAICar->IsActive())
    {
        return false;
    }

    if (lpAICar->meCarState == E_AI_CAR_STATE_IN_RANGE)
    {
        lpAIDriver = lpAICar->GetDriver();
    }

    if (lpRequest->GetResetType() == E_RESET_TYPE_FROM_TURNINGS_ROAD_RAGE)
    {
        lpNearbyVehicles = 0;
    }
    else if (lpAIDriver != 0)
    {
        lpNearbyVehicles = lpAIDriver->GetNearbyVehicles();
    }

    if (TestCarHNG(lpResetData->mpAISection, lpNearbyVehicles, lPosition2D, lDirection2D, lpRequest->GetResetSpeed())
        || (TestRecentResets(lpResetData->mPosition) && lbTestRecentResets))
    {
        // Sweep out to either side in growing steps; a side that crosses a hard-no-go line is given up.
        s32 liAttemptIndex;
        f32 labSideBlocked[2] = { 0.0f, 0.0f };
        Vector3 laSideDirections[2] = { -lSweepDirection, lSweepDirection };

        for (liAttemptIndex = 1; liAttemptIndex <= KI_SWEEP_MAX_ATTEMP_COUNT; ++liAttemptIndex)
        {
            for (s32 liSweepSide = 0; liSweepSide < 2; ++liSweepSide)
            {
                if (labSideBlocked[liSweepSide] == 0.0f)
                {
                    const Vector3 lSweepVector = laSideDirections[liSweepSide] * static_cast<f32>(liAttemptIndex) * KF_SWEEP_DISTANCE;
                    const Vector2 lSweepVector2D = lPosition2D + Vector2(lSweepVector.X(), lSweepVector.Z());

                    if (TestSectionHNG(lpResetData->mpAISection, lPosition2D, lSweepVector2D))
                    {
                        labSideBlocked[liSweepSide] = 1.0f;
                    }
                    else if (!lbTestRecentResets || !TestRecentResets(lpResetData->mPosition + lSweepVector))
                    {
                        if (!TestCarHNG(lpResetData->mpAISection, lpNearbyVehicles, lSweepVector2D, lDirection2D, lpRequest->GetResetSpeed()))
                        {
                            lpResetData->mPosition = lpResetData->mPosition + lSweepVector;
                            return true;
                        }
                    }
                }
            }
        }

        if (lpRequest->GetResetType() != E_RESET_TYPE_STANDARD)
        {
            // Nowhere is clear: spread the cars across the road by how many resets there have been.
            const f32 liCarOffset = static_cast<f32>(miResetCount % 8) - 4.0f;
            lpResetData->mPosition = lpResetData->mPosition + lSweepDirection * liCarOffset * KF_VEHICLE_BOUNDING_SPHERE_RADIUS * KF_SWEEP_DISTANCE;
            return true;
        }
    }

    return true;
}

// =================================================================================================
// TestCarHNG @0x82790BD8 (DWARF :341)
//
//   v127 = lPosition (v1), v0 = lDirection (v2, spilled at arg_40), f31 = lfSpeed
//   0x82790C08  assert(lpAISection != NULL)                                        (:2215)
//   0x82790C40  assert(BrnMath::IsNormal(lDirection))  (sub_8276AC48, the Vector2 overload; :2216)
//   0x82790C9C  f0 = lfSpeed + flt_820C4250 (6.0) -> v126 splat
//   0x82790D2C  v126 = vmaddcfp128(dir, splat, pos) = pos + dir*(lfSpeed + 6)      == lFront
//   0x82790D50  v125 = pos + dir*flt_820C4844 (4.5)                                 == lMiddle
//   0x82790CD4..0x82790D28  vspltw/vxor(sign)/vperm unk_82CDA350 {00010203,14151617,..}
//               -> (dir.y, -dir.x, dir.y, dir.y)                                   == lPerpendicular
//   0x82790D44/0x82790D5C  * flt_820C4840 (2.5) * flt_820C4168 (0.5)               == lHalfWidth
//   0x82790D60  if TestSectionHNG(section, pos, front)                  -> return 1
//   0x82790D80  if TestSectionHNG(section, middle + half, middle - half)  -> return 1
//   0x82790DA4  if (lpaNearbyVehicles == NULL) return 0
//   0x82790DB8  LineTestTrafficHNG(nearby, pos, front) || (0x82790DD4) LineTestTrafficHNG(nearby,
//               middle + half, middle - half)
// (constants read with tools/re/x360rd.py: 820C4250 0x40C00000, 820C4844 0x40900000,
//  820C4840 0x40200000, 820C4168 0x3F000000.)
//
// ⛔ CORRECTED 2026-09-22 (crash parity G07-D1): the whole function was a logged `return false`,
// so AvoidObstacles never swept a pose off a hard-no-go line ahead of or across the car's front.
// The two SECTION legs are the console's own first answer (it returns 1 on a section hit before it
// ever consults traffic) and landed first; the two TRAFFIC legs followed on 2026-09-23, once
// BrnAI::LineTestTrafficHNG @0x8277A878 got its body in BrnHNGTest.cpp. A reset pose with a car of
// the avoidance list on its look-ahead or across its nose now sends AvoidObstacles into the sweep.
//
// The :2216 assert landed 2026-09-24 (crash parity G07-D1 leftover, FX-NANPOL) once FX-XLANE gave
// BrnMath::IsNormal(Vector2) its body (f559c8bd): 0x82790C3C reloads lDirection (spilled from v2
// at 0x82790C0C), 0x82790C40 `bl 0x8276AC48` (the Vector2 overload), `bne` past FireAssert with
// r5 = 0x8A8 (:2216) and r3 = 0x82019E68 ("BrnMath::IsNormal( lDirection )"). A NaN direction reads
// as normal there (vcmpgtfp + cntlzw), so it does not fire.
// =================================================================================================
bool ResetOnTrackManager::TestCarHNG(const AISection* lpAISection,
                                     const NearbyVehicles* laNearbyVehicles,
                                     Vector2 lPosition, Vector2 lDirection, f32 lfSpeed)
{
    CGS_ASSERT_AT(lpAISection != 0, "lpAISection != NULL", CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_CPP, 2215);   // :2215
    CGS_ASSERT_AT(BrnMath::IsNormal(lDirection), "BrnMath::IsNormal( lDirection )", CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_CPP, 2216);   // :2216

    // DWARF :2218..:2221.
    const Vector2 lAheadPosition = lPosition + lDirection * (lfSpeed + KF_LOOK_AHEAD_MIN_DISTANCE);
    const Vector2 lCloseAheadPosition = lPosition + lDirection * KF_CAR_LENGTH;
    const Vector2 lRightVector = Vector2(lDirection.Y(), -lDirection.X()) * KF_CAR_WIDTH * 0.5f;
    bool lbHit = TestSectionHNG(lpAISection, lPosition, lAheadPosition)
        || TestSectionHNG(lpAISection, lCloseAheadPosition + lRightVector, lCloseAheadPosition - lRightVector);

    if (!lbHit && laNearbyVehicles != 0)
    {
        lbHit = LineTestTrafficHNG(laNearbyVehicles, lPosition, lAheadPosition)
            || LineTestTrafficHNG(laNearbyVehicles, lCloseAheadPosition + lRightVector, lCloseAheadPosition - lRightVector);
    }

    return lbHit;
}

// =================================================================================================
// TestSectionHNG @0x82785F90 (DWARF :344)
//
//   0x82785FC4  StartMonitor(muTestLineHNGPM)
//   0x82785FC8  assert(lpAISection != NULL)                                      (:2254)
//   0x82785FFC  lbHit = LineTestSectionHNG(lpAISection, lStartPos, lEndPos)
//   0x82786024  for (i = 0; i < lpAISection->mu8NumPortals; ++i)  {
//                 if (lbHit) break;                                              (the loop-top test)
//                 luLink = lpAISection->GetPortal(i)->GetLinkSectionIndex()       (lhz 0x10)
//                 assert(luLink < muNumSections)                                 (AISectionsData.h:1201)
//                 lpLinked = GetAISection(luLink)
//                 if (lpLinked->PassesThrough(lStartPos, lEndPos))
//                     lbHit = LineTestSectionHNG(lpLinked, lStartPos, lEndPos)    ⭐ ASSIGN, not OR
//               }
//   0x827860CC  StopMonitor / PushHngTestInfo
//
// ⭐ THE INNER RESULT IS ASSIGNED, NOT OR'd (`mr r26, r3` @0x827860B4), so a linked section that
// the query segment crosses but that has no no-go line CLEARS a hit the owning section had already
// reported. That reads like a bug and it is the shipped behaviour; it is only reachable when the
// loop-top `if (lbHit) break` did not fire, i.e. never after a hit -- so the two agree. Reproduced
// as written rather than "corrected" to an OR.
//
// ⚠️ THE TWO Vector2 TYPES ARE NOT THE SAME TYPE. LineTestSectionHNG takes the 16-byte SIMD
// `Vector2` (BrnCommonTypes.h); AISection::PassesThrough takes the PACKED 8-byte
// `AISection::Vector2` (the section's own corner type -- see its banner). The conversion below is
// explicit for that reason; passing one where the other belongs re-strides the corner walk.
//
// The monitor and history writer are registered in ResetOnTrackManager::Construct and follow the
// console's Start -> line-query loop -> Stop -> Push order.
// =================================================================================================
bool ResetOnTrackManager::TestSectionHNG(const AISection* lpAISection,
                                          Vector2 lStartPos, Vector2 lEndPos)
{
    CGS_ASSERT_AT(lpAISection != 0, "lpAISection != NULL", CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_CPP, 2254);   // :2254
    CgsDev::PerfMonCpu::StartMonitor(muTestLineHNGPM);
    bool lbHitHNG = LineTestSectionHNG(lpAISection, lStartPos, lEndPos);

    const AISectionsData* lpAISectionsData = mpAISectionData.operator->();

    for (s32 liPortal = 0; liPortal < static_cast<s32>(lpAISection->mu8NumPortals); ++liPortal)
    {
        if (lbHitHNG)
        {
            break;
        }

        const u16 luLinkSectionIndex =
            lpAISection->GetPortal(static_cast<u8>(liPortal))->GetLinkSectionIndex();

        const AISection* lpLinkedSection = lpAISectionsData->GetAISection(luLinkSectionIndex);

        if (lpLinkedSection->PassesThrough(lStartPos, lEndPos))
        {
            lbHitHNG = LineTestSectionHNG(lpLinkedSection, lStartPos, lEndPos);
        }
    }

    CgsDev::PerfMonCpu::StopMonitor(muTestLineHNGPM);
    mResetOnTrackDebugComponent.PushHngTestInfo(lStartPos, lEndPos, lbHitHNG);
    return lbHitHNG;
}

// =================================================================================================
// TestRecentResets @0x82778130 (DWARF :350)
//
//   0x82778158  if (mRecentResets.GetLength() <= 0) return false
//   0x82778180  for (luIndex = 0; luIndex < GetLength(); ++luIndex)
//                 assert(luIndex < miLength)   ("Attempt to access element outside range",
//                                               CgsRingBuffer.h:258 -- the inlined operator[])
//                 if (36.0 > MagnitudeSquared(lTestPosition - mRecentResets[luIndex].mPosition))
//                     return true
//   0x8277821C  return false
//
// The console's element address is `((miReadPos + luIndex) % miMaxLength) * 32 + mpData`, which is
// exactly FixedRingBuffer::operator[]; reached by name here.
// =================================================================================================
bool ResetOnTrackManager::TestRecentResets(Vector3 lTestPosition)
{
    const s32 liLength = mRecentResets.GetLength();
    if (liLength <= 0)
    {
        return false;
    }

    for (s32 liIndex = 0; liIndex < mRecentResets.GetLength(); ++liIndex)
    {
        const RecentResetEntry& lrEntry = mRecentResets[static_cast<u32>(liIndex)];

        const f32 lfDX = lTestPosition.mV.x - lrEntry.mPosition.mV.x;
        const f32 lfDY = lTestPosition.mV.y - lrEntry.mPosition.mV.y;
        const f32 lfDZ = lTestPosition.mV.z - lrEntry.mPosition.mV.z;

        const f32 lfSeparationSquared = lfDX * lfDX + lfDY * lfDY + lfDZ * lfDZ;

        if ((2.0f * KF_VEHICLE_BOUNDING_SPHERE_RADIUS) * (2.0f * KF_VEHICLE_BOUNDING_SPHERE_RADIUS) > lfSeparationSquared)
        {
            return true;
        }
    }

    return false;
}

}

#undef CGS_ARTIST_FILE_BRNRESETONTRACKMANAGER_CPP
