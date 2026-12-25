// ===================================================================================
// BrnProgression::Profile  -- the player's persisted progression record.
//   GameSource/Unity/../GameState/Progression/BrnProfile.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (the ASM is the spine; offsets/constants are
// proven there) + the DecFIGS DWARF (member names/types/order) + the LegacySrc idiom. The
// full byte-exact Profile layout lives in BrnProfile.h; every member here is reached BY NAME.
// ===================================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/Progression/BrnProfile.cpp"
#include "BrnProfile.h"
#include "GameSource/Network/network_defines.h"   // KU_ROAD_RULES_VERSION
#include "GameSource/Gui/SaveLoad/BrnGuiSaveLoadProfileDLC1.h"   // BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId (SplitArray DLC test)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h"
#include "GameShared/GameClasses/Network/Texture/CgsNetworkTexture.h"
#include "GameShared/GameClasses/Network/Utilities/CgsNetworkImageConverter.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint ([profile] selftest witness)
#include <string.h>   // memset / memcpy
#include <stdlib.h>   // getenv (the [profile] selftest gate)

// (the file-path array is the CGS_ARTIST_FILE macro above: one definition per path)



namespace BrnProgression
{

// The alias the original source (and every assert string) uses for the game-state IO namespace.
namespace GsmIO = BrnGameState::GameStateModuleIO;

// ------------------------------------------------------------------------------------
// ProfileEvent -- trivial record accessors (the X360 inlines all of these at their call
// sites; the bodies are attested by the open-coded forms: AddEvent's id/flags stores,
// DEBUG_ClearMedals' flag clear, and the GetMedalAchievedForEventWithID /
// GetTotalWinCount bit tests on the u16 flag word @ +4).
// ------------------------------------------------------------------------------------
// (Construct / GetID / GetFlags / SetFlags / IsFlagSet are header-inline.)

// EnableFlags / ClearFlags -- DWARF BrnProfile.h:328 / :332. Both are inlined at every console
// site: the discovery arm of GameStateModule::CheckIfPlayerIsAtJunctionWithAnEvent open-codes
// EnableFlags(E_FLAG_DISCOVERED) as `lhz r11, 4(r30) / ori r11, r11, 1 / sth r11, 4(r30)`
// (0x82390750..0x82390760), and ProgressionDebugComponent::DEBUG_ClearMedals @0x8235A168 uses
// the andi. form. Declared here since the odometer/drive-thru waves; bodied now that the
// discovery arm has a caller.
// (EnableFlags / ClearFlags are header-inline too.)

// Order of the PS3 line table (BrnProfile.cpp:49..58), expanded in AddCar (ARTIST 0x82366D00) and Profile::Construct (0x82370A04).
void CarData::Construct(CgsID lId)
{
    mId                          = lId;
    mbUnlockSequenceAlreadyShown = false;
    mfUnlockDeformedAmount       = 0.0f;
    mu8ColourIndex               = 0xFF;
    mu8PaletteIndex              = 0xFF;
    meUnlockType                 = E_UNLOCK_TYPE_UNLOCK;
}

// ------------------------------------------------------------------------------------
// CarData::SetColourIndex -- X360 0x82354890. Range-assert the index fits in a byte,
// then store the low byte to mu8ColourIndex (+0x08).
// ------------------------------------------------------------------------------------
void CarData::SetColourIndex(s32 liColour)
{
    CGS_ASSERT_AT((u32)liColour < 256,
        "luColourIndex < 256", CGS_ARTIST_FILE_BRNPROFILE, 1560 /* ARTIST 0x823548BC */);
    mu8ColourIndex = (u8)liColour;
}

// ------------------------------------------------------------------------------------
// CarData::SetPaletteIndex -- X360 0x823548F0. Range-assert the index fits in a byte,
// then store the low byte to mu8PaletteIndex (+0x09).
// ------------------------------------------------------------------------------------
void CarData::SetPaletteIndex(s32 liPalette)
{
    CGS_ASSERT_AT((u32)liPalette < 256,
        "luPaletteIndex < 256", CGS_ARTIST_FILE_BRNPROFILE, 1568 /* ARTIST 0x8235491C */);
    mu8PaletteIndex = (u8)liPalette;
}

// ------------------------------------------------------------------------------------
// RivalData::Construct -- initialise one rival record (X360 inlines this in AddRival:
// keep the two ids, zero everything else).
// ------------------------------------------------------------------------------------
void RivalData::Construct(CgsID lRivalId, CgsID lCarId)
{
    meState                      = E_STATE_LOCKED;
    miEventCount                 = 0;
    mRivalId                     = lRivalId;
    mCarId                       = lCarId;
    miTakedownFromCount          = 0;
    miVerticalTakedownFromCount  = 0;
    miTakedownToCount            = 0;
    miVerticalTakedownToCount    = 0;
    mbHasBeenHit                 = false;
    miEventMissingCount          = 0;
    miTakedownToInEventCount     = 0;
    miTakedownToInLastEventCount = 0;
}

// ARTIST 0x823708A8. Statement order and locals from the PS3 line table and DWARF (BrnProfile.cpp:94..265).
void Profile::Construct()
{
    u64 lu64RoadRulesUniqueID;
    s32 liStuntElementTypeIndex;
    s32 liCountyIndex;
    s32 liTakedownTypeIndex;
    s32 liCarIndex;
    s32 liCurrentCarType;
    s32 liGameModeType;
    BrnGameState::GameStateModuleIO::EImageGalleryType leImageType;
    CgsSystem::DateAndTime lDateAndTime;

    mCarPosition  = Vector3(0.0f, 0.0f, 0.0f);
    mCarDirection = Vector3(1.0f, 0.0f, 0.0f);
    mSpawnCarId   = 0;
    mSpawnWheelId = 0;

    macName[0]        = 0;
    miCarCount        = 0;
    miLiveryDataCount = 0;
    miRivalCount      = 0;
    miEventCount      = 0;
    mfDistanceDrivenOnline  = 0.0f;
    mfDistanceDrivenOffline = 0.0f;
    mfInCarTimePlayed       = 0.0f;
    mfRealTimePlayed        = 0.0f;
    miTotalTakedownCount               = 0;
    miTotalOnlineVerticleTakedownCount = 0;
    mi8CurrentProgressionRank                    = -2;
    mi8PowerParkingBestRating                    = 0;
    mi8PowerParkingBetweenOtherPlayersBestRating = 0;
    muMedalCountFromTheStart      = 0;

    muBestNewBurnoutChainScore    = 0;
    miCompletedBarrelRolls        = 0;
    mfCompletedAirSpinAngle       = 0.0f;
    mfCompletedHandbreakTurnAngle = 0.0f;
    mfCompletedDriftDistance      = 0.0f;
    mfOncomingDistance            = 0.0f;
    mfAirMaximum                  = 0.0f;
    miBestStuntRunScore           = 0;
    miHighestShowTimeScore        = 0;

    for (liTakedownTypeIndex = 0; liTakedownTypeIndex < 13; ++liTakedownTypeIndex)
    {
        maiTakedownTypeCounts[liTakedownTypeIndex] = 0;
    }

    for (liStuntElementTypeIndex = 0; liStuntElementTypeIndex < 3; ++liStuntElementTypeIndex)
    {
        maStuntElements[liStuntElementTypeIndex].Construct();
        for (liCountyIndex = 0; liCountyIndex < 5; ++liCountyIndex)
        {
            maaiStuntCountsByCounty[liStuntElementTypeIndex][liCountyIndex] = 0;
        }
    }

    for (liCarIndex = 0; liCarIndex < KI_MAX_PROFILE_CAR_COUNT; ++liCarIndex)
    {
        maCars[liCarIndex].Construct(0);
    }

    for (liCurrentCarType = 0; liCurrentCarType < 3; ++liCurrentCarType)
    {
        mafCarTypes[liCurrentCarType] = 0.0f;
    }

    for (liGameModeType = 0; liGameModeType < 10; ++liGameModeType)
    {
        maiWinsPerOfflineGameMode[liGameModeType]     = 0;
        maiRankWinsPerOfflineGameMode[liGameModeType] = 0;
        maiLossesPerOfflineGameMode[liGameModeType]   = 0;
    }

    maHasPlayerSeenTraining.Construct();
    ClearTrainingFlags();

    maFreeBurnChallengeData.Construct();
    mJunkYardsDriveThruSet.Construct();
    mBodyShopsDriveThruSet.Construct();
    mPaintShopsDriveThruSet.Construct();
    mGasStationsDriveThruSet.Construct();
    mCarParksDriveThruSet.Construct();

    memset(maChallengeData, 0, sizeof(maChallengeData));
    memset(maNetworkChallengeData, 0, sizeof(maNetworkChallengeData));
    muLastRoadRulesResetTime = KU_ROAD_RULES_VERSION;

    mabHitPropBitArray.Construct();
    mabHitPropBitArray.UnSetAll();

    mbOneHundredHudMessageViewed = false;
    miVersionNumber = KI_VERSION_NUMBER;

    memset(&mPlayerLicencePicture, 0, sizeof(mPlayerLicencePicture));
    memset(macPlayerLicenceTextureData, 0, sizeof(macPlayerLicenceTextureData));
    mbPlayerLicencePictureIsValid = false;

    for (leImageType = BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_START;
         leImageType < BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT; leImageType++)
    {
        maaMugshotInfo[leImageType].Construct();
        // A set bit is a free file id: AddMugshot 0x82370D70 takes the first, DeleteMugshot 0x82371018 gives it back.
        maAvailableMugshotFileIDs[leImageType].Construct();
        maAvailableMugshotFileIDs[leImageType].SetAll();
    }

    const s32 lNumberOfGameModes = 18;
    for (liGameModeType = 0; liGameModeType < lNumberOfGameModes; ++liGameModeType)
    {
        maGameModeTypeAmount[liGameModeType]                       = 0;
        maGameModeTypeAmountDiscovered[liGameModeType]             = 0;
        maGameModeTypeAmountCompleted[liGameModeType]              = 0;
        maGameModeTypeAmountCompletedSinceTheStart[liGameModeType] = 0;
    }

    mbSilverCarsUnlocked = false;
    mbGoldCarsUnlocked   = false;

    miNumOnlineRacesDone = 0;
    miNumMugshotsSent    = 0;
    miNumOnlineRacesWon  = 0;

    mDateLicenceIssued.SetLocal(true);
    mDateLicenceIssued.Clear();
    mDate100PercentCompleted.SetLocal(true);
    mDate100PercentCompleted.Clear();

    mb100PercentCompletionSequenceShown = false;
    mbIsNewProfile = true;
    mSeenTrophyAwardBitArray.Construct();
    miHighestNumberOfTakeDownsInRoadRage = 0;
    mbCreditsSequenceViewed = false;
    mSeenCompleteAllEventTypeArray.Construct();
    mfRedundantFloat4 = 0.0f;

    lDateAndTime.Update();
    lu64RoadRulesUniqueID = lDateAndTime.GetRawTimeValue();
    muRoadRulesIDLowBits  = static_cast<u32>(lu64RoadRulesUniqueID);
    muRoadRulesIDHighBits = static_cast<u32>(lu64RoadRulesUniqueID >> 32);

    mbHasUnlockedCredits              = false;
    mbHaveSet100PercentCompletedDate  = false;
    mbHaveSeenEliteCompletionSequence = false;
    mbRedundantBool4                  = false;

    maEventScoresToUpload.Construct();
    maTargetEventScores.Construct();
    mDeveloperChallengesCompleted.Construct();
}

// ====================================================================================
// Profile::AddCar  @ 0x82366C80
// Append a new owned-car record and pin its (initially self-) chosen livery.
// ====================================================================================
CarData* Profile::AddCar(CgsID lCarId, CarData::UnlockType leUnlockType)
{
    CGS_ASSERT_AT(miCarCount < KI_MAX_PROFILE_CAR_COUNT, "miCarCount < KI_MAX_PROFILE_CAR_COUNT", CGS_ARTIST_FILE, 560);

    CarData& lCar = maCars[miCarCount++];
    lCar.mfUnlockDeformedAmount       = 0.0f;
    lCar.mId                          = lCarId;
    lCar.mbUnlockSequenceAlreadyShown = false;
    lCar.mu8ColourIndex               = 0xFF;
    lCar.mu8PaletteIndex              = 0xFF;
    lCar.meUnlockType                 = leUnlockType;

    // The newly-added car is its own base livery to begin with.
    SetChosenLiveryIdForBaseCar(lCarId, lCarId);

    return &lCar;
}

// ====================================================================================
// Profile::AddEvent  @ 0x82359EB8
// Append a new discovered-event record (id + zero flags).
// ====================================================================================
ProfileEvent* Profile::AddEvent(u32 luEventID)
{
    CGS_ASSERT_AT(miEventCount < KI_MAX_EVENTS,
        "miEventCount < KI_MAX_EVENTS", CGS_ARTIST_FILE, 687 /* ARTIST 0x82359EE8 */);


    s32 liIndex = miEventCount;
    ProfileEvent& lEvent = maEvents[liIndex];
    ++miEventCount;

    lEvent.Construct(luEventID);   // X360 open-codes: id = luEventID, flags = 0
    return &lEvent;
}

// ====================================================================================
// Profile::FindEvent  (const + non-const)  -- DWARF BrnProfile.h:709 / :713
//
// The id->record lookup the console open-codes at every one of its four sites. Verbatim from
// UnlockToProgressionRank @0x8239DEDC (the shortest copy):
//     lwz  r9, 0x278(r3)          ; miEventCount
//     cmpwi r9, 0 / ble  -> miss  ; SIGNED zero-trip guard
//     addi r10, r3, 0x7080        ; &maEvents[0]
//   loop:
//     lwz  r8, 0(r10)             ; muEventID
//     cmplw r8, r4 / beq -> hit
//     addi r11, r11, 1 / addi r10, r10, 8 / cmpw r11, r9 / blt loop
// No assert on either end -- the console's callers fire their own ("lpProfileEvent",
// "lpEvent") on the NULL answer, which is why none is invented here.
// ====================================================================================
const ProfileEvent* Profile::FindEvent(u32 luEventID) const
{
    for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
    {
        if (maEvents[liIndex].GetID() == luEventID)
        {
            return &maEvents[liIndex];
        }
    }
    return 0;
}

ProfileEvent* Profile::FindEvent(u32 luEventID)
{
    // The X360 scan walks the mutable array; the const body is the identical instruction run,
    // so the non-const form delegates (the Profile::GetPlayerBaseDeformAmount precedent).
    return const_cast<ProfileEvent*>(
        static_cast<const Profile*>(this)->FindEvent(luEventID));
}

// ====================================================================================
// Profile::AddRival  @ 0x82359F40
// Append a new rival record (the two ids, everything else zeroed).
// ====================================================================================
RivalData* Profile::AddRival(CgsID lRivalId, CgsID lCarId)
{
    CGS_ASSERT_AT(miRivalCount < KI_MAX_RIVAL_COUNT - 1, "miRivalCount < KI_MAX_RIVAL_COUNT - 1", CGS_ARTIST_FILE, 729);

    s32 liIndex = miRivalCount;
    RivalData& lRival = maRivals[liIndex];
    ++miRivalCount;

    lRival.Construct(lRivalId, lCarId);
    return &lRival;
}

// ====================================================================================
// Profile::FindCar  @ 0x82359BF8
// Linear lookup of the owned-car record whose id == lCarId; NULL on miss.
// ====================================================================================
CarData* Profile::FindCar(CgsID lCarId)
{
    for (s32 liCarIndex = 0; liCarIndex < miCarCount; ++liCarIndex)     // DWARF :300
    {
        if (maCars[liCarIndex].mId == lCarId)
            return &maCars[liCarIndex];
    }
    return 0;
}

// DWARF BrnProfile.h:898 / BrnProfile.cpp:314: the const overload, the same loop. ARTIST holds one body
// (0x82359BF8) for both, folded.
const CarData* Profile::FindCar(CgsID lCarId) const
{
    for (s32 liCarIndex = 0; liCarIndex < miCarCount; ++liCarIndex)     // DWARF :316
    {
        if (maCars[liCarIndex].mId == lCarId)
            return &maCars[liCarIndex];
    }
    return 0;
}

// ====================================================================================
// Profile::FindRival  @ 0x82359C48
// Linear lookup of the rival record whose RIVAL id == lRivalId; NULL on miss.
// (asm 0x82359C5C ld r8,0(r10) compares mRivalId @+0, not mCarId @+8; AddRival stores
// lRivalId @+0. Corroborated by the sibling BrnProgressionData::FindRival(CgsID rivalId).)
// ====================================================================================
RivalData* Profile::FindRival(CgsID lRivalId)
{
    for (s32 liRivalIndex = 0; liRivalIndex < miRivalCount; ++liRivalIndex)   // DWARF :341
    {
        if (maRivals[liRivalIndex].mRivalId == lRivalId)
            return &maRivals[liRivalIndex];
    }
    return 0;
}

// DWARF BrnProfile.h:913 / BrnProfile.cpp:355: the const overload, the same loop. ARTIST holds one body
// (0x82359C48) for both, folded.
const RivalData* Profile::FindRival(CgsID lRivalId) const
{
    for (s32 liRivalIndex = 0; liRivalIndex < miRivalCount; ++liRivalIndex)   // DWARF :357
    {
        if (maRivals[liRivalIndex].mRivalId == lRivalId)
            return &maRivals[liRivalIndex];
    }
    return 0;
}

// ====================================================================================
// Profile::GetChosenLiveryDataForBaseCar  @ 0x82359DC8
// The livery record keyed on lBaseCarId, or NULL.
// ====================================================================================
LiveryData* Profile::GetChosenLiveryDataForBaseCar(CgsID lBaseCarId)
{
    for (s32 liIndex = 0; liIndex < miLiveryDataCount; ++liIndex)         // DWARF :517
    {
        if (maLiveryChoices[liIndex].mBaseCarId == lBaseCarId)
            return &maLiveryChoices[liIndex];
    }
    return 0;
}

// ====================================================================================
// Profile::GetChosenLiveryIdForBaseCar  @ 0x82359D70
// The saved livery-variant id for lBaseCarId; falls back to lBaseCarId itself on miss.
// ====================================================================================
CgsID Profile::GetChosenLiveryIdForBaseCar(CgsID lBaseCarId) const
{
    for (s32 liIndex = 0; liIndex < miLiveryDataCount; ++liIndex)
    {
        if (maLiveryChoices[liIndex].mBaseCarId == lBaseCarId)
            return maLiveryChoices[liIndex].mChosenLiveryCarId;
    }
    return lBaseCarId;
}

// ====================================================================================
// Profile::SetChosenLiveryIdForBaseCar  @ 0x82359C90
// Pin (or overwrite) the chosen livery for lBaseCarId. If the base car already had a
// livery record, overwrite it in place (and keep its distance-driven); otherwise append a
// new record (distance-driven reset to 0). The slot count is left unchanged on overwrite.
// ====================================================================================
void Profile::SetChosenLiveryIdForBaseCar(CgsID lBaseCarId, CgsID lChosenLiveryId)
{
    bool lbIsNewlyAdded = true;
    s32  liIndex        = 0;

    if (miLiveryDataCount > 0)
    {
        for (liIndex = 0; liIndex < miLiveryDataCount; ++liIndex)
        {
            if (maLiveryChoices[liIndex].mBaseCarId == lBaseCarId)
            {
                // Found an existing record: not newly added. The X360 decrements the count
                // here so the unconditional ++ at the end leaves it net-unchanged.
                lbIsNewlyAdded = false;
                --miLiveryDataCount;
                break;
            }
        }

        CGS_ASSERT_AT(liIndex < KI_MAX_PROFILE_CAR_COUNT, "liIndex < KI_MAX_PROFILE_CAR_COUNT", CGS_ARTIST_FILE, 601);
    }

    maLiveryChoices[liIndex].mBaseCarId        = lBaseCarId;
    maLiveryChoices[liIndex].mChosenLiveryCarId = lChosenLiveryId;
    if (lbIsNewlyAdded)
        maLiveryChoices[liIndex].mfDistanceDriven = 0.0f;

    ++miLiveryDataCount;
}

// ====================================================================================
// Profile::SetCarUnlockAlreadyShown  @ 0x82359E18
// Mark the owned-car record for lCarId as having had its unlock sequence shown.
// ====================================================================================
void Profile::SetCarUnlockAlreadyShown(CgsID lCarId)
{
    CarData* lpCarData = FindCar(lCarId);

    CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 671);
    lpCarData->SetUnlockSequenceAlreadyShown();
}

