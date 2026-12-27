#ifndef BRN_TRAFFIC_PARAM_H
#define BRN_TRAFFIC_PARAM_H

#include "types.hpp"
#include <cfloat>   // FLT_MAX (ParamNeedToSlowData::Clear)
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"   // KU_INVALID_PARAM
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"   // E_DIR_STRAIGHT_ON
#include "rw/math/vpu/vector3_operation.h"   // IsZero / IsValid / Normalize / Cross (ParamTransform)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero (UpdateLerpedPosition)
#include "rw/math/fpu/constants.h"   // rw::math::fpu::MAX_FLOAT (ParamNeedToSlowData::Construct, 0x820BA23C)

// The header's recorded assertion path (ARTIST 0x820BB000).
#ifndef CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE
#define CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficParam.h"
#endif

// ---------------------------------------------------------------------------
// BrnTraffic::Param (and the ParamSoaData / ParamPlan it embeds)
//
// The traffic system's per-vehicle parameter block: position-along (mfParamAlong),
// behaviour and speed scalars, a small ring of where-it-has-been history
// (mauHistorySegments / mauHistoryHulls), a packed flag byte (mxFlags) and a separate
// effect/history byte (mxEffectAndHistoryState).
//
// Layout from the X360 XEX member STORE offsets, corroborated by the DWARF type listing.
// Retail adds purgatory/divorce, moves alive/dying/zombie membership into the ParamSoaData
// bit-sets, and renumbers mxFlags. The X360 asm wins wherever they differ.
//
// Byte offsets pinned by name from the store/load instructions (this == u8*):
//   0x00 muHullIndex (u16)         0x02 muSectionIndex (u8)   0x03 muCurrentSegment (u8)
//   0x04 mfParamAlong (f32)        0x08 maPlans[2] (ParamPlan, stride 6)
//   0x14 mfSpeed (f32)            0x18 muNextStopLineIndex   0x19 muVehicleType
//   0x1A mxEffectAndHistoryState  0x1B miBehaviour (s8)
//   0x1C mfStopDist 0x20 mfTargetSpeed 0x24 mfTimeQueueing 0x28 mfNextStopLineParam
//   0x2C mfRandomVal 0x30 mfAcceleration 0x34 mfLastSpeed 0x38 mfMaxAcceleration 0x3C mfFrontDist
//   0x40 mxFlags (u8)             0x41 muCurrentSectionDirection (u8)
//   0x42 mauNeighbourEndRung[2]   0x44 mauNeighbourData[2] (u16)
//   0x48 mSympCrashTarget (EntityId)
//   0x4C mauHistorySegments[6] (u16)  0x58 mauHistoryHulls[6] (u16)
//   0x64 muNextHistoryToWrite (u8) 0x65 muStartSectionIndex 0x66 muStartHullIndex (u16)
//   0x68 mfBackDist (f32)         0x6C muExtraBehaviourFlags (u8)
// Console Param record stride is 128, not 0x70: GetParam @0x82707630 returns
// ((luParam + 1291) << 7) + this, UpdateParams @0x82744A80 strides the pool by 128, and
// maParamNeedToSlowData starts at 165248 + 400*128. [MEMBER HOLE 7] RESOLVED: no ARTIST load
// or store reaches a Param base at 0x6D..0x7F, and neither Param::Construct @0x82751B60 nor
// Param::Initialise @0x82755F40 writes there, so the 19-byte tail is record padding, not an
// unmodelled member. The ship record has no mfSpeedDiff: Initialise seeds
// mfAcceleration (0x30) and mfLastSpeed (0x34), and both are DWARF-named.
// HOST-NATIVE: this header pins no console size; nothing may assume sizeof(Param) == 128.
// ---------------------------------------------------------------------------

namespace BrnTraffic
{
// Pointer-only in the Param::Initialise signature below (DWARF BrnTrafficParam.h:330).
struct Hull;
struct VehicleTypeData;
struct VehicleTraits;
class  VehicleTypeRuntime;

// KU_PARAM_NUM_SEGMENTS_TO_REMEMBER / KU_PARAM_NUM_PLANS (BrnTrafficConstants.h, reference).
static const u32 KU_PARAM_NUM_SEGMENTS_TO_REMEMBER = 6;
static const u32 KU_PARAM_NUM_PLANS = 2;

// [!] CORRECTED 2026-08-29 (jam-valve wave): WAS 601, AND THE COMMENT ARGUED ITSELF BACKWARDS.
// It read "the assert uses 600 as max bits; the SoA sets are FastBitArray<601>" -- but that
// assert PRINTS tuNumBits. NukeTrafficJams @0x827353E8 inlines the whole <N> instantiation and
// bakes N four independent ways, all 0x258 == 600:
//   * the streamed range assert's own operand -- `li r5, 0x258` @0x8273582C / @0x82735850,
//     feeding the "%d" after " is out of range (max bits: ";
//   * the bounds tests themselves -- `cmpwi r19, 0x258` at 0x82735630 / 0x82735894 / 0x827358FC;
//   * Iterator EXHAUSTION -- `li r10, 0x258 ; stw r10, it.miIndex` @0x8273553C, i.e. the
//     iterator parks at tuNumBits;
//   * End() at the loop bottom -- `cmpwi r27, 0x258 ; bne` @0x8273650C.
// A 601 would have to show as 0x259 in all four. It is also the value the tree ALREADY derived
// for the sibling constant by the same route (BrnTrafficConstants.h: "DWARF :55 says 601 (PS3).
// SHIP == 600 (400 + 199 + 1), asserted as 0x258"), so this was the last un-corrected copy.
// The 601 was NOT harmless: at 601 the iterator treats index 600 as a live position, and bit
// 600 lives inside the tenth field, so an exhausted walk can hand a consumer index 600 -- one
// past every KU_MAX_PARAMS accessor's bound. Field count is unchanged ((600+63)/64 == 10 ==
// (601+63)/64), so the 0x50 stride and the ParamSoaData embed_check offsets are untouched.
static const u32 KU_PARAM_MAX_PARAMS = 600;

// ParamSoaData: three FastBitArray<601> membership sets, one quadword-block each.
// Offsets proven by the asm: mAliveParams @0x00, mDyingParams @0x50, mZombieParams @0xA0.
struct ParamSoaData
{
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> mAliveParams;  // 0x000
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> mDyingParams;  // 0x050
    CgsContainers::FastBitArray<KU_PARAM_MAX_PARAMS> mZombieParams; // 0x0A0

