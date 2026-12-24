// BB_runtime.eathread.cpp: the EAThread bulk-build translation unit.
// Each member also compiles on its own; this file holds only their includes.
// Evidence:
// - ARTIST holds the package as one contiguous object, 0x82B42478-0x82B445C0, its members'
//   functions interleaved in several emission passes: Mutex::Init 0x82B42770, Barrier::Init
//   0x82B430C8, Condition::Init 0x82B432D0, Mutex::Mutex 0x82B43690, RWMutex::Init 0x82B43708,
//   Semaphore::Semaphore 0x82B43960, Barrier::Barrier 0x82B43AD8, Condition::Condition 0x82B43BB8.
// - Bodies are inlined across members although the callee has its own out-of-line copy:
//   Mutex::Init (0x82B42770) into Condition::Init 0x82B43364 and RWMutex::Init 0x82B43728,
//   Mutex::Unlock (0x82B42838) into Condition::Wait 0x82B433BC and RWMutex::Lock 0x82B43884,
//   ~Semaphore (0x82B42970) into ~Condition 0x82B4329C.
// The name follows EA's bulk builds (BB_runtime.job_manager.cpp, BB_runtime.rwatom.cpp in the
// PS3 DecFIGS symbols); no build names this one. Order: ARTIST's first emission pass (thread
// services, barrier, condition, mutex, semaphore).

#include "BrnEAThreadX360.cpp"
#include "eathread_barrier.cpp"
#include "eathread_barrier_data.cpp"
#include "eathread_condition.cpp"
#include "eathread_mutex.cpp"
#include "eathread_rwmutex.cpp"
#include "eathread_rwmutex_data.cpp"
#include "eathread_semaphore.cpp"
