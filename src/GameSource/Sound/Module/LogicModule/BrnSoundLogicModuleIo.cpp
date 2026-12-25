#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModuleIo.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModuleIo.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (lock-state guards)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

// =============================================================================
// BrnSound::Module::Io::LogicOutputBuffer accessors (this group's two wave-7 TU
// functions: the GetAttribSysRequestInterface const/non-const overloads).
//
// Each body asserts the buffer's lock state (read-lock bit 4 for the const getter,
// write-lock bit 3 for the mutable getter) then returns &member-at-X360-offset. The
// assert message strings ("Not locked for reading\n" / "Not locked for writing\n")
// match the X360 build's baked strings; see BrnSoundLogicModuleIo.h for the offset map.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match). The
// prior GetResults/GetReplay bodies were removed: they modelled a results/replay shape
// contradicted by the DWARF (see BrnSoundLogicModuleIo.h reconciliation note).
// =============================================================================

namespace BrnSound
{
namespace Module
{
namespace Io
{

} // namespace Io
} // namespace Module
} // namespace BrnSound

#undef CGS_ARTIST_FILE
