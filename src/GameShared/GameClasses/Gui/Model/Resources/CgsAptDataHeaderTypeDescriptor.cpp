#include "GameShared/GameClasses/Gui/Model/Resources/CgsAptDataHeaderType.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"
#include "rw/rwcore_structs.h"

namespace CgsResource
{
    // DWARF CgsAptDataHeaderType.cpp:26.
    const uint32_t KU_RESOURCEALIGNMENT = 16;
}

// ARTIST 82502C30; DecFIGS B76FC4. DWARF names the header (cpp:82) and a ResourceDescriptor local built with
// the (size, alignment) constructor (cpp:84, spelled `lResourceDesctiptor` there). A named local, unlike a
// returned temporary, keeps no seed stores for entry 0: ARTIST's {0, 1} stores skip offsets 0 and 4.
CgsResource::ResourceDescriptor CgsResource::AptDataHeaderType::GetSerialisedResourceDescriptor(const void* lpResource) const
{
    const CgsGui::AptDataHeader* lpAptDataHeader = static_cast<const CgsGui::AptDataHeader*>(lpResource);
    CgsResource::ResourceDescriptor lResourceDesctiptor(lpAptDataHeader->muSizeOfHeader, CgsResource::KU_RESOURCEALIGNMENT);
    return lResourceDesctiptor;
}
