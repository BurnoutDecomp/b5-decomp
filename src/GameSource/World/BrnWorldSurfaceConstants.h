#pragma once

// BrnWorldSurfaceConstants.h (DWARF GameSource/World).

#include "types.hpp"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"   // Attrib::StringToKey

namespace BrnWorld
{
    // DWARF :34, `const Attribute::Key`: the collection key of the world's surface list (SURFACELIST.BIN). Hashed at start-up in every
    // unity that includes this header: ARTIST 0x82C4B988 (read by WorldEntityModule::PrepareSurfaceList 0x822F9C58), 0x82C5B5F8
    // (VehicleManager::UpdateVehiclePhysics 0x82645144), 0x82C6A9D8 (WorldModule::Prepare 0x827D5B6C), each a 64-bit store, so the
    // type is the 64-bit one (the tree's Attribute::Key is 32 bits wide).
    const u64 K_SURFACE_LIST_KEY = Attrib::StringToKey("340654");
}
