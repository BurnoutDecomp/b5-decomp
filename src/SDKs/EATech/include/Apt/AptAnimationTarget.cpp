// ===========================================================================
// EATech Apt -- AptAnimationTarget class-static data layer.
//
// A small set of FILE-STATIC tables the Apt input/update layer shares across all
// animation targets (X360 globals dword_8324E534..dword_8324E550), plus the
// static accessors over them. Reconstructed from the X360 ARTIST pseudocode/asm
// (SetupStaticData @0x82AE41F0 builds them, CleanupStaticData @0x82AE42A8 frees
// them) via the decompile->verify workflow.
//
// (The per-player analog-stick tables saAStickLeft/Right @unk_8324D750/unk_8324E2D8
// are a follow-on -- their fixed element bound is not yet determined.)
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"
#include "SDKs/EATech/include/Apt/AptTarget.h"   // gpAptTarget (PushNewInst)

#include "SDKs/EATech/include/Apt/AptActionQueue.h"          // AptActionQueueC enqueue/clear/GC
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"    // gAptActionInterpreter runStream/callFunction/Cleanup
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"        // AptValue (GC tag bits + virtuals)
#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"  // AptIntervalTimer::mParams item access
#include "SDKs/EATech/include/Apt/AptCIH.h"                   // AptCIH (queued action / event target)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"           // AptCharacterInst (typed drain reads)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"  // the sprite fields the drains read
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"      // mDisplayList head GC mark walk
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"    // GetCIH (the timer callback's bound clip)
#include "SDKs/EATech/Apt/DogmaAllocator.h"   // DOGMA_PoolManager::Allocate/Deallocate
#include "SDKs/EATech/include/Apt/AptDefine.h" // gpGCPoolManager (off_8324D834, the GC value pool)
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"

#include "SDKs/EATech/include/Apt/Apt.h"   // AptUserFunctions (the gAptFuncs recorder-sink slot)

#include <cstring>   // memset
#include "types.hpp"   // intptr_t (the X360 fastcall `return r3` / array-cookie math)
#include <new>       // placement new (inline-construct the queue / timers / display list)

// The shared Apt fixed-size pool (X360 off_8324D808); defined by the Apt pseudo-data
// layer (same handle AptActionQueue / AptCharacterSpriteInstBase allocate from).
extern DOGMA_PoolManager* gpNonGCPoolManager;   // off_8324D808

// ---------------------------------------------------------------------------
// The Apt input recorder the X360 feeds every accepted input/analog event so a
// session can be replayed. dword_8324E518 is the "recording enabled" flag,
// dword_8324E830 the host-installed record-sink callback invoked as
// fn(pBigEndianRecord, nBytes), and dword_8324D820 the record-tag word stamped
// into the leading dword. All three are DEFINED in AptGlobals.cpp with the
// shipped defaults (recording OFF, sink null -- a host debug facility); the
// byte/halfword reversal AddInput performs is the X360's big-endian record
// serialization (reproduced verbatim).
// ---------------------------------------------------------------------------
extern int  gAptInputRecorderEnabled;                    // dword_8324E518
// The recorder sink is NOT a standalone global: dword_8324E830 == gAptFuncs+0x18,
// the pfnDebugAddSavedInput member of the host user-function table (installed by
// AptAux::ConstructApt). Declared via Apt.h; null-guarded at each use.
extern AptUserFunctions gAptFuncs;                        // dword_8324E818 (CgsAptAux.cpp)
extern u32  gAptInputRecorderTag;                         // dword_8324D820

// The records the sink receives.
struct AptSavedInputRecord
{
    u32 nTick;
};

struct AptSavedInputRecordInput : public AptSavedInputRecord
{
    u32 nInput;
};

// The recorded trigger sample: 24 bytes, the sample behind the input word (0x82ADEB6C..0x82ADEB9C).
struct AptSavedInputRecordAnalog : public AptSavedInputRecordInput
{
    // A constructor: ARTIST keeps the two records of AddAnalogInput in stack slots of their own (0x82ADEB04, 0x82ADEB60).
    AptSavedInputRecordAnalog(const AptAnalogStickInfo& info)
    {
        nTick = gAptInputRecorderTag;
        nInput = 0x0B000000;
        stickInfo = info;
    }

    AptAnalogStickInfo stickInfo;
};

namespace
{
    // X360 globals dword_8324E534..dword_8324E550 (the shared static-data layer).
    int   ssMousePosX             = 0;        // dword_8324E534 -- cursor X fed to AS
    int   ssMousePosY             = 0;        // dword_8324E538 -- cursor Y fed to AS
    AptCIH** spCIHMatrixHelper    = 0;  // dword_8324E53C -- 20 nodes, the ancestors of a mask
    int   snMaxNewMovieClips      = 0;        // dword_8324E540 -- table element count
    void* spNewInsts              = 0;  // off_8324E544   -- new-instance table (4*count)
    int   snNewInstSize           = 0;        // dword_8324E548 -- new-instance fill counter
    void* spDelayedReleaseList    = 0;  // off_8324E54C   -- delayed-release table (4*count)
    int   snDelayedReleaseListSize = 0;       // dword_8324E550 -- delayed-release fill counter
}

// ---- class-static accessors (X360 one-liners over the globals above) -----------
int   AptAnimationTarget::GetXMousePos()             { return ssMousePosX; }              // @0x82AD5F98
int   AptAnimationTarget::GetYMousePos()             { return ssMousePosY; }              // @0x82AD5FA8
int   AptAnimationTarget::GetMaxNewMovieClips()      { return snMaxNewMovieClips; }       // @0x82AD5E90
void* AptAnimationTarget::GetNewInsts()              { return spNewInsts; }               // @0x82AD5EA0
int   AptAnimationTarget::GetNewInstSize()           { return snNewInstSize; }            // @0x82AD5EB0
void* AptAnimationTarget::GetDelayedReleaseList()    { return spDelayedReleaseList; }     // @0x82AD5ED8
int   AptAnimationTarget::GetDelayedReleaseListSize(){ return snDelayedReleaseListSize; } // @0x82AD5EE8
AptCIH** AptAnimationTarget::GetCIHMatrixHelper()    { return spCIHMatrixHelper; }        // @0x82AD5EF8

// DecNewInstSize @0x82AD5EC0 -- despite the name, hands out the next new-instance
// index and POST-INCREMENTS the fill counter (returns the pre-increment value).
int   AptAnimationTarget::DecNewInstSize()           { return snNewInstSize++; }