    // Header-inline: ARTIST expands it in TrafficEntityModule::Reset (0x8272D058..0x8272D0BC).
    void Construct()
    {
        mAliveParams.Construct();
        mDyingParams.Construct();
        mZombieParams.Construct();
    }
};

// ParamPlan: a queued lane / section change (6 bytes, verified by the maPlans stride).
struct ParamPlan
{
    enum Types
    {
        E_TYPE_NONE,
        E_TYPE_CHANGE_LANE,
        E_TYPE_CHANGE_SECTION,

        E_TYPES_COUNT
    };

    u8 muType;      // 0x00
    u8 muDirection; // 0x01
    union           // 0x02 (4 bytes)
    {
        struct
        {
            u16 muNewHull;
            u8  muNewSection;
        } mChangeSectionData;

        struct
        {
            u16 muNeighbourData;
            u8  muNewSection;
            u8  muRungToCarryOut;
        } mChangeLaneData;
    };
};

// DecFIGS declares 32-byte alignment; ARTIST 0x82707DD8 indexes this array at 0x80 bytes.
class CGS_ALIGN(32) Param
{
public:
    // Retail mxFlags bit values (X360 asm): ClearDying clears 0x02; SetDyingState clears 0x01,
    //   masks with 0x8F, sets 0x02; SetShouldBeRemoved sets 0x10; SetZombie sets 0x20;
    //   SetInPurgatory toggles 0x80.
    enum Flags
    {
        E_FLAG_ALIVE            = 0x01,
        E_FLAG_DYING            = 0x02,
        E_FLAG_SHOULD_BE_REMOVED = 0x10,
        E_FLAG_ZOMBIE           = 0x20,
        // SetDivorced sets 0x40 (sibling StaticTrafficParam::SetDivorced @0x82706CE8
        // `ori r11, r11, 0x40`); KillParam @0x82721FB8 reads the same bit.
        E_FLAG_DIVORCED         = 0x40,
        E_FLAG_IN_PURGATORY     = 0x80,
    };

    // mxEffectAndHistoryState bits used by this TU (asm): SetChangedSection sets 0x08,
    // SetDyingState sets 0x04 (HasDied), and HasDied tests 0x04.
    // 0x02 / 0x10: Initialise @0x82755F40 seeds the byte with 0x12, and UpdateParams
    // @0x82744A80 tests 0x02 (skip a param born this frame) and 0x10 (needs a new plan).
    enum EffectAndHistoryFlags
    {
        E_HISTORY_BORN            = 0x02,
        E_HISTORY_DIED            = 0x04,
        E_HISTORY_CHANGED_SECTION = 0x08,
        E_HISTORY_NEEDS_NEW_PLAN  = 0x10,
    };

    // UpdateParams_UpdateBehaviour @0x82716C90 asserts miBehaviour in [0, 7).
    //
    // [crash-surface wave 2026-08-28] FOUR OF THE SIX PREVIOUSLY-"NOT RECOVERABLE" ENUMERATORS
    // ARE ATTESTED -- by the console's own baked assert STRINGS, which are the original source
    // expressions verbatim. UpdateParams_UpdateBehaviour @0x82716C90 fires
    //   "lpParamNeedToSlowData->miBehaviour != Param::E_BEHAVIOUR_SLOWING_FOR_CRASH"        vs 0
    //   "...!= Param::E_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION"                                 vs 1
    //   "...!= Param::E_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION"                               vs 2
    //   "...!= Param::E_BEHAVIOUR_FOLLOWING_RACE_CAR"                                       vs 3
    // and _wT2_03.cpp already compares those literals beside those exact strings. The two
    // remaining ship enumerators (4 and 5, written by UpdateParams_PrecalcBehaviourParams)
    // carry no assert string and stay unnamed -- do NOT invent them.
    // The KI_ spelling (not E_) matches this header's existing constants; the console's E_
    // names live in the assert strings above.
    static const s8 KI_BEHAVIOUR_SLOWING_FOR_CRASH            = 0;
    static const s8 KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION     = 1;
    static const s8 KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION   = 2;
    static const s8 KI_BEHAVIOUR_FOLLOWING_RACE_CAR           = 3;
    static const s8 KI_BEHAVIOUR_NORMAL   = 6;
    static const s8 KI_BEHAVIOUR_INVALID  = -1;   // Construct @0x82751B60 seed
    static const s32 KI_BEHAVIOURS_COUNT  = 7;

