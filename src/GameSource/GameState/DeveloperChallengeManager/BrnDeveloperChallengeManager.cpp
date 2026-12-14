// ============================================================================
// b5-decomp/src/GameSource/GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.cpp
// ============================================================================
// BrnGameState::DeveloperChallengeManager -- the developer-challenge gameplay watcher.
//
// SOURCE-OF-TRUTH: X360 ARTIST pseudocode + ASM is the spine (signatures/branches/stores/constants
// from the asm at 0x82372E90 (Construct) and the per-event handlers). There is NO DWARF entry for
// this class; the member layout is recovered from Construct + the handlers (see the header).
//
// Several event handlers gate on developer-challenge THRESHOLD constants the console loads from
// twelve initialised data words (no immediates in the code). They are the KF_/KI_ externs declared
// in the header and defined with their image values at the bottom of this file.
//
// FLAG: a handful of cross-object reads (the stunt scorer's running score, the per-car finish score,
// the TimerStatus sim time, the stunt-offence score/flag word, the buffered-billboard record fields)
// land at X360 offsets whose owning types are minimal/declare-only slices in this tree. Those reads
// are routed through named accessors added additively to the owning homes where the offset+behaviour
// is asm-attested; where an accessor is not yet available the dependent branch is reconstructed
// against the named member it logically reads and FLAGGED inline. No raw `*(p+off)` hacks are used.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.cpp"
#include "GameSource/GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameShared/GameClasses/Core/CgsID.h"                              // CgsIDCompress
#include "GameSource/GameState/Progression/BrnProgressionManager.h"        // ProgressionManager::GetProfile/GetCurrentCarData
#include "GameSource/GameState/Progression/BrnProfile.h"                    // Profile::Is/SetDeveloperChallengeComplete
#include "GameSource/GameState/Progression/BrnProgressionCarData.h"        // CarData (GetCurrentCarData id)
#include "GameSource/Resource/BrnDLCManager.h"                                  // BrnResource::g_DLCFeatureAvailability (Beat The Team enabled byte)
#include "GameSource/GameState/BrnGameStateModule.h"                        // GameStateModule accessors
#include "GameSource/GameState/BrnGameStateModuleIO.h"                      // PreWorldInputBuffer / OutputBuffer / TimerStatusInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"            // CgsModule::VariableEventQueue<13312,16>::AddEvent / Event
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"     // StreetManager (mpStreetManager type)
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"     // ScoringSystem / CarData / scorers
#include "SharedClasses/DataLists/VehicleList.h"                            // VehicleList::GetVehicleIndex/GetVehicleData
#include "SharedClasses/DataLists/VehicleListEntry.h"                       // VehicleListEntry::GetId/GetParentId
// [link-closure lane P3] OnEventWin's two race-win legs read the module's embedded active-car
// output interface: GetCarModelId's owner, GetBoostOutputInfoN + BoostOutputInfo::meBoostType, and
// BrnWorld::EBoostType (whose zero is E_BOOST_TYPE_DANGER).
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostType.h"
#include "GameSource/GameState/BrnGameStateTypes.h"                         // EStuntType (E_STUNT_TYPE_BILLBOARD)

namespace BrnGameState
{

namespace
{
    // OnSetRoadRule's TIME arm: the one road the car-specific challenge is set on (`lis 6 ; ori
    // 0x421`), and the single-precision millisecond-to-second scale it multiplies the time by (a
    // read-only float literal, 0x3A83126F).
    const CgsID KU_DEV_CHALLENGE_ROAD_RULE_TIME_ROAD_ID = 0x60421u;
    const f32   KF_MILLISECONDS_TO_SECONDS              = 0.001f;
}

// ----------------------------------------------------------------------------
// Construct  (X360 0x82372E90)  [EXECUTED in goal trace]
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                                          StreetManager*                      lpStreetManager,
                                          ScoringSystem*                      lpScoringSystem,
                                          GameStateModule*                    lpGameStateModule)
{
    const char* const lpcFile = "..\\..\\..\\GameSource\\GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.cpp";
    if (!lpProgressionManager) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpProgressionManager", CGS_ASSERT_LOCATION(lpcFile, 65)); CgsDev::Assert::EndAssert(); }
    if (!lpStreetManager) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpStreetManager", CGS_ASSERT_LOCATION(lpcFile, 66)); CgsDev::Assert::EndAssert(); }
    if (!lpScoringSystem) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpScoringSystem", CGS_ASSERT_LOCATION(lpcFile, 67)); CgsDev::Assert::EndAssert(); }
    if (!lpGameStateModule) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpGameStateModule", CGS_ASSERT_LOCATION(lpcFile, 68)); CgsDev::Assert::EndAssert(); }

    // Cache the owning subsystems (Construct stores them at +0xA4/+0xA8/+0xAC/+0xB0).
    mpProgressionManager = lpProgressionManager;
    mpStreetManager      = lpStreetManager;
    mpScoringSystem      = lpScoringSystem;
    mpGameStateModule    = lpGameStateModule;

    // Bring the trackers to their empty state. The X360 zeroes:
    //   stw 0x50  -> maCollectedBillboards.miCount = 0   (Array Construct/Clear)
    //   stw 0x80/0x84/0x88 -> maRoadRageTakedownTimes read/write/length = 0 (FifoQueue Clear)
    //   std 0x90  -> maTakenDownRaceCars (single u64 field) = 0
    //   std 0x98  -> maCompletedChallenges (single u64 field) = 0
    // ARTIST 0x82372F5C-0x82372F70 clears the completion bitset first.
    Reset();
}

