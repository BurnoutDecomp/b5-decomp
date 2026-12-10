// ===========================================================================
// EATech Apt -- AptActionInterpreter ActionScript global builtins + a value opcode.
//
// Reconstructed from the X360 ARTIST.XEX pseudocode/asm via the decompile->verify
// workflow. The cbCallMethod_* are AS global functions (escape/unescape/isNaN/...)
// the CallMethod dispatch invokes as f(thisValue, argCount), reading their args off
// the global native-arg stack; _FunctionAptActionAsciiToChar is the chr() bytecode
// opcode (operates on the interpreter operand stack).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"

#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"
#include "SDKs/EATech/include/Apt/AptValue/AptBoolean.h"   // AptBoolean::Create (shared true/false)
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"        // the isNaN string arm
#include "SDKs/EATech/include/Apt/AptValue/AptStringObject.h"  // the boxed string form
#include <cctype>    // isdigit (the isNaN scan)
#include <cstdlib>   // strtol (the isNaN hex arm)
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"    // AptString::Create / c_string / GetInternalString
#include "SDKs/EATech/include/Apt/AptString/EAString.h"    // EAStringC (the URL/target scratch + operands)
#include "SDKs/EATech/include/Apt/AptCIH.h"                // AptCIH : AptValueGC (mpCIH -> AptValue* upcast)
#include "SDKs/EATech/include/Apt/AptGlobal.h"             // gpAptGlobalFallback (off_8324E380 sentinel)
#include "SDKs/EATech/include/Apt/AptObject.h"             // AptValueWithHash (gpAptGlobalFallback upcast)
#include "SDKs/EATech/include/Apt/AptTarget.h"             // gpAptTarget->mpLinker (off_8324E574+0x20)
#include "SDKs/EATech/include/Apt/AptLinker.h"             // AptLinker::Load (the getURL .swf arm)

#include "types.hpp"   // uintptr_t

extern AptActionInterpreter gAptActionInterpreter;

// The shared "undefined" value (off_8324D814) -- defined in AptGlobals.cpp, built
// at AptInit.
extern AptValue* gpUndefinedValue;

void _escape(AptNativeString& rString);
void _unEscape(AptNativeString& rString);

// The running .swf version (only v7 makes a non-empty string coerce to boolean
// true) -- homed in AptLinker.cpp (the dword_8324E530 SWF-version cache parsed from
// the .apt header at first link).
extern unsigned int AptGetSwfVersion();

// AptActionInterpreter::loadVariables @0x82B07DF8 (the AS loadVariables core) is a
// homed member (AptActionInterpreterInterpHelpers.cpp); the GetUrl2 loadVariables
// branch calls it with the console (node, mpPendingReleaseValue, &url) shape.

