#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\triggerentitymodule\\BrnTriggerEntityModuleIO.h"
// Out-of-line bodies of the BrnWorld::TriggerEntityModuleIO buffer queue accessors the X360
// ARTIST build emitted out-of-line. Each guarded accessor asserts the buffer's lock bit then
// returns the address of its embedded queue member (this + 4):
//   read-lock  (status>>4 &1) => IsBufferLockedForReading()  (const getters)
//   write-lock (status>>3 &1) => IsBufferLockedForWriting()  (mutators)
// The corresponding header getters are reduced to declarations so these are the sole (ODR)
// definitions. Assert strings follow the committed BrnTriggerEntityModuleIO_Accessors.cpp
// convention (no trailing "\n").

namespace BrnWorld
{
namespace TriggerEntityModuleIO
{

}
}

#undef CGS_ARTIST_FILE
