// ===========================================================================
// EATech Apt -- AptActionInterpreter ActionScript comparison opcodes.
//   DECOMPILED from the PS3 EXTERNAL ELF:
//     _FunctionAptActionEquals   @0x7FD938
//     _FunctionAptActionLessThan @0x7FD714
//     _FunctionAptActionGreater  @0x7FCF30
//
// Each compares the top two operands and pushes an AptBoolean; the result is
// `under OP top` (under = pushed first, top = pushed last), matching the stack
// convention. Same frame as the logic/arithmetic ops: SWF-v7 undefined rule
// (an undefined operand yields `undefined` unless gpUndefinedValue is null), an
// integer/numeric fast path, then the inline two-operand collapse.
//
//   Equals   : both defined ints -> exact ==, else |toFloat(under)-toFloat(top)| < 0.001.
//   LessThan : both defined ints -> under < top (asm: top > under), else toFloat.
//   Greater  : type-aware -- both defined strings -> strcmp(top,under) < 0 (i.e.
//              under > top lexically); else if either operand is a defined float ->
//              toFloat(under) > toFloat(top); else integer -> toInteger(top) <
//              toInteger(under). (Greater's v7-undefined-fail path pushes
//              gpUndefinedValue rather than skipping the collapse.)
//
// The console selects AptBoolean::spBooleanTrue/spBooleanFalse directly; here that
// is AptBoolean::Create(b) (same singletons). The stack collapse is inlined to
// mirror the asm.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"   // c_integer()->GetInt()
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"    // c_string()->GetInternalString()->GetBuffer()
#include "SDKs/EATech/include/Apt/AptCIH.h"                // AptCIH::GetCharacterInst (CIH->undefined redirect)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"      // AptCharacterInst::GetTypeTag

#include <cmath>     // fabsf, fabs
#include <cstring>   // strcmp

// gpUndefinedValue: AptGlobals.cpp (built at AptInit). AptGetSwfVersion: AptLinker.cpp.
extern AptValue*    gpUndefinedValue;
extern unsigned int AptGetSwfVersion();
extern int gnAptSwfVersion;
// The value NaN test (console isNaN @0x82AF9768); homed in
// AptActionInterpreterBuiltins.cpp.
extern bool         _isNaN(AptValue* pValue);

namespace
{
    inline bool ShouldCompute(const AptValue* pTop, const AptValue* pUnder)
    {
        if (AptGetSwfVersion() == 7 &&
            !(pTop->getIsDefined() && pUnder->getIsDefined()) &&
            gpUndefinedValue)
            return false;
        return true;
    }

    // The shared two-operand collapse: release the operands, push the result (AddRef).
    inline void CollapseTwo(AptActionInterpreter* pInterp, AptValue* pResult)
    {
        int top = pInterp->mOperandStack.mnTop;
        if (top >= 2)
        {
            pInterp->mOperandStack.mppItems[top - 1]->Release();
            pInterp->mOperandStack.mppItems[top - 2]->Release();
            top -= 2;
            pInterp->mOperandStack.mnTop = top;
        }
        pInterp->mOperandStack.mppItems[top] = pResult;
        pInterp->mOperandStack.mnTop = top + 1;
        pResult->AddRef();
    }

    // ---- Equals2 (ECMA-262 abstract equality) helpers --------------------

    // A live CharacterInstHandle (type 12 defined) or its "none" sentinel (type 37); a destroyed
    // CIH (its linked character's type tag == 0xF) collapses to the shared `undefined` singleton
    // before the comparison runs.
    inline bool IsCIHForRedirect(const AptValue* pV)
    {
        AptVirtualFunctionTable_Indices t = pV->getVtblIndex();
        return (t == AptVFT_CharacterInstHandle && pV->getIsDefined())
            || t == AptVFT_CIHNone;
    }

    // Resolve a CIH operand to gpUndefinedValue when its character instance is the
    // destroyed/movie-end placeholder (mTypeFlags & 0xFC000000) == 0x3C000000, i.e.
    // GetTypeTag() == 0xF.  (asm: lwz mpCharacterInst[+0x20]; lwz mTypeFlags[+8];
    // clrrwi 26; cmpw 0x3C000000.)
    inline AptValue* ResolveCIHToUndefined(AptValue* pV)
    {
        if (IsCIHForRedirect(pV))
        {
            const AptCharacterInst* pInst =
                static_cast<const AptCIH*>(pV)->GetCharacterInst();
            if ((pInst->mnType) == 15)   // x64 low-6-bit tag (X360 form 0x3C000000)
                return gpUndefinedValue;
        }
        return pV;
    }