// ----------------------------------------------------------------------------
// SetChallengeCompleted  (X360 0x823674B8)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::SetChallengeCompleted(s32 liChallengeIndex)
{
    // ARTIST skips the whole body while the Beat The Team game is not enabled: it tests
    // the enabled byte of the file-scope DLC availability table (`lbz r11,1(0x82FFA7F0)` at
    // 0x823674D4, the byte PreWorldUpdate and ProgressionManager::LoadProgressionData test).
    if (BrnResource::g_DLCFeatureAvailability.mBeatTheTeamGame.IsEnabled())
    {
        // Streamed asserts: the text at 0x8202D8B0, the index, then ".\n" (0x8202D8D0); the asm's
        // lines 682 / 683 (0x8236751C / 0x8236757C).
        CGS_ASSERT_STREAM_AT(liChallengeIndex >= 0,
                             "Out of range developer challnge" << liChallengeIndex << ".\n",
                             CGS_ARTIST_FILE, 682);
        CGS_ASSERT_STREAM_AT(liChallengeIndex < E_DEV_CHALLENGE_COUNT,
                             "Out of range developer challnge" << liChallengeIndex << ".\n",
                             CGS_ARTIST_FILE, 683);
        CGS_ASSERT_AT(mpProgressionManager != 0,             "mpProgressionManager", CGS_ARTIST_FILE, 685);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 686);

        // Persist the completion on the player's Profile, then record it locally in the bit set.
        mpProgressionManager->GetProfile()->SetDeveloperChallengeComplete(liChallengeIndex);
        maCompletedChallenges.SetBit(static_cast<u32>(liChallengeIndex));
    }
}

// ----------------------------------------------------------------------------
// CheckCarID  (X360 0x8237F770)
// True iff lCarId, following its parent-car chain, reaches lTargetCarId.
// ----------------------------------------------------------------------------
bool DeveloperChallengeManager::CheckCarID(CgsID lCarId, CgsID lTargetCarId)
{
    CGS_ASSERT_AT(mpGameStateModule != 0,                "mpGameStateModule", CGS_ARTIST_FILE, 710);
    CGS_ASSERT_AT(mpGameStateModule->GetVehicleList() != 0, "mpGameStateModule->GetVehicleList()", CGS_ARTIST_FILE, 711);

    CgsID lCurrentId = lCarId;
    while (lCurrentId != 0)
    {
        if (lCurrentId == lTargetCarId)
        {
            return true;
        }

        const BrnResource::VehicleList* lpVehicleList = mpGameStateModule->GetVehicleList();
        const s32 liVehicleIndex = lpVehicleList->GetVehicleIndex(lCurrentId);
        // asm 0x8237F820: a negative index sets the entry null and shares the SAME null-entry
        // assert path as GetVehicleData()==null (no early-return-false before the assert).
        const BrnResource::VehicleListEntry* lpVehicleListEntry;
        if (liVehicleIndex >= 0)
        {
            lpVehicleListEntry = lpVehicleList->GetVehicleData(liVehicleIndex);
        }
        else
        {
            lpVehicleListEntry = 0;
        }
        CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 726);

        // Walk up to the parent car (0 == no parent -> chain ends).
        lCurrentId = lpVehicleListEntry->GetParentId();
    }
    return false;
}

// ----------------------------------------------------------------------------
// OnFlatSpin  (X360 0x82373258)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnFlatSpin(f32 lfFlatSpinAngle)
{
    if (lfFlatSpinAngle > KF_DEV_CHALLENGE_FLAT_SPIN_MIN_ANGLE)
    {
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager", CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);
        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_FLAT_SPIN))
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_FLAT_SPIN);
        }
    }
}

// ----------------------------------------------------------------------------
// OnStuntRunComboPerformed  (X360 0x82373418)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnStuntRunComboPerformed(const f32* lpComboScore)
{
    // `fcmpu ; blt` skips only on an ordered less-than: an unordered score still runs the arm.
    if (!(*lpComboScore < KF_DEV_CHALLENGE_STUNT_COMBO_MIN))
    {
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager", CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);
        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_STUNT_COMBO))
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_STUNT_COMBO);
        }
    }
}

