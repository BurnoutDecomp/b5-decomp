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

// ARTIST82858128 export hole. An absent priority slot returns false; a present
// slot calls its real unregister body and returns true.
bool EventInterpreterModule::UnregisterPriorityEvent(EventObserver* lpEventObserver,
    s32 liEventType)
{
    CGS_ASSERT_AT(lpEventObserver != 0, "lpEventObserver != NULL", CGS_ARTIST_FILE, 552);
    PriorityObjectEventObserver* lpObjectEventObserver = 0;
    FindPriorityObserverInEventObserverList(lpEventObserver, &lpObjectEventObserver);
    if (lpObjectEventObserver == 0)
        return false;
    lpObjectEventObserver->UnRegisterForEvent(liEventType);
    return true;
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
// ProcessOutEvents  @ 0x8285E1D0 (CgsEventInterpreterModule.cpp:847, DWARF locals :850..:872, :882..:970)
// Gather every plain observer's outbound queue into one large staging queue, then dispatch each
// record by type: the E_GUI_OUT_REGISTER_FOR_EVENT .. STOP_BLOCKING records call the matching
// interpreter API; REQUEST_RESOURCE / EVENT / VIEW_STATE / INTERNAL_EVENT forward the (boxed) event
// to the output buffer's resource / event / view queue or the interpreter's internal queue; any
// other type is forwarded to the output event queue before the world update and is an error after.
// ---------------------------------------------------------------------------------------
void EventInterpreterModule::ProcessOutEvents(OutputBuffer* lpOutput, bool lbIsPreWorldUpdate)
{
    GuiStackEventQueue::GuiEventQueueLarge lOutEventQueue;
    GuiStackEventQueue::GuiEventQueueLarge* lpObserverEventQueue;
    s32 lnIndex;
    ObjectEventObserver* lObjectEventObserver;
    const CgsModule::Event* lpEvent;
    s32 lpEventSize;
    s32 liEventId;

    lOutEventQueue.Construct();

    for (lnIndex = 0; lnIndex < mnNumberEventObservers; ++lnIndex)
    {
        lObjectEventObserver = &maEventObservers[lnIndex];
        CGS_ASSERT_STREAM_AT(lObjectEventObserver->mpObserver != 0, "Invalid Observer within an ObjectEventObserver", CGS_ARTIST_FILE, 861);

        lpObserverEventQueue = lObjectEventObserver->mpObserver->GetOutputQueue();
        CGS_ASSERT_STREAM_AT(lpObserverEventQueue != 0, "Invalid observer output Queue in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 864);

        lOutEventQueue.AppendGuiQueue(*lpObserverEventQueue);
        lObjectEventObserver->mpObserver->ClearOutputQueue();
    }

    liEventId = lOutEventQueue.GetFirstEvent(&lpEvent, &lpEventSize);
    while (lpEvent != 0)
    {
        switch (liEventId)
        {
        case E_GUI_OUT_REGISTER_FOR_EVENT:
        {
            const GuiEventRegisterForEvents* lpRegisterEvent = static_cast<const GuiEventRegisterForEvents*>(lpEvent);
            RegisterForEvent(lpRegisterEvent->lpEventObserver, lpRegisterEvent->miEventType);
            break;
        }
        case E_GUI_OUT_UNREGISTER_FOR_EVENT:
        {
            const GuiEventUnRegisterForEvents* lpUnRegisterEvent = static_cast<const GuiEventUnRegisterForEvents*>(lpEvent);
            UnRegisterForEvent(lpUnRegisterEvent->lpEventObserver, lpUnRegisterEvent->miEventType);
            break;
        }
        case E_GUI_OUT_PRIORITY_REGISTER_FOR_EVENT:
        {
            const GuiEventPriorityRegisterForEvents* lpRegisterEvent = static_cast<const GuiEventPriorityRegisterForEvents*>(lpEvent);
            RegisterPriorityEvent(lpRegisterEvent->lpEventObserver, lpRegisterEvent->miEventType,
                lpRegisterEvent->miEventTypeOverridden, lpRegisterEvent->muOverrideCount);
            break;
        }
        case E_GUI_OUT_PRIORITY_UNREGISTER_FOR_EVENT:
        {
            const GuiEventPriorityUnRegisterForEvents* lpUnRegisterEvent = static_cast<const GuiEventPriorityUnRegisterForEvents*>(lpEvent);
            UnregisterPriorityEvent(lpUnRegisterEvent->lpEventObserver, lpUnRegisterEvent->miEventType);
            break;
        }
        case E_GUI_OUT_PRIORITY_STOP_BLOCKING:
        {
            const GuiEventPriorityStopBlocking* lpUnblockingEvent = static_cast<const GuiEventPriorityStopBlocking*>(lpEvent);
            StopPriorityEventBlocking(lpUnblockingEvent->lpEventObserver);
            break;
        }
        case E_GUI_OUT_REQUEST_RESOURCE:
        {
            OutputBuffer::GuiEventQueueSmall* lpResourceOutQueue = lpOutput->GetResourceEventQueue();
            CGS_ASSERT_STREAM_AT(lpResourceOutQueue != 0, "Invalid output queue in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 920);
            lpResourceOutQueue->AddGuiEvent(lpEvent, liEventId, lpEventSize);
            break;
        }
        case E_GUI_OUT_EVENT:
        {
            OutputBuffer::GuiEventQueue* lpOutEventQueue = lpOutput->GetOutEventQueue();
            CGS_ASSERT_STREAM_AT(lpOutEventQueue != 0, "Invalid output queue in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 930);
            const GuiEventOut<GuiEvent<-1> >* lpOutEvent = static_cast<const GuiEventOut<GuiEvent<-1> >*>(lpEvent);
            CGS_ASSERT_STREAM_AT(lpOutEvent->GetRawEvent() != 0, "Invalid raw event in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 934);
            lpOutEventQueue->AddGuiEvent(lpOutEvent->GetRawEvent(), lpOutEvent->miOutEventType, lpOutEvent->miOutEventSize);
            break;
        }
        case E_GUI_OUT_VIEW_STATE:
        {
            GuiStackEventQueue::GuiEventQueueLarge* lpViewOutQueue = lpOutput->GetViewEventQueue();
            CGS_ASSERT_STREAM_AT(lpViewOutQueue != 0, "Invalid output queue in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 944);
            const GuiOutViewState<GuiEvent<-1> >* lpOutEvent = static_cast<const GuiOutViewState<GuiEvent<-1> >*>(lpEvent);
            CGS_ASSERT_STREAM_AT(lpOutEvent->GetRawEvent() != 0, "Invalid raw event in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 948);
            lpViewOutQueue->AddGuiEvent(lpOutEvent->GetRawEvent(), lpOutEvent->miOutEventType, lpOutEvent->miOutEventSize);
            break;
        }
        case E_GUI_OUT_INTERNAL_EVENT:
        {
            const GuiOutInternalEvent<GuiEvent<-1> >* lpInternalEvent = static_cast<const GuiOutInternalEvent<GuiEvent<-1> >*>(lpEvent);
            CGS_ASSERT_STREAM_AT(lpInternalEvent->GetRawEvent() != 0, "Invalid raw event in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 958);
            mInternalEventQueue.AddGuiEvent(lpInternalEvent->GetRawEvent(), lpInternalEvent->miOutEventType, lpInternalEvent->miOutEventSize);
            break;
        }
        default:
            if (lbIsPreWorldUpdate)
            {
                OutputBuffer::GuiEventQueue* lpOutEventQueue = lpOutput->GetOutEventQueue();
                CGS_ASSERT_STREAM_AT(lpOutEventQueue != 0, "Invalid output queue in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 970);
                lpOutEventQueue->AddGuiEvent(lpEvent, liEventId, lpEventSize);
            }
            else
            {
                CGS_FAIL_AT("Unexpected output event type in EventInterpreterModule::ProcessOutEvents", CGS_ARTIST_FILE, 975);
            }
            break;
        }

        liEventId = lOutEventQueue.GetNextEvent(lpEvent, &lpEvent, &lpEventSize);
    }

    lOutEventQueue.Destruct();
}

// ---------------------------------------------------------------------------------------
// StopPriorityEventBlocking  @ 0x82847F08
// DWARF places StopPriorityEventBlocking at CgsEventInterpreterModule.cpp:999, after ProcessOutEvents (:847): the XDK inlines only
// bodies it has already seen, and ARTIST ProcessOutEvents calls it (0x8285E418).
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

}

#undef CGS_ARTIST_FILE
