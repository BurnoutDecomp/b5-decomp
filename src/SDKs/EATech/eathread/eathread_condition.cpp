#include "SDKs/EATech/eathread/eathread_condition.h"

#include <limits.h>  // INT_MAX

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
        if (!pConditionParameters && bInitialize)
        {
            ConditionParameters parameters;
            Init(&parameters);
        }
        else
            Init(pConditionParameters);
    }

    // ARTIST82B43288: member destruction closes the block-lock semaphore first.
    Condition::~Condition()
    {
    }

    // ARTIST82B432D0.
    bool Condition::Init(const ConditionParameters* pConditionParameters)
    {
        if (pConditionParameters)
        {
            const char* const pName = pConditionParameters->mName[0] ? pConditionParameters->mName : 0;
            const bool bIntraProcess = pConditionParameters->mbIntraProcess;
            const SemaphoreParameters sp1(0, bIntraProcess, pName);
            const SemaphoreParameters sp2(1, bIntraProcess, pName);
            const MutexParameters mp(bIntraProcess, pName);

            if (mConditionData.mSemaphoreBlockQueue.Init(&sp1) &&
                mConditionData.mSemaphoreBlockLock.Init(&sp2) &&
                mConditionData.mUnblockLock.Init(&mp))
            {
                return true;
            }
        }

        return false;
    }

    // ARTIST82B43388. Unlock returns its saved recursion count; a negative
    // count exits immediately after registering the waiter, as in the binary.
    int Condition::Wait(Mutex* pMutex, const u32* pTimeoutAbsolute)
    {
        int lockResult, result;

        ++mConditionData.mnWaitersBlocked;

        lockResult = pMutex->Unlock();
        if (lockResult < 0)
            return lockResult;

        result = mConditionData.mSemaphoreBlockQueue.Wait(pTimeoutAbsolute);

        mConditionData.mUnblockLock.Lock();

        const int nWaitersToUnblock = mConditionData.mnWaitersToUnblock;

        if (nWaitersToUnblock != 0)
            --mConditionData.mnWaitersToUnblock;
        else if (++mConditionData.mnWaitersGone == (INT_MAX / 2))
        {
            mConditionData.mSemaphoreBlockLock.Wait(&kTimeoutNone);
            mConditionData.mnWaitersBlocked -= mConditionData.mnWaitersGone;
            mConditionData.mSemaphoreBlockLock.Post();
            mConditionData.mnWaitersGone = 0;
        }

        mConditionData.mUnblockLock.Unlock();

        if (nWaitersToUnblock == 1)
            mConditionData.mSemaphoreBlockLock.Post();

        lockResult = pMutex->Lock();

        if (lockResult == Mutex::kResultError)
            return kResultError;

        return result;
    }

    // ARTIST82B434D0: the semaphore gate's -1 result alone aborts a signal.
    int Condition::Signal(bool bBroadcast)
    {
        int result;
        int nSignalsToIssue;

        result = mConditionData.mUnblockLock.Lock();

        if (result < 0)
            return 0;

        if (mConditionData.mnWaitersToUnblock)
        {
            if (mConditionData.mnWaitersBlocked == 0)
            {
                mConditionData.mUnblockLock.Unlock();
                return 1;
            }

            if (bBroadcast)
            {
                nSignalsToIssue = (int)mConditionData.mnWaitersBlocked.SetValue(0);
                mConditionData.mnWaitersToUnblock += nSignalsToIssue;
            }
            else
            {
                nSignalsToIssue = 1;
                mConditionData.mnWaitersToUnblock++;
                mConditionData.mnWaitersBlocked--;
            }
        }
        else if (mConditionData.mnWaitersBlocked > mConditionData.mnWaitersGone)
        {
            if (mConditionData.mSemaphoreBlockLock.Wait(&kTimeoutNone) == Semaphore::kResultError)
            {
                mConditionData.mUnblockLock.Unlock();
                return 0;
            }

            if (mConditionData.mnWaitersGone != 0)
            {
                mConditionData.mnWaitersBlocked -= mConditionData.mnWaitersGone;
                mConditionData.mnWaitersGone = 0;
            }

            if (bBroadcast)
            {
                nSignalsToIssue = mConditionData.mnWaitersToUnblock = (int)mConditionData.mnWaitersBlocked.SetValue(0);
            }
            else
            {
                nSignalsToIssue = mConditionData.mnWaitersToUnblock = 1;
                mConditionData.mnWaitersBlocked--;
            }
        }
        else
        {
            mConditionData.mUnblockLock.Unlock();
            return 1;
        }

        mConditionData.mUnblockLock.Unlock();
        mConditionData.mSemaphoreBlockQueue.Post(nSignalsToIssue);

        return 1;
    }
}
}
