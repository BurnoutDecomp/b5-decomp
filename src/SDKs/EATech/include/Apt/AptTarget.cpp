// ===========================================================================
// EATech Apt -- AptTarget: the Apt (ActionScript player) per-thread CONTEXT.
//
// Bodies for the four X360 ARTIST functions the AptTarget class owns:
//     AptTarget::AptTarget          @0x82B00160   (ctor: pool-allocate the
//                                                  owned sub-objects)
//     AptTarget::GetAnimationTarget @0x82AD5770   (the +0x18 director)
//     AptTarget::SetNext            @0x82B6BEA0   (store the +0x24 slot)
//     AptTarget::Shutdown           @0x82B02328   (tear the context down)
//
// Decompiled faithfully from the X360 disassembly. The console allocates a
// 4-byte slot for every pointer member; on the x64 PC gate those slots widen to
// sizeof(T*) (the pervasive Apt x64-port rule) -- so the pool sizes here are the
// PC sizeof, NOT the console literal 4.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptTarget.h"
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"

#include "SDKs/EATech/include/Apt/AptLoader.h"               // mpLoader (AptLoader*)
#include "SDKs/EATech/include/Apt/AptLinker.h"               // mpLinker (AptLinker*) + ScalarDeletingDestructor
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"      // mpAnimationTarget (AptAnimationTarget*)
#include "SDKs/EATech/include/Apt/AptRenderManagerQueue.h"   // AptRenderManagerQueue::Add
#include "SDKs/EATech/include/Apt/AptRenderTreeManager.h"    // _AptRenderItemRootList::Shutdown

#include "SDKs/EATech/Apt/DogmaAllocator.h"                  // DOGMA_PoolManager::Allocate/Deallocate

#include "eathread/eathread_storage.h"                       // EA::Thread::ThreadLocalStorage
#include "eathread/eathread.h"                               // EA::Thread::GetThreadId / ThreadId

#include <new>   // placement new for the inline AptLinker sub-object

// =====================================================================
//  The shared Apt fixed-size pool (X360 off_8324D808) -- the same handle every
//  Apt sub-object (AptAnimationTarget static data / AptActionQueue / the linker
//  thingies) allocates from. Defined by the Apt pseudo-data layer.
// =====================================================================
extern DOGMA_PoolManager* gpAptPseudoDataPool;   // off_8324D808

// =====================================================================
//  The Apt context/director singletons. These ARE the AptTarget context
//  storage (X360 off_8324E570 / off_8324E574 / off_8324E578); Shutdown saves and
//  restores them around the teardown so it runs "as" the target being destroyed.
//  Homed here (the AptTarget TU) -- the only TU that defines them; every Apt
//  subsystem reaches the active context through gpAptTarget.
// =====================================================================
AptTarget* gpAptTargetCurrent = 0;   // off_8324E570
AptTarget* gpAptTarget        = 0;   // off_8324E574
AptTarget* gpAptTargetTLS     = 0;   // off_8324E578

// =====================================================================
//  Sibling-owned callees/globals referenced below, defined in
//  AptGlobals.cpp / AptGC.cpp / AptAnimationTarget.cpp / AptLoader.cpp;
//  declared extern here so this TU links against the single definitions.
// =====================================================================

// The EA TLS slot the Apt context pointer is mirrored into (X360 unk_8324E814).
// Shutdown re-publishes the active target into it whenever it swaps the global
// pointers. Defined in AptGlobals.cpp.
extern EA::Thread::ThreadLocalStorage gAptTargetTls;   // unk_8324E814

// byte_8324E7C9 -- the "in a shutdown / on the owning thread" guard. Shutdown
// forces it to 1 across the sub-object teardown, then restores it, and uses its
// pre-shutdown value to decide whether the render-root anchor can be freed inline
// (this thread owns it) or must be deferred. Defined in AptGlobals.cpp.

