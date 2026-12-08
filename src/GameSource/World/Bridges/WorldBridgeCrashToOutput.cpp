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
    // DWARF (WorldBridgeCrashToOutput.cpp) lists no local: both legs are nested calls, the source getter
    // (read-lock) evaluated before the destination one.
    lpOutputBuffer->SetCrashNetworkOutputInterface(lpCrashOutput_PostPhysics->GetNetworkOutputInterface());
    lpOutputBuffer->GetGameEventQueue()->Append(*lpCrashOutput_PostPhysics->GetGameEventQueue());
}
