// ===========================================================================
// EATech Apt -- small standalone ActionScript opcodes: the "push a special value"
// ops (this / _global / the timer), the register store, and the function return.
//   DECOMPILED from the X360 ARTIST:
//     PushThis           @0x82AF4018  (0x56)  -- push the string "this"
//     PushGlobal         @0x82AF40A0  (0x58)  -- push the string "_global"
//     PushThisVariable   @0x82B05550  (0x70)  -- push the resolved `this` value
//     PushGlobalVariable @0x82ADE798  (0x71)  -- push the _global object
//     GetTimer           @0x82AE9CA0  (0x34)  -- push AptInteger(elapsed ms)
//     StoreRegister      @0x82ADE468  (0x87)  -- store the stack top into a register
//     Return             @0x82AD9208  (0x3E)  -- end the run (set ctx.mbStop)
//
// PushThis/PushGlobal build an AptString holding the pooled key ("this"/"_global")
// -- the NAME, to be resolved by a following GetVariable. PushThisVariable resolves
// `this` directly through getVariable (run scope mpCIH + target slot). The standard
// SWF opcodes match exactly (GetTime 0x34, Return 0x3E, StoreRegister 0x87); the
// 0x56/0x58/0x70/0x71 are EA's extended set.
//
// String-pool constants + the frame clock:
//   StringPool::saConstant[StringPool::KU_NAME_THIS] (unk_8324E6C0 "this"), StringPool::saConstant[StringPool::KU_NAME_GLOBAL] (unk_8324E59C "_global") are
//   defined with their literal contents in AptGlobals.cpp. GetTimer reads
//   dword_8324D820 -- the SAME counter AptUpdate advances per banked frame
//   (`++dword_8324D820` @0x82B0DB68), whose one canonical PC symbol is
//   gAptInputRecorderTag. The AptString::Create seed (unk_820046A7) is the
//   empty-string const -- irrelevant here (the string is overwritten).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include "SDKs/EATech/include/Apt/AptTarget.h"            // gpAptTarget (the drag-state view)
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"   // the director drag block
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"       // AptString::Create / GetInternalString
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h" // the tag-33 boxed-string form (StartDragMovie name)
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"    // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptString/EAString.h"     // EAStringC::operator=
#include "SDKs/EATech/include/Apt/AptObject.h"              // AptValueWithHash (gpAptGlobalFallback upcast)
#include "SDKs/EATech/include/Apt/AptGlobal.h"              // gpAptGlobalFallback
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"  // AptScriptFunctionBase::SetRegisterValue
#include "SDKs/EATech/include/Apt/AptCIH.h"                 // AptCIH : AptValueGC (mpCIH -> AptValue* upcast)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"            // GetCharacterInst / GetTypeTag
#include "SDKs/EATech/include/Apt/AptStd/AptMatrix.h"             // AptMatrix::tx/ty (the drag grab offset)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"  // mnClipActionFlags / mDisplayList
#include "SDKs/EATech/include/Apt/AptDisplayList.h"              // removeClonedObject
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"  // gpValuesToRelease

#include "types.hpp"

// The pooled "this"/"_global" keys -- defined with their literal contents in
// AptGlobals.cpp.

// The counter GetTimer reads (console dword_8324D820) IS the per-banked-frame tick
// AptUpdate advances -- one dword, one PC symbol: gAptInputRecorderTag
// (AptGlobals.cpp). The old gAptTimerMs duplicate never advanced, so GetTimer
// pushed a frozen 0.
extern uint32_t gAptInputRecorderTag;   // dword_8324D820

// ---------------------------------------------------------------------------
// PushThis @0x82AF4018 (0x56) -- push the string "this".
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushThis(AptActionInterpreter* pInterp,
                                                      LocalContextT* /*pContext*/)
{
    AptString* pStr = AptString::Create("");          // console seed @0x820046A7 ("" -- overwritten below)
    *pStr->GetInternalString() = StringPool::saConstant[StringPool::KU_NAME_THIS];
    pInterp->stackPush(pStr);
}

