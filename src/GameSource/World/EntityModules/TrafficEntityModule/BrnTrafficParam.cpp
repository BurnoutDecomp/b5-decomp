#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"   // IsZero / IsValid / Normalize / Cross (ParamTransform)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero (UpdateLerpedPosition)

// Param::Construct / Param::Initialise reach these; all four are leaf headers.
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"        // KU_UNKNOWN_STOPLINE / KU_UNKNOWN_NEIGHBOUR
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"   // the DWARF constant pool
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h"      // KU_INVALID_HULL
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h" // GetBBoxOffset / GetBBoxHalfSize
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"  // KU_INVALID_SECTION, E_DIR_STRAIGHT_ON, E_SIDE_COUNT
#include "SharedClasses/Traffic/BrnTrafficHull.h"             // Hull::GetSection
#include "SharedClasses/Traffic/BrnTrafficSection.h"          // Section::mfSpeed / muRungOffset
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"      // VehicleTypeData::mxVehicleFlags
#include "SharedClasses/Traffic/BrnTrafficVehicleTraits.h"    // VehicleTraits::GetAccelerationModifier

#include <cfloat>   // FLT_MAX (the console's 0x7F7FFFFF seeds)

// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BrnTraffic::Param::ClearDying              @ 0x82713130
//   BrnTraffic::Param::GetHistoryEntry         @ 0x8274FA08
//   BrnTraffic::Param::IsQueueing              @ 0x82712398
//   BrnTraffic::Param::PushHistory             @ 0x82706AC8
//   BrnTraffic::Param::SetChangedSection       @ 0x82713C68
//   BrnTraffic::Param::SetDyingState           @ 0x82713830
//   BrnTraffic::Param::SetInPurgatory          @ 0x82713CD0
//   BrnTraffic::Param::SetParamAlong           @ 0x827069D0
//   BrnTraffic::Param::SetShouldBeRemoved      @ 0x827134C0
//   BrnTraffic::Param::SetZombie               @ 0x82713528
//   BrnTraffic::Param::ShouldBeIndicatingRight @ 0x82917650
//
// All offsets/bit-fields pinned by name against the store/load order in the asm. The
// SoA membership flips go through CgsContainers::FastBitArray, which inlines to the same
// (field = idx>>6, mask = 1 << (idx & 63)) quadword math the X360 folds in at each call
// site. The X360 also folds a CgsFastBitArray out-of-range StrStream assert (max bits
// 600) around every access; per the project's FastBitArray policy that StrStream
// scaffolding is owned by the caller and is benign, so it is modelled here as a single
// CGS_ASSERT on the index bound rather than reproduced StrStream-for-StrStream.

#define CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficParam.h"  // the original's __FILE__ literal (one per member: the unity holds several)
#define CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficParam.cpp"
#define CGS_ARTIST_FILE_CGSFASTBITARRAY_H "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsFastBitArray.h"

