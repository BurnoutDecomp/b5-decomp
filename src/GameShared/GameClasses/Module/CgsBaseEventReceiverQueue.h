#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed asserts of GetNextEvent / AddEvent
#include <cstring>   // memcpy (EventReceiverQueue::operator=, AddEvent)
#include <new>       // placement construction of the record header (AddEvent)

// The path ARTIST bakes into this header's asserts (one string in the image, 0x82005E08).
#define CGS_ARTIST_CGSEVENTRECEIVERQUEUE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsEventReceiverQueue.h"

// CgsModule::BaseEventReceiverQueue -- a per-frame event receiver queue: a linear (drain-then-Clear)
// buffer of variable-size event records over an external backing buffer. Each record is
// [s32 type][s32 size][size bytes of payload][pad to alignment]. The base holds the ring state; the
// derived EventReceiverQueue<BUFSIZE,ALIGN> supplies the embedded backing buffer.
//
// Reconstructed from the X360: AddEvent 0x82663928, GetNextEvent 0x82204690, Clear 0x821F1D50
// (CgsEventReceiverQueue.h). Field mapping recovered from those bodies (the previous in-tree names
// were placeholders): [0] buffer base, [1] write offset, [2] count, [3] start offset, [4] capacity,
// [5] alignment. The base pointer is x64-width here (the X360 stored a 32-bit address).
//
// Every member below is defined in this header, where the DWARF compile units define them (each
// BrnXxxUnity CU holds Clear :294, GetFirstEvent :355, GetNextEvent :390..:407, AddEvent :434..:441 and
// GetEventPaddingSize :590..:591 with CgsEventReceiverQueue.h line numbers). ARTIST keeps one out-of-line
// copy of Clear / GetNextEvent / AddEvent (0x821F1D50 / 0x82204690 / 0x82663928); every TU that calls one
// compiles it from this header, so the compiler sees the body: GetNextEvent only WRITES through its two
// out-parameters, and an inlined GetFirstEvent's stores to a caller's out-locals on the empty path are
// dead (WorldMap::LoadData 0x8225F5A0, ReplayModule::WaitForOpenReplayFiles 0x8264E8F8).
namespace CgsModule
{
    struct Event;   // the shared event base (defined in CgsVariableEventQueue.h); used opaquely (by pointer)

    class BaseEventReceiverQueue
    {
    public:
        // DWARF h:39, body h:294 (local liAlignRem). @ 0x821F1D50 - reset to empty: count 0; the first
        // event's payload (at base + offset + 8) lands aligned: offset = alignment - (base % alignment) - 8,
        // raised by the alignment until it is not negative. The signed `%` (the divide-by-zero and
        // overflow traps of the XDK's divw) is on the 32-bit address, as DWARF's liAlignRem.
        void Clear()
        {
            miLength = 0;

            s32 liAlignRem = static_cast<s32>(reinterpret_cast<uintptr_t>(&mpcData[0])) % miAlignment;
            miFirstEventOffset = miAlignment - liAlignRem - sizeof(CBufferEntry);
            while (miFirstEventOffset < 0)
            {
                miFirstEventOffset += miAlignment;
            }

            miBufferWritePos = miFirstEventOffset;
        }

        // @ 0x82663928 - append an event (copies liSize payload bytes); record = [type][size][payload][pad].
        // DWARF h:434 liTotalEventSize, h:435 liPaddingBytes, h:441 lpBufferEntry; the overflow assert is h:438.
        bool AddEvent(const Event* lpEvent, s32 liType, s32 liSize)
        {
            CGS_STATIC_ASSERT(sizeof(CBufferEntry) == 8, "ARTIST event entry header");

            const s32 liTotalEventSize = liSize + static_cast<s32>(sizeof(CBufferEntry));
            const s32 liPaddingBytes = GetEventPaddingSize(liTotalEventSize);

            CGS_ASSERT_STREAM_AT(miBufferWritePos + liPaddingBytes + liTotalEventSize <= miBufferSize,
                "Queue overflow\n", CGS_ARTIST_CGSEVENTRECEIVERQUEUE_FILE, 438);

            CBufferEntry* lpBufferEntry = new (mpcData + miBufferWritePos) CBufferEntry;
            lpBufferEntry->miID = liType;
            lpBufferEntry->miSize = liSize;
            miBufferWritePos += sizeof(CBufferEntry);
            memcpy(mpcData + miBufferWritePos, lpEvent, static_cast<size_t>(liSize));
            miBufferWritePos += liPaddingBytes + liSize;
            ++miLength;
            return true;
        }

