#include "GameSource/World/AI/SharedIO/BrnAIModuleIO_OutputBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

// Out-of-line body for the OutputBuffer accessor the X360 build emitted in its own
// function group (@0x8276DB18). Same idiom as the sibling
// BrnAIModuleIO_OutputBuffer.cpp accessors: return the address of the member the X360
// offset names, guarded by whichever lock bit the asm names.
//
// DecFIGS declares the mutable and const GetRouteMapResponseQueue overloads.
// ARTIST 0x8279CB50 returns the same member under a read lock.

namespace BrnAI
{
namespace AIModuleIO
{
}
}
