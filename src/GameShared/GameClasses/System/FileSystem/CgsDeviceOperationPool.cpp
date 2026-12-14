#include "GameShared/GameClasses/System/FileSystem/CgsDeviceOperationPool.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include <cstring>   // memcpy

// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   CgsFileSystem::OperationPool::AddOperation  @ 0x828E9828
//   CgsFileSystem::OperationPool::ReadOperation @ 0x828E9960

// Use the native SDK critical-section declarations.
namespace CgsFileSystem
{
    // The X360 DeviceManager ctor constructed semaphore data with bInitialize=false; this typed
    // member ctor preserves that uninitialized-handle state. Construct initializes the pool lock
    // and sequence counter; AddPhysicalDevice clears used flags and creates the OS semaphore.
    OperationPool::OperationPool()
        : mOperationCount(0, false)
    {
    }

    // ARTIST inlines this pool activation in DeviceManager::AddPhysicalDevice (0x828F9650), before
    // the slot is published and its worker starts. Its DWARF home is this file: DecFIGS names the
    // body OperationPool::Construct (CgsDeviceOperationPool.cpp:40: lock, clear the 32 used flags,
    // sem_init count 0, unlock), which the PS3 AddPhysicalDevice (0xD05A7C) calls out of line.
    // ARTIST's inlining is CgsSystemUnity's (members 43 and 47, D1).
    void OperationPool::Construct()
    {
        mFutex.Lock();
        for (s32 liIndex = 0; liIndex < KI_MAX_OPERATIONS; ++liIndex)
            mabUsedOperations[liIndex] = false;

        EA::Thread::SemaphoreParameters lParameters;
        // ARTIST 0x828F9694-0x828F96A0 sets the initial semaphore fields after construction.
        lParameters.mInitialCount = 0;
        lParameters.mbIntraProcess = true;
        lParameters.mName[0] = 0;
        (void)mOperationCount.Init(&lParameters);

        mFutex.Unlock();
    }

    // The absolute-deadline argument the X360 hands Semaphore::Wait (unk_820F6FD8). A
    // blocking ReadOperation must wait until an operation is posted, so this is the
    // wait-forever (INFINITE) sentinel the Semaphore::Wait contract documents as -1.
    static const u32 KU_WAIT_FOREVER = 0xFFFFFFFFu;

#define CGS_ARTIST_OPERATION_POOL_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\CgsDeviceOperationPool.cpp"

    // @ 0x828E9828 (DWARF CgsDeviceOperationPool.cpp:94: liIndex :96, lAutoFutex :99, the streamed assert :101)
    bool OperationPool::AddOperation(const Operation* lpOperation)
    {
        s32 liIndex;
        {
            EA::Thread::AutoFutex lAutoFutex(mFutex);

            // Sequence-counter exhaustion guard (asm: ld @0x4E60, unsigned `cmpld` against (u64)-1, 0x828E9848).
            CGS_ASSERT_STREAM_AT(muNextOperationNumber < static_cast<u64>(-1),
                "Out of operations - sounds crazy, means we must have done a million billion ticks...\n", CGS_ARTIST_OPERATION_POOL_FILE, 101);

            // Find the first free slot and store the operation there (ARTIST 0x828E98D0..0x828E992C: the copy sits
            // behind the free-slot test inside the walk, then the lock is released).
            for (liIndex = 0; liIndex < KI_MAX_OPERATIONS; ++liIndex)
            {
                if (!mabUsedOperations[liIndex])
                {
                    memcpy(&maOperations[liIndex], lpOperation, sizeof(Operation));
                    mabUsedOperations[liIndex]   = true;
                    mauOperationNumbers[liIndex] = muNextOperationNumber;
                    ++muNextOperationNumber;
                    break;
                }
            }
        }

        if (liIndex < KI_MAX_OPERATIONS)
        {
            mOperationCount.Post(1);
            return true;
        }
        return false;   // pool full
    }

    // @ 0x828E9960 (DWARF :149: lAutoFutex :161, liIndex :163, liMaxPriority :164, luEarliestNumber :165, liMaxIndex :166,
    // the streamed assert :210)
    bool OperationPool::ReadOperation(Operation* lpOutOperation)
    {
        // Block until an operation is available.
        mOperationCount.Wait(&KU_WAIT_FOREVER);

        EA::Thread::AutoFutex lAutoFutex(mFutex);

        s32 liIndex;
        s32 liMaxPriority = 0;
        u64 luEarliestNumber = 0;
        s32 liMaxIndex = -1;

        for (liIndex = 0; liIndex < KI_MAX_OPERATIONS; ++liIndex)
        {
            if (mabUsedOperations[liIndex])
            {
                if (liMaxIndex < 0)
                {
                    liMaxPriority = maOperations[liIndex].GetPriority();
                    liMaxIndex = liIndex;
                    luEarliestNumber = mauOperationNumbers[liIndex];
                }
                else if (maOperations[liIndex].GetPriority() > liMaxPriority)
                {
                    luEarliestNumber = mauOperationNumbers[liIndex];
                    liMaxPriority = maOperations[liIndex].GetPriority();
                    liMaxIndex = liIndex;
                }
                else if (maOperations[liIndex].GetPriority() == liMaxPriority &&
                         mauOperationNumbers[liIndex] < luEarliestNumber)
                {
                    luEarliestNumber = mauOperationNumbers[liIndex];
                    liMaxPriority = maOperations[liIndex].GetPriority();
                    liMaxIndex = liIndex;
                }
            }
        }

        if (liMaxIndex >= 0)
        {
            memcpy(lpOutOperation, &maOperations[liMaxIndex], sizeof(Operation));
            mabUsedOperations[liMaxIndex] = false;
            return true;
        }

        CGS_FAIL_STREAM_AT(
            "A lockable operation queue should never fail to find an operation - something dodgy is going on\n",
            CGS_ARTIST_OPERATION_POOL_FILE, 210);
        muNextOperationNumber = 0;
        return false;
    }
}

#undef CGS_ARTIST_OPERATION_POOL_FILE
