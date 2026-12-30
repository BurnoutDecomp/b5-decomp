// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoringOnline.cpp
// ============================================================================
// Bodies for the ONLINE stunt-mode sub-scorer (BrnGameState::StuntModeScoringOnline). Reconstructed
// store-for-store from the X360 pseudocode + asm of the 17 functions (see BrnStuntModeScoringOnline.h
// for the layout + offset map). Members are reached BY NAME; the online lifecycle overrides chain into
// the StuntModeScoring base with the same `this` (single inheritance, no offset adjust).
//
// The RaceCarState reads the proximity math makes (+0x220 mTransform.Pos(), +0x330 mLinearVelocity, +0x404
// mfTimeInAir, +0x44A mbCrashing) are the members of the RaceCarState the interface hands back (DWARF
// BrnVehicleEvents.h:144; BrnRaceCarEntityModuleOutputInterface.h).
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnStuntModeScoringOnline.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoringOnline.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // GameStateModuleIO::StuntScoreInfo (Update's third parameter)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "SDKs/XboxMath/XMVectorCos.h"   // XMVectorCos @0x821F06B0: the dynamic initialiser of KF_CARS_AROUND_PLAYER_MIN_COS_ANGLE

namespace BrnGameState
{
// The per-car physics snapshot the interface hands back (the leap/proximity math reads its internals).
typedef BrnPhysics::Vehicle::RaceCarState RaceCarState;

namespace
{
    // ARTIST's .rdata run 0x8202112C..0x82021140 holds this file's six constants in this order. PROVISIONAL NAMES: the
    // class is X360-only (no DWARF, no PS3 symbol), so only the values, their order and their readers are proven. The
    // compiler keeps one address per value: both awards read 0x8202112C, 100.0f the pool's 0x820049E0 and 102400.0f
    // 0x82020F50 (BrnScoringSystemDebugComponent.cpp's word).
    const f32 KF_TAKEDOWN_STUNT_SCORE           = 3000.0f;     // 0x8202112C (DealWithTakedown)
    const f32 KF_CAR_LEAP_STUNT_SCORE           = 3000.0f;     // 0x82021130 (UpdateCarLeapStunts)
    const f32 KF_CAR_LEAP_MAX_PLANAR_DISTANCE_SQUARED = 100.0f;  // 0x82021134 (UpdateCarLeapStunts)
    const f32 KF_CAR_LEAP_MIN_CLEARANCE         = 0.25f;       // 0x82021138 (UpdateCarLeapStunts)
    const f32 KF_CARS_AROUND_PLAYER_RADIUS_SQUARED = 102400.0f;  // 0x8202113C (UpdateCarsAroundPlayerAtTakeoff)
    const f32 KF_BANKED_MULTIPLIER_WEIGHT       = 1.0f;        // 0x82021140 (BankMultiplier; the load reads the pool's 0x82001C98)
    // KF_ZERO: the pooled literal 0.0f at its uses (ARTIST __real 0x82001CC0)