    u16 muHullIndex;            // 0x00
    u8  muSectionIndex;         // 0x02
    u8  muCurrentSegment;       // 0x03
    f32 mfParamAlong;           // 0x04
    ParamPlan maPlans[KU_PARAM_NUM_PLANS]; // 0x08 (2 x 6 = 12, ends 0x14)
    f32 mfSpeed;                // 0x14
    u8  muNextStopLineIndex;    // 0x18
    u8  muVehicleType;          // 0x19
    u8  mxEffectAndHistoryState; // 0x1A
    s8  miBehaviour;            // 0x1B
    f32 mfStopDist;             // 0x1C
    f32 mfTargetSpeed;          // 0x20
    f32 mfTimeQueueing;         // 0x24
    f32 mfNextStopLineParam;    // 0x28
    f32 mfRandomVal;            // 0x2C
    f32 mfAcceleration;         // 0x30
    f32 mfLastSpeed;            // 0x34
    f32 mfMaxAcceleration;      // 0x38
    f32 mfFrontDist;            // 0x3C
    u8  mxFlags;                // 0x40
    u8  muCurrentSectionDirection; // 0x41
    u8  mauNeighbourEndRung[2]; // 0x42
    u16 mauNeighbourData[2];    // 0x44
    CgsSceneManager::EntityId mSympCrashTarget;  // 0x48
    u16 mauHistorySegments[KU_PARAM_NUM_SEGMENTS_TO_REMEMBER]; // 0x4C
    u16 mauHistoryHulls[KU_PARAM_NUM_SEGMENTS_TO_REMEMBER];    // 0x58
    u8  muNextHistoryToWrite;   // 0x64
    u8  muStartSectionIndex;    // 0x65
    u16 muStartHullIndex;       // 0x66
    f32 mfBackDist;             // 0x68
    u8  muExtraBehaviourFlags;  // 0x6C

    // --- the 11 functions owned by this TU ---
    void Construct();                                            // @ 0x82751B60
    // @ 0x82755F40. Parameter list is DWARF BrnTrafficParam.h:330, confirmed slot for slot
    // against the prologue (r4/r5, f1/f2 with r6/r7 skipped, r8/r9/r10, then four 8-byte
    // right-justified stack slots).
    void Initialise(u32 luHullIndex,
                    u32 luSectionIndex,
                    f32 lfParamAlong,
                    f32 lfRandomVal,
                    u32 luVehicleType,
                    const Hull* lpHull,
                    const VehicleTypeData* lpVehicleTypeData,
                    const VehicleTypeRuntime* lpVehicleTypeRuntime,
                    const VehicleTraits* lpVehicleTraits,
                    u32 luParam,
                    ParamSoaData& lParamSoaData);
    // @ 0x82756530. DWARF BrnTrafficParam.h:338; the only caller is UpdateParams_TryToReinsertParam 0x827247F0.
    void ReinsertInLanes(u32 luHullIndex, u32 luSectionIndex, f32 lfParamAlong, const Hull* lpHull);
    void ClearDying(u32 luParam, ParamSoaData& lSoaData);
    void GetHistoryEntry(u32 luHistoryIndex, u32* lpOutSegmentIndex, u32* lpOutHullIndex) const;
    bool IsQueueing() const;
    void PushHistory(u32 luSegmentIndex, u32 luHullIndex);
    void SetChangedSection();
    void SetDyingState(u32 luParam, ParamSoaData& lSoaData);
    void SetInPurgatory(bool lbInPurgatory);
    // DWARF BrnTrafficParam.h:360 `float32_t GetParamAlong() const`: header-inline (ARTIST holds no function of that
    // name; UpdateParams_HandleLaneChanges 0x82725880 reads mfParamAlong through it).
    f32 GetParamAlong() const { return mfParamAlong; }
    void SetParamAlong(f32 lfParamAlong);
    void SetShouldBeRemoved();
    // @ 0x82736918 (ARTIST EXPORT HOLE -- no per-function JSON; GenerateNewVehicle
    // @0x82736528 calls it by name). Shape from the sibling StaticTrafficParam::SetDivorced
    // @0x82706CE8, whose flag byte carries the same bit values.
    void SetDivorced();
    void SetZombie(u32 luParam, ParamSoaData& lSoaData);
    // DWARF BrnTrafficParam.h:393. ARTIST expands it in UpdateVehiclesJob::UpdateEffects (0x8291AAD0..0x8291AB34): the current section
    // turns left, or the queued plans commit to a left turn.
    bool ShouldBeIndicatingLeft() const
    {
        if (muCurrentSectionDirection == E_DIR_LEFT)
            return true;

        if (muCurrentSectionDirection == E_DIR_STRAIGHT_ON)
        {
            const u8 luPlanType = maPlans[0].muType;
            if (luPlanType == ParamPlan::E_TYPE_CHANGE_LANE ||
                luPlanType == ParamPlan::E_TYPE_CHANGE_SECTION)
            {
                if (maPlans[0].muDirection == E_DIR_LEFT)
                    return true;

                if (maPlans[0].muDirection == E_DIR_STRAIGHT_ON &&
                    maPlans[1].muType == ParamPlan::E_TYPE_CHANGE_SECTION)
                    return maPlans[1].muDirection == E_DIR_LEFT;
            }
        }

        return false;
    }
    bool ShouldBeIndicatingRight() const;