        // Read the first queued event at miStartOffset. DWARF CgsEventReceiverQueue.h:51 declares it in the
        // header (body h:355, local lpBufferEntry) and ARTIST has no out-of-line copy: every caller inlines it
        // (e.g. GuiModule::UpdateCarPoolValidation 0x825143C4..0x825143E0).
        s32 GetFirstEvent(const Event** lppEventData, s32* lpiSize) const
        {
            if (miLength > 0)
            {
                const CBufferEntry* lpEntry = reinterpret_cast<const CBufferEntry*>(mpcData + miFirstEventOffset);
                *lppEventData = reinterpret_cast<const Event*>(lpEntry + 1);
                *lpiSize = lpEntry->miSize;
                return lpEntry->miID;
            }
            else
            {
                *lppEventData = 0;
                *lpiSize = 0;
                return -1;
            }
        }

        // @ 0x82204690 - given the previous event's payload pointer, return the next event (-1 at end).
        // ARTIST 82204690 validates and advances the caller's previous payload position. DWARF h:390
        // liPrevEntryPosition, h:394 lpPrevBufferEntry, h:397 liNextEntryPosition, h:407 lpNextBufferEntry; the
        // three asserts are h:391 / h:400 / h:401.
        s32 GetNextEvent(const Event* lpPrevData, const Event** lppNextData, s32* lpiSize) const
        {
            const s32 liPrevEntryPosition = static_cast<s32>(
                reinterpret_cast<uintptr_t>(lpPrevData) - reinterpret_cast<uintptr_t>(mpcData))
                - static_cast<s32>(sizeof(CBufferEntry));
            CGS_ASSERT_STREAM_AT(liPrevEntryPosition >= 0 && liPrevEntryPosition < miBufferWritePos,
                "Prev entry is invalid, position: " << liPrevEntryPosition << "\n",
                CGS_ARTIST_CGSEVENTRECEIVERQUEUE_FILE, 391);

            const CBufferEntry* lpPrevBufferEntry = reinterpret_cast<const CBufferEntry*>(mpcData + liPrevEntryPosition);
            const s32 liNextEntryPosition = lpPrevBufferEntry->miSize
                + GetEventPaddingSize(lpPrevBufferEntry->miSize + static_cast<s32>(sizeof(CBufferEntry)))
                + liPrevEntryPosition + static_cast<s32>(sizeof(CBufferEntry));

            CGS_ASSERT_STREAM_AT(liNextEntryPosition >= 0,
                "Next entry position is invalid: " << liNextEntryPosition << "\n",
                CGS_ARTIST_CGSEVENTRECEIVERQUEUE_FILE, 400);
            CGS_ASSERT_STREAM_AT(lpPrevBufferEntry->miSize >= 0,
                "Next entry size is invalid: " << lpPrevBufferEntry->miSize,
                CGS_ARTIST_CGSEVENTRECEIVERQUEUE_FILE, 401);

            if (liNextEntryPosition < miBufferWritePos)
            {
                const CBufferEntry* lpNextBufferEntry = reinterpret_cast<const CBufferEntry*>(mpcData + liNextEntryPosition);
                *lppNextData = reinterpret_cast<const Event*>(lpNextBufferEntry + 1);
                *lpiSize = lpNextBufferEntry->miSize;
                return lpNextBufferEntry->miID;
            }

            *lppNextData = 0;
            *lpiSize = 0;
            return -1;
        }

        s32 GetCount() const { return miLength; }

        // ADDITIVE GROW (ColourCalibrationScreen::Update @0x8246AA28, whose baked assert
        // text "mReceiverQueue.GetLength() == 1" attests the original accessor NAME):
        // the DWARF-era spelling of the count read.
        s32 GetLength() const { return miLength; }

