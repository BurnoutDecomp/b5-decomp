#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"   // GuiEventAudioTraxUpdate / GuiEventAudioTraxPlayOrder (single home)
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT_AT (the header-inline online game options getters)
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT messages

// ARTIST's path of this header in the asserts of its inline members (0x8205FC1C); a unit may predefine another spelling.
#ifndef CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE
#define CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiOptionsDataProfile.h"
#endif

// ---------------------------------------------------------------------------
// BrnGui::OptionsDataProfile
//
// DWARF home: GameSource/Gui/BrnGuiOptionsDataProfile.h. The persistent per-profile
// options block (audio volumes, brightness/contrast, six-axis/force-feedback toggles,
// camera-feed setting, the Trax availability bit sets, the director profile data, and
// the created/received online-game-option route tables).
//
// LAYOUT NOTE (offsets are X360-asm-authoritative, NOT DWARF declaration order):
// every member touched by this TU's accessors was pinned from the X360 stores/loads in
// BrnGuiOptionsDataProfile.cpp (see _AssertLayout below). The object's leading region
// (the created/received OnlineSaveRoute tables, the trax-array prefix, num counters and
// the DirectorProfileData) is large and out of scope for this TU; it is reserved with a
// single explicit padding buffer up to the first member this TU names (0x7310). The
// named tail starting at 0x7310 is fully grounded.
// ---------------------------------------------------------------------------

namespace BrnGui
{
    // BrnGuiOptionsDataProfile.h:31..41 (DWARF) -- validated ranges / defaults.
    const s32 KI_MIN_BRIGHTNESS      = 1;
    const s32 KI_MIN_CONTRAST        = 1;
    const s32 KI_DEFAULT_BRIGHTNESS  = 50;
    const s32 KI_DEFAULT_MUSIC_VOLUME = 8;
    const s32 KI_DEFAULT_SFX_VOLUME   = 8;
    const s32 KI_DEFAULT_VOIP_VOLUME  = 10;
    const s32 KI_MAX_BRIGHTNESS      = 100;
    const s32 KI_MAX_CONTRAST        = 100;
    const s32 KI_DEFAULT_CONTRAST    = 50;

    // ---- Supporting types referenced by OptionsDataProfile -----------------
    // GuiEventAudioTraxUpdate (and its nested EATraxArrayType) and
    // GuiEventAudioTraxPlayOrder used to be declared here as compile-only slices. They
    // MOVED to GameSource/Gui/Events/BrnGuiEventAudioTrax.h on 2026-09-16, which is
    // included above -- they had a second, differently-shaped definition in
    // BrnGuiDemangledEventTypes.h and the pair was a hard C2011 in any TU that saw both.
    // See that header's banner for the asm that settles the real 32-byte shape.
    class GuiCache;
    struct GuiEventNetworkGameParams;
    class GuiEventQueueSmall;
}

// The REAL BrnNetwork::EBoostType and BrnGameState::GameStateModuleIO::EGameModeType
// (their former compile-only slices here clashed once BrnGuiEventTypeDefs.h began
// including the same real headers everywhere -- the l2 merge).
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/Network/BrnNetworkInEventTypeDefs.h"    // BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions

namespace BrnNetwork
{
    enum EVehicleChoice
    {
        E_VEHICLE_CHOICE_DEFAULT = 0,
    };
}

// (BrnGameState::GameStateModuleIO::EGameModeType arrives from the REAL
//  BrnGameStateSharedIO.h included above.)

#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"

namespace BrnGui
{

struct OptionsDataProfile
{
    static const s32 KI_VERSION_NUMBER                 = 12;
    static const s32 KI_MAX_CREATED_ONLINE_GAME_OPTIONS  = 10;
    static const s32 KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS = 10;

    // Persistent route records store stable landmark and junction identities.
    struct OnlineSaveRoute
    {
        struct OnlineSaveRouteEvent
        {
            static const s32 KI_MAX_LANDMARKS_IN_MODE = 16;   // Construct bound: cmpwi r30,0x10

