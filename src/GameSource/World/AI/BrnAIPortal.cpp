#include "GameSource/World/AI/BrnAIPortal.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "types.hpp"
#include "rw/core/base/rwptr/ptrnative.h"              // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (FixUp / FixDown)
#include "rw/rwcore_structs.h"                         // rw::Resource::GetMemoryResource (FixUp)

// BrnAI::Portal::GetBoundaryLine @0x82764480 is header-inline (BrnAIPortal.h).
namespace BrnAI
{
    // Trivial position accessors (:256 / :259 / :262). AISection::GetMiddle @0x826771D0 uses
    // GetPositionY to lift the corner mean to the portal's height; the X360 inlines the
    // `lfs f0, 4(portal)` read, so these have no standalone symbol -- de-inlined here to the
    // named members because Portal keeps them private.

    // DecFIGS AISectionsData.h:243; ARTIST DrawPortalGeometry @0x827744C0
    // inlines the unsigned byte read at portal+0x12 for its boundary loop.

    // GetLinkSectionIndex (DWARF BrnAIPortal.h:273): the console inlines the `lhz 0x10(portal)` read
    // (AStar::Compute / RouteRequestManager); no out-of-line export. Conductor, 2026-09-03.

}
