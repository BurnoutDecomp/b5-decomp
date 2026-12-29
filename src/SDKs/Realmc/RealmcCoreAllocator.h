#pragma once

#include "SDKs/Realmc/RealmcCore.h"   // EA::Allocator::ICoreAllocator, the allocator class over this pointer

namespace RealmcCore
{

// The allocator backend pointer (ARTIST 0x832BE204), null until GetMemAllocator installs one. It belongs to the core unit
// (RealmcCoreUnity.cpp) alone: Allocator64::DoInit loads it (0x82C45614) before it stores the slot count (0x82C4561C), so the
// compiler knew that no pointer reaches it, which it knows of a file-local variable only.
static EA::Allocator::ICoreAllocator* g_pRealmcAllocator = 0;

} // namespace RealmcCore