namespace BrnTraffic
{
// (ParamSoaData::Construct is header-inline: BrnTrafficParam.h.)

// rodata flt_820C0DFC, the scale Construct stores straight into mfMaxAcceleration and
// Initialise multiplies by VehicleTraits::GetAccelerationModifier(). The LegacySrc source names
// it KF_PARAM_MAX_ACCEL_FORCE (BrnTrafficParam.cpp:139).
// (now defined in its DWARF home, BrnTrafficTweakConstants.h:74.)

// rodata flt_820C0F68, subtracted from mfBackDist when the vehicle type tows a trailer
// (VehicleTypeData::mxVehicleFlags bit 0). Not named by the reference, which has no such leg.
static const f32 KF_PARAM_CAB_BACK_DIST_EXTENSION = 12.0f;

// The sentinel Construct/Initialise store into both mauNeighbourEndRung slots. The reference
// spells it ~0 over a uint8_t; the asm stores 0xFF.
static const u8 KU_PARAM_INVALID_NEIGHBOUR_END_RUNG = 0xFFu;

// 0x82751B60 — the pool-wide reset Reset @0x8272CDA0 runs 400 times. Store order is the asm's.
void Param::Construct()
{
    muHullIndex         = KU_INVALID_HULL;
    muStartHullIndex    = KU_INVALID_HULL;
    muSectionIndex      = KU_INVALID_SECTION;
    muStartSectionIndex = KU_INVALID_SECTION;

    SetParamAlong(0.0f);

    mfMaxAcceleration         = KF_PARAM_MAX_ACCEL_FORCE;
    mxFlags                   = 0;
    mxEffectAndHistoryState   = 0;
    muCurrentSectionDirection = E_DIR_STRAIGHT_ON;
    muNextStopLineIndex       = static_cast<u8>(KU_UNKNOWN_STOPLINE);
    miBehaviour               = KI_BEHAVIOUR_INVALID;
    muExtraBehaviourFlags     = 0;
    mSympCrashTarget  = 0xFFFFFFFFu;

    for (u32 luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
    {
        maPlans[luPlan].muType = ParamPlan::E_TYPE_NONE;
    }

    for (u32 luSide = E_LEFT; luSide < E_SIDE_COUNT; ++luSide)
    {
        mauNeighbourData[luSide]    = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);
        mauNeighbourEndRung[luSide] = KU_PARAM_INVALID_NEIGHBOUR_END_RUNG;
    }
}

// 0x82755F40 — bring a free pool slot to life on a lane. The ledger files this row under
// GameShared/GameClasses/Development/CgsStrStream.h; that is the catch-all misattribution the
// baked FastBitArray StrStream asserts cause. The console's own assert strings cite
// BrnTrafficParam.cpp, so this is its real home.
//
// Divergences from LegacySrc, asm-decided: mfSpeedDiff is gone (mfAcceleration and
// mfLastSpeed take its place), mauNeighbourData seeds KU_UNKNOWN_NEIGHBOUR (0xFFFE) rather than
// KU_INVALID_NEIGHBOUR, the alive/dying SoA bit-sets replace the old flag bits, and mfFrontDist /
// mfBackDist are derived from the vehicle type's bbox lanes.
void Param::Initialise(u32 luHullIndex,
                       u32 luSectionIndex,
                       f32 lfParamAlong,
                       f32 lfRandomVal,
                       u32 luVehicleType,
                       const Hull* lpHull,
                       const VehicleTypeData* lpVehicleTypeData,
                       const VehicleTypeRuntime* lpVehicleTypeRuntime,
                       const VehicleTraits* lpVehicleTraits,
                       u32 luParam,
                       ParamSoaData& lParamSoaData)
{
    // The asserts carry ARTIST's unity path and lines (0x82755F98.., read from the image: 126 / 127 / 130 / 131 /
    // 132 / 133 / 135 / 137); the luParam range check is the inlined FastBitArray::IsBitSet assert (h:396), not a
    // check of its own.
    CGS_ASSERT_AT(lpVehicleTypeData != 0, "lpVehicleTypeData", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 126);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 127);
    CGS_ASSERT_AT(!IsAlive(), "!IsAlive()", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 130);
    CGS_ASSERT_AT(!IsDying(), "!IsDying()", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 131);
    CGS_ASSERT_AT(!lParamSoaData.mAliveParams.IsBitSet(luParam),
                  "!lParamSoaData.mAliveParams.IsBitSet( luParam )", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 132);
    CGS_ASSERT_AT(!lParamSoaData.mDyingParams.IsBitSet(luParam),
                  "!lParamSoaData.mDyingParams.IsBitSet( luParam )", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 133);
    CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 135);

    const Section* lpSection = lpHull->GetSection(luSectionIndex);
    CGS_ASSERT_AT(lpSection != 0, "lpSection", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 137);

    muSectionIndex      = static_cast<u8>(luSectionIndex);
    muStartHullIndex    = KU_INVALID_HULL;
    muStartSectionIndex = KU_INVALID_SECTION;
    muHullIndex         = static_cast<u16>(luHullIndex);

    SetParamAlong(lfParamAlong);

    mfRandomVal    = lfRandomVal;
    muVehicleType  = static_cast<u8>(luVehicleType);
    mfSpeed        = lpSection->mfSpeed;
    mfAcceleration = 0.0f;
    mxFlags        = static_cast<u8>(E_FLAG_ALIVE);
    mfLastSpeed    = lpSection->mfSpeed;

    lParamSoaData.mAliveParams.SetBit(luParam);

    mxEffectAndHistoryState =
        static_cast<u8>(E_HISTORY_BORN | E_HISTORY_NEEDS_NEW_PLAN);          // asm: 0x12
    mfNextStopLineParam       = FLT_MAX;
    mSympCrashTarget.SetInvalid();
    miBehaviour               = KI_BEHAVIOUR_NORMAL;
    muCurrentSectionDirection = E_DIR_STRAIGHT_ON;
    muNextStopLineIndex       = static_cast<u8>(KU_UNKNOWN_STOPLINE);
    mfMaxAcceleration         = lpVehicleTraits->GetAccelerationModifier() * KF_PARAM_MAX_ACCEL_FORCE;
    muNextHistoryToWrite      = 0;

    const u16 luSegmentId =
        static_cast<u16>(muCurrentSegment + lpSection->muRungOffset);
    for (u32 luHistoryIndex = 0;
         luHistoryIndex < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER;
         ++luHistoryIndex)
    {
        mauHistorySegments[luHistoryIndex] = luSegmentId;
        mauHistoryHulls[luHistoryIndex]    = static_cast<u16>(luHullIndex);
    }

    mfStopDist     = FLT_MAX;
    mfTargetSpeed  = 0.0f;
    mfTimeQueueing = 0.0f;

    // asm: vspltw lane 2 of the runtime's bbox offset and half-size, then vaddfp / vsubfp
    // (DWARF lists rw::math::vpu::operator+ / operator- over two VecFloatRef<VectorAxisZ>, then
    // VecFloat::operator float for each store).
    mfFrontDist = lpVehicleTypeRuntime->GetBBoxOffset().GetZ() + lpVehicleTypeRuntime->GetBBoxHalfSize().GetZ();
    mfBackDist  = lpVehicleTypeRuntime->GetBBoxOffset().GetZ() - lpVehicleTypeRuntime->GetBBoxHalfSize().GetZ();
    if ((lpVehicleTypeData->mxVehicleFlags & 1u) != 0)
    {
        mfBackDist -= KF_PARAM_CAB_BACK_DIST_EXTENSION;
    }

    for (u32 luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
    {
        maPlans[luPlan].muType = ParamPlan::E_TYPE_NONE;
    }

    for (u32 luSide = E_LEFT; luSide < E_SIDE_COUNT; ++luSide)
    {
        mauNeighbourData[luSide]    = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);
        mauNeighbourEndRung[luSide] = KU_PARAM_INVALID_NEIGHBOUR_END_RUNG;
    }
}