// PushNewInst -- the guarded form of the two console new-instance stores
// (`v = 4 * dword_8324E548++; *(off_8324E544 + v) = node;`, inlined at
// instantiateCharacter @0x82B061D0 and AddToDisplayList @0x82B08D28). The console
// stores unguarded because its table is sized by the same max-new-movie-clips count
// that bounds a console frame's placements; on the host the crash-nav map's icon
// clips place far more nodes in one frame than SetupStaticData's table holds, and the
// unguarded store walked straight off the end of the pooled array. Returns true only
// when the node was actually queued -- the caller owes an AddRef exactly then, because
// TickNewInsts' matching Release only runs for entries that are in the table.
//
// FULL-TABLE BEHAVIOUR = FLUSH, NOT DROP (restored 2026-08-29 after a git-checkout
// revert replaced this with a bare `return false`). The console's OWN idiom for the
// SIBLING table is a flush, not a drop: AptAnimationTarget::AddToRemList @0x82AEE3F8
// does `if (snDelayedReleaseListSize >= snMaxNewMovieClips) CleanRemList();` and then
// stores unconditionally -- the call is visible in the export as CleanRemList's
// (@0x82AEAB08) xref_to at 0x82AEE418, i.e. +0x20 into AddToRemList, ahead of the
// slot scan and the store (that reconstruction is AptAnimationTargetAddToRemList
// below). TickNewInsts @0x82B0C8E0 is CleanRemList's exact structural twin for the
// new-instance table -- static, drains every entry, resets the fill counter to 0 --
// so the same "full -> drain -> store" shape is the console-faithful response here.
//
// The one thing the console idiom cannot express is RE-ENTRANCY: TickNewInsts ticks
// the queued CIHs (AptCIH::tick), and a tick can run AS that reaches
// instantiateCharacter -> PushNewInst again. A nested call must not drain the table
// the outer TickNewInsts is mid-walk over (it would Release entries the outer loop
// still holds indices into), so the nested call takes the honest drop instead.
// After a successful flush the capacity is re-tested and false is returned only if
// the table is STILL full -- so the AddRef-only-when-queued contract at both call
// sites (instantiateCharacter / AddToDisplayList) stays exact.
//
// Measured on the crash-nav map (the case that motivated the guard): the capacity
// path fires exactly once per map open, with drops == 0.
//
namespace
{
    // Re-entrancy latch for the capacity flush below (module-static, single-threaded
    // Apt update; the Apt player has no concurrent director tick).
    bool sbInPushNewInstFlush = false;
}

bool AptAnimationTarget::PushNewInst(void* pNode)
{
    if (spNewInsts == 0)
        return false;

    if (snNewInstSize >= snMaxNewMovieClips)
    {
        if (sbInPushNewInstFlush)
            return false;   // nested inside a flush: never drain the table being walked

        sbInPushNewInstFlush = true;
        GetTargetSim()->GetAnimationTarget()->TickNewInsts();   // the AddToRemList/CleanRemList idiom
        sbInPushNewInstFlush = false;

        if (snNewInstSize >= snMaxNewMovieClips)
            return false;   // still full after the flush -- caller owes no AddRef
    }

    static_cast<void**>(spNewInsts)[snNewInstSize++] = pNode;
    return true;
}

// ARTIST 0x82AE41F0. Allocate the shared tables using the configured frame limit.
void AptAnimationTarget::SetupStaticData(const AptInitParmsT& rParms)
{
    spCIHMatrixHelper = static_cast<AptCIH**>(gpNonGCPoolManager->Allocate(20 * sizeof(AptCIH*)));
    memset(spCIHMatrixHelper, 0, 20 * sizeof(AptCIH*));

    snMaxNewMovieClips = rParms.iMaxNewMovieClipsPerFrame;
    spNewInsts = gpNonGCPoolManager->Allocate(sizeof(void*) * rParms.iMaxNewMovieClipsPerFrame);
    spDelayedReleaseList = gpNonGCPoolManager->Allocate(sizeof(void*) * rParms.iMaxNewMovieClipsPerFrame);
    memset(spDelayedReleaseList, 0, sizeof(void*) * rParms.iMaxNewMovieClipsPerFrame);
    snNewInstSize = 0;
    snDelayedReleaseListSize = 0;
}

// CleanupStaticData @0x82AE42A8 -- free the three tables SetupStaticData built.
void AptAnimationTarget::CleanupStaticData()
{
    gpNonGCPoolManager->Deallocate(spNewInsts, sizeof(void*) * snMaxNewMovieClips);           // native-8 stride (see SetupStaticData)
    gpNonGCPoolManager->Deallocate(spDelayedReleaseList, sizeof(void*) * snMaxNewMovieClips); // native-8 stride
    gpNonGCPoolManager->Deallocate(spCIHMatrixHelper, 20 * sizeof(AptCIH*));
}

// ===========================================================================
// Per-frame input pump (the queued-input ring at mnQueuedInputsCount/mpQueuedInputs).
// ===========================================================================

// AddInput @0x82AD93B0 -- append one packed input event to the queued-input ring; false when the ring is full
// (AddAnalogInput tests the result as a bool, 0x82ADEBDC). While a session is recorded the event also goes to the
// host's sink as { tick, input }, the input in little-endian order.
bool AptAnimationTarget::AddInput(unsigned int nPackedInput)
{
    if (mnQueuedInputsCount >= mnQueuedInputsCap)
        return false;

    mpQueuedInputs[mnQueuedInputsCount] = nPackedInput;
    ++mnQueuedInputsCount;

    if (gAptInputRecorderEnabled)
    {
        AptSavedInputRecordInput record;
        record.nTick = gAptInputRecorderTag;

        // The byte pairs, then the pair of halves (0x82AD9410..0x82AD9488).
        unsigned int nInput = nPackedInput;
        char* pBytes = reinterpret_cast<char*>(&nInput);
        for (int i = 0; i < 4; i += 2)
        {
            pBytes[i]     ^= pBytes[i + 1];
            pBytes[i + 1] ^= pBytes[i];
            pBytes[i]     ^= pBytes[i + 1];
        }
        s16* pHalves = reinterpret_cast<s16*>(&nInput);
        for (int i = 0; i < 2; i += 2)
        {
            pHalves[i]     ^= pHalves[i + 1];
            pHalves[i + 1] ^= pHalves[i];
            pHalves[i]     ^= pHalves[i + 1];
        }

        record.nInput = nInput;
        gAptFuncs.pfnDebugAddSavedInput(&record, sizeof(record));
    }
    return true;
}

