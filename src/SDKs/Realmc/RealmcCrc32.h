#pragma once

#include "types.hpp"

namespace RealmcCore
{
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82C44850 (called only from RealmcIface::XenonUtil,
// 0x82B53F98 / 0x82B5405C / 0x82B5406C / 0x82B540AC / 0x82B541B8). Out of line in ARTIST, outside XenonUtil's unit.
u32 Crc32(const void* lpData, u32 luLength);
}
