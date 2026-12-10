#include "SDKs/Csis/CsisClass.h"
#include "SDKs/Csis/CsisClassData.h"
#include "SDKs/Csis/CsisSystem.h"

#include <new>

// Csis::Class -- reconstructed from BURNOUT_X360_ARTIST.XEX (vendor Csis boundary).
//   GetRefCount              @ 0x82B0F5B8
//   ReleaseFast              @ 0x82B0F518
//   Release                  @ 0x82B0FD60
//   SetMemberDataFast        @ 0x82B0F5C8
//   SubscribeConstructorFast @ 0x82B0FDB8
//   SubscribeDestructorFast  @ 0x82B0F5F0
//   SubscribeMemberDataFast  @ 0x82B0F6C8
//   UnsubscribeConstructorFast @ 0x82B0FE28
//   UnsubscribeDestructorFast  @ 0x82B0F630

namespace Csis
{

Result Class::CreateInstanceFast(ClassHandle* phHandle, void* pParameters,
                              Class** ppClass)
{
    *ppClass = 0;
    Result leValid = ValidHandle<ClassHandle, CsisDef::FunctionDesc>(phHandle, 0);
    if (leValid < 0) return leValid;
    void* lpMemory = gpCoreAllocator->Alloc(sizeof(ClassData), "CsisAlloc", 1);
    if (!lpMemory) return RESULT_ERR_MEM;
    ClassData* lpClassData = new (lpMemory) ClassData;
    lpClassData->mRefCount = 1;
    CsisDef::ClassDesc* lpDescriptor = static_cast<CsisDef::ClassDesc*>(phHandle->mpDescriptor);
    lpClassData->mpClassDesc = lpDescriptor;
    for (ClassClientNode* lpClient = FromListNode<ClassClientNode>(lpDescriptor->clients.GetHead());
         lpClient; lpClient = lpClient->mpNext)
    {
        // Class is the opaque public view of ClassData (csis.h:1008 declares no members; csisi.h:42 holds the state), and
        // the constructor clients take the Class* (csis.h:529); ARTIST passes the record's own address (0x82B0FD40 mr r3,r31).
        lpClient->mpfnConstructor(reinterpret_cast<Class*>(lpClassData), static_cast<Parameter*>(pParameters),
                                  lpClient->mpClientData);
    }
    lpClassData->SendParameters(static_cast<Parameter*>(pParameters));
    // The same Class view of the new record: the handle the caller receives is the ClassData address (0x82B0FD54).
    *ppClass = reinterpret_cast<Class*>(lpClassData);
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::GetRefCount @ 0x82B0F5B8
// ---------------------------------------------------------------------------
Result Class::GetRefCount(s32* lpiOutRefCount)
{
    *lpiOutRefCount = Data()->mRefCount;
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::ReleaseFast @ 0x82B0F518 -- fire every destructor client, DecRef, and
// free the record through the allocator when the count reaches zero.
// ---------------------------------------------------------------------------
Result Class::ReleaseFast()
{
    // Fire every registered destructor client (in list order), following the
    // forward link before invoking so a callback may unlink its own node.
    for (ClassClientNode* lpClient = FromListNode<ClassClientNode>(Data()->mDestroyClients.GetHead()); lpClient != 0;)
    {
        ClassClientNode* lpNext = lpClient->mpNext;
        lpClient->mpfnDestructor(this, lpClient->mpClientData);
        lpClient = lpNext;
    }

    Data()->DecRefInline();
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::Release @ 0x82B0FD60 -- lock the global registry mutex, ReleaseFast, unlock.
// ---------------------------------------------------------------------------
Result Class::Release()
{
    System::Lock();
    Result liResult = ReleaseFast();
    System::Unlock();
    return liResult;
}

// ---------------------------------------------------------------------------
// Class::SetMemberDataFast @ 0x82B0F5C8 -- broadcast member-data parameters via
// ClassData::SendParameters (0x82B0F5D4), return 0.
// ---------------------------------------------------------------------------
Result Class::SetMemberDataFast(void* pMemberData)
{
    Data()->SendParameters(static_cast<Parameter*>(pMemberData));
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::SubscribeConstructorFast @ 0x82B0FDB8 -- validate the handle, then
// push lpNode onto the resolved Class's constructor-client list.
// ---------------------------------------------------------------------------
Result Class::SubscribeConstructorFast(ClassHandle* phHandle, ClassClientNode* lpNode)
{
    Result leValid = ValidHandle<ClassHandle, CsisDef::FunctionDesc>(phHandle, 0);
    if (leValid < 0) return leValid;
    static_cast<CsisDef::ClassDesc*>(phHandle->mpDescriptor)->clients.Push(AsListNode(lpNode));
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::SubscribeDestructorFast @ 0x82B0F5F0 -- push onto the destructor-client
// list (+0xC) and AddRef.
// ---------------------------------------------------------------------------
Result Class::SubscribeDestructorFast(ClassClientNode* lpNode)
{
    Data()->mDestroyClients.Push(AsListNode(lpNode));
    Data()->AddRefInline();
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::SubscribeMemberDataFast @ 0x82B0F6C8 -- push onto the member-data-client
// list (+0x8) and AddRef.
// ---------------------------------------------------------------------------
Result Class::SubscribeMemberDataFast(ClassClientNode* lpNode)
{
    Data()->mUpdateClients.Push(AsListNode(lpNode));
    Data()->AddRefInline();
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::UnsubscribeConstructorFast @ 0x82B0FE28 -- validate the handle, then
// unlink lpNode from the resolved Class's constructor-client list.
// ---------------------------------------------------------------------------
Result Class::UnsubscribeConstructorFast(ClassHandle* phHandle, ClassClientNode* lpNode)
{
    Result leValid = ValidHandle<ClassHandle, CsisDef::FunctionDesc>(phHandle, 0);
    if (leValid < 0) return leValid;
    static_cast<CsisDef::ClassDesc*>(phHandle->mpDescriptor)->clients.Remove(AsListNode(lpNode));
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::UnsubscribeDestructorFast @ 0x82B0F630 -- unlink lpNode from the
// destructor-client list (+0xC), DecRef.
// ---------------------------------------------------------------------------
Result Class::UnsubscribeDestructorFast(ClassClientNode* lpNode)
{
    Data()->mDestroyClients.Remove(AsListNode(lpNode));
    Data()->DecRefInline();
    return RESULT_OK;
}

// ---------------------------------------------------------------------------
// Class::UnsubscribeMemberDataFast @ 0x82B0F708 -- unlink lpNode from the
// member-data-client list (+0x8), DecRef.
// ---------------------------------------------------------------------------
Result Class::UnsubscribeMemberDataFast(ClassClientNode* lpNode)
{
    Data()->mUpdateClients.Remove(AsListNode(lpNode));
    Data()->DecRefInline();
    return RESULT_OK;
}
} // namespace Csis
