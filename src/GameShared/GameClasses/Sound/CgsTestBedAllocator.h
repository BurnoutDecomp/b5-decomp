#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "types.hpp"
#include "rw/rwcore_structs.h"                  // rw::IResourceAllocator (base), rw::Resource, rw::ResourceDescriptor
#include "rw/math/fpu/scalar_operation.h"       // Max
#include "rw/audio/core/PlugIn.h"               // rw::audio::core::System
#include "GameShared/Jobs/CgsJobAssertBuffer.h"  // CGS_JOB_ASSERT_BREAK
#include <new>
#include <eathread/eathread_mutex.h>            // EA::Thread::Mutex (mMutex)

// CgsSound::TestBed::Allocator - the sound "test bed" resource allocator: a debug wrapper around a
// real rw::IResourceAllocator that tracks every live allocation (a linked list of Header blocks +
// guard words around each user block + a ring of the last 500 alloc/free events) so dangling pointers,
// double frees and heap stomps can be caught and dumped. Layout + method set come from the DecFIGS
// DWARF (GameShared/GameClasses/Sound/CgsTestBedAllocator.h); ctor field stores + the dump/sanity/set
// bodies come from the X360 (Allocator 0x826ADE08, SafeDump 0x826ADFA8, SanityCheck 0x826ADED8,
// SetAllocator 0x826825F0, 'vector deleting destructor' 0x82682690).
// CgsTestBedAllocator.cpp:10 - the optional "tag the next allocation with this string" debug hook.
extern const char* gpcDebugAllocString;
extern bool        gbRemoveDebugStringAfterUse;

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
            static Header& GetHeaderFromAddress(void* lpClientAddress) { return *(static_cast<Header*>(lpClientAddress) - 1); }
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
        static bool IsValidMemoryAddress(const char* lpcAddress) { if (reinterpret_cast<uintptr_t>(lpcAddress) & 0x80000000u) return true; return false; }

        // CgsTestBedAllocator.h:206 / :212 / :217 - the optional "tag this alloc" debug string.
        void SetDebugAllocStringBehavior(bool lbRemoveAfterUse);
        static void SetDebugAllocString(const char* lpcString) { gpcDebugAllocString = lpcString; }
        void ClearDebugAllocString() { gpcDebugAllocString = 0; }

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
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Name [BadPtr]" << static_cast<void*>(const_cast<char*>(mpcName));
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
            Header* lpHeader         = mpFirstHeader;
            while (lpHeader)
            {
                if ((lpPreviousLargest == 0 || lpPreviousLargest > lpHeader)
                    && (lpCurrentLargest == 0 || lpHeader > lpCurrentLargest))
                {
                    lpCurrentLargest = lpHeader;
                }
                lpHeader = lpHeader->mpNext;
            }

            if (!lpCurrentLargest)
            {
                // The total stands inside the walk (PS3 line 356, before the free gap's 365..370).
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Total of "
                                               << muBytesAllocated
                                               << " bytes of user memory allocated in "
                                               << luCount
                                               << " allocations.\n";
                }
                break;
            }
            else
            {
                ++luCount;
                // The console adds a fixed 160-byte allowance past the user size (the same constant
                // on both 32-bit builds, whatever their Header size).
                uintptr_t lEndOfBlock = reinterpret_cast<uintptr_t>(lpCurrentLargest) + lpCurrentLargest->muSize + 160;
                if (lpPreviousLargest && lEndOfBlock < reinterpret_cast<uintptr_t>(lpPreviousLargest))
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "  "
                                                   << reinterpret_cast<void*>(lEndOfBlock)
                                                   << ": "
                                                   << (reinterpret_cast<uintptr_t>(lpPreviousLargest) - lEndOfBlock)
                                                   << " "
                                                   << " \"[Free Space] ----\" "
                                                   << "\n";
                    }
                }
                lpPreviousLargest = lpCurrentLargest;
                lpCurrentLargest->Dump(mHistory);
            }
        }
    }
}}

// CgsTestBedAllocator.cpp:10 / :11.
extern const char* gpcDebugAllocString;
extern bool        gbRemoveDebugStringAfterUse;