// ====================================================================================
// Profile::SetBestStuntStats  @ 0x82359FD8
// Raise each best-stunt stat to the new value if larger (X360 only writes on improvement).
// NOTE: the X360 lays these four out as miOncomingDistance(int)+three floats at +588..+600,
// reached by name as mfOncomingDistance/mfAirMaximum/miHighestShowTimeScore/miBestStuntRunScore
// here would be WRONG -- they are the dedicated best-stunt members miCompletedBarrelRolls +
// the three mfCompleted* stats; that is exactly what the +588/+592/+596/+600 stores hit.
// ====================================================================================
void Profile::SetBestStuntStats(s32 liCompletedBarrelRolls, f32 lfCompletedAirSpinAngle,
                                f32 lfCompletedHandbreakTurnAngle, f32 lfCompletedDriftDistance)
{
    if (miCompletedBarrelRolls < liCompletedBarrelRolls)
        miCompletedBarrelRolls = liCompletedBarrelRolls;

    if (mfCompletedAirSpinAngle < lfCompletedAirSpinAngle)
        mfCompletedAirSpinAngle = lfCompletedAirSpinAngle;

    if (mfCompletedHandbreakTurnAngle < lfCompletedHandbreakTurnAngle)
        mfCompletedHandbreakTurnAngle = lfCompletedHandbreakTurnAngle;

    if (mfCompletedDriftDistance < lfCompletedDriftDistance)
        mfCompletedDriftDistance = lfCompletedDriftDistance;
}

// Profile::GetMedalCountFromTheStart is header-inline (BrnProfile.h; DWARF BrnProfile.h:1021, no .cpp entry).

// [tut-ticker] Profile::ClearTrainingFlags is header-inline (BrnProfile.h): the X360 inlines it into
// TrainingManager::DEBUG_ClearTrainingFlags @0x82366050 as four zero `std`s over
// profile+117952..117983 (v8[14744..14747] = 0); no out-of-line symbol exists.

// ====================================================================================
// Profile::GetLicenceIssuedDate  @ 0x8235A0B8
// Copy out the licence-issued date (returned by value).
// ====================================================================================
CgsSystem::DateAndTime Profile::GetLicenceIssuedDate() const
{
    return mDateLicenceIssued;
}

// ====================================================================================
// Profile::SetLicenceIssuedDateAsNow  @ 0x8235A0E0
// Stamp the licence-issued date with "now".
// ====================================================================================
void Profile::SetLicenceIssuedDateAsNow()
{
    mDateLicenceIssued.Update();
}

// ====================================================================================
// Profile::Get100PercentCompletedDate  @ 0x8235A0F0
// Copy out the 100%-completed date (returned by value).
// ====================================================================================
CgsSystem::DateAndTime Profile::Get100PercentCompletedDate() const
{
    return mDate100PercentCompleted;
}

// ====================================================================================
// Completion-sequence flags (trivial getters/setters).
// ====================================================================================
bool Profile::GetSeen100PercentCompletionSequence() const   // 0x8235A118
{
    return mb100PercentCompletionSequenceShown;
}

void Profile::SetSeen100PercentCompletionSequence()         // 0x8235A128
{
    mb100PercentCompletionSequenceShown = true;
}

bool Profile::GetSeenEliteCompletionSequence() const        // 0x8235A140
{
    return mbHaveSeenEliteCompletionSequence;
}

void Profile::SetSeenEliteCompletionSequence()              // 0x8235A150
{
    mbHaveSeenEliteCompletionSequence = true;
}

// ====================================================================================
// Profile::DEBUG_ClearMedals  @ 0x8235A168
// DEBUG: clear every event's flag word and the per-game-mode rank-win/loss arrays.
// ====================================================================================
void Profile::DEBUG_ClearMedals()
{
    for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
        maEvents[liIndex].SetFlags(0);

    // The X360 zeroes two interleaved 10-entry arrays here: the rank-win array (+0x1FC/508)
    // and the win array 0x28 bytes before it (+0x1D4/468).
    for (s32 liModeIndex = 0; liModeIndex < 10; ++liModeIndex)
    {
        maiWinsPerOfflineGameMode[liModeIndex]     = 0;
        maiRankWinsPerOfflineGameMode[liModeIndex] = 0;
    }
}

