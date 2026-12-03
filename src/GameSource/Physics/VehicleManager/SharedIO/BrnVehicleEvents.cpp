// BrnPhysics::Vehicle::RaceCarState ledger functions.
//
//   Clear()      @ 0x8229FFC8  -- zero the whole snapshot, then re-init the affine
//                                 transforms to identity, reset the above-ground test
//                                 result, and seed mfSpeedMPH from its constant.
//   RaceCarState(const RaceCarState&) @ 0x8220A4C0 -- the X360 body is a pure bitwise copy
//                                 of the entire 1120-byte object (memcpy 448 + memcpy 48 +
//                                 VMX 16-byte copies over the matrix region + word loops).
//                                 RaceCarState is trivially copyable, so `= default`
//                                 reproduces it byte-for-byte.
//
// Layout/shape authority: references/DecFIGS/dwarfdump/.../SharedIO/BrnVehicleEvents.h.
// Body authority: the X360 pseudocode/asm at 0x8229FFC8 / 0x8220A4C0. The reconstructed
// member offsets sum to sizeof(RaceCarState) == 1120, matching the memset length, which
// confirms the byte-offset -> named-member mapping below:
//   +496  -> mTransform              (identity affine: 3 unit rows + zero wAxis)
//   +560  -> maWheelTransforms[0..3] (the X360 do-while loop, stride 64, 4 iterations)
//   +480/+484/+486/+488 -> mAboveGroundTestResult.{mfVerticalDistance,mCollisionTag,mbValid}
//   +968  -> mEntityId               (the invalid id, CgsSceneManager::K_INVALID_ENTITY_ID)
// All other re-init stores in the X360 body (the +1100..+1112 bool writes, and the zeroing
// of the AGTR intersection vectors) are already covered by the memset, so they are not
// restated here.
//
// ⭐ [FX-RUMBLE3 2026-09-24] +968 IS mEntityId, NOT mfSpeedMPH. The store at 0x822A009C/0x822A00A0
// is `lwz r8, dword_82CDB5A0` / `stw r8, 0x3C8(r31)`: 0x3C8 == 968, which the u64 mCarAssetAttribKey
// widening (@960, 8 bytes -- see BrnVehicleEvents.h) made mEntityId, not mfSpeedMPH (@972). The word
// at 0x82CDB5A0 image-reads 0xFFFFFFFF (x360rd) and findinit finds only two READERS of it (this
// store and 0x82306D3C), no CRT writer -- it is the DWARF's `const EntityId K_INVALID_ENTITY_ID`
// (CgsEntityId.h), a class-typed const the compiler left in .data. The body used to write a
// "compile-safe placeholder" 0.0f into mfSpeedMPH (a no-op after the memset) and leave mEntityId
// ZERO -- a valid-looking id (owner byte 0 == the world, entity 0) that an id match can hit.

#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::K_INVALID_ENTITY_ID

#include <cstring>   // memset

namespace
{
// AboveGroundTestResult::Reset() (inlined into Clear) leaves mCollisionTag at the value the
// X360 builds with `sth -1 @+484` then `sth 0x8000 @+486` (big-endian u32 => 0xFFFF8000),
// i.e. the "invalid surface" tag. Confirm against the real Reset() when the
// BrnSimpleVehiclePhysics TU lands.
const u32 KU_CLEAR_COLLISION_TAG = 0xFFFF8000u;
}

namespace BrnPhysics
{
namespace Vehicle
{

// @0x8229FFC8
void RaceCarState::Clear()
{
    // X360: memset(this, 0, 1120). sizeof(RaceCarState) == 1120 by construction.
    memset(this, 0, sizeof(*this));

    // +496: the body transform is reset to the identity affine.
    mTransform.SetIdentity();

    // +560: each of the four wheel transforms is reset to identity (the do-while loop).
    for (s32 li = 0; li < 4; ++li)
    {
        maWheelTransforms[li].SetIdentity();
    }

    // +480/+484/+486/+488: AboveGroundTestResult::Reset() inlined. The intersection
    // vectors are already zero from the memset; restate the non-zero fields.
    mAboveGroundTestResult.mfVerticalDistance    = 0.0f;
    mAboveGroundTestResult.mCollisionTag.Construct(static_cast<u16>(KU_CLEAR_COLLISION_TAG),
                                                    static_cast<u16>(KU_CLEAR_COLLISION_TAG >> 16));
    mAboveGroundTestResult.mbValid               = false;

    // +968 (0x822A0098..0x822A00A0): the entity id is the invalid id (dword_82CDB5A0 ==
    // 0xFFFFFFFF == K_INVALID_ENTITY_ID). mfSpeedMPH (@972) keeps the memset's 0.
    mEntityId = CgsSceneManager::K_INVALID_ENTITY_ID;
}

// ARTIST8220A4C0 copies through the final bool, then the driver enum. It does
// not write the intervening alignment byte or the trailing object alignment.
RaceCarState::RaceCarState(const RaceCarState& lrOther)
{
    memcpy(this, &lrOther, offsetof(RaceCarState, mfSpeedMPH));
    mfSpeedMPH = lrOther.mfSpeedMPH;
    mfMaxSpeedMPH = lrOther.mfMaxSpeedMPH;
    mfMaxBoostSpeedMPH = lrOther.mfMaxBoostSpeedMPH;
    mfRPM = lrOther.mfRPM;
    mfUpShiftRPM = lrOther.mfUpShiftRPM;
    mfDownShiftRPM = lrOther.mfDownShiftRPM;
    mfAbsDriftScale = lrOther.mfAbsDriftScale;
    mfTimeDrifting = lrOther.mfTimeDrifting;
    mfTimeInAir = lrOther.mfTimeInAir;
    mfGas = lrOther.mfGas;
    mfBrake = lrOther.mfBrake;
    mfHandBrake = lrOther.mfHandBrake;
    mfSteering = lrOther.mfSteering;
    mfTimeBoosting = lrOther.mfTimeBoosting;
    mfInProgressBarrelRollAngle = lrOther.mfInProgressBarrelRollAngle;
    mfInProgressAirSpinAngle = lrOther.mfInProgressAirSpinAngle;
    mfInProgressHandbreakTurnAngle = lrOther.mfInProgressHandbreakTurnAngle;
    mfInProgressDriftTime = lrOther.mfInProgressDriftTime;
    mfInProgressDriftDistance = lrOther.mfInProgressDriftDistance;
    mfTimeSinceLastRaceCarContact = lrOther.mfTimeSinceLastRaceCarContact;
    mfTimeCrashing = lrOther.mfTimeCrashing;
    memcpy(mafGearRatios, lrOther.mafGearRatios, sizeof(mafGearRatios));
    memcpy(&muStuntActionInProgress, &lrOther.muStuntActionInProgress,
           offsetof(RaceCarState, mbFullyDrivableFromCrash) + sizeof(mbFullyDrivableFromCrash)
               - offsetof(RaceCarState, muStuntActionInProgress));
    meDriverType = lrOther.meDriverType;
}

// ============================================================================
// operator= (DWARF :214, returns void). No X360 address -- the build inlined every
// assignment site. This existing assignment implementation is separate from the
// X360 copy constructor above; its behavior has not been re-verified in this pass.
// ============================================================================
void RaceCarState::operator=(const RaceCarState& lrOther)
{
    if (this != &lrOther)
    {
        memcpy(this, &lrOther, sizeof(*this));
    }
}

}
}
