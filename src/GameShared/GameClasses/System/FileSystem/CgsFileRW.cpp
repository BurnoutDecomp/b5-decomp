// CgsFileRW.cpp -- CgsFileSystem::File, the concrete buffered file handle, driving the raw
// rw::core::filesys::AsyncOp layer for async open/read/write/close. ARTIST asm is ground truth.
// Each entry point takes the inherited BaseFile::mFutex, asserts the file state, allocates one
// AsyncOp, submits it with the matching static *Callback trampoline, then bumps the
// outstanding-operation count; the On* handlers fold the op status into meFileState.
// The matching build preserves the original diagnostics. Other builds
// use their actual source file and line.

#include "GameShared/GameClasses/System/FileSystem/CgsFileRW.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/rwcore/filesys/asyncop.h"
#include "SDKs/EATech/rwcore/filesys/device.h"
#include "rw/core/stdc/stdc.h"

#include <new>

#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\CgsFileRW.cpp"

namespace CgsFileSystem
{
    using rw::core::filesys::Manager;

    namespace
    {
        rw::core::filesys::AsyncOp* AllocateAsyncOp()
        {
            void* lpMem = Manager::Allocate(static_cast<u32>(sizeof(rw::core::filesys::AsyncOp)));
            return lpMem ? new (lpMem) rw::core::filesys::AsyncOp() : 0;
        }

        void FreeAsyncOp(rw::core::filesys::AsyncOp* lpOp)
        {
            if (lpOp)
            {
                lpOp->~AsyncOp();
                Manager::Free(lpOp);
            }
        }
    }

    // Open @0x828F0090. Write access opens with flags 7, read access with 0.
    bool File::Open(const char* lpcFileName, FileAccess leFileAccessType, s32 liPriority, bool lbUseHDCache)
    {
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);
        (void)lbUseHDCache;   // accepted; the X360 open path ignores it here

        CGS_ASSERT_STREAM_AT(meFileState == E_FILESTATE_CLOSED, "Invalid state to perform operation\n", CGS_ARTIST_FILE, 131);
        CGS_ASSERT_STREAM_AT(muPendingOperationCount == 0, "Should only never have pending operations on open request\n", CGS_ARTIST_FILE, 132);

        mpHandle                = 0;
        mpcFileName             = lpcFileName;
        meFileAccess            = leFileAccessType;
        muLastOperationSize     = 0;
        miPriority              = liPriority;
        meFileState             = E_FILESTATE_OPENING;
        muPendingOperationCount = 1;
        muCacheId               = 0xFFFFFFFFu;   // -1: no disk-cache entry

        u32 luFileAccess = 0;
        if (leFileAccessType == E_FILEACCESS_WRITE)
        {
            luFileAccess = 7;
        }

        rw::core::filesys::AsyncOp* lpOperator = AllocateAsyncOp();
        lpOperator->Open(lpcFileName, luFileAccess, &File::OpenCallback, this, 0);
        lpOperator->SetPriority(miPriority);

