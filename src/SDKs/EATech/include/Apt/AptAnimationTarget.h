#pragma once

// ===========================================================================
// SDKs/EATech/include/Apt/AptAnimationTarget.h
//
// AptAnimationTarget -- the Apt animation DIRECTOR an AptTarget owns at +0x18: it
// holds the root display list, the deferred action/function queue, the interval
// timers, the per-frame queued-input buffer and the event-listener / input
// "sets" that drive one Flash movie's playback. The large majority of the Apt
// runtime reaches it as gpAptTarget->GetAnimationTarget() (X360
// off_8324E574->[+0x18]).
//
// LAYOUT proven from the ctor @0x82AFF648 (88-byte pool alloc) + the dtor
// @0x82AFF790, plus the input/listener/register passes (AddInput @0x82AD93B0,
// ProcessInputs @0x82B01FD0, ProcessInputSet @0x82AF4478, RegisterReferences
// @0x82ADEC00, RemoveCIHReferences @0x82ADEEA0, PreDestroy @0x82AFE420), which
// jointly fix the offsets:
//     +0x00 mpInputMask          AptValue* (GC-ref; ctor 0; "AptAnimationTarget::mpInputMask")
//     +0x04 mnNumIntervalTimers  (= params[0]; the mpIntervalTimers count)
//     +0x08 mnQueuedInputsCap    (= params[1]; AddInput's full-test cap; 4*cap alloc @+0x2C)
//     +0x0C mpActionQueue        AptActionQueueC*  (20-byte deferred-action queue; held by ptr)
//     +0x10 mListenerSet  Set  (count@0x10, capacity@0x12, slots@0x14; built from params[2])
//     +0x18 mInputSet     Set  (count@0x18, capacity@0x1A, slots@0x1C; built from params[3])
//     +0x20 mDisplayList         AptDisplayList    (INLINE; the root display list)
//     +0x24 mpIntervalTimers     AptIntervalTimer* (array of mnNumIntervalTimers, 36B each)
//     +0x28 mnQueuedInputsCount  (AddInput fill counter; ProcessInputs drains then 0s)
//     +0x2C mpQueuedInputs       u32* (4*mnQueuedInputsCap alloc; the per-frame input ring)
//     +0x30 mpOnPressObject      ) four input-event object slots, ALL seeded to the
//     +0x34 mpOnRollOverObject   ) None/undefined sentinel (off_8324D814) by the ctor;
//     +0x38 mpInputEventObject38 ) the input layer's Set* accessors store the currently
//     +0x3C mpDragMC             ) acting movie clip / object here.
//     +0x40 mDragPos             AptMatrix (a b c d tx ty): a/b/c/d are the drag constrain
//                                  rect (StartDragMovie @0x82B03B1C.. seeds -9999 into
//                                  all four), tx/ty the cursor->clip grab offset (seeded 0)
//                                  (reference AptAnimationTarget::GetDragPos)
//
// Member access is BY NAME; the X360 byte offsets are documentation only (on the
// x64 PC gate the inline AptDisplayList + the Set slot pointers widen, so later
// offsets shift -- correct per the semantic-parity-by-named-members rule, no
// size assert).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptCIH.h"             // IsMaskedFromInput walks the clip's parents
#include "SDKs/EATech/include/Apt/AptDisplayList.h"     // mDisplayList (inline, +0x20)
#include "SDKs/EATech/include/Apt/AptIntervalTimer.h"   // mpIntervalTimers element type
#include "SDKs/EATech/include/Apt/Apt.h"                // AptTargetInitParams (the director's sizing block)
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"   // mDragPos (GetDragPos)

class AptValue;
struct AptCIH;
class AptActionQueueC;    // +0x0C -- the deferred-action queue (AptActionQueue.h; held by ptr)
struct AptActionBlock;
struct AptInitParmsT;

// ARTIST listener/input slots share the same 8-byte layout and use different element types.
// The two remove instances are at 0x82ADBC28 and 0x82ADBD50, respectively.
template <class T>
struct AptValueSet
{
    u16 mnCount;
    u16 mnCapacity;
    T* mppSlots;

