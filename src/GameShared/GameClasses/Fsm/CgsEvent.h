#ifndef CGS_FSM_EVENT_H
#define CGS_FSM_EVENT_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsID.h"   // CgsID

// CgsFsm::Event - an event delivered to a CgsFsm::ScriptedFsm. Carries an id (which Lua
// transition to run) plus up to KI_MAX_VARIABLE_COUNT typed variables that are marshalled
// into the Lua state before the transition. Reconstructed from the DecFIGS DWARF (CgsEvent.h);
// the layout (variables[16] @ +0x00, id @ +0x40, count @ +0x48) matches the X360
// ScriptedFsm::SendEvent asm.

#define CGS_ARTIST_EVENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\fsm\\CgsEvent.h"

namespace CgsFsm
{
    struct Variable;

    struct Event
    {
        static const s32 KI_MAX_VARIABLE_COUNT = 16;

        // Header-inline (DWARF has no .cpp for CgsEvent; the PS3 line table expands it at CgsEvent.h:98 / :99 inside
        // State::PostUpdate, and ARTIST 0x8285BB10..0x8285BB20 stores the id and the zero count in place, nothing else).
        void  Construct(CgsID lId)
        {
            mId = lId;
            miVariableCount = 0;
        }
        CgsID GetId() const { return mId; }
        void  AddVariable(const Variable* lpVariable);
        s32   GetVariableCount() const { return miVariableCount; }
        const Variable* GetVariable(s32 liVariableIndex) const
        {
            CGS_ASSERT_AT(liVariableIndex >= 0 && liVariableIndex < miVariableCount,
                          "liVariableIndex >=0 && liVariableIndex < miVariableCount",
                          CGS_ARTIST_EVENT_FILE, 146);
            return maVariables[liVariableIndex];
        }

    private:
        const Variable* maVariables[KI_MAX_VARIABLE_COUNT];  // +0x00 (16 ptrs = 0x40 bytes)
        CgsID           mId;                                 // +0x40
        s32             miVariableCount;                     // +0x48
    };
}

#undef CGS_ARTIST_EVENT_FILE

#endif // CGS_FSM_EVENT_H