// ---------------------------------------------------------------------------
// isNaN (the value test) @0x82AF9768 (640 B; byte-match round crt r1, STUCK at 91.2).
// ARTIST tests the value with the inline AptValue::isInteger / isFloat / isString, renders a string
// through AptValue::toString into a local EAStringC and scans that text (the dossier has no DWARF entry,
// so each local is cited by its ARTIST address in the body):
//   * a DEFINED Integer (7) or Float (6) is a number -> false;
//   * a DEFINED string (1/33): empty -> NaN; "0x..." parses via strtol(16)
//     (NaN when the parse leaves a tail); otherwise the LAST char must be a
//     digit or one of -+e. and the FIRST a digit or .-+ (else NaN), then the
//     body scan from index 1: a second '.' falls through the 'e' compare into
//     isdigit('.') == NaN (the shipped trick); an 'e' at index 1, or at index
//     2 behind a leading sign, is NaN; a sign is only consumed immediately
//     after 'e'; any other non-digit is NaN; a clean scan -> a number;
//   * any other DEFINED value that is not AptVFT_None (type 3, ARTIST 0x82AF99B4) -> NaN;
//   * otherwise NaN exactly when the movie is SWF7 (AptGetSwfVersion() == 7).
// Remaining difference from ARTIST: every instruction matches except the register pair of the scan loop
// (ARTIST holds the string length in r11 and the current character in r9 at 0x82AF98E8..0x82AF999C, ours
// the reverse); the global read of gnAptSwfVersion differs only in its relocated fields. Seven source
// shapes of the loop and of the flag/index declarations were measured (for / while / do-while forms,
// declaration order, unsigned character types); none moves the pair without losing other instructions.
// The earlier body (type test against AptVFT_Boolean, string read without toString) is gone: ARTIST tests
// type 3 (AptVFT_None), so a defined Boolean is not-a-number outright, where the earlier body sent it on
// to the SWF7 test.
// ---------------------------------------------------------------------------
bool _isNaN(AptValue* pValue)
{
    if (pValue->isInteger() || pValue->isFloat())
        return false;

    if (pValue->isString())
    {
        EAStringC lsText;
        pValue->toString(&lsText);

        if (lsText.GetLength() == 0)
            return true;

        if (lsText.GetBuffer()[0] == '0' && lsText.GetLength() > 2 && lsText.GetBuffer()[1] == 'x')
        {
            char* lpcEnd;
            strtol(lsText.GetBuffer(), &lpcEnd, 16);
            if (*lpcEnd == 0)
                return false;
        }

        // The last character is read unsigned (lbz, cmplwi, no extsb: 0x82AF9880..0x82AF98A4), the first and the
        // scanned ones signed (lbz + extsb + cmpwi: 0x82AF98B8, 0x82AF98FC), the one after an 'e' unsigned again
        // (0x82AF9958).
        bool lbDecimalPoint = false;
        const unsigned char lcLast = lsText.GetBuffer()[lsText.GetLength() - 1];
        if (lcLast != '-' && lcLast != '+' && lcLast != 'e' && lcLast != '.')
        {
            if (!isdigit(lcLast))
                return true;
        }

        const char lcFirst = lsText.GetBuffer()[0];
        if (lcFirst != '.' && lcFirst != '-' && lcFirst != '+')
        {
            if (!isdigit(lcFirst))
                return true;
        }

        for (int liIndex = 1; liIndex < static_cast<int>(lsText.GetLength()); ++liIndex)
        {
            const char lcCurrent = lsText.GetBuffer()[liIndex];
            if (lcCurrent == '.' && !lbDecimalPoint)
            {
                lbDecimalPoint = true;
            }
            else if (lcCurrent != 'e' || liIndex == 1)
            {
                if (!isdigit(lcCurrent))
                    return true;
            }
            else
            {
                if (liIndex == 2)
                {
                    const char lcSign = lsText.GetBuffer()[0];
                    if (lcSign == '+' || lcSign == '-')
                        return true;
                }
                if (liIndex + 1 < static_cast<int>(lsText.GetLength()))
                {
                    const unsigned char lcNext = lsText.GetBuffer()[liIndex + 1];
                    if (lcNext != '-' && lcNext != '+')
                    {
                        if (!isdigit(lcNext))
                            return true;
                    }
                    ++liIndex;
                }
            }
        }
        return false;
    }

    // 0x82AF99AC..0x82AF99D4: a defined value that is not AptVFT_None (type 3) is not a number.
    if (pValue->getIsDefined() && pValue->getVtblIndex() != AptVFT_None)
        return true;
    return AptGetSwfVersion() == 7;
}

// ---------------------------------------------------------------------------
// cbCallMethod_isNaN @0x82AF99E8 -- AS _isNaN(x): true with no argument, or when the
// single argument is Not-a-Number. Returns the shared true/false singleton.
// ---------------------------------------------------------------------------
// ARTIST combines both Boolean singleton returns into the size-oriented epilogue.
#pragma optimize("s", on)
AptValue* AptActionInterpreter::cbCallMethod_isNaN(AptValue* /*pThis*/, int nArgCount)
{
    if (nArgCount == 0)
        return AptBoolean::Create(true);

    AptValue* pArg = gAptActionInterpreter.stackAt(0);
    return AptBoolean::Create(_isNaN(pArg));
}

// ---------------------------------------------------------------------------
#pragma optimize("", on)

