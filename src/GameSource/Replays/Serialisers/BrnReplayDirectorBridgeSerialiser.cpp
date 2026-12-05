#include "GameSource/Replays/Serialisers/BrnReplayDirectorBridgeSerialiser.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// BrnReplays::DirectorBridgeSerialiser -- reconstructed from
// BURNOUT_X360_ARTIST.XEX. (This file's earlier Construct-only slice is
// DE-FORKED onto the real header home; its file-local BaseSerialiser fork is
// retired.)
//
// Bodied here (4 of the TU's ledger functions; the six getters are inline in
// the header, matching the original's h:193.. placement):
//   Construct @0x8264C498   Read @0x82657478   Write @0x82657210
//   SerialiseGameActionQueue   GetStaticLayout
//
// Read and Write stream the same ten snapshot members through BaseSerialiser::Serialise (ARTIST inlines its
// mode dispatch at every span: `cmpwi 2 -> Write(ptr, n)`, `cmpwi 5 -> Read(ptr, n)`; DWARF homes Serialise in
// BrnReplayBaseSerialiser.cpp:97, so the inlining is a unity-TU fact, measured in BrnReplayUnity). The stream order
// is ARTIST's: the active player, the activity bytes, the vehicle infos, the crash info, the centre-of-mass
// transforms, the score data, the combo warning, the boost percentage, then the takedown flag and the killer, and
// last the game-action queue. Read adds the mode-skip ladder up front (stalled / preparing / restoring) while
// Write only tests the buffer.

namespace BrnReplays
{

// @ 0x8264C498 -- the leaf forwarder: id 3, mode 0, the 0x8000 buffer pair,
// the channel name, flag 0.
void DirectorBridgeSerialiser::Construct()
{
    BaseSerialiser::Construct(E_ID_DIRECTOR_BRIDGE, E_CONTEXT_NORMAL,
                             0x8000, 0x8000, "DirectorBridge", false);
}

// @ 0x82657478 -- cpp:149. Lock, resolve the snapshot, run the mode-skip ladder
// (STALLED 3/6, PREPARING 1/4, RESTORING 7 no-op), then stream the ten members.
// Always Unlocks.
void DirectorBridgeSerialiser::Read()
{
    BaseSerialiser::Lock();

    DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
    CGS_ASSERT_AT(lpStatic != 0, "lpStatic", "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayDirectorBridgeSerialiser.cpp", 149);   // :149 (non-gating)

    if (!IsStalled() && !IsPreparing() && !IsRestoring())
    {
        Serialise(&lpStatic->miActivePlayerCarIndex, sizeof(lpStatic->miActivePlayerCarIndex));
        Serialise(lpStatic->mabActive, sizeof(lpStatic->mabActive));
        Serialise(lpStatic->mVehicleInfo, sizeof(lpStatic->mVehicleInfo));
        Serialise(&lpStatic->mPlayerCrashInfo, sizeof(lpStatic->mPlayerCrashInfo));
        Serialise(lpStatic->maCentreOfMassTransforms, sizeof(lpStatic->maCentreOfMassTransforms));
        Serialise(&lpStatic->mPlayerScoreData, sizeof(lpStatic->mPlayerScoreData));
        Serialise(&lpStatic->mbPlayerComboWarningActive, sizeof(lpStatic->mbPlayerComboWarningActive));
        Serialise(&lpStatic->mfPlayerBoostPercentage, sizeof(lpStatic->mfPlayerBoostPercentage));
        Serialise(&lpStatic->mbPlayerTakenDown, sizeof(lpStatic->mbPlayerTakenDown));
        Serialise(&lpStatic->miPlayerKiller, sizeof(lpStatic->miPlayerKiller));
        SerialiseGameActionQueue();
    }

    BaseSerialiser::Unlock();
}

// . The static buffer must hold the whole 24320-byte snapshot (non-gating
// tripwire); hands back the buffer as the layout.
DirectorBridgeStaticLayout* DirectorBridgeSerialiser::GetStaticLayout()
{
    // ARTIST 0x823A8608: one streamed assert (BeginAssert, the StrStream over the assert buffer, one operator<<)
    // on the header's line 161 (`li r5,0xa1`, file string 0x82036038, the header's relative path), no pointer test.
    CGS_ASSERT_STREAM_AT(miStaticBufferSize >= static_cast<s32>(sizeof(DirectorBridgeStaticLayout)),
               "Static buffer size is too small\n",
               "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayDirectorBridgeSerialiser.h", 161);
    return reinterpret_cast<DirectorBridgeStaticLayout*>(mpStaticBuffer);
}

// . The game-action queue rides the stream as a packed variable queue:
// any recording mode writes it; a playing mode that is not stalled rebuilds it
// (Construct, then pop every event back in). Stalled-playing and the other
// modes leave the snapshot's queue untouched.
void DirectorBridgeSerialiser::SerialiseGameActionQueue()
{
    DirectorBridgeStaticLayout* lpStaticLayout = GetStaticLayout();

    if (IsRecording())
    {
        WriteVariableQueue(&lpStaticLayout->mGameActionQueue);
    }
    else if (IsPlaying())
    {
        const EMode leMode = GetMode();
        const bool lbStalled = (leMode == E_MODE_RECORDING_STALLED || leMode == E_MODE_PLAYING_STALLED);
        if (!lbStalled)
        {
            lpStaticLayout->mGameActionQueue.Construct();
            ReadVariableQueue(&lpStaticLayout->mGameActionQueue);
        }
    }
}

// @ 0x82657210 -- lock, resolve, stream the same ten members (only the null
// guard, no skip ladder). Always Unlocks.
void DirectorBridgeSerialiser::Write()
{
    BaseSerialiser::Lock();

    DirectorBridgeStaticLayout* lpStatic = GetStaticLayout();
    if (lpStatic != 0)
    {
        Serialise(&lpStatic->miActivePlayerCarIndex, sizeof(lpStatic->miActivePlayerCarIndex));
        Serialise(lpStatic->mabActive, sizeof(lpStatic->mabActive));
        Serialise(lpStatic->mVehicleInfo, sizeof(lpStatic->mVehicleInfo));
        Serialise(&lpStatic->mPlayerCrashInfo, sizeof(lpStatic->mPlayerCrashInfo));
        Serialise(lpStatic->maCentreOfMassTransforms, sizeof(lpStatic->maCentreOfMassTransforms));
        Serialise(&lpStatic->mPlayerScoreData, sizeof(lpStatic->mPlayerScoreData));
        Serialise(&lpStatic->mbPlayerComboWarningActive, sizeof(lpStatic->mbPlayerComboWarningActive));
        Serialise(&lpStatic->mfPlayerBoostPercentage, sizeof(lpStatic->mfPlayerBoostPercentage));
        Serialise(&lpStatic->mbPlayerTakenDown, sizeof(lpStatic->mbPlayerTakenDown));
        Serialise(&lpStatic->miPlayerKiller, sizeof(lpStatic->miPlayerKiller));
        SerialiseGameActionQueue();   // the queue stream step (own ledger fn)
    }

    BaseSerialiser::Unlock();
}

}