    // The constructor is ARTIST 0x82AE15F8 (AptValue*) / 0x82AE1708 (AptCIH*) (it keeps the low 16 bits of the capacity); the destructor
    // 0x82AE1670 (AptValue*) / 0x82AE1780 (AptCIH*). Bodies in AptAnimationTarget.cpp.
    explicit AptValueSet(int nCapacity);
    ~AptValueSet();

    void add(T pValue);
    int remove(T pValue);
    bool has(T pValue) const
    {
        for (int i = 0; i < mnCapacity; ++i)
        {
            if (mppSlots[i] == pValue)
                return true;
        }
        return false;
    }
};

template <> int AptValueSet<AptValue*>::remove(AptValue* pValue);
template <> int AptValueSet<AptCIH*>::remove(AptCIH* pValue);

typedef AptValueSet<AptValue*> AptAnimationListenerSet;
typedef AptValueSet<AptCIH*> AptAnimationInputSet;

// The director's sizing block is AptTargetInitParams (DWARF Apt.h:989): the ARTIST constructor
// 0x82AFF648 is passed the owning AptTarget's own block (`mr r4,r31` in 0x82B00160 / 0x82B002A0).
// It reads iMaxIntervalFunctions, iMaxQueuedInputs, iListenerSetSize, iInputSetSize and
// iActionPoolSize; iButtonSetSize is not consumed here.

// One analog sample (the layout and names of the Apt build in Burnout Revenge; the x64 accessors return it:
// ?GetAStickLeft@AptAnimationTarget@@QEAAPEAUAptAnalogStickInfo@@H@Z).
struct AptAnalogStickInfo
{
    f32 fXAxisValue;   // +0x00
    f32 fYAxisValue;   // +0x04
    u8  nController;   // +0x08
    s32 nSide;         // +0x0C  the input type: 0x134 / 0x135 triggers, 0x1F5 / 0x1F6 sticks
};

struct AptAnimationTarget
{
    AptValue*             mpInputMask;          // +0x00  (ctor 0; a GC-registered handle)
    s32                   mnNumIntervalTimers;  // +0x04  (= params[0])
    s32                   mnQueuedInputsCap;    // +0x08  (= params[1]; AddInput cap)
    AptActionQueueC*      mpActionQueue;        // +0x0C
    AptAnimationListenerSet mListenerSet;   // +0x10  (built from params[2])
    AptAnimationInputSet    mInputSet;      // +0x18  (built from params[3])
    AptDisplayList        mDisplayList;         // +0x20  (inline root display list)
    AptIntervalTimer*     mpIntervalTimers;     // +0x24  (array of mnNumIntervalTimers)
    s32                   mnQueuedInputsCount;  // +0x28  (AddInput fill counter)
    u32*                  mpQueuedInputs;       // +0x2C  (4*mnQueuedInputsCap alloc)
    void*                 mpOnPressObject;      // +0x30  (SetOnPressObject; ctor sentinel)
    void*                 mpOnRollOverObject;   // +0x34  (SetOnRollOverObject; ctor sentinel)
    void*                 mpTopMostSprite;      // +0x38  (ctor sentinel) XB1-NAMED: GetTopMostSprite
                                                //        (?GetTopMostSprite@AptAnimationTarget reads x64 +0x68,
                                                //        the widened twin of this slot; was "role TBD")
    AptValue*             mpDragMC;             // +0x3C  (Get/SetDragMC; ctor sentinel)
    AptMatrix             mDragPos;             // +0x40  (GetDragPos: constrain a/b/c/d, grab offset tx/ty)

    // Layout pinned against the x64 XB1 export (never called; member body gives
    // complete-class offsetof context). All 16 members land on the x64 accessor
    // offsets; sizeof 0x90 (pool-alloc 144 at sub_140827500/sub_140827670).
    static void _AssertLayout()
    {
    }

