// ===========================================================================
// EATech Apt -- AptCIH behavioural follow-ons (batch 1).   DECOMPILED from the
// X360 ARTIST.XEX. The node core (ctor/dtor/GC virtuals/state-flag-link/name
// accessors + the type predicates + SetDirtyState) lives in AptCIH.cpp; this file
// carries the standalone behavioural methods as they are reconstructed + verified.
//   GetFirstChild 0x82ADC938 / ContainsNativeHashVirtual 0x82AD74B8 /
//   HasEventMember 0x82AD74E0 / ForceCleanNativeHash 0x82AF2338 /
//   GetAnimationInst 0x82B7B358 / GetCosAngle 0x82AD7448.
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE2F30 and 0x82AE72E8.

#include "SDKs/EATech/include/Apt/AptCIH.h"
#include "SDKs/EATech/include/Apt/AptNativeFunction.h"
#include "SDKs/EATech/include/Apt/AptCIHNativeFunctionHelper.h"
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"            // GetTypeTag / mpProperties
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"  // mDisplayList (sprite-base child list)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h"   // GetAnimationInst downcast
#include "SDKs/EATech/include/Apt/AptDisplayList.h"              // mpHead / AptDisplayListState::mpFirst / AsState
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"         // insert / AddToDelayReleaseList
#include "SDKs/EATech/include/Apt/AptRenderItem.h"               // GetRenderItem / CopyRenderDataFrom
#include "SDKs/EATech/include/Apt/AptNativeHash.h"               // mnEventHandlerMask / mp__Proto__ / DestroyGCPointers
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"            // AptMatrix a/b/c
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"            // AptCXForm (writable colour return)
#include "SDKs/EATech/include/Apt/AptRenderTreeManager.h"        // AptCurrentRenderTreeManager + Update_Item*
#include "SDKs/EATech/include/Apt/AptTarget.h"                   // gpAptTarget (the Apt context singleton)
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"          // AptAnimationTarget (animation director)
#include "SDKs/EATech/include/Apt/AptLinker.h"                   // AptLinker::CancelLoad (mpLinker @+0x20)
#include "SDKs/EATech/include/Apt/AptActionQueue.h"              // AptActionQueueC::RemoveActionFor (mpActionQueue)
#include "SDKs/EATech/include/Apt/AptRenderingContext.h"         // multMatrix + gAptIdentityMatrix
#include "SDKs/EATech/include/Apt/AptCharacterShape.h"           // shape/static-text leaf bounds (mBounds@+0x10)
#include "SDKs/EATech/include/Apt/AptRenderItemDynamicText.h"     // dyn-text leaf bounds (GetBoundsConst)
#include "SDKs/EATech/include/Apt/AptStd/AptRect.h"               // AptRect (bounds accumulator)
#include "SDKs/EATech/include/Apt/AptDefine.h"                   // gpNonGCPoolManager
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"        // [licence-icon] getVariable (ProcessCustomControls)
#include "SDKs/EATech/include/Apt/Apt.h"                         // [licence-icon] gAptFuncs custom-control hooks, AptInitParmsT
#include "SDKs/EATech/Apt/AptInit.h"                             // gAptInitParms (bCustomControlUseZid)
#include "SDKs/EATech/include/Apt/AptRenderItemCustomControl.h"  // [licence-icon] CopyFromSprite / descriptor setters
#include "SDKs/EATech/include/Apt/AptRenderHooks.h"              // [licence-icon] custom-control host hooks
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"          // [licence-icon] AptString::GetInternalString
#include "SDKs/EATech/Apt/DogmaAllocator.h"                      // DOGMA_PoolManager
#include "SDKs/EATech/Apt/AptValueGCPoolManager.h"               // gpGCPoolManager Allocate/Deallocate
#include "SDKs/EATech/Apt/AptValueGCAllocator.h"                 // AptValueGC_MemItem::SetIsAllocated
#include "SDKs/EATech/include/Apt/AptActionQueue.h"              // AptActionQueueC (queueClipEvents enqueue)
#include "SDKs/EATech/include/Apt/AptPseudoDisplayList.h"        // mergeState shim cast target
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"         // gAptActionInterpreter (the clip-event immediate run)
#include "SDKs/EATech/include/Apt/AptScriptFunctionByteCodeBlock.h" // the onLoad/onUnload block wrapper
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"            // findChild / getIsDefined
#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"      // the operand-stack pop (the unload-call tail)
#include "SDKs/EATech/include/Apt/Apt.h"                          // AptUserFunctions (gAptFuncs.pfnOnUnload -- the PreDestroy notify slot)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h"    // mAnimationFilePtr (the zombie file-state swap)
#include "SDKs/EATech/include/Apt/AptFile.h"                      // mnState / mnField12 / mFileName
#include "SDKs/EATech/include/Apt/AptGC.h"                        // AptPartialGarbageCollection (ClearCIH's zombie tail)


#include <cmath>   // sqrtf
#include <cfloat>  // FLT_MAX (ARTIST 7F7FFFFF)





// The "null input" context id queueClipEvents stamps on an enterFrame enqueue
// (console gNullInput; defined in AptGlobals.cpp).
extern int gnAptActionFrameId;   // dword_8324E514

// The undefined singleton (off_8324D814) the cleared event slots reset to.
extern AptValue* gpUndefinedValue;

// The shutdown flag (byte_8324E7C9) gating the unload-event tail.

// The process-wide AS action interpreter (off_8324E760; defined in AptGlobals.cpp).
extern AptActionInterpreter gAptActionInterpreter;

