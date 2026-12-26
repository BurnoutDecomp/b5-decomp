#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "types.hpp"
#include "rw/rwcore_structs.h"                  // rw::IResourceAllocator (base), rw::Resource, rw::ResourceDescriptor
#include <eathread/eathread_mutex.h>            // EA::Thread::Mutex (mMutex)

// CgsSound::TestBed::Allocator - the sound "test bed" resource allocator: a debug wrapper around a
// real rw::IResourceAllocator that tracks every live allocation (a linked list of Header blocks +
// guard words around each user block + a ring of the last 500 alloc/free events) so dangling pointers,
// double frees and heap stomps can be caught and dumped. Layout + method set come from the DecFIGS
// DWARF (GameShared/GameClasses/Sound/CgsTestBedAllocator.h); ctor field stores + the dump/sanity/set
// bodies come from the X360 (Allocator 0x826ADE08, SafeDump 0x826ADFA8, SanityCheck 0x826ADED8,
// SetAllocator 0x826825F0, 'vector deleting destructor' 0x82682690).
namespace CgsSound
{
namespace TestBed
{
    struct Allocator : public rw::IResourceAllocator
    {
        // CgsTestBedAllocator.h:96 - the last-N allocation/free events, a fixed ring buffer used by
        // DumpAllPossibleDanglers to show recent activity around a suspect address.
        struct History
        {
            // CgsTestBedAllocator.h:97 - ring length.
            static const u32 KU_HISTORY_LENGTH = 500;

            // CgsTestBedAllocator.h:100 - one recorded allocation: its name, [start,end) range, size.
            struct Entry
            {
                Entry();
                Entry(const char* lpcName, u8* lpStartMem, size_t luSize);

                const char* mpcName;
                u8*         mpStartMem;
                u8*         mpEndMem;
                size_t      muSize;
            };

            History();

            // CgsTestBedAllocator.h:121 - advance the ring head and return the slot to record into.
            Entry& DoAllocate() { return maHistory[muCurrentPosition++ % KU_HISTORY_LENGTH]; }

            // CgsTestBedAllocator.h:128 - dump the ring entries that bracket a suspect address.
            void DumpAllPossibleDanglers(u8* lpAddress);

            Entry maHistory[KU_HISTORY_LENGTH];   // CgsTestBedAllocator.h:113
            u32   muCurrentPosition;              // CgsTestBedAllocator.h:115
        };

        // CgsTestBedAllocator.h:652 - the sentinel word written before/after each user block; checked
        // by SanityCheck to detect overruns. The values are the ASCII tags packed big-endian.
        struct Guard
        {
            static const uintptr_t SK_GUARD             = 1936946035;  // CgsTestBedAllocator.h:653 ('sdfm'/"GMFS")
            static const uintptr_t SK_GUARD_DEALLOCATED = 1920103026;  // CgsTestBedAllocator.h:654 ('dvfr'/"rfvd")

            void Construct() { muValue = SK_GUARD; }                  // CgsTestBedAllocator.h:657
            bool IsValid()   { return muValue == SK_GUARD; }          // CgsTestBedAllocator.h:663
            void Destruct()  { muValue = SK_GUARD_DEALLOCATED; }      // CgsTestBedAllocator.h:669

        private:
            uintptr_t muValue;  // CgsTestBedAllocator.h:676
        };

        // CgsTestBedAllocator.h:680 - the bookkeeping header that precedes every tracked user block,
        // forming the live-allocation linked list.
        struct Header
        {
            // CgsTestBedAllocator.h:691 - recover the Header that precedes a client pointer.
            Header& GetHeaderFromAddress(void* lpClientAddress);
            // CgsTestBedAllocator.h:697 - the trailing guard word.
            Guard&  GetEndGuard()
            {
                return *reinterpret_cast<Guard*>(static_cast<u8*>(GetClientAddress()) + muSize);
            }
            // CgsTestBedAllocator.h:703 - where the trailing name pointer lives.
            const char** GetEndGuardName()
            {
                return reinterpret_cast<const char**>(&GetEndGuard() + 1);
            }
            // CgsTestBedAllocator.h:716 - validate this block's guards against the history.
            void SanityCheck(History& lHistoryOfAllocs, const char* lpcName);
            // CgsTestBedAllocator.h:765 - log this block's details.
            void Dump(History& lrHistory);
            // CgsTestBedAllocator.h:774 - the user-visible pointer after the header.
            void* GetClientAddress() { return this + 1; }

            Header*     mpNext;        // CgsTestBedAllocator.h:681
            rw::Resource mResource;    // CgsTestBedAllocator.h:682
            const char* mpcName;       // CgsTestBedAllocator.h:684
            uintptr_t   muSize;        // CgsTestBedAllocator.h:686
            Guard       mStartGuard;   // CgsTestBedAllocator.h:687
        };

