#ifndef GAMESHARED_GAMECLASSES_NUMERIC_CGSBRANCHLESSOPERATIONS_H
#define GAMESHARED_GAMECLASSES_NUMERIC_CGSBRANCHLESSOPERATIONS_H

#include "types.hpp"
#include "rw/core/stdc/util.h"   // rw::core::stdc::Min, Max (the debug checks)

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// =============================================================================
// CgsBranchlessOperations.h  (OWNING HEADER for CgsNumeric branchless min/max)
//
// Home for the branchless integer Min/Max helpers. The DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameShared/GameClasses/Numeric/CgsBranchlessOperations.h)
// attests:
//   CgsBranchlessOperations.h:43  int32_t  Max(int32_t, int32_t);
//   CgsBranchlessOperations.h:55  int32_t  Min(int32_t, int32_t);
//   CgsBranchlessOperations.h:79  uint32_t Min(uint32_t, uint32_t);   (debug check at :86)
//
// ARTIST's IntClamp (0x826895D0) and SetMixerInputValue (0x82680610) inline
// both signed helpers and their diagnostics. The XDK needs __forceinline to
// retain this inlining in SetMixerInputValue. The original subtracts in 64
// bits, then sign-extends the low 32 bits of the difference and shift result
// before masking. The debug checks compare with the corresponding signed Min
// or Max and use the original source lines 62 and 50.
// =============================================================================

namespace CgsNumeric
{

// CgsBranchlessOperations.h:43. Branchless signed maximum (asserts against the
// branchy reference, firing at line 50).
__forceinline s32 Max(s32 li0, s32 li1)
{
    const s64 li64_0 = li0;
    const s64 li64_1 = li1;
    const s64 li64Diff = li64_0 - li64_1;
    const s64 li64Sign = li64Diff >> 31;
    const s32 liResult = static_cast<s32>(li64_0) - (static_cast<s32>(li64Sign) & static_cast<s32>(li64Diff));

    CGS_ASSERT_AT(liResult == rw::core::stdc::Max( li0, li1 ),
               "liResult == rw::core::stdc::Max( li0, li1 )",
                   "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsBranchlessOperations.h", 50);

    return liResult;
}

// CgsBranchlessOperations.h:55. Branchless signed minimum (asserts against the
// branchy reference, firing at line 62).
__forceinline s32 Min(s32 li0, s32 li1)
{
    const s64 li64_0 = li0;
    const s64 li64_1 = li1;
    const s64 li64Diff = li64_0 - li64_1;
    const s64 li64Sign = li64Diff >> 31;
    const s32 liResult = static_cast<s32>(li64_1) + (static_cast<s32>(li64Sign) & static_cast<s32>(li64Diff));

    CGS_ASSERT_AT(liResult == rw::core::stdc::Min( li0, li1 ),
               "liResult == rw::core::stdc::Min( li0, li1 )",
                   "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsBranchlessOperations.h", 62);

    return liResult;
}

// CgsBranchlessOperations.h:79. Branchless unsigned minimum. DWARF's locals (the _compile entry of
// BrnWorldUnity.cpp:4165) are li64_0 :81, li64_1 :82, li64Diff :83, li64Sign :84 and luResult :85, then the
// debug check at :86 (ARTIST ShadowMap::ComputeOptimalViewVolume 0x827D8F88 and TrafficEntityModule::
// PreDispatchUpdate 0x8274E484 load line 86 with the relative header path). ARTIST subtracts the
// zero-extended operands in 64 bits (`clrldi` / `addi -8`), takes the 64-bit arithmetic shift (`sradi 31`),
// truncates both words (`slwi 0`) and masks.
__forceinline u32 Min(u32 lu0, u32 lu1)
{
    const s64 li64_0 = lu0;
    const s64 li64_1 = lu1;
    const s64 li64Diff = li64_0 - li64_1;
    const s64 li64Sign = li64Diff >> 31;
    const u32 luResult = static_cast<u32>(li64_1) + (static_cast<u32>(li64Sign) & static_cast<u32>(li64Diff));

    CGS_ASSERT_AT(luResult == rw::core::stdc::Min( lu0, lu1 ),
               "luResult == rw::core::stdc::Min( lu0, lu1 )",
                   "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsBranchlessOperations.h", 86);

    return luResult;
}

} // namespace CgsNumeric

#endif // GAMESHARED_GAMECLASSES_NUMERIC_CGSBRANCHLESSOPERATIONS_H
