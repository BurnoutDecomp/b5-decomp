#ifndef CGS_DEVICE_ASYNC_OP_H
#define CGS_DEVICE_ASYNC_OP_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "types.hpp"
#include "GameShared/GameClasses/System/FileSystem/CgsDeviceManager.h"  // CgsFileSystem::Handle, GetDeviceManager, DeviceManager async ops
#include "eathread/eathread_semaphore.h"                                // EA::Thread::Semaphore

// CgsFileSystem::AsyncOp - a one-shot async file operation. The producer issues exactly one
// Open/Read/Write/Close, then blocks on Wait() until the device worker thread fires the completion
// callback (which records the result/handle/size and posts the semaphore). Recovered from
// BURNOUT_X360_ARTIST.XEX + the DecFIGS DWARF (CgsDeviceAsyncOp.h). The "one operation in flight"
// rule is enforced by mbOperating: issuing a second op before Wait()-ing the first asserts.

namespace CgsFileSystem
{
    struct AsyncOp
    {
        AsyncOp();   // @ 0x828DE2F8; provider in mounted Devices/CgsDeviceAsyncOp.cpp

        // Issue an async operation; each asserts no prior op is still in flight, latches mbOperating,
        // and hands the op to the device manager with CompletionCallback / this as the continuation.
        void Open(const char* lpcFileName, u32 luFlags, s32 liPriority);                                  // @ 0x828F2300
        void Read(Handle lHandle, u64 luPosition, void* lpBuffer, u32 luBufferSize, s32 liPriority);      // @ 0x828F23D8
        void Close(Handle lHandle, s32 liPriority);                                                       // @ 0x828F24C0

        // Block until the in-flight operation completes (asserts one is in flight), then clear it.
        void Wait();   // @ 0x828DE338
        bool IsDone(); // @ 0x828DE3E8

        // Results of the last completed operation. The handle and result accessors assert that
        // the prior operation was waited before exposing the cached values.
        u64    GetLastOperationSize()   const { return muSize; }
        // ARTIST 0x826610A8 asserts the operation was waited before returning its handle.
        Handle GetLastOperationHandle();
        // ARTIST 0x82661160 and DWARF :93: non-const, with the outstanding-op
        // assertion before loading the result. Defined by the same mounted provider.
        s32    GetLastOperationResult();

    private:
        // The device worker's completion continuation: record the op outcome and wake Wait().
        static void CompletionCallback(s32 liResult, Handle lHandle, u64 luSize, void* lpContext);   // @ 0x828DE4A0

        EA::Thread::Semaphore mSemaphore;     // posted by CompletionCallback, waited by Wait()
        Handle                mHandle;        // handle from the last completed op
        volatile s32          miResult;       // result code from the last completed op
        volatile u64          muSize;         // byte count from the last completed op
        volatile bool         mbOperating;    // true while an op is in flight (gates re-issue / Wait)
    };
}

#ifndef CGS_ARTIST_CGSDEVICEASYNCOP_H_FILE
#define CGS_ARTIST_CGSDEVICEASYNCOP_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\CgsDeviceAsyncOp.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsFileSystem {
    // ARTIST 0x826610A8. Assertion continuation still returns the copied handle.
    inline Handle AsyncOp::GetLastOperationHandle()
    {
        if (mbOperating)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lAssertMessage(
                CgsDev::Assert::gpcMessageBuffer,
                CgsDev::Assert::giMessageBufferSize);
            lAssertMessage << "Last operation has not been waited before\n";
            CgsDev::Assert::FireAssert(
                CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_CGSDEVICEASYNCOP_H_FILE,
                152));
            CgsDev::Assert::EndAssert();
        }
        return mHandle;
    }

    // ARTIST 0x82661160. Assertion continuation still returns the stored result.
    inline s32 AsyncOp::GetLastOperationResult()
    {
        if (mbOperating)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lAssertMessage(
                CgsDev::Assert::gpcMessageBuffer,
                CgsDev::Assert::giMessageBufferSize);
            lAssertMessage << "Last operation has not been waited before\n";
            CgsDev::Assert::FireAssert(
                CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_CGSDEVICEASYNCOP_H_FILE,
                159));
            CgsDev::Assert::EndAssert();
        }
        return miResult;
    }
}

#endif // CGS_DEVICE_ASYNC_OP_H