    // Helpers the asm inlines into the above (state predicates).
    bool IsAlive() const;
    void SetNeedsNewPlan();   // DWARF h:389, header-inline (body below)
    void ClearNeedsNewPlan();   // DWARF, header-inline (body below)
    bool NeedsNewPlan() const;   // DWARF, header-inline (body below)
    // DWARF BrnTrafficParam.h UpdatePreUpdateLocation (body h:722/:723): where this param started the frame.
    void UpdatePreUpdateLocation() { muStartSectionIndex = muSectionIndex; muStartHullIndex = muHullIndex; }
    bool IsDying() const;
    // DWARF spells the three reads of the history bits WasBornThisFrame, HasDied and HasChangedSection.
    bool WasBornThisFrame() const { return (mxEffectAndHistoryState & E_HISTORY_BORN) != 0; }
    bool HasChangedSection() const { return (mxEffectAndHistoryState & E_HISTORY_CHANGED_SECTION) != 0; }
    bool HasDied() const { return (mxEffectAndHistoryState & E_HISTORY_DIED) != 0; }
    // DWARF BrnTrafficParam.h ClearHistoryState (body h:910): drops the born / died / changed-section bits
    // (UpdateParams_UpdateLinkedList 0x82739914 `andi. r11,r11,0xF1`).
    void ClearHistoryState() { mxEffectAndHistoryState &= ~(E_HISTORY_BORN | E_HISTORY_DIED | E_HISTORY_CHANGED_SECTION); }
    bool IsInPurgatory() const;
    // Attested by TrafficEntityModule::IsVehiclesParamAZombie @0x82715D70, whose
    // STANDARD-species arm is `(*(GetParam(luVehicle) + 64) >> 5) & 1`: offset 0x40 is
    // mxFlags and bit 5 is E_FLAG_ZOMBIE.
    bool IsZombie() const;
    bool IsDivorced() const;
    // DWARF h:306 / h:309, read by KillParam's assert (0x82722108, 0x82722130).
    u32 DEBUG_GetFlags() const { return mxFlags; }
    u32 DEBUG_GetEffectHistory() const { return mxEffectAndHistoryState; }
    // The read half of SetShouldBeRemoved, and the exact sibling of
    // StaticTrafficParam::ShouldBeRemoved (BrnTrafficStaticParam.h:63). ADDITIVE 2026-09-06:
    // GenerateCrashedVehicleEvents @0x82720318 tests this bit inline
    // (`rlwinm r10, r11, 0, 27, 27` on the +0x40 flag byte == 0x10) alongside IsAlive /
    // IsDying / IsZombie, and nothing in the tree could read it.
    bool ShouldBeRemoved() const;
};

// BrnTraffic::ParamTransform -- the per-vehicle orientation/position transform block.
// DWARF BrnTrafficParam.h:314: four private 16-byte, 16-aligned SIMD vectors (sizeof ==
// 0x40) plus the method set below. Offsets pinned by the X360 store/load displacements
// (GetRight +0x20, GetLerpedPos/GetSpeed +0x30, Initialise stores all four) and corroborated
// field for field by the DWARF member listing:
//   0x00 mPos               (Vector3)      -- deterministic world position
//   0x10 mDirAndAccel       (Vector3Plus)  -- forward dir in xyz, accel scalar in w/plus
//   0x20 mRight             (Vector3)      -- right axis
//   0x30 mLerpedPosAndSpeed (Vector3Plus)  -- render-lerped pos in xyz, speed in w/plus
// Methods without an address below are declared in DWARF shape for later waves.
class ParamTransform
{
public:
    Vector3  GetDeterministicPos() const;                      // 0x82712430 (export hole)
    Vector3  GetLerpedPos() const;                             // 0x82712500
    Vector3  GetDirection() const;                             // 0x827125D0
    Vector3  GetRight() const;                                 // 0x827126A0
    Vector3  CalcUp() const;                                   // 0x82712770
    VecFloat GetSpeed() const;                                 // 0x827128E0
    // Inlined in UpdateVehiclesJob::CalcTargetPos (0x8291A898..0x8291A8A8): the two members are read without an assert.
    Vector3  GetLerpedPositionAcross(VecFloat lfAcross) const
    {
        return mLerpedPosAndSpeed.GetVector3() + mRight * lfAcross;
    }
    void     UpdateLerpedPosition(VecFloat lfSimTimeStep);     // 0x82712968
    void     Construct();                                      // 0x82751AF8
    void     Initialise(Vector3 lPos, Vector3 lDir, Vector3 lRight, VecFloat lfSpeed); // 0x82712BA8
    // 0x82712E28. The fifth argument is lfAcceleration, not a blend factor: the console's
    // own assert string at BrnTrafficParam.h:697 names it.
    void     Update(Vector3 lPos, Vector3 lDir, Vector3 lRight, VecFloat lfSpeed,
                    VecFloat lfAcceleration);

