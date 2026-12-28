#include "CgsDataBuffer.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"   // ARTIST: 0x82CD2E24..0x82CD2E30
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // 0x82CD2E34

CgsModule::DataStructure* CgsModule::DataBuffer::GetDataStructure()
{
    return mpDataStructure;
}

void CgsModule::DataBuffer::SetDataStructure(DataStructure *pDataStructure)
{
    mpDataStructure = pDataStructure;
}

bool CgsModule::DataBuffer::Prepare()
{
    mxStatusFlags.Clear();
    mpDataStructure = 0;
    return true;
}

bool CgsModule::DataBuffer::Release()
{
    mpDataStructure = 0;
    return true;
}

void CgsModule::DataBuffer::Destruct()
{
    mpDataStructure = 0;
}

void CgsModule::DataBuffer::UnlockForWrite()
{
    if (mbMultiThreaded)
        mMutex.Unlock();
    else
        mxStatusFlags.UnSetBit(0);
}

void CgsModule::DataBuffer::LockForWrite()
{
    if (mbMultiThreaded)
        mMutex.Lock(EA::Thread::RWMutex::kLockTypeWrite);
    else
        mxStatusFlags.SetBit(0);
}

void CgsModule::DataBuffer::LockForRead()
{
    if (mbMultiThreaded)
        mMutex.Lock(EA::Thread::RWMutex::kLockTypeRead);
    else
        mxStatusFlags.SetBit(1);
}

void CgsModule::DataBuffer::UnlockForRead()
{
    if (mbMultiThreaded)
        mMutex.Unlock();
    else
        mxStatusFlags.UnSetBit(1);
}

bool CgsModule::DataBuffer::IsBufferLocked()
{
    // Convenience predicate; the inlined original had no standalone body, so this
    // mirrors the lock state the other methods maintain (write bit 0, read bit 1).
    if (mbMultiThreaded)
    {
        return mMutex.GetLockCount(EA::Thread::RWMutex::kLockTypeRead) > 0 ||
               mMutex.GetLockCount(EA::Thread::RWMutex::kLockTypeWrite) > 0;
    }

    return mxStatusFlags.IsBitSet(0) || mxStatusFlags.IsBitSet(1); // Check if either read or write flag is set
}



