#ifndef GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYDIRECTORBRIDGESERIALISER_H
#define GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYDIRECTORBRIDGESERIALISER_H
#define CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayDirectorBridgeSerialiser.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                             // Matrix44Affine (the CoM transforms)
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT (the lpStatic tripwires)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include "GameSource/BurnoutConstants.h"                // EActiveRaceCarIndex
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // CarScoreData
#include "GameSource/Replays/BrnReplayBaseSerialiser.h" // BrnReplays::BaseSerialiser
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::VariableEventQueue<13312,16> (mGameActionQueue)
#include <stddef.h>                                     // offsetof (layout asserts)

// ============================================================================
// GameSource/Replays/Serialisers/BrnReplayDirectorBridgeSerialiser.h
//
// BrnReplays::DirectorBridgeSerialiser -- the replay channel for the
// world->director bridge snapshot: the active player, the takedown record, the
// eight per-vehicle activity bytes / info records / centre-of-mass transforms,
// and the player data block. Reconstructed from BURNOUT_X360_ARTIST.XEX; the
// asserts name the original files (the getters are header-inline --
// BrnReplayDirectorBridgeSerialiser.h:193/:215/:238/:287/:310/:383-385 -- and
// Read/Write live in BrnReplayDirectorBridgeSerialiser.cpp:149..).
//
// Bodied by this TU (8 ledger functions): the six inline getters below +
// Read @0x82657478 / Write @0x82657210 (the .cpp).
// ============================================================================

