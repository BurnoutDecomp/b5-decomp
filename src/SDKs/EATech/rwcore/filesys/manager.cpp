// =====================================================================================
// rw::core::filesys::Manager -- the RenderWare core filesystem manager singleton.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative. DecFIGS manager.h
// corroborates declarations.
//
//   rw::core::filesys::Manager::Allocate                @0x82BBD640
//   rw::core::filesys::Manager::Free                    @0x82BBD678
//   rw::core::filesys::Manager::GetInstance             @0x82BBD630
//   rw::core::filesys::Manager::CreateInstance          @0x82BBF518
//   rw::core::filesys::Manager::DestroyInstance         @0x82BBF850
//   rw::core::filesys::Manager::Manager                 @0x82BBE418  (ctor)
//   rw::core::filesys::Manager::~Manager                @0x82BBF008  (dtor)
//   rw::core::filesys::Manager::Init                    @0x82BBF0B8
//   rw::core::filesys::Manager::SetSearchPath           @0x82BBEEC8
//   rw::core::filesys::Manager::`scalar deleting dtor'  @0x82BBF5A0
//   rw::core::filesys::Manager::RegisterDevice / UnregisterDevice
//
// The singleton (gpFileSysManager) is defined here; the
// filesys allocator lives at off_8327F07C (gpFileSysAllocator, defined in handle.cpp).
// Every heap op goes through the allocator's vtable:
//   Alloc  = (*(*alloc + 4))(alloc, size, "rw::core::filesystem::Manager::Allocate", 0, 4, 0)
//   Free   = (*(*alloc + 12))(alloc, block, 0)
// =====================================================================================

#include "SDKs/EATech/rwcore/filesys/device.h"
#include "SDKs/EATech/rwcore/filesys/xenonfiledriver.h"   // Manager / Device / Allocator / Options

#include <cstring>   // memset, strchr, strcpy, strlen
#include <malloc.h>  // _alloca

namespace rw
{
    namespace core
    {
        namespace filesys
        {
            // The global filesys Manager (null until CreateInstance).
            Manager* gpFileSysManager = 0;

            EA::Thread::IRunnable* Manager::sIdleFunction = 0; // DecFIGS manager.h:364

            // -----------------------------------------------------------------------------
            // Manager::Allocate @0x82BBD640
            //   return (*(*alloc + 4))(alloc, a1, "rw::core::filesystem::Manager::Allocate",
            //                          0, 4, 0);
            // -----------------------------------------------------------------------------
            void* Manager::Allocate(u32 luSize)
            {
                return gpFileSysAllocator->Alloc(luSize, "rw::core::filesystem::Manager::Allocate", 0, 4, 0);   // 0x82181184
            }

            // ARTIST 0x82BBD678. Native async completion calls this owner.
            void Manager::Free(void* lpBlock)
            {
                gpFileSysAllocator->Free(lpBlock, 0);
            }

            // -----------------------------------------------------------------------------
            // Manager::GetInstance @0x82BBD630
            //   return off_8327F078;
            // -----------------------------------------------------------------------------
            Manager* Manager::GetInstance()
            {
                return gpFileSysManager;
            }

            // -----------------------------------------------------------------------------
            // Manager::Manager @0x82BBE418  (ctor)
            //
            // Clear the registered-device list (mDeviceList head/tail/count),
            // default-construct the embedded ThreadParameters, then bump their priority by 2;
            // clear the Init-owned fields, seed the handle id to -1, and latch the search-
            // path capacity / scratch size from the config (config[0] / config[1]).
            // -----------------------------------------------------------------------------
            Manager::Manager(const Options& lrOptions)
                // mThreadParameters default-constructed here (a1+3); priority bumped below.
                : miMaxReadSize(-1)            // a1[9] = -1
                , mpDefaultDevice(0)     // a1[10] = 0
                , mpScratchBuffer(0)     // a1[11] = 0
                , mpCurrentDir(0)        // a1[12] = 0
                , muScratchSize(lrOptions.mMaxSearchPathLength)     // a1[13] = a2[1]
                , muMaxSearchPaths(lrOptions.mMaxSearchLocations) // a1[14] = a2[0]
                , mpSearchPathTable(0)   // a1[15] = 0
                , mbSortByPosition(0)          // a1[16] = 0
                , mpErrorHandler(0)              // a1[17] = 0
            {
                // a1[5] += 2 -- bump the embedded ThreadParameters' priority by 2.
                mThreadParameters.mnPriority = mThreadParameters.mnPriority + 2;
            }

