// ===========================================================================
// RealmcIface::MemcardInterfaceImpl -- the concrete memory-card interface and
// the MemcardInterface::CreateInstance factory.
// ===========================================================================

#include "SDKs/EATech/eathread/eathread.h"          // first: kTimeoutNone (0x8214851C) lies before the XDK exception strings
#include "SDKs/Realmc/RealmcMemcardInterfaceImpl.h" // RealmcIface::MemcardInterfaceImpl (the concrete impl)
#include "SDKs/Realmc/RealmcCore.h"                 // RealmcCore::GetMemAllocator / AllocateMem / EA::Allocator::ICoreAllocator
#include "SDKs/Realmc/RealmcObjectManager.h"        // RealmcCore::ObjectManager::Initialize
#include "SDKs/Realmc/RealmcLocale.h"               // RealmcCore::Locale::SetLocaleGetStrCallback
#include "SDKs/Realmc/RealmcCoreMessageClear.h"
#include "SDKs/Realmc/RealmcIfaceMessageCardRemoved.h"
#include "SDKs/Realmc/RealmcIfaceXenonMessageFilter.h"
#include "SDKs/Realmc/RealmcIfaceCheckCardTask.h"
#include "SDKs/Realmc/RealmcIfaceSetActiveCardTask.h"
#include "SDKs/Realmc/RealmcIfaceSaveCheckTask.h"
#include "SDKs/Realmc/RealmcIfaceSetAutosaveTask.h"
#include "SDKs/Realmc/RealmcIfaceBootupCheckTask.h"
#include "SDKs/Realmc/RealmcIfaceSaveTask.h"
#include "SDKs/Realmc/RealmcIfaceLoadTask.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"   // EA::Thread::ThreadParameters

#include <new>   // placement new -- the impl is constructed in the block CreateInstance allocates.