    // Logger::HashState copies the deterministic position and the direction/acceleration
    // quad by direct member load.
    friend struct Logger;

private:
    Vector3     mPos;                // 0x00
    Vector3Plus mDirAndAccel;        // 0x10 (dir.xyz + accel in .w)
    Vector3     mRight;              // 0x20
    Vector3Plus mLerpedPosAndSpeed;  // 0x30 (lerped pos.xyz + speed in .w)
};
// sizeof(ParamTransform) == 0x40

// BrnTraffic::ParamListNode -- DWARF BrnTrafficParam.h:416. One node of the ordered
// "params on this section" doubly-linked list the UpdateParams_UpdateLinkedList pipeline
// walks; the module owns maParamListNodes[KU_MAX_PARAMS]. Record is 8 bytes on the console
// (Reset @0x8272CDA0 Constructs 400 of them from +222848 with an 8-byte stride, and
// 222848 + 400*8 == 226048 == the maParamTransforms base UpdateVehicles @0x82744F58 passes).
struct ParamListNode
{
    u16 muNextParam;   // :418
    u16 muPrevParam;   // :419
    f32 mfParamAlong;  // :421

    void Construct();  // @ 0x82751C38
};

// BrnTraffic::ParamNeedToSlowData -- DWARF BrnTrafficParam.h:439. The per-param
// "who is in front of me and how hard must I brake" record UpdateParams_PrecalcBehaviourParams
// writes and UpdateParams_UpdateBehaviour @0x82716C90 copies into the Param. Record is 16 bytes
// on the console (GetParamNeedToSlowData @0x827077D0 returns 16 * (luParam + 13528) + this, and
// 16*13528 == 216448 == 165248 + 400*128). Member offsets confirmed by Reset @0x8272CDA0's
// inlined per-param seed (+0 u16, +2 s8, +4/+8/+12 f32) and by UpdateParams_UpdateBehaviour
// copying +12 into Param::mfStopDist and +8 into Param::mfTargetSpeed.
struct ParamNeedToSlowData
{
    u16 muParamInFront;  // :442  +0x00
    s8  miBehaviour;     // :443  +0x02
    f32 mfNextParamDist; // :445  +0x04
    f32 mfTargetSpeed;   // :446  +0x08
    f32 mfStopDist;      // :447  +0x0C

    // :452, body PS3 h:1256..:1261, header-inline: ARTIST expands it in TrafficEntityModule::Reset (0x8272D114..0x8272D12C).
    void Construct()
    {
        muParamInFront  = static_cast<u16>(KU_INVALID_PARAM);
        mfNextParamDist = rw::math::fpu::MAX_FLOAT;
        miBehaviour     = -1;
        mfStopDist      = rw::math::fpu::MAX_FLOAT;
        mfTargetSpeed   = rw::math::fpu::MAX_FLOAT;
    }
    // :456. The PS3 line table gives it Construct's lines (h:1256..:1261), and ARTIST the same stores in the same order, each iteration
    // loading MAX_FLOAT again (0x82744950..0x82744964).
    void Clear() { Construct(); }
};

}


namespace BrnTraffic
{

// 0x827069D0 — stamp the position-along and the derived integer segment.
inline void Param::SetParamAlong(f32 lfParamAlong)
{
    // X360: RwMath::IsValid (vcmpeqfp self-compare == not-NaN), then range asserts.
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfParamAlong), "RwMath::IsValid( lfParamAlong )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 508);
    CGS_ASSERT_AT(lfParamAlong >= 0.0f, "lfParamAlong >= 0.0f", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 509);
    CGS_ASSERT_AT(lfParamAlong < 256.0f, "lfParamAlong < 256.0f", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 510);

    mfParamAlong = lfParamAlong;
    // asm: fctidz then `lbz 0x57(r1)`: the direct float -> uint8_t conversion reads only the
    // low byte of the converted doubleword (0x82706AA0).
    muCurrentSegment = static_cast<u8>(lfParamAlong);
}

// 0x82712398 — true when the param is crawling (not in a stopping behaviour) and slow.
inline bool Param::IsQueueing() const
{
    // Header-inline in the original: ARTIST bakes BrnTrafficParam.h:520 into the assert (li r5,0x208).
    CGS_ASSERT_AT(IsAlive(), "IsAlive()",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficParam.h", 520);

    // miBehaviour is sign-extended (extsb) before the tests; the retail behaviour enum selects
    // 6/2/4 as the "not queueing" cases, tested in that order (cmpwi 6 / 2 / 4 at
    // 0x827123E4..0x827123F4). FLAG: the full retail Behaviours enum is not recoverable from this
    // TU.
    const s32 liBehaviour = static_cast<s32>(miBehaviour);
    if (liBehaviour == 6 || liBehaviour == 2 || liBehaviour == 4)
    {
        return false;
    }

    if (mfSpeed >= 5.0f)
    {
        return false;
    }
    return true;
}

// 0x82712430 -- EXPORT HOLE (no per-function JSON at that address; UpdateParam_CheckIfNeedToSlow,
// UpdateParams_PrecalcBehaviourParams, GetDeterministicParamPos @0x82714258 and five
// DebugComponent draw walks all call it by name). The body is the byte-identical shape of the
// three sibling accessors: the entry spans 0x82712430..0x827124FF, exactly the 0xD0 bytes
// GetLerpedPos / GetDirection / GetRight each occupy, and each of those is one IsValid guard plus
// a return of its own member. The guard string is the one ParamTransform::Update fires at
// BrnTrafficParam.h:700. DELETE-WHEN 0x82712430 is exported and the body can be read directly.
inline Vector3 ParamTransform::GetDeterministicPos() const
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mPos), "RwMath::IsValid( mPos )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 560);

    return mPos;
}

