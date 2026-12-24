#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// DWARF CgsDebugResourceTracker.h: the forms the file keeps when the resource database is compiled out. The two records hold
// one padding word each and the stream operator prints a fixed text.
namespace CgsResource
{
    struct DebugResourceInfo   // :432
    {
        u32 muPad;   // :434
    };

    struct DebugResourceTracker   // :439
    {
        u32 muPad;   // :441
    };

    // :448, header-inline: PS3 :450 inside GameDataModule::PrepareVehicleList, ARTIST 0x8266C744..0x8266C758 (the text at
    // 0x8209FEF4).
    inline CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lLhs, const DebugResourceInfo* /*lpTracker*/)
    {
        return lLhs << "[ResourceDatabaseDisabled]";
    }
}
