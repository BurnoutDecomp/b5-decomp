// ============================================================================
// BrnWorld::RaceCar -- global race-car slot lifecycle + positioning.
//
// Reconstructed from the X360 ARTIST/"Breaker" build (BURNOUT_X360_ARTIST.XEX):
//   Construct             @ 0x822A4B08
//   Prepare               @ 0x822A4BE0
//   Release               (mirrors Construct; not in this trace's func set -- the
//                          ledgered eight below are the asm-attested bodies)
//   AddToWorld            @ 0x822BE4F0
//   AssignActiveRaceCar   @ 0x822BE8C8
//   RemoveActiveRaceCar   @ 0x822BEA00
//   RemoveFromWorld       @ 0x822A4C98
//   RequestResetOnTrack   @ 0x822BEB28
//   UpdatePositioningData @ 0x822D3788
//
// Behaviour + member offsets are authoritative from the asm; declaration shapes from
// the DecFIGS DWARF (BrnRaceCar.h). The LegacySrc partial source supplied idiom only.
//
// The X360 build inlines several trivial helpers that this reconstruction restores as
// real calls/members:
//   * "mTransform = RwMath::GetMatrix44Affine_Identity()" -> mTransform.SetIdentity()
//     (the asm loads the identity rows from rw::math::vpu::detail::gIVector + zero wAxis).
//   * RwMath::IsValid(lTransform) -> rw::math::vpu::IsValid(...) (the per-lane
//     vcmpeqfp self-equality NaN cascade over the four matrix rows).
//   * IsInWorld() -> muType != E_RACE_CAR_TYPE_INACTIVE (the asserts spell "IsInWorld()").
// ============================================================================

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCar.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityGlobalRaceCarOutputInterface (FillInOutputInterface)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"            // CGS_ASSERT + Begin/Fire/End
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (streamed asserts)
#include "GameShared/GameClasses/World/CgsWorldMap2D.h"       // CgsWorld::WorldMap2D::GetValue
#include "rw/math/vpu/matrix44affine_operation.h"             // rw::math::vpu::IsValid(Matrix44Affine)
#include "rw/math/vpu/vector3_operation.h"                    // rw::math::vpu::IsValid(Vector3)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCar.cpp"

