#include "GameShared/GameClasses/Graphics/CgsShaderConstantHashTable.h"

namespace CgsGraphics
{

CGS_STATIC_ASSERT((sizeof(ShaderConstantHashTable) == 12), "ARTIST shader constant hash table");

// Relocate both arrays and every name pointer in the native resource.
void ShaderConstantHashTable::FixUp(u8* lpBaseData)
{
    const uintptr_t luBase = reinterpret_cast<uintptr_t>(lpBaseData);
    mpuHashKeys = reinterpret_cast<u32*>(reinterpret_cast<uintptr_t>(mpuHashKeys) + luBase);
    mppcNames = reinterpret_cast<char**>(reinterpret_cast<uintptr_t>(mppcNames) + luBase);
    for (u32 luI = 0; luI < muSize; ++luI)
    {
        mppcNames[luI] = reinterpret_cast<char*>(reinterpret_cast<uintptr_t>(mppcNames[luI]) + luBase);
    }
}

// ARTIST 0x827E9B78 narrows the sorted key range by halves before scanning
// the remaining inclusive range. The parallel names array supplies the result.
const char* ShaderConstantHashTable::GetName(u32 luHash) const
{
    s32 liMinIndex = 0;
    s32 liMaxIndex = static_cast<s32>(muSize) - 1;
    s32 liSearchSize = liMaxIndex;
    for (;; liSearchSize = liMaxIndex - liMinIndex)
    {
        if (liSearchSize <= 4)
        {
            for (s32 liI = liMinIndex; liI <= liMaxIndex; ++liI)
            {
                if (luHash == mpuHashKeys[liI])
                    return mppcNames[liI];
            }
            return 0;
        }

        const s32 liPivot = liSearchSize / 2 + liMinIndex;
        const u32 luPivotHash = mpuHashKeys[liPivot];
        if (luHash == luPivotHash)
            return mppcNames[liPivot];

        if (luHash > luPivotHash)
            liMinIndex = liPivot + 1;
        else
            liMaxIndex = liPivot - 1;
    }
}

} // namespace CgsGraphics
