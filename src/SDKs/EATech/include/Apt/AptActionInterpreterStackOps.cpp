// ===========================================================================
// EATech Apt -- AptActionInterpreter ActionScript stack/constant-push opcodes.
//   DECOMPILED from the PS3 EXTERNAL ELF:
//     _FunctionAptActionPushDuplicate @0x7F3CC0
//     _FunctionAptActionStackSwap     @0x7EE634
//     _FunctionAptActionPush0         @0x806528
//     _FunctionAptActionPushTrue      @0x7F3D38
//     _FunctionAptActionPushFalse     @0x7F3DA8
//     _FunctionAptActionPushUndefined @0x7F3E88
//     _FunctionAptActionPushNULL      @0x7F3E18
//
// The operand-stack primitives in opcode form -- no inline bytecode operands, so
// they do not touch the PC. PushDuplicate re-pushes the current top (taking a new
// reference); StackSwap exchanges the top two operands in place (ownership
// unchanged); the Push* constants push a fresh/shared value. Each constant push is
// the inlined stackPush (store, advance, AddRef), reproduced via stackPush() here.
//
// PushNULL pushes gpUndefinedValue, the same value as PushUndefined -- this build
// aliases the ActionScript `null` literal to `undefined` (faithful to the asm).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// XDK size optimization matches ARTIST at 0x82AD84E0.

#include "SDKs/EATech/include/Apt/AptXml.h"
#include "SDKs/EATech/include/Apt/AptDate.h"
#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptString/StringPool.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"   // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"   // AptBoolean::Create
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"     // AptFloat::Create (PushFloat)
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"    // AptString::Create / GetInternalString
#include "SDKs/EATech/include/Apt/AptValue/AptValueVector.h"  // gpNonGCPoolManager (off_8324D808)
#include "SDKs/EATech/include/Apt/AptString/EAString.h"    // EAStringC (dictionary-string temp)
#include "SDKs/EATech/include/Apt/AptCIH.h"                // AptCIH : AptValueGC (mpCIH -> AptValue* upcast) + KU_AptEmbeddedMovieOff
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"          // GetCharacterInst
#include "SDKs/EATech/include/Apt/AptRenderItem.h"             // mpRenderItem->mpCharacter (the clip's embedded movie chain)
#include "SDKs/EATech/include/Apt/AptMovie.h"                  // AptMovie::runFrameActions (the CallFrame driver)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h" // mnClipActionFlags
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h" // SetRegisterValue / InitializeStaticData
#include "SDKs/EATech/include/Apt/AptObject.h"             // AptObject (generic/Date Object + Get/SetImplementedObjects)
#include "SDKs/EATech/include/Apt/AptArray.h"              // AptArray (the `new Array` branch)
#include "SDKs/EATech/include/Apt/AptNativeHash.h"         // AptNativeHash (proto/__proto__ links)
#include "SDKs/EATech/include/Apt/AptPrototype.h"          // AptPrototype (lazy class prototype)
#include "SDKs/EATech/include/Apt/AptScriptColour.h"       // AptScriptColour (`new Color`)
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"  // AptStringObject (`new String`)
#include "SDKs/EATech/include/Apt/AptTextFormat.h"         // AptTextFormat (`new TextFormat`)
#include "SDKs/EATech/include/Apt/AptError.h"              // AptError (`new Error`)
#include "SDKs/EATech/include/Apt/AptMovieClip.h"          // AptMovieClip (`new MovieClip`)
#include "SDKs/EATech/include/Apt/AptXmlNode.h"            // AptXmlNode (`new XML`)
#include "SDKs/EATech/include/Apt/AptGlobal.h"             // gpAptGlobalFallback (String-prototype lookup)
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"  // the boxed name unbox (CallMethod)

#include "types.hpp"
#include <cmath>     // fmodf (Array integer-length detection)
#include <string.h>  // _stricmp (the AS class-name compare)
#include "SDKs/EATech/include/Apt/AptValue/AptGCReleaseVector.h"  // gValuesToRelease (the Pop drain)

extern AptValue* gpUndefinedValue;   // off_8324D814 (AptGlobals.cpp; wired at AptInit)

// stackPushIndirect is a real member (in AptActionInterpreter.cpp): it resolves
// AptVFT_Lookup (via the string-constant dictionary mConstantPool.mppEntries) / AptVFT_Register
// (via AptScriptFunctionBase::GetRegisterValue) values before pushing. _Push calls the
// member directly.