// ----------------------------------------------------------------------------
// OnStuntOffenceComplete  (X360 0x82373338)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnStuntOffenceComplete(const u8* lpStuntOffence)
{
    // X360: gate on bit 0x40 of the offence's leading flags word (`(*a2 & 0x40) == 0x40`).
    // FLAG: lpStuntOffence is a StuntOffence record whose layout is not modelled in this tree; the
    // leading flags word and the score @+104 are read against it. Reconstructed against the raw
    // record shape the asm reads (flags @+0, score @+104) -- the owning StuntOffence type's TU
    // should replace these with named accessors.
    const u32 luFlags = *reinterpret_cast<const u32*>(lpStuntOffence);          // FLAG: StuntOffence flags @+0
    if ((luFlags & 0x40u) == 0x40u)
    {
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager", CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);

        // FLAG: StuntOffence score @+104, read after the completion test (ARTIST 0x823733F0; no local).
        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_STUNT_OFFENCE)
            && !(*reinterpret_cast<const f32*>(lpStuntOffence + 104) < KF_DEV_CHALLENGE_STUNT_OFFENCE_MIN_SCORE))   // `fcmpu ; blt` skips
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_STUNT_OFFENCE);
        }
    }
}

// ----------------------------------------------------------------------------
// OnTakedownChain  (X360 0x8238E020)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnTakedownChain(s32 liChainLength)
{
    if (liChainLength >= KI_DEV_CHALLENGE_TAKEDOWN_CHAIN_MIN)
    {
        // The inlined accessor asserts of ARTIST's cpp lines 664 / 665 (0x8238E05C / 0x8238E088, and again
        // 0x8238E180 / 0x8238E1A4 before the car-specific test), then the profile's challenge bit.
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager",                CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);
        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_TAKEDOWN_CHAIN))
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_TAKEDOWN_CHAIN);
        }

        // Car-specific variant: the chain happened in a car descended from "PUSRI01".
        CGS_ASSERT_AT(mpProgressionManager != 0,                      "mpProgressionManager", CGS_ARTIST_FILE, 544);
        CGS_ASSERT_AT(mpProgressionManager->GetCurrentCarData() != 0, "mpProgressionManager->GetCurrentCarData()", CGS_ARTIST_FILE, 545);

        const CgsID lCurrentCarId = mpProgressionManager->GetCurrentCarData()->GetId();
        const CgsID lTargetCarId  = CgsIDCompress("PUSRI01");
        if (CheckCarID(lCurrentCarId, lTargetCarId))
        {
            CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager",                CGS_ARTIST_FILE, 664);
            CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);
            if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_TAKEDOWN_CHAIN_CAR))
            {
                SetChallengeCompleted(E_DEV_CHALLENGE_TAKEDOWN_CHAIN_CAR);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// OnSetRoadRule
// A new road-rule score was set on road lRoadId (StreetManager::ProcessNewRoadScore).
//   TIME  : the score is a time in milliseconds; scaled to seconds (single-precision multiply by
//           0.001f) it must be strictly below the road-rule gate (`fcmpu ; bge` skips, so the arm
//           runs only on an ordered less-than), the road must be the one road id 0x60421 (full
//           64-bit `cmpld`), and the current car must descend from "PUSMC01". No assert guards the
//           current-car read on this path.
//   CRASH : a showtime score strictly above the same gate word (`cmpw ; ble` skips, signed).
//   Any other type streams "dodgy road rule type " << type into the assert buffer; lowered to the
//   static text per the standing rule for streamed asserts.
// Each arm opens with the inlined not-yet-complete test on the profile's challenge bits.
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnSetRoadRule(BrnStreetData::ScoreType leScoreType, s32 liScore, CgsID lRoadId)
{
    // ARTIST 0x8238D87C..0x8238D884 tests the type against 1 (blt: TIME, beq: CRASH) and streams the rest.
    switch (leScoreType)
    {
    case BrnStreetData::E_SCORE_TYPE_TIME:
    {
        // The accessor asserts of both arms are ARTIST's cpp lines 664 / 665 (0x8238D9FC / 0x8238DA24, 0x8238D948 / 0x8238D970).
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager",                CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);

        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_ROAD_RULE_TIME_CAR))
        {
            const f32 lfTimeInSeconds = static_cast<f32>(liScore) * KF_MILLISECONDS_TO_SECONDS;
            if (lfTimeInSeconds < static_cast<f32>(KI_DEV_CHALLENGE_ROAD_RULE_SCORE_MIN)
                && lRoadId == KU_DEV_CHALLENGE_ROAD_RULE_TIME_ROAD_ID)
            {
                const CgsID lCurrentCarId = mpProgressionManager->GetCurrentCarData()->GetId();
                if (CheckCarID(lCurrentCarId, CgsIDCompress("PUSMC01")))
                {
                    SetChallengeCompleted(E_DEV_CHALLENGE_ROAD_RULE_TIME_CAR);
                }
            }
        }
    }
    break;
    case BrnStreetData::E_SCORE_TYPE_CRASH:
    {
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager",                CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);

        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_ROAD_RULE_SET)
            && liScore > KI_DEV_CHALLENGE_ROAD_RULE_SCORE_MIN)
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_ROAD_RULE_SET);
        }
    }
    break;
    default:
        // ARTIST 0x8238D888: the streamed message "dodgy road rule type " << the type << "\n", cpp line 291 (0x8238D910).
        CGS_FAIL_STREAM_AT("dodgy road rule type " << leScoreType << "\n", CGS_ARTIST_FILE, 291);
        break;
    }
}