        rw::core::stdc::StringnCopy(macFileName, lpcFileName, 255);
        return true;
    }

    bool File::Read(void* lpBuffer, u64 luPosition, u64 luSize)
    {
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        // Read @0x828F0248 -- record the pending read and queue the async device read.

        CGS_ASSERT_STREAM_AT(meFileState != E_FILESTATE_CLOSED, "Invalid state to perform operation\n", CGS_ARTIST_FILE, 212);
        CGS_ASSERT_STREAM_AT(mpHandle != 0, "No file handle to begin read\n", CGS_ARTIST_FILE, 213);

        muAttemptedReadOpSize    = luSize;
        muAttemptedReadFilePos   = luPosition;
        mpAttemptedReadOpAddress = lpBuffer;

        rw::core::filesys::AsyncOp* lpOperator = AllocateAsyncOp();
        lpOperator->Read(mpHandle, lpBuffer, luPosition, luSize, &File::ReadCallback, this, 0);
        lpOperator->SetPriority(miPriority);
        ++muPendingOperationCount;
        return true;
    }

    bool File::Write(const void* lpBuffer, u64 luPosition, u64 luSize)
    {
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        CGS_ASSERT_STREAM_AT(meFileState != E_FILESTATE_CLOSED, "Invalid state to perform operation\n", CGS_ARTIST_FILE, 246);
        CGS_ASSERT_STREAM_AT(meFileAccess == E_FILEACCESS_WRITE, "File has only read access. Cannot write to it\n", CGS_ARTIST_FILE, 247);
        CGS_ASSERT_STREAM_AT(mpHandle != 0, "No file handle to begin write\n", CGS_ARTIST_FILE, 248);

        // Write @0x828E81F8 -- queue the async device write.
        rw::core::filesys::AsyncOp* lpOperator = AllocateAsyncOp();
        lpOperator->Write(mpHandle, lpBuffer, luPosition, luSize, &File::WriteCallback, this, 0);
        lpOperator->SetPriority(miPriority);
        ++muPendingOperationCount;
        return true;
    }

    bool File::Close()
    {
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        CGS_ASSERT_STREAM_AT(meFileState != E_FILESTATE_CLOSED, "Invalid state to perform operation\n", CGS_ARTIST_FILE, 276);

        // Close @0x828F03E0 -- queue the async device close.
        rw::core::filesys::AsyncOp* lpOperator = AllocateAsyncOp();
        lpOperator->Close(mpHandle, &File::CloseCallback, this, 0);
        lpOperator->SetPriority(miPriority);
        ++muPendingOperationCount;
        return true;
    }

    void File::OnOpen(rw::core::filesys::AsyncOp* lpOperator)
    {
        // OnOpen @0x828E83E0 -- device open completion: -2 fail, -1 cancel, 1 success.

        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        CGS_ASSERT_STREAM_AT(meFileState == E_FILESTATE_OPENING, "Incorrect file state\n", CGS_ARTIST_FILE, 305);
        CGS_ASSERT_STREAM_AT(muPendingOperationCount > 0, "Received file event with 0 pending operations\n", CGS_ARTIST_FILE, 306);

        switch (lpOperator->GetStatus(EA::Thread::kTimeoutImmediate))
        {
            case -2:
                mpHandle    = 0;
                meFileState = E_FILESTATE_ERROR;

                CGS_FAIL_STREAM_AT("Failed to open file '" << mpcFileName << "'", CGS_ARTIST_FILE, 328);
                break;

            default:

                CGS_FAIL_STREAM_AT("Unhandled response: " << lpOperator->GetStatus(EA::Thread::kTimeoutImmediate) << "\n", CGS_ARTIST_FILE, 334);
                break;
            case -1:
                mpHandle    = 0;
                meFileState = E_FILESTATE_CLOSED;
                break;
            case 1:
                mpHandle    = lpOperator->GetResultHandle();
                meFileState = E_FILESTATE_OPEN;
                break;
        }

        --muPendingOperationCount;
        FreeAsyncOp(lpOperator);
    }

    void File::OnRead(rw::core::filesys::AsyncOp* lpOperator)
    {
        // OnRead @0x828E8670 -- device read completion: -2 -> ERROR, -1 -> OPEN, 1 -> OPEN with
        // the bytes read recorded.
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        CGS_ASSERT_STREAM_AT(meFileState != E_FILESTATE_CLOSED, "Incorrect file state\n", CGS_ARTIST_FILE, 358);
        CGS_ASSERT_STREAM_AT(muPendingOperationCount > 0, "Received file event with 0 pending operations\n", CGS_ARTIST_FILE, 359);

        switch (lpOperator->GetStatus(EA::Thread::kTimeoutImmediate))
        {
            case -2:
                meFileState = E_FILESTATE_ERROR;
                break;
            case -1:
                meFileState = E_FILESTATE_OPEN;
                break;
            case 1:
                muLastOperationSize = lpOperator->GetResultSize();
                meFileState         = E_FILESTATE_OPEN;
                break;
            default:

                CGS_FAIL_STREAM_AT("Unhandled response: " << lpOperator->GetStatus(EA::Thread::kTimeoutImmediate) << "\n", CGS_ARTIST_FILE, 394);
                break;
        }

        --muPendingOperationCount;
        FreeAsyncOp(lpOperator);
    }

    void File::OnWrite(rw::core::filesys::AsyncOp* lpOperator)
    {
        // OnWrite @0x828DCBA0 -- device write completion (same folding as OnRead).
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        CGS_ASSERT_STREAM_AT(meFileState != E_FILESTATE_CLOSED, "Incorrect file state\n", CGS_ARTIST_FILE, 417);
        CGS_ASSERT_STREAM_AT(muPendingOperationCount > 0, "Received file event with 0 pending operations\n", CGS_ARTIST_FILE, 418);

        switch (lpOperator->GetStatus(EA::Thread::kTimeoutImmediate))
        {
            case -2:
                meFileState = E_FILESTATE_ERROR;
                break;
            case -1:
                meFileState = E_FILESTATE_OPEN;
                break;
            case 1:
                muLastOperationSize = lpOperator->GetResultSize();
                meFileState         = E_FILESTATE_OPEN;
                break;
            default:

                CGS_FAIL_STREAM_AT("Unhandled response: " << lpOperator->GetStatus(EA::Thread::kTimeoutImmediate) << "\n", CGS_ARTIST_FILE, 443);
                break;
        }

        --muPendingOperationCount;
        FreeAsyncOp(lpOperator);
    }

    void File::OnClose(rw::core::filesys::AsyncOp* lpOperator)
    {
        // OnClose @0x828E8868 -- -2 -> ERROR, -1 -> OPEN, 1 -> closed (no access mode, no handle).
        FileFutexHelper lFutexHelper(mFutex, __FUNCTION__);

        CGS_ASSERT_STREAM_AT(meFileState != E_FILESTATE_CLOSED, "Incorrect file state\n", CGS_ARTIST_FILE, 466);
        CGS_ASSERT_STREAM_AT(muPendingOperationCount > 0, "Received file event with 0 pending operations\n", CGS_ARTIST_FILE, 467);

        switch (lpOperator->GetStatus(EA::Thread::kTimeoutImmediate))
        {
            case -2:
                meFileState = E_FILESTATE_ERROR;
                break;
            case -1:
                meFileState = E_FILESTATE_OPEN;
                break;
            case 1:
                meFileAccess = E_FILEACCESS_CLOSED;
                mpHandle     = 0;
                meFileState  = E_FILESTATE_CLOSED;
                break;
            default:

                CGS_FAIL_STREAM_AT("Unhandled response: " << lpOperator->GetStatus(EA::Thread::kTimeoutImmediate) << "\n", CGS_ARTIST_FILE, 498);
                break;
        }

        --muPendingOperationCount;
        FreeAsyncOp(lpOperator);
    }

    void File::OpenCallback(rw::core::filesys::AsyncOp* lpOperator)
    {
        File* lpFile = static_cast<File*>(lpOperator->GetContext());
        lpFile->OnOpen(lpOperator);
    }

    void File::ReadCallback(rw::core::filesys::AsyncOp* lpOperator)
    {
        File* lpFile = static_cast<File*>(lpOperator->GetContext());
        lpFile->OnRead(lpOperator);
    }

    void File::WriteCallback(rw::core::filesys::AsyncOp* lpOperator)
    {
        File* lpFile = static_cast<File*>(lpOperator->GetContext());
        lpFile->OnWrite(lpOperator);
    }

    void File::CloseCallback(rw::core::filesys::AsyncOp* lpOperator)
    {
        File* lpFile = static_cast<File*>(lpOperator->GetContext());
        lpFile->OnClose(lpOperator);
    }

} // namespace CgsFileSystem

#undef CGS_ARTIST_FILE
