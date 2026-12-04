#include "GameSource/World/BrnWorldModule.h"   // WorldModule (the bridges are its members)

// ---------------------------------------------------------------------------
// WorldModule::BridgeCrashModuleToOutput
//
// Two transfers from the crash module's post-physics output buffer into the update
// output buffer: latch the crash network output interface (the setter clears the
// destination queue and appends the source's owned crashing-traffic updates), then
// append the crash module's game-event queue into the world's.
// ---------------------------------------------------------------------------
void WorldModule::BridgeCrashModuleToOutput(
    BrnWorldIO::UpdateOutputBuffer* lpOutputBuffer,
    const BrnWorld::CrashIO::OutputBuffer_PostPhysics* lpCrashOutput_PostPhysics)
{
    // Source getter (read-lock) first, destination setter (write-lock) second.
    const BrnWorld::CrashIO::NetworkOutputInterface* lpNetworkOutput =
        lpCrashOutput_PostPhysics->GetNetworkOutputInterface();
    lpOutputBuffer->SetCrashNetworkOutputInterface(lpNetworkOutput);

    // Same order for the queue leg: source getter, then destination getter, then Append.
    const BrnWorld::CrashIO::OutputBuffer_PostPhysics::GameEventQueue* lpSourceEvents =
        lpCrashOutput_PostPhysics->GetGameEventQueue();
    lpOutputBuffer->GetGameEventQueue()->Append(*lpSourceEvents);
}
