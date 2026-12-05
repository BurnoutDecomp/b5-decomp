#pragma once

#include "types.hpp"
#include <cstring>   // memcpy (EventReceiverQueue::operator=)

// CgsModule::BaseEventReceiverQueue -- a per-frame event receiver queue: a linear (drain-then-Clear)
// buffer of variable-size event records over an external backing buffer. Each record is
// [s32 type][s32 size][size bytes of payload][pad to alignment]. The base holds the ring state; the
// derived EventReceiverQueue<BUFSIZE,ALIGN> supplies the embedded backing buffer.
//
// Reconstructed from the X360: AddEvent 0x82663928, GetNextEvent 0x82204690, Clear 0x821F1D50
// (CgsEventReceiverQueue.h). Field mapping recovered from those bodies (the previous in-tree names
// were placeholders): [0] buffer base, [1] write offset, [2] count, [3] start offset, [4] capacity,
// [5] alignment. The base pointer is x64-width here (the X360 stored a 32-bit address).
namespace CgsModule
{
    struct Event;   // the shared event base (defined in CgsVariableEventQueue.h); used opaquely (by pointer)

    class BaseEventReceiverQueue
    {
    public:
        // @ 0x821F1D50 - reset to empty: count 0; start/write offset = the alignment-adjusted base so
        // the first event's payload lands aligned.
        BaseEventReceiverQueue* Clear();

        // @ 0x82663928 - append an event (copies liSize payload bytes); record = [type][size][payload][pad].
        bool AddEvent(const Event* lpEvent, s32 liType, s32 liSize);

        // Read the first queued event at miStartOffset. DWARF CgsEventReceiverQueue.h:51 declares it in the
        // header and ARTIST has no out-of-line copy: every caller inlines it (e.g. GuiModule::
        // UpdateCarPoolValidation 0x825143C4..0x825143E0).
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
        s32 GetNextEvent(const Event* lpPrevData, const Event** lppNextData, s32* lpiSize) const;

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
    // declares a default constructor (:157), a copy constructor (:176), Prepare (:238), Release (:255) and
    // Destruct (:272): the first two are trivial in ARTIST (ResourceRegistrar's constructor 0x827E2918 builds its
    // 36 QueuedResource pool nodes with no per-node code) and nothing in the image calls the other three, so only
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
