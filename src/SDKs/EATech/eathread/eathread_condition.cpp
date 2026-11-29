#include "SDKs/EATech/eathread/eathread_condition.h"

EAConditionData::EAConditionData()
    : mnWaitersBlocked(0), mnWaitersToUnblock(0), mnWaitersGone(0)
    , mSemaphoreBlockQueue(0, false), mSemaphoreBlockLock(0, false), mUnblockLock(0, false)
{
}

namespace EA
{
namespace Thread
{
    // ARTIST 0x82B43BB8 invokes EAConditionData before Init.
    Condition::Condition(const ConditionParameters* pConditionParameters, bool bInitialize)
    {
        ConditionParameters lDefault;
        if (!pConditionParameters && bInitialize)
            pConditionParameters = &lDefault;
        Init(pConditionParameters);
    }

    // ARTIST82B43288: member destruction closes the block-lock semaphore first.
    Condition::~Condition()
    {
    }

    // ARTIST82B432D0.
    bool Condition::Init(const ConditionParameters* pConditionParameters)
    {
        if (!pConditionParameters)
            return false;
        const char* pName = pConditionParameters->mName[0] ? pConditionParameters->mName : 0;
        const bool bIntraProcess = pConditionParameters->mbIntraProcess;
        SemaphoreParameters lQueueParams(0, bIntraProcess, pName);
        SemaphoreParameters lLockParams(1, bIntraProcess, pName);
        MutexParameters lMutexParams(bIntraProcess, pName);
        if (!mConditionData.mSemaphoreBlockQueue.Init(&lQueueParams))
            return false;
        if (!mConditionData.mSemaphoreBlockLock.Init(&lLockParams))
            return false;
        return mConditionData.mUnblockLock.Init(&lMutexParams);
    }

    // ARTIST82B43388. Unlock returns its saved recursion count; a negative
    // count exits immediately after registering the waiter, as in the binary.
    int Condition::Wait(Mutex* pMutex, const u32* pTimeoutAbsolute)
    {
        mConditionData.mnWaitersBlocked.Increment();
        const int nUnlock = pMutex->Unlock();
        if (nUnlock < 0)
            return nUnlock;

        const int nWaitResult = mConditionData.mSemaphoreBlockQueue.Wait(pTimeoutAbsolute);
        mConditionData.mUnblockLock.Lock();
        const s32 nToUnblock = mConditionData.mnWaitersToUnblock;
        if (nToUnblock)
            mConditionData.mnWaitersToUnblock = nToUnblock - 1;
        else if (++mConditionData.mnWaitersGone == 0x3FFFFFFF)
        {
            mConditionData.mSemaphoreBlockLock.Wait(&kTimeoutNone);
            mConditionData.mnWaitersBlocked.Add(-mConditionData.mnWaitersGone);
            mConditionData.mSemaphoreBlockLock.Post(1);
            mConditionData.mnWaitersGone = 0;
        }
        mConditionData.mUnblockLock.Unlock();
        if (nToUnblock == 1)
            mConditionData.mSemaphoreBlockLock.Post(1);
        if (pMutex->Lock() == Mutex::kResultError)
            return kResultError;
        return nWaitResult;
    }

    // ARTIST82B434D0: the semaphore gate's -1 result alone aborts a signal.
    int Condition::Signal(bool bBroadcast)
    {
        if (mConditionData.mUnblockLock.Lock() < 0)
            return 0;
        int nPostCount;
        if (mConditionData.mnWaitersToUnblock)
        {
            if (!mConditionData.mnWaitersBlocked)
            {
                mConditionData.mUnblockLock.Unlock();
                return 1;
            }
            if (bBroadcast)
            {
                nPostCount = mConditionData.mnWaitersBlocked.SetValue(0);
                mConditionData.mnWaitersToUnblock += nPostCount;
            }
            else
            {
                nPostCount = 1;
                ++mConditionData.mnWaitersToUnblock;
                mConditionData.mnWaitersBlocked.Decrement();
            }
        }
        else
        {
            if (mConditionData.mnWaitersBlocked <= mConditionData.mnWaitersGone)
            {
                mConditionData.mUnblockLock.Unlock();
                return 1;
            }
            if (mConditionData.mSemaphoreBlockLock.Wait(&kTimeoutNone) == -1)
            {
                mConditionData.mUnblockLock.Unlock();
                return 0;
            }
            if (mConditionData.mnWaitersGone)
            {
                mConditionData.mnWaitersBlocked.Add(-mConditionData.mnWaitersGone);
                mConditionData.mnWaitersGone = 0;
            }
            if (bBroadcast)
            {
                nPostCount = mConditionData.mnWaitersBlocked.SetValue(0);
                mConditionData.mnWaitersToUnblock = nPostCount;
            }
            else
            {
                nPostCount = mConditionData.mnWaitersToUnblock = 1;
                mConditionData.mnWaitersBlocked.Decrement();
            }
        }
        mConditionData.mUnblockLock.Unlock();
        mConditionData.mSemaphoreBlockQueue.Post(nPostCount);
        return 1;
    }
}
}