            void   Construct(s32 liEventID, u32 luJunctionID, CgsID* lpaLandmarks, s32 liNumLandmarks);
            s32    GetEventID() const { return miEventID; }
            u32    GetJunctionID() const { return mJunctionId; }
            s32    GetNumLandmarks() const { return miNumLandmarks; }
            CgsID  GetLandmark(s32 liIndex) const;

        private:
            CgsID maLandmarkIndices[16];
            u32   mJunctionId;
            s32   miNumLandmarks;
            s32   miEventID;
        };

        void Construct();
        void SetFromGameParams(GuiCache* lpCache, const GuiEventNetworkGameParams* lpParams);
        void SetToGameParams(GuiCache* lpCache, GuiEventNetworkGameParams* lpParams) const;

    private:
        OnlineSaveRouteEvent                       maEvents[10];
        BrnGameState::GameStateModuleIO::EGameModeType meGameMode;
        BrnNetwork::EBoostType                     meBoostType;
        BrnNetwork::EVehicleChoice                 meVehicleChoice;
        s32  miTimeLimit;
        s32  miNumRounds;
        s32  miVehicleClass;
        s32  miNumRunnerCrashes;
        bool mbInfiniteBoost;
        bool mbTrafficOn;
        bool mbTrafficCheckingOn;
    };

    typedef GuiEventAudioTraxUpdate::EATraxArrayType EATraxArrayType;

    // ---- public interface (declarations; only the accessors below are bodied
    //      in this TU -- the rest live in other OptionsDataProfile TUs) --------
    void Construct();
    void Destruct();
    void LockData();
    void UnlockData();
    bool GetIsLocked();
    bool ValidateProfile();
    bool IsIncorrectVersion() const;
    bool IsUpgradable() const;
    bool UpgradeFrom(const void* lpvSourceProfile, s32* lpiOutOldVersionSize);
    void NotifyOtherModulesLoadComplete(GuiEventQueueSmall* lpQueue);

    void             SetTraxAvailableInFreeBurn(const EATraxArrayType* lpTraxAvailable);
    EATraxArrayType* GetTraxAvailableInFreeBurn();
    void             SetTraxAvailableInEvents(const EATraxArrayType* lpTraxAvailable);
    EATraxArrayType* GetTraxAvailableInEvents();
    void             SetTraxRemaining(const EATraxArrayType* lpTraxRemaining);
    EATraxArrayType* GetTraxRemaining();
    void             SetTraxPlayOrderMode(GuiEventAudioTraxPlayOrder::ETraxPlayOrderMode lePlayOrderMode);
    GuiEventAudioTraxPlayOrder::ETraxPlayOrderMode GetTraxPlayOrderMode();

    void SetCameraFeed(BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions leCameraFeedSetting);
    BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions GetCameraFeed();

    void SetDefaultGameCamera(bool lbDefaultGameCamera);
    bool GetDefaultGameCamera();
    // Event 475 stores its word as it comes, without the lock assert (ARTIST 0x825293D0..0x825293DC); no build names this inline.
    void SetDefaultGameCameraSetting(s32 liDefaultGameCamera) { mbDefaultGameCamera = liDefaultGameCamera; }

    void SetVoipVolume(s32 liVolume);
    s32  GetVoipVolume();
    void SetMusicVolume(s32 liVolume);
    s32  GetMusicVolume();

    void SetLastPlayedSongIndex(s32 liIndex);
    s32  GetLastPlayedSongIndex();
    // ARTIST82509D1C..20 inlines this direct cache-owned profile store.
    void SetLastPlayedPictureParadiseMusicIndex(s32 liIndex) { miLastPictureParadiseMusicIndex = liIndex; }
    s32  GetLastPlayedPictureParadiseMusicIndex();