// 0x82756530 (516 B) -- re-seat a live param on another section: remembers where it came from, then
// reseeds it the way Initialise does for a fresh one, without the vehicle-type reads (no traits are
// passed, so the acceleration limit is the plain constant) and without touching the alive flag.
// DWARF BrnTrafficParam.cpp:209 (locals lpSection :211, luHistoryIndex :212, luSegmentId :213, luPlan :214,
// luSide :215; calls Hull::GetSection, SetChangedSection, SetParamAlong, SetInvalid); the asserts sit on
// lines 217 / 219 / 221. Its only caller is UpdateParams_TryToReinsertParam 0x827247F0 (still gated).
void Param::ReinsertInLanes(u32 luHullIndex,
                            u32 luSectionIndex,
                            f32 lfParamAlong,
                            const Hull* lpHull)
{
    const Section* lpSection;
    u32 luHistoryIndex;
    u32 luSegmentId;
    u32 luPlan;
    u32 luSide;

    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 217);
    CGS_ASSERT_AT(lpHull != 0, "lpHull", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 219);

    lpSection = lpHull->GetSection(luSectionIndex);
    CGS_ASSERT_AT(lpSection != 0, "lpSection", CGS_ARTIST_UNITY_BRNTRAFFICPARAM_CPP_FILE, 221);

    muStartHullIndex    = muHullIndex;
    muStartSectionIndex = muSectionIndex;
    muSectionIndex      = static_cast<u8>(luSectionIndex);
    muHullIndex         = static_cast<u16>(luHullIndex);

    SetChangedSection();
    SetParamAlong(lfParamAlong);

    mfSpeed        = lpSection->mfSpeed;
    mfAcceleration = 0.0f;
    mfLastSpeed    = lpSection->mfSpeed;

    mSympCrashTarget.SetInvalid();
    miBehaviour               = KI_BEHAVIOUR_NORMAL;
    mfMaxAcceleration         = KF_PARAM_MAX_ACCEL_FORCE;
    mxEffectAndHistoryState   = 0;
    muCurrentSectionDirection = E_DIR_STRAIGHT_ON;
    muNextStopLineIndex       = static_cast<u8>(KU_UNKNOWN_STOPLINE);

    luSegmentId          = muCurrentSegment + lpSection->muRungOffset;
    muNextHistoryToWrite = 0;
    for (luHistoryIndex = 0;
         luHistoryIndex < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER;
         ++luHistoryIndex)
    {
        mauHistorySegments[luHistoryIndex] = luSegmentId;
        mauHistoryHulls[luHistoryIndex]    = static_cast<u16>(luHullIndex);
    }

    mfStopDist = FLT_MAX;

    for (luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
    {
        maPlans[luPlan].muType = ParamPlan::E_TYPE_NONE;
    }

    for (luSide = E_LEFT; luSide < E_SIDE_COUNT; ++luSide)
    {
        mauNeighbourData[luSide]    = static_cast<u16>(KU_UNKNOWN_NEIGHBOUR);
        mauNeighbourEndRung[luSide] = KU_PARAM_INVALID_NEIGHBOUR_END_RUNG;
    }
}