// ProcessAptInput @0x82B01F78 -- decode one packed input word and run it through the
// input set then the listener set. The word packs: event-id in bits [31..17], a 7-bit
// code in bits [16..10] and an 8-bit sub field in bits [9..2].
void AptAnimationTarget::ProcessAptInput(unsigned int nPackedInput, int bFirstThisFrame)
{
    const int nEventId = (int)(nPackedInput >> 17);          // srwi 17
    const int nCode    = (int)((nPackedInput >> 10) & 0x7F); // extrwi 7,15
    const int nSub     = (int)((nPackedInput >> 2) & 0xFF);  // extrwi 8,22

    ProcessInputSet(nEventId, nCode, nPackedInput, nSub, bFirstThisFrame);
    ProcessListenerEvents(nEventId, nCode, (int)nPackedInput, nSub);
}

// ProcessInputs @0x82B01FD0 -- drain the queued-input ring this frame: dispatch each
// packed event (the first event of the frame flagged), then reset the fill counter.
void AptAnimationTarget::ProcessInputs()
{
    int nIndex = 0;   // v2/r30: 0-based event ordinal (drives the "first this frame" flag)
    if ((int)mnQueuedInputsCount > 0)
    {
        do
        {
            // bFirstThisFrame == (v2++ == 0); the X360 forms it via cntlzw/extrwi.
            ProcessAptInput(mpQueuedInputs[nIndex], nIndex == 0 ? 1 : 0);
            ++nIndex;
        }
        while (nIndex < (int)mnQueuedInputsCount);
    }
    mnQueuedInputsCount = 0;
}


// ===========================================================================
//  The timer / listener / GC / queue machinery (ctor/dtor + per-frame drains +
//  GC mark passes + event dispatch). All bodies below are reconstructed from
//  BURNOUT_X360_ARTIST.XEX (no DWARF for this TU). Where a callee is itself un-homed (the
//  interpreter execution core, the GC pool helper, the input-set Set sub-object ctor/dtor helpers,
//  a few module statics) it is declared as an extern WITH a // FLAG, per the project's
//  un-homed-callee rule.
// ===========================================================================

// The None/undefined sentinel value the input-event slots + interval-timer
// "no explicit context" fields are seeded to (X360 off_8324D814). Shared, GC-owned.
extern AptValue* gpUndefinedValue;   // off_8324D814

// ---------------------------------------------------------------------------
// AptValueSet constructor @0x82AE15F8 (AptValue*) / 0x82AE1708 (AptCIH*): a zeroed slot table of nCapacity pointers.
// ---------------------------------------------------------------------------
template <class T>
AptValueSet<T>::AptValueSet(int nCapacity)
{
    mnCapacity = static_cast<u16>(nCapacity);
    if (mnCapacity == 0)
    {
        mnCount  = 0;
        mppSlots = 0;
    }
    else
    {
        mppSlots = static_cast<T*>(gpNonGCPoolManager->Allocate(sizeof(T) * mnCapacity));
        mnCount  = 0;
        memset(mppSlots, 0, sizeof(T) * mnCapacity);
    }
}

// ---------------------------------------------------------------------------
// AptValueSet destructor @0x82AE1670 (AptValue*) / 0x82AE1780 (AptCIH*): Release each live
// slot, stopping once the live count is used up, then free the slot table.
// ---------------------------------------------------------------------------
template <class T>
AptValueSet<T>::~AptValueSet()
{
    int nLive = mnCount;
    for (int i = 0; i < mnCapacity; ++i)
    {
        if (mppSlots[i] != 0)
        {
            mppSlots[i]->Release();
            if (--nLive == 0)
                break;
        }
    }
    if (mppSlots != 0)
        gpNonGCPoolManager->Deallocate(mppSlots, sizeof(T) * mnCapacity);
}

// ---------------------------------------------------------------------------
// ARTIST 0x82ADBCE0 (one body for both element types): the probe starts at the new live count and wraps past the capacity.
template <class T>
void AptValueSet<T>::add(T pValue)
{
    int nSlot = ++mnCount;
    while (mppSlots[nSlot] != 0)
    {
        if (nSlot >= mnCapacity)
            nSlot = -1;
        ++nSlot;
    }
    mppSlots[nSlot] = pValue;
    pValue->AddRef();
}

// ---------------------------------------------------------------------------
// AptValueSet::remove -- the shared set remove: empty (count 0) -> false;
// linear-scan the slots (bound = capacity) for pValue; on a hit decrement the count,
// Release the slot's value and null the slot. True iff one was removed.
// ---------------------------------------------------------------------------

template <class T>
static inline int RemoveValueFromSet(AptValueSet<T>* pSet, T pValue)
{
    if (pSet->mnCount == 0)
        return 0;

    int i;
    for (i = 0; i < pSet->mnCapacity && pSet->mppSlots[i] != pValue; ++i)
    {
    }
    if (i < pSet->mnCapacity)
    {
        --pSet->mnCount;
        pSet->mppSlots[i]->Release();
        pSet->mppSlots[i] = 0;
        return 1;
    }
    return 0;
}

template <>
int AptValueSet<AptValue*>::remove(AptValue* pValue)
{
    return RemoveValueFromSet(this, pValue);
}

template <>
int AptValueSet<AptCIH*>::remove(AptCIH* pValue)
{
    return RemoveValueFromSet(this, pValue);
}


template void AptValueSet<AptValue*>::add(AptValue*);
template void AptValueSet<AptCIH*>::add(AptCIH*);