namespace CgsSound
{
namespace TestBed
{
    // -------------------------------------------------------------------------------------------
    // History::Entry / History - the recent-events ring (zeroed at construction; the X360 inlines
    // this zeroing into the Allocator ctor's 500-slot loop).
    // -------------------------------------------------------------------------------------------
    // ARTIST's ring loop in the Allocator ctor (0x826ADE84..0x826ADE9C) stores +0x0, +0x4 and +0xC of
    // each 16-byte entry: mpEndMem (+0x8) is left as it is.
    inline Allocator::History::Entry::Entry()
        : mpcName(0)
        , mpStartMem(0)
        , muSize(0)
    {
    }

    inline Allocator::History::Entry::Entry(const char* lpcName, u8* lpStartMem, size_t luSize)
        : mpcName(lpcName)
        , mpStartMem(lpStartMem)
        , mpEndMem(lpStartMem + luSize)
        , muSize(luSize)
    {
    }

    inline Allocator::History::History()
        : muCurrentPosition(0)
    {
        // maHistory's Entry() default ctor zeroes each slot (the X360 ctor's `do{...}while` loop).
    }

    // -------------------------------------------------------------------------------------------
    // Allocator ctor @ 0x826ADE08 - set the backing allocator + debug name, clear all bookkeeping
    // state, and arm thread-safety. The vtable + the History ring init are implicit on PC.
    // -------------------------------------------------------------------------------------------
    inline Allocator::Allocator(const char* lpcName, rw::IResourceAllocator* lpAllocator)
        : mpAllocator(lpAllocator)            // stw r5, 4(this)
        , mpFirstHeader(0)                    // stw r30(0), 8(this)
        , mbSanityCheck(false)                // stb r30(0), 0xC(this)
        , mbVerbose(false)                    // stb r30(0), 0xD(this)
        , mbAllocEntered(false)               // stb r30(0), 0xE(this)
        , mbFreeEntered(false)                // stb r30(0), 0xF(this)
        , mbEnableThreadSafety(true)          // stb r10(1), 0x10(this)
        , mbTestRwac(false)                   // stb r30(0), 0x11(this)
        , mpvBadAlloc(0)                      // stw r30(0), 0x14(this)
        , mpvBadFree(0)                       // stw r30(0), 0x18(this)
        , mpcName(lpcName)                    // stw r11, 0x1C(this)
        , muBytesAllocated(0)                 // stw r30(0), 0x20(this)
        , mMutex(0, true)                     // EA::Thread::Mutex::Mutex(this+0x28, NULL, true)
    {
        // The X360 ctor defaults a null name to "Unknown" (lwz 0x1C; cmplwi 0; stw "Unknown").
        if (!mpcName)
            mpcName = "Unknown";
    }

    // -------------------------------------------------------------------------------------------
    // dtor @ 0x82682690 ('vector deleting destructor' restores the base vtable, runs ~Mutex, then
    // optionally operator-deletes). The member mMutex destructs automatically; the deleting thunk
    // and the operator delete are compiler-generated on PC.
    // -------------------------------------------------------------------------------------------
    // The body stands in the header (DWARF CgsTestBedAllocator.h:223).

    // -------------------------------------------------------------------------------------------
    // SetAllocator @ 0x826825F0 - install the backing allocator. Asserts (non-fatally) if one is
    // already set to a different allocator, then stores the new one regardless.
    // -------------------------------------------------------------------------------------------
    // SanityCheck @ 0x826ADED8 - walk the live-allocation list, validating each block's guards.
    // Detects a corrupt/cyclic list (a node whose next loops back to the head) and asserts.
    // -------------------------------------------------------------------------------------------
    // SafeDump @ 0x826ADFA8 - log every live allocation (in list order), bracketed by a header line
    // and a total-bytes/total-count summary. The logging is gated on the message filter; the same
    // cyclic-list guard as SanityCheck fires if the list is corrupt.
    // -------------------------------------------------------------------------------------------
    // Header::Dump @ 0x826961E8 - sanity-check this one block, then (gated on the message filter)
    // log one line: "  <blockAddr>: <size> bytes allocated.\"<name>\" \n". The block base address is
    // the first word of mResource (Header+0x04), streamed as a pointer (rendered 0x%X - the X360
    // manually forces the stream's PrintMode to HEX around the u32 stream and restores it); muSize
    // (Header+0x1C) is streamed as a decimal u32 (X360 StrStreamBase::operator<<(u32), "%u"); a null
    // name renders as "<NULLSTRING>". Called per live block by SafeDump / SortedDump.
    // -------------------------------------------------------------------------------------------
    inline void Allocator::Header::Dump(History& lrHistory)
    {
        // 0x826961FC - Header::SanityCheck(lrHistory, mpcName): r4 = History&, r5 = mpcName@0x18.
        SanityCheck(lrHistory, mpcName);

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "  "
                                       << mResource.m_baseResources[0]   // lwz 4(header) - block base ptr, hex
                                       << ": "
                                       << (u32)muSize                    // lwz 0x1C(header) - decimal u32
                                       << " bytes allocated."
                                       << "\""
                                       << mpcName                        // null -> "<NULLSTRING>" inside operator<<(const char*) (0x826962C0)
                                       << "\" "
                                       << "\n";
        }
    }

