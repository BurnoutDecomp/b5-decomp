#pragma once

// BrnDebugChecks: values one part of the game notes for another to check (DWARF BrnDebugChecks.h:26).
#include "types.hpp"

namespace BrnDebugChecks
{
    enum EDebugCheckEntries
    {
        E_DEBUGCHECK_IS_PAUSED = 0,
        E_DEBUGCHECK_TOTAL     = 1
    };

    void DebugSetVal(EDebugCheckEntries leIndex, bool lbValue);
    void DebugSetVal(EDebugCheckEntries leIndex, s32 liValue);
    void DebugSetVal(EDebugCheckEntries leIndex, u32 luValue);
    void DebugSetVal(EDebugCheckEntries leIndex, f32 lfValue);
}