// dword_8324E504 -- the render/main thread id (a pointer-sized id;
// EA::Thread::ThreadId == void*). Compared against GetThreadId() to decide if the
// caller may free the render-root anchor inline. Defined in AptGlobals.cpp.
extern EA::Thread::ThreadId gAptRenderThreadId;   // dword_8324E504

// dword_8324E7D8 -- the global render-manager deferred-teardown queue. When
// Shutdown runs off the render thread it hands the render-root anchor here for
// the render thread to free later. Defined in AptGlobals.cpp.
extern AptActionInterpreter gAptActionInterpreter;
extern AptRenderManagerQueue gAptRenderManagerQueue;   // dword_8324E7D8

// AptUpdateZombieVector (XB1 sub_140830A40) -- walk the per-target zombie vector,
// retiring the entries flagged this pass. HOMED in AptGC.cpp.
void AptUpdateZombieVector(bool bAll);

// MakeAptAnimationTarget (the @0x82AFF648 ctor, built from the AptUpdateParams block)
// is now HOMED in AptAnimationTarget.cpp next to the ctor it wraps -- its declaration
// comes from the AptAnimationTarget.h include above. The remaining lifecycle surface
// is still its own TU (declared by name + FLAG'd):
//   AptAnimationTarget::PreDestroy   @0x82AFE... -- release the director's owned
//                                       display-list/listener state before the GC pass.
//   AptAnimationTarget::CleanRemList @0x82B0...  -- drain the remove list.
//   ~AptAnimationTarget              @0x82AFF790 -- the 88-byte director destructor.
// AptAnimationTarget::PreDestroy is now called directly on the director (the AptAnimationTarget_PreDestroy shim is retired).
// AptAnimationTarget::CleanRemList is now called directly (static member; the AptAnimationTarget_CleanRemList shim is retired).
// ~AptAnimationTarget is now invoked explicitly on the director (the AptAnimationTarget_Destruct shim is retired).

// ~AptLoader @0x82AFF958 -- the loader destructor drains the loaded-file list
// (cancelling every still-registered preload) before the block is freed. HOMED in
// AptLoader.cpp; Shutdown calls the explicit `pLoader->~AptLoader()` directly
// (the console's `~AptLoader; Deallocate` pair).

// ---------------------------------------------------------------------
// The two AptTarget constructors pool-allocate the context's owned sub-objects and fill the
// AptTargetInitParams block at +0x00. ARTIST holds the whole allocation sequence in EACH
// constructor (316 B at 0x82B00160, 272 B at 0x82B002A0, no shared callee); the XDK keeps a
// sequence this size out of line when two callers share it (a shared helper measured 132 B /
// 10.7 against 316 B), so each constructor carries its own copy. A null pool result yields a
// null member through the new-expression's own null check (`x = p ? new (p) T : 0`).
// ---------------------------------------------------------------------

// AptTarget::AptTarget @0x82B00160: the member's default constructor stores 64/64/64/512/512/256
// (six stores, kept: they are dead but present in the asm), then CopyAptInitParms maps the
// AptInitParmsT onto it (the six loads at 0x82B001A0..0x82B001C8).
AptTarget::AptTarget(const AptInitParmsT* lpInitParms)
{
    mInitParams.CopyAptInitParms(lpInitParms);

    // ---- mpAnimationTarget (+0x18): the 88-byte director ----
    void* pAnimMem = gpAptPseudoDataPool->Allocate(sizeof(AptAnimationTarget));   // Allocate(pool, 88)
    mpAnimationTarget = pAnimMem ? MakeAptAnimationTarget(pAnimMem, &mInitParams) : 0;   // AptAnimationTarget ctor

    // ---- mpLoader (+0x1C): the loader wrapper (console 4-byte slot -> sizeof(AptLoader)) ----
    void* pLoaderMem = gpAptPseudoDataPool->Allocate(sizeof(AptLoader));          // Allocate(pool, 4)
    mpLoader = pLoaderMem ? ::new (pLoaderMem) AptLoader : 0;

    // ---- mpLinker (+0x20): the 24-byte file linker, constructed inline ----
    void* pLinkerMem = gpAptPseudoDataPool->Allocate(sizeof(AptLinker));          // Allocate(pool, 24)
    // The X360 inlines the AptLinker ctor here (head=0; empty 2-element SBO vector pointing at
    // its own inline buffer). Reproduce via placement new over the AptLinker default ctor.
    mpLinker = pLinkerMem ? new (pLinkerMem) AptLinker() : 0;

    // ---- mpField2C (+0x2C): the render-root anchor slot (one pointer, zeroed) ----
    // Console 4-byte slot -> a one-pointer cell holding a _AptRenderItemRootList*.
    void* pAnchorMem = gpAptPseudoDataPool->Allocate(
        sizeof(AptRenderTreeManager::_AptRenderItemRootList*));                    // Allocate(pool, 4)
    mppRenderRootAnchor = pAnchorMem
        ? ::new (pAnchorMem) AptRenderTreeManager::_AptRenderItemRootList*(0)   // *v8 = 0
        : 0;

    // ---- the two TBD slots (+0x24 / +0x28), zeroed last (asm order) ----
    mpNext = 0;
    mpPrevious = 0;
}

