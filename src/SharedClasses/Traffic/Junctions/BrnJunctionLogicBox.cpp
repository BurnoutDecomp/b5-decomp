// BrnJunctionLogicBox.cpp -- DWARF home of the endian shims of the junction signal records
// (references/DecFIGS/dwarfdump/SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.cpp):
//   TrafficLightController::EndianSwap  cpp:45   no statement
//   JunctionLogicBox::FixUp             cpp:87   local luControllerSet (:89)
//   JunctionLogicBox::FixDown           cpp:115  local luControllerSet (:117)
// ARTIST has no standalone symbol for any of them: Hull::FixUp 0x827620A0 / FixDown 0x827622E0 walk the
// junctions and emit no code for the walk. The PS3 JunctionLogicBox::FixUp (DecFIGS ELF 0x989C44) is a loop
// of eight iterations over the inline controller array with nothing in its body, which is this body with
// the empty shim inlined. BrnTrafficUnity2 member (SharedClasses/Traffic/Junctions, after BrnTrafficHull.cpp).

#include "SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h"

namespace BrnTraffic
{
    void TrafficLightController::EndianSwap()
    {
    }

    void JunctionLogicBox::FixUp(const void* lpBaseData)
    {
        for (uint32_t luControllerSet = 0; luControllerSet < 8; luControllerSet++)
        {
            maTrafficLightControllers[luControllerSet].EndianSwap();
        }
    }

    void JunctionLogicBox::FixDown(const void* lpBaseData)
    {
        for (uint32_t luControllerSet = 0; luControllerSet < 8; luControllerSet++)
        {
            maTrafficLightControllers[luControllerSet].EndianSwap();
        }
    }
}
