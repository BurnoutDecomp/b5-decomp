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

// ARTIST 0x82ADDEE8 (0x66). Two operands of one type, or two numbers, are compared by value; a movie-end CIH counts as
// undefined, and a SWF v7 movie calls two undefined operands equal. nEqual (r31) counts the undefined operands first and
// holds the answer afterwards.
void AptActionInterpreter::_FunctionAptActionStrictEquals(AptActionInterpreter* pInterp, LocalContextT*)
{
    int nEqual = 0;
    AptValue* pTop = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);

    if (pTop->isCIH() && static_cast<AptCIH*>(pTop)->GetCharacterInst()->mnType == 15)
        pTop = gpUndefinedValue;
    if (pUnder->isCIH() && static_cast<AptCIH*>(pUnder)->GetCharacterInst()->mnType == 15)
        pUnder = gpUndefinedValue;

    if (gnAptSwfVersion == 7)
    {
        if (!pTop->getIsDefined())
            nEqual = 1;
        if (!pUnder->getIsDefined())
            nEqual++;
        if (nEqual > 0)
        {
            pInterp->stackPopAndPush(2, AptBoolean::Create(nEqual == 2));
            return;
        }
    }

    if (((pTop->isInteger() || pTop->isFloat()) && (pUnder->isInteger() || pUnder->isFloat()))
        || pTop->getVtblIndex() == pUnder->getVtblIndex())
    {
        switch (pTop->getVtblIndex())
        {
        case AptVFT_Float:
        {
            const float fTop = pTop->toFloat();
            if (pUnder->isInteger())
                nEqual = fabsf(fTop - static_cast<float>(pUnder->toInteger())) < 0.001f;
            else
                nEqual = fabsf(fTop - pUnder->toFloat()) < 0.001f;
            break;
        }
        case AptVFT_Integer:
        case AptVFT_Boolean:
        {
            const int nTop = pTop->toInteger();
            if (pUnder->isInteger())
                nEqual = nTop == pUnder->toInteger();
            else
                nEqual = fabsf(static_cast<float>(nTop) - pUnder->toFloat()) < 0.001f;
            break;
        }
        case AptVFT_StringValue:
        case AptVFT_StringObject:
            if (pUnder->c_string()->GetInternalString()->EqualNoCase(*pTop->c_string()->GetInternalString()))
                nEqual = 1;
            break;
        default:
            nEqual = pTop == pUnder;
            break;
        }
    }
    pInterp->stackPopAndPush(2, AptBoolean::Create(nEqual != 0));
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
// type-aware. SWF v7: any undefined operand -> undefined result.
// Both defined strings -> strcmp(under, top) < 0; else a NaN operand -> undefined;
// else either defined Float -> toFloat under < top; else toInteger under < top.
// Result collapses the two operands (the console's inline pop-2 + push + AddRef).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionLessThan2(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);
    int nLess;

    if (gnAptSwfVersion == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
    {
        pInterp->stackPop(2);
        pInterp->stackPush(gpUndefinedValue);
        return;
    }

    if (pTop->isString() && pUnder->isString())
    {
        nLess = strcmp(pUnder->c_string()->GetInternalString()->GetBuffer(), pTop->c_string()->GetInternalString()->GetBuffer()) < 0;
    }
    else if (_isNaN(pTop) || _isNaN(pUnder))
    {
        pInterp->stackPop(2);
        pInterp->stackPush(gpUndefinedValue);
        return;
    }
    else if (pTop->isFloat() || pUnder->isFloat())
    {
        nLess = pUnder->toFloat() < pTop->toFloat();
    }
    else
    {
        nLess = pUnder->toInteger() < pTop->toInteger();
    }

    AptValue* pResult = AptBoolean::Create(nLess != 0);
    pInterp->stackPop(2);
    pInterp->stackPush(pResult);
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