// cbCallMethod_boolean @0x82AF9BD8 -- AS Boolean(x): coerce the single argument to a
// boolean (returns the shared true/false singleton). No argument -> undefined.
// ---------------------------------------------------------------------------
AptValue* AptActionInterpreter::cbCallMethod_boolean(AptValue* /*pThis*/, int nArgCount)
{
    if (nArgCount == 0)
        return gpUndefinedValue;

    AptValue* pArg = gAptActionInterpreter.stackAt(0);
    const AptVirtualFunctionTable_Indices eType = pArg->getVtblIndex();

    // A defined movie-clip handle (or a CIHNone), or a defined Object, is always true.
    if ((eType == AptVFT_CharacterInstHandle && pArg->getIsDefined())
        || eType == AptVFT_CIHNone
        || (eType == AptVFT_Object && pArg->getIsDefined()))
        return AptBoolean::Create(true);

    // The shared `undefined` value is false.
    if (pArg == gpUndefinedValue)
        return AptBoolean::Create(false);

    // A defined number -- or any other value whose numeric coercion is well-defined
    // (not NaN) -- is true iff that number is non-zero.
    const bool bNumber = (eType == AptVFT_Float || eType == AptVFT_Integer) && pArg->getIsDefined();
    if (bNumber || !_isNaN(pArg))
        return AptBoolean::Create(pArg->toFloat() != 0.0f);

    // NaN bucket: a defined Boolean returns its own value.
    if (eType == AptVFT_Boolean && pArg->getIsDefined())
        return AptBoolean::Create(pArg->c_boolean()->GetBool());

    // Under SWF v7 a defined, non-empty string is true; anything else is false.
    const bool bString = (eType == AptVFT_StringValue || eType == AptVFT_StringObject)
                      && pArg->getIsDefined();
    if (!bString || AptGetSwfVersion() != 7)
        return AptBoolean::Create(false);

    // c_string() unwraps a boxed StringObject to its primitive String (identity for a
    // raw StringValue); a non-empty embedded EAStringC coerces to true.
    const bool bEmpty = pArg->c_string()->GetInternalString()->IsEmpty();
    return AptBoolean::Create(!bEmpty);
}

// ARTIST uses the size-oriented condition-register form in both string callbacks.
#pragma optimize("s", on)

// ---------------------------------------------------------------------------
// cbCallMethod_escape @0x82AF9B08 -- AS escape(s): URL percent-encode the single
// string argument into a fresh AptString (no/non-string argument -> empty string).
// ---------------------------------------------------------------------------
AptValue* AptActionInterpreter::cbCallMethod_escape(AptValue* /*pThis*/, int nArgCount)
{
    AptString* pResult = AptString::Create("");
    if (nArgCount != 0)
    {
        AptValue* pArg = gAptActionInterpreter.stackAt(0);
        if (pArg->isString())
        {
            EAStringC strArg;
            pArg->toString(&strArg);   // render the argument to text
            _escape(strArg);
            *pResult->GetInternalString() += strArg;
        }
    }
    return pResult;
}

// ---------------------------------------------------------------------------
// cbCallMethod_unescape @0x82AF9A50 -- AS unescape(s): URL percent-decode the single
// string argument into a fresh AptString. (The X360 reads the argument
// unconditionally -- no arg-count guard -- matched here.)
// ---------------------------------------------------------------------------
AptValue* AptActionInterpreter::cbCallMethod_unescape(AptValue* /*pThis*/, int /*nArgCount*/)
{
    AptString* pResult = AptString::Create("");

    AptValue* pArg = gAptActionInterpreter.stackAt(0);
    if (pArg->isString())
    {
        EAStringC strArg;
        pArg->toString(&strArg);   // render the argument to text
        _unEscape(strArg);
        *pResult->GetInternalString() = strArg;
    }
    return pResult;
}

#pragma optimize("", on)

