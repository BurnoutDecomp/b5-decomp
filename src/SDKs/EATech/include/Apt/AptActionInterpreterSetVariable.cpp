// ===========================================================================
// EATech Apt -- AptActionInterpreter::setVariable, the ActionScript variable/
// property WRITE side (getVariable's counterpart).   DECOMPILED from the X360
// ARTIST @0x82B03048.
//
// Resolve the path (getContext, or use the scope directly), then store the value:
//   1. the object's member set (objectMemberSet, vtbl index 7) for a defined object
//      (handles registered class members / AS setters);
//   2. the function scope chain (the frame stack) when scope-chain search is on;
//   3. the context's own native hash (Set + UpdateObjectMethods to maintain the
//      event-handler mask), re-targeting to the scope's hash for a clear-on-absent;
//   4. otherwise the frame-context / frame-stack store.
// bRemoving = the value is null or undefined (clearing the member).
//
// All layers are landed: the scope-chain store (SetInScopeChain -> AptFrameStack::
// SetWhereExistsInScopeChain) and the node/frame-context fallback
// (SetVariableFallback) are homed members in AptActionInterpreterInterpHelpers.cpp;
// getContext is the homed path parser (AptActionInterpreterContext.cpp). The
// root-target-MC prototype sever (dword_8324D830), the shape-instance store bail
// and the no-scope-chain frame-stack store are reconstructed below from @0x82B03048.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "SDKs/EATech/include/Apt/AptNativeHash.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"
#include "SDKs/EATech/include/Apt/AptCIH.h"            // AptCIH::GetCharacterInst (the shape-inst bail)
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"  // GetTypeTag (shape == 1)
#include "SDKs/EATech/include/Apt/AptFrameStack.h"     // the active local-variable frame (no-scope-chain store)
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"   // SetWhereExistsInScopeChain / SetInLocalScope / GetParentAnim

extern AptValue* gpAptRootTargetMC;   // dword_8324D830 (AptGlobals.cpp; the root target MC)

// SetInScopeChain (the scope-chain store) and SetVariableFallback (the node/frame-
// context fallback) are homed members in AptActionInterpreterInterpHelpers.cpp.

bool AptActionInterpreter::setVariable(AptValue* pCurrentContext, AptValue* pWith,
    const EAStringC* pVarName, AptValue* pValue, int bGlobal, int bLookInFunctionScope, int bIsMember)
{
    // Statement order of the reference (AptActionInterpreter.cpp:1223).
    AptValue* pContext;
    EAStringC sVar;

    if (bIsMember == false)
    {
        getContext(pCurrentContext, pWith, pVarName, &pContext, sVar);
    }
    else
    {
        pContext = pCurrentContext;
        sVar = *pVarName;
    }

    if (pContext == 0) return false;
    if (pContext->isCIH() && static_cast<AptCIH*>(pContext)->IsShapeInst()) return false;

    if (pContext->getIsDefined())
    {
        if (pContext->objectMemberSet(pContext, &sVar, pValue))
        {
            return true;
        }
    }

    if (bGlobal)
    {
        // search for a local of that name; if there is none the value is stored where the context keeps it
        if (bLookInFunctionScope && mpCurrentFunction)
        {
            if (mpCurrentFunction->SetWhereExistsInScopeChain(&sVar, pValue))
            {
                return true;
            }
        }

        AptNativeHash* pNativeHash = pContext->GetNativeHashVirtual();
        // clearing a key of a 'with' object: when pWith lacks the key, go back to the original context's hash
        if (pContext == pWith && pValue == 0)
        {
            AptValue* pLookupValue = pNativeHash->Lookup(sVar);
            if (!pLookupValue)
            {
                pNativeHash = pCurrentContext->GetNativeHashVirtual();
            }
        }

        if (pNativeHash != 0)
        {
            pNativeHash->Set(sVar, pValue);
            pNativeHash->UpdateObjectMethods(pContext, &sVar, (pValue == 0 || !pValue->getIsDefined()) ? 1 : 0);
            if (pContext == gpAptRootTargetMC && pValue->isScriptFunction())   // no null test on the value (0x82B03264)
            {
                pValue->GetNativeHashVirtual()->GetPrototype()->GetNativeHashVirtual()->Set__Proto__(0);
            }
        }
        else
        {
            // matching getVariable: the parent animation's hash
            if (!pContext->isCIH() && mpCurrentFunction && !bIsMember)
            {
                AptNativeHash* pThisNativeHash = mpCurrentFunction->mpParentAnim->GetNativeHashVirtual();
                if (pThisNativeHash != 0)
                {
                    pThisNativeHash->Set(sVar, pValue);
                }
            }
            else if (pContext->isCIH() && static_cast<AptCIH*>(pContext)->IsButtonInst())
            {
                AptNativeHash* pParentNativeHash = static_cast<AptCIH*>(pContext)->GetDisplayListParent()->GetNativeHash();
                if (pParentNativeHash != 0)
                {
                    pParentNativeHash->Set(sVar, pValue);
                }
            }
        }
    }
    else
    {
        // set a local, or the context's hash when no function is executing
        if (mpCurrentFunction)
        {
            mpCurrentFunction->SetInLocalScope(sVar, pValue);
        }
        else
        {
            AptNativeHash* pNativeHash = pContext->GetNativeHashVirtual();
            if (pNativeHash != 0)
            {
                pNativeHash->Set(sVar, pValue);
                pNativeHash->UpdateObjectMethods(pContext, &sVar, (pValue == 0 || !pValue->getIsDefined()) ? 1 : 0);
            }
        }
    }
    return true;
}
