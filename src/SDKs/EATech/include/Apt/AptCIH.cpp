// ===========================================================================
// EATech Apt -- AptCIH core.   DECOMPILED from the PS3 EXTERNAL ELF.
//   ctor 0x824C7C / dtor 0x804E68 / RegisterReferences 0x7E9C78 /
//   DestroyGCPointers 0x80553C / PreDestroy 0x7ECBAC + the state/flag/link
//   accessors (0x7DF0xx..0x7FB648).
//
// The packed flag words use the console rotate+mask idiom; reconstructed here as
// the equivalent clear-range/set bit-ops on the whole word. Scope is the node
// core; the behavioural methods are follow-ons.
//
// AptCIH::`scalar deleting destructor' @0x82AE7340 -- DROPPED (compiler-generated
// thunk, like every sibling Apt class's deleting destructor). The X360 body is the
// canonical MSVC pattern { ~AptCIH(); if (flags & 1) AptCIH::operator delete(this,
// 0x28); return this; } -- where 0x28 == sizeof(AptCIH) (the GC value pool block).
// Both halves it composes already exist: the virtual ~AptCIH() (below) and
// AptCIH::operator delete (AptCIHBehaviour.cpp). The compiler re-synthesises this
// thunk from the virtual destructor + operator delete, so it is not hand-written.
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AE7340 and 0x82AD5B28.

#include "SDKs/EATech/include/Apt/AptCIH.h"
#include "SDKs/EATech/include/Apt/AptCharacter.h"
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"  // movie-clip play-head (mnGotoFrame/mnClipActionFlags/mnLastActionFrame/mDisplayList)
#include "SDKs/EATech/include/Apt/AptRenderItem.h"               // mpRenderItem->mpCharacter (the embedded AptMovie)
#include "SDKs/EATech/include/Apt/AptMovie.h"                    // doFrameControls / queueFrameActions / DoTemporaryFrameControls + AptValue_toInteger

#include "SDKs/EATech/include/Apt/AptDisplayList.h"              // child-list recursion (AptDisplayList::tick)
#include "SDKs/EATech/include/Apt/Apt.h"                         // AptInitParmsT (gAptInitParms.bUseNewClassInitOrder)
#include "SDKs/EATech/Apt/AptInit.h"                             // gAptInitParms
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"         // AsState()->RegisterReferences (GC mark of the child list)
#include "SDKs/EATech/include/Apt/AptRenderTreeManager.h"        // AptCurrentRenderTreeManager + Update_ItemRemoved (DestroyGCPointers)
#include "SDKs/EATech/include/Apt/AptPseudoDisplayList.h"        // scratch state for the multi-frame skip path
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"        // gAptActionInterpreter operand stack (_gotoAndX)
#include "SDKs/EATech/include/Apt/AptNativeHash.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"          // AptString::Create (the `_name` property getter)
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"          // _AptGetAnimationAtLevel (GetRootAnimation's CIHNone path)
#include "SDKs/EATech/include/Apt/AptDefine.h"     // gpNonGCPoolManager
#include "SDKs/EATech/include/Apt/AptRenderingContext.h"   // multMatrix (MultParentMatrix)
#include "SDKs/EATech/Apt/DogmaAllocator.h"

#include "SDKs/EATech/include/Apt/AptTarget.h"
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h"
#include "SDKs/EATech/include/Apt/AptFile.h"
#include "SDKs/EATech/include/Apt/AptGC.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include <new>   // placement new (the scratch AptPseudoDisplayList over pool memory)
#include <cstring>   // std::strcmp (the `_name` property-name compare)

// Shared AS/runtime singletons (storage HOMED in AptGlobals.cpp; declared per-TU
// by their console-name equivalents, the established Apt convention):
//   gAptActionInterpreter (console &dword_8324E760) -- the AS interpreter context
//     (its operand stack is mOperandStack.mppItems[mOperandStack.mnTop]); declared in AptActionInterpreter.h.
//   gnAptActionFrameId    (console dword_8324E514)  -- the running AS-action frame id
//     queueClipEvents stamps onto each queued clip event.
//   gAptInitParms         (console 0x82F733B8)      -- the shared SDK parameter block; tick reads its
//     bUseNewClassInitOrder (+0x3F, byte 0x82F733F7: the play test of a freshly loaded clip).
//   gpUndefinedValue      (console off_8324D814)    -- the shared AS `undefined` value.
extern int gnAptActionFrameId;       // console dword_8324E514
extern AptValue* gpUndefinedValue;   // console off_8324D814