// 0x82712500 -- the render-lerped position (xyz of mLerpedPosAndSpeed; the w lane holds
// speed). The X360 IsValid guard checks only the X/Y/Z lanes, then returns the vector.
inline Vector3 ParamTransform::GetLerpedPos() const
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mLerpedPosAndSpeed.GetVector3()),
        "RwMath::IsValid( mLerpedPosAndSpeed.GetVector3() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 568);

    return mLerpedPosAndSpeed.GetVector3();
}

// 0x827125D0 -- the forward axis (xyz of mDirAndAccel; the w lane holds acceleration).
// Replaces the FLAGged inline stub that used to live in BrnTrafficParam.h.
inline Vector3 ParamTransform::GetDirection() const
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mDirAndAccel.GetVector3()),
        "RwMath::IsValid( mDirAndAccel.GetVector3() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 576);

    return mDirAndAccel.GetVector3();
}

// 0x827126A0 -- the vehicle's right axis (mRight @0x20), guarded by an IsValid NaN check.
inline Vector3 ParamTransform::GetRight() const
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mRight), "RwMath::IsValid( mRight )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 584);

    return mRight;
}

// 0x82712770 -- up = Normalize( Cross( GetDirection(), GetRight() ) ). The X360 first asserts
// the direction and right axes are not (near-)equal (a degenerate cross would follow), then
// builds the up axis. The IsSimilar tolerance at 0x820BA240 is SMALL_FLOAT (0x37800000).
inline Vector3 ParamTransform::CalcUp() const
{
    CGS_ASSERT_AT(!rw::math::vpu::IsSimilar(GetDirection(), GetRight(), VecFloat(rw::math::fpu::SMALL_FLOAT)),
               "!IsSimilar( GetDirection(), GetRight() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 592);

    const Vector3 lUp = rw::math::vpu::Normalize(rw::math::vpu::Cross(GetDirection(), GetRight()));
    return lUp;
}

// 0x827128E0 -- the lerped speed scalar (the w/plus lane of mLerpedPosAndSpeed), returned
// broadcast across all four lanes as a VecFloat (asm: vspltw lane 3 -> full-register store).
// The speed is read again after the IsValid assertion (ARTIST 0x82712940).
inline VecFloat ParamTransform::GetSpeed() const
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mLerpedPosAndSpeed.GetPlus()), "RwMath::IsValid( mLerpedPosAndSpeed.GetPlus() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 604);
    return mLerpedPosAndSpeed.GetPlus();
}

// 0x82712968 -- advance the render-lerped position one sim step under the stored acceleration.
// asm: speed' = max(speed + accel*dt, 0) (vmaddfp then vmaxfp against vspltisw 0); pos' =
// pos + dir*speed'*dt (vmulfp then vmaddfp); both lanes stored back through vrlimi128, so the
// vector store and the plus store are two separate writes to mLerpedPosAndSpeed.
inline void ParamTransform::UpdateLerpedPosition(VecFloat lfSimTimeStep)
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mLerpedPosAndSpeed.GetVector3()),
               "RwMath::IsValid( mLerpedPosAndSpeed.GetVector3() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 633);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mLerpedPosAndSpeed.GetPlus()),
               "RwMath::IsValid( mLerpedPosAndSpeed.GetPlus() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 634);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mDirAndAccel.GetVector3()),
               "RwMath::IsValid( mDirAndAccel.GetVector3() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 635);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mDirAndAccel.GetPlus()),
               "RwMath::IsValid( mDirAndAccel.GetPlus() )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 636);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfSimTimeStep), "RwMath::IsValid( lfSimTimeStep )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 637);

    // DWARF locals BrnTrafficParam.h:639..643 (_compile/BrnTrafficUnity.cpp), all-vector as the
    // rwmath VecFloat operators (D16) and Max<VecFloat> against GetVecFloat_Zero compute them.
    const Vector3  lOldPos     = mLerpedPosAndSpeed.GetVector3();
    const VecFloat lfOldSpeed  = mLerpedPosAndSpeed.GetPlus();
    const VecFloat lfNewSpeed0 = lfOldSpeed + mDirAndAccel.GetPlus() * lfSimTimeStep;
    const VecFloat lfNewSpeed  = rw::math::vpu::Max(lfNewSpeed0, rw::math::vpu::GetVecFloat_Zero());
    const Vector3  lNewPos     = lOldPos + mDirAndAccel.GetVector3() * lfNewSpeed * lfSimTimeStep;

    mLerpedPosAndSpeed.SetVector3(lNewPos);
    mLerpedPosAndSpeed.SetPlus(lfNewSpeed);
}

