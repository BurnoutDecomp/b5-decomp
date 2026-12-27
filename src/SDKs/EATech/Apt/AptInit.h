#pragma once

#include "eathread/eathread.h"   // EA::Thread::ThreadId, GetThreadId

// ===========================================================================
// EATech Apt -- AptInit.h: the Apt runtime BRING-UP entry points.
//
// The free functions CgsGui::AptAux::InitializeApt @0x82848E50 chains to stand up
// the Apt (ActionScript player) runtime, decompiled faithfully from the X360 ARTIST
// disassembly:
//     AptSetSimulationThreadID  @0x82AD8F90   (record the sim-thread id under a lock)
//     AptSetRenderThreadID      @0x82AD8EF0   (record the render-thread id under a lock)
//     AptCommonInitialize       @0x82AE91F0   (the shared once-only static-data init)
//     AptValueInitialize        @0x82B02800   (build the AS value singletons + natives)
//     AptRenderInitialize       @0x82AEDE90   (the render clip-stack + render-item pool)
//     AptUpdateInitialize       @0x82B02D08   (the sim/update state + the AS interpreter)
//
// (AptAllocatorInitialize @0x82ADD118 -- the first entry -- is already homed inside
// BrnGuiAptRuntime.cpp; StringPool::Initialize @0x82AE3630, homed in AptInit.cpp,
// is a leaf AptCommonInitialize calls.)
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// ARTIST 0x82F733B8. Shared configuration copied by AptUpdateInitialize.
struct AptInitParmsT;
extern AptInitParmsT gAptInitParms;

// AptAllocatorInitialize @0x82ADD118 -- StaticInitialize the GC value-type sizes, then
// construct the shared non-GC (DOGMA) pool (off_8324D808) + the GC value pool
// (off_8324D834), and wire every Apt pool-pointer global off them. `a1/a2` = GC
// main/overflow bytes, `a3/a4` = DOGMA main/overflow. InitializeApt calls it with
// (0x10000, 0x4000, 0x10000, 0x4000). Returns the GC pool. Body in AptInit.cpp.
void AptAllocatorInitialize(int nGcMain, int nGcOvf, int nDogmaMain, int nDogmaOvf);

// InitializeApt @0x82848E50 -- the keystone host bring-up: the exact 6-call sequence
// (allocator + update + render + create-target + change-target + [ext-object]). `pAptAux`
// is the CgsGui::AptAux instance (the console's a1); the create-target result is stored
// into it. Homed in CgsAptAux.cpp (where AptAux::Construct/ConstructApt live).

// ARTIST 0x82AD8F90 and 0x82AD8EF0. Record the current EA thread IDs.
void AptSetSimulationThreadID();
void AptSetRenderThreadID();

// The two recorded threads and the tests against them (PS3 0xF19058, 0xF19064, 0xF19070, 0xF190B0). ARTIST expands them all
// and reads the recorded thread before it calls GetThreadId (0x82AF7A80, 0x82AE307C, 0x82B02430).
extern EA::Thread::ThreadId gAptSimThreadId;   // ARTIST 0x8324E500
extern void* gAptRenderThreadId;               // ARTIST 0x8324E504
inline EA::Thread::ThreadId AptGetRenderThreadID() { return gAptRenderThreadId; }
inline EA::Thread::ThreadId AptGetSimulationThreadID() { return gAptSimThreadId; }
inline bool AptIsSimulationThread() { return AptGetSimulationThreadID() == EA::Thread::GetThreadId(); }
inline bool AptIsRenderThread() { return AptGetRenderThreadID() == EA::Thread::GetThreadId(); }

// ARTIST 0x82AE91F0. Initialize the shared animation and string data.
void AptCommonInitialize(const AptInitParmsT* pConfig);

// AptValueInitialize @0x82B02800 -- build the process-wide AS value singletons
// (none/undefined, the boolean/lookup/register tables, the empty CIH, the rendering
// context, the Key/Global/Extension objects, the interned String value) and register
// the AS global native functions (setInterval/clearInterval/isNaN/(un)escape/boolean/
// ASSetPropFlags). Returns the last AptValueVector::ReleaseValues result (X360 r3).
void AptValueInitialize();

// ARTIST 0x82AEDE90. Initialize Apt rendering and its deferred-release queue.
void AptRenderInitialize();

// Shutdown entry points AptAux::UnInitializeApt (0x82848F70) calls, in order: AptUpdateShutdown(0) @0x82B0C170,
// AptRenderShutdown @0x82B0C2F0 and AptAllocatorShutdown @0x82AE9298 (bodies in AptInit.cpp).
void AptUpdateShutdown(int bQuiet);
void AptRenderShutdown();
void AptAllocatorShutdown();

// AptUpdateInitialize @0x82B02D08 -- bring up the Apt sim/update side: record the
// sim-thread id, copy the AptUpdateParams into the config block, lazy-run
// AptCommonInitialize + AptValueInitialize, allocate the update-side deferred vector,
// initialize the AS interpreter (AptActionInterpreter::initialize), build the single-
// list free node, and (when a2 != 0) create + select the initial AptTarget context.
// `a1` is the AptUpdateParams block (null => the built-in defaults). Returns the
// EA::Thread::Mutex::Unlock result (X360 r3).
void AptUpdateInitialize(const AptInitParmsT* lpInitParms, bool lbCreateTarget);

// The render and resource threads share this deferred-release queue.
namespace EA { namespace Thread { class Mutex; } }
extern EA::Thread::Mutex gAptFreeTextureMutex;
extern void** gAptDeferredReleaseQueue;
extern unsigned int gAptDeferredReleaseCount;

// AptUpdateTarget @0x82B0DE80 / AptUpdate @0x82B0DB68 -- the per-frame drivers are
// declared in AptTarget.h and homed in AptUpdate.cpp (the context swap + the frame
// pacer). The former AptInit.cpp duplicate body is retired at the l2 merge.
class AptTarget;