// ---------------------------------------------------------------------------
// GetFirstChild @0x82ADC938 -- the first placed child of this node. Only the
// sprite-base character instances (movie-clip type 5 / animation type 9) carry a
// child display list (AptCharacterSpriteInstBase::mDisplayList, a subtype member
// outside the AptCharacterInst base); every other character type has no children,
// so the result is null. For a sprite-base node the child list's head node is read
// (lazily pool-allocated, so it can be null), and its first listed AptCIH returned.
// The X360 reads mpCharacterInst directly (no null guard -- only called on placed
// nodes that own an instance).
// ---------------------------------------------------------------------------
AptCIH* AptCIH::GetFirstChild() const
{
    // The reference's body (AptCIH.inl:791, without its button arm): the child list's state is tested through the
    // accessor's value (signed compare, 0x82ADC968) and the first listed node read from it.
    if (IsSpriteInstBase())
    {
        const AptCharacterSpriteInstBase* base = GetSpriteInstBase();
        if (base->mDisplayList.AsState())
        {
            const AptDisplayListState* state = base->mDisplayList.AsState();
            return state->GetFirstItem();
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// ContainsNativeHashVirtual @0x82AD74B8 -- AptValue vtbl[3] override. The X360
// body inlines GetNativeHash (read mpCharacterInst, null-guard, read its
// mpProperties) and coerces the result to a boolean. Reuse GetNativeHash so the
// null-guard stays in one place.
// ---------------------------------------------------------------------------
bool AptCIH::ContainsNativeHashVirtual() const
{
    return GetNativeHash() != 0;
}

// ---------------------------------------------------------------------------
// HasEventMember @0x82AD74E0 -- does this value (or anything up its __proto__
// chain) carry an AS event handler in nEventMask? A tight prototype-chain walk:
// each link's native hash is reached through GetNativeHashVirtual() (AptValue
// slot 2); a plain value returns null (chain end), an AptValueWithHash/AptObject/
// AptCIH returns its property table. Returns the masked int (not a bool) -- the
// callers (HasMouseEvent / objectMemberSet) use it as a truthiness test.
// ---------------------------------------------------------------------------
int AptCIH::HasEventMember(int nEventMask)
{
    // The reference's body (AptCIH.cpp HasEventMember): ARTIST enters the loop at the virtual call (0x82AD74F4 jumps to
    // 0x82AD7510).
    AptNativeHash* pHash = GetNativeHashVirtual();

    while (pHash)
    {
        int32_t iRet = pHash->HasEventHandler(nEventMask);
        if (iRet) return iRet;
        AptValue* pProto = pHash->Get__Proto__();
        if (pProto)
        {
            pHash = pProto->GetNativeHashVirtual();
        }
        else
        {
            break;
        }
    }
    // Not found in CIH or prototype chain
    return 0;
}

// ARTIST 0x82AF2338. Release hash references before freeing the hash, then
// reload the character instance before clearing its property slot.
void AptCIH::ForceCleanNativeHash()
{
    AptNativeHash* pHash = GetCharacterInst()->mpProperties;
    if (pHash)
    {
        pHash->DestroyGCPointers();
        delete pHash;
        GetCharacterInst()->mpProperties = 0;
    }
}

// ---------------------------------------------------------------------------
// FindAndSetEvents @0x82B02740 -- bind the built-in AS clip/button event handlers.
//
// The X360 walks a static descriptor table (dword_82F72DB4 .. dword_82F72DE4, six
// 8-byte {eventMask, nameIndex} pairs, EXTRACTED from the decrypted XEX below). For
// each descriptor whose event bit is not already set in this node's native-hash event
// mask AND that names a real handler (mask & 0x201C7), it resolves the named child
// against the interned AS-name pool (AptValue::findChild(&StringPool::saConstant[index]));
// when the child exists the event bit is OR'd into the hash mask. The return is 1 iff
// any of the "needs a per-frame update tick" events (mask 0x200C0) was newly bound.
// ---------------------------------------------------------------------------

// (The handler-name strings live in the interned AS-name pool StringPool::saConstant
// -- console dword_8324E580; the earlier zeroed gAptEventNameTable alias is retired
// from this reader, see the note inside FindAndSetEvents.)

// The reference's file-scope `ClipEventType _aClipEvents[]` (AptCIH.cpp:124, non-static: .data), here the six entries
// ARTIST holds at 0x82F72DB4..0x82F72DE4 (flag, name index into StringPool::saConstant).
struct ClipEventType
{
    uint32_t nFlag;
    uint32_t eName;
};

ClipEventType _aClipEvents[] = {
    { 0x00000002u, 56u },
    { 0x00000080u, 58u },
    { 0x00000040u, 57u },
    { 0x00000001u, 59u },
    { 0x00000004u, 69u },
    { 0x00000100u, 53u },
};
#define APTACTION_CLIP_EVENT_ARRAY_SIZE 6

int AptCIH::FindAndSetEvents()
{
    // First check if the event was defined in the instance of the sprite (reference AptCIH.cpp:6049): the hash comes
    // through the virtual GetNativeHashVirtual (ARTIST 0x82B02754..0x82B02760, vtable slot 2), with no null test.
    int iFound = 0;
    AptNativeHash* pNativeHash = GetNativeHashVirtual();

    for (int i = 0; i < APTACTION_CLIP_EVENT_ARRAY_SIZE; i++)
    {
        // 0x201C7 is AptEventActionFlag_AllEvents, 0x200C0 the key / mouse events (ARTIST 0x82B02790 / 0x82B027D0).
        if (!pNativeHash->HasEventHandler(_aClipEvents[i].nFlag) && (_aClipEvents[i].nFlag & 0x000201C7u))
        {
            AptValue* pRet = findChild(&StringPool::saConstant[_aClipEvents[i].eName], 0);
            if (pRet)
            {
                pNativeHash->SetEventHandler(_aClipEvents[i].nFlag);
                if (_aClipEvents[i].nFlag & 0x000200C0u)
                {
                    iFound = 1;
                }
            }
        }
    }
    return iFound;
}

// ---------------------------------------------------------------------------
// GetAnimationInst @0x82B7B358 -- mpCharacterInst narrowed to the concrete
// animation subtype. The X360 is a bare `lwz r3, 0x20(r3); blr` (mpCharacterInst
// at dword [8]); the caller has already confirmed IsAnimationInst (type tag 9),
// so no guard is emitted. The downcast is well-formed (AptCharacterAnimationInst
// derives, through AptCharacterSpriteInstBase, from AptCharacterInst).
// ---------------------------------------------------------------------------
AptCharacterAnimationInst* AptCIH::GetAnimationInst() const
{
    return static_cast<AptCharacterAnimationInst*>(mpCharacterInst);
}

// ---------------------------------------------------------------------------
// SetCharacterInst @0x82B00548 -- install (or replace) this node's character inst.
//
// A null pCharacterInst is replaced by a freshly built "none" instance (the X360
// inlines CreateCharacterInst(nullptr): a DOGMA-pool alloc + the base ctor + the base
// vtable). When the (resolved) instance differs from the current one, it is stored and
// the OLD instance is retired: its render data is optionally moved into the new one
// (bMoveRenderData -- AS reparent), its per-frame animation timer functions are removed
// when it was an animation node (the new instance's type tag == 9, console mask
// 0x24000000), it is GC-torn-down + freed, and the render tree is told the item moved.
// Both the replace path and the no-old path end in Update_ItemMoved.
//   field map: mpCharacterInst @[c:0x20]; the new inst's mTypeFlags @[c:+0x08]
//   (type tag in bits 26..31); the animation tag is 9 (0x24000000 >> 26).
// ---------------------------------------------------------------------------

// AptAnimationTarget::RemoveTimerFunctions @0x82AE4320 -- remove every per-frame
// timer/event function this node registered against the animation director; now called
// directly on the member (the AptAnimationTarget_RemoveTimerFunctions shim is retired).

// The body is the reference's (AptCIH.cpp:411): a null instance becomes the level instance
// CreateCharacterInst(NULL) builds (ARTIST expands it at 0x82B00560..0x82B005A0); the new instance is stored
// BEFORE the old one is retired, and the node's render item move is told to the render tree through
// AptCharacterInst::ItemMoved (ARTIST expands its GetTargetSim()->GetRenderManager() body at 0x82B00618).
void AptCIH::SetCharacterInst(AptCharacterInst* pData, bool bMoveDataFromCurrent)
{
    if (pData == NULL)
    {
        pData = AptCharacterInst::CreateCharacterInst(NULL);
    }

    if (pData != mpCharacterInst)
    {
        AptCharacterInst* pOldCharInst = mpCharacterInst;
        mpCharacterInst = pData;

        if (pOldCharInst != NULL)
        {
            if (bMoveDataFromCurrent)
                mpCharacterInst->MoveRenderDataFrom(pOldCharInst);

            if (IsAnimationInst())
            {
                GetTargetSim()->GetAnimationTarget()->RemoveTimerFunctions(this);
            }

            pOldCharInst->DestroyGCPointers();
            delete pOldCharInst;
        }

        AptCharacterInst::ItemMoved(this);
    }
}

// ---------------------------------------------------------------------------
// GetCosAngle @0x82AD7448 -- extract cos(theta) from an affine transform's first
// column (a, b). Static helper (the X360 takes the matrix pointer in r3, not a CIH
// `this`). When the rotation terms b and c are both exactly zero there is no
// rotation, so cos(theta) = 1; otherwise normalise the first column:
// a / sqrt(a*a + b*b). All ops are single-precision in the asm.
// ---------------------------------------------------------------------------
float AptCIH::GetCosAngle(const AptMatrix* pMatrix)
{
    if (pMatrix->b == 0.0f && pMatrix->c == 0.0f)
        return 1.0f;

    return pMatrix->a / sqrtf(pMatrix->a * pMatrix->a + pMatrix->b * pMatrix->b);
}

// ---------------------------------------------------------------------------
// Remove @0x82AFC0B0 -- tear this node out of the live scene.
//
// X360 signature: __fastcall(r3=this, r4=bClearGCRoots), forwarded verbatim to
// ClearCIH. The pseudocode's `int` return is a codegen artifact -- the body ends
// by tail-calling AptValue::Release() (vtable slot +4, void here) and the sole
// caller (AptDisplayListState::AddToDelayReleaseList) discards it -> void.
//   refcount>1 test: lwz r11,4(this); rlwinm 0,6,17; cmplwi 0x4000; ble -- the
//       0x03FFC000 field is a 12-bit count (LSB bit14), so 0x4000 == 1: getRefCount()>1.
//   CIH-state test:  lwz r11,0xC(this); rlwinm. 0,1,2 (mask 0x60000000) -- the
//       setIsDefined(false) is gated on GetCIHState() == 0.
// ---------------------------------------------------------------------------
void AptCIH::Remove(bool bClearGCRoots)
{
    // Cancel any in-flight asset load + drop the queued ActionScript actions
    // (through the Apt context singleton gpAptTarget, as the X360 inlines them).
    GetTargetSim()->mpLinker->CancelLoad(this);   // X360 @0x82AFC0C8 (inlined accessor)
    GetTargetSim()->mpAnimationTarget->mpActionQueue->RemoveActionFor(this);   // ARTIST @0x82AFC0D8

    // Tear down the placed/character state.
    ClearCIH(bClearGCRoots);

    // If anything outside the display list still references this node, it survives
    // as an AS-visible "zombie" but must leave the scene: unhook it from the render
    // tree and -- unless it is mid-transition (a non-zero CIH state) -- mark it undefined.
    if (getRefCount() > 1)
    {
        // ARTIST's older form (0x82AFC108..0x82AFC130): the render tree hears about this node's links being
        // cleared; the manager is read from the target at each call, with no null test.
        GetTargetSim()->GetRenderManager()->Update_ItemNextSiblingChanged(this, gnCurrUpdateTick);
        AptCharacterInst::ItemFirstChildChanged(this);

        if (GetCIHState() == 0)
            setIsDefined(false);
    }

    // Drop the display list's own reference on this node (X360 vtable slot +4).
    Release();
}

// ---------------------------------------------------------------------------
// ReplaceZombieChild @0x82AFE098 -- replace a "zombie" child node in this
// container's child display list with a freshly constructed replacement.
//
// Only the sprite-base character instances (movie-clip type 5 / animation type 9)
// carry a child display list (AptCharacterSpriteInstBase::mDisplayList); every
// other character type has none, so the call is a no-op returning `this`. When the
// list exists: the replacement inherits the zombie's instance name + its render
// item's visual state (transforms/visibility, via AptRenderItem::CopyRenderDataFrom);
// the zombie is unlinked + queued on the list's delayed-release list (so a node
// swapped mid-tick is released safely after the walk); and the replacement is
// inserted immediately after the zombie's former previous sibling, taking its depth
// slot. The sole caller (AptLinker::ConvertToZombie) discards the result; ARTIST's copy returns nothing (0x82AFE098..0x82AFE140
// ends in the call to insert, whose result is dropped), as the reference declares it (AptCIH.cpp:2707 `void`).
// ---------------------------------------------------------------------------
void AptCIH::ReplaceZombieChild(AptCIH* pNew, AptCIH* pOld)
{
    AptDisplayListState* pState = GetDisplayListState();
    if (pState == 0)
    {
        return;
    }

    // Remember where the zombie sat (its previous sibling) before unlinking it.
    AptCIH* pPrevious = pOld->GetDisplayListPrevious();

    // The replacement inherits the zombie's instance name + render visual state.
    pNew->SetInstanceName(pOld->GetInstanceName());

    pNew->GetCharacterInst()->CopyRenderDataFrom(pOld->GetCharacterInst());

    // Unlink the zombie from the live list (queued for delayed release), then link
    // the replacement into the zombie's former position.
    pState->AddToDelayReleaseList(pOld, false);
    pState->insert(pPrevious, pNew);
}

// ===========================================================================
// Behavioural batch 2 -- delegated transform / flag / native-hash accessors.
// Each forwards through the char inst's (writable) render item or its property
// hash; reconstructed + adversarially verified against the X360 asm.
// ===========================================================================

// GetPositionMatrixConst @0x82ADC2F0 -- the node's position transform (identity
// when unset). Inlined chain mpCharacterInst->mpRenderItem->mpPositionMatrix with
// the identity-matrix fallback == AptRenderItem::GetPositionMatrixConst().
const AptMatrix* AptCIH::GetPositionMatrixConst() const
{
    return GetCharacterInst()->GetRenderItem()->GetPositionMatrixConst();
}

// GetColorMatrixConst @0x82ADC318 -- the node's colour transform (identity CXForm
// when unset), through the char inst's render item.
const AptCXForm* AptCIH::GetColorMatrixConst() const
{
    return GetCharacterInst()->GetColorMatrixConst();
}

// GetPositionMatrixWritable @0x82AE6730 -- the tick-writable position matrix (lazily
// allocates an identity AptMatrix on first write), via the writable render item.
AptMatrix* AptCIH::GetPositionMatrixWritable()
{
    return GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable();
}

// GetColorMatrixWritable @0x82AE6758 -- the tick-writable colour transform (lazy-
// allocated), via the writable render item.
AptCXForm* AptCIH::GetColorMatrixWritable()
{
    return GetCharacterInst()->GetRenderItemWritable()->GetColorMatrixWritable();
}

// SetDepth @0x82AE2300 -- stamp the render depth into the char inst's WRITABLE
// render item (a halfword store of the 16-bit depth); returns that render item.
AptRenderItem* AptCIH::SetDepth(int16_t nDepth)
{
    AptRenderItem* pItem = GetCharacterInst()->GetRenderItemWritable();
    pItem->SetDepth(nDepth);   // x64 QEAAXH@Z: void -- the item pointer is this fn's return
    return pItem;
}

// GetIsPlaying @0x82AD5C00 -- the movie-clip play-head state (bIsPlaying, x64 bit 25
// of the sprite-base inst's mnClipActionFlags; X360 reversed bit 6). Only valid on a
// sprite-base node; the X360 reads mpCharacterInst unconditionally (no null/type guard).
bool AptCIH::GetIsPlaying() const
{
    const AptCharacterSpriteInstBase* pSpriteInst =
        static_cast<const AptCharacterSpriteInstBase*>(mpCharacterInst);
    return pSpriteInst->mbIsPlaying != 0;
}

// SetEventHandler @0x82AD5B48 -- OR nEventMask into the per-instance property hash's
// packed event-handler mask (inlined GetNativeHash + AptNativeHash::SetEventHandler;
// the mask write is not null-guarded -- callers only invoke once a hash exists).
void AptCIH::SetEventHandler(int nEventMask)
{
    GetNativeHash()->SetEventHandler(nEventMask);
}

// RemoveEventHandler @0x82AD5B70 -- clear the given AS event-handler bits in the
// per-instance property-hash mask (inlined GetNativeHash + AptNativeHash::
// RemoveEventHandler; likewise not null-guarded).
void AptCIH::RemoveEventHandler(int32_t nMask)
{
    GetNativeHash()->RemoveEventHandler(nMask);
}

// SetHasMask @0x82AE22B8 -- set the has-mask flag + (un)bind the mask render item,
// delegating to the char inst's writable render item.
void AptCIH::SetHasMask(bool bHasMask, AptRenderItem* pMask)
{
    GetCharacterInst()->SetHasMask(bHasMask, pMask);
}

// SetIsInserted @0x82AECE40 is header-inline (AptCIH.h, after the class), as the reference declares it
// (AptCIH.h:445 APT_INLINE, body AptCIH.inl:394).

// ===========================================================================
// Behavioural batch 3 -- GC-value pool allocation + the Release override.
// ===========================================================================

// operator new @0x82AE5B90 -- AptCIH is an AptValueGC value: allocate from the GC
// value pool (gpGCPoolManager) and mark the AptValueGC_MemItem header allocated.
// No pool null test on the console (0x82AE5BA8 loads the pool and calls Allocate).
void* AptCIH::operator new(size_t size)
{
    return gpGCPoolManager->AllocateAptValueGC(size);
}

// operator delete @0x82AE72E8 -- free the GC block; on a successful free clear the
// AptValueGC_MemItem allocated flag (the inlined DeallocateAptValueGC form).
void AptCIH::operator delete(void* p, size_t size)
{
    if (gpGCPoolManager->Deallocate(p, size))
        reinterpret_cast<AptValueGC_MemItem*>(p)->SetIsAllocated(gAptValueGCSizeOffset, false);
}

// Release @0x82AE7390 -- AptValue vtbl[1] override. A CIH that is in state 1 and
// singly-referenced (only the display list holds it) pins itself: Release is a
// deliberate no-op (the X360 leaves `this` in r3 without decrementing). Any other
// state, or any refcount != 1, runs the normal AptValue::Release.
void AptCIH::Release()
{
    if (GetCIHState() != 1u || getRefCount() != 1u)
    {
        AptValue::Release();
        return;
    }
    // CIHState == 1 && refcount == 1: singly-owned, pinned -> no-op.
}

// ---------------------------------------------------------------------------
// SetMask @0x82AF6650 -- wire (or tear down) the mask MASTER/SLAVE relationship.
// `this` is the MASTER (the node setMask is invoked on); pMask is the SLAVE
// (the node made into a mask). "#!MASKSLAVE!#" lives on the slave's hash -> the
// master; "#!MASKMASTER!#" lives on the master's hash -> the slave. The matrix
// handed to the slave is its world transform concatenated up the master's parent
// chain. The reference's AptCIH::SetMask (AptCIH.cpp:7313) in ARTIST's older form: each hash key is built where it is used
// (ARTIST 0x82AF6748 / 0x82AF6798 / 0x82AF6848 / 0x82AF6890 / 0x82AF68..., InitFromBuffer then DecreaseInternalRefCount at the end of
// its scope), the render-tree notification is AptCharacterInst::SetMaskedItem (GetTargetSim()->GetRenderManager() and the tick read at
// the call, 0x82AF6730..0x82AF6744), and the native hash is read through GetNativeHash() with no null guard on its users.
// ---------------------------------------------------------------------------
void AptCIH::SetMask(AptCIH* pMask)
{
    // Only a defined character-instance-handle (or the CIHNone placeholder) is a
    // legal mask slave; anything else -> no-op (ARTIST 0x82AF6664..0x82AF6694).
    if (!pMask->isCIH())
        return;

    // (1) If THIS master already carries a mask, tear that prior wiring down.
    if (HasMask())
    {
        if (HasMask())
        {
            AptCIH* pMyMask = GetMask();
            if (pMyMask != NULL)
            {
                pMyMask->mpCharacterInst->GetRenderItemWritable()->SetIsMask(false, NULL);
                pMyMask->SetGeneralizedProcessDirtyState(false);
                AptCharacterInst::SetMaskedItem(pMask, false);
                const EAStringC hashKey("#!MASKSLAVE!#");
                AptNativeHash* pHash = pMyMask->GetNativeHash();
                pHash->Unset(hashKey);
            }
        }

        if (ContainsNativeHashVirtual())
        {
            const EAStringC hashKey("#!MASKMASTER!#");
            AptNativeHash* pHash = GetNativeHash();
            pHash->Unset(hashKey);
        }
    }

    if (pMask->isCIH())
    {
        // (2) If the requested slave is ALREADY a mask (for another master), unhook it.
        if (pMask->IsMask())
        {
            pMask->mpCharacterInst->GetRenderItemWritable()->SetIsMask(false, NULL);
            pMask->SetGeneralizedProcessDirtyState(false);
            AptCharacterInst::SetMaskedItem(pMask, false);
            const EAStringC hashKey("#!MASKSLAVE!#");
            AptNativeHash* pHash = pMask->GetNativeHash();
            AptValue* pMaskedItem = pHash->Lookup(hashKey);

            static_cast<AptCIH*>(pMaskedItem)->mpCharacterInst->GetRenderItemWritable()->SetHasMask(false, NULL);

            const EAStringC hashKey2("#!MASKMASTER!#");
            AptNativeHash* pHash2 = static_cast<AptCIH*>(pMaskedItem)->GetNativeHash();
            pHash2->Unset(hashKey2);
            pHash->Unset(hashKey);
        }

        // (3) Build the slave's world mask matrix from the master's parent chain.
        AptMatrix maskMatrix = gAptIdentityMatrix;
        for (AptCIH* pAncestor = mpDisplayListParent; pAncestor;
             pAncestor = pAncestor->mpDisplayListParent)
        {
            AptRenderingContext::multMatrix(&maskMatrix, pAncestor->GetPositionMatrixConst(), &maskMatrix);
        }

        // (4) Install the slave as a mask + cross-link master<->slave.
        pMask->mpCharacterInst->GetRenderItemWritable()->SetIsMask(true, &maskMatrix);
        pMask->SetGeneralizedProcessDirtyState(true);
        AptCharacterInst::SetMaskedItem(pMask, true);

        const EAStringC hashKey("#!MASKSLAVE!#");
        AptNativeHash* pHash = pMask->GetNativeHash();
        pHash->Set(hashKey, this);

        if (ContainsNativeHashVirtual())
        {
            const EAStringC hashKey2("#!MASKMASTER!#");
            pHash = GetNativeHash();
            pHash->Set(hashKey2, pMask);
        }
        SetHasMask(true, pMask->mpCharacterInst->GetRenderItemWritable());
    }
    else
    {
        SetHasMask(false, NULL);
    }
}

// ===========================================================================
// Behavioural batch 4 -- procedural-property reader + visibility.
// ===========================================================================

// ARTIST 0x82AE2C58 expands from an empty rectangle under the identity transform.
void AptCIH::GetBoundingRect(AptRect* pRect) const
{
    pRect->fLeft = FLT_MAX;
    pRect->fTop = FLT_MAX;
    pRect->fRight = -FLT_MAX;
    pRect->fBottom = -FLT_MAX;

    GetBoundingRect(gpAptRenderingContext, &gAptIdentityMatrix, pRect);

    if (pRect->fBottom == -FLT_MAX && pRect->fTop == FLT_MAX &&
        pRect->fLeft == FLT_MAX && pRect->fRight == -FLT_MAX)
    {
        pRect->fTop = 0.0f;
        pRect->fBottom = 0.0f;
        pRect->fRight = 0.0f;
        pRect->fLeft = 0.0f;
    }
}

// GetProceduralProperty @0x82AE2D10 -- the AS getProperty reader. The X360 indexes a
// 12-entry remap table (byte_82145248) to select one of twelve arms; the table bytes
// are ATTESTED from the 0x82145240 rodata dump (@+0x08: 4F 51 2B 40 00 09 0E 53 57
// 59 5B 5D, arm = loc_82AE2D80 + 4*byte), pinning every case label below -- 0 _x /
// 1 _y / 2 _xscale / 3 _yscale / 4 _width / 5 _height / 6 _rotation / 7 _alpha /
// 8-10 colour-translate R/G/B / 11 _visible, the same order SetProceduralProperty's
// word_82145258 jump table encodes. Each arm's behaviour is proven from the asm.
float AptCIH::GetProceduralProperty(AptProceduralProperty eProperty) const
{
    const AptMatrix* pPos = GetPositionMatrixConst();
    const AptCXForm* pCx  = GetColorMatrixConst();
    // flt_82002540 == 9.99999975e-05f -- the shared near-zero scale floor (the SAME
    // rodata constant SetProceduralProperty reads as 0.0001f /* 0x82002540 */ below); the
    // 0x82AE2D10 asm compares |b|/|c| against flt_82002540 at 0x82AE2DD8 / 0x82AE2E38
    // / 0x82AE2E8C. (The FLT_MIN stand-in "exact bits unread" park is retired.)
    const float kSkewEpsilon = 9.99999975e-05f;

    switch (eProperty)
    {
    case AptProceduralProperty_Width:   // _width -- bounding-rect extent on X
    {
        AptRect rect;
        GetBoundingRect(&rect);
        const float fWidth = rect.fRight - rect.fLeft;
        return (fWidth >= 0.0f) ? fWidth : 0.0f;
    }
    case AptProceduralProperty_Height:   // _height -- bounding-rect extent on Y
    {
        AptRect rect;
        GetBoundingRect(&rect);
        const float fHeight = rect.fBottom - rect.fTop;
        return (fHeight >= 0.0f) ? fHeight : 0.0f;
    }
    case AptProceduralProperty_Rotation:   // _rotation (degrees) -- cached authored angle (mpAssetString dual-use) or derived
        if (mpAssetString != 0)
            return *reinterpret_cast<const float*>(mpAssetString);
        if (!(fabsf(pPos->b) >= kSkewEpsilon) && !(fabsf(pPos->c) >= kSkewEpsilon))
            return 0.0f;
        {
            const float fAngleDeg = acosf(GetCosAngle(pPos)) * 57.29578f;
            return (pPos->b >= 0.0f) ? fAngleDeg : -fAngleDeg;
        }
    case AptProceduralProperty_XScale:   // _xscale (percent)
        if (!(fabsf(pPos->b) >= kSkewEpsilon) && !(fabsf(pPos->c) >= kSkewEpsilon))
            return pPos->a * 100.0f;
        return sqrtf(pPos->a * pPos->a + pPos->b * pPos->b) * 100.0f;
    case AptProceduralProperty_YScale:   // _yscale (percent)
        if (!(fabsf(pPos->b) >= kSkewEpsilon) && !(fabsf(pPos->c) >= kSkewEpsilon))
            return pPos->d * 100.0f;
        return sqrtf(pPos->c * pPos->c + pPos->d * pPos->d) * 100.0f;
    case AptProceduralProperty_X:   // _x -- translation X
        return pPos->tx;
    case AptProceduralProperty_Y:   // _y -- translation Y
        return pPos->ty;
    case AptProceduralProperty_Alpha:   // _alpha -- colour scale alpha (stored 0..255) as percent
        // flt_82145600 == 0x3EC8C8C9 == 0.392156869f (100/255), ATTESTED from the
        // 0x82145240 rodata dump @+0x3C0. (The old 0.3921569f literal rounds to
        // 0x3EC8C8CA -- one ulp ABOVE the console constant.) The scale-alpha field is
        // 0..255, not 0..1; cross-checked vs SetProceduralProperty's inverse store.
        return pCx->scale.GetValuef(AptColorHelper::Alpha) * 0.392156869f;
    case AptProceduralProperty_TR:   // colour translate Red (additive)
        return pCx->translate.GetValuef(AptColorHelper::Red);
    case AptProceduralProperty_TG:   // colour translate Green
        return pCx->translate.GetValuef(AptColorHelper::Green);
    case AptProceduralProperty_TB:  // colour translate Blue
        return pCx->translate.GetValuef(AptColorHelper::Blue);
    case AptProceduralProperty_Visible:  // _visible (confirmed by IsVisible) -- render item isVisible -> 0.0/1.0
        return static_cast<float>(mpCharacterInst->GetIsVisible());
    default:
        return -1.0f;
    }
}

// IsVisible @0x82AE2F30 -- this node + every display-list ancestor must be visible.
// Walks up mpDisplayListParent; if any node's _visible procedural property is 0, the
// node is hidden -> not visible. Reaching the root (null parent) means all visible.
bool AptCIH::IsVisible() const
{
    for (const AptCIH* pNode = this; pNode != 0; pNode = pNode->mpDisplayListParent)
    {
        if (pNode->GetProceduralProperty(AptProceduralProperty_Visible) == 0.0f)
            return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// SetGeneralizedProcessDirtyState @0x82ADCA50 -- mark/clear this node's
// generalized-process-dirty state (mFlagsA self = 0x01000000, subtree = 0x00800000).
//
// SET (bDirty): set self on this node, then walk up mpDisplayListParent setting
//   each ancestor's subtree bit until one already has it. CLEAR: clear self; if the
//   subtree bit is not set, scan this node's children for one still flagged
//   dirty and return it (the X360's outer parent-walk re-scans the same child list,
//   so it is a single scan gated on having a parent). The return is `this` on every
//   path except a found dirty child; the sole callers (SetMask/InsertChild) discard
//   it, so the scan is observable only through that discarded value -- no side effect.
//   (The X360 leaves r3 == `this` when no parent exists; reconstructed faithfully as
//   `return this`, where an earlier ungated reconstruction wrongly returned null.)
// ---------------------------------------------------------------------------
void AptCIH::SetGeneralizedProcessDirtyState(bool bDirty)
{
    // ARTIST 0x82ADCA50 returns nothing (r3 is not set on any path) and lays the clearing arm out first
    // (0x82ADCA64 branches to the setting arm). The bit tests are separate compares: subtree first, then self
    // (0x82ADCA74 / 0x82ADCA94 / 0x82ADCA9C).
    if (!bDirty)
    {
        mInstanceFlags.mbGPDirty = 0;   // clear the self bit
        if (!mInstanceFlags.mbChildGPDirty)
        {
            for (AptCIH* pAncestor = mpDisplayListParent; pAncestor; pAncestor = pAncestor->mpDisplayListParent)
            {
                for (AptCIH* pChild = GetFirstChild(); pChild; pChild = pChild->mpDisplayListNext)
                {
                    if (pChild->mInstanceFlags.mbChildGPDirty)   // child still dirty
                        return;
                    if (pChild->mInstanceFlags.mbGPDirty)
                        return;
                }
            }
        }
    }
    else
    {
        mInstanceFlags.mbGPDirty = 1;   // self generalized-process-dirty
        for (AptCIH* pAncestor = mpDisplayListParent; pAncestor; )
        {
            if (pAncestor->mInstanceFlags.mbChildGPDirty)   // subtree bit already set -> stop
                break;
            AptCIH* pNext = pAncestor->mpDisplayListParent;
            pAncestor->mInstanceFlags.mbChildGPDirty = 1;       // propagate subtree dirty
            pAncestor = pNext;
        }
    }
}

// SetIsMask @0x82AECE58 -- toggle this node's mask state: forward (bIsMask,
// pMaskMatrix) to the writable render item's SetIsMask (lazily (de)allocates + copies
// the mask matrix + flips the isMask bit), then (un)mark the generalized-process
// dirty state across the subtree.
void AptCIH::SetIsMask(bool bIsMask, const AptMatrix* pMaskMatrix)
{
    GetCharacterInst()->SetIsMask(bIsMask, pMaskMatrix);
    SetGeneralizedProcessDirtyState(bIsMask);
}

// ---------------------------------------------------------------------------
// GetBoundingRect @0x82AE2B30 -- accumulate this node's world-space bounds into
// pRect: the reference's AptCIH::GetBoundingRect (AptCIH.cpp:4935). Concat this node's
// position matrix onto pCurrentTransform into a heap matrix (the recursion is deep,
// so ARTIST allocates it from the Apt pool, 0x82AE2B94 / 0x82AE2C4C), then by
// character type: a sprite-base (movie-clip/animation) recurses into its child
// display list; a dynamic-text expands by its render item's baked bounds; a morph
// contributes nothing; any other character expands by its own bounds. The rendering
// context is passed through to children. A null instance and the "level" node
// contribute nothing.
// ---------------------------------------------------------------------------
void AptCIH::GetBoundingRect(AptRenderingContext* pRenderingContext, const AptMatrix* pCurrentTransform, AptRect* pRect) const
{
    const AptMatrix* pMyTransformMatrix = GetPositionMatrixConst();
    const AptCharacterInst* pInst = mpCharacterInst;

    if (pInst == 0 || pInst->IsLevelInst())
        return;

    // This function can be called a number of times recursively, so the matrix lives on the heap to avoid a stack overflow.
    AptMatrix* pMatrixMult = static_cast<AptMatrix*>(gpNonGCPoolManager->Allocate(sizeof(AptMatrix)));

    pRenderingContext->multMatrix(pCurrentTransform, pMyTransformMatrix, pMatrixMult);

    if (pInst->IsSpriteInstBase())
    {
        const AptCharacterSpriteInstBase* pSpriteInst = GetSpriteInstBase();
        pSpriteInst->mDisplayList.GetBoundingRect(pRenderingContext, pMatrixMult, pRect);
    }
    else if (pInst->IsDynamicTextInst())
    {
        pRenderingContext->expandBoundingRect(
            static_cast<AptRenderItemDynamicText*>(mpCharacterInst->GetRenderItem())->GetBoundsConst(), pMatrixMult, pRect);
    }
    else if (pInst->IsMorphInst())
    {
        // bounding box calculation on morphs is not supported (the reference prints a debug line, compiled out here)
    }
    else
    {
        pInst->GetCharacterConst()->GetBoundingRect(pRenderingContext, pMatrixMult, pRect);
    }

    gpNonGCPoolManager->Deallocate(pMatrixMult, sizeof(AptMatrix));
}

// ---------------------------------------------------------------------------
// HasMouseEvent @0x82AE2268 -- does this node respond to any mouse event? OR of two
// sources: (1) the sprite/movie-clip's packed clip-event flags carry a mouse-event
// bit (mnClipActionFlags & the mouse-event mask), and (2) an ActionScript
// mouse handler is registered in this value's __proto__ chain (HasEventMember with
// the same mouse-event set). x64: mnClipActionFlags stores the clip-event mask in
// its LOW 24 bits, so the one mouse-event set serves both tests directly (the X360
// kept the clip copy <<8 in its big-endian allocation).
// ---------------------------------------------------------------------------
namespace
{
    const uint32_t KU_AptMouseEventClipMask    = 0x0009FC38u;  // mouse bits, low-24 clip-event position (x64)
    const uint32_t KU_AptMouseEventHandlerMask = 0x0009FC38u;  // same bits, native-hash handler position
}

int AptCIH::HasMouseEvent()
{
    // The reference's body (AptCIH.inl:351); ARTIST expands HasEvent here (0x82AE2284..0x82AE2298).
    return HasEvent(static_cast<int>(KU_AptMouseEventClipMask));
}

// ===========================================================================
// Behavioural batch 5 -- mask world-matrix rebuild + native-function teardown.
// ===========================================================================

// FLAG (Apt runtime scratch -- console dword_8324E53C; a process-wide fixed buffer
// the runtime uses to stage this node's display-list ancestor pointers while it
// folds their transforms). x64-native: a buffer of AptCIH* (8-byte pointers), NOT
// the console 4. Storage is homed NULL in AptGlobals.cpp but the boot-TU ALLOCATION
// that sizes it is still un-homed -- a mask with ancestors would dereference null
// until it lands (only reachable through the AptUpdate slot install). Declared here
// so the mask-matrix fold stages into it faithfully (one mask is processed at a
// time, so the buffer is never re-entered).
extern AptCIH** gAptMaskAncestorScratch;

// The minimum colour-scale alpha a mask render item is allowed to carry is the int literal 0x33 converted to float
// (ARTIST's one pooled 51.0f, 0x82145924, kept in f31 across the calls; the reference writes `(float)0x33` and
// `SetValuef(Alpha, 0x33)`, AptCIH.cpp:6884-6886). A near-transparent mask would clip nothing visibly, so the mask's
// scale-alpha is clamped up to this floor before the matrix fold.

// ---------------------------------------------------------------------------
// ProcessMaskMatricies @0x82AEDAE0 -- rebuild a mask node's world position matrix.
//
// Only acts when this node's render item is flagged as a mask (mFlags bit30 ==
// GetIsMask). It first clamps the mask's colour-scale alpha up to the minimum mask
// alpha (the const read uses the identity-CXForm fallback when the node has no own
// colour matrix). It then folds every display-list ancestor's position transform
// into an identity-seeded mask matrix -- ancestors are staged into the runtime
// scratch buffer parent-first, then applied root-first (the X360 walks the staged
// array back-to-front) so the result is the node's full world transform. That matrix
// is installed via the writable render item (SetIsMask(true, .)) and the generalized-
// process dirty state is (re)marked. Returns 1 when a mask was processed, else 0
// (ARTIST lays the `li r3,0` exit last, 0x82AEDC08).
//   field map: mpCharacterInst @[c:0x20]; its mpRenderItem @[c:+0x04]; the render
//   item's mFlags @[c:+0x18] (bit30 isMask), mpColorMatrix @[c:+0x0C], mpPositionMatrix
//   @[c:+0x08]; mpDisplayListParent @[c:0x1C].
// ---------------------------------------------------------------------------
uint32_t AptCIH::ProcessMaskMatricies(AptCIH* pCIH, void* /*pVoid*/)
{
    AptCharacterInst* pCharInst = pCIH->mpCharacterInst;
    AptRenderItem* pRenderItem = pCharInst->GetRenderItem();
    if (pRenderItem->GetIsMask())
    {
        // Clamp the mask's colour-scale alpha up to the floor (const read falls back to
        // the identity CXForm when the node carries no own colour matrix).
        const AptCXForm* pColorConst = pRenderItem->GetColorMatrixConst();
        if (pColorConst->scale.GetValuef(AptColorHelper::Alpha) < (float)0x33)
        {
            AptCXForm* pColorWritable = pCharInst->GetRenderItemWritable()->GetColorMatrixWritable();
            pColorWritable->scale.SetValuef(AptColorHelper::Alpha, 0x33);
        }

        // Seed the mask matrix to identity, then stage the display-list ancestors into the
        // runtime scratch (immediate parent first, root last).
        AptMatrix maskMatrix = gAptIdentityMatrix;

        AptCIH* pAncestor = pCIH->GetDisplayListParent();
        int nAncestorCount = 0;
        AptCIH** const ppAncestors = gAptMaskAncestorScratch;
        if (pAncestor != NULL)
        {
            AptCIH** ppStage = ppAncestors;
            do
            {
                *ppStage = pAncestor;
                ++nAncestorCount;
                pAncestor = pAncestor->GetDisplayListParent();
                ++ppStage;
            } while (pAncestor != NULL);

            // ARTIST reuses the saved array base at 0x82AEDB94, then clears each slot as it is consumed.
            if (nAncestorCount != 0)
            {
                AptCIH** ppCursor = ppAncestors + nAncestorCount;
                do
                {
                    --ppCursor;
                    --nAncestorCount;
                    AptCIH* pNode = *ppCursor;
                    *ppCursor = NULL;

                    const AptMatrix* pPos = pNode->GetPositionMatrixConst();
                    AptRenderingContext::multMatrix(&maskMatrix, pPos, &maskMatrix);
                } while (nAncestorCount != 0);
            }
        }

        // Install the rebuilt world mask matrix + re-mark the generalized-process dirty state.
        pCIH->mpCharacterInst->GetRenderItemWritable()->SetIsMask(true, &maskMatrix);
        pCIH->SetGeneralizedProcessDirtyState(true);
        return 1;
    }
    return 0;
}

// ===========================================================================
// Behavioural batch 6 -- the AS setProperty writer.
// ===========================================================================

// ---------------------------------------------------------------------------
// SetProceduralProperty @0x82AE73C0 -- write a built-in AS "procedural" property by
// selector (the mirror of GetProceduralProperty). The X360 dispatches through a
// 12-entry jump table (word_82145258); the selectors decoded from that table are:
//   0 _x   1 _y   2 _xscale   3 _yscale   4 _width   5 _height   6 _rotation
//   7 _alpha   8 colour-translate Red   9 Green   10 Blue   11 _visible
// Every arm first stamps the AS-changed flag (mFlagsA 0x80000000) from bASChanged, then
// writes through the char inst's WRITABLE position/colour matrix (or SetIsVisible).
//
// The console float constants (read from the decrypted XEX rodata):
//   flt_82001CC0 = 0.0   flt_82002540 = 9.99999975e-05 (the near-zero scale floor)
//   flt_820049E0 = 100.0   flt_82145830 = 1.13225734 (the _width/_height scale floor)
//   flt_82002138 = 0.01   flt_82001C98 = 1.0   flt_820025FC = 180.0  flt_820048B4 = -180.0
//   flt_82004928 = 360.0  flt_82145824 = 0.0174532905 (deg->rad)  dbl_82145828 = 360.0
//   flt_821455F4 = -255.0  flt_82010C20 = 255.0  flt_82001DA0 = 0.5
//
// Field map (flat-float access matches the asm): position matrix a@0 b@4 c@8 d@0xC
// tx@0x10 ty@0x14; colour matrix scale.Alpha@0x04, translate.Red@0x1C / Green@0x20 /
// Blue@0x24. The matrices are reached via GetRenderItemWritable()->GetPositionMatrix-
// Writable()/GetColorMatrixWritable() exactly as the X360.
// ---------------------------------------------------------------------------
void AptCIH::SetProceduralProperty(uint32_t nSelector, float fValue, bool bASChanged)
{
    switch (nSelector)
    {
    case 4:   // _width: reached by scaling the clip's x axis
    {
        SetASChanged(bASChanged);
        if (fValue < 0.0f)
            return;
        if (fValue == 0.0f)
            fValue = 0.0001f /* 0x82002540 */;

        AptRect rect;
        GetBoundingRect(&rect);
        const float fWidth = rect.fRight - rect.fLeft;
        if (fWidth == 0.0f)
            return;

        AptMatrix* pPos = GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable();
        if (fabsf(pPos->b) < 0.0001f /* 0x82002540 */ && fabsf(pPos->c) < 0.0001f /* 0x82002540 */)
        {
            float fScale = fValue / fWidth;
            if (fScale < 0.0001f /* 0x82002540 */)
                fScale = 0.0001f /* 0x82002540 */;
            float fPercent = pPos->a * fScale * 100.0f;
            if (fPercent < 1.13225734f /* 0x82145830 */)
                fPercent = 1.13225734f /* 0x82145830 */;
            SetProceduralProperty(2, fPercent, true);
        }
        else
        {
            const float fCurrent = GetProceduralProperty(AptProceduralProperty_Width);
            if (fCurrent == 0.0f)
                return;
            float fScale = fValue / fCurrent;
            if (fScale < 0.0001f /* 0x82002540 */)
                fScale = 0.0001f /* 0x82002540 */;
            pPos->a *= fScale;
            pPos->b *= fScale;
        }
        break;
    }

    case 5:   // _height: reached by scaling the clip's y axis
    {
        SetASChanged(bASChanged);
        if (fValue < 0.0f)
            return;
        if (fValue == 0.0f)
            fValue = 0.0001f /* 0x82002540 */;

        AptRect rect;
        GetBoundingRect(&rect);
        const float fHeight = rect.fBottom - rect.fTop;
        if (fHeight == 0.0f)
            return;

        AptMatrix* pPos = GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable();
        if (fabsf(pPos->b) < 0.0001f /* 0x82002540 */ && fabsf(pPos->c) < 0.0001f /* 0x82002540 */)
        {
            float fScale = fValue / fHeight;
            if (fScale < 0.0001f /* 0x82002540 */)
                fScale = 0.0001f /* 0x82002540 */;
            float fPercent = pPos->d * fScale * 100.0f;
            if (fPercent < 1.13225734f /* 0x82145830 */)
                fPercent = 1.13225734f /* 0x82145830 */;
            SetProceduralProperty(3, fPercent, true);
        }
        else
        {
            const float fCurrent = GetProceduralProperty(AptProceduralProperty_Height);
            if (fCurrent == 0.0f)
                return;
            float fScale = fValue / fCurrent;
            if (fScale < 0.0001f /* 0x82002540 */)
                fScale = 0.0001f /* 0x82002540 */;
            pPos->c *= fScale;
            pPos->d *= fScale;
        }
        break;
    }

    case 6:   // _rotation (degrees)
    {
        SetASChanged(bASChanged);
        // ARTIST drops fmod's result (0x82AE7694: f1 is not read), so an angle beyond one turn is only reduced once.
        if (fValue > 180.0f || fValue < -180.0f)
            fmod(fValue, 360.0f);
        if (fValue > 180.0f)
            fValue -= 360.0f;

        // The angle the script set is kept for the reader (GetProceduralProperty 0x82AE2D10).
        if (!mpAssetString)
            mpAssetString = gpNonGCPoolManager->Allocate(sizeof(float));
        *static_cast<float*>(mpAssetString) = fValue;

        AptMatrix* pPos = GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable();
        const float fScaleX = sqrtf(pPos->a * pPos->a + pPos->b * pPos->b);
        const float fScaleY = sqrtf(pPos->c * pPos->c + pPos->d * pPos->d);
        const float fRadians = fValue * 0.0174532905f /* 0x82145824 */;
        const float fCos = static_cast<float>(cos(fRadians));
        const float fSin = static_cast<float>(sin(fRadians));
        pPos->a = fCos * fScaleX;
        pPos->d = fCos * fScaleY;
        pPos->b = fSin * fScaleX;
        pPos->c = -(fSin * fScaleY);
        break;
    }

    case 2:   // _xscale (percent)
    {
        fValue *= 0.01f;
        SetASChanged(bASChanged);
        if (fValue == 0.0f)
            fValue = 0.0001f /* 0x82002540 */;
        AptMatrix* pPos = GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable();
        if (fabsf(pPos->b) < 0.0001f /* 0x82002540 */ && fabsf(pPos->c) < 0.0001f /* 0x82002540 */)
        {
            pPos->a = fValue;
        }
        else
        {
            const float fInvLength = 1.0f / sqrtf(pPos->a * pPos->a + pPos->b * pPos->b);
            pPos->a = fInvLength * pPos->a * fValue;
            pPos->b = fInvLength * pPos->b * fValue;
        }
        break;
    }

    case 3:   // _yscale (percent)
    {
        fValue *= 0.01f;
        SetASChanged(bASChanged);
        if (fValue == 0.0f)
            fValue = 0.0001f /* 0x82002540 */;
        AptMatrix* pPos = GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable();
        if (fabsf(pPos->b) < 0.0001f /* 0x82002540 */ && fabsf(pPos->c) < 0.0001f /* 0x82002540 */)
        {
            pPos->d = fValue;
        }
        else
        {
            const float fInvLength = 1.0f / sqrtf(pPos->d * pPos->d + pPos->c * pPos->c);
            pPos->d = fInvLength * pPos->d * fValue;
            pPos->c = fInvLength * pPos->c * fValue;
        }
        break;
    }

    case 0:   // _x
        SetASChanged(bASChanged);
        GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable()->tx = fValue;
        break;

    case 1:   // _y
        SetASChanged(bASChanged);
        GetCharacterInst()->GetRenderItemWritable()->GetPositionMatrixWritable()->ty = fValue;
        break;

    case 7:   // _alpha (percent): stored as 0..255 without a fraction; a negative value clears it (0x82AE7968)
    {
        SetASChanged(bASChanged);
        AptCXForm* pColor = GetCharacterInst()->GetRenderItemWritable()->GetColorMatrixWritable();
        if (fValue < 0.0f)
        {
            pColor->scale.SetValuef(AptColorHelper::Alpha, 0.0f);
        }
        else
        {
            // Two products (0x82AE797C, 0x82AE7984), the percentage first as in _xscale and _yscale.
            fValue *= 0.01f;   // 0x82002138
            pColor->scale.SetValuef(AptColorHelper::Alpha, static_cast<float>(static_cast<int>(fValue * 255.0f)));
        }
        break;
    }

    case 8:   // the colour's red offset
        SetASChanged(bASChanged);
        GetCharacterInst()->GetRenderItemWritable()->GetColorMatrixWritable()->translate.SetValuef(AptColorHelper::Red, fValue);
        break;

    case 9:   // the colour's green offset
        SetASChanged(bASChanged);
        GetCharacterInst()->GetRenderItemWritable()->GetColorMatrixWritable()->translate.SetValuef(AptColorHelper::Green, fValue);
        break;

    case 10:   // the colour's blue offset
        SetASChanged(bASChanged);
        GetCharacterInst()->GetRenderItemWritable()->GetColorMatrixWritable()->translate.SetValuef(AptColorHelper::Blue, fValue);
        break;

    case 11:   // _visible
    {
        const bool bVisible = fValue > 0.5f;
        GetCharacterInst()->GetRenderItemWritable()->SetIsVisible(bVisible);
        SetGeneralizedProcessDirtyState(bVisible);
        break;
    }
    }
}

// ---------------------------------------------------------------------------
// ARTIST 0x82AD6FB8 releases the CIH native method objects in this order.
void AptCIH::CleanNativeFunctions()
{
    if (AptCIHNativeFunctionHelper::psMethod_gotoAndPlay)
    {
        AptCIHNativeFunctionHelper::psMethod_gotoAndPlay->Release();
        AptCIHNativeFunctionHelper::psMethod_gotoAndPlay = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_gotoAndStop)
    {
        AptCIHNativeFunctionHelper::psMethod_gotoAndStop->Release();
        AptCIHNativeFunctionHelper::psMethod_gotoAndStop = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_prevFrame)
    {
        AptCIHNativeFunctionHelper::psMethod_prevFrame->Release();
        AptCIHNativeFunctionHelper::psMethod_prevFrame = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_nextFrame)
    {
        AptCIHNativeFunctionHelper::psMethod_nextFrame->Release();
        AptCIHNativeFunctionHelper::psMethod_nextFrame = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_stop)
    {
        AptCIHNativeFunctionHelper::psMethod_stop->Release();
        AptCIHNativeFunctionHelper::psMethod_stop = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_play)
    {
        AptCIHNativeFunctionHelper::psMethod_play->Release();
        AptCIHNativeFunctionHelper::psMethod_play = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_loadVariables)
    {
        AptCIHNativeFunctionHelper::psMethod_loadVariables->Release();
        AptCIHNativeFunctionHelper::psMethod_loadVariables = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_attachMovie)
    {
        AptCIHNativeFunctionHelper::psMethod_attachMovie->Release();
        AptCIHNativeFunctionHelper::psMethod_attachMovie = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_loadMovie)
    {
        AptCIHNativeFunctionHelper::psMethod_loadMovie->Release();
        AptCIHNativeFunctionHelper::psMethod_loadMovie = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_unloadMovie)
    {
        AptCIHNativeFunctionHelper::psMethod_unloadMovie->Release();
        AptCIHNativeFunctionHelper::psMethod_unloadMovie = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_duplicateMovieClip)
    {
        AptCIHNativeFunctionHelper::psMethod_duplicateMovieClip->Release();
        AptCIHNativeFunctionHelper::psMethod_duplicateMovieClip = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_removeMovieClip)
    {
        AptCIHNativeFunctionHelper::psMethod_removeMovieClip->Release();
        AptCIHNativeFunctionHelper::psMethod_removeMovieClip = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_createTextField)
    {
        AptCIHNativeFunctionHelper::psMethod_createTextField->Release();
        AptCIHNativeFunctionHelper::psMethod_createTextField = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_removeTextField)
    {
        AptCIHNativeFunctionHelper::psMethod_removeTextField->Release();
        AptCIHNativeFunctionHelper::psMethod_removeTextField = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_getDepth)
    {
        AptCIHNativeFunctionHelper::psMethod_getDepth->Release();
        AptCIHNativeFunctionHelper::psMethod_getDepth = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_getBounds)
    {
        AptCIHNativeFunctionHelper::psMethod_getBounds->Release();
        AptCIHNativeFunctionHelper::psMethod_getBounds = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_hitTest)
    {
        AptCIHNativeFunctionHelper::psMethod_hitTest->Release();
        AptCIHNativeFunctionHelper::psMethod_hitTest = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_startDrag)
    {
        AptCIHNativeFunctionHelper::psMethod_startDrag->Release();
        AptCIHNativeFunctionHelper::psMethod_startDrag = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_createEmptyMovieClip)
    {
        AptCIHNativeFunctionHelper::psMethod_createEmptyMovieClip->Release();
        AptCIHNativeFunctionHelper::psMethod_createEmptyMovieClip = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_getNewTextFormat)
    {
        AptCIHNativeFunctionHelper::psMethod_getNewTextFormat->Release();
        AptCIHNativeFunctionHelper::psMethod_getNewTextFormat = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_getTextFormat)
    {
        AptCIHNativeFunctionHelper::psMethod_getTextFormat->Release();
        AptCIHNativeFunctionHelper::psMethod_getTextFormat = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_setTextFormat)
    {
        AptCIHNativeFunctionHelper::psMethod_setTextFormat->Release();
        AptCIHNativeFunctionHelper::psMethod_setTextFormat = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_getBytesTotal)
    {
        AptCIHNativeFunctionHelper::psMethod_getBytesTotal->Release();
        AptCIHNativeFunctionHelper::psMethod_getBytesTotal = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_getBytesLoaded)
    {
        AptCIHNativeFunctionHelper::psMethod_getBytesLoaded->Release();
        AptCIHNativeFunctionHelper::psMethod_getBytesLoaded = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_swapDepths)
    {
        AptCIHNativeFunctionHelper::psMethod_swapDepths->Release();
        AptCIHNativeFunctionHelper::psMethod_swapDepths = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_setMask)
    {
        AptCIHNativeFunctionHelper::psMethod_setMask->Release();
        AptCIHNativeFunctionHelper::psMethod_setMask = 0;
    }
    if (AptCIHNativeFunctionHelper::psMethod_localToGlobal)
    {
        AptCIHNativeFunctionHelper::psMethod_localToGlobal->Release();
        AptCIHNativeFunctionHelper::psMethod_localToGlobal = 0;
    }
}

// ===========================================================================
// Behavioural batch 7 -- per-frame dynamic-text refresh.
// ===========================================================================

// The "unresolved/empty text render-data handle" sentinel (console &unk_82F72DB0;
// storage HOMED in AptGlobals.cpp). mZID equal to it (or 0) means the field has no
// resolved render data yet. Mirrors AptRenderItemDynamicText.cpp.

// ---------------------------------------------------------------------------
// ProcessTextInst @0x82B076F0 -- refresh a dynamic-text node's baked render data.
//
// Acts only on a dynamic-text character instance (type tag 2; the console tests
// (mTypeFlags & 0xFC000000) == 0x08000000). When the node is visible and its render
// item's text render-data handle is still unresolved (mZID == 0 or the empty-text
// sentinel) OR its text is flagged dirty (mStateFlags bit0 clear), the text is
// (re)built via EnsureStringAllocated, fed the display-list parent so an inherited
// TextFormat resolves. Returns true when this is a dynamic-text node (whether or not
// a rebuild was needed), false otherwise.
// ---------------------------------------------------------------------------
uint32_t AptCIH::ProcessTextInst(AptCIH* pCIH, void* /*pVoid*/)
{
    // The reference AptCIH::ProcessTextInst nests the work under the dynamic-text test and returns 0 after it
    // (ARTIST lays the `li r3,0` exit last, 0x82B0776C).
    if (pCIH->mpCharacterInst->GetTypeTag() == 2)   // (mTypeFlags & 0xFC000000) == 0x08000000
    {
        if (pCIH->IsVisible())
        {
            AptRenderItemDynamicText* pTextItem =
                static_cast<AptRenderItemDynamicText*>(pCIH->mpCharacterInst->GetRenderItem());
            const AptAssetString lpZID = pTextItem->mZID;
            if (lpZID == 0 || lpZID == &AptCIH::sEmptyAssetString ||
                (pTextItem->mStateFlags & 1u) == 0)
            {
                pCIH->EnsureStringAllocated(pCIH->mpDisplayListParent);   // (homed in AptCIHText.cpp)
            }
        }
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// The generalised-process callback slots (defined with GeneralisedProcess below) + the
// per-node generalised process. The console AptUpdate driver (sub_82B0D608) installs
// AptCIH::ProcessTextInst / ProcessCustomControls / ProcessMaskMatricies into
// dword_8324E41C/420/424 around AptDisplayList::GeneralisedProcess each frame; the
// registered callbacks are invoked per node by AptCIH::GeneralisedProcess (above).
//
// The native slots hold the static `uint32_t (*)(AptCIH*, void*)` entry points, without host callback adapters.
// ---------------------------------------------------------------------------
void AptRunGeneralisedTextProcess(AptCIH* pRoot)
{
    if (pRoot == 0)
        return;
    AptCIHProcessCallback pPrev = AptCIH_sCIHProcessCb;
    AptCIH_sCIHProcessCb = &AptCIH::ProcessTextInst;
    AptCIH::GeneralisedProcess(pRoot, 0);
    AptCIH_sCIHProcessCb = pPrev;
}

// ===========================================================================
// Behavioural batch 8 -- the un-homed AptCIH behavioural cluster ("AptCIH" link
// cluster): the mask resolver, the clip-event predicates + queue, the generalised-
// process per-node pass, ClearCIH teardown, and the free-function shims the sibling
// TUs (AptDisplayList / AptLinker / AptAnimationTarget / AptCIHNativeFunctionHelper)
// reference by name. DECOMPILED from the PS3 EXTERNAL ELF (DWARF-named) + the X360
// ARTIST.XEX, cross-checked. EnsureStringAllocated (the deep dynamic-text/glyph layout
// engine) is HOMED in AptCIHText.cpp.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"   // (cluster shim types)

// ---- runtime callees / hook slots referenced by the deep cluster bodies ----------
// PreDestroy hook: console dword_8324E8A0 is NOT a standalone global -- it is
// gAptFuncs+0x88 == gAptFuncs.pfnOnUnload (base dword_8324E818; the neighbour
// dword_8324E8A4 == pfnPointHitTest pins the alignment). The host installs
// CgsGui::AptCallbackFile::OnUnload there (AptAux::ConstructApt), which drops the
// dying clip's AptCommunicator component registration.
extern AptUserFunctions gAptFuncs;   // dword_8324E818 (CgsAptAux.cpp)

// ---------------------------------------------------------------------------
// GetMask @0x82AE7B48 -- the current mask SLAVE of this MASTER node. The X360 first
// gates on the master render item carrying a mask: hasMask flag (mFlags bit29 /
// 0x20000000 at render-item +0x18 == GetHasMask) AND a non-null mask pointer
// (render-item +0x1C == GetMask) AND this value containing a native hash (vtbl slot 3
// == ContainsNativeHashVirtual). When all hold, it looks the slave up under the
// "#!MASKMASTER!#" key in this master's per-instance property hash.
// ---------------------------------------------------------------------------
AptCIH* AptCIH::GetMask() const
{
    // The reference's body (AptCIH.cpp GetMask): HasMask() is the flag-and-pointer test the comment above describes
    // (0x82AE7B5C..0x82AE7B84), the hash is read through GetNativeHash() with no null test (0x82AE7BB8..0x82AE7BD4).
    if (HasMask())
    {
        // Anything with a hash can have a dynamic mask.
        if (this->ContainsNativeHashVirtual())
        {
            const EAStringC strMaskMaster("#!MASKMASTER!#");
            AptNativeHash* pHash = this->GetNativeHash();
            return static_cast<AptCIH*>(pHash->Lookup(strMaskMaster));
        }
    }
    return 0;
}

// HasClipEvent / HasEvent are header-inline (AptCIH.h): ARTIST holds no out-of-line copy of either.

// ---------------------------------------------------------------------------
// queueClipEvents @0x82AF2398 -- run or queue this clip's handlers for an event; true when one was found.
//   The placement's own handlers come first: load and unload run at once in a byte-code block named after the event,
//   the frame and key events go to the front of the action queue and the others to its back. With bDeferred the
//   handler a script assigned (onEnterFrame, ..) is queued as a function call as well.
// ---------------------------------------------------------------------------

// The clip events a script can handle: the event mask and the StringPool name (ARTIST 0x82F72DB4).
struct AptClipEventName
{
    int nEventMask;
    int nNameIndex;
};
static AptClipEventName saClipEvents[6] =
{
    { 0x002, 56 }, { 0x080, 58 }, { 0x040, 57 }, { 0x001, 59 }, { 0x004, 69 }, { 0x100, 53 },
};

bool AptCIH::queueClipEvents(int nEventMask, unsigned int nFrameId, int bDeferred)
{
    if (IsDynamicTextInst())
        return false;

    AptCharacterSpriteInstBase* pSpriteInst = GetSpriteInstBase();
    if (!HasEvent(nEventMask))
        return false;

    bool bResult = false;

    if (pSpriteInst->mpClipEventHandlers)
    {
        for (int i = 0; i < pSpriteInst->mpClipEventHandlers->mnCount; ++i)
        {
            if (pSpriteInst->mpClipEventHandlers->mpHandlers[i].mnEventFlags & nEventMask)
            {
                switch (nEventMask)
                {
                case 0x200:
                case 0x4:
                case 0x40000:
                {
                    const int nNameIndex = nEventMask == 0x200 ? 59 : 69;
                    AptScriptFunctionByteCodeBlock* pBlock = new AptScriptFunctionByteCodeBlock(
                        pSpriteInst->mpClipEventHandlers->mpHandlers[i].mActions.aActionStream, -1,
                        gAptActionInterpreter.mConstantPool, StringPool::GetString(nNameIndex)->GetBuffer(), this, 0);

                    AptActionSetup oActionSetup;   // the reference's APT_DEFINE_ACTION_SETUP (empty in this build)
                    AptValue** const ppSavedRegisters = AptScriptFunctionBase::PushStaticData();
                    gAptActionInterpreter.thisStack.push(this);
                    pBlock->AddRef();
                    gAptActionInterpreter.callFunction(this, pBlock, 0, 0, 0);
                    pBlock->Release();
                    gAptActionInterpreter.thisStack.pop();
                    gAptActionInterpreter.CleanupAfterExecution(ppSavedRegisters, &oActionSetup);
                    return true;
                }

                case 0x2:
                    GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddActionFront(
                        &pSpriteInst->mpClipEventHandlers->mpHandlers[i].mActions, this, gnAptActionFrameId);
                    bResult = true;
                    break;

                case 0x20000:
                    if (static_cast<int>(pSpriteInst->mpClipEventHandlers->mpHandlers[i].mnKeyFrameId) == static_cast<int>(nFrameId >> 17))
                    {
                        GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddActionFront(
                            &pSpriteInst->mpClipEventHandlers->mpHandlers[i].mActions, this, nFrameId);
                        bResult = true;
                    }
                    break;

                default:
                    GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddActionBack(
                        &pSpriteInst->mpClipEventHandlers->mpHandlers[i].mActions, this, nFrameId);
                    bResult = true;
                    break;
                }
            }
        }
    }

    if (bDeferred && HasEventMember(nEventMask))
    {
        int nEvent = -1;
        for (int i = 0; i < 6; ++i)
        {
            if (nEventMask & saClipEvents[i].nEventMask)
            {
                nEvent = i;
                break;
            }
        }

        if (nEvent != -1)
        {
            AptNativeHash* pHash  = GetNativeHashVirtual();
            AptValue*      pValue = pHash->Lookup(*StringPool::GetString(saClipEvents[nEvent].nNameIndex));
            if (pValue)
            {
                if (saClipEvents[nEvent].nEventMask == 0x4000 || saClipEvents[nEvent].nEventMask == 0x2000)
                    GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddFunctionBack(this, pValue, 0, nFrameId);
                else
                    GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddFunctionFront(this, pValue, 0, nFrameId);
                bResult = true;
            }
            else
            {
                pValue = findChild(StringPool::GetString(saClipEvents[nEvent].nNameIndex), 0);
                if (pValue && pValue->getIsDefined())
                {
                    AptScriptFunctionBase* pFunction = static_cast<AptScriptFunctionBase*>(pValue);
                    if (pFunction->GetCIH() != this)
                    {
                        // The handler was found on another clip: this one gets its own copy, which belongs to that clip's animation.
                        pFunction = pFunction->Duplicate(this);
                        AptCIH* pCIH = static_cast<AptCIH*>(static_cast<AptScriptFunctionBase*>(pValue)->GetCIH());
                        static_cast<AptCIH*>(pFunction->GetParentAnim())->DecZombieCount();
                        pFunction->GetParentAnim()->Release();
                        pFunction->SetParentAnim(pCIH->GetRootAnimation());
                        static_cast<AptCIH*>(pFunction->GetParentAnim())->IncZombieCount();
                        pFunction->GetParentAnim()->AddRef();
                        pFunction->setGCRoot(1);
                    }

                    if (saClipEvents[nEvent].nEventMask == 0x4000 || saClipEvents[nEvent].nEventMask == 0x2000
                        || saClipEvents[nEvent].nEventMask == 0x1)
                        GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddFunctionBack(this, pFunction, 0, nFrameId);
                    else
                        GetTargetSim()->GetAnimationTarget()->mpActionQueue->AddFunctionFront(this, pFunction, 0, nFrameId);
                    bResult = true;
                }
            }
        }
    }

    return bResult;
}

// ---------------------------------------------------------------------------
// GeneralisedProcess @0x82AD7548 -- the deferred generalised-process pass over one node.
//
// When the early-return gate is armed (AptCIH::sbGeneralisedProcessEarlyReturn) the node
// is skipped unless it is defined, not unloaded (CIHState != 3), flagged mbGPDirty or
// mbChildGPDirty (mFlagsA bits 0x01800000), and its render item is visible or a mask
// (mFlags bits 0x80000000 / 0x40000000). The registered process callbacks (sCIHProcessCb[0..2])
// run and their results are OR'd; a sprite(5)/animation(9) recurses its child display list.
// The fold is written back into mbChildGPDirty (mFlagsA 0x00800000) and returned (0/1).
// ---------------------------------------------------------------------------

// The Apt-runtime generalised-process state (console AptCIH::bEarlyReturn /
// AptCIH::sCIHProcessCb[0..2] / AptCIH::nTreeDepth): the process gate flag, the up-to-three
// registered per-node process callbacks, and the recursion-depth counter. The callbacks are
// installed/swapped live per frame by the AptUpdate driver (AptUpdate.cpp). The gate flag is
// initialised data (1): nothing in the image ever clears it, so the early-return screen is
// always armed.
bool AptCIH_sbGeneralisedProcessEarlyReturn = true;                                    // bEarlyReturn
AptCIHProcessCallback AptCIH_sCIHProcessCb = 0;              // sCIHProcessCb
AptCIHProcessCallback AptCIH_sCIHProcessCb1 = 0;              // sCIHProcessCb1
AptCIHProcessCallback AptCIH_sCIHProcessCb2 = 0;              // sCIHProcessCb2
int AptCIH_snGeneralisedProcessTreeDepth = 0;                                           // nTreeDepth

uint32_t AptCIH::GeneralisedProcess(AptCIH* pCIH, void* pVoid)
{
    // ARTIST 0x82AD7548 (older form of the reference's AptCIH.cpp:6497): the early-return screen tests the defined
    // bit, the CIHState (3 == unloaded), the two generalised-process dirty bits (mask tests 0x82AD758C / 0x82AD7594)
    // and the render item's visible / mask bits (0x82AD75A8 / 0x82AD75B0), each as its own test.
    if (AptCIH_sbGeneralisedProcessEarlyReturn)
    {
        if (!pCIH->getIsDefined() ||
            pCIH->GetCIHState() == 3 ||
            (!pCIH->mInstanceFlags.mbGPDirty && !pCIH->mInstanceFlags.mbChildGPDirty) ||
            (!pCIH->mpCharacterInst->GetIsVisible() && !pCIH->mpCharacterInst->GetIsMask()))
        {
            return 0;
        }
    }

    uint32_t bState = 0;
    if (AptCIH_sCIHProcessCb != 0)
        bState |= AptCIH_sCIHProcessCb(pCIH, pVoid);
    if (AptCIH_sCIHProcessCb1 != 0)
        bState |= AptCIH_sCIHProcessCb1(pCIH, pVoid);
    if (AptCIH_sCIHProcessCb2 != 0)
        bState |= AptCIH_sCIHProcessCb2(pCIH, pVoid);

    if (pCIH->IsSpriteInstBase())
    {
        AptCIH_snGeneralisedProcessTreeDepth++;
        AptCharacterSpriteInstBase* pSpriteInst = pCIH->GetSpriteInstBase();
        bState |= AptDisplayList::GeneralisedProcess(&pSpriteInst->mDisplayList, pVoid, -1, false);   // 0x82AD768C: eAnimLevels -1, no depth compare
        AptCIH_snGeneralisedProcessTreeDepth--;
    }

    // ARTIST 0x82AD76A0..0x82AD76AC folds the result into mbChildGPDirty (rlwimi into mFlagsA bit 0x00800000) and
    // returns the stored bit.
    pCIH->mInstanceFlags.mbChildGPDirty = bState;
    return pCIH->mInstanceFlags.mbChildGPDirty;
}

// ===========================================================================
// The zombie vector (AptGC.cpp, off_8324E528), the deferred-release vector (off_8324E51C) and the level lookup ClearCIH reads.
extern AptValueVector* gpAptZombieVector;
extern AptValueVector* gpValuesToRelease;
extern AptCIH*         _AptGetAnimationAtLevel(int nLevel);

// ClearCIH @0x82AF6020 -- tear down this node's placed character state: the reference's AptCIH::ClearCIH (AptCIH.cpp:2325) in ARTIST's
// older form. A zombie (CIHState 1) or undefined node returns at once. The node leaves the animation director's input set, the press /
// roll-over slots (back to the undefined singleton), the listener set and the shared new-instance table; an animation node drops its
// timer functions. A mask master (HasMask) and a mask (IsMask) unwire the "#!MASKMASTER!#" / "#!MASKSLAVE!#" cross-links and render
// item mask flags. A node with a character instance then runs the unload event (not during shutdown), keeps itself as an AS-visible
// zombie when external references still hold it (the zombie vector, the file's state to Zombie, the host hook, the zombies-dirty
// raise) and otherwise swaps in a fresh level instance (bDestroyGC) or nulls the slot, and `delete`s the old instance through
// vtable slot 0 after DestroyGCPointers. Every node ends clearing the AS-changed bit and SetHasClass(0).
// ARTIST has no null tests on the director / hash / mask accessors, no ClearData of the property hash before the zombie decision and
// no zombie-vector metrics; the vector-full and the zombie arms are the reference's, in its order.
void AptCIH::ClearCIH(const bool bDestroyGC)
{
    // Transitioning (CIHState == 1) or not defined -> no-op. NB the second test reads the
    // AptValue base bitfield at +4, NOT mFlagsA.
    // console @0x82AF6020: `lwz r11,0xC` CIHState==1, then `lwz r11,4; extrwi. r11,r11,1,4`.
    if (GetCIHState() == 1u || !getIsDefined())
        return;

    SetDirtyState(false, false);

    GetTargetSim()->GetAnimationTarget()->GetInputSet()->remove(this);

    // release the previous held onPress and onRollOver sprites
    if (GetTargetSim()->GetAnimationTarget()->GetOnPressObject() == this)
    {
        GetTargetSim()->GetAnimationTarget()->SetOnPressObject(gpUndefinedValue);
    }
    if (GetTargetSim()->GetAnimationTarget()->GetOnRollOverObject() == this)
    {
        GetTargetSim()->GetAnimationTarget()->SetOnRollOverObject(gpUndefinedValue);
    }
    // remove the key and mouse listeners
    GetTargetSim()->GetAnimationTarget()->GetListenerSet()->remove(this);

    for (int32_t i = 0; i < AptAnimationTarget::GetNewInstSize(); i++)
    {
        if (static_cast<AptValue**>(AptAnimationTarget::GetNewInsts())[i] == this)
        {
            static_cast<AptValue**>(AptAnimationTarget::GetNewInsts())[i]->Release();
            static_cast<AptValue**>(AptAnimationTarget::GetNewInsts())[i] = NULL;
        }
    }

    if (IsAnimationInst())
    {
        GetTargetSim()->GetAnimationTarget()->RemoveTimerFunctions(this);
    }

    AptCharacterInst* pData = GetCharacterInst();

    if (HasMask())       // If this has a mask, clear the mask-maskee dependency
    {
        AptCIH* pMyMask = GetMask();

        AptCharacterInst::SetMaskedItem(pMyMask, false);
        pMyMask->SetIsMask(false, NULL);

        const EAStringC hashKey("#!MASKMASTER!#");
        const EAStringC hashKey2("#!MASKSLAVE!#");
        AptNativeHash* pHash = pMyMask->GetNativeHash();

        pHash->Unset(hashKey2);

        pHash = GetNativeHash();
        pHash->Unset(hashKey);
        SetHasMask(false, NULL);
    }
    if (IsMask())        // If this is a mask, clear the mask-maskee dependency
    {
        const EAStringC hashKey("#!MASKMASTER!#");
        const EAStringC hashKey2("#!MASKSLAVE!#");
        AptNativeHash* pHash = GetNativeHash();

        AptCIH* pMaskedItem = static_cast<AptCIH*>(pHash->Lookup(hashKey2));

        pMaskedItem->SetHasMask(false, NULL);
        SetIsMask(false, NULL);

        pHash->Unset(hashKey2);
        pHash = pMaskedItem->GetNativeHash();
        pHash->Unset(hashKey);
    }

    if (pData != NULL)
    {
        if (gAptActionInterpreter.bShutDown == false)
        {
            // Don't call onUnload during Apt shutdown (the function may already have been deleted).
            if (IsSpriteInst() && HasEvent(4))
            {
                queueClipEvents(4, 0, false);           // handles the unload clip action
                // findChild(&saConstant[69] == the interned "onUnload" key).
                AptValue* pOnUnloadFnc = findChild(&StringPool::saConstant[69], 0);
                if (pOnUnloadFnc && pOnUnloadFnc->getIsDefined() && pOnUnloadFnc->isScriptFunction())
                {
                    gAptActionInterpreter.callFunction(this, pOnUnloadFnc, 0, 0, 0);
                    gAptActionInterpreter.stackPop();
                }
            }
        }

        // If this animation still has external references, clean everything and keep the instance as a zombie.
        if (!gAptActionInterpreter.bShutDown && GetZombieCount() > 0 && IsAnimationInst() && this != _AptGetAnimationAtLevel(0))
        {
            if (gpAptZombieVector != NULL && !gpAptZombieVector->IsVectorFull())
            {
                GetAnimationInst()->mDisplayList.clear(true);    // destroy everything associated with this sprite
                GetNativeHashVirtual()->ClearData();
                if (gpValuesToRelease->GetNumValues() != 0)
                {
                    gpValuesToRelease->ReleaseValues();
                }
                // Not a zombie if clearing the display list sent the count back to 0.
                if (GetZombieCount() > 0)
                {
                    SetASChanged(0);
                    SetHasClass(0);
                    SetReleaseAtEnd();
                    gpAptZombieVector->PushValue(this);
                    SetCIHState(1);
                    GetAnimationInst()->mAnimationFilePtr.pData->setState(AptFile::Zombie);

                    if (gAptFuncs.pfnHandleZombieState != NULL)
                        gAptFuncs.pfnHandleZombieState(false, false, GetInstanceName().GetBuffer(),
                                                       GetAnimationInst()->mAnimationFilePtr.pData->mFileName.GetBuffer());
                    AptPartialGarbageCollection();
                    return;
                }
            }
            else
            {
                // The zombie vector is full: the node cannot be kept.
                SetCIHState(2);

                if (gAptFuncs.pfnHandleZombieState != NULL)
                    gAptFuncs.pfnHandleZombieState(true, false, GetInstanceName().GetBuffer(),
                                                   GetAnimationInst()->mAnimationFilePtr.pData->mFileName.GetBuffer());
            }
        }
        setGCRoot(0);

        if (bDestroyGC)
        {
            AptCharacterInst* pTemp = mpCharacterInst;
            mpCharacterInst = AptCharacterInst::CreateCharacterInst(NULL);

            mpCharacterInst->MoveRenderDataFrom(pTemp);
            // Don't call the accessor for this, it would think we are moving it.
            pTemp->DestroyGCPointers();
            delete pTemp;
        }
        else
        {
            AptCharacterInst* pTemp = mpCharacterInst;
            mpCharacterInst = NULL;
            pTemp->DestroyGCPointers();
            delete pTemp;
        }
    }

    SetASChanged(0);
    SetHasClass(0);
}

// ===========================================================================
// Free-function shims -- the AptCIH_* / AptDisplayList_* entry points the sibling Apt
// TUs reference by name (the X360 calls each with the receiver in r3). Each forwards to
// the now-homed method so there is a single definition.
// ===========================================================================

// AptCIH_tick -- AptCIH::tick @0x82B0BED8 (homed in AptCIH.cpp). Returns int (tick's
// enterFrame-stage result the AptDisplayList walk OR-s into nResult).
// AptCIH_tick RETIRED: now called directly as the AptCIH::tick member (defined in AptCIH.cpp).

// AptCIH_GeneralisedProcess -- AptCIH::GeneralisedProcess per-node. The AptDisplayList
// walk passes (node, nFlags) where nFlags is the walk's `a2` (the root context pointer
// in the X360); the third (void* context) arg is unused by that call site (r5 carries
// the leftover), so it is forwarded as null.
// AptCIH_GeneralisedProcess RETIRED: now called directly as the AptCIH::GeneralisedProcess
// member (defined above @ line 1664); the free-function forwarder is removed.

// AptCIH_queueClipEvents -- AptCIH::queueClipEvents (canonical (int, unsigned int, int)).
// The console passes the CIH as an AptValue*; narrow to the node.
// AptCIH_queueClipEvents RETIRED: now called directly as the AptCIH::queueClipEvents
// member (defined above @ line 1626); the free-function forwarder is removed.

// AptCIH_SetCharacterInst -- AptCIH::SetCharacterInst @0x82B00548 (homed above).
// AptCIH_SetCharacterInst RETIRED: now called directly as the AptCIH::SetCharacterInst
// member (defined above @ line 253); the free-function forwarder is removed.

// AptCIH_InsertChild -- AptCIH::InsertChild @0x82B09CA0: place pCharacter into pNode's
// child display list (mpCharacterInst->mDisplayList) at nDepth under pName. The X360
// seeds the placement field (a6/nPlacementField18) from pSource's char-inst render-item
// +0x18 when pSource is given, then forwards to AptDisplayList::placeObject.
AptCIH* AptCIH::InsertChild(AptCIH* pSource, AptCharacter* pCharacter,
                            int nDepth, EAStringC* pName, AptValue* pInitObject)
{
    // The reference's one expression (AptCIH.cpp:2759): the source's clip-event slot, a SINGLE deref of the
    // source char-inst's subclass slot at +0x18 (console @0x82B09CD0, `lwz r29,0x18(*(a2+0x20))`) ==
    // AptCharacterSpriteInstBase::mpClipEventHandlers, or null.
    AptCIH* pInserted = GetSpriteInstBase()->mDisplayList.placeObject(
        NULL, nDepth, pCharacter, pName, this,
        1, -1,
        NULL, NULL,
        (pSource != NULL) ? pSource->GetSpriteInstBase()->mpClipEventHandlers : NULL,
        0.f, pInitObject);

    return pInserted;
}

// AptDisplayList_mergeState -- AptDisplayList::mergeState @0x82B0B438 (homed in
// AptDisplayList.cpp). The X360 passes the source AptPseudoDisplayList directly as the
// merge-info pointer (its [0]=inner list / [1]=owning parent are read inside), the
// AS property hash as pParentHash, and bForward as the keep-removed flag.
// AptDisplayList_mergeState RETIRED: now called directly as the AptDisplayList::mergeState
// member (defined in AptDisplayList.cpp @ 0x82B0B438); the free-function forwarder is removed.

// AptCIH_PreDestroyHook -- AptCIH::PreDestroy's notify dispatch. X360 @0x82AD7490:
//   lwz r10, (gAptFuncs+0x88); beqlr-if-0; mtctr; bctr   (r3 == this passed through)
// i.e. `if (gAptFuncs.pfnOnUnload) gAptFuncs.pfnOnUnload(this)`. The console slot is
// the pfnOnUnload member of the host callback table, installed by AptAux::ConstructApt
// (-> CgsGui::AptCallbackFile::OnUnload -> AptCommunicator::RemoveExpiredAptComponent).
// A previous recon aliased it to a separate never-installed global, so no component
// registration was ever released and the 256-entry table overflowed at the menus.
void AptCIH_PreDestroyHook(AptCIH* pCIH)
{
    if (gAptFuncs.pfnOnUnload)
        gAptFuncs.pfnOnUnload(pCIH);
}

// ===========================================================================
// AptDisplayListState::AddToDelayReleaseList @0x82AFD028 -- detach pItem from the live
// list and (when still externally referenced) queue it on the director's removal list,
// then release it. The X360: call the item's vtable[0] -- which is AptValue::AddRef
// (X360 CIH vtbl[+0] = 0x82ADCF20 = AddRef; XB1 slot 0 = 0x14082D030, the saturating
// count+1 -- both read from the shipped vtables, NOT PreDestroy as previously
// mislabeled) -- then removeItem it from this list, AptCIH::Remove(item, bDelay), and
// -- when its refcount field (mValueBitfield count, the 0x03FFC000 packed field >
// 0x4000 i.e. > 1) shows an outside reference -- AddToRemList it; finally tail-call
// its Release (vtable[1]). The leading AddRef is the PIN that keeps the node alive
// across Remove's internal releases (the ClearCIH new-inst scrub + Remove's own
// display-list-reference drop): without it a node that enters at refcount 1..2 hits
// zero INSIDE Remove and the tail reads/vcalls tear into freed pool memory (the
// DOGMA free-list link overwrites the vptr at word 0). The node can only ever be
// freed by the LAST line of this function, after which nothing touches it.
// ===========================================================================
// EnsureStringAllocated @0x82B06F08 is now HOMED in AptCIHText.cpp (the deep dynamic-text
// build/layout path -- AptCharacterTextInst::UpdateText + the AptAllocateStringParameters
// build + the host pfnAllocateString call + the SetZID/box-align/measure fold). The prior
// no-op stub here is retired.

void AptDisplayListState::AddToDelayReleaseList(AptCIH* pItem, bool bDelay)
{
    // X360: (**pItem)(pItem) -- the value's vtable[0] == AddRef (the lifetime pin;
    // see the header note).
    pItem->AddRef();

    removeItem(pItem);
    pItem->Remove(bDelay);

    // refcount > 1 (an outside reference survives) -> queue on the director's rem list.
    if (pItem->getRefCount() > 1u)
        GetTargetSim()->GetAnimationTarget()->AddToRemList(pItem);

    pItem->Release();   // X360 vtable[1]
}

// ===========================================================================
// Apt-context teardown shims -- the two free helpers AptCIH::Remove @0x82AFC0B0
// calls before clearing the node. Both reach into the active Apt context
// (gpAptTarget, console off_8324E574) and forward to the owning sub-object; the
// X360 inlines these reads at Remove's call sites (no separate function), so the
// free-function form is the decompile-time split. Homed here next to Remove.
// ===========================================================================

// AptApt_CancelLoad inlined at its call site (AptCIH::Remove).

// AptApt_RemoveActionFor inlined at its call site (AptCIH::Remove).

// ===========================================================================
// [licence-icon] AptCIH::ProcessCustomControls @0x82B07788 -- the per-frame
// custom-control classification/refresh pass. AptUpdate installs it into the
// second generalised-process slot (AptCIH_sCIHProcessCb1), so it runs on EVERY
// display-list node EVERY frame; it caches its verdict in the sprite base's
// mnClipActionFlags custom-control bits and, for a classified control, keeps the
// render item's descriptor strings fresh -- the strings AptRenderItemCustomControl::
// Render hands to the host (gAptFuncs.pfnCustomControlRender -> CgsGui::
// AptCallbackCustom::ControlRender -> BrnGui::CustomRendererManager).
//
// Sources, in trust order:
//   * the X360 body @0x82B07788 (207 asm lines, transcribed arm for arm),
//   * the RETAIL x64 build (XB1 sub_14083D290) as the width/bit-layout oracle --
//     the classification bits live in AptCharacterSpriteInstBase::mnClipActionFlags
//     bits 26-27 on the 64-bit ABI (X360 packs them at inst+20 bits 4-5), exactly
//     the bits this tree's header already documents ("bits 26-27 = nIsCustomControl").
// Classification values (bits 26-27): 0 = unclassified, 1 = string-style custom
// control, 2 = NOT a custom control, 3 = zid-style.
//
// PROMOTION SAFETY: on a classified control whose INSTANCE is not tagged custom
// (tag != 0x10) the pass promotes a live sprite render item via CopyFromSprite +
// SetRenderItem and notifies the render tree (ItemMoved) -- the console does this
// unconditionally on that path; the guards below (null child / non-string _target)
// only skip work the console would have crashed on.
// ===========================================================================
extern AptActionInterpreter gAptActionInterpreter;   // dword_8324E760 (the VM singleton)

uint32_t AptCIH::ProcessCustomControls(AptCIH* pCIH, void* /*pVoid*/)
{
    AptCharacterInst* pInst = pCIH->mpCharacterInst;

    // X360 `v3 = *(v2+8) >> 26; if (v3 != 5 && v3 != 9) return 0` == IsSpriteInstBase
    // (sprite / animation instance) -- the x64 form is the low-6-bit tag.
    if (pCIH->IsSpriteInstBase())
    {

        AptCharacterSpriteInstBase* pSprite = static_cast<AptCharacterSpriteInstBase*>(pInst);

        // ---- classify once (bits 26-27 == 0 -> derive from the clip's variables) ----
        if (pSprite->mnIsCustomControl == 0)
        {
            // X360: EAStringC::InitFromBuffer(&v26, "_CustomControlType"); the `_type`
            // key is the pooled constant (unk_8324E5C8 == StringPool "_type").
            EAStringC strCustomControlTypeKey("_CustomControlType");

            AptNativeHash* pHash = pSprite->GetNativeHash();
            AptValue* pTypeVar = pHash ? pHash->Lookup(StringPool::saConstant[18]) : 0;   // "_type"
            AptValue* pZidVar = pHash ? pHash->Lookup(strCustomControlTypeKey) : 0;

            if (pTypeVar != 0)
            {
                pSprite->mnIsCustomControl = 1;   // string-style
            }
            else if (pZidVar != 0)
            {
                pSprite->mnIsCustomControl = 3;   // zid-style
            }
            else
            {
                pSprite->mnIsCustomControl = 2;   // NOT a control
                pCIH->SetGeneralizedProcessDirtyState(false);
            }
        }

        // `if ((flags & 0x30) == 0x20) return 0` (console bits) -- a known non-control node.
        if (pSprite->mnIsCustomControl != 2)
        {

            pCIH->SetGeneralizedProcessDirtyState(true);

            // ---- promote the render item once (the INSTANCE tag stays sprite) -----------
            // `if ((*(v2+8) & 0xFC000000) != 0x40000000)` -- instance tag != 16 (custom).
            if (pInst->GetTypeTag() != 0x10)
            {
                AptRenderItem* pOriginal = pInst->mpRenderItem;
                // `(*(*(v2+4)+24) & 0xFC0000) == 0x140000` -- render-type SPRITE (x64
                // mFlags bits 8-13 == 5, the same test AptRenderWalk uses). ARTIST reads the item without a null test
                // (0x82B078A4..0x82B078B8), as the reference does (AptCIH.cpp:6780).
                if ((pOriginal->mFlags & 0xFC0000u) == 0x140000u)
                {
                    AptRenderItem* pPromoted =
                        AptRenderItemCustomControl::CopyFromSprite(pOriginal, gnCurrUpdateTick,
                                                                   /*bCopyExtended*/ true);
                    pInst->SetRenderItem(pPromoted);
                }
                // RenderTreeManager::Update_ItemMoved(mgr, this, tick) -- the PC static wraps it.
                AptCharacterInst::ItemMoved(pCIH);
            }

            // ---- refresh the descriptor strings ------------------------------------------
            // `v12 = **(v2+28)` -- the control's single child, the rectangle shape whose host
            // render unit the update/create hooks receive.
            AptCIH* pRectObject = pSprite->mDisplayList.mpHead->GetFirstItem();   // no head test (ARTIST 0x82B078EC, 0x82B07908)

            // getVariable(&gAptActionInterpreter, this, 0, "_target", 1, 1, 0).
            AptValue* pTargetVar =
                gAptActionInterpreter.getVariable(pCIH, 0, &StringPool::saConstant[16], 1, 1, 0);

            AptRenderItemCustomControl* pItem =
                static_cast<AptRenderItemCustomControl*>(pInst->GetRenderItemWritable());

            // The child rect shape's host render unit is the shape character's rendering unit (character +0x20, the slot
            // AptHook_DrawShape reads), read at each use with no null tests as ARTIST does (0x82B0796C..0x82B0797C and the
            // zid arm 0x82B07A28..).
            const uint32_t uMode = pSprite->mnIsCustomControl;
            if (uMode == 1u)   // the string-descriptor control
            {
                AptValue* pModeTypeVar = pSprite->GetNativeHash() ? pSprite->GetNativeHash()->Lookup(StringPool::saConstant[18]) : 0;   // "_type"

                // The reference declares an unused AptNativeString here (AptCIH.cpp:6814, sCustomProp1); ARTIST constructs it as the
                // shared empty string and drops its reference at 0x82B079FC (DecreaseInternalRefCount on 0x82F72FF8).
                EAStringC sCustomProp1;

                // `if (!pfnCustomControlUpdate || pfnCustomControlUpdate(unit) == 1)` --
                // a null slot means "always refresh the properties blob".
                if (gAptFuncs.pfnCustomControlUpdate == 0 ||
                    gAptFuncs.pfnCustomControlUpdate(static_cast<const AptCharacterShape*>(pRectObject->GetCharacterInst()->GetCharacterConst())->mRenderingUnit) == true)
                {
                    pItem->SetCustomPropertiesStr(pCIH->urlEncodeCustomRender());
                }

                // `(*(v18+4) & 0x7F) != 1 -> v18 = *(v18+32)` is the string/boxed-string
                // resolve == c_string(); the console then copies the AptString's embedded
                // EAStringC (record +8).
                pItem->SetTargetStr(*pTargetVar->c_string()->GetInternalString());
                pItem->SetTypeStr(*pModeTypeVar->c_string()->GetInternalString());
            }
            else if (gAptInitParms.bCustomControlUseZid && uMode == 3u)   // the zid-style control
            {
                // Inert on this build (the gate boots false and nothing sets it); transcribed
                // whole. bForce: created this tick, or the writable-revision bit (x64 mFlags
                // bit 6; console bit 25 -- the flags relayout the render-item header records).
                // ARTIST 0x82B07A2C..0x82B07A50: the tick compare (current tick first), then the item's writable-revision
                // bit (mbIsHiddenByTree) compared with 1 as a masked word.
                {
                    const AptAssetCustomControlZId nZId = gAptFuncs.pfnCreateCustomControlZid(
                        static_cast<const AptCharacterShape*>(pRectObject->GetCharacterInst()->GetCharacterConst())->mRenderingUnit,
                        pTargetVar->c_string()->GetInternalString()->GetBuffer(),
                        static_cast<AptValue*>(pCIH),
                        pItem->GetZId(),
                        (gnCurrUpdateTick == pItem->mCreatedOnTick) || (pItem->mbIsHiddenByTree == 1));
                    if (nZId != 0)
                        pItem->SetZId(nZId);
                }
            }

            return 1;
        }
    }
    return 0;
}
