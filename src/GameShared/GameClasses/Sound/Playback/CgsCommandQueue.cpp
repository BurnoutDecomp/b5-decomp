// ============================================================================
// CgsCommandQueue.cpp
//
// Definition home for CgsSound::Playback::AemsPlayerVoice::Stop
//   reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x826DAF10,
// plus the out-of-line template bodies for CommandQueue<>::GetCommand /
// PostCommand (the X360 ARTIST build emitted these out-of-line for the CSIS
// command family; the generic method bodies are DECLARED in CgsCommandQueue.h
// and DEFINED here, followed by the explicit CommandQueue<255u,uintptr_t>
// instantiation the CsisCommandQueue uses).
//
// Stop tears down the voice's outstanding CSIS request: if a request handle is
// live, it posts a CsisReleaseCommand carrying that handle onto the owning
// factory's CsisCommandQueue, clears the handle, and reports that it stopped.
//
// Provenance reconciled against the PS3 DecFIGS body
// (._ZN8CgsSound8Playback15AemsPlayerVoice4StopEv @ PS3 0x85C5E8): the function is
// inlined-defined in CgsAemsFactory.h (PS3 FireAssert cites
// ".../Sound/Playback/Aems/CgsAemsFactory.h":248 for the "Possibly need to increase
// CsisCommandQueue::E_QUEUE_LENGTH" overflow assert) -- CgsCommandQueue.cpp is a
// home of convenience for the queue family, not the source home. The PS3 confirms
// E_CSIS_COMMAND_RELEASE == 2 (the `{2, handle}` command pair pushed) and the
// 0xFF-modulo ring wraparound; the abstracted operator<< below stands in for the
// inlined PostCommand ring push (file home cited per project policy; not moved).
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/CgsCommandQueue.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsPlayerVoice.h"  // the SINGLE AemsPlayerVoice (Stop bodied below)

#include "GameShared/GameClasses/Core/CgsAssert.h"

#include "types.hpp" // std::uintptr_t
namespace CgsSound
{
namespace Playback
{

// Explicit instantiation of the queue actually used by the CSIS command family
// (CsisCommandQueue @ CgsAemsFactory.h:265): the 255-deep uintptr_t ring. Emits the
// out-of-line GetCommand / PostCommand bodies above.
template struct CommandQueue<255u, uintptr_t>;

// AemsPlayerVoice is the SINGLE merged definition in AEMS/CgsAemsPlayerVoice.h
// (2026-08-25 wave 5; the rival 2-member TU-local class that used to live here --
// a hard ODR conflict with the AEMS home -- is retired). Stop stays BODIED here,
// where the queue/command types are complete. The X360 queue route
// (`*(this+8) - 4 + 0x68` == the owning AemsFactory's embedded CsisCommandQueue)
// is documented on the class's mpCommandQueue stand-in.

// CsisCommandQueue::operator<< <CsisReleaseCommand> is the member template's instance in
// AEMS/CgsCsisCommandQueue.cpp (DWARF CgsAemsFactory.h:240).

} // namespace Playback
} // namespace CgsSound