// ---------------------------------------------------------------------------
// PushGlobal @0x82AF40A0 (0x58) -- push the string "_global".
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushGlobal(AptActionInterpreter* pInterp,
                                                        LocalContextT* /*pContext*/)
{
    AptString* pStr = AptString::Create("");          // console seed @0x820046A7 ("" -- overwritten below)
    *pStr->GetInternalString() = StringPool::saConstant[StringPool::KU_NAME_GLOBAL];
    pInterp->stackPush(pStr);
}

// ---------------------------------------------------------------------------
// PushThisVariable @0x82B05550 (0x70) -- resolve `this` and push it.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushThisVariable(AptActionInterpreter* pInterp,
                                                              LocalContextT* pContext)
{
    AptValue* pResult = pInterp->getVariable(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                             &StringPool::saConstant[StringPool::KU_NAME_THIS], 1, 1, 0);
    pInterp->stackPush(pResult);
}

// ---------------------------------------------------------------------------
// PushGlobalVariable @0x82ADE798 (0x71) -- push the _global object directly.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushGlobalVariable(AptActionInterpreter* pInterp,
                                                                LocalContextT* /*pContext*/)
{
    pInterp->stackPush(gpAptGlobalFallback);
}

// ---------------------------------------------------------------------------
// GetTimer @0x82AE9CA0 (0x34) -- push the elapsed-milliseconds count.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionGetTimer(AptActionInterpreter* pInterp,
                                                      LocalContextT* /*pContext*/)
{
    AptInteger* pVal = AptInteger::Create(static_cast<int32_t>(gAptInputRecorderTag));   // dword_8324D820
    pInterp->stackPush(pVal);
}

// ---------------------------------------------------------------------------
// StoreRegister @0x82ADE468 (0x87) -- store the stack top into register N (an
// inline 4-byte-aligned register index; the value stays on the stack).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStoreRegister(AptActionInterpreter* pInterp,
                                                           LocalContextT* pContext)
{
    const int32_t* pRegIndex = reinterpret_cast<const int32_t*>(
        (reinterpret_cast<uintptr_t>(pContext->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));   // ARTIST: align to 4
    pContext->mpProgramCounter = reinterpret_cast<const unsigned char*>(pRegIndex + 1);
    AptScriptFunctionBase::SetRegisterValue(*pRegIndex, pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1]);
}

// ---------------------------------------------------------------------------
// Return @0x82AD9208 (0x3E) -- end the action run (the bounded sub-stream leaves
// the return value on the operand stack; runStream observes mbStop and unwinds).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionReturn(AptActionInterpreter* /*pInterp*/,
                                                    LocalContextT* pContext)
{
    pContext->mbStop = true;
}

// ===========================================================================
// Timeline / sprite-control opcodes (GotoFrame / NextFrame / Play / Stop /
// CloneSprite / RemoveSprite / SetTarget / SetTarget2 / TargetPath).
//   DECOMPILED from the X360 ARTIST:
//     GotoFrame    @0x82B0C480  (the inline-frame jump)
//     NextFrame    @0x82B0C3E0
//     Play         @0x82ADD690      Stop        @0x82ADD768
//     CloneSprite  @0x82B0DE08      RemoveSprite@0x82B08D28
//     SetTarget    @0x82B093C8      SetTarget2  @0x82B08A88
//     TargetPath   @0x82B09050
//
// These drive the scene node bound to the run (the run scope ctx.mpCIH and the
// "current target" slot ctx.mpPendingReleaseValue). The X360 reaches the play-head
// state through the node's character instance; when the type tag confirms a sprite/
// movie-clip the instance is an AptCharacterSpriteInstBase, so its play-head flags
// (mnClipActionFlags) / goto-frame (mnGotoFrame) / child display list (mDisplayList)
// are accessed by NAMED member here (the console reads them at +0x14/+0x10/+0x1C off
// the instance). The character-type tag check `(mTypeFlags & 0xFC000000) != 0x3C000000`
// is `GetTypeTag() != 15` (i.e. NOT a level instance).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// The clip's play-head "playing" bit (bIsPlaying, x64 mnClipActionFlags bit 25): set by Play,
// cleared by Stop / NextFrame / GotoFrame. (Console *(spriteBase + 0x14) & 0x40.)

