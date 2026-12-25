// ============================================================================
// CgsInputProcessRumbleQueues.cpp
//
// The three CgsInput::InputIO leaf functions the input module's rumble pass
// (CgsInput::InputModule::ProcessRumbleRequests) calls. Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//
//   BaseEventQueue<PlayJoltEffectEvent>::GetEvent(s32) const   @ 0x828DFEB0
//   BaseEventQueue<StopRumbleEffectEvent>::GetEvent(s32) const @ 0x828DFF58
//   PreWorldInputBuffer::GetPlayRumbleEffectEventQueue() const @ 0x828E67E8
//
// The two GetEvent bodies are the per-instantiation out-of-line const element
// accessors of CgsModule::BaseEventQueue<T> (generic body inline in
// CgsBaseEventQueue.h): assert the buffer + the index bounds (CgsBaseEventQueue.h
// :272/:274/:275) then return &mpEvents[liIndex]. The X360 renders the return as
// `sizeof(T)*liIndex + *mpEvents`, i.e. stride 60 for PlayJoltEffectEvent and
// stride 12 for StopRumbleEffectEvent (the only 12-byte member of the rumble-event
// family: BaseInputEvent[8] + miRumbleId[4]). These const overloads are distinct
// X360 functions from the non-const GetEvent instances in the per-type
// EventQueue_*_4.cpp files (which only instantiate the non-const overload), so the
// const instantiations are emitted here, this TU's own home, without disturbing
// those sibling files.
//
// The third is the PreWorldInputBuffer read-lock accessor for the play-rumble
// queue at this+256 (the queue immediately after the jolt queue) -- same shape as
// the buffer's other read-lock accessors (assert IsBufferLockedForReading, return
// the typed queue member).
// ============================================================================

#include "GameShared/GameClasses/Module/CgsEventQueue.h"
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"        // streamed assert message buffer
// ARTIST's __FILE__ for the accessor's streamed assert (string 0x82036CD8): the header, not this file.
#define CGS_ARTIST_CGSINPUTMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputModuleIO.h"

#include <cstddef>   // offsetof

// ---- per-instantiation const element accessors (bodies inline in CgsBaseEventQueue.h) ----

// @ 0x828DFEB0 - BaseEventQueue<PlayJoltEffectEvent>::GetEvent(s32) const (stride 60).
//   asm tail: mulli r11,r29,0x3C; add r3,r11,*mpEvents  (== &mpEvents[liIndex]).
template const CgsInput::InputIO::PlayJoltEffectEvent&
    CgsModule::BaseEventQueue<CgsInput::InputIO::PlayJoltEffectEvent>::GetEvent(s32) const;

// @ 0x828DFF58 - BaseEventQueue<StopRumbleEffectEvent>::GetEvent(s32) const (stride 12).
//   asm tail: slwi r11,r30,1; add r11,r30,r11; slwi r11,r11,2 (== 12*liIndex);
//   add r3,r11,*mpEvents  (== &mpEvents[liIndex]).
template const CgsInput::InputIO::StopRumbleEffectEvent&
    CgsModule::BaseEventQueue<CgsInput::InputIO::StopRumbleEffectEvent>::GetEvent(s32) const;

// ---- PreWorldInputBuffer read-lock accessor ----

namespace CgsInput
{
namespace InputIO
{

}
}