// ARTIST 0x82B002A0 (unnamed export): the same default stores, then a 24-byte copy of the block
// AptCreateTargetInstance was given (memcpy 0x18 at 0x82B002D8).
AptTarget::AptTarget(const AptTargetInitParams* lpTargetParams)
{
    mInitParams = *lpTargetParams;

    // ---- mpAnimationTarget (+0x18): the 88-byte director ----
    void* pAnimMem = gpAptPseudoDataPool->Allocate(sizeof(AptAnimationTarget));   // Allocate(pool, 88)
    mpAnimationTarget = pAnimMem ? MakeAptAnimationTarget(pAnimMem, &mInitParams) : 0;   // AptAnimationTarget ctor

    // ---- mpLoader (+0x1C): the loader wrapper (console 4-byte slot -> sizeof(AptLoader)) ----
    void* pLoaderMem = gpAptPseudoDataPool->Allocate(sizeof(AptLoader));          // Allocate(pool, 4)
    mpLoader = pLoaderMem ? ::new (pLoaderMem) AptLoader : 0;

    // ---- mpLinker (+0x20): the 24-byte file linker, constructed inline ----
    void* pLinkerMem = gpAptPseudoDataPool->Allocate(sizeof(AptLinker));          // Allocate(pool, 24)
    // The X360 inlines the AptLinker ctor here (head=0; empty 2-element SBO vector pointing at
    // its own inline buffer). Reproduce via placement new over the AptLinker default ctor.
    mpLinker = pLinkerMem ? new (pLinkerMem) AptLinker() : 0;

    // ---- mpField2C (+0x2C): the render-root anchor slot (one pointer, zeroed) ----
    // Console 4-byte slot -> a one-pointer cell holding a _AptRenderItemRootList*.
    void* pAnchorMem = gpAptPseudoDataPool->Allocate(
        sizeof(AptRenderTreeManager::_AptRenderItemRootList*));                    // Allocate(pool, 4)
    mppRenderRootAnchor = pAnchorMem
        ? ::new (pAnchorMem) AptRenderTreeManager::_AptRenderItemRootList*(0)   // *v8 = 0
        : 0;

    // ---- the two TBD slots (+0x24 / +0x28), zeroed last (asm order) ----
    mpNext = 0;
    mpPrevious = 0;
}

// AptTarget::GetAnimationTarget @0x82AD5770 (`lwz r3,0x18(r3); blr`) and
// AptTarget::SetNext @0x82B6BEA0 (`stw r4,0x24(r3); blr`) are the inline one-liner
// accessors in AptTarget.h (faithful to the X360 single-instruction bodies).