// The level-instance character type tag (mTypeFlags >> 26 == 15): the timeline ops
// are no-ops on it. (Console: (mTypeFlags & 0xFC000000) == 0x3C000000.)
static const uint32_t KU_TYPETAG_LEVEL = 15u;

// The timeline ops gate on AptValue::isCIH(): a defined movie-clip handle
// (AptVFT_CharacterInstHandle) or a CIHNone.

// AptCIH::jumpToFrame (the play-head seek) and AptActionInterpreter::valueToObject
// @0x82B07FB8 are homed members (AptCIHNativeFunctionHelper.cpp /
// AptActionInterpreterInterpHelpers.cpp), called directly below.

// The shared "undefined" value (off_8324D814) -- defined in AptGlobals.cpp, built
// at AptInit.
extern AptValue* gpUndefinedValue;

// The path-context resolver (console sub_82B02F80, the same one CallFunction uses):
// parse pName into (*ppOutContext, *pOutLeaf) under (pScope, pTarget). Homed in
// AptActionInterpreterInterpHelpers.cpp; shared with the StackOps call opcodes.


// ---------------------------------------------------------------------------
// The drag-state record: StartDragMovie writes the active drag target + its
// constrain rect + grab offset into the director's mpDragMC..mGrabOffset member
// run (console gpAptTarget (off_8324E574) -> mpAnimationTarget -> +0x3C..0x54).
// Modelled as a small named struct view over those real members so the float-field
// stores stay faithful without raw offset arithmetic.
// ---------------------------------------------------------------------------
// The drag block lives ON the director (X360 StartDragMovie @0x82B03B00..:
// target @+0x3C, constrain L/T/R/B @+0x40..+0x4C, grab X/Y @+0x50/+0x54 --
// all off gpAptTarget->mpAnimationTarget). Declared as the natural x64 view
// over the director's mpDragMC..mGrabOffset member run (pointer + 6 floats,
// no console padding -- the old padded form baked the 32-bit offsets and
// broke over the widened director).
struct AptDragState
{
    AptValue* mpDragTarget;   // dir mpDragMC        [c:0x3C]
    float     mConstrainL;    // dir mConstrain[0]   [c:0x40] (default -9999)
    float     mConstrainT;    // dir mConstrain[1]   [c:0x44]
    float     mConstrainR;    // dir mConstrain[2]   [c:0x48]
    float     mConstrainB;    // dir mConstrain[3]   [c:0x4C]
    float     mGrabOffsetX;   // dir mGrabOffset[0]  [c:0x50] (default 0)
    float     mGrabOffsetY;   // dir mGrabOffset[1]  [c:0x54]
};

// AptApt_GetDragState inlined at its call site(s).

// The engine's current cursor coords (console dword_8324E534 / dword_8324E538 --
// the dwords AptAnimationTarget::GetXMousePos/GetYMousePos read; written by the
// host input layer each frame). Storage defined in AptGlobals.cpp; the console
// loads them as 64-bit then converts int->float.
extern int32_t gAptMouseX;   // dword_8324E534
extern int32_t gAptMouseY;   // dword_8324E538

