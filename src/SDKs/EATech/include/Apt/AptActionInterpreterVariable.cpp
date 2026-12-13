// ===========================================================================
// EATech Apt -- AptActionInterpreter::getVariable, the ActionScript variable /
// property resolver.   DECOMPILED from the X360 ARTIST @0x82B03430 (cross-checked
// vs the PS3 EXTERNAL ELF @0x819814).
//
// Resolve a name against a scope, in order:
//   * scope == the undefined-CIH sentinel            -> undefined;
//   * a "$"-prefixed name                            -> a fresh dynamic AptString
//                                                       naming the variable;
//   * parse the path (getContext) into (context, leaf name); an empty leaf means
//     the path WAS the context -> return the context (or undefined);
//   * the context's direct child (findChild) when the path is a plain name;
//   * the function scope chain (the frame stack) when searching is enabled;
//   * the context object's member lookup (objectMemberLookup), then findChild
//     against self/target;
//   * the _level / global-object fallback (CIH contexts);
//   * otherwise recurse once with the target cleared, else undefined (firing the
//     not-found callback).
//
// The "object" test `(bitfield >> 27) & 1` is mbIsDefined (the console reads the
// big-endian bitfield; here it is the endian-safe getIsDefined()). The member
// virtual at vtbl+0x18 is objectMemberLookup (index 6).
//
// Every deep leaf is landed in its own TU: getContext (the path parser,
// AptActionInterpreterContext.cpp), AptValue::findChild (AptValueFindChild.cpp),
// AptLookupScopeChain (AptFrameStack.cpp) and LookupGlobalFallback
// (AptActionInterpreterInterpHelpers.cpp). The empty-scope sentinel is the pinned
// EmptyCIH placeholder (dword_8324D700, built at AptInit); gpAptVarNotFoundCb is
// defined in AptGlobals.cpp, null until a host installs it.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptValue/AptString.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/include/Apt/AptCIH.h"   // AptCIH : AptValueGC (gpAptEmptyCIH -> AptValue* upcast)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"   // mpCurrentFunction->GetInScopeChain / GetParentAnim
#include "SDKs/EATech/include/Apt/AptNativeHash.h"   // AptNativeHash::Lookup
#include "SDKs/EATech/include/Apt/Apt.h"            // gAptFuncs.pfnUninitializedVarAccess

extern AptValue* gpUndefinedValue;   // (AptValueConvert.cpp)
extern AptCIH*   gpAptEmptyCIH;      // dword_8324D700 -- the pinned "EmptyCIH" placeholder (built at AptInit)

// The function-local scope chain (walks AptScriptFunctionBase::spFrameStack, falling
// back to the running function's captured parent scope) -- homed in AptFrameStack.cpp.
extern AptValue* AptLookupScopeChain(AptActionInterpreter* pInterp, const EAStringC* pName);

// LookupGlobalFallback (the _level / global-frame lookup) is a homed member
// (AptActionInterpreterInterpHelpers.cpp).

// The "variable not found" diagnostic callback (storage in AptGlobals.cpp; null
// until a host installs it -- the console's indirect dword_8324E8B4 slot).
typedef void (*AptVarNotFoundCb)(const char* pName);
extern AptVarNotFoundCb gpAptVarNotFoundCb;

AptValue* AptActionInterpreter::getVariable(AptValue* pCurrentContext, AptValue* pWith,
    const EAStringC* pVarName, int bGlobal, int bLookInFunctionScope, int bIsMember)
{
    // Statement order of the reference (AptActionInterpreter.cpp:2176), as ARTIST's body 0x82B03430 follows it; the
    // empty-name arm returns the context (0x82B03500), not undefined, and findChild takes two operands.
    AptValue* pContext;
    EAStringC sVar;
    const EAStringC* sVar1 = 0;

    // The scope is the pinned EmptyCIH placeholder (dword_8324D700): the variable is undefined.
    if (pCurrentContext == static_cast<AptValue*>(gpAptEmptyCIH))
    {
        return gpUndefinedValue;
    }

    // "$name": a dynamically-named variable -> an AptString naming it.
    if (*pVarName->GetBuffer() == '$')
    {
        AptString* pString = AptString::Create("");          // ARTIST 0x820046A7 ("")
        *pString->GetInternalString() = *pVarName;
        return pString;
    }

    bool bRet = false;
    if (!bIsMember)
    {
        bRet = getContext(pCurrentContext, pWith, pVarName, &pContext, sVar);
        sVar1 = &sVar;
    }
    else
    {
        pContext = pCurrentContext;
        sVar1 = pVarName;
    }

    // The path resolved to just a context (no leaf name): that context, or undefined.
    if (sVar1->IsEmpty())
    {
        return pContext ? pContext : gpUndefinedValue;
    }

    AptValue* pRet = 0;
    if (bRet == true && pContext)
    {
        // a leading '/' made the context the root: ask it for the child
        pRet = pContext->findChild(sVar1, pWith);
        if (pRet != 0)
        {
            return pRet;
        }
    }

    // Search the function scope first
    if (bLookInFunctionScope && mpCurrentFunction)
    {
        pRet = mpCurrentFunction->GetInScopeChain(sVar1);
        if (pRet != 0)
        {
            return pRet;
        }
    }

    if (pContext == 0 || !pContext->getIsDefined())
    {
        // The context is null or undefined: retry without 'with', or give up.
        return pWith ? getVariable(pCurrentContext, 0, pVarName, bGlobal, 1, 0) : gpUndefinedValue;
    }

    // The object's own member table
    pRet = pContext->objectMemberLookup(pContext, sVar1);
    if (pRet != 0)
    {
        return pRet;
    }

    if (bGlobal && bIsMember)
    {
        pRet = pContext->findChild(sVar1, pContext);
    }
    else
    {
        pRet = pContext->findChild(sVar1, pWith);
    }

    if (pRet != 0)
    {
        return pRet;
    }

    if (pWith != 0)
    {
        // Do the same search with pWith == NULL
        return getVariable(pCurrentContext, 0, pVarName, bGlobal, 1, 0);
    }

    // The parent animation's hash table (an event handler can live in the parent's hash)
    if (!pContext->isCIH() && mpCurrentFunction && !bIsMember)
    {
        AptNativeHash* pThisNativeHash = mpCurrentFunction->GetParentAnim()->GetNativeHashVirtual();
        if (pThisNativeHash != 0)
        {
            pRet = pThisNativeHash->Lookup(*sVar1);
            if (pRet)
            {
                return pRet;
            }
        }
    }

    // The optional host callback for an uninitialised-variable read (gAptFuncs +0x9C, ARTIST 0x82B03668)
    if (gAptFuncs.pfnUninitializedVarAccess)
    {
        gAptFuncs.pfnUninitializedVarAccess(pVarName->GetBuffer());
    }

    return gpUndefinedValue;
}
