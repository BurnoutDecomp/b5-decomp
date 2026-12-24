// ============================================================================
// b5-decomp/src/GameSource/GameState/InviteManager/BrnGameStateInviteManager.cpp
//
// The Xbox-Live invite/join controller-rebind state machine for the GameState module.
// This slice reconstructs the six functions owned by this TU (store-for-store against the
// X360 ARTIST build):
//   CheckPreparedForInvite   0x82363F78  -- once every module reports prepared, advance to perform
//   ProcessBindResults       0x82391F18  -- drain the bind-result queue (advance / fail on result)
//   ProcessGameStateActions  0x8236DA50  -- drain GameState actions (prepared / cancel-invite)
//   ProcessUnbindResults     0x82391E88  -- drain the unbind-result queue (advance / fail on result)
//   RenderDebugText          0x82357DA8  -- draw a line of on-screen debug text for the invite UI
//   UpdatePrepareForInvite   0x823980B0  -- the prepare-for-invite sub-state machine tick
// plus SetModulePreparedForInvite (mark a module ready) and Update (the per-frame invite step).
//
// Members are accessed BY NAME against the layout pinned in the header. The two debug
// "invalid index" / "unknown state" assert tripwires preserve the X360 Begin/Fire/End assert
// sequence with the verbatim baked file/line.
// ============================================================================

#include "GameSource/GameState/InviteManager/BrnGameStateInviteManager.h"
#include "GameSource/GameState/SharedIO/BrnGameStateModuleInputIOInterfaces.h"
#include "GameSource/GameState/BrnGameActions.h"                                       // StartPrepareForInviteAction
#include "GameSource/GameState/BrnGameEvents.h"                                        // PerformInviteEvent

#include "GameShared/GameClasses/Core/CgsAssert.h"                                     // CgsDev::Assert::Begin/Fire/EndAssert
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"                           // CgsDev::StrStream (dynamic assert message)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h" // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"       // CgsDev::DebugRender::Draw2DText / RGBA
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"        // CgsDev::DebugManager::ThreadSafeRelease

namespace BrnGameState
{
    // ARTIST PreWorldUpdate @823A5748..823A577C inlines these two queue resets
    // and copies into the invite manager's existing +0x6A8/+0x714 members.
    void GameStateInviteManager::AppendFromPreWorldInputData(
            const GameStateModuleIO::PreWorldInputBuffer* lpInputBuffer)
    {
        mInputBindResultQueue.Clear();
        mInputUnBindResultQueue.Clear();
        mInputBindResultQueue.Append(
            *lpInputBuffer->GetControllerToGameStateInterface()->GetBindResultsQueue());
        mInputUnBindResultQueue.Append(
            *lpInputBuffer->GetControllerToGameStateInterface()->GetUnBindResultsQueue());
    }

    // The ARTIST event merge at 823A5840..823A5848 appends this first member.
    GameStateModuleIO::GameEventQueue* GameStateInviteManager::GetGameEventQueue()
    {
        return &mGameEventQueue;
    }

    // ARTIST PreWorldUpdate 823A5644..823A565C inlines the state != COUNT test.
    bool GameStateInviteManager::IsInviteInProgress()
    {
        return meInviteState != E_INVITE_STATE_COUNT;
    }

    // ------------------------------------------------------------------------
    // File-scope constants (DWARF BrnGameStateInviteManager.cpp:27-42).
    // ------------------------------------------------------------------------

    // Invite-overlay debug text style. KF_INVITE_MANAGER_TEXT_SIZE is the X360 immediate
    // value (flt_8202AC78 == 26.0f) passed as the Draw2DText scale; the colour is the
    // data-resident packed RGBA used as the text colour (the image holds 0xFF0000FF).
    static const CgsDev::RGBA KU_INVITE_MANAGER_TEXT_COLOUR(255, 0, 0, 255);
    static const f32          KF_INVITE_MANAGER_TEXT_SIZE   = 26.0f;

    // The two status-line texts and their positions, DWARF BrnGameStateInviteManager.cpp:30..38 in
    // this order: `const char[17]` / `const char[18]` arrays (the text sits inline in the unity's
    // .rdata block, ARTIST 0x8202ACxx..: not pooled string literals) and the X / Y floats the
    // Vector2 positions are built from. ARTIST keeps the four in .data (0x82CDBA38: 614.8, 64, 606.35, 64), where the XDK
    // puts a const initialised from another const. 614.8 = 750 - 16 * 26 * 0.325, 606.35 = 750 - 17 * 26 * 0.325 and
    // 64 = 90 - 26, all to the bit: the character count and the text size above. The traffic network texts
    // (0x82F29990: 251.3, 586.9, 536.85) and the hull sync text (0x82F2FE84) follow the same sum.
    static const char KAC_INVITE_MANAGER_PREPARE_INVITE_TEXT[17] = "Preparing Invite";            // :30
    static const f32  KF_INVITE_MANAGER_PREPARE_INVITE_POS_X     = 750.0f - 16.0f * KF_INVITE_MANAGER_TEXT_SIZE * 0.325f;                        // :31
    static const f32  KF_INVITE_MANAGER_PREPARE_INVITE_POS_Y     = 90.0f - KF_INVITE_MANAGER_TEXT_SIZE;                         // :32
    static const Vector2 K_INVITE_MANAGER_PREPARE_INVITE_TEXT_POS(KF_INVITE_MANAGER_PREPARE_INVITE_POS_X,
                                                                  KF_INVITE_MANAGER_PREPARE_INVITE_POS_Y); // :33
    static const char KAC_INVITE_MANAGER_PERFORM_INVITE_TEXT[18] = "Performing Invite";           // :35
    static const f32  KF_INVITE_MANAGER_PERFORM_INVITE_POS_X     = 750.0f - 17.0f * KF_INVITE_MANAGER_TEXT_SIZE * 0.325f;                       // :36
    static const f32  KF_INVITE_MANAGER_PERFORM_INVITE_POS_Y     = 90.0f - KF_INVITE_MANAGER_TEXT_SIZE;                         // :37
    static const Vector2 K_INVITE_MANAGER_PERFORM_INVITE_TEXT_POS(KF_INVITE_MANAGER_PERFORM_INVITE_POS_X,
                                                                  KF_INVITE_MANAGER_PERFORM_INVITE_POS_Y); // :38

    // The two re-bind controller-event player indices (DWARF :41/:42). The unbind request
    // targets player 0 with the "no port" sentinel (-1); the bind request targets player 0
    // and is given the invited user's controller port from the invite params.
    static const s32 KI_PLAYER_TO_UNBIND = 0;
    static const s32 KI_PLAYER_TO_BIND   = 0;

    // The verbatim X360-baked assert source path for this file (preserved exactly).
    #define KAC_INVITE_MANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/InviteManager/BrnGameStateInviteManager.cpp"

    // The ids Update posts: the two game events this manager queues for the game state (reference
    // E_EVENT_UPDATE_PREPARE_FOR_INVITE 60 and E_EVENT_PERFORM_INVITE 62, one below on the console like
    // E_EVENT_PREPARED_FOR_INVITE). The game action that hands the invite to the other modules is
    // GameStateModuleIO::StartPrepareForInviteAction (E_ACTION_START_PREPARE_FOR_INVITE 92).
    static const s32 KI_EVENT_UPDATE_PREPARE_FOR_INVITE = 59;
    static const s32 KI_EVENT_PERFORM_INVITE            = 61;

    // The record a module posts (action 94) when it is ready for the invite: which module.
    struct PreparedForInviteAction
    {
        u32 meModulePreparedForInvite;   // +0x00, the module's bit in mModulePreparedBitArray
    };

    // ========================================================================
    // CheckPreparedForInvite @ 0x82363F78
    //
    // Look for the first ZERO bit of the per-module prepared-bit array (a module that has NOT
    // yet reported ready) through BitArray<2>::FindFirstZero, DWARF's one call here (the X360
    // inlines it: the probe loop, 0x82363FCC..0x82364110). If every module is prepared (no
    // zero bit: -1) AND the prepare sub-state has reached DONE, or the local-user-change flag
    // is set, advance the top-level invite state to START_PERFORM_INVITE.
    // ========================================================================
    void GameStateInviteManager::CheckPreparedForInvite()
    {
        if ((mModulePreparedBitArray.FindFirstZero() == CgsContainers::BitArray<2>::KI_INVALID_BITINDEX
             && mePrepareInviteSubstate == E_PREPARE_INVITE_SUBSTATE_DONE)
            || mInviteOrJoinParams.mbIsLocalUserChangeNeeded)
        {
            meInviteState = E_INVITE_STATE_START_PERFORM_INVITE;
        }
    }

    // ========================================================================
    // ProcessBindResults @ 0x82391F18
    //
    // Drain the input bind-result queue. For each result whose player index is 0 (the local
    // re-bind), inspect the result code: a non-zero code means the bind FAILED, so queue an
    // invite-failed game event (type 62); a zero code means the bind SUCCEEDED, so advance the
    // prepare sub-state to DONE.
    // ========================================================================
    void GameStateInviteManager::ProcessBindResults()
    {
        // DWARF BrnGameStateInviteManager.cpp:384 / :385: liIndex and a by-value BindResult, declared apart.
        s32 liIndex;
        CgsInput::InputIO::BindResult lBindResult;
        for (liIndex = 0; liIndex < mInputBindResultQueue.GetLength(); ++liIndex)
        {
            lBindResult = mInputBindResultQueue.GetEvent(liIndex);
            if (lBindResult.miPlayer == 0)
            {
                if (lBindResult.meResultCode == 0)
                {
                    mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_DONE;
                }
                else
                {
                    // Bind failed -- raise an invite-failed event into the game event queue.
                    u8 laEvent[1] = { 0 };
                    mGameEventQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(laEvent), 62, 1);
                }
            }
        }
    }

    // ========================================================================
    // ProcessGameStateActions @ 0x8236DA50
    //
    // Walk the per-frame GameState action queue (a VariableEventQueue<13312,16>). Two action
    // types are handled: a "module prepared for invite" action (type 94 / 0x5E) marks the
    // sending module ready via SetModulePreparedForInvite; a "cancel invite" action (type 96 /
    // 0x60) clears the prepared-bit array and forces the invite to its terminal states
    // (top-level PERFORM_INVITE-done, prepare sub-state COUNT).
    // ========================================================================
    void GameStateInviteManager::ProcessGameStateActions(GameStateModuleIO::GameActionQueue* lpActionQueue)
    {
        // DWARF BrnGameStateInviteManager.cpp:419 / :420 / :421: lpAction, liActionSize, liActionType. The
        // out-parameters are not seeded: ARTIST has no `stw 0,0x50(r1)` / `stw 0,0x54(r1)` before GetFirstEvent
        // (0x8236DA64..0x8236DA70). The two actions are cases of one switch (compare 0x5e, then 0x60, the 94
        // arm laid out after the 96 arm: 0x8236DA8C..0x8236DAB4).
        const CgsModule::Event* lpAction;
        s32 liActionSize;
        s32 liActionType = lpActionQueue->GetFirstEvent(&lpAction, &liActionSize);
        while (lpAction != 0)
        {
            switch (liActionType)
            {
            case 94:
                SetModulePreparedForInvite(lpAction);
                break;
            case 96:
                mModulePreparedBitArray.UnSetAll();
                meInviteState           = static_cast<EInviteState>(E_INVITE_STATE_COUNT);
                mePrepareInviteSubstate = static_cast<EPrepareInviteSubState>(E_PREPARE_INVITE_SUBSTATE_COUNT);
                break;
            }
            liActionType = lpActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
        }
    }

    // ========================================================================
    // ProcessUnbindResults @ 0x82391E88
    //
    // Drain the input unbind-result queue (mirror of ProcessBindResults). For each result whose
    // player index is 0: a non-zero result code means the unbind FAILED, so queue an
    // invite-failed game event (type 62); a zero code means the unbind SUCCEEDED, so advance the
    // prepare sub-state to BIND_NEW_CONTROLLER.
    // ========================================================================
    void GameStateInviteManager::ProcessUnbindResults()
    {
        // DWARF BrnGameStateInviteManager.cpp:334 / :335: liIndex and a by-value UnBindResult, declared apart.
        s32 liIndex;
        CgsInput::InputIO::UnBindResult lUnbindResult;
        for (liIndex = 0; liIndex < mInputUnBindResultQueue.GetLength(); ++liIndex)
        {
            lUnbindResult = mInputUnBindResultQueue.GetEvent(liIndex);
            if (lUnbindResult.miPlayer == 0)
            {
                if (lUnbindResult.meResultCode == 0)
                {
                    mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_BIND_NEW_CONTROLLER;
                }
                else
                {
                    // Unbind failed -- raise an invite-failed event into the game event queue.
                    u8 laEvent[1] = { 0 };
                    mGameEventQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(laEvent), 62, 1);
                }
            }
        }
    }

    // ========================================================================
    // RenderDebugText @ 0x82357DA8
    //
    // Draw one line of on-screen debug text (the invite-state overlay) through the CgsDev debug
    // system: construct a stack DebugInterface (acquires the debug manager), grab its buffered
    // renderer, and queue a 2D text draw at lTextPosition in the invite text colour/size. The
    // interface destructor releases the manager.
    // ========================================================================
    void GameStateInviteManager::RenderDebugText(const char* lpcDebugText, Vector2 lTextPosition)
    {
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.GetRender().Draw2DText(lpcDebugText, lTextPosition,
                                               KF_INVITE_MANAGER_TEXT_SIZE, KU_INVITE_MANAGER_TEXT_COLOUR);
    }

    // ========================================================================
    // UpdatePrepareForInvite @ 0x823980B0
    //
    // The prepare-for-invite controller re-bind sub-state machine, ticked once per frame while
    // an invite is in progress:
    //   UNBIND_EXISTING_CONTROLLER  -> queue an unbind request (player 0, no port), advance to WAIT_UNBIND
    //   WAIT_UNBIND_..._RESULT      -> drain unbind results
    //   BIND_NEW_CONTROLLER         -> queue a bind request (player 0, invited user's port), advance to WAIT_BIND
    //   WAIT_BIND_..._RESULT        -> drain bind results
    //   DONE / COUNT                -> nothing
    //   default                     -> "unknown state" assert (verbatim file/line 296)
    // ========================================================================
    void GameStateInviteManager::UpdatePrepareForInvite()
    {
        switch (mePrepareInviteSubstate)
        {
            case E_PREPARE_INVITE_SUBSTATE_UNBIND_EXISTING_CONTROLLER:
            {
                CgsInput::InputIO::BaseInputEvent lUnbindRequest;
                lUnbindRequest.miPlayer = KI_PLAYER_TO_UNBIND;   // 0
                lUnbindRequest.miPort   = -1;                    // KI_PLAYER_TO_UNBIND port sentinel
                mOutputUnBindRequestQueue.AddEvent(lUnbindRequest);
                mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_WAIT_UNBIND_EXISTING_CONTROLLER_RESULT;
                break;
            }

            case E_PREPARE_INVITE_SUBSTATE_WAIT_UNBIND_EXISTING_CONTROLLER_RESULT:
            {
                ProcessUnbindResults();
                break;
            }

            case E_PREPARE_INVITE_SUBSTATE_BIND_NEW_CONTROLLER:
            {
                CgsInput::InputIO::BaseInputEvent lBindRequest;
                lBindRequest.miPlayer = KI_PLAYER_TO_BIND;       // 0
                lBindRequest.miPort   = mInviteOrJoinParams.miUserControllerPort;
                mOutputBindRequestQueue.AddEvent(lBindRequest);
                mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_WAIT_BIND_NEW_CONTROLLER_RESULT;
                break;
            }

            case E_PREPARE_INVITE_SUBSTATE_WAIT_BIND_NEW_CONTROLLER_RESULT:
            {
                ProcessBindResults();
                break;
            }

            case E_PREPARE_INVITE_SUBSTATE_DONE:
            case E_PREPARE_INVITE_SUBSTATE_COUNT:
                break;

            default:
            {
                CGS_FAIL_STREAM_AT("Unknown state in GameStateInviteManager::UpdatePrepareForInvite: "
                                   << static_cast<s32>(mePrepareInviteSubstate) << "\n",
                                   KAC_INVITE_MANAGER_FILE, 296);
                break;
            }
        }
    }

    // ========================================================================
    // SetModulePreparedForInvite
    //
    // A module reported ready for the invite: set its bit in the prepared-bit array.
    // ========================================================================
    void GameStateInviteManager::SetModulePreparedForInvite(const CgsModule::Event* lpAction)
    {
        const PreparedForInviteAction* lpPreparedForInviteAction =
            reinterpret_cast<const PreparedForInviteAction*>(lpAction);
        CGS_ASSERT_AT(lpPreparedForInviteAction, "lpPreparedForInviteAction", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/InviteManager/BrnGameStateInviteManager.cpp", 505);

        mModulePreparedBitArray.SetBit(lpPreparedForInviteAction->meModulePreparedForInvite);
    }

    // ========================================================================
    // Update
    //
    // Once per game-state frame: clear this frame's game events, take the module-ready / cancel
    // actions, and step the invite:
    //   START_INVITE         -> post the invite parameters to the other modules, PREPARE_FOR_INVITE
    //   PREPARE_FOR_INVITE   -> status text, the update-prepare event, the controller re-bind step
    //                           and the all-modules-ready check
    //   START_PERFORM_INVITE -> queue the perform-invite event with the parameters, PERFORM_INVITE
    //   PERFORM_INVITE       -> status text
    //   COUNT                -> nothing (cancelled)
    // then hand this frame's controller bind / unbind requests to the output buffer and clear them.
    // ========================================================================
    void GameStateInviteManager::Update(GameStateModuleIO::OutputBuffer* lpOutputBuffer,
                                        GameStateModuleIO::GameActionQueue* lpGameActionQueue)
    {
        mGameEventQueue.Clear();
        ProcessGameStateActions(lpGameActionQueue);

        switch (meInviteState)
        {
            case E_INVITE_STATE_START_INVITE:
            {
                GameStateModuleIO::StartPrepareForInviteAction lStartPrepareForInviteAction;   // DWARF :167
                lStartPrepareForInviteAction.mInviteParams = mInviteOrJoinParams;
                lpOutputBuffer->GetGameActionQueue()->AddGameAction(lStartPrepareForInviteAction);
                meInviteState = E_INVITE_STATE_PREPARE_FOR_INVITE;
                break;
            }

            case E_INVITE_STATE_PREPARE_FOR_INVITE:
            {
                RenderDebugText(KAC_INVITE_MANAGER_PREPARE_INVITE_TEXT, K_INVITE_MANAGER_PREPARE_INVITE_TEXT_POS);
                // A one-byte event the console posts without writing its payload (ARTIST 0x8239AEC8..0x8239AED8:
                // no store to the stack byte before AddEvent).
                u8 lu8UpdatePrepareForInvite;
                mGameEventQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lu8UpdatePrepareForInvite),
                                         KI_EVENT_UPDATE_PREPARE_FOR_INVITE, sizeof(lu8UpdatePrepareForInvite));
                UpdatePrepareForInvite();
                CheckPreparedForInvite();
                break;
            }

            case E_INVITE_STATE_START_PERFORM_INVITE:
            {
                GameStateModuleIO::PerformInviteEvent lPerformInviteEvent;   // DWARF :192
                lPerformInviteEvent.mInviteParams = mInviteOrJoinParams;
                mGameEventQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lPerformInviteEvent),
                                         KI_EVENT_PERFORM_INVITE, sizeof(lPerformInviteEvent));
                meInviteState = E_INVITE_STATE_PERFORM_INVITE;
                break;
            }

            case E_INVITE_STATE_PERFORM_INVITE:
                RenderDebugText(KAC_INVITE_MANAGER_PERFORM_INVITE_TEXT, K_INVITE_MANAGER_PERFORM_INVITE_TEXT_POS);
                break;

            case E_INVITE_STATE_COUNT:
                break;

            default:
            {
                CGS_FAIL_STREAM_AT("Unknown state in GameStateInviteManager: " << static_cast<s32>(meInviteState) << "\n",
                                   KAC_INVITE_MANAGER_FILE, 209);
                break;
            }
        }

        lpOutputBuffer->GetGameStateToControllerInterface()->GetBindRequestQueue()->Append(mOutputBindRequestQueue);
        lpOutputBuffer->GetGameStateToControllerInterface()->GetUnBindRequestQueue()->Append(mOutputUnBindRequestQueue);
        mOutputBindRequestQueue.Clear();
        mOutputUnBindRequestQueue.Clear();
    }
}

// FOLDED FROM BrnGameStateInviteManager_wBT_01.cpp
// BrnGameState::GameStateInviteManager -- lifecycle (Construct / Prepare / Destruct).
//
// The console inlines all three into the owning GameStateModule (the manager sits at gsm+0x7F0):
// Construct right after PaybackManager::Construct in GameStateModule::Construct, Prepare as
// GameStateModule::Prepare's stage 17, Destruct right after ModeManager::Destruct in
// GameStateModule::Destruct.

#include "GameSource/GameState/InviteManager/BrnGameStateInviteManager.h"

namespace BrnGameState
{

// Builds the five queues, parks both state words on their COUNT sentinels (nothing in progress)
// and clears the per-module prepared bits.
void GameStateInviteManager::Construct()
{
    mGameEventQueue.Construct();
    mOutputBindRequestQueue.Construct();
    mOutputUnBindRequestQueue.Construct();
    mInputBindResultQueue.Construct();
    mInputUnBindResultQueue.Construct();

    mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_COUNT;
    meInviteState           = E_INVITE_STATE_COUNT;
    mModulePreparedBitArray.UnSetAll();
}

// Prepares the game-event queue, clears the prepared bits, empties the queue. Always succeeds.
bool GameStateInviteManager::Prepare()
{
    mGameEventQueue.Prepare();
    mModulePreparedBitArray.UnSetAll();
    mGameEventQueue.Clear();
    return true;
}

// Releases the game-event queue and clears the prepared bits. Always succeeds. ARTIST keeps no
// out-of-line copy: GameStateModule::Release inlines it at stage 7 (0x82375828..0x8237583C, the queue's
// address in a saved register serving both the queue's Release call and the bit array at +0x780).
bool GameStateInviteManager::Release()
{
    mGameEventQueue.Release();
    mModulePreparedBitArray.UnSetAll();
    return true;
}

// Clears the prepared bits, destructs the game-event queue and parks both state words again.
void GameStateInviteManager::Destruct()
{
    mModulePreparedBitArray.UnSetAll();
    mGameEventQueue.Destruct();

    mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_COUNT;
    meInviteState           = E_INVITE_STATE_COUNT;
}

}

// FOLDED FROM BrnGameStateInviteManager_wBT_05.cpp
// BrnGameState::GameStateInviteManager -- the two inline requests GameStateModule::ProcessGameEvents
// makes of the invite manager (debug info BrnGameStateInviteManager.h). Neither has an
// out-of-line copy on the console: both are inlined into the request-invite and prepare-for-invite
// arms (cases 57 and 58), which is where these bodies are read from.

#include "GameSource/GameState/InviteManager/BrnGameStateInviteManager.h"

namespace BrnGameState
{

// Case 57 takes the event's parameter block by value and stores it whole (0x9C bytes) into
// mInviteOrJoinParams, before anything else the arm does.
void GameStateInviteManager::RequestInvite(BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams lParams)
{
    mInviteOrJoinParams = lParams;
}

// Cases 57 and 58 both make exactly these two stores: the invite restarts at START_INVITE (Update
// then hands the parameters to the other modules) with the controller re-bind sub-state at DONE.
void GameStateInviteManager::StartPrepareForInvite()
{
    meInviteState           = E_INVITE_STATE_START_INVITE;
    mePrepareInviteSubstate = E_PREPARE_INVITE_SUBSTATE_DONE;
}

}
