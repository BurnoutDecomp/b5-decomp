#include "SDKs/EATech/eathread/eathread_rwmutex.h"

namespace EA
{
namespace Thread
{
    // ARTIST82B43CA0: data construction precedes the optional Init call.
    RWMutex::RWMutex(const RWMutexParameters* pRWMutexParameters, bool bDefaultParameters)
    {
        if (!pRWMutexParameters && bDefaultParameters)
        {
            RWMutexParameters parameters;
            Init(&parameters);
        }
        else
            Init(pRWMutexParameters);
    }

    // ARTIST82B43708: initialization preserves the four bookkeeping fields.
    bool RWMutex::Init(const RWMutexParameters* pRWMutexParameters)
    {
        if (pRWMutexParameters)
        {
            MutexParameters mup(pRWMutexParameters->mbIntraProcess);
            mRWMutexData.mMutex.Init(&mup);

            ConditionParameters mop(pRWMutexParameters->mbIntraProcess);
            mRWMutexData.mReadCondition.Init(&mop);
            mRWMutexData.mWriteCondition.Init(&mop);
            return true;
        }

        return false;
    }

    // ARTIST82B43778.
    int RWMutex::Lock(LockType lockType, const u32* pTimeoutAbsolute)
    {
        int result = 0;

        mRWMutexData.mMutex.Lock();

        if (lockType == kLockTypeRead)
        {
            while (mRWMutexData.mThreadIdWriter != kThreadIdInvalid)
            {
                mRWMutexData.mnReadWaiters++;
                const int mresult = mRWMutexData.mReadCondition.Wait(&mRWMutexData.mMutex, pTimeoutAbsolute);
                mRWMutexData.mnReadWaiters--;

                if (mresult == Condition::kResultTimeout)
                {
                    mRWMutexData.mMutex.Unlock();
                    return kResultTimeout;
                }
            }

            result = ++mRWMutexData.mnReaders;
        }
        else if (lockType == kLockTypeWrite)
        {
            while ((mRWMutexData.mnReaders > 0) || (mRWMutexData.mThreadIdWriter != kThreadIdInvalid))
            {
                mRWMutexData.mnWriteWaiters++;
                const int mresult = mRWMutexData.mWriteCondition.Wait(&mRWMutexData.mMutex, pTimeoutAbsolute);
                mRWMutexData.mnWriteWaiters--;

                if (mresult == Condition::kResultTimeout)
                {
                    mRWMutexData.mMutex.Unlock();
                    return kResultTimeout;
                }
            }

            result = 1;
            mRWMutexData.mThreadIdWriter = GetThreadId();
        }

        mRWMutexData.mMutex.Unlock();

        return result;
    }

    // ARTIST82B438A8: writers have priority when the last reader releases.
    int RWMutex::Unlock()
    {
        mRWMutexData.mMutex.Lock();

        if (mRWMutexData.mThreadIdWriter != kThreadIdInvalid)
        {
            mRWMutexData.mThreadIdWriter = kThreadIdInvalid;
        }
        else
        {
            const int nNewReaders = --mRWMutexData.mnReaders;
            if (nNewReaders > 0)
            {
                mRWMutexData.mMutex.Unlock();
                return nNewReaders;
            }
        }

        if (mRWMutexData.mnWriteWaiters > 0)
            mRWMutexData.mWriteCondition.Signal(false);
        else if (mRWMutexData.mnReadWaiters > 0)
            mRWMutexData.mReadCondition.Signal(true);

        mRWMutexData.mMutex.Unlock();

        return 0;
    }
}
}