// 0x827134C0 — request removal (still alive at this point).
// (Param::SetShouldBeRemoved is header-inline: BrnTrafficParam.h.)

// ===========================================================================
// BrnTraffic::ParamTransform -- per-vehicle orientation/position transform block.
// ===========================================================================

// ===========================================================================
// BrnTraffic::ParamListNode / BrnTraffic::ParamNeedToSlowData
// ===========================================================================

// 0x82917650 — right-indicator logic: indicating right when the current section turns
// right, or the queued plan(s) commit to a right turn. Matches the X360 branch tree
// (note: the second plan is only inspected when its type is E_TYPE_CHANGE_SECTION).
bool Param::ShouldBeIndicatingRight() const
{
    if (muCurrentSectionDirection == E_DIR_RIGHT)
        return true;

    if (muCurrentSectionDirection == E_DIR_STRAIGHT_ON)
    {
        const u8 luPlanType = maPlans[0].muType;
        if (luPlanType == ParamPlan::E_TYPE_CHANGE_LANE ||
            luPlanType == ParamPlan::E_TYPE_CHANGE_SECTION)
        {
            if (maPlans[0].muDirection == E_DIR_RIGHT)
                return true;

            if (maPlans[0].muDirection == E_DIR_STRAIGHT_ON &&
                maPlans[1].muType == ParamPlan::E_TYPE_CHANGE_SECTION)
                return maPlans[1].muDirection == E_DIR_RIGHT;
        }
    }

    return false;
}

// 0x8274FA08 — read the history entry luHistoryIndex steps back from the write cursor.
void Param::GetHistoryEntry(u32 luHistoryIndex, u32* lpOutSegmentIndex, u32* lpOutHullIndex) const
{
    CGS_ASSERT_AT(luHistoryIndex < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER,
        "luHistoryIndex < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER",
            CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 768 /* ARTIST 0x8274FA3C */);

    CGS_ASSERT_AT(muNextHistoryToWrite < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER,
        "muNextHistoryToWrite < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER",
            CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 769 /* ARTIST 0x8274FA64 */);

    CGS_ASSERT_AT(lpOutSegmentIndex != 0,
        "lpOutSegmentIndex", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 770 /* ARTIST 0x8274FA88 */);
    CGS_ASSERT_AT(lpOutHullIndex != 0,
        "lpOutHullIndex", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 771 /* ARTIST 0x8274FAAC */);

    const u32 luIndexToRead =
        (muNextHistoryToWrite + (2 * KU_PARAM_NUM_SEGMENTS_TO_REMEMBER) - 1 - luHistoryIndex) %
        KU_PARAM_NUM_SEGMENTS_TO_REMEMBER;

    *lpOutSegmentIndex = mauHistorySegments[luIndexToRead];
    *lpOutHullIndex = mauHistoryHulls[luIndexToRead];
}

// 0x82751AF8 -- the pool-wide reset, run 400 times from Reset @0x8272CDA0. The asm loads the
// two SDK basis registers by address: unk_82181520 == (0,0,1,0) and
// rw::math::vpu::detail::gIVector @0x82181500 == (1,0,0,0).
void ParamTransform::Construct()
{
    mPos.SetZero();

    mDirAndAccel.SetVector3(rw::math::vpu::GetVector3_ZAxis());
    mDirAndAccel.SetPlus(rw::math::vpu::GetVecFloat_Zero());

    mRight = rw::math::vpu::GetVector3_XAxis();

    mLerpedPosAndSpeed.SetVector3(rw::math::vpu::GetVector3_Zero());
    mLerpedPosAndSpeed.SetPlus(rw::math::vpu::GetVecFloat_Zero());
}

// 0x82751C38 -- Reset @0x8272CDA0 runs this over all 400 nodes.
void ParamListNode::Construct()
{
    mfParamAlong = 0.0f;                                  // rodata flt_82001CC0
    muNextParam  = static_cast<u16>(KU_INVALID_PARAM);
    muPrevParam  = static_cast<u16>(KU_INVALID_PARAM);
}

}

#undef CGS_ARTIST_FILE_CGSFASTBITARRAY_H