// ---------------------------------------------------------------------------
// GotoFrame @0x82B0C480 -- jump the bound clip to the inline-encoded frame number.
// The target node is the "current target" (ctx.mpPendingReleaseValue) when it is a
// clip handle / CIHNone, else the run scope (ctx.mpCIH); a None-typed node is left
// alone. The frame number is a 4-byte (4-byte-aligned) inline operand. After the
// seek the clip's "playing" bit is cleared and -- once the operand stack has drained
// -- the deferred-release vector is flushed.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionGotoFrame(AptActionInterpreter* pInterp,
                                                       LocalContextT* pContext)
{
    // Align the PC up to 4, read the inline frame dword, advance the PC by 4.
    const int32_t* pFrame = reinterpret_cast<const int32_t*>(
        (reinterpret_cast<uintptr_t>(pContext->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));   // ARTIST: align to 4
    pContext->mpProgramCounter = reinterpret_cast<const unsigned char*>(pFrame + 1);

    // Pick the target node: the current-target slot when it is a clip / CIHNone,
    // otherwise the run scope.
    AptCIH* pNode = 0;
    if (pContext->mpPendingReleaseValue && pContext->mpPendingReleaseValue->isCIH())
        pNode = static_cast<AptCIH*>(pContext->mpPendingReleaseValue);
    else if (pContext->mpCIH->isCIH())
        pNode = pContext->mpCIH;

    if (pNode && pNode->getVtblIndex() != AptVFT_None)
    {
        pNode->jumpToFrame(*pFrame);          // real member (play-head seek)
        // clear the "playing" bit on the node's sprite instance.
        static_cast<AptCharacterSpriteInstBase*>(pNode->GetCharacterInst())->mbIsPlaying = 0;
    }

    // Flush the AptGC deferred-release vector once the operand stack has drained: ARTIST
    // 0x82B0C558 tests the vector's count before mnTop, as the ControlOps handlers do.
    if (gpValuesToRelease->GetNumValues() != 0 && pInterp->mOperandStack.mnTop == 0)
        gpValuesToRelease->ReleaseValues();
}

// ---------------------------------------------------------------------------
// NextFrame @0x82B0C3E0 -- advance the run scope's play-head one frame
// (jumpToFrame(mnGotoFrame + 1)) and clear the clip's "playing" bit.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionNextFrame(AptActionInterpreter* /*pInterp*/,
                                                       LocalContextT* pContext)
{
    AptCIH* const pNode = pContext->mpCIH;
    AptCharacterSpriteInstBase* const pSprite =
        static_cast<AptCharacterSpriteInstBase*>(pNode->GetCharacterInst());

    pNode->jumpToFrame(pSprite->mnGotoFrame + 1);          // real member (play-head seek)
    pNode->SetIsPlaying(false);
}

// ---------------------------------------------------------------------------
// PrevFrame (0x05; PS3 @0x8293BC) -- step the run scope's play-head back one frame
// (jumpToFrame(mnGotoFrame - 1)) and clear the clip's "playing" bit. NextFrame's
// exact mirror.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPrevFrame(AptActionInterpreter* /*pInterp*/,
                                                       LocalContextT* pContext)
{
    AptCIH* const pNode = pContext->mpCIH;
    AptCharacterSpriteInstBase* const pSprite =
        static_cast<AptCharacterSpriteInstBase*>(pNode->GetCharacterInst());

    pNode->jumpToFrame(pSprite->mnGotoFrame - 1);          // real member (play-head seek)
    pNode->SetIsPlaying(false);
}

// ---------------------------------------------------------------------------
// Play @0x82ADD690 -- start the play-head of a (non-level) clip. When the run scope
// is a defined node whose instance is not a level instance: prefer the "current
// target" slot (ctx.mpPendingReleaseValue) when it is a clip / CIHNone -- set its
// "playing" bit + dirty it; otherwise act on the run scope itself.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPlay(AptActionInterpreter* /*pInterp*/,
                                                  LocalContextT* pContext)
{
    // The reference body (AptActionInterpreter.cpp:3876): the run scope must be a defined, non-level node; the current
    // target (when a clip) is played in preference to the scope, through SetIsPlaying.
    AptCIH* pCurrentContext = pContext->mpCIH;
    if (pCurrentContext->getIsDefined() && !pCurrentContext->IsLevelInst())
    {
        if (pContext->mpPendingReleaseValue && pContext->mpPendingReleaseValue->isCIH())
        {
            static_cast<AptCIH*>(pContext->mpPendingReleaseValue)->SetIsPlaying(true);
        }
        else if (pContext->mpCIH->isCIH())
        {
            pCurrentContext->SetIsPlaying(true);
        }
    }
}