namespace RealmcIface
{

namespace
{
    // off_832500BC -- the process-wide singleton shared by CreateInstance and
    // Shutdown (ARTIST's global; not a function-local factory cache).
    MemcardInterface* s_pInstance = 0;
}

// @0x82B522D0. Construct the concrete implementation in ARTIST order: base,
// copied GameInfo, uninitialized mutex wrapper, worker pointer, queue, state
// machine, four CardData subobjects, then thread parameters. The body performs
// the native two-phase mutex init, replaces MemcardState's default filter with
// XenonMessageFilter, initializes the queue, creates the game callback processor,
// and finally initializes each E0-stride Xenon state.
MemcardInterfaceImpl::MemcardInterfaceImpl(EA::Thread::ThreadParameters* pThreadParams,
                                           IGameInterface* pGameInterface,
                                           const GameInfo& rGameInfo)
    : MemcardInterface()
    , mGameInfo(rGameInfo.maName, rGameInfo.mThumbnail, rGameInfo.muField4C)
    , mMutex(0, false)
    , mpWorkerThread(0)
    , mMessageQueue()
    , mpCallbackProcessor(0)
    , mMemcardState(&mMutex)
    , mpThreadParams(pThreadParams)
{
    EA::Thread::MutexParameters lMutexParameters(true, 0);
    mMutex.Init(&lMutexParameters);

    void* const lpFilterMemory = RealmcCore::AllocateMem(
        0, sizeof(XenonMessageFilter));
    XenonMessageFilter* const lpFilter = lpFilterMemory
        ? new (lpFilterMemory) XenonMessageFilter(&mMemcardState)
        : 0;
    mMemcardState.SetMessageFilter(lpFilter);

    mMessageQueue.Initialize(-1);

    void* const lpProcessorMemory = RealmcCore::AllocateMem(
        0, sizeof(GameCallbackProcessor));
    mpCallbackProcessor = lpProcessorMemory
        ? new (lpProcessorMemory) GameCallbackProcessor(pGameInterface, &mMessageQueue)
        : 0;

    for (int i = 0; i < 4; ++i)
        XenonUtil::InitState(&maStates[i], mGameInfo.muField4C);
}

// @0x82B52CF0. Explicit shutdown work precedes the normal reverse-order C++
// destruction of the embedded MemcardState, MessageQueue, Mutex and base.
MemcardInterfaceImpl::~MemcardInterfaceImpl()
{
    mMessageQueue.ShutDown();
    CleanupThread();

    if (mpCallbackProcessor)
        delete mpCallbackProcessor;

    for (int i = 0; i < 4; ++i)
        XenonUtil::CloseState(&maStates[i]);
}

// @0x82B52420. Wait for the previous worker, destroy its Thread wrapper, free
// the four-byte EA::Thread::Thread object and clear the member pointer.
void MemcardInterfaceImpl::CleanupThread()
{
    if (!mpWorkerThread)
        return;

    mpWorkerThread->WaitForEnd(EA::Thread::kTimeoutNone, 0);
    mpWorkerThread->~Thread();
    RealmcCore::FreeMemSize(mpWorkerThread, 4);
    mpWorkerThread = 0;
}

// @0x82B52070. Serialize singleton removal with the native mutex, invoke the
// deleting destructor after unlocking, then finalize Realmc's shared objects.
void MemcardInterfaceImpl::Shutdown()
{
    mMutex.Lock();
    MemcardInterface* pOldInstance = s_pInstance;
    s_pInstance = 0;
    mMutex.Unlock();

    if (pOldInstance)
        delete pOldInstance;

    RealmcCore::ObjectManager::Finalize();
}

// @0x82B52480. Drain one initialized message queue entry, return the main task
// id, and when idle consume the current user's device-change event while
// autosave or monitoring is active.
int MemcardInterfaceImpl::Update(int /*liArg*/)
{
    if (mMessageQueue.IsInitialized())
    {
        // The returned temporary, applied through its vtable (0x82B524A4..0x82B524B8).
        mMessageQueue.GetMessage().Apply(mpCallbackProcessor);
    }

    const int liMainTask = mMemcardState.GetMainTask();
    if (liMainTask == 0)
    {
        CleanupThread();

        if (gSignedUserIndex >= 0 &&
            (mMemcardState.GetAutosaveState() || mMemcardState.GetMonitorState() == 1))
        {
            if (!maStates[gSignedUserIndex].mbFieldDA
                && XenonUtil::CheckCardChanged(&maStates[gSignedUserIndex]) == 1)
            {
                maStates[gSignedUserIndex].mbFieldDA = 1;
                if (mMemcardState.GetAutosaveState() || mMemcardState.GetMonitorState() == 1)
                {
                    // Vtable off_821485D0; the processor slot +0x0C is the card-removed handler (0x82B525E8).
                    static MessageCardRemoved sMessageCardRemoved;
                    mMemcardState.SetAutosaveState(false);
                    maStates[gSignedUserIndex].mbFieldD8 = 0;
                    mMemcardState.SetMessage(0, 0x100);
                    static_cast<RealmcCore::IMessageProcessor*>(mpCallbackProcessor)
                        ->ProcessMessage(&sMessageCardRemoved);
                }
            }
        }
    }

    return liMainTask;
}

// @0x82B520E8.
bool MemcardInterfaceImpl::IsResettable()
{
    // Constant on the left: ARTIST keeps the `addi r11,r3,0` before cntlzw (0x82B520FC).
    return 0 == mMemcardState.GetMainTask();
}

// @0x82B52118. This global is shared with XenonUtil::CheckState and the
// content-system helpers; the selected user's per-state +0xD8 byte seeds the
// MemcardState autosave flag.
void MemcardInterfaceImpl::SetSignedUserIndex(int liUserIndex)
{
    gSignedUserIndex = liUserIndex;
    mMemcardState.SetAutosaveState(maStates[liUserIndex].mbFieldD8);
}

// @0x82B52600. Map the UI choice to a Response, then apply it to the held
// message through the game-thread callback processor.
void MemcardInterfaceImpl::MessageDone(int liChoice)
{
    // ARTIST 0x82B5262C..0x82B5266C maps the choice after the allocation, one value at a time.
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(RealmcCore::Response));
    RealmcCore::ResponsePtr(lpMemory
        ? new (lpMemory) RealmcCore::Response(liChoice != 1 ? liChoice != 2 ? liChoice != 3 ? liChoice != 4 ? 0 : 4 : 3 : 2 : 1)
        : 0).Apply(mpCallbackProcessor);
}

// @0x82B52138. The two incoming words pass directly to MemcardState::SetMessage.
void MemcardInterfaceImpl::SetMessageState(int liMode, unsigned int luMask)
{
    mMemcardState.SetMessage(liMode, luMask);
}