// 0x82712BA8 -- seed the transform from the spawn basis + speed. Stores (targets/order exact
// from the asm):
//   mPos               = lPos                                      (@0x00)
//   mDirAndAccel       = { lDir.xyz, plus = 0 }                    (@0x10, accel lane cleared)
//   mRight             = lRight                                    (@0x20)
//   mLerpedPosAndSpeed = { (lPos - lDir*lfSpeed*KF_INIT_LERP_STEP).xyz, plus = lfSpeed } (@0x30)
inline void ParamTransform::Initialise(Vector3 lPos, Vector3 lDir, Vector3 lRight, VecFloat lfSpeed)
{
    // DWARF BrnTrafficParam.h:663..666 asserts (ARTIST li r5 0x297..0x29A); an all-vector body:
    // the 0.1 step is a scalar operand ({ 0.1, 0, 0, 0 } splat, flt_82004014 at 0x82712DBC) and the
    // acceleration lane is zeroed from vspltisw (GetVecFloat_Zero, 0x82712DB4).
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lPos),    "RwMath::IsValid( lPos )",    CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 663);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lDir),    "RwMath::IsValid( lDir )",    CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 664);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lRight),  "RwMath::IsValid( lRight )",  CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 665);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfSpeed), "RwMath::IsValid( lfSpeed )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 666);

    mPos = lPos;
    mDirAndAccel.SetVector3(lDir);
    mDirAndAccel.SetPlus(rw::math::vpu::GetVecFloat_Zero());
    mRight = lRight;
    mLerpedPosAndSpeed.SetVector3(lPos - lDir * lfSpeed * 0.1f);
    mLerpedPosAndSpeed.SetPlus(lfSpeed);
}

// 0x82712E28 -- per-decision-frame restamp. The previous deterministic position becomes the
// lerp origin BEFORE mPos takes the new one (the asm loads this+0x00 into v0 before the
// this+0x00 store), and the fifth argument is the acceleration lane, not a blend factor.
inline void ParamTransform::Update(Vector3 lPos, Vector3 lDir, Vector3 lRight,
                            VecFloat lfSpeed, VecFloat lfAcceleration)
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lPos),   "RwMath::IsValid( lPos )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 693);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lDir),   "RwMath::IsValid( lDir )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 694);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lRight), "RwMath::IsValid( lRight )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 695);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfSpeed),
               "RwMath::IsValid( lfSpeed )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 696);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfAcceleration),
               "RwMath::IsValid( lfAcceleration )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 697);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mPos), "RwMath::IsValid( mPos )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 700);

    mLerpedPosAndSpeed.SetVector3(mPos);
    mLerpedPosAndSpeed.SetPlus(lfSpeed);

    mPos = lPos;

    mDirAndAccel.SetVector3(lDir);
    mDirAndAccel.SetPlus(lfAcceleration);

    mRight = lRight;
}

} // namespace BrnTraffic

namespace BrnTraffic
{
// The bodies below stand in the order of their header lines.

// 0x82706AC8 — append (segment, hull) to the history ring unless it duplicates the last.
inline void Param::PushHistory(u32 luSegmentIndex, u32 luHullIndex)
{
    CGS_ASSERT_AT(muNextHistoryToWrite < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER,
        "muNextHistoryToWrite < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER",
            CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 740 /* ARTIST 0x82706AF4 */);


    const u32 luLastEntry =
        (muNextHistoryToWrite + KU_PARAM_NUM_SEGMENTS_TO_REMEMBER - 1) % KU_PARAM_NUM_SEGMENTS_TO_REMEMBER;

    if (luSegmentIndex != mauHistorySegments[luLastEntry] ||
        luHullIndex != mauHistoryHulls[luLastEntry])
    {
        mauHistorySegments[muNextHistoryToWrite] = static_cast<u16>(luSegmentIndex);
        mauHistoryHulls[muNextHistoryToWrite] = static_cast<u16>(luHullIndex);
        muNextHistoryToWrite =
            static_cast<u8>((muNextHistoryToWrite + 1) % KU_PARAM_NUM_SEGMENTS_TO_REMEMBER);
    }
}

// 0x8274FA08 — read the history entry luHistoryIndex steps back from the write cursor.
inline void Param::GetHistoryEntry(u32 luHistoryIndex, u32* lpOutSegmentIndex, u32* lpOutHullIndex) const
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

// 0x82713130 — leave the dying state: clear this param's bit in the dying SoA set and
// clear the E_FLAG_DYING flag.
inline void Param::ClearDying(u32 luParam, ParamSoaData& lSoaData)
{
    CGS_ASSERT_AT(!IsAlive(), "!IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 794);
    CGS_ASSERT_AT(IsDying(), "IsDying()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 795);
    CGS_ASSERT_AT(!lSoaData.mAliveParams.IsBitSet(luParam), "!lSoaData.mAliveParams.IsBitSet( luParam )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 796);
    CGS_ASSERT_AT(lSoaData.mDyingParams.IsBitSet(luParam), "lSoaData.mDyingParams.IsBitSet( luParam )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 797);

    // ARTIST 0x827133E8..0x827133F4: the flag clear follows both SoA-set asserts (0x827131EC..0x827133E4), UnSetBit's own
    // assert and mask come after it (0x827133FC..0x827134A8).
    mxFlags = static_cast<u8>(mxFlags & ~E_FLAG_DYING);

    lSoaData.mDyingParams.UnSetBit(luParam);
}

// @0x827134C0, header-inline (assert line 813): ARTIST expands it in NukeTrafficJams (0x827361BC..0x827361F8) and calls
// the copy in RemoveVehicle (0x8272E5D8).
inline void Param::SetShouldBeRemoved()
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 813);
    mxFlags |= E_FLAG_SHOULD_BE_REMOVED;
}

// 0x82713528 — mark a still-alive param as a zombie: set its bit in the zombie SoA set
// and set the E_FLAG_ZOMBIE flag.
inline void Param::SetZombie(u32 luParam, ParamSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 830);
    CGS_ASSERT_AT(lSoaData.mAliveParams.IsBitSet(luParam), "lSoaData.mAliveParams.IsBitSet( luParam )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 831);

    mxFlags |= E_FLAG_ZOMBIE;

    lSoaData.mZombieParams.SetBit(luParam);
}

// 0x82736918 (EXPORT HOLE) — divorce a param from its still-alive vehicle.
// FLAG: reconstructed from the sibling StaticTrafficParam::SetDivorced @0x82706CE8
// (assert IsAlive, assert !ShouldBeRemoved, then `mxFlags |= 0x40`). DELETE-WHEN the
// export hole is filled.
inline void Param::SetDivorced()
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 847);
    CGS_ASSERT_AT((mxFlags & E_FLAG_SHOULD_BE_REMOVED) == 0, "!ShouldBeRemoved()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 848);

    mxFlags |= E_FLAG_DIVORCED;
}

// 0x82713830 — transition a live param into the dying state. Asm store order:
//   clear alive SoA bit, clear E_FLAG_ALIVE; mask mxFlags with 0x8F, clear zombie SoA bit;
//   set E_FLAG_DYING, set dying SoA bit; set E_HISTORY_DIED.
inline void Param::SetDyingState(u32 luParam, ParamSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 865);
    CGS_ASSERT_AT(!HasDied(), "!HasDied()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 866);
    CGS_ASSERT_AT(lSoaData.mAliveParams.IsBitSet(luParam), "lSoaData.mAliveParams.IsBitSet( luParam )", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 867);

    mxFlags = static_cast<u8>(mxFlags & ~E_FLAG_ALIVE);
    lSoaData.mAliveParams.UnSetBit(luParam);

    // asm: andi. r11, r11, 0x8F  (clear bits 0x40 and 0x30 -> drops should-be-removed/zombie)
    mxFlags = static_cast<u8>(mxFlags & 0x8F);
    lSoaData.mZombieParams.UnSetBit(luParam);

    mxFlags |= E_FLAG_DYING;
    lSoaData.mDyingParams.SetBit(luParam);

    mxEffectAndHistoryState |= E_HISTORY_DIED;
}

// @0x82713C68. Header-inline: UpdateParams_IncrementParam carries its IsAlive assert, line 893 (0x8273937C..0x827393CC).
inline void Param::SetChangedSection()
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 893);
    mxEffectAndHistoryState |= E_HISTORY_CHANGED_SECTION;
}