// =====================================================================
//  The Apt target-instance LIST + the create/change-current orchestration
//  (X360 AptCreateTargetInstance @0x82B003B0 + AptChangeTargetInstance @0x82ADB768).
//  These are the pieces CgsGui::AptAux::InitializeApt @0x82848E50 runs after the
//  allocator/update/render inits to stand up + select the per-process Apt context;
//  the X360 InitializeApt is itself un-reconstructed (its callees are these), so the
//  GUI Apt host (BrnGuiAptRuntime.cpp) calls these directly. Homed here in the
//  AptTarget TU (it owns the target globals + the ctor these drive).
//
//  LIST: off_8324E570 (gpAptTargetCurrent) is the HEAD of the instance list; each
//  AptTarget is linked through +0x24 (mpNext == NEXT) / +0x28 (mpPrevious == PREV)
//  -- so the two "role TBD" slots in AptTarget.h are now KNOWN to be the instance-
//  list next/prev. (Member access by name; the console offsets are documentation.)
// =====================================================================

// dword_8324E57C -- the running count of created target instances (the X360 bumps it
// in AptCreateTargetInstance). Owned here (the create path is homed here).
int gAptTargetInstanceCount = 0;   // dword_8324E57C

// ---------------------------------------------------------------------
// AptCreateTargetInstance @0x82B003B0 -- allocate + construct a new AptTarget context
// from the AptUpdateParams block, append it to the instance list, bump the counter,
// and return it.
//
// X360 body: spin-lock unk_8324E7D0; ++dword_8324E57C; mem = Allocate(off_8324D808, 48);
// result = sub_82B002A0(mem, params) [== the AptTarget ctor]; then if the list head
// off_8324E570 is null set it to result, else walk the +0x24 next-chain to the tail and
// append (tail->+0x24 = result; result->+0x28 = tail); unlock; return result.
//
AptTarget* AptCreateTargetInstance(const AptTargetInitParams* pParams)
{

    ++gAptTargetInstanceCount;   // ++dword_8324E57C

    // Allocate the 48-byte (12-dword console) AptTarget block from the shared DOGMA pool
    // (off_8324D808 == gpAptPseudoDataPool, wired in the host bring-up step 1) and
    // construct it via the homed AptTarget ctor (== the console sub_82B002A0 @0x82B002A0).
    void* pMem = gpAptPseudoDataPool->Allocate(sizeof(AptTarget));   // Allocate(pool, 48)
    if (pMem == 0)
        return 0;
    AptTarget* pResult = ::new (pMem) AptTarget(pParams);

    // Append to the instance list (head off_8324E570 == gpAptTargetCurrent).
    if (gpAptTargetCurrent == 0)
    {
        gpAptTargetCurrent = pResult;   // off_8324E570 = result (first instance)
    }
    else
    {
        AptTarget* pTail = gpAptTargetCurrent;
        while (pTail->mpNext)                       // walk +0x24 (NEXT) to the tail
            pTail = static_cast<AptTarget*>(pTail->mpNext);
        pTail->mpNext    = pResult;                 // tail->+0x24 = result (link NEXT)
        pResult->mpPrevious  = pTail;                   // result->+0x28 = tail (link PREV)
    }

    return pResult;
}

// ---------------------------------------------------------------------
// AptChangeTargetInstance @0x82ADB768 -- make `pTarget` the CURRENT Apt context.
//
// X360 body: spin-lock unk_8324E7D0; off_8324E574 = result; off_8324E578 = result;
// unlock; return result. i.e. it stores the target into gpAptTarget (the canonical
// "current context" every Apt subsystem dereferences) + gpAptTargetTLS.
//
AptTarget* AptChangeTargetInstance(AptTarget* pTarget)
{
    gpAptTarget    = pTarget;   // off_8324E574 = result (the canonical current context)
    gpAptTargetTLS = pTarget;   // off_8324E578 = result

    // PC: mirror into the EA TLS slot GetTarget() reads (console does this in the
    // per-thread setup around AptUpdateInitialize -- AptInit.cpp -- not here).
    gAptTargetTls.SetValue(pTarget);

    return pTarget;
}