// ====================================================================================
// Profile::GetNumMugshots  @ 0x82366DA0
// The live count of one mugshot gallery.
// ====================================================================================
s32 Profile::GetNumMugshots(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType)
{
    CGS_ASSERT_AT(leMugshotType < BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT, "leMugshotType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 979);

    return maaMugshotInfo[leMugshotType].GetLength();
}

// ====================================================================================
// Profile::GetNumAllMugshots  @ 0x82366D28
// The total live count across all five mugshot galleries.
// ====================================================================================
s32 Profile::GetNumAllMugshots()
{
    s32 liTotal = 0;
    for (s32 liIndex = 0; liIndex < BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT; ++liIndex)
        liTotal += maaMugshotInfo[liIndex].GetLength();
    return liTotal;
}

// ====================================================================================
// Profile::SetPlayerLicencePicture  @ 0x8235A020
// Build the player's licence-picture texture from a freshly captured network image:
// prepare a DXT1 NetworkTexture over the embedded 9600-byte buffer, then convert the new
// image into it and flag the picture valid.
// ====================================================================================
void Profile::SetPlayerLicencePicture(const CgsNetwork::NetworkTexture* lpNewPlayerImage)
{
    CGS_ASSERT_AT(lpNewPlayerImage,
        "lpNewPlayerImage", CGS_ARTIST_FILE, 1273 /* ARTIST 0x8235A044 */);

    mPlayerLicencePicture.Construct();
    mPlayerLicencePicture.Prepare(&macPlayerLicenceTextureData[0],
                                  KI_PLAYERLICENCEPICTURE_TEXTURESIZEINBYTES,
                                  KI_PLAYERLICENCEPICTURE_WIDTH,
                                  KI_PLAYERLICENCEPICTURE_HEIGHT,
                                  renderengine::PIXELFORMAT_DXT1);

    CgsNetwork::NetworkImageConverter lConverter;
    lConverter.Convert(lpNewPlayerImage, &mPlayerLicencePicture);

    mbPlayerLicencePictureIsValid = true;
}

// ====================================================================================
// MugshotInfo::Construct  (DWARF BrnProfile.h:365; X360-INLINED into both of AddMugshot's
// Append paths -- the six stack stores at 0x82370F30..0x82370F84 / 0x82370FA8..0x82370FF8).
// ====================================================================================
void MugshotInfo::Construct(UniquePlayerID lUniquePlayerID, CgsSystem::DateAndTime lCaptureDate,
                            BrnWorld::WorldRegion lWorldRegion, u16 lu16FileID)
{
    mUniquePlayerID = lUniquePlayerID;   // +0x00, the r5/r6/r7 doubleword triple
    mCaptureDate    = lCaptureDate;      // +0x18 (12 bytes)
    mWorldRegion    = lWorldRegion;      // +0x24 (`std r23`)
    miNumCaptures   = 1;                 // +0x2C (`stw r7`(1) / `li r11,1 ; stw`)
    mu16FileID      = lu16FileID;        // +0x30 (`sth`)
    mbLocked        = false;             // +0x32 (`stb r24`(0))
}

// ====================================================================================
// MugshotInfo -- the named sub-block getters BrnGameStateImageManagerBase builds its
// type-290 "image info" wire record from. See the NAME NOTE in BrnProfile.h: three of
// these names were minted from the offsets that TU saw moved, before the DWARF member
// list was attached; the bodies below say which member each one actually reads.
// ====================================================================================
MugshotInfo::UniquePlayerIDImage MugshotInfo::GetUniquePlayerID() const
{
    // The 16-byte PlayerName base, moved as the two opaque qwords the wire record carries.
    UniquePlayerIDImage lImage;
    memcpy(&lImage, &mUniquePlayerID.macName[0], sizeof(lImage));
    return lImage;
}
s32 MugshotInfo::GetImageWord0() const    { return mCaptureDate.IsLocal() ? 1 : 0; }      // +0x18
s32 MugshotInfo::GetImageWord1() const                                                    // +0x1C
{
    return static_cast<s32>(static_cast<u32>(mCaptureDate.GetRawTimeValue()));
}
s32 MugshotInfo::GetImageWord2() const                                                    // +0x20
{
    return static_cast<s32>(static_cast<u32>(mCaptureDate.GetRawTimeValue() >> 32));
}
u64 MugshotInfo::GetDateTaken() const                                                     // +0x24
{
    // mWorldRegion's 8 bytes, in the console's big-endian qword order (county then district).
    return (static_cast<u64>(static_cast<u32>(mWorldRegion.GetCounty())) << 32)
         |  static_cast<u64>(static_cast<u32>(mWorldRegion.GetDistrict()));
}
s32 MugshotInfo::GetImageWord2C() const { return miNumCaptures; }                          // +0x2C
s32 MugshotInfo::GetFileID() const     { return static_cast<s32>(mu16FileID); }            // +0x30 (lhz == zero-extended)
u8  MugshotInfo::GetLockedFlag() const { return mbLocked ? 1u : 0u; }                      // +0x32

// ====================================================================================
// Profile::AddMugshot  @ 0x82370D70
// Add (or replace the oldest non-locked) mugshot in gallery leMugshotType and return the
// FILE ID it was given (1000*type + bit index), or -1 when the gallery is full of locked
// photos. The X360 claims the first AVAILABLE (== set) bit of the gallery's file-id bit
// array and clears it; if none is available it asserts the gallery is full, evicts the
// first non-locked record and reuses that record's file id.
//
// ⭐ [progression wave 2026-09-06, lane profile] this body used to be a stated partial: it
// claimed a file id with the bit polarity INVERTED (first CLEAR bit, then SetBit) and never
// appended a record at all, because MugshotInfo was an opaque 56-byte pad. Both are fixed --
// the record is real now (MugshotInfo::Construct above) and the polarity is the console's
// (`GetFirstNonZeroBit` + `andc`, see Profile::Construct).
// Hex-Rays suffered a local-allocation failure on this function; the asm is the spine.
// ====================================================================================
s32 Profile::AddMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, MugshotInfo::UniquePlayerID lUniqueID,
                        CgsSystem::DateAndTime lDateTaken, BrnWorld::WorldRegion lRegion)
{
    CGS_ASSERT_AT(leMugshotType != BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT, "leMugshotType != GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 758);  // X360 BrnProfile.cpp:758

    // DWARF BrnProfile.cpp:626 / :627.
    MugshotInfo lMugshotInfoToAdd;
    s32 liFileID = maAvailableMugshotFileIDs[leMugshotType].GetFirstNonZeroBit();

    if (liFileID != CgsContainers::BitArray<20u>::KI_INVALID_BITINDEX)
    {
        maAvailableMugshotFileIDs[leMugshotType].UnSetBit(static_cast<u32>(liFileID));

        // The file id is namespaced per gallery (ARTIST 0x82370F08 mulli 0x3E8).
        liFileID += leMugshotType * 1000;
        lMugshotInfoToAdd.Construct(lUniqueID, lDateTaken, lRegion, static_cast<u16>(liFileID));
        maaMugshotInfo[leMugshotType].Append(lMugshotInfoToAdd);
    }
    else
    {
        // No file id left: the gallery must be full (X360 BrnProfile.cpp:784). The first record that is not locked goes,
        // and its file id is used again (0x82370E84..0x82371008).
        CGS_ASSERT_AT(maaMugshotInfo[leMugshotType].IsFull(), "maaMugshotInfo[leMugshotType].IsFull()", CGS_ARTIST_FILE, 784);

        for (s32 liMugshotIndex = 0; liMugshotIndex < static_cast<s32>(maaMugshotInfo[leMugshotType].GetLength()); ++liMugshotIndex)
        {
            MugshotInfo* lpMugshotInfo = &maaMugshotInfo[leMugshotType][liMugshotIndex];
            if (!lpMugshotInfo->mbLocked)
            {
                liFileID = lpMugshotInfo->mu16FileID;
                maaMugshotInfo[leMugshotType].Erase(static_cast<u32>(liMugshotIndex));
                lMugshotInfoToAdd.Construct(lUniqueID, lDateTaken, lRegion, static_cast<u16>(liFileID));
                maaMugshotInfo[leMugshotType].Append(lMugshotInfoToAdd);
                break;
            }
        }
    }

    return liFileID;
}

// ====================================================================================
// Profile::GetMugshotInfo  @ 0x82371290
// The leMugshotType'th gallery's liImageIndex'th record, or NULL when the index is past the
// gallery's live count. The X360 range-asserts the gallery type, then reads the count word
// (whose own "Array used before Construct/Clear was called" assert is Array::GetLength's) and
// SIGNED-compares the index against it before calling Array<MugshotInfo,20>::GetItem.
// ====================================================================================
MugshotInfo* Profile::GetMugshotInfo(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liImageIndex)
{
    CGS_ASSERT_AT(leMugshotType < BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT, "leMugshotType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 999);  // X360 BrnProfile.cpp:999

    if (liImageIndex < static_cast<s32>(maaMugshotInfo[leMugshotType].GetLength()))
    {
        return &maaMugshotInfo[leMugshotType][static_cast<u32>(liImageIndex)];
    }
    return NULL;
}

// ====================================================================================
// Profile::LockOrUnlockMugshot  @ 0x823711C0
// Toggle one record's "locked for deletion" flag. Returns true when the index named a live
// record, false when it did not. The X360 computes `!flag` as `cntlzw ; extrwi ..,1,26`.
// ARTIST 0x82371250 and 0x82371260 fetch the read and write records separately.
// ====================================================================================
bool Profile::LockOrUnlockMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liImageIndex)
{
    CGS_ASSERT_AT(leMugshotType < BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT, "leMugshotType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 926);  // X360 BrnProfile.cpp:926

    CgsContainers::Array<MugshotInfo, 20u>& lrGallery = maaMugshotInfo[leMugshotType];
    if (liImageIndex < static_cast<s32>(lrGallery.GetLength()))
    {
        const MugshotInfo& lrSource = lrGallery.GetItem(static_cast<u32>(liImageIndex));
        MugshotInfo& lrDestination = lrGallery.GetItem(static_cast<u32>(liImageIndex));
        lrDestination.mbLocked = !lrSource.mbLocked;
        return true;
    }

    return false;
}

// ====================================================================================
// Profile::DeleteMugshot  @ 0x82371018
// Remove one gallery record and hand its file id back to the gallery's available-id bit
// array. Returns the freed file id, or -1 when the index is out of range or the record is
// LOCKED. The bit index is the file id with the gallery's 1000-per-type namespace removed.
// ====================================================================================
s32 Profile::DeleteMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liImageIndex)
{
    CGS_ASSERT_AT(leMugshotType < BrnGameState::GameStateModuleIO::E_IMAGE_GALLERY_TYPE_COUNT, "leMugshotType < GsmIO::E_IMAGE_GALLERY_TYPE_COUNT", CGS_ARTIST_FILE, 836);  // X360 BrnProfile.cpp:836

    s32 liFileID = -1;                                             // X360 `li r27, -1`

    CgsContainers::Array<MugshotInfo, 20u>& lrGallery = maaMugshotInfo[leMugshotType];
    if (liImageIndex < static_cast<s32>(lrGallery.GetLength()))
    {
        MugshotInfo& lrInfo = lrGallery.GetItem(static_cast<u32>(liImageIndex));
        if (!lrInfo.mbLocked)                                      // X360 `lbz 0x32 ; bne -> out`
        {
            liFileID = static_cast<s32>(lrInfo.mu16FileID);        // X360 `lhz 0x30` (zero-extended)
            lrGallery.Erase(static_cast<u32>(liImageIndex));

            const u32 luNewlyAvailableID = static_cast<u32>(liFileID - 1000 * leMugshotType);
            CgsContainers::BitArray<20>& lrAvailableIDs = maAvailableMugshotFileIDs[leMugshotType];
            lrAvailableIDs.SetBit(luNewlyAvailableID);
        }
    }

    return liFileID;
}

// ====================================================================================
// Profile::AddDriveThru  @ 0x82374DB8
// Record a discovered drive-thru of the given category. When the category's set reaches
// its capacity, return the corresponding trophy type. Car parks record discovery
// without awarding a trophy.
// ====================================================================================
TrophyUnlockData::UnlockType Profile::AddDriveThru(CgsID lId, BrnTrigger::GenericRegion::Type leType)
{
    switch (leType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        mJunkYardsDriveThruSet.Insert(lId);
        if (mJunkYardsDriveThruSet.GetLength() == 5)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_JUNKYARDS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        mBodyShopsDriveThruSet.Insert(lId);
        if (mBodyShopsDriveThruSet.GetLength() == 11)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_BODYSHOPS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        mPaintShopsDriveThruSet.Insert(lId);
        if (mPaintShopsDriveThruSet.GetLength() == 5)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_PAINTSHOPS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        mGasStationsDriveThruSet.Insert(lId);
        if (mGasStationsDriveThruSet.GetLength() == 14)
            return TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_GASSTATIONS;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        mCarParksDriveThruSet.Insert(lId);
        return TrophyUnlockData::E_UNLOCKTYPE_NONE;

    default:
        CGS_FAIL_STREAM_AT("We must know what type of drive through this is! Right now we don't\n",
                             CGS_ARTIST_FILE_BRNPROFILE, 2436);
        break;
    }

    return TrophyUnlockData::E_UNLOCKTYPE_NONE;
}

// ====================================================================================
// Profile::IsDriveThruDiscoverd  @ 0x8236ABA8   [sic -- the console's own spelling]
// The read twin of AddDriveThru: has this id already been recorded in its category's set?
// Same five-case switch over the drive-thru GenericRegion types, each arm a Set::Contains
// on the SAME set AddDriveThru inserts into (asm jump table @0x8236ABC0: case 0 ->
// this+42520, 1 -> +42712, 2 -> +42568, 3 -> +42664, 4 -> +42832 -- exactly the five
// members below), and the same streamed assert (BrnProfile.h:2587) on any other type.
//
// SIGNATURE from the MANGLED NAME, not the Hex-Rays render: the export decompiles as a
// ten-argument mess because the 32-bit PPC ABI passes the 64-bit CgsID in a register PAIR
// and Hex-Rays folded `this` into the high half of its `a1` (`HIDWORD(a1) + 42520` IS
// `this + 42520`). The link-time mangled form is
// `IsDriveThruDiscoverd(unsigned __int64, BrnTrigger::GenericRegion::Type) const`, which
// matches the header declaration; the switch is on the TYPE, the id is what Contains tests.
// ====================================================================================
bool Profile::IsDriveThruDiscoverd(CgsID lId, BrnTrigger::GenericRegion::Type leType) const
{
    switch (leType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        return mJunkYardsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        return mBodyShopsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        return mPaintShopsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        return mGasStationsDriveThruSet.Contains(lId);

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        return mCarParksDriveThruSet.Contains(lId);

    default:
        CGS_FAIL_STREAM_AT("We must know what type of drive through this is! Right now we don't\n",
                             CGS_ARTIST_FILE_BRNPROFILE, 2587);
        break;
    }

    return false;   // X360 `result = 0` on the assert arm
}

// ====================================================================================
// Profile::GetNumDriveThrusDiscovered  @ 0x823619F8
// How many of that category have been found -- the same five-case switch, each arm a
// Set::GetLength on the same set (asm jump table @0x82361A20: case 0 -> this+42520 via
// Set<CgsID,5>::GetLength, 1 -> +42712 (14), 2 -> +42568 (11), 3 -> +42664 (5),
// 4 -> +42832 (11)); the default arm streams the same assert (BrnProfile.h:2538) and
// returns 0. The capacities the jump table's GetLength instantiations name are exactly the
// five declared set widths, which is what pins each arm to its member.
// ====================================================================================
s32 Profile::GetNumDriveThrusDiscovered(BrnTrigger::GenericRegion::Type leType) const
{
    switch (leType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        return static_cast<s32>(mJunkYardsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        return static_cast<s32>(mBodyShopsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        return static_cast<s32>(mPaintShopsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        return static_cast<s32>(mGasStationsDriveThruSet.GetLength());

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        return static_cast<s32>(mCarParksDriveThruSet.GetLength());

    default:
        CGS_FAIL_STREAM_AT("We must know what type of drive through this is! Right now we don't\n",
                             CGS_ARTIST_FILE_BRNPROFILE, 2538);
        break;
    }

    return 0;   // X360 `result = 0` on the assert arm
}

// ====================================================================================
// THE THREE CALLER-NAMED ALIASES DriveThruManager::UnlockCarChallengeForCar NEEDS.
//
// ⚠️⚠️ NONE OF THESE THREE NAMES IS IN THE BINARY OR IN THE DWARF. The DecFIGS
// declaration of BrnProgression::ProfileEvent (BrnProfile.h:293) has EXACTLY seven methods --
// Construct, GetID, GetFlags, SetFlags, IsFlagSet, EnableFlags, ClearFlags -- and no IsFound
// or SetFound; Profile has no IncrementNumDiscoveredEvents and no FindProfileEventByRaceEventId.
// The X360 open-codes all of them INSIDE UnlockCarChallengeForCar @0x82386840, and the
// already-committed reconstruction of that caller spelled each open-coded run as a named
// method. They are bodied here -- as thin, documented forwards onto the DWARF-attested methods
// that own the same stores -- because a mounted caller with no callee is an LNK2019 and a
// duplicated second scan/second bit-poke would be a real ODR-shaped fork of the same state.
// ⭐ RETIRE-WHEN the caller is rewritten onto the attested names; the header note at
// BrnProfile.h:495 says the same thing from the declaration side.
//
// ASM, @0x823869F4..0x82386A50, the whole run these three cover:
//     lhz    r11, 4(r31)              ; muFlags
//     clrlwi r10, r11, 31             ; r10 = muFlags & 1                 -> IsFound()
//     cmplwi cr6, r10, 0 / bne  -> skip
//     li     r11, 1
//     rlwimi r10, r11, 0,31,15        ; r10 = (muFlags & ~1) | 1          -> SetFound(true)
//     sth    r10, 4(r31)
//     li     r11, 5                   ; E_MODE_BURNING_ROUTE
//     lwz    r10, 0x950(r22)          ; mpProgressionManager
//     lwz    r11, 0x244(r10)          ; ProgressionManager + 580
//     addi   r11, r11, 1
//     stw    r11, 0x244(r10)          ; ++   (a 32-bit word)
// ====================================================================================
bool ProfileEvent::IsFound() const
{
    // `muFlags & 1` -- bit 0 IS E_FLAG_DISCOVERED, so this is IsFlagSet, nothing more.
    return IsFlagSet(E_FLAG_DISCOVERED);
}

void ProfileEvent::SetFound(bool lbFound)
{
    // `rlwimi r10, r11, 0,31,15` inserts bit 0 of r11 into r10 and leaves bits 1..15 alone:
    // a SET when the inserted bit is 1, a CLEAR when it is 0. The console's only call site
    // passes 1, so only the Enable arm is exercised by the binary; the Clear arm is the same
    // instruction with r11 == 0 and is spelled with the attested ClearFlags.
    if (lbFound)
    {
        EnableFlags(E_FLAG_DISCOVERED);
    }
    else
    {
        ClearFlags(E_FLAG_DISCOVERED);
    }
}

// ====================================================================================
// ⛔ Profile::IncrementNumDiscoveredEvents -- DELETED 2026-08-27 (drive-thru link-closure wave).
//
// ⭐⭐ THE NAME WAS WRONG AND THE ASM SAID SO. It was never a generic "one more event found"
// counter: the target is a FIXED word, ProgressionManager+0x244 == Profile+212, and
// 212 == 192 + 4*5 -- element FIVE of maGameModeTypeAmountDiscovered, whose owner is the
// DWARF-attested Profile::AddGameModeTypeToDiscovered @0x82354AA0 (`++v3[a2 + 48]`, i.e.
// `++*(Profile + 192 + 4*type)`). The compiler folded 192 + 4*5 into the constant 0x244, which
// is what made the call look like an anonymous increment.
// ⚠️ PRECISION FIX to the note this replaces: the corroborating `li r11, 5` @0x82386A38 is
// FOUR instructions earlier, not two, and it is consumed by `stw r11, var_88` @0x82386A44 --
// the record's meGameModeType at rec+0x18 -- NOT by the 0x244 access, which reloads r11 from
// `lwz r11, 0x244(r10)` @0x82386A48. That makes it INDEPENDENT corroboration rather than the
// same operand: the arm writes mode 5 into the action AND bumps discovered-counter 5, and
// 5 == GameStateModuleIO::E_MODE_BURNING_ROUTE is exactly what UnlockCarChallengeForCar
// unlocks. The sibling discovery arm in GameStateModule_gSR_00.cpp:395 makes the same call with
// the mode read from the event instead of folded, and already spells it
// AddGameModeTypeToDiscovered -- which is now what the drive-thru arm spells too.
// ====================================================================================

// ====================================================================================
// Profile::FindProfileEventByRaceEventId
//
// The SAME linear scan as the DWARF-attested Profile::FindEvent(u32) above -- count word at
// +0x278, base at +0x7080, 8-byte stride, first record whose muEventID matches, NULL on miss.
// The X360 run at 0x82386988..0x823869B4 is instruction-for-instruction the one FindEvent's
// banner already quotes from UnlockToProgressionRank.
//
// ⚠️ THE WIDENED KEY IS THE CALLER'S, NOT THE BINARY'S. The mangled name the link demands is
// `...FindProfileEventByRaceEventId(unsigned __int64)`, but the console compare is a 32-bit
// `cmplw` of maEvents[i].muEventID against `lwz r11, 0(r30)` == EventJunction::muID, a u32
// field of a 16-byte record with no 64-bit member anywhere in it. So the u64 parameter is a
// widening introduced when the caller was reconstructed, and the narrowing back to the u32 the
// record actually stores happens HERE, once, in the open -- not silently inside a compare.
// ====================================================================================
ProfileEvent* Profile::FindProfileEventByRaceEventId(CgsID lEventId)
{
    return FindEvent(static_cast<u32>(lEventId));
}

// ====================================================================================
// Profile::AreAllDriveThrusCompleted  @ 0x82361870
// True when every drive-thru category's set is full (the X360 short-circuits in this
// exact order: junk yards, body shops, paint shops, gas stations, car parks).
// ====================================================================================
bool Profile::AreAllDriveThrusCompleted()
{
    // ARTIST 0x82361938..0x82361940 writes a literal true or false to the return register.
    if (mJunkYardsDriveThruSet.GetLength()   == 5  &&
        mBodyShopsDriveThruSet.GetLength()   == 11 &&
        mPaintShopsDriveThruSet.GetLength()  == 5  &&
        mGasStationsDriveThruSet.GetLength() == 14 &&
        mCarParksDriveThruSet.GetLength()    == 11)
    {
        return true;
    }
    return false;
}

// ====================================================================================
// Profile::GetDiscoveredEventsCount  (DWARF BrnProfile.cpp:1006, h:1108)
// How many profile events carry E_FLAG_DISCOVERED. ARTIST keeps no out-of-line copy: ComputeCompletionPercentage
// expands the walk twice (0x8238A528..0x8238A548 and 0x8238A568..0x8238A588: record flags `lhz 0x7084`, stride 8,
// `clrlwi 31`), the record read without GetEvent's range assert. Locals: DWARF liIndex / liDiscoveredCount and
// lpEvent inside the loop.
// ====================================================================================
s32 Profile::GetDiscoveredEventsCount() const
{
    s32 liDiscoveredCount = 0;
    for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
    {
        const ProfileEvent* lpEvent = &maEvents[liIndex];
        if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_DISCOVERED))
        {
            ++liDiscoveredCount;
        }
    }
    return liDiscoveredCount;
}

// ====================================================================================
// Profile::GetDriveThrusFound  @ 0x82361778
// Total discovered drive-thrus across the four TROPHY categories -- the X360 sums junk
// yards + body shops + paint shops + gas stations and deliberately EXCLUDES car parks.
// ====================================================================================
s32 Profile::GetDriveThrusFound() const
{
    return static_cast<s32>(mJunkYardsDriveThruSet.GetLength() +
                            mBodyShopsDriveThruSet.GetLength() +
                            mPaintShopsDriveThruSet.GetLength() +
                            mGasStationsDriveThruSet.GetLength());
}

// Profile::AddGameModeTypeToTotals (DWARF BrnProfile.h:751, inlined @0x82366628) is header-inline now: BrnProfile.h.

// ====================================================================================
// Profile::AddGameModeTypeCompleted  @ 0x82354B10
// Bump the completed (and completed-since-the-start) tallies for one game-mode type.
// ====================================================================================
void Profile::AddGameModeTypeCompleted(GsmIO::EGameModeType lEGameModeType)
{
    CGS_ASSERT_AT(lEGameModeType > GsmIO::E_MODE_NONE,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2091 /* ARTIST 0x82354B3C */);


    ++maGameModeTypeAmountCompleted[lEGameModeType];
    ++maGameModeTypeAmountCompletedSinceTheStart[lEGameModeType];
}

// ====================================================================================
// Profile::AddGameModeTypeToDiscovered  @ 0x82354AA0
// Bump the discovered tally for one game-mode type.
// ====================================================================================
void Profile::AddGameModeTypeToDiscovered(GsmIO::EGameModeType lEGameModeType)
{
    CGS_ASSERT_AT(lEGameModeType > GsmIO::E_MODE_NONE,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2064 /* ARTIST 0x82354ACC */);


    ++maGameModeTypeAmountDiscovered[lEGameModeType];
}

// ====================================================================================
// Profile::GetGameModeTypeAmount  @ 0x82354A38
// ====================================================================================
s32 Profile::GetGameModeTypeAmount(GsmIO::EGameModeType lEGameModeType) const
{
    CGS_ASSERT_AT(lEGameModeType > GsmIO::E_MODE_NONE,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2055 /* ARTIST 0x82354A64 */);


    return maGameModeTypeAmount[lEGameModeType];
}

// ====================================================================================
// Profile::GetGameModeTypeDiscovered  @ 0x8240E940
// ====================================================================================
s32 Profile::GetGameModeTypeDiscovered(GsmIO::EGameModeType lEGameModeType) const
{
    CGS_ASSERT_AT(lEGameModeType > GsmIO::E_MODE_NONE,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2072 /* ARTIST 0x8240E96C */);


    return maGameModeTypeAmountDiscovered[lEGameModeType];
}

// ====================================================================================
// Profile::AddWinForGameMode  @ 0x82354C80
// Bump both the win and the rank-win tallies for one OFFLINE game-mode.
// ====================================================================================
void Profile::AddWinForGameMode(GsmIO::EGameModeType leGameModeType)
{
    CGS_ASSERT_AT((leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT) && (leGameModeType > GsmIO::E_MODE_NONE),
        "( leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT ) && ( leGameModeType > GsmIO::E_MODE_NONE )",
            CGS_ARTIST_FILE_BRNPROFILE, 2294 /* ARTIST 0x82354CB4 */);


    ++maiWinsPerOfflineGameMode[leGameModeType];
    ++maiRankWinsPerOfflineGameMode[leGameModeType];
}

// ====================================================================================
// Profile::AddLossForGameMode  @ 0x8230FB20
// Bump the loss tally for one OFFLINE game-mode, clamping the result to at least 1
// (the X360 re-stores 1 when the incremented word compares < 1 -- overflow guard).
// ====================================================================================
void Profile::AddLossForGameMode(GsmIO::EGameModeType leGameModeType)
{
    CGS_ASSERT_AT((leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT) && (leGameModeType > GsmIO::E_MODE_NONE),
        "( leGameModeType < GsmIO::E_MODE_OFFLINE_COUNT ) && ( leGameModeType > GsmIO::E_MODE_NONE )",
            CGS_ARTIST_FILE_BRNPROFILE, 2303 /* ARTIST 0x8230FB54 */);


    ++maiLossesPerOfflineGameMode[leGameModeType];
    if (maiLossesPerOfflineGameMode[leGameModeType] < 1)
        maiLossesPerOfflineGameMode[leGameModeType] = 1;
}

// Profile::GetNumLossesForGameMode (ARTIST 0x8230FAB0) is header-inline in BrnProfile.h.

// ====================================================================================
// Profile::AddTakedown  @ 0x82354C00
// Bump the total takedown count and the per-type tally.
// ====================================================================================
void Profile::AddTakedown(BrnGameState::ETakedownType leTakedownType)
{
    CGS_ASSERT_AT(leTakedownType > BrnGameState::E_TAKEDOWN_NONE,
        "leTakedownType > BrnGameState::E_TAKEDOWN_NONE",
            CGS_ARTIST_FILE_BRNPROFILE, 2285 /* ARTIST 0x82354C2C */);


    ++miTotalTakedownCount;
    ++maiTakedownTypeCounts[leTakedownType];
}

// ====================================================================================
// Profile::AddStuntElement  @ 0x8236AB00
// Record one completed stunt element. If the element was not already recorded and the
// county is valid, bump the per-county tally first; then insert into the type's set
// (Set<>::Insert is a no-op on a duplicate).
// ====================================================================================
void Profile::AddStuntElement(BrnGameState::StuntElementType leStuntElementType, CgsID lId,
                              BrnWorld::ECounty leCounty)
{
    CGS_ASSERT_AT(leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT,
               "leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 2328);

    // ARTIST 0x8236AB4C copies the key for Find, while Insert uses the argument slot.
    const CgsID lStuntID = lId;
    if (maStuntElements[leStuntElementType].Find(lStuntID) == CgsContainers::Set<CgsID, 512u>::KU_INVALID &&
        leCounty < BrnWorld::E_COUNTY_VALID_COUNT)
    {
        ++maaiStuntCountsByCounty[leStuntElementType][leCounty];
    }

    maStuntElements[leStuntElementType].Insert(lId);
}

// ====================================================================================
// Profile::IsStuntElementDone  @ 0x823619B0
// True when the stunt element is already in its type's completed set.
// ====================================================================================
bool Profile::IsStuntElementDone(BrnGameState::StuntElementType leStuntElementType, CgsID lId) const
{
    return maStuntElements[leStuntElementType].Find(lId) != CgsContainers::Set<CgsID, 512u>::KU_INVALID;
}

// ====================================================================================
// Profile::GetStuntElementCount  @ 0x82361950
// Live count of one stunt-element set (no type-range assert on the X360).
// ====================================================================================
s32 Profile::GetStuntElementCount(BrnGameState::StuntElementType leStuntElementType) const
{
    return static_cast<s32>(maStuntElements[leStuntElementType].GetLength());
}

// ====================================================================================
// Profile::GetStuntElementCountByCounty  @ 0x82354D10
// The per-county tally for one stunt-element type (s16 slot, sign-extended on return).
// ====================================================================================
s32 Profile::GetStuntElementCountByCounty(BrnGameState::StuntElementType leStuntElementType,
                                          BrnWorld::ECounty leCounty) const
{
    CGS_ASSERT_AT(leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT,
        "leStuntElementType < BrnGameState::E_STUNT_ELEMENT_TYPE_COUNT",
            CGS_ARTIST_FILE_BRNPROFILE, 2487 /* ARTIST 0x82354D40 */);

    CGS_ASSERT_AT(leCounty < BrnWorld::E_COUNTY_VALID_COUNT,
        "leCounty < BrnWorld::E_COUNTY_VALID_COUNT",
            CGS_ARTIST_FILE_BRNPROFILE, 2488 /* ARTIST 0x82354D64 */);


    return maaiStuntCountsByCounty[leStuntElementType][leCounty];
}

// ====================================================================================
// Profile::GetCarData  @ 0x82354950 -- the const overload is header-inline now (BrnProfile.h:1923
// in ARTIST's assert, DWARF BrnProfile.h:462); the non-const overload (already committed in the
// declaration set) keeps its out-of-line body.
// ====================================================================================
CarData* Profile::GetCarData(s32 liCarIndex)
{
    CGS_ASSERT_AT(liCarIndex >= 0 && liCarIndex < miCarCount,
               "liCarIndex >= 0 && liCarIndex < miCarCount", CGS_ARTIST_FILE_BRNPROFILE, 1923);

    return &maCars[liCarIndex];
}

// ====================================================================================
// Profile::GetTotalCarsToShutDown  @ 0x823549D0
// Count the rivals still in the E_STATE_UNLOCKED(1) state (the X360 walks all 64 rival
// records, 4-way unrolled, testing meState @ +0x10 == 1).
// ====================================================================================
s32 Profile::GetTotalCarsToShutDown() const
{
    s32 liTotal = 0;
    for (s32 liIndex = 0; liIndex < KI_MAX_RIVAL_COUNT; ++liIndex)
    {
        if (maRivals[liIndex].meState == RivalData::E_STATE_UNLOCKED)
            ++liTotal;
    }
    return liTotal;
}


// ====================================================================================
// Profile::GetMedalAchievedForEventWithID  @ 0x82354EB0
// The medal earned for the event with the given id: 0 (gold) when the rank-win flag is
// set, 1 (silver) for a non-rank win, 2 (bronze) for a special-event win, -1 when the
// event is unknown or unwon.
// ====================================================================================
s32 Profile::GetMedalAchievedForEventWithID(s32 liEventID) const
{
    for (s32 liIndex = 0; liIndex < miEventCount; ++liIndex)
    {
        const ProfileEvent& lEvent = maEvents[liIndex];
        if (lEvent.GetID() == static_cast<u32>(liEventID))
        {
            if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_RANK_WIN))
                return 0;
            if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_NON_RANK_WIN))
                return 1;
            if (lEvent.IsFlagSet(ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE))
                return 2;
            break;
        }
    }
    return -1;
}

