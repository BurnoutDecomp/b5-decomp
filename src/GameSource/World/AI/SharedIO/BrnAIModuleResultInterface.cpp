// =================================================================================================
// GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.cpp   (aicar_reset wave, 2026-08-26)
//
// The two element constructors of BrnAI::AIModuleIO's RESULT side. Both are DWARF members
// (BrnAIModuleResultInterface.h) that the X360 build INLINED at every call site, so there is no
// standalone symbol to name them after -- the attestation is the field-store sequence the callers
// emit, quoted per function below.
//
// ⭐ ResetOnTrackResult::Construct is what ResetOnTrackManager::ProcessResetOnTrackRequest
// @0x82799D38 builds on its stack before AddEvent, on BOTH its arms. Landing it as a real function
// is what keeps the FAILURE record's five fields from being written by hand at the one call site
// that happens to need them today -- an uninitialised or partly-written 48-byte record on a shared
// queue is exactly how a plausible-looking wrong pose gets read as data downstream.
// =================================================================================================

#include "GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.h"

namespace BrnAI
{
namespace AIModuleIO
{
    // ResetOnTrackResult::Construct is header-inline (DWARF BrnAIModuleResultInterface.h:38 element; see the header).
    // PlaceOnTrackRequest::Construct is header-inline (DWARF BrnAIModuleResultInterface.h:81 element; see the header).
}
}