// ---------------------------------------------------------------------
// AptDestroyTargetInstance @0x82B099E8 -- remove `pTarget` from the instance list,
// detach it from any context global that still points at it, tear it down and free it.
//
// X360 body: spin-lock unk_8324E7D0; --dword_8324E57C; v9 = *(a1+0x24) [NEXT];
// v10 = *(a1+0x28) [PREV]; if (a1==off_8324E574) off_8324E574 = NEXT; if
// (a1==off_8324E578) off_8324E578 = NEXT; if (a1==off_8324E570) off_8324E570 = NEXT;
// if (PREV) PREV->+0x24 = NEXT; if (NEXT) NEXT->+0x28 = PREV; AptTarget::Shutdown(a1);
// result = Deallocate(off_8324D808, a1, 48); unlock; return result.
//
bool AptDestroyTargetInstance(AptTarget* pTarget)
{

    --gAptTargetInstanceCount;   // --dword_8324E57C

    AptTarget* pNext = static_cast<AptTarget*>(pTarget->mpNext);   // v9  = *(a1+0x24) NEXT
    AptTarget* pPrev = static_cast<AptTarget*>(pTarget->mpPrevious);   // v10 = *(a1+0x28) PREV

    // Detach from the three context globals if they still point at this instance.
    if (pTarget == gpAptTarget)         // off_8324E574 -> NEXT
        gpAptTarget = pNext;
    if (pTarget == gpAptTargetTLS)      // off_8324E578 -> NEXT
        gpAptTargetTLS = pNext;
    if (pTarget == gpAptTargetCurrent)  // off_8324E570 (list head) -> NEXT
        gpAptTargetCurrent = pNext;

    // Splice out of the doubly-linked instance list.
    if (pPrev)
        pPrev->mpNext = pNext;       // *(v10+0x24) = v9   prev->NEXT = this->NEXT
    if (pNext)
        pNext->mpPrevious = pPrev;       // *(v9+0x28)  = v10  next->PREV = this->PREV

    // Tear the context down and free the 48-byte block.
    pTarget->Shutdown();                // AptTarget::Shutdown(a1)
    bool bResult = gpAptPseudoDataPool->Deallocate(pTarget, sizeof(AptTarget));   // Deallocate(pool, a1, 48)

    return bResult;
}

