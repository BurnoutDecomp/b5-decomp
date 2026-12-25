#pragma once

// ===================================================================================
// BrnGuiSaveLoad::Profile  -- owning header
//   b5-decomp/src/GameSource/Gui/SaveLoad/BrnGuiSaveLoadProfile.h
//
// The player's persisted progression save image (the BrnGuiSaveLoad-namespace, on-disk
// view of the live BrnProgression::Profile). On load BrnGui::ProfileManager::
// ValidateProfiles (@0x825073A0) calls ValidateProfile to confirm the save's version and
// its stored per-resource version manifest against the build's expected manifest.
//
// Layout: the member list DWARF gives BrnProgression::Profile (BrnProfile.h:1171..1300), whose
// dated copy BrnProfile_2007_10_04.h shows how the save layout was frozen. The live X360 class grew
// an 18th entry in each game-mode tally and a DLC tail; the image kept the old
// layout, so every member behind the tallies sits 16 bytes lower here. Serialise 0x8237C1F0 and
// Deserialise 0x8237D308 copy the two member for member and prove every offset below.
//
// The image is 118064 bytes end to end: BrnProgression::Profile::Serialise (@0x8237C1F0)
// opens with `memset(a2, 0, 118064)` over it, and ProfileManager::Construct's debug print
// names the size against this class ("Size of BrnGuiSaveLoad::Profile 118064").
// ===================================================================================

#include "types.hpp"
#include "GameSource/GameState/Progression/BrnProfile.h"        // the member types the image shares with the live profile

// The build's "expected manifest" is the authored progression data itself -- see the
// ValidateProfile note below. Only pointer/reference use is needed here, but the body reads
// its junction table, so the owning header is included rather than forward-declared.
#include "SharedClasses/Progression/BrnProgressionData.h"   // BrnProgression::ProgressionData

namespace BrnGuiSaveLoad
{
    class Profile
    {
    public:
        // The progression save-image version this build understands (X360 cmpwi 0x1C == 28).
        enum { E_PROFILE_CURRENT_VERSION_NUMBER = 28 };   // named by the assert string 0x8202FC30

        // The full serialised image width (X360 `memset(a2, 0, 118064)` at the head of
        // BrnProgression::Profile::Serialise @0x8237C1F0).
        static const s32 KI_IMAGE_SIZE_BYTES = 118064;

        // ⭐⭐ [one-profile wave 2026-08-28] THE "EXPECTED MANIFEST" IS `BrnProgression::
        // ProgressionData`, AND THE LOCAL `ExpectedManifest` FORK IS DELETED. The X360 reads
        // the entry pointer at desc+0x18 and the entry count at desc+0x1C and walks the
        // entries with a 16-byte stride, matching an id word at +0 and requiring +0x04
        // non-zero. Those are, exactly:
        //     ProgressionData::muaEventJunctions   @0x18   (EventJunction[], 16-byte stride)
        //     ProgressionData::muEventJunctionCount@0x1C
        //     EventJunction::muID                  @0x00
        //     EventJunction::muOfflineEventOffset  @0x04   (the "valid" flag == has an offline event)
        // and DecFIGS DWARF spells the parameter outright, three times:
        //     bool ValidateProfile(const BrnProgression::ProgressionData *) const;
        //         (BrnProfile.h:679 / :1582 / :2451)
        // ⛔ WHY THE FORK HAD TO GO, not just be renamed: it modelled the entry array as a
        // native `const Entry*` at +0x18, which is 8 bytes on x64 -- so `miCount` sat at +0x20
        // instead of +0x1C and the entry pointer read two SERIALISED 32-BIT SLOTS as one host
        // pointer. ProgressionData is an 0x50 serialised record whose table words stay 32-bit
        // and are rebased through TableFromSlot (static_assert(sizeof==0x50) guards it), so the
        // cast could only ever have worked against the all-zero stand-in it was actually given.

        // OUTLINED from BrnProgression::Profile::Serialise @0x8237C1F0 -- the two stores it
        // makes to this image that do NOT come from the live profile:
        //     memset(a2, 0, 118064);   // (prologue) clear the whole progression save image
        //     *a2 = 28;                // (prologue) stamp the save-image version word
        // Serialise is the ONLY writer of the version word -- ProfileManager::Bootup runs
        // ReadProfileData (-> Serialise) before the storage boot-up, which is how a console
        // FIRST boot with no save on the memory unit still presents a version-current image
        // to ValidateProfiles. Reconstructing it as a method keeps that store off a raw
        // offset poke into the byte image.
        void ConstructImage();

