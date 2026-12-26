#include "GameSource/AttribSys/Enums/eReverbTypes.h"

// DWARF AttribSys/Enums/eReverbTypes.cpp:9 `extern const char *[12] gaNames`: the preset names, an initialised table in
// ARTIST's data at 0x82F2CF90 (strings 0x820A95B8..0x820A94D0). Its one reader is ReverbEffect::UpdateParams's debug read-out.
namespace AttribSys { namespace Enums { namespace eReverbTypes {
const char* gaNames[KI_NUM_ENUMS] =
{
    "ReverbTypeNone", "ReverbTypeTunnel", "ReverbTypeOverpass", "ReverbTypeBridge", "ReverbTypeWarehouse",
    "ReverbTypeLargeOverheadObject", "ReverbTypeNarrowAlley", "ReverbTypeUrban", "ReverbTypeRural",
    "ReverbTypeImpactTime", "ReverbTypeSuperSloMo", "ReverbTypeCount"
};
} } }