// ----------------------------------------------------------------------------
// OnCollectStunt  (X360 0x82373028)
// luStuntType == 2 buffers a billboard collect for the burst-window check.
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnCollectStunt(StuntElementType leStuntType, CgsID lBillboardId)
{
    switch (leStuntType)
    {
    case E_STUNT_ELEMENT_TYPE_JUMP:
        break;
    case E_STUNT_ELEMENT_TYPE_SMASH:
        break;
    case E_STUNT_ELEMENT_TYPE_BILLBOARD:
    {
        CGS_ASSERT_AT(mpProgressionManager != 0,               "mpProgressionManager", CGS_ARTIST_FILE, 664);
        CGS_ASSERT_AT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()", CGS_ARTIST_FILE, 665);
        if (mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_BILLBOARD_BURST))
        {
            return;
        }

        // De-dupe: skip if this billboard id is already buffered.
        bool lbAlreadyBuffered = false;
        for (u32 luIndex = 0; luIndex < maCollectedBillboards.GetLength(); ++luIndex)
        {
            const CollectedBillboard& lrEntry = maCollectedBillboards[luIndex];
            // ARTIST compares the full64-bit billboard ID in the record's leading qword.
            const CgsID lBufferedId = lrEntry.mBillboardId;
            if (lBufferedId == lBillboardId)
            {
                lbAlreadyBuffered = true;
                break;
            }
        }

        if (!lbAlreadyBuffered)
        {
            // Append {id, collectTime} and, if the buffer now tops the burst count, trip the challenge.
            CollectedBillboard lNewEntry;
            lNewEntry.mBillboardId = lBillboardId;
            lNewEntry.mfCollectTime = mlfCurrentRaceTime;
            maCollectedBillboards.Append(lNewEntry);

            if (KI_DEV_CHALLENGE_BILLBOARD_BURST_COUNT == maCollectedBillboards.GetLength())
            {
                SetChallengeCompleted(E_DEV_CHALLENGE_BILLBOARD_BURST);
                maCollectedBillboards.Clear();
            }
        }
    }
    break;
    default:
        // ARTIST 0x82373054: the streamed message "dodgy stunt type " << the type << "\n", cpp line 476 (0x823730C4).
        CGS_FAIL_STREAM_AT("dodgy stunt type " << leStuntType << "\n", CGS_ARTIST_FILE, 476);
        break;
    }
}

// ----------------------------------------------------------------------------
// OnTakedown  (X360 0x8238E208)  -- r4 = the current game mode type, r5 = the victim's active index.
//   0x8238E21C  cmpwi r4, 0 ; beq -> the "all rivals taken down" sweep (E_MODE_OFFLINE_RACE)
//   0x8238E228  cmpwi r4, 3 ; bne -> return                           (E_MODE_ROAD_RAGE)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnTakedown(s32 liGameModeType, u32 luVictimActiveRaceCarIndex)
{
    if (liGameModeType == 3)
    {
        // Road-rage takedown -> buffer the time for the burst-window check.
        CGS_ASSERT(mpProgressionManager != 0,               "mpProgressionManager");
        CGS_ASSERT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()");
        if (!mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_ROAD_RAGE_BURST))
        {
            const f32 lfNow = mlfCurrentRaceTime;
            maRoadRageTakedownTimes.Push(&lfNow);
            if (maRoadRageTakedownTimes.GetLength() == KI_DEV_CHALLENGE_ROAD_RAGE_BURST_COUNT)
            {
                SetChallengeCompleted(E_DEV_CHALLENGE_ROAD_RAGE_BURST);
                maRoadRageTakedownTimes.Clear();
            }
        }
        return;
    }

    if (liGameModeType != 0)
    {
        return;
    }

    // Mode 0: the "took down every rival once" sweep, 0x8238E308..0x8238E894.
    //   0x8238E308..0x8238E36C  assert mpProgressionManager / GetProfile(); bit 12 (0x1000) of the
    //                           Profile's developer-challenge word (Profile+121200) already set -> return
    //   r22 = this+0x90         maTakenDownRaceCars: the inlined FastBitArray<8>::SetBit(victim) with its
    //                           CgsFastBitArray.h:431 "Index .. is out of range (max bits: 8)" assert
    //   then the inlined FastBitArray<8> iterator walk (CgsFastBitArray.h:250/:251/:282/:284/:314/:316
    //                           asserts) counting EVERY set bit -> r14
    //   0x8238E86C..            cmpw r14, (*(mpScoringSystem + 0x4EE8) - 1) ; beq -> SetChallengeCompleted(12)
    // ss+0x4EE8 == ScoringSystem::muCarsInCurrentMode (GetNumberOfActiveCars). The set persists across
    // takedowns (only OnEventEnd clears it), so the challenge trips once every OTHER active car has
    // been taken down at least once during the event.
    // [takedown P1 wave 2026-09-03] was a function-local set (so the count was always 1); now the
    // +0x90 member the console uses.
    CGS_ASSERT(mpProgressionManager != 0,               "mpProgressionManager");
    CGS_ASSERT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()");
    if (mpProgressionManager->GetProfile()->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_ALL_TAKEDOWNS))
    {
        return;
    }

    CGS_ASSERT(luVictimActiveRaceCarIndex < 8u, "Index is out of range (max bits: 8)");
    // [GUARD] FastBitArray<8>::SetBit shifts by the index without a range check on the host; the
    // console asserts (above) and then writes the wrapped mask. Skip the store on an out-of-range index.
    if (luVictimActiveRaceCarIndex < 8u)
    {
        maTakenDownRaceCars.SetBit(luVictimActiveRaceCarIndex);
    }

    s32 liTakenDownCount = 0;
    for (s32 liBit = maTakenDownRaceCars.GetFirstBitSet();
         liBit != CgsContainers::FastBitArray<8>::KI_INVALID_BIT_INDEX;
         liBit = maTakenDownRaceCars.GetNextBitSet(liBit))
    {
        ++liTakenDownCount;
    }

    // [GUARD] the console reads mpScoringSystem+0x4EE8 without a test; a null back-pointer here
    // means the manager was never Construct()ed (see GameStateModule::Construct).
    CGS_ASSERT(mpScoringSystem != 0, "mpScoringSystem");
    if (mpScoringSystem != 0)
    {
        const s32 liActiveCars = static_cast<s32>(mpScoringSystem->GetNumberOfActiveCars());   // ss+0x4EE8
        if (liTakenDownCount == (liActiveCars - 1))
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_ALL_TAKEDOWNS);
        }
    }
}

