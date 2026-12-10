#include "SDKs/Csis/CsisGlobalVariable.h"

// Csis::GlobalVariable -- reconstructed from BURNOUT_X360_ARTIST.XEX (vendor Csis boundary).
//   SetFast         @ 0x82B0FEB0
//   SubscribeFast   @ 0x82B0FF30
//   UnsubscribeFast @ 0x82B0FFB8
// Each validates the handle via ValidHandle, then reads word 0 of the handle as the
// resolved GlobalVariableDesc* (ResolveDesc) whose +0 is the subscriber list head and
// whose +4 is the current scalar value.

namespace Csis
{

// ---------------------------------------------------------------------------
// GlobalVariable::SetFast @ 0x82B0FEB0
// ---------------------------------------------------------------------------
// The PS3 symbol is Csis::GlobalVariable::SetFast(GlobalVariableHandle*, void*) (_ZN4Csis14GlobalVariable7SetFastEPNS_20GlobalVariableHandleEPv),
// so the value arrives untyped; ARTIST compares it as an unsigned word (cmplw cr6,r10,r9, 0x82B0FEE4).
Result GlobalVariable::SetFast(GlobalVariableHandle* pHandle, void* pValue)
{
    Result status = ValidHandle<GlobalVariableHandle, CsisDef::GlobalVariableDesc>(pHandle, 0);
    if (static_cast<int>(status) < 0)
        return status;

    CsisDef::GlobalVariableDesc* pDesc = ResolveDesc(pHandle);
    if (*static_cast<unsigned*>(pValue) == static_cast<unsigned>(pDesc->curVal.iVal))
        return static_cast<Result>(0);

    GlobalVariableSubscriber* pNode = FromListNode<GlobalVariableSubscriber>(pDesc->clients.GetHead());
    pDesc->curVal.iVal = *static_cast<int*>(pValue);
    while (pNode != 0)
    {
        pNode->pfnCallback(&pDesc->curVal, pNode->pUserData);
        pNode = pNode->pNext;
    }
    return status;
}

// ---------------------------------------------------------------------------
// GlobalVariable::SubscribeFast @ 0x82B0FF30 -- push-front + immediate callback fire.
// ---------------------------------------------------------------------------
Result GlobalVariable::SubscribeFast(GlobalVariableHandle* pHandle, GlobalVariableSubscriber* pNode)
{
    Result status = ValidHandle<GlobalVariableHandle, CsisDef::GlobalVariableDesc>(pHandle, 0);
    if (static_cast<int>(status) < 0)
        return status;

    CsisDef::GlobalVariableDesc* pDesc = ResolveDesc(pHandle);
    pDesc->clients.Push(AsListNode(pNode));
    pNode->pfnCallback(&pDesc->curVal, pNode->pUserData);
    return static_cast<Result>(0);
}

// ---------------------------------------------------------------------------
// GlobalVariable::UnsubscribeFast @ 0x82B0FFB8 -- doubly-linked unlink + head fixup.
// ---------------------------------------------------------------------------
Result GlobalVariable::UnsubscribeFast(GlobalVariableHandle* pHandle, GlobalVariableSubscriber* pNode)
{
    Result status = ValidHandle<GlobalVariableHandle, CsisDef::GlobalVariableDesc>(pHandle, 0);
    if (static_cast<int>(status) < 0)
        return status;

    CsisDef::GlobalVariableDesc* pDesc = ResolveDesc(pHandle);
    pDesc->clients.Remove(AsListNode(pNode));
    return static_cast<Result>(0);
}

} // namespace Csis
