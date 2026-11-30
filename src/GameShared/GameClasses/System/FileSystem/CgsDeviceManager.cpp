// CgsDeviceManager.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   GetDeviceManager        0x8264AD88   ctor                    0x828F0C90
//   InitInternal            0x828E9788   InitializeDeviceManager 0x828F91E0
// (AddPhysicalDevice 0x828F9320 + PhysicalDeviceThread 0x828F1EA8 land in the worker step.)

#include "GameShared/GameClasses/System/FileSystem/CgsDeviceManager.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "rw/rwcore_structs.h"
#include "rw/core/stdc/stdc.h"

#include <cstring>   // strcmp / strncpy / strlen

// Forked-vendor EAThread X360-ABI sleep (pointer-arg; the worker polls 15ms when the queue is
// empty). Declared locally rather than via the vendor eathread.h (whose ThreadSleep takes a
// ThreadTime); the body lives in vendor/EAThread/source/pc/eathread_x360align.cpp.
namespace EA { namespace Thread { unsigned int ThreadSleep(const unsigned int* pMilliseconds); } }

#define CGS_DEVICE_MANAGER_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\CgsDeviceManager.cpp"

namespace CgsFileSystem
{
    // ---- statics ----
    // X360 globals: dword_830EA400 (singleton), off_830EA404 (allocator).
    DeviceManager* DeviceManager::mpDeviceManager = 0;
    rw::IResourceAllocator* DeviceManager::mpAllocator = 0;

    // CgsFileSystem::GetDeviceManager @ 0x8264AD88
    DeviceManager* GetDeviceManager()
    {
        CGS_ASSERT_STREAM_AT(DeviceManager::mpDeviceManager != 0, "Device manager not initialized\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\filesystem\\CgsDeviceManager.h", 210);
        return DeviceManager::mpDeviceManager;
    }

    // Native allocation uses the resource allocator installed before new is called.
    void* DeviceManager::operator new(size_t luSize)
    {
        const rw::ResourceDescriptor lDescriptor(luSize, 16u);
        return mpAllocator->DoAllocate(lDescriptor, 0).m_baseResources[0];
    }
    void DeviceManager::operator delete(void* lpBlock)
    {
        rw::Resource lResource;
        lResource.m_baseResources[0] = lpBlock;
        mpAllocator->DoFree(lResource);
    }