// @0x82B52140.
void MemcardInterfaceImpl::SetMonitor(int liState)
{
    mMemcardState.SetMonitorState(liState);
}

// @0x82B52D88. The native byte argument is preserved separately from the
// two integer fields carried by SetActiveCardTask.
void MemcardInterfaceImpl::SetActiveCard(int liField18, int liField24, int liField20)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(SetActiveCardTask));
    SetActiveCardTask* const lpTask = lpMemory
        ? new (lpMemory) SetActiveCardTask(&mMessageQueue, &mMemcardState,
                                          &maStates[gSignedUserIndex], &mGameInfo,
                                          liField18, 0, liField20,
                                          static_cast<u8>(liField24))
        : 0;
    RunAsync(lpTask);
}

// @0x82B52E08. Create the native task, using the currently signed-in user's
// Xenon state, then route it through the shared queue/worker path.
void MemcardInterfaceImpl::CheckCard(int liArg)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(CheckCardTask));
    CheckCardTask* const lpTask = lpMemory
        ? new (lpMemory) CheckCardTask(&mMessageQueue, &mMemcardState,
                                      &maStates[gSignedUserIndex], &mGameInfo,
                                      static_cast<u32>(liArg), 0)
        : 0;
    RunAsync(lpTask);
}

// @0x82B52E90. The native wrapper allocates 0x15C bytes, passes the queue,
// MemcardState, signed user's Xenon state, GameInfo, SaveInfo, count, entries
// and TitleInfo to BootupCheckTask, then submits the task through RunAsync.
void MemcardInterfaceImpl::BootupCheck(const SaveInfo& rSaveInfo, int liNumEntries,
                                      LoadEntryInfo* lpEntries, TitleInfo* lpTitleInfo)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(BootupCheckTask));
    BootupCheckTask* const lpTask = lpMemory
        ? new (lpMemory) BootupCheckTask(&mMessageQueue, &mMemcardState,
                                        &maStates[gSignedUserIndex], &mGameInfo,
                                        rSaveInfo, liNumEntries, lpEntries,
                                        *lpTitleInfo)
        : 0;
    RunAsync(lpTask);
}

// @0x82B52F18. SaveCheckTask takes its own deep copy of the caller's params.
void MemcardInterfaceImpl::SaveCheck(SaveCheckParams* lpParams)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(SaveCheckTask));
    SaveCheckTask* const lpTask = lpMemory
        ? new (lpMemory) SaveCheckTask(&mMessageQueue, &mMemcardState,
                                      &maStates[gSignedUserIndex], &mGameInfo,
                                      *lpParams)
        : 0;
    RunAsync(lpTask);
}

// @0x82B52FA0. Pass the caller's complete flags word into SaveTask; the task
// owns the SaveInfo, TitleInfo and LoadEntryInfo copies as in ARTIST.
void MemcardInterfaceImpl::Save(const SaveInfo& rSaveInfo, int liCount,
                               LoadEntryInfo* lpEntries, int liFlags,
                               TitleInfo* lpTitleInfo)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(SaveTask));
    SaveTask* const lpTask = lpMemory
        ? new (lpMemory) SaveTask(&mMessageQueue, &mMemcardState,
                                  &maStates[gSignedUserIndex], &mGameInfo,
                                  rSaveInfo, liCount, lpEntries, liFlags,
                                  *lpTitleInfo)
        : 0;
    RunAsync(lpTask);
}

// @0x82B53030. SetAutosaveTask owns a deep copy and performs its check through
// IRunnableTask::InvokeSynchronously on the same card-thread state.
void MemcardInterfaceImpl::SetAutosave(int liEnabled, const SaveCheckParams& rParams)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(SetAutosaveTask));
    SetAutosaveTask* const lpTask = lpMemory
        ? new (lpMemory) SetAutosaveTask(&mMessageQueue, &mMemcardState,
                                        &maStates[gSignedUserIndex], &mGameInfo,
                                        liEnabled, rParams)
        : 0;
    RunAsync(lpTask);
}

