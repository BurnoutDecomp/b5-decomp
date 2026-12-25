#include "GameSource/GameState/BrnGameStateSharedIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateSharedIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// =============================================================================
// BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface
//
// The per-mode "set up all event starts" interface: a fixed Array<EventStart,175>
// keyed by event index. Direct twin of SpecificGameModeEventInterface (same 175
// capacity, same linear-scan-then-Append shape); the EventStart element is 48 bytes.
//
//   AddEventStart    X360 0x82361398
//
// X360-authoritative behaviour. The original streamed the dynamic
// "Array container out of space, Length: <n>, Capacity: <c>" message into the assert
// buffer; the equivalent static CGS_ASSERT condition is used here (the same condition the
// generic Array<T,N>::Append asserts), matching the project's container assert convention.
// =============================================================================

namespace BrnGameState
{
namespace GameStateModuleIO
{


} // namespace GameStateModuleIO
} // namespace BrnGameState

#undef CGS_ARTIST_FILE
