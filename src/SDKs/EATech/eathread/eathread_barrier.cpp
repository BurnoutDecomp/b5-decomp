// EA::Thread::Barrier, the two-semaphore form ARTIST links (0x82B430C8, 0x82B43168, 0x82B43AD8).
#include "SDKs/EATech/eathread/eathread_barrier.h"

namespace EA
{
namespace Thread
{
    // ARTIST 0x82B43AD8 invokes EABarrierData before Init.
    Barrier::Barrier(const BarrierParameters* pBarrierParameters, bool bInitialize)
    {
        if (!pBarrierParameters && bInitialize)
        {
            BarrierParameters parameters;
            Init(&parameters);
        }
        else
            Init(pBarrierParameters);
    }

    // ARTIST 0x82B430C8: both phase semaphores start without permits.
    bool Barrier::Init(const BarrierParameters* pBarrierParameters)
    {
        if (pBarrierParameters && (mBarrierData.mnHeight == 0))
        {
            mBarrierData.mnHeight  = pBarrierParameters->mnHeight;
            mBarrierData.mnCurrent = pBarrierParameters->mnHeight;

            SemaphoreParameters sp(0, pBarrierParameters->mbIntraProcess);
            mBarrierData.mSemaphore0.Init(&sp);
            mBarrierData.mSemaphore1.Init(&sp);

            return true;
        }

        return false;
    }

    // ARTIST 0x82B43168. The last arrival re-arms the count and posts the other threads through the
    // semaphore of the current phase; the thread that then toggles the phase index is the primary one.
    int Barrier::Wait(const ThreadTime& timeoutAbsolute)
    {
        int result;
        const int nCurrentIndex = (int)mBarrierData.mnIndex;
        const int32_t nCurrent = mBarrierData.mnCurrent.Decrement();

        if (nCurrent == 0)
        {
            mBarrierData.mnCurrent = mBarrierData.mnHeight;

            if (mBarrierData.mnHeight > 1)
            {
                Semaphore* const pSemaphore = (nCurrentIndex == 0 ? &mBarrierData.mSemaphore0 : &mBarrierData.mSemaphore1);
                result = pSemaphore->Post(mBarrierData.mnHeight - 1);
            }
            else
                result = 0;
        }
        else
        {
            Semaphore* const pSemaphore = (nCurrentIndex == 0 ? &mBarrierData.mSemaphore0 : &mBarrierData.mSemaphore1);
            result = pSemaphore->Wait(&timeoutAbsolute);

            if (result == Semaphore::kResultTimeout)
                return kResultTimeout;
        }

        if (result >= 0)
        {
            if (mBarrierData.mnIndex.SetValueConditional(1 - nCurrentIndex, nCurrentIndex))
                return kResultPrimary;

            return kResultSecondary;
        }

        return kResultError;
    }
}
}