        // CgsTestBedAllocator.h:72 - construct over a backing allocator with a debug name.
        Allocator(const char* lpcName, rw::IResourceAllocator* lpAllocator);
        // CgsTestBedAllocator.h:223
        virtual ~Allocator() {}   // in the header: the atexit destructors 0x82C75060..0x82C75150 expand it

        // CgsTestBedAllocator.h:161 / :183 - is this pointer a live tracked allocation?
        // Header::SanityCheck calls both without an Allocator, so they are static. ARTIST expands them there:
        // `> 0x80000000` for the void one (0x82695F8C..0x82695F98), the sign bit for the string one (0x82696084).
        static bool IsValidMemoryAddress(const void* lpAddress) { if (reinterpret_cast<uintptr_t>(lpAddress) > 0x80000000u) return true; return false; }
        static bool IsValidMemoryAddress(const char* lpcAddress) { if (reinterpret_cast<uintptr_t>(lpcAddress) >= 0x80000000u) return true; return false; }

        // CgsTestBedAllocator.h:206 / :212 / :217 - the optional "tag this alloc" debug string.
        void SetDebugAllocStringBehavior(bool lbRemoveAfterUse);
        void SetDebugAllocString(const char* lpcString);
        void ClearDebugAllocString();

        // CgsTestBedAllocator.h:229 / :236 -- header-inline flag setters (the X360
        // RootSoundModule::Prepare RWAC stage INLINES them as direct stb stores into
        // the debug-toggle bytes: +0x0C sanity / +0x0D verbose / +0x11 rwac-locked,
        // proving the inline-accessor shape; bodied 2026-08-25 phase A4).
        void SetSanityCheck(bool lbEnable) { mbSanityCheck = lbEnable; }
        void SetVerbose(bool lbEnable)     { mbVerbose = lbEnable; }
        // CgsTestBedAllocator.h:243 - install the backing allocator (asserts if already set).
        void SetAllocator(rw::IResourceAllocator* lpAllocator);
        // CgsTestBedAllocator.h:254 / :262 -- same header-inline setter shape.
        void EnableThreadSafety(bool lbEnable)  { mbEnableThreadSafety = lbEnable; }
        void EnableRwacLockedTest(bool lbEnable) { mbTestRwac = lbEnable; }
        // CgsTestBedAllocator.h:269 / :272 - break when a specific block is allocated/freed.
        void TrapOnAllocate(uintptr_t luAddress);
        void TrapOnFree(uintptr_t luAddress);
        // CgsTestBedAllocator.h:275 - walk the live list and validate every block.
        void SanityCheck();
        // CgsTestBedAllocator.h:294 / :320 - dump every live allocation (list order / sorted).
        void SafeDump();
        void SortedDump();
        // CgsTestBedAllocator.h:406
        void ResetThreadId();
        // CgsTestBedAllocator.h:413
        size_t GetBytesAllocated() const { return muBytesAllocated; }

    private:
        // CgsTestBedAllocator.h:422 / :562 - the rw::IResourceAllocator overrides (carve/return a block).
        virtual rw::Resource DoAllocate(const rw::ResourceDescriptor& lrDescriptor, const char* lpcName) ;
        virtual void         DoFree(const rw::Resource& lrResource);

        rw::IResourceAllocator* mpAllocator;        // CgsTestBedAllocator.h:784 - the backing allocator
        Header*                 mpFirstHeader;      // CgsTestBedAllocator.h:785 - live-allocation list head
        bool                    mbSanityCheck;      // CgsTestBedAllocator.h:786
        bool                    mbVerbose;          // CgsTestBedAllocator.h:787
        volatile bool           mbAllocEntered;     // CgsTestBedAllocator.h:788
        volatile bool           mbFreeEntered;      // CgsTestBedAllocator.h:789
        bool                    mbEnableThreadSafety;  // CgsTestBedAllocator.h:790
        bool                    mbTestRwac;         // CgsTestBedAllocator.h:792
        void*                   mpvBadAlloc;        // CgsTestBedAllocator.h:794 - TrapOnAllocate target
        void*                   mpvBadFree;         // CgsTestBedAllocator.h:795 - TrapOnFree target
        const char*             mpcName;            // CgsTestBedAllocator.h:796 - debug name ("Unknown")
        size_t                  muBytesAllocated;   // CgsTestBedAllocator.h:797 - running user-bytes total
        EA::Thread::Mutex       mMutex;             // CgsTestBedAllocator.h:798 - alloc/free serialisation
        History                 mHistory;           // CgsTestBedAllocator.h:801 - recent-events ring
    };
}
}

// CgsTestBedAllocator.cpp:10 - the optional "tag the next allocation with this string" debug hook.
extern const char* gpcDebugAllocString;
extern bool        gbRemoveDebugStringAfterUse;

