#include "SDKs/Realmc/RealmcMessageQueue.h"

// ===========================================================================
// RealmcCore::MessageQueue -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The list nodes go through RealmcCore::MessageList / ResponseList
// (RealmcContainers.cpp); the locking and waking through the linked EAThread
// Mutex / Condition. See the header banner for the layout and the flow.
// ===========================================================================

namespace RealmcCore
{

// ---------------------------------------------------------------------------
// MessageQueue::MessageQueue
//
// Both lists start empty (sentinel next/prev pointing at itself), both flags
// clear, the mutex and condition are constructed with (null parameters, no
// default init) -- Initialize() Init's them -- and the wait timeout is 6000ms.
// ---------------------------------------------------------------------------
MessageQueue::MessageQueue()
    : mbInitialized(false)
    , mbShuttingDown(false)
    , mMutex(0, false)
    , mCondition(0, false)
    , miWaitTimeoutMs(6000)
{
    // mMessageList / mResponseList self-initialise to the empty state through
    // their own constructors.
}

// ---------------------------------------------------------------------------
// MessageQueue::~MessageQueue @ 0x82C46FD0
//
// The members' own destructors run in reverse declaration order (Condition +0x50, Mutex +0x20, the response list
// +0x0C, the message list +0x00).
// ---------------------------------------------------------------------------
MessageQueue::~MessageQueue()
{
}

// ---------------------------------------------------------------------------
// MessageQueue::Initialize
//
//   if (!mbInitialized) {
//     if (iTimeoutMs >= 0) miWaitTimeoutMs = iTimeoutMs
//     mCondition.Init(ConditionParameters(intraProcess = true, name = null))
//     mMutex.Init(MutexParameters(intraProcess = true, name = null))
//     mbInitialized = true
//   }
//   return 0
// ---------------------------------------------------------------------------
int MessageQueue::Initialize(int iTimeoutMs)
{
    if (!mbInitialized)
    {
        if (iTimeoutMs >= 0)
        {
            miWaitTimeoutMs = iTimeoutMs;
        }

        EA::Thread::ConditionParameters lConditionParams(true, 0);
        mCondition.Init(&lConditionParams);

        EA::Thread::MutexParameters lMutexParams(true, 0);
        mMutex.Init(&lMutexParams);

        mbInitialized = true;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// MessageQueue::ShutDown
//
//   if (mbInitialized) {
//     lock ; mbShuttingDown = true ; unlock
//     mCondition.Signal(broadcast)
//     up to 10 times, while mbInitialized:
//       lock ; mbInitialized = !mResponseList.empty() ; unlock ; sleep 10ms
//   }
//   return 0
//
// The console recomputes the flag branchlessly as "response list non-empty":
// ShutDown keeps mbInitialized set (and keeps sleeping) until the waiters have
// drained every queued response, then falls out.
// ---------------------------------------------------------------------------
int MessageQueue::ShutDown()
{
    if (mbInitialized)
    {
        mMutex.Lock();
        mbShuttingDown = true;
        mMutex.Unlock();

        mCondition.Signal(true);       // broadcast

        int iRetries = 10;
        while (mbInitialized)
        {
            if (iRetries-- <= 0)
            {
                break;
            }

            mMutex.Lock();
            mbInitialized = !mResponseList.empty();
            mMutex.Unlock();

            { const u32 luSleepMilliseconds = 10; EA::Thread::ThreadSleep(&luSleepMilliseconds); }
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// MessageQueue::GetMessage
//
//   result = copy of the empty-message holder          (AddRef)
//   lock
//   if (!mMessageList.empty()) {
//     result = front node's MessagePtr                  (operator=)
//     mMessageList.DoErase(front node)
//   }
//   unlock ; return result
// ---------------------------------------------------------------------------
MessagePtr MessageQueue::GetMessage()
{
    MessagePtr lMessage(MessagePtr::EMPTY_MESSAGE());

    mMutex.Lock();
    if (!mMessageList.empty())
    {
        // ARTIST 0x82C46C60..0x82C46C80 reads the list head again after the assignment's call (lwz r4,0(r31)).
        lMessage = mMessageList.front();
        mMessageList.pop_front();
    }
    mMutex.Unlock();

    return lMessage;
}

// ---------------------------------------------------------------------------
// MessageQueue::PostResponse
//
//   lock
//   pair = { copy of rMessage, copy of rResponse }      (two AddRefs)
//   mResponseList.push_back(pair)                       (DoCreateNode + link at the back)
//   ~pair                                               (two Releases)
//   unlock
//   mCondition.Signal(broadcast)
//   return 0
// ---------------------------------------------------------------------------
int MessageQueue::PostResponse(MessagePtr& rMessage, ResponsePtr& rResponse)
{
    mMutex.Lock();
    {
        const MessageResponsePair lPair(rMessage, rResponse);
        mResponseList.push_back(lPair);
    }
    mMutex.Unlock();

    mCondition.Signal(true);       // broadcast
    return 0;
}

// ---------------------------------------------------------------------------
// MessageQueue::SendMessage
//
//   lock
//   if (!mbShuttingDown)
//     mMessageList.push_back(rMessage)                  (DoCreateNode + link at the back)
//   unlock
//   return _WaitForResponse(rMessage)
// ---------------------------------------------------------------------------
ResponsePtr MessageQueue::SendMessage(const MessagePtr& rMessage)
{
    mMutex.Lock();
    if (!mbShuttingDown)
    {
        mMessageList.push_back(rMessage);
    }
    mMutex.Unlock();

    return _WaitForResponse(rMessage);
}

// ---------------------------------------------------------------------------
// MessageQueue::_ExtractResponse
//
//   key = copy of rMessage                              (the find_if predicate,
//                                                        message_equal, by value)
//   it = find_if(mResponseList, entry.first's message == key's message)
//   ~key
//   if (it == end) return false
//   rResponse = it->second                              (operator=)
//   mResponseList.erase(it)
//   return true
// ---------------------------------------------------------------------------
// The list search's predicate (the export's own name for it, message_equal, is in the find_if instance 0x82C459A0).
struct message_equal
{
    explicit message_equal(const MessagePtr& rMessage) : mMessage(rMessage) {}
    bool operator()(const MessageResponsePair& rPair) const { return rPair.first == mMessage; }

    MessagePtr mMessage;
};

template <typename InputIterator, typename Predicate>
InputIterator find_if(InputIterator first, InputIterator last, Predicate predicate)
{
    while ((first != last) && !predicate(*first))
        ++first;
    return first;
}

bool MessageQueue::_ExtractResponse(const MessagePtr& rMessage, ResponsePtr& rResponse)
{
    ResponseList::iterator it(find_if(mResponseList.begin(), mResponseList.end(), message_equal(rMessage)));
    if (it != mResponseList.end())
    {
        rResponse = it->second;
        mResponseList.erase(it);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// MessageQueue::_WaitForResponse
//
//   result = copy of the empty-response holder ; found = false
//   lock
//   while (!mbShuttingDown && !found) {
//     if (!mResponseList.empty() && !mbShuttingDown && _ExtractResponse(rMessage, result))
//       found = true
//     if (!mbShuttingDown && !mResponseList.empty())
//       mCondition.Signal(broadcast)                    (other waiters' responses)
//     if (!found && mCondition.Wait(&mMutex, GetThreadTime() + miWaitTimeoutMs) times out)
//       mbShuttingDown = true
//   }
//   unlock ; return result
//
// ARTIST shuts down only for Condition::Wait result -1 (error). A normal
// timeout result -2 leaves the queue available for another wait.
// ---------------------------------------------------------------------------
ResponsePtr MessageQueue::_WaitForResponse(const MessagePtr& rMessage)
{
    ResponsePtr lResponse(ResponsePtr::EMPTY_RESPONSE());
    bool lbFound = false;

    mMutex.Lock();
    while (!mbShuttingDown)
    {
        if (lbFound)
            break;

        if (!mResponseList.empty() && !mbShuttingDown)
        {
            if (_ExtractResponse(rMessage, lResponse))
                lbFound = true;
        }

        // The second test compares the iterators: ARTIST gives the list head the register of the value with more references
        // (r28 over r27, 0x82C47270), which empty() does not.
        if (!mbShuttingDown && mResponseList.begin() != mResponseList.end())
            mCondition.Signal(true);

        if (!lbFound)
        {
            const EA::Thread::ThreadTime ltDeadline =
                EA::Thread::GetThreadTime() + static_cast<EA::Thread::ThreadTime>(miWaitTimeoutMs);
            if (mCondition.Wait(&mMutex, &ltDeadline) == EA::Thread::Condition::kResultError)
                mbShuttingDown = true;
        }
    }
    mMutex.Unlock();

    return lResponse;
}

} // namespace RealmcCore
