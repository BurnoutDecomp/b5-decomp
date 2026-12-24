// ============================================================================
// b5-decomp/src/GameSource/Game/GameBridgeSoundToX.cpp
//
// BrnGame::BrnGameModule sound-output bridge family -- reconstructed from
// BURNOUT_X360_ARTIST.XEX (signature/locals/callee names verbatim from the PS3
// DecFIGS BrnGameUnity.cpp dump; DWARF home GameSource/Game/GameBridgeSoundToX.cpp).
//
// Bodied here (1 ledger function):
//   BrnGameModule::BridgeSoundToTraining @ 0x823C63C0   (GameBridgeSoundToX.cpp:103)
//   BrnGameModule::BridgeSoundToResource, expanded in the loaders     (GameBridgeSoundToX.cpp:41)
// The family's other bridges (BridgeSoundToGuiPreUpdate :134 / ...) are their own
// ledger functions, reconstructed later into this TU.
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeSoundToX.cpp"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Resource/BrnGameDataModuleIO.h"                    // GameDataIO::InputBuffer (BridgeSoundToResource)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"               // RootPreUpdateOutputBuffer / PreUpdateOutput
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h"      // AudioEffectsMessageQueue
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"    // BrnGameState::TrainingManager
#include "GameSource/World/BrnWorldModuleIO.h"                          // BrnWorldIO::UpdateInputBuffer (BridgeSoundToWorld; phase C3)

namespace BrnGame
{
    namespace
    {
        // The audio-effects message id the bridge reacts to (queue message ids' own
        // enum home is not reconstructed; the id 2 is pinned by the X360 `cmpwi 2`).
        const s32 KI_AUDIO_EFFECTS_MESSAGE_VOICEOVER_FINISHED = 2;
    }

    // DWARF GameBridgeSoundToX.cpp:41. ARTIST holds no standalone copy: it expands this in the sound loaders
    // (0x823E766C..0x823E7698 and 0x823E77B8..0x823E77E4) with the input write-locked and the output read-locked.
    void BrnGameModule::BridgeSoundToResource(
        BrnResource::GameDataIO::InputBuffer* lpGDMInput,
        const BrnSound::Module::Io::RootOutputBuffer* lpSoundOutputBuffer)
    {
        lpGDMInput->GetAttribSysRequestInterface()->Append(
            lpSoundOutputBuffer->GetAttribSysRequestInterface());
        lpGDMInput->AppendRequestInterface(lpSoundOutputBuffer->GetResourceRequestInterface());
    }

    // @ 0x823C63C0 -- walk the pre-update audio-effects message queue; each
    // voiceover-finished message notifies the training manager.
    //
    // NOTE (X360-faithful quirk): liEventType is assigned ONLY from GetFirstEvent --
    // the X360 discards GetNextEvent's returned id (`mr r27,r3` happens once; the
    // loop's `cmpwi cr6,r27,2` re-tests the FIRST event's id every iteration). The
    // original source evidently never re-assigned the type local, so the
    // voiceover-finished branch fires per-event only when the FIRST queued message
    // is a voiceover-finished one. Reproduced exactly; do NOT "fix" the loop.
    void BrnGameModule::BridgeSoundToTraining(
        BrnSound::Module::Io::RootPreUpdateOutputBuffer* lpSoundOutputBuffer)
    {
        const BrnSound::Module::Io::AudioEffectsMessageQueue& lQueue =                    // :105
            lpSoundOutputBuffer->GetPreUpdateOutput().GetAudioEffectsMessageQueue();

        const CgsModule::Event* lpEvent;                                                  // :108 (uninitialised: ARTIST stores no zero)
        s32 liEventSize;                                                                  // :109
        const s32 liEventType = lQueue.GetFirstEvent(&lpEvent, &liEventSize);             // :110
        while (lpEvent)
        {
            if (liEventType == KI_AUDIO_EFFECTS_MESSAGE_VOICEOVER_FINISHED)
            {
                mGameStateModule.GetTrainingManager()->OnVoiceoverFinished();   // ARTIST 0x823C640C: no null test
            }
            lQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // @ 0x823CDC98 (GameBridgeSoundToX.cpp:81; bodied 2026-08-25, faithful-audio-
    // engine phase C3). The sound -> world pre-update bridge: the world input's
    // audio-car-loaded queue takes the sound pre-update block's queue (+0x110 --
    // the loaded-car notifications the world raised last frame, echoed back
    // through the sound side's pre-update output). Caller holds the world input's
    // write lock + the sound output's read lock (the spine's bracket).
    void BrnGameModule::BridgeSoundToWorld(
        BrnWorldIO::UpdateInputBuffer* lpWorldInput,
        const BrnSound::Module::Io::RootPreUpdateOutputBuffer* lpSoundOutputBuffer)
    {
        CGS_ASSERT_AT(lpWorldInput != 0, "lpWorldInput", CGS_ARTIST_FILE, 83);
        CGS_ASSERT_AT(lpSoundOutputBuffer != 0, "lpSoundOutputBuffer", CGS_ARTIST_FILE, 84);

        lpWorldInput->GetAudioCarDataLoadedQueue()->Append(
            lpSoundOutputBuffer->GetPreUpdateOutput().GetCarDataLoadedQueue());
    }

}

#undef CGS_ARTIST_FILE
