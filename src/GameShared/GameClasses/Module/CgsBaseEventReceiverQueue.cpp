#include "CgsBaseEventReceiverQueue.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "types.hpp"                                    // uintptr_t
#include <cstring>
#include <new>

namespace CgsModule
{
namespace
{
    const char KAC_RECEIVER_QUEUE_FILE[] =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsEventReceiverQueue.h";

    s32 GetEventPaddingSize(s32 liTotalEventSize, s32 liAlignment)
    {
        const s32 liRemainder = liTotalEventSize % liAlignment;
        s32 liPadding = 0;
        if (liRemainder != 0)
            liPadding = liAlignment - liRemainder;
        return liPadding;
    }
}

// @ 0x821F1D50 - reset to empty: count 0, start/write offset = the alignment-adjusted base so the
// first event's payload (at base + offset + 8) lands aligned.
BaseEventReceiverQueue* BaseEventReceiverQueue::Clear()
{
    miLength = 0;

    // A bare (un-Constructed) base has no buffer/alignment -- nothing to align. Guards a Clear() that
    // runs before the owning module sizes the queue (and the divide-by-zero it would cause).
    if (miAlignment <= 0 || mpcData == 0)
    {
        miFirstEventOffset = 0;
        miBufferWritePos = 0;
        return this;
    }

    s32 liStart = miAlignment
                - static_cast<s32>(reinterpret_cast<uintptr_t>(mpcData) % static_cast<u32>(miAlignment))
                - 8;
    while (liStart < 0)
        liStart += miAlignment;

    miFirstEventOffset = liStart;
    miBufferWritePos = liStart;
    return this;
}

// ARTIST 82663928 writes the entry header before advancing to the payload.
bool BaseEventReceiverQueue::AddEvent(const Event* lpEvent, s32 liType, s32 liSize)
{
    CGS_STATIC_ASSERT(sizeof(CBufferEntry) == 8, "ARTIST event entry header");

    const s32 liTotalEventSize = liSize + static_cast<s32>(sizeof(CBufferEntry));
    const s32 liPadding = GetEventPaddingSize(liTotalEventSize, miAlignment);

    CGS_ASSERT_STREAM_AT(miBufferWritePos + liPadding + liTotalEventSize <= miBufferSize,
        "Queue overflow\n", KAC_RECEIVER_QUEUE_FILE, 438);

    CBufferEntry* lpEntry = new (mpcData + miBufferWritePos) CBufferEntry;
    lpEntry->miID = liType;
    lpEntry->miSize = liSize;
    miBufferWritePos += sizeof(CBufferEntry);
    memcpy(mpcData + miBufferWritePos, lpEvent, static_cast<size_t>(liSize));
    miBufferWritePos += liPadding + liSize;
    ++miLength;
    return true;
}

// ARTIST 82204690 validates and advances the caller's previous payload position.
s32 BaseEventReceiverQueue::GetNextEvent(const Event* lpPrevData, const Event** lppNextData, s32* lpiSize) const
{
    const s32 liPrevEntryPosition = static_cast<s32>(
        reinterpret_cast<uintptr_t>(lpPrevData) - reinterpret_cast<uintptr_t>(mpcData))
        - static_cast<s32>(sizeof(CBufferEntry));
    CGS_ASSERT_STREAM_AT(liPrevEntryPosition >= 0 && liPrevEntryPosition < miBufferWritePos,
        "Prev entry is invalid, position: " << liPrevEntryPosition << "\n", KAC_RECEIVER_QUEUE_FILE, 391);

    const CBufferEntry* lpPrevEntry = reinterpret_cast<const CBufferEntry*>(mpcData + liPrevEntryPosition);
    const s32 liNextEntryPosition = lpPrevEntry->miSize
        + GetEventPaddingSize(lpPrevEntry->miSize + static_cast<s32>(sizeof(CBufferEntry)), miAlignment)
        + liPrevEntryPosition + static_cast<s32>(sizeof(CBufferEntry));

    CGS_ASSERT_STREAM_AT(liNextEntryPosition >= 0,
        "Next entry position is invalid: " << liNextEntryPosition << "\n", KAC_RECEIVER_QUEUE_FILE, 400);
    CGS_ASSERT_STREAM_AT(lpPrevEntry->miSize >= 0,
        "Next entry size is invalid: " << lpPrevEntry->miSize, KAC_RECEIVER_QUEUE_FILE, 401);

    if (liNextEntryPosition < miBufferWritePos)
    {
        const CBufferEntry* lpNextEntry = reinterpret_cast<const CBufferEntry*>(mpcData + liNextEntryPosition);
        *lppNextData = reinterpret_cast<const Event*>(lpNextEntry + 1);
        *lpiSize = lpNextEntry->miSize;
        return lpNextEntry->miID;
    }

    *lppNextData = 0;
    *lpiSize = 0;
    return -1;
}

}