    protected:
        // DWARF CgsEventReceiverQueue.h:87 -- the per-record header.
        struct CBufferEntry
        {
            s32 miID;     // h:89
            s32 miSize;   // h:90
        };

        // DWARF h:84 declares it protected, body h:590 (locals liRem, liPaddingBytes): the bytes that pad a record of
        // liTotalEventSize to the queue's alignment.
        s32 GetEventPaddingSize(s32 liTotalEventSize) const
        {
            s32 liRem = liTotalEventSize % miAlignment;
            s32 liPaddingBytes = 0;
            if (liRem != 0)
            {
                liPaddingBytes = miAlignment - liRem;
            }
            return liPaddingBytes;
        }

        // DWARF CgsEventReceiverQueue.h:93..:98, in this order (the member names are DWARF's; mpcData is its
        // `RwChar*`, kept as the tree's byte pointer).
        u8*  mpcData;              // h:93  [0] backing buffer base address (set by Construct)
        s32  miBufferWritePos;     // h:94  [1] current write byte-offset (also the drain end)
        s32  miLength;             // h:95  [2] queued event count
        s32  miFirstEventOffset;   // h:96  [3] first-event byte-offset (set by Clear)
        s32  miBufferSize;         // h:97  [4] backing buffer size in bytes
        s32  miAlignment;          // h:98  [5] event record alignment
    };

    // EventReceiverQueue<BUFSIZE,ALIGN> -- the base plus its embedded backing buffer (DWARF
    // CgsEventReceiverQueue.h:110, macData h:139). The X360 emits each instantiation; the generic body is inline
    // here (matches the GuiShared.h forward decl `template <s32,s32> class EventReceiverQueue;`). DWARF also
    // declares a default constructor (:157), a copy constructor (:176) and Prepare
    // (:238): the first two are trivial in ARTIST (ResourceRegistrar's constructor 0x827E2918 builds its
    // 36 QueuedResource pool nodes with no per-node code) and nothing in the image calls Prepare, so only
    // the members with a body to cite are written.
    template <s32 BUFSIZE, s32 ALIGN>
    class EventReceiverQueue : public BaseEventReceiverQueue
    {
    public:
        // DWARF h:218. The base declares no Construct, so the derived one writes the base's protected members
        // itself and then Clears. ARTIST's inlined copies store the size (+0x10), the alignment (+0x14), then the
        // data pointer (+0): GuiResourceModule::Construct 0x8284FC38..0x8284FC40, LiveUpdateModule::Construct
        // 0x828E65A4..0x828E65AC and QueuedResource's constructor 0x82695844..0x8269584C, where the address
        // computation of the pointer has no earlier use to hide behind and the order is the source's.
        void Construct()
        {
            miBufferSize = BUFSIZE;
            miAlignment  = ALIGN;
            mpcData      = macData;
            Clear();
        }

        // DWARF h:255. Playback::Module::Module::Release (ARTIST 0x826C0FB8) expands it: the call to Clear at
        // 0x826C1208 with no test of a result behind it.
        bool Release()
        {
            Clear();
            return true;
        }

        // DWARF h:272. TrafficEntityModule::Destruct (ARTIST 0x827149F8) expands it: DWARF lists the call, and ARTIST emits
        // that function on the call-graph level this extra step gives it.
        void Destruct() { Clear(); }

        // DWARF h:197. The compiler-generated QueuedResource::operator= (ARTIST 0x826AA860) inlines it as: the
        // base's six words copied as one struct (a ctr loop, 0x826AA87C..0x826AA894), the buffer copied with a
        // memcpy (0x826AA8A8), then the data pointer rebound to this object's own buffer (`stw r29,0(r31)`,
        // 0x826AA8B4), so the copy never points into its source.
        EventReceiverQueue& operator=(const EventReceiverQueue& lRhs)
        {
            BaseEventReceiverQueue::operator=(lRhs);
            memcpy(macData, lRhs.macData, sizeof(macData));
            mpcData = macData;
            return *this;
        }

    protected:
        u8 macData[BUFSIZE];   // DWARF h:139
    };
}