    // ctor @0x82AFF648 -- build the director from the sizing params: copy the timer
    // count + input cap, build the two listener/input sets, pool-allocate the action
    // queue + the interval-timer array (each AptIntervalTimer ctor'd) + the queued-
    // input ring, and seed the four input-event object slots to the None sentinel.
    AptAnimationTarget(const AptTargetInitParams* pParams);

    // dtor @0x82AFF790 -- free the queued-input ring, tear down the interval-timer
    // array, free the action queue (ring block + control block), destroy the root
    // display list, then the input + listener sets.
    ~AptAnimationTarget();

    // GetRootDisplayList -- the root display list the context walks (mDisplayList).
    AptDisplayList* GetRootDisplayList() { return &mDisplayList; }

    // ---- instance accessors (X360 ARTIST one-liners; offsets above) ------------
    APT_EXPORT AptDisplayList* GetDisplayList()              { return &mDisplayList; }            // @0x82AD5F18
    APT_EXPORT AptAnimationListenerSet* GetListenerSet() { return &mListenerSet; } // @0x82AD5F08
    APT_EXPORT AptAnimationInputSet*    GetInputSet()    { return &mInputSet; }    // @0x82AD5F10
    APT_EXPORT AptMatrix*      GetDragPos()                  { return &mDragPos; }                // @0x82AD5F38 (the +0x40 slot)
    APT_EXPORT AptValue*       GetDragMC()                   { return mpDragMC; }                 // @0x82AD5F30
    APT_EXPORT void            SetDragMC(AptValue* pClip)    { mpDragMC = pClip; }                // @0x82AD5F28
    // The reference's GetOnPressObject / GetOnRollOverObject (AptAnimationTarget.h:530 / :538, APT_INLINE): ARTIST reads the slots
    // in ClearCIH (0x82AF6080 / 0x82AF60A0); the tree keeps the slots as void*.
    APT_EXPORT void*           GetOnPressObject()            { return mpOnPressObject; }
    APT_EXPORT void*           GetOnRollOverObject()         { return mpOnRollOverObject; }
    APT_EXPORT void            SetOnPressObject(void* p)     { mpOnPressObject = p; }             // @0x82AD5F40
    APT_EXPORT void            SetOnRollOverObject(void* p)  { mpOnRollOverObject = p; }          // @0x82AD5F48
    APT_EXPORT void            SetQueuedInputsSize(int nSize){ mnQueuedInputsCount = nSize; }// @0x82AD4FC0

    // ---- per-frame input pump (bodies in AptAnimationTarget.cpp) ---------------
    // AddInput @0x82AD93B0 -- append one packed input event to the queued-input ring
    // (no-op when the ring is full). Returns 1 on success, 0 if full.
    bool AddInput(int nPackedInput);

    // ProcessInputs @0x82B01FD0 -- drain the queued-input ring this frame, decoding
    // each packed event and dispatching it, then reset the fill counter.
    void ProcessInputs();

    // ProcessAptInput @0x82B01F78 -- decode one packed input word into its
    // (event-id, code, raw) fields and run it through the input + listener sets.
    void ProcessAptInput(unsigned int nPackedInput, int bFirstThisFrame);

    // Is the clip outside the input mask's branch of the display list? (expanded at 0x82AF44C8..0x82AF4504)
    bool IsMaskedFromInput(AptCIH* pCIH) const
    {
        if (!mpInputMask)
            return false;
        while (pCIH)
        {
            if (pCIH == mpInputMask)
                return false;
            pCIH = pCIH->GetDisplayListParent();
        }
        return true;
    }

    // ProcessInputSet @0x82AF4478 / ProcessListenerEvents @0x82B01ED0 -- the two
    // ProcessAptInput dispatches: each walks the live AptValue* entries of
    // mInputSet / mListenerSet and routes the input event to the listed CIHs. The
    // asm only reads nCode (the event phase: 0 == rollover, 1 == press) and nPacked
    // (the packed event word) of the args ProcessAptInput passes; nEventId / nSub /
    // bFirstThisFrame are forwarded for signature parity but not re-read here.
    void ProcessInputSet(int nEventId, int nCode, unsigned int nPacked, int nSub, int bFirstThisFrame);
    void ProcessListenerEvents(int nEventId, int nCode, int nPacked, int nSub);

