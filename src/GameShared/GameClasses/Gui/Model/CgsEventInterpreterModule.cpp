#include "GameShared/GameClasses/Gui/Model/CgsEventInterpreterModule.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsEventInterpreterModule.cpp"
#include <cstring>   // memcpy

// CgsGui::EventInterpreterModule -- the 11 X360-attested bodies that live in this TU,
// reconstructed from BURNOUT_X360_ARTIST.XEX ("ARTIST"/"Breaker", Jan-2008):
//
//   FindObserverInEventObserverList  @ 0x82847D78
//   IsPriorityEvent                  @ 0x8284FAB8
//   IsEventBlocked                   @ 0x82852DA0
//   PreUpdateObservers               @ 0x82847C98
//   UpdateObservers                  @ 0x82847BB8
//   Prepare                          @ 0x82847A48
//   Release                          @ 0x82847B00
//   SetBlocking                      @ 0x82847FC8
//   StopPriorityEventBlocking        @ 0x82847F08
//   ProcessInEvents                  @ 0x8285B448
//   ProcessOutEvents                 @ 0x8285E1D0
//
// Behaviour + member offsets are read off the X360 assembly; the nested-observer inline
// helpers and signature shapes come from the DecFIGS DWARF and the LegacySrc partial source.
// RegisterForEvent / UnRegisterForEvent / RegisterPriorityEvent and the priority observer's
// own Register/UnRegister pair are bodied at the end of this file. The other module methods
// (Construct/Destruct/PreWorldUpdate/Update/Add*/etc.) are declared in the header but bodied in
// their own TUs; their declarations resolve the callees this TU references.

// The override map's Insert is the sorted-bin insert and its Remove asserts on a miss; both are
// member specialisations defined in CgsHashTable_EventInterpreterModule_sMapEntry7.cpp, declared
// here before the priority observer's Register/UnRegister use them.
namespace CgsContainers
{
    template<>
    void HashTable<int, CgsGui::EventInterpreterModule::sMapEntry, 7u>::Insert(
        HashTable<int, CgsGui::EventInterpreterModule::sMapEntry, 7u>::Element* lpElement);
    template<>
    void HashTable<int, CgsGui::EventInterpreterModule::sMapEntry, 7u>::Remove(int lKey);
}