#ifndef CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE
#define CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/CgsTestBedAllocator.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsSound { namespace TestBed {
    inline void Allocator::SetAllocator(rw::IResourceAllocator* lpAllocator)
    {
        CGS_ASSERT_STREAM_AT(!mpAllocator || lpAllocator == mpAllocator,
                             "Testbed::Allocator::SetAllocator(): mpAllocator is already set\n",
                             CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 247);
        mpAllocator = lpAllocator;
    }

    inline void Allocator::SanityCheck()
    {
        Header* lpHeader = mpFirstHeader;
        while (lpHeader)
        {
            lpHeader->SanityCheck(mHistory, mpcName);
            lpHeader = lpHeader->mpNext;
            if (mpFirstHeader == lpHeader)
            {
                CGS_FAIL_STREAM_AT(
                                     "Cycle in allocation list. Makes no bloody sense whatsoever, but there it is...\n",
                                     CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 287);
            }
        }
    }

    inline void Allocator::SafeDump()
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Dumping all allocations [" << mpcName << "]:\n";
        }

        // DWARF locals lpHeader (h:298) and size_t luCount (h:299); the streamed assert's lStrStream (h:309).
        Header* lpHeader = mpFirstHeader;
        size_t  luCount  = 0;
        while (lpHeader)
        {
            lpHeader->Dump(mHistory);
            lpHeader = lpHeader->mpNext;
            ++luCount;
            if (mpFirstHeader == lpHeader)
            {
                CGS_FAIL_STREAM_AT(
                                     "Cycle in allocation list. Makes no bloody sense whatsoever, but there it is...\n",
                                     CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 309);
            }
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Total of "
                                       << muBytesAllocated
                                       << " bytes of user memory allocated in "
                                       << luCount
                                       << " allocations.\n";
        }
    }

    inline void Allocator::Header::SanityCheck(History& lHistoryOfAllocs, const char* lpcName)
    {
        if (!mStartGuard.IsValid() || (mpNext && !IsValidMemoryAddress(mpNext)))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "ERROR START GUEARD TRAMPLE:";
            goto ErrorMessage;
        }

        if (!GetEndGuard().IsValid())
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "ERROR END GUARD TRAMPLE:";

ErrorMessage:
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "<" << GetClientAddress() << ">";

            if (IsValidMemoryAddress(lpcName))
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "[" << lpcName << "]";
            }
            else
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "[" << static_cast<void*>(const_cast<char*>(lpcName)) << "]";
            }

            if (IsValidMemoryAddress(mpcName))
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "\"" << mpcName << "\" ";
            }
            else
            {
                void* lpPtr = const_cast<char*>(mpcName);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Name [BadPtr]" << lpPtr;
            }

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << " which is " << (u32)muSize << " bytes in size.\n";

            lHistoryOfAllocs.DumpAllPossibleDanglers(static_cast<u8*>(GetClientAddress()));
            CGS_FAIL_AT("Error", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 761);
        }
    }
}}


namespace CgsSound { namespace TestBed {
    inline void Allocator::SortedDump()
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Dumping all allocations ["
                                       << mpcName
                                       << "]:\n";
        }

        Header* lpPreviousLargest = 0;
        size_t  luCount           = 0;
        bool    lbDoContinue      = true;
        while (lbDoContinue)
        {
            Header* lpCurrentLargest = 0;
            for (Header* lpHeader = mpFirstHeader; lpHeader; lpHeader = lpHeader->mpNext)
            {
                if ((lpPreviousLargest == 0 || lpPreviousLargest > lpHeader)
                    && (lpCurrentLargest == 0 || lpHeader > lpCurrentLargest))
                {
                    lpCurrentLargest = lpHeader;
                }
            }

            if (!lpCurrentLargest)
            {
                break;
            }
            else
            {
                ++luCount;
                // The console adds a fixed 160-byte allowance past the user size (the same constant
                // on both 32-bit builds, whatever their Header size).
                uintptr_t lEndOfBlock = reinterpret_cast<uintptr_t>(lpCurrentLargest) + lpCurrentLargest->muSize + 160;
                if (lpPreviousLargest && lEndOfBlock < reinterpret_cast<uintptr_t>(lpPreviousLargest)
                    && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "  "
                                               << reinterpret_cast<void*>(lEndOfBlock)
                                               << ": "
                                               << (u32)(reinterpret_cast<uintptr_t>(lpPreviousLargest) - lEndOfBlock)
                                               << " "
                                               << " \"[Free Space] ----\" "
                                               << "\n";
                }
                lpCurrentLargest->Dump(mHistory);
                lpPreviousLargest = lpCurrentLargest;
            }
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Total of "
                                       << (u32)muBytesAllocated
                                       << " bytes of user memory allocated in "
                                       << luCount
                                       << " allocations.\n";
        }
    }
}}