// The AS interpreter singleton (console &dword_8324E760; storage HOMED in
// AptGlobals.cpp): the operand stack _gotoAndX reads the goto target from.
// Declared per-TU like its siblings (AptCIHNativeFunctionHelper.cpp / AptMovie.cpp).
extern AptActionInterpreter gAptActionInterpreter;   // &dword_8324E760

// AptCIH::queueClipEvents (canonical X360/PS3 sig (int, unsigned int, int); a3 the
// UNSIGNED frame id) is HOMED in AptCIHBehaviour.cpp and called directly as a member
// (AptCIH.h is included above); the free-function shim is retired.

// AptDisplayList::mergeState @0x82B0B438 (HOMED in AptDisplayList.cpp) is called
// directly as a member (AptDisplayList.h is included above); the free-function
// forwarder is retired.

static AptMovie* AptGetClipMovie(const AptCharacterSpriteInstBase* pInst)
{
    AptCharacter* pCharacter = pInst->mpRenderItem->mpCharacter;
    return reinterpret_cast<AptMovie*>(reinterpret_cast<char*>(pCharacter) + KU_AptEmbeddedMovieOff);
}

// The pre-destroy notify shim (HOMED in AptCIHBehaviour.cpp): dispatches
// gAptFuncs.pfnOnUnload (console dword_8324E8A0 == gAptFuncs+0x88, installed by
// AptAux::ConstructApt -> CgsGui::AptCallbackFile::OnUnload).
void AptCIH_PreDestroyHook(AptCIH* pCIH);

// ctor @0x824C7C
AptCIH::AptCIH(AptCharacter* pCharacter, AptCIH* pParent)
    : AptValueGC(AptVFT_CharacterInstHandle, CO_CIH)
    // mInstanceName default-constructs to the shared empty string.
{
    // ARTIST 0x82B00638 preserves the unnamed bits in both packed words.
    mpCharacterInst = 0;
    mpDisplayListParent = pParent;
    if (pParent)
        pParent->AddRef();

    mFlagsA &= 0x0B80007Fu;
    setGCRoot(1);
    mFrameFlags.mnCreatedOnFrame = -1;
    SetAllowDelayedDeletion(false);

    mpAssetString         = 0;
    mpDisplayListNext     = 0;
    mpDisplayListPrevious = 0;
    mFlagsA &= ~0x08000000u;

    mpCharacterInst = AptCharacterInst::CreateCharacterInst(pCharacter);

    // Finish exactly as the console ctor (@0x82B00638, tail 0x82B006F0..0x82B00778; the character's type is read at
    // each test): dirty the node keyed on the character type.
    //   SetDirtyState(true, true)  -- when the character is a sprite(5) /
    //     button(4) / morph(8) / animation(9) / custom-control(16), or is null, else (false, false). Both
    //     the dirty and propagate args carry the SAME value (asm sets r4==r5). This
    //     sets the tick-dirty bit and pushes it up the display-list parent chain, so
    //     a freshly-placed sprite/animation child is BORN dirty and ticks on its own
    //     placement frame (SetDirtyState's internal shape/text/None gate still applies).
    //   SetGeneralizedProcessDirtyState(true / false) -- true when the character is a
    //     text(2) / button(4) / sprite(5); sets the self bit and propagates the subtree bit up.
    // This is the real mechanism that composes nested content -- NOT a later render-tree
    // propagation pass. (Replaces the deferred hard-set stand-in, which both hard-set
    // the self bit unconditionally and omitted the tick-dirty bit fresh children need.)
    if (pCharacter == 0 || pCharacter->mnType == 5 || pCharacter->mnType == 4 || pCharacter->mnType == 8 ||
        pCharacter->mnType == 9 || pCharacter->mnType == 16)
    {
        SetDirtyState(true, true);      // These objects should be dirty since they contain display lists
    }
    else
    {
        SetDirtyState(false, false);    // These are leaf nodes and do not need to be ticked
    }

    if (pCharacter != 0 && (pCharacter->mnType == 2 || pCharacter->mnType == 4 || pCharacter->mnType == 5))
    {
        SetGeneralizedProcessDirtyState(true);
    }
    else
    {
        SetGeneralizedProcessDirtyState(false);
    }
}

