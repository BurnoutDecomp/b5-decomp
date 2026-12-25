#pragma once

// ===================================================================================
// BrnGuiSaveLoad::ProfileDLC1  -- owning header
//   b5-decomp/src/GameSource/Gui/SaveLoad/BrnGuiSaveLoadProfileDLC1.h
//
// The DLC-pack-1 slice of the player's persisted save-load profile image. Stored inside
// the save profile; on load BrnGui::ProfileManager::ValidateProfiles (@0x825073A0) calls
// ValidateProfile to version-check / migrate it. This is the on-disk SAVE-LOAD twin of
// the live progression DLC1 data (the BrnGuiSaveLoad namespace is the save image's view
// of the BrnProgression types; see the BrnProgression::SplitArray<T, BrnGuiSaveLoad::T>
// fan-out the loader runs).
//
// Layout proven from BURNOUT_X360_ARTIST.XEX:
//   * Construct       @0x824FF400 - resets the profile to defaults: clears the version
//       word and a fixed set of save-image fields. The X360 stores are:
//         stw 0 @+0x7B0, stw 0 @+0xAC8, std 0 @+0x2628, std 0 @+0x2630,
//         XMemSet(+0x2638,0,4), (+0x263C,0,4), (+0x2640,0,4), (+0x2644,0,4).
//       (Note: the +0 version word is NOT written by Construct. Its only writer is
//        BrnProgression::Profile::Serialise @0x8237C1F0 -- `*a4 = 6` after the field
//        copies -- which is why a freshly serialised image is already version-current;
//        see ConstructImage below.)
//   * IsDLCCarId      @0x824EFF30 - static: true when a car id's top 14 bits == 0x2957
//       (the DLC marker). Reads the 64-bit id at the start of a CarData record.
//   * ValidateProfile @0x824FF480 - version-check after load: if the version word is the
//       uninitialised sentinel 0x7FFFFFFF, warn + Construct (upgrade) and succeed; else if
//       it is not the current version 6, Construct (reset) + log "expected 6, got <v>";
//       otherwise succeed. Always returns true.
//
// The members are the copies Serialise 0x8237C1F0 and Deserialise 0x8237D308 make; no debug data
// lists this class, so they carry the names of the live members they save.
// ===================================================================================

#include "types.hpp"
#include "GameSource/GameState/Progression/BrnProfile.h"             // the member types the image shares with the live profile

namespace BrnGuiSaveLoad
{
    class ProfileDLC1
    {
    public:
        // Stored in miVersion for a profile that predates DLC1 and has never been
        // initialised by it (X360 lis 0x7FFF; ori 0xFFFF).
        static const s32 KI_VERSION_UNINITIALISED = 0x7FFFFFFF;

        // The one concrete DLC1 save-image version this build understands (X360 cmpwi 6).
        static const s32 KI_VERSION_CURRENT = 6;

        // @0x824EFF30 - true when the id is a DLC car's: the top 14 bits of the packed value hold
        // the DLC marker 0x2957. Serialise passes the address of a bare id (0x8237C27C, 0x8237C2B4).
        static bool IsDLCCarId(const CgsID& lrCarId);

        // @0x824FF400 - reset the DLC1 save image to defaults (clear the tracked fields).
        void Construct();

        // The full serialised DLC1 image width (X360 `memset(a4, 0, 9800)` at the head of
        // BrnProgression::Profile::Serialise @0x8237C1F0).
        static const s32 KI_IMAGE_SIZE_BYTES = 9800;

        // OUTLINED from BrnProgression::Profile::Serialise @0x8237C1F0 -- the two stores it
        // makes to the DLC1 image that do NOT come from the live profile:
        //     memset(a4, 0, 9800);   // (prologue) clear the whole DLC1 save image
        //     *a4 = 6;               // (epilogue, after the field copies) the version word
        // Serialise is the only writer of this version word too, so this is what stops a
        // console FIRST boot from taking ValidateProfile's "not the same version, resetting"
        // arm. Distinct from Construct() above, which is a real X360 function that resets
        // the tracked fields WITHOUT touching the version word.
        void ConstructImage();

        // @0x824FF480 - validate / migrate the DLC1 profile after load. Always returns true.
        bool ValidateProfile();

    private:
        // The DLC marker stored in a DLC car id's top 14 bits (X360 li 0x2957; sldi 50).
        static const u64 KU_DLC_CAR_ID_MARKER = 0x2957ull;

    public:
        // Public: BrnProgression::Profile::Serialise and Deserialise read and write every member.
        s32 miVersion;                                                                                     // +0x0000
        CgsContainers::Array<BrnGameState::GameStateModuleIO::TargetEventScore, 49> maTargetEventScores;   // +0x0008
        CgsContainers::Array<BrnNetwork::LocalEventScoreUploadData, 49>             maEventScoresToUpload; // +0x07B8
        CgsID mSpawnCarId;                                       // +0x0AD0 (the real spawn car, DLC or not)
        s32   miCarCount;                                        // +0x0AD8
        s32   miLiveryDataCount;                                 // +0x0ADC
        s32   miRivalCount;                                      // +0x0AE0
        s32   miEventCount;                                      // +0x0AE4
        CarData      maCars[100];                                // +0x0AE8
        LiveryData   maLiveryChoices[100];                       // +0x1448
        RivalData    maRivals[32];                               // +0x1DA8
        ProfileEvent maEvents[48];                               // +0x24A8
        CgsContainers::FastBitArray<120> mDeveloperChallengesCompleted;   // +0x2628 (120: line 431's assert in Serialise)
        // The 18th entry of the four game-mode tallies. Arrays of one: Construct clears each with its own XMemSet.
        s32   maGameModeTypeAmount[1];                           // +0x2638
        s32   maGameModeTypeAmountDiscovered[1];                 // +0x263C
        s32   maGameModeTypeAmountCompleted[1];                  // +0x2640
        s32   maGameModeTypeAmountCompletedSinceTheStart[1];     // +0x2644
    };
}


namespace BrnGuiSaveLoad {
    // @0x824FF480
    inline bool ProfileDLC1::ValidateProfile()
    {
        using namespace CgsDev;

        if (miVersion == KI_VERSION_UNINITIALISED)
        {
            // Uninitialised sentinel: warn and upgrade by resetting to defaults.
            if ((Message::gxMessageFilterFlags & 1) != 0)
            {
                *Log::gpDebugPrint
                    << "DLC1 Profile is uninitialised, upgrading profile\n";
            }

            Construct();
            return true;
        }

        if (miVersion != KI_VERSION_CURRENT)
        {
            // Unrecognised version: reset to defaults and log the mismatch.
            Construct();

            if ((Message::gxMessageFilterFlags & 1) != 0)
            {
                *Log::gpDebugPrint
                    << "DLC1 Profile is not the same version, resetting.  Expected "
                    << KI_VERSION_CURRENT
                    << ", got "
                    << miVersion
                    << "\n";
            }
        }

        return true;
    }
}