    void SetSFXVolume(s32 liVolume);
    s32  GetSFXVolume();
    void SetBrightness(s32 liNewBrightnessSetting);
    s32  GetBrightness() const;
    void SetContrast(s32 liNewContrastSetting);
    s32  GetContrast() const;

    void SetSixAxisShowtime(bool lbSixAxisShowtime);
    bool GetSixAxisShowtime();
    void SetSixAxisSteering(bool lbSixAxisSteering);
    bool GetSixAxisSteering();
    void SetForceFeedback(bool lbForceFeedback);
    bool GetForceFeedback();
    void SetTips(bool lbTips);
    bool GetTips();

    u64  GetUintFromBits(EATraxArrayType* lpBits);

    // DWARF h:245 / h:249, header-inline: ARTIST has no copy and its callers read the counts
    // in line (OnlineGameOptionsSummary::SetupSaveMenuText 0x8248D28C `lwzx` of +0x7308).
    s32  GetNumCreatedOnlineGameOptions() const { return miNumCreatedOnlineGameOptions; }
    s32  GetNumReceivedOnlineGameOptions() const { return miNumReceivedOnlineGameOptions; }
    // Header-inline as DWARF has them: the BrnGuiOnlineScreenUnity compile-unit dump carries both bodies
    // (_compile/BrnGuiOnlineScreenUnity.cpp:4024 / :5250, the streamed-assert StrStream locals at
    // BrnGuiOptionsDataProfile.h:484 / :485 on the other platform's line numbers), and ARTIST expands them into
    // OnlineGameOptionsSummary::ShowSaveScreen (0x8249D354..0x8249D380: the lpGuiCache test on h:611 survives, the
    // index tests fold on the literal 0) beside the standalone copies 0x82482140 / 0x824822F0 that the other
    // callers reach. The asserts name ARTIST's header lines 611..614 / 632..635 (the lines of the X360 header).
    void GetCreatedOnlineGameOptions(s32 liIndex, GuiCache* lpGuiCache, GuiEventNetworkGameParams* lpParams) const
    {
        CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 611 /* ARTIST 0x82482170 */);
        CGS_ASSERT_AT(lpParams, "lpParams", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 612);
        CGS_ASSERT_STREAM_AT(liIndex >= 0, "Invalid Created online game options index of " << liIndex << "\n",
                             CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 613);
        CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_CREATED_ONLINE_GAME_OPTIONS,
                             "Invalid Created online game options index of " << liIndex << "\n", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 614);

        maCreatedOnlineGameOptions[liIndex].SetToGameParams(lpGuiCache, lpParams);
    }

    // The received table's twin (ARTIST 0x82482320: lines 632..635).
    void GetReceivedOnlineGameOptions(s32 liIndex, GuiCache* lpGuiCache, GuiEventNetworkGameParams* lpParams) const
    {
        CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 632 /* ARTIST 0x82482320 */);
        CGS_ASSERT_AT(lpParams, "lpParams", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 633);
        CGS_ASSERT_STREAM_AT(liIndex >= 0, "Invalid Received online game options index of " << liIndex << "\n",
                             CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 634);
        CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS,
                             "Invalid Received online game options index of " << liIndex << "\n", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 635);

        maReceivedOnlineGameOptions[liIndex].SetToGameParams(lpGuiCache, lpParams);
    }
    const BrnDirector::GameState::DirectorProfileData* GetDirectorProfileData() const;
    void SetCreatedOnlineGameOptions(s32 liIndex, GuiCache* lpCache, const GuiEventNetworkGameParams* lpParams);
    void AddReceivedOnlineGameOptions(GuiCache* lpCache, const GuiEventNetworkGameParams* lpParams);
    void SetUnreadNews(bool lbUnread) { mbIsNewsUnread = lbUnread; }   // DWARF h:362, header-inline (no ARTIST copy; OnlineNews::ShowText 0x824A0514 stores the flag in line)
    void SetDirectorProfileData(const BrnDirector::GameState::DirectorProfileData* lpData);
    bool IsThereUnreadNews() const { return mbIsNewsUnread; }   // DWARF h:294, header-inline (no ARTIST copy)

