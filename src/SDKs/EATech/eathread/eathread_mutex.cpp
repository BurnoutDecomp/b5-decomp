#include "SDKs/EATech/eathread/eathread_mutex.h"

#include <string.h>  // memset

// Data initialization inlined in ARTIST82B43690.
EAMutexData::EAMutexData()
    : mnLockCount(0), mbIntraProcess(true), mThreadId(0)
{
    ::memset(&mData, 0, sizeof(mData));
}

namespace EA
{
namespace Thread
{
    // ARTIST82B43690: Init ignores the parameter contents on this platform.
    Mutex::Mutex(const MutexParameters* pMutexParameters, bool bDefaultParameters)
    {
        if (!pMutexParameters && bDefaultParameters)
        {
            MutexParameters parameters;
            Init(&parameters);
        }
        else
            Init(pMutexParameters);
    }

    Mutex::~Mutex()
    {
        // RtlDeleteCriticalSection is a no-op in the native XDK.
        DeleteCriticalSection(&mMutexData.mMutex);
    }

    // ARTIST82B42770.
    bool Mutex::Init(const MutexParameters* pMutexParameters)
    {
        if (pMutexParameters)
        {
            mMutexData.mnLockCount = 0;
            ::InitializeCriticalSection(&mMutexData.mMutex);
            return true;
        }
        return false;
    }

    // ARTIST82B427B0: unsigned deadline comparison after a failed try-enter.
    int Mutex::Lock(const ThreadTime& timeoutAbsolute)
    {
        if (timeoutAbsolute == kTimeoutNone)
            ::EnterCriticalSection(&mMutexData.mMutex);
        else
        {
            while (!::TryEnterCriticalSection(&mMutexData.mMutex))
            {
                if (GetThreadTime() >= timeoutAbsolute)
                    return kResultTimeout;
                ::Sleep(1);
            }
        }
        return ++mMutexData.mnLockCount;
    }

    // ARTIST82B42838: save the decremented count before leaving the section.
    int Mutex::Unlock()
    {
        const int nCount = --mMutexData.mnLockCount;
        ::LeaveCriticalSection(&mMutexData.mMutex);
        return nCount;
    }
}
}
