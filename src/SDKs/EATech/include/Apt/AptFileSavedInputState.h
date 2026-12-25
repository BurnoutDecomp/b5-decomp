#ifndef APT_FILE_SAVED_INPUT_STATE_H
#define APT_FILE_SAVED_INPUT_STATE_H

// ===========================================================================
// EATech Apt -- AptFileSavedInputState: one file of a saved-input replay and how far it is.
//
// Two words: the file's name (its release is the element work of the vector deleting destructor, 0x82AEC728) and
// the state. The nested enum's name is the PS3 symbols' (updateState @0x805650 takes AptFileSavedInputState::State);
// its enumerators' names are not recovered, their values are ARTIST's (0x82AEE938, 0x82AEE980, 0x82AFD3D0).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptString/EAString.h"   // EAStringC mInputName member

struct AptFileSavedInputState
{
    enum State
    {
        E_APT_SAVED_INPUT_PENDING = 1,   // queued; its file is not loaded yet
        E_APT_SAVED_INPUT_LOADED  = 2,   // its file is loaded (ready to link)
        E_APT_SAVED_INPUT_LINKED  = 3,   // linked into the movie
        E_APT_SAVED_INPUT_PLAYED  = 4,   // replayed (consumed by the saved-input tick)
    };

    EAStringC mInputName;   // +0
    State     meState;      // +4

    // The empty record: ReAlloc's array construction stores the state word 0 and the empty string (0x82AEFC78).
    AptFileSavedInputState() : mInputName(), meState(static_cast<State>(0)) {}
    AptFileSavedInputState(const EAStringC& strName, State eState)
        : mInputName(strName), meState(eState) {}
};

#endif // APT_FILE_SAVED_INPUT_STATE_H