// ---------------------------------------------------------------------------
// AptAnimationTarget::AddToRemList -- queue a
// CIH on the shared delayed-release table:
//   * a node already queued (the InRemList flag, ARTIST mFlagsA 0x04000000) is a no-op;
//   * a full table (size >= the table element count) flushes via CleanRemList;
//   * find the first FREE (null) slot within the current fill run (else append);
//   * AddRef the node, mark it queued (InRemList), store it; appending bumps the fill.
// ARTIST 0x82AEE418 uses the director's shared removal list and static cleanup.
// ---------------------------------------------------------------------------
// ARTIST records the in-removal-list flag at 0x82AEE42C.
void AptAnimationTarget::AddToRemList(AptCIH* pItem)
{
    if (pItem->GetInRemList())                        // ARTIST lwz 0xC(r30); extrwi 1,5
        return;                                       // already queued

    if (snDelayedReleaseListSize >= snMaxNewMovieClips)   // dword_8324E550 >= dword_8324E540
        CleanRemList();

    // First free (null) slot within the fill run, else the append position.
    int liSlot = 0;
    if (snDelayedReleaseListSize > 0)
    {
        AptValue** const lppList = static_cast<AptValue**>(spDelayedReleaseList);
        while (liSlot < snDelayedReleaseListSize && lppList[liSlot] != 0)
            ++liSlot;
    }

    pItem->AddRef();                                  // vtbl[0]
    pItem->SetInRemList(true);                        // ARTIST oris 0x400
    static_cast<AptValue**>(spDelayedReleaseList)[liSlot] = static_cast<AptValue*>(pItem);
    if (liSlot == snDelayedReleaseListSize)
        ++snDelayedReleaseListSize;                   // appended past the fill run
}

void ReplaceReferences(AptValue* pOld, AptValue* pNew, AptValue** ppTable, int nCount);   // @0x82AE4DF0 (AptLinker.cpp)

// AptCIH::tick and AptCIH::queueClipEvents are called directly as members
// (AptCIH.h is included above; bodies in AptCIHBehaviour.cpp).

// The listener events: the event mask and the StringPool name of its handler (ARTIST 0x82F7334C).
struct AptListenerEventDescriptor
{
    int nEventMask;
    int nNameIndex;
};
static AptListenerEventDescriptor saListenerEvents[6] =
{
    { 0x00000080, 0x3A }, { 0x00000040, 0x39 }, { 0x00000010, 0x3C }, { 0x00000020, 0x3E },
    { 0x00000008, 0x3D }, { 0x00080000, 0x3F },
};

// The last analog sample of each controller (the packed input carries the controller number plus 2).
AptAnalogStickInfo AptAnimationTarget::saATriggers[10];     // 0x8324E200
AptAnalogStickInfo AptAnimationTarget::saAStickLeft[10];    // 0x8324D750
AptAnalogStickInfo AptAnimationTarget::saAStickRight[10];   // 0x8324E2D8

// ---------------------------------------------------------------------------
// The interpreter VM singleton: the per-frame action / timer drains run their
// action streams + function calls through the global AptActionInterpreter (X360
// &dword_8324E760, DEFINED in AptGlobals.cpp; class homed in
// AptActionInterpreter.cpp). Its operand stack lives at +0x00 (mOperandStack.mnTop/
// mOperandStack.mnCapacity/mOperandStack.mppItems) and its CIH/target stack at +0x24 (thisStack.mnTop/
// thisStack.mnCapacity/thisStack.mppItems) -- both AptValueVector-shaped {count,capacity,
// array} triples, which the X360 pops via AptValueVector::pop(). The "current
// event id" scratch field the drains stamp before a run is at +0x48 (mnInput ==
// dword_8324E7A8; B4 'input').
// ---------------------------------------------------------------------------
extern AptActionInterpreter gAptActionInterpreter;   // &dword_8324E760

// The "parse-arg scratch heap" IS the AS register-block window (off_8324E3D0 /
// dword_8324E3D4 == AptScriptFunctionBase::spRegBlockCurrentFrameBase /
// snRegBlockCurrentFrameCount, the PS3-authoritative names): each run pushes a fresh
// window (PushStaticData) and CleanupAfterExecution pops it back (PopStaticData).
// The old gAptParseArgHeapPtr/Count duplicate globals are retired.

// _AptGetAnimationAtLevel @0x82B00788 -- the root AptCIH-at-level resolver RunActions
// uses when the queued action's CIH is itself a level (type tag 0x25). Homed in
// AptCharacterHelper.cpp; CANONICAL return reconciled to AptCIH* (the reinterpret_cast
// <AptValue*> call site below is unaffected).
struct AptCIH;
extern AptCIH* _AptGetAnimationAtLevel(int nLevel);