// ---------------------------------------------------------------------------
// Stop @0x82ADD768 -- clear the run scope clip's "playing" bit (a defined,
// non-level node). The console reads the type tag before the null check; preserved.
// One condition chain with the character-instance accessor's value tested last
// (ARTIST's signed `cmpwi r11,0` at 0x82ADD790: the accessor's value, not a local).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStop(AptActionInterpreter* /*pInterp*/,
                                                  LocalContextT* pContext)
{
    AptCIH* const pCurrentContext = pContext->mpCIH;
    if (pCurrentContext->getIsDefined() && !pCurrentContext->IsLevelInst() &&
        pCurrentContext->GetCharacterInst() != NULL)
    {
        pCurrentContext->SetIsPlaying(false);
    }
}

// ---------------------------------------------------------------------------
// CloneSprite @0x82B0DE08 -- AS duplicateMovieClip opcode: clone the run scope's
// node under a new name + depth from the top three operands (top-3 = parent value,
// top-2 = name value, top-1 = depth), forwarding to the interpreter's clone core,
// then pop the three operands.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionCloneSprite(AptActionInterpreter* pInterp,
                                                         LocalContextT* pContext)
{
    // The reference body (AptActionInterpreter.cpp:4998) reads the three operands in stack order (depth, target, source),
    // converts the depth, clones, then pops with stackPop(3) (ARTIST 0x82B0DE74 calls stackPop, not the safe form).
    AptValue* pDepth  = pInterp->stackAt(0);
    AptValue* pTarget = pInterp->stackAt(1);
    AptValue* pSource = pInterp->stackAt(2);
    int nDepthInt = pDepth->toInteger();

    // AptActionInterpreter::_doCloneSprite (the AS duplicateMovieClip core; homed in
    // AptActionInterpreterInterpHelpers.cpp). Canonical signature (interpreter, AptCIH*
    // scope, AptValue* target, parent, name, depth, initObject=null).
    pInterp->_doCloneSprite(pContext->mpCIH, pContext->mpPendingReleaseValue,
                            pSource, pTarget, nDepthInt, 0);

    pInterp->stackPop(3);
}

// ---------------------------------------------------------------------------
// RemoveSprite @0x82B08D28 -- AS removeMovieClip opcode: when the top operand is a
// defined value, resolve it to its backing object and -- when that is a clip handle
// / CIHNone -- drop the cloned node from its display-list parent's child list. The
// top operand is then popped.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionRemoveSprite(AptActionInterpreter* pInterp,
                                                          LocalContextT* pContext)
{
    AptValue* const pTop = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];
    if (pTop->getIsDefined())
    {
        AptValue* pResolved;   // uninitialised, as in the reference (ARTIST has no store before the call)
        pInterp->valueToObject(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                           pTop, &pResolved);   // homed member (InterpHelpers.cpp)
        if (pResolved && pResolved->isCIH())
        {
            // The cloned node lives in its display-list parent's child display list
            // (the parent sprite instance's embedded AptDisplayList, console +0x1C);
            // remove the node at this clone's depth from it.
            AptCIH* const pCIH = static_cast<AptCIH*>(pResolved);
            AptCharacterSpriteInstBase* const pParentSprite =
                static_cast<AptCharacterSpriteInstBase*>(pCIH->GetDisplayListParent()->GetCharacterInst());
            pParentSprite->mDisplayList.removeClonedObject(pCIH);
        }
    }
    pInterp->stackPop();
}

