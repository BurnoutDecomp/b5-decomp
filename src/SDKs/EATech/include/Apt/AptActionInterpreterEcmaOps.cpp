// ===========================================================================
// EATech Apt -- the ECMA-style value opcodes StringEquals and Add2.
//   DECOMPILED from the X360 ARTIST:
//     StringEquals @0x82AE9898 (0x13) -- string-equality of the top two operands
//     Add2         @0x82AF9E88 (0x47) -- ECMA `+`: string concat OR numeric add
//
// StringEquals coerces both operands to strings and pushes AptBoolean(equal). Add2
// concatenates when EITHER operand is a string, otherwise adds numerically (an
// AptInteger when both are plain ints, else an AptFloat). Both honour the SWF-v7
// rule: with version 7 and an undefined operand, the result is `undefined`
// (StringEquals: a lone undefined -> undefined, two undefineds -> true).
//
// Dependencies (all homed): AptValue::Append_ToString -- the value->string
// renderer (Add2's concat) -- @0x82AF9668 in AptValueConvert.cpp; gpUndefinedValue
// is the AptGlobals.cpp singleton (built at AptInit); AptGetSwfVersion is
// AptLinker.cpp.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"    // AptString::Create
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"   // AptBoolean::Create
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"   // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptValue/AptFloat.h"     // AptFloat::Create
#include "SDKs/EATech/include/Apt/AptString/EAString.h"    // EAStringC::operator==

// gpUndefinedValue: AptGlobals.cpp (built at AptInit). AptGetSwfVersion: AptLinker.cpp.
extern AptValue*    gpUndefinedValue;
extern unsigned int AptGetSwfVersion();
extern int gnAptSwfVersion;


// ---------------------------------------------------------------------------
// StringEquals @0x82AE9898 (0x13) -- push AptBoolean(toString(top) == toString(under)).
// ---------------------------------------------------------------------------

void AptActionInterpreter::_FunctionAptActionStringEquals(AptActionInterpreter* pInterp, LocalContextT*)
{
    AptValue* pTop = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);
    AptValue* pResult = 0;
    int nUndefined = 0;
    if (gnAptSwfVersion == 7)
    {
        if (!pTop->getIsDefined())
            ++nUndefined;
        if (!pUnder->getIsDefined())
            ++nUndefined;
        switch (nUndefined)
        {
        case 1:
            pResult = gpUndefinedValue;
            break;
        case 2:
            pResult = AptBoolean::Create(true);
            break;
        }
    }

    if (!pResult)
    {
        EAStringC lTop;
        const EAStringC* pTopString = AptValue::Get_ToString(pTop, &lTop);
        EAStringC lUnder;
        const EAStringC* pUnderString = AptValue::Get_ToString(pUnder, &lUnder);
        pResult = AptBoolean::Create(*pTopString == *pUnderString);
    }

    pInterp->stackPop(2);
    pInterp->stackPush(pResult);
}


// ---------------------------------------------------------------------------
// Add2 @0x82AF9E88 (0x47) -- ECMA `+`: concat if either operand is a string, else
// numeric add (AptInteger when both are plain ints, otherwise AptFloat).
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionAdd2(AptActionInterpreter* pInterp, LocalContextT* /*pContext*/)
{
    AptValue* pTop   = pInterp->stackAt(0);
    AptValue* pUnder = pInterp->stackAt(1);

    if (!pTop->isString() && !pUnder->isString())
    {
        if ((pTop->isInteger() || pUnder->isInteger()) && !pTop->isFloat() && !pUnder->isFloat())
        {
            if (gnAptSwfVersion == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
            {
                pInterp->stackPop(2);
                pInterp->stackPush(gpUndefinedValue);
            }
            else
            {
                const int nTop   = pTop->toInteger();
                const int nUnder = pUnder->toInteger();
                pInterp->stackPop(2);
                pInterp->stackPush(AptInteger::Create(nUnder + nTop));
            }
        }
        else
        {
            if (gnAptSwfVersion == 7 && (!pTop->getIsDefined() || !pUnder->getIsDefined()))
            {
                pInterp->stackPop(2);
                pInterp->stackPush(gpUndefinedValue);
            }
            else
            {
                const float fTop   = pTop->toFloat();
                const float fUnder = pUnder->toFloat();
                pInterp->stackPop(2);
                pInterp->stackPush(AptFloat::Create(fUnder + fTop));
            }
        }
    }
    else
    {
        AptString* pResult = AptString::Create();
        EAStringC* pText = pResult->GetInternalString();
        pUnder->Append_ToString(pText);
        pTop->Append_ToString(pText);
        pInterp->stackPop(2);
        pInterp->stackPush(pResult);
    }
}