    // Stunt-type ids the online scorer awards directly (indices into the base's per-type machinery).
    // KE_STUNT_TYPE_TAKEDOWN: the literal static_cast<EStuntType>(15) at its uses (no DWARF name)
    // KE_STUNT_TYPE_CAR_LEAP: the literal static_cast<EStuntType>(16) at its uses (no DWARF name)

    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82FADAE4 (.bss, reads 0.0 in the image). Searched: the
    // DWARF dump (no StuntModeScoringOnline, CarsAround or takeoff identifier; the FIGS build predates the class),
    // the PS3 DecFIGS export names and the recovered PS3 symbol tables (no match). A dynamic initialiser (0x82C4CC88)
    // loads the 0.785f literal at 0x820298E4 (image word 0x3F48F5C3), calls XMVectorCos 0x821F06B0 on the broadcast
    // value and stores lane X at 0x82FADAE4; UpdateCarsAroundPlayerAtTakeoff reloads it from memory (0x8232E078). So
    // the value is XMVectorCos(0.785f), read from the image, not a tuned number. It is the smallest cosine of the
    // angle between the local player's velocity and the direction to another car for that car to count as ahead of
    // the jump. The other constants of the function are literals read from the image: 0.0f at 0x82001CC0 (the
    // airborne test, KF_ZERO) and 102400.0f at 0x82020F50 (the 320 m radius squared).
    const f32 KF_CARS_AROUND_PLAYER_MIN_COS_ANGLE = XboxMath::XMVectorCos(0.785f);
}

// ----------------------------------------------------------------------------
// Construct (X360 0x8232D060, vtable 0x820CF9EC slot 0)
// ----------------------------------------------------------------------------
// [FX-GS 2026-09-23, crash-parity G10-D8] re-read store for store; the member is now the real
// ss+0x2620 object and ScoringSystem::Construct calls this, so the body had to be the console's:
//     bl   StuntModeScoring::Construct          r4 untouched -> the caller's achievement manager
//     stw  0, 0x24F0 / 0x2470                   maMultiplierData / maChainableMultiplierInfo counts
//     std  0, 0x23E0 ; stw {6,5,4,3,2,1,0}, 0x23C0..0x23D8 ; stw 7, 0x23DC
//                                               mStoredLeapingDataPool.Clear() (bits, free queue, count)
//     std  0, 0x22D0                            mCarsAroundPlayerAtTakeoff = 0
//     stb  0, 0x2514/0x2515/0x2516 ; stw 0, 0x2510
// The previous body passed NULL for the manager, seeded +0x22D0 with 0x600000000 (the console
// stores 0), left the pool to an empty loop, and wrote maPendingMultiplier[0] (no +0x24F8 store).
void StuntModeScoringOnline::Construct(AchievementManager* lpAchievementManager)
{
    StuntModeScoring::Construct(lpAchievementManager);

    maMultiplierData.Clear();              // stw 0, 0x24F0
    maChainableMultiplierInfo.Clear();     // stw 0, 0x2470
    // Two-phase pool bring-up: ARTIST stores the occupancy word twice, std 0 0x23E0 off `this`
    // (0x8232D0A0, the pool's Construct) and again off the pool (0x8232D0A8, inside Clear).
    mStoredLeapingDataPool.Construct();
    mStoredLeapingDataPool.Clear();        // +0x23E0 bits 0, free queue 6..0, count 7
    mCarsAroundPlayerAtTakeoff.UnSetAll(); // std 0, 0x22D0

    mbPendingMultiplierValid    = false;   // stb 0, 0x2514
    mbStuntModeEndedCached      = false;   // stb 0, 0x2515
    mbCarsAroundPlayerCaptured  = false;   // stb 0, 0x2516
    miOnlineDisplayScore        = 0;       // stw 0, 0x2510
}

// ----------------------------------------------------------------------------
// Destruct (X360 0x8232D0F8, vtable slot 3)
// ----------------------------------------------------------------------------
// The same resets without the base call: 0x2510 = 0, the three bools, the two array counts,
// std 0 0x22D0, and the pool's Clear image (std 0 0x23E0, queue 6..0, count 7).
void StuntModeScoringOnline::Destruct()
{
    // ARTIST store order (0x8232D114..0x8232D128): +0x2510, +0x2516, +0x2514, +0x2515.
    miOnlineDisplayScore       = 0;
    mbCarsAroundPlayerCaptured = false;
    mbPendingMultiplierValid   = false;
    mbStuntModeEndedCached     = false;
    maMultiplierData.Clear();
    maChainableMultiplierInfo.Clear();
    mCarsAroundPlayerAtTakeoff.UnSetAll(); // std 0, 0x22D0 (was seeded 0x600000000)
    mStoredLeapingDataPool.Clear();
}

// ----------------------------------------------------------------------------
// Prepare (X360 0x82338B50)
// ----------------------------------------------------------------------------
bool StuntModeScoringOnline::Prepare()
{
    // X360 0x82338B50 (vtable slot 1): the pool's Clear image -- std 0 @0x23E0, the descending
    // free queue 6..0 @0x23C0.. and 7 @0x23DC -- then stb 0 @0x2515. No base call. (The +0x23E0 store
    // is the pool's occupancy word, not mCarsAroundPlayerAtTakeoff @+0x22D0 as this body read it.)
    // The assert on Prepare's result is always true and leaves no code, but it keeps the pool's fill a loop (0x82338B68). ITS TEXT IS OURS: the
    // checked expression, as in ARTIST's "mResultsQueue.Prepare()" (0x82007FE4). Allowed by the maintainer for ObjectPool::Prepare alone.
    CGS_ASSERT(mStoredLeapingDataPool.Prepare(), "mStoredLeapingDataPool.Prepare()");
    mbStuntModeEndedCached = false;        // *(a1 + 0x2515) = 0
    return true;
}

// ----------------------------------------------------------------------------
// Relase (X360 0x82321878, the original spelling; a new virtual, vtable 0x820CF9EC slot 11)
// ----------------------------------------------------------------------------
bool StuntModeScoringOnline::Relase()
{
    mbStuntModeEndedCached = false;        // *(a1 + 0x2515) = 0
    return true;
}

// ----------------------------------------------------------------------------
// ClearData (X360 0x82321968)
// ----------------------------------------------------------------------------
void StuntModeScoringOnline::ClearData()
{
    StuntModeScoring::ClearData();

    // Refresh the cached online display score = (s32)mfComboScore * miComboMultiplier + miCurrentScore,
    // then clear the cached "ended" flag.
    miOnlineDisplayScore = ComputeOnlineDisplayScore();
    mbStuntModeEndedCached = false;        // *(result + 0x2515) = 0
}

// ----------------------------------------------------------------------------
// HasStuntModeEnded (X360 0x82313680) -- vtable override of base slot +0x14
// ----------------------------------------------------------------------------
bool StuntModeScoringOnline::HasStuntModeEnded(bool lbTimeUp)
{
    // Compute once, then sticky: cache the base result the first time it is asked.
    if (!mbStuntModeEndedCached)
    {
        mbStuntModeEndedCached = StuntModeScoring::HasStuntModeEnded(lbTimeUp);
    }
    return mbStuntModeEndedCached;
}

// ----------------------------------------------------------------------------
// BeginCombo (X360 0x82321908)
// ----------------------------------------------------------------------------
void StuntModeScoringOnline::BeginCombo()
{
    maMultiplierData.Clear();              // *(a1 + 9456) = 0
    StuntModeScoring::BeginCombo();
    // Refresh the cached display score.
    miOnlineDisplayScore = ComputeOnlineDisplayScore();
}

// ----------------------------------------------------------------------------
// EndCombo (X360 0x8232DD28)
// ----------------------------------------------------------------------------
void StuntModeScoringOnline::EndCombo()
{
    // Walk the live banked multipliers; fold each one's multiplier into the combo multiplier through the
    // virtual CalculateMultiplier (vtable +0x28 == online override), 0x8232DD84..0x8232DDB4: the length is
    // re-read (and its -1 assert re-fired) at the top of every pass, so the bound is the GetLength() call.
    s32 liTotal = 0;
    for (u32 lu = 0; lu < maMultiplierData.GetLength(); ++lu)
    {
        MultiplierOutInfo lOutInfo;                     // stack out record (ARTIST 0x58(r1))
        liTotal += CalculateMultiplier(&maMultiplierData[lu].mStuntInfo, &lOutInfo);
    }

    // Fold the chained-multiplier total into the combo multiplier (X360 *(a1+0x24) += total) so the
    // base EndCombo (which banks miCurrentScore += miComboMultiplier * comboScore) credits it.
    SetComboMultiplierInternal(GetComboMultiplierInternal() + liTotal);

    maMultiplierData.Clear();              // *(a1 + 9456) = 0
    StuntModeScoring::EndCombo();
    miOnlineDisplayScore = ComputeOnlineDisplayScore();
}

// ----------------------------------------------------------------------------
// DealWithTakedown (X360 0x82321890)
// ----------------------------------------------------------------------------
void StuntModeScoringOnline::DealWithTakedown()
{
    // Only while the online stunt mode is active: `lbz r11, 0x28(r31) ; beq` @0x823218A4 reads
    // mbStuntModeActive (+0x28, set by Activate's `stb 1,0x28`), not mbStuntInProgress (+0x29).
    // [FX-GS 2026-09-23, crash-parity G10-D8] the gate read +0x29 before.
    if (IsStuntModeActiveInternal())
    {
        if (RegisterStunt())
        {
            UpdateScore(KF_TAKEDOWN_STUNT_SCORE, static_cast<EStuntType>(15), false);
            UpdateStuntRating(static_cast<EStuntType>(15), 0.0f, 0.0f, 0.0f);
        }
    }
}

// ----------------------------------------------------------------------------
// CalculateMultiplier (X360 0x82313620) -- vtable override of base slot +0x28
// ----------------------------------------------------------------------------
s32 StuntModeScoringOnline::CalculateMultiplier(const StuntInfo* lpStuntInfo,
                                                MultiplierOutInfo* lpMultiplierOutInfo)
{
    // Base multiplier first.
    s32 liMultiplier = StuntModeScoring::CalculateMultiplier(lpStuntInfo, lpMultiplierOutInfo);

    // Online car-leap bonus: when the recorded stunt-types word (lpStuntInfo +4 == muAwesomeStuntTypes)
    // carries the 0x8000 car-leap bit, add 2 and set the out record's +0x09 byte to 3 (0x82313650..58).
    if ((lpStuntInfo->muAwesomeStuntTypes & 0x8000u) == 0x8000u)
    {
        liMultiplier += 2;
        lpMultiplierOutInfo->mu8CarLeapAwesome = 3;
    }

    // Carry the recorded car-leap count (lpStuntInfo +0x16) into the out record's +0x04 halfword and
    // add it to the multiplier (0x8231365C..64).
    const u16 luCarLeaps = lpStuntInfo->mu16X360Tail16;     // lhz 0x16
    lpMultiplierOutInfo->muCarLeaps = luCarLeaps;           // sth 4(a3)
    return luCarLeaps + liMultiplier;
}

// ----------------------------------------------------------------------------
// BankMultiplier (X360 0x8232DE08)
// ----------------------------------------------------------------------------
void StuntModeScoringOnline::BankMultiplier(StuntInfo* lpRecentStunt)
{
    CGS_ASSERT_AT(lpRecentStunt, "lpRecentStunt", CGS_ARTIST_FILE, 628);

    // The recorded stunt's multiplier word (+0x0C) is cleared first (0x8232DE50).
    lpRecentStunt->miStuntMultiplier = 0;

    // Reserve the next free banked-multiplier slot (X360 BrnGameState::S == Array<>::AddNew).
    MultiplierData* lpSlot = maMultiplierData.AddNew();
    CGS_ASSERT_AT(lpSlot != NULL, "lpMultiplierData", CGS_ARTIST_FILE, 633);

    lpSlot->mfWeight = KF_BANKED_MULTIPLIER_WEIGHT;                                // *v6 = 1.0  (flt_82001C98)
    lpSlot->mStuntInfo = *lpRecentStunt;                    // 6-word copy into +0x04 (0x8232DE98..AC)
    lpSlot->mCarsAroundPlayerAtTakeoff = mCarsAroundPlayerAtTakeoff;  // std 0x22D0 -> slot +0x20
    mCarsAroundPlayerAtTakeoff.UnSetAll();                 // std 0 -> 0x22D0 (consume the snapshot)
}

// ----------------------------------------------------------------------------
// WasStuntRecentlyPerformed (X360 0x82313580)
// ----------------------------------------------------------------------------
bool StuntModeScoringOnline::WasStuntRecentlyPerformed(StuntInfo* lpStuntInfo)
{
    // First, drain the base's recent-stunt latch (base flag @+0x64, body @+0x68).
    if (StuntModeScoring::WasStuntRecentlyPerformed(lpStuntInfo))
    {
        return true;
    }

    // Otherwise, surface a banked online multiplier when one is queued for the game.
    if (mbPendingMultiplierValid)                          // *(a1 + 0x2514)
    {
        *lpStuntInfo = mPendingStunt;                      // copy +0x24F8 6-word record (0x823135F0..00)
        mbPendingMultiplierValid = false;                  // *(a1 + 0x2514) = 0
        return true;
    }
    return false;
}

// ----------------------------------------------------------------------------
// _ChainableMultipliersSort (X360 0x823136B8) -- qsort comparator
// ----------------------------------------------------------------------------
int StuntModeScoringOnline::_ChainableMultipliersSort(const void* lpData1, const void* lpData2)
{
    CGS_ASSERT_AT(lpData1,
        "lpData1", CGS_ARTIST_FILE, 789 /* ARTIST 0x823136E4 */);
    CGS_ASSERT_AT(lpData2,
        "lpData2", CGS_ARTIST_FILE, 790 /* ARTIST 0x82313708 */);
    CGS_ASSERT_AT(lpData1 != NULL,
        "lpChainableInfo1", CGS_ARTIST_FILE, 794 /* ARTIST 0x8231372C */);
    CGS_ASSERT_AT(lpData2 != NULL,
        "lpChainableInfo2", CGS_ARTIST_FILE, 795 /* ARTIST 0x82313750 */);

    const GameStateModuleIO::ChainableMultiplierInfo* lp1 =
        static_cast<const GameStateModuleIO::ChainableMultiplierInfo*>(lpData1);
    const GameStateModuleIO::ChainableMultiplierInfo* lp2 =
        static_cast<const GameStateModuleIO::ChainableMultiplierInfo*>(lpData2);

    // X360 compares the +0x0C word of each row; higher sorts first (returns -1 when
    // lp1 > lp2, +1 when lp1 < lp2, else 0).
    const s32 li1 = lp1->miMultiplier;
    const s32 li2 = lp2->miMultiplier;
    if (li1 > li2)
    {
        return -1;
    }
    return (li1 < li2) ? 1 : 0;
}

// ----------------------------------------------------------------------------
// CalculateChainedMultipliers (X360 0x8232D168)
// ----------------------------------------------------------------------------
// No DWARF declares this class (the FIGS build carries no StuntModeScoringOnline); the body is read from the
// asm. The per-category counters are a 18-byte array cleared by XMemSet (0x8232D194); an empty row set returns
// 0 without touching the output. Otherwise the rows are sorted (QSort, 0x8232D1F0) and walked: a row whose car
// is in the takeoff snapshot ANDs its stunt-type mask into the running mask (a zero mask ends the walk) and
// counts every surviving category bit; the u16 total of the counters is returned and, with six of the
// counters, stored into the StuntScoreInfo's first seven bytes (0x8232D494..0x8232D4CC). The row's car index
// and mask are read through two separate element accesses (two GetItem calls, 0x8232D288 / 0x8232D3D4).
u16 StuntModeScoringOnline::CalculateChainedMultipliers(u32 luAwesomeStuntTypes,
                                                        const CgsContainers::BitArray<8>* lpCarsAroundPlayer,
                                                        GameStateModuleIO::StuntScoreInfo* lpStuntScoreInfo)
{
    u8 lauChainedCounts[18];
    XMemSet(lauChainedCounts, 0, sizeof(lauChainedCounts));

    if (maChainableMultiplierInfo.GetLength() > 0)
    {
        maChainableMultiplierInfo.QSort(&StuntModeScoringOnline::_ChainableMultipliersSort);

        u32 luRunningStuntTypes = luAwesomeStuntTypes;
        for (u32 luIndex = 0; luIndex < maChainableMultiplierInfo.GetLength(); ++luIndex)
        {
            if (lpCarsAroundPlayer->IsBitSet(static_cast<u32>(maChainableMultiplierInfo.GetItem(luIndex).miRaceCarIndex)))
            {
                luRunningStuntTypes &= maChainableMultiplierInfo.GetItem(luIndex).mMultiplierInfo.muMultiplierStuntTypes;
                if (luRunningStuntTypes == 0)
                {
                    break;
                }
                for (EStuntType leStuntType = E_STUNT_TYPE_SPIN; static_cast<s32>(leStuntType) < 18; leStuntType++)
                {
                    if (((1 << leStuntType) & luRunningStuntTypes) != 0)
                    {
                        ++lauChainedCounts[leStuntType];
                    }
                }
            }
        }

        u16 luTotal = 0;
        for (EStuntType leStuntType = E_STUNT_TYPE_SPIN; static_cast<s32>(leStuntType) < 18; leStuntType++)
        {
            luTotal = static_cast<u16>(lauChainedCounts[leStuntType] + luTotal);
        }

        lpStuntScoreInfo->mChainedInfo.mu8ChainedAirCount = lauChainedCounts[E_STUNT_TYPE_AIR];
        lpStuntScoreInfo->mChainedInfo.mu8ChainedSpinCount = lauChainedCounts[E_STUNT_TYPE_SPIN];
        lpStuntScoreInfo->mChainedInfo.mu8ChainedBarrelRollCount = lauChainedCounts[E_STUNT_TYPE_BARREL_ROLL];
        lpStuntScoreInfo->mChainedInfo.mu8ChainedSuperJumpCount = lauChainedCounts[E_STUNT_TYPE_SUPER_JUMP];
        lpStuntScoreInfo->mChainedInfo.mu8ChainedBillboardCount = lauChainedCounts[E_STUNT_TYPE_BILLBOARD];
        lpStuntScoreInfo->mChainedInfo.mu8ChainedCarLeapCount = lauChainedCounts[E_STUNT_TYPE_ERROR_CRASHED];   // 16: the online car leap
        lpStuntScoreInfo->mChainedInfo.mu8ChainedTotal = static_cast<u8>(luTotal);
        return luTotal;
    }
    return 0;
}

// ----------------------------------------------------------------------------
// UpdateCarLeapStunts (X360 0x8232D4E0)
// ----------------------------------------------------------------------------
// No DWARF (see above); the body is read from the asm and its asserts name the parameter lpActiveRaceCarInterface
// and the locals lpRaceCarState / liAllocatedIndex. Three passes over a per-call pool of CarLeapingData (an
// ObjectPool<CarLeapingData,7,int> constructed on the stack, 0x8232D548..0x8232D578: Construct then Clear):
//  1. every NETWORK car (IsRaceCarNetwork, header-inline: the asserts of BrnRaceCarEntityModuleOutputInterface.h:898/899
//     sit in this function) that is not crashing and is at least 0.25 (0x82021138) clear above... of
//     the local player's car box (the player's Y minus the car's Y minus both half extents, RaceCarState +0x350) and within
//     100.0 squared on the ground plane (0x820049E0) gets a CarLeapingData row: its index and its position relative to
//     the local player;
//  2. every row is matched with the persisted StoredLeapingData of the same car: when the horizontal dot product of the
//     stored and current relative positions is negative the player has crossed over that car (the leap completed): the
//     stunt is registered and scored (UpdateScore 3000.0f, category 16, then UpdateStuntRating) and the recent
//     stunt's car-leap count (StuntInfo +0x16) goes up; otherwise the stored record is kept. A row with no stored record
//     is stored. Each kept or stored record is marked in a local BitArray<7>;
//  3. every stored record that was not marked is freed (the car stopped being leapt).
// The value returned is the constant 0 (`li r3,0`, 0x8232DD14).
s32 StuntModeScoringOnline::UpdateCarLeapStunts(const ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                                f32 lfDelta)
{
    CGS_ASSERT_AT(lpActiveRaceCarInterface, "lpActiveRaceCarInterface", CGS_ARTIST_FILE, 371);

    const RaceCarState* lpLocalPlayersCarState = lpActiveRaceCarInterface->GetPlayerRaceCarState();

    typedef CgsContainers::ObjectPool<CarLeapingData, KI_LEAPING_POOL_CAPACITY, s32> CarLeapingDataPool;
    CarLeapingDataPool laCarLeapingData((CarLeapingDataPool::ModeOwnerNoInitTag()));
    laCarLeapingData.Construct();
    laCarLeapingData.Clear();

    for (EActiveRaceCarIndex leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
    {
        if (lpActiveRaceCarInterface->IsRaceCarNetwork(leRaceCarIndex))
        {
            CGS_ASSERT_AT(lpActiveRaceCarInterface, "lpActiveRaceCarInterface", CGS_ARTIST_FILE, 385);
            const RaceCarState* lpRaceCarState = lpActiveRaceCarInterface->GetRaceCarState(leRaceCarIndex);
            CGS_ASSERT_AT(lpRaceCarState, "lpRaceCarState", CGS_ARTIST_FILE, 387);

            if (!lpRaceCarState->mbCrashing)
            {
                const f32 lfHeightAboveOtherCar = lpLocalPlayersCarState->mTransform.Pos().Y() - lpRaceCarState->mTransform.Pos().Y()
                                                - lpLocalPlayersCarState->mHalfExtent.Y() - lpRaceCarState->mHalfExtent.Y();
                if (lfHeightAboveOtherCar >= KF_CAR_LEAP_MIN_CLEARANCE)
                {
                    const Vector3 lRelativePosition =
                        lpRaceCarState->mTransform.Pos() - lpLocalPlayersCarState->mTransform.Pos();
                    if ((lRelativePosition.GetX() * lRelativePosition.GetX() +
                         lRelativePosition.GetZ() * lRelativePosition.GetZ()).GetFloat() <= KF_CAR_LEAP_MAX_PLANAR_DISTANCE_SQUARED)
                    {
                        const s32 liAllocatedIndex = laCarLeapingData.AllocateObject();
                        CGS_ASSERT_AT(liAllocatedIndex >= 0, "liAllocatedIndex >= 0", CGS_ARTIST_FILE, 416);
                        if (liAllocatedIndex >= 0)
                        {
                            laCarLeapingData[liAllocatedIndex].miRaceCarIndex = leRaceCarIndex;
                            laCarLeapingData[liAllocatedIndex].mRelativePosition = lRelativePosition;
                        }
                    }
                }
            }
        }
    }

    CgsContainers::BitArray<KI_LEAPING_POOL_CAPACITY> lStoredLeapingDataKept;
    lStoredLeapingDataKept.UnSetAll();

    for (s32 liCarLeapingIndex = 0; liCarLeapingIndex < KI_LEAPING_POOL_CAPACITY; liCarLeapingIndex++)
    {
        if (laCarLeapingData.IsObjectAllocated(liCarLeapingIndex))
        {
            const CarLeapingData& lrCarLeapingData = laCarLeapingData[liCarLeapingIndex];

            s32 liStoredIndex = 0;
            for (; liStoredIndex < KI_LEAPING_POOL_CAPACITY; liStoredIndex++)
            {
                if (mStoredLeapingDataPool.IsObjectAllocated(liStoredIndex))
                {
                    const StoredLeapingData& lrStoredLeapingData = mStoredLeapingDataPool[liStoredIndex];
                    if (lrStoredLeapingData.miRaceCarIndex == lrCarLeapingData.miRaceCarIndex)
                    {
                        const Vector3 lStoredRelativePosition = lrStoredLeapingData.mRelativePosition;
                        if ((lStoredRelativePosition.GetX() * lrCarLeapingData.mRelativePosition.GetX() +
                             lStoredRelativePosition.GetZ() * lrCarLeapingData.mRelativePosition.GetZ())
                                .GetFloat() < 0.0f)
                        {
                            if (RegisterStunt())
                            {
                                UpdateScore(KF_CAR_LEAP_STUNT_SCORE, static_cast<EStuntType>(16), false);
                                UpdateStuntRating(static_cast<EStuntType>(16), 0.0f, 0.0f, 0.0f);
                                ++mRecentStunt.mu16X360Tail16;
                            }
                        }
                        else
                        {
                            lStoredLeapingDataKept.SetBit(liStoredIndex);
                        }
                        break;
                    }
                }
            }

            if (liStoredIndex >= KI_LEAPING_POOL_CAPACITY)
            {
                const s32 liAllocatedIndex = mStoredLeapingDataPool.AllocateObject();
                CGS_ASSERT_AT(liAllocatedIndex >= 0, "liAllocatedIndex >= 0", CGS_ARTIST_FILE, 484);
                if (liAllocatedIndex >= 0)
                {
                    mStoredLeapingDataPool[liAllocatedIndex].miRaceCarIndex = lrCarLeapingData.miRaceCarIndex;
                    mStoredLeapingDataPool[liAllocatedIndex].mRelativePosition = lrCarLeapingData.mRelativePosition;
                    lStoredLeapingDataKept.SetBit(liAllocatedIndex);
                }
            }
        }
    }

    for (s32 liStoredIndex = 0; liStoredIndex < KI_LEAPING_POOL_CAPACITY; liStoredIndex++)
    {
        if (mStoredLeapingDataPool.IsObjectAllocated(liStoredIndex))
        {
            if (!lStoredLeapingDataKept.IsBitSet(liStoredIndex))
            {
                mStoredLeapingDataPool.FreeObject(liStoredIndex);
            }
        }
    }
    return 0;
}

// ----------------------------------------------------------------------------
// UpdateCarsAroundPlayerAtTakeoff (X360 0x8232DEC8)
// ----------------------------------------------------------------------------
// No DWARF declares this class (the FIGS build carries no StuntModeScoringOnline), so the only local its asserts
// name is lpLocalPlayersCarState (line 722). While the local player is airborne and the set has not been taken for
// this jump, the set is cleared and every other active car that is within 320 m (102400.0 squared) of the player and
// whose direction from the player lies inside the player's velocity cone (cosine >= KF_CARS_AROUND_PLAYER_MIN_COS_ANGLE)
// is put in the set through the inlined BitArray<8>::SetBit (CgsBitArray.h:222). The loop is the EActiveRaceCarIndex
// walk with the BurnoutConstants.h:39 tripwire (0x8232E1B0); GetPlayerActiveRaceCarIndex is the header-inline accessor
// (its h:980 assert at 0x8232DFDC) and IsRaceCarActive the out-of-line copy (0x82277B10 is called, not inlined).
// The flag ends as "the player is airborne" (0x8232E1D4..0x8232E1F8).
void StuntModeScoringOnline::UpdateCarsAroundPlayerAtTakeoff(const ActiveRaceCarOutputInterface* lpRaceCar)
{
    const RaceCarState* lpLocalPlayersCarState = lpRaceCar->GetPlayerRaceCarState();
    CGS_ASSERT_AT(lpLocalPlayersCarState, "lpLocalPlayersCarState", CGS_ARTIST_FILE, 722);

    if (!mbCarsAroundPlayerCaptured && lpLocalPlayersCarState->mfTimeInAir > 0.0f)
    {
        mCarsAroundPlayerAtTakeoff.UnSetAll();

        for (EActiveRaceCarIndex leRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leRaceCarIndex++)
        {
            if (lpRaceCar->IsRaceCarActive(leRaceCarIndex) &&
                lpRaceCar->GetPlayerActiveRaceCarIndex() != leRaceCarIndex)
            {
                const RaceCarState* lpRaceCarState = lpRaceCar->GetRaceCarState(leRaceCarIndex);
                if (lpRaceCarState != NULL)
                {
                    const Vector3 lToRaceCar =
                        lpRaceCarState->mTransform.Pos() - lpLocalPlayersCarState->mTransform.Pos();
                    if (rw::math::vpu::MagnitudeSquared(lToRaceCar) < KF_CARS_AROUND_PLAYER_RADIUS_SQUARED)
                    {
                        if (rw::math::vpu::Dot(
                                rw::math::vpu::Normalize(lpLocalPlayersCarState->mLinearVelocity),
                                rw::math::vpu::Normalize(lToRaceCar)).GetFloat() >= KF_CARS_AROUND_PLAYER_MIN_COS_ANGLE)
                        {
                            mCarsAroundPlayerAtTakeoff.SetBit(leRaceCarIndex);
                        }
                    }
                }
            }
        }
    }

    if (lpLocalPlayersCarState->mfTimeInAir > 0.0f)
    {
        mbCarsAroundPlayerCaptured = true;
    }
    else
    {
        mbCarsAroundPlayerCaptured = false;
    }
}

// ----------------------------------------------------------------------------
// Update (X360 0x82340C20) -- the per-frame online driver
// ----------------------------------------------------------------------------
// No DWARF (see above). The third parameter is the caller's StuntScoreInfo (ModeManager::PostWorldUpdate, 0x8234AE5C).
// Until the mode has ended: the takeoff snapshot, the base update and the car-leap pass; then the banked
// multipliers age by the frame time and the first one that runs out (the length and its -1 assert are re-read every
// pass) is unbuffered: its multiplier and chained total fold into the combo multiplier, the StuntScoreInfo gets
// the multiplier byte and the frame's score, and the stunt becomes the pending one (0x82340CC0..0x82340E90).
// Every frame the local player is on the ground with nothing banked, the display score is refreshed.
void StuntModeScoringOnline::Update(const ActiveRaceCarOutputInterface* lpRaceCar,
                                    GameStateModuleIO::StuntScoreInfo* lpStuntScoreInfo, f32 lfDelta)
{
    if (!mbStuntModeEndedCached)
    {
        UpdateCarsAroundPlayerAtTakeoff(lpRaceCar);
        StuntModeScoring::Update(lpRaceCar, lfDelta);
        UpdateCarLeapStunts(lpRaceCar, lfDelta);

        for (u32 luIndex = 0; luIndex < maMultiplierData.GetLength(); ++luIndex)
        {
            maMultiplierData[luIndex].mfWeight -= lfDelta;
            if (maMultiplierData[luIndex].mfWeight < 0.0f)
            {
                const s32 liMultiplier = CalculateMultiplier(&maMultiplierData[luIndex].mStuntInfo,
                                                             &lpStuntScoreInfo->mMultiplierInfo);
                const u16 luChained = CalculateChainedMultipliers(
                    maMultiplierData[luIndex].mStuntInfo.muAwesomeStuntTypes,
                    &maMultiplierData[luIndex].mCarsAroundPlayerAtTakeoff,
                    lpStuntScoreInfo);
                SetComboMultiplierInternal(GetComboMultiplierInternal() + luChained + liMultiplier);
                lpStuntScoreInfo->mMultiplierInfo.mu8TotalMultiplier = static_cast<u8>(luChained + liMultiplier);

                CGS_ASSERT_STREAM_AT(!mbPendingMultiplierValid,
                                     "Trying to unbuffer a stunt when we haven't told the game about a previously unbuffered stunt\n",
                                     CGS_ARTIST_FILE, 223);
                mbPendingMultiplierValid = true;
                mPendingStunt = maMultiplierData[luIndex].mStuntInfo;
                mPendingStunt.miStuntMultiplier = liMultiplier;
                mPendingStunt.mu16X360Tail14 = luChained;
                maMultiplierData.Erase(luIndex);

                s32 liScore = GetComboScoreAsInt() * GetComboMultiplierInternal() - miOnlineDisplayScore + GetCurrentScore();
                if (liScore <= 0)
                {
                    liScore = 0;
                }
                lpStuntScoreInfo->miScore = liScore;
                break;
            }
        }
    }

    const RaceCarState* lpLocalPlayersCarState = lpRaceCar->GetPlayerRaceCarState();
    CGS_ASSERT_AT(lpLocalPlayersCarState, "lpLocalPlayersCarState", CGS_ARTIST_FILE, 243);
    if (lpLocalPlayersCarState->mfTimeInAir <= 0.0f)
    {
        if (maMultiplierData.GetLength() == 0)
        {
            miOnlineDisplayScore = ComputeOnlineDisplayScore();
        }
    }
}

} // namespace BrnGameState

#undef CGS_ARTIST_FILE