private:
    // Leading version/director prefix. The X360 lays miVersionNumber at +0x0
    // (ValidateProfile @0x824EFF58: `lwz r29, 0(r3)`, compared to KI_VERSION_NUMBER);
    // the first OnlineSaveRoute table starts at +0x8 (asm: SetFromGameParams(this+8,..)),
    // so exactly 4 reserved bytes follow the version word. The DirectorProfileData (out
    // of scope for this TU) is reached through a separate accessor; it is not modelled
    // member-by-member here. Reserved so the created table lands at +0x8.
    s32 miVersionNumber;                              // +0x0 (compared to 12 on load)
    u8  maOpaquePrefixPad[0x4];                       // +0x4

    // The created/received online-game-option route tables. The X360 stride between
    // successive entries is 0x5C0 (asm: `mulli r11, index, 0x5C0`); AddReceived
    // memmoves 9 entries (0x33C0 = 9*0x5C0) up one slot. Created base = +0x8,
    // received base = +0x3988 (= +0x8 + 10*0x5C0). See _AssertLayout.
    OnlineSaveRoute maCreatedOnlineGameOptions[KI_MAX_CREATED_ONLINE_GAME_OPTIONS];   // +0x0008
    OnlineSaveRoute maReceivedOnlineGameOptions[KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS]; // +0x3988

    s32 miNumCreatedOnlineGameOptions;                // +0x7308
    s32 miNumReceivedOnlineGameOptions;               // +0x730C

    // Remaining leading region between the num counters and the trax tail (0x7310).
    // Empty in the current layout (counters end exactly at 0x7310), kept as a named
    // zero-length anchor documents the boundary. (No bytes: +0x7310 follows +0x730C+4.)

    // Tail region -- every offset confirmed from the X360 asm.
    EATraxArrayType mTraxAvailableInFreeBurn;        // +0x7310 (16 bytes)
    EATraxArrayType mTraxAvailableInEvents;          // +0x7320 (16 bytes)
    EATraxArrayType mTraxFullyPlayed;                // +0x7330 (16 bytes)
    GuiEventAudioTraxPlayOrder::ETraxPlayOrderMode meTraxPlayOrderMode; // +0x7340
    s32  miLastPlayedSongIndex;                      // +0x7344
    s32  miLastPictureParadiseMusicIndex;            // +0x7348
    s32  mbDefaultGameCamera;                        // +0x734C (4-byte flag; Get == 1)
    s32  mBrightness;                                // +0x7350
    s32  mContrast;                                  // +0x7354
    s32  miVoipVolume;                               // +0x7358
    s32  mMusicVolume;                               // +0x735C
    s32  mSFXVolume;                                 // +0x7360
    BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions meCameraFeedSetting; // +0x7364
    bool mbIsNewsUnread;                             // +0x7368
    bool mbSixAxisShowtime;                          // +0x7369
    bool mbSixAxisSteering;                          // +0x736A
    bool mbForceFeedback;                            // +0x736B
    bool mbPad736C;                                  // +0x736C (un-named padding byte)
    bool mbTips;                                     // +0x736D
    bool mbIsLocked;                                 // +0x736E

private:
    // Pin the asm-authoritative offsets at compile time (never called).
    static void _AssertLayout();
};

} // namespace BrnGui


