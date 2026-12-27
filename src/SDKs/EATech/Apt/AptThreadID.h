#pragma once

// Apart from AptInit.h: ARTIST's constants before AptCIH::objectMemberSet's member tables (0x82143BA8..0x82143C4C) leave no
// room for the word that eathread.h brings, so the sources ahead of them do not see it.
#include "eathread/eathread.h"   // EA::Thread::ThreadId, GetThreadId

// The two recorded threads and the tests against them (PS3 0xF19058, 0xF19064, 0xF19070, 0xF190B0). ARTIST expands them all
// and reads the recorded thread before it calls GetThreadId (0x82AF7A80, 0x82AE307C, 0x82B02430).
extern EA::Thread::ThreadId gAptSimThreadId;   // ARTIST 0x8324E500
extern void* gAptRenderThreadId;               // ARTIST 0x8324E504
inline EA::Thread::ThreadId AptGetRenderThreadID() { return gAptRenderThreadId; }
inline EA::Thread::ThreadId AptGetSimulationThreadID() { return gAptSimThreadId; }
inline bool AptIsSimulationThread() { return AptGetSimulationThreadID() == EA::Thread::GetThreadId(); }
inline bool AptIsRenderThread() { return AptGetRenderThreadID() == EA::Thread::GetThreadId(); }