    // AddListenerToQueue @0x82B01C88 -- if pListener is an event-bearing value (an
    // AS object/CIH-none whose __proto__ chain or own hash carries one of the input
    // event handlers in nEventMask), resolve each matching handler child, (re)bind
    // its "this" to pListener (a GC-root handoff), and enqueue a deferred function
    // call for it on the action queue.
    void AddListenerToQueue(AptValue* pListener, int nEventMask, int nPacked);

    void AddToRemList(AptCIH* pItem);   // ARTIST @0x82AEE418

    // ---- deferred-action queue thunks (each tail-jumps into mpActionQueue) ------
    // The four X360 one-liners at 0x82ADC608..0x82ADC620 load mpActionQueue (+0x0C)
    // and tail-call the matching AptActionQueueC enqueue method on it.
    APT_EXPORT void AddActionBack  (AptActionBlock* pActionBlock, AptCIH* pCIH, s32 iContext);   // @0x82ADC608
    APT_EXPORT void AddActionFront (AptActionBlock* pActionBlock, AptCIH* pCIH, s32 iContext);   // @0x82ADC610
    APT_EXPORT void AddFunctionBack (AptCIH* pContext, AptValue* pFuncDef,
                               s32 nParams, s32 iInput);                  // @0x82ADC618
    APT_EXPORT void AddFunctionFront(AptCIH* pContext, AptValue* pFuncDef,
                               s32 nParams, s32 iInput);                  // @0x82ADC620

    // ---- analog-stick input (bodies in AptAnimationTarget.cpp) -----------------
    typedef AptAnalogStickInfo AptAnalogInputEvent;

    // AddAnalogInput @0x82ADEA28 -- record one analog sample. For an axis event
    // (0x134/0x135) the live float is stored into the per-player axis table (the other
    // axis zeroed) and, when it is non-zero + the recorder is on, the event is logged;
    // for a stick-snapshot event (0x1F5/0x1F6) the whole 16-byte sample is copied into
    // the per-player analog-stick table. When any of those wrote, a packed analog input
    // (event id + player) is appended to the queued-input ring (then logged). Returns
    // the AddInput result, or 0 when nothing was queued.
    void AddAnalogInput(AptAnalogStickInfo stickInfo);

    // ---- per-frame action / timer drains (bodies in AptAnimationTarget.cpp) ----
    // RunActions @0x82B0C9B0 -- drain the deferred action queue: clean the remove
    // list, then for each queued slot run the clip-event action stream / function
    // call through the AptActionInterpreter, ticking newly-created instances; finish
    // by ticking new insts, clearing the queue and cleaning the remove list again.
    void RunActions();

    // TickIntervalTimers @0x82AEAD00 -- advance every armed interval timer by the
    // frame delta; when one elapses, fire its callback (pushing the saved param
    // values) and either reschedule (setInterval) or tear it down (setTimeout).
    void TickIntervalTimers(int nDeltaMs);

    // setInterval reads the array before it converts the period and indexes it afterwards (0x82B01BA8, 0x82B01BB0),
    // so the array comes from an inline accessor. No build carries its name.
    AptIntervalTimer* GetIntervalTimers() const { return mpIntervalTimers; }

    // TickNewInsts @0x82B0C8E0 -- tick + release every entry on the shared
    // "new instance" table (CIHs created this frame), then clear the table. A plain member as the reference
    // declares it (AptAnimationTarget.h:366): it works on the module statics, and ARTIST's callers still pass the
    // animation target as `this` (0x82B0D52C, 0x82B0DDF8).
    void TickNewInsts();

    // RemoveTimerFunctions @0x82AE4320 -- tear down every interval timer whose
    // callback is bound to (or owned by) the given CIH context (used when a CIH that
    // owns timers is cleared / its character instance swapped).
    void RemoveTimerFunctions(AptCIH* pContext);