namespace BrnGui {
// ---------------------------------------------------------------------------
// Online game options — created table
//
// SetCreatedOnlineGameOptions: store game params into entry liIndex of the created
// route table (base +0x8, stride 0x5C0). After writing, if the index reaches or
// exceeds the current count, bump the count and assert it is exactly liIndex+1.
// ---------------------------------------------------------------------------
inline void OptionsDataProfile::SetCreatedOnlineGameOptions(s32 liIndex, GuiCache* lpGuiCache,
                                                     const GuiEventNetworkGameParams* lpOptions)
{
    CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 667 /* ARTIST 0x824824D0 */);
    CGS_ASSERT_AT(lpOptions, "lpOptions", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 668);
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "Invalid Created online game options index of " << liIndex << "\n",
                         CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 669);
    CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_CREATED_ONLINE_GAME_OPTIONS,
                         "Invalid Created online game options index of " << liIndex << "\n", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 670);

    maCreatedOnlineGameOptions[liIndex].SetFromGameParams(lpGuiCache, lpOptions);

    if (liIndex >= miNumCreatedOnlineGameOptions)
    {
        ++miNumCreatedOnlineGameOptions;
        CGS_ASSERT_AT(miNumCreatedOnlineGameOptions == (liIndex + 1),
                      "miNumCreatedOnlineGameOptions == (liIndex+1)", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 676);
    }
}

// ---------------------------------------------------------------------------
// Online game options — append received
//
// AddReceivedOnlineGameOptions: shift the received route table (base +0x3988,
// stride 0x5C0) up by one slot to make room at the front (memmove of 9 entries =
// 0x33C0 bytes from slot 0 to slot 1), write the new entry into slot 0, then bump
// the received count (capped at KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS).
// ---------------------------------------------------------------------------
inline void OptionsDataProfile::AddReceivedOnlineGameOptions(GuiCache* lpCache,
                                                      const GuiEventNetworkGameParams* lpParams)
{
    CGS_ASSERT_AT(lpCache,
        "lpGuiCache", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 693 /* ARTIST 0x824826C0 */);
    CGS_ASSERT_AT(lpParams,
        "lpOptions", CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 694 /* ARTIST 0x824826E4 */);

    memmove(&maReceivedOnlineGameOptions[1], &maReceivedOnlineGameOptions[0],
            sizeof(OnlineSaveRoute) * (KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS - 1));

    maReceivedOnlineGameOptions[0].SetFromGameParams(lpCache, lpParams);

    if (miNumReceivedOnlineGameOptions < KI_MAX_RECEIVED_ONLINE_GAME_OPTIONS)
        ++miNumReceivedOnlineGameOptions;
}
}


namespace BrnGui {
inline void OptionsDataProfile::OnlineSaveRoute::OnlineSaveRouteEvent::Construct(
    s32 liEventID, u32 luJunctionID, CgsID* lpaLandmarks, s32 liNumLandmarks)
{
    CGS_ASSERT_AT(liNumLandmarks <= KI_MAX_LANDMARKS_IN_MODE,
        "liNumLandmarks <= KI_MAX_LANDMARKS_IN_MODE",
            CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 798 /* ARTIST 0x824EBD48 */);


    miEventID      = liEventID;      // +0x88
    mJunctionId    = luJunctionID;   // +0x80
    miNumLandmarks = liNumLandmarks; // +0x84

    for (s32 liIndex = 0; liIndex < miNumLandmarks; ++liIndex)
    {
        maLandmarkIndices[liIndex] = lpaLandmarks[liIndex];
    }
}

inline CgsID OptionsDataProfile::OnlineSaveRoute::OnlineSaveRouteEvent::GetLandmark(s32 liIndex) const
{
    // ARTIST 0x824EBDA8: header lines 877 / 878 (DWARF h:748 / :749 each hold a StrStream local).
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "liIndex=" << liIndex, CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 877);
    CGS_ASSERT_STREAM_AT(liIndex < GetNumLandmarks(),
                         "liIndex=" << liIndex << " GetNumLandmarks()=" << GetNumLandmarks(), CGS_ARTIST_BRNGUIOPTIONSDATAPROFILE_H_FILE, 878);

    return maLandmarkIndices[liIndex]; // +0x00 + liIndex*8
}
}