// Profile::GetPlayerBaseDeformAmount (0x8230FBA8) is header-inline now: see BrnProfile.h.

// ====================================================================================
// Profile::RepairUnlockedVehicle  @ 0x82361EB0
// Clear the stored deform/damage of the just-repaired owned car (the X360 inlines the
// FindCar loop, asserts the record exists, then zeroes the deform amount @ +0x0C).
// ====================================================================================
void Profile::RepairUnlockedVehicle(CgsID lCarId)
{
    CarData* lpCarData = FindCar(lCarId);

    CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE_BRNPROFILE, 3154);  // ARTIST 0x82361F1C..0x82361F28
    lpCarData->mfUnlockDeformedAmount = 0.0f;
}

// ====================================================================================
// Profile::RecordPropHit  @ 0x82361C48
// Set the hit bit for one prop (bit index = 600 * zone + prop) in the 300000-bit prop
// bit array. ARTIST checks both coordinates, then the computed BitArray index.
// ====================================================================================
void Profile::RecordPropHit(s32 liZoneIndex, s32 liPropIndex)
{
    CGS_ASSERT_STREAM_AT(liZoneIndex < 500, "Zone Index: " << liZoneIndex << " Prop index: " << liPropIndex << "\n",
                         CGS_ARTIST_FILE_BRNPROFILE, 3137);
    CGS_ASSERT_STREAM_AT(liPropIndex < 600, "Zone Index: " << liZoneIndex << " Prop index: " << liPropIndex << "\n",
                         CGS_ARTIST_FILE_BRNPROFILE, 3138);

    const u32 luBitIndex = static_cast<u32>(600 * liZoneIndex + liPropIndex);
    HitPropsBitArray& lrHitProps = mabHitPropBitArray;
    lrHitProps.SetBit(luBitIndex);
}