// 0x82713CD0 — enter / leave the purgatory list (toggles the 0x80 flag bit).
inline void Param::SetInPurgatory(bool lbInPurgatory)
{
    if (lbInPurgatory)
    {
        CGS_ASSERT_AT(!IsInPurgatory(),
            "!IsInPurgatory()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 925 /* ARTIST 0x82713D08 */);
        mxFlags = static_cast<u8>(mxFlags | E_FLAG_IN_PURGATORY);
    }
    else
    {
        CGS_ASSERT_AT(IsInPurgatory(),
            "IsInPurgatory()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 930 /* ARTIST 0x82713D3C */);
        mxFlags = static_cast<u8>(mxFlags & ~E_FLAG_IN_PURGATORY);
    }
}

// Line 958 on (the PS3 line table): behind the setters above, whose bodies ARTIST therefore emits a pass later than the ones that use no
// predicate (SetShouldBeRemoved 0x827134C0, SetChangedSection 0x82713C68 against SetParamAlong 0x827069D0).
inline bool Param::IsAlive() const
{
    return (mxFlags & E_FLAG_ALIVE) != 0;
}

inline bool Param::IsDying() const
{
    return (mxFlags & E_FLAG_DYING) != 0;
}

inline bool Param::ShouldBeRemoved() const
{
    return (mxFlags & E_FLAG_SHOULD_BE_REMOVED) != 0;
}

inline bool Param::IsZombie() const
{
    return (mxFlags & E_FLAG_ZOMBIE) != 0;
}

inline bool Param::IsInPurgatory() const
{
    return (mxFlags & E_FLAG_IN_PURGATORY) != 0;
}

inline bool Param::IsDivorced() const
{
    return (mxFlags & E_FLAG_DIVORCED) != 0;
}

// ARTIST UpdateParams inlines it with its IsAlive assert on line 1062 (0x82744DA8..0x82744DC4).
inline bool Param::NeedsNewPlan() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 1062);
    return (mxEffectAndHistoryState & E_HISTORY_NEEDS_NEW_PLAN) != 0;
}

// ARTIST inlines it in UpdateParams_UpdatePlan with its IsAlive assert on line 1077 (0x827383A4..0x827383D4).
inline void Param::ClearNeedsNewPlan()
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 1077);
    mxEffectAndHistoryState &= ~E_HISTORY_NEEDS_NEW_PLAN;
}

// DWARF h:389; ARTIST inlines it with its IsAlive assert on the header's line 1092 (li r5, 0x444 at
// TrafficEntityModule::EatParamsNextPlan 0x82708878, path string 0x820BB000).
inline void Param::SetNeedsNewPlan()
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_ABS_BRNTRAFFICPARAM_H_FILE, 1092);
    mxEffectAndHistoryState |= E_HISTORY_NEEDS_NEW_PLAN;
}
}

#endif