namespace BrnWorld
{

// kCGSID_NULL -- the empty content id (base-40 compress of the empty string == 0).
static const CgsID KU_CGSID_NULL_RACECAR = 0;

// KI_MAX_RIVALS_IN_WORLD (34; AddToWorld range-checks the rival index against 0x22) and the
// "no rival" sentinel KI_INVALID_RIVAL (-1) come from BrnWorldSharedConstants.h (DWARF :34/:38).

// ----------------------------------------------------------------------------
// Construct @ 0x822A4B08. One-time construction of a global slot: identity transform,
// cleared identity/region/flags, and the permanent global-slot index.
// ----------------------------------------------------------------------------
void RaceCar::Construct(EGlobalRaceCarIndex leGlobalRaceCarIndex)
{
    mTransform.SetIdentity();
    mPreviousPosition.SetZero();

    mRivalId = KU_CGSID_NULL_RACECAR;
    mModelId = KU_CGSID_NULL_RACECAR;
    mWheelId = KU_CGSID_NULL_RACECAR;

    muType                = E_RACE_CAR_TYPE_INACTIVE;
    miGlobalRaceCarIndex  = static_cast<s8>(leGlobalRaceCarIndex);
    mfPersistentDamage    = 0.0f;

    mbIsInGameMode               = false;
    mbCarSelectAllowedInGameMode = false;
    miRivalIndex                 = -1;
    miRivalDistrict              = -1;

    ClearActiveRaceCarIndex();
    mWorldRegion.Construct(E_DISTRICT_INVALID);
    ClearActiveRaceCar();
    SetCanPassThroughTraffic(false);

    mbIsDispersing = false;
}

// ----------------------------------------------------------------------------
// Prepare @ 0x822A4BE0. Resets a slot's per-use state before it is added to the world.
// Unlike Construct it does NOT (re)assign the global-slot index, and leaves mVelocity,
// mfResetOnTrackDistance, miStartingGridPosition and mWorldRegion untouched.
// ----------------------------------------------------------------------------
bool RaceCar::Prepare()
{
    mTransform.SetIdentity();
    mPreviousPosition.SetZero();

    mRivalId = KU_CGSID_NULL_RACECAR;
    mModelId = KU_CGSID_NULL_RACECAR;
    mWheelId = KU_CGSID_NULL_RACECAR;

    muType = E_RACE_CAR_TYPE_INACTIVE;

    mbIsInGameMode               = false;
    mbCarSelectAllowedInGameMode = false;
    miRivalIndex                 = -1;
    miRivalDistrict              = -1;

    miColourIndex      = -1;
    miColourPalette    = -1;
    miOpponentIndex    = -1;
    mfPersistentDamage = 0.0f;

    mfResetOnTrackSpeed = 0.0f;
    meResetOnTrackType  = BrnAI::E_RESET_TYPE_INVALID;
    mbToBeResetOnTrack  = false;

    ClearActiveRaceCar();
    ClearActiveRaceCarIndex();
    SetAllowedInRoadRage(false);

    mbIsDispersing = false;

    return true;
}

// ----------------------------------------------------------------------------
// AddToWorld @ 0x822BE4F0. Activates a prepared slot with a type, transform and
// identity. "Rival" cars (E_RACE_CAR_TYPE_AI) carry a rival index + opponent index;
// all other types must pass the invalid sentinels.
// ----------------------------------------------------------------------------
void RaceCar::AddToWorld(ERaceCarType leType,
                         const Matrix44Affine& lTransform,
                         CgsID lRivalId,
                         CgsID lModelId,
                         CgsID lWheelModelId,
                         s8 liRivalIndex,
                         s32 liOpponentIndex)
{
    CGS_ASSERT_AT(miGlobalRaceCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID, "Using unprepared RaceCar", CGS_ARTIST_FILE, 175);
    CGS_ASSERT_AT(mpActiveRaceCar == 0, "RaceCar in a weird state in AddToWorld", CGS_ARTIST_FILE, 176);

    if (leType != E_RACE_CAR_TYPE_PLAYER
        && leType != E_RACE_CAR_TYPE_NETWORK
        && leType != E_RACE_CAR_TYPE_AI)
    {
        char lacMessage[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
        CgsDev::StrStream lStrStream(lacMessage, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
        lStrStream << "Invalid RaceCar type in AddToWorld: " << static_cast<s32>(leType);
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(lacMessage, __FILE__, __LINE__);
        CgsDev::Assert::EndAssert();
    }

    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_ARTIST_FILE, 178);
    CGS_ASSERT_AT(lModelId      != KU_CGSID_NULL_RACECAR, "lModelId != kCGSID_NULL", CGS_ARTIST_FILE, 179);
    CGS_ASSERT_AT(lWheelModelId != KU_CGSID_NULL_RACECAR, "lWheelModelId != kCGSID_NULL", CGS_ARTIST_FILE, 180);

    muType     = static_cast<u8>(leType);
    mTransform = lTransform;
    mRivalId   = lRivalId;
    mModelId   = lModelId;
    mWheelId   = lWheelModelId;

    mbIsInGameMode               = false;
    mbCarSelectAllowedInGameMode = false;

    if (leType == E_RACE_CAR_TYPE_AI)
    {
        // X360 @0x822BE4F0 raw asm (0x822BE82C): extsb r29 then
        //   if (r29 <  0)   goto check_sentinel;
        //   if (r29 <  34)  goto valid;        // [0,34) ok
        //   check_sentinel: if (r29 == -1) goto valid;   else fire
        // i.e. FIRE iff (idx < 0 || idx >= KI_MAX_RIVALS_IN_WORLD) && idx != -1. Valid only for
        // [0, KI_MAX_RIVALS_IN_WORLD) or the -1 sentinel. (Hex-Rays renders this as `SBYTE3 >= 0x22 &&
        // SBYTE3 != -1`, which DROPS the negative-range branch -- do not trust that simplification;
        // the real check rejects negatives other than -1 too.)
        if ((liRivalIndex < 0 || liRivalIndex >= KI_MAX_RIVALS_IN_WORLD) && liRivalIndex != KI_INVALID_RIVAL)
        {
            char lacMessage[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
            CgsDev::StrStream lStrStream(lacMessage, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
            lStrStream << "Dodgy rival index  " << static_cast<s32>(liRivalIndex) << "\n";
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(lacMessage, __FILE__, __LINE__);
            CgsDev::Assert::EndAssert();
        }

        miRivalIndex    = liRivalIndex;
        miOpponentIndex = liOpponentIndex;
        mbIsDispersing  = false;
    }
    else
    {
        miOpponentIndex = liOpponentIndex;
        mbIsDispersing  = false;
        miRivalIndex    = KI_INVALID_RIVAL;
    }
}

// ----------------------------------------------------------------------------
// AssignActiveRaceCar @ 0x822BE8C8. Binds the active (simulated) car to this slot and
// adopts its active-race-car index. The two must reference each other.
// ----------------------------------------------------------------------------
void RaceCar::AssignActiveRaceCar(ActiveRaceCar* lpActiveRaceCar)
{
    CGS_ASSERT_AT(IsInWorld(), "IsInWorld()", CGS_ARTIST_FILE, 215);
    CGS_ASSERT_AT(lpActiveRaceCar != 0, "lpActiveRaceCar != NULL", CGS_ARTIST_FILE, 216);

    mpActiveRaceCar = lpActiveRaceCar;

    SetActiveRaceCarIndex(lpActiveRaceCar->GetActiveRaceCarIndex());

    CGS_ASSERT_AT(miActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
               "miActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 223);
    CGS_ASSERT(mpActiveRaceCar->IsAttached(), "IsAttached()");
    CGS_ASSERT_AT(mpActiveRaceCar->GetGlobalRaceCar() == this, "mpActiveRaceCar->GetGlobalRaceCar() == this", CGS_ARTIST_FILE, 226);
}

// ----------------------------------------------------------------------------
// RemoveActiveRaceCar @ 0x822BEA00. Detaches the active car; the active-race-car index
// is cleared unless the slot is kept reserved for an in-progress game mode that does
// not allow car-select (i.e. cleared when !mbIsInGameMode || mbCarSelectAllowedInGameMode).
// ----------------------------------------------------------------------------
void RaceCar::RemoveActiveRaceCar()
{
    CGS_ASSERT_AT(IsInWorld(), "IsInWorld()", CGS_ARTIST_FILE, 239);
    CGS_ASSERT_AT(mpActiveRaceCar != 0, "mpActiveRaceCar != NULL", CGS_ARTIST_FILE, 240);
    CGS_ASSERT(mpActiveRaceCar->IsAttached(), "IsAttached()");
    CGS_ASSERT_AT(mpActiveRaceCar->GetGlobalRaceCar() == this, "mpActiveRaceCar->GetGlobalRaceCar() == this", CGS_ARTIST_FILE, 243);

    ClearActiveRaceCar();

    if (!mbIsInGameMode || mbCarSelectAllowedInGameMode)
    {
        ClearActiveRaceCarIndex();
    }
}

// ----------------------------------------------------------------------------
// Removal and reset-on-track. RemoveFromWorld and RequestResetOnTrack sit on their DecFIGS DWARF
// lines (BrnRaceCar.cpp:262 / :283), so their asserts land on the lines ARTIST bakes into them:
// RemoveFromWorld :264/:265 (li r5,0x108 / 0x109 at 0x822A4CF8 / 0x822A4D20) and
// RequestResetOnTrack :296 (li r5,0x128 at 0x822BEBB0).
//
// THE RESET-ON-TRACK CHAIN RequestResetOnTrack feeds (every rung is bodied):
//   RCEM::SendResetOnTrackRequests -- the only reader of mbToBeResetOnTrack. Walks all 35
//       global race cars and, for each with muType != 3 && mbToBeResetOnTrack, pushes an
//       AIModuleIO::ResetOnTrackRequest onto RaceCarEntityModuleIO::OutputBuffer_PostScene.
//       Called ONLY from RCEM::PostSceneUpdate.
//   -> WorldModule::BridgeRaceCarModuleToAIModule_PostScene
//   -> BrnAI::AIModule::Update -> AIModule::UpdateResetOnTrackManager
//      -> ResetOnTrackManager::Update and its siblings (the geometry siblings are parked at
//         their own sites)
//   -> RCEM::ProcessResetOnTrackResultQueue, from PrePhysicsUpdate
//   -> ActiveRaceCar::RequestPlaceOnTrack -> PlaceOnTrackManager -> RCEM::ResetActiveRaceCar
//      -> VehicleInputInterface::ResetRaceCar -> the ResetVehicleEvent drain.
// A FAILURE result from the manager is the console's designed fallback, not a hole: it routes
// the reset through THIS car's own ActiveRaceCar::GetResetCoords, whose empty-ring arm returns
// mPhysicsState.mTransform's {wAxis, zAxis} -- the car's live pose. (mPrevTransforms is
// written by ActiveRaceCar::UpdateResetTransform.) "X reads Y and Y is never written" is a
// claim about ONE BRANCH of X; read the other branch before writing it down as a refutation.
// The crash STATE is cleared on recovery by VehiclePhysics::ClearCrashing, the
// `!mbResetTransform` arm of VehicleManager::ProcessResetEvents; mbCrashing goes to 0 and its
// falling edge becomes GUI 377 LEAVE_CRASHED. See (P3) in
// BrnVehicleManager_WriteOutVehicleStats.cpp.
// Reference: scratchpad resetontrack_log.md.
// ----------------------------------------------------------------------------





// RemoveFromWorld @ 0x822A4C98. Returns the slot to the inactive state.
void RaceCar::RemoveFromWorld()
{
    CGS_ASSERT_AT(IsInWorld(), "IsInWorld()", CGS_ARTIST_FILE, 264);
    CGS_ASSERT_AT(mpActiveRaceCar == 0, "RaceCar being removed from world while it still has an ActiveRaceCar attached", CGS_ARTIST_FILE, 265);

    muType         = E_RACE_CAR_TYPE_INACTIVE;
    mbIsDispersing = false;
}









// RequestResetOnTrack @ 0x822BEB28. Queues a reset-on-track request, unless one is already
// pending or the attached active car is already due to be placed on track (LegacySrc's nested
// shape and blank lines; ARTIST tests mbToBeResetOnTrack, then HasActiveRaceCar, then the
// inlined ActiveRaceCar::ToBePlacedOnTrack).
void RaceCar::RequestResetOnTrack(f32 lfSpeed, BrnAI::EResetType leType, f32 lfDistance)
{

    if (!mbToBeResetOnTrack)
    {

        if (!HasActiveRaceCar() || !GetActiveRaceCar()->ToBePlacedOnTrack())
        {
            mfResetOnTrackSpeed    = lfSpeed;
            mfResetOnTrackDistance = lfDistance;
            meResetOnTrackType     = leType;
            mbToBeResetOnTrack     = true;

            CGS_ASSERT_AT(mfResetOnTrackSpeed >= 0.0f, "mfResetOnTrackSpeed >= 0.0f", CGS_ARTIST_FILE, 296);
        }
    }
}

// ----------------------------------------------------------------------------
// UpdatePositioningData @ 0x822D3788. Snapshots the previous position, stores the new
// transform, then resamples the world region (district -> county) at the new position.
// ----------------------------------------------------------------------------
void RaceCar::UpdatePositioningData(const Matrix44Affine& lTransform, CgsWorld::WorldMap2D* lpWorldMap)
{
    CGS_ASSERT_AT(IsInWorld(), "IsInWorld()", CGS_ARTIST_FILE, 329);

    if (!rw::math::vpu::IsValid(lTransform))
    {
        char lacMessage[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
        CgsDev::StrStream lStrStream(lacMessage, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
        lStrStream << "Invalid transform for out-of-range racecar "
                   << static_cast<s32>(miGlobalRaceCarIndex) << ": ";
        // (the X360 then streams the transform itself)
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(lacMessage, __FILE__, __LINE__);
        CgsDev::Assert::EndAssert();
    }

    mPreviousPosition = mTransform.Pos();
    mTransform        = lTransform;

    EDistrict leDistrict = static_cast<EDistrict>(lpWorldMap->GetValue(mTransform.Pos()));
    if (leDistrict == static_cast<EDistrict>(CgsWorld::KU_INVALID_WORLD_MAP_VALUE))
    {
        leDistrict = E_DISTRICT_INVALID;
    }

    // The `leDistrict < E_DISTRICT_COUNT` assert the X360 shows here is inlined from
    // WorldRegion::Construct (BrnWorldRegion.h:155) -- it lives once in WorldRegion::Construct
    // (which we call below), so it is NOT duplicated at this call site.
    mWorldRegion.Construct(leDistrict);
}

// ----------------------------------------------------------------------------
// UpdateVelocity @ 0x822B3DE0. Validates the supplied velocity (the X360 RwMath::IsValid
// per-lane NaN check over x/y/z) and stores it into mVelocity (+0x50).
// ----------------------------------------------------------------------------
void RaceCar::UpdateVelocity(Vector3 lVelocity)
{
    // Header-inline in the original: ARTIST bakes BrnRaceCar.h:682/683 (0x822B3E48/0x822B3ECC).
    CGS_ASSERT_AT(IsInWorld(), "IsInWorld()", BRN_RACECAR_H_ASSERT_FILE, 682);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lVelocity),
               "RwMath::IsValid( lVelocity )", BRN_RACECAR_H_ASSERT_FILE, 683);

    mVelocity = lVelocity;
}

// ----------------------------------------------------------------------------
// SetInCurrentGameMode @ 0x822B3F08. Marks whether this slot participates in the current
// game mode (and whether car-select is allowed). Entering game mode requires the slot to
// already be in the world. When leaving game mode and there is no attached active car the
// active-race-car index is released back to invalid.
// ----------------------------------------------------------------------------
void RaceCar::SetInCurrentGameMode(bool lbInGameMode, bool lbCarSelectAllowed)
{
    if (lbInGameMode)
    {
        CGS_ASSERT_AT(IsInWorld(), "!(lbIsInGameMode && !IsInWorld())", BRN_RACECAR_H_ASSERT_FILE, 713);
    }

    mbIsInGameMode               = lbInGameMode;
    mbCarSelectAllowedInGameMode = lbCarSelectAllowed;

    if (!lbInGameMode && mpActiveRaceCar == 0)
    {
        miActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    }
}

// ----------------------------------------------------------------------------
// SetActiveRaceCarIndex @ 0x822A1030. Records the active-race-car slot index. Re-assigning
// to a different index while one is already set (and not the invalid sentinel) is an error.
// ----------------------------------------------------------------------------
void RaceCar::SetActiveRaceCarIndex(EActiveRaceCarIndex leIndex)
{
    if (miActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID
        && miActiveRaceCarIndex != static_cast<s8>(leIndex))
    {
        char lacMessage[CgsDev::Assert::KI_MESSAGEBUFFERSIZE];
        CgsDev::StrStream lStrStream(lacMessage, CgsDev::Assert::KI_MESSAGEBUFFERSIZE);
        lStrStream << "Active car index modified when not unused";
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(lacMessage, __FILE__, __LINE__);
        CgsDev::Assert::EndAssert();
    }

    miActiveRaceCarIndex = static_cast<s8>(leIndex);
}

// ----------------------------------------------------------------------------
// GetActiveRaceCar @ 0x822B3988. Returns the attached active (simulated) car, or null.
// ----------------------------------------------------------------------------
ActiveRaceCar* RaceCar::GetActiveRaceCar()
{
    CGS_ASSERT_AT(IsInWorld(),
        "IsInWorld()", BRN_RACECAR_H_ASSERT_FILE, 401 /* ARTIST 0x822B39E4 */);

    return mpActiveRaceCar;
}

// ----------------------------------------------------------------------------
// GetPosition @ 0x822B3500. The car's world position (mTransform translation row, +0x30).
// ----------------------------------------------------------------------------
// GetPosition @0x822B3588 and GetDirection @0x822B3610 moved to BrnRaceCar.h as inline
// members (render wave 2026-07-31): the X360 inlines both at every call site, and homing
// them in the header lets a consumer link against RaceCar without this whole lifecycle TU.

// ----------------------------------------------------------------------------
// HasActiveRaceCar @ 0x822A0CD8. True iff this slot is in the world and has an attached
// active car. An inactive slot short-circuits to false (no IsInWorld assert is taken).
// ----------------------------------------------------------------------------
bool RaceCar::HasActiveRaceCar() const
{
    if (!IsActive())
    {
        return false;
    }

    return mpActiveRaceCar != 0;
}

// ----------------------------------------------------------------------------
// IsInRangeRival @ 0x822A0F20. An AI car that currently has an active (in-range) car.
// ----------------------------------------------------------------------------
bool RaceCar::IsInRangeRival() const
{
    if (!IsAIDriven())
    {
        return false;
    }

    return HasActiveRaceCar();
}

// ----------------------------------------------------------------------------
// IsOutOfRangeRival @ 0x822A0E90. An AI car that is currently out of range (no active car).
// ----------------------------------------------------------------------------
bool RaceCar::IsOutOfRangeRival() const
{
    if (!IsAIDriven())
    {
        return false;
    }

    return !HasActiveRaceCar();
}

// ----------------------------------------------------------------------------
// IncreasePersistentDamage -- inlined into ProcessRaceCarCrashCompleteEvents, its only site
// (0x822F4264..0x822F4288; DWARF has it as the only writer of mfPersistentDamage):
//   lfs f13,0xA0(car) ; lfs f0,flt_8201496C (0x3E99999A == 0.3f) ; fadds ; stfs 0xA0
//   fcmpu f0, f28 (flt_82001C98 == 1.0f) ; blt -> return false
//   stfs f29 (0.0f), 0xA0 ; return true
// A car that reaches a full wreck's worth of carried damage starts again from clean and
// reports it, so the caller re-paints it. The compare is `blt`, so an unordered sum also
// resets (the `< 1.0f` test below is false for NaN, like the console's).
// ----------------------------------------------------------------------------
static const f32 KF_PERSISTENT_DAMAGE_INCREMENT = 0.3f;   // flt_8201496C
static const f32 KF_PERSISTENT_DAMAGE_WRECKED   = 1.0f;   // flt_82001C98

bool RaceCar::IncreasePersistentDamage()
{
    mfPersistentDamage += KF_PERSISTENT_DAMAGE_INCREMENT;

    if (mfPersistentDamage < KF_PERSISTENT_DAMAGE_WRECKED)
    {
        return false;
    }

    mfPersistentDamage = 0.0f;
    return true;
}

// ----------------------------------------------------------------------------
// ToBeRenderedDamaged @ 0x822B3D70. Whether this car should render with accumulated damage:
// it has persistent damage, or it is the player car, or it is a network car.
// ----------------------------------------------------------------------------
bool RaceCar::ToBeRenderedDamaged() const
{
    if (mfPersistentDamage > 0.0f)
    {
        return true;
    }

    if (IsPlayerDriven())
    {
        return true;
    }

    if (IsNetworkDriven())
    {
        return true;
    }

    return false;
}

// ============================================================================
// X360 0x822BED20 -- FillInOutputInterface. The per-GLOBAL-car publish: gather this
// car's snapshot and hand it to RCEntityGlobalRaceCarOutputInterface::SetRaceCarData.
// Called from RaceCarEntityModule::UpdateOutputInterfaces step 5 (the 0..34 loop),
// which supplies the speed (active car mph * KF_MPH_TO_MPS when attached, else 0)
// and the AI section (active muCurrAISection when attached, else 0x7FFF).
//
// The console's four muType range asserts (:577/:590/:603 x2) come from its inlined
// type-flag reads; reproduced once up front (the PC getters carry no asserts of
// their own for the flag tests). GetPosition/GetDirection carry their own :  pair.
// [hud H3b tracking slice 2026-08-25 -- this body retires the UpdateOutputInterfaces
// step-5 FLAG; its consumer is the satnav 199 producer in GameBridgeWorldToGui.cpp.]
// ============================================================================
void RaceCar::FillInOutputInterface(
        RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalCarInterface,
        f32 lfSpeed,
        u16 lu16AISection)
{
    // DWARF BrnRaceCar.cpp:460 names the one local; the four type predicates' own asserts
    // (h:603 / h:590 / h:603 / h:577 in ARTIST) come from the inlined accessors.
    s8 liRivalIndex = KI_INVALID_RIVAL;
    if (IsAIDriven())
    {
        liRivalIndex = GetRivalIndex();
    }

    lpGlobalCarInterface->SetRaceCarData(
        GetPosition(),
        GetDirection(),
        mWorldRegion,
        GetRivalId(),
        GetModelId(),
        lfSpeed,
        lu16AISection,
        GetGlobalRaceCarIndex(),
        liRivalIndex,
        GetActiveRaceCarIndex(),
        IsPlayerDriven(),
        IsAIDriven(),
        IsNetworkDriven(),
        IsInCurrentGameMode(),
        IsDispersing(),
        HasActiveRaceCar());
}

// ============================================================================
// THE ROAD-RAGE RANGE PREDICATES (rival range-loop wave, lane W1, 2026-09-05)
//
//   RaceCar::AreCarsHeadOn      X360 0x822BEBE8   (BrnRaceCar.h:176, private)
//   RaceCar::ShouldBeInRange    X360 0x822D3B00   (BrnRaceCar.h:162)
//   RaceCar::ShouldBeOutOfRange X360 0x822D3C48   (BrnRaceCar.h:163)
//
// The two Should* predicates are the whole in/out hysteresis of
// RaceCarEntityModule::UpdateInAndOutOfRangeCars @0x822FF8F8 (its only caller): a rival goes
// OUT at the ShouldBeOutOfRange radius and can only come back at the strictly smaller
// ShouldBeInRange radius, so a car sitting on the boundary does not oscillate.
//
// AreCarsHeadOn was DECLARATION-ONLY in this tree (no body anywhere), so both predicates
// would have been an LNK2019 without it; it is bodied here, in its declaring TU.
//
// SIGNATURE FROM THE ASM, NOT THE PSEUDOCODE. Hex-Rays renders all three as `int (int, int)`
// and hides the sret convention: `RaceCar::GetPosition()` returns a Vector3 BY VALUE, so the
// console passes the destination buffer in r3 and the RECEIVER in r4
// (`addi r3, r1, var_50 ; bl GetPosition` with r4 still holding the *other* car). That is why
// the first GetPosition in each body is the OTHER car's, not this one's.
//
// ONE CONSOLE COMPUTATION IN ShouldBeInRange IS DEAD, AND IT IS REPRODUCED AS SUCH.
// 0x822D3B90..0x822D3BB0 calls GetDirection on the player car, dot-products it against the
// separation and extracts the vcmpgefp. bit into r11 -- and then 0x822D3BB8 `cmplwi cr6, r11, 0`
// is immediately overwritten by 0x822D3BC4 `fcmpu cr6, f13, f0`, so the bit never reaches a
// branch. The sibling ShouldBeOutOfRange @0x822D3D04 DOES branch on the same bit, to two
// DIFFERENT thresholds (40000 in front / 52900 behind). The compiler merged
// ShouldBeInRange's two arms because BOTH of its thresholds are the SAME pooled literal
// flt_8201C214 == 32400.0f -- i.e. the source has the same `in front ? A : B` shape with
// A == B. Reproduced here as that branch with the same constant on both sides rather than
// dropped, because GetDirection is a real call carrying real asserts.
//
// EVERY CONSTANT READ OUT OF THE DECRYPTED ARTIST IMAGE AT ITS `lfs` SYMBOL:
//   flt_82001CC0 = 0.0        flt_8201495C = 700.0     flt_8201C210 = 350.0
//   flt_8201C214 = 32400.0    flt_82014968 = 750.0     flt_8201C218 = 375.0
//   flt_8201C21C = 52900.0    flt_8201C220 = 40000.0
// The three squared values are exactly 180^2 / 200^2 / 230^2, and 700/750/350/375 are the
// UNsquared head-on radii the console squares at run time (`fmuls f0, f31, f31`).
// ============================================================================

// The DWARF radii (BrnRaceCar.h:293..:300). The game-mode arms compare against the squares the
// compiler folds (180^2 both sides of the player in ShouldBeInRange, 200^2 ahead / 230^2 behind in
// ShouldBeOutOfRange); the free-roam radius is squared at run time (`fmuls f0, f31, f31`) after the
// not-head-on halving (700 -> 350, 750 -> 375): ARTIST loads the full radius into f31 before the
// AreCarsHeadOn call (0x822D3BE8 / 0x822D3D50) and overwrites it with the half only when the call
// returns false.
const f32 RaceCar::KF_IN_RANGE_DISTANCE_RACE_AHEAD      = 180.0f;
const f32 RaceCar::KF_IN_RANGE_DISTANCE_RACE_BEHIND     = 180.0f;
const f32 RaceCar::KF_IN_RANGE_DISTANCE_FREE_ROAM       = 700.0f;
const f32 RaceCar::KF_OUT_OF_RANGE_DISTANCE_RACE_AHEAD  = 200.0f;
const f32 RaceCar::KF_OUT_OF_RANGE_DISTANCE_RACE_BEHIND = 230.0f;
const f32 RaceCar::KF_OUT_OF_RANGE_DISTANCE_FREE_ROAM   = 750.0f;

// ----------------------------------------------------------------------------
// AreCarsHeadOn @ 0x822BEBE8. True when car 1 is AHEAD of car 0 along car 0's own heading
// AND the two headings oppose. Both tests are strict (`vcmpgtfp.`), both against 0.0f
// (flt_82001CC0, splatted out of a zeroed stack Vector3), and the first failure returns
// false without ever fetching car 1's direction.
//   0x822BEC64  vsubfp128 v13, v126, v127     lPosition1 - lPosition0
//   0x822BEC78  vmsum3fp128 v13, v13, v12     dotted with GetDirection(car0)
//   0x822BEC7C  vcmpgtfp. v13 > 0
//   0x822BECCC  vmsum3fp128 v13, v13, v127    GetDirection(car1) . GetDirection(car0)
//   0x822BECDC  vcmpgtfp. 0 > v13
// ----------------------------------------------------------------------------
bool RaceCar::AreCarsHeadOn(const RaceCar* lpRaceCar0, const RaceCar* lpRaceCar1) const
{
    const Vector3 lPosition0  = lpRaceCar0->GetPosition();
    const Vector3 lPosition1  = lpRaceCar1->GetPosition();
    const Vector3 lDirection0 = lpRaceCar0->GetDirection();

    if (rw::math::vpu::Dot(lPosition1 - lPosition0, lDirection0) <= 0.0f)
    {
        return false;   // car 1 is not ahead of car 0
    }

    const Vector3 lDirection1 = lpRaceCar1->GetDirection();

    return rw::math::vpu::Dot(lDirection1, lDirection0) < 0.0f;
}

// ----------------------------------------------------------------------------
// ShouldBeInRange @ 0x822D3B00. Whether this out-of-range rival is close enough to the player
// car to be brought back into simulation.
//   0x822D3B48  lbz r11, 0xA6(r31)   -- mbIsInGameMode picks the arm
//   in a game mode : distance^2 < 32400 (180 m), whichever side of the player the car is on
//   free burn      : distance^2 < (head-on ? 700 : 350)^2
// ----------------------------------------------------------------------------
bool RaceCar::ShouldBeInRange(const RaceCar* lpPlayerRaceCar) const
{
    // DWARF BrnRaceCar.cpp:365..:381 locals.
    const Vector3 lDisplacement = GetPosition() - lpPlayerRaceCar->GetPosition();
    const f32 lfDistanceSquared = rw::math::vpu::MagnitudeSquared(lDisplacement);

    if (mbIsInGameMode)
    {
        // 0x822D3B90..0x822D3BB0: computed, and both arms compare against the same folded 180^2.
        const bool lbIsAheadOfPlayer = rw::math::vpu::Dot(lpPlayerRaceCar->GetDirection(), lDisplacement) >= 0.0f;
        if (lbIsAheadOfPlayer)
        {
            return lfDistanceSquared < KF_IN_RANGE_DISTANCE_RACE_AHEAD * KF_IN_RANGE_DISTANCE_RACE_AHEAD;
        }
        return lfDistanceSquared < KF_IN_RANGE_DISTANCE_RACE_BEHIND * KF_IN_RANGE_DISTANCE_RACE_BEHIND;
    }

    f32 lfInRangeDistanceFreeRoam = KF_IN_RANGE_DISTANCE_FREE_ROAM;
    if (!AreCarsHeadOn(this, lpPlayerRaceCar))
    {
        lfInRangeDistanceFreeRoam *= 0.5f;
    }
    return lfDistanceSquared < lfInRangeDistanceFreeRoam * lfInRangeDistanceFreeRoam;
}

// ----------------------------------------------------------------------------
// ShouldBeOutOfRange @ 0x822D3C48. Whether this in-range rival has drifted far enough from the
// player car to be dropped out of simulation. Same two arms, but the in-game-mode arm DOES
// branch on which side of the player the car is: a car AHEAD survives to 200 m, a car BEHIND
// to 230 m (the player is driving forwards, so the car behind falls away faster).
//   0x822D3CF0  vcmpgefp. dot(playerDir, separation) >= 0
//   0x822D3D08  in front -> 40000    0x822D3D24  behind -> 52900
// ----------------------------------------------------------------------------
bool RaceCar::ShouldBeOutOfRange(const RaceCar* lpPlayerRaceCar) const
{
    // DWARF BrnRaceCar.cpp:403..:420 locals.
    const Vector3 lDisplacement = GetPosition() - lpPlayerRaceCar->GetPosition();
    const f32 lfDistanceSquared = rw::math::vpu::MagnitudeSquared(lDisplacement);

    if (mbIsInGameMode)
    {
        const bool lbIsAheadOfPlayer = rw::math::vpu::Dot(lpPlayerRaceCar->GetDirection(), lDisplacement) >= 0.0f;
        if (lbIsAheadOfPlayer)
        {
            return lfDistanceSquared > KF_OUT_OF_RANGE_DISTANCE_RACE_AHEAD * KF_OUT_OF_RANGE_DISTANCE_RACE_AHEAD;
        }
        return lfDistanceSquared > KF_OUT_OF_RANGE_DISTANCE_RACE_BEHIND * KF_OUT_OF_RANGE_DISTANCE_RACE_BEHIND;
    }

    f32 lfOutOfRangeDistanceFreeRoam = KF_OUT_OF_RANGE_DISTANCE_FREE_ROAM;
    if (!AreCarsHeadOn(this, lpPlayerRaceCar))
    {
        lfOutOfRangeDistanceFreeRoam *= 0.5f;
    }
    return lfDistanceSquared > lfOutOfRangeDistanceFreeRoam * lfOutOfRangeDistanceFreeRoam;
}

}

#undef CGS_ARTIST_FILE
