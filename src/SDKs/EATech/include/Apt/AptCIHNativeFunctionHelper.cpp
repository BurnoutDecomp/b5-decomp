// ===========================================================================
// EATech Apt -- AptCIHNativeFunctionHelper: the AS movie-clip native methods.
//
// DECOMPILED from the X360 ARTIST.XEX (0x82AD6F80 .. 0x82B0DF68). Each sMethod_*
// is an ActionScript native-method callback the apt VM's CallMethod dispatch
// invokes as f(pContext, nArgCount), where pContext is the AptCIH the method was
// called on; arguments are read off the global native-method argument stack
// (gAptActionInterpreter.stackAt(i), i=0 the last pushed), and the
// result is an AptValue* (the shared `undefined` singleton when there is none).
//
// This file carries the subset whose callees are all already homed as named APIs
// (the trivial dispatchers + the predicate/accessor-driven methods). The methods
// that chase the not-yet-named internals of AptRenderItem / TextFormat / the
// display-list state machine, or that call the still-unhomed AptCIH /
// AptActionInterpreter behavioural entry points (InsertChild / SetProceduralProperty
// / findCharacterInLibrary / _doCloneSprite / loadVariables / getName /
// AptDisplayListState::*), are left for a follow-on pass so their offsets are not
// fabricated here.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include <new>   // placement new (the TextFormat copy-ctor into a pool block)
#include "SDKs/EATech/include/Apt/AptCIHNativeFunctionHelper.h"

#include "SDKs/EATech/include/Apt/AptCIH.h"                       // AptCIH (the scene node)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"             // GetTypeTag / GetRenderItem*
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"   // mnGotoFrame / mnClipActionFlags / mDisplayList
#include "SDKs/EATech/include/Apt/AptRenderItem.h"                // GetDepth (render-item depth)
#include "SDKs/EATech/include/Apt/AptDisplayList.h"               // removeClonedObject
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"          // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"            // AptFloat::Create / GetFloat
#include "SDKs/EATech/include/Apt/AptNativeHash.h"                // localToGlobal _x/_y point hash
#include "SDKs/EATech/include/Apt/AptRenderingContext.h"          // multMatrix (local->world concat)
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"             // the localToGlobal world-matrix scratch
#include "SDKs/EATech/include/Apt/AptString/EAString.h"           // EAStringC (the AS-arg string scratch)
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"         // the AS VM (clone / loadVariables this-ptr)
#include "SDKs/EATech/include/Apt/AptObject.h"                    // AptObject (the getBounds result object)
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"          // StringPool::GetString (getBounds member names)
#include "SDKs/EATech/include/Apt/AptTextFormat.h"                // TextFormat record (setTextFormat) + AptTextFormat
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"          // getTextFormat's align argument
#include "SDKs/EATech/include/Apt/AptCharacterTextInst.h"         // SetCreatedDynamic / SetStateFlags / GetBoundsWritable (createTextField)
#include "SDKs/EATech/include/Apt/AptRenderItemDynamicText.h"     // mpTextFormat / mStateFlags / SetAlignment / SetTextFormat
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"          // findInst / ChangeDepth / swapDepths (swapDepths)
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"             // mpPositionMatrix tx/ty (getBounds)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h"    // mAnimationFilePtr (getBytesTotal)
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"           // AptString::str (the goto label)
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"           // AptAnimationTarget::TickNewInsts (static)
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"     // mpValue (the boxed label form)
#include "SDKs/EATech/include/Apt/AptValueWithHash.h"           // mHash (the embedded property hash)
#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"      // the operand-stack view (gotoAndX)
#include "SDKs/EATech/include/Apt/AptMovie.h"                     // mpLabelHash (label -> frame)
#include "SDKs/EATech/include/Apt/AptCharacter.h"                 // the movie character (KU_AptEmbeddedMovieOff)
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"        // the def base (findCharacterInLibrary)
#include "SDKs/EATech/include/Apt/AptSharedPtr.h"                 // AptFilePtr op= (the export file-assign)
#include "SDKs/EATech/include/Apt/AptLoader.h"                    // AptLoader::Load (the LoadX360 wrapper)
#include <string.h>                                               // _stricmp (the library-name compares)
#include "SDKs/EATech/include/Apt/AptCharacterHelper.h"           // spDefaultMovieCharacter/CreateMovieCharacterInst (createEmptyMovieClip)
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"     // AptBoolean::Create (getTextFormat)
#include "SDKs/EATech/include/Apt/AptCharacterFont.h"        // the font character of the text format getters
#include "SDKs/EATech/include/Apt/AptCharacterDynamicText.h"      // spDefaultTextCharacter -> AptCharacter upcast (createTextField)
#include "SDKs/EATech/include/Apt/AptTarget.h"                    // gpAptTarget->mpAnimationTarget/mpLinker (attachMovie/loadMovie)
#include "SDKs/EATech/include/Apt/AptLinker.h"                    // AptLinker::Load (loadMovie)
#include "SDKs/EATech/include/Apt/AptFile.h"                      // mFileName (getBytesTotal)
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"            // AptFloat::Create (getBytesTotal)
#include "SDKs/EATech/Apt/DogmaAllocator.h"                       // gpAptPseudoDataPool (the TextFormat pool)

AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_gotoAndPlay = 0;   // ARTIST 0x8324E440
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_gotoAndStop = 0;   // ARTIST 0x8324E43C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_prevFrame = 0;   // ARTIST 0x8324E48C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_nextFrame = 0;   // ARTIST 0x8324E488
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_stop = 0;   // ARTIST 0x8324E480
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_play = 0;   // ARTIST 0x8324E484
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_loadVariables = 0;   // ARTIST 0x8324E47C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_attachMovie = 0;   // ARTIST 0x8324E444
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_loadMovie = 0;   // ARTIST 0x8324E448
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_unloadMovie = 0;   // ARTIST 0x8324E44C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_duplicateMovieClip = 0;   // ARTIST 0x8324E450
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_removeMovieClip = 0;   // ARTIST 0x8324E454
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_createTextField = 0;   // ARTIST 0x8324E45C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_removeTextField = 0;   // ARTIST 0x8324E458
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_getDepth = 0;   // ARTIST 0x8324E460
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_getBounds = 0;   // ARTIST 0x8324E46C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_hitTest = 0;   // ARTIST 0x8324E474
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_startDrag = 0;   // ARTIST 0x8324E470
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_createEmptyMovieClip = 0;   // ARTIST 0x8324E478
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_getNewTextFormat = 0;   // ARTIST 0x8324E430
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_getTextFormat = 0;   // ARTIST 0x8324E434
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_setTextFormat = 0;   // ARTIST 0x8324E42C
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_getBytesTotal = 0;   // ARTIST 0x8324E490
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_getBytesLoaded = 0;   // ARTIST 0x8324E494
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_swapDepths = 0;   // ARTIST 0x8324E464
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_setMask = 0;   // ARTIST 0x8324E468
AptNativeFunction* AptCIHNativeFunctionHelper::psMethod_localToGlobal = 0;   // ARTIST 0x8324E438