// (The AptApt_GetDragTargetTranslate shim is retired: the console's translate chain
// CIH+0x20 (char inst) -> +4 (render item) -> +8 (position matrix), with the
// null-matrix fallback to the identity translate (flt_8324E2B0 == gAptIdentityMatrix),
// IS the homed AptCIH::GetPositionMatrixConst @0x82ADC2F0 -- called directly below.)

// ---------------------------------------------------------------------------
// StartDragMovie @0x82B03A20 -- AS startDrag opcode: begin dragging a movie clip.
// The top operand names the drag target (a clip handle directly, or a string path
// resolved through the path context + getVariable). The drag-state singleton records
// the target, resets its constrain rect (to the -9999 "unbounded" sentinel) and grab
// offset, then -- unless the "lockcenter" operand (top-2, an integer when present) is
// set -- computes the cursor->clip grab offset from the clip's matrix translate and
// the current mouse position. When the "constrain" operand (top-3) is an integer the
// constrain rect is filled from the four bound operands (top-4..top-7). Finally the
// consumed operands are popped (3 by default, 7 with the constrain rect).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStartDragMovie(AptActionInterpreter* pInterp,
                                                            LocalContextT* pContext)
{
    AptValue* pTarget = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];   // console Variable (top)

    // A string-typed name (raw type 1 / boxed 33) is resolved through the path context.
    if (pTarget->isString())
    {
        EAStringC leafName;                                          // console v23 scratch
        AptValue* pResolvedContext = 0;                        // console HIDWORD(v24)

        // Boxed strings (type != 1) expose their AptString behind AptStringObject::mpValue.
        const EAStringC* pName = (pTarget->getVtblIndex() == AptVFT_StringValue)
            ? reinterpret_cast<AptString*>(pTarget)->GetInternalString()
            : static_cast<AptString*>(static_cast<AptStringObject*>(pTarget)->GetBoxedString())
                  ->GetInternalString();   // tag-33 box (console *(Variable+32) then +8)

        AptActionInterpreter::getContext(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                       pName, &pResolvedContext, leafName);   // sub_82B02F80 (homed, InterpHelpers.cpp)
        pTarget = pInterp->getVariable(pResolvedContext, pContext->mpPendingReleaseValue,
                                       &leafName, 1, 1, 0);
    }

    int nPopCount = 3;                                  // console v8 = 3 (becomes 7 with bounds)
    pTarget->AddRef();                                  // console (**Variable)(Variable)

    AptDragState* const pDrag = reinterpret_cast<AptDragState*>(&gpAptTarget->mpAnimationTarget->mpDragMC);  // host drag-state view off the director
    pDrag->mpDragTarget = pTarget;
    pDrag->mGrabOffsetX = 0.0f;
    pDrag->mGrabOffsetY = 0.0f;
    pDrag->mConstrainL  = -9999.0f;
    pDrag->mConstrainT  = -9999.0f;
    pDrag->mConstrainR  = -9999.0f;
    pDrag->mConstrainB  = -9999.0f;

    // "lockcenter" (top-2): when it is NOT an integer, drag relative to the grab point
    // -- the cursor->clip offset is (mouse - clip-translate).
    if (!pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 2]->isInteger())
    {
        // The drag target's clip translate (console @0x82B03A20: value+0x20 char
        // inst -> +4 render item -> +8 position matrix, null -> &flt_8324E2B0
        // identity) == the homed AptCIH::GetPositionMatrixConst chain (the identity
        // fallback lives inside AptRenderItem::GetPositionMatrixConst).
        const AptMatrix* pMatrix = static_cast<AptCIH*>(pTarget)->GetPositionMatrixConst();

        pDrag->mGrabOffsetX = static_cast<float>(gAptMouseX) - pMatrix->tx;   // console dword_8324E534 - matrix[+0x10]
        pDrag->mGrabOffsetY = static_cast<float>(gAptMouseY) - pMatrix->ty;   // console dword_8324E538 - matrix[+0x14]
    }

    // "constrain" (top-3): an integer enables the constrain rect, read from the four
    // bound operands (top-4 = left .. top-7 = bottom, per the console's slot order).
    if (pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 3]->isInteger())
    {
        nPopCount = 7;
        pDrag->mConstrainB = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 4]->toFloat();
        pDrag->mConstrainR = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 5]->toFloat();
        pDrag->mConstrainT = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 6]->toFloat();
        pDrag->mConstrainL = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 7]->toFloat();
    }

    pInterp->stackSafePop(nPopCount);   // console Burnout_X360_Artist_01e3_0(this, v8)
}