    // ctor @ 0x828F0C90.
    // The X360 ctor initializes each OperationPool lock and constructs semaphore data with
    // bInitialize=false; AddPhysicalDevice clears the active slot and initializes its zero-count
    // OS semaphore before starting the worker. C++ constructs the data-only Semaphore members
    // before this body; OperationPool::Construct initializes each pool lock and sequence counter.
    DeviceManager::DeviceManager()
        : miInitializationThread(0)
        , mbInitialized(false)
        , mbReleasing(false)
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_PHYSICAL_DEVICES; ++liIndex)
            maPhysicalDevices[liIndex].mOperations.Construct();
        macDefaultPath[0] = 0;
    }

    // InitInternal @ 0x828E9788 — under the device-list lock, mark every physical + virtual slot
    // free (mpDevice = 0) and flag the manager initialised.
    void DeviceManager::InitInternal()
    {
        EA::Thread::AutoFutex lAutoFutex(mDeviceListFutex);
        for (s32 liIndex = 0; liIndex < KI_MAX_PHYSICAL_DEVICES; ++liIndex)
            maPhysicalDevices[liIndex].mpDevice = 0;
        for (s32 liIndex = 0; liIndex < KI_MAX_VIRTUAL_DEVICES; ++liIndex)
            maVirtualDevices[liIndex].mpDevice = 0;
        macDefaultPath[0] = 0;
        mbInitialized = true;
    }

    // Native allocator and diagnostic sites at ARTIST 0x828F91E0.
    void DeviceManager::InitializeDeviceManager(rw::IResourceAllocator* lpAllocator)
    {
        CGS_ASSERT_STREAM_AT(mpDeviceManager == 0, "Device manager already exists\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 44);
        CGS_ASSERT_STREAM_AT(lpAllocator != 0, "Allocator required\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 45);
        mpAllocator = lpAllocator;
        mpDeviceManager = new DeviceManager;
        mpDeviceManager->InitInternal();
    }

    // ARTIST 0x828DE230 searches the physical and virtual device registries in order.
    // Registration and open supply a concrete prefix; comparisons ignore case.
    Device* DeviceManager::FindDevice(const char* lpcPrefix)
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_PHYSICAL_DEVICES; ++liIndex)
            if (maPhysicalDevices[liIndex].mpDevice &&
                rw::core::stdc::StringNoCaseCompare(lpcPrefix, maPhysicalDevices[liIndex].macPrefix) == 0)
                return maPhysicalDevices[liIndex].mpDevice;

        for (s32 liIndex = 0; liIndex < KI_MAX_VIRTUAL_DEVICES; ++liIndex)
            if (maVirtualDevices[liIndex].mpDevice &&
                rw::core::stdc::StringNoCaseCompare(lpcPrefix, maVirtualDevices[liIndex].macPrefix) == 0)
                return maVirtualDevices[liIndex].mpDevice;

        return 0;
    }

    // ARTIST 0x828F9650 inlines the pool activation before publishing the device.
    // Keep the helper with its sole caller so the native build can inline the critical section.
    __forceinline void OperationPool::InitializeForDevice()
    {
        RtlEnterCriticalSection(&mFutex.mCriticalSection);
        for (s32 liIndex = 0; liIndex < KI_MAX_OPERATIONS; ++liIndex)
            mabUsedOperations[liIndex] = false;

        EA::Thread::SemaphoreParameters lParameters;
        // ARTIST 0x828F9694-0x828F96A0 sets the initial semaphore fields after construction.
        lParameters.mInitialCount = 0;
        lParameters.mbIntraProcess = true;
        lParameters.mName[0] = 0;
        (void)mOperationCount.Init(&lParameters);

        RtlLeaveCriticalSection(&mFutex.mCriticalSection);
    }

    // DecFIGS CgsDeviceManager.cpp:145-169 describes the slot and 32-byte worker name.
    void DeviceManager::AddPhysicalDevice(Device* lpDevice, const char* lpcPrefix,
                                          ErrorCallback lpfErrorCallback)
    {
        mDeviceListFutex.Lock();

        CGS_ASSERT_STREAM_AT(FindDevice(lpcPrefix) == 0, "Device name already in use\n",
                             CGS_DEVICE_MANAGER_ARTIST_FILE, 143);

        s32 liIndex;
        for (liIndex = 0; liIndex < KI_MAX_PHYSICAL_DEVICES; ++liIndex)
        {
            if (!maPhysicalDevices[liIndex].mpDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_PHYSICAL_DEVICES, "No free physical devices\n",
                             CGS_DEVICE_MANAGER_ARTIST_FILE, 154);
        PhysicalDeviceSlot& lrSlot = maPhysicalDevices[liIndex];
        CgsCore::StrCpy(lrSlot.macPrefix, sizeof(lrSlot.macPrefix), lpcPrefix);

        lrSlot.mOperations.InitializeForDevice();
        lrSlot.mpDevice = lpDevice;
        lpDevice->SetErrorCallback(lpfErrorCallback);
        lpDevice->SetParent(0);

        mDeviceListFutex.Unlock();

        char lacThreadName[32];
        CgsCore::SPrintf(lacThreadName, sizeof(lacThreadName), "CgsFileSystem:%s", lpcPrefix);
        EA::Thread::ThreadParameters lParams;
        lParams.mbSuspended = false;
        lParams.mnProcessor = 0;
        lParams.mpName = lacThreadName;
        lParams.mnPriority = 350;
        lrSlot.mWorkerThread.Begin(PhysicalDeviceThread, &lrSlot, &lParams);
    }

    // ARTIST 0x828F0CF8 installs a virtual slot and queues the device operation.
    // DecFIGS CgsDeviceManager.cpp:198-234 corroborates the slot, parent and Operation locals.
    void DeviceManager::AddVirtualDevice(Device* lpDevice, const char* lpcPrefix,
                                         const char* lpcParent, ErrorCallback lpfErrorCallback)
    {
        mDeviceListFutex.Lock();

        CGS_ASSERT_STREAM_AT(FindDevice(lpcPrefix) == 0, "Device name already in use\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 196);
        Device* lpParent = FindDevice(lpcParent);
        CGS_ASSERT_STREAM_AT(lpParent != 0, "Parent device not found\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 200);

        s32 liIndex;
        for (liIndex = 0; liIndex < KI_MAX_VIRTUAL_DEVICES; ++liIndex)
        {
            if (!maVirtualDevices[liIndex].mpDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_VIRTUAL_DEVICES, "No free virtual devices\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 211);

        VirtualDeviceSlot& lrSlot = maVirtualDevices[liIndex];
        CgsCore::StrCpy(lrSlot.macPrefix, sizeof(lrSlot.macPrefix), lpcPrefix);
        lrSlot.mpDevice = lpDevice;
        lpDevice->SetParent(lpParent);
        lpDevice->SetErrorCallback(lpfErrorCallback);

        Device* lpPhysicalDevice = lpDevice->GetPhysicalParent();
        s32 liDeviceIndex;
        for (liDeviceIndex = 0; liDeviceIndex < KI_MAX_PHYSICAL_DEVICES; ++liDeviceIndex)
        {
            if (maPhysicalDevices[liDeviceIndex].mpDevice == lpPhysicalDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liDeviceIndex < KI_MAX_PHYSICAL_DEVICES, "Could not find physical device\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 232);

        Operation lOperation;
        lOperation.macPath[0] = 0;
        lOperation.mHandle.mDeviceHandle = 0;
        lOperation.mHandle.mpDevice = lpDevice;
        lOperation.mpfCallback = 0;
        lOperation.mpContext = 0;
        lOperation.mpReadBuffer = 0;
        lOperation.mpWriteBuffer = 0;
        lOperation.muSize = 0;
        lOperation.mu64Offset = 0;
        lOperation.muFlags = 0;
        lOperation.miType = E_OP_DISCONNECT;
        lOperation.miPriority = 0x7fffffff;
        maPhysicalDevices[liDeviceIndex].mOperations.AddOperation(&lOperation);
        mDeviceListFutex.Unlock();
    }

    // ARTIST 0x828F2260 queues one shutdown operation per physical device.
    // The scoped lock and typed operation are corroborated by DecFIGS CgsDeviceManager.cpp:687.
    void DeviceManager::Shutdown()
    {
        EA::Thread::AutoFutex lLock(mDeviceListFutex);
        for (s32 liIndex = 0; liIndex < KI_MAX_PHYSICAL_DEVICES; ++liIndex)
        {
            if (maPhysicalDevices[liIndex].mpDevice)
            {
                Operation lOperation;
                lOperation.macPath[0] = 0;
                lOperation.miType = E_OP_SHUTDOWN;
                lOperation.mHandle.mDeviceHandle = 0;
                lOperation.mHandle.mpDevice = maPhysicalDevices[liIndex].mpDevice;
                lOperation.miPriority = 0x7fffffff;
                lOperation.mpfCallback = 0;
                lOperation.mpContext = 0;
                lOperation.mpReadBuffer = 0;
                lOperation.mpWriteBuffer = 0;
                lOperation.muSize = 0;
                lOperation.mu64Offset = 0;
                lOperation.muFlags = 0;
                maPhysicalDevices[liIndex].mOperations.AddOperation(&lOperation);
            }
        }
    }

    void DeviceManager::SetDefaultPath(const char* lpcPath)
    {
        CgsCore::StrCpy(macDefaultPath, sizeof(macDefaultPath), lpcPath);
    }

    // Open @0x828F11B8. Resolve the optional "prefix:" selector (or prepend the configured
    // default path), retain the selected logical device in the operation, and enqueue it on
    // the root physical device's worker queue.
    void DeviceManager::Open(const char* lpcFileName, u32 luFlags,
                             AsyncCompletionCallback lpfCallback, void* lpContext,
                             s32 liPriority)
    {
        CGS_ASSERT(lpcFileName != 0, "File name required\n");

        const char* lpcColon = strchr(lpcFileName, ':');
        if (!lpcColon)
        {
            char lacFullPath[256];
            const size_t luDefaultLength = strlen(macDefaultPath);
            const size_t luNameLength = strlen(lpcFileName);
            CGS_ASSERT(luDefaultLength + luNameLength < sizeof(lacFullPath) - 1,
                       "Default path and file name are too long\n");
            memcpy(lacFullPath, macDefaultPath, luDefaultLength);
            memcpy(lacFullPath + luDefaultLength, lpcFileName, luNameLength + 1);
            Open(lacFullPath, luFlags, lpfCallback, lpContext, liPriority);
            return;
        }

        mDeviceListFutex.Lock();

        const size_t luNameLength = strlen(lpcFileName);
        CGS_ASSERT(luNameLength < 256, "File name is too long\n");

        char lacFileName[256];
        memcpy(lacFileName, lpcFileName, luNameLength + 1);

        const size_t luPrefixLength = static_cast<size_t>(lpcColon - lpcFileName);
        lacFileName[luPrefixLength] = 0;
        Device* lpDevice = FindDevice(lacFileName);
        CGS_ASSERT(lpDevice != 0, "Could not find device\n");

        Device* lpPhysicalDevice = lpDevice ? lpDevice->GetPhysicalParent() : 0;
        s32 liDeviceIndex = 0;
        while (liDeviceIndex < KI_MAX_PHYSICAL_DEVICES &&
               maPhysicalDevices[liDeviceIndex].mpDevice != lpPhysicalDevice)
            ++liDeviceIndex;
        CGS_ASSERT(liDeviceIndex < KI_MAX_PHYSICAL_DEVICES,
                   "Could not find physical device\n");

        if (lpDevice && liDeviceIndex < KI_MAX_PHYSICAL_DEVICES)
        {
            Operation lOperation = {};
            lOperation.miType = E_OP_OPEN;
            strncpy(lOperation.macPath, lacFileName + luPrefixLength + 1,
                    sizeof(lOperation.macPath) - 1);
            lOperation.macPath[sizeof(lOperation.macPath) - 1] = 0;
            lOperation.muFlags = luFlags;
            lOperation.mHandle = Handle::Make(lpDevice, 0);
            lOperation.mpfCallback = lpfCallback;
            lOperation.mpContext = lpContext;
            lOperation.miPriority = liPriority;
            maPhysicalDevices[liDeviceIndex].mOperations.AddOperation(&lOperation);
        }

        mDeviceListFutex.Unlock();
    }

    // Read/Write/Close @0x828F1AA0/0x828F1BF8/0x828F1D58. The compound Handle selects
    // both the logical device receiving the op and the physical queue that services it.
    // ARTIST initializes the fields the worker consumes and clears the path's first byte.
    void DeviceManager::Read(Handle lHandle, u64 luPosition, void* lpBuffer, u32 luBufferSize,
                             AsyncCompletionCallback lpfCallback, void* lpContext,
                             s32 liPriority)
    {
        mDeviceListFutex.Lock();
        Device* lpPhysicalDevice = lHandle.GetDevice()->GetPhysicalParent();
        s32 liDeviceIndex;
        for (liDeviceIndex = 0; liDeviceIndex < KI_MAX_PHYSICAL_DEVICES; ++liDeviceIndex)
        {
            if (maPhysicalDevices[liDeviceIndex].mpDevice == lpPhysicalDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liDeviceIndex < KI_MAX_PHYSICAL_DEVICES,
            "Could not find physical device\n", CGS_DEVICE_MANAGER_ARTIST_FILE, 409);

        Operation lOperation;
        lOperation.macPath[0] = '\0';
        lOperation.miType = E_OP_READ;
        lOperation.mHandle = lHandle;
        lOperation.miPriority = liPriority;
        lOperation.mpfCallback = lpfCallback;
        lOperation.mpContext = lpContext;
        lOperation.mpReadBuffer = lpBuffer;
        lOperation.mpWriteBuffer = 0;
        lOperation.muSize = luBufferSize;
        lOperation.mu64Offset = luPosition;
        lOperation.muFlags = 0;
        maPhysicalDevices[liDeviceIndex].mOperations.AddOperation(&lOperation);
        mDeviceListFutex.Unlock();
    }

    void DeviceManager::Write(Handle lHandle, u64 luPosition, const void* lpBuffer, u32 luBufferSize,
                              AsyncCompletionCallback lpfCallback, void* lpContext,
                              s32 liPriority)
    {
        mDeviceListFutex.Lock();
        Device* lpPhysicalDevice = lHandle.GetDevice()->GetPhysicalParent();
        s32 liDeviceIndex;
        for (liDeviceIndex = 0; liDeviceIndex < KI_MAX_PHYSICAL_DEVICES; ++liDeviceIndex)
        {
            if (maPhysicalDevices[liDeviceIndex].mpDevice == lpPhysicalDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liDeviceIndex < KI_MAX_PHYSICAL_DEVICES,
            "Could not find physical device\n", CGS_DEVICE_MANAGER_ARTIST_FILE, 465);

        Operation lOperation;
        lOperation.macPath[0] = '\0';
        lOperation.mHandle = lHandle;
        lOperation.miPriority = liPriority;
        lOperation.mpfCallback = lpfCallback;
        lOperation.mpContext = lpContext;
        lOperation.mpReadBuffer = 0;
        lOperation.mpWriteBuffer = lpBuffer;
        lOperation.muSize = luBufferSize;
        lOperation.mu64Offset = luPosition;
        lOperation.muFlags = 0;
        lOperation.miType = E_OP_WRITE;
        maPhysicalDevices[liDeviceIndex].mOperations.AddOperation(&lOperation);
        mDeviceListFutex.Unlock();
    }

    void DeviceManager::Close(Handle lHandle, AsyncCompletionCallback lpfCallback,
                              void* lpContext, s32 liPriority)
    {
        mDeviceListFutex.Lock();
        Device* lpPhysicalDevice = lHandle.GetDevice()->GetPhysicalParent();
        s32 liDeviceIndex;
        for (liDeviceIndex = 0; liDeviceIndex < KI_MAX_PHYSICAL_DEVICES; ++liDeviceIndex)
        {
            if (maPhysicalDevices[liDeviceIndex].mpDevice == lpPhysicalDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liDeviceIndex < KI_MAX_PHYSICAL_DEVICES,
            "Could not find physical device\n", CGS_DEVICE_MANAGER_ARTIST_FILE, 517);

        Operation lOperation;
        lOperation.macPath[0] = '\0';
        lOperation.mHandle = lHandle;
        lOperation.miPriority = liPriority;
        lOperation.mpfCallback = lpfCallback;
        lOperation.mpContext = lpContext;
        lOperation.mpReadBuffer = 0;
        lOperation.mpWriteBuffer = 0;
        lOperation.muSize = 0;
        lOperation.mu64Offset = 0;
        lOperation.muFlags = 0;
        lOperation.miType = E_OP_CLOSE;
        maPhysicalDevices[liDeviceIndex].mOperations.AddOperation(&lOperation);
        mDeviceListFutex.Unlock();
    }

    // PhysicalDeviceThread @0x828F1EA8 — the per-physical-device worker. It drains the slot's
    // OperationPool (15ms poll-sleep when empty) and dispatches each op to the slot's device,
    // then fires the op's completion callback. The X360 dispatched by raw vtable byte-offset
    // (4-byte PPC slots) — impossible on PC (8-byte x64 vtable slots) — so this dispatches by
    // NAMED virtual (see CgsDevice.h for the opcode->method mapping).
    intptr_t DeviceManager::PhysicalDeviceThread(void* lpSlotContext)
    {
        PhysicalDeviceSlot* lpSlot = static_cast<PhysicalDeviceSlot*>(lpSlotContext);
        OperationPool*      lpPool = &lpSlot->mOperations;

        // Worker-start device hook (X360: (***(slot+12))(*(slot+12)) == mpDevice->vtable[0]).
        if (lpSlot->mpDevice)
            lpSlot->mpDevice->Init();

        for (;;)
        {
            Operation lOp;
            while (!lpPool->ReadOperation(&lOp))
            {
                unsigned int luPollMs = 15;   // X360: HIDWORD(v5)=15; EA::Thread::ThreadSleep(&v5)
                EA::Thread::ThreadSleep(&luPollMs);
            }

            Device* lpDevice = lOp.mHandle.GetDevice();
            switch (lOp.miType)
            {
            case E_OP_READ:
            {
                u32 liResultSize = 0;
                u64 lu64Position = 0;
                int liResult = lpDevice->Seek(lOp.mHandle.GetDeviceHandle(), lOp.mu64Offset,
                                              &lu64Position);
                if (liResult == 0)
                    liResult = lpDevice->Read(lOp.mHandle.GetDeviceHandle(), lOp.mpReadBuffer,
                                              lOp.muSize, &liResultSize);
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, lOp.mHandle,
                                    static_cast<u64>(liResultSize), lOp.mpContext);
                break;
            }
            case E_OP_WRITE:
            {
                u32 liResultSize = 0;
                u64 lu64Position = 0;
                int liResult = lpDevice->Seek(lOp.mHandle.GetDeviceHandle(), lOp.mu64Offset,
                                              &lu64Position);
                if (liResult == 0)
                    liResult = lpDevice->Write(lOp.mHandle.GetDeviceHandle(), lOp.mpWriteBuffer,
                                               lOp.muSize, &liResultSize);
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, lOp.mHandle,
                                    static_cast<u64>(liResultSize), lOp.mpContext);
                break;
            }
            case E_OP_OPEN:
            {
                Handle::DeviceHandle lpDeviceHandle = 0;
                const int liResult = lpDevice->Open(lOp.macPath, lOp.muFlags, &lpDeviceHandle);
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, Handle::Make(lpDevice, lpDeviceHandle), 0,
                                    lOp.mpContext);
                break;
            }
            case E_OP_CLOSE:
            {
                const int liResult = lpDevice->Close(lOp.mHandle.GetDeviceHandle());
                Handle lClosedHandle;
                lClosedHandle.Clear();
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, lClosedHandle, 0,
                                    lOp.mpContext);
                break;
            }
            case E_OP_GETFILESIZE:
            {
                u64 lu64Size = 0;
                const int liResult = lpDevice->GetFileSize(lOp.mHandle.GetDeviceHandle(), &lu64Size);
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, lOp.mHandle, lu64Size,
                                    lOp.mpContext);
                break;
            }
            case E_OP_OPEN_DIRECTORY:
            {
                u32 luCount = 0;
                Handle::DeviceHandle lpDirectoryHandle = lOp.mHandle.GetDeviceHandle();
                const int liResult = lpDevice->OpenDirectory(lOp.macPath, lOp.mpReadBuffer,
                                                              lOp.muSize, &luCount,
                                                              &lpDirectoryHandle);
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, Handle::Make(lpDevice, lpDirectoryHandle),
                                    static_cast<u64>(luCount), lOp.mpContext);
                break;
            }
            case E_OP_READ_DIRECTORY:
            {
                u32 luCount = 0;
                const int liResult = lpDevice->ReadDirectory(lOp.mHandle.GetDeviceHandle(),
                                                              lOp.mpReadBuffer, lOp.muSize,
                                                              &luCount);
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, lOp.mHandle, static_cast<u64>(luCount),
                                    lOp.mpContext);
                break;
            }
            case E_OP_CLOSE_DIRECTORY:
            {
                const int liResult = lpDevice->CloseDirectory(lOp.mHandle.GetDeviceHandle());
                Handle lClosedHandle;
                lClosedHandle.Clear();
                if (lOp.mpfCallback)
                    lOp.mpfCallback(liResult, lClosedHandle, 0, lOp.mpContext);
                break;
            }
            case E_OP_DISCONNECT:
                lpDevice->Init();   // X360 op8 -> vtable[0] (no completion callback)
                break;
            case E_OP_SHUTDOWN:
                lpDevice->Shutdown();
                return 0;              // the worker thread exits
            default:
                CGS_FAIL_AT("Unrecognised operation\n", CGS_DEVICE_MANAGER_ARTIST_FILE, 945);
                break;
            }
        }
    }

} // namespace CgsFileSystem

#undef CGS_DEVICE_MANAGER_ARTIST_FILE