namespace BrnReplays
{
    // The 24320-byte bridge snapshot the static buffer holds (spans pinned by the
    // Write serialise list + the getter offsets). SerialiseGameActionQueue
    // streams the queue between the vehicle infos and the crash block
    // (+0x2790, 13312+16 bytes).
    struct DirectorBridgeStaticLayout
    {
        s8 miActivePlayerCarIndex;              // +0x0000 (serialised, 1; SIGNED -- the getters extsb the -1 sentinel)
        s8 miPlayerKiller;              // +0x0001 (serialised, 1 -- last in the stream; signed)
        bool mbPlayerTakenDown;                // +0x0002 (serialised, 1; GetPlayerTakedownInfo 0x823A8938 copies the byte as a bool)
        bool mabActive[8];            // +0x0003 (serialised, 8; GetVehicleActive 0x823A8754 returns the byte as a bool)
        u8 maPad000B[0x10 - 0x0B];           // +0x000B .. +0x000F
        BrnDirector::Camera::VehicleInfo mVehicleInfo[8];   // +0x0010 (serialised, 10112)
        CgsModule::VariableEventQueue<13312, 16> mGameActionQueue;   // +0x2790 (SerialiseGameActionQueue)
        BrnDirector::Camera::PlayerCrashInfo mPlayerCrashInfo; // +0x5BA0 (serialised, 48)
        Matrix44Affine maCentreOfMassTransforms[8];   // +0x5BD0 (serialised, 512)
        BrnGameState::GameStateModuleIO::CarScoreData mPlayerScoreData; // +0x5DD0 (serialised, 296)
        bool mbPlayerComboWarningActive;                               // +0x5EF8 (serialised, 1)
        u8 maPad5EF9[3];                     // +0x5EF9 .. +0x5EFB
        f32 mfPlayerBoostPercentage;        // +0x5EFC (serialised, 4)
    };
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, mVehicleInfo) == 0x10), "vehicle info seat");
    CGS_STATIC_ASSERT((sizeof(BrnDirector::Camera::VehicleInfo) == 0x4F0), "vehicle info stride");
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, mPlayerCrashInfo) == 0x5BA0), "player crash info seat");
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, mGameActionQueue) == 0x2790), "game action queue seat");
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, maCentreOfMassTransforms) == 0x5BD0), "centre-of-mass seat");
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, mPlayerScoreData) == 0x5DD0), "player score seat");
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, mbPlayerComboWarningActive) == 0x5EF8), "combo warning seat");
    CGS_STATIC_ASSERT((offsetof(DirectorBridgeStaticLayout, mfPlayerBoostPercentage) == 0x5EFC), "boost percentage seat");
    CGS_STATIC_ASSERT((sizeof(DirectorBridgeStaticLayout) == 0x5F00), "bridge snapshot size");

    class DirectorBridgeSerialiser : public BaseSerialiser
    {
    public:
        // @0x8264C498 (this file's earlier slice, de-forked onto the real base) --
        // parameterise the shared BaseSerialiser::Construct with this stream's id
        // (3), the 0x8000 buffer pair and the channel name.
        void Construct();

        // Header-inline: its assert names this header (line 161), ARTIST keeps the copy 0x823A8608 and expands the
        // one in BridgeWorldToDirector 0x823E4FE8. The static buffer has to hold the whole snapshot.
        DirectorBridgeStaticLayout* GetStaticLayout()
        {
            CGS_ASSERT_STREAM_AT(miStaticBufferSize >= static_cast<s32>(sizeof(DirectorBridgeStaticLayout)),
                       "Static buffer size is too small\n", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 161);
            return static_cast<DirectorBridgeStaticLayout*>(mpStaticBuffer);
        }

        // The game-action-queue stream step both Read and Write chain after the ten spans (the .cpp).
        void SerialiseGameActionQueue();

        // ---- the header-inline writers (DWARF :85, :91, :97, :103, :109, :127): each fills its member while the
        // static buffer exists. ARTIST expands all of them in BridgeWorldToDirector 0x823E3AB0.
        void WriteActivePlayerIndex(EActiveRaceCarIndex leActivePlayerCarIndex)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            if (lpStatic)
            {
                lpStatic->miActivePlayerCarIndex = static_cast<s8>(leActivePlayerCarIndex);
            }
        }

        void WriteVehicleActive(s32 liVehicleIndex, bool lbActive)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            if (lpStatic)
            {
                lpStatic->mabActive[liVehicleIndex] = lbActive;
            }
        }

        void WriteVehicleInfo(s32 liVehicleIndex, const BrnDirector::Camera::VehicleInfo* lpVehicleInfo)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            if (lpStatic)
            {
                lpStatic->mVehicleInfo[liVehicleIndex] = *lpVehicleInfo;
            }
        }

        void WriteCrashInfo(const BrnDirector::Camera::PlayerCrashInfo* lpCrashInfo)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            if (lpStatic)
            {
                lpStatic->mPlayerCrashInfo = *lpCrashInfo;
            }
        }

        void WriteCentreOfMassTransform(s32 liVehicleIndex, Matrix44Affine::InParam lTransform)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            if (lpStatic)
            {
                lpStatic->maCentreOfMassTransforms[liVehicleIndex] = lTransform;
            }
        }

        void WritePlayerBoostPercentage(f32 lfBoostPercentage)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            if (lpStatic)
            {
                lpStatic->mfPlayerBoostPercentage = lfBoostPercentage;
            }
        }

        // ---- the header-inline getters (this TU; every one carries the
        // lpStatic tripwire at its own header line, all non-gating) ----

        // @0x823A86A8 (h:193) -- the active player slot.
        EActiveRaceCarIndex GetActivePlayerIndex()
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 193);   // :193 (non-gating)
            return static_cast<EActiveRaceCarIndex>(lpStatic->miActivePlayerCarIndex);
        }

        // @0x823A8708 (h:215) -- one vehicle's activity byte.
        bool GetVehicleActive(s32 liVehicleIndex)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 215);   // :215 (non-gating)
            return lpStatic->mabActive[liVehicleIndex];
        }

        // @0x823A8770 (h:238) -- one vehicle's 1264-byte info record.
        const BrnDirector::Camera::VehicleInfo* GetVehicleInfo(s32 liVehicleIndex)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 238);   // :238 (non-gating)
            return &lpStatic->mVehicleInfo[liVehicleIndex];
        }

        // @0x823A87E0 (h:287) -- one vehicle's centre-of-mass transform.
        const Matrix44Affine& GetCentreOfMassTransform(s32 liVehicleIndex)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 287);   // :287 (non-gating)
            return lpStatic->maCentreOfMassTransforms[liVehicleIndex];
        }

        // Inlined at 0x823E3E40..0x823E3E88 and 0x823E3DFC..0x823E3E3C.
        const BrnDirector::Camera::PlayerCrashInfo* ReadCrashInfo()
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 261);   // ARTIST h:261
            return &lpStatic->mPlayerCrashInfo;
        }

        f32 ReadPlayerBoostPercentage()
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 356);   // ARTIST h:356
            return lpStatic->mfPlayerBoostPercentage;
        }

        // ARTIST 0x823A8850 (88 B, export truncated to `...::GetPl`) returns the score at +0x5DD0 and asserts
        // on header line 310. DWARF h:118 declares ReadPlayerScoreData; ARTIST names every sibling reader
        // Get* (GetActivePlayerIndex 0x823A86A8, GetVehicleActive 0x823A8708, GetVehicleInfo 0x823A8770,
        // GetCentreOfMassTransform 0x823A87E0, GetPlayerTakedownInfo 0x823A88A8), so the X360 name is
        // GetPlayerScoreData (prefix `GetPl`, a member address as the return value, line 310 between the
        // 287 and 356 accessors). The pairing is a name request (msgs/state-r20-names.json).
        const BrnGameState::GameStateModuleIO::CarScoreData& GetPlayerScoreData()
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 310);   // ARTIST h:310
            return lpStatic->mPlayerScoreData;
        }

        // @0x823A88A8 (h:383/:384/:385) -- the takedown record (was-taken-down +
        // the killer index, both out-params; the parameter NAMES are the assert
        // texts).
        void GetPlayerTakedownInfo(bool* lpbPlayerWasTakenDown, s32* lpePlayerKiller)
        {
            DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
            CGS_ASSERT_AT(lpStatic, "lpStatic", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 383);                    // :383 (non-gating)
            CGS_ASSERT_AT(lpbPlayerWasTakenDown, "lpbPlayerWasTakenDown", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 384);   // :384
            CGS_ASSERT_AT(lpePlayerKiller, "lpePlayerKiller", CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE, 385);      // :385
            *lpbPlayerWasTakenDown = lpStatic->mbPlayerTakenDown;
            *lpePlayerKiller       = lpStatic->miPlayerKiller;
        }

        // @0x82657478 / @0x82657210 (this TU, the .cpp) -- the per-frame stream
        // steps (see the .cpp).
        void Read();
        void Write();
    };
}

#endif // GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYDIRECTORBRIDGESERIALISER_H

#undef CGS_ARTIST_BRNREPLAYDIRECTORBRIDGESERIALISER_FILE