    // type is one of the "primitive" comparison types (number/string/bool/string-obj) AND the value
    // is defined -- the repeated `(type==N) && isDefined` guard.
    inline bool IsDefinedType(const AptValue* pV, int nType)
    {
        return static_cast<int>(pV->getVtblIndex()) == nType && pV->getIsDefined();
    }

    inline bool IsPrimitiveCompareType(const AptValue* pV)
    {
        return IsDefinedType(pV, AptVFT_Integer)        // 7
            || IsDefinedType(pV, AptVFT_Float)          // 6
            || IsDefinedType(pV, AptVFT_Boolean)        // 5
            || IsDefinedType(pV, AptVFT_StringValue)    // 1
            || IsDefinedType(pV, AptVFT_StringObject);  // 33
    }

    // A defined string value (primitive type 1 or boxed type 33).
    inline bool IsDefinedStringType(const AptValue* pV)
    {
        return IsDefinedType(pV, AptVFT_StringValue)
            || IsDefinedType(pV, AptVFT_StringObject);
    }

    // toFloat of a value that is "really" an integer (widened via fcfid).
    inline float IntToFloat(int n) { return static_cast<float>(n); }
}

// ARTIST @0x82ADDEE8 (0x66). StrictEquals resolves destroyed CIHs to undefined,
// applies the SWF-v7 undefined rule, then compares matching tags or numeric values.
void AptActionInterpreter::_FunctionAptActionStrictEquals(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop = ResolveCIHToUndefined(pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1]);
    AptValue* pUnder = ResolveCIHToUndefined(pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 2]);

    if (AptGetSwfVersion() == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
    {
        pInterp->stackPopAndPush(2, AptBoolean::Create(!pTop->getIsDefined() && !pUnder->getIsDefined()));
        return;
    }

    const AptVirtualFunctionTable_Indices eTop = pTop->getVtblIndex();
    const AptVirtualFunctionTable_Indices eUnder = pUnder->getVtblIndex();
    bool bEqual = false;
    if (eTop == eUnder ||
        ((pTop->isInteger() || pTop->isFloat()) && (pUnder->isInteger() || pUnder->isFloat())))
    {
        switch (eTop)
        {
        case AptVFT_Float:
        {
            const float fTop = pTop->toFloat();
            const float fUnder = pUnder->isInteger() ? IntToFloat(pUnder->toInteger()) : pUnder->toFloat();
            bEqual = fabsf(fTop - fUnder) < 0.001f;
            break;
        }
        case AptVFT_Integer:
        case AptVFT_Boolean:
        {
            const int nTop = pTop->toInteger();
            if (pUnder->isInteger())
                bEqual = nTop == pUnder->toInteger();
            else
                bEqual = fabsf(IntToFloat(nTop) - pUnder->toFloat()) < 0.001f;
            break;
        }
        case AptVFT_StringValue:
        case AptVFT_StringObject:
            bEqual = pUnder->c_string()->GetInternalString()->EqualNoCase(*pTop->c_string()->GetInternalString());
            break;
        default:
            bEqual = pTop == pUnder;
            break;
        }
    }
    pInterp->stackPopAndPush(2, AptBoolean::Create(bEqual));
}


void AptActionInterpreter::_FunctionAptActionEquals(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);
    AptValue* pResult = 0;
    if (gnAptSwfVersion == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
        pResult = gpUndefinedValue;

    if (!pResult)
    {
        if (pTop->isInteger() && pUnder->isInteger())
        {
            const int nTop = pTop->c_integer()->GetInt();
            const int nUnder = pUnder->c_integer()->GetInt();
            pResult = AptBoolean::Create(nTop == nUnder);
        }
        else
        {
            const float fTop = pTop->toFloat();
            const float fUnder = pUnder->toFloat();
            pResult = AptBoolean::Create(fabsf(fTop - fUnder) < 0.001);
        }
    }
    pInterp->stackPop(2);
    pInterp->stackPush(pResult);
}