// @0x82B530A8. Pass the caller's entry name, count, entry array, complete flags
// word and title into LoadTask, then hand the task to the shared RunAsync path.
void MemcardInterfaceImpl::Load(EntryContentName* lpEntryContentName,
                               int liNumEntries, LoadEntryInfo* lpEntries,
                               int liFlags, TitleInfo* lpTitleInfo)
{
    void* const lpMemory = RealmcCore::AllocateMem(0, sizeof(LoadTask));
    LoadTask* const lpTask = lpMemory
        ? new (lpMemory) LoadTask(&mMessageQueue, &mMemcardState,
                                  &maStates[gSignedUserIndex], &mGameInfo,
                                  *lpEntryContentName, liNumEntries, lpEntries,
                                  liFlags, *lpTitleInfo)
        : 0;
    RunAsync(lpTask);
}

// ---------------------------------------------------------------------------
// MemcardInterface::CreateInstance -- the memory-card interface factory /
// singleton accessor:
//   1. install the caller's allocator backend         (GetMemAllocator)
//   2. install the caller's locale template callback   (SetLocaleGetStrCallback)
//   3. pick the worker's EA::Thread::ThreadParameters: the caller's override
//      when non-null, else a module-static default that is default-constructed
//      once and field-configured once with the "realmemcard_xenon" settings.
//   4. bring up the Realmc ObjectManager                (ObjectManager::Initialize())
//   5. lazily construct the single MemcardInterfaceImpl into a 0x528-byte block and
//      cache it; return the cached instance.
// ObjectManager::Initialize() takes no arguments (see RealmcObjectManager.h), so
// the earlier calls' return values are discarded.
// ---------------------------------------------------------------------------
MemcardInterface* MemcardInterface::CreateInstance(const CreateParams* pParams,
                                                   IGameInterface* pGameInterface, const GameInfo& rGameInfo)
{
    // Install the caller's allocator backend and locale template getter.
    RealmcCore::GetMemAllocator(pParams->mpAllocator);
    RealmcCore::Locale::SetLocaleGetStrCallback(pParams->mpfnGetStr);

    // Select the ThreadParameters the memory-card worker thread runs under.
    EA::Thread::ThreadParameters* pThreadParams;
    if (!pParams->mpThreadParams)
    {
        // Module-static default, constructed once and configured once with the
        // memory-card worker's stack size / affinity / name.
        static EA::Thread::ThreadParameters s_defaultParams;
        static bool s_bDefaultConfigured = false;
        if (!s_bDefaultConfigured)
        {
            // ARTIST 0x82B52C70..0x82B52C98 initializes the default parameters.
            s_defaultParams.mbSuspended = false;
            s_defaultParams.mnPriority  = 0;
            s_defaultParams.mnProcessor = -1;
            s_defaultParams.mnStackSize = 0x10000;
            s_defaultParams.mpName      = "realmemcard_xenon";
            s_defaultParams.mpStack     = 0;
            s_bDefaultConfigured = true;
        }
        pThreadParams = &s_defaultParams;
    }
    else
    {
        pThreadParams = pParams->mpThreadParams;
    }

    // Bring up the three persistent Realmc backend objects.
    RealmcCore::ObjectManager::Initialize();

    // Lazily construct the single MemcardInterfaceImpl (the shared native singleton).
    if (!s_pInstance)
    {
        // The raw object storage (0x528 == 1320 bytes, the impl's fixed size) is
        // allocated with a null tag, then the impl is constructed in place.
        void* pMem = RealmcCore::AllocateMem(0, 1320);
        s_pInstance = pMem
                          ? new (pMem) MemcardInterfaceImpl(pThreadParams, pGameInterface, rGameInfo)
                          : 0;
    }
    return s_pInstance;
}

// The task launcher, one out-of-line instance per task type (ARTIST 0x82B526B8..0x82B52B38).
template <class TTask>
void MemcardInterfaceImpl::RunAsync(TTask* pTask)
{
    {
        EA::Thread::AutoMutex lAutoMutex(mMutex);

        if (mMemcardState.GetCurrentTask())
        {
            mMemcardState.PutInStartWaitingQueue(pTask);
            return;
        }

        CleanupThread();
        pTask->Starting();

        void* const lpThreadMemory = RealmcCore::AllocateMem(
            "RealmcCore::Thread", sizeof(EA::Thread::Thread));
        mpWorkerThread = lpThreadMemory
            ? new (lpThreadMemory) EA::Thread::Thread()
            : 0;
    }

    mpWorkerThread->Begin(RealmcCore::ThrFunction<TTask>, pTask, mpThreadParams);
}

} // namespace RealmcIface