// ---------------------------------------------------------------------------
// _FunctionAptActionPop @0x82ADDDE8 -- release the top above the reserved
// base. The initial depth of one triggers the deferred-release check.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPop(AptActionInterpreter* pInterp, LocalContextT*)
{
    const int nDepth = pInterp->mOperandStack.mnTop;
    if (nDepth > pInterp->mnStackBase)
        pInterp->stackPop();
    if (nDepth == 1 && gpValuesToRelease->GetNumValues() != 0)
        gpValuesToRelease->ReleaseValues();
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushDuplicate @0x7F3CC0 -- re-push the top value (+AddRef).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushDuplicate(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1]);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionStackSwap @0x7EE634 -- swap the top two operands.
// The asm expresses this as pop x2 / push x2 (with degenerate guards) whose net
// effect, for a valid >=2-deep stack, is exchanging the top two slots with the
// stack depth unchanged and no refcount change (ownership is preserved).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStackSwap(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];
    AptValue* pSecond = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 2];
    pInterp->stackPopNoDec();
    pInterp->stackPopNoDec();
    pInterp->stackPushNoInc(pTop);
    pInterp->stackPushNoInc(pSecond);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPush0 @0x806528 -- push AptInteger(0).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPush0(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(AptInteger::Create(0));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushTrue @0x7F3D38 -- push the shared `true` AptBoolean.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushTrue(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(AptBoolean::Create(true));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushFalse @0x7F3DA8 -- push the shared `false` AptBoolean.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushFalse(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(AptBoolean::Create(false));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushUndefined @0x7F3E88 -- push the `undefined` singleton.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushUndefined(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(gpUndefinedValue);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushNULL @0x7F3E18 -- push `null` (aliased to undefined here).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushNULL(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(gpUndefinedValue);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPush1 @0x8064B4 -- push AptInteger(1).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPush1(AptActionInterpreter* pInterp, LocalContextT*)
{
    pInterp->stackPush(AptInteger::Create(1));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushByte @0x806430 -- read one signed byte inline, push it.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushByte(AptActionInterpreter* pInterp, LocalContextT* pCtx)
{
    signed char v = static_cast<signed char>(*pCtx->mpProgramCounter);
    pCtx->mpProgramCounter += 1;
    pInterp->stackPush(AptInteger::Create(v));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushWord @0x82AEA4A0 -- read a native big-endian signed word.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushWord(AptActionInterpreter* pInterp, LocalContextT* pCtx)
{
    const unsigned char* pRead = pCtx->mpProgramCounter;
    union
    {
        int16_t value;
        struct
        {
            unsigned char c0;
            unsigned char c1;
        } bytes;
    } operand;

    operand.bytes.c0 = *pRead++;
    operand.bytes.c1 = *pRead++;
    pCtx->mpProgramCounter = pRead;
    pInterp->stackPush(AptInteger::Create(operand.value));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushDWord @0x8062FC -- read an int32 inline, push it.
// ARTIST at 0x82AEA538 copies the unaligned operand one byte at a time.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushDWord(AptActionInterpreter* pInterp, LocalContextT* pCtx)
{
    const unsigned char* pRead = pCtx->mpProgramCounter;
    volatile union
    {
        int32_t value;
        struct
        {
            unsigned char c0;
            unsigned char c1;
            unsigned char c2;
            unsigned char c3;
        } bytes;
    } operand;

    operand.bytes.c0 = *pRead++;
    operand.bytes.c1 = *pRead++;
    operand.bytes.c2 = *pRead++;
    operand.bytes.c3 = *pRead++;
    pCtx->mpProgramCounter = pRead;
    pInterp->stackPush(AptInteger::Create(operand.value));
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushFloat @0x807F50 -- read a 32-bit float inline, push it.
// ARTIST at 0x82AEA3B0 copies the unaligned operand one byte at a time.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushFloat(AptActionInterpreter* pInterp, LocalContextT* pCtx)
{
    const unsigned char* pRead = pCtx->mpProgramCounter;
    union
    {
        float value;
        struct
        {
            unsigned char c0;
            unsigned char c1;
            unsigned char c2;
            unsigned char c3;
        } bytes;
    } operand;

    operand.bytes.c0 = *pRead++;
    operand.bytes.c1 = *pRead++;
    operand.bytes.c2 = *pRead++;
    operand.bytes.c3 = *pRead++;
    pCtx->mpProgramCounter = pRead;
    pInterp->stackPush(AptFloat::Create(operand.value));
}

// ===========================================================================
// Dictionary-aware constant / variable push opcodes (the .apt string-dictionary
// shortcut forms of Push + the fused Push+Get/Set ops).
//   DECOMPILED from the X360 ARTIST:
//     _FunctionAptActionPush                 @0x82ADE498
//     _FunctionAptActionPushStringDictByte   @0x82ADE7D0
//     _FunctionAptActionPushStringGetVar     @0x82B05640
//     _FunctionAptActionPushStringGetMember  @0x82B056E8
//     _FunctionAptActionPushStringSetVar     @0x82B05788
//     _FunctionAptActionPushStringSetMember  @0x82B05828
//     _FunctionAptActionStringDictByteGetVar @0x82B058C8
//     _FunctionAptActionStringDictByteGetMember @0x82B05970
//
// The "StringDictByte"/"Push*String*" families take a single inline byte that
// indexes the string-constant dictionary the console keeps at interpreter offset
// +0x44 (the same slot the header names mConstantPool.mppEntries; the dict opcodes reuse it as
// the AptValue* string-pool array). Each pushes the dictionary entry onto the
// operand stack -- the inlined store/advance/AddRef sequence the asm emits is
// exactly stackPush(), reproduced here -- and the fused forms then delegate to the
// matching variable/member opcode handler. The console indexes the array with byte
// math (4 * byteIndex); on x64 it is typed element indexing (mConstantPool.mppEntries[byte]),
// the same entry where the pointers are 8 bytes.
//
// The "Push*String*Get/SetVar" forms also pass the entry's embedded EAStringC name
// straight into getVariable; the asm inlines AptValue::Get_ToString (a raw type-1
// StringValue exposes its own string at +8, a boxed StringObject tag 33 indirects
// through +0x20 first). That dispatch is reused via Get_ToString here.
// ===========================================================================

// ---------------------------------------------------------------------------
// _FunctionAptActionPush @0x82ADE498 -- push a run of dictionary/constant values
// described by an inline operand block. The console aligns the PC up to 4, reads
// {int count; AptValue** array}, advances the PC past both, then stackPushIndirect's
// each array[i] (resolving Lookup/Register entries as it pushes).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPush(AptActionInterpreter* pInterp, LocalContextT* pCtx)
{
    const AptConstantPool* pPool = reinterpret_cast<const AptConstantPool*>(
        (reinterpret_cast<uintptr_t>(pCtx->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pCtx->mpProgramCounter = reinterpret_cast<const unsigned char*>(pPool + 1);

    for (int32_t i = 0; i < pPool->mnCount; ++i)
        pInterp->stackPushIndirect(pPool->mppEntries[i]);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushStringDictByte @0x82ADE7D0 -- push the dictionary string
// the inline byte indexes (the .apt string-constant table at +0x44). The console
// emits the inlined stackPush (store at the top, advance, AddRef via vtbl[0]).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushStringDictByte(AptActionInterpreter* pInterp,
                                                                LocalContextT* pCtx)
{
    const uint8_t nIndex = *pCtx->mpProgramCounter++;
    AptValue* pEntry = pInterp->mConstantPool.mppEntries[nIndex];
    pInterp->stackPush(pEntry);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushStringDictWord (0xA3; ARTIST @0x82ADE820) -- push the dictionary
// string a big-endian inline WORD indexes (the byte form's 16-bit sibling; the
// console masks the scaled index to 16 bits -- typed indexing of the u16 here).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushStringDictWord(AptActionInterpreter* pInterp,
                                                                LocalContextT* pCtx)
{
    const unsigned char* pRead = pCtx->mpProgramCounter;
    union
    {
        uint16_t index;
        struct
        {
            unsigned char c0;
            unsigned char c1;
        } bytes;
    } operand;
    operand.bytes.c0 = *pRead++;
    operand.bytes.c1 = *pRead++;
    pCtx->mpProgramCounter = pRead;
    pInterp->stackPush(pInterp->mConstantPool.mppEntries[operand.index]);
}

// The string opcodes at 0x82AF4128, 0x82B056E8, 0x82B05788 and 0x82B05828
// advance the aligned operand slot before allocating, then read the string
// pointer from that slot after AptString::Create.
// ---------------------------------------------------------------------------
// _FunctionAptActionPushStringGetMember @0x82B056E8 -- build an AptString from the
// inline dictionary string, push it, then run the GetMember opcode (object[name]).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushStringGetMember(AptActionInterpreter* pInterp,
                                                                 LocalContextT* pCtx)
{
    // Align the PC up to 4 and read the inline string pointer (advances the PC by 4).
    const unsigned char* pAligned =
        reinterpret_cast<const unsigned char*>(
            (reinterpret_cast<uintptr_t>(pCtx->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pCtx->mpProgramCounter = pAligned + 4;

    // AptString::Create("") + InitFromBuffer/operator=/Decrease idiom (the X360's
    // empty-seed-then-assign); the temporary EAStringC's ctor/dtor are the asm's
    // InitFromBuffer / DecreaseInternalRefCount pair.
    AptString* pStr = AptString::Create("");                // console AptString::Create(&unk_820046A7) ("")
    *pStr->GetInternalString() = EAStringC(*reinterpret_cast<const char* const*>(pAligned));

    pInterp->stackPush(pStr);

    _FunctionAptActionGetMember(pInterp, pCtx);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushStringGetVar @0x82B05640 -- resolve the inline dictionary
// string as a variable (getVariable) and push the result. The console builds a
// name in the Apt lifetime-owned temporary at 0x82F733B0 before lookup.
// ---------------------------------------------------------------------------
extern AptNativeString gstrTempString;

void AptActionInterpreter::_FunctionAptActionPushStringGetVar(AptActionInterpreter* pInterp,
                                                              LocalContextT* pCtx)
{
    const unsigned char* pAligned = reinterpret_cast<const unsigned char*>(
        (reinterpret_cast<uintptr_t>(pCtx->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pCtx->mpProgramCounter = pAligned + sizeof(const char*);
    gstrTempString = *reinterpret_cast<const char* const*>(pAligned);
    AptValue* pValue = pInterp->getVariable(pCtx->mpCIH, pCtx->mpPendingReleaseValue, &gstrTempString, 1, 1, 0);
    pInterp->stackPush(pValue);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushStringSetMember @0x82B05828 -- build an AptString from the
// inline dictionary string, push it, then run the SetMember opcode (object[name] = v).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushStringSetMember(AptActionInterpreter* pInterp,
                                                                 LocalContextT* pCtx)
{
    const unsigned char* pAligned =
        reinterpret_cast<const unsigned char*>(
            (reinterpret_cast<uintptr_t>(pCtx->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pCtx->mpProgramCounter = pAligned + 4;

    AptString* pStr = AptString::Create("");                // console AptString::Create(&unk_820046A7) ("")
    *pStr->GetInternalString() = EAStringC(*reinterpret_cast<const char* const*>(pAligned));

    pInterp->stackPush(pStr);

    _FunctionAptActionSetMember(pInterp, pCtx);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushString @0x82AF4128 (opcode 0xA1; the address extracted from
// the console dispatch table @0x82F73068 entry 0xA1) -- build an AptString from the
// INLINE string operand and push it: the push half of the fused Get/Set forms below
// (_parseStream treats 0xA1's operand identically to 0xA4..0xA7 -- one four-aligned
// relocated string pointer). This opcode is what PLACE clipAction construct blocks
// use to seed instance variables (mPromptType/mText/mAlignment/...); the unwired
// slot made every construct block a silent no-op (undefined help-bar prompt vars).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushString(AptActionInterpreter* pInterp,
                                                        LocalContextT* pCtx)
{
    const unsigned char* pAligned =
        reinterpret_cast<const unsigned char*>(
            (reinterpret_cast<uintptr_t>(pCtx->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pCtx->mpProgramCounter = pAligned + 4;

    AptString* pStr = AptString::Create("");                // console AptString::Create(&unk_820046A7) ("")
    *pStr->GetInternalString() = EAStringC(*reinterpret_cast<const char* const*>(pAligned));

    pInterp->stackPush(pStr);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionPushStringSetVar @0x82B05788 -- build an AptString from the
// inline dictionary string, push it, then run the SetVariable opcode (name = value).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionPushStringSetVar(AptActionInterpreter* pInterp,
                                                              LocalContextT* pCtx)
{
    const unsigned char* pAligned =
        reinterpret_cast<const unsigned char*>(
            (reinterpret_cast<uintptr_t>(pCtx->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pCtx->mpProgramCounter = pAligned + 4;

    AptString* pStr = AptString::Create("");                // console AptString::Create(&unk_820046A7) ("")
    *pStr->GetInternalString() = EAStringC(*reinterpret_cast<const char* const*>(pAligned));

    pInterp->stackPush(pStr);

    _FunctionAptActionSetVariable(pInterp, pCtx);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionStringDictByteGetMember @0x82B05970 -- push the dictionary
// string the inline byte indexes (the +0x44 string table), then run GetMember.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStringDictByteGetMember(AptActionInterpreter* pInterp,
                                                                     LocalContextT* pCtx)
{
    const uint8_t nIndex = *pCtx->mpProgramCounter++;
    AptValue* pEntry = pInterp->mConstantPool.mppEntries[nIndex];
    pInterp->stackPush(pEntry);
    _FunctionAptActionGetMember(pInterp, pCtx);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionStringDictByteGetVar @0x82B058C8 -- resolve the dictionary
// string the inline byte indexes as a variable (getVariable) and push the result.
// The console takes the dictionary entry's embedded EAStringC name directly: a raw
// StringValue (type 1) exposes its own string at +8; any other (boxed StringObject
// tag 33) indirects through +0x20 first -- i.e. AptValue::Get_ToString.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionStringDictByteGetVar(AptActionInterpreter* pInterp,
                                                                  LocalContextT* pCtx)
{
    const uint8_t nIndex = *pCtx->mpProgramCounter++;
    AptValue* pEntry = pInterp->mConstantPool.mppEntries[nIndex];
    // The dictionary holds a primitive string or a boxed string (ARTIST 0x82B058F8–0x82B05908).
    if (pEntry->getVtblIndex() != AptVFT_StringValue)
        pEntry = static_cast<AptStringObject*>(pEntry)->GetBoxedString();
    const AptNativeString* pName = static_cast<AptString*>(pEntry)->GetInternalString();
    AptValue* pValue = pInterp->getVariable(pCtx->mpCIH, pCtx->mpPendingReleaseValue,
                                           pName, 1, 1, 0);
    pInterp->stackPush(pValue);
}

// ===========================================================================
// Lifecycle + call / timeline opcodes that this class home owns (the leaves of
// the ActionScript function-call and timeline-control families).
//   DECOMPILED from the X360 ARTIST:
//     initialize     @0x82AE39D8 -- allocate the five operand/call stacks
//     CallFunction   @0x82B03F78 (0x3D) -- f(args)
//     NewMethod      @0x82B091B8 (0x53) -- new obj.method(args)
//     CallFrame      @0x82B052A0 (0x9E) -- call the frame named by the top operand
//     GotoFrame2     @0x82B0C688 (0x9F) -- jump to a frame/label off the stack
//     GotoLabel      @0x82B0C598 (0x8C) -- jump to the inline frame label
//
// The console addresses the operand stack by 32-bit byte math (4*top+base); here
// it is typed element indexing (mOperandStack.mppItems[mOperandStack.mnTop-1]), identical on x64 where
// AptValue* is 8 bytes. mOperandStack.mppItems[mOperandStack.mnTop-N] is the console's *(4*(top-N)+base).
//
// Cross-TU helpers -- every deferred-subsystem shim of this family is retired;
// each is a real reconstructed body in its single home TU:
//   * AptResolveTargetContext (console sub_82B02F80) -- the path-context resolver
//     getObject/getVariable/CallFunction/CallFrame/GotoFrame2 share; HOMED in
//     AptActionInterpreterInterpHelpers.cpp.
//   * AptLabelToFrame -- AptNativeHash::Lookup of the node's clip-movie frame-label
//     hash, then AptValue::toInteger; HOMED in AptCIHNativeFunctionHelper.cpp.
//   * AptCIH::jumpToFrame / AptCIH::SetDirtyState -- real members (AptCIH.cpp).
//   * AptMovie::runFrameActions -- the real const member (AptMovie.cpp, @PS3 0x820FA4).
//   * The console stack-collapse primitive Burnout_X360_Artist_01e3_0 (pop N
//     operands, Releasing each) is the AptActionInterpreter::stackPop(int) member
//     (@0x7FDB68).
//   * AptInitParmsT -- DEFINED in AptActionInterpreter.h (promoted so the host
//     bring-up can construct one to call initialize).
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// AptResolveTargetContext @0x82B02F80 -- resolve pName into (*ppOutContext,
// *pOutLeaf) under (pScope, pTarget). Body in AptActionInterpreterInterpHelpers.cpp.


// AptLabelToFrame -- the frame index a label resolves to under pNode's timeline
// (the node's clip movie's label hash, X360 @0x82B0C618 chain: charInst -> render
// item -> character -> embedded movie), or -1 when absent. Body in
// AptCIHNativeFunctionHelper.cpp.
extern int AptLabelToFrame(AptCIH* pNode, const EAStringC* pLabel);

// The per-op call-frame/CIH stack pops in _FunctionAptActionCallMethod are the console's
// AptValueVector::pop(a1 + 3) / (a1 + 9): each interpreter stack is a {count,cap,array} triple
// laid out identically to AptValueVector, so the console puns a pointer to the triple as an
// AptValueVector* and calls the real pop(). Reproduced verbatim at those call sites.


// AptInitParmsT (the runtime-only AptActionInterpreter init-parameters block
// initialize() reads) is now DEFINED in AptActionInterpreter.h (promoted out of this
// TU so the host bring-up can construct one to call initialize -- the X360
// AptUpdateInitialize's job). Layout unchanged; included via AptActionInterpreter.h.

// AptScriptFunctionBase::InitializeStaticData @0x82AE26C0 is the real static member
// (allocates the register block + seeds it undefined); the console passes the whole
// AptInitParmsT and reads iRegArraySize at +0x30.

// AptFrameStackFirstLocal -- a FrameStack-typed (tag 14) function name owning >=1
// local resolves to its first slot's captured value (console *Variable[8] when
// Variable[10], the local count, > 0). HOMED in AptArray.cpp (a tag-14 ARRAY's
// first element).
extern AptValue* AptFrameStackFirstLocal(AptValue* pFrameStack);

// AptActionInterpreter::_createObject @0x82B08088 -- the value-materialiser; HOMED in
// this TU (defined at the bottom of this file, declared in AptActionInterpreter.h).
// The ProtoOps + NewObject/NewMethod handlers now call the real member directly; the
// forwarding free-function shim was retired (was flagged apt_shim).

// The static EAStringC "String" class-name key (console &dword_8324E6B4, an entry
// of the engine name table at dword_8324E580). _createObject's String branch uses it
// as the hash key to fetch the global String class from gpAptGlobalFallback.
extern const EAStringC& gAptStringClassName;  // &dword_8324E6B4 (AptGlobals.cpp)

// ---------------------------------------------------------------------------
// initialize @0x82AE39D8 -- allocate the interpreter's five {count,capacity,array}
// stacks from the operand-stack pool: the operand stack (#1) sized by iStackSize,
// the four call-depth stacks (#2..#5) by iCallStackDepth. The per-run bookkeeping
// (abort slot, stack base, trace-skip flag) is reset, then the AS register window /
// frame machinery is brought up (InitializeStaticData). The console allocates
// `4 * capacity` bytes; x64-native that is `sizeof(AptValue*) * capacity`.
// ---------------------------------------------------------------------------
void AptActionInterpreter::initialize(const AptInitParmsT& rParms)
{
    // ARTIST uses each loaded capacity for both the slot count and its allocation.
    const int32_t nStackSize = rParms.iStackSize;
    mOperandStack.mnCapacity = nStackSize;
    mOperandStack.mppItems = static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nStackSize));

    const int32_t nCallStackBSize = rParms.iCallStackDepth;
    withStack.mnCapacity = nCallStackBSize;
    withStack.mppItems = static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCallStackBSize));

    const int32_t nCallStackCSize = rParms.iCallStackDepth;
    setTargetStack.mnCapacity = nCallStackCSize;
    setTargetStack.mppItems = static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCallStackCSize));

    const int32_t nCIHStackSize = rParms.iCallStackDepth;
    thisStack.mnCapacity = nCIHStackSize;
    thisStack.mppItems = static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCIHStackSize));

    const int32_t nCallStackESize = rParms.iCallStackDepth;
    createdObjectsStack.mnCapacity = nCallStackESize;
    createdObjectsStack.mppItems = static_cast<AptValue**>(gpNonGCPoolManager->Allocate(sizeof(AptValue*) * nCallStackESize));

    bShutDown = false;
    mnStackBase = 0;
    mbSkipTraceBytecodes = rParms.bSkipTraceBytecodes;
    AptScriptFunctionBase::InitializeStaticData(rParms);
}

// ---------------------------------------------------------------------------
// CallFunction @0x82B03F78 (0x3D) -- AS f(args): the top operand is the function
// name/value, the operand under it (top-2) the argument count. When the name is a
// string value the path context is resolved (ResolveTargetContext -> getVariable)
// to the live function; otherwise the name value is used directly. The name +
// count operands are popped (Burnout_X360_Artist_01e3_0(this, 2)) and callFunction
// runs the body with the resolved scope (the resolved context, else the run scope).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionCallFunction(AptActionInterpreter* pInterp,
                                                          LocalContextT* pContext)
{
    // ARTIST's body has no super-call special case or call-stack bookkeeping, so none is written here.
    AptValue* pName   = pInterp->stackAt(0);
    AptValue* pParams = pInterp->stackAt(1);

    EAStringC sVar;
    int nParams = pParams->toInteger();

    AptValue* pFunctionValue = 0;
    AptValue* pCallContext   = 0;

    if (pName->isArray())   // ["my" + var]() reads as eval("my" + var)()
    {
        pName = static_cast<AptArray*>(pName)->get(0);
    }

    if (pName->isString())
    {
        AptActionInterpreter::getContext(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                         pName->c_string()->GetInternalString(), &pCallContext, sVar);
        pFunctionValue = pInterp->getVariable(pCallContext, pContext->mpPendingReleaseValue, &sVar, 1, 1, 0);
    }
    else
    {
        pFunctionValue = pName;
    }

    pFunctionValue->AddRef();

    pName   = 0;   // After the pop, these may be deleted (reference :5722)
    pParams = 0;
    pInterp->stackPop(2);

    pInterp->callFunction(pCallContext ? pCallContext : pContext->mpCIH, pFunctionValue, nParams, 0, 0);

    pFunctionValue->Release();
}

// ===========================================================================
// CallMethod @0x82B04758 (0x52) -- AS obj.method(args): the densest VM opcode.
//   Stack: [argCount, methodName, object] (object on top: stack[top-1]).
//
// Faithfully transliterated from the X360 ARTIST pseudocode/asm. The control-flow
// spine (the operand fetch, the undefined-object guard, the per-call frame push, the
// method-value resolution, the apply/call argument-spread, the prototype-chain
// "this"-binding walk, and the final callFunction dispatch + per-op cleanup) is
// reproduced 1:1. The deep object-model internals the console reaches by raw field
// offset are all NAMED members now: the method-name slot at (objectValue + 8) ==
// AptString::GetInternalString; the class/owner slot at (value + 0x1C), per receiver
// tag, == AptPrototype::mpSuperConstructor (tag 20) / AptCIH::mpDisplayListParent
// (tag 12/37); the boxed-string indirection at (value + 0x20) ==
// AptStringObject::GetBoxedString; the prototype-chain link walk (console
// sub_82AE4058 / the GetNativeHashVirtual() -> mp__Proto__ chain) == the HasMember
// static member; the AS name compare (console Burnout_X360_Artist_0040_0 ==
// EAStringC ==) == NameEquals; and the destroyed-clip sentinel (console
// dword_8324D818) == gpAptDestroyedClipValue (AptGlobals.cpp). (Not on the boot
// trace; [not executed in goal trace].)
// ---------------------------------------------------------------------------

// The console's object-internal offset reads, resolved to named x64 members:
//   * (objectValue + 8), the method-name string slot (console v10 = v6 + 8), is the
//     EAStringC embedded in the name AptString == AptString::GetInternalString
//     (*slot's buffer is GetBuffer(), the +8 the console stricmp's against
//     "apply"/"call"/"pop"/"shift").
//   * (value + 0x1C), the class/owner slot (console *(v7 + 7)), is per receiver tag:
//     a Prototype (tag 20) reads AptPrototype::mpSuperConstructor (x64 +0x38,
//     GetSuperConstructor @0x140839C70); a CIH (tag 12/37) reads
//     AptCIH::mpDisplayListParent (x64 +0x30, GetDisplayListParent @0x1400C95D0).
//   * (value + 0x20), the boxed-string indirection (console *(v6 + 32)) when a boxed
//     string (tag 33) holds its real EAStringC one indirection deeper, is
//     AptStringObject::GetBoxedString.

// The bounded method-name probe is now the static AptActionInterpreter::HasMember member
// (console sub_82AE4058; declared in the header).

// The resolved-method-name == compare is now the static AptActionInterpreter::NameEquals
// member (console Burnout_X360_Artist_0040_0 = EAStringC::operator==; declared in the header).

// The destroyed/movie-end clip placeholder value the "this"-binding walk re-targets
// through (the same 0xF sentinel Compare collapses). DEFINED in AptGlobals.cpp,
// wired by the AS-builtin registration boot.
extern AptValue* gpGlobalMovieclipPrototype;   // dword_8324D818

// Engine EAStringC name constants (entries of the static name table at
// dword_8324E580), DEFINED in AptGlobals.cpp: the default method-name sentinel the
// undefined-object path seeds v10 with (unk_8324E6B8 -- the AS "super" key, the
// 2026-08-05 identification), and the "this" key (dword_8324E6C0) the supercall
// path re-resolves the bound function name under.
extern const EAStringC& gAptEmptyMethodName;  // unk_8324E6B8 ("super"; AptGlobals.cpp)

// The method-name hash lookup is now the static AptActionInterpreter::HashLookupName
// member (AptNativeHash::Lookup over the +8 slot; declared in the header).



// The prototype of a value, null when it has none. ARTIST expands it three times (0x82B04D78..0x82B04DC0) and tests the
// merged result; no build names it.
static inline AptValue* AptGetPrototypeOf(AptValue* pValue)
{
    AptNativeHash* pHash = pValue->GetNativeHashVirtual();
    if (pHash)
        return pHash->Get__Proto__();
    return 0;
}

// The first prototype above an object that has the member. ARTIST expands it once, with its return value in r3
// (0x82B04D78..0x82B04DCC); no build names it.
static inline AptValue* AptFindPrototypeWithMember(AptValue* pObject, const EAStringC* pName)
{
    AptValue* pPrototype = AptGetPrototypeOf(pObject);
    while (pPrototype)
    {
        if (AptActionInterpreter::HasMember(pPrototype, pName))
            return pPrototype;
        pPrototype = AptGetPrototypeOf(pPrototype);
    }
    return 0;
}

void AptActionInterpreter::_FunctionAptActionCallMethod(AptActionInterpreter* pInterp, LocalContextT* pContext)
{
    AptValue* pName   = pInterp->stackAt(0);
    AptValue* pObject = pInterp->stackAt(1);
    AptValue* pCount  = pInterp->stackAt(2);
    int nArgs = pCount->toInteger();

    const EAStringC* pMethodName = 0;
    bool      bWithPushed = false;
    AptValue* pMethod     = 0;
    AptValue* pCreated    = 0;
    AptValue* pSuper      = 0;
    EAStringC text;

    // No name: super(...), the constructor above this one, or a call of the value itself.
    if (pName == gpUndefinedValue)
    {
        pMethodName = &StringPool::saConstant[StringPool::KU_NAME_SUPER];
        if (pObject->isPrototype())
        {
            pMethod = static_cast<AptPrototype*>(pObject)->GetSuperConstructor();
            if (pInterp->createdObjectsStack.size() != 0)
            {
                pCreated = pInterp->createdObjectsStack.top();
                if (!pCreated->isObject())
                    pCreated = 0;
            }
        }
        else
        {
            pMethod = pObject;
        }
    }

    if (pObject->getIsDefined())
    {
        AptValue* pReceiver = pObject;
        pInterp->thisStack.push(pContext->mpCIH);

        if (!pMethod || pMethod == gpUndefinedValue)
        {
            if (pName->isString())
            {
                pMethodName = pName->c_string()->GetInternalString();
                if (pObject->getVtblIndex() == AptVFT_Extension)
                    pMethod = pObject->GetNativeHashVirtual()->Lookup(*pMethodName);
                else
                    pMethod = pInterp->getVariable(pObject, 0, pMethodName, 1, 1, 0);
            }
            else
            {
                pName->toString(&text);
                pMethod = pInterp->getVariable(pObject, 0, &text, 1, 1, 0);
                pMethodName = &text;
            }
        }

        // The receiver and the count stay referenced until the end.
        pInterp->stackPop();
        pInterp->stackPopNoDec();
        pInterp->stackPopNoDec();

        if ((!pMethod || !pMethod->getIsDefined())
            && (_stricmp(pMethodName->GetBuffer(), "apply") == 0 || _stricmp(pMethodName->GetBuffer(), "call") == 0))
        {
            pMethod = pObject;
            if (!pCount->isInteger() && !pCount->isFloat())
            {
                pObject = pCount;
                nArgs = pInterp->stackAt(0)->toInteger();
                if (nArgs > 1)
                {
                    AptValue* pThis = pInterp->stackAt(1);
                    if (pThis && pThis->getIsDefined())
                        pObject = pThis;
                    pInterp->stackPop();
                    --nArgs;
                }
                pInterp->stackPop();
            }
            else if (nArgs > 0)
            {
                AptValue* pThis = pInterp->stackAt(0);
                pObject = pThis && pThis->getIsDefined() ? pThis : gpUndefinedValue;
                pInterp->stackPop();
                --nArgs;
            }
            else
            {
                pObject = gpUndefinedValue;
            }

            // The arguments of apply come in one array.
            if (_stricmp(pMethodName->GetBuffer(), "apply") == 0)
            {
                AptValue* pArguments = pInterp->stackAt(0);
                if (pArguments->isArray())
                {
                    pInterp->stackPop();
                    int i = static_cast<AptArray*>(pArguments)->mnLength - 1;
                    nArgs = static_cast<AptArray*>(pArguments)->mnLength + nArgs - 1;
                    for (; i >= 0; --i)
                        pInterp->stackPush(static_cast<AptArray*>(pArguments)->GetAt(i));
                }
            }
        }

        if (pObject->GetHasClass())
        {
            bool bPush = true;
            AptValue* pWith = pObject;
            if (pInterp->withStack.size() == 0)
            {
                if (pObject == pContext->mpScopeVariable)
                    pWith = pInterp->getVariable(pContext->mpCIH, 0, &StringPool::saConstant[StringPool::KU_NAME_THIS], 1, 1, 0);
            }
            else
            {
                AptValue* pTop = pInterp->withStack.top();
                if (!(pObject->isCIH() && static_cast<AptCIH*>(pObject)->GetDisplayListParent() == pTop) && pObject != pTop)
                {
                    // Nothing to push for a prototype of the object on top.
                    AptNativeHash* pHash = pTop->GetNativeHashVirtual();
                    while (pHash)
                    {
                        AptValue* pPrototype = pHash->Get__Proto__();
                        if (pPrototype)
                        {
                            if (pPrototype == pObject)
                            {
                                bPush = false;
                                break;
                            }
                            pHash = pPrototype->GetNativeHashVirtual();
                        }
                        else
                        {
                            pHash = 0;
                        }
                    }
                }
            }

            if (bPush == true)
            {
                bWithPushed = true;
                if (pWith->isObject())
                    static_cast<AptObject*>(pWith)->SetIsInMainInst(true);
                pInterp->withStack.push(pWith);
            }
        }

        // The prototype above the one that has the method is `super` for the call.
        if (!(*pMethodName == StringPool::saConstant[StringPool::KU_NAME_SUPER]) && !HasMember(pObject, pMethodName))
        {
            AptValue* pOwner = AptFindPrototypeWithMember(pObject, pMethodName);
            if (pOwner)
            {
                AptNativeHash* pHash = pOwner->GetNativeHashVirtual();
                if (pHash)
                    pSuper = pHash->Get__Proto__();
                else
                    pSuper = 0;
            }
        }

        bool bReferenced = false;
        if (pObject->getRefCount() == 1)
        {
            pObject->AddRef();
            bReferenced = true;
        }

        if (pObject->isMCInParentChain())
        {
            if (pObject == gpGlobalMovieclipPrototype)
                pObject = pInterp->thisStack.at(1);
            if (pObject == pContext->mpScopeVariable)
            {
                if (pMethod->isScriptFunction())
                {
                    AptValue* pSavedCIH = static_cast<AptScriptFunctionBase*>(pMethod)->GetCIH();
                    static_cast<AptScriptFunctionBase*>(pMethod)->SetCIH(pContext->mpCIH);
                    pInterp->callFunction(pObject, pMethod, nArgs, 0, pSuper);
                    static_cast<AptScriptFunctionBase*>(pMethod)->SetCIH(pSavedCIH);
                }
                else
                {
                    pInterp->callFunction(pObject, pMethod, nArgs, 0, pSuper);
                }
            }
            else
            {
                pInterp->callFunction(pObject, pMethod, nArgs, 0, pSuper);
            }
        }
        else
        {
            pInterp->callFunction(pObject, pMethod, nArgs, pCreated, pSuper);
        }

        if (bWithPushed == true)
        {
            AptValue* pTop = pInterp->withStack.top();
            if (pTop->isObject())
                static_cast<AptObject*>(pTop)->SetIsInMainInst(false);
            pInterp->withStack.pop();
        }
        if (bReferenced)
            pObject->Release();

        // Array.pop and Array.shift hand over a value they still hold a reference to.
        if (pInterp->stackAt(0) != gpUndefinedValue && pObject->isArray()
            && (_stricmp(pMethodName->GetBuffer(), "pop") == 0 || _stricmp(pMethodName->GetBuffer(), "shift") == 0))
        {
            pInterp->stackAt(0)->Release();
        }

        pInterp->thisStack.pop();
        pReceiver->Release();
        pCount->Release();
    }
    else
    {
        pInterp->stackPop(nArgs + 3);
        pInterp->stackPushNoInc(gpUndefinedValue);
    }
}

// ---------------------------------------------------------------------------
// NewMethod @0x82B091B8 (0x53) -- AS new <object>.<method>(args): the top operand
// is the method name (coerced to a string), top-2 the constructor object, top-3 the
// argument count. The name and count are released. The constructor is popped
// without releasing it, then released after _createObject returns.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionNewMethod(AptActionInterpreter* pInterp,
                                                       LocalContextT* pContext)
{
    AptValue* pNameValue = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];
    AptValue* pConstructor = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 2];
    AptValue* pCountValue = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 3];

    EAStringC scratch;
    const EAStringC* pName = AptValue::Get_ToString(pNameValue, &scratch);
    const int nArgs = pCountValue->toInteger();

    pInterp->stackPop();
    pInterp->stackPopNoDec();
    pInterp->stackPop();

    AptValue* pObject = pInterp->_createObject(pConstructor, pContext->mpPendingReleaseValue, pName, nArgs, 1);
    pConstructor->Release();

    if (pObject)
    {
        pInterp->stackPush(pObject);
        pObject->Release();
    }
    else
    {
        pInterp->stackPush(gpUndefinedValue);
    }
}

// ---------------------------------------------------------------------------
// CallFrame @0x82B052A0 (0x9E) -- AS callFrame: the top operand names a frame
// (a string label, resolved through the path context + the node's label hash) or
// gives the frame index directly (an integer). The top operand is popped; on a
// valid frame index the run scope's frame actions for that frame are run.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionCallFrame(AptActionInterpreter* pInterp, LocalContextT* pContext)
{
    AptValue* pFrame = pInterp->stackAt(0);
    int nFrame = -1;
    const AptVirtualFunctionTable_Indices eType = pFrame->getVtblIndex();
    const bool bString = (eType == AptVFT_StringValue || eType == AptVFT_StringObject)
                      && pFrame->getIsDefined();
    if (bString)
    {
        AptValue* pLabelContext;
        EAStringC lName;
        AptString* pString = eType == AptVFT_StringValue
            ? static_cast<AptString*>(pFrame)
            : static_cast<AptString*>(static_cast<AptStringObject*>(pFrame)->GetBoxedString());
        AptActionInterpreter::getContext(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                         pString->GetInternalString(), &pLabelContext, lName);
        const AptCharacterSprite* pCharacter = static_cast<const AptCharacterSprite*>(
            static_cast<AptCIH*>(pLabelContext)->GetCharacterInst()->mpRenderItem->mpCharacter);
        nFrame = pCharacter->mMovie.labelToFrame(&lName);
    }
    else if (pFrame->isInteger())
    {
        nFrame = pFrame->toInteger();
    }

    pInterp->stackPop();
    if (nFrame != -1)
    {
        AptCIH* pNode = pContext->mpCIH;
        const AptCharacterSprite* pCharacter = static_cast<const AptCharacterSprite*>(
            pNode->GetCharacterInst()->mpRenderItem->mpCharacter);
        pCharacter->mMovie.runFrameActions(pNode, nFrame);
    }
}

// ---------------------------------------------------------------------------
// GotoLabel @0x82B0C598 (0x8C) -- jump the bound clip to the frame named by the
// inline string label. The target node is the run's current target slot when it is
// a movie clip / CIHNone, else the run scope. The label is resolved against the
// node's frame-label hash; a valid index seeks the play-head and clears the
// "playing" bit. The inline string is a 4-byte (4-byte-aligned) operand.
// ---------------------------------------------------------------------------
namespace
{
    struct AptAction_GotoLabel
    {
        const char* mpLabel;
    };

    struct AptAction_GotoFrame2
    {
        int32_t bPlay;
    };
}

void AptActionInterpreter::_FunctionAptActionGotoLabel(AptActionInterpreter*, LocalContextT* pContext)
{
    const AptAction_GotoLabel* pOperand = reinterpret_cast<const AptAction_GotoLabel*>(
        (reinterpret_cast<uintptr_t>(pContext->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pContext->mpProgramCounter = reinterpret_cast<const unsigned char*>(pOperand + 1);
    EAStringC lLabel(pOperand->mpLabel);

    AptCIH* pNode;
    if (pContext->mpPendingReleaseValue && pContext->mpPendingReleaseValue->isCIH())
        pNode = static_cast<AptCIH*>(pContext->mpPendingReleaseValue);
    else
        pNode = pContext->mpCIH;

    const AptCharacterSprite* pCharacter = static_cast<const AptCharacterSprite*>(
        pNode->GetCharacterInst()->mpRenderItem->mpCharacter);
    const int nFrame = pCharacter->mMovie.labelToFrame(&lLabel) + 1;
    if (nFrame - 1 >= 0)
    {
        pNode->jumpToFrame(nFrame - 1);
        pNode->SetIsPlaying(false);
    }
}

// ---------------------------------------------------------------------------
// GotoFrame2 @0x82B0C688 (0x9F) -- the dynamic goto: the top operand gives the
// destination as a string label (resolved through the path context + label hash) or
// an integer frame index. The target node is the run's current target slot (else
// the second context slot, else the run scope) when it is a clip / CIHNone. A valid
// index seeks the play-head; the "playing" bit is then set/cleared from the inline
// play flag (the 4-byte-aligned operand), and a play -> dirty the node.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionGotoFrame2(AptActionInterpreter* pInterp, LocalContextT* pContext)
{
    const AptAction_GotoFrame2* pOperand = reinterpret_cast<const AptAction_GotoFrame2*>(
        (reinterpret_cast<uintptr_t>(pContext->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));
    pContext->mpProgramCounter = reinterpret_cast<const unsigned char*>(pOperand + 1);

    AptValue* pFrame = pInterp->stackAt(0);
    AptCIH* pNode = 0;
    if (pContext->mpPendingReleaseValue && pContext->mpPendingReleaseValue->isCIH())
        pNode = static_cast<AptCIH*>(pContext->mpPendingReleaseValue);
    else if (pContext->mpCIH->isCIH())
        pNode = pContext->mpCIH;

    int nFrame = -1;
    const AptVirtualFunctionTable_Indices eType = pFrame->getVtblIndex();
    const bool bString = (eType == AptVFT_StringValue || eType == AptVFT_StringObject)
                      && pFrame->getIsDefined();
    if (bString)
    {
        AptValue* pLabelContext;
        EAStringC lName;
        AptString* pString = eType == AptVFT_StringValue
            ? static_cast<AptString*>(pFrame)
            : static_cast<AptString*>(static_cast<AptStringObject*>(pFrame)->GetBoxedString());
        AptActionInterpreter::getContext(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                         pString->GetInternalString(), &pLabelContext, lName);
        if (pLabelContext->isCIH() && static_cast<AptCIH*>(pLabelContext)->IsSpriteInstBase())
        {
            const AptCharacterSprite* pCharacter = static_cast<const AptCharacterSprite*>(
                static_cast<AptCIH*>(pLabelContext)->GetCharacterInst()->mpRenderItem->mpCharacter);
            nFrame = pCharacter->mMovie.labelToFrame(&lName);
        }
    }
    else if (pFrame->isInteger())
    {
        nFrame = pFrame->toInteger();
    }

    if (nFrame != -1)
    {
        pNode->jumpToFrame(nFrame);
        pNode->SetIsPlaying(pOperand->bPlay != 0);
    }
    pInterp->stackPop();
}

// ===========================================================================
// _createObject @0x82B08088 -- AS `new ClassName(args...)`.
//   DECOMPILED from the X360 ARTIST assembly (0x82B08088), cross-checked against the
//   PS3 DecFIGS lift (._ZN20AptActionInterpreter13_createObjectE... @0xF699B8).
//
// Resolve the class value under (pScope, pTarget); if it is a constructible class,
// build the matching built-in instance from the nArgs operands already on the stack,
// link it to the class prototype (lazily creating one), copy the class's implemented
// interfaces, and -- when bConstruct -- run the constructor body. The console reads
// operands as mOperandStack.mppItems[mOperandStack.mnTop - k - 1] (== stackAt(k)).
//
// The leaf object constructions the console inlined verbatim (the AptValueWithHash
// base + the concrete vtable + the per-type ctor) are expressed here through the
// reconstructed C++ `new Type(...)` for each type, which materialises the
// identical sequence. The two raw `mValueBitfield |= 0x400000` / `&= ~0x400000`
// brackets the console wraps construction in are the SetHasClass class-flag word
// (same mapping the NewMethod handler above uses), modelled as SetHasClass(1)/(0).
// ===========================================================================
AptValue* AptActionInterpreter::_createObject(AptValue* pScope, AptValue* pTarget,
                                              const EAStringC* pClassName,
                                              int nArgs, bool bConstruct)
{
    AptObject* pNew = 0;
    AptValue* pClass = getVariable(pScope, pTarget, pClassName, 1, 1, 0);

    if (pClass->getIsDefined() && pClass->CanCreateScriptObject())
    {
        if (_stricmp(pClassName->GetBuffer(), "Array") == 0)
        {
            AptArray* pArray = new AptArray();

            // One whole number is the length; anything else is the elements.
            if (nArgs == 1
                && ((stackAt(0)->isInteger() && stackAt(0)->toInteger() >= 0)
                    || (stackAt(0)->isFloat() && fmodf(stackAt(0)->toFloat(), 1.0f) == 0.0f)))
            {
                const int nLength = stackAt(0)->toInteger();
                pArray->set(nLength - 1, gpUndefinedValue);
            }
            else
            {
                for (int i = 0; i < nArgs; ++i)
                    pArray->set(i, stackAt(i));
            }
            pNew = pArray;
        }
        else if (_stricmp(pClassName->GetBuffer(), "String") == 0)
        {
            AptString* pString = AptString::Create();
            if (nArgs == 1)
                stackAt(0)->Append_ToString(pString->GetInternalString());
            pClass = gpAptGlobalFallback->Lookup(StringPool::saConstant[StringPool::KU_NAME_STRING]);
            pNew = new AptStringObject(pString);
        }
        else if (_stricmp(pClassName->GetBuffer(), "Date") == 0)
        {
            pNew = new AptDate(nArgs > 0 ? stackAt(0)->toInteger() : 0,
                               nArgs > 1 ? stackAt(1)->toInteger() : 0,
                               nArgs > 2 ? stackAt(2)->toInteger() : 0,
                               nArgs > 3 ? stackAt(3)->toInteger() : 0,
                               nArgs > 4 ? stackAt(4)->toInteger() : 0,
                               nArgs > 5 ? stackAt(5)->toInteger() : 0,
                               nArgs > 6 ? stackAt(6)->toInteger() : 0);
        }
        else if (_stricmp(pClassName->GetBuffer(), "TextFormat") == 0)
        {
            AptTextFormat* pFormat = new AptTextFormat(nArgs > 0 ? stackAt(0) : gpUndefinedValue,
                                     nArgs > 1 ? stackAt(1)->toFloat() : -1.0f,
                                     nArgs > 2 ? stackAt(2)->toInteger() : -1,
                                     nArgs > 3 ? stackAt(3)->toInteger() : -1,
                                     nArgs > 4 ? stackAt(4)->toInteger() : -1,
                                     nArgs > 5 ? stackAt(5)->toInteger() : -1,
                                     nArgs > 6 ? stackAt(6)->toInteger() : 0,
                                     nArgs > 7 ? stackAt(7)->toInteger() : 0,
                                     nArgs > 8 ? stackAt(8) : gpUndefinedValue,
                                     nArgs > 9 ? stackAt(9)->toInteger() : -1,
                                     nArgs > 10 ? stackAt(10)->toInteger() : -1,
                                     nArgs > 11 ? stackAt(11)->toInteger() : -1,
                                     nArgs > 12 ? stackAt(12)->toInteger() : -1);
            pNew = pFormat;
        }
        else if (_stricmp(pClassName->GetBuffer(), "Color") == 0)
        {
            AptValue* pObject = stackAt(0);
            if (pObject->isString())
                pObject = getObject(pScope, 0, pObject->c_string()->GetInternalString());
            pNew = new AptScriptColour(pObject);
        }
        else if (_stricmp(pClassName->GetBuffer(), "MovieClip") == 0)
        {
            pNew = new AptMovieClip();
        }
        else if (_stricmp(pClassName->GetBuffer(), "XML") == 0)
        {
            // ARTIST compares the count and does the same either way (0x82B08770).
            if (nArgs == 1)
                pNew = new AptXml();
            else
                pNew = new AptXml();
        }
        else if (_stricmp(pClassName->GetBuffer(), "Error") == 0)
        {
            if (nArgs == 1)
            {
                EAStringC text;
                const EAStringC* pText = AptValue::Get_ToString(stackAt(0), &text);
                pNew = new AptError(*pText);
            }
            else
            {
                pNew = new AptError();
            }
        }
        else
        {
            AptObject* pObject = new AptObject(AptVFT_Object, 8);
            pNew = pObject;
        }

        pNew->AddRef();

        AptNativeHash* pClassHash = pClass->GetNativeHashVirtual();
        AptValue* pPrototype = pClassHash->GetPrototype();
        if (!pPrototype)
        {
            pPrototype = new AptPrototype();
            static_cast<AptPrototype*>(pPrototype)->SetSuperConstructor(pClass);
            pClassHash->SetPrototype(pPrototype);
        }

        pNew->SetHasClass(1);
        pNew->SetIsInMainInst(true);
        pNew->Set__Proto__(pPrototype);

        if (pClass->isObject() || pClass->isScriptFunction())
        {
            int nImplemented;
            AptArray* pImplemented = static_cast<AptObject*>(pClass)->GetImplementedObjects(&nImplemented);
            if (nImplemented > 0)
                pNew->SetImplementedObjects(pImplemented, nImplemented);
        }

        if (bConstruct)
        {
            thisStack.push(pNew);
            createdObjectsStack.push(pNew);
            callFunction(pNew, pClass, nArgs, 0, 0);
            createdObjectsStack.pop();
            stackPop();
            thisStack.pop();
        }
        pNew->SetIsInMainInst(false);
    }
    else
    {
        stackSafePop(nArgs);
    }
    return pNew;
}

// The free-function forwarder AptActionInterpreter_createObject was RETIRED: callers
// now name the real member AptActionInterpreter::_createObject @0x82B08088 directly.

// The two former object-internal offset-accessor stubs (AptGetMethodNameSlot /
// AptGetClassOwnerValue) are RETIRED: the console's (object + 8) read is
// AptString::GetInternalString at the CallMethod name-resolution site, and the
// (value + 0x1C) read is AptPrototype::GetSuperConstructor (tag 20) resp.
// AptCIH::GetDisplayListParent (tag 12/37) at its two call sites -- the x64
// members those console offsets map to under the pinned layouts.

// AptApt_PopCIHStack / AptApt_PopCallStackC bodies inlined at their single
// _FunctionAptActionCallMethod cleanup call sites (console inlined AptValueVector::pop on
// the punned {count,cap,array} triple; x64 reproduces it by named members there).

// AptApt_PopCallStackC inlined at its single _FunctionAptActionCallMethod cleanup call site (see note above).