    // -------------------------------------------------------------------------------------------
    // Header::SanityCheck (DWARF h:716) - validate this block's start guard, list link and end guard. On a
    // trample, log the block (client address, allocator name, block name, size), dump every
    // recent allocation that bracketed the client address, and assert. PS3 lines :718..:761; DWARF's
    // label ErrorMessage (h:732) is where the start-guard arm joins the end-guard arm.
    // -------------------------------------------------------------------------------------------
    // History::DumpAllPossibleDanglers - walk the whole ring, starting at the most recent record,
    // and log every recorded allocation whose [start, end] range contains lpAddress.
    // -------------------------------------------------------------------------------------------
    inline void Allocator::History::DumpAllPossibleDanglers(u8* lpAddress)
    {
        // DWARF (BrnSoundUnity, CgsTestBedAllocator.h:131..135): lbFound, luiStartCounting, i,
        // luiPositionToInspect.
        bool lbFoundDangler = false;
        u32  luiStartCounting = muCurrentPosition + KU_HISTORY_LENGTH - 1;
        for (u32 i = KU_HISTORY_LENGTH; i != 0; --i)   // ARTIST counts down (0x82695EFC..0x82695F0C)
        {
            u32 luiPositionToInspect = luiStartCounting++ % KU_HISTORY_LENGTH;
            const Entry& lrEntry = maHistory[luiPositionToInspect];
            if (lrEntry.muSize > 0 && lpAddress >= lrEntry.mpStartMem && lpAddress <= lrEntry.mpEndMem)
            {
                lbFoundDangler = true;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "PossibleDangler: "
                                               << lrEntry.mpcName
                                               << "\t"
                                               << "Size: "
                                               << (u32)lrEntry.muSize
                                               << "\t"
                                               << "Start: "
                                               << static_cast<void*>(lrEntry.mpStartMem)
                                               << "\t"
                                               << "End: "
                                               << static_cast<void*>(lrEntry.mpEndMem)
                                               << "\t"      // ARTIST streams the separator once more (0x82695EC8)
                                               << "\n";
                }
            }
        }

        if (!lbFoundDangler && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "No danglers were found.\n";
    }