// ---------------------------------------------------------------------------
// Behavioural callees of the AS movie-management methods below -- all HOMED:
//   AptCIH::InsertChild @0x82B09CA0 -- member (declared in AptCIH.h, included above;
//     body in AptCIHBehaviour.cpp).
//   findCharacterInLibrary @0x82AFDF58 -- resolve an exported library symbol name to
//     a character in pNode's movie (a3 = "search imports" flag); defined BELOW in
//     this TU (forward-declared for the earlier sMethods).
//   AptAnimationTarget::TickNewInsts -- static member (drains the new-instance
//     table off_8324E544).
//   AptHook_GetBytesTotal (gAptFuncs slot, X360 dword_8324E8AC) -- host query,
//     defined below (PC host-callback boundary leaf).
// ---------------------------------------------------------------------------
extern AptCharacter* findCharacterInLibrary(AptCIH* pNode, EAStringC* pName, bool bSearchImports);
             // dword_8324E8AC

// ---------------------------------------------------------------------------
// The process-wide AS VM (storage HOMED in AptGlobals.cpp, &dword_8324E760). The natives
// read their arguments off its operand stack (X360 off_8324E768 / dword_8324E760 =
// mOperandStack.mppItems / mnTop): the i-th AS argument (i=0 = last pushed) is
// gAptActionInterpreter.stackAt(i).
// ---------------------------------------------------------------------------
extern AptActionInterpreter gAptActionInterpreter;   // &dword_8324E760

// The shared "undefined" value (off_8324D814; storage HOMED in AptGlobals.cpp).
extern AptValue* gpUndefinedValue;

// Most of these methods open on AptValue::isCIH(): a defined movie-clip handle
// (AptVFT_CharacterInstHandle) or a CIHNone.

// The clip's play-head "playing" bit (bIsPlaying, x64 mnClipActionFlags bit 25); set by
// sMethod_play, cleared by sMethod_nextFrame. (Console *(spriteBase+0x14) & 0x40.)

// ===========================================================================
// sMethod_getDepth @0x82AED6D8 -- AS getDepth(): the node's display depth (the
// render item's depth minus the 0x4000 AS depth bias), or undefined when the
// receiver is not a placed movie-clip / CIHNone.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_getDepth(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    if (pNode->isCIH())
        return AptInteger::Create(pNode->GetCharacterInst()->GetRenderItem()->GetDepth() - 0x4000);
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_play @0x82AE2AC8 (PS3 @0x7EE574) -- AS play(): start the play-head of a
// movie-clip / animation node (character type tag 5 or 9) via
// AptCIH::SetIsPlaying(true) -- sets the clip's "playing" bit (mnClipActionFlags
// |= 0x40) and dirties the node. Always returns undefined.
// (The X360 inlines SetIsPlaying, which is why the earlier recon open-coded the
// bit write here; the PS3 external ships the shared member both this and
// sMethod_stop tail into.)
// ===========================================================================
// ARTIST records the sprite predicate at 0x82AE2AF8 before the playback update.
#if defined(_XBOX) && defined(_MSC_VER)
#endif
AptValue* AptCIHNativeFunctionHelper::sMethod_play(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* pNode = static_cast<AptCIH*>(pContext);
    if (pNode->IsSpriteInstBase())
        pNode->SetIsPlaying(true);
    return gpUndefinedValue;
}
#if defined(_XBOX) && defined(_MSC_VER)
#endif