// ---------------------------------------------------------------------------
// StopDragMovie (0x28; PS3 @0x7E9FA8) -- end the current drag: Release the held
// drag target (the console's target->[+0x18]->[+0x3C] slot, the same slot
// StartDragMovie's AptDragState::mpDragTarget encapsulates) and reset it to the
// `undefined` singleton.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStopDragMovie(AptActionInterpreter* /*pInterp*/,
                                                           LocalContextT* /*pContext*/)
{
    AptDragState* const pDrag = reinterpret_cast<AptDragState*>(&gpAptTarget->mpAnimationTarget->mpDragMC);  // host drag-state view off the director
    if (pDrag->mpDragTarget)
        pDrag->mpDragTarget->Release();
    pDrag->mpDragTarget = gpUndefinedValue;
}

// ---------------------------------------------------------------------------
// SetTarget @0x82B093C8 -- AS SetTarget opcode: redirect the run's "current target"
// to the inline-encoded path. An empty path clears the target (releasing the prior
// one). A path beginning with '/' or '.' is walked relative to the run scope ('..'
// climbs the display-list parent chain); any other path is resolved through getObject
// (after trimming a trailing '/'). The resolved node is AddRef'd into the target slot.
// ---------------------------------------------------------------------------
namespace
{
    // The inline operand of SetTarget: one pointer to the path string (reference _AptActions.h:191 `char *szTarget`;
    // ARTIST reloads it from the operand at every test, 0x82B093F4 / 0x82B09434).
    struct AptAction_SetTarget
    {
        const char* szTarget;
    };
}

