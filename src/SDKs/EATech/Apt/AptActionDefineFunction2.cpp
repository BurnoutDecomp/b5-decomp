#include "SDKs/EATech/Apt/AptActionDefineFunction2.h"
#include "SDKs/EATech/include/Apt/AptScriptFunction2.h"   // the action record

// AptAction_DefineFunction2::getDF2Flag @0x82AD5230 -- the record's flags halfword is at +0x0A (lha r10, 0xa(r3)).
namespace AptAction_DefineFunction2
{

int getDF2Flag(const AptScriptFunction2ByteCode* pRecord, int nFlagBit)
{
    return static_cast<s16>(pRecord->muPreloadFlags) & (1 << nFlagBit);
}

} // namespace AptAction_DefineFunction2