        // @0x824EFE30 - validate the save image against the authored progression data: require
        // the version word to be current and the stored manifest to match the event-junction
        // table entry-for-entry (same count; every stored event id present in the junction
        // table, and that junction carrying an offline event).
        // DWARF shape (BrnProfile.h:679): `bool ValidateProfile(const ProgressionData*) const`.
        bool ValidateProfile(const BrnProgression::ProgressionData* lpProgressionData) const;

        // Public: BrnProgression::Profile::Serialise and Deserialise read and write every member.
        s32   miVersionNumber;                                   // +0x00000
        char  macName[32];                                       // +0x00004
        Vector3 mCarPosition;                                    // +0x00030
        Vector3 mCarDirection;                                   // +0x00040
        CgsID mSpawnCarId;                                       // +0x00050
        CgsID mSpawnWheelId;                                     // +0x00058
        u32   muTimeStampOfLastRoadRulesDownload;                // +0x00060
        f32   mfDistanceDrivenOnline;                            // +0x00064
        f32   mfDistanceDrivenOffline;                           // +0x00068
        f32   mfInCarTimePlayed;                                 // +0x0006C
        s8    mi8CurrentProgressionRank;                         // +0x00070
        s8    mi8PowerParkingBestRating;                         // +0x00071
        s8    mi8PowerParkingBetweenOtherPlayersBestRating;      // +0x00072
        u32   muBestNewBurnoutChainScore;                        // +0x00074
        s32   maGameModeTypeAmount[17];                          // +0x00078
        s32   maGameModeTypeAmountDiscovered[17];                // +0x000BC
        s32   maGameModeTypeAmountCompleted[17];                 // +0x00100
        s32   maGameModeTypeAmountCompletedSinceTheStart[17];    // +0x00144
        s32   miTotalTakedownCount;                              // +0x00188
        s32   miTotalOnlineVerticleTakedownCount;                // +0x0018C
        s32   maiTakedownTypeCounts[13];                         // +0x00190
        s32   maiWinsPerOfflineGameMode[10];                     // +0x001C4
        s32   maiRankWinsPerOfflineGameMode[10];                 // +0x001EC
        s32   maiLossesPerOfflineGameMode[10];                   // +0x00214
        s32   miCompletedBarrelRolls;                            // +0x0023C
        f32   mfCompletedAirSpinAngle;                           // +0x00240
        f32   mfCompletedHandbreakTurnAngle;                     // +0x00244
        f32   mfCompletedDriftDistance;                          // +0x00248
        f32   mfOncomingDistance;                                // +0x0024C
        f32   mfAirMaximum;                                      // +0x00250
        s32   miHighestShowTimeScore;                            // +0x00254
        s32   miBestStuntRunScore;                               // +0x00258
        s32   miCarCount;                                        // +0x0025C
        s32   miLiveryDataCount;                                 // +0x00260
        s32   miRivalCount;                                      // +0x00264
        s32   miEventCount;                                      // +0x00268
        CarData      maCars[512];                                // +0x00270
        LiveryData   maLiveryChoices[512];                       // +0x03270
        RivalData    maRivals[64];                               // +0x06270
        ProfileEvent maEvents[175];                              // +0x07070
        CgsContainers::Set<CgsID, 512u> maStuntElements[3];      // +0x075E8
        u32   muMedalCountFromTheStart;                          // +0x0A600
        bool  mbSilverCarsUnlocked;                              // +0x0A604
        bool  mbGoldCarsUnlocked;                                // +0x0A605
        CgsContainers::Set<CgsID, 5u>  mJunkYardsDriveThruSet;   // +0x0A608 (Serialise never writes it)
        CgsContainers::Set<CgsID, 11u> mBodyShopsDriveThruSet;   // +0x0A638
        CgsContainers::Set<CgsID, 5u>  mPaintShopsDriveThruSet;  // +0x0A698
        CgsContainers::Set<CgsID, 14u> mGasStationsDriveThruSet; // +0x0A6C8
        CgsContainers::Set<CgsID, 11u> mCarParksDriveThruSet;    // +0x0A740
        CgsContainers::Array<CgsID, 2000u> maFreeBurnChallengeData;           // +0x0A7A0
        CgsContainers::BitArray<300000u>   mabHitPropBitArray;                // +0x0E628
        s16   maaiStuntCountsByCounty[3][5];                                  // +0x178A8
        BrnStreetData::ChallengeHighScoreEntry   maNetworkChallengeData[64];  // +0x178C8
        BrnStreetData::ChallengePlayerScoreEntry maChallengeData[64];         // +0x186C8
        u32   muLastRoadRulesResetTime;                          // +0x190C8
        CgsNetwork::NetworkTexture mPlayerLicencePicture;        // +0x190CC
        char  macPlayerLicenceTextureData[9600];                 // +0x190E8
        bool  mbPlayerLicencePictureIsValid;                     // +0x1B668
        CgsContainers::Array<BrnProgression::MugshotInfo, 20u> maaMugshotInfo[5];   // +0x1B670
        CgsContainers::BitArray<20u> maAvailableMugshotFileIDs[5];                  // +0x1CC78
        f32   mafCarTypes[3];                                    // +0x1CCA0
        s32   meCurrentCarType;                                  // +0x1CCAC
        CgsContainers::BitArray<256u> maHasPlayerSeenTraining;   // +0x1CCB0
        s32   miNumOnlineRacesDone;                              // +0x1CCD0
        s32   miNumOnlineRacesWon;                               // +0x1CCD4
        s32   miNumMugshotsSent;                                 // +0x1CCD8
        CgsSystem::DateAndTime mDateLicenceIssued;               // +0x1CCDC
        CgsSystem::DateAndTime mDate100PercentCompleted;         // +0x1CCE8
        s32   miHighestNumberOfTakeDownsInRoadRage;              // +0x1CCF4
        CgsContainers::BitArray<35u> mSeenTrophyAwardBitArray;   // +0x1CCF8
        bool  mb100PercentCompletionSequenceShown;               // +0x1CD00
        bool  mbIsNewProfile;                                    // +0x1CD01
        bool  mbCreditsSequenceViewed;                           // +0x1CD02
        bool  mbOneHundredHudMessageViewed;                      // +0x1CD03
        bool  mbHasUnlockedCredits;                              // +0x1CD04
        bool  mbHaveSet100PercentCompletedDate;                  // +0x1CD05
        bool  mbHaveSeenEliteCompletionSequence;                 // +0x1CD06
        bool  mbRedundantBool4;                                  // +0x1CD07
        s8    miPad1;                                            // +0x1CD08
        s16   miPad2;                                            // +0x1CD0A
        u32   muRoadRulesIDLowBits;                              // +0x1CD0C
        CgsContainers::BitArray<6u> mSeenCompleteAllEventTypeArray; // +0x1CD10
        f32   mfRealTimePlayed;                                  // +0x1CD18
        f32   mfRedundantFloat4;                                 // +0x1CD1C
        u32   muRoadRulesIDHighBits;                             // +0x1CD20
        s16   miPad3;                                            // +0x1CD24
        s8    miPad4;                                            // +0x1CD26
    };
}


namespace BrnGuiSaveLoad {
    // @0x824EFE30
    // DWARF BrnProfile.cpp:1034..1073 (BrnProgression::Profile::ValidateProfile): the version word, the event count,
    // then the offline event of every stored event id (the inline FindOfflineEvent scan).
    inline bool Profile::ValidateProfile(const BrnProgression::ProgressionData* lpProgressionData) const
    {
        if (miVersionNumber != E_PROFILE_CURRENT_VERSION_NUMBER)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "Progression Profile version mismatch, expected "
                    << E_PROFILE_CURRENT_VERSION_NUMBER
                    << ", got "
                    << miVersionNumber
                    << "\n";
            }
            return false;
        }

        if (lpProgressionData->GetEventJunctionCount() != static_cast<u32>(miEventCount))   // cmplw @0x824EFEB4
        {
            return false;
        }

        for (s32 liEventIndex = 0; liEventIndex < miEventCount; ++liEventIndex)   // DWARF cpp:1048
        {
            if (lpProgressionData->FindOfflineEvent(maEvents[liEventIndex].muEventID) == 0)
            {
                return false;
            }
        }

        return true;
    }
}