// ---------------------------------------------------------------------------
// _FunctionAptActionAsciiToChar @0x82AF3C18 -- AS chr(code): replace the top operand
// with a one-character string whose single byte is the operand's integer character
// code. An undefined operand yields the shared `undefined` value instead.
// ---------------------------------------------------------------------------
// ARTIST keeps the defined and undefined operand replacement paths separate.
#pragma optimize("s", on)
void AptActionInterpreter::_FunctionAptActionAsciiToChar(AptActionInterpreter* pInterp,
                                                         LocalContextT* /*pContext*/)
{
    AptValue* pValue = pInterp->stackAt(0);
    if (pValue->getIsDefined())
    {
        AptString* pResult = AptString::Create();
        *pResult->GetInternalString() = AptNativeString(pValue->toInteger(), 1);
        pInterp->stackPop();
        pInterp->stackPush(pResult);
    }
    else
    {
        pInterp->stackPop();
        pInterp->stackPush(gpUndefinedValue);
    }
}
#pragma optimize("", on)

// ---------------------------------------------------------------------------
// The getURL/getURL2 ".swf" arm loads through the SAME homed member the loadMovie
// native uses: AptLinker::Load(EAStringC* pName, EAStringC* pTarget) @0x82B06660
// (AptLinker.h -- the signature was long since corrected to two string pointers;
// the interim AptLinkerGetUrlLoad forwarder and its {} stub, which dropped every
// getURL movie load, were retired 2026-07-10).

// ---------------------------------------------------------------------------
// _FunctionAptActionGetUrl @0x82B09300 -- AS getURL(url, target): the SWF1 form
// with the url + target stored as two inline (4-byte-aligned) string operands in
// the action bytecode. "FSCommand:"-prefixed urls are routed to the host hook;
// otherwise, when the url ends in ".swf" (suffix stripped in place) or is empty,
// the linker loads it into the target level.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionGetUrl(AptActionInterpreter* pInterp,
                                                    LocalContextT* pContext)
{
    // Two native four-byte string pointers follow at the aligned PC.
    const char* const* pOperands = reinterpret_cast<const char* const*>(
        (reinterpret_cast<uintptr_t>(pContext->mpProgramCounter) + 3u) & ~static_cast<uintptr_t>(3u));   // ARTIST: align to 4
    pContext->mpProgramCounter = reinterpret_cast<const unsigned char*>(pOperands + 2);

    const char* pUrl    = pOperands[0];
    const char* pTarget = pOperands[1];

    if (pInterp->isFSCommand(pUrl))
    {
        pInterp->doFSCommand(pUrl, pTarget);
        return;
    }

    // Build a scoped EAStringC from the url buffer (the X360 InitFromBuffer; the dtor
    // is the trailing DecreaseInternalRefCount). A url that ends in ".swf" (suffix
    // removed) or that is empty triggers the linker load into the target level.
    EAStringC strUrl(pUrl);
    const bool bSwf = strUrl.EndWithRemoveIgnoreCase(".swf");
    if (bSwf || strUrl.IsEmpty())
    {
        EAStringC strTarget(pTarget);
        gpAptTarget->mpLinker->Load(&strUrl, &strTarget);   // AptLinker::Load (the loadMovie member)
    }
}