// ---------------------------------------------------------------------------
// ctor @ 0x82AFF648
// ---------------------------------------------------------------------------
AptAnimationTarget::AptAnimationTarget(const AptTargetInitParams* pParams)
    : mnNumIntervalTimers(pParams->iMaxIntervalFunctions)      // a1[1] = *a2
    , mnQueuedInputsCap(pParams->iMaxQueuedInputs)             // a1[2] = a2[1]
    , mListenerSet(pParams->iListenerSetSize)                     // +0x10, params[2]
    , mInputSet(pParams->iInputSetSize)                           // +0x18, params[3]
{

    mpActionQueue       = new AptActionQueueC(pParams->iActionPoolSize);
    mpIntervalTimers    = new AptIntervalTimer[mnNumIntervalTimers];
    mpQueuedInputs      = static_cast<u32*>(gpNonGCPoolManager->Allocate(sizeof(u32) * mnQueuedInputsCap));
    mnQueuedInputsCount = 0;
    mpInputMask         = 0;

    mpDragMC           = gpUndefinedValue;
    mpOnPressObject    = gpUndefinedValue;
    mpOnRollOverObject = gpUndefinedValue;
    mpTopMostSprite    = gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// MakeAptAnimationTarget -- the AptAnimationTarget::AptAnimationTarget ctor wrapped
// as the AptTarget::AptTarget factory (the AptTarget ctor pool-allocates the 88-byte
// director block, then constructs it). The X360 ctor (@0x82AFF648, exported as
// AptAnimationTarget::AptAnimationTarget) returns `this`; this wrapper placement-
// constructs over pMem and returns the director. pParams is the owning AptTarget's
// AptTargetInitParams block, which the ctor reads.
// ---------------------------------------------------------------------------
AptAnimationTarget* MakeAptAnimationTarget(void* pMem, const AptTargetInitParams* pParams)
{
    return ::new (pMem) AptAnimationTarget(pParams);   // ctor returns `this`
}

// ---------------------------------------------------------------------------
// dtor @ 0x82AFF790
// ---------------------------------------------------------------------------
AptAnimationTarget::~AptAnimationTarget()
{
    gpNonGCPoolManager->Deallocate(mpQueuedInputs, sizeof(u32) * mnQueuedInputsCap);
    delete[] mpIntervalTimers;
    delete mpActionQueue;

    // The members follow in reverse order: ~AptDisplayList (+0x20), the input set's destructor
    // (+0x18, 0x82AE1780), the listener set's (+0x10, 0x82AE1670).
}

// ---------------------------------------------------------------------------
// PreDestroy @ 0x82AFE420
//   Release every armed interval timer and every listener, then the root display list.
// ---------------------------------------------------------------------------
void AptAnimationTarget::PreDestroy()
{
    for (int i = 0; i < mnNumIntervalTimers; ++i)
    {
        if (mpIntervalTimers[i].mpActiveValue)
        {
            mpIntervalTimers[i].mpCBFunction->Release();
            if (mpIntervalTimers[i].mpContext)
                mpIntervalTimers[i].mpContext->Release();
            for (int j = 0; j < mpIntervalTimers[i].mParams.mnTop; ++j)
                mpIntervalTimers[i].CleanParams();
            mpIntervalTimers[i].mpActiveValue = 0;
        }
    }

    for (int i = 0; i < mListenerSet.mnCapacity; ++i)
    {
        if (mListenerSet.mppSlots[i])
        {
            mListenerSet.mppSlots[i]->Release();
            mListenerSet.mppSlots[i] = 0;
        }
    }

    mDisplayList.PreDestroy();
}

// ===========================================================================
//  Deferred-action queue thunks (each tail-jumps into mpActionQueue) @0x82ADC608..
// ===========================================================================
void AptAnimationTarget::AddActionBack(AptActionBlock* pActionBlock, AptCIH* pCIH, s32 iContext)
{
    mpActionQueue->AddActionBack(pActionBlock, pCIH, iContext);
}

void AptAnimationTarget::AddActionFront(AptActionBlock* pActionBlock, AptCIH* pCIH, s32 iContext)
{
    mpActionQueue->AddActionFront(pActionBlock, pCIH, iContext);
}

void AptAnimationTarget::AddFunctionBack(AptCIH* pContext, AptValue* pFuncDef,
                                              s32 nParams, s32 iInput)
{
    mpActionQueue->AddFunctionBack(pContext, pFuncDef, nParams, iInput);
}

void AptAnimationTarget::AddFunctionFront(AptCIH* pContext, AptValue* pFuncDef,
                                               s32 nParams, s32 iInput)
{
    mpActionQueue->AddFunctionFront(pContext, pFuncDef, nParams, iInput);
}

// ---------------------------------------------------------------------------
// RemoveTimerFunctions @ 0x82AE4320
//   Release every armed timer whose callback is a script function bound to pContext's character instance, or to a
//   clip that has none any more.
// ---------------------------------------------------------------------------
void AptAnimationTarget::RemoveTimerFunctions(AptCIH* pContext)
{
    for (int i = 0; i < mnNumIntervalTimers; ++i)
    {
        if (mpIntervalTimers[i].mpActiveValue && pContext->GetCharacterInst()
            && mpIntervalTimers[i].mpCBFunction->isScriptFunction())
        {
            AptCIH* pFuncCIH = static_cast<AptCIH*>(
                static_cast<AptScriptFunctionBase*>(mpIntervalTimers[i].mpCBFunction)->GetCIH());
            if (!pFuncCIH->GetCharacterInst() || pFuncCIH->GetCharacterInst() == pContext->GetCharacterInst())
            {
                mpIntervalTimers[i].mpCBFunction->Release();
                if (mpIntervalTimers[i].mpContext)
                    mpIntervalTimers[i].mpContext->Release();
                mpIntervalTimers[i].CleanParams();
                mpIntervalTimers[i].mpActiveValue = 0;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// TickNewInsts @ 0x82B0C8E0
//   Tick + release every entry on the shared "new instance" table (CIHs created this
//   frame), then clear the table. Operates entirely on the module statics.
// ---------------------------------------------------------------------------
// ARTIST records the sprite or custom-control predicate at 0x82B0C940.
void AptAnimationTarget::TickNewInsts()
{
    // Tick and Release can change the table. ARTIST reloads it at 0x82B0C958 and 0x82B0C97C.
    for (int liIndex = 0; liIndex < snNewInstSize; ++liIndex)
    {
        if (!static_cast<AptCIH**>(spNewInsts)[liIndex])
            continue;

        AptCIH* pCIH = static_cast<AptCIH**>(spNewInsts)[liIndex];
        AptCharacterInst* pInst = pCIH->GetCharacterInst();
        const int nType = pInst->GetTypeTag();
        const bool bTicksOnCreation = nType == 5 || nType == 16;
        if (bTicksOnCreation && static_cast<AptCharacterSpriteInstBase*>(pInst)->mnGotoFrame == -1)
            pCIH->tick();

        if (static_cast<AptCIH**>(spNewInsts)[liIndex])
            static_cast<AptCIH**>(spNewInsts)[liIndex]->Release();
        static_cast<AptCIH**>(spNewInsts)[liIndex] = 0;
    }
    snNewInstSize = 0;
}

// ---------------------------------------------------------------------------
// CleanRemList @ 0x82AEAB08
//   Flush the shared delayed-release list. A clip still referenced elsewhere is torn down; when references remain
//   after that it is kept for the second pass, which drops them from every live value and deletes it.
// ---------------------------------------------------------------------------
void AptAnimationTarget::CleanRemList()
{
    int nKept = 0;
    for (int i = 0; i < snDelayedReleaseListSize; ++i)
    {
        AptCIH* pCIH = static_cast<AptCIH**>(spDelayedReleaseList)[i];
        static_cast<AptCIH**>(spDelayedReleaseList)[i] = 0;

        if (pCIH && pCIH->isCIH(true) && pCIH->mInstanceFlags.mbCIHState != 1 && !pCIH->isNone())
        {
            if (pCIH->getRefCount() > 1)
            {
                pCIH->PreDestroy();
                pCIH->DestroyGCPointers();
                if (pCIH->isCIH(true))
                {
                    if (pCIH->getRefCount() != 1)
                        static_cast<AptCIH**>(spDelayedReleaseList)[nKept++] = pCIH;
                    else
                        pCIH->Release();
                }
            }
            else if (pCIH->getRefCount() == 1)
            {
                pCIH->Release();
            }
        }
    }

    if (nKept > 0)
    {
        AptValue** ppValues = gpGCPoolManager->GetAllAllocatedAptValues();
        const int  nValues  = gpGCPoolManager->mnItemsAllocated;

        for (int i = 0; i < nKept; ++i)
        {
            AptCIH* pCIH = static_cast<AptCIH**>(spDelayedReleaseList)[i];
            static_cast<AptCIH**>(spDelayedReleaseList)[i] = 0;
            ReplaceReferences(pCIH, 0, ppValues, nValues);
            if (pCIH->getRefCount() == 1)
                pCIH->Release();
            else
                pCIH->ForceDelete();
        }

        gpGCPoolManager->ReleaseAllocatedAptValuesArray(ppValues, nValues);
    }

    snDelayedReleaseListSize = 0;
}

// ---------------------------------------------------------------------------
// RegisterReferences @ 0x82ADEC00 -- the GC mark walk over every value the target and the shared tables hold.
// The callback is reloaded for each call (0x82ADEC74, 0x82ADECCC, ..).
// ---------------------------------------------------------------------------
void AptAnimationTarget::RegisterReferences()
{
    if (mpInputMask)
        AptValue::sReferenceRegistrationCb(0, mpInputMask, "AptAnimationTarget::mpInputMask", 1);

    for (int i = 0; i < snNewInstSize; ++i)
    {
        if (static_cast<AptValue**>(spNewInsts)[i])
            AptValue::sReferenceRegistrationCb(0, static_cast<AptValue**>(spNewInsts)[i],
                                               "AptAnimationTarget::mapNewInsts", 1);
    }

    const int nListeners = mListenerSet.mnCapacity;
    for (int i = 0; i < nListeners; ++i)
    {
        if (mListenerSet.mppSlots[i])
            AptValue::sReferenceRegistrationCb(0, mListenerSet.mppSlots[i],
                                               "AptAnimationTarget::mListenerSet.aElements", 0);
    }

    const int nInputs = mInputSet.mnCapacity;
    for (int i = 0; i < nInputs; ++i)
    {
        if (mInputSet.mppSlots[i])
            AptValue::sReferenceRegistrationCb(0, reinterpret_cast<AptValue*&>(mInputSet.mppSlots[i]),
                                               "AptAnimationTarget::inputSet.aElements", 0);
    }

    if (mDisplayList.mpHead)
        mDisplayList.AsState()->RegisterReferences(0);

    mpActionQueue->RegisterReferences();

    for (int i = 0; i < mnNumIntervalTimers; ++i)
    {
        if (mpIntervalTimers[i].mpActiveValue)
        {
            AptValue::sReferenceRegistrationCb(0, mpIntervalTimers[i].mpCBFunction,
                                               "AptAnimationTarget::maIntervalTimers[i].pCBFunction", 0);
            AptValue::sReferenceRegistrationCb(0, mpIntervalTimers[i].mpContext,
                                               "AptAnimationTarget::maIntervalTimers[i].pContext", 0);

            const int nParams = mpIntervalTimers[i].mParams.size();
            for (int j = 0; j < nParams; ++j)
            {
                AptValue* pParam = mpIntervalTimers[i].mParams.at(j);
                AptValue::sReferenceRegistrationCb(0, pParam, "AptAnimationTarget::maIntervalTimers[i].pParams", 0);
            }
        }
    }

    for (int i = 0; i < snDelayedReleaseListSize; ++i)
    {
        AptValue* pValue = static_cast<AptValue**>(spDelayedReleaseList)[i];
        if (pValue)
            AptValue::sReferenceRegistrationCb(0, pValue, "apDelayedReleaseList[i]", 0);
    }
}

// ---------------------------------------------------------------------------
// RemoveCIHReferences @ 0x82ADEEA0 -- the same walk while ReplaceReferences has its callback installed. A timer's
// callback and context pass their own references on; a parameter the callback replaced becomes undefined.
// ---------------------------------------------------------------------------
void AptAnimationTarget::RemoveCIHReferences()
{
    if (mpInputMask)
        AptValue::sReferenceRegistrationCb(0, mpInputMask, "AptAnimationTarget::mpInputMask", 1);

    for (int i = 0; i < snNewInstSize; ++i)
    {
        if (static_cast<AptValue**>(spNewInsts)[i])
            AptValue::sReferenceRegistrationCb(0, static_cast<AptValue**>(spNewInsts)[i], "mapNewInsts Element", 0);
    }

    const int nListeners = mListenerSet.mnCapacity;
    for (int i = 0; i < nListeners; ++i)
    {
        if (mListenerSet.mppSlots[i])
            AptValue::sReferenceRegistrationCb(0, mListenerSet.mppSlots[i], "mListenerSet Element", 0);
    }

    const int nInputs = mInputSet.mnCapacity;
    for (int i = 0; i < nInputs; ++i)
    {
        if (mInputSet.mppSlots[i])
            AptValue::sReferenceRegistrationCb(0, reinterpret_cast<AptValue*&>(mInputSet.mppSlots[i]),
                                               "inputSet Element", 0);
    }

    for (int i = 0; i < mnNumIntervalTimers; ++i)
    {
        AptIntervalTimer* pTimer = &mpIntervalTimers[i];
        if (pTimer->mpActiveValue)
        {
            mpIntervalTimers[i].mpCBFunction->RegisterReferences();
            mpIntervalTimers[i].mpContext->RegisterReferences();

            const int nParams = mpIntervalTimers[i].mParams.size();
            for (int j = 0; j < nParams; ++j)
            {
                AptValue* pParam = mpIntervalTimers[i].mParams.at(j);
                if (pParam)
                    AptValue::sReferenceRegistrationCb(0, pParam, "IntervalTimerParam", 0);
                if (pParam != mpIntervalTimers[i].mParams.at(j))
                    mpIntervalTimers[i].mParams.set(j, gpUndefinedValue);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// AddListenerToQueue @ 0x82B01C88
//   Queue a call of each handler (onKeyDown, ..) the listener has for an event of nEventMask. A clip answers with
//   its clip events or its prototype chain, any other object with its own hash or its prototype's. A handler that
//   belongs to another clip is duplicated for the listener first and keeps that clip as its parent animation.
// ---------------------------------------------------------------------------
void AptAnimationTarget::AddListenerToQueue(AptValue* pListener, int nEventMask, int nPacked)
{
    if (pListener->isCIH() && !static_cast<AptCIH*>(pListener)->HasEvent(nEventMask))
        return;

    AptNativeHash* pHash = pListener->GetNativeHashVirtual();
    if (!pListener->isCIH() && !pHash->HasEventHandler(nEventMask) && pHash->Get__Proto__()
        && !pHash->Get__Proto__()->GetNativeHashVirtual()->HasEventHandler(nEventMask))
        return;

    for (int i = 0; i < 6; ++i)
    {
        if (saListenerEvents[i].nEventMask & nEventMask)
        {
            AptValue* pChild = pListener->findChild(StringPool::GetString(saListenerEvents[i].nNameIndex), 0);
            if (pChild && pChild->getIsDefined() && pChild->isScriptFunction())
            {
                AptScriptFunctionBase* pFunction = static_cast<AptScriptFunctionBase*>(pChild);
                AptValue* pCIH = pFunction->GetCIH();
                if (pCIH != pListener)
                {
                    pFunction = pFunction->Duplicate(pListener);
                    static_cast<AptCIH*>(pFunction->GetParentAnim())->DecZombieCount();
                    pFunction->GetParentAnim()->Release();
                    pFunction->SetParentAnim(pCIH);
                    static_cast<AptCIH*>(pFunction->GetParentAnim())->IncZombieCount();
                    pFunction->GetParentAnim()->AddRef();
                    pFunction->setGCRoot(1);
                }
                AddFunctionBack(static_cast<AptCIH*>(pListener), pFunction, pFunction->GetNumArguments(), nPacked);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// AddAnalogInput @ 0x82ADEA28
//   Store one analog sample in the player's table. A stick sample is also queued as an input; a trigger sample is
//   only recorded, behind a 0x0B000000 tag, while a session is recorded.
// ---------------------------------------------------------------------------
void AptAnimationTarget::AddAnalogInput(AptAnalogStickInfo stickInfo)
{
    bool bAddInput = false;

    switch (stickInfo.nSide)
    {
    case 0x1F5:
        saAStickLeft[stickInfo.nController] = stickInfo;
        bAddInput = true;
        break;

    case 0x1F6:
        saAStickRight[stickInfo.nController] = stickInfo;
        bAddInput = true;
        break;

    case 0x135:
        saATriggers[stickInfo.nController].fYAxisValue = stickInfo.fYAxisValue;
        saATriggers[stickInfo.nController].fXAxisValue = 0.0f;
        if (stickInfo.fYAxisValue != 0.0f && gAptInputRecorderEnabled)
        {
            AptSavedInputRecordAnalog record(stickInfo);
            gAptFuncs.pfnDebugAddSavedInput(&record, sizeof(record));
        }
        break;

    case 0x134:
        if (stickInfo.fXAxisValue != 0.0f)
        {
            saATriggers[stickInfo.nController].fXAxisValue = stickInfo.fXAxisValue;
            saATriggers[stickInfo.nController].fYAxisValue = 0.0f;
            if (gAptInputRecorderEnabled)
            {
                AptSavedInputRecordAnalog record(stickInfo);
                gAptFuncs.pfnDebugAddSavedInput(&record, sizeof(record));
            }
        }
        break;
    }

    if (bAddInput)
    {
        // The word is packed in two steps (0x82ADEBC0..0x82ADEBC8).
        unsigned int nPackedInput = (stickInfo.nSide << 15) | stickInfo.nController;
        nPackedInput = (nPackedInput << 2) | 1;
        const bool bAdded = AddInput(nPackedInput);
        if (gAptInputRecorderEnabled && bAdded)
            gAptFuncs.pfnDebugAddSavedInput(reinterpret_cast<AptSavedInputRecord*>(&stickInfo), sizeof(stickInfo));
    }
}

// ---------------------------------------------------------------------------
// ProcessInputSet @ 0x82AF4478
//   Give one input to every clip of the input set that is not outside the input mask: state 0 raises clip event 0x40
//   and, for anything but a stick, once per input 0x20000; state 1 raises 0x80.
// ---------------------------------------------------------------------------
void AptAnimationTarget::ProcessInputSet(int /*nEventId*/, int nCode, unsigned int nPacked, int /*nSub*/,
                                         int /*bFirstThisFrame*/)
{
    bool bHandled    = false;
    int  nDispatched = 0;

    for (int i = 0; i < mInputSet.mnCapacity; ++i)
    {
        if (nDispatched == mInputSet.mnCount)
            break;
        if (mInputSet.mppSlots[i])
        {
            if (IsMaskedFromInput(mInputSet.mppSlots[i]))
                continue;

            AptCIH* pCIH = mInputSet.mppSlots[i];

            switch (nCode)
            {
            case 0:
                if ((nPacked & 3) == 1 && ((nPacked >> 17) == 0x1F6 || (nPacked >> 17) == 0x1F5))
                {
                    pCIH->queueClipEvents(0x40, nPacked, 0);
                }
                else if ((nPacked & 3) == 1)
                {
                    pCIH->queueClipEvents(0x40, nPacked, 0);
                    if (!bHandled)
                        bHandled = pCIH->queueClipEvents(0x20000, nPacked, 1);
                }
                break;

            case 1:
                if ((nPacked & 3) == 1)
                    pCIH->queueClipEvents(0x80, nPacked, 0);
                break;
            }
            ++nDispatched;
        }
    }
}

// ---------------------------------------------------------------------------
// ProcessListenerEvents @ 0x82B01ED0
//   For a rollover (nCode 0) or press (nCode 1) event, route it to every live
//   mListenerSet entry via AddListenerToQueue (clip-event mask 64 for rollover, 128
//   for press). Only nCode + nPacked of the forwarded args are consumed.
// ---------------------------------------------------------------------------
void AptAnimationTarget::ProcessListenerEvents(int nEventId, int nCode,
                                               int nPacked, int nSub)
{
    (void)nEventId;
    (void)nSub;
    int nDispatched = 0;
    if (nCode == 0 || nCode == 1)
    {
        for (int i = 0; i < mListenerSet.mnCapacity; ++i)
        {
            if (nDispatched == mListenerSet.mnCount)
                break;
            if (mListenerSet.mppSlots[i])
            {
                AptValue* pListener = mListenerSet.mppSlots[i];
                switch (nCode)
                {
                case 0:
                    AddListenerToQueue(pListener, 0x40, nPacked);
                    break;
                case 1:
                    AddListenerToQueue(pListener, 0x80, nPacked);
                    break;
                }
                ++nDispatched;
            }
        }
    }
}

// GetAStickLeft @0x82AD5F50 / GetAStickRight @0x82AD5F68 / GetATriggers (inlined in ARTIST): one player's sample.
AptAnalogStickInfo* AptAnimationTarget::GetAStickLeft(int nPlayer)
{
    return &saAStickLeft[nPlayer];
}

AptAnalogStickInfo* AptAnimationTarget::GetAStickRight(int nPlayer)
{
    return &saAStickRight[nPlayer];
}

AptAnalogStickInfo* AptAnimationTarget::GetATriggers(int nPlayer)
{
    return &saATriggers[nPlayer];
}

// ---------------------------------------------------------------------------
// RunActions @ 0x82B0C9B0
//   Drain the deferred action queue: run each clip's action block (unless the clip is gone, or a frame's block when
//   the clip has left that frame) and call each queued function, ticking the clips that were created meanwhile.
// ---------------------------------------------------------------------------
void AptAnimationTarget::RunActions()
{
    CleanRemList();

    AptActionQueueC* pQueue = mpActionQueue;
    AptAnimationPoolData* pItem = pQueue->mpFront;
    while (!pQueue->IsLastItem(pItem))
    {
        pQueue->SetCurItem(pItem);

        if (pItem->mnType == AptAnimationPoolData::E_ACTION_TYPE_ACTION)
        {
            gAptActionInterpreter.mnInput = pItem->mnInput;

            AptCIH* pCIH = pItem->action.mpCIH;
            if (pCIH->getIsDefined() && !pCIH->IsLevelInst() && pCIH->mInstanceFlags.mbCIHState != 3
                && (pItem->action.miDepth >= 0 || pCIH->GetCharacterInst() == NULL
                    || -pItem->action.miDepth == pCIH->GetSpriteInstBase()->mnGotoFrame))
            {
                AptActionSetup oActionSetup;   // APT_DEFINE_ACTION_SETUP (empty in this build)
                AptValue** const ppSavedRegisters = AptScriptFunctionBase::PushStaticData();

                AptCharacterInst* pRootInst = (pItem->action.mpCIH && !pItem->action.mpCIH->isNone())
                    ? pItem->action.mpCIH->GetRootAnimation()->GetCharacterInst() : 0;
                gAptActionInterpreter.runStream(pItem->action.mpActionBlock->aActionStream, pItem->action.mpCIH, -1,
                                                pRootInst);
                gAptActionInterpreter.CleanupAfterExecution(ppSavedRegisters, &oActionSetup);
                TickNewInsts();
            }
        }
        else if (pItem->mnType == AptAnimationPoolData::E_ACTION_TYPE_FUNCTION)
        {
            gAptActionInterpreter.mnInput = pItem->mnInput;
            gAptActionInterpreter.thisStack.push(pItem->function.mpContext);

            AptActionSetup oActionSetup;   // APT_DEFINE_ACTION_SETUP (empty in this build)
            AptValue** const ppSavedRegisters = AptScriptFunctionBase::PushStaticData();
            gAptActionInterpreter.callFunction(pItem->function.mpContext, pItem->function.mpFuncDef,
                                               pItem->function.miReturnReg, 0, 0);
            gAptActionInterpreter.CleanupAfterExecution(ppSavedRegisters, &oActionSetup);
            gAptActionInterpreter.thisStack.pop();
            gAptActionInterpreter.stackPop();
        }

        if (gAptActionInterpreter.mOperandStack.mnTop > 0)
            gAptActionInterpreter.stackPop();

        if (pQueue->IsLastItemOrBeyond(pItem))
            break;
        pItem = pQueue->GetNextItem(pItem);
    }

    TickNewInsts();
    pQueue->ClearActions();
    CleanRemList();
}

// ---------------------------------------------------------------------------
// TickIntervalTimers @ 0x82AEAD00
//   Count every armed timer down. When one elapses its callback is called with the saved parameters and the interval
//   is added again; a timer whose script function has lost its clip is released instead.
// ---------------------------------------------------------------------------
void AptAnimationTarget::TickIntervalTimers(int nDeltaMs)
{
    for (int i = 0; i < mnNumIntervalTimers; ++i)
    {
        if (mpIntervalTimers[i].mpActiveValue)
        {
            mpIntervalTimers[i].mfElapsed -= nDeltaMs;
            if (mpIntervalTimers[i].mfElapsed < 0.0f)
            {
                AptValue* pFunction = mpIntervalTimers[i].mpCBFunction;
                AptCIH* pCIH = pFunction->isScriptFunction()
                    ? static_cast<AptCIH*>(static_cast<AptScriptFunctionBase*>(pFunction)->GetCIH()) : 0;

                if (pFunction   // PS3 0xF582F4 tests it; ARTIST has read through it already (0x82AEADA0)
                    && (pFunction->isNativeFunction()
                        || (pCIH && pCIH->getIsDefined() && !pCIH->IsLevelInst())))
                {
                    AptValue* pContext = mpIntervalTimers[i].mpContext != gpUndefinedValue
                        ? mpIntervalTimers[i].mpContext : pCIH;
                    const int nParams = mpIntervalTimers[i].mParams.size();
                    pContext->AddRef();

                    AptActionSetup oActionSetup;   // APT_DEFINE_ACTION_SETUP (empty in this build)
                    AptValue** const ppSavedRegisters = AptScriptFunctionBase::PushStaticData();
                    for (int j = 0; j < nParams; ++j)
                        gAptActionInterpreter.stackPush(mpIntervalTimers[i].mParams.at(j));
                    mpIntervalTimers[i].mfElapsed = mpIntervalTimers[i].mfInterval + mpIntervalTimers[i].mfElapsed;
                    gAptActionInterpreter.callFunction(pContext, pFunction, nParams, 0, 0);
                    gAptActionInterpreter.CleanupAfterExecution(ppSavedRegisters, &oActionSetup);
                    gAptActionInterpreter.stackPop(gAptActionInterpreter.mOperandStack.mnTop);
                    pContext->Release();
                }
                else
                {
                    mpIntervalTimers[i].mpCBFunction->Release();
                    if (mpIntervalTimers[i].mpContext)
                        mpIntervalTimers[i].mpContext->Release();
                    mpIntervalTimers[i].CleanParams();
                    mpIntervalTimers[i].mpActiveValue = 0;
                }
            }
        }
    }
}