void AptActionInterpreter::_FunctionAptActionLessThan(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);
    AptValue* pResult = 0;
    if (gnAptSwfVersion == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
        pResult = gpUndefinedValue;

    if (!pResult)
    {
        if (pTop->isInteger() && pUnder->isInteger())
        {
            const int nTop = pTop->c_integer()->GetInt();
            const int nUnder = pUnder->c_integer()->GetInt();
            pResult = AptBoolean::Create(nUnder < nTop);
        }
        else
        {
            const float fTop = pTop->toFloat();
            const float fUnder = pUnder->toFloat();
            pResult = AptBoolean::Create(fUnder < fTop);
        }
    }
    pInterp->stackPop(2);
    pInterp->stackPush(pResult);
}


// ---------------------------------------------------------------------------
// _FunctionAptActionGreater @0x7FCF30 -- under > top (type-aware).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionGreater(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop   = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);

    if (gnAptSwfVersion == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
    {
        pInterp->stackPop(2);
        pInterp->stackPush(gpUndefinedValue);
    }
    else
    {
        int bGreater;
        if (pTop->isString() && pUnder->isString())
            bGreater = strcmp(pTop->c_string()->GetInternalString()->GetBuffer(), pUnder->c_string()->GetInternalString()->GetBuffer()) < 0;
        else if (pTop->isFloat() || pUnder->isFloat())
            bGreater = pUnder->toFloat() > pTop->toFloat();
        else
            bGreater = pUnder->toInteger() > pTop->toInteger();
        pInterp->stackPopAndPush(2, AptBoolean::Create(bGreater != 0));
    }
}

// ---------------------------------------------------------------------------
// _FunctionAptActionLessThan2 (0x48; PS3 @0x801A28) -- ECMA `under < top`,
// type-aware. SWF v7: any undefined operand -> undefined result (ShouldCompute).
// Both defined strings -> strcmp(under, top) < 0; else a NaN operand -> undefined;
// else either defined Float -> toFloat under < top; else toInteger under < top.
// Result collapses the two operands (the console's inline pop-2 + push + AddRef).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionLessThan2(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop   = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];   // v4
    AptValue* pUnder = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 2];   // v5

    AptValue* pResult = gpUndefinedValue;
    if (ShouldCompute(pTop, pUnder))
    {
        if (pTop->isString() && pUnder->isString())
        {
            // Lexical: strcmp(under, top) < 0  <=>  under < top.
            const char* sUnder = pUnder->c_string()->GetInternalString()->GetBuffer();
            const char* sTop   = pTop->c_string()->GetInternalString()->GetBuffer();
            pResult = AptBoolean::Create(strcmp(sUnder, sTop) < 0);
        }
        else if (_isNaN(pTop) || _isNaN(pUnder))   // isNaN @0x82AF9768 (Builtins.cpp)
        {
            pResult = gpUndefinedValue;
        }
        else if ((pTop->getVtblIndex()   == AptVFT_Float && pTop->getIsDefined()) ||
                 (pUnder->getVtblIndex() == AptVFT_Float && pUnder->getIsDefined()))
        {
            pResult = AptBoolean::Create(pUnder->toFloat() < pTop->toFloat());
        }
        else
        {
            pResult = AptBoolean::Create(pUnder->toInteger() < pTop->toInteger());
        }
    }

    CollapseTwo(pInterp, pResult);
}

