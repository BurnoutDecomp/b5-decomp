#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateMachine.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#define CGS_ARTIST_FILE_CGSGUISTATEMACHINE_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/State/CgsGuiStateMachine.cpp"

// CgsGui::StateMachine, reconstructed from BURNOUT_X360_ARTIST.XEX. This home bodies
// the X360-emitted StateMachine functions split across the GUI state-machine TUs:
//
//   SetStateInterface() @ 0x824ECAC0 (CgsGuiStateMachine.h -- wires the shared interface)
//   GetState(i)  @ 0x827DDDB0  (CgsGuiStateMachine.h -- the ScriptedFsm virtual override)
//   SetStates()  @ 0x82848700  (CgsGuiStateMachine.cpp -- installs the state table)
//
// The X360 asserts forward through CGS_ASSERT (Begin/Fire/EndAssert); the original
// streamed the count/max into the message via CgsDev::StrStream -- under CGS_ASSERT the
// failure path forwards the plain condition string, and the X360-baked d:\p4 file paths /
// line numbers (148/149, 47/49/55) are dropped per project policy.

namespace CgsGui
{
    // The base ScriptedFsm() ctor (delegated to implicitly) runs ScriptedFsm::Construct (mpCurrentState=0,
    // mLuaState.Construct, sequence=0); the StateMachine adds an empty table + no interface yet. SetStates/
    // SetStateInterface populate them. (No standalone X360 export -- the ctor is inlined at the embedding
    // sites, e.g. inside BrnBaseFlow.)
    StateMachine::StateMachine()
    {
        miNumStates      = 0;
        mpStateInterface = 0;
    }

    // SetStateInterface (0x824ECAC0) and GetState (0x827DDDB0) are header-inline (CgsGuiStateMachine.h).

    // X360 0x82848700. Validate the requested count and the wired-up interface, clamp the
    // count to the table capacity, then copy each source State* into mapGuiStates and wire
    // it to mpStateInterface. The final store sets miNumStates (this+0x14).
    // DWARF CgsGuiStateMachine.cpp:43: liStateIndex :51, liMaxStatesToCopy :52; the asserts are streamed (:47 prints the
    // requested count and the cap, ARTIST 0x82848790 / 0x828487B8 operator<<(s32); :49; :55).
    void StateMachine::SetStates(State** laGuiStates, s32 liNumStates)
    {
        CGS_ASSERT_STREAM_AT(liNumStates <= KI_MAX_NUM_STATES,
                   "Attempting to add to many states in StateMachine::SetStates::\nYou are adding: " << liNumStates
                   << " states but the max is: " << KI_MAX_NUM_STATES, CGS_ARTIST_FILE_CGSGUISTATEMACHINE_CPP, 47);
        CGS_ASSERT_STREAM_AT(mpStateInterface != 0,
                   "You must set a valid state interface before calling StateMachine::SetStates", CGS_ARTIST_FILE_CGSGUISTATEMACHINE_CPP, 49);

        s32 liMaxStatesToCopy = (liNumStates < KI_MAX_NUM_STATES) ? liNumStates : KI_MAX_NUM_STATES;

        for (s32 liStateIndex = 0; liStateIndex < liMaxStatesToCopy; ++liStateIndex)
        {
            CGS_ASSERT_STREAM_AT(laGuiStates[liStateIndex] != 0, "Invalid State pointer in StateMachine::SetStates", CGS_ARTIST_FILE_CGSGUISTATEMACHINE_CPP, 55);
            mapGuiStates[liStateIndex] = laGuiStates[liStateIndex];
            mapGuiStates[liStateIndex]->SetStateInterface(mpStateInterface);
        }

        miNumStates = liMaxStatesToCopy;
    }

    // CgsGuiStateMachine.h:161 -- narrow the ScriptedFsm lookup to the GUI state type.
    // ARTIST 0x828368A8 resolves Lua GetStateName(index) before scanning object IDs.
    const State* StateMachine::GetStateByIndex(s32 liIndex)
    {
        return static_cast<const State*>(CgsFsm::ScriptedFsm::GetStateByIndex(liIndex));
    }

    // SetInEventQueue (0x827E27D0, header-inline, DWARF :175) hands the queue to the CURRENT state only.
}

#undef CGS_ARTIST_FILE_CGSGUISTATEMACHINE_CPP