            // -----------------------------------------------------------------------------
            // Manager::SetSearchPath @0x82BBEEC8
            //
            // Rebuild the search-path table from a ';'-separated path string:
            //   * zero the scratch buffer (muScratchSize bytes) and the table (8*max bytes),
            //   * copy the source path into the scratch buffer,
            //   * split on ';', trimming a trailing '/' or '\\' off each segment, and for
            //     each segment store { segment, Device::GetInstance(segment) } into the table,
            //   * finally trim a trailing '/' or '\\' off the last stored segment.
            // DecFIGS manager.h:201 and the callers declare a void result.
            // -----------------------------------------------------------------------------
            void Manager::SetSearchPath(const char* lpcSearchPath)
            {
                ::memset(mpScratchBuffer, 0, muScratchSize);
                ::memset(mpSearchPathTable, 0, sizeof(SearchPathEntry) * muMaxSearchPaths);

                ::strcpy(mpScratchBuffer, lpcSearchPath);

                char* lpSeg = mpScratchBuffer;
                char* lpEntryStart = lpSeg;
                u32 luIndex = 0;

                if (lpSeg)
                {
                    do
                    {
                        char* lpSemi = ::strchr(lpSeg, ';');
                        lpSeg = lpSemi;
                        if (lpSemi)
                        {
                            const char lcPrev = lpSemi[-1];
                            *lpSemi = '\0';
                            if (lcPrev == '/' || lcPrev == '\\')
                                lpSemi[-1] = '\0';
                            lpSeg = lpSemi + 1;
                        }

                        mpSearchPathTable[luIndex].mpPath = lpEntryStart;
                        mpSearchPathTable[luIndex].mpDevice = Device::GetInstance(lpEntryStart, 0);
                        lpEntryStart = lpSeg;
                        ++luIndex;
                    }
                    while (lpSeg);
                }

                // ARTIST 0x82BBEFB4..0x82BBEFF8 trims the last stored segment after resolving it.
                char* lpLast = mpSearchPathTable[luIndex - 1].mpPath;
                char* lpEnd = lpLast + ::strlen(lpLast);
                if (lpEnd[-1] == '/' || lpEnd[-1] == '\\')
                    lpEnd[-1] = '\0';
            }

            // -----------------------------------------------------------------------------
            // Manager::AddSearchLocation (DecFIGS manager.h:212). ARTIST's linker dropped the function (nothing calls it); its
            // two ";" literals are still between the allocation tag and "D:" (0x821811AC, 0x821811B0). The body is the internal PS3
            // build's (0xE4A7F8): SetSearchPath left the scratch buffer split into strings, so it is joined with ';' again,
            // and the new location goes before or behind it. Local names are ours.
            // -----------------------------------------------------------------------------
            void Manager::AddSearchLocation(const char* lpcLocation, unsigned int luFirst)
            {
                char* lpJoin = mpScratchBuffer;
                while (lpJoin[1])
                {
                    while (*lpJoin)
                        ++lpJoin;
                    // The PS3 build stores the '/' one byte on (0xE4A888) and the ';' over it (0xE4A894): kept as it is.
                    if (lpJoin[1] == '\0' && lpJoin[2])
                        *++lpJoin = '/';
                    *lpJoin = ';';
                }
                *lpJoin = '\0';

                char* lpNew = static_cast<char*>(_alloca(muScratchSize));
                ::memset(lpNew, 0, muScratchSize);
                if (luFirst)
                {
                    ::strcpy(lpNew, lpcLocation);
                    ::strcat(lpNew, ";");
                    ::strcat(lpNew, mpScratchBuffer);
                }
                else
                {
                    ::strcpy(lpNew, mpScratchBuffer);
                    ::strcat(lpNew, ";");
                    ::strcat(lpNew, lpcLocation);
                }
                SetSearchPath(lpNew);
            }

            // The default search path, 0x821811B4: one array, both of Init's uses load the same address.
            namespace
            {
                const char KAC_DEFAULT_SEARCH_PATH[] = "D:";
            }

