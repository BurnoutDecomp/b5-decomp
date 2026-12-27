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

        lrSlot.mOperations.Construct();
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

    // ARTIST 0x828F11B8 expands an unqualified path with the default prefix and
    // submits the resulting open through the root physical device slot.
    // DecFIGS CgsDeviceManager.cpp:300-353 corroborates the prefix index and Operation.
    void DeviceManager::Open(const char* lpcFileName, u32 luFlags,
                             AsyncCompletionCallback lpfCallback, void* lpContext,
                             s32 liPriority)
    {
        s32 liPrefixEnd = -1;
        for (s32 liIndex = 0; lpcFileName[liIndex] != 0; ++liIndex)
        {
            if (lpcFileName[liIndex] == ':')
            {
                liPrefixEnd = liIndex;
                break;
            }
        }

        if (liPrefixEnd == -1)
        {
            char lacBuffer[256];
            CgsCore::StrCpy(lacBuffer, sizeof(lacBuffer), macDefaultPath);
            CgsCore::StrCat(lacBuffer, sizeof(lacBuffer), lpcFileName);
            Open(lacBuffer, luFlags, lpfCallback, lpContext, liPriority);
            return;
        }

        mDeviceListFutex.Lock();
        char lacBuffer[256];
        CgsCore::StrCpy(lacBuffer, sizeof(lacBuffer), lpcFileName);
        const char* lpcPrefix = lacBuffer;
        const char* lpcPath = lacBuffer + liPrefixEnd + 1;
        lacBuffer[liPrefixEnd] = 0;

        Device* lpDevice = FindDevice(lpcPrefix);
        CGS_ASSERT_STREAM_AT(lpDevice != 0, "Could not find device: " << lpcPrefix << "\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 337);
        Device* lpPhysicalDevice = lpDevice->GetPhysicalParent();

        s32 liDeviceIndex;
        for (liDeviceIndex = 0; liDeviceIndex < KI_MAX_PHYSICAL_DEVICES; ++liDeviceIndex)
        {
            if (maPhysicalDevices[liDeviceIndex].mpDevice == lpPhysicalDevice)
                break;
        }
        CGS_ASSERT_STREAM_AT(liDeviceIndex < KI_MAX_PHYSICAL_DEVICES, "Could not find physical device\n",
            CGS_DEVICE_MANAGER_ARTIST_FILE, 351);

        Operation lOperation;
        CgsCore::StrCpy(lOperation.macPath, sizeof(lOperation.macPath), lpcPath);
        lOperation.miType = E_OP_OPEN;
        lOperation.mHandle.mDeviceHandle = 0;
        lOperation.mHandle.mpDevice = lpDevice;
        lOperation.miPriority = liPriority;
        lOperation.mpfCallback = lpfCallback;
        lOperation.mpContext = lpContext;
        lOperation.mpReadBuffer = 0;
        lOperation.mpWriteBuffer = 0;
        lOperation.muSize = 0;
        lOperation.mu64Offset = 0;
        lOperation.muFlags = luFlags;
        maPhysicalDevices[liDeviceIndex].mOperations.AddOperation(&lOperation);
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
    intptr_t DeviceManager::PhysicalDeviceThread(void* lpContext)
    {
        // DWARF CgsDeviceManager.cpp:548..:646. ARTIST 0x828F1EA8 calls the device and the completion callback without
        // testing either pointer; the arms stand in the order of its code (jump table 0x828F1F3C).
        PhysicalDeviceSlot* lpSlot = static_cast<PhysicalDeviceSlot*>(lpContext);

        lpSlot->mpDevice->Init();

        for (;;)
        {
            Operation lNextOperation;
            if (lpSlot->mOperations.ReadOperation(&lNextOperation))
            {
                switch (lNextOperation.miType)
                {
                case E_OP_DISCONNECT:
                    lNextOperation.mHandle.GetDevice()->Init();
                    break;
                case E_OP_READ:
                {
                    u64 luResultPos;
                    u32 luResultSize;
                    s32 liResult;
                    liResult = lNextOperation.mHandle.GetDevice()->Seek(lNextOperation.mHandle.GetDeviceHandle(),
                                                                        lNextOperation.mu64Offset, &luResultPos);
                    if (liResult == 0)
                        liResult = lNextOperation.mHandle.GetDevice()->Read(lNextOperation.mHandle.GetDeviceHandle(),
                                                                            lNextOperation.mpReadBuffer,
                                                                            lNextOperation.muSize, &luResultSize);
                    lNextOperation.mpfCallback(liResult, lNextOperation.mHandle, luResultSize, lNextOperation.mpContext);
                    break;
                }
                case E_OP_WRITE:
                {
                    u64 luResultPos;
                    u32 luResultSize;
                    s32 liResult;
                    liResult = lNextOperation.mHandle.GetDevice()->Seek(lNextOperation.mHandle.GetDeviceHandle(),
                                                                        lNextOperation.mu64Offset, &luResultPos);
                    if (liResult == 0)
                        liResult = lNextOperation.mHandle.GetDevice()->Write(lNextOperation.mHandle.GetDeviceHandle(),
                                                                             lNextOperation.mpWriteBuffer,
                                                                             lNextOperation.muSize, &luResultSize);
                    lNextOperation.mpfCallback(liResult, lNextOperation.mHandle, luResultSize, lNextOperation.mpContext);
                    break;
                }
                case E_OP_OPEN_DIRECTORY:
                {
                    s32    liResult;
                    s32    liNumEntries;   // 0x828F2088 sign-extends the count (extsw)
                    Handle lHandle = lNextOperation.mHandle;
                    liResult = lNextOperation.mHandle.GetDevice()->OpenDirectory(lNextOperation.macPath,
                                                                                 lNextOperation.mpReadBuffer,
                                                                                 lNextOperation.muSize,
                                                                                 reinterpret_cast<u32*>(&liNumEntries),
                                                                                 &lHandle.mDeviceHandle);
                    lNextOperation.mpfCallback(liResult, lHandle, liNumEntries, lNextOperation.mpContext);
                    break;
                }
                case E_OP_CLOSE_DIRECTORY:
                {
                    s32    liResult;
                    Handle lDummyHandle;
                    lDummyHandle.mDeviceHandle = 0;   // before mpDevice: ARTIST 0x828F20A4 / 0x828F21A0, PS3 :621
                    lDummyHandle.mpDevice = 0;
                    liResult = lNextOperation.mHandle.GetDevice()->CloseDirectory(lNextOperation.mHandle.GetDeviceHandle());
                    lNextOperation.mpfCallback(liResult, lDummyHandle, 0, lNextOperation.mpContext);
                    break;
                }
                case E_OP_READ_DIRECTORY:
                {
                    s32 liResult;
                    s32 liNumEntries;   // 0x828F2108 sign-extends the count (extsw)
                    liResult = lNextOperation.mHandle.GetDevice()->ReadDirectory(lNextOperation.mHandle.GetDeviceHandle(),
                                                                                 lNextOperation.mpReadBuffer,
                                                                                 lNextOperation.muSize,
                                                                                 reinterpret_cast<u32*>(&liNumEntries));
                    lNextOperation.mpfCallback(liResult, lNextOperation.mHandle, liNumEntries, lNextOperation.mpContext);
                    break;
                }
                case E_OP_GETFILESIZE:
                {
                    s32 liResult;
                    u64 luResultSize;
                    liResult = lNextOperation.mHandle.GetDevice()->GetFileSize(lNextOperation.mHandle.GetDeviceHandle(),
                                                                               &luResultSize);
                    lNextOperation.mpfCallback(liResult, lNextOperation.mHandle, luResultSize, lNextOperation.mpContext);
                    break;
                }
                case E_OP_OPEN:
                {
                    s32    liResult;
                    Handle lHandle = lNextOperation.mHandle;
                    liResult = lNextOperation.mHandle.GetDevice()->Open(lNextOperation.macPath, lNextOperation.muFlags,
                                                                        &lHandle.mDeviceHandle);
                    lNextOperation.mpfCallback(liResult, lHandle, 0, lNextOperation.mpContext);
                    break;
                }
                case E_OP_CLOSE:
                {
                    s32    liResult;
                    Handle lDummyHandle;
                    lDummyHandle.mDeviceHandle = 0;   // before mpDevice: ARTIST 0x828F20A4 / 0x828F21A0, PS3 :621
                    lDummyHandle.mpDevice = 0;
                    liResult = lNextOperation.mHandle.GetDevice()->Close(lNextOperation.mHandle.GetDeviceHandle());
                    lNextOperation.mpfCallback(liResult, lDummyHandle, 0, lNextOperation.mpContext);
                    break;
                }
                case E_OP_SHUTDOWN:
                    lNextOperation.mHandle.GetDevice()->Shutdown();
                    return 0;   // the worker thread exits
                default:
                    CGS_FAIL_STREAM_AT("Unrecognised operation\n", CGS_DEVICE_MANAGER_ARTIST_FILE, 945);
                    break;
                }
            }
            else
            {
                unsigned int luSleepTime = 15;
                EA::Thread::ThreadSleep(&luSleepTime);
            }
        }
    }

} // namespace CgsFileSystem

#undef CGS_DEVICE_MANAGER_ARTIST_FILE
