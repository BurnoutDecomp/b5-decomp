#pragma once

// ===========================================================================
// SDKs/EATech/include/Apt/AptTarget.h
//
// AptTarget -- the Apt (ActionScript player) per-thread CONTEXT / director the
// whole Apt runtime hangs off the global singleton (X360 off_8324E574). Roughly
// a hundred Apt functions reach the active context through it: the loader, the
// file linker, the animation director, the action interpreter's root, etc.
//
// LAYOUT (48 bytes / 12 dwords, proven by AptTarget::AptTarget @0x82B00160 which
// pool-allocates 48 bytes and by AptTarget::Shutdown @0x82B02328 which frees the
// sub-objects). The constructor first stores defaults (64/64/64/512/512/256) into
// the six leading dwords then overwrites them from the AptUpdateParams block:
//     +0x00 mnConfigA   = params[0]   ) capacity/config values the context keeps
//     +0x04 mnConfigB   = params[1]   ) for its sub-pools; copied STRAIGHT from
//     +0x08 mnConfigC   = params[2]   ) the AptUpdateParams passed to
//     +0x0C mnConfigD   = params[3]   ) AptUpdateInitialize (x64 ctor vmovups+
//     +0x10 mnConfigE   = params[4]   ) vmovsd copy). FLAG: the exact per-field
//     +0x14 mnConfigF   = params[5]   ) pool meaning is not yet pinned.
//     +0x18 mpAnimationTarget  AptAnimationTarget*  (88-byte director; pool-alloc'd
//                                in the ctor; GetAnimationTarget @0x82AD5770 returns it)
//     +0x1C mpLoader            AptLoader*           (4-byte loader wrapper; ~AptLoader
//                                + Deallocate(4) in Shutdown; AptLinker::Update calls
//                                AptLoader::Update(off_8324E574->mpLoader))
//     +0x20 mpLinker            AptLinker*           (24-byte file linker; constructed
//                                inline in the ctor; AptLinker scalar-deleting-dtor in Shutdown)
//     +0x30 mpNext              AptTarget*  the target instance-list NEXT link
//     +0x38 mpPrevious          AptTarget*  the target instance-list PREV link
//     +0x40 mppRenderRootAnchor the render-root anchor cell (pool-alloc'd, zeroed)
//
// Member access is BY NAME; the X360 byte offsets above are documentation only.
// AptAnimationTarget (88 bytes) and AptLinker (24 bytes) are forward-declared here
// (held by pointer) and homed in their own follow-on TUs; AptLoader is already homed.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptExport.h"
#include "types.hpp"
#include "eathread/eathread_storage.h"                       // EA::Thread::ThreadLocalStorage (gAptTargetTls)

#include "SDKs/EATech/include/Apt/AptRenderTreeManager.h"   // _AptRenderItemRootList (mppRenderRootAnchor)
#include "SDKs/EATech/Apt/DogmaAllocator.h"                 // DOGMA_PoolManager (the operator delete)
#include "SDKs/EATech/include/Apt/AptDefine.h"              // gpNonGCPoolManager
#include "SDKs/EATech/include/Apt/Apt.h"                    // AptInitParmsT / AptTargetInitParams (the constructors' parameters)

struct AptAnimationTarget;   // +0x18 -- the 88-byte animation director (own TU)
struct AptLoader;            // +0x1C -- homed in AptLoader.h (held by pointer here)
struct AptLinker;            // +0x20 -- the 24-byte file linker (own TU)

struct AptTarget
{
    // ---- the sizing block (DWARF Apt.h:989 AptTargetInitParams, 24 bytes at +0x00) ----
    // Both constructors default it (64/64/64/512/512/256: the dead stores at 0x82B00170.. and
    // 0x82B002B0..) and then fill it: 0x82B002A0 copies a caller's block (memcpy 0x18),
    // 0x82B00160 maps an AptInitParmsT through CopyAptInitParms.
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found for the member; ARTIST 0x82B00160 / 0x82B002A0
    AptTargetInitParams mInitParams;   // +0x00

    // ---- the context's owned sub-objects (x64 offsets) ----
    AptAnimationTarget* mpAnimationTarget;   // +0x18
    AptLoader*          mpLoader;            // +0x20
    AptLinker*          mpLinker;            // +0x28
    // x64 ?GetNext/?SetNext/?GetPrevious/?SetPrevious (@0x1408394B0/0x1408426E0/
    // 0x140839800/0x140842710) type these AptTarget* -- the target instance-list links.
    AptTarget*          mpNext;              // +0x30
    AptTarget*          mpPrevious;          // +0x38
    // +0x40 -- the render-root ANCHOR cell: a one-pointer slot (pool-allocated +
    // zeroed by the ctor) holding the head of the per-target _AptRenderItemRootList
    // chain. Shutdown frees it (inline on the owning thread, else deferred to the
    // render-manager queue). x64 ?GetRenderManager@ @0x140839A20 reads it.
    AptRenderTreeManager::_AptRenderItemRootList** mppRenderRootAnchor;   // +0x40

    // Layout pinned against the x64 XB1 export (never called; member body gives
    // complete-class offsetof context).
    static void _AssertLayout()
    {
    }

    // GetAnimationTarget @0x82AD5770 -- the active animation director (+0x18).
    // X360 body: `lwz r3,0x18(r3); blr`.
    APT_EXPORT AptAnimationTarget* GetAnimationTarget() const { return mpAnimationTarget; }