            // -----------------------------------------------------------------------------
            // Manager::Init @0x82BBF0B8
            //
            // Allocate the scratch buffer (muScratchSize) and the search-path table
            // (8*muMaxSearchPaths), register the default device descriptor, register each
            // entry in the static device table, then point mpCurrentDir at the default search
            // path string and apply it. DecFIGS manager.h:368 declares a void result.
            // -----------------------------------------------------------------------------
            void Manager::Init()
            {
                mpScratchBuffer   = static_cast<char*>(Allocate(muScratchSize));      // a1[11]
                mpSearchPathTable = static_cast<SearchPathEntry*>(Allocate(sizeof(SearchPathEntry) * muMaxSearchPaths)); // a1[15]

                // a1[10] = RegisterDevice(off_8327F078, &dword_8327F098, 0). The X360 call
                // target is gpFileSysManager (== this);8327F098 is the null driver.
                mpDefaultDevice = GetInstance()->RegisterDevice(&gNullFileDriver, 0);

                for (s32 liDriver = 0; liDriver < 3; ++liDriver)
                    RegisterDevice(gaBuiltinDeviceDrivers[liDriver], 0);

                mpCurrentDir = KAC_DEFAULT_SEARCH_PATH;     // a1[12] = &unk_821811B4
                SetSearchPath(KAC_DEFAULT_SEARCH_PATH);
            }

            // -----------------------------------------------------------------------------
            // Manager::CreateInstance @0x82BBF518
            //
            //   off_8327F07C = config->mpAllocator;       // install the allocator
            //   raw = Alloc(0x48);                        // 72 bytes for the Manager
            //   off_8327F078 = raw ? Manager(raw, config) : 0;
            //   Manager::Init();
            //   return off_8327F078;
            // -----------------------------------------------------------------------------
            void* Manager::operator new(size_t luSize)
            {
                return Allocate(luSize);
            }

            Manager* Manager::CreateInstance(const Options& lrOptions)
            {
                gpFileSysAllocator = lrOptions.mAllocator;  // off_8327F07C = *(a1+8)

                gpFileSysManager = new Manager(lrOptions);

                gpFileSysManager->Init();
                return gpFileSysManager;
            }

            // -----------------------------------------------------------------------------
            // Manager::~Manager @0x82BBF008
            //
            //   Free(mpSearchPathTable); mpSearchPathTable = 0;
            //   Free(mpScratchBuffer);   mpScratchBuffer   = 0;
            //   while (head) UnregisterDevice(head);
            //   mpDefaultDevice = 0; tail = 0; head = 0; count = 0;
            // -----------------------------------------------------------------------------
            Manager::~Manager()
            {
                Free(mpSearchPathTable);
                mpSearchPathTable = 0;                     // a1[15] = 0
                Free(mpScratchBuffer);
                mpScratchBuffer = 0;                       // a1[11] = 0

                while (Device* lpDevice = mDeviceList.GetHead())
                    UnregisterDevice(lpDevice);

                mpDefaultDevice = 0;
            }

            // -----------------------------------------------------------------------------
            // Manager::RegisterDevice
            //
            // Allocate and construct a Device for lpDriver (luFlags bit 0 = externally
            // pumped), then append it to the global manager's device list -- the list of
            // gpFileSysManager, not `this` (the method is const).
            // -----------------------------------------------------------------------------
            Device* Manager::RegisterDevice(DeviceDriver* lpDriver, unsigned int luFlags) const
            {
                Device* lpDevice = new Device(lpDriver, luFlags);
                gpFileSysManager->mDeviceList.Append(lpDevice);
                return lpDevice;
            }

            // -----------------------------------------------------------------------------
            // Manager::UnregisterDevice
            //
            // Unlink lpDevice from the global manager's device list; if it was registered,
            // destroy it (scalar deleting destructor, freeing through the filesys allocator).
            // -----------------------------------------------------------------------------
            bool Manager::UnregisterDevice(Device* lpDevice) const
            {
                if (!gpFileSysManager->mDeviceList.Remove(lpDevice, 0))
                    return false;
                delete lpDevice;
                return true;
            }

            // -----------------------------------------------------------------------------
            // Manager::DestroyInstance @0x82BBF850 -- delete the singleton (through
            // Manager::`scalar deleting destructor' 0x82BBF5A0) and clear off_8327F078.
            // -----------------------------------------------------------------------------
            void Manager::DestroyInstance()
            {
                delete gpFileSysManager;
                gpFileSysManager = 0;
            }
        }
    }
}