    // -------------------------------------------------------------------------------------------
    // SortedDump - log every live block from the highest address down, reporting the free gap
    // between each block's end and the block above it, then a total-bytes/total-count summary.
    // -------------------------------------------------------------------------------------------
    // DoAllocate - the tracked carve. Over-allocate from the backing allocator, place a Header
    // (list link, backing Resource, name, user size, start guard) immediately before the aligned
    // client block and an end guard + name immediately after it, record the carve in the history
    // ring, and hand the client address back as the Resource's memory lane. A zero-size memory
    // lane is forwarded to the backing allocator untracked.
    // -------------------------------------------------------------------------------------------
    inline rw::Resource Allocator::DoAllocate(const rw::ResourceDescriptor& lrDescriptor, const char* lpcName)
    {
        static const u32 SKU_OVERALLOCATE      = 16;
        static const u32 SKU_MINIMUM_ALIGNMENT = 4;

        if (mbEnableThreadSafety)
            mMutex.Lock();

        if (mbTestRwac)
        {
            CGS_ASSERT_AT(rw::audio::core::System::GetInstance()->IsLocked(),
                       "rw::audio::core::System::GetInstance()->IsLocked()", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 432);
        }
        CGS_ASSERT_AT(mpAllocator, "mpAllocator", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 436);
        // ARTIST streams both messages (CgsTestBedAllocator.h:437/:438: inlined operator<<(const char*)).
        CGS_ASSERT_STREAM_AT(!mbAllocEntered, "Another thread is already in this function!", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 437);
        CGS_ASSERT_STREAM_AT(!mbFreeEntered, "Another thread is already in DoFree()!", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 438);
        mbAllocEntered = true;

        // DWARF locals: lResDesc (h:441), lMemResDesc (h:442, a reference to its memory lane), lRes (h:443).
        rw::ResourceDescriptor      lResDesc    = lrDescriptor;
        rw::BaseResourceDescriptor& lMemResDesc = lResDesc.GetMemoryResourceDescriptor();
        rw::Resource                lRes;

        if (lMemResDesc.GetSize() != 0)
        {
            // Room for the Header before the client block (or the alignment, if larger), the end
            // guard + end name after it, plus a fixed slack (h:450).
            size_t luSizeIncludingBunf = rw::math::fpu::Max<unsigned int>(sizeof(Header), lMemResDesc.GetAlignment())
                                       + sizeof(Guard) + sizeof(const char*) + SKU_OVERALLOCATE;
            lMemResDesc += rw::BaseResourceDescriptor(luSizeIncludingBunf, SKU_MINIMUM_ALIGNMENT);

            lRes = mpAllocator->Allocate(lResDesc, lpcName);
            void* lpvAddress = lRes.GetMemoryResource();
            if (!lpvAddress)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Ran out of memory. "
                                               << muBytesAllocated
                                               << " bytes allocated.";
                }
                SortedDump();
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Failed allocating "
                                               << lrDescriptor.GetSize()
                                               << " bytes  of alignment "
                                               << lrDescriptor.GetAlignment()
                                               << " for alloc Name:"
                                               << lpcName
                                               << "\n";
                }