// ---------------------------------------------------------------------------
// _FunctionAptActionGetUrl2 @0x82B09588 -- AS getURL2: the operands come off the
// operand stack ([..., url, target] with target on top). It supports the
// "FSCommand:" host hook, a loadVariables form (when the url is a variable
// reference that does not resolve to a ".swf"), and the plain linker load. The two
// operands are popped at the end (stackPop(2)) and the scratch strings released.
// ---------------------------------------------------------------------------
void AptActionInterpreter::_FunctionAptActionGetUrl2(AptActionInterpreter* pInterp,
                                                     LocalContextT* pContext)
{
    AptValue* pUrlValue    = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 2];   // under-top = the url
    AptValue* pTargetValue = pInterp->mOperandStack.mppItems[pInterp->mOperandStack.mnTop - 1];   // top = the target

    EAStringC strTarget;   // v28 -- rendered lazily on the non-FSCommand paths
    EAStringC strUrl;      // v29 -- the url string form
    pUrlValue->toString(&strUrl);

    // "FSCommand:"-prefixed url -> dispatch (url, target) to the host hook, pop, done.
    if (pInterp->isFSCommand(strUrl.GetBuffer()))
    {
        pTargetValue->toString(&strTarget);
        pInterp->doFSCommand(strUrl.GetBuffer(), strTarget.GetBuffer());
        pInterp->stackPop(2);
        return;
    }

    // A non-empty url that does NOT end in ".swf" (suffix stripped in place) is the
    // loadVariables form: the target value names the destination variable scope.
    if (!strUrl.IsEmpty() && !strUrl.EndWithRemoveIgnoreCase(".swf"))
    {
        const AptVirtualFunctionTable_Indices eTargetType = pTargetValue->getVtblIndex();
        const bool bStringTarget =
            (eTargetType == AptVFT_StringValue || eTargetType == AptVFT_StringObject)
            && pTargetValue->getIsDefined();

        AptValue* pNode;
        if (bStringTarget)
        {
            // A string target is a variable path: resolve it to the destination node.
            // c_string() unboxes the StringObject (type 33) form; GetInternalString()
            // is the embedded EAStringC the console reads at the value's +8.
            pNode = pInterp->getVariable(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                         pTargetValue->c_string()->GetInternalString(),
                                         1, 1, 0);
        }
        else
        {
            pNode = pTargetValue;
        }

        // Drive the AS loadVariables core (@0x82B07DF8, the homed member in
        // AptActionInterpreterInterpHelpers.cpp) -- the same core the loadVariables
        // native method (AptCIHNativeFunctionHelper) drives.
        pInterp->loadVariables(pNode, pContext->mpPendingReleaseValue, &strUrl);
        pInterp->stackPop(2);
        return;
    }

    // Plain ".swf"/empty load: resolve the target value to a name, then linker-load
    // the url into it.
    pTargetValue->toString(&strTarget);
    AptValue* pResolved = pInterp->getVariable(pContext->mpCIH, pContext->mpPendingReleaseValue,
                                               &strTarget, 1, 1, 0);

    // A defined CIH-handle (type 12) or a CIH-none (type 37) target gets its full
    // slash/dot path name written back into strTarget before the load.
    const AptVirtualFunctionTable_Indices eResolvedType = pResolved->getVtblIndex();
    if ((eResolvedType == AptVFT_CharacterInstHandle && pResolved->getIsDefined())
        || eResolvedType == AptVFT_CIHNone)
    {
        pInterp->getName(pResolved, &strTarget);
    }

    pInterp->stackPop(2);
    gpAptTarget->mpLinker->Load(&strUrl, &strTarget);   // AptLinker::Load (the loadMovie member)
}

// ---------------------------------------------------------------------------
// _FunctionAptActionTraceStart @0x82ADE688 -- the EA "trace target" opcode: pop the
// target operand (resolving the _global fallback indirection), and when it is a
// defined integer, pop that many further operands off the stack (the trace argument
// list). The PC then advances past the inline count operand -- by the count itself
// when trace-bytecode skipping is enabled (mbSkipTraceBytecodes), else by one word.
// ---------------------------------------------------------------------------
// ARTIST inlines the constant-count pops and keeps the variable-count pop out of line.
#pragma optimize("s", on)
void AptActionInterpreter::_FunctionAptActionTraceStart(AptActionInterpreter* pInterp,
                                                        LocalContextT* pContext)
{
    const uint32_t nJumpOffset = *reinterpret_cast<const uint32_t*>(pContext->mpProgramCounter);

    AptValue* pTarget = pInterp->stackAt(0);
    pInterp->stackPop(1);
    if (pTarget == gpAptGlobalFallback)
    {
        pTarget = pInterp->stackAt(0);
        pInterp->stackPop(1);
    }
    if (pTarget->isInteger())
        pInterp->stackPop(pTarget->c_integer()->GetInt());

    if (pInterp->mbSkipTraceBytecodes)
        pContext->mpProgramCounter += nJumpOffset;
    else
        pContext->mpProgramCounter += sizeof(nJumpOffset);
}
#pragma optimize("", on)