// ---------------------------------------------------------------------
// AptTarget::Shutdown @0x82B02328 -- tear the context down. Runs the teardown
// "as" this target (swapping the three context globals + the TLS mirror), forces
// the in-shutdown guard, destroys + frees each owned sub-object, then disposes of
// the render-root anchor (inline on the owning thread, else deferred to the render
// queue), and finally restores the previous context.
// ---------------------------------------------------------------------
void AptTarget::Shutdown()
{
    // ---- become the active context (save the previous; mirror into TLS) ----
    AptTarget* pPrevCurrent = gpAptTarget;          // v2 = off_8324E574
    gpAptTarget = this;                             // off_8324E574 = this
    gAptTargetTls.SetValue(this);

    AptTarget* pPrevTLS = gpAptTargetTLS;           // v3 = off_8324E578
    gpAptTargetTLS = this;                          // off_8324E578 = this
    gAptTargetTls.SetValue(this);

    // ---- force the in-shutdown guard (restored after the sub-object teardown) ----
    const bool bWasInShutdown = gAptActionInterpreter.bShutDown; // v4 = byte_8324E7C9
    gAptActionInterpreter.bShutDown = true;

    // ---- predestroy the animation director (release its owned state) ----
    if (mpAnimationTarget)
    {
                mpAnimationTarget->PreDestroy();
        mpAnimationTarget->CleanRemList();   // ARTIST passes the target (lwz r3,0x18(r31) at 0x82B02394)
    }

    // ---- retire all pending zombies ----
    AptUpdateZombieVector(true);

    // ---- destroy + free the loader ----
    AptLoader* pLoader = mpLoader;                  // v5 = *(this + 0x1C)
    if (pLoader)
    {
        pLoader->~AptLoader();                       // console: explicit ~AptLoader (drains the loaded-file list)
        gpAptPseudoDataPool->Deallocate(pLoader, sizeof(AptLoader));   // Deallocate(pool, v5, 4)
    }

    // ---- destroy + free the linker (its MSVC scalar-deleting destructor) ----
    if (mpLinker)                                   // v6 = *(this + 0x20)
        mpLinker->ScalarDeletingDestructor(1);      // flags&1 -> also frees the 24-byte block

    // ---- destroy + free the animation director ----
    AptAnimationTarget* pAnim = mpAnimationTarget;  // v7 = *(this + 0x18)
    if (pAnim)
    {
        pAnim->~AptAnimationTarget();               // ~AptAnimationTarget
        gpAptPseudoDataPool->Deallocate(pAnim, sizeof(AptAnimationTarget));   // Deallocate(pool, v7, 88)
    }

    // ---- restore the guard, null the three owned-sub-object slots ----
    gAptActionInterpreter.bShutDown = bWasInShutdown;               // byte_8324E7C9 = v4

    AptRenderTreeManager::_AptRenderItemRootList** ppAnchor = mppRenderRootAnchor;  // v8 = *(this + 0x2C)
    mpAnimationTarget = 0;                     // *(this + 0x18) = 0
    mpLoader          = 0;                     // *(this + 0x1C) = 0
    mpLinker          = 0;                     // *(this + 0x20) = 0

    // ---- dispose of the render-root anchor ----
    if (ppAnchor)
    {
        // Free inline when we are already in a shutdown (bWasInShutdown) OR we are
        // running on the render thread; otherwise defer the teardown to the queue.
        if (bWasInShutdown || gAptRenderThreadId == EA::Thread::GetThreadId())
        {
            AptRenderTreeManager::_AptRenderItemRootList** pAnchorCell = mppRenderRootAnchor;  // v10
            if (*pAnchorCell)
            {
                AptRenderTreeManager::_AptRenderItemRootList::Shutdown(*pAnchorCell);
                *pAnchorCell = 0;
            }
            gpAptPseudoDataPool->Deallocate(
                mppRenderRootAnchor,
                sizeof(AptRenderTreeManager::_AptRenderItemRootList*));   // Deallocate(pool, *(this+0x2C), 4)
        }
        else
        {
            gAptRenderManagerQueue.Add(mppRenderRootAnchor);             // defer to the render thread
        }
        mppRenderRootAnchor = 0;              // *(this + 0x2C) = 0
    }

    // ---- restore the previous context (TLS-side first, then current) ----
    gpAptTargetTLS = pPrevTLS;                       // off_8324E578 = v3
    gAptTargetTls.SetValue(pPrevTLS);
    gpAptTarget = pPrevCurrent;                      // off_8324E574 = v2
    gAptTargetTls.SetValue(pPrevCurrent);
}

// ---------------------------------------------------------------------
// GetTarget -- the per-thread current AptTarget. PS3 _Z9GetTargetv @0xF1AD14:
//   return EA::Thread::ThreadLocalStorage::GetValue(&gTLSCurrentTarget);
// The current-target TLS slot is the gAptTargetTls mirror Shutdown publishes into
// (X360 unk_8324E814). Homed here (the AptTarget TU that owns that mirror).
// ---------------------------------------------------------------------
AptTarget* GetTarget()
{
    return static_cast<AptTarget*>(gAptTargetTls.GetValue());   // TlsGetValue(gTLSCurrentTarget)
}

// ---------------------------------------------------------------------
// AptTarget_GetLoader -- the loader the target holds at +0x1C. PS3
// _ZN9AptTarget9GetLoaderEv @0xF15E60: `return *(this + 7);` (the 8th pointer word
// == mpLoader). Routed through the named member so the x64 layout stays correct
// (the accessor replaced the console literal offset -- the pervasive x64-port rule).
// ---------------------------------------------------------------------
AptLoader* AptTarget::GetLoader()
{
    return mpLoader;   // *(this + 7) == +0x1C
}