    // GetRenderManager -- the reference's AptTarget::GetRenderManager (AptTarget.h:119): the target's render-tree
    // manager. ARTIST reads it as `gpAptTarget->+0x2C` with no null test at every caller (0x82AE1C8C, 0x82AE66B4,
    // 0x82AECD64, 0x82AEE73C); that slot is the render-root anchor cell, which the manager's leading member
    // (mpRootList) aliases (AptCurrentRenderTreeManager, AptRenderTreeManager.cpp), hence the cast.
    APT_EXPORT AptRenderTreeManager* GetRenderManager() const { return reinterpret_cast<AptRenderTreeManager*>(mppRenderRootAnchor); }

    // SetNext (x64 @0x1408426E0, void return) -- store the next instance-list link.
    APT_EXPORT void SetNext(AptTarget* pNext) { mpNext = pNext; }
    APT_EXPORT AptTarget* GetNext() const { return mpNext; }                 // x64 @0x1408394B0
    APT_EXPORT void SetPrevious(AptTarget* pPrev) { mpPrevious = pPrev; }    // x64 @0x140842710
    APT_EXPORT AptTarget* GetPrevious() const { return mpPrevious; }         // x64 @0x140839800

    // GetLoader @PS3 _ZN9AptTarget9GetLoaderEv @0xF15E60 -- the loader the target
    // holds at +0x1C (`return *(this + 7);`). Body in AptTarget.cpp.
    APT_EXPORT AptLoader* GetLoader();

    // ctor @0x82B00160 / Shutdown @0x82B02328 -- the AptTarget lifecycle (allocates /
    // tears down mpAnimationTarget + mpLoader + mpLinker + the render-root anchor).
    // Bodies in AptTarget.cpp.
    explicit AptTarget(const AptInitParmsT* lpInitParms);          // 0x82B00160
    explicit AptTarget(const AptTargetInitParams* lpTargetParams); // 0x82B002A0 (unnamed export; name request)
    void Shutdown();
    // PS3 _ZN9AptTargetD1Ev @0x825920; ARTIST expands it at 0x82B0AC40..0x82B0AC54.
    ~AptTarget() { Shutdown(); }

    // Pool blocks of 0x30 bytes from 0x8324D808.
    static void* operator new(size_t size) { return gpNonGCPoolManager->Allocate(size); }   // 0x82B00410
    static void operator delete(void* p, size_t size) { gpNonGCPoolManager->Deallocate(p, size); }
};

// The Apt context/director singletons -- the same active AptTarget* under three X360
// aliases (current / default / per-thread-TLS), set by AptUpdateInitialize. Declared
// extern here; defined by the Apt update TU. gpAptTarget (off_8324E574) is the
// canonical "current context" pointer every Apt subsystem dereferences.
extern AptTarget* gpAptTargetCurrent;   // X360 off_8324E570  (HEAD of the instance list)
extern AptTarget* gpAptTarget;          // X360 off_8324E574  (the CURRENT context)

// The reference's GetTargetSim() (Apt.inl:40): the current simulation target, gpCurrentTargetSim on the console.
APT_EXPORT inline AptTarget* GetTargetSim() { return gpAptTarget; }            // @0x82AD5C30
extern AptTarget* gpAptTargetTLS;       // X360 off_8324E578

// The current render target. @0x82AD5C40
APT_EXPORT inline AptTarget* GetTargetRender() { return gpAptTargetTLS; }

// The thread's current target (X360 unk_8324E814, PS3 gTLSCurrentTarget), read by GetTarget(). @0x82AD5C50
extern EA::Thread::ThreadLocalStorage gAptTargetTls;
APT_EXPORT inline void SetTLSTarget(AptTarget* pTarget) { gAptTargetTls.SetValue(pTarget); }

// The running count of created target instances (X360 dword_8324E57C). Bumped by
// AptCreateTargetInstance. Defined in AptTarget.cpp.
extern int gAptTargetInstanceCount;     // X360 dword_8324E57C

// ---------------------------------------------------------------------------
// The target-instance create / select-current orchestration (X360
// AptCreateTargetInstance @0x82B003B0 + AptChangeTargetInstance @0x82ADB768). The
// host bring-up calls these (alongside the AptUpdateInitialize chain, AptInit.cpp)
// to stand up + select the per-process Apt context. Bodies in AptTarget.cpp.
//   AptCreateTargetInstance(params) -- allocate+construct an AptTarget from the
//       AptUpdateParams block, append it to the instance list, return it.
//   AptChangeTargetInstance(target)  -- make `target` the current context (sets
//       gpAptTarget/gpAptTargetTLS + the GetTarget() TLS mirror).
//   AptDestroyTargetInstance(target) -- unlink `target` from the instance list +
//       the three context globals, tear it down (AptTarget::Shutdown) and free it.
// ---------------------------------------------------------------------------
AptTarget* AptCreateTargetInstance(const AptTargetInitParams* pParams);
void       AptChangeTargetInstance(AptTarget* pTarget);
void       AptDestroyTargetInstance(AptTarget* pTarget);

// ---------------------------------------------------------------------------
// The per-frame update drivers (bodies in AptUpdate.cpp).
//   AptUpdate @0x82B0DB68        -- run the CURRENT target's frame pacer (bank the
//       elapsed ms on the root movie, tick once per authored frame period, run the
//       deferred generalised-process pass), then flush the GC deferred releases.
//       B4Extern PDB names the entry `void AptUpdate(unsigned int nDeltaTime)`;
//       the Paradise build adds the depth-layer mask + banked-frame cap.
//   AptUpdateTarget @0x82B0DE80  -- AptUpdate with pTarget swapped in as the
//       current context (the CgsGui::AptAux::Update entry point: (ms, -1, 16)).
// ---------------------------------------------------------------------------
void AptUpdate(int nElapsedMs, int nDepthLayerMask, int nMaxBankedFrames);
void AptUpdateTarget(AptTarget* pTarget, int nElapsedMs, int nDepthLayerMask,
                     int nMaxBankedFrames);
