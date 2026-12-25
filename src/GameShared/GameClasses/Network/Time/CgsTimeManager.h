#pragma once

// ===================================================================================
// CgsNetwork::TimeManager -- owning header
//   b5-decomp/src/GameShared/GameClasses/Network/Time/CgsTimeManager.h
//
// The session-wide network time/frame manager. It owns the three clock-sync sub-objects
// (the client estimator, the host responder and the shared sync-time message pool), the
// network/global Time clocks, the running network frame counter, and the per-session
// "start frame" bookmark the gameplay code converts frame numbers against.
//
// SHAPE authoritative from the DecFIGS DWARF
//   (references/DecFIGS/dwarfdump/.../CgsTimeManager.h:42), gated against the X360 ARTIST
// binary. Member ORDER and the X360 byte offsets (documentation only) are:
//
//   mSyncTimeClient          (+0x000)  -- client-side clock estimator
//   mSyncTimeHost            (+0x038)  -- host-side clock responder
//   mSyncTimeMessageManager  (+0x040)  -- shared per-player sync-time message pool
//   mNetworkTime             (+0x370)  -- estimated network (host) clock
//   mGlobalTime              (+0x378)  -- local global clock the sync is measured against
//   meSyncTimePrepareStatus  (+0x380)  -- NONE / HOST / CLIENT
//   mbWeAreSyncingTime       (+0x384)  -- gate: only Update the sync managers when set
//   muFrameCount             (+0x388)  -- running network frame counter
//   mu16StartFrame           (+0x38C)  -- the 16-bit start-frame bookmark (0xFFFF == none)
//   miStartFrameWrapCount    (+0x390)  -- wrap count at the start-frame bookmark
//   mpPlayerManager          (+0x394)  -- the session player registry
//   miPlayersAdded           (+0x398)  -- number of AddPlayer()/RemovePlayer() balance
//
// WIDTH MODELLING: every member is accessed BY NAME; the C++ struct is laid out natively
// (semantic parity, not byte-exact X360 layout -- the same rule the rest of the project
// follows, cf. CgsSyncTimeBase.h / CgsSyncTimeClient.h). The X360 byte offsets above are
// documentation only. The X360 build has no C++ `virtual` on these methods.
// ===================================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // IsTimeSynchronised's streamed assert
#include "GameShared/GameClasses/Network/Time/CgsSyncTimeClient.h"
#include "GameShared/GameClasses/Network/Time/CgsSyncTimeHost.h"
#include "GameShared/GameClasses/Network/Time/CgsSyncTimeBase.h"      // SyncTimeMessageManager
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessageWithPlayerIDs.h"  // NetworkPlayerID
#include "GameShared/GameClasses/System/Timer/CgsTime.h"             // CgsSystem::Time
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"  // CgsSystem::TimerStatus (NextFrame)

namespace CgsNetwork
{
    // Pointer-only collaborator; an incomplete type suffices and avoids pulling the whole
    // player registry into every includer.
    struct PlayerManager;

    // DWARF CgsTimeManager.h:34; ARTIST 0x820E8BB8.
    const f32 KF_ONLINE_TIME_DIFFERENCE_TOLERANCE = 0.05f;
    const s32 KI_ONLINE_TIME_DIFFERENCE_MIN_PACKETS = 8;   // DWARF :35

    struct TimeManager
    {
        // The shared signed player-index typedef (mirrors MessageWithPlayerIDs).
        typedef MessageWithPlayerIDs::NetworkPlayerID NetworkPlayerID;

        // The maximum number of players this manager balances (AddPlayer asserts
        // `miPlayersAdded <= KI_MAX_PLAYERS`; the X360 compares the post-increment count
        // against 8, i.e. it must stay <= 8).
        static const s32 KI_MAX_PLAYERS = 8;

        // The "no player" / "no start frame" 16-bit sentinel mu16StartFrame carries when
        // the start frame has not been set (asm stores -1 sign-extended into the u16 ==
        // 0xFFFF, and GetU16FrameCountSinceStart asserts its result is not this value).
        static const u16 KU16_INVALID_FRAME = 0xFFFF;

