#ifndef EA_THREAD_EACONDITION_H
#define EA_THREAD_EACONDITION_H

#include "types.hpp"
#include "SDKs/EATech/eathread/eathread_semaphore.h"
#include "SDKs/EATech/eathread/eathread_mutex.h"

// ARTIST 0x82B43B38 constructs the SDK condition storage.
struct EAConditionData
{
    EAConditionData();

    EA::Thread::AtomicInt32 mnWaitersBlocked;
    s32 mnWaitersToUnblock;
    s32 mnWaitersGone;
    EA::Thread::Semaphore mSemaphoreBlockQueue;
    EA::Thread::Semaphore mSemaphoreBlockLock;
    EA::Thread::Mutex mUnblockLock;
};

CGS_STATIC_ASSERT((sizeof(EAConditionData) == 0x60), "ARTIST condition storage");
CGS_STATIC_ASSERT((offsetof(EAConditionData, mSemaphoreBlockQueue) == 0x0C), "ARTIST queue semaphore");
CGS_STATIC_ASSERT((offsetof(EAConditionData, mSemaphoreBlockLock) == 0x1C), "ARTIST block semaphore");
CGS_STATIC_ASSERT((offsetof(EAConditionData, mUnblockLock) == 0x30), "ARTIST condition mutex");

namespace EA
{
namespace Thread
{
    // ARTIST82B43B38/82B43BB8: two semaphores and a complete recursive Mutex.
    class Condition
    {
    public:
        enum Result { kResultOK = 0, kResultError = -1, kResultTimeout = -2 };
        Condition(const ConditionParameters* pConditionParameters = 0, bool bInitialize = true);
        ~Condition();
        bool Init(const ConditionParameters* pConditionParameters);
        int Wait(Mutex* pMutex, const u32* pTimeoutAbsolute);
        int Signal(bool bBroadcast = false);

    private:
        EAConditionData mConditionData;

        Condition(const Condition&);
        Condition& operator=(const Condition&);
    };

    CGS_STATIC_ASSERT((sizeof(Condition) == 0x60), "ARTIST Condition size");
}
}

#endif
