// DWARF BrnDebugChecks.cpp:26..:62. ARTIST keeps one use, expanded in BrnGameModule::Construct (0x823CB1F8).
#include "GameSource/Game/BrnDebugChecks.h"

namespace BrnDebugChecks
{
    union DebugCheckEntry
    {
        f32 mfFloatVal;
        s32 miIntVal;
        u32 muUIntVal;
    };

    static volatile DebugCheckEntry gaChecks[E_DEBUGCHECK_TOTAL] = { { 0.0f } };   // 0x82FAE280

    void DebugSetVal(EDebugCheckEntries leIndex, bool lbValue)
    {
        gaChecks[leIndex].miIntVal = lbValue;
    }

    void DebugSetVal(EDebugCheckEntries leIndex, s32 liValue)
    {
        gaChecks[leIndex].miIntVal = liValue;
    }

    void DebugSetVal(EDebugCheckEntries leIndex, u32 luValue)
    {
        gaChecks[leIndex].muUIntVal = luValue;
    }

    void DebugSetVal(EDebugCheckEntries leIndex, f32 lfValue)
    {
        gaChecks[leIndex].mfFloatVal = lfValue;
    }
}