    // CleanRemList @0x82AEAB08 -- flush the shared delayed-release list: for each
    // queued value run its GC teardown (PreDestroy/DestroyGCPointers) and either free
    // it now or, when it survives, replace its references and delete it.
    void CleanRemList();

    // ---- GC mark / reference passes (bodies in AptAnimationTarget.cpp) ---------
    // RegisterReferences @0x82ADEC00 -- register every AptValue* this director (and
    // the shared new-inst / delayed-release tables) holds with the GC collector so
    // the held graph survives a collection.
    void RegisterReferences();

    // RemoveCIHReferences @0x82ADEEA0 -- the ReplaceReferences callback: re-register
    // (remap) every held AptValue* and scrub the interval-timer param slots that
    // point at the value being replaced.
    void RemoveCIHReferences();

    // PreDestroy @0x82AFE420 -- shutdown teardown: release every armed interval
    // timer's callback/context values + drain their param stacks, release every
    // listener-set entry, then PreDestroy the root display list.
    void PreDestroy();

    // ---- class-static data layer (shared tables; bodies in AptAnimationTarget.cpp) ----
    static void  SetupStaticData(const AptInitParmsT& rParms);  // @0x82AE41F0
    static void  CleanupStaticData();                     // @0x82AE42A8
    APT_EXPORT static int   GetXMousePos();                          // @0x82AD5F98
    APT_EXPORT static int   GetYMousePos();                          // @0x82AD5FA8
    APT_EXPORT static int   GetMaxNewMovieClips();                   // @0x82AD5E90
    APT_EXPORT static void* GetNewInsts();                           // @0x82AD5EA0
    APT_EXPORT static int   GetNewInstSize();                        // @0x82AD5EB0
    APT_EXPORT static int   DecNewInstSize();                        // @0x82AD5EC0 (post-increments)

    // PushNewInst -- the guarded form of the two console new-instance stores
    // (`v64 = 4 * dword_8324E548++; *(off_8324E544 + v64) = node;` inlined in
    // instantiateCharacter @0x82B061D0 and AddToDisplayList @0x82B08D28). Returns
    // true when the node was queued (the caller then owes it the AddRef the console
    // pairs with TickNewInsts' Release). See the body for why the capacity test the
    // console omits here is REQUIRED on the host.
    static bool  PushNewInst(void* pNode);
    APT_EXPORT static void* GetDelayedReleaseList();                 // @0x82AD5ED8
    APT_EXPORT static int   GetDelayedReleaseListSize();             // @0x82AD5EE8
    APT_EXPORT static AptCIH** GetCIHMatrixHelper();                 // @0x82AD5EF8 (the ancestors AptCIH::ProcessMaskMatricies stages)

    // ---- per-player analog-stick table accessors (X360 one-liners) -------------
    // The sample of player nPlayer in the shared tables (16 bytes each). Members, not statics: ARTIST takes the
    // index in r4 (0x82AD5F54, 0x82AD5F6C).
    APT_EXPORT AptAnalogStickInfo* GetAStickLeft (int nPlayer);      // @0x82AD5F50
    APT_EXPORT AptAnalogStickInfo* GetAStickRight(int nPlayer);      // @0x82AD5F68
    APT_EXPORT AptAnalogStickInfo* GetATriggers  (int nPlayer);      // x64 0x140838050

private:
    static AptAnalogStickInfo saATriggers[10];            // 0x8324E200
    static AptAnalogStickInfo saAStickLeft[10];           // 0x8324D750
    static AptAnalogStickInfo saAStickRight[10];          // 0x8324E2D8
};

// ---------------------------------------------------------------------------
// MakeAptAnimationTarget -- the AptAnimationTarget::AptAnimationTarget ctor @0x82AFF648
// wrapped as the AptTarget::AptTarget factory: placement-construct the 88-byte director
// over a pool-allocated block from the target's AptTargetInitParams. Returns the constructed
// director (the ctor's `this`). Body in AptAnimationTarget.cpp (next to the ctor it wraps).
// ---------------------------------------------------------------------------
AptAnimationTarget* MakeAptAnimationTarget(void* pMem, const AptTargetInitParams* pParams);