void AptActionInterpreter::_FunctionAptActionSetTarget(AptActionInterpreter* pInterp,
                                                       LocalContextT* pContext)
{
    // The reference body (AptActionInterpreter.cpp:8534): align the PC up to 4 with _TONEXTALIGNED (:108,
    // `(pc + (EA_PLATFORM_PTR_SIZE-1)) & ~(EA_PLATFORM_PTR_SIZE-1)` on a uintptr_t, ARTIST 0x82B093E0 addi 3 /
    // 0x82B093E8 rlwinm clear-low-2), read the operand through pData, advance past it. The casts are the reference's
    // pointer-to-integer-and-back alignment of an instruction stream (bytecode operands are not typed storage).
    pContext->mpProgramCounter = reinterpret_cast<const unsigned char*>(
        (reinterpret_cast<uintptr_t>(pContext->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    // The operand struct overlays the aligned bytecode (reference :8538 `(AptAction_SetTarget *)pInstruction`, ARTIST
    // 0x82B093F4 `lwz r4,0(r31)` reads its pointer).
    const AptAction_SetTarget* pData = reinterpret_cast<const AptAction_SetTarget*>(pContext->mpProgramCounter);
    pContext->mpProgramCounter += sizeof(AptAction_SetTarget);

    if (pData->szTarget[0] == 0)
    {
        // empty path -> drop the current target.
        if (pContext->mpPendingReleaseValue)
            pContext->mpPendingReleaseValue->Release();
        pContext->mpPendingReleaseValue = 0;
    }
    else
    {
        EAStringC strTarget(pData->szTarget);   // console EAStringC::InitFromBuffer scratch (RAII Decrease)
        AptValue* pTarget;
        if (pData->szTarget[0] == '/' || pData->szTarget[0] == '.')
        {
            // relative walk: each leading ".." climbs to the display-list parent.
            const char* p = pData->szTarget;
            AptCIH* t = pContext->mpCIH;
            while (p[0] == '.' && p[1] == '.' && t->GetDisplayListParent())
            {
                t = t->GetDisplayListParent();
                p += 2;
            }
            pTarget = t;
        }
        else
        {
            strTarget.TrimRight("/");   // names can have a trailing '/'
            pTarget = pInterp->getObject(pContext->mpCIH, 0, &strTarget);
        }

        pContext->mpPendingReleaseEnd = 0;
        pContext->mpPendingReleaseValue = pTarget;
        pTarget->AddRef();   // console (**pTarget)(pTarget) -> vtbl[0] AddRef
    }
}

// ---------------------------------------------------------------------------
// SetTarget2 @0x82B08A88 -- the dynamic SetTarget: the path comes off the operand
// stack (the top value, coerced to a string) rather than inline. An empty path
// clears the target; otherwise getObject resolves it under the run scope + current
// target. The operand is then popped.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionSetTarget2(AptActionInterpreter* pInterp,
                                                        LocalContextT* pContext)
{
    AptValue* const pTop = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];
    EAStringC scratch;
    const EAStringC* const pPath = AptValue::Get_ToString(pTop, &scratch);

    // The reference tests the empty path first (AptActionInterpreter.cpp:4851 `if (0 == psBuf->Size())`) and the resolved
    // target arm also clears pRemoveWithAt (ARTIST 0x82B08B1C stw 0xc(r31)); that arm is laid out last (0x82B08B08).
    if (0 == pPath->GetInternalSize())   // console: *(strData + 2) (m_uSize) == 0 -> empty path
    {
        // empty path -> drop the current target.
        if (pContext->mpPendingReleaseValue)
            pContext->mpPendingReleaseValue->Release();
        pContext->mpPendingReleaseValue = 0;
    }
    else
    {
        AptValue* const pTarget =
            pInterp->getObject(pContext->mpCIH, pContext->mpPendingReleaseValue, pPath);
        pContext->mpPendingReleaseEnd = 0;
        pContext->mpPendingReleaseValue = pTarget;
        pTarget->AddRef();   // console (**pTarget)(pTarget) -> vtbl[0] AddRef
    }

    pInterp->stackPop();
}

// ---------------------------------------------------------------------------
// TargetPath @0x82B09050 -- AS targetPath(obj): resolve the top operand to its
// backing object and push that object's slash/dot path name as a string. A clip-
// handle / CIHNone object yields its getName path; any other object yields the
// special "/" path (the console seeds the scratch from the single-char constant at
// 0x82143A2F). A non-object operand pushes `undefined`. The operand is popped.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionTargetPath(AptActionInterpreter* pInterp,
                                                        LocalContextT* pContext)
{
    // The reference body (AptActionInterpreter.cpp:6186) declares the path buffer first, then reads the operand and
    // resolves it into an uninitialised pointer; getName is a static (value, out) call.
    EAStringC sBuf;
    AptValue* const pTop = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];

    AptValue* pResolved;
    pInterp->valueToObject(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                       pTop, &pResolved);   // homed member (InterpHelpers.cpp)

    if (pResolved)
    {
        if (pResolved->isCIH())
        {
            pInterp->getName(pResolved, &sBuf);   // the slash/dot path of the node
        }
        else
        {
            sBuf = "";   // console InitFromBuffer(0x82143A2F, a NUL byte in the string pool) -> sBuf, as the reference's `sBuf = ""`
        }

        AptString* pStr = AptString::Create();    // reference form; console seed @0x820046A7 ("" -- overwritten below)
        *pStr->GetInternalString() = sBuf;
        pInterp->stackPop();
        pInterp->stackPush(pStr);
    }
    else
    {
        // not an object -> push `undefined`.
        pInterp->stackPop();
        pInterp->stackPush(gpUndefinedValue);
    }
}