        // The 16-bit network frame-wrap modulus. The wire protocol counts frames modulo
        // 0xFFFF (not 0x10000), so a "u16 frame" is always `frame % 0xFFFF`.
        static const u32 KU_FRAME_WRAP_MODULUS = 0xFFFF;

        // Where in the sync handshake this manager currently is. DWARF CgsTimeManager.h:140.
        enum ESyncTimePrepareStatus
        {
            E_SYNC_TIME_PREPARE_STATUS_NONE   = 0,
            E_SYNC_TIME_PREPARE_STATUS_HOST   = 1,
            E_SYNC_TIME_PREPARE_STATUS_CLIENT = 2,
        };

        // How a freshly-set start frame relates to the current frame. DWARF CgsTimeManager.h:102.
        enum EStartFrame
        {
            E_START_FRAME_CURRENT = 0,
            E_START_FRAME_PAST    = 1,
            E_START_FRAME_INVALID = 2,
        };

        // --- lifecycle ---
        void Construct(PlayerManager* lpPlayerManager);
        bool Prepare();
        void Update();
        bool Release();
        void Destruct();

        // --- clock / sync control ---
        void ResetNetworkTime();
        void StartSyncingTime();
        void StopSyncingTime();
        CgsSystem::Time GetNetworkTime() const;
        bool IsTimeSynchronised() const;

        // --- session membership ---
        void OnHostMigration(NetworkPlayerID lOldHostID, NetworkPlayerID lNewHostID, bool lbIAmHost);
        void AddPlayer(NetworkPlayerID lPlayerID, bool lbIAmHost);
        void RemovePlayer(NetworkPlayerID lPlayerID);
        void Disconnected();

        // --- start-frame bookmark / frame queries ---
        void SetStartFrame(EStartFrame leStartFrame, const CgsSystem::Time* lpStartTime, f32 lfTimeStep);
        bool HasStartFrameBeenSetValid();
        void NextFrame(const CgsSystem::TimerStatus* lpTimerStatus);
        u32  GetFrameCount() const;
        u16  GetU16FrameCount() const;
        u16  GetU16FrameCountSinceStart() const;
        s32  GetFrameWrapCountSinceStart() const;
        s32  GetFramesSinceStart() const;

        // Consumer-facing alias kept for the reconstructed callers that read the running
        // network frame number wrapped into the 16-bit wire window
        // (BrnNetworkSelectedRoutesManager / BrnNetworkAggressiveDrivingManager). Same
        // result as GetU16FrameCount(); retained so those TUs keep compiling unchanged.
        u16 GetCurrentFrameNumber() const { return GetU16FrameCount(); }

    private:
        void ReleaseSyncTimeManagers();
        void PrepareSyncTimeManagers(bool lbIAmHost, NetworkPlayerID lNewHostID);
        u16  GetU16StartFrame() const;
        s32  GetStartFrameWrapCount() const;
        s32  CalculateFrameWrapCount() const;
        void CalculateFrameCountAndWrapCount(u32 luFrameCount, u16* lpu16FrameCount, s32* lpiWrapCount) const;

        // --- layout (shape + order from the DWARF member list) -----------------------
        SyncTimeClient          mSyncTimeClient;          // +0x000
        SyncTimeHost            mSyncTimeHost;            // +0x038
        SyncTimeMessageManager  mSyncTimeMessageManager;  // +0x040
        CgsSystem::Time         mNetworkTime;             // +0x370
        CgsSystem::Time         mGlobalTime;              // +0x378
        ESyncTimePrepareStatus  meSyncTimePrepareStatus;  // +0x380
        bool                    mbWeAreSyncingTime;       // +0x384
        u32                     muFrameCount;             // +0x388
        u16                     mu16StartFrame;           // +0x38C
        s32                     miStartFrameWrapCount;    // +0x390
        PlayerManager*          mpPlayerManager;          // +0x394
        s32                     miPlayersAdded;           // +0x398
    };

    // Inline on the console: every caller reads or writes the member directly.
    inline void TimeManager::StopSyncingTime()
    {
        mbWeAreSyncingTime = false;
    }

    inline CgsSystem::Time TimeManager::GetNetworkTime() const
    {
        return mNetworkTime;
    }