// ---------------------------------------------------------------------------
// _FunctionAptActionEquals2 @0x82AFA368 (0x49) -- the SWF-v7 ECMA-262 abstract
// equality `under == top`.
//
// A type-aware equality (the ActionScript ECMA AbstractEquality, ECMA-262 11.9.3):
//   * CIH operands whose linked character is the destroyed/movie-end placeholder
//     (type tag 0xF) are first collapsed to `undefined`.
//   * SWF v7: when at least one operand is `undefined`, the result is whether BOTH
//     are undefined (true) or not (false); the typed comparison is skipped.
//   * Same primitive number/string/bool type -> the natural compare (int ==, float
//     within 0.001, string EAStringC ==, bool int ==).
//   * Mixed types -> the ECMA coercion ladder: object-vs-string -> string compare;
//     numeric-vs-string when neither is a parseable float -> integer compare,
//     otherwise float compare within 0.001; one side numeric the other not ->
//     numeric coercion (int/float) within 0.001.
//
// The console pushes AptBoolean::spBooleanTrue/spBooleanFalse directly (here
// AptBoolean::Create(b)); the result `bEqual` mirrors the asm's r31 latch and the
// two operands are collapsed via the shared pop-2 + push helper.
//
// Faithfully transliterated from the X360 ARTIST pseudocode/asm; the string
// equality the console performs through Burnout_X360_Artist_0040_0 on the embedded
// EAStringC is the EAStringC operator==, and the '.' scan (sub_82AD8B80) is
// EAStringC::UTF8_Find(".") -- both reached via the established c_string() path.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionEquals2(AptActionInterpreter* pInterp, LocalContextT*)
{
    int nResult = 0;
    AptValue* pTop   = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);

    // A clip that has no character any more compares as undefined.
    if (pTop->isCIH() && static_cast<AptCIH*>(pTop)->IsLevelInst())
        pTop = gpUndefinedValue;
    if (pUnder->isCIH() && static_cast<AptCIH*>(pUnder)->IsLevelInst())
        pUnder = gpUndefinedValue;

    if (gnAptSwfVersion == 7)
    {
        if (!pTop->getIsDefined())
            nResult = 1;
        if (!pUnder->getIsDefined())
            ++nResult;
        if (nResult > 0)
        {
            pInterp->stackPop(2);
            pInterp->stackPush(AptBoolean::Create(nResult == 2));
            return;
        }
    }

    if (!((pTop->isInteger() || pTop->isFloat() || pTop->isBoolean() || pTop->isString())
          && (pUnder->isInteger() || pUnder->isFloat() || pUnder->isBoolean() || pUnder->isString()))
        && pTop->getVtblIndex() != pUnder->getVtblIndex())
    {
        if (!pTop->getIsDefined() && !pUnder->getIsDefined())
            nResult = 1;
    }
    else if (!pTop->getIsDefined())
    {
        nResult = 1;
    }
    else if (pTop->isInteger() && pUnder->isInteger())
    {
        // Not exact yet: ARTIST keeps the booleans' copy of this comparison (0x82AFA654 branches to 0x82AFA938), ours this one.
        nResult = pTop->toInteger() == pUnder->toInteger();
    }
    else if (pTop->isFloat() && pUnder->isFloat())
    {
        nResult = pTop->toFloat() == pUnder->toFloat();
    }
    else if (pTop->isString() && pUnder->isString())
    {
        if (*pUnder->c_string()->GetInternalString() == *pTop->c_string()->GetInternalString())
            nResult = 1;
    }
    else if ((!(pTop->isInteger() || pTop->isFloat()) || _isNaN(pUnder))
             && (!(pUnder->isInteger() || pUnder->isFloat()) || _isNaN(pTop)))
    {
        if (pTop->isString() && !pUnder->isBoolean())
        {
            EAStringC topText;
            const EAStringC* pTopText = AptValue::Get_ToString(pTop, &topText);
            EAStringC underText;
            const EAStringC* pUnderText = AptValue::Get_ToString(pUnder, &underText);
            nResult = *pTopText == *pUnderText ? 1 : 0;
        }
        else if ((pTop->isBoolean() && !pUnder->isString()) || (pUnder->isBoolean() && !pTop->isString()))
        {
            nResult = pTop->toInteger() == pUnder->toInteger();
        }
        else
        {
            nResult = pTop == pUnder;
        }
    }
    else
    {
        // A float, or a string with a point in it, makes the comparison one of floats.
        bool bTopFloat   = false;
        bool bUnderFloat = false;
        if (pTop->isString() || pTop->isFloat())
        {
            if (pTop->isFloat() || pTop->c_string()->GetInternalString()->Find('.', 0) != -1)
                bTopFloat = true;
        }
        if (pUnder->isString() || pUnder->isFloat())
        {
            if (pUnder->isFloat() || pUnder->c_string()->GetInternalString()->Find('.', 0) != -1)
                bUnderFloat = true;
        }

        if (pTop->isInteger())
        {
            const int nTop = pTop->toInteger();
            if (bUnderFloat)
                nResult = fabsf(static_cast<float>(nTop) - pUnder->toFloat()) < 0.001f;   // 0x82013F90
            else
                nResult = nTop == pUnder->toInteger();
        }
        else if (pUnder->isInteger())
        {
            const int nUnder = pUnder->toInteger();
            if (bTopFloat)
                nResult = fabsf(pTop->toFloat() - static_cast<float>(nUnder)) < 0.001f;   // 0x82013F90
            else
                nResult = pTop->toInteger() == nUnder;
        }
        else
        {
            nResult = fabsf(pTop->toFloat() - pUnder->toFloat()) < 0.001f;   // 0x82013F90
        }
    }

    pInterp->stackPop(2);
    pInterp->stackPush(AptBoolean::Create(nResult != 0));
}