// ----------------------------------------------------------------------------
// OnEventEnd  (X360 0x82396940)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnEventEnd(s32 liGameModeType, bool lbWon)
{
    if (lbWon)
    {
        OnEventWin(liGameModeType);
    }
    // 0x82396964..0x82396968 `li r11, 0 ; std r11, 0x90(r31)`: the per-event "rivals taken down" set
    // (maTakenDownRaceCars, the +0x90 u64) is cleared at every event end.
    maTakenDownRaceCars.UnSetAll();
}

// ----------------------------------------------------------------------------
// OnEventWin  (X360 0x8238DB10)
// liGameModeType: 3 == race (flawless + stunt-score-car), 7 == stunt run (stunt-score gates).
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::OnEventWin(s32 liGameModeType)
{
    if (liGameModeType == 3)
    {
        CGS_ASSERT_AT(mpGameStateModule != 0, "mpGameStateModule", CGS_ARTIST_FILE, 335);
        const ::EActiveRaceCarIndex lePlayerRaceCarIndex = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        CGS_ASSERT_AT((lePlayerRaceCarIndex > ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
                   && (lePlayerRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "( leLocalPlayerRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) "
                   "&& ( leLocalPlayerRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_FILE, 337);

        CGS_ASSERT(mpScoringSystem != 0, "mpScoringSystem");
        CarData* lpCarData = mpScoringSystem->GetCarData(lePlayerRaceCarIndex);   // X360 sub_8231DCD0

        // ⭐ [link-closure lane P3 2026-09-03] `lwz r11, 0xFC(r3)` @0x8238DE64 -- CarData+252.
        // CarData embeds CarScoreData at offset 0, and +0xFC inside that record is already a NAMED
        // member: miBarrelRollCount, pinned by ScoringSystem::PlayerPerformedBarrelRolls @0x823634D0
        // (`lwz 0xFC(GetCarData) / add / stw 0xFC`, the only writer) and zeroed by CarScoreData::
        // ClearData. So the gate the console puts in front of BOTH race-win challenges is "the
        // player banked at least one barrel roll this event", not a "finish score".
        // This used to read `lpCarData->GetFinishScore()`, a declare-only accessor that existed
        // nowhere but in this call -- see the retirement note in BrnScoringSystem.h.
        if (lpCarData->GetScoreData()->GetBarrelRollCount() > 0)
        {
            // 0x8238DE70..0x8238DE9C `addis r30, mpGameStateModule, 4 ; addi r30, r30, -0x6820`
            // == GameStateModule + 0x397E0 == the module's embedded mLastActiveRaceCarInterface,
            // then the console's `lpActiveCarInterface` non-null assert (:0x15A == 346).
            // ⭐ [link-closure lane P3] this assert used to read
            //   `CGS_ASSERT(mpGameStateModule->IsActiveRaceCarStillPresent(idx), "lpActiveCarInterface")`
            // -- a predicate the console does not call here at all (it is the PaybackManager's
            // de-inlined "has this car left the game" guard). The console asserts the INTERFACE
            // POINTER, which is what the assert text names.
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
                lpActiveCarInterface = mpGameStateModule->GetLastActiveRaceCarInterface();
            CGS_ASSERT_AT(lpActiveCarInterface != 0, "lpActiveCarInterface", CGS_ARTIST_FILE, 346);

            // Car-specific stunt-win: the active car descends from "PUSCV01".
            const CgsID lActiveCarId = mpGameStateModule->GetCurrentCarId();
            const CgsID lTargetCarId = CgsIDCompress("PUSCV01");

            CGS_ASSERT(mpProgressionManager != 0,               "mpProgressionManager");
            CGS_ASSERT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()");
            BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();

            if (CheckCarID(lActiveCarId, lTargetCarId))
            {
                if (!lpProfile->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_EVENT_WIN))
                {
                    SetChallengeCompleted(E_DEV_CHALLENGE_EVENT_WIN);
                }
            }

            // ⭐ [link-closure lane P3 2026-09-03] THE SECOND RACE-WIN CHALLENGE IS A BOOST-TYPE
            // TEST, not a "flawless" flag. asm 0x8238DF78..0x8238DF8C:
            //     mr r4, r27 ; mr r3, r30 ; bl 0x823101C0 ; lwz r11, 0x20(r3) ; cmpwi r11, 0
            //     bne -> return                     (so the challenge only trips on == 0)
            // 0x823101C0 is the interface's GetBoostOutputInfoN: it asserts the index on THIS
            // header's own lines :1157/:1158 and returns `iface + 0x210 + 36*idx` -- i.e.
            // &maBoostOutputInfo[idx], the 36-byte BoostOutputInfo. +0x20 is that record's last
            // word == meBoostType (12 bools, muNumChained, 3 f32, mbBoostIsFull+pad, meBoostType).
            // Its type is BrnWorld::EBoostType (DWARF, BrnRaceCarEntityModuleOutputInterface.h:177 --
            // NOT the BrnNetwork enum of the same name), whose zero is E_BOOST_TYPE_DANGER, i.e. the
            // speed/danger boost class. So challenge 4 is "win the race in a DANGER-boost car".
            // The previous reading -- CarData::IsFlawless(), declare-only, flagged in place as
            // "same offset, wrong object" -- had the offset right and the object wrong; the object
            // is what decides the meaning, and it is not CarData. See BrnScoringSystem.h.
            const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoostOutputInfo =
                lpActiveCarInterface->GetBoostOutputInfoN(lePlayerRaceCarIndex);
            if (lpBoostOutputInfo->meBoostType == BrnWorld::E_BOOST_TYPE_DANGER)
            {
                if (!lpProfile->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_EVENT_WIN_FLAWLESS))
                {
                    SetChallengeCompleted(E_DEV_CHALLENGE_EVENT_WIN_FLAWLESS);
                }
            }
        }
    }
    else if (liGameModeType == 7)
    {
        CGS_ASSERT(mpScoringSystem != 0, "mpScoringSystem");

        // The online vs offline stunt scorer is selected by game mode.
        const bool lbOnline = mpGameStateModule->IsOnlineGameMode();
        StuntModeScoring* lpStuntScorer = lbOnline ? mpScoringSystem->GetOnlineStuntScorer()
                                                   : mpScoringSystem->GetStuntScorer();
        CGS_ASSERT_AT(lpStuntScorer != 0, "lpStuntModeScorer", CGS_ARTIST_FILE, 371);

        // `lwz r31, 0x10(r24)` @0x8238DBA8 -- the scorer's running score at +16 == miCurrentScore,
        // which GetCurrentScore() already returns by name. (The second word this function reads,
        // scorer+456, is NOT a "best multiplier": see the E_DEV_CHALLENGE_EVENT_WIN_STUNT leg at
        // the bottom of this branch, where it resolves to maStuntTypeScoreCount[E_STUNT_TYPE_BILLBOARD].)
        const s32 liStuntScore = lpStuntScorer->GetCurrentScore();

        CGS_ASSERT(mpProgressionManager != 0,               "mpProgressionManager");
        CGS_ASSERT(mpProgressionManager->GetProfile() != 0, "mpProgressionManager->GetProfile()");
        BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();

        // Stunt-score gate.
        if (!lpProfile->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_STUNT_SCORE)
            && liStuntScore >= KI_DEV_CHALLENGE_STUNT_SCORE_MIN)
        {
            SetChallengeCompleted(E_DEV_CHALLENGE_STUNT_SCORE);
        }

        // Car-specific stunt-score gate ("PUSRI01").
        if (!lpProfile->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_STUNT_SCORE_CAR)
            && liStuntScore >= KI_DEV_CHALLENGE_STUNT_SCORE_CAR_MIN)
        {
            const CgsID lCurrentCarId = mpProgressionManager->GetCurrentCarData()->GetId();
            const CgsID lTargetCarId  = CgsIDCompress("PUSRI01");
            if (CheckCarID(lCurrentCarId, lTargetCarId))
            {
                SetChallengeCompleted(E_DEV_CHALLENGE_STUNT_SCORE_CAR);
            }
        }

        // Multiplier-driven win.
        if (!lpProfile->IsDeveloperChallengeComplete(E_DEV_CHALLENGE_EVENT_WIN_STUNT))
        {
            // ⭐ [link-closure lane P3 2026-09-03] `lwz r10, 0x1C8(r24)` @0x8238DDA4, r24 == the
            // selected StuntModeScoring. +0x1C8 == 456 is NOT a "best stunt score" word: the scorer
            // keeps the X360-proven, DWARF-silent per-stunt-type hit counter array
            // maStuntTypeScoreCount[18] at +0x1B0 (UpdateScore @0x823212D8 increments one entry;
            // ClearData @0x82321108 zeroes all 18), and 0x1C8 == 0x1B0 + 4*6, i.e. index 6 ==
            // E_STUNT_TYPE_BILLBOARD. So the multiplier-driven win challenge is really
            // "smash >= N billboards in the stunt run you won".
            // Was `lpStuntScorer->GetBestStuntScore()`, a declare-only accessor with no body
            // anywhere in the tree -- see the retirement note in BrnStuntModeScoring.h.
            const s32 liBillboardStuntCount =
                lpStuntScorer->GetStuntTypeScoreCount(E_STUNT_TYPE_BILLBOARD);
            if (liBillboardStuntCount >= KI_DEV_CHALLENGE_ROAD_RULE_TIME_MIN)
            {
                SetChallengeCompleted(E_DEV_CHALLENGE_EVENT_WIN_STUNT);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// PreWorldUpdate  (X360 0x8238D698)
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::PreWorldUpdate(const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInputBuffer,
                                               GameStateModuleIO::OutputBuffer*         lpOutput)
{
    CGS_ASSERT_AT(lpPreWorldInputBuffer != 0, "lpPreWorldInputBuffer", CGS_ARTIST_FILE, 155);
    CGS_ASSERT_AT(lpPreWorldInputBuffer->GetTimerStatusInterface() != 0,
               "lpPreWorldInputBuffer->GetTimerStatusInterface()", CGS_ARTIST_FILE, 156);
    CGS_ASSERT_AT(lpPreWorldInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus() != 0,
               "lpPreWorldInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()", CGS_ARTIST_FILE, 157);

    // Current race time = Time::GetFloatVal() of the sim timer status's time (the int at
    // TimerStatusInterface+0x28 converted, plus the f32 at +0x2C; ARTIST 0x8238D73C..0x8238D764
    // adds the converted seconds first, as GetFloatVal does).
    mlfCurrentRaceTime =
        lpPreWorldInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus()->GetTime().GetFloatVal();

    // The publish and the age-out only run while the Beat The Team game is enabled: ARTIST tests
    // the enabled byte of the file-scope DLC availability table (`lbz r11,1(0x82FFA7F0)` at
    // 0x8238D768..0x8238D770, the byte BrnProgressionManager::LoadProgressionData tests as
    // mBeatTheTeamGame.IsEnabled()) and skips to the epilogue with it clear.
    if (BrnResource::g_DLCFeatureAvailability.mBeatTheTeamGame.IsEnabled())
    {
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 162);

        // 0x8238D798..0x8238D7D0: the one-word FastBitArray<15>::IsZero loop over the u64 field at +0x98;
        // NON-ZERO == "challenges completed since the last publish" -> post.
        //   0x8238D7D4..0x8238D7FC  assert lpOutput->GetGameActionQueue()  (BrnDeveloperChallengeManager.cpp:169)
        //   0x8238D800..0x8238D81C  `ld r11, 0x98(r30)` -> a stack copy var_38; AddEvent(queue, &var_38, 0x12A == 298, 8)
        //   0x8238D824..0x8238D838  `stb 0, var_40`                ; AddEvent(queue, &var_40, 0x37 == 55, 1)
        //                           == E_ACTION_REQUEST_AUTOSAVE, UNFORCED (payload 0; the forced half is
        //                           OnPursuitWon's payload-1 post)
        //   0x8238D840              `std 0, 0x98(r30)`             ; maCompletedChallenges cleared (always)
        // E_ACTION_DEVELOPER_CHALLENGES_COMPLETED names this raw FastBitArray<15> payload; the GUI
        // bridge forwards the same eight-byte bitset to its developer-challenge notification.
        // There is no DWARF entry for this function (the PS3 build has no developer challenges): the stack
        // copy of the bitset is read from ARTIST's `ld / std` pair before the queue lookup.
        if (!maCompletedChallenges.IsZero())
        {
            CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 169);

            // GameStateModuleIO::GameActionQueue is the real VariableEventQueue<13312,16> typedef now
            // and GetGameActionQueue() is bodied + mounted (BrnGameStateModuleIO.cpp).
            CgsContainers::FastBitArray<15> lCompletedChallenges = maCompletedChallenges;
            CGS_STATIC_ASSERT((sizeof(lCompletedChallenges) == 8), "FastBitArray<15> is the single u64 the console posts (li r6, 8 @0x8238D810)");
            lpOutput->GetGameActionQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lCompletedChallenges),
                GameStateModuleIO::E_ACTION_DEVELOPER_CHALLENGES_COMPLETED, 8);
            const u8 luUnforcedAutosave = 0;
            // AddEvent's payload parameter is the queue's base CgsModule::Event (BrnGameStateModule.cpp posts raw payloads
            // the same way); ARTIST passes the one-byte payload's stack address with size 1 (0x8238D82C..0x8238D838).
            lpOutput->GetGameActionQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&luUnforcedAutosave), 55, 1);
        }

        // Clear the pending-publish set, then age out the buffered takedowns + billboards.
        maCompletedChallenges.UnSetAll();
        UpdateBufferedRoadRageTakedowns();
        UpdateBufferedCollectedBillboards();
    }
}