// ====================================================================================
// Profile::GetSeenAllEventTypeWonMessage  @ 0x82361F58
// Reads the persisted completion-message flag for an authored race-event mode.
// ====================================================================================
bool Profile::GetSeenAllEventTypeWonMessage(RaceEventData::EModeType leModeType) const
{
    CGS_ASSERT_AT(leModeType > RaceEventData::E_MODE_INVALID, "leModeType > RaceEventData::E_MODE_INVALID", CGS_ARTIST_FILE_BRNPROFILE, 3320);   // :3320
    CGS_ASSERT_AT(leModeType < RaceEventData::E_MODE_COUNT, "leModeType < RaceEventData::E_MODE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3321);     // :3321
    const u32 luIndex = static_cast<u32>(leModeType);

    return mSeenCompleteAllEventTypeArray.IsBitSet(luIndex);
}

// ====================================================================================
// Profile::SetSeenAllEventTypeWonMessage  @ 0x823620A8
// ====================================================================================
void Profile::SetSeenAllEventTypeWonMessage(RaceEventData::EModeType leModeType)
{
    CGS_ASSERT_AT(leModeType > RaceEventData::E_MODE_INVALID, "leModeType > RaceEventData::E_MODE_INVALID", CGS_ARTIST_FILE_BRNPROFILE, 3336);   // :3336
    CGS_ASSERT_AT(leModeType < RaceEventData::E_MODE_COUNT, "leModeType < RaceEventData::E_MODE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3337);     // :3337
    CgsContainers::BitArray<6u>& lrFlags = mSeenCompleteAllEventTypeArray;
    const u32 luIndex = static_cast<u32>(leModeType);

    lrFlags.SetBit(luIndex);
}

// ====================================================================================
// Profile::GetSeenTrophyUnlockSequence  @ 0x82475A30
// Reads the persisted unlock-sequence flag for the supplied trophy.
// ====================================================================================
bool Profile::GetSeenTrophyUnlockSequence(TrophyUnlockData::UnlockType leUnlockType) const
{
    CGS_ASSERT_AT(leUnlockType > TrophyUnlockData::E_UNLOCKTYPE_NONE, "leUnlockType > BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 3287);  // :3287
    CGS_ASSERT_AT(leUnlockType < TrophyUnlockData::E_UNLOCKTYPE_COUNT, "leUnlockType < BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3288); // :3288
    const u32 luIndex = static_cast<u32>(leUnlockType);

    return mSeenTrophyAwardBitArray.IsBitSet(luIndex);
}

// ====================================================================================
// Profile::SetSeenTrophyUnlockSequence  @ 0x824BAA30
// ====================================================================================
void Profile::SetSeenTrophyUnlockSequence(TrophyUnlockData::UnlockType leUnlockType)
{
    CGS_ASSERT_AT(leUnlockType > TrophyUnlockData::E_UNLOCKTYPE_NONE, "leUnlockType > BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 3303);  // :3303
    CGS_ASSERT_AT(leUnlockType < TrophyUnlockData::E_UNLOCKTYPE_COUNT, "leUnlockType < BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 3304); // :3304
    CgsContainers::BitArray<35u>& lrFlags = mSeenTrophyAwardBitArray;
    const u32 luIndex = static_cast<u32>(leUnlockType);

    lrFlags.SetBit(luIndex);
}

// ====================================================================================
// Profile::SetTrainingAlreadySeen  @ 0x82361B20
// Mark one training tip as seen in the 256-bit training bit array.
// ====================================================================================
void Profile::SetTrainingAlreadySeen(ETrainingType leTrainingType)
{
    CGS_ASSERT_AT(leTrainingType >= 0 && leTrainingType < E_TRAINING_TYPE_COUNT,
               "leTrainingType >= 0 && leTrainingType < E_TRAINING_TYPE_COUNT", CGS_ARTIST_FILE_BRNPROFILE, 2761);  // :2761
    CgsContainers::BitArray<256u>& lrFlags = maHasPlayerSeenTraining;
    const u32 luIndex = static_cast<u32>(leTrainingType);

    lrFlags.SetBit(luIndex);
}

// ====================================================================================
// Profile::IsDeveloperChallengeComplete   (declared BrnProfile.h:611)
//
// The read twin of SetDeveloperChallengeComplete below. It has NO out-of-line symbol in the
// ARTIST image -- every call site folds it inline -- so the body is recovered from those folds.
// The clearest is BrnGameState::DeveloperChallengeManager::OnEventWin @0x8238DB10, which folds it
// FIVE times, once per challenge it can trip (0x8238DC00, 0x8238DCA4, 0x8238DD70, 0x8238DF38,
// 0x8238DFD8). Each fold is byte-identical apart from the mask:
//
//     lwz     r11, 0xA4(this)        ; mpProgressionManager
//     add     r11, r11, 0x1D970      ; + 121200
//     ld      r11, 0(r11)            ; the ONE 64-bit bit field, loaded whole
//     cmpldi  r11, 0 ; beq -> result = 0
//     rlwinm  r11, r11, 0,<b>,<b>    ; isolate the challenge's bit in the low word
//     cmpldi  r11, 0 ; result = (bit != 0)
//
// 121200 is the SAME slot SetDeveloperChallengeComplete writes: that function reaches the array
// as `this + 0x20000 - 0x2800` == Profile+0x1D800 (asm 0x82362330), and DeveloperChallengeManager
// holds the ProgressionManager, whose embedded Profile starts at +0x170 (the manager's own
// `addic. r11, r11, 0x170` GetProfile() assert) -- 0x170 + 0x1D800 == 0x1D970 exactly.
// The five masks decode straight onto the five challenge indices the same function then passes to
// SetChallengeCompleted, which pins index == bit number:
//     rlwinm 0,23,23 -> 1<<8  -> li r4,8      rlwinm 0,22,22 -> 1<<9  -> li r4,9
//     rlwinm 0,17,17 -> 1<<14 -> li r4,0xE    rlwinm 0,28,28 -> 1<<3  -> li r4,3
//     rlwinm 0,27,27 -> 1<<4  -> li r4,4
// so the body is FastBitArray<15>::IsBitSet(liChallengeIndex) and nothing else. The console's
// "whole field != 0" pre-test in front of the mask is the compiler's own fast reject on a
// single-field array (a set bit implies a non-zero field); it changes no result.
//
// NO range assert is reproduced: unlike the Set twin, not one of the five folds emits the
// "Out of range developer challnge" assert pair, and every fold has a constant index, so there is
// no evidence either way about a guard the compiler would have folded away. Inventing one would be
// inventing behaviour; the caller-side indices are the enum's own.
// ====================================================================================
bool Profile::IsDeveloperChallengeComplete(s32 liChallengeIndex) const
{
    return mDeveloperChallengesCompleted.IsBitSet(static_cast<u32>(liChallengeIndex));
}

// ====================================================================================
// Profile::SetDeveloperChallengeComplete  @ 0x823621F0
// Set one developer-challenge-completed bit. The two range asserts stream "Out of range
// developer challnge<i>.\n" ('challnge' typo is X360 rodata); the third is the
// FastBitArray SetBit guard (CgsFastBitArray.h:431). 15 == GsmIO::E_DEVELOPER_CHALLENGE_COUNT.
// ====================================================================================
void Profile::SetDeveloperChallengeComplete(s32 liChallengeIndex)
{
    // ARTIST 0x82362240 / 0x823622BC: StrStream over gpcMessageBuffer, "Out of range developer challnge" (0x8202D8B0),
    // operator<<(s32), ".\n" (0x8202D8D0), FireAssert in BrnProfile.h (0x82021EEC) lines 0xD42 / 0xD43. The
    // FastBitArray::SetBit guard (CgsFastBitArray.h:431) is the inlined assert of SetBit below.
    CGS_ASSERT_STREAM_AT(liChallengeIndex >= 0, "Out of range developer challnge" << liChallengeIndex << ".\n",
                         "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 3394);
    CGS_ASSERT_STREAM_AT(liChallengeIndex < 15, "Out of range developer challnge" << liChallengeIndex << ".\n",
                         "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h", 3395);

    mDeveloperChallengesCompleted.SetBit(static_cast<u32>(liChallengeIndex));
}

// ====================================================================================
// Profile::GetTargetEvent  @ 0x82371458
// The target-event-score record for the given event id, or NULL (the X360 re-reads the
// checked live count every iteration -- the Array<>::GetLength constructed-assert,
// CgsArray.h:336, fires from the loop guard).
// ====================================================================================
const BrnGameState::GameStateModuleIO::TargetEventScore* Profile::GetTargetEvent(CgsID lEventId) const
{
    for (u32 luIndex = 0; luIndex < maTargetEventScores.GetLength(); ++luIndex)
    {
        if (lEventId == maTargetEventScores[luIndex].mEventId)
            return &maTargetEventScores[luIndex];
    }
    return 0;
}

// ====================================================================================
// Profile::SetTargetEventScore  @ 0x823714F8
// Store (or overwrite) the target score for one event: find the record by id, reserve a
// fresh slot when absent (asserting the reserve succeeded), then fill the record --
// event id @ +0x18, score @ +0x20, and the 24-byte by-value head block wholesale.
// ====================================================================================
void Profile::SetTargetEventScore(BrnGameState::GameStateModuleIO::TargetEventScore::OpaqueHead lHead,
                                  CgsID lEventId, s32 liScore)
{
    BrnGameState::GameStateModuleIO::TargetEventScore* lpTargetEventScore = 0;

    for (u32 luIndex = 0; luIndex < maTargetEventScores.GetLength(); ++luIndex)
    {
        if (lEventId == maTargetEventScores[luIndex].mEventId)
        {
            lpTargetEventScore = &maTargetEventScores[luIndex];
            break;
        }
    }

    if (!lpTargetEventScore)
    {
        lpTargetEventScore = maTargetEventScores.AddNew();
        CGS_ASSERT_AT(lpTargetEventScore, "lpTargetEventScore", CGS_ARTIST_FILE, 1604);   // BrnProfile.cpp:1604
    }

    lpTargetEventScore->mEventId = lEventId;
    lpTargetEventScore->miScore  = liScore;
    lpTargetEventScore->mHead    = lHead;
}

// ====================================================================================
// Profile::RemoveTargetEventScore  @ 0x82371600
// Drop the target-event-score record for one event (unordered EraseFast); the streamed
// "doesn't exist" assert fires when the id is unknown.
// ====================================================================================
void Profile::RemoveTargetEventScore(CgsID lEventId)
{
    u32 luIndex = 0;
    while (luIndex < maTargetEventScores.GetLength() &&
           lEventId != maTargetEventScores[luIndex].mEventId)
    {
        ++luIndex;
    }

    if (luIndex < maTargetEventScores.GetLength())
    {
        maTargetEventScores.EraseFast(luIndex);
    }
    else
    {
        CGS_FAIL_STREAM_AT("Tried to remove an event target that doesn't exist\n", CGS_ARTIST_FILE, 1641);
    }
}

// ====================================================================================
// Profile::SetEventScoreToUpload  @ 0x82371740
// Queue (or better) the player's score for one leaderboard event. Burning Route (mode 5)
// scores are times -- keep the LOWER; Stunt Attack (mode 7) scores are points -- keep the
// HIGHER; any other mode fires the streamed "without leaderboard" assert and overwrites.
// A missing record reserves a fresh slot (asserting the reserve succeeded).
// ====================================================================================
void Profile::SetEventScoreToUpload(CgsID lEventId, s32 liScore, GsmIO::EGameModeType leGameMode)
{
    BrnNetwork::LocalEventScoreUploadData* lpEventScoreToUpload = 0;

    for (u32 luIndex = 0; luIndex < maEventScoresToUpload.GetLength(); ++luIndex)
    {
        if (lEventId == maEventScoresToUpload[luIndex].mu64EventID)
        {
            lpEventScoreToUpload = &maEventScoresToUpload[luIndex];
            switch (leGameMode)
            {
            default:
                CGS_FAIL_STREAM_AT(
                    "Trying to set score to upload for event without leaderboard: "
                        << static_cast<s32>(leGameMode) << "\n",
                    CGS_ARTIST_FILE, 1698);
                break;

            case GsmIO::E_MODE_STUNT_ATTACK:
                if (liScore <= lpEventScoreToUpload->miScore)
                {
                    return;
                }
                break;

            case GsmIO::E_MODE_BURNING_ROUTE:
                if (liScore >= lpEventScoreToUpload->miScore)
                {
                    return;
                }
                break;
            }
            break;
        }
    }

    if (!lpEventScoreToUpload)
    {
        lpEventScoreToUpload = maEventScoresToUpload.AddNew();
        CGS_ASSERT_AT(lpEventScoreToUpload, "lpEventScoreToUpload", CGS_ARTIST_FILE, 1714);   // BrnProfile.cpp:1714
    }

    lpEventScoreToUpload->mu64EventID = lEventId;
    lpEventScoreToUpload->miScore     = liScore;
    lpEventScoreToUpload->meGameMode  = static_cast<s32>(leGameMode);
}

// ====================================================================================
// Profile::RemoveEventScoreToUpload  @ 0x823718F0
// Drop the pending upload record for one event (unordered EraseFast); the streamed
// "doesn't exist" assert fires when the id is unknown.
// ====================================================================================
void Profile::RemoveEventScoreToUpload(CgsID lEventId)
{
    u32 luIndex = 0;
    while (luIndex < maEventScoresToUpload.GetLength() &&
           lEventId != maEventScoresToUpload[luIndex].mu64EventID)
    {
        ++luIndex;
    }

    if (luIndex < maEventScoresToUpload.GetLength())
    {
        maEventScoresToUpload.EraseFast(luIndex);
    }
    else
    {
        CGS_FAIL_STREAM_AT("Tried to remove an upload event score that doesn't exist\n", CGS_ARTIST_FILE, 1751);
    }
}

// ====================================================================================
// SplitArray<TSrc, TDst>  -- Profile::Serialise save-image splitters.
//
// Four explicit specialisations, one per X360 body. Each walks the live progression array
// and copies every record verbatim into either the base-game run (lpBase) or the DLC run
// (lpDlc), preserving order; the DLC run is capped at liMaxDlcCount. The id-keyed records
// (Car/Livery/Rival) classify a record as DLC via ProfileDLC1::IsDLCCarId (the packed 64-bit
// id at record +0); events classify by an id threshold. De-optimised from the X360 (which
// open-codes the per-record copies); each arm assigns the whole record (0x18 / 0x18 / 0x38 / 0x08).
// ====================================================================================

// ------------------------------------------------------------------------------------
// SplitArray<CarData, BrnGuiSaveLoad::CarData>  @ 0x823696F0
// ------------------------------------------------------------------------------------
template<>
void SplitArray<CarData, BrnGuiSaveLoad::CarData>(
        s32 liCount, CarData* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::CarData* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::CarData* lpDlc, s32 liMaxDlcCount)
{
    s32 liBaseIndex = 0;
    s32 liDlcIndex  = 0;

    for (s32 liIndex = 0; liIndex < liCount; ++liIndex)
    {
        const CarData* lpItem = &lpSrc[liIndex];
        if (BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId(lpItem->mId))
        {
            CGS_ASSERT_AT(liDlcIndex < liMaxDlcCount, "liDLCIndex < liMaxDlcCount", CGS_ARTIST_FILE, 56);   // BrnProfile.cpp:56
            lpDlc[liDlcIndex] = *reinterpret_cast<const BrnGuiSaveLoad::CarData*>(lpItem);
            ++liDlcIndex;
        }
        else
        {
            lpBase[liBaseIndex] = *reinterpret_cast<const BrnGuiSaveLoad::CarData*>(lpItem);
            ++liBaseIndex;
        }
    }

    lriBaseCount = liBaseIndex;
    lriDlcCount  = liDlcIndex;
}

// ------------------------------------------------------------------------------------
// SplitArray<LiveryData, BrnGuiSaveLoad::LiveryData>  @ 0x823697C0
// Identical structure to the CarData body (0x18 stride); the DLC test reads the record's id
// at +0, which for a LiveryData record is mBaseCarId.
// ------------------------------------------------------------------------------------
template<>
void SplitArray<LiveryData, BrnGuiSaveLoad::LiveryData>(
        s32 liCount, LiveryData* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::LiveryData* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::LiveryData* lpDlc, s32 liMaxDlcCount)
{
    s32 liBaseIndex = 0;
    s32 liDlcIndex  = 0;

    for (s32 liIndex = 0; liIndex < liCount; ++liIndex)
    {
        const LiveryData* lpItem = &lpSrc[liIndex];
        if (BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId(lpItem->mBaseCarId))
        {
            CGS_ASSERT_AT(liDlcIndex < liMaxDlcCount, "liDLCIndex < liMaxDlcCount", CGS_ARTIST_FILE, 56);   // BrnProfile.cpp:56
            lpDlc[liDlcIndex] = *reinterpret_cast<const BrnGuiSaveLoad::LiveryData*>(lpItem);
            ++liDlcIndex;
        }
        else
        {
            lpBase[liBaseIndex] = *reinterpret_cast<const BrnGuiSaveLoad::LiveryData*>(lpItem);
            ++liBaseIndex;
        }
    }

    lriBaseCount = liBaseIndex;
    lriDlcCount  = liDlcIndex;
}

// ------------------------------------------------------------------------------------
// SplitArray<RivalData, BrnGuiSaveLoad::RivalData>  @ 0x82369890
// 0x38 stride (seven-qword copy). The DLC test reads the record's id at +0 (mRivalId).
// ------------------------------------------------------------------------------------
template<>
void SplitArray<RivalData, BrnGuiSaveLoad::RivalData>(
        s32 liCount, RivalData* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::RivalData* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::RivalData* lpDlc, s32 liMaxDlcCount)
{
    s32 liBaseIndex = 0;
    s32 liDlcIndex  = 0;

    for (s32 liIndex = 0; liIndex < liCount; ++liIndex)
    {
        const RivalData* lpItem = &lpSrc[liIndex];
        if (BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId(lpItem->mRivalId))
        {
            CGS_ASSERT_AT(liDlcIndex < liMaxDlcCount, "liDLCIndex < liMaxDlcCount", CGS_ARTIST_FILE, 56);   // BrnProfile.cpp:56
            lpDlc[liDlcIndex] = *reinterpret_cast<const BrnGuiSaveLoad::RivalData*>(lpItem);
            ++liDlcIndex;
        }
        else
        {
            lpBase[liBaseIndex] = *reinterpret_cast<const BrnGuiSaveLoad::RivalData*>(lpItem);
            ++liBaseIndex;
        }
    }

    lriBaseCount = liBaseIndex;
    lriDlcCount  = liDlcIndex;
}

// ------------------------------------------------------------------------------------
// SplitArray<ProfileEvent, BrnGuiSaveLoad::ProfileEvent>  @ 0x82369988
// 0x08 stride (two-dword copy). Events are NOT classified via IsDLCCarId: a base-game event
// has an id <= 0x975E0, anything larger is a DLC event (the X360 inlines the compare on the
// event id at +0, 0x823699D8). Only the DLC branch bounds-checks.
// ------------------------------------------------------------------------------------
template<>
void SplitArray<ProfileEvent, BrnGuiSaveLoad::ProfileEvent>(
        s32 liCount, ProfileEvent* lpSrc,
        s32& lriBaseCount, BrnGuiSaveLoad::ProfileEvent* lpBase,
        s32& lriDlcCount,  BrnGuiSaveLoad::ProfileEvent* lpDlc, s32 liMaxDlcCount)
{
    s32 liBaseIndex = 0;
    s32 liDlcIndex  = 0;

    for (s32 liIndex = 0; liIndex < liCount; ++liIndex)
    {
        const ProfileEvent* lpItem = &lpSrc[liIndex];
        if (lpItem->GetID() > 0x975E0u)
        {
            CGS_ASSERT_AT(liDlcIndex < liMaxDlcCount, "liDLCIndex < liMaxDlcCount", CGS_ARTIST_FILE, 56);   // BrnProfile.cpp:56
            lpDlc[liDlcIndex] = *reinterpret_cast<const BrnGuiSaveLoad::ProfileEvent*>(lpItem);
            ++liDlcIndex;
        }
        else
        {
            lpBase[liBaseIndex] = *reinterpret_cast<const BrnGuiSaveLoad::ProfileEvent*>(lpItem);
            ++liBaseIndex;
        }
    }

    lriBaseCount = liBaseIndex;
    lriDlcCount  = liDlcIndex;
}

// ------------------------------------------------------------------------------------
// Profile::SetChosenLiveryIdForBaseCar (single-CgsID form)
//
// ⚠️⚠️ SIGNATURE DISCREPANCY, RECORDED NOT PAPERED OVER. This overload is what the CONSOLE
// actually calls: EnterJunkyard @0x82398508 ends
//     Profile::SetChosenLiveryIdForBaseCar(mpProgressionManager + 368, <the one CgsID>)
// and the callee @0x82359C90 reconstructs a SINGLE 64-bit value from its argument halves
// (`v5 = __PAIR64__(a3, a2)`). The repo's OTHER overload -- SetChosenLiveryIdForBaseCar(CgsID,
// CgsID), bodied in this file and attributed to that same 0x82359C90 -- therefore has one
// argument too many for the address it claims. Do NOT assume the two-arg body is faithful;
// it needs its own look. Until then this form forwards with base == chosen, which is what the
// two-arg body's own in-file caller (line ~307) already does and what "pin the chosen livery to
// the base car" means.
// ------------------------------------------------------------------------------------
void Profile::SetChosenLiveryIdForBaseCar(CgsID lBaseCarId)
{
    SetChosenLiveryIdForBaseCar(lBaseCarId, lBaseCarId);
}

// ------------------------------------------------------------------------------------
// Profile::SetRoadRuleNetworkHighScores  (callee of ProgressionManager::SetRoadRuleNetworkHighScores
// @0x82311430) -- wholesale copy of the 64-entry ChallengeHighScoreEntry table into
// maNetworkChallengeData (Profile+96472). X360 XMemCpy size 3584 == 64 * 56.
// ------------------------------------------------------------------------------------
void Profile::SetRoadRuleNetworkHighScores(const BrnStreetData::ChallengeHighScoreEntry* lpaChallengeHighScores)
{
    CGS_ASSERT_AT(lpaChallengeHighScores, "lpaChallengeHighScores", CGS_ARTIST_FILE_BRNPROFILE, 2958);
    CgsCore::MemCpy(maNetworkChallengeData, lpaChallengeHighScores, sizeof(maNetworkChallengeData));
}

// ------------------------------------------------------------------------------------
// Profile::SetRoadRuleChallengeData  (callee of ProgressionManager::SetRoadRuleChallengeData)
// -- wholesale copy of the 64-entry ChallengePlayerScoreEntry table into maChallengeData
// (Profile+100056). X360 XMemCpy size 2560 == 64 * 40.
// ------------------------------------------------------------------------------------
void Profile::SetRoadRuleChallengeData(const BrnStreetData::ChallengePlayerScoreEntry* lpaChallengeScores)
{
    CGS_ASSERT_AT(lpaChallengeScores, "lpaChallengeScores", CGS_ARTIST_FILE_BRNPROFILE, 2976);
    CgsCore::MemCpy(maChallengeData, lpaChallengeScores, sizeof(maChallengeData));
}

// ====================================================================================
// Profile::HasPlayerCompletedFreeburnChallenge  @ 0x82371338
// A one-line forwarder: `addis r3,r3,1 / addi r3,r3,-0x5850` == this + 42928 ==
// maFreeBurnChallengeData, `std r4, arg_18` == the 64-bit CgsID spilled so its ADDRESS can be
// handed to Array<CgsID,2000>::Contains (which takes a const T&), then a tail call.
// Callers: ChallengeManager::CheckForOnlineChallengeUnlocks / ::OnProfileLoaded / ::EndChallenge
// and ChallengeManagerDebugComponent::CompleteAllChallenges.
// ====================================================================================
bool Profile::HasPlayerCompletedFreeburnChallenge(CgsID lChallengeID) const
{
    return maFreeBurnChallengeData.Contains(lChallengeID);
}

// ====================================================================================
// Profile::CompleteFreeburnChallenge  @ 0x82371368
// Record one freeburn challenge as complete and return the array's NEW live length.
//   if (Contains(id)) assert("Trying to mark a freeburn challenge as complete twice",
//                            BrnProfile.cpp:1122)      -- an assert, NOT a guard: the console
//                                                         Appends the duplicate anyway.
//   Append(id)
//   return maFreeBurnChallengeData.GetLength()          -- `lwz r11, 0x3E80(r28)`, the count word
//                                                         after the 2000 8-byte elements, with
//                                                         Array::GetLength's own -1-sentinel
//                                                         assert (CgsArray.h:336) in front of it.
// The X360 streams the duplicate message through the assert message buffer; per project
// convention the dynamic message collapses to the static CGS_ASSERT string.
// ====================================================================================
u32 Profile::CompleteFreeburnChallenge(CgsID lChallengeID)
{
    CGS_ASSERT_STREAM_AT(!maFreeBurnChallengeData.Contains(lChallengeID),
                         "Trying to mark a freeburn challenge as complete twice", CGS_ARTIST_FILE, 1122);

    maFreeBurnChallengeData.Append(lChallengeID);

    return maFreeBurnChallengeData.GetLength();
}

// ====================================================================================
// Profile::GetGameModeTypeCompletedAmountSinceTheStart  @ 0x82354B98
// `if (mode <= -1) assert("lEGameModeType > GsmIO::E_MODE_NONE", BrnProfile.h:2108);`
// then `return *(4 * (mode + 84) + this)` == maGameModeTypeAmountCompletedSinceTheStart[mode]
// (base +336 == 84 * 4). Its one caller is ProgressionManager::OnEventFinishUpdateProfile
// @0x823A0040, which compares it against GetGameModeTypeAmount to decide the
// "every event of this mode is completed" trophy.
// ====================================================================================
s32 Profile::GetGameModeTypeCompletedAmountSinceTheStart(GsmIO::EGameModeType lEGameModeType) const
{
    CGS_ASSERT_AT(lEGameModeType > -1,
        "lEGameModeType > GsmIO::E_MODE_NONE", CGS_ARTIST_FILE_BRNPROFILE, 2108 /* ARTIST 0x82354BC4 */);


    return maGameModeTypeAmountCompletedSinceTheStart[lEGameModeType];
}

   // anonymous namespace

} // namespace BrnProgression

// The save-image codec. BrnGuiSaveLoad::Profile is the layout the profile had before the DLC,
// BrnGuiSaveLoad::ProfileDLC1 what the DLC added; both functions copy member for member. No debug
// data lists either function.
#include "GameSource/Gui/SaveLoad/BrnGuiSaveLoadProfile.h"       // BrnGuiSaveLoad::Profile
#include "GameSource/Gui/SaveLoad/BrnGuiSaveLoadProfileDLC1.h"   // BrnGuiSaveLoad::ProfileDLC1
#include <string.h>   // memset / memcpy

namespace BrnProgression
{

// DWARF BrnProfile.cpp:1103 (ByteCopy) and :1111 (ByteClear), the helpers of UpgradeFrom: whole objects as bytes.
template<typename TDestination, typename TSource>
inline void ByteCopy(TDestination& lrDestination, const TSource& lrSource)
{
    CGS_STATIC_ASSERT((sizeof(TDestination) == sizeof(TSource)), "a byte copy between two sizes");
    memcpy(&lrDestination, &lrSource, sizeof(TDestination));
}

template<typename T>
inline void ByteClear(T& lrObject, unsigned char lu8Value)
{
    memset(&lrObject, lu8Value, sizeof(T));
}

// ARTIST 0x8237C1F0. A DLC record goes to the DLC image, so that a game without the DLC loads only
// content it owns. The upgrade table renumbers the hit-prop bits between two versions of the world.
void Profile::Serialise(BrnGuiSaveLoad::Profile* lpProfile,
                        const ProfileUpgradeTable* lpUpgrade,
                        BrnGuiSaveLoad::ProfileDLC1* lpProfileDLC1)
{
    ByteClear(*lpProfile, 0);
    ByteClear(*lpProfileDLC1, 0);

    lpProfile->miVersionNumber = BrnGuiSaveLoad::Profile::E_PROFILE_CURRENT_VERSION_NUMBER;
    ByteCopy(lpProfile->macName, macName);
    ByteCopy(lpProfile->mCarPosition, mCarPosition);
    ByteCopy(lpProfile->mCarDirection, mCarDirection);

    // A DLC car is saved in the DLC image only; the base image gets the first car that is not one.
    if (BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId(mSpawnCarId))
    {
        ByteCopy(lpProfileDLC1->mSpawnCarId, mSpawnCarId);
        for (s32 liIndex = 0; liIndex < miCarCount; ++liIndex)
        {
            if (!BrnGuiSaveLoad::ProfileDLC1::IsDLCCarId(maCars[liIndex].GetId()))
            {
                ByteCopy(lpProfile->mSpawnCarId, maCars[liIndex].mId);
                lpProfile->mSpawnWheelId = 0;
                break;
            }
        }
    }
    else
    {
        ByteCopy(lpProfileDLC1->mSpawnCarId, mSpawnCarId);
        ByteCopy(lpProfile->mSpawnCarId, mSpawnCarId);
        ByteCopy(lpProfile->mSpawnWheelId, mSpawnWheelId);
    }

    ByteCopy(lpProfile->muTimeStampOfLastRoadRulesDownload, muTimeStampOfLastRoadRulesDownload);
    ByteCopy(lpProfile->mfDistanceDrivenOnline, mfDistanceDrivenOnline);
    ByteCopy(lpProfile->mfDistanceDrivenOffline, mfDistanceDrivenOffline);
    ByteCopy(lpProfile->mfInCarTimePlayed, mfInCarTimePlayed);
    ByteCopy(lpProfile->mi8CurrentProgressionRank, mi8CurrentProgressionRank);
    ByteCopy(lpProfile->mi8PowerParkingBestRating, mi8PowerParkingBestRating);
    ByteCopy(lpProfile->mi8PowerParkingBetweenOtherPlayersBestRating, mi8PowerParkingBetweenOtherPlayersBestRating);
    ByteCopy(lpProfile->muBestNewBurnoutChainScore, muBestNewBurnoutChainScore);

    for (s32 liIndex = 0; liIndex < 17; ++liIndex)
    {
        ByteCopy(lpProfile->maGameModeTypeAmount[liIndex], maGameModeTypeAmount[liIndex]);
        ByteCopy(lpProfile->maGameModeTypeAmountDiscovered[liIndex], maGameModeTypeAmountDiscovered[liIndex]);
        ByteCopy(lpProfile->maGameModeTypeAmountCompleted[liIndex], maGameModeTypeAmountCompleted[liIndex]);
        ByteCopy(lpProfile->maGameModeTypeAmountCompletedSinceTheStart[liIndex], maGameModeTypeAmountCompletedSinceTheStart[liIndex]);
    }
    ByteCopy(lpProfileDLC1->maGameModeTypeAmount[0], maGameModeTypeAmount[17]);
    ByteCopy(lpProfileDLC1->maGameModeTypeAmountDiscovered[0], maGameModeTypeAmountDiscovered[17]);
    ByteCopy(lpProfileDLC1->maGameModeTypeAmountCompleted[0], maGameModeTypeAmountCompleted[17]);
    ByteCopy(lpProfileDLC1->maGameModeTypeAmountCompletedSinceTheStart[0], maGameModeTypeAmountCompletedSinceTheStart[17]);

    ByteCopy(lpProfile->miTotalTakedownCount, miTotalTakedownCount);
    ByteCopy(lpProfile->miTotalOnlineVerticleTakedownCount, miTotalOnlineVerticleTakedownCount);
    ByteCopy(lpProfile->maiTakedownTypeCounts, maiTakedownTypeCounts);
    ByteCopy(lpProfile->maiWinsPerOfflineGameMode, maiWinsPerOfflineGameMode);
    ByteCopy(lpProfile->maiRankWinsPerOfflineGameMode, maiRankWinsPerOfflineGameMode);
    ByteCopy(lpProfile->maiLossesPerOfflineGameMode, maiLossesPerOfflineGameMode);

    ByteCopy(lpProfile->miCompletedBarrelRolls, miCompletedBarrelRolls);
    ByteCopy(lpProfile->mfCompletedAirSpinAngle, mfCompletedAirSpinAngle);
    ByteCopy(lpProfile->mfCompletedHandbreakTurnAngle, mfCompletedHandbreakTurnAngle);
    ByteCopy(lpProfile->mfCompletedDriftDistance, mfCompletedDriftDistance);
    ByteCopy(lpProfile->mfOncomingDistance, mfOncomingDistance);
    ByteCopy(lpProfile->mfAirMaximum, mfAirMaximum);
    ByteCopy(lpProfile->miHighestShowTimeScore, miHighestShowTimeScore);
    ByteCopy(lpProfile->miBestStuntRunScore, miBestStuntRunScore);

    SplitArray<CarData, BrnGuiSaveLoad::CarData>(miCarCount, maCars,
        lpProfile->miCarCount, lpProfile->maCars, lpProfileDLC1->miCarCount, lpProfileDLC1->maCars, 100);
    SplitArray<LiveryData, BrnGuiSaveLoad::LiveryData>(miLiveryDataCount, maLiveryChoices,
        lpProfile->miLiveryDataCount, lpProfile->maLiveryChoices, lpProfileDLC1->miLiveryDataCount, lpProfileDLC1->maLiveryChoices, 100);
    // The DLC image holds 32 rivals; ARTIST passes the cars' limit of 100 (0x8237C4BC).
    SplitArray<RivalData, BrnGuiSaveLoad::RivalData>(miRivalCount, maRivals,
        lpProfile->miRivalCount, lpProfile->maRivals, lpProfileDLC1->miRivalCount, lpProfileDLC1->maRivals, 100);
    SplitArray<ProfileEvent, BrnGuiSaveLoad::ProfileEvent>(miEventCount, maEvents,
        lpProfile->miEventCount, lpProfile->maEvents, lpProfileDLC1->miEventCount, lpProfileDLC1->maEvents, 48);

    ByteCopy(lpProfile->maStuntElements, maStuntElements);
    ByteCopy(lpProfile->muMedalCountFromTheStart, muMedalCountFromTheStart);
    ByteCopy(lpProfile->mbSilverCarsUnlocked, mbSilverCarsUnlocked);
    ByteCopy(lpProfile->mbGoldCarsUnlocked, mbGoldCarsUnlocked);

    // ARTIST copies the body shops twice and the junk yards never (0x8237C570, 0x8237C580): a game bug.
    ByteCopy(lpProfile->mBodyShopsDriveThruSet, mBodyShopsDriveThruSet);
    ByteCopy(lpProfile->mBodyShopsDriveThruSet, mBodyShopsDriveThruSet);
    ByteCopy(lpProfile->mPaintShopsDriveThruSet, mPaintShopsDriveThruSet);
    ByteCopy(lpProfile->mGasStationsDriveThruSet, mGasStationsDriveThruSet);
    ByteCopy(lpProfile->mCarParksDriveThruSet, mCarParksDriveThruSet);
    ByteCopy(lpProfile->maFreeBurnChallengeData, maFreeBurnChallengeData);
    ByteCopy(lpProfile->mabHitPropBitArray, mabHitPropBitArray);
    ByteCopy(lpProfile->maaiStuntCountsByCounty, maaiStuntCountsByCounty);
    ByteCopy(lpProfile->maNetworkChallengeData, maNetworkChallengeData);
    ByteCopy(lpProfile->maChallengeData, maChallengeData);
    ByteCopy(lpProfile->muLastRoadRulesResetTime, muLastRoadRulesResetTime);
    ByteCopy(lpProfile->mPlayerLicencePicture, mPlayerLicencePicture);
    ByteCopy(lpProfile->macPlayerLicenceTextureData, macPlayerLicenceTextureData);
    ByteCopy(lpProfile->mbPlayerLicencePictureIsValid, mbPlayerLicencePictureIsValid);
    ByteCopy(lpProfile->maaMugshotInfo, maaMugshotInfo);
    ByteCopy(lpProfile->maAvailableMugshotFileIDs, maAvailableMugshotFileIDs);
    ByteCopy(lpProfile->mafCarTypes, mafCarTypes);

    ByteCopy(lpProfile->meCurrentCarType, meCurrentCarType);
    ByteCopy(lpProfile->maHasPlayerSeenTraining, maHasPlayerSeenTraining);
    ByteCopy(lpProfile->miNumOnlineRacesDone, miNumOnlineRacesDone);
    ByteCopy(lpProfile->miNumOnlineRacesWon, miNumOnlineRacesWon);
    ByteCopy(lpProfile->miNumMugshotsSent, miNumMugshotsSent);
    ByteCopy(lpProfile->mDateLicenceIssued, mDateLicenceIssued);
    ByteCopy(lpProfile->mDate100PercentCompleted, mDate100PercentCompleted);
    ByteCopy(lpProfile->miHighestNumberOfTakeDownsInRoadRage, miHighestNumberOfTakeDownsInRoadRage);
    ByteCopy(lpProfile->mSeenTrophyAwardBitArray, mSeenTrophyAwardBitArray);
    ByteCopy(lpProfile->mb100PercentCompletionSequenceShown, mb100PercentCompletionSequenceShown);
    ByteCopy(lpProfile->mbIsNewProfile, mbIsNewProfile);
    ByteCopy(lpProfile->mbCreditsSequenceViewed, mbCreditsSequenceViewed);
    ByteCopy(lpProfile->mbOneHundredHudMessageViewed, mbOneHundredHudMessageViewed);
    ByteCopy(lpProfile->mbHasUnlockedCredits, mbHasUnlockedCredits);
    ByteCopy(lpProfile->mbHaveSet100PercentCompletedDate, mbHaveSet100PercentCompletedDate);
    ByteCopy(lpProfile->mbHaveSeenEliteCompletionSequence, mbHaveSeenEliteCompletionSequence);
    ByteCopy(lpProfile->muRoadRulesIDLowBits, muRoadRulesIDLowBits);
    ByteCopy(lpProfile->mSeenCompleteAllEventTypeArray, mSeenCompleteAllEventTypeArray);
    ByteCopy(lpProfile->mfRealTimePlayed, mfRealTimePlayed);
    ByteCopy(lpProfile->mfRedundantFloat4, mfRedundantFloat4);
    ByteCopy(lpProfile->muRoadRulesIDHighBits, muRoadRulesIDHighBits);

    if (lpUpgrade)
    {
        for (s32 liIndex = 0; liIndex < lpUpgrade->miCount; ++liIndex)
        {
            const u32 luImageBitIndex = lpUpgrade->mpaEntries[liIndex].muImageBitIndex;
            const u32 luLiveBitIndex  = lpUpgrade->mpaEntries[liIndex].muLiveBitIndex;
            if (mabHitPropBitArray.IsBitSet(luLiveBitIndex))
            {
                lpProfile->mabHitPropBitArray.SetBit(luImageBitIndex);
            }
            else
            {
                lpProfile->mabHitPropBitArray.UnSetBit(luImageBitIndex);
            }
        }
    }

    lpProfileDLC1->miVersion = BrnGuiSaveLoad::ProfileDLC1::KI_VERSION_CURRENT;
    ByteCopy(lpProfileDLC1->maTargetEventScores, maTargetEventScores);
    ByteCopy(lpProfileDLC1->maEventScoresToUpload, maEventScoresToUpload);

    lpProfileDLC1->mDeveloperChallengesCompleted.UnSetAll();
    CgsContainers::FastBitArray<15>::Iterator lIt;
    for (lIt = mDeveloperChallengesCompleted.Begin();
         lIt != mDeveloperChallengesCompleted.End(); ++lIt)
    {
        lpProfileDLC1->mDeveloperChallengesCompleted.SetBit(lIt.GetIndex());
    }
}

// ARTIST 0x8237D308. The base image first, then the DLC image's records behind it.
void Profile::Deserialise(const BrnGuiSaveLoad::Profile* lpProfile,
                          const ProfileUpgradeTable* lpUpgrade,
                          const BrnGuiSaveLoad::ProfileDLC1* lpProfileDLC1)
{
    CGS_ASSERT_AT(lpProfile->miVersionNumber == BrnGuiSaveLoad::Profile::E_PROFILE_CURRENT_VERSION_NUMBER,
        "lpProfile->miVersionNumber == BrnGuiSaveLoad::Profile::E_PROFILE_CURRENT_VERSION_NUMBER", CGS_ARTIST_FILE, 2044);

    ByteClear(*this, 0);
    miVersionNumber = KI_VERSION_NUMBER;
    ByteCopy(macName, lpProfile->macName);
    ByteCopy(mCarPosition, lpProfile->mCarPosition);
    ByteCopy(mCarDirection, lpProfile->mCarDirection);
    ByteCopy(mSpawnCarId, lpProfile->mSpawnCarId);
    ByteCopy(mSpawnWheelId, lpProfile->mSpawnWheelId);
    ByteCopy(muTimeStampOfLastRoadRulesDownload, lpProfile->muTimeStampOfLastRoadRulesDownload);
    ByteCopy(mfDistanceDrivenOnline, lpProfile->mfDistanceDrivenOnline);
    ByteCopy(mfDistanceDrivenOffline, lpProfile->mfDistanceDrivenOffline);
    ByteCopy(mfInCarTimePlayed, lpProfile->mfInCarTimePlayed);
    ByteCopy(mi8CurrentProgressionRank, lpProfile->mi8CurrentProgressionRank);
    ByteCopy(mi8PowerParkingBestRating, lpProfile->mi8PowerParkingBestRating);
    ByteCopy(mi8PowerParkingBetweenOtherPlayersBestRating, lpProfile->mi8PowerParkingBetweenOtherPlayersBestRating);
    ByteCopy(muBestNewBurnoutChainScore, lpProfile->muBestNewBurnoutChainScore);

    for (s32 liIndex = 0; liIndex < 17; ++liIndex)
    {
        ByteCopy(maGameModeTypeAmount[liIndex], lpProfile->maGameModeTypeAmount[liIndex]);
        ByteCopy(maGameModeTypeAmountDiscovered[liIndex], lpProfile->maGameModeTypeAmountDiscovered[liIndex]);
        ByteCopy(maGameModeTypeAmountCompleted[liIndex], lpProfile->maGameModeTypeAmountCompleted[liIndex]);
        ByteCopy(maGameModeTypeAmountCompletedSinceTheStart[liIndex], lpProfile->maGameModeTypeAmountCompletedSinceTheStart[liIndex]);
    }
    ByteCopy(maGameModeTypeAmount[17], lpProfileDLC1->maGameModeTypeAmount[0]);
    ByteCopy(maGameModeTypeAmountDiscovered[17], lpProfileDLC1->maGameModeTypeAmountDiscovered[0]);
    ByteCopy(maGameModeTypeAmountCompleted[17], lpProfileDLC1->maGameModeTypeAmountCompleted[0]);
    ByteCopy(maGameModeTypeAmountCompletedSinceTheStart[17], lpProfileDLC1->maGameModeTypeAmountCompletedSinceTheStart[0]);

    ByteCopy(miTotalTakedownCount, lpProfile->miTotalTakedownCount);
    ByteCopy(miTotalOnlineVerticleTakedownCount, lpProfile->miTotalOnlineVerticleTakedownCount);
    ByteCopy(maiTakedownTypeCounts, lpProfile->maiTakedownTypeCounts);
    ByteCopy(maiWinsPerOfflineGameMode, lpProfile->maiWinsPerOfflineGameMode);
    ByteCopy(maiRankWinsPerOfflineGameMode, lpProfile->maiRankWinsPerOfflineGameMode);
    ByteCopy(maiLossesPerOfflineGameMode, lpProfile->maiLossesPerOfflineGameMode);

    ByteCopy(miCompletedBarrelRolls, lpProfile->miCompletedBarrelRolls);
    ByteCopy(mfCompletedAirSpinAngle, lpProfile->mfCompletedAirSpinAngle);
    ByteCopy(mfCompletedHandbreakTurnAngle, lpProfile->mfCompletedHandbreakTurnAngle);
    ByteCopy(mfCompletedDriftDistance, lpProfile->mfCompletedDriftDistance);
    ByteCopy(mfOncomingDistance, lpProfile->mfOncomingDistance);
    ByteCopy(mfAirMaximum, lpProfile->mfAirMaximum);
    ByteCopy(miHighestShowTimeScore, lpProfile->miHighestShowTimeScore);
    ByteCopy(miBestStuntRunScore, lpProfile->miBestStuntRunScore);

    ByteCopy(miCarCount, lpProfile->miCarCount);
    ByteCopy(miLiveryDataCount, lpProfile->miLiveryDataCount);
    ByteCopy(miRivalCount, lpProfile->miRivalCount);
    ByteCopy(miEventCount, lpProfile->miEventCount);
    ByteCopy(maCars, lpProfile->maCars);
    ByteCopy(maLiveryChoices, lpProfile->maLiveryChoices);
    ByteCopy(maRivals, lpProfile->maRivals);
    ByteCopy(maEvents, lpProfile->maEvents);

    ByteCopy(maStuntElements, lpProfile->maStuntElements);
    ByteCopy(muMedalCountFromTheStart, lpProfile->muMedalCountFromTheStart);
    ByteCopy(mbSilverCarsUnlocked, lpProfile->mbSilverCarsUnlocked);
    ByteCopy(mbGoldCarsUnlocked, lpProfile->mbGoldCarsUnlocked);

    // ARTIST copies the body shops twice and the junk yards never (0x8237D604, 0x8237D614): a game bug.
    ByteCopy(mBodyShopsDriveThruSet, lpProfile->mBodyShopsDriveThruSet);
    ByteCopy(mBodyShopsDriveThruSet, lpProfile->mBodyShopsDriveThruSet);
    ByteCopy(mPaintShopsDriveThruSet, lpProfile->mPaintShopsDriveThruSet);
    ByteCopy(mGasStationsDriveThruSet, lpProfile->mGasStationsDriveThruSet);
    ByteCopy(mCarParksDriveThruSet, lpProfile->mCarParksDriveThruSet);
    ByteCopy(maFreeBurnChallengeData, lpProfile->maFreeBurnChallengeData);
    ByteCopy(mabHitPropBitArray, lpProfile->mabHitPropBitArray);
    ByteCopy(maaiStuntCountsByCounty, lpProfile->maaiStuntCountsByCounty);
    ByteCopy(maNetworkChallengeData, lpProfile->maNetworkChallengeData);
    ByteCopy(maChallengeData, lpProfile->maChallengeData);
    ByteCopy(muLastRoadRulesResetTime, lpProfile->muLastRoadRulesResetTime);
    ByteCopy(mPlayerLicencePicture, lpProfile->mPlayerLicencePicture);
    ByteCopy(macPlayerLicenceTextureData, lpProfile->macPlayerLicenceTextureData);
    ByteCopy(mbPlayerLicencePictureIsValid, lpProfile->mbPlayerLicencePictureIsValid);
    ByteCopy(maaMugshotInfo, lpProfile->maaMugshotInfo);
    ByteCopy(maAvailableMugshotFileIDs, lpProfile->maAvailableMugshotFileIDs);
    ByteCopy(mafCarTypes, lpProfile->mafCarTypes);

    ByteCopy(meCurrentCarType, lpProfile->meCurrentCarType);
    ByteCopy(maHasPlayerSeenTraining, lpProfile->maHasPlayerSeenTraining);
    ByteCopy(miNumOnlineRacesDone, lpProfile->miNumOnlineRacesDone);
    ByteCopy(miNumOnlineRacesWon, lpProfile->miNumOnlineRacesWon);
    ByteCopy(miNumMugshotsSent, lpProfile->miNumMugshotsSent);
    ByteCopy(mDateLicenceIssued, lpProfile->mDateLicenceIssued);
    ByteCopy(mDate100PercentCompleted, lpProfile->mDate100PercentCompleted);
    ByteCopy(miHighestNumberOfTakeDownsInRoadRage, lpProfile->miHighestNumberOfTakeDownsInRoadRage);
    ByteCopy(mSeenTrophyAwardBitArray, lpProfile->mSeenTrophyAwardBitArray);
    ByteCopy(mb100PercentCompletionSequenceShown, lpProfile->mb100PercentCompletionSequenceShown);
    ByteCopy(mbIsNewProfile, lpProfile->mbIsNewProfile);
    ByteCopy(mbCreditsSequenceViewed, lpProfile->mbCreditsSequenceViewed);
    ByteCopy(mbOneHundredHudMessageViewed, lpProfile->mbOneHundredHudMessageViewed);
    ByteCopy(mbHasUnlockedCredits, lpProfile->mbHasUnlockedCredits);
    ByteCopy(mbHaveSet100PercentCompletedDate, lpProfile->mbHaveSet100PercentCompletedDate);
    ByteCopy(mbHaveSeenEliteCompletionSequence, lpProfile->mbHaveSeenEliteCompletionSequence);
    ByteCopy(muRoadRulesIDLowBits, lpProfile->muRoadRulesIDLowBits);
    ByteCopy(mSeenCompleteAllEventTypeArray, lpProfile->mSeenCompleteAllEventTypeArray);
    ByteCopy(mfRealTimePlayed, lpProfile->mfRealTimePlayed);
    ByteCopy(mfRedundantFloat4, lpProfile->mfRedundantFloat4);
    ByteCopy(muRoadRulesIDHighBits, lpProfile->muRoadRulesIDHighBits);

    if (lpUpgrade)
    {
        for (s32 liIndex = 0; liIndex < lpUpgrade->miCount; ++liIndex)
        {
            const u32 luImageBitIndex = lpUpgrade->mpaEntries[liIndex].muImageBitIndex;
            const u32 luLiveBitIndex  = lpUpgrade->mpaEntries[liIndex].muLiveBitIndex;
            if (lpProfile->mabHitPropBitArray.IsBitSet(luImageBitIndex))
            {
                mabHitPropBitArray.SetBit(luLiveBitIndex);
            }
            else
            {
                mabHitPropBitArray.UnSetBit(luLiveBitIndex);
            }
        }
    }

    if (lpProfileDLC1->miVersion == BrnGuiSaveLoad::ProfileDLC1::KI_VERSION_CURRENT)
    {
        ByteCopy(mSpawnCarId, lpProfileDLC1->mSpawnCarId);
        mSpawnWheelId = 0;

        const s32 liFirstCar = miCarCount;
        for (s32 liIndex = 0; liIndex < lpProfileDLC1->miCarCount; ++liIndex)
        {
            ByteCopy(maCars[liFirstCar + liIndex], lpProfileDLC1->maCars[liIndex]);
        }
        miCarCount += lpProfileDLC1->miCarCount;

        const s32 liFirstLivery = miLiveryDataCount;
        for (s32 liIndex = 0; liIndex < lpProfileDLC1->miLiveryDataCount; ++liIndex)
        {
            ByteCopy(maLiveryChoices[liFirstLivery + liIndex], lpProfileDLC1->maLiveryChoices[liIndex]);
        }
        miLiveryDataCount += lpProfileDLC1->miLiveryDataCount;

        ByteCopy(maTargetEventScores, lpProfileDLC1->maTargetEventScores);
        ByteCopy(maEventScoresToUpload, lpProfileDLC1->maEventScoresToUpload);

        const s32 liFirstRival = miRivalCount;
        for (s32 liIndex = 0; liIndex < lpProfileDLC1->miRivalCount; ++liIndex)
        {
            ByteCopy(maRivals[liFirstRival + liIndex], lpProfileDLC1->maRivals[liIndex]);
        }
        miRivalCount += lpProfileDLC1->miRivalCount;

        // ARTIST never reads the DLC events back: a game bug.
        mDeveloperChallengesCompleted.UnSetAll();
        CgsContainers::FastBitArray<120>::Iterator lIt;
        for (lIt = lpProfileDLC1->mDeveloperChallengesCompleted.Begin();
             lIt != lpProfileDLC1->mDeveloperChallengesCompleted.End(); ++lIt)
        {
            CGS_ASSERT_AT(lIt.GetIndex() < 15,
                "lIt.GetIndex() < GsmIO::E_DEVELOPER_CHALLENGE_COUNT", CGS_ARTIST_FILE, 2292);
            mDeveloperChallengesCompleted.SetBit(lIt.GetIndex());
        }
    }
}

}  // namespace BrnProgression

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNPROFILE
