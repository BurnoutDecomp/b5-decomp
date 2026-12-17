#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/FSM/CgsScriptedFsm.h"          // CgsFsm::ScriptedFsm (base)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h" // CgsGui::State, StateInterface, InputBuffer::GuiEventQueue
#include "GameShared/GameClasses/Core/CgsAssert.h"              // the header-inline members' asserts
#include "GameShared/GameClasses/Development/CgsStrStream.h"    // the streamed assert messages

// The assert path of the header-inline members: ARTIST's copies of GetState (0x827DDDB0), SetStateInterface
// (0x824ECAC0) and SetInEventQueue (0x827E27D0) load this relative spelling.
#ifndef CGS_ARTIST_CGSGUISTATEMACHINE_H_FILE
#define CGS_ARTIST_CGSGUISTATEMACHINE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/State/CgsGuiStateMachine.h"
#endif

// CgsGui::StateMachine - the GUI screen/HUD finite-state machine. A ScriptedFsm that
// owns a fixed array of up to KI_MAX_NUM_STATES (128) CgsGui::State pointers plus the
// StateInterface every owned state is wired to. SetStates installs the state table
// (validating the count, the interface and each pointer) and GetState (the ScriptedFsm
// virtual override) indexes it. Layout, the KI_MAX_NUM_STATES cap and the method set
// are from the DecFIGS DWARF (CgsGuiStateMachine.h); the member offsets are pinned by
// the X360 bodies:
//   +0x14  miNumStates       (SetStates' final store stw r24,0x14(this); GetState count check)
//   +0x18  mapGuiStates[128] (GetState index 4*(i+6) == this+0x18; SetStates this+6 words)
//   +0x218 mpStateInterface  (SetStates tests word 134 == this+0x218; == 0x18 + 128*4)
namespace CgsGui
{
    // CgsGuiStateMachine.h:81 -- the fixed state-table capacity.
    const s32 KI_MAX_NUM_STATES = 128;

    struct StateMachine : public CgsFsm::ScriptedFsm
    {

        // The members below are header-inline in DWARF (CgsGuiStateMachine.h:104 / :118 / :133 / :146 / :161 / :175, no
        // .cpp entry), so ARTIST emits them wherever they are used; its asserts name this header.

        // DWARF :104. X360 0x824ECAC0: the streamed assert's text names Construct (copied from it), line 106.
        void SetStateInterface(StateInterface* lpStateInterface)
        {
            CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface in StateMachine::Construct",
                                 CGS_ARTIST_CGSGUISTATEMACHINE_H_FILE, 106);
            mpStateInterface = lpStateInterface;
        }

        // DWARF :175. X360 0x827E27D0: the queue is asserted (:177), then handed to the current state only
        // (DWARF lpGuiState :180); State::SetInEventQueue (CgsGuiState.h:153) is inlined.
        void SetInEventQueue(InputBuffer::GuiEventQueue* lpInEventQueue)
        {
            CGS_ASSERT_STREAM_AT(lpInEventQueue != 0, "Invalid event queue", CGS_ARTIST_CGSGUISTATEMACHINE_H_FILE, 177);
            State* lpGuiState = GetCurrentState();
            if (lpGuiState != 0)
            {
                lpGuiState->SetInEventQueue(lpInEventQueue);
            }
        }

        // DWARF :118. The active state: ScriptedFsm::SetState stores the resolved CgsGui::State into the Fsm base
        // mpCurrentState (every entry of mapGuiStates is a CgsGui::State).
        State* GetCurrentState()
        {
            return static_cast<State*>(mpCurrentState);
        }

        // ---- ScriptedFsm virtual overrides ---------------------------------------------
        // X360 0x827DDDB0 (DWARF :146): bounds-checked (:148) + non-null-checked (:149) accessor into mapGuiStates.
        // Return type is covariant (CgsGui::State* : CgsFsm::ScriptedState*).
        virtual State* GetState(s32 liIndex)
        {
            CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < miNumStates, "Invalid index range in StateMachine::GetState",
                                 CGS_ARTIST_CGSGUISTATEMACHINE_H_FILE, 148);
            CGS_ASSERT_STREAM_AT(mapGuiStates[liIndex] != 0, "Attempting to get invalid state in StateMachine::GetState",
                                 CGS_ARTIST_CGSGUISTATEMACHINE_H_FILE, 149);
            return mapGuiStates[liIndex];
        }
        // DWARF :133. The table size SetState / SendEvent scan against (SetStates' final store, this+0x14).
        virtual s32    GetStateCount()
        {
            return miNumStates;
        }

        // ---- bodied by this group ------------------------------------------------------
        // X360 0x82848700: install the state table (CgsGuiStateMachine.cpp).
        void SetStates(State** lpapStates, s32 liNumStates);

        // DWARF CgsGuiStateMachine.h:161, header-inline (parameter liStateIndex): ARTIST has no out-of-line copy and
        // BrnBaseFlow::UpdateStreaming (0x824FFD48) calls CgsFsm::ScriptedFsm::GetStateByIndex (0x828368A8) directly.
        const State* GetStateByIndex(s32 liStateIndex)
        {
            return static_cast<const State*>(CgsFsm::ScriptedFsm::GetStateByIndex(liStateIndex));
        }

    private:
        s32             miNumStates;                    // +0x14
        State*          mapGuiStates[KI_MAX_NUM_STATES]; // +0x18
        StateInterface* mpStateInterface;               // +0x218
    };
}