// ----------------------------------------------------------------------------
// UpdateBufferedRoadRageTakedowns  (X360 0x82367428)
// Drop buffered road-rage takedown times older than the window.
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::UpdateBufferedRoadRageTakedowns()
{
    const f32 lfCutoff = mlfCurrentRaceTime - KF_DEV_CHALLENGE_ROAD_RAGE_WINDOW;

    // Pop from the front while the oldest buffered time is older than the cutoff.
    f32 lfFront;
    while (maRoadRageTakedownTimes.Peek(&lfFront))
    {
        // `fcmpu ; bgelr`: stop unless the front time is an ordered less-than the cutoff.
        if (!(lfFront < lfCutoff))
        {
            break;
        }
        maRoadRageTakedownTimes.Pop(&lfFront);
    }
}

// ----------------------------------------------------------------------------
// UpdateBufferedCollectedBillboards  (X360 0x82372F80)
// Drop buffered billboard collects older than the window.
// ----------------------------------------------------------------------------
void DeveloperChallengeManager::UpdateBufferedCollectedBillboards()
{
    const f32 lfCutoff = mlfCurrentRaceTime - KF_DEV_CHALLENGE_BILLBOARD_WINDOW;

    // A counted loop that steps back after an Erase (ARTIST 0x8237300C `addi r31,r31,-1` then the loop's
    // `addi r31,r31,1`): the tail shifts down, so the same index is re-examined.
    for (s32 liIndex = 0; liIndex < static_cast<s32>(maCollectedBillboards.GetLength()); ++liIndex)
    {
        // FLAG: collect time is the f32 @+8 of the provisional 16-byte record (see OnCollectStunt).
        if (maCollectedBillboards[static_cast<u32>(liIndex)].mfCollectTime < lfCutoff)
        {
            maCollectedBillboards.Erase(static_cast<u32>(liIndex));
            --liIndex;
        }
    }
}

// ----------------------------------------------------------------------------
// Threshold constants: twelve initialised data words, values read out of the image (big-endian;
// the float words decoded as IEEE single). Nothing in the image stores to any of them, so the
// initialised value is the value the console runs with. They are plain (non-const) globals: ARTIST
// holds them in .data (0x82CDB97C..0x82CDB9A8, past the .rdata end 0x821BAE78), and a const here
// let the XDK fold the equal-valued literals of the other members of the unity onto them.
// ----------------------------------------------------------------------------
f32 KF_DEV_CHALLENGE_FLAT_SPIN_MIN_ANGLE     = 540.0f;     // 0x44070000
f32 KF_DEV_CHALLENGE_ROAD_RAGE_WINDOW        = 60.0f;      // 0x42700000
f32 KF_DEV_CHALLENGE_BILLBOARD_WINDOW        = 60.0f;      // 0x42700000
f32 KF_DEV_CHALLENGE_STUNT_OFFENCE_MIN_SCORE = 500.0f;     // 0x43FA0000
s32 KI_DEV_CHALLENGE_ROAD_RAGE_BURST_COUNT   = 10;
u32 KI_DEV_CHALLENGE_BILLBOARD_BURST_COUNT   = 5;
s32 KI_DEV_CHALLENGE_TAKEDOWN_CHAIN_MIN      = 30;
s32 KI_DEV_CHALLENGE_ROAD_RULE_SCORE_MIN     = 10000000;   // both OnSetRoadRule arms read this one word
s32 KI_DEV_CHALLENGE_STUNT_SCORE_MIN         = 100000000;
s32 KI_DEV_CHALLENGE_STUNT_SCORE_CAR_MIN     = 500000;
s32 KI_DEV_CHALLENGE_ROAD_RULE_TIME_MIN      = 15;
f32 KF_DEV_CHALLENGE_STUNT_COMBO_MIN         = 600.0f;     // 0x44160000

}

#undef CGS_ARTIST_FILE