// ===========================================================================
// sMethod_stop (PS3 @0x7EE5D4; the X360 creator is @0x82B0E9A8 / off_8324E480 --
// the ARTIST export set has no record for the body, see the PS3 symbol
// _ZN26AptCIHNativeFunctionHelper12sMethod_stopEP8AptValuei) -- AS stop(): halt
// the play-head of a movie-clip / animation node (character type tag 5 or 9) via
// AptCIH::SetIsPlaying(false). sMethod_play's exact mirror EXCEPT that the stop
// arm does NOT dirty the node (SetIsPlaying only calls SetDirtyState when the
// argument is 1). Always returns undefined.
//
// ⚠️ This native was a deferred no-op (AptCIHMembers.cpp objectMemberGet case 110
// returned nullptr, so `clip.stop()` resolved to `undefined` and silently did
// nothing). That is NOT inert: B5ComplexBar.Done(liSize) -- the AS class behind
// every stats/progress bar in the GUI -- is
//     Done(liSize) { CAptCommunicator.SendAptEvent(4, liSize, this.msName);
//                    this.stop(); }
// so with stop() dropped the bar timeline ran straight on through the NEXT
// segment frame and fired another transition-complete, which the C++
// BrnGui::ComplexBar::HandleTransitionComplete answered by re-kicking a
// transition to the segment it had just left. The result was a permanent
// two-frame oscillation around the target segment -- one halting
// BrnComplexBar.cpp:67 "Transition should be currently running" dev assert per
// cycle, per bar, forever (the Junkyard car-select screen's assert storm:
// ~5/s/bar, fps 100 -> 42, and an assert overlay on every dumped frame).
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_stop(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    const uint32_t nTypeTag = pNode->GetCharacterInst()->GetTypeTag();

    if (nTypeTag == 5 || nTypeTag == 9)
    {
        pNode->SetIsPlaying(false);
    }
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_nextFrame @0x82B0D568 -- AS nextFrame(): advance the play-head one frame
// (jumpToFrame(mnGotoFrame + 1)) and clear the clip's "playing" bit
// (mbIsPlaying = 0). Always returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_nextFrame(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    AptCharacterSpriteInstBase* const pSprite =
        static_cast<AptCharacterSpriteInstBase*>(pNode->GetCharacterInst());

    // Seek the node's play-head (the real member AptCIH::jumpToFrame, AptCIH.cpp).
    pNode->jumpToFrame(pSprite->mnGotoFrame + 1);

    pNode->SetIsPlaying(false);
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_setMask @0x82AF8EE0 -- AS setMask(maskClip): make the single argument the
// mask for this node. With exactly one argument (or when the receiver itself is not
// a clip handle / CIHNone), the argument is read as the candidate; it must be a clip
// handle / CIHNone, and -- only when it is a DEFINED clip handle -- AptCIH::SetMask
// is invoked with it. Always returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_setMask(AptValue* pContext, int nArgCount)
{
    // The X360 short-circuits straight to the argument path when there is exactly
    // one argument; otherwise it first requires the receiver to be a clip / CIHNone.
    if (nArgCount != 1 && pContext->isCIH())
        return gpUndefinedValue;

    AptValue* const pArg = gAptActionInterpreter.stackAt(0);
    if (pArg->isCIH() && pArg->getIsDefined())   // defined clip OR defined CIHNone (asm has no vtbl re-test)
    {
        // The receiver is the MASTER; SetMask takes the slave node it masks.
        static_cast<AptCIH*>(pContext)->SetMask(static_cast<AptCIH*>(pArg));
    }
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_gotoAndPlay @0x82B0D438 / sMethod_gotoAndStop @0x82B0D430 -- AS
// gotoAndPlay/gotoAndStop(frame): tail-call AptCIH::_gotoAndX with the play flag
// (1 = play, 0 = stop).
// ===========================================================================
// ---------------------------------------------------------------------------
// AptCIH::_gotoAndX @0x82B0D2F0 -- the shared gotoAndPlay/gotoAndStop core (the
// REAL static member AptCIH::_gotoAndX; promoted from the interim free-function home 2026-07-10).
// With at least one argument on the operand stack:
//   * a level placeholder node (charInst mTypeFlags tag 15, 0x3C000000) is a
//     no-op;
//   * a STRING argument (the inlined isString(): vtbl 1/33 + defined) is a
//     frame LABEL: both string forms yield the embedded EAStringC (+8 -- the
//     AptString's `str`, or the StringObject's boxed value's), looked up in
//     the clip movie's label hash (movie word[2]); frame = hash hit
//     (an AptInteger) + 1, or 0 on a miss (-1 + 1);
//   * otherwise frame = toInteger(arg);
//   * AS frames are 1-based: frame -= 1; a negative result is a no-op;
//   * jumpToFrame(frame); the sprite's playing bit (bIsPlaying, x64 bit 25)
//     := bPlay; a PLAY additionally calls SetDirtyState(1, 1) (X360 @0x82B0D3F8:
//     `if (v14 == 1) SetDirtyState(1,1)` where v14 = bPlay != 0).
// Returns the shared undefined singleton (off_8324D814) either way.
// ---------------------------------------------------------------------------

AptValue* AptCIH::_gotoAndX(AptValue* pContext, int nArgCount, int bPlay)
{
    if (nArgCount >= 1)
    {
        AptValue* const pArg = gAptActionInterpreter.stackAt(0);
        AptCIH* const pNode = static_cast<AptCIH*>(pContext);

        if (!pNode->IsLevelInst())
        {
            int nFrame;
            if (pArg->isString())
            {
                nFrame = static_cast<const AptCharacterSprite*>(pNode->GetCharacterInst()->GetCharacterConst())
                             ->mMovie.labelToFrame(pArg->c_string()->GetInternalString()) + 1;
            }
            else
            {
                nFrame = pArg->toInteger();
            }

            --nFrame;   // AS frames are 1-based
            if (nFrame >= 0)
            {
                pNode->jumpToFrame(nFrame);
                pNode->SetIsPlaying(bPlay != 0);
            }
        }
    }
    return gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// findCharacterInLibrary @0x82AFDF58 (HOMED 2026-07-02, retiring the null
// stub). Resolve an exported library symbol name to its AptCharacter: walk
// pNode's display-parent chain; at each node, take its character's owning def
// base (the character's mpFixupLink back-link -- charTable[0], the root --
// plus KU_AptEmbeddedMovieOff), then
//   * scan the EXPORT list (mpInitList: name @+0, id @+8, stride 0x10) with a
//     case-insensitive compare against pName; a hit returns
//     charTable[id], first assigning the STARTING node's character's
//     AptFile into the hit's null mpAnimationFile slot (the ref-counted
//     AptFilePtr assignment -- console AptFile::operator=(char+0xC, ...));
//   * when bSearchImports (always true past the first node), scan the IMPORT
//     table (mpImportTable: class name @+8, id @+0x10, stride 0x20); a hit
//     returns charTable[id] directly.
// Null when the chain is exhausted.
// ---------------------------------------------------------------------------
AptCharacter* findCharacterInLibrary(AptCIH* pNode, EAStringC* pName, bool bSearchImports)
{
    const AptCharacter* const pChar = pNode->GetCharacterInst()->GetCharacterConst();
    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(pChar->mpFixupLink);

    for (int32_t i = 0; i < pAnim->mnInitListCount; ++i)
    {
        if (_stricmp(pName->GetBuffer(), static_cast<const char*>(pAnim->mpInitList[i].mpInitObject)) == 0)
        {
            AptCharacter* const pFound = pAnim->mpCharacterTable[pAnim->mpInitList[i].mnIndicator];
            // An unbound character takes the file of the node whose library holds it (0x82AFE04C..0x82AFE060).
            if (pFound->mpAnimationFile == 0)
                *reinterpret_cast<AptFilePtr*>(&pFound->mpAnimationFile) = *reinterpret_cast<const AptFilePtr*>(&pChar->mpAnimationFile);
            return pFound;
        }
    }

    if (bSearchImports)
    {
        for (int32_t i = 0; i < pAnim->mnImportCount; ++i)
        {
            if (_stricmp(pName->GetBuffer(), pAnim->mpImportTable[i].mpClassName) == 0)
                return pAnim->mpCharacterTable[pAnim->mpImportTable[i].mnId];
        }
    }

    if (pNode->GetDisplayListParent())
        return findCharacterInLibrary(pNode->GetDisplayListParent(), pName, true);
    return 0;
}

// ---------------------------------------------------------------------------
// AptLabelToFrame (HOMED 2026-07-02, retiring the stub -1). The frame-
// label resolve the GotoLabel/GotoFrame2 opcode handlers extracted: the node's
// clip movie's label hash (the X360 @0x82B0C618 chain: charInst -> render item
// -> character -> embedded movie word[2]), Lookup(label) -> toInteger, or -1
// on a miss / no hash. Returns the 0-based frame (the callers' >= 0 gate and
// the +1/-1 label arithmetic live at the call sites, matching the asm).
// ---------------------------------------------------------------------------
int AptLabelToFrame(AptCIH* pNode, const EAStringC* pLabel)
{
    const AptCharacter* const pChar =
        pNode->GetCharacterInst()->GetRenderItem()->mpCharacter;
    const AptMovie* const pMovie = reinterpret_cast<const AptMovie*>(
        reinterpret_cast<const char*>(pChar) + KU_AptEmbeddedMovieOff);
    AptNativeHash* const pLabels = pMovie->mpLabelHash;
    AptValue* const pHit = pLabels ? pLabels->Lookup(*pLabel) : 0;
    return pHit ? pHit->toInteger() : -1;
}

AptValue* AptCIHNativeFunctionHelper::sMethod_gotoAndPlay(AptValue* pContext, int nArgCount)
{
    return AptCIH::_gotoAndX(pContext, nArgCount, 1);
}

AptValue* AptCIHNativeFunctionHelper::sMethod_gotoAndStop(AptValue* pContext, int nArgCount)
{
    return AptCIH::_gotoAndX(pContext, nArgCount, 0);
}

// ===========================================================================
// sMethod_startDrag @0x82AD6F80 -- AS startDrag(): the X360 body indirect-calls the
// receiver's first vtable slot ((**pContext)(pContext)) and returns undefined. That
// vtable slot is AddRef (AptValue vtbl[0]); the call is a no-result self-AddRef.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_startDrag(AptValue* pContext, int /*nArgCount*/)
{
    // The X360 dispatches through pContext's vtbl[0] verbatim; vtbl[0] IS AddRef on
    // every shipped AptValue vtable (X360 CIH vtbl[+0] = 0x82ADCF20 = AddRef), so the
    // named virtual is the same dispatch.
    pContext->AddRef();
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_removeMovieClip @0x82B09AF0 -- AS removeMovieClip(): resolve the receiver
// to its backing object, and (when it is a defined clip handle / CIHNone) drop the
// cloned node from its display-list parent's child list. Always returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_removeMovieClip(AptValue* pContext, int /*nArgCount*/)
{
    AptValue* pResolved = 0;
    // AptActionInterpreter::valueToObject (homed in AptActionInterpreterInterpHelpers.cpp;
    // coerces the value to the object it designates under (scope, target), writing it
    // through the out-param). Canonical signature (scope, target, value, ppOut); the
    // console reaches it here with target == 0 (a null AptValue*), receiver == pContext.
    // AptActionInterpreter::valueToObject is now a member (declared in AptActionInterpreter.h).
    gAptActionInterpreter.valueToObject(pContext, 0, pContext, &pResolved);

    if (pResolved && pResolved->isCIH())
    {
        // The cloned node lives in its display-list parent's child display list
        // (the sprite-base instance's embedded AptDisplayList, console offset +0x1C);
        // remove the node at this clone's depth from it.
        AptCIH* const pCIH = static_cast<AptCIH*>(pResolved);
        AptCharacterSpriteInstBase* const pParentSprite =
            static_cast<AptCharacterSpriteInstBase*>(pCIH->GetDisplayListParent()->GetCharacterInst());
        pParentSprite->mDisplayList.removeClonedObject(pCIH);
    }
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_removeTextField @0x82B09B80 -- AS removeTextField(): byte-identical body
// to removeMovieClip (the X360 emits the same resolve-then-removeClonedObject path).
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_removeTextField(AptValue* pContext, int /*nArgCount*/)
{
    // The same statements as sMethod_removeMovieClip, a body of its own (0x82B09B80..0x82B09C08).
    AptValue* pResolved = 0;
    gAptActionInterpreter.valueToObject(pContext, 0, pContext, &pResolved);

    if (pResolved && pResolved->isCIH())
    {
        AptCIH* const pCIH = static_cast<AptCIH*>(pResolved);
        pCIH->GetDisplayListParent()->GetSpriteInstBase()->mDisplayList.removeClonedObject(pCIH);
    }
    return gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// The process-wide AS VM (storage HOMED in AptGlobals.cpp; the interpreter TUs are
// built). The X360 passes its base address (&dword_8324E760 == the interpreter's
// mOperandStack.mnTop slot [c:0x00]) as the `this` to the clone/loadVariables behavioural
// entry points below; declared as the extern global so the calls keep the exact
// shape. (The same singleton whose operand stack the natives above read.)
// ---------------------------------------------------------------------------

// AptActionInterpreter::_doCloneSprite (the AS duplicateMovieClip core; homed in
// AptActionInterpreterInterpHelpers.cpp). Canonical signature (interpreter, AptCIH*
// scope, AptValue* target, parent, nameValue, depth, initObject); the console reaches
// it here with scope == pContext (a CIH node) and target == 0.
// AptActionInterpreter::_doCloneSprite is now a member (declared in the header).

// AptActionInterpreter::loadVariables (the AS loadVariables core; homed in
// AptActionInterpreterInterpHelpers.cpp). Canonical signature (interpreter, scope,
// target, &urlString); the console reaches it here with target == 0.
// AptActionInterpreter::loadVariables is now a member (declared in the header).

// ===========================================================================
// sMethod_duplicateMovieClip @0x82B0DEE8 -- AS duplicateMovieClip(name, depth
// [, initObject]): clone this node into its parent under a new instance name at a
// fresh depth (AS depth + the 0x4000 bias), forwarding to the interpreter's
// _doCloneSprite core. The init object (arg 2) is optional -- absent (< 3 args)
// it passes null. Returns the new clone handle (or undefined).
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_duplicateMovieClip(AptValue* pContext, int nArgCount)
{
    // The reference body (AptCIH.cpp:993) reads the three operands in order -- name, depth, optional init object --
    // and converts the depth afterwards (ARTIST 0x82B0DF1C..0x82B0DF3C).
    AptValue* pTarget = gAptActionInterpreter.stackAt(0);                    // arg 0: new name
    AptValue* pDepth = gAptActionInterpreter.stackAt(1);                     // arg 1: AS depth
    AptValue* pInitObject = (nArgCount >= 3) ? gAptActionInterpreter.stackAt(2) : 0;   // arg 2: optional init object
    int nDepthInt;

    nDepthInt = pDepth->toInteger();
    return gAptActionInterpreter._doCloneSprite(
                                          static_cast<AptCIH*>(pContext), 0, pContext,
                                          pTarget, nDepthInt + 0x4000, pInitObject);
}

// ===========================================================================
// sMethod_loadVariables @0x82B09C10 -- AS loadVariables(url): with at least one
// argument, render arg 0 to its URL string and hand it to the interpreter's
// loadVariables core (node, the resolved URL); the EAStringC scratch's lifetime
// matches the X360's explicit InitFromBuffer / DecreaseInternalRefCount pair.
// Always returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_loadVariables(AptValue* pContext, int nArgCount)
{
    if (nArgCount > 0)
    {
        // The reference Apt source reads the argument first (AptValue *pUrl = stackAt(0)) and then builds the string:
        // ARTIST loads the stack slot (0x82B09C54 lwz r3,-4(r10)) before it stores the empty sentinel (0x82B09C58).
        AptValue* pUrl = gAptActionInterpreter.stackAt(0);
        EAStringC strURL;                                                     // the X360 &unk_82F72FF8 empty sentinel
        pUrl->toString(&strURL);                                 // arg 0 -> the URL
        gAptActionInterpreter.loadVariables(pContext, 0, &strURL);
    }
    return gpUndefinedValue;
}


   // (*dword_8324E8A4)

// The hitTest target gate is AptValue::isCIH(true): value type 12 (CharacterInst
// handle) OR 37 (CIHNone), WITHOUT the defined bit (the asm tests only meValueType).

// ===========================================================================
// sMethod_hitTest @0x82AED730 -- AS hitTest(): two overloads.
//   .hitTest(target)        (1 arg)  -- bounding-box overlap with another clip.
//   .hitTest(x, y [,shape]) (>=2)    -- is the world point (x,y) over this clip;
//                                       with a truthy 3rd arg, shape-precise.
// Returns an AptInteger 0/1.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_hitTest(AptValue* pContext, int nArgCount)
{
    if (nArgCount == 1)
    {
        AptValue* const pTarget = gAptActionInterpreter.stackAt(0);
        if (pTarget->isCIH(true))
        {
            AptRect thisRect;
            AptRect targetRect;
            static_cast<const AptCIH*>(pContext)->GetBoundingRect(&thisRect);
            static_cast<const AptCIH*>(pTarget)->GetBoundingRect(&targetRect);
            // Box overlap test (0x82AED7B4..0x82AED7F0).
            if (targetRect.fLeft <= thisRect.fRight && targetRect.fRight >= thisRect.fLeft
                && targetRect.fBottom >= thisRect.fTop && targetRect.fTop <= thisRect.fBottom)
            {
                return AptInteger::Create(1);
            }
        }
        return AptInteger::Create(0);
    }
    else if (nArgCount > 1)
    {
        const float fX = gAptActionInterpreter.stackAt(0)->toFloat();
        const float fY = gAptActionInterpreter.stackAt(1)->toFloat();

        if (nArgCount > 2 && gAptActionInterpreter.stackAt(2)->toInteger())
        {
            // Shape hit test: the host's callback (record + 0x8C, called at 0x82AED884).
            return AptInteger::Create(gAptFuncs.pfnPointHitTest(fX, fY,
                static_cast<AptAssetMoiveClip>(reinterpret_cast<uintptr_t>(pContext))));
        }

        AptRect thisRect;
        static_cast<const AptCIH*>(pContext)->GetBoundingRect(&thisRect);
        return AptInteger::Create(
            (fX < thisRect.fLeft || fX > thisRect.fRight || fY < thisRect.fTop || fY > thisRect.fBottom) ? 0 : 1);
    }
    return AptInteger::Create(0);
}

// ===========================================================================
// sMethod_localToGlobal @0x82AF5CE8 -- AS localToGlobal(point): transform the
// point object's {x,y} from this node's local space into global (stage) space.
// Reads the point's "x"/"y" hash entries, builds a translation matrix, concatenates
// every display-list ancestor's position transform up the tree, then writes the
// transformed translation back into the point's "x"/"y". Returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_localToGlobal(AptValue* pContext, int nArgCount)
{
    // ARTIST's body (0x82AF5CE8) is the reference's (AptCIH.cpp:587) without its ContainsNativeHashVirtual and null
    // tests: the point's hash is read at the value's +8, and both keys are looked up unconditionally.
    if (nArgCount == 0)
        return gpUndefinedValue;

    AptValueWithHash* const pPoint = static_cast<AptValueWithHash*>(gAptActionInterpreter.stackAt(0));   // the point object

    EAStringC xCoordinate("x");   // ARTIST 0x82143BF4
    EAStringC yCoordinate("y");   // ARTIST 0x82143BF8

    // Lookup / Set go straight to the embedded hash (ARTIST 0x82AF5D48: the hash is the value's +8, no virtual call).
    AptValue* pX = pPoint->Lookup(xCoordinate);
    AptValue* pY = pPoint->Lookup(yCoordinate);

    // The matrix of the point passed in, in local space; then every ancestor's position matrix, up the tree.
    AptMatrix coords = gAptIdentityMatrix;
    coords.tx = pX->c_float()->GetFloat();   // ARTIST 0x82AF5D84 / 0x82AF5D90: the float read at +8, no call
    coords.ty = pY->c_float()->GetFloat();
    for (const AptCIH* pCur = static_cast<AptCIH*>(pContext); pCur; pCur = pCur->GetDisplayListParent())
        AptRenderingContext::multMatrix(pCur->GetPositionMatrixConst(), &coords, &coords);

    // The global coordinates go back into the point object
    pX = AptFloat::Create(coords.tx);
    pPoint->Set(xCoordinate, pX);
    pY = AptFloat::Create(coords.ty);
    pPoint->Set(yCoordinate, pY);
    return gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// The shared Apt pseudo-data DOGMA pool (X360 off_8324D808; storage HOMED in
// AptGlobals.cpp, wired at AptInit) the text-format records are allocated from --
// the same gpAptPseudoDataPool the sibling Apt TUs (AptActionQueue /
// AptAnimationTarget) declare.
// ---------------------------------------------------------------------------
extern DOGMA_PoolManager* gpAptPseudoDataPool;   // off_8324D808

// ---------------------------------------------------------------------------
// TextFormat::copyTextFormatObj @0x82AE5820 (the X360 callee of get/setTextFormat)
// overlays pSource's non-inherit fields onto the receiver in place -- the real
// member, in AptTextFormat.cpp.
// ---------------------------------------------------------------------------

// ===========================================================================
// sMethod_getBounds @0x82AF5E28 -- AS getBounds([targetCoordSpace]): the receiver's
// bounding box, optionally expressed in another node's coordinate space.
//   .getBounds()        -- bounds in this node's own parent space.
//   .getBounds(target)  -- bounds relative to `target`'s local origin (target must
//                          be a DEFINED value); >1 arg -> undefined.
// Returns a fresh AS Object { xMax, xMin, yMax, yMin } (the four edge floats), each
// offset by the coordinate-space node's local translation (its render item's
// position matrix tx/ty). Undefined when the (single) target argument is undefined.
// Recorded difference (73.6 in BB_runtime.Apt.cpp, 77.6 standalone): ARTIST's record-form
// compares (`rlwinm.` 0x82AF5E78, `or.` 0x82AF5E8C) are the size-build form (D10; no pragma
// added), and the unity inlines AptObject::operator new where ARTIST keeps it out of line
// (0x82AF5E88, folded body 0x82AE6038; D12).
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_getBounds(AptValue* pContext, int nArgCount)
{
    if (nArgCount > 1)
        return gpUndefinedValue;

    // The coordinate-space node: the receiver by default, or the (defined) target arg.
    AptValue* pSpaceValue = pContext;
    if (nArgCount == 1)
    {
        AptValue* const pArg = gAptActionInterpreter.stackAt(0);   // arg 0: target space
        if (!pArg->getIsDefined())
            return gpUndefinedValue;
        pSpaceValue = pArg;
    }

    // The result object is built before anything else is read (ARTIST 0x82AF5E84..0x82AF5ECC:
    // AptObject::operator new, the out-of-line AptValueWithHash constructor, then the
    // inlined AptObject constructor's vtable and class-flag stores).
    AptObject* const pObject = new AptObject(AptVFT_Object, 8);

    // The coordinate-space node's local origin (its render item's position matrix
    // translation; null -> identity, the flt_8324E2B0 fallback of localToGlobal).
    AptCIH* const pSpaceNode = static_cast<AptCIH*>(pSpaceValue);
    const AptMatrix* pPos = pSpaceNode->GetCharacterInst()->GetRenderItem()->mpPositionMatrix;
    if (!pPos)
        pPos = &gAptIdentityMatrix;

    // The receiver's world AABB (left, top, right, bottom), shifted into the
    // coordinate-space node's local frame.
    AptRect rect;
    static_cast<const AptCIH*>(pContext)->GetBoundingRect(&rect);
    rect.fRight -= pPos->tx;
    rect.fLeft -= pPos->tx;
    rect.fTop -= pPos->ty;
    rect.fBottom -= pPos->ty;

    // The four AS edge members, read from the interned name table (ARTIST 0x82AF5F4C..0x82AF5F98:
    // StringPool::saConstant at 0x8324E580, entries 83, 84, 86 and 87).
    AptFloat* const pXMax = AptFloat::Create(rect.fRight);
    pObject->Set(*StringPool::GetString(StringPool::KU_NAME_XMAX), pXMax);
    AptFloat* const pXMin = AptFloat::Create(rect.fLeft);
    pObject->Set(*StringPool::GetString(StringPool::KU_NAME_XMIN), pXMin);
    AptFloat* const pYMax = AptFloat::Create(rect.fBottom);
    pObject->Set(*StringPool::GetString(StringPool::KU_NAME_YMAX), pYMax);
    AptFloat* const pYMin = AptFloat::Create(rect.fTop);
    pObject->Set(*StringPool::GetString(StringPool::KU_NAME_YMIN), pYMin);
    return pObject;
}

// ===========================================================================
// sMethod_setTextFormat @0x82AED470 -- AS setTextFormat(format): apply the
// TextFormat argument's defined fields to the receiver dynamic-text field. With at
// most 3 args, when arg 0 is a DEFINED TextFormat value, its format record overlays
// the text item's own TextFormat (creating one if the item has none), then each of
// the source's non-inherit fields (style flags, font name, size, alignment, indent)
// is pushed onto the render item with the matching dirty-state flags. Always returns
// undefined. (The console packs the per-field "needs re-layout" markers into the
// render item's mStateFlags; restored to the named accessors.)
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_setTextFormat(AptValue* pContext, int nArgCount)
{
    if (nArgCount <= 3)
    {
        AptValue* const pArg = gAptActionInterpreter.stackAt(0);
        if (pArg->getIsDefined() && pArg->isTextFormat())
        {
            AptTextFormat* const pTextFormat = static_cast<AptTextFormat*>(pArg);
            AptCharacterTextInst* const pTextInst =
                static_cast<AptCharacterTextInst*>(static_cast<AptCIH*>(pContext)->GetCharacterInst());

            int32_t nStyle;
            if (!pTextInst->GetTextFormatConst())
            {
                pTextInst->SetTextFormat(reinterpret_cast<AptValue*>(new TextFormat(&pTextFormat->mFormat)));
                nStyle = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnStyleFlags | pTextFormat->mFormat.mnStyleFlags;
            }
            else
            {
                nStyle = reinterpret_cast<const TextFormat*>(pTextInst->GetTextFormatConst())->mnStyleFlags | pTextFormat->mFormat.mnStyleFlags;
                reinterpret_cast<TextFormat*>(pTextInst->GetTextFormatWritable())->copyTextFormatObj(&pTextFormat->mFormat);
            }
            reinterpret_cast<TextFormat*>(pTextInst->GetTextFormatWritable())->mnStyleFlags = nStyle;

            if (!pTextFormat->mFormat.mFontName.IsEmpty())
                reinterpret_cast<TextFormat*>(pTextInst->GetTextFormatWritable())->mFontName = pTextFormat->mFormat.mFontName;

            if (pTextFormat->mFormat.mnColor != -1)
            {
                pTextInst->ClearStateFlags(1u);
                pTextInst->SetStateFlags(0x10400u);
            }

            if (pTextFormat->mFormat.mfSize != -1.0f)
            {
                if (pTextFormat->mFormat.mfSize <= 0.0f)
                    pTextFormat->mFormat.mfSize = 1.0f;
                pTextInst->SetFontSize(pTextFormat->mFormat.mfSize);
                pTextInst->ClearStateFlags(1u);
                pTextInst->SetStateFlags(0x10004u);
            }

            if (pTextFormat->mFormat.mnAlign != 3)
            {
                pTextInst->SetAlignment(pTextFormat->mFormat.mnAlign);
                pTextInst->ClearStateFlags(1u);
                pTextInst->SetStateFlags(0x20004u);
            }

            if (pTextFormat->mFormat.mnColor != -1)
            {
                pTextInst->ClearStateFlags(1u);
                pTextInst->SetStateFlags(0x400u);
            }
        }
    }
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_swapDepths @0x82AFBE10 -- AS swapDepths(target | depth): exchange this
// node's depth with another node's in the parent's display list.
//   .swapDepths(clip)   -- target a clip/CIHNone handle directly.
//   .swapDepths(name)   -- target the node placed under that instance name.
//   .swapDepths(depth)  -- target the node at that AS depth (+ the 0x4000 bias).
// When the resolved target is a defined, distinct node and the receiver is a
// sprite/animation instance, the two are swapped (list position + render depths);
// otherwise the receiver is moved to the requested depth (ChangeDepth). Returns
// undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_swapDepths(AptValue* pContext, int nArgCount)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);

    if (nArgCount != 1 && pContext->isCIH())
        return gpUndefinedValue;

    AptValue* const pArg = gAptActionInterpreter.stackAt(0);
    AptCIH* pTarget = 0;
    AptCIH* pPrev;

    if (pArg->isCIH())
    {
        pTarget = static_cast<AptCIH*>(pArg);
    }
    else if (pArg->isString())
    {
        EAStringC strName;
        pArg->toString(&strName);
        pNode->GetDisplayListParent()->GetSpriteInstBase()->mDisplayList.AsState()->findInst(0, &strName, &pPrev, &pTarget);
    }
    else if (pArg->isInteger() || pArg->isFloat())
    {
        const int nDepth = pArg->toInteger() + 0x4000;
        if (nDepth == pNode->GetDepth())
            return gpUndefinedValue;
        pNode->GetDisplayListParent()->GetSpriteInstBase()->mDisplayList.AsState()->findInst(nDepth, 0, &pPrev, &pTarget);
    }

    if (pTarget && pTarget->getIsDefined() && pTarget != pNode)
    {
        AptDisplayListState* const pList = pNode->GetDisplayListParent()->GetDisplayListState();
        if (pList)
            pList->swapDepths(pTarget, pNode);
    }
    else if (pArg->isInteger() || pArg->isFloat())
    {
        AptCharacterSpriteInstBase* const pSprite = pNode->GetDisplayListParent()->GetSpriteInstBase();
        const int nDepth = pArg->toInteger() + 0x4000;
        pSprite->mDisplayList.AsState()->ChangeDepth(nDepth, pNode);
    }
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_getBytesTotal @0x82AED8E8 -- AS getBytesTotal(): the byte size of the
// movie loaded into this node. Only an imported-animation node (character type tag
// 9) carries a source .apt file; its name keys the host byte-size query. A node
// with no character instance, or a non-animation node, yields 0.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_getBytesTotal(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    EAStringC lFilePath;

    if (!pNode->GetCharacterInst())
        return AptFloat::Create(0.0f);

    if (pNode->isCIH() && pNode->IsAnimationInst())
        lFilePath += pNode->GetAnimationInst()->mAnimationFilePtr.pData->mFileName;

    float fBytesTotal = 0.0f;
    if (pNode->IsAnimationInst())
        fBytesTotal = static_cast<float>(gAptFuncs.pfnGetBytesTotal(
            lFilePath.GetBuffer(), static_cast<AptGetBytesEnum>(0)));
    return AptFloat::Create(fBytesTotal);
}

// ===========================================================================
// sMethod_createEmptyMovieClip @0x82B0BC38 -- AS createEmptyMovieClip(name, depth):
// place a fresh empty movie-clip child (the shared default movie-clip character
// template) at depth+0x4000 under `name`, flag it created-dynamically, and return
// it. Requires exactly 2 args and a placed receiver (its render item has a backing
// character); otherwise undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_createEmptyMovieClip(AptValue* pContext, int nArgCount)
{
    if (nArgCount != 2)
        return gpUndefinedValue;

    AptValue* const pNameArg  = gAptActionInterpreter.stackAt(0);
    AptValue* const pDepthArg = gAptActionInterpreter.stackAt(1);
    const int nDepth = pDepthArg->toInteger();

    EAStringC lName;
    pNameArg->toString(&lName);

    AptCIH* const pSourceCIH = static_cast<AptCIH*>(pContext);

    // The reference tests the character through the accessor (AptCIH.cpp:1554, signed compare at
    // 0x82B0BCB4) and returns undefined when the receiver has none.
    const AptCharacter* const pMCCharacter = pSourceCIH->GetCharacterInst()->GetCharacterConst();
    if (!pMCCharacter)
        return gpUndefinedValue;

    // Lazily build the shared default movie-clip character template.
    if (!AptCharacterHelper::spDefaultMovieCharacter)
        AptCharacterHelper::CreateMovieCharacterInst();

    AptCIH* const pNewInst = pSourceCIH->InsertChild(
        0, AptCharacterHelper::spDefaultMovieCharacter,
        nDepth + 0x4000, &lName, 0);

    // The reference flags the new clip created-dynamically (AptCIH.cpp:1567). ARTIST tests only the
    // type (0x82B0BD08..0x82B0BD38, no null test of the result) and returns the node.
    if (pNewInst->isCIH())
        pNewInst->GetSpriteInstBase()->SetCreatedDynamic(true);

    return pNewInst;
}

// ===========================================================================
// sMethod_attachMovie @0x82B0D440 -- AS attachMovie(libraryName, newName, depth
// [, initObject]): resolve the library symbol to a character, place it as a child
// at depth+0x4000 under newName (with the optional 4th-arg init object), tick the
// newly-created instances so they are live this frame, and return the inserted
// child. Undefined when the library symbol is unknown.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_attachMovie(AptValue* pContext, int nArgCount)
{
    // Statement order of the reference (AptCIH.cpp:787).
    AptValue* const pLibName = gAptActionInterpreter.stackAt(0);
    AptValue* const pNewName = gAptActionInterpreter.stackAt(1);
    AptValue* const pDepth   = gAptActionInterpreter.stackAt(2);
    AptValue* const pInitObj = (nArgCount >= 4) ? gAptActionInterpreter.stackAt(3) : 0;

    EAStringC lLibName;
    pLibName->toString(&lLibName);

    AptCharacter* pCharacter = 0;
    AptCIH* pCurCIH = static_cast<AptCIH*>(pContext);
    // A node created dynamically resolves library symbols against its display-list parent (reference :801).
    if (pCurCIH->GetSpriteInstBase()->GetCreatedDynamic() == true)
        pCurCIH = pCurCIH->GetDisplayListParent();
    pCharacter = findCharacterInLibrary(pCurCIH, &lLibName, 1);

    if (pCharacter)
    {
        EAStringC lNewName;
        pNewName->toString(&lNewName);
        AptCIH* const pParentCIH = static_cast<AptCIH*>(pContext);

        AptCIH* const pInserted = pParentCIH->InsertChild(static_cast<AptCIH*>(pContext), pCharacter,
                                                          pDepth->toInteger() + 0x4000, &lNewName, pInitObj);
        GetTargetSim()->GetAnimationTarget()->TickNewInsts();   // ARTIST 0x82B0D528..0x82B0D530: the target is `this`

        if (pInserted)
            return pInserted;
    }

    return gpUndefinedValue;
}

// AptCIH::SetProceduralProperty @0x82AE73C0 (HOMED in AptCIHBehaviour.cpp) is called
// directly on the member (shim retired); the X360 4th arg bASChanged is r6 (the float fValue skips
// the r5 GPR slot), NOT visible in the pseudocode -- createTextField passes 0.

// ===========================================================================
// sMethod_createTextField @0x82B0BA40 -- AS createTextField(name, depth, x, y,
// width, height): place a fresh empty dynamic-text field (the shared default
// dynamic-text character) at depth+0x4000 under `name`. When the inserted node is a
// dynamic-text instance (type tag 2), seed its render item: mark it
// created-dynamically (mFlags bit 27) + visible, set the editable state bits
// (mStateFlags |= 6), position it at (x, y) with the authored +2px inset via the
// procedural _x/_y, and size its bounds rect to (width, height). Requires exactly 6
// args; always returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_createTextField(AptValue* pContext, int nArgCount)
{
    if (nArgCount != 6)
        return gpUndefinedValue;

    AptValue* const pName   = gAptActionInterpreter.stackAt(0);
    AptValue* const pDepth  = gAptActionInterpreter.stackAt(1);
    AptValue* const pX      = gAptActionInterpreter.stackAt(2);
    AptValue* const pY      = gAptActionInterpreter.stackAt(3);
    AptValue* const pWidth  = gAptActionInterpreter.stackAt(4);
    AptValue* const pHeight = gAptActionInterpreter.stackAt(5);

    const int   nDepth  = pDepth->toInteger();
    const float fX      = pX->toFloat();
    const float fY      = pY->toFloat();
    const float fWidth  = pWidth->toFloat();
    const float fHeight = pHeight->toFloat();

    EAStringC lName;
    pName->toString(&lName);

    // Lazily build the shared default dynamic-text character template.
    if (!AptCharacterHelper::spDefaultTextCharacter)
        AptCharacterHelper::CreateTextCharacterInst();

    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    AptCIH* const pInserted = pNode->InsertChild(
        0, AptCharacterHelper::spDefaultTextCharacter,
        nDepth + 0x4000, &lName, 0);

    if (pInserted->IsDynamicTextInst())
    {
        // ARTIST 0x82B0BB60..0x82B0BC10 re-fetches the writable render item through
        // AptCharacterInst::GetRenderItemWritable (0x82ADF458) for every accessor, so each
        // statement goes through the character instance's own member.
        AptCharacterTextInst* const pTextInst = static_cast<AptCharacterTextInst*>(pInserted->GetCharacterInst());
        pTextInst->SetCreatedDynamic(true);
        pTextInst->SetIsVisible(true);
        pTextInst->SetStateFlags(6u);   // editable + needs-layout state bits (0x82B0BBB0: ori r10,r10,6)

        // Position at (x, y) with the authored +2px inset (0x82001D9C = 2.0f), then size the bounds rect.
        pInserted->SetProceduralProperty(0, fX + 2.0f, false);   // _x (0x82B0BBB8: r4=0, r6=bASChanged=0)
        pInserted->SetProceduralProperty(1, fY + 2.0f, false);   // _y (0x82B0BBCC: r4=1, r6=0)
        pTextInst->GetBoundsWritable()->fRight  = pTextInst->GetBoundsWritable()->fLeft + fWidth;
        pTextInst->GetBoundsWritable()->fBottom = pTextInst->GetBoundsWritable()->fTop + fHeight;
    }

    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_loadMovie @0x82B06D10 -- AS loadMovie(url): load an external movie into
// this clip. The url must be empty or end in ".swf" (case-insensitive); the ".swf"
// suffix is stripped to form the load name, the node's AS path is resolved as the
// load target, and the linker is asked to load it. Always returns undefined.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_loadMovie(AptValue* pContext, int /*nArgCount*/)
{
    AptValue* const pUrl = gAptActionInterpreter.stackAt(0);
    EAStringC lUrl;
    pUrl->toString(&lUrl);

    // An empty url or a ".swf" file, tested from its last character (0x82B06D60..0x82B06DB4).
    const int nLen = lUrl.GetLength();
    if (nLen == 0
        || ((lUrl.GetBuffer()[nLen - 1] == 'f' || lUrl.GetBuffer()[nLen - 1] == 'F')
            && (lUrl.GetBuffer()[nLen - 2] == 'w' || lUrl.GetBuffer()[nLen - 2] == 'W')
            && (lUrl.GetBuffer()[nLen - 3] == 's' || lUrl.GetBuffer()[nLen - 3] == 'S')
            && lUrl.GetBuffer()[nLen - 4] == '.'))
    {
        EAStringC lFileName;
        lFileName = lUrl;
        if (nLen >= 4)
            lFileName.Delete(nLen - 4, 4);
        gAptActionInterpreter.getName(pContext, &lUrl);
        GetTargetSim()->mpLinker->Load(&lFileName, lUrl);
    }
    return gpUndefinedValue;
}

// ===========================================================================
// sMethod_getNewTextFormat @0x82AFB9F8 -- AS getNewTextFormat(): return a fresh
// TextFormat copy-constructed from this text field's current format, with the live
// colour/font/align/size overlaid. Takes no args (undefined otherwise).
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_getNewTextFormat(AptValue* pContext, int nArgCount)
{
    if (nArgCount > 0)
        return gpUndefinedValue;

    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    if (!static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextFormatConst())
        static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->SetTextFormat(reinterpret_cast<AptValue*>(
            new TextFormat(gpUndefinedValue, -1.0f, -1, -1, -1, -1, 0, 0, gpUndefinedValue, -1, -1, -1, -1)));

    AptTextFormat* const pResult = new AptTextFormat(
        reinterpret_cast<const TextFormat*>(static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextFormatConst()));

    if (pResult->mFormat.mnColor == -1)
        pResult->mFormat.mnColor = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextColor();

    // The authored font of the field's character, from its movie's character table; "" at 0x82143A0E.
    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(pNode->GetCharacterInst()->GetCharacterConst()->mpFixupLink);
    const char* pFontName;
    if (static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex < pAnim->mnCharacterCount
        && static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex != -1
        && pAnim->mpCharacterTable[static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex]->mnType == 3)
        pFontName = static_cast<const AptCharacterFont*>(pAnim->mpCharacterTable[static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex])->mpName;
    else
        pFontName = "";
    pResult->mFormat.mFontName = EAStringC(pFontName);

    pResult->mFormat.mnAlign = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetAlignment();
    pResult->mFormat.mfSize = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetFontSize();
    return pResult;
}

// ===========================================================================
// sMethod_getTextFormat @0x82AFBBC0 -- AS getTextFormat(): like getNewTextFormat but
// the result starts as a base-constructed empty TextFormat, copies the field's format
// in, and force-marks bold/italic/underline as "defined". Accepts up to 2 args.
// ===========================================================================
AptValue* AptCIHNativeFunctionHelper::sMethod_getTextFormat(AptValue* pContext, int nArgCount)
{
    if (nArgCount > 2)
        return gpUndefinedValue;

    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    // The align argument is the boolean true (0x8324E418), the text "true" selects left.
    AptTextFormat* const pResult = new AptTextFormat(
        gpUndefinedValue, 0.0f, -1, 0, 0, 0, 0, 0, AptBoolean::Create(true), 0, 0, 0, 0);

    if (!static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextFormatConst())
        static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->SetTextFormat(reinterpret_cast<AptValue*>(
            new TextFormat(gpUndefinedValue, -1.0f, -1, -1, -1, -1, 0, 0, gpUndefinedValue, -1, -1, -1, -1)));

    TextFormat* const pFormat = &pResult->mFormat;
    pFormat->copyTextFormatObj(reinterpret_cast<const TextFormat*>(static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextFormatConst()));

    if ((static_cast<uint32_t>(pFormat->mnStyleFlags) & TextFormat::KU_ITALIC_DEFINED) != TextFormat::KU_ITALIC_DEFINED)
        pFormat->mnStyleFlags |= TextFormat::KU_ITALIC_DEFINED;
    if ((static_cast<uint32_t>(pFormat->mnStyleFlags) & TextFormat::KU_UNDERLINE_DEFINED) != TextFormat::KU_UNDERLINE_DEFINED)
        pFormat->mnStyleFlags |= TextFormat::KU_UNDERLINE_DEFINED;
    if ((static_cast<uint32_t>(pFormat->mnStyleFlags) & TextFormat::KU_BOLD_DEFINED) != TextFormat::KU_BOLD_DEFINED)
        pFormat->mnStyleFlags |= TextFormat::KU_BOLD_DEFINED;

    if (pFormat->mnColor == -1)
        pFormat->mnColor = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetTextColor() & 0xFFFFFF;

    // The authored font of the field's character, from its movie's character table; "" at 0x82143A0F.
    AptCharacterAnimation* const pAnim = AptGetMovieCharacterAnimation(pNode->GetCharacterInst()->GetCharacterConst()->mpFixupLink);
    const char* pFontName;
    if (static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex < pAnim->mnCharacterCount
        && static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex != -1
        && pAnim->mpCharacterTable[static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex]->mnType == 3)
        pFontName = static_cast<const AptCharacterFont*>(pAnim->mpCharacterTable[static_cast<const AptCharacterDynamicText*>(pNode->GetCharacterInst()->GetCharacterConst())->mnDefaultGlyphIndex])->mpName;
    else
        pFontName = "";
    pFormat->mFontName = EAStringC(pFontName);

    pFormat->mnAlign = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetAlignment();
    pFormat->mfSize = static_cast<AptCharacterTextInst*>(pNode->GetCharacterInst())->GetFontSize();
    return pResult;
}

// sMethod_prevFrame @0x82B0D5B8 -- step the clip one frame back and stop it.
AptValue* AptCIHNativeFunctionHelper::sMethod_prevFrame(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    pNode->jumpToFrame(pNode->GetSpriteInstBase()->mnGotoFrame - 1);
    pNode->SetIsPlaying(false);
    return gpUndefinedValue;
}

// sMethod_getBytesLoaded @0x82AED9F8 -- the host's size of the clip's animation file, 0 for any other clip. ARTIST passes
// the same selector as getBytesTotal (0x82AEDA94) and does not test the character instance.
AptValue* AptCIHNativeFunctionHelper::sMethod_getBytesLoaded(AptValue* pContext, int /*nArgCount*/)
{
    AptCIH* const pNode = static_cast<AptCIH*>(pContext);
    EAStringC lFilePath;

    if (pNode->isCIH() && pNode->IsAnimationInst())
        lFilePath += pNode->GetAnimationInst()->mAnimationFilePtr.pData->mFileName;

    float fBytesLoaded = 0.0f;
    if (pNode->IsAnimationInst())
        fBytesLoaded = static_cast<float>(gAptFuncs.pfnGetBytesTotal(lFilePath.GetBuffer(), static_cast<AptGetBytesEnum>(0)));
    return AptFloat::Create(fBytesLoaded);
}

// sMethod_unloadMovie @0x82B06E58 -- load the file name at 0x82143A15 (empty) into the clip.
AptValue* AptCIHNativeFunctionHelper::sMethod_unloadMovie(AptValue* pContext, int /*nArgCount*/)
{
    EAStringC lTargetName;
    AptActionInterpreter::getName(pContext, &lTargetName);
    {
        EAStringC lFileName("");
        GetTargetSim()->mpLinker->Load(&lFileName, lTargetName);
    }
    return gpUndefinedValue;
}
