// ARTIST native Csis ABI; DecFIGS corroborates member/signature names.
#ifndef CSIS_CLASS_H
#define CSIS_CLASS_H

#include "types.hpp"

#include "SDKs/Csis/CsisDefinition.h" // Csis::ClassHandle, Csis::Result, CsisDef::FunctionDesc

namespace Csis
{

class Class;

struct ClassClientNode
{
    // DWARF csis.h:529 (ClassConstructorClient) and :504 (FunctionClient, the member-data client type, :510)
    // take the parameter block as Csis::Parameter*.
    typedef void (*ConstructorFn)(Class* pClass, Parameter* pParameters,
                                  void* pClientData);
    typedef void (*DestructorFn)(Class* pClass, void* pClientData);
    typedef void (*MemberDataFn)(Parameter* pParameters, void* pClientData);

    ClassClientNode* mpNext;       // +0x00  forward link (0 == end)
    ClassClientNode* mpPrev;       // +0x04  back link    (0 == head)
    union
    {
        ConstructorFn mpfnConstructor;
        DestructorFn  mpfnDestructor;
        MemberDataFn  mpfnMemberData;
        void*         mpfnRaw;
    };                            // +0x08
    void* mpClientData;           // +0x0C  callback context
};

CGS_STATIC_ASSERT((sizeof(ClassClientNode) == 16), "native CSIS class-client node");

struct ClassData;

// DWARF csis.h:1008. The public handle type: it declares no data members (its constructor, destructor and copy are
// private, csis.h:1103..1109); the state lives in the ClassData the pointer designates (csisi.h:42).
class Class
{
public:
    static Result CreateInstanceFast(ClassHandle* phHandle, void* pParameters,
                                  Class** ppClass);

    Result GetRefCount(s32* lpiOutRefCount);

    Result ReleaseFast();

    Result Release();

    Result SetMemberDataFast(void* pMemberData);

    static Result SubscribeConstructorFast(ClassHandle* phHandle, ClassClientNode* lpNode);

    Result SubscribeDestructorFast(ClassClientNode* lpNode);

    Result SubscribeMemberDataFast(ClassClientNode* lpNode);

    static Result UnsubscribeConstructorFast(ClassHandle* phHandle, ClassClientNode* lpNode);

    Result UnsubscribeDestructorFast(ClassClientNode* lpNode);

    Result UnsubscribeMemberDataFast(ClassClientNode* lpNode);

private:
    // ARTIST passes the Class pointer straight to ClassData's members (SendParameters at 0x82B0F5D4, DecRefInline's
    // count at +4 in ReleaseFast 0x82B0F560): csis.h declares Class with no members, csisi.h puts the state in ClassData.
    ClassData* Data() { return reinterpret_cast<ClassData*>(this); }
};

} // namespace Csis

#endif // CSIS_CLASS_H

CGS_STATIC_ASSERT(offsetof(Csis::ClassClientNode, mpfnRaw) == 8, "ARTIST callback");
CGS_STATIC_ASSERT(offsetof(Csis::ClassClientNode, mpClientData) == 12, "ARTIST context");