    inline bool TimeManager::HasStartFrameBeenSetValid()
    {
        return mu16StartFrame != KU16_INVALID_FRAME;
    }

    inline u32 TimeManager::GetFrameCount() const
    {
        return muFrameCount;
    }

    // Header inline (DWARF CgsTimeManager.h:126): ARTIST holds no copy and expands the
    // `% 0xFFFF` (mulhwu 0x80008001) at every caller, e.g. LiveRevengeManager::
    // RemotePlayerFinalised 0x8256032C. The count comes through the header-inline GetFrameCount()
    // (DWARF :121), the accessor's own load: ARTIST samples muFrameCount where the call is made but
    // computes the `% 0xFFFF` and the 16-bit narrowing at the use, after any later call of the same
    // argument list (SendStuntMultiplierMessage 0x82582720: the count is loaded at 0x82582738, then
    // GetFramesSinceStart is called, then mulhwu / clrlwi r4 build the argument; OnGameFinish
    // 0x82582070 keeps the wide remainder in r30 and narrows it at 0x825820E0).
    inline u16 TimeManager::GetU16FrameCount() const
    {
        return static_cast<u16>(GetFrameCount() % KU_FRAME_WRAP_MODULUS);
    }

    // DWARF CgsTimeManager.h:79; the failing default names this header, line 248. ARTIST keeps one out-of-line copy, 0x828803E0.
    // The host's clock is the reference, so it is always in sync. A client is in sync once its averaged clock difference is within
    // KF_ONLINE_TIME_DIFFERENCE_TOLERANCE over at least 8 replies.
    inline bool TimeManager::IsTimeSynchronised() const
    {
        switch (meSyncTimePrepareStatus)
        {
        case E_SYNC_TIME_PREPARE_STATUS_NONE:
            return false;

        case E_SYNC_TIME_PREPARE_STATUS_HOST:
            return true;

        case E_SYNC_TIME_PREPARE_STATUS_CLIENT:
            return mSyncTimeClient.TimeIsSynchronised(CgsSystem::Time(KF_ONLINE_TIME_DIFFERENCE_TOLERANCE),
                                                      KI_ONLINE_TIME_DIFFERENCE_MIN_PACKETS);

        default:
            CGS_FAIL_STREAM_AT("SyncTimeManager not prepared in " << __FUNCTION__ << "\n",
                               "..\\..\\..\\GameShared\\GameClasses\\Network/Time/CgsTimeManager.h", 248);
            return false;
        }
    }

    // DWARF CgsTimeManager.h:65; a header inline (PS3 line info CgsTimeManager.h:211 inside
    // Construct/Prepare/Release, 0xC203B8 / 0xC20174 / 0xC1FCE0): zero the network clock and clear
    // the start frame. PS3 Construct tail-calls SetStartFrame(E_START_FRAME_INVALID, NULL, 0) after
    // the clock (0xC20414); ARTIST inlines that arm, logs included (Construct 0x82898F4C..0x82898F8C).
    //
    // __forceinline (D19 verified baseline, net round 29): ARTIST has no out-of-line ResetNetworkTime (the
    // universe holds no function of the name) and expands it, with SetStartFrame's INVALID arm folded in, at
    // every caller: Construct 0x82898F4C, Prepare 0x8289903C, Release 0x828990A4, and through Release's own
    // inline copy into StartTimeManager::Release 0x8289B144..0x8289B1BC; StartTimeManager::Disconnected calls
    // Release 0x82899090 out of line instead (0x8289B234). Under plain `inline` the XDK keeps ResetNetworkTime a
    // call from the three TimeManager members (a standalone copy of 120 B appears), although it does expand it
    // into the larger StartTimeManager::Release: Construct 31.2, Prepare 70.3, Release 17.8 and Disconnected
    // 40.4 before, all exact with it. Tried without effect: `inline` on the cpp-defined helpers, the definition
    // order of the cpp members, the unity member order, dropping the keyword. Faithful lever not found.
    __forceinline void TimeManager::ResetNetworkTime()
    {
        mNetworkTime.SetFloatVal(0.0f);
        SetStartFrame(E_START_FRAME_INVALID, 0, 0.0f);
    }
} // namespace CgsNetwork