                // The streamed assert at CgsTestBedAllocator.h:469 (ARTIST 0x826AE778) always fails, but under its folded
                // condition: ARTIST calls the StrStream constructor here (0x826AE74C) where the two asserts above expand it.
                CGS_ASSERT_STREAM_AT(false,
                                   mpcName
                                       << " Allocator ran out of memory. QA!!! Copy the whole allocation dump list!!!!",
                                   CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 469);
            }

            uintptr_t luMemAddress    = reinterpret_cast<uintptr_t>(lpvAddress) + sizeof(Header);
            uintptr_t luClientAddress = rw::SizeAlign(luMemAddress, lMemResDesc.GetAlignment());
            void*     lpvClientAddress = reinterpret_cast<void*>(luClientAddress);

            if (mpvBadAlloc == lpvClientAddress)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "TestBed::Allocate: ["
                                               << mpcName
                                               << "] Trap on "
                                               << static_cast<void*>(lpvClientAddress)
                                               << "\n";
                }
                CGS_JOB_ASSERT_BREAK();   // ARTIST 0x826AE800
            }

            Header& lHeader = Header::GetHeaderFromAddress(lpvClientAddress);
            lHeader.mpNext    = mpFirstHeader;
            lHeader.mResource = lRes;
            lHeader.muSize    = lrDescriptor.GetSize();
            lHeader.mStartGuard.Construct();
            lHeader.GetEndGuard().Construct();
            CGS_ASSERT_AT(lHeader.muSize, "lHeader.muSize", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 495);

            new (&mHistory.DoAllocate()) History::Entry(lpcName, static_cast<u8*>(lpvAddress), luSizeIncludingBunf);

            if (lpcName)
            {
                lHeader.mpcName            = lpcName;
                *lHeader.GetEndGuardName() = lpcName;
            }
            else if (gpcDebugAllocString)
            {
                lHeader.mpcName            = gpcDebugAllocString;
                *lHeader.GetEndGuardName() = gpcDebugAllocString;
                if (gbRemoveDebugStringAfterUse)
                    ClearDebugAllocString();
            }
            else
            {
                lHeader.mpcName            = "";
                *lHeader.GetEndGuardName() = "";
            }

            mpFirstHeader                = &lHeader;
            lRes.GetMemoryResource()      = lpvClientAddress;
            CGS_ASSERT_AT(rw::IsMemAligned(lpvClientAddress, lMemResDesc.GetAlignment()),
                       "rw::IsMemAligned(lpvClientAddress, lMemResDesc.GetAlignment())", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 527);

            muBytesAllocated += lHeader.muSize;
            if (mbSanityCheck)
                SanityCheck();

            if (mbVerbose && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "TestBed::Allocate: ["
                                           << mpcName
                                           << "] "
                                           << lHeader.muSize
                                           << " bytes at "
                                           << lpvClientAddress
                                           << " ("
                                           << lpvAddress
                                           << ") \""
                                           << (lpcName ? lpcName : "")
                                           << "\"\n";
            }
        }
        else
        {
            lRes = mpAllocator->Allocate(lResDesc, 0);
            CGS_ASSERT_AT(lRes.GetMemoryResource() == 0, "0 == lRes.GetMemoryResource()", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 546);
        }

        mbAllocEntered = false;
        if (mbEnableThreadSafety)
            mMutex.Unlock();
        return lRes;
    }

    // -------------------------------------------------------------------------------------------
    // DoFree - validate the block, unlink its Header from the live list (sanity-checking every
    // block on the way), stamp both guards deallocated and return the original backing Resource.
    // A null memory lane is forwarded to the backing allocator untouched.
    // -------------------------------------------------------------------------------------------
    inline void Allocator::DoFree(const rw::Resource& lrResource)
    {
        if (mbEnableThreadSafety)
            mMutex.Lock();

        CGS_ASSERT_AT(mpAllocator, "mpAllocator", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 569);
        CGS_ASSERT_STREAM_AT(!mbFreeEntered, "Another thread is already in this function!", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 570);
        CGS_ASSERT_STREAM_AT(!mbAllocEntered, "Another thread is already in DoAllocate()!", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 571);
        if (mbTestRwac)
        {
            CGS_ASSERT_AT(rw::audio::core::System::GetInstance()->IsLocked(),
                       "rw::audio::core::System::GetInstance()->IsLocked()", CGS_ARTIST_CGSTESTBEDALLOCATOR_H_FILE, 576);
        }
        mbFreeEntered = true;

        if (lrResource.GetMemoryResource())
        {
            if (mpvBadFree == lrResource.GetMemoryResource())
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "TestBed::Free: ["
                                               << mpcName
                                               << "] Trap on "
                                               << lrResource.GetMemoryResource()
                                               << "\n";
                }
                CGS_JOB_ASSERT_BREAK();   // ARTIST 0x826AED0C: the inline break that ends a trapped free
            }

            Header& lHeader = Header::GetHeaderFromAddress(lrResource.GetMemoryResource());
            lHeader.SanityCheck(mHistory, mpcName);

            if (mbVerbose && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "TestBed::Free: ["
                                           << mpcName
                                           << "] "
                                           << lHeader.muSize
                                           << " bytes at "
                                           << lrResource.GetMemoryResource()
                                           << " ("
                                           << lHeader.mResource.m_baseResources[0]
                                           << ")\n";
            }

            Header* lpPrevHeader = 0;
            for (Header* lpHeader = mpFirstHeader; lpHeader; lpHeader = lpHeader->mpNext)
            {
                lpHeader->SanityCheck(mHistory, mpcName);
                if (lpHeader == &lHeader)
                {
                    if (lpPrevHeader)
                        lpPrevHeader->mpNext = lHeader.mpNext;
                    else
                        mpFirstHeader = lHeader.mpNext;
                    break;
                }
                lpPrevHeader = lpHeader;
            }

            muBytesAllocated -= lHeader.muSize;
            lHeader.mStartGuard.Destruct();
            lHeader.GetEndGuard().Destruct();

            rw::Resource lResourceToFree = lHeader.mResource;
            mpAllocator->Free(lResourceToFree);

            if (mbSanityCheck)
                SanityCheck();
        }
        else
        {
            mpAllocator->Free(lrResource);
        }

        mbFreeEntered = false;
        if (mbEnableThreadSafety)
            mMutex.Unlock();
    }
}
}