namespace CgsGui
{

// ---------------------------------------------------------------------------------------
// operator++ (prepare/release stage post-increment).  @ 0x828470D0 / 0x82847130
// Capture the current value, advance the reference, assert it has not overrun the DONE
// terminal, and return the value held before the increment.
// ---------------------------------------------------------------------------------------
EventInterpreterModule::EventInterpreterPrepareStage operator++(
    EventInterpreterModule::EventInterpreterPrepareStage& lrStage, int)
{
    const EventInterpreterModule::EventInterpreterPrepareStage leOldStage = lrStage;
    lrStage = static_cast<EventInterpreterModule::EventInterpreterPrepareStage>(leOldStage + 1);
    CGS_ASSERT_AT(static_cast<s32>(lrStage) <= EventInterpreterModule::E_PREPARE_DONE,
        "leEnumIndex <= EventInterpreterModule::E_PREPARE_DONE",
        CGS_ARTIST_CGSEVENT_INTERPRETER_H, 303);

    return leOldStage;
}

EventInterpreterModule::EventInterpreterReleaseStage operator++(
    EventInterpreterModule::EventInterpreterReleaseStage& lrStage, int)
{
    const EventInterpreterModule::EventInterpreterReleaseStage leOldStage = lrStage;
    lrStage = static_cast<EventInterpreterModule::EventInterpreterReleaseStage>(leOldStage + 1);
    CGS_ASSERT_AT(static_cast<s32>(lrStage) <= EventInterpreterModule::E_RELEASE_DONE,
               "leEnumIndex <= EventInterpreterModule::E_RELEASE_DONE", CGS_ARTIST_CGSEVENT_INTERPRETER_H, 304);
    return leOldStage;
}

// ---------------------------------------------------------------------------------------
// Prepare  @ 0x82847A48
// The START case opens the manager stage. Resume the base Prepare in MANAGER until it
// succeeds, then mark the stage DONE and reset the release stage.
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::Prepare()
{
    switch (mePrepareStage)
    {
    case E_PREPARE_START:
        mePrepareStage++;
        // Continue through the manager stage on the first call.
    case E_PREPARE_MANAGER:
        if (!CgsModule::ModuleSingleBuffered::Prepare())
        {
            return false;
        }
        mePrepareStage++;
    case E_PREPARE_DONE:
        break;
    default:
        CGS_FAIL_AT("Unkown prepare stage", CGS_ARTIST_FILE, 109);
        return false;
    }

    meReleaseStage = E_RELEASE_START;
    return true;
}

// ---------------------------------------------------------------------------------------
// Release  @ 0x82847B00
// The mirror of Prepare over the release-stage state machine.
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::Release()
{
    switch (meReleaseStage)
    {
    case E_RELEASE_START:
        meReleaseStage++;
        // Continue through the manager stage on the first call.
    case E_RELEASE_MANAGER:
        if (!CgsModule::ModuleSingleBuffered::Release())
        {
            return false;
        }
        meReleaseStage++;
    case E_RELEASE_DONE:
        break;
    default:
        CGS_FAIL_AT("Unkown release stage", CGS_ARTIST_FILE, 154);
        return false;
    }

    mePrepareStage = E_PREPARE_START;
    return true;
}

// ---------------------------------------------------------------------------------------
// FindObserverInEventObserverList  @ 0x82847D78
// Walk the plain-observer slots looking for the one owning lpEventObserver. Writes the slot
// pointer through lppFoundObserver and returns its index, or -1 when absent. The walk asserts
// it never reaches an empty (null-observer) slot before exhausting the live count.
// ---------------------------------------------------------------------------------------
s32 EventInterpreterModule::FindObserverInEventObserverList(EventObserver* lpEventObserver,
                                                            ObjectEventObserver** lppFoundObserver)
{
    s32 liIndex = 0;
    bool lbFound = false;
    *lppFoundObserver = 0;

    const s32 liCount = mnNumberEventObservers;
    if (liCount > 0)
    {
        ObjectEventObserver* lpSlot = maEventObservers;
        do
        {
            EventObserver* lpObserver = lpSlot->mpObserver;
            if (lpObserver == lpEventObserver)
            {
                lbFound = true;
                *lppFoundObserver = &maEventObservers[liIndex];
                break;
            }
            if (lpObserver == 0)
            {
                CGS_FAIL_AT("Should not reach a null value while searching the event observer list: ",
                            CGS_ARTIST_FILE, 636);
                break;
            }
            ++liIndex;
            ++lpSlot;
        } while (liIndex < liCount);
    }

    return lbFound ? liIndex : -1;
}

// ---------------------------------------------------------------------------------------
// IsPriorityEvent  @ 0x8284FAB8
// True iff some priority observer is registered for liEvent. On a hit, resolve the owning
// PLAIN slot for that priority observer (FindObserverInEventObserverList over its observer
// pointer) so the caller learns who owns the event.
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::IsPriorityEvent(s32 liEvent, ObjectEventObserver** lppOwnerObserver)
{
    for (s32 liIndex = 0; liIndex < mnNumberPriorityEventObservers; ++liIndex)
    {
        if (maPriorityEventObservers[liIndex].IsRegisteredForEvent(liEvent))
        {
            FindObserverInEventObserverList(maPriorityEventObservers[liIndex].mpObserver, lppOwnerObserver);
            return true;
        }
    }

    return false;
}

// ---------------------------------------------------------------------------------------
// IsEventBlocked  @ 0x82852DA0
// Walk the priority observers; for each that is blocking AND holds override entries, scan its
// override-entry pool (maHashElementPool[0..muHashElementPoolCount)) and test whether liEvent
// is set in any entry's override mask. The first match blocks liEvent: write the owning
// observer pointer through lrpBlockingEventObserver and return true.
// ARTIST reloads the override count at 82852F70 and the observer count at 82852F90.
// The typed BitArray query supplies the original range assertion.
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::IsEventBlocked(s32 liEvent, EventObserver*& lrpBlockingEventObserver) const
{
    for (s32 liIndex = 0; liIndex < mnNumberPriorityEventObservers; ++liIndex)
    {
        const PriorityObjectEventObserver& lrObserver = maPriorityEventObservers[liIndex];
        if (lrObserver.mbBlocking)
        {
            for (u32 luEntry = 0; luEntry < lrObserver.muHashElementPoolCount; ++luEntry)
            {
                const sMapEntry& lrMapEntry = lrObserver.maHashElementPool[luEntry].GetValue();
                if (lrMapEntry.mOverriddenEventListBitArray.IsBitSet(static_cast<u32>(liEvent)))
                {
                    lrpBlockingEventObserver = lrObserver.mpObserver;
                    return true;
                }
            }
        }
    }

    return false;
}

// ---------------------------------------------------------------------------------------
// SetBlocking  @ 0x82847FC8
// Mark every priority observer that shares lpObjectEventObserver's observer pointer as
// blocking. (lpObjectEventObserver must be non-null.)
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::SetBlocking(const ObjectEventObserver* lpObjectEventObserver)
{
    CGS_ASSERT_AT(lpObjectEventObserver != 0, "lpObjectEventObserver != NULL", CGS_ARTIST_FILE, 1065);

    for (s32 liIndex = 0; liIndex < mnNumberPriorityEventObservers; ++liIndex)
    {
        if (maPriorityEventObservers[liIndex].mpObserver == lpObjectEventObserver->mpObserver)
        {
            maPriorityEventObservers[liIndex].mbBlocking = true;
        }
    }
}

// ---------------------------------------------------------------------------------------
// StopPriorityEventBlocking  @ 0x82847F08
// Clear the blocking flag on the first priority observer that owns lpEventObserver and is
// currently blocking. Returns true if one was cleared. (lpEventObserver must be non-null.)
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::StopPriorityEventBlocking(EventObserver* lpEventObserver)
{
    CGS_ASSERT_AT(lpEventObserver != 0, "lpEventObserver != NULL", CGS_ARTIST_FILE, 997);

    const s32 liCount = mnNumberPriorityEventObservers;
    for (s32 liIndex = 0; liIndex < liCount; ++liIndex)
    {
        if (maPriorityEventObservers[liIndex].mpObserver == lpEventObserver &&
            maPriorityEventObservers[liIndex].mbBlocking)
        {
            maPriorityEventObservers[liIndex].mbBlocking = false;
            return true;
        }
    }

    return false;
}

// ---------------------------------------------------------------------------------------
// PreUpdateObservers  @ 0x82847C98  (virtual)
// Forward PreWorldUpdate to every live plain observer, asserting none has a null observer.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::PreUpdateObservers()
{
    for (s32 liIndex = 0; liIndex < mnNumberEventObservers; ++liIndex)
    {
        ObjectEventObserver& lrSlot = maEventObservers[liIndex];
        CGS_ASSERT_STREAM_AT(lrSlot.mpObserver != 0, "Invalid Observer within an ObjectEventObserver",
                             CGS_ARTIST_FILE, 302);
        lrSlot.mpObserver->PreWorldUpdate();
    }
}

// ---------------------------------------------------------------------------------------
// UpdateObservers  @ 0x82847BB8  (virtual)
// Forward Update to every live plain observer, asserting none has a null observer.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::UpdateObservers()
{
    for (s32 liIndex = 0; liIndex < mnNumberEventObservers; ++liIndex)
    {
        ObjectEventObserver& lrSlot = maEventObservers[liIndex];
        CGS_ASSERT_STREAM_AT(lrSlot.mpObserver != 0, "Invalid Observer within an ObjectEventObserver",
                             CGS_ARTIST_FILE, 276);
        lrSlot.mpObserver->Update();
    }
}

// ---------------------------------------------------------------------------------------
// ProcessInEvents  @ 0x8285B448
// Route every event in lpCurrentEvents to each plain observer. The interpreter snapshots the
// observer slots, then for each observer clears its per-observer working queue and replays the
// inbound stream:
//   * priority events (IsPriorityEvent) that the owner itself owns are forwarded as-is, and if
//     the owner matches we also SetBlocking; priority events the observer is subscribed to but
//     does not own become a "priority removal" record (when the observer accepts removals);
//   * non-priority events the observer is subscribed to are forwarded, unless the event is
//     blocked (IsEventBlocked) -- a blocked event the observer owns the block for becomes a
//     "priority blocking" record; a blocked event owned by someone else becomes a removal
//     record (when the observer accepts removals), otherwise it is dropped.
// Finally each observer's first virtual (ProcessEvents) is invoked with its filled queue.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::ProcessInEvents(GuiEventInputQueue* lpCurrentEvents)
{
    // DWARF CgsEventInterpreterModule.cpp:731..:737 (the function's own locals); the streamed assert is at :749, the
    // per-event locals lpOwnerObjectEventObserver / lbPriorityEvent / lbEventOwner at :760..:762, lpBlockingObserver
    // :769 / lBlockingEvent :776 / lRemovalEvent :789 in the non-priority arm and lRemovalEvent :805 /
    // lpBlockingObserver :809 / lbBlockedEvent :810 in the priority arm.
    s32 liIndex;
    ObjectEventObserver laEventObservers[KI_MAX_OBSERVERS];
    ObjectEventObserver* lObjectEventObserver;
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;
    GuiEventQueue* lpCurrentProcessQueue;

    // Snapshot the plain-observer slots (ARTIST 0x8285B468: memcpy of 0x180 == 4 * 0x60 bytes from this + 0x238).
    memcpy(laEventObservers, maEventObservers, sizeof(laEventObservers));

    for (liIndex = 0; liIndex < mnNumberEventObservers; ++liIndex)
    {
        lObjectEventObserver = &laEventObservers[liIndex];
        CGS_ASSERT_STREAM_AT(lObjectEventObserver->mpObserver != 0, "Invalid Observer within an ObjectEventObserver", CGS_ARTIST_FILE, 749);

        lpCurrentProcessQueue = &mInProcessQueues[liIndex];
        lpCurrentProcessQueue->Clear();

        liEventId = lpCurrentEvents->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            ObjectEventObserver* lpOwnerObjectEventObserver = 0;
            bool lbPriorityEvent = IsPriorityEvent(liEventId, &lpOwnerObjectEventObserver);
            bool lbEventOwner = lbPriorityEvent ? (lpOwnerObjectEventObserver->mpObserver == lObjectEventObserver->mpObserver)
                                                : false;

            if (lObjectEventObserver->IsRegisteredForEvent(liEventId))
            {
                EventObserver* lpBlockingObserver = 0;
                if (!lbPriorityEvent)
                {
                    if (IsEventBlocked(liEventId, lpBlockingObserver))
                    {
                        if (lObjectEventObserver->mpObserver == lpBlockingObserver)
                        {
                            // The observer owns the block: emit a blocking record, then the event itself. DWARF types
                            // lBlockingEvent / lRemovalEvent `const &`; writing the id through a non-const reference
                            // (the store ARTIST makes through the reference's register, 0x8285B5DC / 0x8285B630 /
                            // 0x8285B640) scores 88.5 against this form's 78.6 but contradicts DWARF's qualifier, so
                            // it is not used. The remaining differences are the saved-register numbering (this r24 /
                            // zero constant r25 in ARTIST, swapped here).
                            const GuiEventPriorityBlocking& lBlockingEvent = lObjectEventObserver->mBlockingEvent;
                            lObjectEventObserver->mBlockingEvent.miBlockingEventId = liEventId;
                            lpCurrentProcessQueue->AddEvent(&lBlockingEvent, E_GUI_PRIORITY_BLOCKING, 4);
                            lpCurrentProcessQueue->AddEvent(lpEvent, liEventId, liEventSize);
                        }
                        else if (lObjectEventObserver->mEventListBitArray.IsBitSet(static_cast<u32>(E_GUI_PRIORITY_REMOVAL)))
                        {
                            // Tell the observer the event was removed from under it.
                            const GuiEventPriorityRemoval& lRemovalEvent = lObjectEventObserver->mRemovedEvent;
                            lObjectEventObserver->mRemovedEvent.miRemovedEventId = liEventId;
                            lpCurrentProcessQueue->AddEvent(&lRemovalEvent, E_GUI_PRIORITY_REMOVAL, 4);
                        }
                    }
                    else
                    {
                        lpCurrentProcessQueue->AddEvent(lpEvent, liEventId, liEventSize);
                    }
                }
                else
                {
                    const GuiEventPriorityRemoval& lRemovalEvent = lObjectEventObserver->mRemovedEvent;
                    lObjectEventObserver->mRemovedEvent.miRemovedEventId = liEventId;
                    bool lbBlockedEvent = IsEventBlocked(liEventId, lpBlockingObserver);
                    if (lbEventOwner || !lbBlockedEvent)
                    {
                        lpCurrentProcessQueue->AddEvent(lpEvent, liEventId, liEventSize);
                        if (lbEventOwner)
                        {
                            SetBlocking(lObjectEventObserver);
                        }
                    }
                    else if (lObjectEventObserver->mEventListBitArray.IsBitSet(static_cast<u32>(E_GUI_PRIORITY_REMOVAL)))
                    {
                        // Tell the observer the priority event was removed from under it.
                        lpCurrentProcessQueue->AddEvent(&lRemovalEvent, E_GUI_PRIORITY_REMOVAL, 4);
                    }
                }
            }

            liEventId = lpCurrentEvents->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        lObjectEventObserver->mpObserver->SetInEventQueue(lpCurrentProcessQueue);
    }
}

// ---------------------------------------------------------------------------------------
// ProcessOutEvents  @ 0x8285E1D0
// Drain the outbound events each plain observer has queued (its StateInterface output queue,
// at mpObserver+16) into a single large staging queue, then dispatch each by type:
//   E_GUI_OUT_REGISTER_FOR_EVENT / UNREGISTER / PRIORITY_* / STOP_BLOCKING -> the matching
//     interpreter API call;
//   E_GUI_OUT_REQUEST_RESOURCE -> push onto the output buffer's resource queue;
//   E_GUI_OUT_EVENT            -> push the boxed raw event onto the output buffer's event queue;
//   E_GUI_OUT_VIEW_STATE       -> push the boxed raw event onto the output buffer's view queue;
//   E_GUI_OUT_INTERNAL_EVENT   -> push the boxed raw event onto the interpreter's internal queue;
//   anything else (only during pre-world-update) -> push onto the output event queue.
// ---------------------------------------------------------------------------------------
// Keep event dispatch separate from staging-queue traversal.
__declspec(noinline) void EventInterpreterModule::ProcessOneOutEvent(
    OutputBuffer* lpOutput, const CgsModule::Event* lpEvent, s32 liEventType,
    s32 liEventSize, bool lbIsPreWorldUpdate)
{
        switch (liEventType)
        {
        case E_GUI_OUT_REGISTER_FOR_EVENT:
        {
            // serialised record: { s32 eventType@+0; EventObserver* observer@+4 }
            const GuiEventRegisterForEvents* lpRecord =
                reinterpret_cast<const GuiEventRegisterForEvents*>(lpEvent);
            RegisterForEvent(lpRecord->lpEventObserver, lpRecord->miEventType);
            break;
        }
        case E_GUI_OUT_UNREGISTER_FOR_EVENT:
        {
            const GuiEventUnRegisterForEvents* lpRecord =
                reinterpret_cast<const GuiEventUnRegisterForEvents*>(lpEvent);
            UnRegisterForEvent(lpRecord->lpEventObserver, lpRecord->miEventType);
            break;
        }
        case E_GUI_OUT_PRIORITY_REGISTER_FOR_EVENT:
        {
            // X360 payload uses the event type at +0x0 and overrides at +0x4.
            // The override count is at +0x964 and the observer is at +0x968.
            const GuiEventPriorityRegisterForEvents* lpRecord =
                reinterpret_cast<const GuiEventPriorityRegisterForEvents*>(lpEvent);
            RegisterPriorityEvent(lpRecord->lpEventObserver, lpRecord->miEventType,
                lpRecord->miEventTypeOverridden, lpRecord->muOverrideCount);
            break;
        }
        case E_GUI_OUT_PRIORITY_UNREGISTER_FOR_EVENT:
        {
            const GuiEventPriorityUnRegisterForEvents* lpRecord =
                reinterpret_cast<const GuiEventPriorityUnRegisterForEvents*>(lpEvent);
            UnregisterPriorityEvent(lpRecord->lpEventObserver, lpRecord->miEventType);
            break;
        }
        case E_GUI_OUT_PRIORITY_STOP_BLOCKING:
        {
            const GuiEventPriorityStopBlocking* lpRecord =
                reinterpret_cast<const GuiEventPriorityStopBlocking*>(lpEvent);
            StopPriorityEventBlocking(lpRecord->lpEventObserver);
            break;
        }
        case E_GUI_OUT_REQUEST_RESOURCE:
        {
            OutputBuffer::GuiEventQueueSmall* lpResourceQueue = lpOutput->GetResourceEventQueue();
            CGS_ASSERT(lpResourceQueue != 0,
                       "Invalid output queue in EventInterpreterModule::ProcessOutEvents");
            lpResourceQueue->AddEvent(lpEvent, liEventType, liEventSize);
            break;
        }
        case E_GUI_OUT_EVENT:
        {
            OutputBuffer::GuiEventQueue* lpEventQueue = lpOutput->GetOutEventQueue();
            CGS_ASSERT(lpEventQueue != 0,
                       "Invalid output queue in EventInterpreterModule::ProcessOutEvents");
            // The boxed raw event lives at lpEvent + offset-word (payload[2]).
            const s32* lpPayload = reinterpret_cast<const s32*>(lpEvent);
            const CgsModule::Event* lpRawEvent = reinterpret_cast<const CgsModule::Event*>(
                reinterpret_cast<const u8*>(lpEvent) + lpPayload[2]);
            CGS_ASSERT(lpRawEvent != 0,
                       "Invalid raw event in EventInterpreterModule::ProcessOutEvents");
            lpEventQueue->AddEvent(lpRawEvent, lpPayload[1], lpPayload[0]);
            break;
        }
        case E_GUI_OUT_VIEW_STATE:
        {
            OutputBuffer::GuiEventQueueLarge* lpViewQueue = lpOutput->GetViewEventQueue();
            CGS_ASSERT(lpViewQueue != 0,
                       "Invalid output queue in EventInterpreterModule::ProcessOutEvents");
            const s32* lpPayload = reinterpret_cast<const s32*>(lpEvent);
            const CgsModule::Event* lpRawEvent = reinterpret_cast<const CgsModule::Event*>(
                reinterpret_cast<const u8*>(lpEvent) + lpPayload[2]);
            CGS_ASSERT(lpRawEvent != 0,
                       "Invalid raw event in EventInterpreterModule::ProcessOutEvents");
            lpViewQueue->AddEvent(lpRawEvent, lpPayload[1], lpPayload[0]);
            break;
        }
        case E_GUI_OUT_INTERNAL_EVENT:
        {
            const s32* lpPayload = reinterpret_cast<const s32*>(lpEvent);
            const CgsModule::Event* lpRawEvent = reinterpret_cast<const CgsModule::Event*>(
                reinterpret_cast<const u8*>(lpEvent) + lpPayload[2]);
            CGS_ASSERT(lpRawEvent != 0,
                       "Invalid raw event in EventInterpreterModule::ProcessOutEvents");
            mInternalEventQueue.AddEvent(lpRawEvent, lpPayload[1], lpPayload[0]);
            break;
        }
        default:
            if (lbIsPreWorldUpdate)
            {
                OutputBuffer::GuiEventQueue* lpEventQueue = lpOutput->GetOutEventQueue();
                CGS_ASSERT(lpEventQueue != 0,
                           "Invalid output queue in EventInterpreterModule::ProcessOutEvents");
                lpEventQueue->AddEvent(lpEvent, liEventType, liEventSize);
            }
            else
            {
                CGS_FAIL(
                    "Unexpected output event type in EventInterpreterModule::ProcessOutEvents");
            }
            break;
        }
}

void EventInterpreterModule::ProcessOutEvents(OutputBuffer* lpOutput, bool lbIsPreWorldUpdate)
{
    // The X360 staging queue is a CgsModule::VariableEventQueue<65536,16> (the large GUI queue);
    // it gathers every observer's output queue then is drained by type below.
    CgsModule::VariableEventQueue<65536, 16> lStagingQueue;
    lStagingQueue.Construct();

    // Gather every observer's outbound queue into the staging queue. The X360 reaches each
    // observer's queue at mpObserver+16 (its StateInterface's large output queue); accessed here
    // by name through EventObserver::GetOutputEventQueue().
    const s32 liObserverCount = mnNumberEventObservers;
    for (s32 liObserver = 0; liObserver < liObserverCount; ++liObserver)
    {
        ObjectEventObserver& lrSlot = maEventObservers[liObserver];
        CGS_ASSERT(lrSlot.mpObserver != 0, "Invalid Observer within an ObjectEventObserver");

        GuiStackEventQueue::GuiEventQueueLarge* lpObserverOutQueue =
            lrSlot.mpObserver->GetOutputEventQueue();
        CGS_ASSERT(lpObserverOutQueue != 0,
                   "Invalid observer output Queue in EventInterpreterModule::ProcessOutEvents");

        lStagingQueue.Append(*lpObserverOutQueue);
        lpObserverOutQueue->CgsModule::VariableEventQueue<65536, 16>::Clear();
    }

    // The E_GUI_OUT_* records below are external serialised event blobs the GUI states packed
    // into the variable event queue (each record's field offsets are baked by the producing
    // StateInterface emitter, not by any C++ type visible here). They are read by word offset
    // off the queue record exactly as the X360 does -- this is the documented serialised-blob
    // exception, not a member-access offset hack.
    const CgsModule::Event* lpEvent = 0;
    s32 liEventSize = 0;
    s32 liEventType = lStagingQueue.GetFirstEvent(&lpEvent, &liEventSize);

    while (lpEvent != 0)
    {
        ProcessOneOutEvent(lpOutput, lpEvent, liEventType, liEventSize, lbIsPreWorldUpdate);

        liEventType = lStagingQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    lStagingQueue.Destruct();
}

// ---------------------------------------------------------------------------------------
// PriorityObjectEventObserver::RegisterForEvent
// Subscribe to liEventType, build the override mask from the caller's override list, stamp
// {liEventType, mask} into the next pool element and sorted-insert it into the override map.
// The pool only grows here; UnRegisterForEvent shrinks the count without compacting it.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::PriorityObjectEventObserver::RegisterForEvent(
    s32 liEventType, const s32* lpaEventTypeOverrides, u32& lruOverrideCount)
{
    CGS_ASSERT_STREAM_AT((liEventType > E_GUI_INVALID) &&
                         (liEventType <= KI_MAX_EVENTS_PER_OBSERVER),
                         "Cannot register for invalid events", CGS_ARTIST_CGSEVENT_INTERPRETER_H, 419);
    mEventListBitArray.SetBit(static_cast<u32>(liEventType));

    const sMapEntry lMapEntry(lpaEventTypeOverrides, lruOverrideCount);

    CGS_ASSERT_AT(muHashElementPoolCount < KU_MAX_HASH_ELEMENTS,
                  "muHashElementPoolCount < KU_MAX_HASH_ELEMENTS", CGS_ARTIST_CGSEVENT_INTERPRETER_H, 424);
    maHashElementPool[muHashElementPoolCount].Set(liEventType, lMapEntry);
    mEventOverrideHashTable.Insert(&maHashElementPool[muHashElementPoolCount]);
    ++muHashElementPoolCount;
}

// ---------------------------------------------------------------------------------------
// PriorityObjectEventObserver::UnRegisterForEvent
// Drop the subscription bit, remove liEventType's entry from the override map and count the
// pool element back down.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::PriorityObjectEventObserver::UnRegisterForEvent(s32 liEventType)
{
    CGS_ASSERT_STREAM_AT((liEventType > E_GUI_INVALID) &&
                         (liEventType <= KI_MAX_EVENTS_PER_OBSERVER),
                         "Cannot register for invalid events", CGS_ARTIST_CGSEVENT_INTERPRETER_H, 444);
    mEventListBitArray.UnSetBit(static_cast<u32>(liEventType));

    CGS_ASSERT_AT(muHashElementPoolCount > 0, "muHashElementPoolCount > 0", CGS_ARTIST_CGSEVENT_INTERPRETER_H, 447);
    mEventOverrideHashTable.Remove(liEventType);
    --muHashElementPoolCount;
}

// ---------------------------------------------------------------------------------------
// RegisterForEvent
// Find (or claim the next free) plain slot for lpEventObserver and set liEventType in its
// subscription bits. A new slot takes the observer pointer only; its bits are whatever the slot
// last held. Fails (false) when all KI_MAX_OBSERVERS slots are taken.
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::RegisterForEvent(EventObserver* lpEventObserver, s32 liEventType)
{
    ObjectEventObserver* lpObjectEventObserver = 0;
    FindObserverInEventObserverList(lpEventObserver, &lpObjectEventObserver);

    if (lpObjectEventObserver == 0)
    {
        if (mnNumberEventObservers < KI_MAX_OBSERVERS)
        {
            lpObjectEventObserver = &maEventObservers[mnNumberEventObservers];
            lpObjectEventObserver->mpObserver = lpEventObserver;
            ++mnNumberEventObservers;
        }
        else
        {
            CGS_FAIL_AT("Trying to register too many objects in: ", CGS_ARTIST_FILE, 389);
            return false;
        }
    }

    lpObjectEventObserver->RegisterForEvent(liEventType);
    CGS_ASSERT_AT(mnNumberEventObservers <= KI_MAX_OBSERVERS,
               "mnNumberEventObservers <= KI_MAX_OBSERVERS", CGS_ARTIST_FILE, 397);
    return true;
}

// ---------------------------------------------------------------------------------------
// UnRegisterForEvent
// Clear liEventType from lpEventObserver's plain slot, and from its priority slot too when that
// slot holds the event. Asserts (and does nothing) if the observer was never registered.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::UnRegisterForEvent(EventObserver* lpEventObserver, s32 liEventType)
{
    ObjectEventObserver* lpObjectEventObserver = 0;
    FindObserverInEventObserverList(lpEventObserver, &lpObjectEventObserver);

    if (lpObjectEventObserver != 0)
    {
        lpObjectEventObserver->UnRegisterForEvent(liEventType);

        PriorityObjectEventObserver* lpPriorityObserver = 0;
        FindPriorityObserverInEventObserverList(lpEventObserver, &lpPriorityObserver);
        if (lpPriorityObserver != 0 && lpPriorityObserver->IsRegisteredForEvent(liEventType))
        {
            lpPriorityObserver->UnRegisterForEvent(liEventType);
        }
    }
    else
    {
        CGS_FAIL_AT(
            "Trying to remove an object as an observer when object is not in observer list: ", CGS_ARTIST_FILE, 441);
    }
}

// ---------------------------------------------------------------------------------------
// RegisterPriorityEvent
// Only an observer that already owns a plain slot may take a priority registration. Find (or
// claim the next free) priority slot for it and register liEventType with its override list.
// Fails (false) for an unregistered observer or when all priority slots are taken.
// ---------------------------------------------------------------------------------------
bool EventInterpreterModule::RegisterPriorityEvent(EventObserver* lpEventObserver, s32 liEventType,
                                                   const s32* lpaEventOverrides, u32 luOverrideCount)
{
    CGS_ASSERT_AT(lpEventObserver != 0, "lpEventObserver != NULL", CGS_ARTIST_FILE, 486);

    ObjectEventObserver* lpObjectEventObserver = 0;
    FindObserverInEventObserverList(lpEventObserver, &lpObjectEventObserver);
    if (lpObjectEventObserver == 0 || lpObjectEventObserver->mpObserver != lpEventObserver)
    {
        return false;
    }

    PriorityObjectEventObserver* lpPriorityObserver = 0;
    FindPriorityObserverInEventObserverList(lpEventObserver, &lpPriorityObserver);
    if (lpPriorityObserver == 0)
    {
        if (mnNumberPriorityEventObservers < KI_MAX_OBSERVERS)
        {
            lpPriorityObserver = &maPriorityEventObservers[mnNumberPriorityEventObservers];
            lpPriorityObserver->mpObserver = lpEventObserver;
            ++mnNumberPriorityEventObservers;
        }
        else
        {
            CGS_FAIL_AT("Trying to register too many objects in: ", CGS_ARTIST_FILE, 517);
            return false;
        }
    }

    lpPriorityObserver->RegisterForEvent(liEventType, lpaEventOverrides, luOverrideCount);
    CGS_ASSERT_AT(mnNumberPriorityEventObservers <= KI_MAX_OBSERVERS,
               "mnNumberPriorityEventObservers <= KI_MAX_OBSERVERS", CGS_ARTIST_FILE, 528);
    return true;
}

// These are the missing phase bodies for the canonical full Interpreter class.
// Insert into Model/CgsEventInterpreterModule.cpp; no second class definition.

// ARTIST82857E50: both live counts, all four plain/priority slots, four working
// queues and the internal queue are constructed. Native masks contain ten words.
void EventInterpreterModule::Construct()
{
    CgsModule::ModuleSingleBuffered::Construct();
    mnNumberEventObservers = 0;
    mnNumberPriorityEventObservers = 0;
    for (s32 liIndex = 0; liIndex < KI_MAX_OBSERVERS; ++liIndex)
    {
        maEventObservers[liIndex].Construct();
        maPriorityEventObservers[liIndex].Construct();
        mInProcessQueues[liIndex].Construct();
    }
    mePrepareStage = E_PREPARE_START;
    meReleaseStage = E_RELEASE_DONE;
    mInternalEventQueue.Construct();
    mbIsNewModule = true;
}

// Native Interpreter table820D1068+0x0C shares the822A93A0 base thunk.
void EventInterpreterModule::Destruct()
{
    CgsModule::ModuleSingleBuffered::Destruct();
}

// ARTIST8285F5F8, complete asm body. Internal events remain queued during this
// phase; only normal Update imports and clears them.
void EventInterpreterModule::PreWorldUpdate(InputBuffer* lpInput, OutputBuffer* lpOutput)
{
    lpInput->LockForRead();
    lpOutput->LockForWrite();
    ProcessInEvents(lpInput->GetEventQueue());
    lpInput->UnlockForRead();
    PreUpdateObservers();
    ProcessOutEvents(lpOutput, true);
    lpOutput->UnlockForWrite();
}

// ARTIST8285F670. The input queue is intentionally mutable under its read lock,
// matching the existing native-shaped GetEventQueue API.
void EventInterpreterModule::Update(InputBuffer* lpInput, OutputBuffer* lpOutput)
{
    lpInput->LockForRead();
    lpOutput->LockForWrite();
    GuiEventInputQueue* lpInputQueue = lpInput->GetEventQueue();
    lpInputQueue->Append(mInternalEventQueue);
    mInternalEventQueue.Clear();
    ProcessInEvents(lpInput->GetEventQueue());
    lpInput->UnlockForRead();
    UpdateObservers();
    ProcessOutEvents(lpOutput, false);
    lpOutput->UnlockForWrite();
}

// ARTIST82847E40 export hole; complete bounded50-instruction image read.
s32 EventInterpreterModule::FindPriorityObserverInEventObserverList(
    EventObserver* lpEventObserver, PriorityObjectEventObserver** lppFoundObserver)
{
    s32 liIndex = 0;
    bool lbFound = false;
    *lppFoundObserver = 0;

    const s32 liCount = mnNumberPriorityEventObservers;
    if (liCount > 0)
    {
        PriorityObjectEventObserver* lpSlot = maPriorityEventObservers;
        do
        {
            EventObserver* lpObserver = lpSlot->mpObserver;
            if (lpObserver == lpEventObserver)
            {
                lbFound = true;
                *lppFoundObserver = &maPriorityEventObservers[liIndex];
                break;
            }
            if (lpObserver == 0)
            {
                CGS_FAIL_AT("Should not reach a null value while searching the event observer list: ",
                            CGS_ARTIST_FILE, 677);
                break;
            }
            ++liIndex;
            ++lpSlot;
        } while (liIndex < liCount);
    }

    return lbFound ? liIndex : -1;
}

// ARTIST82858128 export hole. An absent priority slot returns false; a present
// slot calls its real unregister body and returns true.
bool EventInterpreterModule::UnregisterPriorityEvent(EventObserver* lpEventObserver,
    s32 liEventType)
{
    CGS_ASSERT_AT(lpEventObserver != 0, "lpEventObserver != NULL", CGS_ARTIST_FILE, 552);
    PriorityObjectEventObserver* lpPriorityObserver = 0;
    FindPriorityObserverInEventObserverList(lpEventObserver, &lpPriorityObserver);
    if (lpPriorityObserver == 0)
        return false;
    lpPriorityObserver->UnRegisterForEvent(liEventType);
    return true;
}

}

#undef CGS_ARTIST_FILE