// dtor @0x804E68 -- free the lazily-allocated asset string; mInstanceName is
// released by its member destructor. (Parent + char inst are released by
// DestroyGCPointers, which the GC runs first.)
AptCIH::~AptCIH()
{
    // ARTIST frees the asset string without clearing the slot (0x82AE72A0..0x82AE72B8).
    if (mpAssetString)
        gpNonGCPoolManager->Deallocate(mpAssetString, 4);
}

// ===========================================================================
// The zombie vector (AptGC.cpp, off_8324E528), the deferred-release vector (off_8324E51C) and the level lookup ClearCIH reads.
extern AptValueVector* gpAptZombieVector;
extern AptValueVector* gpValuesToRelease;
extern AptCIH*         _AptGetAnimationAtLevel(int nLevel);

// ClearCIH @0x82AF6020 -- tear down this node's placed character state: AptCIH::ClearCIH in ARTIST's older form. A zombie (CIHState 1)
// or undefined node returns at once. The node leaves the animation director's input set, the press / roll-over slots (back to the
// undefined singleton), the listener set and the shared new-instance table; an animation node drops its timer functions. A mask master
// (HasMask) and a mask (IsMask) unwire the "#!MASKMASTER!#" / "#!MASKSLAVE!#" cross-links and render item mask flags. A node with a
// character instance then runs the unload event (not during shutdown), keeps itself as an AS-visible zombie when external references
// still hold it (the zombie vector, the file's state to Zombie, the host hook, the zombies-dirty raise) and otherwise swaps in a fresh
// level instance (bDestroyGC) or nulls the slot, and `delete`s the old instance through vtable slot 0 after DestroyGCPointers. Every
// node ends clearing the AS-changed bit and SetHasClass(0). ARTIST has no null tests on the director / hash / mask accessors, no
// ClearData of the property hash before the zombie decision and no zombie-vector metrics; then come the vector-full and the zombie
// arms.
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

        // Each arm holds, destroys and deletes the old instance itself: PS3 0x816668 keeps both copies (0x816A74, 0x816CA0).
        if (bDestroyGC)
        {
            AptCharacterInst* pTemp = mpCharacterInst;
            mpCharacterInst = AptCharacterInst::CreateCharacterInst(NULL);
            mpCharacterInst->MoveRenderDataFrom(pTemp);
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

// RegisterReferences @0x7E9C78 -- GC mark: the parent link + the char inst's
// property hash.
void AptCIH::RegisterReferences()
{
    // RegisterReferences without its asserts and button arm. ARTIST (0x82ADC980) has no callback-installed gate (it calls
    // through the pointer at 0x82ADC9D4..0x82ADC9DC) and no null test on the child list's state (0x82ADCA2C).
    AptNativeHash* pNativeHash = GetNativeHash();

    if (mpDisplayListParent)
        AptValue::sReferenceRegistrationCb(this, reinterpret_cast<AptValue*&>(mpDisplayListParent), "Parent", 1);

    if (pNativeHash)
    {
        pNativeHash->RegisterReferences(this);
    }

    // Sprite/movie nodes (char type 5/9) also GC-mark their child display-list state: the child links keep placed
    // children reachable.
    if (mpCharacterInst)
    {
        if (IsSpriteInstBase())
        {
            AptCharacterSpriteInstBase* pChar = GetSpriteInstBase();
            AptDisplayListState* pDisp = pChar->mDisplayList.AsState();
            pDisp->RegisterReferences(this);
        }
    }
}

// DestroyGCPointers @0x82AF5FB0 -- release the parent + tear down the char inst
// (AptCIH::DestroyGCPointers): detach the instance, drop the parent, then DestroyGCPointers on the
// instance (it marks the render item deleted and destroys the property hash:
// AptCharacterInst::DestroyGCPointers 0x82AF5490) and `delete` it through vtable slot 0 (ARTIST
// 0x82AF6008..0x82AF6010).
void AptCIH::DestroyGCPointers()
{
    AptCharacterInst* pTemp = mpCharacterInst;
    mpCharacterInst = 0;

    if (mpDisplayListParent)
        mpDisplayListParent->Release();
    mpDisplayListParent = 0;

    if (pTemp)
    {
        pTemp->DestroyGCPointers();
        delete pTemp;
    }
}

// PreDestroy @0x7ECBAC
void AptCIH::PreDestroy()
{
    AptCIH_PreDestroyHook(this);
}

// ---- packed state / flags (ARTIST CIH+0x0C and +0x10) ----------------------
// GetCIHState / SetCIHState / GetZombieCount (ARTIST 0x82AD5138: signed 16-bit field at bits 7..22) are header-inline
// (AptCIH.h, after the class): ARTIST expands them in ClearCIH.

// ARTIST IsInCtor @0x82AD50F8 / SetInCtor @0x82AD5108.
bool AptCIH::IsInCtor() const { return (mFlagsA & 0x08000000u) != 0; }
void AptCIH::SetInCtor(uint32_t b)
{
    mFlagsA = (mFlagsA & ~0x08000000u) | ((b & 1u) << 27);
}

// ARTIST 0x82AD5198/0x82AD51A8: signed high 14 bits, low 18 preserved.
int AptCIH::GetCreatedOnFrame() const { return mFrameFlags.mnCreatedOnFrame; }
void AptCIH::SetCreatedOnFrame(int nFrame)
{
    mFrameFlags.mnCreatedOnFrame = nFrame;
}

// ---------------------------------------------------------------------------
// Character-type predicates -- each reads the character instance's type tag
// (mTypeFlags bits 26..31). The X360 bodies dereference mpCharacterInst directly
// (no null guard -- they are only called on placed nodes that own an instance).
// IsNone instead tests this value's own AptValue vtable index.
// ---------------------------------------------------------------------------
bool AptCIH::IsShapeInst() const         { return mpCharacterInst->GetTypeTag() == 1; }   // @0x82AD5A30
bool AptCIH::IsDynamicTextInst() const   { return mpCharacterInst->GetTypeTag() == 2; }   // @0x82AD5A50
// IsButtonInst @0x82AD5A10 is header-inline (AptCIH.h, after the class), like IsAnimationInst below.
bool AptCIH::IsMorphInst() const         { return mpCharacterInst->GetTypeTag() == 8; }   // @0x82AD5A90
// IsAnimationInst @0x82AD5AB0 is header-inline (AptCIH.h, after the class): ARTIST expands the test in its callers
// (SetCharacterInst 0x82B005D0, ClearCIH 0x82AF6418) and keeps this standalone copy.
bool AptCIH::IsLevelInst() const         { return mpCharacterInst->GetTypeTag() == 15; }  // @0x82AD5AD0
bool AptCIH::IsCustomControlInst() const { return mpCharacterInst->GetTypeTag() == 16; }  // @0x82AD5B08

// IsSpriteInst @0x82AD59B0 is header-inline (AptCIH.h, after the class); ARTIST expands it in ClearCIH.

// IsNone @0x82AD5AF0 -- this value is the empty placeholder (AptCIHNone, AptValue
// vtable index 37), rather than testing a character instance.
bool AptCIH::IsNone() const { return static_cast<uint32_t>(getVtblIndex()) == 37u; }

// ---------------------------------------------------------------------------
// Delegated mask / property reads (through the character instance + its render
// item). GetNativeHash null-guards the char inst (as the X360 does); IsMask/HasMask
// dereference it directly (only valid on placed nodes that own an instance).
// ---------------------------------------------------------------------------
// GetNativeHash @0x82AD5B28 is header-inline (AptCIH.h, after the class); ARTIST expands it in ClearCIH.

// (objectMemberLookup @0x82B0DF70 / objectMemberSet @0x82B09E58 -- the built-in
// member recognizers -- are homed in AptCIHMembers.cpp.)
// IsMask @0x82AD5BA0 / HasMask @0x82AD5BB8 are header-inline (AptCIH.h, after the class); ARTIST expands both in ClearCIH.

// ---------------------------------------------------------------------------
// SetDirtyState @0x82AD76B8 -- set/clear ARTIST mFlagsA dirty bit 0x02000000. Clearing, or a non-renderable character type (shape 1 /
// dynamic-text 2 / static-text 10) or the empty AptCIHNone placeholder, leaves it
// clear. When a renderable node is dirtied with bPropagate, the dirty bit is pushed
// up the display-list parent chain, stopping at the first already-dirty ancestor.
// ---------------------------------------------------------------------------
void AptCIH::SetDirtyState(bool bDirty, bool bPropagate)
{
    if (!bDirty)
    {
        mFlagsA &= ~0x02000000u;
        return;
    }

    const int nType = mpCharacterInst->GetTypeTag();
    if (nType == 1 || nType == 2 || nType == 10 || IsNone())
    {
        mFlagsA &= ~0x02000000u;
        return;
    }

    mFlagsA |= 0x02000000u;
    if (bPropagate)
    {
        for (AptCIH* pAncestor = mpDisplayListParent; pAncestor; )
        {
            if ((pAncestor->mFlagsA & 0x02000000u) != 0)
                break;
            AptCIH* pNext = pAncestor->mpDisplayListParent;
            pAncestor->mFlagsA |= 0x02000000u;
            pAncestor = pNext;
        }
    }
}

// ===========================================================================
// Movie-clip play-head -- the per-frame timeline driver (tick / jumpToFrame /
// _gotoAndX). DECOMPILED from the X360 ARTIST.XEX, verified against the asm.
//
// The play-head state lives in the node's AptCharacterSpriteInstBase (the sprite/
// movie-clip + animation char instances): the asm reaches it as mpCharacterInst's
// dwords [4]/[5]/[8] and its embedded child list [7]. The named members are:
//   mnGotoFrame       (+0x10, dword[4]) -- the LIVE current play-head frame (the
//                     header's earlier "-1 pending goto sentinel" label was refined:
//                     these three functions PROVE +0x10 is the active current-frame
//                     counter the timeline driver reads/advances).
//   mnClipActionFlags (x64 +0x24) -- x64 bit layout: bit 25 (0x2000000, bIsPlaying) =
//                     "needs a frame action this tick", bit 24 (0x1000000, bJustLoaded)
//                     = "auto-play / freshly placed". (The LOW 24 bits are the AS
//                     clip-event mask, untouched here. X360 kept these reversed:
//                     state bits 6/7, mask high-24.)
//   mnLastActionFrame (+0x20, dword[8]) -- the frame id stamped for queueFrameActions.
//   mDisplayList      (+0x1C, dword[7]) -- the clip's child display list.
// ===========================================================================

// jumpToFrame @0x82B0BD50 -- seek the clip's play-head to nFrame: AptCIH::jumpToFrame as ARTIST compiled it. The clip's
// movie is re-derived from the sprite instance at each use (no hoisted pointer), the scratch pseudo list is a pool
// `new` / `delete` (AptPseudoDisplayList's sized operator new / delete, ARTIST 0x82B0BDD8 / 0x82B0BEAC), and the replay
// calls the two-argument DoTemporaryFrameControls.
void AptCIH::jumpToFrame(int nFrame)
{
    // No-op on the empty AptCIHNone placeholder (vtbl index 37).
    if (getVtblIndex() == AptVFT_CIHNone)
        return;

    AptCharacterSpriteInstBase* pSprInstBase =
        static_cast<AptCharacterSpriteInstBase*>(mpCharacterInst);
    if (nFrame < 0 || nFrame >= AptGetClipMovie(pSprInstBase)->mnFrameCount)
    {
        return;
    }

    if (nFrame == pSprInstBase->mnGotoFrame)
    {
        return;
    }
    else if (nFrame == pSprInstBase->mnGotoFrame + 1)
    {
        // Single step forward: just replay the one frame's commands.
        pSprInstBase->mnGotoFrame = nFrame;
        AptGetClipMovie(pSprInstBase)->doFrameControls(&pSprInstBase->mDisplayList, this, pSprInstBase->mnGotoFrame);
    }
    else
    {
        // Arbitrary jump: rebuild the intervening display-list state into a
        // scratch pseudo list, replaying every skipped frame, then merge it.
        //
        // LIVE (2026-07-02, after five staged rounds): the replay pipeline is
        // native-8 through six fixed layers (the AptPlaceObjectInfo_t re-lay,
        // the snapshot ctor, mergeState's source head, the node/scratch pool
        // sizes, AddToDisplayList/ReplaceDisplyListItem's record id + embedded
        // -anim chain, the dispatcher's depth word), and the removal chain the
        // merge exercises was made faithful to the arbiter by the 2026-07-02
        // deletion-chain audit: AddToDelayReleaseList opens with the vtbl[0]
        // AddRef PIN (was mislabeled PreDestroy), removeItem does NOT release
        // (the fabricated "balance" drop was removed), ClearCIH's slot-5 tail
        // is SetHasClass(0) (was a fabricated Release), and the Release zero-
        // path teardown is ForceDelete (X360 vtbl+0x2C / XB1 +88). Boot-
        // verified: removals free at ATDRL's final Release only, 0 asserts.
        AptNativeHash* pOldObject = pSprInstBase->GetNativeHash();   // the instance's AS property hash (dword[3], 0x82B0BDD0)

        AptPseudoDisplayList* pDisplayTest = new AptPseudoDisplayList(this);

        bool bJumpAhead = pSprInstBase->mnGotoFrame < nFrame ? true : false;   // a jump ahead needs less work

        if (pSprInstBase->mbJustLoaded == 1)
            pSprInstBase->mnGotoFrame = 0;

        // Replay every frame from the current play-head up to and including
        // nFrame into the scratch list (stopping early if it would run past the
        // clip's end). The play-head (mnGotoFrame) is the loop variable.
        for (pSprInstBase->mnGotoFrame = pSprInstBase->mnGotoFrame < nFrame ? pSprInstBase->mnGotoFrame : 0;
             pSprInstBase->mnGotoFrame <= nFrame && pSprInstBase->mnGotoFrame < AptGetClipMovie(pSprInstBase)->mnFrameCount;
             pSprInstBase->mnGotoFrame++)
        {
            AptGetClipMovie(pSprInstBase)->DoTemporaryFrameControls(pDisplayTest, pSprInstBase->mnGotoFrame);
        }

        pSprInstBase->mnGotoFrame = nFrame;
        pSprInstBase->mDisplayList.mergeState(pDisplayTest, pOldObject, bJumpAhead);
        delete pDisplayTest;
    }

    // now, one way or the other we have an up to date display list for the target frame; queue its actions
    pSprInstBase->mnLastActionFrame = pSprInstBase->mnGotoFrame;
    AptGetClipMovie(pSprInstBase)->queueFrameActions(this, pSprInstBase->mnGotoFrame);
}

// tick @0x82B0BED8 -- advance the movie-clip node one frame: AptCIH::tick in ARTIST's older form (the early return on a
// clean node without the later IsSkipEval, 0x82B0BEEC; no button arm).
//
int AptCIH::tick()
{
    if (mInstanceFlags.mbDirty == 0)   // If we are not dirty, jump out early
        return 0;

    if (IsSpriteInstBase())
    {
        AptCharacterSpriteInstBase* pSpriteInst = GetSpriteInstBase();

        pSpriteInst->mnLastActionFrame = 0;   // mnGotoAnded

        // ARTIST 0x82B0BF3C..0x82B0BF54 / 0x82B0BFC0: the play test reads the new-class-init-order flag of gAptInitParms
        // (0x82F733B8 + 0x3F), not a separate gate byte.
        if (pSpriteInst->mbIsPlaying || (pSpriteInst->mbJustLoaded && gAptInitParms.bUseNewClassInitOrder))
        {
            // dynamically created emptymovieclip has bCreatedDynamic set to true.
            if (pSpriteInst->GetCreatedDynamic())
            {
                pSpriteInst->mnGotoFrame = 0;
            }
            else
            {
                pSpriteInst->mnGotoFrame++;
            }
            // ARTIST's CFG has no flag variable: both arms below branch straight to the enterFrame stage
            // (0x82B0BF9C / 0x82B0BFBC -> 0x82B0C040). The console text had the goto.
            if (pSpriteInst->mnGotoFrame == 1 && AptGetClipMovie(pSpriteInst)->mnFrameCount == 1)
            {
                pSpriteInst->mnGotoFrame = 0;
                goto label_27;
            }
            else if (pSpriteInst->mnGotoFrame == AptGetClipMovie(pSpriteInst)->mnFrameCount)
            {
                // this has to be jump to frame 0, not just clear the DL and replay the first frame
                // because buttons/sprites need to maintain their state from the last->first frame, which jump does
                jumpToFrame(0);
                goto label_27;
            }
        }

        if (pSpriteInst->mbIsPlaying || (pSpriteInst->mbJustLoaded && gAptInitParms.bUseNewClassInitOrder))
        {
            // do control tags (but not actions)
            AptGetClipMovie(pSpriteInst)->doFrameControls(&pSpriteInst->mDisplayList, this, pSpriteInst->mnGotoFrame);
        }

        if (pSpriteInst->mbIsPlaying || (pSpriteInst->mbJustLoaded && gAptInitParms.bUseNewClassInitOrder))
        {
            pSpriteInst->mnLastActionFrame = -1 * pSpriteInst->mnGotoFrame;   // negative while the frame's actions are queued
            AptGetClipMovie(pSpriteInst)->queueFrameActions(this, pSpriteInst->mnGotoFrame);
            pSpriteInst->mnLastActionFrame = pSpriteInst->mnGotoFrame;        // reset to the original value
        }

label_27:
        if (!pSpriteInst->mbJustLoaded || IsAnimationInst())
        {
            if (HasEvent(2))   // AptEventActionFlag_EnterFrame (onEnterFrame, ARTIST 0x82B0C08C)
            {
                queueClipEvents(2, gnAptActionFrameId, 1);
            }
        }
        if (pSpriteInst->mbJustLoaded)
        {
            if (HasEvent(1))   // AptEventActionFlag_OnLoad (ARTIST 0x82B0C0D0)
            {
                queueClipEvents(1, gnAptActionFrameId, 1);
            }
            pSpriteInst->mbJustLoaded = 0;
        }

        uint32_t bDirty = pSpriteInst->mDisplayList.tick(-1, 0);   // Get the branch dirty state
        if (!HasEvent(2))                                          // Do only if we don't have a onEnterFrame
        {
            if (pSpriteInst->mbIsPlaying == false || AptGetClipMovie(pSpriteInst)->mnFrameCount == 1)   // not playing or one frame: update
            {
                mInstanceFlags.mbDirty = bDirty;
            }
        }
        else                                                       // Else I must be dirty
        {
            mInstanceFlags.mbDirty = 1;
        }
    }
    return mInstanceFlags.mbDirty;
}

// (AptCIH::_gotoAndX @0x82B0D2F0 -- the AS gotoAndPlay/gotoAndStop core -- is the
// static member homed in AptCIHNativeFunctionHelper.cpp, the sole caller family's
// TU. The duplicate body this TU carried was RETIRED 2026-07-10: two homes for one
// console function drifted -- one had the play-arm SetDirtyState right while the
// live one had it inverted onto the stop arm, freezing every gotoAndPlay'd
// transition on a settled node.)

// ---------------------------------------------------------------------------
// MultParentMatrix -- reference AptCIH.cpp:7469. To transform B by A the product is A * B, so each ancestor's
// position matrix is applied to the accumulated matrix as the walk goes up the chain.
// ---------------------------------------------------------------------------
void AptCIH::MultParentMatrix(const AptCIH* pCur, AptMatrix& cur) const
{
    while (pCur)
    {
        AptRenderingContext::multMatrix(pCur->GetPositionMatrixConst(), &cur, &cur);
        pCur = pCur->GetDisplayListParent();
    }
}
